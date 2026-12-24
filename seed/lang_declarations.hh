//===--- lang_declarations.hh - CoD module declaration binding -----===//
#pragma once

#include "lang_checked_program.hh"
#include "lang_scalar_operations.hh"
#include "lang_schema_binding.hh"
#include "lang_modules.hh"
#include "lang_nominal_layouts.hh"
#include "native/provider_names.h"

#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <memory>
#include <tuple>
#include <type_traits>
#include <variant>

namespace cod::language {

namespace seed { class BodyExtraction; }

enum class HostedSelection { arguments, exit };

class ModuleBinder {

  CheckedProgram program_;
  mutable NominalDefaults nominal_defaults_;
  mutable std::set<const Form *> active_nominal_defaults_;
  using TypeSynonymTargets = std::map<std::string_view, const Form *>;
  TypeSynonymTargets synonym_targets_;
  seed::NominalLayouts::Members members_;
  seed::NominalLayouts nominal_layouts_{program_, members_};
  std::vector<WarningDiagnostic> warnings_;

  Type exception_type(size_t category) const { return program_.exception_type(category); }
  std::set<size_t> exception_possibilities(const Type &type) const {
    if (type.kind != Type::exception) return {};
    if (concrete_failure(type.identity)) {
      if (type.identity < program_.exception_types.size()) return {type.identity};
      return {};
    }
    std::set<size_t> result;
    for (size_t category = 1; category < program_.exception_types.size(); ++category)
      if (matches_failure(program_.exception_types, category, type.identity)) result.insert(category);
    return result;
  }

  // Local references are unique within this translation only. Each declaration
  // occurrence keeps its own handle even at identical offsets in two inputs.
  mutable std::uint64_t next_local_ = 0;
  struct ModuleNames {
    DeclarationUuid package;
    std::string filename;
    mutable std::map<std::pair<size_t, DeclarationRole>, DeclarationUuid> local_ids;
    using ReceiverType = std::pair<Type::Kind, size_t>;
    using ReceiverMembers = std::map<std::string, size_t>;
    std::map<std::string, size_t> callables;
    // Head selection carries a view but introduces no bare operation.
    std::map<std::string, size_t> knowhow_heads;
    std::set<std::string> imported_heads;
    // The head always retains its family. Only a unique public operation
    // also supplies a short selection from this module.
    std::map<const Form *, size_t> declared_operations;
    std::set<std::string> ambiguous_operations;
    std::map<ReceiverType, ReceiverMembers> receiver_members, public_receiver_members;
    std::set<size_t> string_parents;
    std::optional<size_t> text_member(Type::Kind receiver, const std::string &name) const {
      if (const auto view = receiver_members.find({receiver, 0}); view != receiver_members.end())
        if (const auto found = view->second.find(name); found != view->second.end()) return found->second;
      return {};
    }
    std::map<std::string, size_t> native_operations;
    std::map<std::string, cod_lang_export_kind> intrinsic_operations;
    std::map<std::string, HostedSelection> host_selections;
    std::set<std::string> workspace_limit_selections;
    std::map<size_t, size_t> imports;
    std::set<std::string> imported_aliases;
    std::map<size_t, std::map<std::string, Location>> extensions;
    std::map<std::string, size_t> symbols;
    std::map<size_t, size_t> families;
    struct SelectedSymbol {
      std::optional<size_t> family;
      bool grants_extension = false;
      bool identity_only = true;
    };
    std::map<std::string, SelectedSymbol> selected_symbols;
    std::set<std::string> selected_callables, values;
    std::map<std::string, Type> types;
    std::map<std::string, EnumValue> enum_members;
    std::map<std::string, VisibleSumConstructor> constructors;
    using SumInitializers = std::map<size_t, std::vector<size_t>>;
    std::map<size_t, SumInitializers> sum_initializers;
    std::map<size_t, std::set<size_t>> generic_sum_initializers;
    bool binds_other_than_enum_member(const std::string &name) const {
      return knowhow_heads.contains(name) || callables.contains(name) || native_operations.contains(name) || symbols.contains(name) ||
          values.contains(name) || types.contains(name) || intrinsic_operations.contains(name) ||
          host_selections.contains(name) || workspace_limit_selections.contains(name);
    }
    struct Resource {
      enum class Kind { symbol, callable, knowhow, type, native_operation } kind;
      size_t symbol = 0;
      std::optional<size_t> family;
      Type type;
      std::optional<size_t> native_operation = {};
      SumInitializers sum_initializers = {};
      std::set<size_t> generic_sum_initializers = {};
      ReceiverMembers receiver_members = {};
      std::set<size_t> string_parents = {};
      DeclarationUuid uuid;
      bool operator==(const Resource &) const = default;
    };
    struct SelectedMember {
      Token spelling;
      size_t ordinal;
    };
    struct DefaultSelection {
      std::string name;
      std::vector<SelectedMember> members;
    };
    std::map<std::string, Resource> exports;
    std::vector<std::string> public_order;
    std::vector<DefaultSelection> defaults;
    struct NumericDefault {
      size_t after;
      std::vector<Type> choices;
    };
    std::vector<NumericDefault> numeric_defaults;
    std::vector<size_t> managed_claims;
    bool publication_ready = false;
  };
  std::vector<ModuleNames> modules_;
  std::map<size_t, size_t> shallow_array_spares_;
  // The original free family owns the non-executable requirement. Implementing
  // views share its origin, never its mutable method list.
  struct KnowhowRequirement {
    const Form *operation;
    size_t arity;
    std::vector<size_t> input_binders;
    Type result;
    DeclarationUuid uuid;
  };
  std::map<size_t, KnowhowRequirement> knowhow_requirements_;

  mutable size_t module_ = 0;
  struct ModuleLookup {
    size_t &current;
    size_t previous;
    ModuleLookup(size_t &current, size_t selected) : current(current), previous(current) { current = selected; }
    ~ModuleLookup() { current = previous; }
    ModuleLookup(const ModuleLookup &) = delete;
    ModuleLookup &operator=(const ModuleLookup &) = delete;
  };
  ModuleNames &module_names() { return modules_.at(module_); }
  const ModuleNames &module_names() const { return modules_.at(module_); }
  struct Interpretation { size_t parent, receiver; };
  std::vector<Interpretation> interpretations_{{0, 0}};
  std::map<std::pair<size_t, size_t>, size_t> interpretation_ids_;

  std::map<std::tuple<size_t, size_t, size_t>, size_t> adapted_methods_;

  static constexpr size_t instance_limit = 4096;

  using Substitutions = std::vector<std::optional<Type>>;

  static bool variadic(const CheckedMethod &method) {
    return !method.input_parameters().empty() && method.input_parameters().back().variadic;
  }

  // The string library declares a private piece writer with concrete
  // loans and a bounded alternative. Bootstrap reads but never calls it.
  static bool unary_loan_procedure(const CheckedMethod &method) {
    const auto &form = *method.source;
    if (form.kind != Form::Kind::procedure || !form.body || form.symbolic || form.named_receiver ||
        form.c_linkage || !method.operation.empty() || !method.here.empty() ||
        method.result.type != Type::void_type || method.parameters.size() != 1 ||
        method.input_owners().size() != 1 || !method.input_owners().front().read_only ||
        !method.slice_parameters.empty() || !method.throws_types.empty() || !method.throws_categories.empty())
      return false;
    const auto &input = method.input_parameters().front();
    return argument_mode(input) == ArgumentMode::borrowed_ref && input.read_only && !input.variadic &&
        !input.selects_caller_place() && input.owner == method.input_owners().front().name &&
        !input.default_initializer && !input.automatic_conversion && !input.raw_target &&
        (method.type_parameters.empty() ||
         (method.type_parameters.size() == 1 && method.type_bounds.size() == 1 &&
          method.type_bounds.front().second.kind == Type::abstract_type && binder(method, input.type) == 0));
  }

  void check_family_member(std::span<const size_t> members, const CheckedMethod &addition,
                                    const Location &at) const {
    if (!members.empty() && (addition.source->owned_callable || program_.methods[members.front()].source->owned_callable))
      fail(at, "a functor introduces one nominal declaration");
    if (!variadic(addition)) return;
    for (const auto member : members) {
      const auto &existing = program_.methods[member];
      if (existing.definition != addition.definition && variadic(existing))
        fail(at, "two distinct variadic methods in one callable family; conflicts with " +
            location_text(existing.source->at));
    }
  }
  static bool accepts_arity(const CheckedMethod &method, size_t count) {
    return variadic(method) ? count + 1 >= method.parameters.size() : count == method.parameters.size();
  }
  static size_t parameter_index(const CheckedMethod &method, size_t argument) {
    return variadic(method) ? std::min(argument, method.parameters.size() - 1) : argument;
  }
  static const Parameter &parameter_at(const CheckedMethod &method, size_t argument) {
    return method.input_parameters()[parameter_index(method, argument)];
  }

  static bool same_access(const CheckedMethod &a, const CheckedMethod &b) {
    for (size_t i = 0; i < a.parameters.size(); ++i)
      if (a.input_parameters()[i].read_only != b.input_parameters()[i].read_only) return false;
    return true;
  }

  static bool same_owner(const CheckedMethod &method, size_t a, size_t b) {
    const auto &owner = parameter_at(method, a).owner;
    return !owner.empty() && owner == parameter_at(method, b).owner;
  }
  static bool implies_owners(const CheckedMethod &narrow, const CheckedMethod &broad) {
    for (size_t i = 0; i < narrow.parameters.size(); ++i) for (size_t j = 0; j < i; ++j)
      if (same_owner(broad, i, j) && !same_owner(narrow, i, j)) return false;
    return true;
  }

  std::optional<EnumValue> enum_member(const Type &type, const std::string &name) const {
    return cod::language::enum_member(program_, type, name);
  }

  static std::optional<size_t> symbol_family(const ModuleNames &names, const std::string &name) {
    if (const auto selected = names.selected_symbols.find(name); selected != names.selected_symbols.end())
      return selected->second.family;
    if (const auto symbol = names.symbols.find(name); symbol != names.symbols.end())
      if (const auto family = names.families.find(symbol->second); family != names.families.end())
        return family->second;
    return {};
  }

  void check_symbol_binding_name(const std::string &name, const Location &at) const {
    const auto symbol = module_names().symbols.find(name);
    if (symbol == module_names().symbols.end()) return;
    const auto &defining = program_.symbols.at(symbol->second);
    std::string message = "declaration conflicts with protected symbol name '" + name + "'";
    if (defining.declaration)
      message += " (canonical " + defining.declaration->filename() + "::@" + defining.name +
          ", defined at " + location_text(*defining.declaration) + ")";
    else if (defining.intrinsic_print)
      message += " (canonical " COD_LANG_IO_MODULE "::@" + defining.name + ")";
    fail(at, std::move(message));
  }

  static bool ordinary_callable_type(const Type &type) {
    if (type.kind != Type::procedure) return true;
    return type.pure_callable && type.target && ordinary_callable_type(*type.target) &&
        std::ranges::all_of(type.parameters, ordinary_callable_type);
  }
  static void require_ordinary_callable_type(const Type &type, const Location &at) {
    if (!ordinary_callable_type(type)) fail(at, "procedure signatures cannot occupy ordinary value or reference storage");
  }

  static bool caller_bindings(const CheckedMethod &method) {
    return method.operation == "<=>";
  }

  bool named_receiver_type(const Type &type) const {
    return text_type(type) || type == Type::uint32 || type == Type::uint64 ||
           type.kind == Type::lexical_record || type.kind == Type::product_template || type.kind == Type::product;
  }

  // Publication must carry the same selected .iter() that a local
  // named array supplies, including across a second type selection.
  bool publishes_receiver_members(const Type &type) const {
    return named_receiver_type(type) ||
           (type.kind == Type::array && program_.arrays.at(type.identity).applied_parent);
  }

  Type bind_view_type(const Type &name, Type view, const CheckedMethod &method, const Location &at) const {
    const auto &shape = program_.views.at(view.identity);
    const auto &definition = *shape.source;
    const auto &positions = definition.view_owner_positions;
    if (name.parameters.size() != definition.type_parameters.size() + positions.size())
      fail(at, "wrong number of type and owner arguments for lexical record '" + name.name + "'");
    const auto &owners = method.input_owners();
    size_t next_owner = 0;
    for (size_t ordinal = 0; ordinal < name.parameters.size(); ++ordinal) {
      const auto &argument = name.parameters[ordinal];
      if (next_owner < positions.size() && ordinal == positions[next_owner]) {
        const auto owner = std::ranges::find(owners, argument.name, &OwnerParameter::name);
        if (argument.kind != Type::named || argument.target || !argument.parameters.empty() ||
            argument.element_mode != ElementMode::unspecified || owner == owners.end())
          fail(at, "lexical record '" + name.name + "' requires an in-scope owner at argument " +
              std::to_string(ordinal + 1));
        view.owners.push_back(static_cast<size_t>(owner - owners.begin()));
        ++next_owner;
      } else {
        auto type = resolve_type(argument, &method);
        if ((type.kind == Type::named && !binder(method, type)) || type.element_mode != ElementMode::unspecified)
          fail(at, "lexical record '" + name.name + "' requires a type at argument " + std::to_string(ordinal + 1));
        view.parameters.push_back(std::move(type));
      }
    }
    for (const auto &component : shape.components) {
      if (component.type.kind != Type::parameter) continue;
      const auto &actual = view.parameters.at(component.type.identity);
      if (actual.kind == Type::lexical_record)
        fail(at, "a lexical record is not a component payload or target");
      if (!component.owner && !binder(method, actual) && !nominal_application(actual) && !program_.bits_payload(actual))
        fail(at, "value component '" + component.source->name + "' needs a fixed-size bits argument");
    }
    return view;
  }

  Type resolve_type(Type type, const CheckedMethod *method = nullptr) const {
    const ModuleLookup lookup(module_, method ? method->module : module_);
    if (method && binder(*method, type)) return type;
    if (type.kind == Type::named && !type.target) {
      if (const auto found = module_names().types.find(type.name); found != module_names().types.end()) {
        const bool placement_only = found->second.kind == Type::product_template &&
            program_.type_family(found->second).type_parameters.empty();
        if (type.parameters.empty() && !placement_only) return apply_element_mode(found->second, type.element_mode);
        if (nominal_template(found->second)) {
          auto application = found->second;
          application.kind = application_kind(application.kind);
          for (auto &argument : type.parameters)
            application.parameters.push_back(resolve_type(std::move(argument), method));
          complete_nominal_arguments(application, program_.type_family(found->second));
          return apply_element_mode(std::move(application), type.element_mode);
        }
      }
    }
    if (type.kind == Type::procedure) {
      for (auto &parameter : type.parameters) parameter = resolve_type(std::move(parameter), method);
      // Throws declarations are resolved independently of argument inference.
      for (auto &failure : type.throws_types) failure = resolve_type(std::move(failure), method);
      if (type.target) type.target = std::make_shared<Type>(resolve_type(*type.target, method));
      // Independent results have a passing mode, not a target-access qualifier.
      if (type.value_result &&
          type.const_views.size() > type.parameters.size()) {
        type.const_views.back() = false;
        if (std::none_of(type.const_views.begin(), type.const_views.end(), [](bool value) { return value; })) type.const_views.clear();
      }
    }
    return type;
  }

  static std::optional<size_t> binder(const CheckedMethod &method, const Type &type) {
    if (type.kind != Type::named || !type.parameters.empty() || type.target) return {};
    for (size_t i = 0; i < method.type_parameters.size(); ++i)
      if (method.type_parameters[i] == type.name) return i;
    return {};
  }

  void signature_type(const CheckedMethod &method, const Type &type, const Location &at, bool result = false,
                      bool borrowed_target = false) const {
    reject_c_type_payload(type, at);
    if (owning_exception(type)) {
      if (!result && borrowed_target && materialized_exception(type)) return;
      implementation_gap(at, "owned exception arguments and results require an owner-aware signature");
    }
    if (bits_type(type) || binder(method, type) || (result && (type == Type::void_type || type == Type::never))) return;
    if (!result && !method.source->c_linkage && !borrowed_target && program_.selector_abstraction(type)) return;
    if (borrowed_target && !method.source->c_linkage) {
      if (type.kind == Type::raw_extent || (result && type.kind == Type::array)) return;
      if (result && type.kind == Type::array_application && method.result.owner == "static" &&
          &program_.type_family(type) == &intrinsic_array_family()) return;
    }
    if (borrowed_target && (type.kind == Type::product ||
                            (nominal_application(type) && (!result || type.kind != Type::array_application)) || text_type(type) ||
                            (!result && (type.kind == Type::array || type.kind == Type::sum ||
                                         type.kind == Type::abstract_type)))) return;
    if (type.kind == Type::array)
      implementation_gap(at, "array parameter or result of type '" + type_name(type) + "'");
    if (type.kind == Type::procedure && type.target) {
      if (type.variadic || !type.capture_owners.empty() || !type.capture_regions.empty() ||
          (type.owners.empty() && std::any_of(type.nullable_views.begin(), type.nullable_views.end(), [](bool v) { return v; })))
        implementation_gap(at, "callable view captures, owners or nullable passing modes");
      const bool independent_procedure = !type.pure_callable && type.owners.empty() && type.argument_modes.empty();
      for (const auto &parameter : type.parameters) {
        if (independent_procedure && program_.bits_payload(parameter)) continue;
        signature_type(method, parameter, at);
      }
      if (!(independent_procedure && type.value_result && program_.bits_payload(*type.target)))
        signature_type(method, *type.target, at, true);
      if (type.owners.empty() && !type.value_result)
        implementation_gap(at, "callable result mode without an owner or explicit generic value contract");
      for (const auto &failure : type.throws_types)
        if (failure.kind != Type::exception) fail(at, "callable view throws require selected exception types");
      return;
    }
    implementation_gap(at, "non-scalar signature type '" + type_name(type) + "'");
  }
  CheckedHereContract here_contract(const CheckedMethod &receiver, const Parameter &formal) const {
    const auto &source = *formal.here;
    const auto owner_role = [&](const std::string &name, const Location &at) -> std::optional<size_t> {
      if (name.empty()) return {};
      if (name == "here") return 0;
      const auto &owners = receiver.input_owners();
      const auto found = std::ranges::find(owners, name, &OwnerParameter::name);
      if (found == owners.end()) fail(at, "unknown here contract owner '" + name + "'");
      return std::distance(owners.begin(), found) + 1;
    };
    const auto components = [&](std::span<const Parameter> fields, bool labelled) {
      std::vector<CheckedHereContract::Component> result;
      std::set<std::string> names;
      for (const auto &field : fields) {
        if (field.here || field.variadic || field.automatic_conversion)
          implementation_gap(field.at, "nested here formals, packs or conversions in here contracts");
        if (!field.name.empty() && !names.insert(field.name).second)
          fail(field.at, "duplicate here input name '" + field.name + "'");
        const auto type = resolve_type(field.type, &receiver);
        require_ordinary_callable_type(type, field.at);
        const auto mode = argument_mode(field);
        const bool array_ref = type.kind == Type::array && mode == ArgumentMode::borrowed_ref &&
            (field.read_only || indexed_product(program_.arrays.at(type.identity).element, field.at));
        const bool bits_view = program_.bits_payload(type) &&
            (mode == ArgumentMode::borrowed_ref || mode == ArgumentMode::borrowed_ptr);
        const bool text_view = text_type(type) && field.read_only && mode == ArgumentMode::borrowed_ref;
        const bool lexical_product = field.owner == "here" && type.kind == Type::product &&
            (mode == ArgumentMode::borrowed_ref || mode == ArgumentMode::borrowed_ptr);
        const bool bits_value = mode == ArgumentMode::value && inline_aggregate_type(type) && program_.bits_payload(type);
        if (!bits_value)
          signature_type(receiver, type, field.at, false, array_ref || bits_view || text_view || lexical_product);
        result.push_back({labelled ? field.name : std::string{}, type, mode,
                          owner_role(field.owner, field.at), field.read_only});
      }
      if (labelled) std::ranges::sort(result, {}, &CheckedHereContract::Component::label);
      return result;
    };
    CheckedHereContract contract;
    const auto ordinary = std::ranges::find_if(source.parameters, [](const auto &parameter) { return !parameter.here; });
    std::set<std::string> names;
    for (auto parameter = source.parameters.begin(); parameter != ordinary; ++parameter) {
      if (!names.insert(parameter->name).second) fail(parameter->at, "duplicate here input name '" + parameter->name + "'");
      contract.here.push_back(here_contract(receiver, *parameter));
    }
    const auto remaining = std::span<const Parameter>(source.parameters).subspan(std::distance(source.parameters.begin(), ordinary));
    contract.inputs = components(remaining, source.labelled);
    for (const auto &parameter : remaining)
      if (names.contains(parameter.name)) fail(parameter.at, "duplicate here input name '" + parameter.name + "'");
    contract.labelled = source.labelled;
    if (source.feedback_fields) contract.feedback = components(*source.feedback_fields, true);
    else {
      contract.result.type = resolve_type(source.result, &receiver);
      require_ordinary_callable_type(contract.result.type, formal.at);
      contract.result.owner = owner_role(source.result_owner, formal.at);
      const bool aggregate = inline_aggregate_type(contract.result.type) &&
          program_.bits_payload(contract.result.type) && (source.result_kind == "val" || contract.result.owner);
      if (!aggregate) signature_type(receiver, contract.result.type, formal.at, true);
      if (contract.result.owner) {
        contract.result.mode = source.result_kind == "ptr" ? ArgumentMode::borrowed_ptr : ArgumentMode::borrowed_ref;
        contract.result.read_only = source.result_const;
        if (contract.result.type == Type::void_type) fail(formal.at, "void cannot be a borrowed here result");
      }
    }
    for (const auto &failure : source.throws_types) {
      const auto type = resolve_type(failure, &receiver);
      if (type.kind != Type::exception) fail(formal.at, "here throws contracts require selected exception types");
      contract.throws_root |= !type.identity;
      if (type.identity) contract.throws_categories.merge(exception_possibilities(type));
    }
    if (contract.throws_root) contract.throws_categories.clear();
    return contract;
  }
  static bool bind_type(const CheckedMethod &method, const Type &pattern, const Type &actual, Substitutions &substitutions, bool parameter = false) {
    if (const auto index = binder(method, pattern)) {
      auto candidate = actual;
      if (pattern.element_mode != ElementMode::unspecified) {
        if (pattern.element_mode != concrete_element_mode(actual.element_mode)) return false;
        candidate.element_mode = ElementMode::unspecified;
      }
      auto &bound = substitutions[*index];
      if (bound && *bound != candidate) return false;
      bound = std::move(candidate);
      return true;
    }
    const bool callable = pattern.kind == Type::procedure && actual.kind == Type::procedure;
    const bool application = nominal_application(pattern) && pattern.kind == actual.kind;
    if (callable || application) {
      if (pattern.parameters.size() != actual.parameters.size() ||
          (callable && (!pattern.target || !actual.target))) return false;
      auto constructor = pattern, other = actual;
      constructor.parameters.clear(); constructor.target.reset();
      other.parameters.clear(); other.target.reset();
      if (constructor != other) return false;
      for (size_t i = 0; i < pattern.parameters.size(); ++i)
        if (!bind_type(method, pattern.parameters[i], actual.parameters[i], substitutions)) return false;
      return !callable || bind_type(method, *pattern.target, *actual.target, substitutions);
    }
    return pattern == actual || (parameter && !swap_operation(method.operation) &&
                                  accepts_exception(actual, pattern));
  }
  bool bind_parameter(const CheckedMethod &method, size_t index, const Type &argument,
                      Substitutions &substitutions, bool widening) const {
    index = parameter_index(method, index);
    if (argument_mode(method.input_parameters()[index]) == ArgumentMode::owning_exception) {
      const auto &target = method.parameters[index];
      return argument.kind == Type::exception && target.kind == Type::exception &&
          (argument == target || matches_failure(program_.exception_types, argument.identity, target.identity));
    }
    if (bind_type(method, method.parameters[index], argument, substitutions, true)) return true;
    if (method.parameters[index].kind == Type::abstract_type &&
        argument_mode(method.input_parameters()[index]) == ArgumentMode::borrowed_ref &&
        !caller_bindings(method) && program_.conforms_to(argument, method.parameters[index])) return true;
    // CString supplies the same immutable text target under its original owner.
    if (argument_mode(method.input_parameters()[index]) == ArgumentMode::borrowed_ref &&
        widens_text(argument, method.parameters[index])) return true;
    if (!widening || argument_mode(method.input_parameters()[index]) != ArgumentMode::value) return false;
    auto target = method.parameters[index];
    if (const auto type = binder(method, target)) {
      // An enclosing type is already fixed. This method's own binders still
      // constrain actual input identities, including repeated occurrences.
      if (*type < method.source->type_parameters.size() || !substitutions[*type]) return false;
      target = *substitutions[*type];
    }
    return supplies_enum_code(argument, target) || (numeric(target) && widens(argument, target));
  }
  std::optional<Substitutions> match(const CheckedMethod &method, const std::vector<Type> &arguments,
                                     bool widening) const {
    if (!accepts_arity(method, arguments.size())) return {};
    Substitutions substitutions(method.type_parameters.size());
    for (size_t i = 0; i < arguments.size(); ++i) {
      if (!bind_parameter(method, i, arguments[i], substitutions, widening)) return {};
    }
    return substitutions;
  }

