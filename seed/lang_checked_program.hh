//===--- lang_checked_program.hh - Checked program and evidence ------===//
#pragma once

#include "lang_syntax.hh"
#include "lang_diagnostics.hh"
#include "lang_declaration_ids.hh"
#include "lang_exceptions.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace cod::language {

inline constexpr size_t null_target = std::numeric_limits<size_t>::max();

[[noreturn]] inline void implementation_gap(const Location &at, const std::string &detail) {
  fail(at, "seed translation limit: " + detail);
}

inline bool erased_raw_extent(const Type &type) {
  return type.kind == Type::raw_extent && *type.target == Type::void_type;
}

inline bool scalar_type(const Type &type) {
  return numeric_literal_type(type) || type == Type::boolean || type == Type::rune ||
      type.kind == Type::enumeration || type.kind == Type::opaque_brand;
}
inline bool nominal_exception(const Type &type) {
  return type.kind == Type::exception && nominal_failure(type.identity);
}
inline bool materialized_exception(const Type &type) {
  return type.kind == Type::exception && materialized_failure(type.identity);
}
inline bool owning_exception(const Type &type) { return type.kind == Type::exception && owning_failure(type.identity); }
inline bool bits_type(const Type &type) { return scalar_type(type) || (type.kind == Type::exception && !owning_exception(type)); }
inline bool inline_aggregate_type(const Type &type) { return type.kind == Type::product || type.kind == Type::sum; }
enum class BuiltinOperation {
  none, unary, binary, identity, null_test, array_length, array_transfer, array_rebind, reference_swap, bits_swap, print,
  host_argument_count, host_argument_item, host_process_exit,
  builder_append, builder_append_utf8_span, decode_utf8_span, text_size, text_byte, text_slice, text_rune, text_rune_width, raw_ref_assertion,
  erase_extent, fit_extent, init_fitted_array, init_fitted_scalar, init_fitted_product, select_raw_element,
  layout_bytes, layout_alignment, layout_array_bytes,
  extent_bytes, extent_alignment, extent_prefix, extent_leftover, extent_size,
  dbmr_publish, raise_lookup_failure
};
inline std::optional<BuiltinOperation> text_access(std::optional<cod_lang_export_kind> primitive) {
  if (primitive == COD_LANG_TEXT_SIZE_EXPORT) return BuiltinOperation::text_size;
  if (primitive == COD_LANG_TEXT_BYTE_EXPORT) return BuiltinOperation::text_byte;
  if (primitive == COD_LANG_TEXT_SLICE_EXPORT) return BuiltinOperation::text_slice;
  if (primitive == COD_LANG_TEXT_RUNE_EXPORT) return BuiltinOperation::text_rune;
  if (primitive == COD_LANG_TEXT_RUNE_WIDTH_EXPORT) return BuiltinOperation::text_rune_width;
  return {};
}
inline Type text_access_result(BuiltinOperation operation, const Expression &expr) {
  const size_t arity = operation == BuiltinOperation::text_size ? 1 : operation == BuiltinOperation::text_slice ? 3 : 2;
  if (expr.children.size() != arity || expr.has_here_body())
    fail(expr.at, "text access requires a String and its byte offsets, if any");
  if (operation == BuiltinOperation::text_byte) return Type::uint8;
  if (operation == BuiltinOperation::text_slice) return Type::string;
  if (operation == BuiltinOperation::text_rune) return Type::rune;
  return Type::uint64;
}
// Nominal schema identities for a selected abstract target. An empty set carries no narrowing.
inline bool eager_operation(std::string_view name) {
  return name == "+" || name == "-" || name == "*" || name == "/" || name == "%" || name == "!" ||
      name == "==" || name == "!=" || name == "<" || name == ">" || name == "<=" || name == ">=";
}
struct CheckedArgument {
  enum class ReferencePreparation { operation_default, direct, checked, scalar_temporary };
  ArgumentMode mode;
  Type type;
  bool binding_slot = false;
  bool prepares_reference_owner = false;
  ReferencePreparation reference = ReferencePreparation::operation_default;
  std::optional<std::uint64_t> literal_bits = {};
  bool native_regional_view = false;
  bool native_lexical_view = false;
  bool erase_array_extent = false;
  // Selector values and materialized bits have no source view to query.
  std::optional<size_t> loan_owner = {};
  bool aggregate_value() const { return mode == ArgumentMode::value && inline_aggregate_type(type); }
  bool operator==(const CheckedArgument &) const = default;
};
inline ArgumentMode argument_mode(const Parameter &parameter) {
  if (parameter.declaration_kind == "view") return ArgumentMode::borrowed_ref;
  if (parameter.type.kind == Type::exception_holder) return ArgumentMode::owning_exception;
  if (parameter.type.kind == Type::region && parameter.type.owned) return ArgumentMode::owning_region;
  if (parameter.selects_caller_ref_slot()) return ArgumentMode::borrowed_ref;
  if (parameter.selects_caller_place()) return ArgumentMode::borrowed_ptr;
  if (parameter.owner.empty()) return ArgumentMode::value;
  if (parameter.declaration_kind == "handle") return ArgumentMode::borrowed_handle;
  if (parameter.declaration_kind == "ptr") return ArgumentMode::borrowed_ptr;
  if (parameter.declaration_kind == "ref") return ArgumentMode::borrowed_ref;
  return ArgumentMode::borrowed_read;
}
inline bool accepts_exception(const Type &source, const Type &target) {
  if (source.kind != Type::exception || target.kind != Type::exception) return false;
  return !target.identity || source == target ||
      (target.identity == error_root_id && source.identity && source.identity < exception_categories.size() &&
       !exception_categories[source.identity].checked);
}
inline bool transfers_bits(const Type &source, const Type &target) {
  return !owning_exception(source) && !owning_exception(target) &&
      (widens(source, target) || supplies_enum_code(source, target) || accepts_exception(source, target));
}
inline bool transfers_value(const Type &from, const Type &to) {
  return from.kind == Type::procedure || to.kind == Type::procedure ? from == to : transfers_bits(from, to);
}
inline bool accepts_argument(const Type &source, const Type &target, ArgumentMode mode) {
  return mode == ArgumentMode::value ? transfers_value(source, target) :
      source == target || (mode == ArgumentMode::borrowed_ref && widens_text(source, target));
}

