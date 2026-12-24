//===--- lang_lexical_spans.hh - Private lexical span placements -----===//
#pragma once

#include "lang_checked_program.hh"

namespace cod::language {

// An offset has meaning only in its actual owner's live span. These
// lowering facts are derived once, from completed operations and call edges.
struct LexicalSpanFrame {
  bool owns_span = false;
  std::optional<size_t> incoming_owner;
  std::map<size_t, size_t> array_bindings;
  // The binding belongs to this activation. Its target may instead
  // be in the lexical span supplied for an incoming owner.
  std::map<size_t, size_t> scalar_bindings;
  std::set<size_t> scalar_storage;
  std::set<size_t> fixed_word_inputs;
  std::set<size_t> tagged_word_inputs;
  std::optional<size_t> scalar_result;
  std::map<const Expression *, size_t> allocations;
  std::set<size_t> record_types;
  std::set<size_t> record_bindings;
  std::map<size_t, std::set<size_t>> incoming_records;

  bool backs_record(size_t owner, size_t type) const {
    if (owner == 0) return owns_span && record_types.contains(type);
    const auto loan = incoming_records.find(owner);
    return loan != incoming_records.end() && loan->second.contains(type);
  }
  std::set<size_t> callback_owners;
  std::map<size_t, size_t> callback_bindings;
  const Expression *unrepresented_record_use = nullptr;
};

// Share the completed allocation choice with the legacy fixed-array
// proof. Only ordinary lexical constructions are eligible for that proof.
enum class ArrayAllocation { span, callback, extent };
inline ArrayAllocation array_allocation(const LexicalSpanFrame *frame, const Expression &site,
                                        const CheckedOperation &operation) {
  if (frame && frame->allocations.contains(&site)) return ArrayAllocation::span;
  if (frame && operation.owners.size() == 1 && frame->callback_owners.contains(*operation.owners.begin()))
    return ArrayAllocation::callback;
  return ArrayAllocation::extent;
}

class LexicalSpanLayout {
  using Kind = Expression::Kind;
  using Allocator = CheckedOperation::OwnerAllocator;
  using Parents = std::map<const Expression *, const Expression *>;
  std::map<size_t, LexicalSpanFrame> frames_;

  static bool ordinary_scalar_procedure(const CheckedProgram &program, const CheckedInstance &instance) {
    const auto &method = program.methods.at(instance.method);
    return method.source->ordinary_procedure() && !method.source->symbolic && !method.source->operation &&
        !method.scope_inputs && !method.here_inputs() && !method.delayed_defer &&
        instance.result.mode == ResultMode::value && instance.result.type && scalar_type(*instance.result.type);
  }

  // These uses consume a scalar before another allocation. A retained
  // selection instead needs its own locator in the array's owner.
  static bool consumes_element(const Expression &use, const CheckedOperation &operation,
                               const Expression &element, bool transfer) {
    if (use.kind == Kind::typed_expression && operation.type == Type::void_type) return true;
    if (use.kind == Kind::block)
      return transfer && use.children.back().get() != &element;
    if (transfer) return false;
    if (operation.builtin == BuiltinOperation::print || (use.kind == Kind::pointer && !operation.view) ||
        use.kind == Kind::return_value || operation.builtin == BuiltinOperation::unary ||
        operation.builtin == BuiltinOperation::binary) return true;
    // Admitted span arrays have scalar elements. Ordinary construction
    // reads both operands before reserving storage in their owner's span.
    if (use.kind == Kind::make_object && operation.type.kind == Type::array &&
        !use.construction_reuser && use.children.size() == 2)
      return use.children.front().get() == &element || use.children.back().get() == &element;
    if (operation.native_call || operation.callee) {
      for (size_t i = 0; i < operation.arguments.size(); ++i)
        if (&operation.argument(use, i) == &element)
          return operation.arguments[i].mode == ArgumentMode::value &&
              scalar_type(operation.arguments[i].type);
    }
    return false;
  }

  static bool lends_array(const CheckedProgram &program, const Expression &call, const CheckedOperation &operation,
                          const Expression *array) {
    if (!operation.native_call) return false;
    const auto &native = program.native_operations.at(*operation.native_call);
    if (native.has_here() || native.inputs.size() != call.children.size()) return false;
    for (size_t i = 0; i < native.inputs.size(); ++i)
      if (call.children[i].get() == array)
        return native.inputs[i].type.kind == Type::array;
    return false;
  }

