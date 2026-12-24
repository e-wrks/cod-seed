//===--- lang_nominal_layouts.hh - Concrete nominal data layouts ----------===//
#pragma once

#include "lang_checked_program.hh"

#include <tuple>

namespace cod::language {

template <typename Check>
bool check_schema_part(CompilationDiagnostics *diagnostics, const Check &check) {
  if (diagnostics && !diagnostics->continue_work()) return false;
  try {
    check();
    return true;
  } catch (const LocatedFailure &failure) {
    if (!diagnostics) throw;
    diagnostics->append(failure.diagnostic);
    return false;
  }
}

using UnavailableLayouts = std::set<std::pair<Type::Kind, size_t>>;

inline void reject_c_type_payload(const Type &type, const Location &at) {
  if (type.kind == Type::c_type_marker)
    fail(at, "handle type '" + type.name + "' has no by-value representation");
}

inline void check_array_index(const Type &index, const Location &at) {
  reject_c_type_payload(index, at);
  if (index.kind == Type::opaque_brand || !integral(brand_backing(index)))
    implementation_gap(at, "array index domain '" + type_name(index) + "'");
}

inline void check_array_element_type(const Type &element, const Location &at) {
  reject_c_type_payload(element, at);
  if (element.kind == Type::procedure)
    fail(at, "callable views require lexical storage and cannot be array elements");
  if (!scalar_type(element) && element.kind != Type::product && element.kind != Type::sum)
    implementation_gap(at, "array element type '" + type_name(element) + "'");
}

inline void check_array_element_layout(const CheckedProgram &program, const CheckedArray &array) {
  if (array.storage == PlaceKind::value && array.element.kind == Type::sum && !program.bits_payload(array.element))
    implementation_gap(array.source->at, "regional reference-bearing sum array elements");
  if (program.builder_type(array.element))
    implementation_gap(array.source->at, "storing a lexical text builder in an array");
}

inline bool complete_array_member_layouts(const CheckedProgram &program, size_t first,
                                          const UnavailableLayouts &unavailable, CompilationDiagnostics *diagnostics) {
  bool valid = true;
  for (size_t id = first; id < program.arrays.size(); ++id) {
    const auto &array = program.arrays[id];
    if (unavailable.contains({array.element.kind, array.element.identity})) valid = false;
    else valid &= check_schema_part(diagnostics, [&] { check_array_element_layout(program, array); });
    if (diagnostics && !diagnostics->complete()) return false;
  }
  return valid;
}

// Complete concrete storage over bound field rows. Only inline containment
// requires a child's completed layout. No source binder is available here.
inline bool complete_nominal_layouts(CheckedProgram &program, size_t first_product, size_t first_sum,
                                   UnavailableLayouts &unavailable, CompilationDiagnostics *diagnostics) {
  struct Layout {
    Type type;
    const Form *source;
    size_t pending = 0;
    std::vector<size_t> dependents = {};
    bool shape_ready = true;
    bool blocked = false;
  };
  std::vector<Layout> layouts;
  for (size_t id = first_product; id < program.schemas.size(); ++id)
    layouts.push_back({Type{Type::product, {}, id}, program.schemas[id].source});
  const auto sum_start = layouts.size();
  for (size_t id = first_sum; id < program.sums.size(); ++id)
    layouts.push_back({Type{Type::sum, {}, id}, program.sums[id].source});

  const auto local_layout = [&](const Type &type) -> std::optional<size_t> {
    if (type.kind == Type::product && type.identity >= first_product) return type.identity - first_product;
    if (type.kind == Type::sum && type.identity >= first_sum) return sum_start + type.identity - first_sum;
    return {};
  };
  // Only inline fields require the child's layout. Stored targets can be recursive.
  for (size_t i = 0; i < layouts.size(); ++i) {
    auto &layout = layouts[i];
    program.visit_inline_fields(layout.type, [&](const auto &field) {
      if (const auto dependency = local_layout(field.type)) {
        ++layout.pending;
        layouts[*dependency].dependents.push_back(i);
      }
    });
  }
  const auto block_layout = [&](size_t first) {
    std::deque<size_t> blocked{first};
    while (!blocked.empty()) {
      const auto id = blocked.front();
      blocked.pop_front();
      auto &layout = layouts[id];
      if (layout.blocked) continue;
      layout.blocked = true;
      unavailable.emplace(layout.type.kind, layout.type.identity);
      for (const auto dependent : layout.dependents) blocked.push_back(dependent);
    }
  };
  for (auto &layout : layouts)
    layout.shape_ready = !unavailable.contains({layout.type.kind, layout.type.identity});
  for (size_t i = 0; i < layouts.size(); ++i)
    if (!layouts[i].shape_ready) block_layout(i);

  std::deque<size_t> ready;
  for (size_t i = 0; i < layouts.size(); ++i)
    if (!layouts[i].blocked && !layouts[i].pending) ready.push_back(i);
  while (!ready.empty()) {
    const auto next = ready.front();
    ready.pop_front();
    const auto &layout = layouts[next];
    if (layout.blocked) continue;
    bool valid = true;
    const bool member = !layout.source->type_parameters.empty();
    program.visit_inline_fields(layout.type, [&](const auto &field) {
      const auto &type = field.type;
      if (type.kind != Type::product && type.kind != Type::sum) return;
      valid &= check_schema_part(diagnostics, [&] {
        if (program.bits_payload(type)) return;
        if (layout.type.kind == Type::product && member && type.kind == Type::product &&
            !layout.source->c_data && !program.builder_type(type) &&
            !program.schemas.at(type.identity).owner_root_schema) return;
        if (member)
          implementation_gap(field.source->at, layout.type.kind == Type::sum
              ? "generic sum payload requires a finite bits value"
              : "generic inline field requires a finite bits payload");
        if (program.builder_type(type))
          implementation_gap(field.source->at, "storing a lexical text builder in a data field");
        if (type.kind == Type::product) {
          if (layout.source->c_data) fail(field.source->at, "data \"C\" requires recursively bits-only fields");
          implementation_gap(field.source->at, "inline field with a reference-bearing product");
        }
        implementation_gap(field.source->at, "inline field with a reference-bearing sum");
      });
    });
    if (diagnostics && !diagnostics->complete()) return false;
    if (layout.type.kind == Type::product) {
      auto &schema = program.schemas[layout.type.identity];
      for (const auto &field : schema.fields) {
        if (!field.stores_target()) continue;
        const auto &type = field.type;
        if (type.kind != Type::product && !(member && type.kind == Type::sum)) continue;
        const auto child = local_layout(type);
        if (child && layouts[*child].blocked) continue;
        valid &= check_schema_part(diagnostics, [&] {
          if (member && (program.builder_type(type) || (type.kind == Type::sum && !program.bits_payload(type))))
            implementation_gap(field.source->at, "generic reference field requires an admitted concrete target");
          if (program.builder_type(type))
            implementation_gap(field.source->at, "storing a lexical text builder in a data field");
        });
        if (diagnostics && !diagnostics->complete()) return false;
      }
      if (valid) {
        bool has_sum = false;
        bool has_enum = false;
        program.visit_inline_fields(layout.type, [&](const auto &field) {
          if (field.type.kind == Type::enumeration) has_enum = true;
          if (field.type.kind == Type::sum) has_sum = true;
          if (field.type.kind == Type::product) {
            const auto &nested = program.schemas.at(field.type.identity);
            has_sum |= nested.has_sum_storage;
            has_enum |= nested.has_enum_storage;
            schema.bits &= nested.bits;
          }
        });
        if (schema.source->c_data && (has_sum || has_enum)) {
          valid = check_schema_part(diagnostics, [&] {
            if (has_sum)
              implementation_gap(schema.source->at, "sum fields in a foreign record require a checked storage boundary");
            implementation_gap(schema.source->at, "enumeration fields in a foreign record require a checked storage boundary");
          });
        }
        if (valid) {
          schema.has_sum_storage = has_sum;
          schema.has_enum_storage = has_enum;
          if (schema.owner_root_schema) {
            const auto &roots = program.schemas.at(*schema.owner_root_schema).fields;
            if (roots.size() == 1 && roots.front().storage == PlaceKind::reference) {
              const auto &root = roots.front();
              const auto field = std::ranges::find_if(schema.fields, [&](const auto &member) {
                return member.source->name == root.source->name && member.source->fixed_binding &&
                    member.storage == PlaceKind::reference && !member.source->raw_target &&
                    member.type == root.type && (member.readonly_target() || !root.readonly_target());
              });
              if (field != schema.fields.end())
                schema.placement_root_field = static_cast<size_t>(field - schema.fields.begin());
            }
          }
          for (size_t i = 0; member && i < schema.fields.size(); ++i) {
            const auto &field = schema.fields[i];
            if (field.type.kind != Type::abstract_type || schema.placement_root_field == i) continue;
            valid &= check_schema_part(diagnostics, [&] {
              implementation_gap(field.source->at, "an abstract field outside the captured structural owner root");
            });
            if (diagnostics && !diagnostics->complete()) return false;
          }
        }
      }
    }
    if (diagnostics && !diagnostics->complete()) return false;
    if (!valid) {
      block_layout(next);
      continue;
    }
    for (const auto dependent : layout.dependents)
      if (!layouts[dependent].blocked && !--layouts[dependent].pending) ready.push_back(dependent);
  }
  const auto unfinished_shape = [](const Layout &layout) { return layout.shape_ready && layout.pending; };
  if (std::ranges::none_of(layouts, unfinished_shape)) return true;

  // Find components using both directions of the checked inline edges.
  // A blocked layout can still prove a cycle through its own fields.
  struct Visit {
    size_t id;
    size_t next_dependent = 0;
  };
  std::vector<bool> visited(layouts.size());
  std::vector<size_t> finished;
  std::vector<Visit> visits;
  for (size_t i = 0; i < layouts.size(); ++i) {
    if (visited[i] || !unfinished_shape(layouts[i])) continue;
    visited[i] = true;
    visits.push_back({i});
    while (!visits.empty()) {
      auto &visit = visits.back();
      const auto &dependents = layouts[visit.id].dependents;
      if (visit.next_dependent == dependents.size()) {
        finished.push_back(visit.id);
        visits.pop_back();
        continue;
      }
      const auto next = dependents[visit.next_dependent++];
      if (visited[next] || !unfinished_shape(layouts[next])) continue;
      visited[next] = true;
      visits.push_back({next});
    }
  }

  const auto earlier = [&](size_t left, size_t right) {
    const auto &a = *layouts[left].source, &b = *layouts[right].source;
    if (a.type_parameters.empty() != b.type_parameters.empty()) return a.type_parameters.empty();
    if (a.at.source == b.at.source) return a.at.span.first < b.at.span.first;
    return std::tuple{a.at.filename(), a.at.span.first} < std::tuple{b.at.filename(), b.at.span.first};
  };
  std::fill(visited.begin(), visited.end(), false);
  std::vector<size_t> members, cycles;
  for (auto it = finished.rbegin(); it != finished.rend(); ++it) {
    if (visited[*it]) continue;
    visited[*it] = true;
    members.push_back(*it);
    size_t first = *it, count = 0;
    bool self_edge = false;
    while (!members.empty()) {
      const auto current = members.back();
      members.pop_back();
      ++count;
      if (earlier(current, first)) first = current;
      program.visit_inline_fields(layouts[current].type, [&](const auto &field) {
        const auto next = local_layout(field.type);
        if (!next || !unfinished_shape(layouts[*next])) return;
        self_edge |= *next == current;
        if (visited[*next]) return;
        visited[*next] = true;
        members.push_back(*next);
      });
    }
    if (count > 1 || self_edge) cycles.push_back(first);
  }
  std::ranges::sort(cycles, earlier);
  for (const auto first : cycles) {
    const auto &cycle = *layouts[first].source;
    check_schema_part(diagnostics, [&] {
      fail(cycle.at, "inline fields of '" + cycle.name + "' have no finite layout");
    });
    if (diagnostics && !diagnostics->complete()) return false;
    block_layout(first);
  }
  return true;
}

} // namespace cod::language