enum class HereExit : std::uint8_t { break_call = 1, return_supplier, failure };

struct SumConstructor {
  size_t sum;
  size_t alternative;
  bool operator==(const SumConstructor &) const = default;
};

struct VisibleSumConstructor {
  size_t nominal;
  size_t alternative;
  bool generic = false;
  bool operator==(const VisibleSumConstructor &) const = default;
};

struct CasePattern {
  enum class Kind { any, null, code, present, slice };
  Kind kind = Kind::any;
  std::uint64_t code = 0;
  std::optional<SumConstructor> constructor = {};
  struct Slice {
    unsigned supplied;
    bool stop_inclusive;
    std::array<const Expression *, 3> bindings{};
    bool operator==(const Slice &) const = default;
  };
  std::shared_ptr<const Slice> slice_pattern = {};
};

enum class PayloadReadiness { ready, raw_elements, raw_slot };

struct CursorCalls {
  Expression acquire, test, read, advance;
};

struct CheckedOperation {
  Type type;
  Type operand_type;
  std::optional<size_t> symbol;
  std::optional<size_t> installs_handler;
  struct HandlerInvocation {
    // Without a local plan, dispatch on the pinned activation record.
    std::optional<size_t> plan;
    struct Adaptation { size_t argument; Type target; };
    struct Arm {
      size_t plan, callee;
      std::vector<Adaptation> adaptations;
    };
    std::vector<Arm> arms;
  };
  std::optional<HandlerInvocation> invokes_handler;
  bool publishes_effect = true;
  std::optional<std::pair<Type, std::uint64_t>> comparison_test;
  std::optional<size_t> callee;
  struct SelectorDispatch {
    size_t argument;
    size_t slice_callee;
  };
  std::shared_ptr<const SelectorDispatch> selector_dispatch;
  std::shared_ptr<const CursorCalls> cursor_calls;
  std::vector<size_t> mirrored_selector_entries;
  struct SelectorFieldMethod {
    Type selector;
    Type argument;
    Type parameter;
    size_t callee;
  };
  std::shared_ptr<const std::vector<SelectorFieldMethod>> selector_field_methods;
  bool explicit_fresh = false;
  std::optional<size_t> managed_claim;
  struct ManagedClaimArm {
    std::uint64_t discriminator;
    size_t callee;
  };
  std::shared_ptr<const std::vector<ManagedClaimArm>> managed_claim_dispatch;
  // A named construction selects a body. An invocation reads its entry from
  // the prepared function value, with its ordinary arguments recorded below.
  std::optional<size_t> function_value_entry;
  struct LexicalFunctionValue {
    size_t binding;
    std::optional<size_t> place;
  };
  std::optional<std::variant<const Expression *, LexicalFunctionValue>> function_value_operand;
  std::optional<size_t> place;
  std::optional<size_t> product_field;
  bool initialize_nested_product = false;
  std::optional<std::uint64_t> stored_concrete_test;
  bool initialize_nested_array = false;
  std::optional<size_t> exception_owner;
  std::optional<size_t> exception_tip_context;
  struct ExceptionRead {
    enum Part { view, is_null, is_present, category, site };
    using Origin = std::variant<size_t, const Expression *>;
    Origin origin;
    const Expression *last_link;
    Part part;
    bool tip = false;
  };
  std::optional<ExceptionRead> exception_read;
  bool owns_exception_result = false;
  std::optional<size_t> region_holder;
  std::optional<size_t> construction_binder_slot;
  struct PlacementRoot { size_t schema, field; };
  struct InstanceRoot { size_t receiver; };
  struct FreshPlacementRoot {};
  std::variant<std::monostate, PlacementRoot, InstanceRoot, FreshPlacementRoot> selected_root;
  bool lexical_noreuse = false;
  bool lexical_reuse_case = false;
  // A symbolic loan alone says nothing about backing. A projection
  // through a stored region root establishes its controller.
  struct ProjectReference { bool regional = false; };
  bool projects_region() const {
    if (!prepared_reference) return false;
    const auto *projection = std::get_if<ProjectReference>(&*prepared_reference);
    return projection && projection->regional;
  }
  // A local receipt requests the selected position only after establishing
  // the common target owner and its placement.
  bool scalar_selection_result(Expression::Kind kind) const {
    return ((kind == Expression::Kind::make_object && regional_storage) ||
            kind == Expression::Kind::conditional || kind == Expression::Kind::rebind ||
            kind == Expression::Kind::case_expression || kind == Expression::Kind::try_scope) &&
        scalar_type(type) && view && !mixed_view && !nullable_view && owners.size() == 1;
  }
  // Retain this prepared operand's actual owner when the call returns normally.
  struct BorrowedCallOwner { size_t operand; };
  std::optional<std::variant<ProjectReference, BorrowedCallOwner>> prepared_reference;
  // Interpret the selected owner's word as a region controller for this operation.
  bool regional_storage = false;
  bool stable_workspace = false;
  bool allocates_scalar_field = false;
  struct NativeAcquisition {
    size_t constructor;
    const Expression *initializer;
    auto operator<=>(const NativeAcquisition &) const = default;
  };
  std::optional<NativeAcquisition> native_acquisition;
  std::optional<size_t> native_call;
  bool rebind_native_handle = false;
  bool repeated_defer = false;
  struct ReturnTest {
    bool possible = true;
    bool needs_prepared_value = false;
    std::optional<std::pair<size_t, size_t>> compared_owners = {};
  };
  std::optional<ReturnTest> return_test = {};
  bool reborrows_native_owner = false;
  std::optional<size_t> binding;
  std::set<size_t> targets, owners;
  // Record owners belong to the components, independently of the lexical slot's owner.
  std::vector<size_t> view_owners;
  std::optional<size_t> view_component;
  std::vector<size_t> view_initializers;
  bool fresh_view = false;
  bool read_only = false;
  bool fixed_binding = false;
  bool view = false;
  std::optional<bool> selector_inclusive = {};
  bool selector_field = false;
  bool discarded_view = false;
  PayloadReadiness readiness = PayloadReadiness::ready;
  bool initializes_raw_element = false;
  // A checked element address or one of its inline fields. No fixed storage ID proves its identity.
  bool indexed_target = false;
  // A regional inline element or a field within it supplies a byte offset.
  bool regional_inline_element = false;
  // The result may retain a ptr carrier even if the current target is present.
  bool nullable_view = false;
  std::uint64_t integer = 0;
  bool scalar_literal = false;
  bool static_array_literal = false;
  // A present empty expansion still constructs an array with static ownership.
  std::shared_ptr<const std::vector<std::uint32_t>> rune_elements;
  bool numeric_conversion = false;
  bool enum_literal = false;
  bool enum_assertion = false;
  bool enum_decode = false;
  bool check_c_string = false;
  bool check_predicate_assertion = false;
  enum class BoundsFailure { none, compact, range, slice };
  BoundsFailure bounds_failure = BoundsFailure::none;
  struct TextAllocation {
    enum Kind { text, builder_snapshot, builder, text_slice } kind;
    unsigned builder_inputs = 0;
    auto operator<=>(const TextAllocation &) const = default;
  };
  std::optional<TextAllocation> text_allocation;
  struct OwnerAllocator {
    enum Kind { lexical, region, input, exception_construction } kind;
    size_t place = 0;
    auto operator<=>(const OwnerAllocator &) const = default;
  };
  std::optional<OwnerAllocator> extent_allocator;
  std::optional<OwnerAllocator> lexical_row_allocator;
  std::optional<size_t> here_materialization_owner;
  std::shared_ptr<const std::map<size_t, OwnerAllocator>> allocator_arguments;
  std::optional<SumConstructor> sum_constructor;
  bool invokes_exception_initializer = false;
  std::vector<size_t> sum_initializers;
  CasePattern case_pattern;
  std::vector<size_t> case_payload_fields;
  bool case_subject_may_be_null = false;
  bool case_reaches_end = false;
  bool case_place_requires_read = false;
  // Binding ordinals in this activation only. A retained join needs
  // every continuing supplier. The last ordinal bounds lifetime alone.
  std::set<size_t> selection_sources;
  bool case_scope_resumes = false;
  bool case_arm_completes = false;
  bool mixed_view = false;
  bool scalar_value_join = false;
  bool borrowed_result = false;
  // A regional return word carries the selection's owner-base locator.
  bool regional_borrowed_result = false;
  // An ordinary lexical array uses a direct address or a span locator.
  bool lexical_array_result = false;
  // The selected result contract supplies this layout even if preparation exits.
  bool independent_bits_result = false;
  bool aggregate_value() const { return independent_bits_result && inline_aggregate_type(operand_type); }
  BuiltinOperation builtin = BuiltinOperation::none;
  std::string builtin_name; // Selected eager operation, independent of source spelling.
  std::vector<CheckedArgument> arguments;
  struct ValuePackCall {
    enum class TailOperand { value, array, forwarded, empty, abrupt };
    size_t fixed_count;
    Type element;
    std::vector<TailOperand> tail;
  };
  std::shared_ptr<const ValuePackCall> value_pack_call;
  // Checked operand sources can differ from the children of the source call.
  std::optional<std::vector<const Expression *>> argument_sources;
  // When labels reorder the formals, evaluate these ordinals in written order.
  std::vector<size_t> argument_order;
  // Actual owner keys indexed by the selected call's private owner roles.
  std::vector<size_t> owner_arguments;
  size_t argument_count(const Expression &expr) const {
    return argument_sources ? argument_sources->size() : expr.children.size();
  }
  const Expression &argument(const Expression &expr, size_t i) const {
    return argument_sources ? *argument_sources->at(i) : *expr.children.at(i);
  }
  struct SuppliedHere {
    size_t instance;
    std::vector<const Expression *> places;
    std::vector<size_t> owners;
    std::vector<size_t> lexical_here;
    size_t native_operands_before = 0;
    std::vector<OwnerAllocator> allocators = {};
    auto operator<=>(const SuppliedHere &) const = default;
  };
  struct ForwardedHere { size_t input; };
  using HereArgument = std::variant<SuppliedHere, ForwardedHere>;
  std::vector<HereArgument> here_arguments;
  std::optional<size_t> invokes_here;
  // Prepare these existing destinations before applying any reception.
  std::vector<size_t> here_receiving_destinations;
  std::vector<size_t> scope_here;
  struct SupplierDefer {
    size_t instance;
    std::vector<const Expression *> places;
    std::vector<size_t> owners;
    std::vector<OwnerAllocator> allocators = {};
    std::vector<size_t> lexical_here = {};
  };
  std::optional<SupplierDefer> delayed_supplier_defer;
  std::optional<HereExit> here_exit;
};