  static Type rigid_type(const CheckedMethod &method, const Type &type) {
    if (const auto index = binder(method, type))
      return apply_element_mode({Type::parameter, {}, *index + 1}, type.element_mode);
    auto rigid = type;
    if (type.kind == Type::procedure || nominal_application(type)) {
      for (auto &parameter : rigid.parameters) parameter = rigid_type(method, parameter);
      if (type.target) rigid.target = std::make_shared<Type>(rigid_type(method, *type.target));
    }
    return rigid;
  }
  template <typename SameType>
  static bool same_here_signature(const CheckedMethod &a, const CheckedMethod &b, size_t arguments, SameType same_type) {
    if (a.here.size() != b.here.size()) return false;
    std::map<size_t, size_t> right_roles, left_roles;
    const auto same_owner_role = [&](std::optional<size_t> x, std::optional<size_t> y) {
      if (!x || !y || *x == 0 || *y == 0) return x == y;
      const auto &x_name = a.input_owners().at(*x - 1).name;
      const auto &y_name = b.input_owners().at(*y - 1).name;
      for (size_t i = 0; i < arguments; ++i)
        if ((parameter_at(a, i).owner == x_name) != (parameter_at(b, i).owner == y_name)) return false;
      return right_roles.try_emplace(*x, *y).first->second == *y &&
             left_roles.try_emplace(*y, *x).first->second == *x;
    };
    const auto same = [&](const auto &x, const auto &y) {
      return x.label == y.label && x.mode == y.mode && x.read_only == y.read_only &&
             same_type(x.type, y.type) && same_owner_role(x.owner, y.owner);
    };
    const auto same_components = [&](const auto &x, const auto &y) {
      if (x.size() != y.size()) return false;
      for (size_t i = 0; i < x.size(); ++i) if (!same(x[i], y[i])) return false;
      return true;
    };
    const auto same_contract = [&](const auto &self, const CheckedHereContract &left, const CheckedHereContract &right) -> bool {
      if (left.here.size() != right.here.size() || left.labelled != right.labelled ||
          left.throws_categories != right.throws_categories || left.throws_root != right.throws_root ||
          !same_components(left.inputs, right.inputs) || !same(left.result, right.result) ||
          left.feedback.has_value() != right.feedback.has_value() || (left.feedback && !same_components(*left.feedback, *right.feedback))) return false;
      for (size_t i = 0; i < left.here.size(); ++i) if (!self(self, left.here[i], right.here[i])) return false;
      return true;
    };
    for (size_t i = 0; i < a.here.size(); ++i) if (!same_contract(same_contract, a.here[i], b.here[i])) return false;
    return true;
  }
  static bool same_here_signature(const CheckedMethod &a, const CheckedMethod &b) {
    return same_here_signature(a, b, a.parameters.size(), [&](const Type &left, const Type &right) {
      return rigid_type(a, left) == rigid_type(b, right);
    });
  }
  static Type independent_input(Type type, size_t parameter, ArgumentMode mode) {
    // A broad value input admits an independent concrete category; a borrow
    // retains the declared type of its storage target.
    if (mode == ArgumentMode::value && type.kind == Type::exception && !type.identity)
      type.name += ".alternative." + std::to_string(parameter);
    return type;
  }
  // Signature containment includes repeated binders; layout equality is irrelevant.
  static unsigned declared_mode_domain(const CheckedMethod &method, size_t ordinal) {
    if (ordinal >= method.source->type_parameters.size()) return 7;
    const auto modes = method.source->type_parameters[ordinal].element_modes;
    return modes ? modes : 7;
  }

  bool implies(const CheckedMethod &narrow, const CheckedMethod &broad, bool widening = false) const {
    if (narrow.parameters.size() != broad.parameters.size() || narrow.here.size() != broad.here.size()) return false;
    if (!narrow.refines_slice_constraints(broad)) return false;
    std::vector<Type> arguments;
    for (size_t i = 0; i < narrow.parameters.size(); ++i) {
      arguments.push_back(independent_input(rigid_type(narrow, narrow.parameters[i]), i, argument_mode(parameter_at(narrow, i))));
    }
    const auto substituted = match(broad, arguments, widening);
    if (!substituted) return false;
    for (size_t i = 0; i < substituted->size(); ++i) {
      const auto domain = declared_mode_domain(broad, i);
      if (domain == 7) continue;
      const auto &type = (*substituted)[i];
      if (!type) return false;
      const auto supplied = type->kind == Type::parameter && type->element_mode == ElementMode::unspecified
          ? declared_mode_domain(narrow, type->identity - 1)
          : element_mode_bit(concrete_element_mode(type->element_mode));
      if (supplied & ~domain) return false;
    }
    return true;
  }
  static Type callable_signature(const CheckedMethod &checked, const std::vector<Type> &arguments, const ResultContract &contract) {
    const auto &method = *checked.source;
    Type type{Type::procedure}; type.pure_callable = method.kind == Form::Kind::function;
    type.value_result = !contract.borrowed();
    type.parameters = arguments; type.target = std::make_shared<Type>(*contract.type);
    std::map<std::string, size_t> roles;
    const auto role = [&](const std::string &owner) {
      if (owner.empty()) return size_t{0};
      return roles.try_emplace(owner, roles.size() + 1).first->second;
    };
    for (size_t i = 0; i < arguments.size(); ++i) {
      const auto &parameter = parameter_at(checked, i);
      type.const_views.push_back(parameter.read_only);
      type.owners.push_back(role(parameter.owner));
      type.argument_modes.push_back(argument_mode(parameter));
      type.nullable_views.push_back(argument_mode(parameter) == ArgumentMode::borrowed_ptr);
    }
    type.owners.push_back(contract.borrowed() ? role(contract.owner) : 0);
    type.const_views.push_back(contract.read_only);
    type.nullable_views.push_back(contract.nullable());
    if (roles.empty()) { type.owners.clear(); type.argument_modes.clear(); }
    if (std::none_of(type.const_views.begin(), type.const_views.end(), [](bool v) { return v; })) type.const_views.clear();
    if (std::none_of(type.nullable_views.begin(), type.nullable_views.end(), [](bool v) { return v; })) type.nullable_views.clear();
    type.throws_types = checked.throws_types;
    return type;
  }
  bool indexed_product(const Type &type, const Location &at) const {
    if (type.kind != Type::product) return false;
    const auto &schema = product_schema(type, at);
    if (schema.owner_root_schema) return false;
    // These initialized fields can change bits without changing reference or predicate facts.
    return std::ranges::all_of(schema.fields, [](const auto &field) {
      return field.storage == PlaceKind::value && numeric(field.type) && !branded(field.type);
    });
  }

  const CheckedSchema &product_schema(const Type &type, const Location &at) const {
    reject_c_type_payload(type, at);
    if (owning_exception(type)) fail(at, "use exception construction for '" + type.name + "'");
    if (type.kind != Type::product) implementation_gap(at, "ordinary construction requires a supported product type");
    return program_.schemas.at(type.identity);
  }
  static void check_aggregate_owner_roles(const CheckedMethod &method, const std::vector<Type> &types) {
    // Lexical scopes retain the supplying activation's owner capabilities.
    if (method.scope_inputs) return;
    if (std::ranges::none_of(types, [](const auto &type) { return type.kind == Type::product || type.kind == Type::array; })) return;
    for (const auto &owner : method.input_owners()) if (!owner.read_only) {
      const auto &result = method.result;
      if (result.owner == owner.name &&
          (result.mode == ResultMode::borrowed_ref || result.mode == ResultMode::borrowed_ptr)) continue;
      bool product = false, array = false, writable = false;
      for (size_t i = 0; i < types.size(); ++i) {
        const auto &parameter = parameter_at(method, i);
        if (parameter.owner != owner.name) continue;
        product |= types[i].kind == Type::product;
        array |= types[i].kind == Type::array;
        writable |= !parameter.read_only;
      }
      if (product && !writable) fail(owner.at, "readonly product inputs require 'const owner " + owner.name + "'");
      if (array && !writable) fail(owner.at, "readonly array inputs require 'const owner " + owner.name + "'");
    }
  }

  Type sum_type(size_t identity) const {
    return {Type::sum, program_.sums.at(identity).source->name, identity};
  }

  const CheckedSum::Alternative &sum_alternative(SumConstructor constructor) const {
    return program_.sums.at(constructor.sum).alternatives.at(constructor.alternative);
  }

  static bool prepared_source_contract(const CheckedHereContract &expected) {
    return expected.here.size() == 1 && expected.inputs.empty() && expected.result.type == Type::void_type &&
        !expected.result.owner && !expected.feedback && expected.here.front().here.empty();
  }

  static void relate_module_findings(const SourceProgram &source, size_t module,
                                     CompilationDiagnostics &diagnostics, size_t first) {
    const auto past = diagnostics.size();
    for (const auto &requester : source.modules) for (const auto &form : requester.forms()) {
      const auto dependency = requester.dependencies.find(form.get());
      if (dependency != requester.dependencies.end() && dependency->second == module)
        diagnostics.relate_import(first, past, form->at);
    }
  }

  size_t adapt_method(size_t method, size_t receiver, size_t family) {
    const auto &original = program_.methods[method];
    if (original.module == receiver) return method;
    if (original.interpretation && interpretations_[original.interpretation].receiver == receiver &&
        family == original.family) return method;
    const auto key = std::tuple{method, receiver, family};
    if (const auto found = adapted_methods_.find(key); found != adapted_methods_.end()) return found->second;
    if (program_.methods.size() >= instance_limit)
      fail(original.source->at, "compiler resource limit: 4096 selected method interpretations; coverage remains unproved");
    auto context = original.interpretation;
    if (!context || interpretations_[context].receiver != receiver) {
      const auto [found, inserted] = interpretation_ids_.emplace(std::pair{context, receiver}, interpretations_.size());
      if (inserted) interpretations_.push_back({context, receiver});
      context = found->second;
    }
    auto adapted = original;
    adapted.interpretation = context;
    adapted.family = family;
    const auto id = program_.methods.size();
    program_.methods.push_back(std::move(adapted));
    adapted_methods_.emplace(key, id);
    return id;
  }

  DeclarationUuid defining_id(const Location &at, DeclarationRole role, std::string_view name = {},
                              DeclarationUuid scope = {}) const {
    const auto &input = module_names();
    if (!name.empty() && (scope.stable() || (scope == DeclarationUuid{} && input.package.stable()))) {
      const auto named = [&](std::string_view kind) {
        if (scope.stable()) return derive_uuid(scope, {kind, name});
        return derive_uuid(input.package, {kind, input.filename, name});
      };
      switch (role) {
      case DeclarationRole::nominal: return named("type");
      case DeclarationRole::knowhow: return named("knowhow");
      case DeclarationRole::family: return named("family");
      case DeclarationRole::constructor: return named("constructor");
      case DeclarationRole::symbol:
        if (name.starts_with('@')) name.remove_prefix(1);
        return named("symbol");
      default: break;
      }
    }
    auto [entry, fresh] = input.local_ids.try_emplace(std::pair{at.span.first, role});
    if (fresh) entry->second = local_declaration(1, next_local_++, role);
    return entry->second;
  }

  // The portable pattern subset of Modules § Method definition keys.
  // Generic and structural patterns remain internal to this translation.
  void identify_method(CheckedMethod &method, const Form *implementation) const {
    const auto &input = module_names();
    if (!input.package.stable() || !method.family || !method.source ||
        method.source->parameters.size() != method.parameters.size()) return;
    const auto &family = program_.families.at(*method.family);
    if (!family.uuid.stable()) return;
    auto context = definition_fields({"free"});
    if (implementation) {
      const auto &requirement = knowhow_requirements_.at(family.origin);
      context = definition_fields({"implementation", canonical_octets(requirement.uuid)});
      for (const auto &term : implementation->knowhow->arguments) {
        const auto type = resolve_type(term, &method);
        const auto id = program_.nominal_id(type.kind, type.identity);
        if (!id.stable()) return;
        append_key_field(context, canonical_octets(id));
      }
    }
    std::map<std::string, size_t> owners;
    std::string inputs;
    for (size_t i = 0; i < method.parameters.size(); ++i) {
      const auto &formal = method.source->parameters[i];
      const auto &type = method.parameters[i];
      const auto id = program_.nominal_id(type.kind, type.identity);
      if (!id.stable() || formal.variadic || formal.selects_caller_place() || formal.here ||
          !formal.type.parameters.empty() || formal.raw_target) return;
      if (formal.owner.empty()) {
        if (!formal.declaration_kind.empty() && formal.declaration_kind != "val") return;
        append_key_field(inputs, definition_fields({"val", canonical_octets(id)}));
      } else {
        if (!formal.read_only || (!formal.declaration_kind.empty() && formal.declaration_kind != "ref")) return;
        const auto position = owners.emplace(formal.owner, owners.size()).first->second;
        append_key_field(inputs, definition_fields({"const-ref", canonical_octets(id), std::to_string(position)}));
      }
    }
    method.uuid = derive_uuid(input.package, {"method", input.filename, canonical_octets(family.uuid), context, inputs});
  }

  size_t register_family(std::optional<size_t> symbol, const Location &at, const std::string &operation,
                         std::string_view name = {}, DeclarationUuid scope = {}) {
    const auto id = program_.families.size();
    program_.families.push_back({symbol, module_, id, at, {}, {}, {}, operation, {}, nullptr,
                                 defining_id(at, DeclarationRole::family, name, scope)});
    return id;
  }

  // Extend the importing module's family. Keep the original identity for
  // matching and share the local interpretation across aliases. Appending
  // to the source family would also change independent importers.
  size_t import_family(size_t source, const Location &at) {
    if (const auto found = module_names().imports.find(source); found != module_names().imports.end()) return found->second;
    const auto &original = program_.families[source];
    const auto id = program_.families.size();
    program_.families.push_back({original.symbol, module_, original.origin, at, source, {}, original.declarations, original.operation, {}, original.requirement, original.uuid});
    module_names().imports.emplace(source, id);
    for (auto &declaration : program_.families[id].declarations) declaration.family = id;
    for (const auto method : original.methods) program_.families[id].methods.push_back(adapt_method(method, module_, id));
    return id;
  }

  bool same_declared_signature(const CheckedMethod &a, const CheckedMethod &b) const {
    return variadic(a) == variadic(b) && implies(a, b) && implies(b, a) && same_here_signature(a, b) &&
        same_access(a, b) && implies_owners(a, b) && implies_owners(b, a) &&
        std::ranges::equal(a.input_parameters(), b.input_parameters(), [](const auto &left, const auto &right) {
          return left.owner.empty() == right.owner.empty();
        });
  }

  size_t compose_callable_view(size_t left, size_t right, bool importing,
                              const std::string &alias, const Location &at) {
    const auto &first = program_.families[left];
    const auto &second = program_.families[right];
    const bool shared_origin = first.uuid == second.uuid;
    if (shared_origin != (first.origin == second.origin))
      fail(at, "inconsistent defining identity of callable family");
    const bool compatible_operators = eager_operation(first.operation) && first.operation == second.operation &&
        first.declarations.empty() && second.declarations.empty();
    if (!shared_origin && !compatible_operators)
      implementation_gap(at, "same-alias callable composition remains unproved");
    const auto &a = importing ? program_.families[first.imported_from.value()] : first;
    const auto &b = importing ? program_.families[second.imported_from.value()] : second;
    auto methods = a.methods;
    for (const auto incoming : b.methods) {
      const auto &method = program_.methods[incoming];
      if (std::ranges::any_of(methods, [&](size_t existing) {
            const auto &other = program_.methods[existing];
            return other.uuid == method.uuid && other.interpretation == method.interpretation;
          })) continue;
      if (!methods.empty() && knowhow_requirements_.contains(first.origin))
        implementation_gap(at, "competing knowhow implementations in one selected view");
      for (const auto existing : methods) {
        const auto &other = program_.methods[existing];
        if (method.source->owned_callable || other.source->owned_callable)
          fail(at, "conflicting functor declarations for '" + alias + "'");
        if (!same_declared_signature(method, other)) continue;
        const auto describe = [&](const CheckedMethod &candidate) {
          auto name = location_text(candidate.source->at);
          if (alias != first.operation)
            name += " (canonical " + candidate.source->at.filename() + "::(" + first.operation + "))";
          return name;
        };
        fail(at, "conflicting callable signatures for '" + alias + "': " + describe(other) + " " + describe(method));
      }
      methods.push_back(incoming);
    }
    auto declarations = a.declarations;
    for (const auto &incoming : b.declarations) {
      if (std::ranges::none_of(declarations, [&](const auto &present) {
            return present.source == incoming.source && present.interpretation == incoming.interpretation;
          })) declarations.push_back(incoming);
    }
    if (methods == a.methods && declarations.size() == a.declarations.size()) return left;
    const auto origin = first.origin;
    const auto operation = first.operation;
    const auto sources = importing
        ? std::vector{*first.imported_from, *second.imported_from} : std::vector{left, right};
    const auto combined = register_family({}, at, operation);
    auto &view = program_.families[combined];
    if (shared_origin) {
      view.origin = origin;
      view.uuid = first.uuid;
    }
    view.methods = std::move(methods);
    view.declarations = std::move(declarations);
    for (auto &declaration : view.declarations) declaration.family = combined;
    view.union_members = sources;
    return importing ? import_family(combined, at) : combined;
  }

  void select_receiver_members(ModuleNames::ReceiverMembers &selected, const ModuleNames::ReceiverMembers &incoming,
                               const Location &at) const {
    for (const auto &[name, family] : incoming) {
      const auto [previous, inserted] = selected.emplace(name, family);
      if (!inserted && previous->second != family) {
        const auto &first = program_.families.at(previous->second);
        const auto &second = program_.families.at(family);
        fail(at, "conflicting receiver methods for '" + name + "': " +
            location_text(first.at) + " and " + location_text(second.at));
      }
    }
  }

  // Registration has already tied a borrowed slot to the receiver
  // and the readonly key to a different owner. Admit the two access
  // variants only for the same receiver application, key and value.
  static bool slot_pair(const CheckedMethod &a, const CheckedMethod &b) {
    const auto slot = [](const CheckedMethod &method) {
      const auto inputs = method.input_parameters();
      return method.parameters.size() == 2 && method.result.nullable() &&
          argument_mode(inputs[1]) == ArgumentMode::borrowed_ref && inputs[1].read_only &&
          method.result.read_only == inputs[0].read_only && method.result.owner == inputs[0].owner &&
          std::ranges::all_of(method.input_owners(), [](const auto &owner) { return owner.read_only; });
    };
    return slot(a) && slot(b) && a.result.read_only != b.result.read_only &&
        rigid_type(a, a.parameters[0]) == rigid_type(b, b.parameters[0]) &&
        rigid_type(a, a.parameters[1]) == rigid_type(b, b.parameters[1]) &&
        rigid_type(a, *a.result.type) == rigid_type(b, *b.result.type);
  }

  // Only declare these suppliers. The bootstrap does not invoke them.
  static bool collection_visitor(const CheckedMethod &method) {
    if (method.parameters.size() != 1 || method.here.size() != 1 || method.input_owners().size() != 1 ||
        !method.input_owners().front().read_only || method.result.type != Type::void_type ||
        method.result.borrowed()) return false;
    const auto &terms = method.parameters.front().parameters;
    const auto &here = method.here.front();
    const auto &self = method.input_parameters().front();
    if (terms.empty() || terms.size() > 2 || terms.size() != method.type_parameters.size() ||
        (!self.read_only && terms.size() != 2) || self.owner != method.input_owners().front().name ||
        !here.here.empty() || here.labelled || here.feedback || here.result.type != Type::void_type ||
        here.throws_root || !here.throws_categories.empty() || here.inputs.size() != terms.size()) return false;
    for (size_t i = 0; i < terms.size(); ++i) {
      const auto &offer = here.inputs[i];
      if (offer.type != terms[i] || offer.mode != ArgumentMode::borrowed_ref || offer.owner != 1 ||
          offer.read_only != (i == 0 || self.read_only)) return false;
    }
    return true;
  }

  void register_named_receiver(CheckedMethod method, size_t first_local_abstract) {
    const auto &source = *method.source;
    if (!method.result.type || method.parameters.empty())
      implementation_gap(source.at, "named receiver method without a receiver or result");
    // A closed member type such as tree_set[String] has an instantiated
    // schema. Publish on its defining family, retaining the concrete
    // receiver on the method for the ordinary call check.
    const auto &actual = method.parameters.front();
    const auto *closed = actual.kind == Type::product ? program_.member_application(actual) : nullptr;
    const auto &receiver = closed ? *closed : actual;
    const bool product = receiver.kind == Type::product_application;
    const bool abstract = receiver.kind == Type::abstract_application;
    const bool visitor = ((product && source.kind == Form::Kind::function) ||
                          (abstract && source.kind == Form::Kind::procedure)) && collection_visitor(method);
    if (!method.here.empty() && !visitor)
      implementation_gap(source.at, "named receiver supplier outside a collection visitor");
    if (product || abstract) {
      const auto &self = method.input_parameters().front();
      const bool text_key = product && receiver.parameters.size() == method.type_parameters.size() + 1 &&
                            receiver.parameters.front() == Type::string;
      const size_t fixed = text_key ? 1 : 0;
      const bool procedure = product && source.kind == Form::Kind::procedure;
      const size_t item_index = procedure ? 2 : 1;
      const bool takes_item = method.parameters.size() > item_index;
      const auto readonly_loan = [&](const Parameter &input) {
        return input.read_only && argument_mode(input) == ArgumentMode::borrowed_ref &&
            std::ranges::any_of(source.owner_parameters, [&](const auto &owner) {
              return owner.name == input.owner && owner.read_only;
            });
      };
      // A table lends its own slot. A scalar selector has no owner
      // of its own, while a borrowed key still requires a second role.
      const bool slot = !procedure && takes_item && method.result.nullable() &&
                        (product || (receiver.parameters.size() == 2 &&
                                     std::ranges::all_of(source.owner_parameters, [](const auto &owner) { return owner.read_only; }))) &&
                        method.result.owner == self.owner && method.result.read_only == self.read_only;
      const bool scalar_key = slot && !text_key && receiver.parameters.size() == 1 &&
                              method.parameters[item_index] == Type::uint64 &&
                              argument_mode(source.parameters[item_index]) == ArgumentMode::value;
      // The key is a loan. The separately prepared value is the
      // second argument of the receiver type, passed by value.
      const bool update = !procedure && method.parameters.size() == 3 && receiver.parameters.size() == 2 &&
                          !self.read_only && method.result.type == Type::void_type && !method.result.borrowed() &&
                          method.parameters.back() == receiver.parameters.back() &&
                          argument_mode(source.parameters.back()) == ArgumentMode::value &&
                          !source.parameters.back().variadic && !source.parameters.back().default_initializer &&
                          std::ranges::any_of(source.owner_parameters, [&](const auto &owner) {
                            return owner.name == self.owner && !owner.read_only;
                          });
      const bool writable = !self.read_only && argument_mode(self) == ArgumentMode::borrowed_ref &&
                            (product || slot || update || visitor || (takes_item && method.result.type == Type::boolean));
      if ((!update && method.parameters.size() > item_index + 1) || !self.fixed_binding || (!writable && !readonly_loan(self)) ||
          source.owner_parameters.size() != (takes_item && !scalar_key ? 2u : 1u) || !method.type_bounds.empty() ||
          receiver.parameters.size() != method.type_parameters.size() + fixed ||
          (text_key && (procedure || !takes_item || receiver.parameters.size() > 2)))
        implementation_gap(source.at, "generic method needs a fixed receiver loan and independent owner roles");
      for (size_t i = fixed; i < receiver.parameters.size(); ++i)
        if (binder(method, receiver.parameters[i]) != i - fixed)
          implementation_gap(self.at, "receiver needs the type parameters in declaration order");
      if (procedure) {
        if (!writable || method.parameters.size() < 2 || method.result.type != Type::void_type ||
            method.result.borrowed() || source.parameters[1].variadic || source.parameters[1].default_initializer)
          implementation_gap(source.at, "product procedure needs a writable receiver, an input and a void result");
        const auto &input = source.parameters[1];
        const auto mode = argument_mode(input);
        const bool count = method.parameters[1] == Type::uint64 && mode == ArgumentMode::value;
        const bool element = method.parameters.size() == 2 && receiver.parameters.size() == 2 &&
                             method.parameters[1] == receiver.parameters.front() &&
                             !source.owner_parameters.front().read_only;
        const auto modes = declared_mode_domain(method, 0);
        const bool copy = modes == element_mode_bit(ElementMode::value) && mode == ArgumentMode::value;
        const bool bind = !input.read_only && input.owner == self.owner &&
                          ((modes == element_mode_bit(ElementMode::reference) && mode == ArgumentMode::borrowed_ref) ||
                           (modes == element_mode_bit(ElementMode::pointer) && mode == ArgumentMode::borrowed_ptr));
        if (!count && !(element && (copy || bind)))
          implementation_gap(input.at, "product procedure needs a count or a matching element input");
      }
      if (takes_item) {
        const auto &item = source.parameters[item_index];
        const bool independent = !method.result.borrowed() &&
            ((writable && !text_key && method.result.type == Type::void_type) ||
             (!procedure && method.result.type == Type::boolean));
        const bool borrowed_key = readonly_loan(item) && item.owner != self.owner && !receiver.parameters.empty() &&
                                  method.parameters[item_index] == receiver.parameters.front();
        const bool borrowed_slot = slot && receiver.parameters.size() == (scalar_key ? 1u : 2u) &&
                                   method.result.type == receiver.parameters.back();
        if (item.variadic || item.default_initializer || (!scalar_key && !borrowed_key) ||
            (!independent && !borrowed_slot && !update))
          implementation_gap(item.at, "generic method needs a supported element and result contract");
      } else if (writable && !procedure && !visitor && (!method.result.nullable() || method.result.owner != self.owner ||
                                            receiver.parameters.empty() || method.result.type != receiver.parameters.front())) {
        implementation_gap(source.at, "niladic writable method needs an element pointer in the receiver owner");
      }
      if (abstract) {
        // The abstract operation constrains implementations. It has no
        // executable entry and introduces no ordinary callable binding.
        if (source.body || !source.exporting || receiver.identity < first_local_abstract ||
            (!takes_item && !visitor && (method.result.type != Type::uint64 || method.result.borrowed())))
          implementation_gap(source.at, "generic receiver outside a local query requirement");
        return;
      }
      if (program_.product_templates.at(receiver.identity).module != module_)
        implementation_gap(source.at, "product method outside its defining module");
    } else if (!method.type_parameters.empty())
      implementation_gap(source.at, "named receiver method outside a closed signature");
    const bool builder = program_.builder_type(receiver);
    const bool requirement = receiver.kind == Type::abstract_type && !source.body &&
                             source.kind == Form::Kind::procedure;
    const bool renderer = method.parameters.size() == 1 && method.result.type == Type::void_type &&
                          source.kind == Form::Kind::procedure && source.parameters.front().read_only;
    if (requirement && renderer) return;
    // This readonly capability declares a demand, never an executable method.
    if (receiver.kind == Type::abstract_type && !source.body &&
        (source.kind == Form::Kind::function || requirement) &&
        method.parameters.size() == 1 && method.result.type == Type::uint64 && !method.result.borrowed() &&
        source.parameters.front().read_only && argument_mode(source.parameters.front()) == ArgumentMode::borrowed_ref)
      return;
    const bool cursor_method = source.kind == Form::Kind::procedure &&
        (receiver.kind == Type::lexical_record ||
         (receiver.kind == Type::product && method.result.lexical_record() && source.parameters.front().read_only));
    if (builder || requirement) {
      if (method.parameters.size() != 2 || method.result.type != Type::void_type ||
          (method.parameters[1] != Type::string &&
           (requirement ? !program_.builder_type(method.parameters[1]) : method.parameters[1] != receiver)) ||
          source.parameters[0].read_only || !source.parameters[1].read_only ||
          argument_mode(source.parameters[0]) != ArgumentMode::borrowed_ref ||
          argument_mode(source.parameters[1]) != ArgumentMode::borrowed_ref)
        implementation_gap(source.at, "builder receiver requires a writable target and one readonly text piece");
      // A vocabulary requirement has no callable body. Direct calls use the concrete family.
      if (requirement) return;
      if (!source.body) implementation_gap(source.at, "missing concrete builder method");
    } else if (!source.body || (!product && ((source.kind != Form::Kind::function && !renderer && !cursor_method) ||
                                             method.parameters.size() != 1))) {
      implementation_gap(source.at, "named receiver method outside a niladic function, cursor or renderer");
    }
    const bool iterator = source.name == "iter" && receiver.kind == Type::array &&
        (program_.intrinsic_rune_array(receiver) || program_.arrays.at(receiver.identity).applied_parent);
    if (!product && !named_receiver_type(receiver) && !iterator)
      implementation_gap(source.at, "unsupported named receiver type");
    if ((text_type(receiver) || receiver == Type::uint32 || receiver == Type::uint64 || iterator) &&
        (!source.parameters.front().read_only || source.owner_parameters.size() != 1 ||
         !source.owner_parameters.front().read_only))
      implementation_gap(source.at, "this named method needs a readonly receiver under a readonly owner");
    const ModuleNames::ReceiverType type{product ? Type::product_template : receiver.kind, receiver.identity};
    auto &view = module_names().receiver_members[type];
    const auto previous = view.find(source.name);
    size_t family;
    if ((builder || product) && previous != view.end()) {
      family = previous->second;
      const auto &existing = program_.families.at(family);
      if (existing.module != module_ || existing.imported_from)
        implementation_gap(source.at, "extending a selected member family");
      for (const auto id : existing.methods) {
        const auto &other = program_.methods.at(id);
        if (builder && other.parameters == method.parameters) fail(source.at, "duplicate builder member signature");
        if (product && (declared_mode_domain(method, 0) & declared_mode_domain(other, 0)) &&
            !slot_pair(method, other) && !(visitor && collection_visitor(other) &&
                method.input_parameters().front().read_only != other.input_parameters().front().read_only))
          implementation_gap(source.at, "product overloads need disjoint element modes or paired receiver access");
        if (other.source->exporting != source.exporting)
          implementation_gap(source.at, "mixed visibility in a member family");
      }
    } else {
      family = register_family({}, source.at, {}, source.name, program_.nominal_id(type.first, type.second));
    }
    const ModuleNames::ReceiverMembers member{{source.name, family}};
    select_receiver_members(view, member, source.at);
    if (source.exporting) select_receiver_members(module_names().public_receiver_members[type], member, source.at);
    method.family = family;
    method.definition = program_.methods.size();
    program_.families[family].methods.push_back(method.definition);
    program_.methods.push_back(std::move(method));
  }