  static bool complete_frame(const CheckedProgram &program, const CheckedInstance &body,
                             LexicalSpanFrame &frame, const Expression *forwarded_array) {
    Parents parents;
    for (const auto &[expression, operation] : body.operations) {
      if (!operation.here_arguments.empty() || !operation.scope_here.empty() || operation.delayed_supplier_defer ||
          operation.invokes_handler || (operation.callee &&
              program.methods.at(program.instances.at(*operation.callee).method).scope_inputs))
        return false;
      for (const auto &child : expression->children) parents.emplace(child.get(), expression);
    }

    const auto parent = [&](const Expression *expression) -> const Expression * {
      const auto found = parents.find(expression);
      return found == parents.end() ? nullptr : found->second;
    };
    // An unrelated input array does not change the placement of a
    // local product. Keep the incoming-array convention independent.
    const auto separate_array = [&](const CheckedOperation &operation) {
      return !frame.record_types.empty() && !frame.incoming_owner && operation.owners.size() == 1 &&
          *operation.owners.begin() != 0;
    };
    for (const auto &[expression, operation] : body.operations) {
      if (expression->kind != Kind::make_object || operation.type.kind != Type::array || separate_array(operation)) continue;
      const auto &shape = program.arrays.at(operation.type.identity);
      const auto *declaration = parent(expression);
      if (!scalar_type(shape.element) || operation.readiness != PayloadReadiness::ready ||
          !declaration || declaration->kind != Kind::pointer || declaration->declaration_kind != "ref" ||
          !body.operations.contains(declaration) || !operation.extent_allocator ||
          operation.owners.size() != 1)
        return false;
      const auto owner = *operation.owners.begin();
      const auto allocator = operation.extent_allocator->kind;
      if (frame.incoming_owner ? owner != *frame.incoming_owner || allocator != Allocator::input
                               : owner != 0 || allocator != Allocator::lexical)
        return false;
      const auto &binding = body.operations.at(declaration);
      if (!binding.binding || body.frame.saved_reference_owners.contains(*binding.binding + 1) ||
          body.bindings.at(*binding.binding).value_binding || body.bindings.at(*binding.binding).nullable)
        return false;
      frame.array_bindings.emplace(*binding.binding, owner);
      frame.allocations.emplace(expression, owner);
    }
    if (frame.allocations.empty() && frame.record_types.empty()) return false;
    for (const auto &[expression, operation] : body.operations) {
      if (operation.type.kind != Type::array || separate_array(operation)) continue;
      if (frame.allocations.contains(expression) ||
          (expression->kind == Kind::pointer && operation.binding && frame.array_bindings.contains(*operation.binding)))
        continue;
      if (expression->kind != Kind::name || !operation.binding ||
          !frame.array_bindings.contains(*operation.binding)) return false;
      if (expression == forwarded_array) continue;
      const auto *use = parent(expression);
      if (!use) return false;
      const auto &selection = body.operations.at(use);
      if (lends_array(program, *use, selection, expression)) continue;
      if (use->children.front().get() != expression) return false;
      if (selection.builtin == BuiltinOperation::array_length) continue;
      const bool transfer = selection.builtin == BuiltinOperation::array_transfer;
      if (!transfer && use->kind != Kind::index) return false;
      const Expression *element = use, *consumer = parent(use);
      while (consumer && consumer->kind == Kind::grouped) {
        element = consumer;
        consumer = parent(consumer);
      }
      if (!consumer || !body.operations.contains(consumer)) return false;
      const auto &consumption = body.operations.at(consumer);
      if (!transfer && consumer->kind == Kind::pointer && consumption.binding) {
        const auto id = *consumption.binding;
        const auto &binding = body.bindings.at(id);
        if (binding.value_binding || !consumption.view) continue;
        const auto owner = frame.array_bindings.at(*operation.binding);
        if (element != use || !selection.indexed_target || binding.target_owner != owner ||
            binding.native_reference_slot || !scalar_type(binding.type)) return false;
        frame.scalar_bindings.emplace(id, owner);
        continue;
      }
      if (!consumes_element(*consumer, consumption, *element, transfer)) return false;
    }
    if (frame.owns_span) prepare_graph_records(program, body, parents, frame);
    return true;
  }

  static bool local_record(const CheckedOperation &operation) {
    return operation.type.kind == Type::product && operation.view &&
        operation.owners.size() == 1 && *operation.owners.begin() == 0;
  }

  // Only a borrowed field demands persistent placement. An ordinary
  // scalar read of the same field need not retain any address.
  static bool lends_word(const Expression &use, const CheckedOperation &consumer, const Expression &operand) {
    if (use.kind == Kind::pointer) return consumer.view && consumer.binding;
    if (consumer.callee)
      for (size_t i = 0; i < consumer.arguments.size(); ++i)
        if (&consumer.argument(use, i) == &operand)
          return consumer.arguments[i].mode == ArgumentMode::borrowed_ref ||
              consumer.arguments[i].mode == ArgumentMode::borrowed_read;
    return false;
  }

  static void prepare_graph_records(const CheckedProgram &program, const CheckedInstance &body,
                                    const Parents &parents, LexicalSpanFrame &frame) {
    for (const auto &[expression, operation] : body.operations) {
      if (expression->kind != Kind::make_object || !local_record(operation)) continue;
      const auto &schema = program.schemas.at(operation.type.identity);
      // A self-linked schema closes the set of targets using the checked
      // nominal field identities. Every construction of that type in this
      // owner needs backing, including targets initially made with null edges.
      if (schema.bits || schema.owner_root_schema || schema.application ||
          !std::ranges::all_of(schema.fields, [&](const auto &field) {
            return field.stores_target() ? field.type == operation.type : scalar_type(field.type);
          })) continue;
      frame.record_types.insert(operation.type.identity);
    }
    if (frame.record_types.empty()) return;
    const auto selected = [&](const CheckedOperation &operation) {
      return local_record(operation) && frame.record_types.contains(operation.type.identity);
    };
    const auto parent = [&](const Expression *expression) -> const Expression * {
      const auto found = parents.find(expression);
      return found == parents.end() ? nullptr : found->second;
    };
    for (const auto &[expression, operation] : body.operations) {
      if (selected(operation)) {
        if (operation.binding) frame.record_bindings.insert(*operation.binding);
        switch (expression->kind) {
        case Kind::make_object: case Kind::pointer: case Kind::name:
        case Kind::field: case Kind::grouped: case Kind::rebind:
          break;
        default:
          frame.unrepresented_record_use = expression;
          return;
        }
        for (auto *use = parent(expression); use; use = parent(use)) {
          if (use->kind != Kind::deferred) continue;
          frame.unrepresented_record_use = expression;
          return;
        }
      }
      if (expression->kind != Kind::field || !operation.product_field || !operation.view || !scalar_type(operation.type) ||
          !selected(body.operations.at(expression->children.front().get()))) continue;
      // The existing scalar consumers load before any subsequent allocation.
      // A builtin transfer can instead retain its destination in the backing.
      auto *operand = expression;
      auto *use = parent(operand);
      while (use) {
        if (use->kind == Kind::case_arm && use->children.back().get() == operand) {
          operand = parent(use);
          if (!operand || operand->kind != Kind::case_expression) break;
          use = parent(operand);
          continue;
        }
        if (use->kind != Kind::grouped && (use->kind != Kind::block || use->children.back().get() != operand)) break;
        operand = use;
        use = parent(use);
      }
      if (operand && use && body.operations.contains(use)) {
        const auto &consumer = body.operations.at(use);
        if (operation.type == Type::uint64 && lends_word(*use, consumer, *operand)) {
          if (use->kind == Kind::pointer) frame.scalar_bindings.emplace(*consumer.binding, 0);
          continue;
        }
        if (consumes_element(*use, consumer, *operand, false) ||
            (use->kind == Kind::transfer && !consumer.callee &&
             (use->children.back().get() == operand || &ungrouped_expression(*operand) == expression))) continue;
      }
      frame.unrepresented_record_use = expression;
      return;
    }
  }