struct CheckedStorage {
  std::string name;
  Type type;
  size_t scope;
  bool read_only;
  bool borrowed = false;
  size_t binding = 0;
};

enum class PlaceKind { value, reference, pointer };
inline PlaceKind place_kind(bool value, bool exact_reference) {
  return value ? PlaceKind::value : exact_reference ? PlaceKind::reference : PlaceKind::pointer;
}

struct CheckedSchema {
  struct Field {
    const Parameter *source;
    Type type;
    PlaceKind storage;
    bool direct_text_place() const { return storage == PlaceKind::value && type == Type::string; }
    bool stores_target() const { return storage != PlaceKind::value || direct_text_place(); }
    bool readonly_target() const { return source->read_only || direct_text_place(); }
  };
  const Form *source;
  std::vector<Field> fields;
  bool bits;
  std::optional<size_t> native_owner = {};
  bool has_enum_storage = false;
  std::vector<size_t> abstract_parents = {};
  std::uint64_t concrete_discriminator = 0;
  bool lexical_builder = false;
  bool has_sum_storage = false;
  const Form *word_constructor = nullptr;
  DeclarationUuid constructor_family, constructor_method;
  // For realized generic products this records the defining template and canonical arguments.
  std::optional<Type> application = {};
  std::optional<size_t> owner_root_schema = {};
  std::optional<size_t> placement_root_field = {};
};

