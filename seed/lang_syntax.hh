//===--- lang_syntax.hh - CoD source-language prototype syntax ------===//
#pragma once

#include "lang_source.hh"
#include "lang_character_data.hh"
#include "cod_utf8.h"

#include "lang_text_literal.h"
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <compare>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace cod::language {

struct SyntaxDiagnostic {
  Location at;
  std::string message;
};

class LocatedFailure : public std::runtime_error {
public:
  const SyntaxDiagnostic diagnostic;

  LocatedFailure(const Location &at, const std::string &message)
      : std::runtime_error(location_text(at) + ": " + message), diagnostic{at, message} {}
};

[[noreturn]] inline void fail(const Location &at, const std::string &message) {
  throw LocatedFailure(at, message);
}

enum class SyntaxRole { module_item, module_selection_item, block_item, binding_name, type_annotation,
                        initializer, ref_group_item, argument_operand, condition, case_guard, misplaced_case_item };
struct SyntaxErrorReference {
  SyntaxRole role;
  size_t report;
};

enum class TokenKind { identifier, symbol, integer, real, string, multiline_string, punctuation, invalid, end };
inline constexpr char singleton_token[] = "℩";
inline constexpr char existential_token[] = "∃";
inline constexpr char universal_token[] = "∀";
inline constexpr char bottom_result_token[] = "⊥";
inline constexpr char bottom_result_description[] = "bottom type (`⊥`): never returns normally";
struct Token {
  TokenKind kind;
  std::string text;
  Location at;
  std::optional<size_t> report = {};
};

struct PipelineOperator {
  enum class Kind { composition, source, consumer } kind;
  bool reversed;

  std::string_view canonical_spelling() const {
    switch (kind) {
    case Kind::composition: return "|>";
    case Kind::source: return "!>";
    case Kind::consumer: return "$>";
    }
    throw std::logic_error("unknown pipeline operator kind");
  }
};

inline std::optional<PipelineOperator> pipeline_operator(std::string_view spelling) {
  using K = PipelineOperator::Kind;
  if (spelling == "|>" || spelling == "<|") return PipelineOperator{K::composition, spelling == "<|"};
  if (spelling == "!>" || spelling == "<!") return PipelineOperator{K::source, spelling == "<!"};
  if (spelling == "$>" || spelling == "<$") return PipelineOperator{K::consumer, spelling == "<$"};
  return {};
}

inline bool augmented_transfer_token(std::string_view spelling) {
  return spelling.size() == 4 && spelling.starts_with("<-:") &&
      std::string_view("+-*/%").find(spelling.back()) != std::string_view::npos;
}

// Each Unicode page has 128 entries. Two classes occupy one nibble.
// The generated data is shared with pcl/CharacterData.cod.
inline unsigned character_class(uint32_t point) {
  const auto page = point / 128;
  if (page >= (sizeof(character_index) - 1) / 2) return 0;
  const auto key = (character_index[page * 2] - 'A') * 16 + character_index[page * 2 + 1] - 'A';
  const auto pair = character_pages[key * 64 + (point % 128) / 2] - 'A';
  return point % 2 ? pair % 4 : pair / 4;
}

inline size_t character_width(std::string_view source, size_t at, uint32_t &point) {
  if (at >= source.size()) return 0;
  return cod_utf8_decode(reinterpret_cast<const uint8_t *>(source.data() + at), source.size() - at, &point);
}

inline size_t name_character_width(std::string_view source, size_t at, bool first) {
  uint32_t point;
  const auto width = character_width(source, at, point);
  if (!width) return 0;
  const auto kind = character_class(point);
  return kind == 2 || (!first && kind == 1) ? width : 0;
}

inline size_t operator_character_width(std::string_view source, size_t at) {
  uint32_t point;
  const auto width = character_width(source, at, point);
  return width && character_class(point) == 3 ? width : 0;
}

inline std::vector<Token> tokenize(const std::shared_ptr<const IndexedSource> &revision,
                                  std::vector<SyntaxDiagnostic> &reports) {
  const auto source = revision->bytes();
  std::vector<Token> tokens;
  size_t cursor = 0;
  const auto emit = [&](TokenKind kind, std::string text, size_t first) {
    tokens.push_back({kind, std::move(text), {{}, revision, {first, cursor}}});
  };
  const auto emit_error = [&](size_t first, std::string message) {
    const Location at{{}, revision, {first, cursor}};
    tokens.push_back({TokenKind::invalid, {}, at, reports.size()});
    reports.push_back({at, std::move(message)});
  };
  while (cursor < source.size()) {
    const char c = source[cursor];
    if (c == ' ' || (c >= '\t' && c <= '\r')) {
      ++cursor;
      continue;
    }
    if (c == '#') {
      while (cursor < source.size() && source[cursor] != '\n')
        ++cursor;
      continue;
    }
    const auto offset = cursor;
    if (source.substr(cursor).starts_with(singleton_token)) {
      cursor += std::string_view(singleton_token).size();
      emit(TokenKind::punctuation, singleton_token, offset);
      continue;
    }
    if (source.substr(cursor).starts_with(existential_token)) {
      cursor += std::string_view(existential_token).size();
      emit(TokenKind::punctuation, existential_token, offset);
      continue;
    }
    if (source.substr(cursor).starts_with(universal_token)) {
      cursor += std::string_view(universal_token).size();
      emit(TokenKind::punctuation, universal_token, offset);
      continue;
    }
    if (source.substr(cursor).starts_with(bottom_result_token)) {
      cursor += std::string_view(bottom_result_token).size();
      emit(TokenKind::punctuation, bottom_result_token, offset);
      continue;
    }
    const bool symbol = c == '@';
    const auto name_start = cursor + (symbol ? 1 : 0);
    if (auto width = name_character_width(source, name_start, true)) {
      cursor = name_start + width;
      while (auto next = name_character_width(source, cursor, false)) cursor += next;
      emit(symbol ? TokenKind::symbol : TokenKind::identifier,
           std::string(source.substr(name_start, cursor - name_start)), offset);
      continue;
    }
    if (symbol) {
      ++cursor;
      emit_error(offset, "expected a symbol name after '@'");
      continue;
    }
    if (std::isdigit(static_cast<unsigned char>(c))) {
      while (cursor < source.size() && std::isdigit(static_cast<unsigned char>(source[cursor])))
        ++cursor;
      bool real = false;
      if (cursor + 1 < source.size() && source[cursor] == '.' &&
          std::isdigit(static_cast<unsigned char>(source[cursor + 1]))) {
        real = true;
        ++cursor;
        while (cursor < source.size() && std::isdigit(static_cast<unsigned char>(source[cursor]))) ++cursor;
      }
      if (cursor < source.size() && (source[cursor] == 'e' || source[cursor] == 'E')) {
        real = true;
        ++cursor;
        if (cursor < source.size() && (source[cursor] == '+' || source[cursor] == '-')) ++cursor;
        if (cursor == source.size() || !std::isdigit(static_cast<unsigned char>(source[cursor]))) {
          emit_error(offset, "expected exponent digits");
          continue;
        }
        while (cursor < source.size() && std::isdigit(static_cast<unsigned char>(source[cursor]))) ++cursor;
      }
      const auto numeral = source.substr(offset, cursor - offset);
      const auto suffix_start = cursor;
      std::string_view annotation;
      if (source.compare(cursor, 3, "f32") == 0) annotation = "Float32";
      else if (source.compare(cursor, 3, "f64") == 0) annotation = "Float64";
      else if (!real && source.compare(cursor, 2, "u8") == 0) annotation = "UInt8";
      else if (!real && source.compare(cursor, 3, "u32") == 0) annotation = "UInt32";
      else if (!real && source.compare(cursor, 3, "u64") == 0) annotation = "UInt64";
      if (!annotation.empty()) {
        cursor = suffix_start + (annotation == "UInt8" ? 2 : 3);
        emit_error(offset, "numeric type suffix was removed. Write '" + std::string(numeral) +
            ":" + std::string(annotation) + "'");
        continue;
      }
      emit(real ? TokenKind::real : TokenKind::integer, std::string(numeral), offset);
      continue;
    }
    if (c == '"') {
      const auto delimiter = cod_text_literal_delimiter(reinterpret_cast<const uint8_t *>(source.data() + cursor),
                                                        source.size() - cursor);
      const bool multiline = delimiter == 3;
      cursor += delimiter;
      const auto content = cursor;
      const auto closing = source.substr(offset, delimiter);
      bool escaped = false;
      while (cursor < source.size()) {
        const auto next = source[cursor];
        if (!multiline && next == '\n') break;
        if (!escaped && next == '"' && source.substr(cursor, delimiter) == closing) break;
        escaped = !escaped && next == '\\';
        ++cursor;
      }
      if (cursor == source.size()) {
        emit_error(offset, "unterminated quoted text");
        continue;
      }
      if (!multiline && source[cursor] == '\n') {
        emit_error(offset, "newline in quoted text");
        continue;
      }
      const auto raw = source.substr(content, cursor - content);
      cursor += delimiter;
      emit(multiline ? TokenKind::multiline_string : TokenKind::string, std::string(raw), offset);
      continue;
    }
    if (auto width = operator_character_width(source, cursor)) {
      do {
        cursor += width;
        width = cursor < source.size() ? operator_character_width(source, cursor) : 0;
      } while (width);
      const auto spelling = source.substr(offset, cursor - offset);
      if (spelling == "//")
        emit_error(offset, "'//' is reserved for fraction construction; use '#' for line comments");
      else emit(TokenKind::punctuation, std::string(spelling), offset);
      continue;
    }
    uint32_t point;
    cursor += std::max(size_t{1}, character_width(source, cursor, point));
    if (std::string_view("(){}[];,'").find(c) == std::string_view::npos)
      emit_error(offset, "unsupported character in CoD source");
    else emit(TokenKind::punctuation, std::string(1, c), offset);
  }
  emit(TokenKind::end, "", cursor);
  return tokens;
}

enum class ArgumentMode { value, borrowed_read, borrowed_ref, borrowed_ptr, borrowed_handle, owning_exception, owning_region };

enum class ElementMode : unsigned char { unspecified = 0, value = 1, reference = 2, pointer = 4 };

inline unsigned element_mode_bit(ElementMode mode) { return static_cast<unsigned>(mode); }

inline std::string_view element_mode_name(ElementMode mode) {
  switch (mode) {
  case ElementMode::value: return "val";
  case ElementMode::reference: return "ref";
  case ElementMode::pointer: return "ptr";
  case ElementMode::unspecified: return {};
  }
  return {};
}

struct Type {
  enum Kind { integer, uint8, uint32, uint64, boolean, void_type, procedure, float32, float64,
              named, unit, quantity, product, region_schema, region, regional, array, reference, null_ref, abstract_type, arguments, parameter,
              exception, never, c_type_marker, native_handle, exception_holder, enumeration, string, c_string, builder_storage,
              sum, product_template, product_application, sum_template, sum_application, numeric_brand, opaque_brand,
              array_template, array_application, int32, raw_extent, abstract_template, abstract_application,
              selector_field, rune, lexical_record, int8_backing };
  Kind kind;
  std::string name;
  size_t identity = 0;
  std::shared_ptr<Type> target;
  std::vector<Type> parameters;
  std::vector<Type> bounds;
  std::vector<Type> owner_bounds;
  std::vector<Type> throws_types;
  std::vector<size_t> owners;
  std::vector<ArgumentMode> argument_modes;
  std::vector<std::string> capture_owners; // Source names anchoring a callable environment's regional dependencies.
  std::vector<std::optional<size_t>> capture_owner_regions; // Bound actual owner for each visible with-name.
  std::vector<size_t> capture_formals; // Nonzero indices refer to the enclosing callable's owner binders.
  std::vector<size_t> capture_regions; // Concrete WPO region identities, never runtime type information.
  std::vector<bool> const_views;
  std::vector<bool> nullable_views;
  bool variadic = false;
  bool owned = false;
  bool pure_callable = false;
  bool value_result = false;
  ElementMode element_mode = ElementMode::unspecified;
  // Defining representation, completed before a nominal scalar type is used.
  Kind scalar_backing = void_type;
  Type(Kind kind = void_type, std::string name = {}, size_t identity = 0)
      : kind(kind), name(std::move(name)), identity(identity) {}
  bool same_capture_contract(const Type &other) const {
    if (capture_regions != other.capture_regions) return false;
    if (kind != procedure) return true;
    const auto unresolved = [](const Type &type) {
      std::pair<std::set<size_t>, std::set<std::string>> result;
      for (size_t i = 0; i < type.capture_owners.size(); ++i) {
        if (!type.capture_formals.empty() && type.capture_formals[i])
          result.first.insert(type.capture_formals[i]);
        else if (i >= type.capture_owner_regions.size() || !type.capture_owner_regions[i])
          result.second.insert(type.capture_owners[i]);
      }
      return result;
    };
    return unresolved(*this) == unresolved(other);
  }
  bool operator==(const Type &other) const {
    return kind == other.kind && name == other.name && identity == other.identity && element_mode == other.element_mode &&
           parameters == other.parameters && bounds == other.bounds && variadic == other.variadic && owned == other.owned && pure_callable == other.pure_callable && value_result == other.value_result &&
           throws_types == other.throws_types && owner_bounds == other.owner_bounds && owners == other.owners && argument_modes == other.argument_modes && const_views == other.const_views && nullable_views == other.nullable_views &&
           same_capture_contract(other) &&
           ((!target && !other.target) || (target && other.target && *target == *other.target));
  }
};
inline Type apply_element_mode(Type type, ElementMode mode) {
  if (mode != ElementMode::unspecified) type.element_mode = mode;
  return type;
}

inline ElementMode concrete_element_mode(ElementMode mode) {
  return mode == ElementMode::unspecified ? ElementMode::value : mode;
}

inline Type raw_extent_type(Type target = Type::void_type) {
  Type type{Type::raw_extent};
  type.target = std::make_shared<Type>(std::move(target));
  return type;
}
inline bool nominal_application(const Type &type) {
  return type.kind == Type::product_application || type.kind == Type::sum_application ||
      type.kind == Type::array_application || type.kind == Type::abstract_application;
}
inline bool nominal_template(const Type &type) {
  return type.kind == Type::product_template || type.kind == Type::sum_template ||
      type.kind == Type::array_template || type.kind == Type::abstract_template;
}
inline Type::Kind application_kind(Type::Kind family) {
  if (family == Type::array_template) return Type::array_application;
  if (family == Type::abstract_template) return Type::abstract_application;
  return family == Type::sum_template ? Type::sum_application : Type::product_application;
}
inline bool floating(Type type) { return type.kind == Type::float32 || type.kind == Type::float64; }
inline bool integral(Type type) {
  return type == Type::integer || type == Type::uint8 || type == Type::uint32 || type == Type::uint64;
}
inline bool fixed_integer(const Type &type) { return integral(type) || type == Type::int32; }
inline bool enum_integer(const Type &type) { return fixed_integer(type) || type == Type::int8_backing; }
inline bool signed_enum_integer(const Type &type) {
  return type == Type::integer || type == Type::int32 || type == Type::int8_backing;
}
inline bool branded(const Type &type) { return type.kind == Type::numeric_brand || type.kind == Type::opaque_brand; }
inline Type brand_backing(const Type &type) { return branded(type) ? Type{type.scalar_backing} : type; }
inline bool numeric(const Type &type) { return integral(type) || floating(type) || type.kind == Type::numeric_brand; }
inline bool numeric_literal_type(const Type &type) { return numeric(type) || type == Type::int32 || type == Type::int8_backing; }
inline bool supplies_enum_code(const Type &source, const Type &target) {
  return source.kind == Type::enumeration && source.scalar_backing != Type::void_type &&
      target == Type{source.scalar_backing};
}
inline bool explicit_scalar_conversion(const Type &from, const Type &to) {
  if (supplies_enum_code(from, to)) return true;
  if (from == Type::rune) return to == Type::uint32;
  if (from == to && (branded(from) || from == Type::int32)) return true;
  if (branded(from) && branded(to)) return false;
  if (from.kind == Type::opaque_brand || to.kind == Type::opaque_brand)
    return brand_backing(from) == brand_backing(to);
  return numeric(from) && numeric(to);
}
inline bool text_type(const Type &type) { return type.kind == Type::string || type.kind == Type::c_string; }
inline bool widens_text(const Type &from, const Type &to) { return from.kind == Type::c_string && to.kind == Type::string; }
inline Type representation(Type type) {
  return type.kind == Type::quantity ? *type.target : type;
}
inline Type quantity(Type unit, Type number) {
  unit.kind = Type::quantity;
  unit.target = std::make_shared<Type>(std::move(number));
  return unit;
}
inline bool widens(Type from, Type to) {
  if (from == to) return true;
  if (from.kind == Type::quantity || to.kind == Type::quantity) {
    if (from.kind != Type::quantity || to.kind != Type::quantity || from.identity != to.identity ||
        !from.target || !to.target) return false;
    return widens(*from.target, *to.target);
  }
  switch (from.kind) {
  case Type::uint8:
    return to == Type::uint32 || to == Type::uint64 || to == Type::integer || floating(to);
  case Type::uint32:
    return to == Type::uint64 || to == Type::integer || to == Type::float64;
  case Type::float32: return to == Type::float64;
  default: return false;
  }
}
inline std::string type_name(const Type &type) {
  switch (type.kind) {
  case Type::string: return "String";
  case Type::c_string: return "CString";
  case Type::exception_holder: return "exception :" + type_name(*type.target);
  case Type::native_handle: return (type.owned ? "own handle " : "handle ") + type.name;
  case Type::integer: return "Int64";
  case Type::int32: return "Int32";
  case Type::int8_backing: return "Int8";
  case Type::uint8: return "UInt8";
  case Type::uint32: return "UInt32";
  case Type::rune: return "Rune";
  case Type::uint64: return "UInt64";
  case Type::boolean: return "bool";
  case Type::void_type: return "void";
  case Type::procedure: {
    if (!type.target) return "procedure family";
    std::string result = type.pure_callable ? "func" : "proc";
    result += "(";
    for (size_t i = 0; i < type.parameters.size(); ++i)
      result += (i ? ", " : "") + type_name(type.parameters[i]) +
                (type.variadic && i + 1 == type.parameters.size() ? "..." : "");
    result += ") -> " + std::string(type.const_views.size() > type.parameters.size() && type.const_views.back() ? "const " : "");
    result += type.target->kind == Type::procedure ? "(" + type_name(*type.target) + ")" : type_name(*type.target);
    if (!type.capture_owners.empty() || !type.capture_regions.empty()) {
      result += " with {";
      if (type.capture_owners.empty()) result += "region <inferred>";
      for (size_t i = 0; i < type.capture_owners.size(); ++i)
        result += (i ? ", " : "") + std::string("region ") + type.capture_owners[i];
      result += "}";
    }
    return result;
  }
  case Type::float32: return "Float32";
  case Type::float64: return "Float64";
  case Type::quantity: return type_name(*type.target) + "(" + type.name + ")";
  case Type::unit: return type.name;
  case Type::product_application: case Type::sum_application: case Type::array_application:
  case Type::abstract_application: {
    if (type.kind == Type::product_application && type.parameters.empty()) return type.name;
    auto name = type.name + "[";
    for (size_t i = 0; i < type.parameters.size(); ++i) {
      if (i) name += ", ";
      if (const auto mode = element_mode_name(type.parameters[i].element_mode); !mode.empty()) {
        name += mode;
        name += ' ';
      }
      name += type_name(type.parameters[i]);
    }
    return name + "]";
  }
  case Type::product_template: case Type::sum_template: case Type::array_template: case Type::abstract_template:
  case Type::named: case Type::product: case Type::sum: case Type::region_schema: case Type::regional: case Type::array:
  case Type::abstract_type: case Type::c_type_marker: case Type::enumeration: case Type::builder_storage:
  case Type::numeric_brand: case Type::opaque_brand: case Type::lexical_record: return type.name;
  case Type::region: return std::string(type.owned ? "own " : "") + "region" +
                           (type.target ? " :" + type_name(*type.target) : "");
  case Type::reference: return "stored reference to " + type_name(*type.target);
  case Type::raw_extent: return "raw ptr " + type_name(*type.target);
  case Type::null_ref: return "null";
  case Type::arguments: return "variadic arguments";
  case Type::parameter: return "type parameter " + std::to_string(type.identity + 1);
  case Type::selector_field: return "field of the matched selector";
  case Type::exception: return type.name;
  case Type::never: return "non-returning expression";
  }
  return "unknown";
}

struct Form;
struct ReceivingHeader;
struct PipelineEndpoints {
  struct Connection {
    Token spelling;
    size_t operand;
  };
  // All indices refer to operands in written order, before any supplied body.
  size_t middle;
  std::optional<Connection> source, consumer;
};

struct OwnerRootView {
  Type schema;
  std::vector<std::pair<Token, Token>> aliases;
};

struct Expression {
  enum class Kind { integer, real, boolean, name, symbol, unary, binary, call, value_call, perform, behave, effect,
                    block, grouped, conditional, return_test, field, range_value, slice_value, range_for, while_loop, index, null_ref,
                    try_scope, handler, raise, return_value, tail_transfer, deferred, make_region, touch, effect_group, transfer,
                    augmented_transfer, procedure_effect, predicate_assertion,
                    pointer_group, pointer, bare_ref_slot, init_reserved, rebind, region_binding, view_binding, labelled_result,
                    callable, alias, capture_owner,
                    here_body, named_argument, break_value, continue_value, typed_expression, membership, return_tail,
                    processor_composition, pipeline, here_binding, make_object, native_handle_binding, make_owned_handle, make_borrowed_handle,
                    exception_binding, make_exception, rethrow, case_expression, case_arm, string_literal,
                    loop_break, loop_continue, case_break, case_fallthrough, case_failure, empty_pack, array_literal, syntax_error };
  enum class ExceptionPlacement { default_region, capacity, cause, catch_tip };
  enum class InitializerSyntax { single_or_empty, statements, comma_list };
  Kind kind;
  Location at;
  std::string text;
  std::string head_qualifier;
  std::vector<std::unique_ptr<Expression>> children;
  std::optional<size_t> symbol_id;
  std::optional<SyntaxErrorReference> syntax_error;
  std::string binding;
  bool spread = false;
  std::optional<Location> checked_ref_argument;
  std::optional<Type> annotation;
  // Recovered slots remain distinct from an ordinary name or an omitted annotation.
  std::unique_ptr<Expression> binding_name_error, annotation_error;
  std::shared_ptr<Form> definition = {};
  bool preceding_operator = false;
  bool multiline_text = false;
  bool indexed_write_syntax = false;
  bool collection_membership_syntax = false;
  bool named_dotted = false;
  // Kept outside children so labels and types never become runtime operands.
  struct ExplicitArgument { Type actual; std::string label; Location at; };
  std::vector<ExplicitArgument> explicit_arguments;
  enum SelectorField : unsigned { selector_start = 1, selector_stop = 2, selector_step = 4 };
  unsigned selector_fields = 0;
  std::array<const Expression *, 3> selector_operands() const {
    std::array<const Expression *, 3> operands{};
    size_t child = 0;
    for (size_t field = 0; field < operands.size(); ++field)
      if (selector_fields & (1u << field)) operands[field] = children.at(child++).get();
    return operands;
  }
  bool lexical_symbol_call = false;
  bool fixed_binding = false;
  bool read_only = false;
  bool scoped = false;
  std::optional<uint8_t> lexical_ptr_bits;
  bool trailing_here_body = false;
  bool range_uses_selector = false;
  bool loop() const { return kind == Kind::range_for || kind == Kind::while_loop; }
  size_t loop_body_index() const { return kind == Kind::while_loop || range_uses_selector ? 1 : 2; }
  bool range_has_empty_arm() const { return kind == Kind::range_for && children.size() > loop_body_index() + 1; }
  bool case_resumes = false;
  bool direct_case_fallthrough = false;
  bool case_breaks = false;
  bool integer_case_pattern = false;
  bool slice_case_pattern = false;
  bool grouped_deferred_call = false;
  std::string declaration_kind = {};
  std::string owner_name = {};
  std::optional<OwnerRootView> owner_root_view;
  std::unique_ptr<Expression> construction_reuser;
  std::shared_ptr<ReceivingHeader> receiving = {};
  std::vector<std::unique_ptr<Expression>> case_bindings;
  std::unique_ptr<PipelineEndpoints> endpoints = {};
  bool initializer_block = false;
  bool intrinsic_region = false;
  InitializerSyntax initializer_syntax = InitializerSyntax::single_or_empty;
  SourceSpan span = {};
  bool singleton = false;
  bool constructor_arguments = false;
  bool construction_type_query = false;
  bool construction_label = false;
  // Explicit exception and native handle placement follows initializer operands in children.
  ExceptionPlacement exception_placement = ExceptionPlacement::default_region;
  const Expression *construction_initializer() const {
    if (intrinsic_region)
      return initializer_block && !children.empty() && children.back()->kind == Kind::block
          ? children.back().get() : nullptr;
    const auto index = construction_type_query ? 1u : 0u;
    return initializer_block && children.size() > index && children[index]->kind == Kind::block
        ? children[index].get() : nullptr;
  }
  std::span<const std::unique_ptr<Expression>> region_options() const {
    if (!intrinsic_region) return {};
    const size_t first = initializer_block ? 0 : 1;
    const size_t end = children.size() - (initializer_block ? 1 : 0);
    return std::span(children).subspan(first, end - first);
  }
  std::span<const std::unique_ptr<Expression>> initializer_items() const {
    if (kind == Kind::make_exception &&
        (exception_placement == ExceptionPlacement::capacity || exception_placement == ExceptionPlacement::cause))
      return std::span(children).first(children.size() - 1);
    if (kind != Kind::make_object && !intrinsic_region) return children;
    if (kind == Kind::make_object && constructor_arguments) return children;
    const auto *block = construction_initializer();
    if (!block) return {};
    return block->children;
  }
  const Expression *initializer_field_label() const {
    if (kind == Kind::field && !binding.empty()) return this;
    if (kind != Kind::transfer && kind != Kind::rebind) return nullptr;
    const auto *label = children.front().get();
    while (label->kind == Kind::grouped) label = label->children.front().get();
    return label->construction_label ? label : nullptr;
  }
  // Only a trailing supplied body sits outside the written argument list.
  bool has_here_body() const { return !children.empty() && children.back()->trailing_here_body; }
  bool ordinary_braced_if() const {
    return kind == Kind::conditional && text == "if" &&
        children.front()->kind != Kind::return_test && children[1]->kind == Kind::block;
  }
  bool braced_if_with_empty_alternative() const {
    return ordinary_braced_if() && !children[2]->scoped && children[2]->children.empty();
  }
  bool braced_ref_group() const {
    return kind == Kind::pointer_group && declaration_kind == "ref" && children.size() > 1 &&
        children.back()->kind == Kind::block;
  }
  bool inspects_return(bool binds_payload = false) const;
};
using Expr = std::unique_ptr<Expression>;

struct HereSignature;
inline const Expression &ungrouped_expression(const Expression &expr) {
  const auto *operand = &expr;
  while (operand->kind == Expression::Kind::grouped) operand = operand->children.front().get();
  return *operand;
}

struct Parameter {
  enum class CallerPlace { none, writable, initializing, reference_slot };
  struct Default {
    enum class Context { definition, caller };
    Context context;
    std::shared_ptr<const Expression> syntax;
  };
  std::string name;
  Type type;
  Location at;
  bool automatic_conversion = false;
  std::vector<std::string> conversion_route;
  bool variadic = false;
  std::string owner = {};
  bool read_only = false;
  std::string declaration_kind = {};
  bool fixed_binding = false;
  std::shared_ptr<HereSignature> here = {};
  CallerPlace caller_place = CallerPlace::none;
  std::optional<Location> not_init_ref = {};
  bool raw_target = false;
  std::shared_ptr<const Expression> mirrored_slice = {};
  std::optional<Default> default_initializer = {};
  bool selects_caller_place() const { return caller_place != CallerPlace::none; }
  bool selects_caller_ref_slot() const { return caller_place == CallerPlace::reference_slot; }
  bool initializes_caller_place() const { return caller_place == CallerPlace::initializing; }
};
struct HereSignature {
  std::vector<Parameter> parameters;
  // A labelled protocol has no positional field ordering.
  bool labelled = false;
  Type result = Type::void_type;
  std::string result_kind, result_owner;
  bool result_const = false;
  std::optional<std::vector<Parameter>> feedback_fields;
  std::vector<Type> throws_types;
};
struct ReceivingItem {
  std::string name;
  Location at;
  std::string declaration_kind, owner, operation, selector;
  std::optional<Type> annotation;
  bool fixed_binding = false, read_only = false;
  bool skipped = false;
};
struct ReceivingHeader {
  enum class Shape { ordered, single, labelled } shape;
  std::vector<ReceivingItem> items;
  bool from_for = false;
};
struct TypeParameter {
  std::string name;
  std::optional<Type> bound;
  Location at;
  std::optional<Type> default_type = {};
  unsigned element_modes = 0;
};
struct OwnerParameter {
  std::string name;
  std::optional<Type> root;
  Location at;
  bool explicit_parameter = false, read_only = false;
  bool structural_root = false;
};
struct SymbolOwner { std::string name; Type root; Location at; };
struct SymbolReference {
  bool nullable;
  bool read_only;
  bool const_owner = false;
};
struct UnitSelection { std::string source, local; Location at; };
struct SymbolMapping {
  std::string local;
  std::string source;
  Location at;
};
struct Capture { std::string name; Location at; bool typed_name_only = false; };
struct EnumMember {
  Token name;
  std::optional<Token> initializer;
  bool negative = false;
};
struct SumAlternative {
  Token name;
  std::vector<Parameter> fields;
  SourceSpan span;
  bool positional;
};
inline const Expression &compiler_option_operand(const Expression &option) {
  const auto *operand = option.children.front().get();
  while (operand->kind == Expression::Kind::grouped) operand = operand->children.front().get();
  return *operand;
}

inline uint64_t compiler_unsigned_option(const Expression &option) {
  const auto &operand = compiler_option_operand(option);
  if (operand.kind != Expression::Kind::integer)
    fail(option.at, "this compiler option requires a completed unsigned constant");
  uint64_t value = 0;
  const auto end = operand.text.data() + operand.text.size();
  const auto parsed = std::from_chars(operand.text.data(), end, value);
  if (parsed.ec != std::errc{} || parsed.ptr != end)
    fail(option.at, "compiler option value does not fit UInt64");
  return value;
}

inline uint8_t compiler_ptr_bits(const Expression &option) {
  const auto width = compiler_unsigned_option(option);
  if (width != 32 && width != 64) fail(option.at, "ptr_bits requires 32 or 64");
  return static_cast<uint8_t>(width);
}

struct Form {
  enum class Kind { symbol, here_symbol, symbol_from, function, procedure, data, sum_data, region_definition, lexical_record,
                    array, unit, using_units, global,
                    using_resource, import_resource, mixin_resource, export_resource, export_from_resource, default_exports,
                    expression, abstract_type, type_synonym, conformance, knowhow, enumeration, native_handle_type, syntax_error,
                    numeric_brand, opaque_brand, numeric_defaults, compiler_default };
  enum class Selection { named, defaults, all_public };
  enum class ResourceNature { variable, procedure };
  struct DefaultMark {
    Token name;
    std::optional<ResourceNature> nature;
    std::optional<std::vector<Token>> selected_members;
  };
  Kind kind;
  Location at;
  std::string name;
  std::string path;
  std::string alias;
  bool symbolic = false;
  bool explicit_alias = false;
  bool using_symbol = false;
  bool exporting = false;
  bool default_exporting = false;
  Selection selection = Selection::named;
  std::optional<ResourceNature> resource_nature;
  bool owning_handle_symbol = false;
  bool explicit_value_symbol = false;
  bool explicit_procedure_symbol = false;
  bool owned_callable = false;
  bool conversion = false;
  bool operation = false;
  bool named_receiver = false;
  bool alias_operation = false;
  bool c_data = false;
  bool c_linkage = false;
  std::optional<SyntaxErrorReference> syntax_error;
  std::optional<Type> native_owner_type;
  std::optional<Location> native_owner_at;
  std::vector<SymbolMapping> mappings;
  std::vector<UnitSelection> units;
  std::vector<EnumMember> enum_members;
  std::vector<SumAlternative> sum_alternatives;
  std::vector<DefaultMark> default_names;
  std::vector<Token> numeric_default_names;
  std::optional<std::vector<Token>> selected_members; // An empty list selects every member spelling.
  std::map<size_t, Token> member_aliases;
  std::vector<Parameter> parameters;
  std::shared_ptr<const std::vector<Parameter>> group_parameters;
  std::vector<Capture> captures;
  bool explicit_captures = false;
  bool implicit_scope = false;
  bool case_scan_scope = false;
  bool supplied_scope = false;
  bool supplied_group = false;
  std::vector<TypeParameter> type_parameters;
  std::vector<std::pair<Location, Type>> knowhow_constraints;
  std::vector<Type> throws_types;
  std::vector<OwnerParameter> owner_parameters;
  // The two parameter vectors are separate; these positions preserve their written interleaving.
  std::vector<size_t> view_owner_positions;
  std::optional<OwnerParameter> placement_owner;
  std::shared_ptr<SymbolOwner> symbol_owner;
  std::optional<SymbolReference> symbol_reference;
  std::optional<Token> reference_region;
  std::string result_owner;
  bool result_const = false;
  std::string result_kind;
  std::optional<Type> result_type;
  std::optional<Type> index_type;
  std::optional<Type> parent_type;
  struct Knowhow {
    enum class Rule { none, reduction, derivation } rule = Rule::none;
    std::optional<Type> prerequisite;
    std::vector<std::pair<Token, Token>> mappings;
    std::vector<Type> arguments;
    std::vector<std::pair<Type, Token>> references;
    std::vector<std::unique_ptr<Form>> minimums;
    std::vector<std::unique_ptr<Form>> operations;
  };
  std::unique_ptr<Knowhow> knowhow;
  std::vector<std::unique_ptr<Form>> grouped_methods;
  Expr body;
  SourceSpan span = {};

  void bind_implicit_receiver_owner() {
    auto &receiver = parameters.front();
    receiver.declaration_kind = "ref";
    receiver.owner = "$self";
    owner_parameters.push_back({receiver.owner, {}, receiver.at, false, true});
  }

  bool publishes_definition() const {
    return exporting && !named_receiver && (kind == Kind::symbol || kind == Kind::data || kind == Kind::sum_data || kind == Kind::abstract_type || kind == Kind::native_handle_type || kind == Kind::array || kind == Kind::enumeration ||
                         kind == Kind::type_synonym || kind == Kind::numeric_brand || kind == Kind::opaque_brand ||
                         kind == Kind::lexical_record || kind == Kind::knowhow ||
                         kind == Kind::function || kind == Kind::procedure);
  }
  bool ordinary_procedure() const { return kind == Kind::procedure && !implicit_scope && !supplied_scope && !supplied_group; }
  bool returns_tail_value() const { return !supplied_group && (kind == Kind::function || implicit_scope || supplied_scope); }
  bool completion_requires_return(const Type &result) const {
    return !supplied_group && result != Type::void_type;
  }
  bool returns_void_at_end(const Type &result) const {
    return !supplied_group && !case_scan_scope && result == Type::void_type;
  }
};

inline bool Expression::inspects_return(bool binds_payload) const {
  if (kind == Kind::return_test) return !binds_payload || !binding.empty();
  if (definition && definition->supplied_group && definition->body->inspects_return(binds_payload)) return true;
  return std::ranges::any_of(children, [&](const auto &child) { return child->inspects_return(binds_payload); });
}

inline bool swap_operation(std::string_view op) { return op == "<=>" || op == "<->"; }
inline bool identity_operation(std::string_view op) { return op == "is" || op == "is not"; }

inline constexpr int endpoint_precedence = 1;
inline constexpr int composition_precedence = 2;
inline constexpr int range_precedence = 7;
inline constexpr int unary_precedence = 10;

inline int binary_precedence(std::string_view op) {
  if (op == "||") return 3;
  if (op == "&&") return 4;
  if (op == "==" || op == "!=" || op == "isa" || identity_operation(op)) return 5;
  if (op == "<" || op == ">" || op == "<=" || op == ">=") return 6;
  if (op == "+" || op == "-" || op == "++") return 8;
  if (op == "*" || op == "/" || op == "%") return 9;
  return -1;
}

inline std::string_view infix_spelling(const Token &token) {
  if (token.kind == TokenKind::punctuation ||
      (token.kind == TokenKind::identifier && (token.text == "is" || token.text == "isa")))
    return token.text;
  if (token.kind != TokenKind::identifier) return {};
  if (token.text == "and") return "&&";
  if (token.text == "or") return "||";
  return {};
}

inline std::optional<Type::Kind> builtin_numeric_type(std::string_view name) {
  if (name == "Int64") return Type::integer;
  if (name == "Int32") return Type::int32;
  if (name == "Int8") return Type::int8_backing;
  if (name == "UInt8") return Type::uint8;
  if (name == "UInt32") return Type::uint32;
  if (name == "UInt64") return Type::uint64;
  if (name == "Float32") return Type::float32;
  if (name == "Float64") return Type::float64;
  return std::nullopt;
}

inline bool intrinsic_name(std::string_view name) {
  return name == "region" || name == "deref" || name == "scalar" ||
         builtin_numeric_type(name).has_value();
}

inline bool expression_keyword(std::string_view name) {
  return name == "true" || name == "false" || name == "null" || name == "is" || name == "isa" || name == "not" ||
         name == "for" || name == "while" || name == "case" || name == "var" || name == "effect" ||
         name == "perform" || name == "behave" || name == "if" || name == "procedure" ||
         name == "function" || name == "func" || name == "proc" || name == "global" ||
         name == "try" || name == "catch" || name == "finally" || name == "throw" || name == "return" || name == "defer" ||
         name == "val" || name == "ref" || name == "make" || name == "touch" || name == "ptr" || name == "typeof" || name == "const";
}

inline bool lexical_module_name(std::string_view name) {
  return name == "type" || name == "data" || name == "unit" || name == "array";
}

inline bool module_keyword(std::string_view name) {
  return lexical_module_name(name) ||
         name == "knowhow" || name == "using" || name == "import" || name == "mixin" || name == "export" || name == "conversion";
}

class ParsedForms {
  friend class Parser;
  std::vector<std::unique_ptr<Form>> forms_;
  bool needs_source_form_check_ = true;

  ParsedForms(std::vector<std::unique_ptr<Form>> forms, bool needs_source_form_check)
      : forms_(std::move(forms)), needs_source_form_check_(needs_source_form_check) {}

public:
  ParsedForms() = default;
  // A tree supplied outside the parser has no proof that the forms are absent.
  explicit ParsedForms(std::vector<std::unique_ptr<Form>> forms) : forms_(std::move(forms)) {}
  const std::vector<std::unique_ptr<Form>> &forms() const { return forms_; }
  bool needs_source_form_check() const { return needs_source_form_check_; }
};

struct ParsedSource {
  ParsedForms forms;
  std::vector<SyntaxDiagnostic> reports;
  bool possible_iter = false;
};

class Parser {
  enum class HereAttachment { immediate, for_body, pipeline_body, initializer_operand };
  std::vector<SyntaxDiagnostic> reports_;
  std::vector<Token> tokens_;
  size_t cursor_ = 0;
  bool needs_source_form_check_ = false;
  bool possible_iter_ = false;
  static constexpr size_t structure_limit = 128;
  static constexpr size_t recursion_limit = 1024;
  size_t recursion_ = 0;
  std::map<const Expression *, size_t> depths_;
  std::vector<Expr> quoted_blocks_;
  std::vector<size_t> closing_delimiter_;
  struct ParseControls {
    bool parsing_transfer = false;
    bool parsing_case = false;
    bool labelled_yield = false;
  } controls_;

  [[noreturn]] static void fail_resource_limit(const Location &at, const std::string &message) {
    throw std::runtime_error(location_text(at) + ": " + message);
  }
  struct ParseEntry {
    size_t &depth;
    ParseEntry(size_t &depth, const Location &at, std::string_view subject) : depth(depth) {
      if (depth == recursion_limit)
        fail_resource_limit(at, "compiler resource limit: " + std::to_string(recursion_limit) +
            " active recursive parsing entries while parsing " + std::string(subject));
      ++depth;
    }
    ParseEntry(const ParseEntry &) = delete;
    ParseEntry &operator=(const ParseEntry &) = delete;
    ~ParseEntry() { --depth; }
  };
  static void check_depth(size_t depth, const Location &at, std::string_view subject) {
    if (depth > structure_limit)
      fail_resource_limit(at, "compiler resource limit: " + std::to_string(structure_limit) +
          " source structure levels while parsing " + std::string(subject));
  }
  static size_t type_depth(const Type &type, const Location &at) {
    size_t result = 0;
    std::vector<std::pair<const Type *, size_t>> work{{&type, 1}};
    while (!work.empty()) {
      const auto [current, depth] = work.back(); work.pop_back();
      check_depth(depth, at, "a type");
      result = std::max(result, depth);
      if (current->target) work.emplace_back(current->target.get(), depth + 1);
      for (const auto *types : {&current->parameters, &current->bounds, &current->owner_bounds, &current->throws_types})
        for (const auto &nested : *types) work.emplace_back(&nested, depth + 1);
    }
    return result;
  }
  static size_t parameter_depth(const Parameter &parameter) {
    auto depth = type_depth(parameter.type, parameter.at);
    if (const auto &here = parameter.here) {
      depth = std::max(depth, 1 + type_depth(here->result, parameter.at));
      for (const auto &input : here->parameters) depth = std::max(depth, 1 + parameter_depth(input));
      for (const auto &failure : here->throws_types) depth = std::max(depth, 1 + type_depth(failure, parameter.at));
      if (here->feedback_fields) for (const auto &field : *here->feedback_fields)
        depth = std::max(depth, 1 + type_depth(field.type, field.at));
    }
    return depth;
  }
  Expr finish(Expr expression) {
    // Cache only complete nodes. Check incremental left/postfix trees before
    // recursive consumers or destruction can encounter an excessive depth.
    if (!depths_.contains(expression.get()))
      expression->span.past = std::max(expression->span.past, tokens_[cursor_ - 1].at.span.past);
    std::vector<std::pair<Expression *, bool>> work{{expression.get(), false}};
    while (!work.empty()) {
      const auto [node, ready] = work.back(); work.pop_back();
      if (depths_.contains(node)) continue;
      if (!ready) {
        work.emplace_back(node, true);
        for (const auto &child : node->children) work.emplace_back(child.get(), false);
        if (node->construction_reuser) work.emplace_back(node->construction_reuser.get(), false);
        if (node->definition && node->definition->body) work.emplace_back(node->definition->body.get(), false);
        continue;
      }
      size_t depth = 1;
      for (const auto &child : node->children) {
        depth = std::max(depth, depths_.at(child.get()) + 1);
        node->span.first = std::min(node->span.first, child->span.first);
        node->span.past = std::max(node->span.past, child->span.past);
      }
      if (const auto &reuser = node->construction_reuser) {
        depth = std::max(depth, depths_.at(reuser.get()) + 1);
        node->span.past = std::max(node->span.past, reuser->span.past);
      }
      const auto include_type = [&](const Type &type) { depth = std::max(depth, type_depth(type, node->at) + 1); };
      if (node->annotation) include_type(*node->annotation);
      if (node->owner_root_view) include_type(node->owner_root_view->schema);
      if (node->receiving) for (const auto &item : node->receiving->items)
        if (item.annotation) include_type(*item.annotation);
      if (node->definition) {
        auto &definition = *node->definition;
        definition.span = node->span;
        if (definition.body) {
          depth = std::max(depth, depths_.at(definition.body.get()) + 1);
          definition.span.past = std::max(definition.span.past, definition.body->span.past);
          node->span.past = definition.span.past;
        }
        for (const auto &parameter : definition.parameters) depth = std::max(depth, parameter_depth(parameter) + 1);
        for (const auto &parameter : definition.type_parameters) if (parameter.bound) include_type(*parameter.bound);
        for (const auto &parameter : definition.owner_parameters) if (parameter.root) include_type(*parameter.root);
        for (const auto &failure : definition.throws_types) include_type(failure);
        for (const auto *type : {&definition.result_type, &definition.index_type, &definition.parent_type})
          if (*type) include_type(**type);
        if (definition.symbol_owner) include_type(definition.symbol_owner->root);
      }
      check_depth(depth, node->at, "an expression");
      depths_.emplace(node, depth);
    }
    return expression;
  }

  const Token &peek() const { return tokens_[cursor_]; }
  bool is(const std::string &text, size_t ahead = 0) const {
    if (cursor_ + ahead >= tokens_.size()) return false;
    const auto &token = tokens_[cursor_ + ahead];
    return (token.kind == TokenKind::identifier || token.kind == TokenKind::punctuation) &&
           token.text == text;
  }
  bool ownership_qualifier(const std::string &resource, size_t ahead = 0) const {
    return is("own", ahead) && is(resource, ahead + 1);
  }
  bool exception_binding_head(size_t ahead = 0) const {
    return ownership_qualifier("exception", ahead) ||
           (is("exception", ahead) && tokens_[cursor_ + ahead + 1].kind == TokenKind::identifier && is(":", ahead + 2));
  }
  void expect_exception_binder() {
    take("own");
    expect("exception");
  }
  Type exception_holder(Type object) {
    needs_source_form_check_ = true;
    Type holder{Type::exception_holder};
    holder.target = std::make_shared<Type>(std::move(object));
    return holder;
  }
  size_t record_fault(const SyntaxDiagnostic &failure) {
    const auto token = std::lower_bound(tokens_.begin(), tokens_.end(), failure.at.span.first,
        [](const Token &candidate, size_t offset) { return candidate.at.span.first < offset; });
    if (token != tokens_.end() && token->at.span.first == failure.at.span.first && token->report)
      return *token->report;
    const auto report = reports_.size();
    reports_.push_back(failure);
    return report;
  }

  bool operand_boundary(SyntaxRole role) const {
    if (is(";") || is("}") || peek().kind == TokenKind::end) return true;
    if (role == SyntaxRole::module_item || role == SyntaxRole::block_item) return false;
    if (is(",") || is(")") || is("]")) return true;
    if (role == SyntaxRole::initializer || role == SyntaxRole::ref_group_item ||
        role == SyntaxRole::argument_operand) return false;
    return is("<-") || is("=") || is("in") || (role == SyntaxRole::binding_name && is(":"));
  }

  void synchronize_operand(size_t first, SyntaxRole role) {
    cursor_ = first;
    while (!operand_boundary(role)) {
      const auto close = closing_delimiter_[cursor_];
      cursor_ = close < tokens_.size() ? close + 1 : cursor_ + 1;
    }
  }

  Expr report_operand_error(size_t first, const SyntaxDiagnostic &fault, SyntaxRole role) {
    const auto report = record_fault(fault);
    Location location = tokens_[first].at;
    location.span.past = peek().at.span.first;
    auto result = make(Expression::Kind::syntax_error, {TokenKind::invalid, {}, std::move(location)});
    result->syntax_error = SyntaxErrorReference{role, report};
    return result;
  }

  Expr recover_operand(size_t first, const SyntaxDiagnostic &fault, SyntaxRole role) {
    synchronize_operand(first, role);
    return report_operand_error(first, fault, role);
  }

  Expr initializer_operand(HereAttachment attachment = HereAttachment::immediate,
                           bool owner_projection = true) {
    const auto first = cursor_;
    const auto saved = controls_;
    try {
      return expression(0, attachment, owner_projection);
    } catch (const LocatedFailure &failure) {
      controls_ = saved;
      return recover_operand(first, failure.diagnostic, SyntaxRole::initializer);
    }
  }

  Expr predicate_assertion() {
    using K = Expression::Kind;
    auto assertion = make(K::predicate_assertion, expect("assert"));
    assertion->children.push_back(initializer_operand());
    if (take(",")) {
      if (peek().kind != TokenKind::string)
        fail(peek().at, "expected a quoted assertion diagnostic");
      const auto message = tokens_[cursor_++];
      auto literal = make(K::string_literal, message);
      literal->text = text_literal(message);
      assertion->children.push_back(std::move(literal));
      needs_source_form_check_ = true;
    }
    return finish(std::move(assertion));
  }

  Expr local_binding_name() {
    const auto first = cursor_;
    try {
      return make(Expression::Kind::pointer, value_name());
    } catch (const LocatedFailure &failure) {
      auto binding = make(Expression::Kind::pointer, {TokenKind::invalid, {}, tokens_[first].at});
      binding->binding_name_error = recover_operand(first, failure.diagnostic, SyntaxRole::binding_name);
      return binding;
    }
  }

  void local_binding_annotation(Expression &binding) {
    if (!take(":")) return;
    binding.read_only = take("const");
    const auto first = cursor_;
    const auto saved = controls_;
    try {
      if (peek().kind != TokenKind::identifier && operand_boundary(SyntaxRole::type_annotation))
        fail(peek().at, "expected a type annotation");
      binding.annotation = parse_type();
    } catch (const LocatedFailure &failure) {
      controls_ = saved;
      binding.annotation_error = recover_operand(first, failure.diagnostic, SyntaxRole::type_annotation);
    }
  }

  Expr local_binding_item(const std::string &mode) {
    const auto first = cursor_;
    const auto saved = controls_;
    try {
      auto expr = local_binding_name();
      expr->declaration_kind = mode;
      local_binding_annotation(*expr);
      if (take("in")) expr->owner_name = ordinary_name().text;
      if (mode == "ref" && operand_boundary(SyntaxRole::ref_group_item)) {
        if (!expr->annotation && !expr->annotation_error && !expr->binding_name_error)
          fail(expr->at, "a bare ref declaration requires a target type");
        expr->kind = Expression::Kind::bare_ref_slot;
        return finish(std::move(expr));
      }
      if (take("<-")) expr->binding = "<-";
      else { expect("="); expr->binding = "="; }
      if (mode == "val" && expr->binding != "<-") fail(expr->at, "val initialization requires '<-', not '='");
      if (mode == "ref" && expr->binding != "=") fail(expr->at, "ref initialization requires '='; use val for an independent copy");
      expr->children.push_back(initializer_operand());
      return finish(std::move(expr));
    } catch (const LocatedFailure &failure) {
      if (mode != "ref") throw;
      controls_ = saved;
      return recover_operand(first, failure.diagnostic, SyntaxRole::ref_group_item);
    }
  }

  bool take(const std::string &text) {
    if (!is(text)) return false;
    ++cursor_;
    return true;
  }
  bool declaration_intro(size_t ahead = 0) const {
    return is(universal_token, ahead) || (is("forall", ahead) && is("[", ahead + 1));
  }
  bool take_declaration_intro() {
    if (is("where") && is("[", 1)) fail(peek().at, "generic declarations use 'forall' or '∀' before '['");
    if (!declaration_intro()) return false;
    ++cursor_;
    return true;
  }
  Token expect(const std::string &text) {
    if (!is(text)) fail(peek().at, "expected '" + text + "'");
    return tokens_[cursor_++];
  }
  bool here_header(size_t ahead = 0) const {
    if (!is("(", ahead)) return false;
    const auto close = closing_delimiter_[cursor_ + ahead];
    return close < tokens_.size() && is("=>", close + 1 - cursor_);
  }
  std::optional<PipelineOperator> next_pipeline_operator() const {
    return peek().kind == TokenKind::punctuation ? pipeline_operator(peek().text) : std::nullopt;
  }
  static bool accepts_supplied_body(const Expression &expr) {
    using K = Expression::Kind;
    return expr.kind == K::call || expr.kind == K::value_call ||
        expr.kind == K::perform || expr.kind == K::behave ||
        expr.kind == K::processor_composition || expr.kind == K::pipeline;
  }
  Token name(TokenKind kind) {
    if (peek().kind != kind)
      fail(peek().at, kind == TokenKind::symbol ? "expected a symbol name" : "expected a lexical name");
    return tokens_[cursor_++];
  }
  void skip_member_doclet() {
    if (peek().kind == TokenKind::multiline_string) ++cursor_;
  }
  std::vector<Parameter> parse_data_fields(bool lexical = false) {
    std::vector<Parameter> fields;
    expect("{");
    while (!take("}")) {
      skip_member_doclet();
      const bool fixed_binding = take("const");
      const bool raw_target = is("raw") && (is("ref", 1) || is("ptr", 1));
      if (raw_target) ++cursor_;
      if (is("region") || ownership_qualifier("region"))
        fail(peek().at, "region handles cannot be stored in user data fields");
      std::string mode;
      if (is("ref") || is("ptr") || is("val")) mode = tokens_[cursor_++].text;
      if (lexical && (mode.empty() || raw_target))
        fail(peek().at, "a lexical record component requires val, ref or ptr");
      auto field = name(TokenKind::identifier);
      type_separator();
      const bool read_only = take("const");
      auto type = parse_type();
      if (type == Type::void_type && !(raw_target && mode == "ptr"))
        fail(field.at, "a product field must have a value type");
      std::string owner;
      if (lexical && mode != "val") {
        expect("in");
        owner = owner_binder_name().text;
      }
      fields.push_back({field.text, type, field.at, false, {}});
      fields.back().declaration_kind = mode;
      fields.back().fixed_binding = fixed_binding;
      fields.back().read_only = read_only;
      fields.back().raw_target = raw_target;
      fields.back().owner = std::move(owner);
      if (!is("}")) expect(",");
    }
    return fields;
  }

  bool starts_labeled_sum_fields() const {
    size_t next = 1;
    if (tokens_[cursor_ + next].kind == TokenKind::multiline_string) ++next;
    if (is("const", next)) ++next;
    if (is("raw", next) && (is("ref", next + 1) || is("ptr", next + 1))) ++next;
    if (is("val", next) || is("ref", next) || is("ptr", next)) ++next;
    return tokens_[cursor_ + next].kind == TokenKind::identifier && is(":", next + 1);
  }

  std::vector<Parameter> parse_positional_sum_fields() {
    std::vector<Parameter> fields;
    expect("{");
    while (!take("}")) {
      skip_member_doclet();
      const auto at = peek().at;
      auto type = parse_type();
      if (type == Type::void_type) fail(at, "a positional sum field must have a value type");
      fields.push_back({{}, std::move(type), at, false, {}});
      if (!is("}")) expect(",");
    }
    return fields;
  }

  void parse_sum_alternatives(Form &form) {
    do {
      skip_member_doclet();
      auto name = ordinary_name();
      const auto first = name.at.span.first;
      if (!is("{")) fail(peek().at, "expected a sum payload in braces");
      const bool positional = !is("}", 1) && !starts_labeled_sum_fields();
      auto fields = positional ? parse_positional_sum_fields() : parse_data_fields();
      const auto past = tokens_[cursor_ - 1].at.span.past;
      form.sum_alternatives.push_back({std::move(name), std::move(fields), {first, past}, positional});
    } while (take("|"));
    take(";");
  }

  Token ordinary_name(bool lexical_value = false) {
    auto token = name(TokenKind::identifier);
    if (expression_keyword(token.text) || (module_keyword(token.text) && !(lexical_value && lexical_module_name(token.text))) ||
        intrinsic_name(token.text) ||
        token.text == "bool" || token.text == "void" || token.text == "ref")
      fail(token.at, "reserved keyword '" + token.text + "' cannot be used as an ordinary name");
    return token;
  }
  Token value_name() {
    if (expression_keyword(peek().text))
      fail(peek().at, "reserved expression name '" + peek().text + "' cannot declare a lexical value");
    return ordinary_name(true);
  }
  Token owner_binder_name() {
    auto token = ordinary_name();
    if (token.text == "handle") fail(token.at, "'handle' is reserved for the native C owner");
    if (token.text == "static") fail(token.at, "'static' is reserved for the image literal owner");
    return token;
  }
  static bool operation_token(const Token &token) {
    return (token.kind == TokenKind::identifier && (intrinsic_name(token.text) || token.text == "not" || identity_operation(token.text))) ||
           (token.kind == TokenKind::punctuation &&
            (binary_precedence(token.text) >= 0 || token.text == "!" || token.text == "=" || token.text == "<-" ||
             token.text == "·" || token.text == "<$>" || token.text == "<&>" || token.text == "<|>" ||
             token.text == ">>=" || token.text == "$" || token.text == "\\" ||
             swap_operation(token.text) || pipeline_operator(token.text)));
  }
  Token lexical_name(bool *operation = nullptr) {
    const bool parenthesized = take("(");
    if (operation) *operation = parenthesized;
    if (!parenthesized) return ordinary_name();
    auto op = tokens_[cursor_++];
    if (op.kind == TokenKind::identifier && op.text == "not") { op.text = "!"; op.kind = TokenKind::punctuation; }
    if (op.kind == TokenKind::identifier && op.text == "is" && take("not")) op.text = "is not";
    if (op.kind == TokenKind::punctuation && op.text == "[") {
      expect("]");
      if (take("<-")) op.text = "[]<-";
      else if (take("=")) op.text = "[]=";
      else op.text = "[]";
    } else if (!operation_token(op)) {
      fail(op.at, "expected an operator name");
    }
    if (op.text == "&&" || op.text == "||") fail(op.at, "short-circuit operators are control expressions");
    expect(")");
    return op;
  }
  void resource(Form &form, bool symbolic) {
    form.path = module_path();
    resource_selection(form, symbolic);
  }
  std::string module_path() {
    if (peek().kind != TokenKind::string) fail(peek().at, "expected a quoted module path");
    const auto token = name(TokenKind::string);
    std::string result;
    for (size_t i = 0; i < token.text.size(); ++i) {
      auto byte = token.text[i];
      if (byte == '\\') {
        byte = token.text[++i];
        if (byte != '\\' && byte != '"') fail(token.at, "module paths support only escaped backslash or quote");
      }
      result.push_back(byte);
    }
    return result;
  }
  static std::string text_literal(const Token &token) {
    std::string result(token.text.size(), '\0');
    std::size_t written = 0;
    if (const auto *error = cod_decode_text_literal(reinterpret_cast<const uint8_t *>(token.text.data()),
            token.text.size(), token.kind == TokenKind::multiline_string,
            reinterpret_cast<uint8_t *>(result.data()), &written))
      fail(token.at, error);
    result.resize(written);
    return result;
  }
  // A selected builtin is a reference. An alias still needs an ordinary name.
  bool integer_receiver_name() const { return is("UInt32") || is("UInt64"); }
  void resource_selection(Form &form, bool symbolic) {
    if (!symbolic) {
      form.resource_nature = resource_nature();
      if (!form.resource_nature && peek().kind == TokenKind::symbol)
        fail(peek().at, "symbolic resource selectors require 'var' or 'proc'");
    }
    form.symbolic = symbolic || peek().kind == TokenKind::symbol;
    const auto kind = form.symbolic ? TokenKind::symbol : TokenKind::identifier;
    form.name = form.symbolic || integer_receiver_name() ? name(kind).text : lexical_name(&form.operation).text;
    form.explicit_alias = take("as");
    form.alias = form.explicit_alias ? (form.symbolic ? name(kind).text : lexical_name(&form.alias_operation).text) : form.name;
    if (!form.explicit_alias) form.alias_operation = form.operation;
    if (form.alias_operation && identity_operation(form.alias))
      fail(form.at, "reference identity is an intrinsic operation and cannot be an imported user operation");
  }
  std::optional<Form::ResourceNature> resource_nature() {
    if ((is("var") || is("proc")) && tokens_[cursor_ + 1].kind == TokenKind::symbol) {
      if (take("var")) return Form::ResourceNature::variable;
      expect("proc");
      return Form::ResourceNature::procedure;
    }
    return {};
  }
  void resource_item(Form &form) {
    resource_selection(form, form.using_symbol);
    if (!form.symbolic && (form.kind == Form::Kind::using_resource || form.kind == Form::Kind::import_resource) && take("{")) {
      form.selected_members = member_selection(&form);
    }
    if (!take("with")) return;
    if (form.kind != Form::Kind::mixin_resource)
      fail(form.at, "a symbol map requires a mixed-in procedure");
    expect("{");
    while (!take("}")) {
      auto local = name(TokenKind::symbol);
      expect("as");
      auto source = name(TokenKind::symbol);
      form.mappings.push_back({local.text, source.text, local.at});
      expect(";");
    }
  }
  std::vector<Token> member_selection(Form *form = nullptr) {
    std::vector<Token> members;
    if (!take("..")) {
      do {
        members.push_back(lexical_name());
        if (form && take("as")) form->member_aliases.emplace(members.size() - 1, lexical_name());
      } while (take(",") && !is("}"));
    }
    expect("}");
    return members;
  }
  Type parse_type(Parameter *parameter = nullptr, Expression *assertion = nullptr) {
    const auto at = peek().at;
    const ParseEntry entry(recursion_, at, "a type");
    auto type = parse_type_impl(parameter, assertion);
    type_depth(type, at);
    return type;
  }
  ElementMode parse_element_mode() {
    if (take("val")) return ElementMode::value;
    if (take("ref")) return ElementMode::reference;
    if (take("ptr")) return ElementMode::pointer;
    return ElementMode::unspecified;
  }

  unsigned parse_element_modes() {
    if (!take("(")) return 0;
    unsigned modes = 0;
    do {
      const auto at = peek().at;
      const auto mode = element_mode_bit(parse_element_mode());
      if (!mode) fail(at, "expected val, ref or ptr in the element-mode set");
      if (modes & mode) fail(at, "duplicate element mode");
      modes |= mode;
    } while (take("|"));
    expect(")");
    return modes;
  }

  Type parse_nominal_argument() {
    const auto mode = parse_element_mode();
    auto type = parse_type();
    type.element_mode = mode;
    return type;
  }

  void parse_nominal_arguments(Type &type) {
    if (!is("[")) return;
    if (type.kind != Type::named)
      fail(peek().at, "type arguments require a nominal type name");
    ++cursor_;
    do { type.parameters.push_back(parse_nominal_argument()); } while (take(","));
    expect("]");
  }
  void nominal_type_parameters(Form &form, bool allow_placement = false) {
    std::set<std::string> names;
    bool defaulted = false;
    do {
      if (allow_placement && is("owner") && is(":", 2)) {
        expect("owner");
        const auto owner = owner_binder_name();
        if (!names.insert(owner.text).second)
          fail(owner.at, "duplicate placement owner '" + owner.text + "'");
        type_separator();
        form.placement_owner = OwnerParameter{owner.text, parse_type(), owner.at};
        form.placement_owner->structural_root = true;
        break;
      }
      const auto modes = parse_element_modes();
      auto parameter = ordinary_name();
      if (!names.insert(parameter.text).second)
        fail(parameter.at, "duplicate type parameter '" + parameter.text + "'");
      TypeParameter declaration{std::move(parameter.text), {}, parameter.at};
      declaration.element_modes = modes;
      if (take("=")) {
        declaration.default_type = parse_nominal_argument();
        defaulted = true;
      } else if (defaulted) {
        fail(parameter.at, "a required type parameter cannot follow a defaulted parameter");
      }
      form.type_parameters.push_back(std::move(declaration));
    } while (take(","));
    expect("]");
  }

  void read_view_parameters(Form &form) {
    if (!take("[")) return;
    std::set<std::string> names;
    do {
      const bool owner = take("owner");
      auto parameter = owner ? owner_binder_name() : ordinary_name();
      if (!names.insert(parameter.text).second)
        fail(parameter.at, "duplicate lexical record parameter '" + parameter.text + "'");
      if (owner) {
        form.view_owner_positions.push_back(form.type_parameters.size() + form.owner_parameters.size());
        form.owner_parameters.push_back({std::move(parameter.text), {}, parameter.at});
      } else {
        form.type_parameters.push_back({std::move(parameter.text), {}, parameter.at});
      }
    } while (take(","));
    expect("]");
  }
  bool array_type_parameters() const {
    size_t nested = 0;
    for (size_t offset = 0; cursor_ + offset < tokens_.size(); ++offset) {
      if (is("[", offset)) ++nested;
      if (is("]", offset)) {
        if (nested == 0) return is("[", offset + 1);
        --nested;
      }
      if (is(";", offset) || is("{", offset)) break;
    }
    return false;
  }
  Type callable_type(const Token &token) {
    Type type{Type::procedure};
    type.pure_callable = token.text == "func" || token.text == "function";
    if (is("[")) fail(peek().at, "callable types associate owners with 'with {region name}'; brackets list body captures");
    expect("(");
    if (!take(")")) {
      do {
        if (type.variadic) fail(peek().at, "only the last procedure parameter can be variadic");
        bool read_only = false;
        std::string mode;
        type.parameters.push_back(signature_type(read_only, mode));
        if (type.pure_callable)
          type.argument_modes.push_back(mode == "ref" ? ArgumentMode::borrowed_ref :
              mode == "ptr" ? ArgumentMode::borrowed_ptr : ArgumentMode::value);
        type.const_views.push_back(read_only);
        type.nullable_views.push_back(mode == "ptr");
        type.variadic = take("...");
      } while (take(","));
      expect(")");
    }
    if (std::ranges::all_of(type.argument_modes, [](auto mode) { return mode == ArgumentMode::value; }))
      type.argument_modes.clear();
    expect("->");
    bool result_const = false;
    std::string result_mode;
    type.target = std::make_shared<Type>(result_signature_type(result_const, result_mode));
    const bool named_procedure_result = !type.pure_callable && type.target->kind == Type::named && !type.target->target;
    if (result_mode == "val" && !numeric(*type.target) && *type.target != Type::boolean && !named_procedure_result)
      fail(token.at, "seed translation limit: explicit val callable results require a concrete scalar type");
    type.value_result = result_mode != "ref" && result_mode != "ptr" &&
        (result_const || result_mode == "val" || numeric(*type.target) || *type.target == Type::boolean ||
         *type.target == Type::void_type || *type.target == Type::never || type.target->kind == Type::procedure);
    type.const_views.push_back(result_const);
    type.nullable_views.push_back(result_mode == "ptr");
    if (std::none_of(type.const_views.begin(), type.const_views.end(), [](bool value) { return value; })) type.const_views.clear();
    if (std::none_of(type.nullable_views.begin(), type.nullable_views.end(), [](bool value) { return value; })) type.nullable_views.clear();
    if (take("with")) {
      expect("{");
      do {
        expect("region");
        const auto owner = ordinary_name();
        if (std::find(type.capture_owners.begin(), type.capture_owners.end(), owner.text) != type.capture_owners.end())
          fail(owner.at, "duplicate callable environment owner '" + owner.text + "'");
        type.capture_owners.push_back(owner.text);
      } while (take(","));
      expect("}");
    }
    if (take("throws")) type.throws_types.push_back(parse_type());
    return type;
  }

  Type parse_type_impl(Parameter *parameter, Expression *assertion) {
    if (take("(")) {
      auto type = parse_type(parameter, assertion);
      expect(")");
      return type;
    }
    auto token = name(TokenKind::identifier);
    if (token.text == "region" || (token.text == "own" && is("region")))
      fail(token.at, "region is a declaration keyword; use 'region name:Root' or 'own region name:Root'");
    if (token.text == "proc" || token.text == "procedure" || token.text == "func" || token.text == "function") {
      return callable_type(token);
    }
    if (token.text == "ref" || token.text == "ptr" || token.text == "val")
      fail(token.at, "ref/ptr/val are declaration modifiers, not type constructors; name the target type directly");
    auto type = simple_type(token);
    parse_nominal_arguments(type);
    if (take("(")) {
      // A named assertion can be a shaped fit. Keep a single-name argument
      // available as the existing unit annotation until operand binding.
      const bool shape = assertion && type.kind == Type::named;
      if (shape && (peek().kind != TokenKind::identifier || !is(")", 1))) {
        assertion->children.push_back(argument_operand(false, true, false));
        expect(")");
        return type;
      }
      auto unit = name(TokenKind::identifier);
      if (shape) assertion->children.push_back(finish(make(Expression::Kind::name, unit)));
      if (parameter) {
        parameter->automatic_conversion = take("*");
        if (is("<-") && !parameter->automatic_conversion)
          fail(peek().at, "a conversion route requires a starred parameter");
        while (take("<-")) parameter->conversion_route.push_back(name(TokenKind::identifier).text);
      }
      expect(")");
      Type annotated{Type::named, unit.text};
      annotated.target = std::make_shared<Type>(std::move(type));
      return annotated;
    }
    return type;
  }
  static Type simple_type(const Token &token) {
    if (const auto kind = builtin_numeric_type(token.text)) return *kind;
    if (token.text == "Rune") return Type::rune;
    if (token.text == "bool") return Type::boolean;
    if (token.text == "void") return Type::void_type;
    if (token.text == "String") return Type::string;
    if (token.text == "CString") return Type::c_string;
    return {Type::named, token.text};
  }
  void type_separator() {
    if (is("::")) fail(peek().at, "use a single colon for type annotations, or -> for callable results");
    expect(":");
  }
  Expr make(Expression::Kind kind, const Token &token) {
    auto expression = std::make_unique<Expression>();
    expression->kind = kind;
    expression->at = token.at;
    expression->text = token.text;
    expression->span = token.at.span;
    depths_.erase(expression.get());
    return expression;
  }
  Token field_name() {
    if (!take("(")) return name(TokenKind::identifier);
    auto field = field_name();
    expect(")");
    return field;
  }
  bool starts_checked_ref_argument() const {
    if (!is("not") || !is("null", 1) || is("in", 2) || is("is", 2)) return false;
    const auto kind = tokens_[cursor_ + 2].kind;
    return kind == TokenKind::identifier || kind == TokenKind::integer || kind == TokenKind::real ||
           kind == TokenKind::symbol || is("(", 2) || is("{", 2) || is("!", 2);
  }
  Expr argument_operand(bool accepts_ref, bool named, bool inline_here) {
    const auto first = cursor_;
    const auto saved = controls_;
    try {
      if (operand_boundary(SyntaxRole::argument_operand)) fail(peek().at, "expected an argument expression");
      std::optional<Location> checked_ref;
      if (accepts_ref && starts_checked_ref_argument()) {
        checked_ref = expect("not").at;
        expect("null");
      }
      Expr operand;
      if (inline_here && here_header()) {
        const auto start = peek();
        auto header = read_here_header();
        operand = read_here_body(std::move(header), start);
        if (checked_ref || is("..."))
          fail(start.at, "a here literal supplies one here parameter");
      } else operand = expression(0, HereAttachment::immediate, !named);
      operand->checked_ref_argument = std::move(checked_ref);
      operand->spread = take("...");
      if (operand->checked_ref_argument && operand->spread)
        fail(*operand->checked_ref_argument, "a checked ref selection supplies one ordinary argument");
      return operand;
    } catch (const LocatedFailure &failure) {
      controls_ = saved;
      return recover_operand(first, failure.diagnostic, SyntaxRole::argument_operand);
    }
  }
  void arguments(Expression &expr, bool allow_supplied_body = true) {
    const auto close = closing_delimiter_[cursor_];
    const bool follows_call = allow_supplied_body && close < tokens_.size() &&
        (is("{", close + 1 - cursor_) || here_header(close + 1 - cursor_));
    const bool labelled_yield = controls_.labelled_yield && expr.kind == Expression::Kind::call && expr.text == "yield";
    const bool inline_here = expr.kind == Expression::Kind::call || expr.kind == Expression::Kind::value_call;
    const bool region = expr.kind == Expression::Kind::make_region;
    const bool named = inline_here || region ||
        expr.kind == Expression::Kind::make_exception || expr.kind == Expression::Kind::make_object ||
        (accepts_supplied_body(expr) && follows_call) || labelled_yield;
    const bool accepts_ref_argument = expr.kind == Expression::Kind::call || expr.kind == Expression::Kind::value_call ||
        expr.kind == Expression::Kind::perform || expr.kind == Expression::Kind::behave;
    expect("(");
    if (!take(")")) {
      do {
        Expr argument;
        if (accepts_ref_argument && is("[") && is("]", 1) && is("...", 2)) {
          argument = make(Expression::Kind::empty_pack, expect("["));
          expect("]");
          argument->span.past = expect("...").at.span.past;
          argument->spread = true;
        } else if (!named || !is("->")) {
          argument = argument_operand(accepts_ref_argument, named, inline_here);
        }
        if (named && take("->")) {
          const bool construction = region || expr.kind == Expression::Kind::make_object ||
              expr.kind == Expression::Kind::make_exception;
          auto selected = make(Expression::Kind::named_argument, construction ? field_name() : value_name());
          if (argument) selected->children.push_back(std::move(argument));
          else if (labelled_yield) fail(selected->at, "a labelled yield operand cannot request a default");
          argument = std::move(selected);
        } else if (labelled_yield && !argument->syntax_error) {
          fail(argument->at, "a labelled yield requires a label for every operand");
        }
        expr.children.push_back(std::move(argument));
      } while (take(","));
      expect(")");
    }
    if (inline_here && declaration_intro()) fail(peek().at, "explicit call arguments use 'where'");
    if (inline_here && take("where")) {
      expect("[");
      do {
        const auto at = peek().at;
        auto actual = parse_nominal_argument();
        auto label = take("->") ? ordinary_name().text : std::string{};
        expr.explicit_arguments.push_back({std::move(actual), std::move(label), at});
      } while (take(","));
      expect("]");
      if (declaration_intro()) fail(peek().at, "explicit call arguments use 'where'");
      if (is("where")) fail(peek().at, "a call has only one where clause");
    }
  }
  Type region_annotation(bool owned, bool *read_only = nullptr) {
    Type type{Type::region};
    type.owned = owned;
    if (is("<")) fail(peek().at, "region root annotations use ':Root', not '<Root>'");
    if (is(":")) {
      type_separator();
      if (read_only) *read_only = take("const");
      type.target = std::make_shared<Type>(parse_type());
    }
    return type;
  }
  Type signature_type(bool &read_only, std::string &mode, bool native_handles = false) {
    if (is("ptr") || is("ref") || is("val") || (native_handles && is("handle") && !is("in", 1) && !declaration_intro(1) &&
        (!is("throws", 1) || is("in", 2)) &&
        tokens_[cursor_ + 1].kind == TokenKind::identifier)) mode = tokens_[cursor_++].text;
    read_only = take("const");
    if ((is("exception") && is(":", 1)) || ownership_qualifier("exception")) {
      if (!mode.empty() || read_only) fail(peek().at, "expected an unqualified exception holder");
      expect_exception_binder();
      expect(":");
      read_only = take("const");
      return exception_holder(parse_type());
    }
    if (is("region") || ownership_qualifier("region")) {
      if (read_only) fail(peek().at, "region target const belongs after the root annotation colon");
      const bool owned = take("own");
      expect("region");
      return region_annotation(owned, &read_only);
    }
    return parse_type();
  }
  Type result_signature_type(bool &read_only, std::string &mode, bool native_handles = false) {
    if (take(bottom_result_token)) return Type::never;
    if (is("raw") && is("ptr", 1)) {
      expect("raw");
      expect("ptr");
      mode = "raw ptr";
      read_only = take("const");
      return parse_type();
    }
    return signature_type(read_only, mode, native_handles);
  }
  Parameter parameter_declaration(bool native_handles = false, bool caller_places = false, bool protocol_field = false) {
    const bool fixed_binding = take("const");
    std::optional<Location> not_init_ref;
    if (!protocol_field && is("not") && is("init", 1)) {
      not_init_ref = expect("not").at;
      expect("init");
      not_init_ref->span.past = expect("ref").at.span.past;
      needs_source_form_check_ = true;
    }
    const bool initializes = !not_init_ref && caller_places && is("init") && is("val", 1) && is("var", 2);
    if (initializes) expect("init");
    const bool exception = !not_init_ref && exception_binding_head();
    if (exception) expect_exception_binder();
    const bool owned_region = !not_init_ref && ownership_qualifier("region");
    if (owned_region) expect("own");
    const bool regional = !not_init_ref && !exception && take("region");
    const bool raw = !protocol_field && !not_init_ref && !regional && !exception && is("raw") && is("ptr", 1);
    std::string mode;
    if (raw) {
      expect("raw");
      expect("ptr");
      mode = "ptr";
    } else if (not_init_ref) mode = "ref";
    else if (!regional && !exception && (is("ptr") || is("ref") || is("val") ||
        ((is("view") || (native_handles && is("handle"))) && !is(":", 1))))
      mode = tokens_[cursor_++].text;
    const bool place = !not_init_ref && caller_places && (mode == "val" || mode == "ref") &&
        is("var") && !is(":", 1);
    if (place) expect("var");
    auto param = value_name();
    Parameter parameter{param.text, Type::void_type, param.at, false, {}};
    parameter.fixed_binding = fixed_binding;
    parameter.not_init_ref = std::move(not_init_ref);
    if (regional) parameter.type = region_annotation(owned_region, &parameter.read_only);
    else {
      type_separator();
      parameter.read_only = take("const");
      auto object = parse_type(&parameter);
      if (raw && object != Type::void_type) fail(param.at, "seed raw pointer formals require a bounded void extent");
      parameter.type = raw ? raw_extent_type() : exception ? exception_holder(std::move(object)) : std::move(object);
    }
    parameter.declaration_kind = mode;
    if (place) parameter.caller_place = mode == "ref" ? Parameter::CallerPlace::reference_slot
        : initializes ? Parameter::CallerPlace::initializing : Parameter::CallerPlace::writable;
    if (take("in")) parameter.owner = ordinary_name().text;
    if (raw && parameter.owner.empty()) fail(param.at, "a raw pointer formal requires an explicit owner");
    if (exception && !parameter.owner.empty()) fail(param.at, "an exception holder establishes its own owner");
    if (mode == "val" && !place && !parameter.owner.empty()) fail(param.at, "a val parameter has callee-local bits storage, not an external owner");
    if (!regional && !exception && mode.empty() && !parameter.owner.empty()) parameter.declaration_kind = "ref";
    if (parameter.type == Type::void_type) fail(param.at, "a parameter must have a value type");
    parameter.variadic = take("...");
    return parameter;
  }
  static void result_kind(const std::string &mode, const std::string &owner, const Location &at) {
    if (mode == "val" && !owner.empty())
      fail(at, "a val result has no owner association; use ref T in O for a borrowed result");
    if ((mode == "ref" || mode == "ptr" || mode == "raw ptr") && owner.empty())
      fail(at, "a ref/ptr result requires an explicit external owner: use in O");
    if (mode == "handle" && owner.empty())
      fail(at, "a handle result requires an explicit input owner: use in O");
  }
  std::vector<Parameter> protocol_fields() {
    expect("{");
    std::vector<Parameter> fields;
    std::set<std::string> labels;
    while (!take("}")) {
      auto field = parameter_declaration(false, false, true);
      if (field.variadic) fail(field.at, "a protocol field cannot be variadic");
      if (!labels.insert(field.name).second) fail(field.at, "duplicate protocol label '" + field.name + "'");
      fields.push_back(std::move(field));
      if (!is("}")) expect(",");
    }
    return fields;
  }
  void here_result(HereSignature &signature, const Location &at) {
    if (is("{")) signature.feedback_fields = protocol_fields();
    else {
      signature.result = signature_type(signature.result_const, signature.result_kind);
      if (take("in")) signature.result_owner = ordinary_name().text;
      result_kind(signature.result_kind, signature.result_owner, at);
    }
  }
  void here_symbol_contract(Form &form, bool kind_first) {
    expect("(");
    if (!take(")")) {
      const size_t label = is("ref") || is("ptr") || is("val") || is("const") ? 1 : 0;
      const bool named = is(":", label + 1) || is("::", label + 1);
      if (kind_first && !named) fail(peek().at, "here symbol parameters require names");
      do {
        if (named) form.parameters.push_back(parameter_declaration());
        else {
          Parameter input{"", Type::void_type, peek().at, false, {}};
          input.type = signature_type(input.read_only, input.declaration_kind);
          if (take("in")) input.owner = ordinary_name().text;
          form.parameters.push_back(std::move(input));
        }
      } while (take(","));
      expect(")");
    }
    expect("->");
    expect(bottom_result_token);
    form.result_type = Type::never;
    if (take_declaration_intro()) generic_clause(form);
  }

  Parameter here_parameter() {
    const ParseEntry entry(recursion_, peek().at, "a here signature");
    expect("here");
    const auto param = value_name();
    Parameter parameter{param.text, Type::void_type, param.at, false, {}};
    auto &signature = *(parameter.here = std::make_shared<HereSignature>());
    expect("(");
    if (!take(")")) {
      do {
        if (is("here") && !is(":", 1)) {
          if (!signature.parameters.empty() && !signature.parameters.back().here)
            fail(peek().at, "here callable parameters must precede ordinary parameters");
          signature.parameters.push_back(here_parameter());
        } else signature.parameters.push_back(parameter_declaration());
      } while (take(","));
      expect(")");
    }
    if (is("yields")) add_yield_parameter(signature.parameters, true);
    else {
      expect("->");
      here_result(signature, param.at);
    }
    if (take("throws")) signature.throws_types.push_back(parse_type());
    if (is("...")) fail(peek().at, "a here parameter cannot be variadic");
    return parameter;
  }
  void add_yield_parameter(std::vector<Parameter> &parameters, bool allow_upstream_here) {
    const auto token = expect("yields");
    if (std::ranges::any_of(parameters, [](const auto &parameter) { return parameter.name == "yield"; }))
      fail(token.at, "yields introduces the first parameter 'yield', which is already declared");
    if (!allow_upstream_here && !parameters.empty() && parameters.front().here)
      fail(token.at, "yields supplies the first here parameter");
    Parameter yield{"yield", Type::void_type, token.at, false, {}};
    auto &signature = *(yield.here = std::make_shared<HereSignature>());
    signature.labelled = is("{");
    if (signature.labelled) {
      signature.parameters = protocol_fields();
      if (signature.parameters.empty()) fail(token.at, "a yields clause requires a value component");
    } else {
      Parameter output{"", Type::void_type, peek().at, false, {}};
      output.type = signature_type(output.read_only, output.declaration_kind);
      if (output.type == Type::void_type) fail(output.at, "a yields clause requires a value component");
      if (take("in")) output.owner = ordinary_name().text;
      result_kind(output.declaration_kind, output.owner, output.at);
      signature.parameters.push_back(std::move(output));
    }
    if (take("->")) here_result(signature, token.at);
    parameters.insert(parameters.begin(), std::move(yield));
  }
  void generator_contract(Form &form) {
    const bool upstream = !form.parameters.empty() && form.parameters.front().here &&
        !form.parameters.front().here->parameters.empty() && form.parameters.front().here->parameters.front().here;
    add_yield_parameter(form.parameters, upstream);
    form.result_type = Type::void_type;
  }
  void generic_clause(Form &form) {
    expect("[");
    do {
      if (is("region") || is("owner") || (is("const") && is("owner", 1))) {
        const bool read_only = take("const");
        const bool regional = take("region");
        if (!regional) expect("owner");
        auto owner = owner_binder_name();
        OwnerParameter parameter{owner.text, {}, owner.at, false, read_only};
        if (regional) { type_separator(); parameter.root = parse_type(); }
        else if (take(":")) {
          parameter.root = parse_type();
          parameter.structural_root = true;
        }
        form.owner_parameters.push_back(std::move(parameter));
      } else {
        if (is("[", 1)) {
          const auto site = peek().at;
          form.knowhow_constraints.emplace_back(site, parse_type());
          continue;
        }
        const auto modes = parse_element_modes();
        auto parameter = ordinary_name();
        for (const auto &previous : form.type_parameters)
          if (previous.name == parameter.text) fail(parameter.at, "duplicate type parameter '" + parameter.text + "'");
        TypeParameter type_parameter{parameter.text, {}, parameter.at};
        type_parameter.element_modes = modes;
        if (take("<:")) type_parameter.bound = parse_type();
        form.type_parameters.push_back(std::move(type_parameter));
      }
    } while (take(","));
    expect("]");
  }
  std::shared_ptr<const Expression> read_mirrored_slice() {
    auto pattern = make(Expression::Kind::case_arm, expect("("));
    read_slice_case_pattern(*pattern);
    expect(")");
    return finish(std::move(pattern));
  }

  void read_grouped_methods(Form &header) {
    expect("{");
    if (is("}")) fail(peek().at, "a method group needs a method");
    const auto public_parameters = std::make_shared<const std::vector<Parameter>>(std::move(header.parameters));
    while (!take("}")) {
      const auto open = expect("(");
      auto method = std::make_unique<Form>();
      method->at = open.at;
      method->kind = header.kind;
      method->name = header.name;
      method->exporting = header.exporting;
      method->default_exporting = header.default_exporting;
      method->group_parameters = public_parameters;
      method->parameters = *public_parameters;
      method->type_parameters = header.type_parameters;
      method->owner_parameters = header.owner_parameters;
      method->throws_types = header.throws_types;
      method->result_type = header.result_type;
      method->result_kind = header.result_kind;
      method->result_const = header.result_const;
      method->result_owner = header.result_owner;

      for (size_t i = 0; i < method->parameters.size(); ++i) {
        if (i != 0) expect(",");
        auto &slot = method->parameters[i];
        slot.default_initializer.reset();
        if (take("_")) continue;
        if (is(":", 1) && slot.type == Type::uint64 && slot.owner.empty() && slot.declaration_kind.empty()) {
          const auto input = parameter_declaration(true, true);
          if (input.type != slot.type || !input.owner.empty() || !input.declaration_kind.empty() || input.variadic)
            fail(input.at, "expected the declared group parameter type");
          slot.name = input.name;
          slot.at = input.at;
          continue;
        }
        if (slot.variadic || slot.here || slot.mirrored_slice ||
            !is("(") || !starts_slice_case_pattern(0))
          fail(peek().at, "expected a wildcard or mirrored slice in a grouped method slot");
        slot.mirrored_slice = read_mirrored_slice();
      }
      expect(")");
      expect("=>");
      if (is("{")) {
        method->body = block(false, false, false, true);
        take(";");
      } else {
        const auto first = peek();
        method->body = expression(0, HereAttachment::initializer_operand);
        if (method->kind == Form::Kind::procedure && method->result_type != Type::void_type) {
          auto result = make(Expression::Kind::return_value, first);
          result->children.push_back(std::move(method->body));
          method->body = finish(std::move(result));
        }
        if (!is("}")) expect(";");
      }
      method->span = {open.at.span.first, tokens_[cursor_ - 1].at.span.past};
      header.grouped_methods.push_back(std::move(method));
    }
  }

  void read_parameter_default(Parameter &parameter, bool named_source_callable) {
    if (!is("{")) return;
    if (!named_source_callable || parameter.variadic)
      fail(peek().at, "this parameter cannot declare a default");
    using Context = Parameter::Default::Context;
    if (is("{", 1) && tokens_[cursor_ + 1].at.span.first == peek().at.span.past) {
      parameter.default_initializer = Parameter::Default{Context::caller, block()};
      return;
    }
    expect("{");
    auto initializer = expression(0, HereAttachment::initializer_operand);
    expect("}");
    parameter.default_initializer = Parameter::Default{Context::definition, std::move(initializer)};
  }

  bool readonly_member_head(size_t ahead = 0) const {
    return is("const", ahead) && (is("func", ahead + 1) || is("proc", ahead + 1)) && !callable_binding(ahead);
  }

  bool short_view_receiver() const {
    if (peek().kind != TokenKind::identifier) return false;
    if (is(".", 1)) return true;
    if (!is("[", 1)) return false;
    const auto close = closing_delimiter_[cursor_ + 1];
    return close < tokens_.size() && is(".", close + 1 - cursor_);
  }

  void callable(Form &form, bool inline_effect = false, bool expression_form = false,
                bool knowhow_operation = false) {
    const bool readonly = !inline_effect && !expression_form && !knowhow_operation && take("const");
    form.conversion = !readonly && take("conversion");
    if (form.conversion && !is("function")) fail(peek().at, "conversion requires a pure function");
    form.owned_callable = !inline_effect && !expression_form && !knowhow_operation && functor_head() && take("functor");
    const bool function = form.owned_callable || take("function") || take("func");
    if (!function && !(inline_effect && peek().kind == TokenKind::symbol) && !take("proc")) expect("procedure");
    form.kind = function ? Form::Kind::function : Form::Kind::procedure;
    if (peek().kind == TokenKind::string) {
      const auto linkage = name(TokenKind::string);
      if (linkage.text != "C" || form.conversion || inline_effect || expression_form)
        fail(linkage.at, "C linkage requires a module-level func or proc declaration or definition");
      form.c_linkage = true;
    }
    form.symbolic = !function && peek().kind == TokenKind::symbol;
    const auto close = closing_delimiter_[cursor_];
    const bool long_receiver = is("(") && close < tokens_.size() && is(".", close + 1 - cursor_);
    if (readonly && !short_view_receiver())
      fail(peek().at, "const func or const proc requires a short instance receiver");
    if (is("const"))
      fail(peek().at, function ? "write 'const func' on a readonly instance method"
                               : "write 'const proc' on a readonly instance method");
    if (!expression_form && !inline_effect && (long_receiver || short_view_receiver())) {
      const auto at = peek().at;
      if (long_receiver) expect("(");
      Parameter receiver{"self", Type::void_type, at};
      receiver.fixed_binding = true;
      receiver.read_only = long_receiver ? take("const") : readonly;
      receiver.type = parse_type();
      if (long_receiver) {
        expect("in");
        receiver.owner = ordinary_name().text;
        receiver.declaration_kind = "ref";
        expect(")");
      } else receiver.declaration_kind = "view";
      expect(".");
      if (peek().kind == TokenKind::symbol) form.name = "@" + name(TokenKind::symbol).text;
      else if (is("(") && is("[", 1)) form.name = lexical_name().text;
      else if (is("(") && is("(", 1) && is(")", 2) && is(")", 3)) {
        form.name = "()";
        cursor_ += 4;
      } else form.name = ordinary_name().text;
      form.named_receiver = true;
      form.parameters.push_back(std::move(receiver));
      if (form.c_linkage || form.default_exporting)
        fail(form.at, "a named receiver method publishes through its type");
    } else if (!(expression_form && (is("(") || is("[")))) {
      form.name = form.symbolic ? name(TokenKind::symbol).text : lexical_name(&form.operation).text;
    }
    if (take("[")) {
      form.explicit_captures = true;
      if (!take("]")) {
        do {
          const auto binding = value_name();
          if (is("=") || is("<-")) fail(peek().at, "capture lists contain variable names; declare a var alias before the callable");
          form.captures.push_back({binding.text, binding.at});
        } while (take(","));
        expect("]");
      }
      if (!expression_form && function)
        fail(form.at, "captured functions are lexical callable expressions, not module method declarations");
    }
    const bool parameter_list = take("(");
    const auto pipeline = form.operation ? pipeline_operator(form.name) : std::nullopt;
    if (parameter_list) {
      if (!take(")")) {
        do {
          if (is("here") && !is(":", 1)) {
            if (!pipeline && form.parameters.size() > (form.named_receiver ? 1u : 0u) && !form.parameters.back().here)
              fail(peek().at, "here callable parameters must precede ordinary parameters");
            form.parameters.push_back(here_parameter());
          } else if (!form.c_linkage && !form.symbolic && !expression_form && !pipeline &&
                     is("(") && starts_slice_case_pattern(0)) {
            auto pattern = read_mirrored_slice();
            Parameter parameter{{}, Type::void_type, pattern->at, false, {}};
            parameter.mirrored_slice = std::move(pattern);
            form.parameters.push_back(std::move(parameter));
          } else {
            auto parameter = parameter_declaration(true, true);
            read_parameter_default(parameter, !form.c_linkage && !inline_effect && !expression_form);
            form.parameters.push_back(std::move(parameter));
          }
        } while (take(","));
        expect(")");
      }
    } else if (function) {
      fail(peek().at, "a function requires a parameter list");
    }
    if (pipeline) {
      if (form.parameters.size() != 2) fail(form.at, "a pipeline method requires two explicit operands");
      if (pipeline->reversed) std::swap(form.parameters[0], form.parameters[1]);
      form.name = pipeline->canonical_spelling();
    }
    const bool preceding_clause = take_declaration_intro();
    if (preceding_clause) generic_clause(form);
    if (is("yields")) generator_contract(form);
    else if (take("->")) {
      form.result_type = result_signature_type(form.result_const, form.result_kind, true);
      if (take("in")) form.result_owner = ordinary_name().text;
      if (form.result_type == Type::never && !form.result_owner.empty())
        fail(form.at, bottom_result_description);
    }
    result_kind(form.result_kind, form.result_owner, form.at);
    if (take("throws")) form.throws_types.push_back(parse_type());
    if (take_declaration_intro()) {
      if (preceding_clause) fail(form.at, "a callable declares its generic parameters in one clause");
      generic_clause(form);
    }
    if (take("throws")) {
      if (!form.throws_types.empty()) fail(peek().at, "duplicate throws clause");
      form.throws_types.push_back(parse_type());
    }
    for (auto &parameter : form.parameters) {
      if (parameter.selects_caller_place() && parameter.owner.empty()) {
        parameter.owner = "$place." + parameter.name;
        form.owner_parameters.push_back({parameter.owner, {}, parameter.at, false, true});
      }
      if (parameter.type.kind != Type::region) continue;
      const auto mentions = [&](auto &&self, const Type &type) -> bool {
        return std::find(type.capture_owners.begin(), type.capture_owners.end(), parameter.name) != type.capture_owners.end() ||
               (type.target && self(self, *type.target)) || std::any_of(type.parameters.begin(), type.parameters.end(),
                   [&](const Type &child) { return self(self, child); });
      };
      const bool used = form.result_owner == parameter.name || (form.result_type && mentions(mentions, *form.result_type)) ||
          std::any_of(form.parameters.begin(), form.parameters.end(),
              [&](const Parameter &other) { return other.owner == parameter.name || mentions(mentions, other.type); });
      if (!used) continue;
      if (!parameter.owner.empty() && parameter.owner != parameter.name)
        fail(parameter.at, "a named region owner cannot also name a different generic owner");
      parameter.owner = parameter.name;
      form.owner_parameters.push_back({parameter.name, parameter.type.target ? std::optional<Type>(*parameter.type.target) : std::nullopt,
                                       parameter.at, true});
    }
    std::set<std::string> generic_names;
    for (const auto &parameter : form.type_parameters) generic_names.insert(parameter.name);
    for (const auto &owner : form.owner_parameters)
      if (!generic_names.insert(owner.name).second)
        fail(owner.at, "duplicate generic parameter '" + owner.name + "'");
    for (size_t i = 0; i + 1 < form.parameters.size(); ++i)
      if (form.parameters[i].variadic) fail(form.parameters[i].at, "only the last parameter can be variadic");
    if (take("of")) {
      if (!parameter_list || inline_effect || expression_form || form.c_linkage || form.symbolic ||
          form.operation || form.conversion ||
          std::ranges::any_of(form.parameters, [](const auto &parameter) { return parameter.mirrored_slice != nullptr; }))
        fail(form.at, "seed needs an ordinary public header for these grouped methods");
      read_grouped_methods(form);
      take(";");
      return;
    }
    // Leave any doclet and publication prefix with the next operation.
    const bool declaration = take(";") || (knowhow_operation &&
        (is("}") || is("proc") || is("func") || is("using") || is("export") || is("default") ||
         peek().kind == TokenKind::multiline_string));
    if (declaration && form.owned_callable) fail(form.at, "a functor declaration requires a body");
    if (declaration && !parameter_list) fail(form.at, "a callable declaration requires a parameter list");
    if (form.named_receiver && !long_receiver) {
      auto &receiver = form.parameters.front();
      // A short scalar receiver or readonly requirement leaves the
      // synchronous loan's owner unnamed. Lexical views carry their own.
      if (receiver.read_only && (receiver.type == Type::uint64 || receiver.type == Type::uint32 ||
                                 receiver.type == Type::string || declaration)) {
        form.bind_implicit_receiver_owner();
      }
    }
    // Keep here contracts in the usual prefix. Self is the first
    // ordinary input, independent of the written parameter order.
    if (form.named_receiver && form.parameters.size() > 1 && form.parameters[1].here) {
      const auto first = form.parameters.begin();
      std::rotate(first, first + 1, std::find_if(first + 1, form.parameters.end(),
          [](const auto &parameter) { return !parameter.here; }));
    }
    if (inline_effect && !form.result_type) form.result_type = Type::void_type;
    if (declaration && !form.result_type && !form.c_linkage)
      fail(form.at, "a callable declaration requires an explicit result type");
    if (declaration && form.conversion)
      fail(form.at, "a conversion requires an implemented function method");
    if (!declaration) {
      const auto previous = std::exchange(controls_.labelled_yield, !form.parameters.empty() && form.parameters.front().here &&
          form.parameters.front().name == "yield" && form.parameters.front().here->labelled);
      form.body = block(false, false, false, true);
      controls_.labelled_yield = previous;
      if (!inline_effect && !expression_form) take(";");
    }
    if (inline_effect && (!form.symbolic || declaration || function))
      fail(form.at, "effect proc requires a symbolic procedure definition");
  }
  bool functor_head(size_t ahead = 0) const {
    return is("functor", ahead) && is("(", ahead + 2) &&
           tokens_[cursor_ + ahead + 1].kind == TokenKind::identifier;
  }

  bool cap_functor_head(size_t ahead = 0) const {
    return is("::", ahead + 1) && functor_head(ahead + 2) && tokens_[cursor_ + ahead].kind == TokenKind::identifier;
  }

  bool former_owned_head(size_t ahead = 0) const {
    return is("own", ahead) && (is("func", ahead + 1) || is("proc", ahead + 1));
  }

  bool callable_binding(size_t ahead = 0) const {
    const size_t prefix = ahead + (is("const", ahead) ? 1 : 0);
    return (is("func", prefix) || is("proc", prefix)) && tokens_[cursor_ + prefix + 1].kind == TokenKind::identifier &&
           (is("=", prefix + 2) || is(":", prefix + 2));
  }
  bool value_symbol_head(size_t offset = 0) const {
    return is("val", offset) && is("symbol", offset + 1);
  }
  bool here_symbol_head(size_t offset = 0) const {
    return is("here", offset) && is("symbol", offset + 1);
  }
  bool module_doclet_target(size_t head) const {
    if (is("default", head) && is("export", head + 1)) ++head;
    if (is("export", head)) ++head;
    if (cursor_ + head + 1 >= tokens_.size()) return false;
    const auto next = tokens_[cursor_ + head + 1].kind;
    if (readonly_member_head(head) || functor_head(head) || cap_functor_head(head) || former_owned_head(head)) return true;
    if (is("handle", head)) return is("type", head + 1);
    if (value_symbol_head(head) || here_symbol_head(head)) return tokens_[cursor_ + head + 2].kind == TokenKind::symbol;
    if (is("symbol", head)) return next == TokenKind::symbol ||
        (next == TokenKind::identifier &&
         !(is("from", head + 1) && tokens_[cursor_ + head + 2].kind == TokenKind::string));
    if (is("ref", head) || is("ptr", head)) return is("symbol", head + 1);
    if (is("region", head)) return is("symbol", head + 1) || (next == TokenKind::identifier && is("{", head + 2));
    if (is("data", head)) return next == TokenKind::identifier || next == TokenKind::string;
    if (is("view", head)) return next == TokenKind::identifier && (is("{", head + 2) || is("[", head + 2));
    if (is("function", head) || is("func", head) || is("procedure", head) || is("proc", head))
      return !callable_binding(head) && (next == TokenKind::identifier || next == TokenKind::symbol ||
             next == TokenKind::string || is("(", head + 1));
    return next == TokenKind::identifier && (is("type", head) || is("array", head) ||
        is("knowhow", head) || is("enum", head) || is("unit", head) || is("global", head) || is("conversion", head));
  }
  ReceivingItem receiving_item(bool operation_required, bool labelled) {
    const bool fixed = take("const");
    std::string kind;
    if (is("val") || is("ref") || is("ptr") || is("func")) kind = tokens_[cursor_++].text;
    const auto name = value_name();
    ReceivingItem item{name.text, name.at, std::move(kind), {}, {}, {}, {}, fixed};
    if (take(":")) {
      item.read_only = take("const");
      if (!item.read_only || (!is("=") && !is("<-") && !is(",") && !is(")") && !is("}") && !is("in")))
        item.annotation = parse_type();
    }
    if (take("in")) item.owner = ordinary_name().text;
    if (is("=") || is("<-")) item.operation = tokens_[cursor_++].text;
    else if (operation_required) fail(peek().at, "a receiving destination requires '=' or '<-'");
    if (!item.operation.empty()) {
      if (item.declaration_kind == "val" && item.operation != "<-")
        fail(item.at, "val initialization requires '<-', not '='");
      if (item.declaration_kind == "ref" && item.operation != "=")
        fail(item.at, "ref initialization requires '='");
      if (item.declaration_kind.empty() && (item.fixed_binding || item.annotation || item.read_only || !item.owner.empty()))
        fail(item.at, "an existing receiving destination cannot have a declaration annotation");
    }
    if (labelled) item.selector = is(",") || is("}") ? item.name : ordinary_name().text;
    return item;
  }
  void labelled_receiving(ReceivingHeader &header) {
    header.shape = ReceivingHeader::Shape::labelled;
    expect("{");
    while (!take("}")) {
      header.items.push_back(receiving_item(true, true));
      if (!is("}")) expect(",");
    }
  }
  static void validate_receivers(const ReceivingHeader &header) {
    std::map<std::string, bool> names;
    for (const auto &item : header.items) {
      if (item.skipped) continue;
      const bool fresh = item.operation.empty() || !item.declaration_kind.empty();
      if (const auto [found, inserted] = names.emplace(item.name, fresh); !inserted && (fresh || found->second))
        fail(item.at, "conflicting receiving destination '" + item.name + "'");
    }
  }
  Expr read_here_body(ReceivingHeader header, const Token &start) {
    validate_receivers(header);
    auto supplied = make(Expression::Kind::here_body, start);
    supplied->receiving = std::make_shared<ReceivingHeader>(std::move(header));
    if (is("=>", 1) || (is("{", 1) && is("=>", 2)))
      fail(peek().at, "write the receiving header as '(...) => ' before the here body");
    const bool previous = std::exchange(controls_.parsing_transfer, true);
    auto body = block();
    controls_.parsing_transfer = previous;
    if (!supplied->receiving->from_for) supplied->scoped = std::exchange(body->scoped, false);
    supplied->children.push_back(std::move(body));
    return finish(std::move(supplied));
  }
  void attach_body(Expression &call, ReceivingHeader header) {
    if (call.endpoints && call.endpoints->consumer)
      fail(peek().at, "a pipeline can have only one consumer");
    if (call.has_here_body()) fail(peek().at, "a call can supply only one trailing here body");
    auto supplied = read_here_body(std::move(header), peek());
    supplied->trailing_here_body = true;
    call.children.push_back(std::move(supplied));
    // The call was complete before its trailing operand was added.
    depths_.erase(&call);
  }
  ReceivingHeader read_here_header() {
    ReceivingHeader header{ReceivingHeader::Shape::ordered, {}};
    if (take("(")) {
      if (is("{")) labelled_receiving(header);
      else if (!is(")")) {
        header.items.push_back(receiving_item(false, false));
        if (!header.items.front().operation.empty()) {
          header.shape = ReceivingHeader::Shape::single;
          take(",");
        } else {
          while (take(",") && !is(")")) {
            auto item = receiving_item(false, false);
            if (!item.operation.empty()) fail(item.at, "an explicit receiving operation requires a single destination or a labelled spec");
            header.items.push_back(std::move(item));
          }
        }
      }
      expect(")");
      expect("=>");
    }
    return header;
  }
  void trailing_body(Expression &call) {
    attach_body(call, read_here_header());
  }
  Expr generator_for(const Location &at) {
    ReceivingHeader header{ReceivingHeader::Shape::single, {}, true};
    if (is("{")) {
      labelled_receiving(header);
      expect(":=");
    } else header.items.push_back(receiving_item(true, false));
    auto producer = expression(0, HereAttachment::for_body);
    if (!accepts_supplied_body(*producer)) fail(at, "a generator for loop requires a producer call");
    attach_body(*producer, std::move(header));
    return producer;
  }
  bool labelled_result_head() const {
    if (!is("{")) return false;
    const auto close = closing_delimiter_[cursor_];
    if (close >= tokens_.size()) return false;
    for (auto at = cursor_ + 1; at < close; ++at) {
      if (is(";", at - cursor_)) return false;
      if (is("->", at - cursor_)) {
        return tokens_[at + 1].kind == TokenKind::identifier &&
            (is(",", at + 2 - cursor_) || is("}", at + 2 - cursor_));
      }
      const auto end = closing_delimiter_[at];
      if (end < close) at = end;
    }
    return false;
  }

  Expr read_labelled_result() {
    auto result = make(Expression::Kind::labelled_result, expect("{"));
    do {
      auto value = argument_operand(false, true, false);
      expect("->");
      auto component = make(Expression::Kind::named_argument, value_name());
      component->children.push_back(std::move(value));
      result->children.push_back(finish(std::move(component)));
    } while (take(",") && !is("}"));
    expect("}");
    return finish(std::move(result));
  }

  Expr return_expression(const Token &token, bool guard_arm = false) {
    auto expr = make(Expression::Kind::return_value, token);
    if (labelled_result_head()) expr->children.push_back(read_labelled_result());
    else if (!is(";") && !is("}") && !(guard_arm && is("else")))
      expr->children.push_back(expression());
    return finish(std::move(expr));
  }

  Expr conditional_predicate() {
    const auto opening = cursor_;
    expect("(");
    const auto first = cursor_;
    const auto closing = closing_delimiter_[opening];
    const auto saved = controls_;
    try {
      auto condition = expression();
      expect(")");
      return condition;
    } catch (const LocatedFailure &failure) {
      if (closing >= tokens_.size() || cursor_ > closing) throw;
      controls_ = saved;
      cursor_ = closing;
      auto condition = report_operand_error(first, failure.diagnostic, SyntaxRole::condition);
      expect(")");
      return condition;
    }
  }

  Expr return_conditional(const Token &opening_if) {
    using K = Expression::Kind;
    const ParseEntry entry(recursion_, opening_if.at, "a return-state conditional");
    auto condition = make(K::return_test, expect("returning"));
    const bool bare = is("{");
    if (!bare) expect("(");
    if (!bare && !is(")")) {
      if (take("in")) condition->owner_name = ordinary_name().text;
      else {
        condition->fixed_binding = take("const");
        if (is("val") || is("ref") || is("ptr")) condition->declaration_kind = tokens_[cursor_++].text;
        condition->binding = value_name().text;
        if (take(":")) {
          condition->read_only = take("const");
          condition->annotation = parse_type();
        }
        if (take("in")) condition->owner_name = ordinary_name().text;
      }
    }
    if (!bare) expect(")");
    auto expr = make(K::conditional, opening_if);
    expr->children.push_back(std::move(condition));
    expr->children.push_back(block());
    if (!take("else")) expr->children.push_back(make(K::block, opening_if));
    else if (is("if", 0) && is("returning", 1)) expr->children.push_back(return_conditional(expect("if")));
    else expr->children.push_back(block());
    return finish(std::move(expr));
  }

  void field_initializers(Expression &expr) {
    expect("{");
    while (!take("}")) {
      auto field = make(Expression::Kind::field, field_name());
      if (take("=")) field->binding = "=";
      else { expect("<-"); field->binding = "<-"; }
      field->children.push_back(initializer_operand());
      expr.children.push_back(std::move(field));
      if (!is("}")) expect(";");
      else take(";");
    }
  }

  bool starts_field_initializer() const {
    size_t field = 0;
    while (is("(", field)) ++field;
    if (tokens_[cursor_ + field].kind != TokenKind::identifier) return false;
    for (size_t close = 1; close <= field; ++close)
      if (!is(")", field + close)) return false;
    return is("<-", field * 2 + 1) || is("=", field * 2 + 1);
  }
  Expr construction_label() {
    const ParseEntry entry(recursion_, peek().at, "an initializer label");
    if (is("(")) {
      auto group = make(Expression::Kind::grouped, expect("("));
      group->children.push_back(construction_label());
      expect(")");
      return finish(std::move(group));
    }
    auto label = make(Expression::Kind::name, name(TokenKind::identifier));
    label->construction_label = true;
    return finish(std::move(label));
  }

  Expr finish_exception_construction(Expr expr) {
    needs_source_form_check_ = true;
    Expr placement;
    if (take("in")) {
      expr->exception_placement = Expression::ExceptionPlacement::capacity;
      expect("region");
      expect("(");
      placement = expression(0, HereAttachment::initializer_operand, false);
      expect("->");
      expect("capacity");
      expect(")");
    } else if (take("from")) {
      expr->exception_placement = Expression::ExceptionPlacement::cause;
      const auto attachment = expr->constructor_arguments ? HereAttachment::immediate : HereAttachment::initializer_operand;
      placement = expression(0, attachment);
    }
    if (is("in") || is("from")) fail(peek().at, "an exception construction has at most one placement clause");
    if (!expr->constructor_arguments) {
      expr->initializer_block = true;
      field_initializers(*expr);
    }
    if (placement) expr->children.push_back(std::move(placement));
    return expr;
  }

  Expr exception_construction(const Token &token) {
    auto expr = make(Expression::Kind::make_exception, token);
    expr->annotation = Type{Type::named, ordinary_name().text};
    expr->constructor_arguments = is("(");
    if (expr->constructor_arguments) arguments(*expr, false);
    return finish_exception_construction(std::move(expr));
  }

  Expr region_construction(const Token &token, bool read_only) {
    auto result = make(Expression::Kind::make_region, token);
    result->intrinsic_region = true;
    result->read_only = read_only;
    bool opens_image = false;
    if (is("(")) {
      arguments(*result, false);
      opens_image = !result->children.empty() &&
          result->children.front()->kind != Expression::Kind::named_argument &&
          !result->children.front()->syntax_error;
      if (opens_image) {
        if (!read_only || result->children.size() != 2 ||
            result->children.back()->kind != Expression::Kind::named_argument ||
            result->children.back()->text != "ptr_bits" || result->children.front()->spread)
          fail(token.at, "open a DBMR with 'make const region(path, width -> ptr_bits)'");
        if (is("{")) fail(peek().at, "opening a DBMR takes no root initializers");
      }
      std::set<std::string_view> options;
      for (const auto &argument : std::span(result->children).subspan(opens_image ? 1 : 0)) {
        if (argument->syntax_error) continue;
        if (argument->kind != Expression::Kind::named_argument || argument->children.size() != 1 ||
            argument->children.front()->spread)
          fail(argument->at, "a built-in region option requires one operand and a label");
        const auto &label = argument->text;
        if (label != "capacity_hint" && label != "ptr_bits" && label != "max_backing_size" && label != "publish_hint")
          fail(argument->at, "unknown built-in region option '" + label + "'");
        if (!options.insert(label).second)
          fail(argument->at, "duplicate built-in region option '" + label + "'");
      }
    }
    if (opens_image) return result;
    if (peek().kind == TokenKind::identifier) {
      const auto name = is(":", 1) ? owner_binder_name() : ordinary_name();
      if (take(":")) {
        result->owner_name = name.text;
        result->annotation = parse_type();
      } else result->annotation = Type{Type::named, name.text};
      if (is("(")) fail(peek().at, "put intrinsic region options directly after 'region'");
    }
    result->initializer_block = true;
    result->children.push_back(block(true));
    return result;
  }

  Expr catch_handler(bool &catch_all) {
    expect("(");
    auto handler = make(Expression::Kind::handler, value_name());
    if (take(":")) {
      handler->read_only = take("const");
      handler->annotation = parse_type();
    } else catch_all = true;
    expect(")");
    handler->children.push_back(block());
    return handler;
  }

  bool starts_slice_case_pattern(size_t ahead) const {
    const auto open = cursor_ + ahead;
    const auto close = closing_delimiter_[open];
    if (close >= tokens_.size()) return false;
    if (is("..", ahead + 1) || is("..=", ahead + 1)) return true;
    if (!is("val", ahead + 1) && !is("_", ahead + 1)) return false;
    for (auto at = open + 2; at < close; ++at) {
      const auto &token = tokens_[at].text;
      if (token == ".." || token == "..=") return true;
      if (token == "(" || token == "[" || token == "{") {
        const auto nested = closing_delimiter_[at];
        if (nested >= close) return false;
        at = nested;
      }
    }
    return false;
  }

  bool starts_full_case_arm(size_t ahead = 0) const {
    if (!is("(", ahead)) return false;
    const auto delimiter = closing_delimiter_[cursor_ + ahead];
    if (delimiter >= tokens_.size()) return false;
    const auto close = delimiter - cursor_;
    return is("|", close + 1) || (is("->", close + 1) &&
           (is("{", close + 2) || is("throw", close + 2) || starts_slice_case_pattern(ahead)));
  }
  bool case_arm_separator(size_t ahead) const {
    return is("|", ahead) || is("->", ahead);
  }
  bool starts_direct_case_receiver(size_t ahead = 0) const {
    return (is("ref", ahead) || is("val", ahead)) && cursor_ + ahead + 1 < tokens_.size() &&
           tokens_[cursor_ + ahead + 1].kind == TokenKind::identifier;
  }
  bool starts_raw_ptr_case_receiver(size_t ahead = 0) const {
    return is("raw", ahead) && is("ptr", ahead + 1) && cursor_ + ahead + 2 < tokens_.size() &&
           tokens_[cursor_ + ahead + 2].kind == TokenKind::identifier;
  }
  bool starts_short_receiver_arm(size_t ahead) const {
    if (!starts_direct_case_receiver(ahead)) return false;
    auto next = ahead + 2;
    if (!is(":", next)) return is("ref", ahead) && case_arm_separator(next);
    ++next;
    if (case_arm_separator(next)) return is("val", ahead);
    if (is("const", next)) ++next;
    // The arrows in a callable type belong to the type, so only scan
    // ordinary named or grouped target types here.
    if (is("func", next) || is("proc", next) || is("function", next) || is("procedure", next))
      return false;
    const auto after_group = [&]() {
      const auto close = closing_delimiter_[cursor_ + next];
      if (close >= tokens_.size()) return false;
      next = close + 1 - cursor_;
      return true;
    };
    if (is("(", next)) {
      if (!after_group()) return false;
    } else {
      if (cursor_ + next >= tokens_.size() || tokens_[cursor_ + next].kind != TokenKind::identifier)
        return false;
      ++next;
      if (is("[", next) && !after_group()) return false;
      if (is("(", next) && !after_group()) return false;
    }
    if (is("in", next)) {
      ++next;
      if (cursor_ + next >= tokens_.size() || tokens_[cursor_ + next].kind != TokenKind::identifier)
        return false;
      ++next;
    }
    return case_arm_separator(next);
  }
  bool starts_integer_case_pattern(size_t ahead = 0) const {
    const auto digits = cursor_ + ahead + (is("-", ahead) ? 1 : 0);
    return digits < tokens_.size() && tokens_[digits].kind == TokenKind::integer;
  }
  bool starts_short_case_arm(size_t ahead = 0) const {
    const auto first = cursor_ + ahead;
    if (starts_integer_case_pattern(ahead)) {
      auto next = ahead + (is("-", ahead) ? 2 : 1);
      if (is(":", next)) {
        ++next;
        if (cursor_ + next < tokens_.size() && tokens_[cursor_ + next].kind == TokenKind::identifier) ++next;
      }
      return case_arm_separator(next);
    }
    if (first >= tokens_.size() || tokens_[first].kind != TokenKind::identifier) return false;
    if (starts_raw_ptr_case_receiver(ahead)) return case_arm_separator(ahead + 3);
    if (case_arm_separator(ahead + 1) || starts_short_receiver_arm(ahead)) return true;
    if (!is("{", ahead + 1)) return false;
    const auto close = closing_delimiter_[first + 1];
    if (close >= tokens_.size()) return false;
    const auto next = close + 1 - cursor_;
    return case_arm_separator(next);
  }
  void case_reception(Expression &arm) {
    ReceivingHeader reception;
    reception.shape = ReceivingHeader::Shape::labelled;
    expect("{");
    while (!take("}")) {
      ReceivingItem item;
      if (is("_") && (is(",", 1) || is("}", 1))) {
        item.at = expect("_").at;
        item.skipped = true;
      } else item = receiving_item(false, false);
      const auto shape = item.operation.empty() ? ReceivingHeader::Shape::ordered : ReceivingHeader::Shape::labelled;
      if (reception.items.empty()) reception.shape = shape;
      if (reception.shape != shape) fail(item.at, "cannot mix positional and labeled case receivers");
      if (shape == ReceivingHeader::Shape::labelled)
        item.selector = is(",") || is("}") ? item.name : ordinary_name().text;
      reception.items.push_back(std::move(item));
      if (!is("}")) expect(",");
    }
    validate_receivers(reception);
    for (const auto &item : reception.items) {
      if (item.skipped) continue;
      auto binding = make(Expression::Kind::pointer, Token{TokenKind::identifier, item.name, item.at});
      binding->annotation = item.annotation;
      binding->declaration_kind = item.declaration_kind;
      binding->fixed_binding = item.fixed_binding;
      binding->read_only = item.read_only;
      binding->owner_name = item.owner;
      arm.case_bindings.push_back(std::move(binding));
    }
    arm.receiving = std::make_shared<ReceivingHeader>(std::move(reception));
  }
  bool at_braced_case_body(size_t guard_first) const {
    if (!is("->") || !is("{", 1) || closing_delimiter_[cursor_ + 1] >= tokens_.size()) return false;
    // A matched group can contain a separate arrow, for example a call's named argument.
    for (auto at = guard_first; at < cursor_; ++at) {
      const auto &token = tokens_[at];
      if (token.kind != TokenKind::punctuation) continue;
      if (token.text == "(" || token.text == "[" || token.text == "{") {
        const auto close = closing_delimiter_[at];
        if (close >= cursor_) return false;
        at = close;
      } else if (token.text == ")" || token.text == "]" || token.text == "}") {
        return false;
      }
    }
    return true;
  }

  Expr case_guard_operand() {
    const auto first = cursor_;
    const auto saved = controls_;
    try {
      return expression(0, HereAttachment::immediate, false);
    } catch (const LocatedFailure &failure) {
      if (!at_braced_case_body(first)) throw;
      controls_ = saved;
      return report_operand_error(first, failure.diagnostic, SyntaxRole::case_guard);
    }
  }

  void read_slice_case_field(Expression &arm, unsigned field) {
    auto binding = [&] {
      if (is("_")) return make(Expression::Kind::name, expect("_"));
      expect("val");
      auto value = make(Expression::Kind::pointer, value_name());
      value->declaration_kind = "val";
      if (take(":")) value->annotation = parse_type();
      return value;
    }();
    arm.selector_fields |= field;
    arm.case_bindings.push_back(finish(std::move(binding)));
  }

  void read_slice_case_pattern(Expression &arm) {
    arm.slice_case_pattern = true;
    using E = Expression;
    if (!is("..") && !is("..=")) read_slice_case_field(arm, E::selector_start);
    if (take("..=")) arm.text = "..=";
    else arm.text = expect("..").text;
    if (!is(")") && !is("by")) read_slice_case_field(arm, E::selector_stop);
    if ((arm.selector_fields & (E::selector_start | E::selector_stop)) ==
        (E::selector_start | E::selector_stop))
      fail(arm.at, "a slice pattern must omit at least one endpoint");
    if (take("by")) read_slice_case_field(arm, E::selector_step);
  }

  Expr read_case_arm(bool short_head) {
    using K = Expression::Kind;
    const bool slice = !short_head && starts_slice_case_pattern(0);
    auto arm = make(K::case_arm, short_head ? peek() : expect("("));
    if (slice) read_slice_case_pattern(*arm);
    else if (!short_head && is(")")) arm->text = "_";
    else if (starts_raw_ptr_case_receiver()) {
      expect("raw");
      expect("ptr");
      auto binding = make(K::pointer, value_name());
      binding->declaration_kind = "raw ptr";
      arm->case_bindings.push_back(finish(std::move(binding)));
    } else if (starts_direct_case_receiver()) {
      const bool value = take("val");
      if (!value) expect("ref");
      auto binding = make(K::pointer, value_name());
      binding->declaration_kind = value ? "val" : "ref";
      if (value) {
        expect(":");
        binding->annotation = parse_type();
      } else if (take(":")) {
        binding->read_only = take("const");
        binding->annotation = parse_type();
        if (take("in")) binding->owner_name = ordinary_name().text;
      }
      arm->case_bindings.push_back(finish(std::move(binding)));
    } else if (starts_integer_case_pattern()) {
      const auto numeral = peek();
      const bool negative = take("-");
      const auto digits = tokens_[cursor_++];
      if (negative && numeral.at.span.past != digits.at.span.first)
        fail(numeral.at, "a negative integer case literal requires an adjacent sign");
      arm->integer_case_pattern = true;
      arm->text = negative ? "-" + digits.text : digits.text;
      arm->at = numeral.at;
      arm->at.span.past = digits.at.span.past;
      if (take(":")) arm->annotation = parse_type();
    } else {
      const bool literal = is("null") || is("true") || is("false");
      if (short_head && !literal) arm->text = ordinary_name().text;
      else {
        const auto pattern = peek();
        if (pattern.kind != TokenKind::identifier || (!short_head && !is(")", 1) && !is("{", 1)))
          fail(pattern.at, "case pattern is outside the supported seed profile");
        arm->text = tokens_[cursor_++].text;
      }
      if (is("{")) case_reception(*arm);
    }
    if (!short_head) expect(")");
    if (take("|") && !is("->")) arm->children.push_back(case_guard_operand());
    expect("->");
    if (is("throw")) {
      if (arm->text != "_" || arm->receiving || !arm->children.empty())
        fail(peek().at, "the unbraced throwing arm requires an unguarded catch-all");
      arm->children.push_back(make(K::case_failure, expect("throw")));
    } else if ((!short_head && !slice) || is("{")) {
      arm->children.push_back(block());
    } else {
      if (is("return") || is("break") || is("continue") || is("rethrow") || is("defer") || is("fallthrough"))
        fail(peek().at, "use braces for explicit control in a case arm");
      auto group = make(K::block, peek());
      group->children.push_back(expression());
      arm->children.push_back(finish(std::move(group)));
    }
    return finish(std::move(arm));
  }
  Expr case_expression(const Token &token) {
    using K = Expression::Kind;
    auto result = make(K::case_expression, token);
    result->children.push_back(expression());
    expect("of");
    expect("{");
    const bool previous = std::exchange(controls_.parsing_case, true);
    while (!take("}")) {
      if (peek().kind == TokenKind::end) fail(peek().at, "unterminated case body");
      if (is(";") && (starts_short_case_arm(1) || starts_full_case_arm(1))) ++cursor_;
      const auto first = cursor_;
      const auto saved = controls_;
      const bool short_head = starts_short_case_arm();
      const bool arm = short_head || starts_full_case_arm();
      try {
        if (arm) {
          result->children.push_back(read_case_arm(short_head));
        } else {
          auto item = is("assert") ? predicate_assertion() : expression();
          auto span = tokens_[first].at;
          span.span.past = is(";") ? peek().at.span.past : item->span.past;
          const auto report = record_fault({span, "only arms are allowed as direct case items"});
          auto misplaced = make(K::syntax_error, {TokenKind::invalid, {}, std::move(span)});
          misplaced->syntax_error = SyntaxErrorReference{SyntaxRole::misplaced_case_item, report};
          misplaced->children.push_back(std::move(item));
          result->children.push_back(finish(std::move(misplaced)));
        }
      } catch (const LocatedFailure &failure) {
        controls_ = saved;
        result->children.push_back(recover_operand(first, failure.diagnostic, SyntaxRole::block_item));
      }
      if (take(";") || is("}")) continue;
      if (!arm || (!starts_short_case_arm() && !starts_full_case_arm())) expect(";");
    }
    controls_.parsing_case = previous;
    return result;
  }

  void bracket_operands(Expression &expr) {
    if (take("]")) return;
    do { expr.children.push_back(argument_operand(false, false, false)); }
    while (take(",") && !is("]"));
    expect("]");
  }

  Expr primary(HereAttachment attachment, bool owner_projection) {
    const bool pipeline_operand = attachment == HereAttachment::pipeline_body;
    auto token = peek();
    if (take("[")) {
      auto array = make(Expression::Kind::array_literal, token);
      bracket_operands(*array);
      return array;
    }
    if (token.kind == TokenKind::string || token.kind == TokenKind::multiline_string) {
      ++cursor_;
      auto literal = make(Expression::Kind::string_literal, token);
      literal->text = text_literal(token);
      literal->multiline_text = token.kind == TokenKind::multiline_string;
      return literal;
    }
    if (is("here") && tokens_[cursor_ + 1].kind == TokenKind::identifier) {
      expect("here");
      auto binding = make(Expression::Kind::here_binding, value_name());
      expect("=");
      binding->children.push_back(expression());
      return binding;
    }
    if (is("view") && tokens_[cursor_ + 1].kind == TokenKind::identifier && (is(":=", 2) || is(":", 2))) {
      expect("view");
      auto binding = make(Expression::Kind::view_binding, value_name());
      if (take(":")) binding->annotation = parse_type();
      expect(":=");
      binding->children.push_back(expression());
      return binding;
    }
    if (former_owned_head()) fail(token.at, "own func and own proc are retired");
    if (callable_binding()) {
      const bool fixed_binding = take("const");
      const auto mode = tokens_[cursor_++].text;
      auto group = make(Expression::Kind::pointer_group, token);
      group->declaration_kind = mode;
      group->fixed_binding = fixed_binding;
      auto binding = make(Expression::Kind::pointer, value_name());
      binding->declaration_kind = mode;
      if (take(":")) { binding->read_only = take("const"); binding->annotation = parse_type(); }
      expect("=");
      binding->binding = "=";
      binding->children.push_back(expression());
      group->children.push_back(std::move(binding));
      return group;
    }
    if (is("proc") || is("procedure") || is("func") || is("function")) {
      auto definition = std::make_shared<Form>();
      definition->at = token.at;
      callable(*definition, false, true);
      if (definition->symbolic || definition->operation || !definition->body)
        fail(token.at, "a lexical callable expression requires a body and a lexical name or no name");
      auto expr = make(Expression::Kind::callable, token);
      expr->definition = std::move(definition);
      return expr;
    }
    if ((is("handle") && tokens_[cursor_ + 1].kind == TokenKind::identifier) ||
        ownership_qualifier("handle") || (is("const") && ownership_qualifier("handle", 1))) {
      const bool fixed = take("const");
      const bool owned = take("own");
      expect("handle");
      auto expr = make(Expression::Kind::native_handle_binding, value_name());
      expr->fixed_binding = fixed;
      type_separator();
      expr->annotation = parse_type();
      if (!owned && take("in")) expr->owner_name = ordinary_name().text;
      expr->binding = owned ? "<-" : "=";
      expect(expr->binding);
      expr->children.push_back(expression());
      return expr;
    }
    if (ownership_qualifier("region") || (is("region") && !is("(", 1)) ||
        (is("const") && (ownership_qualifier("region", 1) || is("region", 1)))) {
      const bool fixed_binding = take("const");
      const bool owned = take("own");
      expect("region");
      auto expr = make(Expression::Kind::region_binding, value_name());
      expr->fixed_binding = fixed_binding;
      expr->annotation = region_annotation(owned, &expr->read_only);
      expr->binding = owned ? "<-" : "=";
      expect(expr->binding);
      expr->children.push_back(expression());
      return expr;
    }
    if (exception_binding_head()) {
      expect_exception_binder();
      auto expr = make(Expression::Kind::exception_binding, value_name());
      expect(":");
      expr->read_only = take("const");
      expr->annotation = parse_type();
      expect("<-");
      expr->children.push_back(expression());
      return expr;
    }
    if (take("make")) {
      if (take(singleton_token)) {
        const auto type = name(TokenKind::identifier);
        auto expr = make(Expression::Kind::make_object, type);
        expr->singleton = true;
        expr->annotation = simple_type(type);
        expect("in");
        expr->owner_name = ordinary_name().text;
        if (is("{") || is("(") || is("by"))
          fail(peek().at, "a singleton request has no constructor arguments or initializer");
        return expr;
      }
      if (is("const") && is("region", 1)) {
        expect("const");
        expect("region");
        return region_construction(token, true);
      }
      if (is("region") && !is("in", 1)) {
        expect("region");
        return region_construction(token, false);
      }
      if (is("exception") && tokens_[cursor_ + 1].kind == TokenKind::identifier && !is("in", 1)) {
        expect("exception");
        return exception_construction(token);
      }
      const bool owns_handle = ownership_qualifier("handle");
      if (owns_handle || (is("handle") && is("(", 2))) {
        if (owns_handle) expect("own");
        expect("handle");
        auto expr = make(owns_handle ? Expression::Kind::make_owned_handle : Expression::Kind::make_borrowed_handle, token);
        expr->annotation = Type{Type::named, ordinary_name().text};
        arguments(*expr, false);
        if (!owns_handle) {
          expect("in");
          const auto owner = ordinary_name();
          if (owner.text == "handle") fail(owner.at, "a dependent handle acquisition needs its live nominal parent");
          expr->children.push_back(make(Expression::Kind::name, owner));
        }
        return expr;
      }
      const bool region_capacity_clause = is("(", 1) && is("capacity", 2) && is("=", 3);
      const auto constructed = peek();
      auto expr = make(region_capacity_clause ? Expression::Kind::make_region : Expression::Kind::make_object,
                       name(TokenKind::identifier));
      if (region_capacity_clause) {
        expect("(");
        expect("capacity");
        expect("=");
        expr->children.push_back(expression());
        expect(")");
      } else {
        if (expr->text == "typeof" && take("(")) {
          expr->construction_type_query = true;
          expr->children.push_back(expression());
          expect(")");
        } else {
          expr->annotation = simple_type(constructed);
          parse_nominal_arguments(*expr->annotation);
          type_depth(*expr->annotation, constructed.at);
        }
        if (!expr->construction_type_query && is("(")) {
          expr->constructor_arguments = true;
          arguments(*expr, false);
        }
        if (take("in")) {
          const bool adapted = take("(");
          const auto owner = ordinary_name();
          if (owner.text == "handle") fail(owner.at, "the native 'handle' owner cannot allocate");
          expr->owner_name = owner.text;
          if (adapted) {
            type_separator();
            auto &view = expr->owner_root_view.emplace(OwnerRootView{parse_type(), {}});
            expect("{");
            do {
              auto actual = ordinary_name();
              expect("as");
              view.aliases.emplace_back(std::move(actual), ordinary_name());
            } while (take(",") && !is("}"));
            expect("}");
            expect(")");
          }
        }
        if (take("by"))
          expr->construction_reuser = expression(unary_precedence, HereAttachment::initializer_operand, false);
        if (expr->constructor_arguments) return expr;
        if (!is("{")) return expr;
        expr->initializer_block = true;
        expr->children.push_back(block(true, true));
        return expr;
      }
      field_initializers(*expr);
      return expr;
    }
    if (is("try") || is("defer")) {
      const bool deferred = take("defer");
      if (!deferred) expect("try");
      auto expr = make(deferred ? Expression::Kind::deferred : Expression::Kind::try_scope, token);
      if (deferred && !is("{")) {
        if (is("catch") || is("finally")) {
          expr->binding = "fallback";
          expr->children.push_back(make(Expression::Kind::block, token));
        } else {
          auto call = expression();
          expr->grouped_deferred_call = call->kind == Expression::Kind::grouped;
          while (call->kind == Expression::Kind::grouped) {
            auto inner = std::move(call->children.front());
            call = std::move(inner);
          }
          const auto kind = call->kind;
          if (kind != Expression::Kind::call && kind != Expression::Kind::value_call &&
              kind != Expression::Kind::perform && kind != Expression::Kind::behave)
            fail(token.at, "defer requires a callable invocation or an explicit delayed block");
          expr->children.push_back(std::move(call));
          return expr;
        }
      } else expr->children.push_back(block());
      bool catch_all = false;
      while (take("catch")) {
        if (catch_all) fail(peek().at, "catch-all must be the final catch clause");
        expr->children.push_back(catch_handler(catch_all));
      }
      if (take("finally")) expr->children.push_back(block());
      if (!deferred && expr->children.size() == 1) fail(token.at, "try requires catch, finally, or both");
      return expr;
    }
    if (is("rethrow") && is("(", 2) && tokens_[cursor_ + 1].kind == TokenKind::identifier) {
      expect("rethrow");
      auto expr = make(Expression::Kind::raise, token);
      auto construction = exception_construction(token);
      if (construction->exception_placement == Expression::ExceptionPlacement::capacity)
        fail(construction->at, "constructor rethrow requires a cause in an existing region");
      if (construction->exception_placement == Expression::ExceptionPlacement::default_region)
        construction->exception_placement = Expression::ExceptionPlacement::catch_tip;
      expr->children.push_back(std::move(construction));
      return expr;
    }
    if (is("rethrow") && (is("from", 1) || is(";", 1) || is("}", 1))) {
      expect("rethrow");
      needs_source_form_check_ = true;
      auto expr = make(Expression::Kind::rethrow, token);
      if (take("from")) expr->children.push_back(expression());
      return expr;
    }
    if (take("throw")) {
      auto expr = make(Expression::Kind::raise, token);
      if (peek().kind == TokenKind::identifier && is("{", 1)) {
        expr->annotation = parse_type();
        field_initializers(*expr);
      } else if (peek().kind == TokenKind::identifier && is("in", 1)) {
        expr->children.push_back(exception_construction(token));
      } else if (!is(";") && !is("}")) {
        auto value = expression();
        if (is("from") || is("in")) {
          const bool fields = value->kind == Expression::Kind::name;
          const bool constructor = value->kind == Expression::Kind::call && !value->preceding_operator &&
                                   !value->lexical_symbol_call && !value->has_here_body();
          if (!fields && !constructor)
            fail(peek().at, "exception placement requires a named construction");
          auto constructed = make(Expression::Kind::make_exception, token);
          constructed->annotation = Type{Type::named, value->text};
          constructed->constructor_arguments = constructor;
          if (constructor) constructed->children = std::move(value->children);
          value = finish_exception_construction(std::move(constructed));
        }
        expr->children.push_back(std::move(value));
      }
      return expr;
    }
    if (take("return")) return return_expression(token);
    if (take("case")) return case_expression(token);
    if (controls_.parsing_case && is("fallthrough") && (is(";", 1) || is("}", 1)))
      return make(Expression::Kind::case_fallthrough, expect("fallthrough"));
    if ((controls_.parsing_transfer || controls_.parsing_case) && (is("break") || is("continue"))) {
      ++cursor_;
      auto expr = make(token.text == "break" ? Expression::Kind::break_value : Expression::Kind::continue_value, token);
      if (!is(";") && !is("}")) expr->children.push_back(expression());
      return expr;
    }
    if (take("while")) {
      auto expr = make(Expression::Kind::while_loop, token);
      expr->children.push_back(conditional_predicate());
      const bool previous = std::exchange(controls_.parsing_transfer, true);
      auto body = block();
      controls_.parsing_transfer = previous;
      if (body->scoped) fail(body->at, "while requires a single-brace body");
      expr->children.push_back(std::move(body));
      return expr;
    }
    if (take("for")) {
      if (!is("(")) return generator_for(token.at);
      expect("(");
      auto expr = make(Expression::Kind::range_for, value_name());
      expect("in");
      auto domain = expression();
      if (domain->kind == Expression::Kind::range_value && domain->text == "..")
        expr->children = std::move(domain->children);
      else {
        expr->range_uses_selector = true;
        expr->children.push_back(std::move(domain));
      }
      expect(")");
      const bool previous = std::exchange(controls_.parsing_transfer, expr->range_uses_selector);
      expr->children.push_back(block());
      controls_.parsing_transfer = previous;
      if (take("else")) expr->children.push_back(block());
      return expr;
    }
    const size_t qualifier = is("const") ? 1 : 0;
    if (is("var", qualifier) || ((is("val", qualifier) || is("ref", qualifier) || is("ptr", qualifier)) && is("var", qualifier + 1))) {
      const bool fixed_binding = take("const");
      std::string mode;
      if (!is("var")) mode = tokens_[cursor_++].text;
      expect("var");
      auto expr = make(Expression::Kind::alias, value_name());
      expr->declaration_kind = mode;
      expr->fixed_binding = fixed_binding;
      if (take(":")) {
        expr->read_only = take("const");
        if (!is("->") && !is("in")) expr->annotation = parse_type();
        else if (!expr->read_only) fail(peek().at, "an alias colon requires a type or const qualifier");
      }
      if (take("in")) expr->owner_name = ordinary_name().text;
      if (!take("->")) fail(peek().at, "var aliases require '-> lvalue'; use ref/ptr for reference bindings or val for independent bits storage");
      expr->children.push_back(expression());
      return expr;
    }
    const bool raw_ptr = is("raw", qualifier) && is("ptr", qualifier + 1);
    if (raw_ptr || is("ptr", qualifier) || is("ref", qualifier) || is("val", qualifier)) {
      const bool fixed = take("const");
      if (raw_ptr) expect("raw");
      const auto keyword = tokens_[cursor_++].text;
      const auto mode = raw_ptr ? "raw ptr" : keyword;
      auto group = make(Expression::Kind::pointer_group, token);
      group->fixed_binding = fixed;
      group->declaration_kind = mode;
      do {
        if (is("{")) { group->children.push_back(block()); break; }
        group->children.push_back(local_binding_item(mode));
      } while (take(","));
      return group;
    }
    if (is("init") && is("(", 2) && tokens_[cursor_ + 1].kind == TokenKind::identifier) {
      auto expr = make(Expression::Kind::init_reserved, expect("init"));
      expr->children.push_back(finish(make(Expression::Kind::name, value_name())));
      arguments(*expr);
      return expr;
    }
    if (is("var"))
      fail(token.at, "use ref/ptr for reference bindings or val for independent bits storage");

    if (take("effect")) {
      if (take("return")) {
        auto expr = make(Expression::Kind::tail_transfer, token);
        auto operand = expression();
        const Expression *call = operand.get();
        while (call->kind == Expression::Kind::grouped) call = call->children.front().get();
        using K = Expression::Kind;
        if (call->kind != K::call && call->kind != K::value_call &&
            call->kind != K::perform && call->kind != K::behave)
          fail(operand->at, "expected a call after 'effect return'");
        expr->children.push_back(std::move(operand));
        return expr;
      }
      if (is("proc") && tokens_[cursor_ + 1].kind == TokenKind::symbol && !is("(", 2)) {
        expect("proc");
        auto activation = make(Expression::Kind::procedure_effect, token);
        activation->text = name(TokenKind::symbol).text;
        if (!is(";") && !is("}") && peek().kind != TokenKind::end)
          fail(peek().at, "expected the end of the procedure activation");
        return activation;
      }
      if (is("proc") || is("procedure") || (peek().kind == TokenKind::symbol && is("(", 1))) {
        auto definition = std::make_shared<Form>();
        definition->at = peek().at;
        callable(*definition, true);
        auto expr = make(Expression::Kind::procedure_effect, token);
        expr->text = definition->name;
        expr->definition = std::move(definition);
        return expr;
      }
      auto group = make(Expression::Kind::effect_group, token);
      do {
        auto expr = make(Expression::Kind::effect, name(TokenKind::symbol));
        if (group->children.empty() && (is(";") || is("}"))) return expr;
        if (take("=")) expr->binding = "=";
        else { expect("<-"); expr->binding = "<-"; }
        if (expr->binding == "=" && here_header()) {
          const auto start = peek();
          auto header = read_here_header();
          expr->children.push_back(read_here_body(std::move(header), start));
        } else expr->children.push_back(expression());
        group->children.push_back(std::move(expr));
        if (!is(",") || tokens_[cursor_ + 1].kind != TokenKind::symbol ||
            (!is("=", 2) && !is("<-", 2))) break;
        expect(",");
      } while (true);
      if (group->children.size() == 1) return std::move(group->children.front());
      return group;
    }
    if (take("touch")) return make(Expression::Kind::touch, name(TokenKind::symbol));
    if (is("perform") || is("behave")) {
      const bool perform = take("perform");
      if (!perform) expect("behave");
      auto expr = make(perform ? Expression::Kind::perform : Expression::Kind::behave,
                       name(TokenKind::symbol));
      if (is("(") && !(pipeline_operand && here_header())) arguments(*expr, !pipeline_operand);
      return expr;
    }
    if (take("if")) {
      if (is("returning")) return return_conditional(token);
      using K = Expression::Kind;
      auto expr = make(K::conditional, token);
      expr->children.push_back(conditional_predicate());
      const bool single_return = is("return");
      expr->children.push_back(single_return ? return_expression(expect("return"), true) : block());
      if (single_return && is(";") && is("else", 1)) expect(";");
      if (take("else")) expr->children.push_back(block());
      else {
        auto empty = make(K::block, token);
        const auto end = expr->children.back()->span.past;
        empty->at.span = empty->span = {end, end};
        expr->children.push_back(std::move(empty));
      }
      return expr;
    }
    if (is("{")) return block();
    if (is("default") && is("(", 1) &&
        (is("[", 2) || (is("is", 2) && is("not", 3)) ||
         (is(")", 3) && operation_token(tokens_[cursor_ + 2])))) {
      expect("default");
      auto operation = lexical_name();
      operation.at.span.first = token.at.span.first;
      auto expr = make(Expression::Kind::call, operation);
      expr->preceding_operator = true;
      arguments(*expr, !pipeline_operand);
      return expr;
    }
    const bool indexed_operator = is("[", 1) && is("]", 2) &&
        ((is(")", 3) && is("(", 4)) || ((is("=", 3) || is("<-", 3)) && is(")", 4)));
    if (is("(") && ((is(")", 2) && operation_token(tokens_[cursor_ + 1])) ||
        (is("is", 1) && is("not", 2) && is(")", 3)) || indexed_operator)) {
      auto expr = make(Expression::Kind::call, lexical_name());
      arguments(*expr, !pipeline_operand);
      return expr;
    }
    if (take("(")) {
      auto expr = make(Expression::Kind::grouped, token);
      expr->children.push_back(expression());
      expect(")");
      return expr;
    }
    // Group before attaching a sign. With Julia precedence and e = 2,
    // -2^e negates 2^e (-4), while (-2)^e squares -2 (4).
    if (take("-") || take("+") || take("!") || take("not")) {
      auto operand = expression(unary_precedence, attachment, owner_projection);
      if (token.text == "-") {
        auto *literal = operand.get();
        while (literal->kind == Expression::Kind::typed_expression)
          literal = literal->children.front().get();
        if ((literal->kind == Expression::Kind::integer || literal->kind == Expression::Kind::real) &&
            token.at.span.past == literal->span.first) {
          literal->text.insert(literal->text.begin(), '-');
          literal->at.span.first = token.at.span.first;
          literal->span.first = token.at.span.first;
          for (auto *typed = operand.get(); typed != literal; typed = typed->children.front().get())
            typed->span.first = token.at.span.first;
          return operand;
        }
      }
      auto expr = make(Expression::Kind::unary, token);
      if (expr->text == "not") expr->text = "!";
      expr->children.push_back(std::move(operand));
      return expr;
    }
    if (token.kind == TokenKind::integer) {
      ++cursor_;
      return make(Expression::Kind::integer, token);
    }
    if (token.kind == TokenKind::real) {
      ++cursor_;
      return make(Expression::Kind::real, token);
    }
    if (token.kind == TokenKind::symbol) {
      ++cursor_;
      const bool call = is("(") && !(pipeline_operand && here_header());
      auto expr = make(call ? Expression::Kind::call : Expression::Kind::symbol, token);
      if (call) {
        expr->lexical_symbol_call = true;
        arguments(*expr, !pipeline_operand);
      }
      return expr;
    }
    if (token.kind == TokenKind::identifier) {
      ++cursor_;
      if (token.text == "null") {
        auto expr = make(Expression::Kind::null_ref, token);
        if (take("in")) expr->owner_name = ordinary_name().text;
        return expr;
      }
      if (token.text == "true" || token.text == "false") return make(Expression::Kind::boolean, token);
      if (token.text == "procedure" || token.text == "proc" || token.text == "function" || token.text == "global" ||
          (token.text == "symbol" && peek().kind == TokenKind::symbol))
        fail(token.at, "prototype declarations belong at module top level");
      if (take("::")) {
        auto expr = make(Expression::Kind::call, ordinary_name());
        expr->head_qualifier = token.text;
        arguments(*expr, !pipeline_operand);
        return expr;
      }
      const bool call = is("(") && !(pipeline_operand && here_header());
      auto expr = make(call ? Expression::Kind::call : Expression::Kind::name, token);
      if (call) arguments(*expr, !pipeline_operand);
      return expr;
    }
    fail(token.at, "expected an expression; symbolic writes require 'effect'");
  }
  Expr expression(int minimum = 0, HereAttachment attachment = HereAttachment::immediate,
                  bool owner_projection = true, Expr prefix = {}) {
    const ParseEntry entry(recursion_, peek().at, "an expression");
    return finish(expression_impl(minimum, attachment, owner_projection, std::move(prefix)));
  }
  Expr compose_processors(Expr first, bool owner_projection, bool reversed) {
    using K = Expression::Kind;
    std::vector<Expr> operands;
    std::vector<Token> operators;
    operands.push_back(std::move(first));
    while (const auto op = next_pipeline_operator()) {
      if (op->kind != PipelineOperator::Kind::composition) break;
      if (op->reversed != reversed)
        fail(peek().at, "mixed processor composition directions require parentheses");
      // A run of N binary operators needs at least N + 1 expression levels.
      check_depth(operators.size() + 2, peek().at, "an expression");
      operators.push_back(tokens_[cursor_++]);
      operands.push_back(expression(composition_precedence + 1, HereAttachment::pipeline_body, owner_projection));
    }
    auto compose = [&](size_t index, Expr left, Expr right) {
      auto node = make(K::processor_composition, operators[index]);
      node->children.push_back(std::move(left));
      node->children.push_back(std::move(right));
      return finish(std::move(node));
    };
    if (reversed) {
      auto result = std::move(operands.back());
      for (size_t i = operators.size(); i > 0; --i)
        result = compose(i - 1, std::move(operands[i - 1]), std::move(result));
      return result;
    }
    auto result = std::move(operands.front());
    for (size_t i = 0; i < operators.size(); ++i)
      result = compose(i, std::move(result), std::move(operands[i + 1]));
    return result;
  }
  Expr connect_pipeline(Expr first, bool owner_projection) {
    using K = PipelineOperator::Kind;
    auto node = make(Expression::Kind::pipeline, peek());
    node->endpoints = std::make_unique<PipelineEndpoints>();
    auto &endpoints = *node->endpoints;
    node->children.push_back(std::move(first));
    while (const auto op = next_pipeline_operator()) {
      if (op->kind == K::composition) break;
      const auto spelling = tokens_[cursor_++];
      const auto right = node->children.size();
      const bool source = op->kind == K::source;
      auto &connection = source ? endpoints.source : endpoints.consumer;
      if (connection)
        fail(spelling.at, source ? "a pipeline can have only one source" : "a pipeline can have only one consumer");
      const bool endpoint_on_right = source == op->reversed;
      const auto middle = endpoint_on_right ? right - 1 : right;
      if (right != 1 && middle != endpoints.middle)
        fail(spelling.at, "source and consumer must attach to the same pipeline middle");
      endpoints.middle = middle;
      connection = PipelineEndpoints::Connection{spelling, endpoint_on_right ? right : right - 1};
      node->children.push_back(expression(composition_precedence, HereAttachment::pipeline_body, owner_projection));
    }
    return node;
  }
  Expr selector_value(const Token &token, Expr start, HereAttachment attachment, bool owner_projection) {
    using K = Expression::Kind;
    auto selector = make(start ? K::range_value : K::slice_value, token);
    if (start) {
      selector->selector_fields |= Expression::selector_start;
      selector->children.push_back(std::move(start));
    }
    if (is("by") || is(",") || is(")") || is("]") || is("}") || is(";") || peek().kind == TokenKind::end)
      selector->kind = K::slice_value;
    else {
      selector->selector_fields |= Expression::selector_stop;
      selector->children.push_back(expression(range_precedence + 1, attachment, owner_projection));
    }
    if (take("by")) {
      selector->kind = K::slice_value;
      selector->selector_fields |= Expression::selector_step;
      selector->children.push_back(expression(range_precedence + 1, attachment, owner_projection));
    }
    return finish(std::move(selector));
  }

  Expr collection_membership(const Token &op, Expr key, Expr collection, bool negated) {
    using K = Expression::Kind;
    const auto first = key->span.first;
    auto method = op;
    method.text = "contains";
    auto call = make(K::call, method);
    call->collection_membership_syntax = true;
    // The operation's formal order is collection, key. Ordinary call preparation
    // uses the written order recorded for this syntax.
    call->children.push_back(std::move(collection));
    call->children.push_back(std::move(key));
    call->span = {first, tokens_[cursor_ - 1].at.span.past};

    const auto outcome = [&](bool value) {
      auto literal = op;
      literal.text = value ? "true" : "false";
      auto arm = make(K::block, literal);
      arm->children.push_back(make(K::boolean, literal));
      return arm;
    };
    // Use the builtin Boolean condition, including for the negative form. No
    // overloaded negation is involved and an abrupt call enters neither arm.
    auto result = make(K::conditional, op);
    result->children.push_back(std::move(call));
    result->children.push_back(outcome(!negated));
    result->children.push_back(outcome(negated));
    result->span.first = first;
    return finish(std::move(result));
  }

  Expr expression_impl(int minimum, HereAttachment attachment, bool owner_projection, Expr prefix) {
    const bool attach = attachment == HereAttachment::immediate;
    const bool pipeline_operand = attachment == HereAttachment::pipeline_body;
    const bool field_initializer = static_cast<bool>(prefix);
    auto left = std::move(prefix);
    if (!left) {
      if (minimum <= range_precedence && (is("..") || is("..=")))
        left = selector_value(tokens_[cursor_++], nullptr, attachment, owner_projection);
      else
        left = primary(attachment, owner_projection);
    }
    while (true) {
      if (attach && accepts_supplied_body(*left) && (is("{") || here_header())) {
        trailing_body(*left);
        left = finish(std::move(left));
      } else if (is("(") && !(pipeline_operand && here_header())) {
        auto call = make(Expression::Kind::value_call, peek());
        if (left->kind == Expression::Kind::field &&
            (is(")", 1) || (left->text != "spare" && left->text != "layout_nbytes"))) {
          call->named_dotted = true;
          call->text = left->text;
          possible_iter_ |= call->text == "iter" && is(")", 1);
        }
        call->children.push_back(std::move(left));
        arguments(*call, !pipeline_operand);
        left = finish(std::move(call));
      } else if (take(".")) {
        auto member = make(Expression::Kind::field, name(TokenKind::identifier));
        member->children.push_back(std::move(left));
        left = finish(std::move(member));
      } else if (owner_projection && take("->")) {
        auto owner = make(Expression::Kind::capture_owner, ordinary_name());
        owner->children.push_back(std::move(left));
        left = finish(std::move(owner));
      } else if (is(":")) {
        auto typed = make(Expression::Kind::typed_expression, expect(":"));
        typed->children.push_back(finish(std::move(left)));
        if (is("raw") && is("ptr", 1)) {
          expect("raw");
          expect("ptr");
          typed->declaration_kind = "raw ptr";
          typed->annotation = parse_type();
          expect("in");
          typed->owner_name = ordinary_name().text;
        } else {
          const bool pointer = take("ptr");
          const bool reference = pointer || take("ref");
          if (reference) {
            typed->declaration_kind = pointer ? "ptr" : "ref";
            typed->read_only = take("const");
          }
          typed->annotation = parse_type(nullptr, reference ? nullptr : typed.get());
          if (reference && take("in")) typed->owner_name = ordinary_name().text;
        }
        left = finish(std::move(typed));
      } else if (is("[")) {
        auto index = make(Expression::Kind::index, expect("["));
        index->text = "[]";
        index->children.push_back(std::move(left));
        bracket_operands(*index);
        left = finish(std::move(index));
      } else break;
    }
    while (true) {
      if (minimum <= range_precedence && (is("..") || is("..="))) {
        const auto token = tokens_[cursor_++];
        if (left->kind == Expression::Kind::range_value || left->kind == Expression::Kind::slice_value)
          fail(token.at, "range operators cannot be chained");
        left = selector_value(token, std::move(left), attachment, owner_projection);
        continue;
      }
      const bool negative_membership = is("not") && is("in", 1);
      if ((is("in") || negative_membership) && minimum <= binary_precedence("is")) {
        const auto op = tokens_[cursor_++];
        if (negative_membership) expect("in");
        auto collection = expression(binary_precedence("is") + 1, attachment, owner_projection);
        left = collection_membership(op, std::move(left), std::move(collection), negative_membership);
        continue;
      }
      const auto spelling = infix_spelling(peek());
      const auto precedence = binary_precedence(spelling);
      if (precedence < minimum) break;
      auto op = tokens_[cursor_++];
      op.text = spelling;
      if (op.text == "isa") {
        auto test = make(Expression::Kind::membership, op);
        test->children.push_back(std::move(left));
        test->annotation = parse_type();
        left = finish(std::move(test));
        continue;
      }
      if (op.text == "is" && take("not")) op.text = "is not";
      auto binary = make(Expression::Kind::binary, op);
      binary->children.push_back(std::move(left));
      binary->children.push_back(expression(precedence + 1, attachment, owner_projection));
      left = finish(std::move(binary));
    }
    if (minimum <= composition_precedence) {
      if (const auto op = next_pipeline_operator(); op && op->kind == PipelineOperator::Kind::composition)
        left = compose_processors(std::move(left), owner_projection, op->reversed);
    }
    if (minimum <= endpoint_precedence) {
      if (const auto endpoint = next_pipeline_operator(); endpoint && endpoint->kind != PipelineOperator::Kind::composition)
        left = connect_pipeline(std::move(left), owner_projection);
      using K = Expression::Kind;
      if (attach && (left->kind == K::pipeline || left->kind == K::processor_composition) && here_header())
        trailing_body(*left);
    }
    if (minimum == 0 && swap_operation(peek().text)) {
      auto swap = make(Expression::Kind::call, tokens_[cursor_++]);
      swap->children.push_back(std::move(left));
      swap->children.push_back(expression(endpoint_precedence, attachment, owner_projection));
      if (swap_operation(peek().text)) fail(peek().at, "swap operators cannot be chained");
      return swap;
    }
    if (minimum == 0 && peek().kind == TokenKind::punctuation && augmented_transfer_token(peek().text)) {
      auto transfer = make(Expression::Kind::augmented_transfer, tokens_[cursor_++]);
      transfer->children.push_back(std::move(left));
      transfer->children.push_back(expression(0, attachment, owner_projection));
      return transfer;
    }
    if (minimum == 0 && left->kind == Expression::Kind::index && (is("=") || is("<-"))) {
      auto assignment = make(Expression::Kind::call, tokens_[cursor_++]);
      assignment->text = "[]" + assignment->text;
      assignment->children = std::move(left->children);
      assignment->children.push_back(expression(0, attachment, owner_projection));
      assignment->indexed_write_syntax = true;
      // Keep formal order while preserving selector-before-source preparation.
      std::rotate(assignment->children.begin() + 1, assignment->children.end() - 1, assignment->children.end());
      return assignment;
    }
    if (minimum == 0 && is("<-")) {
      auto transfer = make(Expression::Kind::transfer, expect("<-"));
      transfer->children.push_back(std::move(left));
      transfer->children.push_back(field_initializer ? initializer_operand(attachment, owner_projection)
                                                     : expression(0, attachment, owner_projection));
      return transfer;
    }
    if (minimum == 0 && is("=")) {
      auto rebind = make(Expression::Kind::rebind, expect("="));
      rebind->children.push_back(std::move(left));
      rebind->children.push_back(field_initializer ? initializer_operand(attachment, owner_projection)
                                                   : expression(0, attachment, owner_projection));
      return rebind;
    }
    return left;
  }
  void append_quoted_statements(Expression &block) {
    expect("'");
    while (!is("{") || !is("'", 1)) {
      if (is("'") || is("}") || peek().kind == TokenKind::end)
        fail(peek().at, "expected a quoted CodeBlock");
      ++cursor_;
    }
    quoted_blocks_.push_back(this->block(false, false, true));
    while (!take("'")) {
      if (is("}") || peek().kind == TokenKind::end)
        fail(peek().at, "expected the closing quote after a CodeBlock");
      ++cursor_;
    }
    for (auto &statement : quoted_blocks_.back()->children)
      block.children.push_back(std::move(statement));
  }

  Expr compiler_option() {
    expect("(");
    auto value = expression(0, HereAttachment::immediate, false);
    expect("->");
    auto option = make(Expression::Kind::named_argument, name(TokenKind::identifier));
    option->children.push_back(std::move(value));
    expect(")");
    return option;
  }

  Expr block(bool initializer = false, bool allow_positional = false, bool quoted = false, bool callable_body = false) {
    const ParseEntry entry(recursion_, peek().at, "a block");
    return finish(block_impl(initializer, allow_positional, quoted, callable_body));
  }
  // Postfix calls and operators have already attached to the preceding
  // expression. Recognize a fresh statement without inspecting line breaks.
  bool follows_complete_statement(const Expression &before) const {
    using K = Expression::Kind;
    switch (before.kind) {
    case K::pointer_group: case K::view_binding: case K::region_binding: case K::alias:
    case K::predicate_assertion: case K::rebind: case K::transfer: case K::augmented_transfer:
    case K::call: case K::value_call: case K::behave: case K::perform:
    case K::case_expression: case K::range_for: break;
    case K::typed_expression:
      if (!before.annotation || before.annotation->kind != Type::void_type) return false;
      break;
    default: return false;
    }
    if (peek().kind != TokenKind::identifier && peek().kind != TokenKind::symbol) return false;
    if (is("return") || is("val") || is("ref") || is("var") || is("ptr") || is("const") || is("own") ||
        is("behave") || is("perform") || is("view") || is("if") || is("try") || is("throw") ||
        is("defer") || is("for") || is("case") || is("while") || is("effect") || is("assert") || callable_binding()) return true;
    size_t next = 1;
    while (is(".", next) || is("[", next)) {
      if (is(".", next)) {
        if (tokens_[cursor_ + next + 1].kind != TokenKind::identifier) return false;
        next += 2;
      } else {
        const auto closing = closing_delimiter_[cursor_ + next];
        if (closing >= tokens_.size()) return false;
        next = closing + 1 - cursor_;
      }
    }
    return is("=", next) || is("(", next) || is("<-", next) ||
        (cursor_ + next < tokens_.size() && augmented_transfer_token(tokens_[cursor_ + next].text));
  }

  bool starts_block_item() const {
    switch (peek().kind) {
    case TokenKind::identifier: case TokenKind::symbol: case TokenKind::integer: case TokenKind::real:
    case TokenKind::string:
      return true;
    case TokenKind::punctuation:
      return is("{") || is("(") || is("-") || is("!") || is("'");
    default:
      return false;
    }
  }
  bool quoted_block_close(bool quoted) const {
    return quoted && is("'") && is("}", 1);
  }

  Expr block_impl(bool initializer, bool allow_positional, bool quoted, bool callable_body) {
    auto result = make(Expression::Kind::block, expect("{"));
    result->scoped = is("{") && peek().at.span.first == result->at.span.past;
    if (initializer && result->scoped) fail(result->at, "use an ordinary initializer block after make");
    if (result->scoped) expect("{");
    if (quoted) expect("'");
    while (true) {
      if (quoted_block_close(quoted)) {
        expect("'");
        expect("}");
        break;
      }
      if (!quoted && take("}")) break;
      if (quoted && is("}")) {
        record_fault({peek().at, "expected quote before the end of the CodeBlock"});
        expect("}");
        return result;
      }
      if (peek().kind == TokenKind::end) {
        record_fault({peek().at, "unterminated scope"});
        return result;
      }
      const auto first = cursor_;
      const auto reports_before_item = reports_.size();
      const auto saved = controls_;
      try {
        if (is("owner") && is("here", 1) && is("(", 2)) {
          const auto at = expect("owner").at;
          expect("here");
          auto option = compiler_option();
          if (initializer || quoted || (!result->scoped && !callable_body) ||
              !result->children.empty() || result->lexical_ptr_bits)
            fail(at, "owner here must appear once at the start of an owning full scope");
          if (option->text != "ptr_bits") fail(option->at, "owner here accepts only ptr_bits");
          result->lexical_ptr_bits = compiler_ptr_bits(*option);
          take(";");
          continue;
        }
        if (!initializer && is("'")) {
          append_quoted_statements(*result);
          take(";");
          continue;
        }
        auto label = initializer && starts_field_initializer() ? construction_label() : Expr{};
        result->children.push_back(!initializer && is("assert") ? predicate_assertion() :
            expression(0, HereAttachment::immediate, true, std::move(label)));
      } catch (const LocatedFailure &failure) {
        controls_ = saved;
        result->children.push_back(recover_operand(first, failure.diagnostic, SyntaxRole::block_item));
      }
      if (peek().kind == TokenKind::end) {
        record_fault({peek().at, "unterminated scope"});
        return result;
      }
      if (allow_positional && result->children.size() == 1 && take(",")) {
        if (result->children.front()->initializer_field_label())
          fail(result->children.front()->at, "labeled initializer writes require a block");
        result->initializer_syntax = Expression::InitializerSyntax::comma_list;
        while (!is("}") && peek().kind != TokenKind::end) {
          if (starts_field_initializer()) fail(peek().at, "a positional initializer cannot name a field");
          result->children.push_back(initializer_operand());
          if (!take(",")) break;
        }
        expect("}");
        return result;
      }
      if (take(";")) {
        if (allow_positional) result->initializer_syntax = Expression::InitializerSyntax::statements;
        continue;
      }
      if (is("}") || quoted_block_close(quoted)) continue;
      if (initializer && starts_field_initializer()) {
        result->initializer_syntax = Expression::InitializerSyntax::statements;
        continue;
      }
      if (!initializer && follows_complete_statement(*result->children.back()))
        continue;
      if (!initializer &&
          (result->children.back()->kind == Expression::Kind::while_loop ||
           result->children.back()->kind == Expression::Kind::effect ||
           result->children.back()->kind == Expression::Kind::effect_group ||
           (result->children.back()->kind == Expression::Kind::deferred &&
            result->children.back()->children.front()->kind == Expression::Kind::block) ||
           result->children.back()->ordinary_braced_if() || result->children.back()->braced_ref_group()) &&
          starts_block_item()) continue;
      if (reports_.size() == reports_before_item || reports_.back().at.span.first != peek().at.span.first)
        record_fault({peek().at, "expected ';'"});
      if (is("return") || is("val") || is("ref") || is("ptr") || is("const") || is("assert") ||
          is("if") || is("try") || is("throw") || is("defer") || is("for") || is("while") || is("effect"))
        continue;
      synchronize_operand(cursor_, SyntaxRole::block_item);
      take(";");
    }
    if (result->scoped) expect("}");
    return result;
  }

  static void expand_augmented_transfer(Expression &expr) {
    using K = Expression::Kind;
    const auto name = "$augmented.place." + std::to_string(expr.at.span.first);
    const auto node = [&](K kind, std::string text) {
      auto result = std::make_unique<Expression>();
      result->kind = kind;
      result->text = std::move(text);
      result->at = expr.at;
      result->span = expr.span;
      return result;
    };
    auto selected = node(K::alias, name);
    selected->children.push_back(std::move(expr.children.front()));
    auto arithmetic = node(K::binary, std::string(1, expr.text.back()));
    arithmetic->children.push_back(node(K::name, name));
    arithmetic->children.push_back(std::move(expr.children.back()));
    auto transfer = node(K::transfer, "<-");
    transfer->children.push_back(node(K::name, name));
    transfer->children.push_back(std::move(arithmetic));
    expr.kind = K::block;
    expr.children.clear();
    expr.children.push_back(std::move(selected));
    expr.children.push_back(std::move(transfer));
  }

  static void normalize_assignment_calls(Expression &expr) {
    using K = Expression::Kind;
    if (expr.kind == K::call && !expr.preceding_operator && !expr.has_here_body() &&
        (expr.text == "=" || expr.text == "<-")) {
      if (expr.children.size() != 2) fail(expr.at, "assignment requires a destination and a source");
      expr.kind = expr.text == "=" ? K::rebind : K::transfer;
    }
    for (const auto &child : expr.children) normalize_assignment_calls(*child);
    if (expr.definition && expr.definition->body) normalize_assignment_calls(*expr.definition->body);
    if (expr.kind == K::augmented_transfer) expand_augmented_transfer(expr);
  }
  static void normalize_return_tail(Form &form) {
    using K = Expression::Kind;
    if (!form.returns_tail_value()) return;
    auto &body = *form.body;
    if (body.kind == K::block && body.children.empty()) return;
    auto &result = body.kind == K::block ? body.children.back() : form.body;
    if (result->kind == K::return_value || result->kind == K::case_fallthrough) return;
    auto tail = std::make_unique<Expression>();
    tail->kind = K::return_tail;
    tail->at = result->at;
    tail->span = result->span;
    tail->children.push_back(std::move(result));
    result = std::move(tail);
  }
  static Expr here_receiving_item(const std::shared_ptr<ReceivingHeader> &header, const ReceivingItem &item,
                                  const std::string &input) {
    using K = Expression::Kind;
    const auto expression = [&](K kind) {
      auto node = std::make_unique<Expression>();
      node->kind = kind;
      node->at = item.at;
      node->span = item.at.span;
      return node;
    };
    auto offered = expression(K::name);
    offered->text = input;
    if (item.declaration_kind.empty()) {
      auto destination = expression(K::name);
      destination->text = item.name;
      auto delivery = expression(item.operation == "=" ? K::rebind : K::transfer);
      delivery->children.push_back(std::move(destination));
      delivery->children.push_back(std::move(offered));
      return delivery;
    }
    auto group = expression(K::pointer_group);
    group->fixed_binding = item.fixed_binding;
    group->declaration_kind = item.declaration_kind;
    auto binding = expression(K::pointer);
    binding->text = item.name;
    binding->binding = item.operation;
    binding->annotation = item.annotation;
    binding->declaration_kind = item.declaration_kind;
    binding->owner_name = item.owner;
    binding->read_only = item.read_only;
    binding->receiving = header;
    binding->children.push_back(std::move(offered));
    group->children.push_back(std::move(binding));
    return group;
  }
  static void normalize_full_scopes(Expression &expr, Form::Kind callable_kind) {
    using K = Expression::Kind;
    const bool delayed_scope = expr.kind == K::deferred && expr.children.front()->kind == K::block &&
        expr.children.front()->scoped;
    const bool receives_explicitly = expr.kind == K::here_body &&
        expr.receiving->shape != ReceivingHeader::Shape::ordered &&
        std::ranges::none_of(expr.receiving->items, [](const auto &item) { return item.declaration_kind == "func"; });
    if (expr.kind == K::here_body && (expr.receiving->shape == ReceivingHeader::Shape::ordered || receives_explicitly)) {
      auto definition = std::make_shared<Form>();
      definition->kind = callable_kind == Form::Kind::function ? Form::Kind::function : Form::Kind::procedure;
      definition->at = expr.at;
      definition->span = expr.span;
      definition->supplied_scope = true;
      definition->supplied_group = !expr.scoped;
      definition->body = std::move(expr.children.front());
      if (receives_explicitly && !expr.receiving->items.empty()) {
        if (definition->body->scoped) {
          auto group = std::make_unique<Expression>();
          group->kind = K::block;
          group->at = definition->body->at;
          group->span = definition->body->span;
          group->children.push_back(std::move(definition->body));
          definition->body = std::move(group);
        }
        auto reception = std::make_unique<Expression>();
        reception->kind = K::block;
        reception->at = expr.at;
        reception->span = expr.span;
        reception->receiving = expr.receiving;
        for (const auto &item : expr.receiving->items) {
          auto input = "$here.received." + std::to_string(definition->parameters.size());
          reception->children.push_back(here_receiving_item(expr.receiving, item, input));
          definition->parameters.push_back({std::move(input), Type::void_type, item.at, false, {}});
        }
        auto &statements = definition->body->children;
        statements.insert(statements.begin(), std::move(reception));
      } else {
        for (const auto &item : expr.receiving->items) {
          Parameter parameter{item.name, item.annotation.value_or(Type{Type::void_type}), item.at, false, {}};
          parameter.declaration_kind = item.declaration_kind;
          parameter.owner = item.owner;
          parameter.read_only = item.read_only;
          parameter.fixed_binding = item.fixed_binding;
          definition->parameters.push_back(std::move(parameter));
        }
      }
      expr.children.clear();
      expr.definition = std::move(definition);
    }
    const auto nested_kind = expr.kind == K::block && expr.scoped && callable_kind != Form::Kind::function
        ? Form::Kind::procedure : callable_kind;
    for (const auto &child : expr.children) normalize_full_scopes(*child, nested_kind);
    if (expr.definition && expr.definition->body) {
      normalize_full_scopes(*expr.definition->body, expr.definition->kind);
      normalize_return_tail(*expr.definition);
    }
    if (delayed_scope) {
      // Keep block-defer preparation delayed after its full scope becomes a call.
      auto body = std::make_unique<Expression>();
      body->kind = K::block; body->at = expr.children.front()->at;
      body->span = expr.children.front()->span;
      body->children.push_back(std::move(expr.children.front()));
      expr.children.front() = std::move(body);
    }
    if (expr.kind != K::block || !expr.scoped) return;
    auto definition = std::make_shared<Form>();
    definition->kind = callable_kind == Form::Kind::function ? Form::Kind::function : Form::Kind::procedure;
    definition->at = expr.at;
    definition->span = expr.span;
    definition->implicit_scope = true;
    definition->case_scan_scope = expr.case_resumes;
    definition->body = std::make_unique<Expression>(std::move(expr));
    definition->body->scoped = false;
    normalize_return_tail(*definition);
    expr = Expression{};
    expr.kind = K::value_call; expr.at = definition->at;
    expr.span = definition->span;
    auto callable = std::make_unique<Expression>();
    callable->kind = K::callable; callable->at = definition->at;
    callable->span = definition->span;
    callable->definition = std::move(definition);
    expr.children.push_back(std::move(callable));
  }
  enum class ReturnContext { module, callable, deferred };
  static void validate_explicit_scopes(Expression &expr, ReturnContext returning,
                                       bool iteration = false, bool deferred = false,
                                       const Location *draining = nullptr, const ReceivingHeader *handoff = nullptr,
                                       Expression *control_body = nullptr, Expression *arm_body = nullptr, bool attached_arm = false,
                                       bool here_group = false) {
    using K = Expression::Kind;
    if ((expr.kind == K::block || expr.kind == K::here_body) && expr.scoped) {
      iteration = deferred = here_group = false;
      draining = nullptr;
      handoff = nullptr;
      control_body = nullptr;
      if (!attached_arm) arm_body = nullptr;
      returning = ReturnContext::callable;
    }
    if (expr.kind == K::return_test && returning != ReturnContext::deferred)
      fail(expr.at, "'if returning' requires deferred execution in a lexical return destination");
    if (expr.kind == K::return_test && !expr.binding.empty() && expr.declaration_kind.empty() && !expr.annotation)
      fail(expr.at, "a return pattern binding requires val, ref, ptr or a complete type annotation");
    if (expr.kind == K::here_body && !expr.scoped) {
      // A case can redirect break without changing the installation scope.
      here_group = true;
      handoff = expr.receiving.get();
      control_body = nullptr;
      arm_body = nullptr;
    }
    if (expr.kind == K::case_fallthrough) {
      if (!arm_body) fail(expr.at, "'fallthrough' requires an active case arm");
      arm_body->case_resumes = true;
      expr.direct_case_fallthrough = arm_body->kind == K::block && !arm_body->scoped &&
          !arm_body->children.empty() && arm_body->children.back().get() == &expr;
    }
    if (expr.kind == K::break_value || expr.kind == K::continue_value) {
      if (control_body && control_body->kind == K::case_expression) {
        if (expr.kind == K::continue_value) fail(expr.at, "'continue' cannot cross a case body");
        expr.kind = K::case_break;
        control_body->case_breaks = true;
      } else if (control_body) {
        if (!expr.children.empty()) fail(expr.at, "loop requires bare 'break' or 'continue'");
        expr.kind = expr.kind == K::break_value ? K::loop_break : K::loop_continue;
      } else {
        if (!handoff) fail(expr.at, expr.kind == K::break_value ? "'break' requires an active case or single-brace here body"
                                                             : "'continue' requires an active single-brace here body");
        if (handoff->from_for && expr.kind == K::break_value && !expr.children.empty())
          fail(expr.at, "a generator for loop requires bare 'break'");
      }
    }
    if (expr.kind == K::deferred) {
      if (draining)
        fail(expr.at, "defer cannot register work into its currently draining scope\n" +
            location_text(*draining) + ": note: enclosing deferred execution begins here");
    }
    const bool declaration = expr.kind == K::pointer_group || expr.kind == K::region_binding ||
        expr.kind == K::native_handle_binding || expr.kind == K::here_binding ||
        expr.kind == K::alias || (expr.kind == K::callable && !expr.definition->name.empty());
    if (deferred && declaration)
      fail(expr.at, "a deferred-block variable declaration requires a nested explicit {{ ... }} scope");
    if (expr.kind == K::effect || expr.kind == K::effect_group || expr.kind == K::procedure_effect) {
      if (deferred)
        fail(expr.at, "effect installation in a deferred block requires a nested explicit {{ ... }} scope");
      if (iteration || here_group)
        fail(expr.at, "effect installation in a loop or here body requires a nested explicit {{ ... }} scope");
    }
    if (iteration && declaration)
      fail(expr.at, "a loop-body variable declaration requires a nested per-iteration {{ ... }} scope");
    if (arm_body && !arm_body->scoped && declaration)
      fail(expr.at, "a case-arm variable declaration requires a nested explicit {{ ... }} scope");
    if (handoff && declaration)
      fail(expr.at, "a here-body variable declaration requires a nested explicit {{ ... }} scope");
    for (size_t i = 0; i < expr.children.size(); ++i) {
      const bool loop_body = expr.loop() && i >= expr.loop_body_index();
      const bool deferred_body = expr.kind == K::deferred && expr.children.front()->kind == K::block;
      const auto child_returning = deferred_body && returning != ReturnContext::module ? ReturnContext::deferred : returning;
      const bool case_item = expr.kind == K::case_expression && i != 0;
      const bool selected_arm = expr.kind == K::case_arm && i + 1 == expr.children.size();
      auto &child = *expr.children[i];
      const bool delayed_entry = expr.kind == K::deferred && (i != 0 || deferred_body);
      auto *target = control_body;
      if (delayed_entry || (loop_body && expr.kind == K::range_for &&
          (!expr.range_uses_selector || i != expr.loop_body_index()))) target = nullptr;
      else if (loop_body || case_item) target = &expr;
      validate_explicit_scopes(child, child_returning, loop_body || iteration, delayed_entry || deferred,
          deferred_body ? &expr.at : draining, delayed_entry || loop_body || case_item ? nullptr : handoff,
          target, delayed_entry || case_item ? nullptr : selected_arm ? &child : arm_body, selected_arm, here_group);
      if (selected_arm) expr.case_resumes = child.case_resumes;
      if (case_item && child.case_resumes) expr.case_resumes = true;
    }
    // A callable body executes in its own call scope, independently of where
    // its value is constructed. Loops inside it still need explicit scopes.
    if (expr.definition && expr.definition->body)
      validate_explicit_scopes(*expr.definition->body, ReturnContext::callable);
  }

public:
  explicit Parser(const std::shared_ptr<const IndexedSource> &source)
      : tokens_(tokenize(source, reports_)), closing_delimiter_(tokens_.size(), tokens_.size()) {
    std::vector<size_t> open;
    for (size_t i = 0; i < tokens_.size(); ++i) {
      const auto &token = tokens_[i];
      if (token.kind != TokenKind::punctuation) continue;
      if (token.text == "(" || token.text == "[" || token.text == "{") {
        open.push_back(i);
        continue;
      }
      const char expected = token.text == ")" ? '(' : token.text == "]" ? '[' : token.text == "}" ? '{' : '\0';
      if (!expected) continue;
      const auto previous_size = open.size();
      while (!open.empty() && tokens_[open.back()].text.front() != expected) open.pop_back();
      if (open.empty()) continue;
      if (open.size() == previous_size) closing_delimiter_[open.back()] = i;
      open.pop_back();
    }
  }

private:
  bool numeric_default_head() const {
    return is("default") && !is("export", 1) && tokens_[cursor_ + 1].kind == TokenKind::identifier;
  }

  bool default_mark_head() const {
    return numeric_default_head() || (is("default") && (is("(", 1) || is("{", 1) || is("export", 1)));
  }

  bool module_selection_boundary() const {
    if (is("proc") && tokens_[cursor_ + 1].kind == TokenKind::symbol && !is("(", 2)) return false;
    return peek().kind == TokenKind::end || is(";") || module_doclet_target(0) ||
        (is("default") && is("export", 1)) ||
        (is("symbol") && is("from", 1)) ||
        is("export") || is("using") || is("import") || is("mixin") ||
        (peek().kind == TokenKind::multiline_string && module_doclet_target(1));
  }

  void synchronize_module(size_t first) {
    cursor_ = first;
    if (is("effect") && is("proc", 1) && tokens_[first + 2].kind == TokenKind::symbol) cursor_ += 2;
    const size_t definition = is("default") && is("export", 1) ? 2 : is("export") ? 1 : 0;
    // A recognized callable keyword belongs to the current declaration,
    // even when its publication prefix spans several tokens.
    if (cap_functor_head(definition)) cursor_ += definition + 3;
    else if (functor_head(definition)) cursor_ += definition + 1;
    else if (former_owned_head(definition) || value_symbol_head(definition) || here_symbol_head(definition) ||
             readonly_member_head(definition))
      cursor_ += definition + 2;
    else if (is("func", definition) || is("function", definition) ||
             is("proc", definition) || is("procedure", definition))
      cursor_ += definition + 1;
    while (peek().kind != TokenKind::end) {
      if (cursor_ != first && (module_doclet_target(0) || default_mark_head() || is("export") || is("using") ||
          is("import") || is("mixin"))) return;
      if (take(";")) return;
      const auto close = closing_delimiter_[cursor_];
      cursor_ = close < tokens_.size() ? close + 1 : cursor_ + 1;
    }
  }

public:
  ParsedSource parse() {
    std::vector<std::unique_ptr<Form>> forms;
    const auto append = [&](std::unique_ptr<Form> form) {
      if (!form->grouped_methods.empty()) {
        for (auto &method : form->grouped_methods) forms.push_back(std::move(method));
        return;
      }
      form->span = {form->at.span.first, tokens_[cursor_ - 1].at.span.past};
      forms.push_back(std::move(form));
    };
    const auto append_error = [&](size_t first, size_t report, SyntaxRole role) {
      auto damaged = std::make_unique<Form>();
      damaged->kind = Form::Kind::syntax_error;
      damaged->at = tokens_[first].at;
      damaged->span = {damaged->at.span.first, peek().at.span.first};
      damaged->syntax_error = SyntaxErrorReference{role, report};
      forms.push_back(std::move(damaged));
    };
    const auto append_selection_group = [&](const Form &directive, bool identity) {
      if (is("}")) fail(peek().at, "expected a selection in the module group");
      const auto close = closing_delimiter_[cursor_ - 1];
      while (true) {
        const auto first = cursor_;
        try {
          auto item = std::make_unique<Form>();
          item->at = peek().at;
          item->kind = directive.kind;
          item->path = directive.path;
          item->using_symbol = directive.using_symbol;
          item->exporting = directive.exporting;
          if (identity) resource_selection(*item, true);
          else resource_item(*item);
          append(std::move(item));
        } catch (const LocatedFailure &failure) {
          if (close >= tokens_.size()) throw;
          const auto report = record_fault(failure.diagnostic);
          cursor_ = first;
          while (cursor_ < close && !is(",")) {
            const auto nested = closing_delimiter_[cursor_];
            cursor_ = nested < close ? nested + 1 : cursor_ + 1;
          }
          append_error(first, report, SyntaxRole::module_selection_item);
        }
        if (!take(",") || is("}")) break;
      }
      expect("}");
      take(";");
    };
    const auto parse_module_item = [&] {
      if (peek().kind == TokenKind::multiline_string &&
          ((cursor_ == 0 && is("default", 1) && is("{", 2)) || module_doclet_target(1))) ++cursor_;
      if (take("infix")) {
        if (!take("left") && !take("right") && !take("nonassoc"))
          fail(peek().at, "expected infix associativity");
        const auto rank = name(TokenKind::integer);
        if (!std::ranges::all_of(rank.text, [](char digit) { return digit >= '0' && digit <= '9'; }))
          fail(rank.at, "expected a nonnegative decimal infix rank");
        expect("(");
        const auto spelling = name(TokenKind::punctuation);
        if (!operator_character_width(spelling.text, 0)) fail(spelling.at, "expected a symbolic infix operator");
        expect(")");
        take(";");
        return;
      }
      auto start = peek();
      auto form = std::make_unique<Form>();
      form->at = start.at;
      const auto native_handle_head = [&] { return is("handle") && is("type", 1); };
      const auto reference_symbol_head = [&] { return (is("ref") || is("ptr")) && is("symbol", 1); };
      if (is("default") && is("{", 1)) {
        expect("default");
        expect("{");
        form->kind = Form::Kind::default_exports;
        while (!is("}")) {
          const auto nature = resource_nature();
          if (!nature && peek().kind == TokenKind::symbol)
            fail(peek().at, "symbolic default selectors require 'var' or 'proc'");
          auto selector = nature ? name(TokenKind::symbol) : lexical_name();
          Form::DefaultMark mark{std::move(selector), nature, {}};
          if (!nature && take("{")) mark.selected_members = member_selection();
          form->default_names.push_back(std::move(mark));
          if (!take(",")) break;
        }
        expect("}");
        take(";");
        append(std::move(form));
        return;
      }
      if (is("default") && is("export", 1)) {
        expect("default");
        form->default_exporting = true;
      }
      if (!form->default_exporting && is("default") && is("(", 1)) {
        expect("default");
        form->kind = Form::Kind::compiler_default;
        form->body = compiler_option();
        take(";");
        append(std::move(form));
        return;
      }
      if (!form->default_exporting && numeric_default_head()) {
        expect("default");
        form->kind = Form::Kind::numeric_defaults;
        do form->numeric_default_names.push_back(name(TokenKind::identifier)); while (take(","));
        take(";");
        append(std::move(form));
        return;
      }
      const auto prefix = is("export") ? 1u : 0u;
      if (former_owned_head(prefix))
        fail(tokens_[cursor_ + prefix].at, "replace own func or own proc with a functor declaration or an explicit receiver method");
      if (cap_functor_head(prefix))
        fail(tokens_[cursor_ + prefix].at, "a cap-qualified functor requires a checked procedure cap outside this profile");
      if (take("export")) {
        if ((is("var") || (is("proc") && !is("(", 2))) && tokens_[cursor_ + 1].kind == TokenKind::symbol) {
          if (form->default_exporting) fail(start.at, "default export requires a named definition");
          form->kind = Form::Kind::export_resource;
          form->resource_nature = resource_nature();
          form->symbolic = true;
          form->name = name(TokenKind::symbol).text;
          if (!take(";") && !default_mark_head() && !module_selection_boundary()) expect(";");
          append(std::move(form));
          return;
        }
        if (is("from") && tokens_[cursor_ + 1].kind == TokenKind::string) {
          if (form->default_exporting) fail(start.at, "default export requires a named definition");
          expect("from");
          form->kind = Form::Kind::export_from_resource;
          resource(*form, false);
          expect(";");
          append(std::move(form));
          return;
        }
        const auto next = peek().kind == TokenKind::end ? TokenKind::end : tokens_[cursor_ + 1].kind;
        const bool named_type = native_handle_head() || (is("data") && (next == TokenKind::identifier || next == TokenKind::string)) ||
            (is("view") && next == TokenKind::identifier && (is("{", 2) || is("[", 2))) ||
            ((is("type") || is("array") || is("enum")) && next == TokenKind::identifier);
        const bool named_callable = functor_head() || readonly_member_head() ||
            ((is("func") || is("function") || is("proc") || is("procedure")) && !callable_binding());
        const bool named_definition = (is("symbol") && next == TokenKind::symbol) || value_symbol_head() ||
            here_symbol_head() || reference_symbol_head() || named_type || named_callable || is("knowhow");
        if (form->default_exporting && !named_definition) fail(start.at, "default export requires a named definition");
        if (is("import") || named_definition) {
          form->exporting = true;
        } else {
          form->kind = Form::Kind::export_resource;
          if (peek().kind == TokenKind::symbol) fail(peek().at, "symbolic exports require 'var' or 'proc'");
          form->name = integer_receiver_name() ? name(TokenKind::identifier).text : lexical_name(&form->operation).text;
          if (take("{")) {
            form->selected_members = member_selection();
            take(";");
          } else expect(";");
          append(std::move(form));
          return;
        }
      }
      if (reference_symbol_head()) {
        const bool nullable = take("ptr");
        if (!nullable) expect("ref");
        expect("symbol");
        form->kind = Form::Kind::symbol;
        form->name = name(TokenKind::symbol).text;
        form->symbolic = true;
        type_separator();
        const bool read_only = take("const");
        form->result_type = parse_type();
        expect("in");
        if (peek().kind == TokenKind::symbol) {
          form->reference_region = name(TokenKind::symbol);
          form->symbol_reference = SymbolReference{nullable, read_only};
          expect(";");
          append(std::move(form));
          return;
        }
        const auto selected = ordinary_name();
        if (!take_declaration_intro()) fail(peek().at, "expected a declaration clause starting with '∀' or 'forall'");
        expect("[");
        const bool const_owner = take("const");
        expect("owner");
        const auto owner = ordinary_name();
        if (owner.text != selected.text) fail(selected.at, "reference symbol must name its declared owner parameter");
        expect("]"); expect(";");
        form->symbol_reference = SymbolReference{nullable, read_only, const_owner};
        append(std::move(form));
        return;
      }
      const bool region_symbol = is("region") && is("symbol", 1);
      const bool explicit_value_symbol = value_symbol_head();
      const bool here_head = here_symbol_head();
      const bool procedure_head = is("proc") && is("symbol", 1);
      const auto head = cursor_;
      if (here_head) expect("here");
      if (procedure_head) expect("proc");
      if (region_symbol) expect("region");
      if (explicit_value_symbol) expect("val");
      if (take("symbol")) {
        if (is("from") && tokens_[cursor_ + 1].kind == TokenKind::string) {
          if (here_head) fail(peek().at, "expected a symbol name after 'here symbol'");
          if (procedure_head) fail(peek().at, "expected a symbol name after 'proc symbol'");
          if (explicit_value_symbol) fail(peek().at, "expected a symbol name after 'val symbol'");
          expect("from");
          if (region_symbol) fail(start.at, "use 'symbol from' to select a symbol identity; 'region symbol' declares one");
          form->kind = Form::Kind::symbol_from;
          form->path = module_path();
          if (take("{")) {
            append_selection_group(*form, true);
            return;
          }
          resource_selection(*form, true);
        } else {
          std::vector<std::pair<Form *, std::string>> declarations;
          do {
            auto declaration = std::make_unique<Form>();
            declaration->kind = Form::Kind::symbol;
            const auto token = procedure_head || here_head || explicit_value_symbol || peek().kind == TokenKind::symbol
                ? name(TokenKind::symbol) : ordinary_name();
            declaration->name = token.text;
            declaration->explicit_value_symbol = explicit_value_symbol;
            declaration->at = token.at;
            declaration->symbolic = true;
            declaration->exporting = form->exporting;
            declaration->default_exporting = form->default_exporting;
            if (region_symbol) {
              declaration->result_type = region_annotation(false);
            } else {
              if (!procedure_head && !here_head) {
                if (!is("::") && !is(":")) fail(peek().at, "a symbol declaration requires an explicit type");
                type_separator();
              }
              const auto kind = procedure_head ? head : cursor_;
              const bool procedure_contract = procedure_head ||
                  (declarations.empty() && !explicit_value_symbol && (is("proc") || is("procedure")) && is("(", 1));
              if (procedure_contract && !procedure_head) ++cursor_;
              const size_t label = is("ref", 1) || is("ptr", 1) || is("val", 1) || is("const", 1) ? 2 : 1;
              const bool named = is(":", label + 1) || is("::", label + 1);
              if (here_head || (declarations.empty() && !explicit_value_symbol && !procedure_contract &&
                                is("here") && is("(", 1))) {
                if (!here_head) expect("here");
                declaration->kind = Form::Kind::here_symbol;
                here_symbol_contract(*declaration, here_head);
                expect(";");
                append(std::move(declaration));
                forms.back()->span.first = start.at.span.first;
                return;
              }
              if (procedure_contract && named) {
                // A named procedure contract has the same formals and owner
                // binders as a method declaration on the symbol.
                declaration->kind = Form::Kind::procedure;
                declaration->explicit_procedure_symbol = true;
                expect("(");
                do {
                  declaration->parameters.push_back(parameter_declaration());
                } while (take(","));
                expect(")");
                expect("->");
                declaration->result_type = result_signature_type(declaration->result_const, declaration->result_kind);
                if (take("in")) declaration->result_owner = ordinary_name().text;
                result_kind(declaration->result_kind, declaration->result_owner, declaration->at);
                if (take_declaration_intro()) generic_clause(*declaration);
                if (take("throws")) declaration->throws_types.push_back(parse_type());
                expect(";");
                append(std::move(declaration));
                forms.back()->span.first = start.at.span.first;
                return;
              }
              if (procedure_contract) {
                declaration->result_type = callable_type(tokens_[kind]);
                type_depth(*declaration->result_type, tokens_[kind].at);
              } else {
                declaration->owning_handle_symbol = ownership_qualifier("handle");
                if (declaration->owning_handle_symbol) { expect("own"); expect("handle"); }
                declaration->result_type = parse_type();
              }
            }
            const auto owner = take("in") ? ordinary_name().text : std::string{};
            const bool first = declarations.empty();
            declarations.emplace_back(declaration.get(), owner);
            append(std::move(declaration));
            if (first)
              declarations.back().first->span.first = start.at.span.first;
            if (form->exporting && is(",")) fail(peek().at, "export requires a single named symbol declaration");
          } while (take(","));
          if (take_declaration_intro()) {
            expect("["); expect("region");
            auto owner = ordinary_name();
            type_separator();
            auto constraint = std::make_shared<SymbolOwner>(SymbolOwner{owner.text, parse_type(), owner.at});
            expect("]");
            for (auto &[declaration, name] : declarations) {
              if (region_symbol || name != owner.text)
                fail(declaration->at, "each object symbol must name the declared region owner");
              declaration->symbol_owner = constraint;
            }
          } else {
            for (const auto &[declaration, owner] : declarations)
              if (!owner.empty()) fail(declaration->at, "symbol owner requires a ∀[region ...] declaration");
          }
          expect(";");
          for (const auto &[declaration, name] : declarations)
            declaration->span.past = tokens_[cursor_ - 1].at.span.past;
          return;
        }
        expect(";");
      } else if (is("unit") && tokens_[cursor_ + 1].kind == TokenKind::identifier) {
        expect("unit");
        form->kind = Form::Kind::unit;
        form->name = ordinary_name().text;
        expect(";");
      } else if (take("knowhow")) {
        form->kind = Form::Kind::knowhow;
        form->name = ordinary_name().text;
        form->knowhow = std::make_unique<Form::Knowhow>();
        expect("[");
        do form->knowhow->arguments.push_back(parse_type()); while (take(","));
        expect("]");
        auto &head = *form->knowhow;
        using Rule = Form::Knowhow::Rule;
        if (is("reduces") || is("derives")) {
          if (form->exporting || form->default_exporting) fail(form->at, "a relation belongs to its left head");
          head.rule = take("reduces") ? Rule::reduction : Rule::derivation;
          if (head.rule == Rule::derivation) expect("derives");
          expect(head.rule == Rule::reduction ? "to" : "from");
          head.prerequisite = parse_type();
          if (head.prerequisite->parameters.empty()) fail(form->at, "expected a knowhow application");
        }
        if (take_declaration_intro()) generic_clause(*form);
        expect("{");
        while (!take("}")) {
          skip_member_doclet();
          if (head.rule == Rule::reduction) {
            auto left = lexical_name();
            expect("=");
            head.mappings.emplace_back(std::move(left), lexical_name());
            if (!is("}")) expect(",");
            continue;
          }
          if (head.rule == Rule::derivation && (is("export") || is("default")))
            fail(peek().at, "a derivation cannot publish a separate operation");
          auto operation = std::make_unique<Form>();
          operation->at = peek().at;
          operation->default_exporting = take("default");
          if (operation->default_exporting) expect("export");
          operation->exporting = operation->default_exporting || take("export");
          if (take("using")) {
            if (is("proc") || is("func")) {
              callable(*operation, false, false, true);
              head.minimums.push_back(std::move(operation));
              continue;
            }
            if (operation->exporting) fail(operation->at, "inline publication of a shared operation");
            auto application = parse_type();
            expect("::");
            head.references.emplace_back(std::move(application), name(TokenKind::identifier));
            take(";");
            continue;
          }
          operation->type_parameters = form->type_parameters;
          callable(*operation, false, false, true);
          operation->span = {operation->at.span.first, tokens_[cursor_ - 1].at.span.past};
          form->knowhow->operations.push_back(std::move(operation));
        }
        take(";");
      } else if (is("enum") && tokens_[cursor_ + 1].kind == TokenKind::identifier) {
        expect("enum");
        form->kind = Form::Kind::enumeration;
        form->name = ordinary_name().text;
        type_separator();
        form->result_type = parse_type();
        expect("{");
        while (!take("}")) {
          skip_member_doclet();
          EnumMember member{ordinary_name(), {}};
          if (take("=")) {
            member.negative = take("-");
            member.initializer = peek().kind == TokenKind::identifier && !member.negative
                ? ordinary_name() : name(TokenKind::integer);
          }
          if (!is("}")) expect(",");
          form->enum_members.push_back(std::move(member));
        }
        if (form->enum_members.empty()) fail(start.at, "an enum requires at least one member");
        take(";");
      } else if (is("array") && tokens_[cursor_ + 1].kind == TokenKind::identifier) {
        expect("array");
        form->kind = Form::Kind::array;
        form->name = ordinary_name().text;
        expect("[");
        if (array_type_parameters()) {
          nominal_type_parameters(*form);
          expect("[");
        }
        form->index_type = parse_type();
        expect("]");
        type_separator();
        form->result_type = parse_type();
        if (!take(";") && !default_mark_head() && !module_selection_boundary()) expect(";");
      } else if (native_handle_head()) {
        expect("handle"); expect("type");
        form->kind = Form::Kind::native_handle_type;
        form->name = ordinary_name().text;
        if (take("in")) {
          form->native_owner_at = peek().at;
          form->native_owner_type = parse_type();
        }
        expect(";");
      } else if (is("view") && tokens_[cursor_ + 1].kind == TokenKind::identifier && (is("{", 2) || is("[", 2))) {
        expect("view");
        form->kind = Form::Kind::lexical_record;
        form->name = ordinary_name().text;
        read_view_parameters(*form);
        form->parameters = parse_data_fields(true);
        take(";");
      } else if (((is("type") || is("data")) && tokens_[cursor_ + 1].kind == TokenKind::identifier) ||
                 (is("data") && tokens_[cursor_ + 1].kind == TokenKind::string) ||
                 (is("region") && tokens_[cursor_ + 1].kind == TokenKind::identifier && is("{", 2))) {
        const bool region = take("region");
        const bool data = region || take("data");
        if (!data) expect("type");
        form->kind = region ? Form::Kind::region_definition : Form::Kind::data;
        if (!region && data && peek().kind == TokenKind::string) {
          const auto linkage = name(TokenKind::string);
          if (linkage.text != "C") fail(linkage.at, "expected \"C\" as the data linkage");
          form->c_data = true;
        }
        if (data && !region && !form->c_data &&
            ((integer_receiver_name() && is("<:", 1)) || (is("array") && is("[", 1)))) {
          if (form->exporting) fail(start.at, "export requires a locally defined identity");
          form->kind = Form::Kind::conformance;
          // A builtin name is a reference here. A closed application
          // retains its full type term instead of a declaration name.
          if (integer_receiver_name()) form->name = name(TokenKind::identifier).text;
          else form->result_type = parse_type();
          expect("<:");
          form->parent_type = parse_type();
          expect(";");
          append(std::move(form));
          return;
        }
        form->name = ordinary_name().text;
        if (!region && !form->c_data && take("=:")) {
          form->kind = data ? Form::Kind::opaque_brand : Form::Kind::numeric_brand;
          form->result_type = parse_type();
          take(";");
          append(std::move(form));
          return;
        }
        const bool generic = !region && !form->c_data && take("[");
        if (generic) nominal_type_parameters(*form, data);
        if (!data && take("=")) {
          if (generic) fail(start.at, "a type synonym does not declare its own type parameters");
          form->kind = Form::Kind::type_synonym;
          form->result_type = parse_type();
          take(";");
          append(std::move(form));
          return;
        }
        if (take("<:")) form->parent_type = parse_type();
        if (data && !region && take("=")) {
          if (form->c_data) fail(start.at, "a data \"C\" declaration requires a record");
          form->kind = Form::Kind::sum_data;
          parse_sum_alternatives(*form);
          append(std::move(form));
          return;
        }
        if (!is("{")) {
          if (data && generic) fail(peek().at, "a generic data head requires fields or sum alternatives");
          if (form->c_data) fail(peek().at, "expected fields for a data \"C\" record; declare native handles with 'handle type'");
          if (data && !form->parent_type)
            fail(start.at, "a head-only data declaration requires an abstract parent");
          if (form->exporting && data) fail(start.at, "export requires a locally defined identity");
          form->kind = data ? Form::Kind::conformance : Form::Kind::abstract_type;
          expect(";");
          append(std::move(form));
          return;
        }
        if (!data)
          fail(start.at, "abstract type declarations have no body; use data for a representation");
        form->parameters = parse_data_fields();
        if (form->c_data && form->parameters.empty())
          fail(start.at, "a data \"C\" record requires at least one field; declare native handles with 'handle type'");
        take(";");
      } else if (functor_head() || readonly_member_head() || (!callable_binding() &&
                 (is("function") || is("func") || is("procedure") || is("proc") || is("conversion")))) {
        callable(*form);
      } else if (take("global")) {
        form->kind = Form::Kind::global;
        form->name = ordinary_name().text;
        type_separator();
        form->result_type = parse_type();
        if (*form->result_type == Type::void_type) fail(start.at, "a bits global cannot be void");
        expect("=");
        form->body = expression();
        const auto *root = form->body.get();
        while (root->kind == Expression::Kind::grouped || root->kind == Expression::Kind::typed_expression)
          root = root->children.front().get();
        const auto kind = root->kind;
        const bool negative_literal = kind == Expression::Kind::unary && root->text == "-" &&
                                      (root->children.front()->kind == Expression::Kind::integer ||
                                       root->children.front()->kind == Expression::Kind::real);
        if (kind != Expression::Kind::integer && kind != Expression::Kind::real && kind != Expression::Kind::boolean &&
            kind != Expression::Kind::call && !negative_literal)
          fail(start.at, "a bits global initializer must be a bits literal or function call");
        expect(";");
      } else if (is("using") || is("import") || is("mixin")) {
        const bool using_resource = take("using");
        const bool importing = !using_resource && take("import");
        if (!using_resource && !importing) expect("mixin");
        form->kind = using_resource ? Form::Kind::using_resource :
                     importing ? Form::Kind::import_resource : Form::Kind::mixin_resource;
        if (take("units")) {
          if (!using_resource) fail(start.at, "UoMs support fresh definitions and using, not import or mixin");
          form->kind = Form::Kind::using_units;
          form->path = module_path();
          expect("{");
          do {
            auto source = ordinary_name();
            auto local = take("as") ? ordinary_name().text : source.text;
            form->units.push_back({source.text, local, source.at});
          } while (take(","));
          expect("}");
          expect(";");
          append(std::move(form));
          return;
        }
        if (take("symbol")) {
          if (!using_resource) fail(start.at, "combined symbol selection requires using; declare its destination first");
          form->using_symbol = true;
        }
        form->path = module_path();
        const bool bulk_allowed = !form->using_symbol;
        if (take("{")) {
          if (take("..")) {
            if (!bulk_allowed) fail(start.at, "complete module selection requires an unqualified receiver verb");
            expect("}");
            take(";");
            form->selection = Form::Selection::all_public;
            append(std::move(form));
            return;
          }
          append_selection_group(*form, false);
          return;
        }
        if (bulk_allowed && module_selection_boundary()) {
          take(";");
          form->selection = Form::Selection::defaults;
          append(std::move(form));
          return;
        }
        resource_item(*form);
        if (!take(";") && !default_mark_head() && !module_selection_boundary()) expect(";");
      } else {
        form->kind = Form::Kind::expression;
        form->body = is("assert") ? predicate_assertion() : expression();
        if (form->body->braced_ref_group() && (peek().kind == TokenKind::end || starts_block_item()))
          take(";");
        else
          expect(";");
      }
      append(std::move(form));
    };
    while (peek().kind != TokenKind::end) {
      const auto first = cursor_;
      const auto previous = forms.size();
      try {
        parse_module_item();
      } catch (const LocatedFailure &failure) {
        forms.resize(previous);
        controls_ = {};
        const auto report = record_fault(failure.diagnostic);
        synchronize_module(first);
        append_error(first, report, SyntaxRole::module_item);
      }
      depths_.clear();
    }
    for (const auto &form : forms) if (form->body) {
      if (std::ranges::any_of(reports_, [&](const auto &report) {
            return form->span.first <= report.at.span.first && report.at.span.first <= form->span.past;
          })) continue;
      try {
        const auto context = form->kind == Form::Kind::function || form->kind == Form::Kind::procedure
            ? ReturnContext::callable : ReturnContext::module;
        validate_explicit_scopes(*form->body, context);
        normalize_assignment_calls(*form->body);
        normalize_full_scopes(*form->body, form->kind);
        normalize_return_tail(*form);
      } catch (const LocatedFailure &failure) {
        record_fault(failure.diagnostic);
      }
    }
    return {ParsedForms{std::move(forms), needs_source_form_check_}, std::move(reports_), possible_iter_};
  }
};

} // namespace cod::language