namespace cod::language::seed {

// Expand sealed recipes to concrete field rows independently of layout.
// A member's identity is available while its field recipe is expanding.
class NominalLayouts {
  using Family = std::pair<Type::Kind, size_t>;
  using Argument = std::tuple<Type::Kind, size_t, ElementMode>;
  using Key = std::pair<Family, std::vector<Argument>>;

public:
  using Members = std::map<Key, size_t>;

private:
  CheckedProgram &program_;
  Members &completed_;
  static constexpr size_t expansion_limit = 128;

  struct Expansion {
    const Members &pending;
    Members identities;
    std::deque<CheckedSchema> schemas;
    std::deque<CheckedSum> sums;
    std::deque<CheckedArray> arrays;
    std::deque<CheckedAbstractType> abstractions;
    std::set<Family> active_templates;
    std::set<size_t> active_abstract_members;
  };

  Type expand_type(Type type, std::span<const Type> arguments, Expansion &draft, const Location &at, size_t depth) {
    if (type.kind == Type::parameter) return apply_element_mode(arguments[type.identity], type.element_mode);
    if (!nominal_application(type)) return type;
    if (depth == expansion_limit) implementation_gap(at, "growing generic data layout");
    const auto &source = program_.type_family(type);
    if (type.parameters.size() != source.type_parameters.size()) {
      auto name = "'" + type.name + "'";
      if (type.name != source.name)
        name += " (canonical " + source.at.filename() + "::" + source.name + ")";
      fail(at, "wrong number of type arguments for " + name);
    }
    const Family family{type.kind, type.identity};
    Key key{family, {}};
    key.second.reserve(type.parameters.size());
    for (size_t slot = 0; slot < type.parameters.size(); ++slot) {
      auto &argument = type.parameters[slot];
      argument = expand_type(std::move(argument), arguments, draft, at, depth + 1);
      const auto modes = source.type_parameters[slot].element_modes;
      const auto mode = concrete_element_mode(argument.element_mode);
      if (modes ? !(modes & element_mode_bit(mode)) : argument.element_mode != ElementMode::unspecified) {
        auto family = "'" + type.name + "'";
        if (type.name != source.name) family += " (canonical " + source.at.filename() + "::" + source.name + ")";
        fail(at, "type parameter '" + source.type_parameters[slot].name + "' of " + family +
                 " does not admit the '" + std::string(element_mode_name(mode)) + "' element mode");
      }
      if (mode == ElementMode::value) argument.element_mode = ElementMode::unspecified;
      auto underlying = argument;
      underlying.element_mode = ElementMode::unspecified;
      if (!scalar_type(underlying) && !text_type(underlying) && argument.kind != Type::product &&
          argument.kind != Type::sum && argument.kind != Type::array && argument.kind != Type::abstract_type)
        implementation_gap(at, "generic data needs a concrete scalar or nominal type argument");
      key.second.emplace_back(argument.kind, argument.identity, argument.element_mode);
    }
    type.name = source.name;
    const auto name = type_name(type);
    const auto kind = type.kind == Type::array_application ? Type::array :
        type.kind == Type::sum_application ? Type::sum :
        type.kind == Type::abstract_application ? Type::abstract_type : Type::product;
    if (const auto found = completed_.find(key); found != completed_.end())
      return apply_element_mode({kind, name, found->second}, type.element_mode);
    if (const auto found = draft.pending.find(key); found != draft.pending.end())
      return apply_element_mode({kind, name, found->second}, type.element_mode);
    if (const auto found = draft.identities.find(key); found != draft.identities.end()) {
      if (kind == Type::abstract_type && draft.active_abstract_members.contains(found->second))
        fail(at, "abstract parent declarations form a cycle");
      return apply_element_mode({kind, name, found->second}, type.element_mode);
    }

    if (!draft.active_templates.insert(family).second)
      implementation_gap(at, "recursive generic data changes its type arguments");
    const auto id = kind == Type::array ? program_.arrays.size() + draft.arrays.size() :
        kind == Type::sum ? program_.sums.size() + draft.sums.size() :
        kind == Type::abstract_type ? program_.abstract_types.size() + draft.abstractions.size() :
        program_.schemas.size() + draft.schemas.size();
    draft.identities.emplace(std::move(key), id);
    if (kind == Type::array) expand_array(type, draft, depth, at);
    else if (kind == Type::sum) expand_sum(type, draft, depth);
    else if (kind == Type::abstract_type) {
      const auto &declaration = program_.abstract_templates.at(type.identity);
      auto &member = draft.abstractions.emplace_back(CheckedAbstractType{declaration.source, {}, type});
      if (declaration.parent) {
        draft.active_abstract_members.insert(id);
        member.parent = expand_type(*declaration.parent, type.parameters, draft, declaration.source->at, depth + 1).identity;
        draft.active_abstract_members.erase(id);
      }
    } else expand_product(type, draft, depth);
    draft.active_templates.erase(family);
    return apply_element_mode({kind, name, id}, type.element_mode);
  }