// A bound recipe names parameter ordinals and templates. It has no storage layout.
struct ProductTemplate {
  const Form *source;
  size_t module;
  std::vector<CheckedSchema::Field> fields;
  std::optional<size_t> initializer = {};
  std::optional<size_t> owner_root_schema = {};
  std::optional<Type> abstract_parent = {};
};

struct CheckedView {
  struct Component {
    const Parameter *source;
    Type type;
    std::optional<size_t> owner;
  };
  const Form *source;
  size_t module;
  std::vector<Component> components;
};

struct CheckedSum {
  struct Alternative {
    const SumAlternative *source;
    std::vector<CheckedSchema::Field> fields;
  };
  const Form *source;
  std::vector<Alternative> alternatives;
  bool has_reference_fields = false;
  size_t module = 0;
  bool has_text_fields = false;
  std::optional<Type> application = {};
  bool placement_sensitive() const { return has_reference_fields || has_text_fields; }
};

struct SumTemplate {
  const Form *source;
  size_t module;
  std::vector<CheckedSum::Alternative> alternatives;
};

struct CheckedAbstractType {
  const Form *source;
  std::optional<size_t> parent = {};
  std::optional<Type> application = {};
  bool accepts_rune_array = false;
};

struct AbstractTemplate {
  const Form *source;
  std::optional<Type> parent = {};
};

struct SelectorAbstractions {
  size_t axis;
  size_t range;
  size_t slice;
};

inline const std::array<Form, 3> &intrinsic_selector_abstractions() {
  static const auto definitions = [] {
    std::array<Form, 3> forms;
    constexpr std::array names{"AxisSelector", "Range", "Slice"};
    for (size_t i = 0; i < forms.size(); ++i) {
      forms[i].kind = Form::Kind::abstract_type;
      forms[i].at = {"<intrinsic>"};
      forms[i].name = names[i];
    }
    return forms;
  }();
  return definitions;
}

// A coordinate is checked against CheckedArray::index. The selected
// storage and its representation depend only on this projection.
struct ArrayElement {
  const Type &type;
  PlaceKind storage;
  bool retains_inline(bool regional, bool bits_product) const {
    return regional && storage == PlaceKind::value && (scalar_type(type) || bits_product);
  }
};

struct CheckedArray {
  const Form *source;
  Type index;
  Type element;
  std::optional<Type> application = {};
  PlaceKind storage = PlaceKind::value;
  std::optional<size_t> applied_parent = {};
  ArrayElement slot() const { return {element, storage}; }
};

struct ArrayTemplate {
  const Form *source;
  Type index;
  Type element;
};

inline const Form &intrinsic_array_family() {
  static const Form definition = [] {
    Form form{};
    form.kind = Form::Kind::array;
    form.at = {"<intrinsic>"};
    form.name = "array";
    form.type_parameters = {{"E", {}, form.at}, {"I", {}, form.at, Type::uint32}};
    return form;
  }();
  return definition;
}

inline const Form &intrinsic_range_family() {
  static const Form definition = [] {
    Form form{};
    form.kind = Form::Kind::data;
    form.at = {"<intrinsic>"};
    form.name = "RangeValue";
    for (const auto *name : {"start", "stop", "stop_inclusive"}) {
      auto &field = form.parameters.emplace_back(Parameter{name, Type::void_type, form.at, false, {}});
      field.read_only = true;
    }
    return form;
  }();
  return definition;
}

inline const Form &intrinsic_slice_family() {
  static const Form definition = [] {
    Form form{};
    form.kind = Form::Kind::data;
    form.at = {"<intrinsic>"};
    form.name = "SliceValue";
    for (const auto *name : {"start", "stop", "step", "stop_inclusive"}) {
      auto &field = form.parameters.emplace_back(Parameter{name, Type::void_type, form.at, false, {}});
      field.read_only = true;
    }
    return form;
  }();
  return definition;
}

using NominalDefaults = std::map<const Form *, std::vector<Type>>;

inline Type substitute_nominal_default(Type type, std::span<const Type> arguments) {
  if (type.kind == Type::parameter) return apply_element_mode(arguments[type.identity], type.element_mode);
  for (auto &argument : type.parameters)
    argument = substitute_nominal_default(std::move(argument), arguments);
  return type;
}

inline void supply_nominal_defaults(Type &type, const Form &family, const NominalDefaults &defaults) {
  const auto found = defaults.find(&family);
  if (found == defaults.end()) return;
  const auto first = family.type_parameters.size() - found->second.size();
  if (type.parameters.size() < first) return;
  for (size_t i = type.parameters.size(); i < family.type_parameters.size(); ++i)
    type.parameters.push_back(substitute_nominal_default(found->second[i - first], type.parameters));
}

struct CheckedNativeInput {
  Type type;
  std::optional<size_t> owner;
  bool intrinsic_handle_owner = false;
  bool read_only = true;
  bool graph_record = false;
  bool borrows() const { return owner.has_value() || intrinsic_handle_owner; }
};

struct CheckedNativeConstructor {
  const Form *source;
  Type handle;
  std::vector<CheckedNativeInput> inputs;
  std::optional<Type> failure;
  std::optional<Type> parent = {};
  std::optional<size_t> retained_parent = {};
};

struct CheckedNativeEntry {
  size_t method;
  std::vector<CheckedNativeInput> inputs;
  Type result;
};

struct CheckedBinding {
  Type type;
  bool read_only;
  bool value_binding;
  bool fixed;
  bool requires_initialized = false;
  bool nullable = false;
  bool direct_text_place = false;
  PayloadReadiness readiness = PayloadReadiness::ready;
  // A fixed binding retains the inline backing of a checked regional array allocation.
  bool regional_inline_array = false;
  // A retained selection can use the enclosing activation's owner
  // binding. Its locator slot still belongs to this local declaration.
  std::optional<size_t> target_owner = {};
  bool retained_regional_target = false;
  bool retained_abstract_target = false;
  bool adaptive_array_target = false;
  bool regional_case_target = false;
  // Rebinding or an exposed binding slot can still require the native slot.
  bool native_reference_slot = false;
  bool array_selection_slot = false;
  // A lexical slot holds the selected offset under a proved regional owner.
  std::optional<bool> selector_inclusive = {};
  bool regional_reference_slot = false;
  std::vector<size_t> view_owners;
};