  DeclarationUuid resource_id(const ModuleNames::Resource &resource) const {
    using Kind = ModuleNames::Resource::Kind;
    switch (resource.kind) {
    case Kind::symbol: return program_.symbols.at(resource.symbol).uuid;
    case Kind::callable: return program_.families.at(*resource.family).uuid;
    case Kind::knowhow: return knowhow_requirements_.at(program_.families.at(*resource.family).origin).uuid;
    case Kind::native_operation: return program_.native_operations.at(*resource.native_operation).contract.uuid;
    case Kind::type: {
      const auto &type = resource.type;
      return program_.nominal_id(type.kind, type.identity);
    }
    }
    throw std::logic_error("unknown module resource");
  }

  void publish(const std::string &name, ModuleNames::Resource resource, const Location &at,
               bool reexporting = false) {
    resource.uuid = resource_id(resource);
    const auto [published, inserted] = module_names().exports.emplace(name, resource);
    if (!inserted && published->second != resource) {
      using Kind = ModuleNames::Resource::Kind;
      auto &previous = published->second;
      if (previous.kind == Kind::type && resource.kind == Kind::type &&
          previous.type == resource.type && publishes_receiver_members(resource.type)) {
        select_receiver_members(previous.receiver_members, resource.receiver_members, at);
        previous.string_parents.insert(resource.string_parents.begin(), resource.string_parents.end());
      } else if (reexporting && previous.kind == resource.kind &&
                 (resource.kind == Kind::callable || resource.kind == Kind::knowhow)) {
        previous.family = compose_callable_view(*previous.family, *resource.family, false, name, at);
        previous.uuid = resource_id(previous);
      } else {
        fail(at, "conflicting public alias '" + name + "'");
      }
    }
    if (inserted) module_names().public_order.push_back(name);
  }

  void bind_sum_constructor(const Token &name, VisibleSumConstructor constructor) {
    const auto [selected, inserted] = module_names().constructors.emplace(name.text, constructor);
    if (!inserted && selected->second != constructor)
      fail(name.at, "conflicting data constructor '" + name.text + "'");
  }

  template <typename Select>
  void select_resource_members(const ModuleNames::Resource &resource, const std::vector<Token> &names,
      const Location &at, const Select &select) const {
    if (resource.kind != ModuleNames::Resource::Kind::type) fail(at, "member selection requires a type");
    const auto &type = resource.type;
    if (type.kind == Type::sum || type.kind == Type::sum_template) {
      const auto &alternatives = type.kind == Type::sum ? program_.sums.at(type.identity).alternatives
                                                       : program_.sum_templates.at(type.identity).alternatives;
      if (names.empty()) {
        for (size_t i = 0; i < alternatives.size(); ++i) select(alternatives[i].source->name, i);
      } else for (const auto &name : names) {
        const auto found = std::ranges::find_if(alternatives, [&](const auto &alternative) {
          return alternative.source->name.text == name.text;
        });
        if (found == alternatives.end())
          fail(name.at, "unknown data constructor '" + name.text + "' of '" + type.name + "'");
        select(name, static_cast<size_t>(found - alternatives.begin()));
      }
    } else {
      if (type.kind != Type::enumeration) implementation_gap(at, "member selection outside an enum");
      const auto select_enum = [&](const Token &name) {
        const auto value = enum_member(type, name.text);
        if (!value) fail(name.at, "unknown member '" + name.text + "' of enum '" + type.name + "'");
        select(name, value->member);
      };
      if (names.empty()) {
        for (const auto &member : program_.enums.at(type.identity).source->enum_members) select_enum(member.name);
      } else for (const auto &name : names) select_enum(name);
    }
  }

  void bind_resource_member(const ModuleNames::Resource &resource, const Token &name, size_t ordinal) {
    const auto &type = resource.type;
    if (type.kind == Type::sum) return bind_sum_constructor(name, {type.identity, ordinal});
    if (type.kind == Type::sum_template) {
      bind_sum_constructor(name, {type.identity, ordinal, true});
      return;
    }
    const EnumValue value{type, ordinal};
    const auto [binding, inserted] = module_names().enum_members.emplace(name.text, value);
    if (!inserted && binding->second != value)
      fail(name.at, "conflicting enum member selection '" + name.text + "'");
  }

  std::optional<Form::ResourceNature> publication_nature(const ModuleNames::Resource &resource) const {
    if (resource.kind != ModuleNames::Resource::Kind::symbol) return {};
    const auto &symbol = program_.symbols.at(resource.symbol);
    return symbol.intrinsic_print || (symbol.type && symbol.type->kind == Type::procedure)
        ? Form::ResourceNature::procedure : Form::ResourceNature::variable;
  }

  void check_procedure_selection_identity(const Form &form, const std::string &local,
                                          size_t symbol, const std::set<std::string_view> &fresh_symbols) {
    const auto destination = module_names().symbols.find(local);
    if (fresh_symbols.contains(local) ||
        (destination != module_names().symbols.end() && destination->second != symbol))
      fail(form.at, "conflicting symbol identity for '" + local + "'");
  }

  void bind_module_resource(const Form &form, const std::string &local, ModuleNames::Resource resource,
                            std::optional<Form::ResourceNature> nature,
                            const std::set<std::string_view> &fresh_symbols,
                            std::span<const ModuleNames::SelectedMember> members = {}) {
    using Resource = ModuleNames::Resource;
    const bool importing = form.kind == Form::Kind::import_resource;
    const bool reexporting = form.kind == Form::Kind::export_from_resource;
    if (resource_id(resource) != resource.uuid) fail(form.at, "inconsistent declaration identity in selected view");
    if (nature && publication_nature(resource) != nature)
      fail(form.at, "symbolic resource kind does not match its publication");
    if (resource.kind == Resource::Kind::type && resource.type.kind == Type::sum_template &&
        !resource.generic_sum_initializers.empty()) {
      auto &initializers = module_names().generic_sum_initializers[resource.type.identity];
      initializers.insert(resource.generic_sum_initializers.begin(), resource.generic_sum_initializers.end());
    }
    if (resource.kind == Resource::Kind::type && resource.type.kind == Type::sum && !resource.sum_initializers.empty()) {
      auto &initializers = module_names().sum_initializers[resource.type.identity];
      for (const auto &[alternative, methods] : resource.sum_initializers) {
        auto &selected = initializers[alternative];
        for (const auto method : methods)
          if (std::ranges::find(selected, method) == selected.end()) selected.push_back(method);
      }
    }
    if ((form.selected_members || !members.empty()) && resource.kind == Resource::Kind::knowhow) {
      const auto family = *resource.family;
      const auto &definition = program_.families.at(program_.families.at(family).origin);
      const auto bind = [&](const Token &local, size_t family) {
        const auto [prior, fresh] = module_names().callables.emplace(local.text, family);
        if (!fresh && program_.families.at(prior->second).uuid != program_.families.at(family).uuid)
          fail(local.at, "conflicting knowhow operation selections for '" + local.text + "'");
        if (!fresh && prior->second != family)
          prior->second = compose_callable_view(prior->second, family, importing, local.text, local.at);
        if (importing) module_names().imported_aliases.insert(local.text);
        else module_names().selected_callables.insert(local.text);
      };
      for (const auto &[spelling, member] : members) bind(spelling, member);
      if (form.selected_members) {
        const auto &selected = *form.selected_members;
        if (selected.empty()) implementation_gap(form.at, "wildcard selection of a knowhow");
        for (size_t i = 0; i < selected.size(); ++i) {
          const auto member = definition.operation_view(program_.families, family, selected[i].text, module_);
          if (!member) fail(selected[i].at, "unknown knowhow operation");
          const auto alias = form.member_aliases.find(i);
          bind(alias == form.member_aliases.end() ? selected[i] : alias->second, *member);
        }
      }
    } else if (form.selected_members) {
      if (!form.member_aliases.empty()) implementation_gap(form.at, "renaming a non-operation member");
      select_resource_members(resource, *form.selected_members, form.at,
          [&](const Token &name, size_t ordinal) { bind_resource_member(resource, name, ordinal); });
    } else for (const auto &[name, ordinal] : members) {
      bind_resource_member(resource, name, ordinal);
    }
    if (reexporting) {
      publish(local, resource, form.at, true);
      return;
    }
    if (resource.kind == Resource::Kind::symbol) {
      // Selection introduces the identity. Only an import grants extension
      // through that spelling, and installation is a separate operation.
      // See ModuleWorlds.md#selecting-a-symbolic-procedure-family.
      const bool procedure_selection = nature == Form::ResourceNature::procedure &&
          (importing || (form.kind == Form::Kind::using_resource && !form.using_symbol));
      if (procedure_selection)
        check_procedure_selection_identity(form, local, resource.symbol, fresh_symbols);
      if (importing) {
        if (!procedure_selection) {
          const auto destination = module_names().symbols.find(local);
          if (destination == module_names().symbols.end())
            fail(form.at, "select the destination symbol identity before importing its callable family");
          if (destination->second != resource.symbol)
            implementation_gap(form.at, "callable import into a different symbol identity; use explicit effect installation for a value");
        }
        if (!resource.family) fail(form.at, "symbol does not export a callable family");
      }
      const auto [alias, inserted] = module_names().symbols.emplace(local, resource.symbol);
      if (!inserted && alias->second != resource.symbol) fail(form.at, "conflicting symbol alias '" + local + "'");
      const auto [binding, fresh] = module_names().selected_symbols.try_emplace(local);
      auto &selection = binding->second;
      if (form.kind == Form::Kind::symbol_from) {
        if (fresh) selection.family = resource.family;
      } else if (resource.family) {
        const auto source = *resource.family;
        const auto previous = module_names().imports.find(source);
        const auto receiver = previous == module_names().imports.end() ? std::nullopt : std::optional{previous->second};
        if (!selection.identity_only && selection.family != source && selection.family != receiver)
          implementation_gap(form.at, "composition of distinct selected interpretations for one symbol");
        if (importing) {
          const auto family = module_names().families.find(resource.symbol);
          if (family != module_names().families.end() && family->second != receiver)
            implementation_gap(form.at, "composition of distinct selected interpretations for one symbol");
          resource.family = import_family(source, form.at);
          module_names().families.try_emplace(resource.symbol, *resource.family);
          selection.grants_extension = true;
          selection.family = resource.family;
        } else if (!selection.grants_extension) {
          selection.family = source;
        }
        selection.identity_only = false;
      }
    } else if (resource.kind == Resource::Kind::knowhow) {
      const auto [head, inserted] = module_names().knowhow_heads.emplace(local, *resource.family);
      if (!inserted && head->second != *resource.family)
        head->second = compose_callable_view(head->second, *resource.family, false, local, form.at);
      resource.family = head->second;
      if (importing) module_names().imported_heads.insert(local);
    } else if (resource.kind == Resource::Kind::native_operation) {
      const auto [binding, inserted] = module_names().native_operations.emplace(local, *resource.native_operation);
      if (!inserted && binding->second != *resource.native_operation)
        fail(form.at, "conflicting native provider selection '" + local + "'");
    } else if (resource.kind == Resource::Kind::type) {
      const auto [alias, inserted] = module_names().types.emplace(local, resource.type);
      if (!inserted && alias->second != resource.type) fail(form.at, "conflicting type alias '" + local + "'");
      module_names().string_parents.insert(resource.string_parents.begin(), resource.string_parents.end());
      if (!resource.receiver_members.empty()) {
        const ModuleNames::ReceiverType type{resource.type.kind, resource.type.identity};
        select_receiver_members(module_names().receiver_members[type], resource.receiver_members, form.at);
        select_receiver_members(module_names().public_receiver_members[type], resource.receiver_members, form.at);
      }
    } else {
      if (importing) resource.family = import_family(*resource.family, form.at);
      const auto [alias, inserted] = module_names().callables.emplace(local, *resource.family);
      if (!inserted && alias->second != *resource.family) {
        if (importing == module_names().selected_callables.contains(local))
          implementation_gap(form.at, "a combined callable alias needs consistent extension permission");
        resource.family = compose_callable_view(alias->second, *resource.family, importing, local, form.at);
        alias->second = *resource.family;
      }
      if (importing) module_names().imported_aliases.insert(local);
      else module_names().selected_callables.insert(local);
    }
    if (form.exporting) publish(local, resource, form.at);
  }

  std::optional<ModuleNames::Resource> local_resource(
      const ModuleNames &names, const std::string &name, bool symbolic) {
    using Resource = ModuleNames::Resource;
    Resource resource{};
    if (symbolic) {
      const auto found = names.symbols.find(name);
      if (found == names.symbols.end()) return {};
      resource.kind = Resource::Kind::symbol; resource.symbol = found->second;
      resource.family = symbol_family(names, name);
    } else if (const auto found = names.knowhow_heads.find(name); found != names.knowhow_heads.end()) {
      resource.kind = Resource::Kind::knowhow; resource.family = found->second;
    } else if (const auto found = names.callables.find(name); found != names.callables.end()) {
      resource.kind = Resource::Kind::callable; resource.family = found->second;
    } else if (const auto found = names.types.find(name); found != names.types.end()) {
      resource.kind = Resource::Kind::type; resource.type = found->second;
      if (resource.type.kind == Type::sum_template) {
        const auto initializers = names.generic_sum_initializers.find(resource.type.identity);
        if (initializers != names.generic_sum_initializers.end())
          resource.generic_sum_initializers = initializers->second;
      } else if (resource.type.kind == Type::sum) {
        const auto initializers = names.sum_initializers.find(resource.type.identity);
        if (initializers != names.sum_initializers.end())
          resource.sum_initializers = initializers->second;
      }
    } else if (const auto native = names.native_operations.find(name); native != names.native_operations.end()) {
      resource.kind = Resource::Kind::native_operation; resource.native_operation = native->second;
    } else return {};
    resource.uuid = resource_id(resource);
    return resource;
  }

  void select_module_resource(const SourceModule &source, const Form &form, size_t dependency,
                              const std::filesystem::path &target,
                              const std::set<std::string_view> &fresh_symbols) {
    using Resource = ModuleNames::Resource;
    const auto &publisher = modules_.at(dependency);
    if (!publisher.publication_ready)
      throw std::logic_error("selecting resources from an incomplete module");
    if (form.kind != Form::Kind::using_resource && form.kind != Form::Kind::symbol_from &&
        form.kind != Form::Kind::import_resource && form.kind != Form::Kind::export_from_resource)
      implementation_gap(form.at, "mixin body redefinition remains unproved");
    if (form.selection == Form::Selection::defaults) {
      if (publisher.defaults.empty())
        fail(form.at, "source module has no default exports; select names explicitly or use '{..}'");
      for (const auto &selection : publisher.defaults) {
        const auto &resource = publisher.exports.at(selection.name);
        bind_module_resource(form, selection.name, resource, publication_nature(resource), fresh_symbols, selection.members);
      }
      return;
    }
    if (form.selection == Form::Selection::all_public) {
      for (const auto &name : publisher.public_order) {
        const auto &resource = publisher.exports.at(name);
        bind_module_resource(form, name, resource, publication_nature(resource), fresh_symbols);
      }
      return;
    }
    const auto found = publisher.exports.find(form.name);
    if (found != publisher.exports.end()) {
      if (form.symbolic != (found->second.kind == Resource::Kind::symbol))
        fail(form.at, "selected resource does not match the requested symbol or lexical category");
      bind_module_resource(form, form.alias, found->second, form.resource_nature, fresh_symbols);
      return;
    }
    if (source.path.filename() == "__modu__.cod" && form.path.starts_with("./") &&
        (form.kind == Form::Kind::using_resource || form.kind == Form::Kind::import_resource)) {
      const auto relative = target.lexically_relative(source.path.parent_path());
      if (!relative.empty() && *relative.begin() != "..") {
        if (const auto resource = local_resource(publisher, form.name, form.symbolic)) {
          bind_module_resource(form, form.alias, *resource, form.resource_nature, fresh_symbols);
          return;
        }
      }
    }
    fail(form.at, "source module does not export '" + form.name + "'");
  }

  void mark_default_export(std::vector<ModuleNames::DefaultSelection> &defaults, const std::string &name,
      std::optional<Form::ResourceNature> nature, const Location &at,
      const std::optional<std::vector<Token>> &selected_members = {}) const {
    const auto &publisher = module_names();
    const auto found = publisher.exports.find(name);
    if (found == publisher.exports.end() || publication_nature(found->second) != nature)
      fail(at, std::string("default selection requires a public name with the stated kind '") + (nature ? "@" : "") + name + "'");
    std::vector<ModuleNames::SelectedMember> members;
    if (selected_members && found->second.kind == ModuleNames::Resource::Kind::knowhow) {
      const auto view = *found->second.family;
      const auto &head = program_.families.at(program_.families.at(view).origin);
      for (const auto &name : *selected_members) {
        const auto member = head.operation_view(program_.families, view, name.text, module_);
        if (!member) fail(name.at, "unknown default knowhow operation");
        members.push_back({name, *member});
      }
    } else if (selected_members) select_resource_members(found->second, *selected_members, at,
        [&](const Token &member, size_t ordinal) { members.push_back({member, ordinal}); });
    if (std::ranges::none_of(defaults, [&](const auto &entry) {
          return entry.name == name && std::ranges::equal(entry.members, members, [](const auto &a, const auto &b) {
            return a.spelling.text == b.spelling.text && a.ordinal == b.ordinal;
          });
        })) defaults.push_back({name, std::move(members)});
  }

  void publish_module(const SourceModule &source) {
    using Resource = ModuleNames::Resource;
    // Operations have their own publication marks, independent of the
    // enclosing head. Resolve defaults only after the public table is complete.
    const auto each_item = [&](auto visit) {
      for (const auto &form : source.forms()) {
        visit(*form);
        if (form->knowhow)
          for (const auto &operation : form->knowhow->operations) visit(*operation);
      }
    };
    std::map<std::string, size_t> public_operations;
    for (const auto &[operation, family] : module_names().declared_operations) {
      if (!operation->publishes_definition()) continue;
      const auto [it, inserted] = public_operations.emplace(operation->name, family);
      if (!inserted && it->second != family) it->second = null_target;
    }
    each_item([&](const Form &form) {
      if (form.kind != Form::Kind::export_resource && !form.publishes_definition()) return;
      auto resource = local_resource(module_names(), form.name, form.symbolic);
      if (module_names().declared_operations.contains(&form)) {
        const auto family = public_operations.at(form.name);
        if (family == null_target) {
          if (form.default_exporting) fail(form.at, "ambiguous default knowhow operation");
          return;
        }
        resource = Resource{.kind = Resource::Kind::callable, .family = family};
      }
      if (!resource && form.kind == Form::Kind::export_resource && !form.symbolic &&
          (form.name == "String" || form.name == "UInt32" || form.name == "UInt64")) {
        const auto kind = form.name == "String" ? Type::string : *builtin_numeric_type(form.name);
        resource = Resource{.kind = Resource::Kind::type, .type = kind};
      }
      if (!resource) {
        if (form.symbolic) fail(form.at, "unknown exported symbol '" + form.name + "'");
        fail(form.at, "unknown exported resource '" + form.name + "'");
      }
      if (resource->kind == Resource::Kind::type && publishes_receiver_members(resource->type)) {
        if (resource->type == Type::string) resource->string_parents = module_names().string_parents;
        const auto &views = module_names().public_receiver_members;
        if (const auto members = views.find({resource->type.kind, resource->type.identity}); members != views.end())
          resource->receiver_members = members->second;
      }
      if (form.kind == Form::Kind::export_resource && form.selected_members) {
        if (resource->kind != Resource::Kind::knowhow || form.selected_members->empty())
          implementation_gap(form.at, "publication outside named shared operations");
        auto &head = program_.families.at(*resource->family);
        if (head.module != module_) implementation_gap(form.at, "foreign operation publication");
        for (const auto &name : *form.selected_members) {
          const auto selected = head.operation_view(program_.families, *resource->family, name.text, module_);
          if (!selected) fail(name.at, "unknown shared operation");
          for (auto &edge : head.shared)
            if (edge.family == *selected) edge.visible = true;
        }
        return;
      }
      if (form.resource_nature && publication_nature(*resource) != form.resource_nature)
        fail(form.at, "symbolic resource kind does not match its definition");
      publish(form.name, *resource, form.at);
    });
    std::vector<ModuleNames::DefaultSelection> defaults;
    each_item([&](const Form &form) {
      if (form.default_exporting) {
        const auto &resource = module_names().exports.at(form.name);
        mark_default_export(defaults, form.name, publication_nature(resource), form.at);
      }
      for (const auto &mark : form.default_names)
        mark_default_export(defaults, mark.name.text, mark.nature, mark.name.at, mark.selected_members);
    });
    module_names().defaults = std::move(defaults);
  }