  static PlaceKind consume_element_mode(Type &type) {
    auto mode = std::exchange(type.element_mode, ElementMode::unspecified);
    if (mode == ElementMode::reference) return PlaceKind::reference;
    if (mode == ElementMode::pointer) return PlaceKind::pointer;
    return PlaceKind::value;
  }

  void expand_array(const Type &type, Expansion &draft, size_t depth, const Location &use) {
    const auto &declaration = program_.array_templates.at(type.identity);
    const bool intrinsic = declaration.source == &intrinsic_array_family();
    const auto &at = intrinsic ? use : declaration.source->at;
    auto &array = draft.arrays.emplace_back(CheckedArray{declaration.source, {}, {}, type});
    array.index = expand_type(declaration.index, type.parameters, draft, at, depth + 1);
    if (array.index.element_mode != ElementMode::unspecified)
      fail(at, "an array index domain cannot carry an element mode");
    check_array_index(array.index, at);
    array.element = expand_type(declaration.element, type.parameters, draft, at, depth + 1);
    array.storage = consume_element_mode(array.element);
    if (!intrinsic || !text_type(array.element)) check_array_element_type(array.element, at);
  }

  void expand_fields(const Type &type, Expansion &draft, size_t depth,
                     const std::vector<CheckedSchema::Field> &recipe, std::vector<CheckedSchema::Field> &fields) {
    fields.reserve(recipe.size());
    for (const auto &field : recipe) {
      auto member = expand_type(field.type, type.parameters, draft, field.source->at, depth + 1);
      const auto element = consume_element_mode(member);
      if (element != PlaceKind::value && field.storage != PlaceKind::value)
        implementation_gap(field.source->at, "an explicit field mode on a reference element parameter");
      const auto storage = element == PlaceKind::value ? field.storage : element;
      const bool value = storage == PlaceKind::value;
      const bool abstract_capture = type.kind == Type::product_application &&
          member.kind == Type::abstract_type && field.storage == PlaceKind::reference && field.source->fixed_binding;
      const bool stored_string = type.kind == Type::product_application &&
          member == Type::string && storage == PlaceKind::reference && field.source->read_only;
      if (!scalar_type(member) && member.kind != Type::product && member.kind != Type::sum &&
          !(member.kind == Type::array && !value) && !abstract_capture && !stored_string)
        implementation_gap(field.source->at, type.kind == Type::sum_application
            ? "generic sum payload requires a finite bits value"
            : value ? "generic inline field requires a finite bits payload"
                    : "generic reference field requires an admitted concrete target");
      fields.push_back({field.source, std::move(member), storage});
    }
  }