enum class ResultMode { value, borrowed_ref, borrowed_ptr, borrowed_handle, owned_region, owned_exception };
struct ResultContract {
  std::optional<Type> type;
  ResultMode mode = ResultMode::value;
  std::string owner = {};
  bool read_only = false;
  bool aggregate_value() const { return mode == ResultMode::value && type && inline_aggregate_type(*type); }
  bool lexical_record() const { return mode == ResultMode::value && type && type->kind == Type::lexical_record; }
  bool borrowed() const { return mode == ResultMode::borrowed_ref || mode == ResultMode::borrowed_ptr || native_borrow(); }
  bool nullable() const { return mode == ResultMode::borrowed_ptr; }
  bool fitted_extent() const { return nullable() && type && type->kind == Type::raw_extent; }
  bool native_borrow() const { return mode == ResultMode::borrowed_handle; }
  bool owns_region() const { return mode == ResultMode::owned_region; }
  bool owns_exception() const { return mode == ResultMode::owned_exception; }
  bool operator==(const ResultContract &) const = default;
};
// Incoming values name storage roles; lexical bindings also include owner names.
struct CheckedInput {
  size_t place;
  ArgumentMode mode;
  bool binding_slot = false;
  // An ordinary regional loan carries an offset paired with this owner input.
  std::optional<size_t> regional_loan_owner = {};
  // This view may be direct or may carry a locator for its owner role.
  std::optional<size_t> adaptive_address_owner = {};
  // An array loan can carry a direct address or a locator in its actual backing.
  std::optional<size_t> adaptive_array_owner = {};
  // The selected lexical record loan needs a locator in the caller's span.
  std::optional<size_t> lexical_record_owner = {};
  bool lexical_array_view = false;
  // A live lexical offset slot uses this separately supplied owner.
  std::optional<size_t> regional_slot_owner = {};
  bool operator==(const CheckedInput &) const = default;
};
struct CheckedFrame {
  std::vector<CheckedInput> inputs;
  std::map<size_t, CasePattern::Slice> slice_inputs;
  // Ordinary methods name a representative operand. Outlined scopes can
  // instead supply the identity from their prepared owner mapping.
  std::map<size_t, std::optional<size_t>> owners;
  // Owning region bindings keep the selected controller in this place.
  std::map<size_t, size_t> region_controllers;
  // A local reference can retain the actual owner selected with its target.
  std::set<size_t> saved_reference_owners;
  // A named exception owner selects the backing produced at this originating place.
  std::map<size_t, size_t> exception_backings;
  bool operator==(const CheckedFrame &) const = default;
};
struct CheckedInstance {
  size_t method;
  ResultContract result;
  std::map<const Expression *, CheckedOperation> operations;
  std::set<size_t> exception_comparison_contexts;
  bool complete = false;
  bool bounds_checks = true;
  uint8_t lexical_ptr_bits = 32;
  bool has_deferred_actions = false;
  bool registers_supplier_defer = false;
  bool receives_group_defers = false;
  bool receives_delayed_group_defers = false;
  bool receives_group_defer_handlers = false;
  std::vector<const Expression *> delayed_group_sites = {};
  bool inspects_return = false;
  bool inspects_supplier_return = false;
  bool exposes_return_to_here = false;
  std::vector<CheckedStorage> storage;
  std::vector<CheckedBinding> bindings;
  CheckedFrame frame;
  // Completed capability arguments for this executable frame. An empty
  // layout is valid. A missing layout cannot supply the LLVM call ABI.
  std::optional<std::set<size_t>> allocator_roles = {};
};
struct CheckedHereContract {
  struct Component {
    std::string label;
    Type type;
    ArgumentMode mode = ArgumentMode::value;
    // Zero denotes the component's invocation owner. Other roles index the receiver's owners from one.
    std::optional<size_t> owner;
    bool read_only = false;
    bool operator==(const Component &) const = default;
  };
  std::vector<CheckedHereContract> here;
  std::vector<Component> inputs;
  bool labelled = false;
  Component result;
  std::optional<std::vector<Component>> feedback;
  // Concrete categories only. A root contract covers the final program catalog.
  std::set<size_t> throws_categories;
  bool throws_root = false;
  bool operator==(const CheckedHereContract &) const = default;
};
inline bool adaptive_here_loan(const Type &type, ArgumentMode mode) {
  return mode == ArgumentMode::borrowed_ref && (scalar_type(type) || text_type(type));
}
struct CheckedHereTarget {
  std::optional<size_t> body, source;
  std::optional<size_t> pipeline = {};
  auto operator<=>(const CheckedHereTarget &) const = default;
};
struct CheckedLexicalHere {
  std::string name;
  Type invocation;
  CheckedHereContract signature;
  CheckedHereTarget target;
  bool operator==(const CheckedLexicalHere &) const = default;
};
struct MirroredSliceConstraint {
  unsigned supplied;
  bool stop_inclusive;
  std::array<std::optional<Type>, 3> fields{};
  bool operator==(const MirroredSliceConstraint &) const = default;

  bool refines(const MirroredSliceConstraint &other) const {
    if (supplied != other.supplied || stop_inclusive != other.stop_inclusive) return false;
    for (size_t i = 0; i < fields.size(); ++i)
      if (other.fields[i] && fields[i] != other.fields[i]) return false;
    return true;
  }

  bool overlaps(const MirroredSliceConstraint &other) const {
    if (supplied != other.supplied || stop_inclusive != other.stop_inclusive) return false;
    for (size_t i = 0; i < fields.size(); ++i)
      if (fields[i] && other.fields[i] && fields[i] != other.fields[i]) return false;
    return true;
  }
};