  using OwnerSite = std::pair<size_t, size_t>;
  using IncomingOwners = std::map<OwnerSite, std::vector<OwnerSite>>;

  static size_t written_owner(const CheckedInstance &caller, const Expression &call,
                              const CheckedOperation &operation, size_t role, std::optional<size_t> input) {
    if (role < operation.owner_arguments.size()) return operation.owner_arguments[role];
    if (!input || *input >= operation.arguments.size()) return null_target;
    const auto &actual = caller.operations.at(&operation.argument(call, *input));
    return actual.owners.size() == 1 ? *actual.owners.begin() : null_target;
  }

  static bool find_span_roots(const IncomingOwners &entries, OwnerSite site, std::set<OwnerSite> &active,
                             std::set<OwnerSite> &roots) {
    if (!site.second) {
      roots.insert(site);
      return true;
    }
    const auto found = entries.find(site);
    if (found == entries.end() || !active.insert(site).second) return false;
    const bool covered = std::ranges::all_of(found->second, [&](auto actual) {
      return find_span_roots(entries, actual, active, roots);
    });
    active.erase(site);
    return covered;
  }

  static bool receives_span(const IncomingOwners &entries, const std::set<OwnerSite> &roots,
                            OwnerSite site, std::map<OwnerSite, bool> &completed) {
    if (!site.second) return roots.contains(site);
    const auto [answer, fresh] = completed.try_emplace(site, false);
    if (!fresh) return answer->second;
    const auto found = entries.find(site);
    answer->second = found != entries.end() && std::ranges::all_of(found->second, [&](auto actual) {
      return receives_span(entries, roots, actual, completed);
    });
    return answer->second;
  }

  void prepare_callback_frames(const CheckedProgram &program, const std::set<size_t> &other_entries) {
    IncomingOwners entries;
    std::set<OwnerSite> demand;
    std::map<OwnerSite, std::set<size_t>> record_demands;
    for (const auto &caller : program.instances) {
      for (const auto &[expression, operation] : caller.operations) {
        if (operation.native_call) {
          for (size_t i = 0; i < operation.arguments.size(); ++i) {
            if (!operation.arguments[i].native_lexical_view) continue;
            const auto &actual = caller.operations.at(&operation.argument(*expression, i));
            if (actual.owners.size() != 1) continue;
            const OwnerSite site{caller.method, *actual.owners.begin()};
            demand.insert(site);
            if (actual.type.kind == Type::product)
              record_demands[site].insert(actual.type.identity);
          }
        }
        if (operation.callee) {
          const auto &target = program.instances.at(*operation.callee);
          const auto &definition = program.methods.at(target.method);
          if (other_entries.contains(*operation.callee) || !ordinary_scalar_procedure(program, target) ||
              definition.source->exporting || definition.source->c_linkage) continue;
          for (const auto &[owner, input] : target.frame.owners) {
            const auto role = null_target - 1 - owner;
            entries[{target.method, owner}].emplace_back(caller.method,
                written_owner(caller, *expression, operation, role, input));
          }
        }
        for (const auto &argument : operation.here_arguments) {
          const auto *body = std::get_if<CheckedOperation::SuppliedHere>(&argument);
          if (!body) continue;
          const auto &target = program.instances.at(body->instance);
          const auto &reception = *program.methods.at(target.method).scope_inputs->here_reception;
          // The managed native offer returns the sole outbound array. Its
          // received owner has the same origin as that prepared operand.
          if (operation.native_call && program.native_operations.at(*operation.native_call).returns_managed_array) {
            const auto &actual = caller.operations.at(&operation.argument(*expression, 1));
            entries[{target.method, null_target - 1}].emplace_back(caller.method, *actual.owners.begin());
          }
          for (size_t i = 0; i < body->owners.size(); ++i)
            entries[{target.method, null_target - 1 - (reception.owner_sources.size() + i)}].emplace_back(
                caller.method, body->owners[i]);
        }
      }
    }
    if (demand.empty()) return;
    std::set<OwnerSite> roots;
    for (const auto site : demand) {
      std::set<OwnerSite> active, selected;
      if (!find_span_roots(entries, site, active, selected)) continue;
      roots.insert(selected.begin(), selected.end());
      const auto records = record_demands.find(site);
      if (records == record_demands.end()) continue;
      for (const auto &root : selected) {
        auto &types = frames_[root.first].record_types;
        for (const auto record : records->second) {
          types.insert(record);
          for (const auto &field : program.schemas.at(record).fields)
            if (field.stores_target()) types.insert(field.type.identity);
        }
      }
    }
    for (const auto &[method, owner] : roots) {
      auto &frame = frames_[method];
      frame.owns_span = true;
      frame.callback_owners.insert(owner);
    }
    // An ordinary helper can use this convention when all its admitted
    // callers supply a span. Here activations forward their lexical origin.
    std::map<OwnerSite, bool> completed;
    for (const auto &[site, _] : entries)
      if (receives_span(entries, roots, site, completed))
        frames_[site.first].callback_owners.insert(site.second);
    for (const auto &body : program.instances) {
      const auto frame = frames_.find(body.method);
      if (frame == frames_.end()) continue;
      for (const auto &[expression, operation] : body.operations) {
        if (operation.type.kind == Type::array && operation.binding && operation.owners.size() == 1 &&
            frame->second.callback_owners.contains(*operation.owners.begin()))
          frame->second.callback_bindings.emplace(*operation.binding, *operation.owners.begin());
      }
      if (!frame->second.record_types.empty()) {
        Parents parents;
        for (const auto &[expression, operation] : body.operations)
          for (const auto &child : expression->children) parents.emplace(child.get(), expression);
        prepare_graph_records(program, body, parents, frame->second);
      }
    }
  }