  void expand_sum(const Type &type, Expansion &draft, size_t depth) {
    const auto &declaration = program_.sum_templates.at(type.identity);
    auto &layout = draft.sums.emplace_back(CheckedSum{declaration.source, {}, false, declaration.module});
    layout.application = type;
    for (const auto &alternative : declaration.alternatives) {
      auto &fields = layout.alternatives.emplace_back(CheckedSum::Alternative{alternative.source, {}}).fields;
      expand_fields(type, draft, depth, alternative.fields, fields);
    }
  }

  void expand_product(const Type &type, Expansion &draft, size_t depth) {
    const auto &declaration = program_.product_templates.at(type.identity);
    auto &layout = draft.schemas.emplace_back(CheckedSchema{declaration.source, {}, true});
    layout.application = type;
    layout.owner_root_schema = declaration.owner_root_schema;
    if (declaration.abstract_parent)
      layout.abstract_parents.push_back(
          expand_type(*declaration.abstract_parent, type.parameters, draft, declaration.source->at, depth + 1).identity);
    expand_fields(type, draft, depth, declaration.fields, layout.fields);
    layout.bits = !layout.owner_root_schema && std::ranges::none_of(layout.fields, &CheckedSchema::Field::stores_target);
  }

  static std::string defining_name(const Form &definition) {
    return definition.at.filename() + '\0' + definition.name;
  }