struct CheckedMethod {
  DeclarationUuid uuid;
  const Form *source = nullptr;
  std::string operation; // Semantic operation identity, independent of the local alias.
  size_t module = 0, interpretation = 0, definition = null_target;
  std::optional<SumConstructor> sum_initializer;
  std::optional<size_t> exception_initializer;
  bool product_initializer = false;
  std::optional<size_t> family;
  std::optional<size_t> preceding_operator_family;
  std::optional<size_t> instance;
  std::vector<Type> parameters;
  std::map<size_t, MirroredSliceConstraint> slice_parameters;
  ResultContract result;
  std::optional<size_t> caller_result_owner;
  std::set<size_t> throws_categories;
  std::vector<Type> throws_types;
  std::vector<std::string> type_parameters;
  std::vector<std::pair<size_t, Type>> type_bounds;
  // Each unary constraint fixes the defining operation before specialization.
  std::vector<std::pair<DeclarationUuid, size_t>> required_operations;
  std::vector<CheckedHereContract> here;
  struct StructuralOwner {
    size_t role, schema;
    std::optional<size_t> receiver;
  };
  std::optional<StructuralOwner> structural_owner;
  bool here_group = false;
  const Expression *delayed_defer = nullptr;
  struct ScopeInputs {
    struct NamedEntry {
      size_t explicit_parameters;
      bool operator==(const NamedEntry &) const = default;
    };
    std::optional<NamedEntry> named;
    std::vector<Parameter> parameters;
    std::vector<OwnerParameter> owners;
    std::vector<CheckedLexicalHere> lexical_here;
    struct HereReception {
      size_t offered;
      std::vector<size_t> selected;
      size_t offered_owners;
      // Maps the leading frame owners to incoming owner words. Two offer
      // roles with the same actual owner can share one frame owner.
      std::vector<size_t> owner_sources;
      auto operator<=>(const HereReception &) const = default;
    };
    std::optional<HereReception> here_reception;
    // A reference input carries the supplier's binding slot.
    std::set<size_t> live_bindings;

  };
  std::optional<ScopeInputs> scope_inputs;
  bool refines_slice_constraints(const CheckedMethod &other) const {
    for (const auto &[slot, constraint] : other.slice_parameters) {
      const auto source = slice_parameters.find(slot);
      if (source == slice_parameters.end() || !source->second.refines(constraint)) return false;
    }
    return true;
  }
  size_t here_inputs() const {
    return here.size() + (scope_inputs ? scope_inputs->lexical_here.size() : 0);
  }
  // A here parameter is prepared separately. A scalar loan to the
  // procedure still has to survive growth before the supplier runs.
  bool here_word_loan() const {
    return !here.empty() && source->ordinary_procedure() && !source->c_linkage &&
        !source->symbolic && !scope_inputs && operation.empty() &&
        result.mode == ResultMode::value && result.type == Type::void_type;
  }

  bool has_higher_order_here() const {
    return std::ranges::any_of(here, [](const auto &formal) { return !formal.here.empty(); });
  }
  std::span<const Parameter> input_parameters() const {
    if (scope_inputs) return scope_inputs->parameters;
    return std::span<const Parameter>(source->parameters).subspan(here.size());
  }
  bool fixed_generator() const {
    // Declaration preparation already excludes parameter defaults.
    return here.size() == 1 && here.front().labelled &&
        (input_parameters().empty() || !input_parameters().back().variadic);
  }
  bool string_place_transfer() const {
    return operation == "<-" && parameters.size() == 2 && parameters.front() == Type::string &&
        input_parameters().front().selects_caller_place();
  }
  const std::vector<OwnerParameter> &input_owners() const {
    return scope_inputs ? scope_inputs->owners : source->owner_parameters;
  }
};
struct ScopedHandlerTarget {
  enum Kind { frame, family } kind;
  size_t id;
};

struct ReplaySelector {
  size_t symbol, plan;
  auto operator<=>(const ReplaySelector &) const = default;
};
using ReplayCondition = std::vector<ReplaySelector>;
using ConditionalReplay = std::map<size_t, std::set<ReplayCondition>>;

struct ScopedHandlerPlan {
  ScopedHandlerTarget target;
  std::set<size_t> replay;
  ConditionalReplay conditional_replay;
};

struct CheckedSymbol {
  std::optional<Type> type;
  bool intrinsic_print = false;
  std::string name;
  std::optional<SymbolReference> reference = {};
  std::optional<Location> declaration = {};
  std::optional<size_t> reference_region = {};
  DeclarationUuid uuid;
  bool region_resource() const { return type && type->kind == Type::region; }
  bool word_reference() const {
    return reference && !reference->nullable && !reference_region && type && *type == Type::uint64;
  }
  bool scoped_procedure() const { return type && type->kind == Type::procedure && !type->pure_callable && !reference; }
};
// Borrowed symbol inputs occupy a separate range from scope and formal owner roles.
inline constexpr size_t first_symbol_owner = null_target / 2;
inline constexpr size_t static_literal_owner = first_symbol_owner - 1;
inline constexpr size_t exception_construction_owner = static_literal_owner - 1;
inline constexpr size_t host_arguments_owner = exception_construction_owner - 1;
inline size_t symbol_owner_key(size_t symbol) { return first_symbol_owner + symbol; }
inline bool is_symbol_owner(size_t owner, size_t symbols) {
  return owner >= first_symbol_owner && owner - first_symbol_owner < symbols;
}
struct CheckedFamily {
  std::optional<size_t> symbol;
  size_t module, origin;
  Location at;
  std::optional<size_t> imported_from;
  std::vector<size_t> methods;
  std::vector<CheckedMethod> declarations;
  std::string operation;
  std::vector<size_t> union_members = {};
  const Form *requirement = nullptr;
  DeclarationUuid uuid;
  // An explicit reference publishes the original operation under this
  // head. The compact family index retains its declaring interpretation.
  struct SharedOperation { size_t family; bool visible = false; };
  std::vector<SharedOperation> shared;
  struct FreeRequirement { size_t family; const Form *signature; };
  std::vector<FreeRequirement> minimums;
  // The head's first family carries its other declared operations.
  // Prerequisites contribute evidence only, never a lookup spelling.
  std::vector<size_t> additional_operations;
  std::optional<size_t> prerequisite_head;