  Type register_enum(const Form &form, const Type &backing) {
    if (!enum_integer(backing)) fail(form.at, "enum backing type must be a fixed-width integer");
    auto type = Type{Type::enumeration, form.name, program_.enums.size()};
    type.scalar_backing = backing.kind;
    auto &domain = program_.enums.emplace_back(CheckedEnum{&form, backing, {}, {}});
    const bool signed_backing = signed_enum_integer(backing);
    const auto maximum = backing == Type::int8_backing ? std::uint64_t{INT8_MAX}
        : backing == Type::int32 ? std::uint64_t{INT32_MAX}
        : backing == Type::uint8 ? std::uint64_t{UINT8_MAX}
        : backing == Type::uint32 ? std::uint64_t{UINT32_MAX}
        : signed_backing ? std::uint64_t{INT64_MAX} : std::uint64_t{UINT64_MAX};
    std::optional<std::uint64_t> previous;
    std::set<std::uint64_t> codes;
    for (const auto &source : form.enum_members) {
      const auto &name = source.name;
      const auto ordinal = domain.members.size();
      if (domain.spellings.contains(name.text)) fail(name.at, "duplicate enum member '" + name.text + "'");
      CheckedEnum::Member member{0, ordinal};
      if (source.initializer && source.initializer->kind == TokenKind::identifier) {
        const auto original = domain.spellings.find(source.initializer->text);
        if (original == domain.spellings.end()) fail(source.initializer->at, "enum member identity requires an earlier member");
        member = domain.members[original->second];
      } else {
        if (source.initializer) {
          const auto &token = *source.initializer;
          const auto digits = std::string_view(token.text);
          const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), member.code);
          if (error != std::errc{} || end != digits.data() + digits.size() ||
              (source.negative && member.code != 0 ? !signed_backing || member.code > maximum + 1 : member.code > maximum))
            fail(token.at, "enum member code is outside the range of '" + type_name(backing) + "'");
          if (source.negative) member.code = std::uint64_t{0} - member.code;
        } else if (previous) {
          if (*previous == maximum) fail(name.at, "automatic enum member code overflows '" + type_name(backing) + "'");
          member.code = *previous + 1;
        }
        if (backing == Type::int32) member.code = static_cast<std::uint32_t>(member.code);
        if (!codes.insert(member.code).second) fail(name.at, "duplicate enum member code");
        previous = member.code;
      }
      domain.members.push_back(member);
      domain.spellings.emplace(name.text, ordinal);
    }
    return type;
  }

  static TypeSynonymTargets complete_type_synonym_targets(const SourceModule &source) {
    TypeSynonymTargets definitions;
    for (const auto &form : source.forms()) if (form->kind == Form::Kind::type_synonym) {
      const auto &target = *form->result_type;
      if (target.target || target.kind == Type::procedure || target.kind == Type::region)
        implementation_gap(form->at, "type synonym target other than an ordinary type name");
      if (!definitions.emplace(form->name, form.get()).second)
        fail(form->at, "duplicate type binding '" + form->name + "'");
    }
    TypeSynonymTargets completed;
    if (definitions.empty()) return completed;
    for (const auto &form : source.forms()) if (form->kind == Form::Kind::type_synonym &&
                                               !completed.contains(form->name)) {
      std::vector<const Form *> path;
      std::set<const Form *> active;
      const Form *terminal = form.get();
      while (true) {
        if (const auto cached = completed.find(terminal->name); cached != completed.end()) {
          terminal = cached->second;
          break;
        }
        if (!active.insert(terminal).second)
          fail(terminal->at, "type synonym cycle has no defining type");
        path.push_back(terminal);
        const auto &target = *terminal->result_type;
        if (target.kind != Type::named) break;
        const auto next = definitions.find(target.name);
        if (next == definitions.end()) break;
        terminal = next->second;
      }
      for (const auto *synonym : path) completed.emplace(synonym->name, terminal);
    }
    return completed;
  }

  Type resolve_declaration_head(Type type, const TypeSynonymTargets &synonyms) const {
    if (type.kind == Type::named && !type.target)
      if (const auto synonym = synonyms.find(type.name); synonym != synonyms.end())
        return resolve_type(*synonym->second->result_type);
    return resolve_type(std::move(type));
  }

  void register_abstract_types(const SourceModule &source, const TypeSynonymTargets &synonyms) {
    const auto first = program_.abstract_types.size();
    for (const auto &form : source.forms()) if (form->kind == Form::Kind::abstract_type) {
      const bool generic = !form->type_parameters.empty();
      const auto id = generic ? program_.abstract_templates.size() : program_.abstract_types.size();
      const Type type{generic ? Type::abstract_template : Type::abstract_type, form->name, id};
      program_.nominal_ids.emplace(std::pair{type.kind, type.identity}, defining_id(form->at, DeclarationRole::nominal, form->name));
      if (!module_names().types.emplace(form->name, type).second)
        fail(form->at, "duplicate type binding '" + form->name + "'");
      if (generic && form->type_parameters.size() == 1 && form->name == "Iterable" &&
          source.bundled_iterable)
        program_.iterable_template = id;
      if (generic) program_.abstract_templates.push_back({form.get()});
      else program_.abstract_types.push_back({form.get()});
    }
    for (auto &type : std::span(program_.abstract_types).subspan(first)) if (type.source->parent_type) {
      const auto parent = resolve_declaration_head(*type.source->parent_type, synonyms);
      if (parent.kind != Type::abstract_type)
        fail(type.source->at, "an abstract parent must name an abstract type");
      type.parent = parent.identity;
    }
    enum class Visit { unseen, active, complete };
    std::vector<Visit> visited(program_.abstract_types.size() - first);
    for (size_t i = first; i < program_.abstract_types.size(); ++i) {
      std::vector<size_t> path;
      for (std::optional<size_t> type = i; type && *type >= first; type = program_.abstract_types[*type].parent) {
        auto &state = visited[*type - first];
        if (state == Visit::complete) break;
        if (state == Visit::active) fail(program_.abstract_types[*type].source->at, "abstract parent declarations form a cycle");
        state = Visit::active;
        path.push_back(*type);
      }
      for (const auto type : path) visited[type - first] = Visit::complete;
    }
  }
  void register_sum_type(const Form &form) {
    const bool generic = !form.type_parameters.empty();
    const auto identity = generic ? program_.sum_templates.size() : program_.sums.size();
    const auto kind = generic ? Type::sum_template : Type::sum;
    program_.nominal_ids.emplace(std::pair{kind, identity}, defining_id(form.at, DeclarationRole::nominal, form.name));
    if (!module_names().types.emplace(form.name, Type{kind, form.name, identity}).second)
      fail(form.at, "duplicate type binding '" + form.name + "'");
    auto &alternatives = generic
        ? program_.sum_templates.emplace_back(SumTemplate{&form, module_, {}}).alternatives
        : program_.sums.emplace_back(CheckedSum{&form, {}, false, module_}).alternatives;
    for (const auto &alternative : form.sum_alternatives) {
      bind_sum_constructor(alternative.name, {identity, alternatives.size(), generic});
      alternatives.push_back({&alternative, {}});
    }
  }

  // This fixed constructor performs only copies of its public words.
  // Keep the defining header on the schema, including across type aliases.
  void register_word_constructor(const Form &form, CheckedSchema &schema) {
    using K = Expression::Kind;
    if (form.kind != Form::Kind::function || !form.group_parameters || !form.body || form.body->kind != K::block ||
        form.result_type || form.c_linkage || !form.throws_types.empty() || !form.owner_parameters.empty() ||
        form.parameters.size() != schema.fields.size() || form.body->children.size() != schema.fields.size() ||
        schema.word_constructor)
      implementation_gap(form.at, "a product constructor outside the fixed word-copy profile");
    for (size_t i = 0; i < schema.fields.size(); ++i) {
      const auto &field = schema.fields[i];
      const auto &local = form.parameters[i];
      const auto &item = *form.body->children[i];
      const auto &write = item.kind == K::return_tail ? *item.children.front() : item;
      if (field.storage != PlaceKind::value || field.type != Type::uint64 || local.type != Type::uint64 ||
          !local.owner.empty() || !local.declaration_kind.empty() || local.variadic ||
          form.group_parameters->at(i).name != field.source->name ||
          write.kind != K::transfer || write.children.size() != 2 ||
          write.children[0]->kind != K::name || write.children[0]->text != field.source->name ||
          write.children[1]->kind != K::name || write.children[1]->text != local.name)
        implementation_gap(item.at, "a constructor body other than a direct copy of its word parameters");
    }
    schema.word_constructor = &form;
    const auto owner = defining_id(schema.source->at, DeclarationRole::nominal, schema.source->name);
    schema.constructor_family = defining_id(schema.source->at, DeclarationRole::constructor, schema.source->name, owner);
    schema.constructor_method = defining_id(form.at, DeclarationRole::method);
  }

  void register_exception_initializer(const Form &form, const Type &type) {
    const auto &schema = exception_payload_schema(program_, type, form.at);
    if (schema.source->at.source != form.at.source || form.c_linkage || form.exporting || !form.body ||
        form.result_type || !form.result_owner.empty() || !form.type_parameters.empty() ||
        form.explicit_captures || form.conversion ||
        form.kind != Form::Kind::function)
      implementation_gap(form.at, "exception initializer outside the local fixed function profile");

    CheckedMethod method;
    method.source = &form;
    method.uuid = defining_id(form.at, DeclarationRole::method);
    method.module = module_;
    method.definition = program_.methods.size();
    method.exception_initializer = type.identity;
    method.result.type = Type::void_type;
    std::set<std::string> names;
    std::map<std::string, bool> supplied_owners;
    for (const auto &owner : form.owner_parameters) {
      if (owner.root || owner.explicit_parameter)
        implementation_gap(owner.at, "exception initializer requires ordinary owner roles for its arguments");
      if (!names.insert(owner.name).second) fail(owner.at, "duplicate initializer owner name");
    }
    for (const auto &field : schema.fields) {
      if (field.stores_target())
        implementation_gap(field.source->at, "constructor initialization of exception reference fields");
      if (readonly_field(field))
        implementation_gap(field.source->at, "a readonly field in a business exception constructor");
      names.insert(field.source->name);
    }
    for (const auto &parameter : form.parameters) {
      auto argument = resolve_type(parameter.type);
      const auto mode = argument_mode(parameter);
      const bool loan = mode == ArgumentMode::borrowed_ref || mode == ArgumentMode::borrowed_read ||
                        mode == ArgumentMode::borrowed_ptr;
      const bool loan_type = scalar_type(argument) || argument.kind == Type::array ||
          (inline_aggregate_type(argument) && program_.bits_payload(argument)) ||
          (text_type(argument) && mode == ArgumentMode::borrowed_ref && parameter.read_only);
      if (parameter.here || parameter.variadic || parameter.automatic_conversion || parameter.not_init_ref ||
          parameter.selects_caller_place() || !(mode == ArgumentMode::value ? scalar_type(argument) : loan && loan_type))
        implementation_gap(parameter.at, "exception initializer needs a fixed scalar input or an admitted ordinary loan");
      if (loan) {
        if (std::ranges::find(form.owner_parameters, parameter.owner, &OwnerParameter::name) == form.owner_parameters.end())
          fail(parameter.at, "unknown parameter owner '" + parameter.owner + "'");
        supplied_owners[parameter.owner] |= !parameter.read_only;
      }
      if (!names.insert(parameter.name).second)
        fail(parameter.at, "duplicate initializer input or field name '" + parameter.name + "'");
      method.parameters.push_back(std::move(argument));
    }
    for (const auto &owner : form.owner_parameters) {
      const auto actual = supplied_owners.find(owner.name);
      if (actual == supplied_owners.end()) fail(owner.at, "initializer owner requires an input loan");
      if (!owner.read_only && !actual->second)
        fail(owner.at, "readonly inputs require 'const owner " + owner.name + "'");
    }
    if (!schema.fields.empty()) {
      auto &inputs = method.scope_inputs.emplace();
      inputs.parameters = form.parameters;
      inputs.owners = form.owner_parameters;
      // The exception region is independent of every declared input role.
      inputs.owners.push_back({"$exception", {}, form.at, false, true});
    }
    for (const auto &written : form.throws_types) {
      const auto failure = resolve_type(written);
      if (failure.kind != Type::exception) fail(form.at, "throws contracts require selected exception types");
      method.throws_types.push_back(failure);
    }

    auto &initializers = program_.exception_initializers[type.identity];
    if (std::ranges::any_of(initializers, [&](size_t previous) {
          const auto &other = program_.methods[previous];
          return implies(method, other) && implies(other, method) && same_access(method, other) &&
                 implies_owners(method, other) && implies_owners(other, method);
        }))
      fail(form.at, "duplicate initializer signature for '" + form.name + "'");
    initializers.push_back(program_.methods.size());
    program_.methods.push_back(std::move(method));
  }

  std::optional<SumConstructor> sum_initializer(const Form &form) const {
    if (form.symbolic || form.operation || form.named_receiver) return {};
    const auto selected = module_names().constructors.find(form.name);
    if (selected == module_names().constructors.end() || selected->second.generic) return {};
    const SumConstructor constructor{selected->second.nominal, selected->second.alternative};
    const auto &sum = program_.sums.at(constructor.sum);
    if (sum.module != module_ || form.c_linkage || form.exporting || !form.body ||
        !form.type_parameters.empty() || form.owner_parameters.size() > 1 ||
        (form.owner_parameters.empty() ? form.result_type.has_value() || sum.has_reference_fields
                                      : form.owner_parameters.front().read_only) ||
        (!form.parameters.empty() && form.parameters.front().here))
      implementation_gap(form.at, "initializer outside the defining CoD sum constructor profile");
    if (!sum.has_reference_fields) {
      const auto &alternative = sum.alternatives.at(constructor.alternative);
      if (alternative.source->positional || std::ranges::any_of(alternative.fields, [](const auto &field) {
            return field.stores_target() || !scalar_type(field.type);
          }))
        implementation_gap(form.at, "sum constructors need labeled direct scalar fields in this profile");
    }
    return constructor;
  }

  Type expand_field_type(const Type &written, const Location &at, seed::NominalLayouts::Members &members) {
    auto type = resolve_type(written);
    if (!nominal_application(type)) return type;
    type.name = written.name;
    return nominal_layouts_.expand(type, at, members);
  }

  bool resolve_sum_fields(CheckedSum &sum, seed::NominalLayouts::Members &members,
                          CompilationDiagnostics *diagnostics) {
    if (sum.source->parent_type)
      implementation_gap(sum.source->at, "sum conformance to a parent type");
    const auto &nominal = module_names().types.at(sum.source->name);
    bool valid = true;
    for (auto &alternative : sum.alternatives) {
      const bool positional = alternative.source->positional;
      std::set<std::string> names;
      for (const auto &field : alternative.source->fields) {
        const auto checked = check_schema_part(diagnostics, [&] {
          if (!positional && !names.insert(field.name).second)
            fail(field.at, "duplicate field '" + field.name + "' in '" + alternative.source->name.text + "'");
          if (field.raw_target) implementation_gap(field.at, "raw stored targets in sum payloads");
          auto type = expand_field_type(field.type, field.at, members);
          const bool self_edge = !positional && (field.declaration_kind == "ref" || field.declaration_kind == "ptr") &&
              type == nominal;
          const bool text_place = !positional && type == Type::string &&
              (field.declaration_kind.empty() || field.declaration_kind == "val");
          if (!self_edge && ((!field.declaration_kind.empty() && field.declaration_kind != "val") ||
              (!scalar_type(type) && type.kind != Type::product && type.kind != Type::sum && !text_place)))
            implementation_gap(field.at, "sum payload fields outside direct bits, String and same-sum refs or ptrs");
          alternative.fields.push_back({&field, std::move(type), place_kind(!self_edge, field.declaration_kind == "ref")});
          sum.has_reference_fields |= self_edge;
          sum.has_text_fields |= text_place;
        });
        valid &= checked;
        if (diagnostics && !diagnostics->complete()) return false;
      }
    }
    return valid;
  }

  void check_schema_field(CheckedSchema &schema, const Parameter &field, seed::NominalLayouts::Members &members) {
    const auto storage = place_kind(field.declaration_kind.empty() || field.declaration_kind == "val",
                                    field.declaration_kind == "ref");
    auto type = expand_field_type(field.type, field.at, members);
    if (field.raw_target && storage == PlaceKind::pointer) {
      if (schema.source->kind != Form::Kind::data || schema.source->c_data)
        implementation_gap(field.at, "stored raw pointers outside ordinary regional products");
      if (type != Type::void_type && !scalar_type(type) && !inline_aggregate_type(type))
        implementation_gap(field.at, "stored raw pointers require a fixed-layout or erased target");
      schema.bits = false;
      schema.fields.push_back({&field, raw_extent_type(std::move(type)), storage});
      return;
    }
    if (field.raw_target && (storage != PlaceKind::reference || type.kind != Type::array))
      implementation_gap(field.at, "stored raw references require a non-null array target");
    require_ordinary_callable_type(type, field.at);
    if (type.kind == Type::builder_storage) {
      if (schema.source->kind != Form::Kind::data || schema.source->c_data || schema.source->parameters.size() != 1 ||
          storage != PlaceKind::value || !schema.bits)
        fail(field.at, "text builder storage requires the sole inline marker of a lexical product");
      schema.lexical_builder = true;
      schema.bits = false;
      return;
    }
    if (schema.source->c_data && storage != PlaceKind::value)
      fail(field.at, "data \"C\" requires by-value bits fields");
    reject_c_type_payload(type, field.at);
    if (type.kind == Type::region_schema) fail(field.at, "a region schema does not name a field payload type");
    const bool text_place = !schema.source->c_data && schema.source->kind == Form::Kind::data &&
        storage == PlaceKind::value && type == Type::string;
    const bool array_reference = type.kind == Type::array && storage != PlaceKind::value;
    const bool stored_string = schema.source->kind == Form::Kind::data &&
        type == Type::string && storage == PlaceKind::reference && field.read_only;
    const bool abstract_root = schema.source->kind == Form::Kind::region_definition &&
        type.kind == Type::abstract_type && storage == PlaceKind::reference;
    if (!scalar_type(type) && type.kind != Type::product && type.kind != Type::sum &&
        !text_place && !array_reference && !abstract_root && !stored_string)
      implementation_gap(field.at, "field representation for type '" + type_name(type) + "'");
    if (type.kind == Type::sum && storage != PlaceKind::value && !program_.bits_payload(type))
      implementation_gap(field.at, "stored references to a reference-bearing sum");
    schema.bits &= storage == PlaceKind::value && !text_place;
    schema.fields.push_back({&field, std::move(type), storage});
  }

  bool check_schema_fields(CheckedSchema &schema, seed::NominalLayouts::Members &members,
                           CompilationDiagnostics *diagnostics) {
    if (schema.source->native_owner_type) {
      const auto &written = *schema.source->native_owner_type;
      if (written.kind == Type::named && written.name == "handle")
        fail(schema.source->native_owner_at.value_or(schema.source->at), "a dependent handle type needs a nominal parent CType");
      const auto owner = resolve_type(written);
      if (owner.kind != Type::c_type_marker || program_.schemas.at(owner.identity).source->native_owner_type)
        fail(schema.source->at, "a borrowed native handle requires a fieldless owning CType");
      schema.native_owner = owner.identity;
    }
    std::set<std::string> names;
    bool valid = true;
    for (const auto &field : schema.source->parameters) {
      const auto checked = check_schema_part(diagnostics, [&] {
        if (!names.insert(field.name).second)
          fail(field.at, "duplicate field '" + field.name + "' in '" + schema.source->name + "'");
        check_schema_field(schema, field, members);
      });
      valid &= checked;
      if (diagnostics && !diagnostics->complete()) return false;
    }
    return valid;
  }

  Type nominal_recipe_type(Type type, const Form &definition, const Location &at,
                           size_t available_parameters = std::numeric_limits<size_t>::max()) const {
    if (type.kind != Type::named) return type;
    if (!type.target) {
      const auto parameter = std::ranges::find(definition.type_parameters, type.name, &TypeParameter::name);
      if (parameter != definition.type_parameters.end()) {
        if (!type.parameters.empty()) fail(at, "a type parameter cannot take type arguments");
        const auto ordinal = static_cast<size_t>(parameter - definition.type_parameters.begin());
        if (ordinal >= available_parameters) fail(at, "a type default can use only earlier type parameters");
        return apply_element_mode({Type::parameter, parameter->name, ordinal}, type.element_mode);
      }
    }
    const auto found = module_names().types.find(type.name);
    if (!type.target && type.parameters.empty() && found == module_names().types.end()) {
      if (const auto synonym = synonym_targets_.find(type.name); synonym != synonym_targets_.end()) {
        auto canonical = resolve_type(*synonym->second->result_type);
        if (canonical.kind != Type::named) return apply_element_mode(std::move(canonical), type.element_mode);
      }
    }
    if (type.target || found == module_names().types.end())
      fail(at, "unknown generic data field type '" + type.name + "'");
    const auto &selected = found->second;
    if (!nominal_template(selected)) {
      if (!type.parameters.empty()) fail(at, "type '" + type.name + "' does not take type arguments");
      return apply_element_mode(selected, type.element_mode);
    }
    const auto &target = program_.type_family(selected);
    Type application{application_kind(selected.kind), selected.name, selected.identity};
    for (auto &argument : type.parameters)
      application.parameters.push_back(nominal_recipe_type(std::move(argument), definition, at, available_parameters));
    complete_nominal_arguments(application, target);
    if (application.parameters.size() != target.type_parameters.size()) {
      const auto canonical = target.at.filename() + "::" + target.name;
      fail(at, "wrong number of type arguments for '" + type.name + "' (canonical " + canonical + ")");
    }
    return apply_element_mode(std::move(application), type.element_mode);
  }

  void collect_nominal_defaults(const Form &family) const {
    if (nominal_defaults_.contains(&family)) return;
    const auto &parameters = family.type_parameters;
    const auto first = std::ranges::find_if(parameters, [](const auto &parameter) {
      return parameter.default_type.has_value();
    });
    if (first == parameters.end()) return;
    if (!active_nominal_defaults_.insert(&family).second)
      fail(family.at, "cyclic nominal type defaults");
    std::vector<Type> completed;
    try {
      for (auto parameter = first; parameter != parameters.end(); ++parameter) {
        const auto ordinal = static_cast<size_t>(parameter - parameters.begin());
        completed.push_back(nominal_recipe_type(*parameter->default_type, family, parameter->at, ordinal));
      }
    } catch (...) {
      active_nominal_defaults_.erase(&family);
      throw;
    }
    active_nominal_defaults_.erase(&family);
    nominal_defaults_.emplace(&family, std::move(completed));
  }

  void complete_nominal_arguments(Type &type, const Form &family) const {
    if (type.parameters.size() >= family.type_parameters.size()) return;
    // Imported families have completed their defaults before publication.
    collect_nominal_defaults(family);
    supply_nominal_defaults(type, family, nominal_defaults_);
  }

  std::optional<Type> bind_abstract_parent(const Form &definition) const {
    if (!definition.parent_type) return {};
    auto parent = nominal_recipe_type(*definition.parent_type, definition, definition.at);
    if ((parent.kind != Type::abstract_type && parent.kind != Type::abstract_application) ||
        parent.element_mode != ElementMode::unspecified)
      fail(definition.at, "a parent must name an abstract type");
    return parent;
  }

  bool bind_product_template(ProductTemplate &recipe, CompilationDiagnostics *diagnostics) const {
    const auto &definition = *recipe.source;
    if (!check_schema_part(diagnostics, [&] { collect_nominal_defaults(definition); })) return false;
    if (!check_schema_part(diagnostics, [&] { recipe.abstract_parent = bind_abstract_parent(definition); })) return false;
    if (const auto &owner = definition.placement_owner) {
      const auto required = resolve_type(*owner->root);
      if (required.kind != Type::region_schema)
        fail(owner->at, "an owner root requirement needs a named structural region schema");
      recipe.owner_root_schema = required.identity;
    }
    std::set<std::string> names;
    std::vector<CheckedSchema::Field> fields;
    bool valid = true;
    for (const auto &field : definition.parameters) {
      valid &= check_schema_part(diagnostics, [&] {
        if (!names.insert(field.name).second)
          fail(field.at, "duplicate field '" + field.name + "' of '" + definition.name + "'");
        auto type = nominal_recipe_type(field.type, definition, field.at);
        const auto mode = place_kind(field.declaration_kind.empty() || field.declaration_kind == "val",
                                     field.declaration_kind == "ref");
        if (field.raw_target && (mode != PlaceKind::reference ||
            (type.kind != Type::array && type.kind != Type::array_application)))
          implementation_gap(field.at, "raw generic fields outside non-null array references");
        const bool abstract_capture = type.kind == Type::abstract_type && recipe.owner_root_schema &&
            mode == PlaceKind::reference && field.fixed_binding && !field.raw_target;
        const bool stored_string = type == Type::string && mode == PlaceKind::reference && field.read_only;
        if (type.kind != Type::parameter && !nominal_application(type) &&
            !scalar_type(type) && type.kind != Type::product && type.kind != Type::sum &&
            !(type.kind == Type::array && mode != PlaceKind::value) && !abstract_capture && !stored_string)
          implementation_gap(field.at, "field representation for type '" + type_name(type) + "'");
        fields.push_back({&field, std::move(type), mode});
      });
      if (diagnostics && !diagnostics->complete()) return false;
    }
    if (valid) recipe.fields = std::move(fields);
    return valid;
  }

  bool bind_sum_template(SumTemplate &recipe, CompilationDiagnostics *diagnostics) const {
    if (!check_schema_part(diagnostics, [&] { collect_nominal_defaults(*recipe.source); })) return false;
    if (recipe.source->parent_type)
      implementation_gap(recipe.source->at, "generic sum conformance to a parent type");
    bool valid = true;
    for (auto &alternative : recipe.alternatives) {
      std::set<std::string> named;
      for (const auto &field : alternative.source->fields) {
        valid &= check_schema_part(diagnostics, [&] {
          if (!alternative.source->positional && !named.insert(field.name).second)
            fail(field.at, "duplicate field '" + field.name + "' in '" + alternative.source->name.text + "'");
          if (field.raw_target) implementation_gap(field.at, "raw stored targets in generic sums");
          if (!field.declaration_kind.empty() && field.declaration_kind != "val")
            implementation_gap(field.at, "generic sum payload fields outside direct bits storage");
          auto type = nominal_recipe_type(field.type, *recipe.source, field.at);
          alternative.fields.push_back({&field, std::move(type), PlaceKind::value});
        });
        if (diagnostics && !diagnostics->complete()) return false;
      }
    }
    return valid;
  }

  void bind_view_components(CheckedView &shape, seed::NominalLayouts::Members &members) {
    const auto &definition = *shape.source;
    std::set<std::string> names;
    std::vector<CheckedView::Component> components;
    for (const auto &field : definition.parameters) {
      if (!names.insert(field.name).second) fail(field.at, "duplicate lexical record component '" + field.name + "'");
      auto type = nominal_recipe_type(field.type, definition, field.at);
      if (type.kind == Type::lexical_record)
        fail(field.at, "a lexical record is not a component payload or target");
      if (type.kind == Type::array_application && &program_.type_family(type) == &intrinsic_array_family() &&
          type.parameters.size() == 2 && type.parameters[0] == Type::rune && type.parameters[1] == Type::uint32)
        type = nominal_layouts_.expand(type, field.at, members);
      if (field.declaration_kind == "val") {
        if (type.kind != Type::parameter && !nominal_application(type) && !program_.bits_payload(type))
          fail(field.at, "a lexical record value component needs fixed-size bits");
        components.push_back({&field, std::move(type), {}});
      } else {
        const auto &owners = definition.owner_parameters;
        const auto role = std::ranges::find(owners, field.owner, &OwnerParameter::name);
        if (role == owners.end()) fail(field.at, "unknown lexical record owner role '" + field.owner + "'");
        components.push_back({&field, std::move(type), static_cast<size_t>(role - owners.begin())});
      }
    }
    shape.components = std::move(components);
  }

  bool register_nominal_types(const SourceModule &source, CompilationDiagnostics *diagnostics) {
    synonym_targets_ = complete_type_synonym_targets(source);
    const auto &synonyms = synonym_targets_;
    const auto first_abstract_template = program_.abstract_templates.size();
    register_abstract_types(source, synonyms);
    for (const auto &form : source.forms()) {
      if (form->kind != Form::Kind::numeric_brand && form->kind != Form::Kind::opaque_brand) continue;
      const auto backing = resolve_declaration_head(*form->result_type, synonyms);
      if (!integral(backing) && !floating(backing))
        fail(form->at, "brand backing type must be a builtin numeric type");
      const auto kind = form->kind == Form::Kind::numeric_brand ? Type::numeric_brand : Type::opaque_brand;
      Type type{kind, form->name, program_.brand_definitions.size()};
      type.scalar_backing = backing.kind;
      program_.nominal_ids.emplace(std::pair{type.kind, type.identity}, defining_id(form->at, DeclarationRole::nominal, form->name));
      if (!module_names().types.emplace(form->name, type).second)
        fail(form->at, "duplicate type binding '" + form->name + "'");
      program_.brand_definitions.push_back(form.get());
    }
    const auto first = program_.schemas.size();
    const auto first_template = program_.product_templates.size();
    const auto first_sum_template = program_.sum_templates.size();
    const auto first_array_template = program_.array_templates.size();
    const auto first_array = program_.arrays.size();
    const auto first_sum = program_.sums.size();
    const auto first_view = program_.views.size();
    for (const auto &form : source.forms()) {
      if (form->placement_owner && (form->kind != Form::Kind::data || form->c_data))
        implementation_gap(form->placement_owner->at, "structural owner requirements outside CoD product data");
      if (form->kind == Form::Kind::sum_data) {
        register_sum_type(*form);
        continue;
      }
      if (form->kind == Form::Kind::lexical_record) {
        const Type type{Type::lexical_record, form->name, program_.views.size()};
        program_.nominal_ids.emplace(std::pair{type.kind, type.identity}, defining_id(form->at, DeclarationRole::nominal, form->name));
        if (!module_names().types.emplace(form->name, type).second)
          fail(form->at, "duplicate type binding '" + form->name + "'");
        program_.views.push_back({form.get(), module_, {}});
        continue;
      }
      const bool product = form->kind == Form::Kind::data;
      const bool array = form->kind == Form::Kind::array;
      if (form->kind == Form::Kind::enumeration) {
        const auto type = register_enum(*form, resolve_declaration_head(*form->result_type, synonyms));
        program_.nominal_ids.emplace(std::pair{type.kind, type.identity}, defining_id(form->at, DeclarationRole::nominal, form->name));
        if (!module_names().types.emplace(form->name, type).second)
          fail(form->at, "duplicate type binding '" + form->name + "'");
        continue;
      }
      const bool marker = form->kind == Form::Kind::native_handle_type;
      if (!product && !array && !marker && form->kind != Form::Kind::region_definition) continue;
      if (product && (!form->type_parameters.empty() || form->placement_owner)) {
        const Type type{Type::product_template, form->name, program_.product_templates.size()};
        program_.nominal_ids.emplace(std::pair{type.kind, type.identity}, defining_id(form->at, DeclarationRole::nominal, form->name));
        if (!module_names().types.emplace(form->name, type).second)
          fail(form->at, "duplicate type binding '" + form->name + "'");
        program_.product_templates.push_back({form.get(), module_, {}});
        continue;
      }
      if (array && !form->type_parameters.empty()) {
        const Type type{Type::array_template, form->name, program_.array_templates.size()};
        program_.nominal_ids.emplace(std::pair{type.kind, type.identity}, defining_id(form->at, DeclarationRole::nominal, form->name));
        if (!module_names().types.emplace(form->name, type).second)
          fail(form->at, "duplicate type binding '" + form->name + "'");
        program_.array_templates.push_back({form.get(), {}, {}});
        continue;
      }
      const auto kind = array ? Type::array : marker ? Type::c_type_marker : product ? Type::product : Type::region_schema;
      if (form->parent_type && (!product || form->c_data))
        implementation_gap(form->at, "a parent type on this data layout");
      std::optional<size_t> abstract_parent;
      bool exception = false, checked = false;
      if (form->parent_type) {
        const auto parent = resolve_declaration_head(*form->parent_type, synonyms);
        checked = parent == exception_type(0);
        exception = checked || parent == exception_type(error_root_id);
        if (parent.kind == Type::abstract_type) abstract_parent = parent.identity;
        else if (!exception) {
          if (parent.kind == Type::exception)
            implementation_gap(form->at, "library-defined exception inheritance beyond the Exception and Error roots");
          fail(form->at, "a data parent must name an abstract type, Exception or Error");
        }
      }
      const auto type = exception ? program_.append_exception_type(*form, checked)
          : Type{kind, form->name, array ? program_.arrays.size() : program_.schemas.size()};
      program_.nominal_ids.emplace(std::pair{type.kind, type.identity}, defining_id(form->at, DeclarationRole::nominal, form->name));
      if (!module_names().types.emplace(form->name, type).second)
        fail(form->at, "duplicate type binding '" + form->name + "'");
      if (array) program_.arrays.push_back({form.get(), *form->index_type, *form->result_type});
      else if (!exception) {
        program_.schemas.push_back({form.get(), {}, kind == Type::product});
        if (abstract_parent) {
          program_.schemas.back().abstract_parents.push_back(*abstract_parent);
          nominal_layouts_.register_concrete_discriminator(program_.schemas.back());
        }
      }
    }
    // Nominal declarations and imported types supply identities to every
    // completed synonym before any field layout or callable signature uses it.
    for (const auto &form : source.forms()) if (form->kind == Form::Kind::type_synonym) {
      const auto &target = *synonyms.at(form->name);
      const auto canonical = resolve_type(*target.result_type);
      if (canonical.kind == Type::named)
        fail(target.at, "unknown type synonym target '" + canonical.name + "'");
      if (!module_names().types.emplace(form->name, canonical).second)
        fail(form->at, "duplicate type binding '" + form->name + "'");
    }
    for (size_t id = first_abstract_template; id < program_.abstract_templates.size(); ++id) {
      auto &recipe = program_.abstract_templates[id];
      if (!check_schema_part(diagnostics, [&] {
        collect_nominal_defaults(*recipe.source);
        recipe.parent = bind_abstract_parent(*recipe.source);
      })) return false;
    }
    for (size_t id = first_template; id < program_.product_templates.size(); ++id)
      if (!bind_product_template(program_.product_templates[id], diagnostics)) return false;
    for (size_t id = first_sum_template; id < program_.sum_templates.size(); ++id)
      if (!bind_sum_template(program_.sum_templates[id], diagnostics)) return false;
    for (size_t id = first_array_template; id < program_.array_templates.size(); ++id) {
      auto &recipe = program_.array_templates[id];
      if (!check_schema_part(diagnostics, [&] {
        const auto &form = *recipe.source;
        collect_nominal_defaults(form);
        recipe.index = nominal_recipe_type(*form.index_type, form, form.at);
        recipe.element = nominal_recipe_type(*form.result_type, form, form.at);
      })) return false;
    }
    seed::NominalLayouts::Members members;
    UnavailableLayouts unavailable;
    const auto end_sum = program_.sums.size(), end_product = program_.schemas.size(), end_array = program_.arrays.size();
    for (size_t id = first_sum; id < end_sum; ++id) {
      auto staged = program_.sums[id];
      if (resolve_sum_fields(staged, members, diagnostics)) program_.sums[id] = std::move(staged);
      else unavailable.emplace(Type::sum, id);
      if (diagnostics && !diagnostics->complete()) return false;
    }
    struct ArrayDraft {
      CheckedArray definition;
      bool index_ready;
      bool element_ready;
    };
    std::vector<ArrayDraft> arrays;
    for (size_t id = first_array; id < end_array; ++id) {
      const auto &array = program_.arrays[id];
      auto &draft = arrays.emplace_back(ArrayDraft{array, false, false});
      draft.index_ready = check_schema_part(diagnostics, [&] {
        auto index = resolve_type(array.index);
        check_array_index(index, array.source->at);
        draft.definition.index = std::move(index);
      });
      if (diagnostics && !diagnostics->complete()) return false;
      draft.element_ready = check_schema_part(diagnostics, [&] {
        auto element = expand_field_type(array.element, array.source->at, members);
        check_array_element_type(element, array.source->at);
        draft.definition.element = std::move(element);
      });
      if (diagnostics && !diagnostics->complete()) return false;
    }
    for (size_t id = first; id < end_product; ++id) {
      auto staged = program_.schemas[id];
      const auto &form = *staged.source;
      const bool recoverable = form.kind == Form::Kind::data && !form.c_data && !form.parent_type;
      if (!recoverable && diagnostics && !diagnostics->continue_work()) return false;
      if (check_schema_fields(staged, members, recoverable ? diagnostics : nullptr)) program_.schemas[id] = std::move(staged);
      else unavailable.emplace(Type::product, id);
      if (diagnostics && !diagnostics->complete()) return false;
    }
    if (!complete_nominal_layouts(program_, first, first_sum, unavailable, diagnostics)) return false;
    bool valid = unavailable.empty();
    for (size_t offset = 0; offset < arrays.size(); ++offset) {
      auto &draft = arrays[offset];
      const auto &element = draft.definition.element;
      if (draft.element_ready && !unavailable.contains({element.kind, element.identity}) &&
          (element.kind == Type::product || element.kind == Type::sum)) {
        draft.element_ready = check_schema_part(diagnostics, [&] {
          check_array_element_layout(program_, draft.definition);
        });
        if (diagnostics && !diagnostics->complete()) return false;
      }
      if (draft.index_ready && draft.element_ready && !unavailable.contains({element.kind, element.identity}))
        program_.arrays[first_array + offset] = std::move(draft.definition);
      else valid = false;
    }
    for (size_t id = first_view; id < program_.views.size(); ++id) {
      valid &= check_schema_part(diagnostics, [&] { bind_view_components(program_.views[id], members); });
      if (diagnostics && !diagnostics->complete()) return false;
    }
    valid &= complete_array_member_layouts(program_, end_array, unavailable, diagnostics);
    if (valid) nominal_layouts_.publish(members);
    return valid;
  }

  bool native_record_layout(const Type &type, const Location &at) const {
    if (!indexed_product(type, at)) return false;
    const auto &fields = program_.schemas.at(type.identity).fields;
    return !fields.empty() && std::ranges::all_of(fields, [](const auto &field) {
      return cod_provider_member_name(field.source->name.c_str());
    });
  }
  bool native_graph_record(const Type &type, bool read_only, const Location &at) const {
    const auto &schema = product_schema(type, at);
    return !schema.owner_root_schema &&
        std::ranges::any_of(schema.fields, &CheckedSchema::Field::stores_target) &&
        std::ranges::all_of(schema.fields, [&](const auto &field) {
          if (!cod_provider_member_name(field.source->name.c_str())) return false;
          if (field.storage == PlaceKind::value) return field.type == Type::uint64;
          if (field.type.kind == Type::array) {
            const auto &array = program_.arrays.at(field.type.identity);
            return read_only && field.storage == PlaceKind::reference && !field.source->raw_target &&
                   array.index == Type::uint64 && array.element == Type::uint64;
          }
          if (!native_record_layout(field.type, at)) return false;
          return std::ranges::all_of(program_.schemas.at(field.type.identity).fields,
              [](const auto &child) { return child.type == Type::uint64; });
        });
  }
  void check_native_array(const Type &type, bool read_only, const Location &at) const {
    const auto &array = program_.arrays.at(type.identity);
    const bool readonly_bits = read_only && numeric(array.element) && !branded(array.element);
    if (brand_backing(array.index) != Type::uint64 || (!readonly_bits && !native_record_layout(array.element, at)))
      implementation_gap(at, "C array loans outside the UInt64-indexed scalar and numeric record profile");
  }
  void constrain_native_owner(std::map<std::string, size_t> &roles, const Parameter &parameter, const Type &type) const {
    const auto owner = program_.schemas.at(type.identity).native_owner.value_or(type.identity);
    const auto [known, inserted] = roles.try_emplace(parameter.owner, owner);
    if (!inserted && known->second != owner)
      fail(parameter.at, "native owner role '" + parameter.owner + "' requires one CType, found '" +
           program_.schemas.at(known->second).source->name + "' and '" + program_.schemas.at(owner).source->name + "'");
  }
  static void check_native_enum(const Type &type, const Location &at) {
    if (type == Type::int8_backing) implementation_gap(at, "Int8 at a C boundary");
  }

  std::vector<CheckedNativeInput> checked_native_inputs(const Form &form, const std::string &boundary,
                                                        bool readonly_views = false,
                                                        std::optional<size_t> retained_parent = {},
                                                        size_t first_operand = 0) const {
    std::vector<CheckedNativeInput> inputs;
    std::set<std::string> names;
    std::map<std::string, size_t> native_owners;
    for (const auto &parameter : std::span(form.parameters).subspan(first_operand)) {
      if (!names.insert(parameter.name).second) fail(parameter.at, "duplicate " + boundary + " parameter name");
      if (parameter.selects_caller_place())
        implementation_gap(parameter.at, "a caller's direct place at a C boundary");
      if (parameter.here || parameter.variadic || parameter.automatic_conversion)
        implementation_gap(parameter.at, "here, variadic or conversion parameters of a " + boundary);
      const auto type = resolve_type(parameter.type);
      check_native_enum(type, parameter.at);
      std::optional<size_t> role;
      const bool handle = parameter.declaration_kind == "handle";
      const bool view = readonly_views && parameter.declaration_kind == "ref" &&
          (type.kind == Type::array || type.kind == Type::product || (first_operand && type == Type::uint8));
      const bool graph_record = view && first_operand &&
          type.kind == Type::product && native_graph_record(type, parameter.read_only, parameter.at);
      const bool text = text_type(type) && (form.body || readonly_views);
      if (retained_parent == inputs.size()) {
        if (type.kind != Type::c_type_marker) fail(parameter.at, "C constructor parent requires a 'handle type' name");
        inputs.push_back({type, {}});
        continue;
      }
      if (parameter.owner == "handle") {
        if (!readonly_views || (!handle && (!view || !parameter.read_only)))
          implementation_gap(parameter.at, "this use of the native 'handle' owner");
        if (handle && type.kind != Type::c_type_marker) fail(parameter.at, "handle parameter requires a 'handle type' name");
        if (type.kind == Type::array) check_native_array(type, true, parameter.at);
        if (type.kind == Type::product && !native_record_layout(type, parameter.at))
          implementation_gap(parameter.at, "C record loans outside the numeric record profile");
        inputs.push_back({type, {}, true});
        continue;
      }
      if (handle || view || text) {
        const auto owner = std::ranges::find(form.owner_parameters, parameter.owner, &OwnerParameter::name);
        if (owner == form.owner_parameters.end() || owner->root || owner->explicit_parameter)
          fail(parameter.at, "C borrow requires a declared owner");
        if (handle && type.kind != Type::c_type_marker)
          fail(parameter.at, "handle parameter requires a 'handle type' name");
        if (handle) constrain_native_owner(native_owners, parameter, type);
        if (text && (argument_mode(parameter) != ArgumentMode::borrowed_ref || !owner->read_only || !parameter.read_only))
          fail(parameter.at, "C text parameters require readonly loans under a const owner");
        if (view) {
          const bool writable_bytes = !first_operand && type.kind == Type::array &&
              program_.arrays.at(type.identity).element == Type::uint8;
          if (!owner->read_only || (!parameter.read_only && !writable_bytes && !graph_record))
            implementation_gap(parameter.at, "this target access for a C operation loan");
          if (type.kind == Type::array) check_native_array(type, true, parameter.at);
          else if (type.kind == Type::product && !graph_record && !native_record_layout(type, parameter.at))
            implementation_gap(parameter.at, "C record loans outside the numeric record profile");
        }
        if (readonly_views && handle && parameter.read_only && !owner->read_only)
          fail(parameter.at, "a readonly native handle cannot establish a writable provider owner");
        role = std::distance(form.owner_parameters.begin(), owner);
      } else {
        if (!parameter.owner.empty() || (parameter.declaration_kind != "val" && !parameter.declaration_kind.empty()))
          fail(parameter.at, boundary + (readonly_views ? " parameters receive bits, a borrowed handle or a readonly view"
                                                         : " parameters receive bits or a borrowed handle"));
        reject_c_type_payload(type, parameter.at);
        if (type.kind == Type::exception) fail(parameter.at, "an exception object is not a " + boundary + " bits argument");
        if (!scalar_type(type) || branded(type))
          implementation_gap(parameter.at, boundary + " bits arguments outside the generated scalar profile");
      }
      inputs.push_back({type, role, false, !view || parameter.read_only, graph_record});
    }
    for (size_t i = 0; i < form.owner_parameters.size(); ++i)
      if (std::ranges::none_of(inputs, [&](const auto &input) { return input.owner == i; }))
        implementation_gap(form.owner_parameters[i].at, "a " + boundary + " owner without a supplying borrow");
    return inputs;
  }
  void register_native_constructor(const Form &form, const SourceModule &source) {
    const auto handle = resolve_type(Type{Type::named, form.name});
    if (handle.kind != Type::c_type_marker)
      implementation_gap(form.at, "a C operation without an explicit result or a fieldless CType constructor");
    const auto *declaration = program_.schemas.at(handle.identity).source;
    if (std::ranges::none_of(source.forms(), [&](const auto &candidate) { return candidate.get() == declaration; }))
      implementation_gap(form.at, "C constructors declared outside their handle type's defining module");
    if (form.symbolic || form.operation || form.result_type || !form.type_parameters.empty() || form.explicit_captures)
      fail(form.at, "a C handle constructor requires a named, bodyless declaration without an explicit result or type parameters");
    if (std::ranges::any_of(program_.native_constructors, [&](const auto &existing) { return existing.handle == handle; }))
      implementation_gap(form.at, "multiple C constructor declarations for '" + handle.name + "'");
    const auto within = std::ranges::find_if(form.parameters, [](const auto &parameter) {
      return parameter.declaration_kind == "handle" && parameter.name == "within" && parameter.owner.empty();
    });
    std::optional<size_t> retained_parent;
    if (within != form.parameters.end()) retained_parent = std::distance(form.parameters.begin(), within);
    CheckedNativeConstructor constructor{
        &form, handle, checked_native_inputs(form, "C constructor", false, retained_parent), {}, {}, retained_parent};
    if (const auto parent = program_.schemas.at(handle.identity).native_owner) {
      if (retained_parent) fail(within->at, "a C constructor parent requires an owning handle type");
      constructor.parent = Type{Type::c_type_marker, program_.schemas.at(*parent).source->name, *parent};
    }
    if (!form.throws_types.empty()) {
      const auto type = resolve_type(form.throws_types.front());
      if (!nominal_exception(type)) implementation_gap(form.at, "C constructor failures other than a concrete library-defined exception");
      const auto &schema = scalar_exception_schema(program_, type, form.at);
      if (schema.has_enum_storage)
        implementation_gap(form.at, "C constructor failure payload with enumeration storage");
      for (const auto &field : schema.fields)
        if (!cod_provider_member_name(field.source->name.c_str())) implementation_gap(field.source->at, "a reserved C name in a generated failure payload");
      constructor.failure = type;
    }
    program_.native_constructors.push_back(std::move(constructor));
  }
  void add_native_operation(CheckedNativeOperation native) {
    const auto &form = *native.contract.source;
    check_native_enum(*native.contract.result.type, form.at);
    if (!module_names().native_operations.emplace(form.name, program_.native_operations.size()).second)
      fail(form.at, "conflicting native provider name '" + form.name + "'");
    program_.native_operations.push_back(std::move(native));
  }
  void register_native_call(const Form &form) {
    const auto result = form.result_type ? resolve_type(*form.result_type) : Type{Type::void_type};
    if (form.symbolic || form.operation || form.explicit_captures || !form.type_parameters.empty() ||
        !form.result_owner.empty() || !form.throws_types.empty() ||
        (result != Type::boolean && result != Type::uint8 && result != Type::uint64 &&
         result != Type::int32 && result != Type::void_type && result.kind != Type::enumeration))
      implementation_gap(form.at, "C operation needs a supported nonthrowing scalar or void result");
    CheckedNativeOperation native;
    native.contract.source = &form;
    native.contract.uuid = defining_id(form.at, DeclarationRole::native);
    native.contract.module = module_;
    native.contract.result.type = result;
    native.inputs = checked_native_inputs(form, "C operation", true);
    add_native_operation(std::move(native));
  }
  void register_native_here(const Form &form) {
    const auto result = resolve_type(*form.result_type);
    if (form.symbolic || form.operation || form.explicit_captures || !form.type_parameters.empty() ||
        !form.result_owner.empty() || !form.throws_types.empty() ||
        (result != Type::uint8 && result.kind != Type::enumeration) ||
        form.parameters.size() < 2)
      implementation_gap(form.at, "C here providers outside the array loan and scalar feedback profile");
    CheckedNativeOperation native;
    native.inputs = checked_native_inputs(form, "C here operation", true, {}, 1);
    const auto &handle = native.inputs.front();
    if (handle.type.kind != Type::c_type_marker || !handle.owner)
      implementation_gap(form.at, "C here provider requires one borrowed handle with an established owner");
    if (program_.schemas.at(handle.type.identity).native_owner)
      implementation_gap(form.parameters[1].at, "native here operations supplied by an attached child handle");
    for (size_t i = 1; i < native.inputs.size(); ++i)
      if (native.inputs[i].type.kind != Type::array &&
          !native.inputs[i].graph_record &&
          !(native.inputs[i].type == Type::uint8 && native.inputs[i].borrows()))
        implementation_gap(form.parameters[i + 1].at,
                           "C here operation operands outside the supplier handle and readonly array or byte loans");
    const auto &role = form.owner_parameters.at(*handle.owner);
    auto &contract = native.contract;
    contract.source = &form;
    contract.uuid = defining_id(form.at, DeclarationRole::native);
    contract.module = module_;
    contract.result.type = result;
    contract.here.push_back(here_contract(contract, form.parameters.front()));
    const auto &here = contract.here.front();
    if (here.inputs.empty() || here.labelled || !here.here.empty() || here.feedback || here.result.owner)
      implementation_gap(form.at, "C here provider requires an ordered array callback with a scalar feedback value");
    if (here.result.type != result)
      fail(form.at, "C here feedback and provider result require the same scalar type");
    for (const auto &input : here.inputs) {
      if (input.type.kind != Type::array || input.mode != ArgumentMode::borrowed_ref)
        implementation_gap(form.at, "C here offer without an ordinary array loan");
      if (input.owner != *handle.owner + 1) {
        const auto &array = program_.arrays.at(input.type.identity);
        if (here.inputs.size() != 1 || native.inputs.size() != 2 || !native.inputs[1].owner ||
            input.owner != *native.inputs[1].owner + 1 || native.inputs[1].type != input.type ||
            !input.read_only || !native.inputs[1].read_only || array.storage != PlaceKind::value ||
            (array.element != Type::uint8 && array.element != Type::uint64))
          implementation_gap(form.at, "C here managed offer requires a compatible whole-array input");
        native.returns_managed_array = true;
      }
      if (!native.returns_managed_array && role.read_only && !input.read_only)
        fail(form.at, "a readonly native owner cannot supply a writable array loan");
      check_native_array(input.type, input.read_only, form.at);
    }
    add_native_operation(std::move(native));
  }
  void check_native_type_names() const {
    std::map<std::string_view, size_t> handles;
    const auto record = [&](const Type &type, const Location &at) {
      const auto [entry, inserted] = handles.try_emplace(type.name, type.identity);
      if (!inserted && entry->second != type.identity)
        implementation_gap(at, "distinct C handle types with the same generated C name '" + type.name + "'");
    };
    for (const auto &constructor : program_.native_constructors) {
      record(constructor.handle, constructor.source->at);
      if (constructor.parent) record(*constructor.parent, constructor.source->at);
      for (const auto &input : constructor.inputs)
        if (input.type.kind == Type::c_type_marker) record(input.type, constructor.source->at);
    }
    std::set<std::string_view> entries;
    for (const auto &entry : program_.native_entries) {
      const auto &form = *program_.methods.at(entry.method).source;
      if (!entries.insert(form.name).second) fail(form.at, "conflicting C entry name '" + form.name + "'");
      for (const auto &input : entry.inputs) if (input.owner) record(input.type, form.at);
    }
    std::set<std::string_view> operations;
    for (const auto &native : program_.native_operations) {
      const auto &form = *native.contract.source;
      if (!operations.insert(form.name).second) fail(form.at, "conflicting C provider name '" + form.name + "'");
      for (const auto &input : native.inputs)
        if (input.type.kind == Type::c_type_marker) record(input.type, form.at);
    }
  }

  static std::optional<cod_lang_export_kind> text_storage_kind(std::string_view name) {
#define COD_LANG_TEXT_KIND(key, spelling, kind, id) if (name == #spelling) return COD_LANG_ ## kind ## _EXPORT;
    COD_LANG_TEXT_INTRINSICS(COD_LANG_TEXT_KIND)
#undef COD_LANG_TEXT_KIND
    return {};
  }
  struct Fulfillment { const Form *block; size_t family; };

  // The seed translates the fixed loan operations. The booter owns
  // general constraint solving and conditional implementation selection.
  void register_knowhow_operation(const Form &block, const Form &op, bool declaring,
                                  std::map<const Form *, Fulfillment> &implementations) {
    const auto &head = *block.knowhow;
    if (op.symbolic || (op.operation && op.name != "==") || op.named_receiver || op.c_linkage || op.conversion ||
        !op.grouped_methods.empty() || !op.throws_types.empty() || !op.captures.empty() ||
        op.type_parameters.size() != block.type_parameters.size() || !op.result_type ||
        !op.result_owner.empty() || (op.parameters.size() != 2 && op.parameters.size() != 1) ||
        op.owner_parameters.size() != op.parameters.size())
      implementation_gap(op.at, "knowhow outside a two-loan scalar operation");
    std::set<std::string> roles;
    for (const auto &role : op.owner_parameters) {
      if (!role.read_only || role.root) implementation_gap(role.at, "knowhow requires readonly owner roles");
      roles.insert(role.name);
    }
    for (const auto &input : op.parameters) {
      if (input.here || input.selects_caller_place() || input.variadic || input.default_initializer ||
          input.automatic_conversion || argument_mode(input) != ArgumentMode::borrowed_ref ||
          !input.read_only || !roles.erase(input.owner))
        fail(input.at, "expected two independent readonly knowhow inputs");
    }
    auto &names = module_names();
    const auto selected = names.knowhow_heads.find(block.name);
    if (declaring) {
      if (selected == names.knowhow_heads.end() &&
          (names.binds_other_than_enum_member(block.name) || names.enum_members.contains(block.name)))
        fail(block.at, "expected a knowhow head for '" + block.name + "'");
      if (op.body || !block.type_parameters.empty())
        fail(block.at, "a knowhow implementation needs an imported head");
      std::map<std::string, size_t> binders;
      for (const auto &term : head.arguments)
        if (term.kind != Type::named || !term.parameters.empty() || term.target ||
            !binders.emplace(term.name, binders.size()).second)
          fail(block.at, "expected distinct knowhow type parameters");
      KnowhowRequirement requirement{&op, binders.size(), {}, resolve_type(*op.result_type)};
      if (requirement.result.kind != Type::enumeration && requirement.result != Type::boolean &&
          requirement.result != Type::uint64)
        implementation_gap(op.at, "expected a scalar knowhow result");
      for (const auto &input : op.parameters) {
        const auto position = binders.find(input.type.name);
        if (input.type.kind != Type::named || !input.type.parameters.empty() || input.type.target ||
            position == binders.end()) implementation_gap(input.at, "expected a knowhow input type parameter");
        requirement.input_binders.push_back(position->second);
      }
      requirement.uuid = defining_id(block.at, DeclarationRole::knowhow, block.name);
      const auto family = register_family({}, op.at, op.operation ? op.name : "", op.name, requirement.uuid);
      auto &original = program_.families[family];
      original.requirement = &op;
      const auto [primary, first] = names.knowhow_heads.emplace(block.name, family);
      if (first) {
        const auto local_head = [&](const Type &application, const Location &at) {
          const auto prior = names.knowhow_heads.find(application.name);
          if (prior == names.knowhow_heads.end() || prior == primary || binders.size() != 1 ||
              application.parameters.size() != 1 || application.parameters.front().kind != Type::named ||
              !binders.contains(application.parameters.front().name))
            implementation_gap(at, "expected a prior local head on the same unary binder");
          const auto &target = program_.families.at(prior->second);
          if (target.module != module_ || knowhow_requirements_.at(target.origin).arity != 1)
            implementation_gap(at, "expected a locally defined unary head");
          return prior->second;
        };
        for (const auto &[application, name] : head.references) {
          const auto view = local_head(application, name.at);
          const auto operation = program_.families.at(view).declared_operation(program_.families, view, name.text);
          if (!operation) implementation_gap(name.at, "expected a locally defined knowhow operation");
          original.shared.push_back({*operation});
        }
        for (const auto &[at, application] : block.knowhow_constraints) {
          if (original.prerequisite_head) implementation_gap(at, "multiple head prerequisites");
          original.prerequisite_head = local_head(application, at);
        }
      } else program_.families.at(primary->second).additional_operations.push_back(family);
      names.declared_operations.emplace(&op, family);
      const auto [previous, fresh] = names.callables.emplace(op.name, family);
      if (!fresh) {
        if (!knowhow_requirements_.contains(program_.families[previous->second].origin))
          fail(op.at, "knowhow operation conflicts with an existing binding");
        names.callables.erase(previous);
        names.ambiguous_operations.insert(op.name);
      } else if (names.ambiguous_operations.contains(op.name)) names.callables.erase(previous);
      knowhow_requirements_.emplace(family, std::move(requirement));
      return;
    }

    const auto &primary = program_.families.at(program_.families.at(selected->second).origin);
    if (primary.module != module_ && !primary.additional_operations.empty())
      implementation_gap(op.at, "extending a foreign multi-operation knowhow");
    const auto member = primary.declared_operation(program_.families, selected->second, op.name);
    if (!member) fail(op.at, "unknown knowhow operation");
    const auto origin = program_.families.at(*member).origin;
    if (program_.families.at(origin).module != module_ && !names.imported_heads.contains(block.name))
      fail(block.at, "knowhow fulfillment requires import");
    const auto &requirement = knowhow_requirements_.at(origin);
    if (head.arguments.size() != requirement.arity || !op.body || op.name != requirement.operation->name ||
        (requirement.operation->kind == Form::Kind::function && op.kind != Form::Kind::function))
      fail(op.at, "implementation does not fulfill the selected knowhow operation");
    // All the local blocks extend one view. Retain the imported methods
    // and their original family when adding another concrete input type.
    const auto prior = *member;
    const auto family = program_.families[prior].module == module_ ? prior : import_family(prior, op.at);
    if (selected->second == prior) selected->second = family;
    if (program_.families[origin].module == module_) {
      names.declared_operations.emplace(&op, family);
    } else {
      const auto [binding, inserted] = names.callables.emplace(op.name, family);
      if (!inserted && binding->second != family && binding->second != prior)
        implementation_gap(op.at, "knowhow operation conflicts with an existing selection");
      binding->second = family;
    }
    implementations.emplace(&op, Fulfillment{&block, family});
  }

  void check_knowhow_signature(const Form &block, const CheckedMethod &method) const {
    const auto origin = program_.families.at(*method.family).origin;
    const auto &requirement = knowhow_requirements_.at(origin);
    if (method.result.type != requirement.result || method.parameters.size() != requirement.input_binders.size())
      fail(method.source->at, "implementation does not preserve the knowhow signature");
    for (size_t i = 0; i < method.parameters.size(); ++i) {
      const auto &term = block.knowhow->arguments.at(requirement.input_binders[i]);
      if (method.parameters[i] != resolve_type(term, &method))
        fail(method.source->parameters[i].at, "input does not match the knowhow application");
    }
  }

  bool register_module(const SourceProgram &program, const SourceModule &source,
                       std::optional<size_t> &print_symbol,
                       CompilationDiagnostics *diagnostics) {
    const auto &forms = source.forms();
    std::set<std::string_view> fresh_symbols;
    for (const auto &form : forms)
      if (form->kind == Form::Kind::symbol || form->explicit_procedure_symbol) fresh_symbols.insert(form->name);
    for (const auto &form : forms) {
      const auto dependency = source.dependencies.find(form.get());
      if (dependency == source.dependencies.end()) continue;
      if (program.bundled_os == dependency->second && form->selection == Form::Selection::named &&
          (form->name == "argv" || form->name == "exit")) {
        if ((form->kind != Form::Kind::using_resource && form->kind != Form::Kind::import_resource) ||
            form->using_symbol || form->selected_members || form->exporting)
          fail(form->at, "seed needs an ordinary named selection from os");
        const auto selected = form->name == "argv" ? HostedSelection::arguments : HostedSelection::exit;
        if (module_names().binds_other_than_enum_member(form->alias) ||
            !module_names().host_selections.emplace(form->alias, selected).second)
          fail(form->at, "duplicate host selection '" + form->alias + "'");
        continue;
      }
      select_module_resource(source, *form, dependency->second,
                             program.modules[dependency->second].path, fresh_symbols);
    }
    for (const auto &form : forms) {
      if (form->path.starts_with("std:") && form->selection != Form::Selection::named) {
        if (form->selection == Form::Selection::defaults)
          fail(form->at, "intrinsic module has no default exports; select names explicitly");
        implementation_gap(form->at, "complete selection of an intrinsic catalog module");
      }
      if ((form->kind == Form::Kind::using_resource || form->kind == Form::Kind::import_resource) &&
          form->path == COD_LANG_COMPILER_WORKSPACE_MODULE) {
        if (form->using_symbol || form->selected_members || form->exporting || form->name != COD_LANG_WORKSPACE_LIMIT_NAME ||
            !module_names().workspace_limit_selections.insert(form->alias).second)
          fail(form->at, "invalid private workspace limit selection");
        continue;
      }
      if ((form->kind == Form::Kind::using_resource || form->kind == Form::Kind::import_resource) &&
          form->path == COD_LANG_OS_STORAGE_MODULE) {
        const bool uuid_io = program.bundled_uuid == module_ && form->name == COD_LANG_RAISE_LOOKUP_IO_NAME;
        if ((!uuid_io && program.bundled_os_path != module_) || form->using_symbol || form->selected_members || form->exporting)
          fail(form->at, "operation belongs to a bundled host implementation");
        std::optional<cod_lang_export_kind> kind;
        if (form->name == COD_LANG_RAISE_LOOKUP_IO_NAME) kind = COD_LANG_RAISE_LOOKUP_IO_EXPORT;
        if (form->name == COD_LANG_RAISE_LOOKUP_OOM_NAME) kind = COD_LANG_RAISE_LOOKUP_OOM_EXPORT;
        if (!kind || !module_names().intrinsic_operations.emplace(form->alias, *kind).second)
          fail(form->at, "invalid private path operation selection");
        continue;
      }
      if ((form->kind == Form::Kind::using_resource || form->kind == Form::Kind::import_resource) &&
          form->path == COD_LANG_TEXT_STORAGE_MODULE && !form->using_symbol) {
        if (form->selected_members) implementation_gap(form->at, "member selection outside an enum");
        const auto kind = text_storage_kind(form->name);
        if (!kind) fail(form->at, "unknown text storage selection '" + form->name + "'");
        if (kind != COD_LANG_BUILDER_STORAGE_EXPORT) {
          if (form->exporting) implementation_gap(form->at, "re-exporting a private text storage primitive");
          if (!module_names().intrinsic_operations.emplace(form->alias, *kind).second)
            fail(form->at, "duplicate text storage selection");
          continue;
        }
        const Type type{Type::builder_storage, form->name};
        if (!module_names().types.emplace(form->alias, type).second)
          fail(form->at, "duplicate text storage selection");
        if (form->exporting) {
          ModuleNames::Resource resource{};
          resource.kind = ModuleNames::Resource::Kind::type;
          resource.type = type;
          publish(form->alias, resource, form->at);
        }
      }
      if ((form->kind != Form::Kind::using_resource && form->kind != Form::Kind::import_resource) || form->path != COD_LANG_EXCEPTION_MODULE || form->using_symbol) continue;
      if (form->selected_members) implementation_gap(form->at, "member selection outside an enum");
      const auto found = std::find_if(exception_categories.begin(), exception_categories.end(), [&](const ExceptionDescriptor &entry) { return form->name == entry.name; });
      if (found == exception_categories.end()) fail(form->at, "unknown intrinsic exception selection '" + form->name + "'");
      const auto type = exception_type(exception_id(found->category));
      if (!module_names().types.emplace(form->alias, type).second) fail(form->at, "duplicate exception type selection");
      if (form->exporting) {
        ModuleNames::Resource resource{};
        resource.kind = ModuleNames::Resource::Kind::type;
        resource.type = type;
        publish(form->alias, resource, form->at);
      }
      program_.exception_values = true;
    }
    const auto first_local_abstract = program_.abstract_templates.size();
    const auto first_local_schema = program_.schemas.size();
    const auto first_local_array = program_.arrays.size();
    if (!register_nominal_types(source, diagnostics)) return false;
    std::vector<const Form *> definitions;
    std::map<const Form *, Fulfillment> implementations;
    std::vector<std::pair<size_t, const Token *>> region_references;
    for (const auto &form : forms) {
      if (source.dependencies.contains(form.get())) continue;
      if (form->kind == Form::Kind::compiler_default) continue;
      if (form->kind == Form::Kind::knowhow) {
        if (form->knowhow->rule != Form::Knowhow::Rule::none) continue;
        const bool declaring = !module_names().knowhow_heads.contains(form->name);
        if (declaring && !form->knowhow->minimums.empty()) {
          // Keep the head's own identity and bind its references after
          // registration of the complete ordinary families.
          const auto &head = *form->knowhow;
          if (head.arguments.size() != 1 || !head.operations.empty() || !head.references.empty() ||
              !form->knowhow_constraints.empty())
            implementation_gap(form->at, "expected a unary head referencing local free operations");
          const auto index = register_family({}, form->at, "");
          auto &entry = program_.families.at(index);
          entry.uuid = defining_id(form->at, DeclarationRole::knowhow, form->name);
          module_names().knowhow_heads.emplace(form->name, index);
          knowhow_requirements_.emplace(index, KnowhowRequirement{nullptr, 1, {}, {}, entry.uuid});
          for (const auto &minimum : head.minimums)
            entry.minimums.push_back({0, minimum.get()});
          continue;
        }
        if (!declaring && form->knowhow->operations.empty() &&
            !program_.families.at(module_names().knowhow_heads.at(form->name)).minimums.empty()) continue;
        if (form->knowhow->operations.empty() || !form->owner_parameters.empty() ||
            (!declaring && !form->knowhow_constraints.empty()))
          implementation_gap(form->at, "knowhow outside free operations with type arguments");
        for (const auto &operation : form->knowhow->operations) {
          register_knowhow_operation(*form, *operation, declaring, implementations);
          if (operation->body) definitions.push_back(operation.get());
        }
        continue;
      }
      if (form->kind == Form::Kind::conformance && !form->result_type &&
          (form->name == "String" || form->name == "UInt32" || form->name == "UInt64")) {
        const auto parent = resolve_type(*form->parent_type);
        // Concrete builtin methods use the selected receiver. Only traversal has
        // an applied bound to discharge in these seed specializations.
        if (parent.kind == Type::abstract_type) continue;
        if (form->name != "String" || parent.kind != Type::abstract_application || parent.parameters.size() != 1 ||
            parent.parameters.front() != Type::rune)
          implementation_gap(form->at, "String conformance outside a unary Rune protocol");
        module_names().string_parents.insert(nominal_layouts_.resolve(parent, form->at).identity);
        continue;
      }
      if (form->kind == Form::Kind::conformance && !form->result_type) {
        const auto type = module_names().types.find(form->name);
        auto parent = resolve_type(*form->parent_type);
        if (parent.kind == Type::abstract_application && parent.parameters.size() == 1)
          parent = nominal_layouts_.resolve(parent, form->at);
        if (type != module_names().types.end() && type->second.kind == Type::array &&
            type->second.identity >= first_local_array && parent.kind == Type::abstract_type &&
            program_.abstract_types.at(parent.identity).application) {
          auto &array = program_.arrays.at(type->second.identity);
          if (array.applied_parent) implementation_gap(form->at, "multiple named array parents");
          array.applied_parent = parent.identity;
          continue;
        }
        if (type == module_names().types.end() || type->second.kind != Type::product ||
            type->second.identity < first_local_schema || parent.kind != Type::abstract_type)
          implementation_gap(form->at, "conformance outside a fixed product and abstract parent");
        auto &schema = program_.schemas.at(type->second.identity);
        if (schema.abstract_parents.empty()) nominal_layouts_.register_concrete_discriminator(schema);
        schema.abstract_parents.push_back(parent.identity);
        continue;
      }
      if (form->kind == Form::Kind::conformance && form->result_type) {
        const auto actual = nominal_layouts_.resolve(resolve_type(*form->result_type), form->at);
        const auto parent = resolve_type(*form->parent_type);
        if (!program_.intrinsic_rune_array(actual) || parent.kind != Type::abstract_application ||
            parent.identity < first_local_abstract || parent.parameters.size() != 1 ||
            parent.parameters.front() != Type::rune)
          implementation_gap(form->at, "array conformance outside a local unary Rune protocol");
        const auto bound = nominal_layouts_.resolve(parent, form->at);
        program_.abstract_types.at(bound.identity).accepts_rune_array = true;
        continue;
      }
      if (form->kind == Form::Kind::numeric_defaults) {
        auto &policy = module_names().numeric_defaults.emplace_back(form->span.past, std::vector<Type>{});
        for (const auto &name : form->numeric_default_names) {
          const auto builtin = builtin_numeric_type(name.text);
          auto type = builtin ? Type{*builtin} : resolve_type(Type{Type::named, name.text});
          if (!numeric_literal_type(type)) fail(name.at, "numeric default requires a numeric type");
          policy.choices.push_back(std::move(type));
        }
        continue;
      }
      if (form->c_linkage && !form->body) {
        const auto type = module_names().types.find(form->name);
        if (!form->result_type && type != module_names().types.end() && type->second.kind == Type::c_type_marker)
          register_native_constructor(*form, source);
        else if (form->result_type && !form->parameters.empty() && form->parameters.front().here) register_native_here(*form);
        else register_native_call(*form);
        continue;
      }
      if (form->kind == Form::Kind::expression || form->kind == Form::Kind::export_resource ||
          form->kind == Form::Kind::default_exports || form->kind == Form::Kind::data || form->kind == Form::Kind::sum_data || form->kind == Form::Kind::abstract_type ||
          form->kind == Form::Kind::lexical_record ||
          form->kind == Form::Kind::type_synonym || form->kind == Form::Kind::native_handle_type ||
          form->kind == Form::Kind::numeric_brand || form->kind == Form::Kind::opaque_brand ||
          form->kind == Form::Kind::region_definition || form->kind == Form::Kind::array ||
          form->kind == Form::Kind::enumeration)
        continue;
      if ((form->kind == Form::Kind::using_resource || form->kind == Form::Kind::import_resource) &&
          (form->path == COD_LANG_EXCEPTION_MODULE || form->path == COD_LANG_TEXT_STORAGE_MODULE ||
           form->path == COD_LANG_COMPILER_WORKSPACE_MODULE || form->path == COD_LANG_OS_STORAGE_MODULE) &&
          !form->using_symbol) continue;
      if (form->kind == Form::Kind::using_resource && form->symbolic &&
          form->path == COD_LANG_IO_MODULE && form->name == COD_LANG_PRINT_NAME) {
        if (form->resource_nature == Form::ResourceNature::variable)
          fail(form->at, "symbolic resource kind does not match its publication");
        if (!print_symbol) {
          print_symbol = program_.symbols.size();
          program_.symbols.push_back({{}, true, COD_LANG_PRINT_NAME});
          program_.symbols.back().uuid = builtin_uuid("std:io", "symbol", "print");
        }
        if (form->resource_nature == Form::ResourceNature::procedure) {
          check_procedure_selection_identity(*form, form->alias, *print_symbol, fresh_symbols);
          module_names().symbols.try_emplace(form->alias, *print_symbol);
          continue;
        }
        if (!module_names().symbols.emplace(form->alias, *print_symbol).second) fail(form->at, "duplicate print symbol binding");
        continue;
      }
      if (form->kind == Form::Kind::here_symbol)
        implementation_gap(form->at, "bottom-returning here symbols");
      if (form->kind == Form::Kind::symbol) {
        if (form->explicit_value_symbol && form->symbol_owner)
          fail(form->at, "a value symbol cannot name an external storage owner");
        if (form->symbol_owner) implementation_gap(form->at, "regional symbol ownership contracts");
        if (module_names().types.contains(form->name))
          fail(form->at, "symbol declaration conflicts with type name '" + form->name + "'");
        auto type = resolve_type(*form->result_type);
        // Nominal layouts have completed before symbolic declarations are registered.
        if (type.kind == Type::procedure && !type.pure_callable && !form->symbol_reference) {
          for (auto &input : type.parameters)
            if (nominal_application(input)) input = nominal_layouts_.resolve(input, form->at);
          if (type.value_result && nominal_application(*type.target))
            *type.target = nominal_layouts_.resolve(*type.target, form->at);
        }
        if (form->explicit_value_symbol && !program_.bits_payload(type))
          fail(form->at, "val symbol requires a bits type");
        if (form->owning_handle_symbol) {
          if (type.kind != Type::c_type_marker || program_.schemas.at(type.identity).native_owner)
            fail(form->at, "an owning native symbol requires an owning 'handle type'");
          type = native_handle_type(std::move(type), true);
        } else if (type.kind == Type::region) {
          if (!type.target || type.owned || form->symbol_reference)
            implementation_gap(form->at, "a region symbol without an explicitly declared root schema");
          auto root = resolve_type(*type.target);
          checked_region_roots(program_, root, form->at);
          type.target = std::make_shared<Type>(std::move(root));
        } else if (form->reference_region) {
          if (!program_.bits_payload(type))
            implementation_gap(form->at, "region reference symbol outside a finite bits target type");
        } else {
          CheckedMethod contract; contract.source = form.get();
          signature_type(contract, type, form->at, false, form->symbol_reference.has_value());
        }
        const auto symbol = program_.symbols.size();
        if (!module_names().symbols.emplace(form->name, symbol).second)
          fail(form->at, "duplicate symbol binding '" + form->name + "'");
        program_.symbols.push_back({type, false, form->name, form->symbol_reference});
        program_.symbols.back().declaration = form->at;
        program_.symbols.back().uuid = defining_id(form->at, DeclarationRole::symbol, form->name);
        if (form->reference_region) region_references.emplace_back(symbol, &*form->reference_region);
        if (type.kind == Type::procedure && !type.pure_callable && !form->symbol_reference)
          module_names().families.emplace(symbol, register_family(symbol, form->at, {}, form->name));
        continue;
      }
      if (form->kind != Form::Kind::function && form->kind != Form::Kind::procedure)
        implementation_gap(form->at, "module declaration or selection '" + form->name + "'");
      // A short receiver can denote a lexical view or a product. Only
      // the latter needs a loan role in addition to its type arguments.
      if (form->named_receiver) {
        if (form->parameters.front().here && form->parameters.back().declaration_kind == "view")
          implementation_gap(form->at, "short receiver with a here contract");
        if (form->name.starts_with('@') || form->name.starts_with("[]") || form->name == "()")
          implementation_gap(form->at, "instance operation '" + form->name + "'");
        const auto &receiver = form->parameters.front();
        if (receiver.read_only && receiver.declaration_kind == "view") {
          const auto head = module_names().types.find(receiver.type.name);
          if (head != module_names().types.end() && (head->second.kind == Type::product_template || head->second.kind == Type::product))
            form->bind_implicit_receiver_owner();
        }
      }
      definitions.push_back(form.get());
    }
    for (const auto &[id, written] : region_references) {
      const auto owner = module_names().symbols.find(written->text);
      if (owner == module_names().symbols.end()) fail(written->at, "unknown region symbol '@" + written->text + "'");
      const auto &selected = program_.symbols.at(owner->second);
      if (!selected.region_resource()) {
        auto message = "expected a region symbol for owner '@" + written->text + "'";
        if (selected.name != written->text && selected.declaration)
          message += " (canonical " + selected.declaration->filename() + "::@" + selected.name + ")";
        fail(written->at, std::move(message));
      }
      program_.symbols.at(id).reference_region = owner->second;
    }
    for (const auto *form : definitions) {
      if (!form->symbolic && !form->operation && !form->named_receiver) {
        if (const auto found = module_names().constructors.find(form->name);
            found != module_names().constructors.end() && found->second.generic) {
          const auto &constructor = found->second;
          if (program_.sum_templates.at(constructor.nominal).module != module_ || form->c_linkage)
            implementation_gap(form->at, "generic sum initializer outside its defining CoD module");
          module_names().generic_sum_initializers[constructor.nominal].insert(constructor.alternative);
          continue;
        }
        const auto type = module_names().types.find(form->name);
        if (type != module_names().types.end() && type->second.kind == Type::product &&
            type->second.identity >= first_local_schema && form->group_parameters) {
          register_word_constructor(*form, program_.schemas.at(type->second.identity));
          continue;
        }
        if (type != module_names().types.end() && nominal_exception(type->second)) {
          register_exception_initializer(*form, type->second);
          continue;
        }
      }
      const auto constructor = sum_initializer(*form);
      for (const auto &parameter : form->parameters)
        if (parameter.not_init_ref && !constructor)
          implementation_gap(*parameter.not_init_ref, "not init ref outside a regional sum initializer");
      std::vector<CheckedNativeInput> native_inputs;
      if (form->c_linkage) {
        if (form->symbolic || form->operation || !form->type_parameters.empty() || form->explicit_captures ||
            !form->result_type || !form->result_owner.empty() || !form->throws_types.empty())
          implementation_gap(form->at, "a C entry requires a concrete named signature with a scalar or void result and internal checked failure handling");
        native_inputs = checked_native_inputs(*form, "C entry");
      }
      const auto *here = !form->parameters.empty() && form->parameters.front().here ? &form->parameters.front() : nullptr;
      std::string operation = form->operation ? form->name : "";
      if (!form->symbolic && !form->named_receiver)
        if (const auto family = module_names().callables.find(form->name); family != module_names().callables.end())
          operation = program_.families[family->second].operation;
      if (identity_operation(operation))
        fail(form->at, "reference identity is an intrinsic operation and cannot have user methods");
      const auto pipeline = pipeline_operator(operation);
      if (pipeline) {
        using Kind = PipelineOperator::Kind;
        const auto &parameters = form->parameters;
        const bool valid = pipeline->kind == Kind::composition ? parameters.size() == 2 && !here && !parameters[1].here
            : pipeline->kind == Kind::source ? parameters.size() == 3 && here && !parameters[1].here && !parameters[2].here
                                            : parameters.size() == 2 && here && !parameters[1].here;
        if (!valid) implementation_gap(form->at, "this pipeline operator method signature");
      }
      const bool indexed_operation = operation == "[]" || operation == "[]<-";
      if ((!operation.empty() && !eager_operation(operation) && !indexed_operation && operation != "++" &&
           operation != "<-" && !swap_operation(operation) && !pipeline) || form->conversion || !form->captures.empty())
        implementation_gap(form->at, "callable captures, effects, declarations, operators, owners or throws contracts");
      if (!operation.empty() && !pipeline && !indexed_operation) {
        const auto arity = form->parameters.size();
        if (!arity || arity > 2 || (operation == "!" && arity != 1) ||
            (operation != "+" && operation != "-" && operation != "!" && arity != 2))
          implementation_gap(form->at, "eager operator method arity");
      }
      std::set<std::string> owners;
      const OwnerParameter *structural_owner = nullptr;
      for (const auto &owner : form->owner_parameters) {
        if (owner.structural_root) {
          if (structural_owner || form->c_linkage || form->symbolic || !operation.empty() || here || constructor ||
              !form->type_parameters.empty() || !form->body || form->implicit_scope || form->supplied_scope)
            implementation_gap(owner.at, "a structural owner outside a fixed ordinary callable");
          structural_owner = &owner;
        } else if (owner.root || owner.explicit_parameter) {
          implementation_gap(owner.at, "region-specific owner parameters");
        }
        owners.insert(owner.name);
      }
      if (!form->result_owner.empty() && form->result_owner != "static" && !owners.contains(form->result_owner))
        fail(form->at, "unknown result owner '" + form->result_owner + "'");
      if (swap_operation(operation)) {
        if (form->result_type && *form->result_type != Type::void_type) fail(form->at, "swap method must return void");
        for (const auto &parameter : form->parameters)
          if (parameter.owner.empty() || parameter.variadic || parameter.automatic_conversion)
            fail(parameter.at, "swap destinations require explicit external owners without variadic parameters or conversions");
      }
      if (!form->result_owner.empty() && form->result_type == Type::void_type) fail(form->at, "void cannot be a borrowed result");
      CheckedMethod prepared;
      prepared.source = form;
      prepared.uuid = defining_id(form->at, DeclarationRole::method);
      prepared.operation = operation;
      prepared.module = module_;
      prepared.sum_initializer = constructor;
      for (const auto &p : form->type_parameters) prepared.type_parameters.push_back(p.name);
      for (size_t ordinal = 0; ordinal < form->type_parameters.size(); ++ordinal) {
        const auto &parameter = form->type_parameters[ordinal];
        if (!parameter.bound) continue;
        auto bound = resolve_type(*parameter.bound, &prepared);
        if ((bound.kind != Type::abstract_type && bound.kind != Type::abstract_application) ||
            bound.element_mode != ElementMode::unspecified)
          fail(parameter.at, "a type parameter bound must name an abstract type");
        prepared.type_bounds.emplace_back(ordinal, std::move(bound));
      }
      // Applied requirements consume no argument position. Keep the
      // selected head and the declared binder independent of owner roles.
      for (const auto &[at, application] : form->knowhow_constraints) {
        auto head = module_names().knowhow_heads.find(application.name);
        if (head == module_names().knowhow_heads.end() || application.parameters.size() != 1 ||
            !binder(prepared, application.parameters.front()))
          implementation_gap(at, "expected a unary knowhow constraint on a declared type parameter");
        const auto &contract = knowhow_requirements_.at(program_.families.at(head->second).origin);
        if (contract.arity != 1) fail(at, "wrong knowhow argument count");
        prepared.required_operations.emplace_back(program_.families.at(head->second).uuid,
                                                  *binder(prepared, application.parameters.front()));
      }
      const auto resolve_signature = [&](const Type &type, const Location &at) {
        if (type.kind == Type::named && !type.target && !binder(prepared, type)) {
          const auto selected = module_names().types.find(type.name);
          if (selected != module_names().types.end() && selected->second.kind == Type::lexical_record)
            return bind_view_type(type, selected->second, prepared, at);
        }
        auto resolved = resolve_type(type, &prepared);
        if (!prepared.type_parameters.empty() || !nominal_application(resolved)) return resolved;
        resolved.name = type.name;
        return nominal_layouts_.resolve(resolved, at);
      };
      const bool owns_exception_result = form->result_type && form->result_type->kind == Type::exception_holder;
      const bool consumes_exception = std::ranges::any_of(form->parameters, [](const auto &parameter) {
        return parameter.type.kind == Type::exception_holder;
      });
      if ((owns_exception_result || consumes_exception) &&
          (form->c_linkage || form->symbolic || !operation.empty() || (here && consumes_exception) || constructor ||
           !form->type_parameters.empty() || !form->body))
        implementation_gap(form->at, "owning exception signature outside an ordinary named CoD callable");
      for (const auto &parameter : form->parameters) {
        if (!parameter.here) break;
        prepared.here.push_back(here_contract(prepared, parameter));
      }
      if (form->result_type == Type::never &&
          (form->c_linkage || here || constructor || !operation.empty() || !form->type_parameters.empty()))
        implementation_gap(form->at, "bottom result on this callable form");
      if (pipeline && pipeline->kind == PipelineOperator::Kind::consumer && !prepared_source_contract(prepared.here.front()))
        implementation_gap(form->at, "a whole-traversal terminal requires a prepared producer parameter");
      if (pipeline && pipeline->kind == PipelineOperator::Kind::source &&
          (!prepared.here.front().here.empty() || form->result_type != Type::void_type))
        implementation_gap(form->at, "a source-attachment method requires a generator result contract");
      const bool handle_result = form->result_kind == "handle";
      if (constructor) {
        if (form->result_type &&
            (resolve_signature(*form->result_type, form->at) != sum_type(constructor->sum) ||
             form->result_owner != form->owner_parameters.front().name || form->result_const ||
             (!form->result_kind.empty() && form->result_kind != "ref")))
          fail(form->at, "initializer result must be a writable reference to its sum in the destination owner");
        prepared.result.type = Type::void_type;
      } else if (form->result_type) {
        prepared.result.type = resolve_signature(owns_exception_result ? *form->result_type->target : *form->result_type, form->at);
        if (handle_result) {
          if (form->kind != Form::Kind::procedure || form->symbolic || !operation.empty())
            implementation_gap(form->at, "borrowed handle results outside named CoD procedures");
          if (prepared.result.type->kind != Type::c_type_marker)
            fail(form->at, "handle result requires a 'handle type' name");
          prepared.result.type = native_handle_type(*prepared.result.type, false);
        } else if (owns_exception_result) {
          if (prepared.result.type->kind != Type::exception || !form->result_owner.empty())
            fail(form->at, "an owning exception result requires an exception type and establishes its own owner");
          prepared.result.mode = ResultMode::owned_exception;
          prepared.result.read_only = form->result_const;
        } else if (prepared.result.type->kind == Type::region && prepared.result.type->owned) {
          if (form->c_linkage || form->symbolic || !operation.empty() ||
              !form->result_owner.empty() || form->result_const || !form->result_kind.empty() ||
              !form->type_parameters.empty())
            implementation_gap(form->at, "an owning region result outside an ordinary named CoD factory");
          if (!prepared.result.type->target) fail(form->at, "an owning region result requires a root schema");
          const auto schema = resolve_signature(*prepared.result.type->target, form->at);
          checked_region_roots(program_, schema, form->at);
          prepared.result.type = owned_region_type(schema);
          prepared.result.mode = ResultMode::owned_region;
        } else reject_c_type_payload(*prepared.result.type, form->at);
      }
      if (!constructor) prepared.result.owner = form->result_owner;
      if (!prepared.result.owner.empty()) {
        prepared.result.mode = handle_result ? ResultMode::borrowed_handle :
            (form->result_kind == "ptr" || form->result_kind == "raw ptr") ? ResultMode::borrowed_ptr : ResultMode::borrowed_ref;
        prepared.result.read_only = form->result_const;
      }
      if (prepared.result.owner == "static" &&
          (!prepared.result.read_only || prepared.result.mode != ResultMode::borrowed_ref))
        fail(form->at, "the static owner supplies readonly literal references");
      if (prepared.result.owner == "static" &&
          (!prepared.result.type || (!text_type(*prepared.result.type) && prepared.result.type->kind != Type::array &&
                                     prepared.result.type->kind != Type::array_application) ||
           form->c_linkage || form->symbolic || here))
        implementation_gap(form->at, "static result outside an ordinary text or array reference");
      if (form->result_kind == "raw ptr") {
        const bool fixed_claim_function = form->kind == Form::Kind::function && form->name == "claim_fixed";
        if (form->c_linkage || form->exporting || form->symbolic || form->implicit_scope || constructor || here ||
            !operation.empty() || form->result_const ||
            (form->kind != Form::Kind::procedure && !fixed_claim_function) ||
            (prepared.result.type->kind != Type::array && prepared.result.type->kind != Type::array_application &&
             !scalar_type(*prepared.result.type) && !inline_aggregate_type(*prepared.result.type) &&
             !nominal_application(*prepared.result.type) && !binder(prepared, *prepared.result.type)))
          implementation_gap(form->at, "a fitted result outside a supported private raw extent callable");
        if (prepared.result.type->kind == Type::array &&
            !program_.bits_payload(program_.arrays.at(prepared.result.type->identity).element))
          implementation_gap(form->at, "a fitted array result outside finite bits storage");
        prepared.result.type = raw_extent_type(std::move(*prepared.result.type));
      }
      if (prepared.result.type && text_type(*prepared.result.type) &&
          (prepared.result.mode != ResultMode::borrowed_ref || !prepared.result.read_only))
        fail(form->at, "text results require a readonly, non-null owner-qualified reference");
      const bool ordinary_value_call = operation.empty() || eager_operation(operation) || indexed_operation;
      const bool view_result = prepared.result.type && prepared.result.type->kind == Type::lexical_record;
      if (view_result && (!form->result_kind.empty() || prepared.result.borrowed() || form->result_const ||
          form->c_linkage || form->symbolic || !operation.empty() || here || constructor))
        fail(form->at, "return a lexical record by its nominal type in an ordinary callable");
      const bool direct_aggregate = prepared.result.type && inline_aggregate_type(*prepared.result.type) &&
          !form->c_linkage &&
          !form->implicit_scope && ordinary_value_call && !constructor && form->type_parameters.empty();
      const bool aggregate_value_result = direct_aggregate && program_.bits_payload(*prepared.result.type) &&
          form->result_kind == "val" &&
          prepared.result.owner.empty();
      const bool aggregate_borrowed_result = direct_aggregate && !form->symbolic && prepared.result.borrowed() &&
          (program_.bits_payload(*prepared.result.type) || program_.reference_sum(*prepared.result.type));
      const bool generic_value_result = prepared.result.type &&
          (binder(prepared, *prepared.result.type) ||
           (nominal_application(*prepared.result.type) && prepared.result.type->kind != Type::array_application &&
            form->result_kind == "val")) &&
          prepared.result.mode == ResultMode::value && !form->c_linkage && !form->symbolic &&
          !form->implicit_scope && operation.empty() && !here && !constructor;
      if (form->result_kind == "val" && prepared.result.type && !scalar_type(*prepared.result.type) &&
          !aggregate_value_result && !generic_value_result)
        implementation_gap(form->at, "explicit val result without an admitted value type");
      if (prepared.result.type && !view_result && !prepared.result.borrowed() && !prepared.result.owns_region() &&
          !prepared.result.owns_exception() && !aggregate_value_result && !generic_value_result &&
          *prepared.result.type != Type::void_type && *prepared.result.type != Type::never &&
          prepared.result.type->kind != Type::procedure && !scalar_type(*prepared.result.type)) {
        if (!form->result_const) implementation_gap(form->at, "default result mode for non-scalar or generic types");
      }
      if (prepared.result.type && !view_result && !handle_result && !prepared.result.owns_region() &&
          !prepared.result.owns_exception() && !aggregate_value_result && !aggregate_borrowed_result && !generic_value_result)
        signature_type(prepared, *prepared.result.type, form->at, true, prepared.result.borrowed());
      if (prepared.result.type) require_ordinary_callable_type(*prepared.result.type, form->at);
      for (const auto &type : form->throws_types) {
        const auto resolved = resolve_type(type);
        if (resolved.kind != Type::exception) fail(form->at, "throws contracts require selected exception types");
        prepared.throws_types.push_back(resolved);
      }
      std::set<std::string> names;
      if (constructor) for (const auto &field : sum_alternative(*constructor).fields) {
        if (!field.stores_target() && !scalar_type(field.type))
          implementation_gap(field.source->at, "an inline aggregate field in a regional sum initializer");
        if ((!field.stores_target() && readonly_field(field) && program_.sums.at(constructor->sum).has_reference_fields) ||
            (field.stores_target() && field.source->fixed_binding))
          implementation_gap(field.source->at, "a fixed field in a regional sum initializer");
        if (owners.contains(field.source->name))
          fail(field.source->at, "an initializer field conflicts with its destination owner name");
        names.insert(field.source->name);
      }
      std::map<std::string, size_t> native_owners;
      for (size_t i = 0; i < prepared.here.size(); ++i)
        if (!names.insert(form->parameters[i].name).second) fail(form->parameters[i].at, "duplicate parameter name");
      for (const auto &parameter : form->parameters)
        if (parameter.default_initializer)
          implementation_gap(parameter.default_initializer->syntax->at, "call preparation for a parameter default");
      for (const auto &parameter : prepared.input_parameters()) {
        if (!parameter.name.empty() && !names.insert(parameter.name).second)
          fail(parameter.at, "duplicate parameter name");
        if (const auto &pattern = parameter.mirrored_slice) {
          const auto slice = Type{Type::abstract_type, "Slice", program_.selector_abstractions.slice};
          const auto argument = parameter.name.empty() ? slice : resolve_signature(parameter.type, parameter.at);
          const auto owner = std::ranges::find(prepared.input_owners(), parameter.owner, &OwnerParameter::name);
          const auto mode = argument_mode(parameter);
          const bool selector_loan = (mode == ArgumentMode::borrowed_read || mode == ArgumentMode::borrowed_ref) &&
              parameter.read_only &&
              owner != prepared.input_owners().end() && owner->read_only && !owner->root && !owner->explicit_parameter;
          if (!program_.conforms_to(slice, argument) || (mode != ArgumentMode::value && !selector_loan))
            implementation_gap(pattern->at, "a mirrored method parameter outside an ordinary selector input");
          MirroredSliceConstraint constraint{pattern->selector_fields, pattern->text == "..="};
          size_t written = 0;
          for (size_t field = 0; field < constraint.fields.size(); ++field) {
            if (!(constraint.supplied & (1u << field))) continue;
            const auto &receiver = *pattern->case_bindings.at(written++);
            if (receiver.annotation) {
              const auto type = resolve_signature(*receiver.annotation, receiver.at);
              if (!fixed_integer(field == 2 ? type : brand_backing(type)) || type.kind == Type::opaque_brand)
                fail(receiver.at, "a mirrored field requires its declared integer type");
              constraint.fields[field] = type;
            }
          }
          if (!form->body)
            fail(pattern->at, "a mirrored parameter requires a method body");
          prepared.slice_parameters.emplace(prepared.parameters.size(), std::move(constraint));
          prepared.parameters.push_back(argument);
          continue;
        }
        if (form->supplied_scope) continue; // The selected receiver supplies this signature.
        if (!parameter.owner.empty() && !owners.contains(parameter.owner)) fail(parameter.at, "unknown parameter owner '" + parameter.owner + "'");
        if (parameter.automatic_conversion) implementation_gap(parameter.at, "automatic parameter conversion contract");
        if (constructor && (parameter.declaration_kind == "handle" || argument_mode(parameter) == ArgumentMode::owning_exception))
          implementation_gap(parameter.at, "argument outside the direct sum initializer profile");
        if (parameter.selects_caller_ref_slot()) {
          const auto type = resolve_signature(parameter.type, parameter.at);
          if (type.kind != Type::array || parameter.owner.empty() || parameter.read_only || parameter.fixed_binding)
            fail(parameter.at, "ref var requires a writable owner-qualified named array binding");
          if (!operation.empty() || !form->body || here || form->symbolic ||
              form->c_linkage || prepared.result.borrowed())
            implementation_gap(parameter.at, "ref var named-array input outside an ordinary callable with an independent result");
        } else if (parameter.selects_caller_place()) {
          if (resolve_signature(parameter.type, parameter.at) != Type::string || parameter.read_only || parameter.fixed_binding)
            fail(parameter.at, "a direct String place parameter requires writable val var storage");
          if (operation != "<-" || &parameter != &prepared.input_parameters().front() || !form->body ||
              !form->result_type || *form->result_type != Type::void_type || here || form->symbolic ||
              form->c_linkage)
            implementation_gap(parameter.at, "a direct String place outside a void transfer method");
        }
        if (parameter.declaration_kind == "handle") {
          if (form->symbolic || !operation.empty())
            implementation_gap(parameter.at, "native handle parameters outside ordinary named CoD callables");
          const auto marker = resolve_signature(parameter.type, parameter.at);
          if (marker.kind != Type::c_type_marker)
            fail(parameter.at, "handle parameter requires a 'handle type' name");
          const auto owner = std::ranges::find(prepared.input_owners(), parameter.owner, &OwnerParameter::name);
          if (owner == prepared.input_owners().end() || owner->root || owner->explicit_parameter)
            fail(parameter.at, "native handle parameter requires a declared owner");
          constrain_native_owner(native_owners, parameter, marker);
          prepared.parameters.push_back(native_handle_type(marker, false));
          continue;
        }
        const auto mode = argument_mode(parameter);
        if (mode == ArgumentMode::owning_exception) {
          const auto type = resolve_signature(*parameter.type.target, parameter.at);
          if (type.kind != Type::exception || parameter.variadic)
            fail(parameter.at, "a consuming exception parameter requires one exception holder");
          prepared.parameters.push_back(type);
          continue;
        }
        if (mode == ArgumentMode::owning_region) {
          if (!parameter.type.target || !parameter.owner.empty() || parameter.variadic ||
              form->c_linkage || form->symbolic || !operation.empty() || here || constructor ||
              !form->type_parameters.empty() || !form->body)
            implementation_gap(parameter.at, "owning region parameter outside a fixed ordinary CoD callable");
          const auto root = resolve_signature(*parameter.type.target, parameter.at);
          checked_region_roots(program_, root, parameter.at);
          prepared.parameters.push_back(owned_region_type(root));
          continue;
        }
        prepared.parameters.push_back(resolve_signature(parameter.type, parameter.at));
        require_ordinary_callable_type(prepared.parameters.back(), parameter.at);
        if (parameter.declaration_kind == "view" || prepared.parameters.back().kind == Type::lexical_record) {
          if (parameter.declaration_kind != "view" || prepared.parameters.back().kind != Type::lexical_record ||
              !parameter.owner.empty() || parameter.variadic || form->c_linkage || form->symbolic || constructor)
            fail(parameter.at, "a lexical record input requires a view formal and owner arguments in its type");
          continue;
        }
        if (constructor) {
          const auto &argument = prepared.parameters.back();
          const bool independent = mode == ArgumentMode::value && scalar_type(argument) && parameter.owner.empty();
          const bool identity = mode == ArgumentMode::borrowed_ref && parameter.not_init_ref &&
              program_.sums.at(constructor->sum).has_reference_fields && argument == sum_type(constructor->sum) &&
              !form->owner_parameters.empty() &&
              parameter.owner == form->owner_parameters.front().name;
          if (parameter.variadic || parameter.selects_caller_place() || (!independent && !identity))
            implementation_gap(parameter.at, "argument outside the direct sum initializer profile");
        }
        if (!parameter.selects_caller_place() && text_type(prepared.parameters.back()) &&
            (mode != ArgumentMode::borrowed_ref || !parameter.read_only))
          fail(parameter.at, "text parameters require a readonly, non-null owner-qualified reference");
        const auto &input = prepared.parameters.back();
        const bool aggregate_value = mode == ArgumentMode::value && parameter.owner.empty() &&
            !form->c_linkage && !constructor && ordinary_value_call &&
            ((nominal_application(input) && input.kind != Type::array_application && !form->symbolic) ||
             (inline_aggregate_type(input) && program_.bits_payload(input)));
        if (!aggregate_value) signature_type(prepared, input, parameter.at, false, mode != ArgumentMode::value);
      }
      if (view_result) {
        for (const auto role : prepared.result.type->owners) {
          const auto &name = prepared.input_owners().at(role).name;
          bool established = false;
          for (size_t i = 0; i < prepared.parameters.size(); ++i) {
            const auto &owners = prepared.parameters[i].owners;
            established |= prepared.input_parameters()[i].owner == name ||
                (prepared.parameters[i].kind == Type::lexical_record && std::ranges::find(owners, role) != owners.end());
          }
          if (!established) fail(form->at, "lexical record result owner '" + name + "' is not established by an input");
        }
      }
      if ((program.bundled_os_path == module_ || program.bundled_path_components == module_) &&
          !form->c_linkage && !form->symbolic &&
          !here && !constructor && form->body && form->type_parameters.empty() &&
          prepared.result.mode == ResultMode::borrowed_ref && prepared.result.read_only) {
        const auto named_product = [&](const Type &type, std::string_view name) {
          if (type.kind != Type::product) return false;
          const auto *schema = program_.schemas.at(type.identity).source;
          return schema->name == name && std::ranges::any_of(forms, [schema](const auto &declaration) {
            return declaration.get() == schema;
          });
        };
        const auto inputs = prepared.input_parameters();
        const auto &roles = prepared.input_owners();
        const auto destination = std::ranges::find(roles, prepared.result.owner, &OwnerParameter::name);
        const auto full_result = named_product(*prepared.result.type, "FullPath");
        const bool canonicalization = form->named_receiver && operation.empty() && form->name == "canonicalize" &&
            form->kind == Form::Kind::procedure && inputs.size() == 1 && full_result &&
            prepared.parameters.front() == *prepared.result.type;
        const bool join = operation == "/" && form->kind == Form::Kind::function && inputs.size() == 2 &&
            named_product(prepared.parameters[1], "SubPath") &&
            ((full_result && (named_product(prepared.parameters[0], "FsRoot") ||
                              named_product(prepared.parameters[0], "FullPath"))) ||
             (named_product(*prepared.result.type, "SubPath") && named_product(prepared.parameters[0], "SubPath")));
        const auto result = *prepared.result.type;
        const bool component_parse = operation.empty() && form->name == "parse_component" &&
            form->kind == Form::Kind::function && inputs.size() == 1 &&
            prepared.parameters.front() == Type::string && result.kind == Type::sum &&
            program_.sums.at(result.identity).module == module_ &&
            program_.sums.at(result.identity).source->name == "PathComponent";
        const bool component_path = operation.empty() && form->name == "subpath" &&
            form->kind == Form::Kind::function && inputs.size() == 1 && named_product(result, "SubPath") &&
            prepared.parameters.front().kind == Type::sum &&
            program_.sums.at(prepared.parameters.front().identity).module == program.bundled_path_components &&
            program_.sums.at(prepared.parameters.front().identity).source->name == "PathComponent";
        const bool caller_path_result = program.bundled_os_path == module_ && (canonicalization || join || component_path);
        const bool caller_component_result = program.bundled_path_components == module_ && component_parse;
        if ((caller_path_result || caller_component_result) && destination != roles.end() && !destination->read_only &&
            !destination->root && !destination->explicit_parameter &&
            std::ranges::all_of(inputs, [&](const auto &input) {
              return argument_mode(input) == ArgumentMode::borrowed_ref && input.read_only &&
                  input.owner != destination->name;
            }))
          prepared.caller_result_owner = destination - roles.begin();
      }
      if (structural_owner) {
        if (prepared.result.borrowed()) implementation_gap(structural_owner->at, "a borrowed structural-owner result");
        const auto required = resolve_signature(*structural_owner->root, structural_owner->at);
        if (required.kind != Type::region_schema)
          fail(structural_owner->at, "a structural receiving owner needs a named region schema");
        const auto inputs = prepared.input_parameters();
        std::optional<size_t> receiver;
        size_t matches = 0;
        for (size_t i = 0; i < inputs.size(); ++i) {
          if (inputs[i].owner != structural_owner->name) continue;
          const auto &type = prepared.parameters[i];
          if (type.kind != Type::product) continue;
          const auto &schema = program_.schemas.at(type.identity);
          if (!schema.owner_root_schema) continue;
          if (*schema.owner_root_schema != required.identity)
            fail(inputs[i].at, "the input's instance root requirement must match its structural receiving owner");
          if (argument_mode(inputs[i]) != ArgumentMode::borrowed_ref || inputs[i].selects_caller_place())
            implementation_gap(inputs[i].at, "a structural receiver outside an ordinary non-null reference input");
          ++matches;
          receiver = i;
        }
        if (!matches) fail(structural_owner->at, "a structural receiving owner needs an instance-bound input");
        const auto role = static_cast<size_t>(structural_owner - form->owner_parameters.data());
        prepared.structural_owner = CheckedMethod::StructuralOwner{role, required.identity, matches == 1 ? receiver : std::nullopt};
      }
      if (operation == "<-") {
        const auto inputs = prepared.input_parameters();
        if (prepared.parameters.size() != 2 || !form->result_type || *form->result_type != Type::void_type ||
            (!inputs[0].selects_caller_place() && (prepared.parameters[0].kind != Type::product ||
              argument_mode(inputs[0]) != ArgumentMode::borrowed_ref || inputs[0].read_only)) ||
            !text_type(prepared.parameters[1]) || argument_mode(inputs[1]) != ArgumentMode::borrowed_ref)
          implementation_gap(form->at, "a transfer method outside the void String place and product policy profile");
      }
      if (handle_result) {
        const auto &owner = prepared.result.owner;
        if (!native_owners.contains(owner))
          fail(form->at, "handle result owner '" + owner + "' must be established by a handle input");
        const auto handle = prepared.result.type->identity;
        if (program_.schemas.at(handle).native_owner.value_or(handle) != native_owners.at(owner))
          fail(form->at, "handle result CType does not match its declared input owner CType");
        const auto parameter = std::ranges::find(prepared.input_owners(), owner, &OwnerParameter::name);
        prepared.result.read_only |= parameter->read_only;
      }
      if (indexed_operation) {
        const auto parameters = prepared.input_parameters();
        const auto minimum = operation == "[]" ? 2u : 3u;
        if (parameters.size() < minimum || !prepared.result.type || here ||
            (prepared.parameters.front().kind != Type::product &&
             prepared.parameters.front().kind != Type::product_application) ||
            argument_mode(parameters.front()) != ArgumentMode::borrowed_ref ||
            std::ranges::any_of(parameters, &Parameter::variadic))
          implementation_gap(form->at, "indexed operation outside a fixed product loan and positional operands");
      }
      check_aggregate_owner_roles(prepared, prepared.parameters);
      if (form->named_receiver) {
        register_named_receiver(std::move(prepared), first_local_abstract);
        continue;
      }
      const auto nominal = module_names().types.find(form->name);
      if (nominal != module_names().types.end() && nominal->second.kind == Type::product_template) {
        auto &product = program_.product_templates.at(nominal->second.identity);
        if (product.initializer) fail(form->at, "duplicate generic product initializer");
        if (product.module != module_ || !form->body || form->exporting ||
            form->c_linkage || form->symbolic || form->operation ||
            form->kind != Form::Kind::function || !form->parameters.empty() ||
            form->owner_parameters.size() != 1 || form->owner_parameters.front().read_only ||
            prepared.result.mode != ResultMode::borrowed_ref || prepared.result.read_only || !prepared.result.type ||
            prepared.result.type->kind != Type::product_application ||
            prepared.result.type->identity != nominal->second.identity ||
            prepared.result.owner != form->owner_parameters.front().name)
          implementation_gap(form->at, "generic product initializer outside the local niladic destination profile");
        prepared.definition = program_.methods.size();
        prepared.product_initializer = true;
        product.initializer = prepared.definition;
        program_.methods.push_back(std::move(prepared));
        continue;
      }
      std::optional<size_t> symbol;
      if (form->symbolic) {
        if (here) implementation_gap(here->at, "here signatures of symbolic callable families");
        if (module_names().types.contains(form->name)) implementation_gap(form->at, "same-scope type and symbol declarations");
        if (const auto found = module_names().symbols.find(form->name); found != module_names().symbols.end()) {
          if (form->explicit_procedure_symbol) fail(form->at, "duplicate symbol binding '" + form->name + "'");
          symbol = found->second;
        } else {
          if ((!form->explicit_procedure_symbol && !prepared.type_parameters.empty()) || !prepared.result.type)
            implementation_gap(form->at, "implicit symbolic declaration requires an independently established concrete signature");
          auto type = callable_signature(prepared, prepared.parameters, prepared.result);
          if (!form->explicit_procedure_symbol) {
            type = resolve_type(type);
            signature_type(prepared, type, form->at);
          }
          symbol = program_.symbols.size(); module_names().symbols.emplace(form->name, *symbol);
          program_.symbols.push_back({type, false, form->name});
          program_.symbols.back().declaration = form->at;
          program_.symbols.back().uuid = defining_id(form->at, DeclarationRole::symbol, form->name);
        }
        const auto &declared = program_.symbols[*symbol];
        if (declared.reference) fail(form->at, "a reference symbol cannot declare a procedure family");
        if (!declared.type || declared.type->kind != Type::procedure || declared.type->pure_callable)
          fail(form->at, "symbolic procedure definition requires a procedure symbol");
      }
      if (form->body) prepared.definition = program_.methods.size();
      if (constructor) {
        auto &initializers = module_names().sum_initializers[constructor->sum][constructor->alternative];
        for (const auto other : initializers) {
          const auto &definition = program_.methods[other];
          if (implies(prepared, definition) && implies(definition, prepared) &&
              same_access(prepared, definition) && implies_owners(prepared, definition) && implies_owners(definition, prepared))
            fail(form->at, "duplicate initializer signature for '" + form->name + "'");
        }
        initializers.push_back(program_.methods.size());
        program_.methods.push_back(std::move(prepared));
        continue;
      }
      if (symbol) {
        const auto selection = module_names().selected_symbols.find(form->name);
        if (selection != module_names().selected_symbols.end() && !selection->second.grants_extension)
          fail(form->at, "using and symbol selection do not grant callable extension permission");
      }
      if (!symbol && !implementations.contains(form) && module_names().selected_callables.contains(form->name))
        fail(form->at, "using does not grant callable extension permission");
      if (symbol) {
        if (!module_names().families.contains(*symbol))
          module_names().families.emplace(*symbol, register_family(symbol, form->at, operation, form->name));
        prepared.family = module_names().families.at(*symbol);
        const auto &family = program_.families[*prepared.family];
        if (form->body) check_family_member(family.methods, prepared, form->at);
        if (form->body && family.module == module_ && family.imported_from)
          module_names().extensions[*prepared.family].emplace(form->name, form->at);
      } else {
        if (const auto block = implementations.find(form); block != implementations.end()) {
          prepared.family = block->second.family;
          check_knowhow_signature(*block->second.block, prepared);
        } else {
          if (!module_names().callables.contains(form->name))
            module_names().callables.emplace(form->name, register_family({}, form->at, operation, form->name));
          prepared.family = module_names().callables.at(form->name);
          if (knowhow_requirements_.contains(program_.families[*prepared.family].origin))
            fail(form->at, "a knowhow operation requires a fulfillment block");
        }
        if (form->body) check_family_member(program_.families[*prepared.family].methods, prepared, form->at);
        if (module_names().imported_aliases.contains(form->name))
          module_names().extensions[*prepared.family].emplace(form->name, form->at);
      }
      if (!form->body) {
        program_.families[*prepared.family].declarations.push_back(std::move(prepared));
        continue;
      }
      const auto fulfillment = implementations.find(form);
      identify_method(prepared, fulfillment == implementations.end() ? nullptr : fulfillment->second.block);
      const auto id = program_.methods.size();
      if (form->c_linkage) {
        check_native_enum(*prepared.result.type, form->at);
        if (branded(*prepared.result.type) || (!scalar_type(*prepared.result.type) && *prepared.result.type != Type::void_type))
          implementation_gap(form->at, "C entry results other than direct scalars or void");
        program_.native_entries.push_back({id, std::move(native_inputs), *prepared.result.type});
      }
      auto &view = program_.families[*prepared.family];
      if (!symbol && (eager_operation(prepared.operation) || prepared.string_place_transfer()))
        prepared.preceding_operator_family = view.imported_from;
      auto &family = view.methods;
      std::optional<size_t> replaced;
      for (const auto other : family) {
        const auto &definition = program_.methods[other];
        if (!prepared.type_bounds.empty() || !definition.type_bounds.empty()) {
          if (prepared.fixed_generator() && definition.fixed_generator() &&
              prepared.input_parameters().size() != definition.input_parameters().size()) continue;
          if (prepared.module == definition.module && prepared.type_bounds.empty() != definition.type_bounds.empty() &&
              unary_loan_procedure(prepared) && unary_loan_procedure(definition)) continue;
          implementation_gap(form->at, "overload selection with bounded type parameters");
        }
        if (variadic(prepared) == variadic(definition) &&
            implies(prepared, definition) && implies(definition, prepared) && same_here_signature(prepared, definition)) {
          const auto inputs = prepared.input_parameters();
          for (size_t p = 0; p < inputs.size(); ++p) {
            if (inputs[p].owner.empty() != definition.input_parameters()[p].owner.empty())
              implementation_gap(form->at, "owner-constrained overload selection");
          }
          if (same_access(prepared, definition) && implies_owners(prepared, definition) && implies_owners(definition, prepared)) {
            if (prepared.preceding_operator_family && definition.module != module_ && definition.interpretation && !replaced)
              replaced = other;
            else fail(form->at, "duplicate method signature for '" + form->name + "'");
          }
        }
        if (symbol && definition.source->kind != form->kind && (prepared.operation.empty() || definition.operation.empty()))
          implementation_gap(form->at, "mixed function/procedure family");
      }
      program_.methods.push_back(std::move(prepared));
      if (replaced) *std::ranges::find(family, *replaced) = id;
      else family.push_back(id);
    }
    // Method registration may also have introduced implicit symbols. Both
    // maps are ordered by spelling, so the first conflict stays the same.
    for (const auto &[name, symbol] : module_names().symbols)
      if (const auto family = module_names().callables.find(name); family != module_names().callables.end())
        check_symbol_binding_name(name, program_.families[family->second].at);
    for (const auto &[name, type] : module_names().types)
      if (module_names().symbols.contains(name) || module_names().callables.contains(name))
        implementation_gap({source.path.string()}, "same-scope type and callable/symbol bindings");
    for (const auto &[name, operation] : module_names().native_operations)
      if (module_names().types.contains(name) || module_names().callables.contains(name) || module_names().symbols.contains(name))
        fail(program_.native_operations[operation].contract.source->at, "native provider conflicts with the binding '" + name + "'");
    for (const auto &[name, primitive] : module_names().intrinsic_operations)
      if (module_names().callables.contains(name) || module_names().types.contains(name) ||
          module_names().symbols.contains(name) || module_names().native_operations.contains(name))
        fail({source.path.string()}, "intrinsic operation conflicts with the binding '" + name + "'");
    for (const auto &name : module_names().workspace_limit_selections)
      if (module_names().callables.contains(name) || module_names().types.contains(name) ||
          module_names().symbols.contains(name) || module_names().native_operations.contains(name) ||
          module_names().intrinsic_operations.contains(name))
        fail({source.path.string()}, "private workspace limit conflicts with the binding '" + name + "'");
    for (const auto &[name, member] : module_names().enum_members)
      if (module_names().binds_other_than_enum_member(name))
        fail({source.path.string()}, "selected enum member conflicts with the binding '" + name + "'");
    for (const auto &[family, aliases] : module_names().extensions) if (aliases.size() > 1) {
      std::string message = "one callable identity is extended through multiple aliases:";
      for (const auto &[name, at] : aliases) message += " '" + name + "' at " + location_text(at);
      warnings_.push_back({Warning::multi_alias_extension, aliases.begin()->second, std::move(message)});
    }
    for (const auto &[name, view] : module_names().knowhow_heads) {
      auto &head = program_.families.at(view);
      if (head.module != module_) continue;
      for (auto &entry : head.minimums) {
        auto selected = module_names().callables.find(entry.signature->name);
        if (selected == module_names().callables.end())
          implementation_gap(entry.signature->at, "expected an existing free operation");
        entry.family = selected->second;
      }
    }
    publish_module(source);
    module_names().publication_ready = true;
    return true;
  }

  static void require_implemented_source_forms(const Type &type, const Location &at, const char *holding_form) {
    if (type.kind == Type::exception_holder) implementation_gap(at, holding_form);
    if (type.target) require_implemented_source_forms(*type.target, at, "owning exception callable type");
    for (const auto &parameter : type.parameters)
      require_implemented_source_forms(parameter, at, "owning exception callable type");
  }

  static void require_implemented_source_forms(const Parameter &parameter, bool check_after_nominal_registration = false) {
    if (parameter.not_init_ref && !check_after_nominal_registration)
      implementation_gap(*parameter.not_init_ref, "not init ref parameters");
    if (check_after_nominal_registration && parameter.type.kind == Type::exception_holder)
      require_implemented_source_forms(*parameter.type.target, parameter.at, "owning exception parameter");
    else require_implemented_source_forms(parameter.type, parameter.at, "owning exception parameter");
    if (!parameter.here) return;
    for (const auto &input : parameter.here->parameters) require_implemented_source_forms(input);
    require_implemented_source_forms(parameter.here->result, parameter.at, "owning exception result");
  }

  static void require_implemented_header(const Form &form) {
    const bool named_co_d_definition = !form.c_linkage &&
        (form.kind == Form::Kind::function || form.kind == Form::Kind::procedure);
    for (const auto &parameter : form.parameters)
      require_implemented_source_forms(parameter, named_co_d_definition);
    if (form.result_type) {
      const auto &written = *form.result_type;
      require_implemented_source_forms(named_co_d_definition && written.kind == Type::exception_holder
          ? *written.target : written, form.at, "owning exception result");
    }
  }

  void bind_managed_claims(size_t module, const char *spelling, bool counted, const Type &reuse) {
    auto &names = modules_.at(module);
    const auto family_name = names.callables.find(spelling);
    if (family_name == names.callables.end()) return;
    const auto &family = program_.families.at(family_name->second);
    if (family.module != module || family.imported_from || !family.union_members.empty() ||
        !family.declarations.empty()) return;
    std::set<size_t> receivers;
    const size_t arity = counted ? 2 : 1;
    for (const auto id : family.methods) {
      const auto &method = program_.methods.at(id);
      const auto roles = method.input_owners();
      const auto formals = method.input_parameters();
      if (method.module != module || method.interpretation || method.parameters.size() != arity ||
          method.parameters.front().kind != Type::product ||
          roles.size() != 1 || roles.front().read_only || formals.size() != arity ||
          formals.front().owner != roles.front().name || formals.front().read_only ||
          !method.result.fitted_extent() || method.result.owner != roles.front().name ||
          (counted && (method.parameters.back() != Type::uint64 || !formals.back().owner.empty()))) return;
      const auto receiver = method.parameters.front().identity;
      if (!program_.conforms_to(method.parameters.front(), reuse) || !receivers.insert(receiver).second) return;
    }
    names.managed_claims.insert(names.managed_claims.end(), family.methods.begin(), family.methods.end());
  }

  void bind_shallow_array_spares(size_t module, const Type &reuse) {
    const auto &names = modules_.at(module);
    const auto spelling = names.callables.find("spare_array");
    if (spelling == names.callables.end()) return;
    const auto &family = program_.families.at(spelling->second);
    if (family.module != module || family.imported_from || !family.union_members.empty() ||
        !family.declarations.empty()) return;
    for (const auto id : family.methods) {
      const auto &method = program_.methods.at(id);
      const auto roles = method.input_owners();
      const auto inputs = method.input_parameters();
      if (method.module != module || method.interpretation || method.source->c_linkage ||
          !method.type_parameters.empty() || !method.here.empty() || !method.throws_types.empty() ||
          method.result.type != Type::void_type || method.parameters.size() != 2 || inputs.size() != 2 ||
          method.parameters[1] != raw_extent_type() || roles.size() != 1 || roles.front().read_only ||
          roles.front().root || roles.front().explicit_parameter ||
          inputs[0].owner != roles.front().name || inputs[1].owner != roles.front().name ||
          inputs[0].read_only || inputs[1].read_only || method.parameters[0].kind != Type::product ||
          argument_mode(inputs[0]) != ArgumentMode::borrowed_ref ||
          inputs[0].selects_caller_place() || inputs[1].selects_caller_place() ||
          !program_.conforms_to(method.parameters[0], reuse)) continue;
      shallow_array_spares_.emplace(method.parameters[0].identity, id);
    }
  }

  void register_host_command(SourceProgram &source) {
    auto &entry = source.modules.front();
    if (entry.path.filename() != "__main__.cod") return;

    Expr body;
    for (const auto &form : entry.forms()) {
      if (form->kind != Form::Kind::expression) continue;
      if (!body) {
        body = std::make_unique<Expression>();
        body->kind = Expression::Kind::block;
        body->at = form->at;
      }
      body->children.push_back(std::move(form->body));
    }
    if (!body) return;

    auto command = std::make_unique<Form>();
    command->kind = Form::Kind::procedure;
    command->at = body->at;
    command->name = "$command";
    command->result_type = Type{Type::void_type};
    command->body = std::move(body);
    const size_t entry_method = program_.methods.size();
    auto &method = program_.methods.emplace_back();
    method.source = command.get();
    method.uuid = defining_id(command->at, DeclarationRole::method);
    method.definition = entry_method;
    method.result.type = command->result_type;
    program_.host_command.emplace(CheckedProgram::HostCommand{std::move(command), entry_method});
  }

  // The trusted compiler consumes one template shape on the command line.
  // Keep the written prerequisite and enum member, including through aliases.
  void bind_comparison_predicates(const SourceModule &input, size_t module) {
    const auto &names = modules_.at(module);
    using Rule = Form::Knowhow::Rule;
    using Kind = Expression::Kind;
    for (const auto &form : input.forms()) {
      if (!form->knowhow || form->knowhow->rule == Rule::none) continue;
      const auto &rule = *form->knowhow;
      const auto left = names.knowhow_heads.find(form->name);
      const auto right = names.knowhow_heads.find(rule.prerequisite->name);
      if (left == names.knowhow_heads.end() || right == names.knowhow_heads.end()) continue;
      const auto demand = program_.families.at(left->second).origin;
      const auto supplier = program_.families.at(right->second).origin;
      if (rule.rule == Rule::reduction) {
        if (rule.arguments.size() == 2 && rule.arguments.front() == rule.arguments.back())
          program_.diagonal_reductions.insert(demand);
        continue;
      }
      const auto &contract = knowhow_requirements_.at(supplier);
      if (rule.operations.size() != 1 || contract.result.kind != Type::enumeration ||
          rule.arguments != rule.prerequisite->parameters || contract.input_binders != std::vector<size_t>{0, 1}) continue;
      const auto &method = *rule.operations.front();
      if (!method.body || method.parameters.size() != 2 || method.body->kind != Kind::block ||
          method.body->children.size() != 1) continue;
      const auto &statement = *method.body->children.front();
      if (statement.kind != Kind::return_value || statement.children.size() != 1) continue;
      const auto &test = *statement.children.front();
      if (test.kind != Kind::binary || test.text != "==" || test.children.size() != 2) continue;
      const auto &call = *test.children[0];
      const auto &member = *test.children[1];
      if (call.kind != Kind::call || call.text != contract.operation->name || call.children.size() != 2 ||
          call.children[0]->kind != Kind::name || call.children[0]->text != method.parameters[0].name ||
          call.children[1]->kind != Kind::name || call.children[1]->text != method.parameters[1].name ||
          member.kind != Kind::name) continue;
      const auto constant = names.enum_members.find(member.text);
      if (constant == names.enum_members.end() || constant->second.type != contract.result) continue;
      const auto &domain = program_.enums.at(contract.result.identity);
      const auto code = domain.members.at(constant->second.member).code;
      program_.comparison_predicates.emplace(demand, CheckedProgram::ComparisonPredicate{supplier, contract.result, code});
    }
  }

  bool register_source_modules(const SourceProgram &source, CompilationDiagnostics &diagnostics) {
    modules_.resize(source.modules.size());
    const auto &array = intrinsic_array_family();
    collect_nominal_defaults(array);
    const Type array_family{Type::array_template, array.name, program_.array_templates.size()};
    program_.array_templates.push_back({&array, {Type::parameter, "I", 1}, {Type::parameter, "E", 0}});
    for (auto &names : modules_) names.types.emplace(array.name, array_family);
    const auto axis = program_.abstract_types.size();
    for (const auto &form : intrinsic_selector_abstractions()) {
      const auto id = program_.abstract_types.size();
      CheckedAbstractType entry{&form};
      if (id != axis) entry.parent = axis;
      program_.abstract_types.push_back(entry);
      const Type type{Type::abstract_type, form.name, id};
      for (auto &names : modules_) names.types.emplace(form.name, type);
    }
    program_.selector_abstractions = {axis, axis + 1, axis + 2};
    std::optional<size_t> print_symbol;
    size_t reported_warnings = 0;
    bool registered = source.ready_for_checking();
    for (const auto module : source.construction_order) {
      const auto &input = source.modules[module];
      modules_[module].package = input.package;
      modules_[module].filename = input.filename;
      if (input.read_state != SourceModule::ReadState::parsed || !input.failed_edges.empty() ||
          std::ranges::any_of(input.dependencies, [&](const auto &edge) {
            return !modules_[edge.second].publication_ready;
          })) {
        registered = false;
        continue;
      }
      if (!diagnostics.continue_work()) return false;
      const ModuleLookup lookup(module_, module);
      if (input.syntax.needs_source_form_check())
        for (const auto &form : input.forms()) require_implemented_header(*form);
      const auto first_finding = diagnostics.size();
      if (!register_module(source, input, print_symbol, &diagnostics)) registered = false;
      if (diagnostics.size() != first_finding) relate_module_findings(source, module, diagnostics, first_finding);
      while (reported_warnings < warnings_.size()) {
        if (!diagnostics.append(warnings_[reported_warnings])) return false;
        ++reported_warnings;
      }
    }
    if (!registered || diagnostics.has_error() || !diagnostics.continue_work()) return false;
    check_native_type_names();
    for (const auto module : source.construction_order) bind_comparison_predicates(source.modules[module], module);
    if (source.bundled_cod_lang) {
      const auto &types = modules_.at(*source.bundled_cod_lang).types;
      if (const auto reuse = types.find("Reuse"); reuse != types.end() && reuse->second.kind == Type::abstract_type) {
        for (const auto module : source.construction_order) {
          bind_shallow_array_spares(module, reuse->second);
          bind_managed_claims(module, "claim_fixed", false, reuse->second);
          bind_managed_claims(module, "claim_counted", true, reuse->second);
        }
      }
    }
    return true;
  }

  // Binding fixes method numbers before extraction can allocate any
  // specializations. Keep the standalone leaf and its findings private
  // until a typed receiver actually selects the builtin operation.
  void prepare_rune_traversal(SourceProgram &source) {
    auto &candidate = source.rune_traversal;
    if (candidate.path.empty()) return;
    candidate.leaf = std::make_unique<SourceModule>();
    auto &leaf = *candidate.leaf;
    leaf.path = candidate.path;
    try {
      leaf.source = std::make_shared<IndexedSource>(leaf.path);
    } catch (const std::runtime_error &error) {
      candidate.problem = leaf.path.string() + ": " + error.what();
      return;
    }
    const auto first_method = program_.methods.size(), first_family = program_.families.size();
    const auto first_view = program_.views.size();
    const bool exception_values = program_.exception_values;
    try {
      auto parsed = Parser(leaf.source).parse();
      if (!parsed.reports.empty()) fail(parsed.reports.front().at, parsed.reports.front().message);
      leaf.syntax = std::move(parsed.forms);
      for (const auto &form : leaf.forms()) {
        if (form->kind != Form::Kind::lexical_record &&
            !(form->kind == Form::Kind::using_resource && form->path == COD_LANG_EXCEPTION_MODULE && !form->using_symbol) &&
            !(form->kind == Form::Kind::function && form->named_receiver && form->body && !form->c_linkage))
          implementation_gap(form->at, "builtin Rune traversal requires a standalone cursor and its methods");
        require_implemented_header(*form);
      }
      const ModuleLookup lookup(module_, modules_.size());
      modules_.emplace_back();
      module_names().package = catalog_uuid("bundled");
      module_names().filename = "containers/interfaces/RuneArray.cod";
      const auto &array = intrinsic_array_family().name;
      module_names().types.emplace(array, modules_.front().types.at(array));
      std::optional<size_t> print_symbol;
      if (!register_module(source, leaf, print_symbol, nullptr))
        fail({leaf.path.string()}, "incomplete Rune array traversal declarations");
      candidate.provider = module_;
      candidate.exception_values = program_.exception_values;
    } catch (const LocatedFailure &failure) {
      candidate.problem = failure.what();
      program_.methods.resize(first_method);
      program_.families.resize(first_family);
      program_.views.resize(first_view);
      modules_.resize(source.modules.size());
    }
    // Only a reached provider can require the wider scalar representation.
    program_.exception_values = exception_values;
  }