  std::string argument_identity(const Type &type) const {
    const Form *source = nullptr;
    switch (type.kind) {
    case Type::product: source = program_.schemas.at(type.identity).source; break;
    case Type::sum: source = program_.sums.at(type.identity).source; break;
    case Type::array: source = program_.arrays.at(type.identity).source; break;
    case Type::abstract_type: source = program_.abstract_types.at(type.identity).source; break;
    case Type::enumeration: source = program_.enums.at(type.identity).source; break;
    case Type::numeric_brand: case Type::opaque_brand: source = program_.brand_definitions.at(type.identity); break;
    default: break;
    }
    auto key = std::to_string(type.kind) + ':' + std::to_string(static_cast<int>(type.element_mode)) + ':';
    key += source ? defining_name(*source) : type_name(type);
    if (const auto *application = program_.member_application(type)) {
      append_argument_identities(key, application->parameters);
    } else if (source == &intrinsic_range_family() || source == &intrinsic_slice_family()) {
      for (const auto &field : program_.schemas.at(type.identity).fields) {
        const auto field_key = argument_identity(field.type);
        key += '\0' + std::to_string(field_key.size()) + ':' + field_key;
      }
    }
    return key;
  }

  void append_argument_identities(std::string &key, std::span<const Type> arguments) const {
    for (const auto &argument : arguments) {
      const auto argument_key = argument_identity(argument);
      key += '\0' + std::to_string(argument_key.size()) + ':' + argument_key;
    }
  }