  std::optional<size_t> declared_operation(const std::deque<CheckedFamily> &families, size_t view,
                                           std::string_view spelling) const {
    if (requirement && requirement->name == spelling) return view;
    for (const auto member : additional_operations)
      if (families.at(member).requirement->name == spelling) return member;
    return {};
  }

  std::optional<size_t> operation_view(const std::deque<CheckedFamily> &families, size_t view,
                                       std::string_view spelling, size_t caller) const {
    if (const auto member = declared_operation(families, view, spelling)) {
      const auto &operation = families.at(families.at(*member).origin);
      if (module == caller || operation.requirement->publishes_definition()) return member;
    }
    for (const auto &entry : minimums)
      if (entry.signature->name == spelling && (module == caller || entry.signature->publishes_definition()))
        return entry.family;
    for (const auto &edge : shared) {
      const auto &original = families.at(families.at(edge.family).origin);
      if ((module == caller || edge.visible) && original.requirement->name == spelling)
        return edge.family;
    }
    return {};
  }
};

struct CheckedNativeOperation {
  CheckedMethod contract;
  std::vector<CheckedNativeInput> inputs;
  bool returns_managed_array = false;
  bool has_here() const { return !contract.here.empty(); }
  const Type &here_handle() const { return inputs.front().type; }
  const auto &arrays() const { return contract.here.front().inputs; }
};

struct EnumValue {
  Type type;
  size_t member;
  bool operator==(const EnumValue &) const = default;
};

struct CheckedEnum {
  struct Member {
    std::uint64_t code;
    size_t canonical;
  };
  const Form *source;
  Type backing;
  std::vector<Member> members;
  std::map<std::string, size_t> spellings;
};

struct CheckedProgram {
  // Aliases reuse the compact type reference of the original declaration.
  // These maps recover identity only. A UUID hit cannot import a name or
  // make another module world's private methods available to this caller.
  using NominalRef = std::pair<Type::Kind, size_t>;
  std::map<NominalRef, DeclarationUuid> nominal_ids;
  std::map<DeclarationUuid, NominalRef> member_ids;

  DeclarationUuid nominal_id(Type::Kind kind, size_t id) const {
    const auto found = nominal_ids.find({kind, id});
    if (found != nominal_ids.end()) return found->second;
    switch (kind) {
    case Type::uint64: case Type::uint32: case Type::uint8: case Type::integer:
    case Type::int32: case Type::boolean: case Type::float32: case Type::float64:
      return builtin_uuid("cod/lang", "type", type_name(Type{kind}));
    default: break;
    }
    // The remaining built-in exception categories, the intrinsic
    // array and selector heads have fixed slots below all source entries.
    return local_declaration(0, (id << 8) + kind, DeclarationRole::nominal);
  }
  struct ComparisonPredicate {
    size_t prerequisite;
    Type domain;
    std::uint64_t code;
  };
  std::map<size_t, ComparisonPredicate> comparison_predicates;
  std::set<size_t> diagonal_reductions;
  NominalDefaults nominal_defaults;
  std::vector<CheckedExceptionCategory> exception_types = intrinsic_exception_types();
  std::map<size_t, std::vector<size_t>> exception_initializers;
  bool covers_exception_type(const Type &source, const Type &destination) const {
    return source.kind == Type::exception && destination.kind == Type::exception &&
        (source == destination || !destination.identity ||
         matches_failure(exception_types, source.identity, destination.identity));
  }
  Type exception_type(size_t category) const {
    return {Type::exception, std::string(exception_types.at(category).name), category};
  }
  std::string exception_display_name(size_t category, std::string_view spelling = {}) const {
    const auto &type = exception_types.at(category);
    if (!type.schema) {
      if (spelling.empty() || spelling == type.name) return std::string(type.name);
      return std::string(spelling) + " (canonical " COD_LANG_EXCEPTION_MODULE "::" + std::string(type.name) + ")";
    }
    const auto &definition = *schemas.at(*type.schema).source;
    const auto canonical = definition.at.filename() + "::" + std::string(type.name);
    if (spelling.empty()) return canonical;
    return std::string(spelling) + " (canonical " + canonical + ")";
  }
  Type append_exception_type(const Form &source, bool checked) {
    const auto category = exception_types.size();
    exception_types.push_back({source.name, checked, schemas.size()});
    schemas.push_back({&source, {}, false});
    return exception_type(category);
  }
  std::deque<CheckedSchema> schemas;
  std::map<std::uint64_t, std::string> concrete_definitions;
  std::vector<size_t> range_schemas;
  std::vector<size_t> slice_schemas;
  bool range_failures = false;
  bool bounded_range(const Type &type) const {
    return type.kind == Type::product && schemas.at(type.identity).source == &intrinsic_range_family();
  }
  bool slice_value(const Type &type) const {
    return type.kind == Type::product && schemas.at(type.identity).source == &intrinsic_slice_family();
  }
  std::vector<const Form *> brand_definitions;
  std::vector<ProductTemplate> product_templates;
  std::vector<CheckedView> views;
  const Type &view_component_type(const Type &view, size_t ordinal) const {
    const auto &type = views.at(view.identity).components.at(ordinal).type;
    return type.kind == Type::parameter ? view.parameters.at(type.identity) : type;
  }
  bool intrinsic_rune_array(const Type &type) const {
    if (type.kind != Type::array) return false;
    const auto &array = arrays.at(type.identity);
    return array.source == &intrinsic_array_family() && array.storage == PlaceKind::value &&
        array.element == Type::rune && array.index == Type::uint32;
  }
  // A single word has the same checked extent in every supported backing.
  bool view_word_product(const Type &type) const {
    if (type.kind != Type::product) return false;
    const auto &record = schemas.at(type.identity);
    return record.bits && record.fields.size() == 1 && !record.fields.front().stores_target() &&
           record.fields.front().type == Type::uint64;
  }
  bool supported_view_layout(const Type &view) const {
    const auto &components = views.at(view.identity).components;
    for (size_t i = 0; i < components.size(); ++i) {
      const auto &field = components[i];
      const auto &type = view_component_type(view, i);
      if (!field.owner) {
        if (!scalar_type(type)) return false;
      } else if ((!text_type(type) && !intrinsic_rune_array(type) && !view_word_product(type) &&
                  !(type.kind == Type::array && arrays.at(type.identity).storage == PlaceKind::value &&
                    arrays.at(type.identity).element == Type::uint64)) || field.source->declaration_kind != "ref" ||
                 !field.source->fixed_binding || !field.source->read_only) return false;
    }
    return true;
  }
  std::vector<SumTemplate> sum_templates;
  std::deque<CheckedSum> sums;
  std::vector<CheckedAbstractType> abstract_types;
  std::vector<AbstractTemplate> abstract_templates;
  std::optional<size_t> iterable_template;
  SelectorAbstractions selector_abstractions{};
  bool selector_abstraction(const Type &type) const {
    return type.kind == Type::abstract_type &&
        (type.identity == selector_abstractions.axis || type.identity == selector_abstractions.range ||
         type.identity == selector_abstractions.slice);
  }
  std::deque<CheckedArray> arrays;
  std::vector<ArrayTemplate> array_templates;
  std::vector<CheckedEnum> enums;
  std::vector<CheckedNativeConstructor> native_constructors;
  std::vector<CheckedNativeEntry> native_entries;
  struct HostCommand {
    std::unique_ptr<Form> source;
    size_t method;
  };
  std::optional<HostCommand> host_command;
  std::vector<CheckedNativeOperation> native_operations;
  std::vector<CheckedSymbol> symbols;
  std::vector<ScopedHandlerPlan> handler_plans;
  std::deque<CheckedFamily> families;
  std::vector<Expr> caller_default_operands;
  std::vector<Expr> generated_here_bodies;
  std::deque<CheckedMethod> methods;
  std::deque<CheckedInstance> instances;
  bool exception_values = false;
  bool builder_type(const Type &type) const {
    return type.kind == Type::product && schemas.at(type.identity).lexical_builder;
  }
  bool lexical_self_record(const Type &type) const {
    if (type.kind != Type::product) return false;
    const auto &schema = schemas.at(type.identity);
    if (schema.bits || schema.owner_root_schema || schema.application) return false;
    bool self_link = false;
    for (const auto &field : schema.fields) {
      if (field.stores_target()) {
        if (field.type != type) return false;
        self_link = true;
      } else if (!scalar_type(field.type)) {
        return false;
      }
    }
    return self_link;
  }