public:
  class ModuleDeclarations {
    friend class ModuleBinder;
    friend class seed::BodyExtraction;

    // Declaration and method source links point into this exact revision.
    SourceProgram source_;
    std::vector<ModuleNames> modules_;
    std::map<size_t, size_t> shallow_array_spares_;
    CheckedProgram declarations_;
    seed::NominalLayouts::Members members_;
    std::vector<Interpretation> interpretations_;

    static bool implies_owners(const CheckedMethod &narrow, const CheckedMethod &broad) {
      return ModuleBinder::implies_owners(narrow, broad);
    }
    static Type rigid_type(const CheckedMethod &method, const Type &type) {
      return ModuleBinder::rigid_type(method, type);
    }
    static Type callable_signature(const CheckedMethod &method) {
      return ModuleBinder::callable_signature(method, method.parameters, method.result);
    }

    ModuleDeclarations(SourceProgram source, std::vector<ModuleNames> modules, CheckedProgram declarations,
                       seed::NominalLayouts::Members members, std::vector<Interpretation> interpretations,
                       std::map<size_t, size_t> shallow_array_spares)
        : source_(std::move(source)), modules_(std::move(modules)),
          shallow_array_spares_(std::move(shallow_array_spares)), declarations_(std::move(declarations)),
          members_(std::move(members)), interpretations_(std::move(interpretations)) {}

  public:
    const SourceProgram &source() const { return source_; }
    const CheckedMethod &method(size_t id) const { return declarations_.methods.at(id); }

    struct DirectTypeMismatch {
      enum Kind { repeated_argument, nominal_type, application } kind;
      const Type &pattern;
    };

    std::optional<DirectTypeMismatch> bind_direct_type(const CheckedMethod &method, const Type &pattern,
                                                      const Type &actual, Substitutions &substitutions) const {
      if (binder(method, pattern)) {
        if (!bind_type(method, pattern, actual, substitutions))
          return DirectTypeMismatch{DirectTypeMismatch::repeated_argument, pattern};
        return {};
      }
      if (!nominal_application(pattern)) {
        if (pattern != actual) return DirectTypeMismatch{DirectTypeMismatch::nominal_type, pattern};
        return {};
      }
      const auto *application = declarations_.member_application(actual);
      if (!application || application->kind != pattern.kind || application->identity != pattern.identity ||
          application->parameters.size() != pattern.parameters.size())
        return DirectTypeMismatch{DirectTypeMismatch::application, pattern};
      for (size_t i = 0; i < pattern.parameters.size(); ++i)
        if (auto failure = bind_direct_type(method, pattern.parameters[i], application->parameters[i], substitutions))
          return failure;
      return {};
    }

    static bool method_type_parameter(const CheckedMethod &method, const Type &type) {
      return binder(method, type).has_value();
    }

    std::optional<std::vector<Type>> mode_receiver_arguments(const CheckedMethod &method, const Type &actual) const {
      Substitutions substitutions(method.type_parameters.size());
      if (bind_direct_type(method, method.parameters.front(), actual, substitutions)) return {};
      std::vector<Type> arguments;
      arguments.reserve(substitutions.size());
      for (size_t i = 0; i < substitutions.size(); ++i) {
        if (!substitutions[i] || !admits_element_mode(method, i, *substitutions[i])) return {};
        arguments.push_back(std::move(*substitutions[i]));
      }
      return arguments;
    }

    bool matches_mode_receiver(const CheckedMethod &method, const Type &actual) const {
      return mode_receiver_arguments(method, actual).has_value();
    }

    static bool admits_element_mode(const CheckedMethod &method, size_t ordinal, const Type &type) {
      return declared_mode_domain(method, ordinal) & element_mode_bit(concrete_element_mode(type.element_mode));
    }

    std::vector<Type> infer_direct_types(const CheckedMethod &method, std::span<const Type> patterns,
                                         std::span<const Type> actuals, const Location &at) const {
      Substitutions substitutions(method.type_parameters.size());
      for (size_t i = 0; i < actuals.size(); ++i) {
        const auto &pattern = patterns[i];
        if (actuals[i] == Type::null_ref || (!binder(method, pattern) && !nominal_application(pattern))) continue;
        if (const auto failure = bind_direct_type(method, pattern, actuals[i], substitutions)) {
          switch (failure->kind) {
          case DirectTypeMismatch::repeated_argument:
            fail(at, "repeated generic type parameter '" + failure->pattern.name + "' requires the same type");
          case DirectTypeMismatch::nominal_type:
            fail(at, "generic data argument requires the exact nominal type");
          case DirectTypeMismatch::application:
            fail(at, "generic data argument does not match '" + type_name(failure->pattern) + "'");
          }
        }
      }
      // The seed admits only Rune applications on the text and intrinsic
      // array inputs. Specialization checks the exact selected relation
      // before reuse, including on a renamed generator.
      if (method.fixed_generator()) {
        for (const auto &[ordinal, bound] : method.type_bounds) {
          if (!substitutions[ordinal] || bound.kind != Type::abstract_application || bound.parameters.size() != 1)
            continue;
          const auto item = binder(method, bound.parameters.front());
          if (!item || substitutions[*item]) continue;
          const auto &source = *substitutions[ordinal];
          if (text_type(source) || declarations_.intrinsic_rune_array(source)) substitutions[*item] = Type::rune;
        }
      }
      std::vector<Type> types;
      types.reserve(substitutions.size());
      for (size_t i = 0; i < substitutions.size(); ++i) {
        if (!substitutions[i]) fail(at, "cannot infer generic type parameter '" + method.type_parameters[i] + "'");
        auto &type = *substitutions[i];
        if (!admits_element_mode(method, i, type))
          fail(at, "element mode is outside the selected method's domain for '" + method.type_parameters[i] + "'");
        if (!scalar_type(type) && !text_type(type) && type.kind != Type::product &&
            type.kind != Type::sum && type.kind != Type::array)
          implementation_gap(at, "seed needs a scalar or nominal data type argument");
        types.push_back(std::move(type));
      }
      return types;
    }

    static Type apply_direct_types(const CheckedMethod &method, const Type &type, std::span<const Type> arguments) {
      if (const auto index = binder(method, type)) return apply_element_mode(arguments[*index], type.element_mode);
      if (!nominal_application(type)) return type;
      auto resolved = type;
      for (auto &argument : resolved.parameters) argument = apply_direct_types(method, argument, arguments);
      return resolved;
    }

    template <typename CompleteType>
    static CheckedMethod complete_direct_signature(const CheckedMethod &method, std::span<const Type> arguments,
                                                    CompleteType complete) {
      auto completed = method;
      const auto target_type = [&](const Type &written) {
        auto actual = apply_direct_types(method, written, arguments);
        actual.element_mode = ElementMode::unspecified;
        return complete(actual);
      };
      for (auto &type : completed.parameters) type = target_type(type);
      const auto complete_here = [&](const auto &self, CheckedHereContract &contract) -> void {
        for (auto &formal : contract.here) self(self, formal);
        for (auto &input : contract.inputs) input.type = target_type(input.type);
        if (contract.feedback)
          for (auto &field : *contract.feedback) field.type = target_type(field.type);
        else contract.result.type = target_type(contract.result.type);
      };
      for (auto &formal : completed.here) complete_here(complete_here, formal);
      const auto &result_type = *method.result.type;
      if (method.result.fitted_extent())
        completed.result.type = raw_extent_type(target_type(*result_type.target));
      else
        completed.result.type = target_type(result_type);
      completed.type_parameters.clear();
      const auto &result = *completed.result.type;
      if (!completed.result.borrowed() && inline_aggregate_type(result) && method.source->result_kind != "val")
        fail(method.source->at, "a generic aggregate value result requires explicit 'val'");
      check_aggregate_owner_roles(completed, completed.parameters);
      return completed;
    }

    // A module family is only a candidate for a call. Lexical shadowing,
    // receiving interpretation and operand preparation belong to extraction.
    const CheckedFamily *ordinary_family(size_t module, const std::string &spelling) const {
      const auto &names = modules_.at(module).callables;
      const auto family = names.find(spelling);
      return family == names.end() ? nullptr : &declarations_.families.at(family->second);
    }

    // A source fallback is conclusive only if no receiver in the selected
    // interpretation has different, source-related callable information.
    bool receiving_view_affects(size_t interpretation, const CheckedFamily &source) const {
      if (!interpretation) return false;
      const auto &families = declarations_.families;
      const auto walk_origins = [&](auto &&self, size_t origin, std::set<size_t> &seen, const auto &visit) -> bool {
        if (!seen.insert(origin).second) return false;
        if (visit(origin)) return true;
        return std::ranges::any_of(families[origin].union_members, [&](size_t member) {
          return self(self, families[member].origin, seen, visit);
        });
      };
      std::set<size_t> source_origins;
      walk_origins(walk_origins, source.origin, source_origins, [](size_t) { return false; });
      std::set<size_t> visited;
      for (auto link = interpretation; link; link = interpretations_[link].parent) {
        const auto &receiver = modules_[interpretations_[link].receiver];
        for (const auto &[alias, id] : receiver.callables)
          if (&families[id] != &source && walk_origins(walk_origins, families[id].origin, visited, [&](size_t origin) {
                return source_origins.contains(origin);
              })) return true;
      }
      return false;
    }

    std::optional<size_t> procedure_family(size_t module, const std::string &spelling) const {
      const auto &names = modules_.at(module);
      if (const auto selection = names.selected_symbols.find(spelling);
          selection != names.selected_symbols.end() && selection->second.identity_only) return {};
      return ModuleBinder::symbol_family(names, spelling);
    }
  };

  static std::optional<ModuleDeclarations> bind_module_declarations(SourceProgram source,
                                                                    CompilationDiagnostics &diagnostics,
                                                                    bool translate = false) {
    ModuleBinder binder;
    if (!binder.register_source_modules(source, diagnostics)) return {};
    binder.register_host_command(source);
    if (translate) binder.prepare_rune_traversal(source);
    binder.program_.nominal_defaults = std::move(binder.nominal_defaults_);
    return ModuleDeclarations{std::move(source), std::move(binder.modules_), std::move(binder.program_),
                              std::move(binder.members_), std::move(binder.interpretations_),
                              std::move(binder.shallow_array_spares_)};
  }
};

} // namespace cod::language