  void assign_discriminator(CheckedSchema &schema, std::map<std::uint64_t, std::string> &staged) const {
    auto key = defining_name(*schema.source);
    if (schema.application) append_argument_identities(key, schema.application->parameters);
    std::uint64_t code = 0;
    for (unsigned char byte : key) code = (code * 131 + byte + 1) % (std::uint64_t{1} << 56);
    const auto known = program_.concrete_definitions.find(code);
    if (!code || (known != program_.concrete_definitions.end() && known->second != key))
      implementation_gap(schema.source->at, "a colliding concrete type discriminator");
    const auto [prior, inserted] = staged.try_emplace(code, key);
    if (!inserted && prior->second != key)
      implementation_gap(schema.source->at, "a colliding concrete type discriminator");
    schema.concrete_discriminator = code;
  }

public:
  NominalLayouts(CheckedProgram &program, Members &completed) : program_(program), completed_(completed) {}

  void register_concrete_discriminator(CheckedSchema &schema) {
    std::map<std::uint64_t, std::string> staged;
    assign_discriminator(schema, staged);
    program_.concrete_definitions.merge(staged);
  }

  Type range_type(const Type &coordinate) {
    for (const auto id : program_.range_schemas) {
      const auto &fields = program_.schemas.at(id).fields;
      if (fields[0].type == coordinate)
        return {Type::product, "RangeValue", id};
    }
    const auto &form = intrinsic_range_family();
    const auto id = program_.schemas.size();
    program_.schemas.push_back({&form, {
        {&form.parameters[0], coordinate, PlaceKind::value},
        {&form.parameters[1], coordinate, PlaceKind::value},
        {&form.parameters[2], Type::boolean, PlaceKind::value},
    }, true});
    program_.schemas.back().abstract_parents.push_back(program_.selector_abstractions.range);
    program_.range_schemas.push_back(id);
    return {Type::product, "RangeValue", id};
  }

  Type slice_type(const std::array<Type, 3> &types) {
    // An absent endpoint or default advance has a fieldless public value.
    // Internally its unused slot is one bit, distinct from admitted integer types.
    const auto storage_type = [](const Type &type) -> Type {
      return type == Type::void_type ? Type::boolean : type;
    };
    for (const auto id : program_.slice_schemas) {
      const auto &fields = program_.schemas.at(id).fields;
      if (fields[0].type == storage_type(types[0]) && fields[1].type == storage_type(types[1]) &&
          fields[2].type == storage_type(types[2]))
        return {Type::product, "SliceValue", id};
    }
    const auto &form = intrinsic_slice_family();
    const auto id = program_.schemas.size();
    CheckedSchema schema{&form, {}, true};
    for (size_t field = 0; field < types.size(); ++field)
      schema.fields.push_back({&form.parameters[field], storage_type(types[field]), PlaceKind::value});
    schema.fields.push_back({&form.parameters[3], Type::boolean, PlaceKind::value});
    schema.abstract_parents.push_back(program_.selector_abstractions.slice);
    program_.schemas.push_back(std::move(schema));
    program_.slice_schemas.push_back(id);
    return {Type::product, "SliceValue", id};
  }