  bool bits_payload(const Type &type) const {
    return scalar_type(type) ||
        (type.kind == Type::sum && !sums.at(type.identity).placement_sensitive()) ||
        (type.kind == Type::product && schemas.at(type.identity).bits);
  }
  bool bits_reference(const CheckedSymbol &symbol) const {
    return symbol.reference && symbol.type && bits_payload(*symbol.type);
  }
  bool reference_sum(const Type &type) const {
    return type.kind == Type::sum && sums.at(type.identity).placement_sensitive();
  }
  const Form &type_family(const Type &type) const {
    if (type.kind == Type::abstract_template || type.kind == Type::abstract_application)
      return *abstract_templates.at(type.identity).source;
    if (type.kind == Type::array_template || type.kind == Type::array_application)
      return *array_templates.at(type.identity).source;
    if (type.kind == Type::sum_template || type.kind == Type::sum_application)
      return *sum_templates.at(type.identity).source;
    return *product_templates.at(type.identity).source;
  }
  const Type *member_application(const Type &member) const {
    const std::optional<Type> *application;
    switch (member.kind) {
    case Type::product: application = &schemas.at(member.identity).application; break;
    case Type::sum: application = &sums.at(member.identity).application; break;
    case Type::array: application = &arrays.at(member.identity).application; break;
    case Type::abstract_type: application = &abstract_types.at(member.identity).application; break;
    default: return nullptr;
    }
    return *application ? &**application : nullptr;
  }
  std::optional<SumConstructor> sum_constructor(VisibleSumConstructor visible, const Type &member) const {
    if (member.kind != Type::sum) return {};
    if (!visible.generic) {
      if (member.identity != visible.nominal) return {};
    } else {
      const auto &application = sums.at(member.identity).application;
      if (!application || application->identity != visible.nominal) return {};
    }
    return SumConstructor{member.identity, visible.alternative};
  }
  template <typename Visit>
  void visit_inline_fields(const Type &type, const Visit &visit) const {
    if (type.kind == Type::product) {
      for (const auto &field : schemas.at(type.identity).fields) if (!field.stores_target()) visit(field);
    } else {
      for (const auto &alternative : sums.at(type.identity).alternatives)
        for (const auto &field : alternative.fields) if (!field.stores_target()) visit(field);
    }
  }
  bool conforms_to(const Type &actual, const Type &bound) const {
    if (actual == bound) return true;
    if (bound.kind != Type::abstract_type) return false;
    if (intrinsic_rune_array(actual)) return abstract_types.at(bound.identity).accepts_rune_array;
    const auto reaches = [&](size_t id) {
      for (std::optional<size_t> parent = id; parent; parent = abstract_types.at(*parent).parent)
        if (*parent == bound.identity) return true;
      return false;
    };
    if (actual.kind == Type::abstract_type) return reaches(actual.identity);
    return actual.kind == Type::product &&
           std::ranges::any_of(schemas.at(actual.identity).abstract_parents, reaches);
  }

  bool slice_conformer(const Type &actual) const {
    return conforms_to(actual, {Type::abstract_type, "Slice", selector_abstractions.slice});
  }

  bool can_snapshot_slice(const Type &actual) const {
    return actual.kind == Type::product && bits_payload(actual) && slice_conformer(actual);
  }

};

// Primitive bits and enum bits are stored without the transport envelope.
// Enum formats retain the domain needed to recover their width and tag.
struct StorageFormat {
  Type::Kind kind = Type::void_type;
  size_t enum_identity = 0;
  StorageFormat() = default;
  explicit StorageFormat(const Type &type)
      : kind(scalar_type(type) ? brand_backing(type).kind : Type::void_type),
        enum_identity(type.kind == Type::enumeration ? type.identity : 0) {}
  auto operator<=>(const StorageFormat &) const = default;
  Type type() const { return {kind, {}, enum_identity}; }
};

} // namespace cod::language