  static bool scalar_loan_entry(const CheckedProgram &program, const CheckedInstance &target) {
    const auto &method = program.methods.at(target.method);
    const bool word_result = target.result.mode == ResultMode::borrowed_ref && target.result.type == Type::uint64;
    const bool value_function = method.source->kind == Form::Kind::function && !method.source->symbolic &&
        target.frame.owners.size() == 1 && target.result.mode == ResultMode::value && target.result.type &&
        (*target.result.type == Type::void_type || scalar_type(*target.result.type));
    return (method.source->ordinary_procedure() || word_result || value_function) && !method.scope_inputs &&
        !method.source->c_linkage && (!method.here_inputs() || method.here_word_loan()) &&
        !method.source->operation && (!target.result.borrowed() || word_result);
  }

  // A local handler has ordinary parameters before the supplier slots.
  // A here body has its selected receivers there instead. Both checks
  // below need the same correspondence between supplier and outline.
  template<class Visit>
  static void capture_inputs(const CheckedProgram &program, const CheckedOperation &operation, Visit visit) {
    if (operation.native_call) return;
    if (operation.installs_handler && operation.publishes_effect && !operation.arguments.empty()) {
      const auto &target = program.handler_plans.at(*operation.installs_handler).target;
      if (target.kind == ScopedHandlerTarget::frame) {
        const auto &handler = program.instances.at(target.id);
        const auto &scope = *program.methods.at(handler.method).scope_inputs;
        visit(handler, scope.named->explicit_parameters, operation.argument_sources.value());
      }
    }
    for (const auto &argument : operation.here_arguments) {
      const auto *body = std::get_if<CheckedOperation::SuppliedHere>(&argument);
      if (!body) continue;
      const auto &outline = program.instances.at(body->instance);
      const auto &scope = *program.methods.at(outline.method).scope_inputs;
      visit(outline, scope.here_reception->selected.size(), body->places);
    }
  }