  // Declaration collection stages rows together with the ordinary declarations
  // in the current module. Only its layout pass can publish those identities.
  Type expand(const Type &type, const Location &at, Members &pending) {
    if (!nominal_application(type)) return type;
    Expansion draft{pending, {}, {}, {}, {}, {}, {}, {}};
    auto result = expand_type(type, {}, draft, at, 0);
    for (auto &schema : draft.schemas) program_.schemas.push_back(std::move(schema));
    for (auto &sum : draft.sums) program_.sums.push_back(std::move(sum));
    for (auto &array : draft.arrays) program_.arrays.push_back(std::move(array));
    for (auto &abstraction : draft.abstractions) program_.abstract_types.push_back(std::move(abstraction));
    pending.merge(draft.identities);
    return result;
  }

  // Resolve argument identities only for new members. Nested arguments
  // are complete before an enclosing application, independent of field
  // recursion. Keep the exact application key as collision evidence.
  DeclarationUuid publish_member(const Type &type, std::vector<CheckedProgram::NominalRef> &added) {
    const CheckedProgram::NominalRef ref{type.kind, type.identity};
    if (program_.nominal_ids.contains(ref) || !program_.member_application(type))
      return program_.nominal_id(ref.first, ref.second);
    const auto &application = *program_.member_application(type);
    const auto family = application.kind == Type::array_application ? Type::array_template :
        application.kind == Type::sum_application ? Type::sum_template :
        application.kind == Type::abstract_application ? Type::abstract_template : Type::product_template;
    auto id = program_.nominal_id(family, application.identity);
    for (const auto &argument : application.parameters) {
      const auto actual = publish_member(argument, added);
      id.high = (id.high * 131 + actual.high) * 131 + actual.low;
      id.low = (id.low * 257 + actual.low) * 257 + actual.high + static_cast<unsigned>(argument.element_mode);
    }
    // This internal member handle has no portable key encoding.
    id.low = (id.low << 8) + static_cast<unsigned>(DeclarationRole::member);
    id.low &= (std::uint64_t{1} << 62) - 1;
    if (!program_.member_ids.emplace(id, ref).second)
      fail(program_.type_family(application).at, "inconsistent member type identity");
    added.push_back(ref);
    program_.nominal_ids.emplace(ref, id);
    return id;
  }

  void publish(Members &pending) {
    std::map<std::uint64_t, std::string> discriminators;
    for (const auto &[key, id] : pending) {
      if (key.first.first != Type::product_application) continue;
      auto &schema = program_.schemas.at(id);
      if (!schema.abstract_parents.empty()) assign_discriminator(schema, discriminators);
    }
    std::vector<CheckedProgram::NominalRef> added;
    try {
      for (const auto &[key, id] : pending) {
        const auto kind = key.first.first == Type::array_application ? Type::array :
            key.first.first == Type::sum_application ? Type::sum :
            key.first.first == Type::abstract_application ? Type::abstract_type : Type::product;
        publish_member({kind, {}, id}, added);
      }
    } catch (...) {
      for (const auto &ref : added) {
        program_.member_ids.erase(program_.nominal_ids.at(ref));
        program_.nominal_ids.erase(ref);
      }
      throw;
    }
    program_.concrete_definitions.merge(discriminators);
    completed_.merge(pending);
  }

  // Later users can ask only for a fresh member from the sealed recipes.
  // Both the completed prefix and its recorded identities stay unchanged.
  Type resolve(const Type &type, const Location &at) {
    const auto first_product = program_.schemas.size(), first_sum = program_.sums.size();
    const auto first_array = program_.arrays.size();
    const auto first_abstract = program_.abstract_types.size();
    Members pending;
    try {
      auto result = expand(type, at, pending);
      if (!pending.empty()) {
        UnavailableLayouts unavailable;
        complete_nominal_layouts(program_, first_product, first_sum, unavailable, nullptr);
        complete_array_member_layouts(program_, first_array, unavailable, nullptr);
        publish(pending);
      }
      return result;
    } catch (...) {
      program_.schemas.resize(first_product);
      program_.sums.resize(first_sum);
      program_.arrays.resize(first_array);
      program_.abstract_types.resize(first_abstract);
      throw;
    }
  }
};

} // namespace cod::language::seed
