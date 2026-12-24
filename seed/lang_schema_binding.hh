//===--- lang_schema_binding.hh - Selected nominal field layouts -------===//
#pragma once

#include "lang_checked_program.hh"
#include "lang_scalar_operations.hh"

namespace cod::language {

inline bool matches_native_handle(const Type &type, const Type &marker) {
  return type.kind == Type::native_handle && type.identity == marker.identity;
}

inline size_t select_native_constructor(const CheckedProgram &program, const Type &declared,
                                        const Type &constructed, const Expression &expr) {
  if (declared.kind != Type::c_type_marker || constructed.kind != Type::c_type_marker)
    fail(expr.at, "native handle construction requires a 'handle type' declaration");
  if (declared != constructed) fail(expr.at, "C handle constructor must match the declared owner type");
  const bool attached = expr.kind == Expression::Kind::make_borrowed_handle;
  const bool borrow_only = program.schemas.at(constructed.identity).native_owner.has_value();
  if (borrow_only && !attached)
    fail(expr.at, "borrow-only CType '" + constructed.name + "' cannot be acquired with 'make own handle'");
  if (attached && !borrow_only)
    fail(expr.at, "make handle requires a borrow-only CType with a declared owning CType");
  const auto constructor = std::ranges::find(program.native_constructors, constructed, &CheckedNativeConstructor::handle);
  if (constructor == program.native_constructors.end()) fail(expr.at, "no C constructor declared for '" + constructed.name + "'");
  if (expr.children.size() != constructor->inputs.size() + (attached ? 1 : 0))
    fail(expr.at, "wrong number of C constructor arguments");
  return std::distance(program.native_constructors.begin(), constructor);
}

inline Type native_handle_type(Type marker, bool owned) {
  marker.kind = Type::native_handle;
  marker.owned = owned;
  return marker;
}

inline void check_native_invocation_kind(const Form *caller, const Form &callee, const Location &at,
                                         bool prepared = false) {
  if (callee.kind == Form::Kind::function) {
    if (prepared) fail(at, "defer call requires a procedure");
  } else if (caller && caller->kind == Form::Kind::function) {
    fail(at, "a function cannot invoke a procedure");
  }
}

inline const CheckedSchema &exception_schema(const CheckedProgram &program, const Type &type, const Location &at) {
  if (!nominal_exception(type)) fail(at, "braced throw requires a concrete library-defined exception type");
  return program.schemas.at(*program.exception_types.at(type.identity).schema);
}
inline const CheckedSchema &exception_payload_schema(const CheckedProgram &program, const Type &type, const Location &at) {
  const auto &schema = exception_schema(program, type, at);
  for (const auto &field : schema.fields) {
    const bool direct = field.storage == PlaceKind::value;
    const bool regional_edge = !direct && (scalar_type(field.type) ||
        (field.type.kind == Type::product && !program.builder_type(field.type)));
    if (!regional_edge && !field.direct_text_place() && !(direct && program.bits_payload(field.type)))
      implementation_gap(field.source->at, "exception payload field outside the inline bits, String or same-owner reference profile");
  }
  return schema;
}
inline const CheckedSchema &scalar_exception_schema(const CheckedProgram &program, const Type &type, const Location &at) {
  const auto &schema = exception_schema(program, type, at);
  if (!std::ranges::all_of(schema.fields, [](const auto &field) {
        return field.storage == PlaceKind::value && scalar_type(field.type);
      })) implementation_gap(at, "owned exception fields other than direct scalar bits");
  return schema;
}
inline size_t product_field(const CheckedSchema &schema, const Expression &member) {
  for (size_t i = 0; i < schema.fields.size(); ++i)
    if (schema.fields[i].source->name == member.text) return i;
  fail(member.at, "unknown field '" + member.text + "' of '" + schema.source->name + "'");
}
inline bool readonly_field(const CheckedSchema::Field &field) {
  return field.source->read_only || field.source->fixed_binding;
}

inline std::optional<EnumValue> enum_member(const CheckedProgram &program, const Type &type, const std::string &name) {
  const auto &domain = program.enums.at(type.identity);
  const auto spelling = domain.spellings.find(name);
  if (spelling == domain.spellings.end()) return {};
  return EnumValue{type, domain.members.at(spelling->second).canonical};
}

inline CheckedOperation checked_enum_literal(const CheckedProgram &program, const EnumValue &value) {
  CheckedOperation op;
  op.type = value.type;
  op.enum_literal = true;
  op.integer = program.enums.at(value.type.identity).members.at(value.member).code;
  return op;
}

inline std::string enum_display_name(const CheckedProgram &program, const Type &type,
                                     const std::string &written) {
  if (written == type.name) return "'" + written + "'";
  const auto &definition = *program.enums.at(type.identity).source;
  return "'" + written + "' (canonical " + definition.at.filename() + "::" + type.name + ")";
}

inline EnumValue enum_literal_from_code(const CheckedProgram &program, const Type &type,
                                       std::optional<std::uint64_t> code, const Location &at,
                                       const std::string &written) {
  const auto &domain = program.enums.at(type.identity);
  if (code) {
    const auto member = std::ranges::find(domain.members, *code, &CheckedEnum::Member::code);
    if (member != domain.members.end()) return EnumValue{type, member->canonical};
  }
  fail(at, "integer code is not a member of enum " + enum_display_name(program, type, written));
}

inline std::string match_type_name(const CheckedProgram &program, const Type &type, const Type &written) {
  const auto spelling = type_name(written);
  const auto *application = program.member_application(type);
  const auto name = type_name(application ? *application : type);
  if (spelling == name) return "'" + spelling + "'";
  const auto canonical = [&]() -> const Form * {
    switch (type.kind) {
    case Type::product: return program.schemas.at(type.identity).source;
    case Type::sum: return program.sums.at(type.identity).source;
    case Type::array: return program.arrays.at(type.identity).source;
    case Type::enumeration: return program.enums.at(type.identity).source;
    case Type::numeric_brand: case Type::opaque_brand: return program.brand_definitions.at(type.identity);
    default: return nullptr;
    }
  }();
  return "'" + spelling + "' (canonical " + (canonical ? canonical->at.filename() + "::" : "") + name + ")";
}

inline std::string sum_constructor_name(const CheckedProgram &program, VisibleSumConstructor constructor,
                                        const std::string &spelling) {
  const auto &source = *(constructor.generic ? program.sum_templates.at(constructor.nominal).source
                                             : program.sums.at(constructor.nominal).source);
  return "'" + spelling + "' (canonical " + source.at.filename() + "::" + source.name + "::" +
      source.sum_alternatives.at(constructor.alternative).name.text + ")";
}

inline CasePattern bind_case_pattern(const CheckedProgram &program, const Type &subject, const Expression &arm,
                                     const std::map<std::string, VisibleSumConstructor> &constructors) {
  using K = CasePattern::Kind;
  if (arm.receiving && (subject.kind != Type::sum || arm.text == "_" || arm.text == "null"))
    implementation_gap(arm.at, "receiving fields in this case pattern");
  if (arm.text == "_") return {};
  if (arm.text == "null") return {K::null};
  if (subject.kind == Type::sum) {
    const auto visible = constructors.find(arm.text);
    if (visible == constructors.end())
      fail(arm.at, "'" + arm.text + "' is not a selected data constructor of '" + subject.name + "'");
    const auto selected = program.sum_constructor(visible->second, subject);
    if (!selected)
      fail(arm.at, sum_constructor_name(program, visible->second, arm.text) +
                   " is not a constructor of '" + subject.name + "'");
    return {K::code, selected->alternative, *selected};
  }
  if (subject == Type::boolean) {
    if (arm.text == "true" || arm.text == "false") return {K::code, arm.text == "true"};
    fail(arm.at, "a bool case pattern requires true, false, null or a catch-all");
  }
  if (subject == Type::null_ref) fail(arm.at, "a null case subject requires a null pattern or a catch-all");
  if (subject.kind != Type::enumeration) fail(arm.at, "seed needs a null, typed ref or catch-all pattern on this subject");
  if (const auto member = enum_member(program, subject, arm.text))
    return {K::code, program.enums.at(subject.identity).members.at(member->member).code};
  fail(arm.at, "unknown member '" + arm.text + "' of enum '" + subject.name + "'");
}

inline CasePattern bind_integer_case_pattern(const CheckedProgram &program, const Type &subject,
                                             const Type &literal, const Expression &arm) {
  if (!fixed_integer(subject) || !fixed_integer(literal))
    fail(arm.at, "an integer case pattern requires a fixed-width integer subject and literal type");
  const auto literal_name = [&] {
    return match_type_name(program, literal, arm.annotation ? *arm.annotation : literal);
  };
  if (literal != subject)
    fail(arm.at, "integer case pattern type " + literal_name() +
                 " cannot match the subject type '" + type_name(subject) + "'");
  const auto numeral = integer_numeral(arm.text);
  const auto bits = numeral ? integer_literal_bits(*numeral, literal) : std::nullopt;
  if (!bits) fail(arm.at, "integer case literal is outside the range of " + literal_name());
  return {CasePattern::Kind::code, *bits};
}

inline std::vector<size_t> product_initializers(const CheckedSchema &schema, const Expression &expr) {
  const bool region = expr.kind == Expression::Kind::make_region;
  std::set<size_t> single_initialization;
  std::vector<size_t> order;
  for (const auto &item : expr.initializer_items()) {
    if (region && item->kind == Expression::Kind::pointer_group) continue;
    const auto *label = item->initializer_field_label();
    if (!label) {
      if (region) implementation_gap(item->at, "region initialization needs root initializers or local declarations");
      fail(item->at, "product make requires named field initializers");
    }
    const auto index = product_field(schema, *label);
    if (schema.placement_root_field == index)
      fail(label->at, "placement already initializes fixed field '" + label->text + "'");
    const auto &field = schema.fields[index];
    const bool direct = field.storage == PlaceKind::value;
    const bool rebind = item->kind == Expression::Kind::rebind || item->binding == "=";
    if (field.direct_text_place() && rebind)
      fail(label->at, "a direct String field initializer uses a selected '<-' method");
    if (direct && rebind) fail(label->at, "a direct product field requires bits transfer '<-'");
    if (!direct && !rebind) fail(label->at, "a reference field initializer requires binding '='");
    const bool readonly = direct ? readonly_field(field) : field.source->fixed_binding;
    const bool inline_product = direct && field.type.kind == Type::product;
    if ((readonly || inline_product) && !single_initialization.insert(index).second) {
      if (readonly)
        fail(label->at, "readonly field '" + label->text + "' is initialized more than once");
      implementation_gap(label->at, "repeated inline product initialization");
    }
    order.push_back(index);
  }
  return order;
}

inline void bits_payload_type(const CheckedProgram &program, const Type &source, const Type &destination,
                              const Location &at) {
  if (!inline_aggregate_type(destination)) {
    if (!transfers_value(source, destination)) fail(at, "bits transfer source does not satisfy destination type");
    return;
  }
  if (!program.bits_payload(destination))
    implementation_gap(at, "whole-payload transfer requires recursively bits fields");
  if (!inline_aggregate_type(source) ||
      program.nominal_id(source.kind, source.identity) != program.nominal_id(destination.kind, destination.identity))
    fail(at, "aggregate bits transfer requires the exact destination type");
}

struct CaseField {
  size_t field;
  Type type;
  bool read_only;
  PlaceKind storage = PlaceKind::value;
};

template <typename Resolve>
std::vector<CaseField> bind_case_fields(const CheckedProgram &program, const Expression &arm,
                                      const CheckedSum::Alternative &alternative, Resolve resolve) {
  const auto &header = *arm.receiving;
  const bool positional = alternative.source->positional;
  if (!header.items.empty() && (header.shape == ReceivingHeader::Shape::ordered) != positional)
    fail(arm.at, positional ? "positional sum fields require positional case receivers" :
                             "labeled sum fields require labeled case receivers");
  if (positional && header.items.size() != alternative.fields.size())
    fail(arm.at, "a positional case reception must account for every field");

  std::vector<CaseField> result;
  for (size_t index = 0; index < header.items.size(); ++index) {
    const auto &item = header.items[index];
    if (item.skipped) continue;
    size_t ordinal = index;
    if (!positional) {
      const auto found = std::ranges::find_if(alternative.fields, [&](const auto &field) {
        return field.source->name == item.selector;
      });
      if (found == alternative.fields.end())
        fail(item.at, "unknown field '" + item.selector + "' of '" + alternative.source->name.text + "'");
      ordinal = static_cast<size_t>(found - alternative.fields.begin());
    }
    const auto &field = alternative.fields[ordinal];
    const auto type = item.annotation ? resolve(*item.annotation) : field.type;
    if (field.direct_text_place()) {
      if (item.declaration_kind != "ref" || item.operation != "=" || type != Type::string)
        implementation_gap(item.at, "a direct String payload needs a fresh String reference reception");
      result.push_back({ordinal, type, true, PlaceKind::reference});
      continue;
    }
    if (field.stores_target()) {
      const bool nullable = item.declaration_kind == "ptr";
      if ((!nullable && item.declaration_kind != "ref") || item.operation != "=" || type != field.type ||
          (!nullable && field.storage == PlaceKind::pointer))
        implementation_gap(item.at, "a stored sum edge needs an exact ref or ptr receiver with compatible nullability");
      if (field.readonly_target() && !item.read_only)
        fail(item.at, "a readonly sum edge cannot supply a writable receiver");
      result.push_back({ordinal, type, item.read_only, place_kind(false, !nullable)});
      continue;
    }
    if (item.declaration_kind == "ref" && (positional || item.operation == "=")) {
      if (type != field.type || !program.bits_payload(type))
        implementation_gap(item.at, "a borrowed sum field receiver needs the exact direct bits type");
      if (readonly_field(field) && !item.read_only)
        fail(item.at, "a readonly sum field cannot supply a writable ref receiver");
      result.push_back({ordinal, type, item.read_only, PlaceKind::reference});
      continue;
    }
    if (item.declaration_kind != "val" || (!positional && item.operation != "<-") || !item.owner.empty())
      implementation_gap(item.at, "sum case reception outside a fresh direct bits value");
    bits_payload_type(program, field.type, type, item.at);
    result.push_back({ordinal, type, item.read_only || item.fixed_binding});
  }
  return result;
}

inline const CheckedSchema &checked_region_roots(const CheckedProgram &program, const Type &schema, const Location &at) {
  if (schema.kind != Type::region_schema) fail(at, "make region requires a named region root schema");
  const auto &roots = program.schemas.at(schema.identity);
  for (const auto &root : roots.fields) {
    if (!root.stores_target() && program.bits_payload(root.type)) continue;
    if (root.storage == PlaceKind::reference &&
        (root.type.kind == Type::abstract_type ||
         (root.type.kind == Type::product && !program.builder_type(root.type)) ||
         (root.type.kind == Type::array && program.bits_payload(program.arrays.at(root.type.identity).element))))
      continue;
    implementation_gap(root.source->at, "region root outside the admitted bits and reference profile");
  }
  return roots;
}

inline Type owned_region_type(const Type &schema) {
  Type type{Type::region};
  type.owned = true;
  type.target = std::make_shared<Type>(schema);
  return type;
}

} // namespace cod::language