  // Establish one incoming convention for each checked lexical role.
  // A forwarding edge needs the same proof all the way back to each
  // allocating activation. Other entries cannot supply it by accident.
  void prepare_scalar_frames(const CheckedProgram &program, const std::set<size_t> &other_entries) {
    IncomingOwners entries;
    std::map<OwnerSite, std::set<std::pair<size_t, size_t>>> locals;
    std::set<OwnerSite> unsupported, roots;
    // Declaration order places a local name before any copy of it.
    // The lending call may occur after either declaration.
    struct ScalarCopy {
      const Expression *site;
      std::set<size_t> sources;
      bool joined = false;
    };
    // A missing offset slot does not prove fixed storage. Keep explicit
    // local cells and the actual array construction until placement closes.
    struct LocalStorage {
      std::set<size_t> cells;
      std::set<size_t> installed;
      std::map<size_t, const Expression *> arrays;
    };
    std::map<size_t, LocalStorage> local_storage;
    std::map<size_t, std::map<size_t, ScalarCopy>> copies;
    std::map<size_t, std::vector<std::pair<size_t, size_t>>> receipts;
    for (const auto &caller : program.instances) {
      auto &storage = local_storage[caller.method];
      std::set<size_t> values, selected;
      bool needs_arrays = false, indexed = false;
      for (const auto &[expression, operation] : caller.operations) {
        // A field saved from an incoming product uses the same span
        // that already supplies the whole product. The role alone is
        // insufficient when another product in that role stays fixed.
        if (expression->kind == Kind::pointer && operation.binding && operation.view &&
            operation.type == Type::uint64 && !expression->children.empty()) {
          const auto &input = *expression->children.front();
          if (input.kind == Kind::field && caller.operations.at(&input).product_field) {
            const auto &base = caller.operations.at(input.children.front().get());
            const auto frame = frames_.find(caller.method);
            if (frame != frames_.end() && base.type.kind == Type::product && base.owners.size() == 1 &&
                frame->second.backs_record(*base.owners.begin(), base.type.identity))
              frame->second.scalar_bindings.emplace(*operation.binding, *base.owners.begin());
          }
        }
        if (expression->kind == Kind::case_expression && !expression->children.empty()) {
          const auto &subject = *expression->children.front();
          if (subject.kind == Kind::name && caller.operations.contains(&subject)) {
            const auto &source = caller.operations.at(&subject);
            if (source.binding && scalar_type(source.type) && source.view) {
              for (const auto &arm : std::span(expression->children).subspan(1)) {
                if (arm->case_bindings.empty() || !caller.operations.contains(arm.get()) ||
                    caller.operations.at(arm.get()).case_pattern.kind != CasePattern::Kind::present) continue;
                const auto &receiver = caller.operations.at(arm->case_bindings.front().get());
                if (receiver.binding && receiver.view)
                  copies[caller.method].emplace(*receiver.binding, ScalarCopy{expression, {*source.binding}});
              }
            }
          }
        }
        if (expression->kind == Kind::pointer && operation.binding && scalar_type(operation.type) &&
            caller.bindings.at(*operation.binding).target_owner == 0 && !expression->children.empty()) {
          const auto &input = *expression->children.front();
          if (input.kind == Kind::name && caller.operations.contains(&input)) {
            const auto &source = caller.operations.at(&input);
            if (source.binding) {
              copies[caller.method].emplace(*operation.binding, ScalarCopy{expression, {*source.binding}});
              selected.insert(*source.binding);
            }
          } else if (caller.operations.contains(&input)) {
            const auto &source = caller.operations.at(&input);
            if (source.scalar_selection_result(input.kind)) {
              if (source.selection_sources.empty())
                implementation_gap(input.at, "a lexical scalar selection without all supplying bindings");
              copies[caller.method].emplace(*operation.binding, ScalarCopy{&input, source.selection_sources, true});
              selected.insert(source.selection_sources.begin(), source.selection_sources.end());
            } else if (input.kind == Kind::field && !source.selection_sources.empty()) {
              copies[caller.method].emplace(*operation.binding, ScalarCopy{&input, source.selection_sources});
            } else if (input.kind == Kind::index && source.indexed_target && !source.callee &&
                       !source.argument_sources && !source.regional_storage && operation.view &&
                       input.children.front()->kind == Kind::name) {
              const auto &base = caller.operations.at(input.children.front().get());
              if (base.binding && base.type.kind == Type::array)
                copies[caller.method].emplace(*operation.binding, ScalarCopy{&input, {*base.binding}});
            }
            if (input.kind == Kind::make_object && input.initializer_block && source.type == Type::uint64 &&
                source.place && !source.extent_allocator && !source.regional_storage)
              values.insert(*operation.binding);
            if (source.callee && source.borrowed_result && !source.prepared_reference)
              receipts[program.instances.at(*source.callee).method].emplace_back(caller.method, *operation.binding);
          }
        }
        if (expression->kind == Kind::effect && operation.symbol &&
            program.symbols.at(*operation.symbol).word_reference() && !expression->children.empty()) {
          const auto &input = ungrouped_expression(*expression->children.front());
          if (input.kind == Kind::name && caller.operations.contains(&input)) {
            const auto &source = caller.operations.at(&input);
            if (source.binding) {
              selected.insert(*source.binding);
              storage.installed.insert(*source.binding);
            }
          }
        }
        if (expression->kind == Kind::rebind && scalar_type(operation.operand_type) &&
            operation.owners.size() == 1 && *operation.owners.begin() == 0) {
          const auto &replacement = ungrouped_expression(*expression->children.back());
          if (replacement.kind == Kind::name && caller.operations.contains(&replacement)) {
            const auto &source = caller.operations.at(&replacement);
            if (source.binding) selected.insert(*source.binding);
          }
        }
        if (expression->kind == Kind::pointer && operation.binding && operation.place &&
            !operation.view && scalar_type(operation.type) && !operation.extent_allocator &&
            caller.storage.at(*operation.place).scope == 0 &&
            !expression->children.empty() && caller.operations.contains(expression->children.front().get()) &&
            caller.operations.at(expression->children.front().get()).place != operation.place)
          values.insert(*operation.binding);
        if (expression->kind == Kind::make_object && operation.type.kind == Type::array &&
            operation.extent_allocator && operation.extent_allocator->kind == Allocator::lexical)
          needs_arrays = true;
        if (expression->kind == Kind::pointer && operation.binding && !expression->children.empty()) {
          const auto *init = expression->children.front().get();
          if (init->kind == Kind::make_object && caller.operations.contains(init)) {
            const auto &made = caller.operations.at(init);
            const auto &slot = caller.bindings.at(*operation.binding);
            if (made.type.kind == Type::array && made.extent_allocator &&
                made.extent_allocator->kind == Allocator::lexical && !made.managed_claim_dispatch &&
                !init->construction_reuser && made.readiness == PayloadReadiness::ready &&
                !slot.array_selection_slot && !slot.adaptive_array_target)
              storage.arrays.emplace(*operation.binding, init);
          }
        }
        // A replacement requires its own origin proof. Invalidate only
        // the fixed-origin evidence, leaving the placement unchanged.
        if (expression->kind == Kind::rebind && operation.operand_type.kind == Type::array &&
            operation.owners.size() == 1 && *operation.owners.begin() == 0) {
          const auto &slot = ungrouped_expression(*expression->children.front());
          // A construction field label has no destination binding.
          if (slot.kind == Kind::name && caller.operations.contains(&slot)) {
            const auto &target = caller.operations.at(&slot);
            if (target.binding) storage.arrays[*target.binding] = nullptr;
          }
        }
        if (expression->kind == Kind::index && operation.indexed_target && !operation.regional_storage)
          indexed = true;
      }
      storage.cells.insert(values.begin(), values.end());
      // One backing serves the local words and arrays. Confirm the array
      // layout once, including on a caller without any native entry.
      const auto previous = frames_.find(caller.method);
      bool ready = !needs_arrays || (previous != frames_.end() && previous->second.owns_span);
      LexicalSpanFrame arrays;
      if (!ready && previous == frames_.end() && (indexed || !values.empty())) {
        arrays.owns_span = true;
        ready = complete_frame(program, caller, arrays, nullptr);
        if (ready && !arrays.scalar_bindings.empty())
          frames_.emplace(caller.method, std::move(arrays));
      }
      if (ready) {
        roots.emplace(caller.method, 0);
        for (const auto source : selected) {
          if (!values.contains(source)) continue;
          auto &frame = frames_.try_emplace(caller.method, std::move(arrays)).first->second;
          frame.owns_span = true;
          frame.scalar_storage.insert(source);
          frame.scalar_bindings.emplace(source, 0);
        }
      }
      for (const auto &[expression, operation] : caller.operations) {
        // An outline forwarding a borrowed scalar depends on the supplying
        // activation. Establish that edge before choosing the receiver's
        // convention, including a call registered for later cleanup.
        const auto captures = [&](const CheckedInstance &target, size_t first, const auto &places) {
          for (size_t i = 0; i < places.size(); ++i) {
            const auto &source = caller.operations.at(places[i]);
            if (!source.binding || !scalar_type(source.type) || source.owners.size() != 1) continue;
            const auto &input = target.frame.inputs.at(first + i);
            if (input.regional_slot_owner || input.regional_loan_owner) continue;
            const auto &place = target.storage.at(input.place);
            const auto owner = *source.owners.begin();
            if (owner && caller.frame.owners.contains(owner))
              entries[{target.method, place.scope}].emplace_back(caller.method, owner);
          }
        };
        capture_inputs(program, operation, [&](const CheckedInstance &outline, size_t first, const auto &places) {
          captures(outline, first, places);
          for (const auto *site : outline.delayed_group_sites) {
            const auto &action = *outline.operations.at(site).delayed_supplier_defer;
            captures(program.instances.at(action.instance), 0, action.places);
          }
        });
        if (!operation.callee || other_entries.contains(*operation.callee)) continue;
        const auto &target = program.instances.at(*operation.callee);
        if (!scalar_loan_entry(program, target)) continue;
        for (size_t i = 0; i < target.frame.inputs.size(); ++i) {
          const auto &input = target.frame.inputs[i];
          const auto &place = target.storage.at(input.place);
          if (!scalar_type(place.type) || !target.frame.owners.contains(place.scope) ||
              input.mode == ArgumentMode::value || input.regional_loan_owner) continue;
          const OwnerSite role{target.method, place.scope};
          // A current word can have either lexical representation.
          // Keep this input out of the always-relative convention.
          if (i < operation.arguments.size() && operation.arguments[i].prepares_reference_owner &&
              !input.binding_slot && !input.regional_slot_owner && !input.adaptive_address_owner &&
              (input.mode == ArgumentMode::borrowed_read || input.mode == ArgumentMode::borrowed_ref) &&
              place.type == Type::uint64 && target.result.mode == ResultMode::value &&
              program.methods.at(target.method).source->kind == Form::Kind::function) {
            const auto &source = ungrouped_expression(operation.argument(*expression, i));
            const auto &actual = caller.operations.at(&source);
            if (source.kind == Kind::symbol && actual.symbol && program.symbols.at(*actual.symbol).word_reference())
              frames_[target.method].tagged_word_inputs.insert(place.binding);
          }
          if ((input.mode != ArgumentMode::borrowed_ref && input.mode != ArgumentMode::borrowed_read) ||
              input.binding_slot ||
              i >= operation.arguments.size() || operation.arguments[i].prepares_reference_owner) {
            unsupported.insert(role);
            continue;
          }
          const auto &source = operation.argument(*expression, i);
          const auto &actual = caller.operations.at(&source);
          if (source.kind == Kind::field && actual.product_field && actual.type == Type::uint64 &&
              actual.owners.size() == 1 && frames_.contains(caller.method) &&
              frames_.at(caller.method).backs_record(*actual.owners.begin(), actual.operand_type.identity)) {
            // The product proof covers this supplier, including forwarded
            // owners. Other inputs of this role still have to agree.
            entries.try_emplace(role);
            continue;
          }
          // A word selected under the caller's incoming role depends on
          // that entry just like a named argument. Each reached producer
          // must supply its position in the same convention at emission.
          if (actual.type == Type::uint64 && actual.scalar_selection_result(source.kind) &&
              caller.frame.owners.contains(*actual.owners.begin())) {
            entries[role].emplace_back(caller.method, *actual.owners.begin());
            continue;
          }
          if (source.kind != Kind::name || !actual.binding || actual.owners.size() != 1 || actual.nullable_view) {
            unsupported.insert(role);
            continue;
          }
          const auto owner = *actual.owners.begin();
          entries[role].emplace_back(caller.method, owner);
          if (owner == 0) {
            const auto frame = frames_.find(caller.method);
            // A copy takes its target from an earlier binding. Its own
            // offset slot is assigned after the incoming roles are known.
            auto origin = *actual.binding;
            if (const auto found = copies.find(caller.method); found != copies.end()) {
              const auto &sources = found->second;
              while (sources.contains(origin) && sources.at(origin).sources.size() == 1 &&
                     sources.at(origin).site->kind != Kind::index && sources.at(origin).site->kind != Kind::field)
                origin = *sources.at(origin).sources.begin();
            }
            if (frame != frames_.end() && frame->second.scalar_bindings.contains(origin)) continue;
            if (!ready || !values.contains(*actual.binding)) {
              unsupported.insert(role);
              continue;
            }
            if (needs_arrays && frame == frames_.end()) frames_.emplace(caller.method, std::move(arrays));
            locals[role].emplace(caller.method, *actual.binding);
          }
        }
      }
    }
    for (const auto &site : unsupported) entries.erase(site);
    std::map<OwnerSite, bool> completed;
    for (const auto &[site, edges] : entries) {
      if (!receives_span(entries, roots, site, completed)) continue;
      for (const auto &[method, binding] : locals[site]) {
        auto &frame = frames_[method];
        frame.owns_span = true;
        frame.scalar_storage.insert(binding);
        frame.scalar_bindings.emplace(binding, 0);
      }
      const auto &method = program.methods.at(site.first);
      const auto &target = program.instances.at(*method.instance);
      const auto role = null_target - 1 - site.second;
      if (target.result.mode == ResultMode::borrowed_ref && role < method.input_owners().size() &&
          target.result.owner == method.input_owners()[role].name) {
        frames_[site.first].scalar_result = site.second;
        for (const auto &[caller, binding] : receipts[site.first])
          frames_[caller].scalar_bindings.emplace(binding, 0);
      }
      for (size_t i = 0; i < target.bindings.size(); ++i) {
        const auto &binding = target.bindings[i];
        if (binding.target_owner == site.second && scalar_type(binding.type))
          frames_[site.first].scalar_bindings.emplace(i, site.second);
      }
    }
    for (const auto &[method, selections] : copies) {
      const auto frame = frames_.find(method);
      auto &storage = local_storage.at(method);
      const auto *placement = frame == frames_.end() ? nullptr : &frame->second;
      const auto &operations = program.instances.at(*program.methods.at(method).instance).operations;
      for (const auto &[slot, copy] : selections) {
        if (placement && placement->scalar_bindings.contains(slot)) continue;
        std::optional<size_t> role;
        size_t fixed = 0;
        for (const auto source : copy.sources) {
          if (placement && placement->scalar_bindings.contains(source)) {
            const auto target = placement->scalar_bindings.at(source);
            if (role && *role != target)
              implementation_gap(copy.site->at, "a join of different scalar backings");
            role = target;
          } else if (storage.cells.contains(source)) {
            ++fixed;
          } else if (auto it = storage.arrays.find(source); it != storage.arrays.end() && it->second &&
                     array_allocation(placement, *it->second, operations.at(it->second)) == ArrayAllocation::extent) {
            ++fixed;
          } else if (copy.joined) {
            implementation_gap(copy.site->at, "a lexical selection without a proved placement");
          }
        }
        if (role && fixed)
          implementation_gap(copy.site->at, "a join of fixed and backed scalars");
        if (role) frame->second.scalar_bindings.emplace(slot, *role);
        else if (fixed) storage.cells.insert(slot);
      }
    }
    // Each literal has its own outline. The supplying method precedes
    // that outline, including when a capture is forwarded to another one.
    for (const auto &caller : program.instances) {
      const auto frame = frames_.find(caller.method);
      const auto &storage = local_storage.at(caller.method);
      for (const auto &[expression, operation] : caller.operations) {
        // A full scope can install a word lent by its supplying activation.
        // Preserve the actual storage proof on that input only.
        if (operation.callee && !operation.native_call) {
          const auto &target = program.instances.at(*operation.callee);
          const auto &method = program.methods.at(target.method);
          if (method.scope_inputs && method.scope_inputs->named &&
              method.source->implicit_scope && !local_storage.at(target.method).installed.empty()) {
            for (size_t i = method.scope_inputs->named->explicit_parameters;
                 i < target.frame.inputs.size() && i < operation.argument_count(*expression); ++i) {
              const auto &input = target.frame.inputs[i];
              const auto &place = target.storage.at(input.place);
              if (input.binding_slot || input.regional_slot_owner || input.regional_loan_owner ||
                  !local_storage.at(target.method).installed.contains(place.binding)) continue;
              const auto &source = caller.operations.at(&operation.argument(*expression, i));
              if (!source.binding || source.type != Type::uint64) continue;
              if (frame != frames_.end() && frame->second.scalar_bindings.contains(*source.binding))
                frames_[target.method].scalar_bindings.emplace(place.binding, place.scope);
              else if (storage.cells.contains(*source.binding))
                frames_[target.method].fixed_word_inputs.insert(place.binding);
            }
          }
        }
        if (frame == frames_.end() || frame->second.scalar_bindings.empty()) continue;
        capture_inputs(program, operation, [&](const CheckedInstance &target, size_t first, const auto &places) {
          for (size_t i = 0; i < places.size(); ++i) {
            const auto &source = caller.operations.at(places[i]);
            if (!source.binding || !frame->second.scalar_bindings.contains(*source.binding)) continue;
            const auto &input = target.frame.inputs.at(first + i);
            if (input.regional_slot_owner || input.regional_loan_owner) continue;
            const auto &place = target.storage.at(input.place);
            frames_[target.method].scalar_bindings.emplace(place.binding, place.scope);
          }
        });
      }
    }
  }

  void prepare_record_call_frames(const CheckedProgram &program, const std::set<size_t> &other_entries) {
    IncomingOwners entries;
    std::map<OwnerSite, std::set<size_t>> loans;
    std::map<size_t, std::set<OwnerSite>> demands, unsupported;
    std::map<size_t, IncomingOwners> connected;
    std::map<size_t, std::set<size_t>> constructions;
    for (const auto &caller : program.instances) {
      const auto demand_field = [&](const Expression &input, bool admitted) {
        if (input.kind != Kind::field || !caller.operations.contains(&input)) return;
        const auto &field = caller.operations.at(&input);
        if (!field.product_field || field.type != Type::uint64 || !field.view) return;
        const auto &parent = caller.operations.at(input.children.front().get());
        if (parent.type.kind != Type::product || !parent.view || parent.owners.size() != 1) return;
        const auto &schema = program.schemas.at(parent.type.identity);
        if (schema.bits && !schema.application && std::ranges::all_of(schema.fields,
            [](const auto &member) { return scalar_type(member.type); }))
          (admitted ? demands : unsupported)[parent.type.identity].emplace(caller.method, *parent.owners.begin());
      };
      for (const auto &[expression, operation] : caller.operations) {
        if (expression->kind == Kind::make_object && local_record(operation) && expression->initializer_block)
          constructions[caller.method].insert(operation.type.identity);
        if (expression->kind == Kind::pointer && operation.binding && operation.view &&
            scalar_type(operation.type) && !expression->children.empty())
          demand_field(*expression->children.front(), true);
        if (!operation.callee) continue;
        const auto &target = program.instances.at(*operation.callee);
        const bool admitted = !other_entries.contains(*operation.callee) && scalar_loan_entry(program, target);
        for (size_t i = 0; i < operation.arguments.size(); ++i)
          if (operation.arguments[i].mode == ArgumentMode::borrowed_ref ||
              operation.arguments[i].mode == ArgumentMode::borrowed_read)
            demand_field(operation.argument(*expression, i), admitted);
        if (other_entries.contains(*operation.callee)) continue;
        for (const auto &input : target.frame.inputs) {
          if (!input.lexical_record_owner) continue;
          const auto owner = *input.lexical_record_owner;
          const OwnerSite site{target.method, owner};
          const OwnerSite actual{caller.method, written_owner(caller, *expression, operation,
              null_target - 1 - owner, target.frame.owners.at(owner))};
          const auto type = target.storage.at(input.place).type.identity;
          entries[site].push_back(actual);
          loans[site].insert(type);
          connected[type][site].push_back(actual);
          connected[type][actual].push_back(site);
        }
      }
    }
    // A receiver has one convention across all its supplying paths.
    // A root also keeps the same placement when it supplies two receivers.
    // Try each connected set privately. A failed array or record plan
    // must neither publish partial placements nor clear an existing one.
    for (const auto &[type, sites] : demands) {
      std::set<OwnerSite> visited;
      const auto &edges = connected[type];
      for (const auto site : sites) {
        if (visited.contains(site)) continue;
        std::vector<OwnerSite> pending{site};
        std::set<size_t> suppliers;
        bool closed = true;
        while (!pending.empty()) {
          const auto current = pending.back();
          pending.pop_back();
          if (!visited.insert(current).second) continue;
          if (unsupported[type].contains(current)) closed = false;
          if (!current.second) {
            suppliers.insert(current.first);
          } else if (!loans.contains(current) || !loans.at(current).contains(type)) {
            closed = false;
          }
          if (const auto next = edges.find(current); next != edges.end())
            pending.insert(pending.end(), next->second.begin(), next->second.end());
        }
        if (!closed || suppliers.empty()) continue;
        std::map<size_t, LexicalSpanFrame> proposed;
        for (const auto method : suppliers) {
          const auto placed = frames_.find(method);
          if (placed != frames_.end() && placed->second.backs_record(0, type)) continue;
          if (!constructions[method].contains(type)) { closed = false; break; }
          const auto &caller = program.instances.at(*program.methods.at(method).instance);
          auto &frame = proposed[method];
          if (placed != frames_.end()) frame = placed->second;
          frame.owns_span = true;
          frame.record_types.insert(type);
          if (!complete_frame(program, caller, frame, nullptr) || frame.unrepresented_record_use) {
            closed = false;
            break;
          }
        }
        if (closed)
          for (auto &[method, frame] : proposed) frames_.insert_or_assign(method, std::move(frame));
      }
    }
    // This convention shares the completed backing decision. A record that
    // stays in direct storage keeps the ordinary direct-argument convention.
    for (const auto &[site, types] : loans) {
      std::set<OwnerSite> active, roots;
      if (!find_span_roots(entries, site, active, roots)) continue;
      for (const auto type : types)
        if (std::ranges::all_of(roots, [&](auto root) {
          const auto frame = frames_.find(root.first);
          return frame != frames_.end() && frame->second.backs_record(root.second, type);
        }))
          frames_[site.first].incoming_records[site.second].insert(type);
    }
    for (const auto &body : program.instances) {
      const auto frame = frames_.find(body.method);
      if (frame == frames_.end() || frame->second.incoming_records.empty()) continue;
      for (const auto &[expression, operation] : body.operations) {
        if (operation.type.kind != Type::product || !operation.binding || operation.owners.size() != 1) continue;
        const auto owner = *operation.owners.begin();
        if (owner != 0 && frame->second.backs_record(owner, operation.type.identity))
          frame->second.record_bindings.insert(*operation.binding);
      }
      for (const auto &input : body.frame.inputs) {
        if (!input.lexical_record_owner) continue;
        const auto &place = body.storage.at(input.place);
        const auto owner = *input.lexical_record_owner;
        if (frame->second.backs_record(owner, place.type.identity))
          frame->second.callback_bindings.emplace(place.binding, owner);
      }
    }
  }

public:
  void prepare(const CheckedProgram &program) {
    std::map<size_t, size_t> callers;
    std::set<size_t> other_entries;
    std::set<size_t> local_span_entries;
    for (const auto &entry : program.native_entries)
      local_span_entries.insert(*program.methods.at(entry.method).instance);
    for (const auto &instance : program.instances) {
      for (const auto &[expression, operation] : instance.operations) {
        if (operation.callee) {
          const auto callee = *operation.callee;
          ++callers[callee];
          const auto &method = program.methods.at(program.instances.at(callee).method);
          if (expression->kind == Kind::value_call && method.source->implicit_scope &&
              !method.source->case_scan_scope && method.scope_inputs && method.scope_inputs->named &&
              !method.here_inputs() && !method.delayed_defer)
            local_span_entries.insert(callee);
        }
        if (operation.function_value_entry) other_entries.insert(*operation.function_value_entry);
        if (operation.invokes_handler)
          for (const auto &arm : operation.invokes_handler->arms) other_entries.insert(arm.callee);
      }
    }
    prepare_callback_frames(program, other_entries);
    for (const auto caller : local_span_entries) {
      const auto &body = program.instances.at(caller);
      const auto &entry = program.methods.at(body.method);
      const bool scalar_scope = entry.source->implicit_scope && body.result.mode == ResultMode::value &&
          body.result.type && scalar_type(*body.result.type);
      if ((!scalar_scope && !ordinary_scalar_procedure(program, body)) || frames_.contains(body.method)) continue;
      for (const auto &[expression, operation] : body.operations) {
        if (!operation.callee || expression->kind != Kind::call || expression->has_here_body()) continue;
        const auto callee = *operation.callee;
        const auto &nested = program.instances.at(callee);
        const auto &method = program.methods.at(nested.method);
        if (callee == caller || callers.at(callee) != 1 || other_entries.contains(callee) ||
            !ordinary_scalar_procedure(program, nested) || method.source->exporting || method.source->c_linkage ||
            frames_.contains(nested.method) || !nested.allocator_roles ||
            nested.frame.owners.size() != 1 || nested.allocator_roles->size() != 1)
          continue;
        const auto owner = nested.frame.owners.begin()->first;
        const auto role = *nested.allocator_roles->begin();
        if ((!operation.owner_arguments.empty() && operation.owner_arguments != std::vector<size_t>{0}) ||
            !operation.allocator_arguments || !operation.allocator_arguments->contains(role) ||
            operation.allocator_arguments->at(role).kind != Allocator::lexical ||
            operation.arguments.size() != nested.frame.inputs.size())
          continue;
        LexicalSpanFrame inner, outer;
        const Expression *actual = nullptr;
        inner.incoming_owner = owner;
        outer.owns_span = true;
        for (size_t i = 0; i < nested.frame.inputs.size(); ++i) {
          const auto &formal = nested.frame.inputs[i];
          const auto &place = nested.storage.at(formal.place);
          if (place.type.kind != Type::array) continue;
          if (actual || (formal.mode != ArgumentMode::borrowed_read && formal.mode != ArgumentMode::borrowed_ref) ||
              formal.binding_slot ||
              nested.frame.owners.at(owner) != i || operation.arguments.at(i).binding_slot ||
              operation.arguments.at(i).prepares_reference_owner) {
            actual = nullptr;
            break;
          }
          inner.array_bindings.emplace(place.binding, owner);
          actual = &operation.argument(*expression, i);
        }
        if (!actual || actual->kind != Kind::name || !body.operations.contains(actual) ||
            !body.operations.at(actual).binding || body.operations.at(actual).owners != std::set<size_t>{0} ||
            std::ranges::none_of(expression->children, [&](const auto &child) { return child.get() == actual; }) ||
            !complete_frame(program, body, outer, actual) ||
            !outer.array_bindings.contains(*body.operations.at(actual).binding) ||
            !complete_frame(program, nested, inner, nullptr))
          continue;
        frames_.emplace(body.method, std::move(outer));
        frames_.emplace(nested.method, std::move(inner));
        break;
      }
    }
    prepare_record_call_frames(program, other_entries);
    prepare_scalar_frames(program, other_entries);
  }

  const LexicalSpanFrame *frame(size_t method) const {
    const auto found = frames_.find(method);
    return found == frames_.end() ? nullptr : &found->second;
  }
};

}  // namespace cod::language
