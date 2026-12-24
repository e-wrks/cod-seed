//===--- lang_llvm.hh - Checked scalar native emission --------------===//
#pragma once

#include "lang_c_provider.hh"
#include "lang_checked_program.hh"
#include "lang_dbmr_llvm.hh"
#include "lang_exceptions.hh"
#include "lang_lexical_spans.hh"
#include "lang_llvm_c.h"
#include "lang_llvm_host_entry_c.h"
#include "runtime/cod_lang_runtime.h"

#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticOptions.h>
#include <clang/Basic/TargetInfo.h>
#include <clang/Basic/TargetOptions.h>
#include <llvm/Bitcode/BitcodeWriter.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/MathExtras.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Host.h>

#include <array>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace cod::language {

class LLVMEmission {
  enum CompletionKind : std::uint8_t { case_break = 4, case_scan = 5, loop_break = 6, loop_continue = 7 };
  struct ResourceSession {
    cod_llvm_session handles{};
    ResourceSession() = default;
    ResourceSession(const ResourceSession &) = delete;
    ResourceSession &operator=(const ResourceSession &) = delete;
    ~ResourceSession() { cod_llvm_session_release(&handles); }
    llvm::LLVMContext &open() {
      if (!cod_llvm_session_open(&handles, "cod.program")) throw std::bad_alloc{};
      return *llvm::unwrap(handles.context);
    }
  };
  // Construct the owner before opening, so partial acquisition unwinds too.
  ResourceSession resources_;
  llvm::LLVMContext &context_ = resources_.open();
  llvm::Module &module_ = *llvm::unwrap(resources_.handles.module);
  llvm::IRBuilder<> &b_ = *llvm::unwrap(resources_.handles.builder);
  // Private execution-local value transport. Callable environments are complete
  // scope-owned images; they are not regional-storable bits.
  enum ExceptionField { exception_category, exception_site, exception_requested, exception_available,
                        exception_history, exception_object, exception_range };
  llvm::StructType *exception_ = llvm::StructType::get(context_, std::vector<llvm::Type *>(6, b_.getInt64Ty()));
  llvm::StructType *bounds_range_ = llvm::StructType::get(context_, {b_.getInt64Ty(), b_.getInt64Ty(), b_.getInt64Ty()});
  // Custody releases the region. The object offset selects a particular exception within it.
  llvm::StructType *exception_location_ = llvm::StructType::get(context_, {b_.getPtrTy(), b_.getInt64Ty()});
  llvm::StructType *exception_header_ = llvm::StructType::get(context_, std::vector<llvm::Type *>(3, b_.getInt64Ty()));
  llvm::StructType *scalar_ = llvm::StructType::create(context_, {b_.getInt64Ty(), b_.getInt32Ty()}, "cod.scalar");
  llvm::StructType *array_header_ =
      llvm::StructType::create(context_, {b_.getInt64Ty(), b_.getInt64Ty()}, "cod.array.header");
  enum ArraySelectionField { array_selection_owner, array_selection_position };
  llvm::StructType *array_selection_ =
      llvm::StructType::create(context_, {b_.getPtrTy(), b_.getInt64Ty()}, "cod.array.selection");
  enum ExtentField { extent_offset, extent_bytes, extent_count, extent_before, extent_after };
  llvm::StructType *raw_extent_ = llvm::StructType::get(context_, std::vector<llvm::Type *>(5, b_.getInt64Ty()));
  // A regional offer stores a displacement from its own field slot and its exact byte length.
  llvm::StructType *stored_extent_ = llvm::StructType::get(context_, {b_.getInt64Ty(), b_.getInt64Ty()});
  llvm::StructType *stored_extent32_ = llvm::StructType::get(context_, {b_.getInt32Ty(), b_.getInt64Ty()});
  llvm::StructType *borrowed_array_ =
      llvm::StructType::create(context_, {array_header_, b_.getPtrTy()}, "cod.array.borrowed");
  llvm::StructType *native_array_view_ =
      llvm::StructType::create(context_, {b_.getPtrTy(), b_.getInt64Ty()}, "cod.native.array.view");
  enum NativeArrayLoanField {
    native_array_base, native_array_count, native_array_owner, native_array_offset, native_array_storage
  };
  llvm::StructType *native_array_loan_ = llvm::StructType::create(context_,
      {b_.getPtrTy(), b_.getInt64Ty(), b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()}, "cod.native.array.selection");
  llvm::StructType *allocation_capability_ =
      llvm::StructType::create(context_, {b_.getInt1Ty(), b_.getPtrTy(), b_.getPtrTy()}, "cod.owner.allocation");
  llvm::ArrayType *lexical_span_layout_ = llvm::ArrayType::get(b_.getInt64Ty(), COD_RUNTIME_LEXICAL_SPAN_WORDS);
  llvm::StructType *lexical_owner_layout_ =
      llvm::StructType::get(context_, {b_.getPtrTy(), lexical_span_layout_});
  LexicalSpanLayout lexical_span_layouts_;
  const LexicalSpanFrame *lexical_span_frame_ = nullptr;
  std::map<size_t, llvm::AllocaInst *> span_headers_;
  llvm::StructType *native_text_view_ =
      llvm::StructType::create(context_, {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()}, "cod.native.text.view");
  llvm::StructType *outcome_ = llvm::StructType::create(context_,
      {scalar_, b_.getInt64Ty(), b_.getInt64Ty(), b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty(), b_.getInt64Ty()}, "cod.outcome");
  llvm::StructType *here_ = llvm::StructType::create(context_, {b_.getPtrTy(), b_.getPtrTy()}, "cod.here");
  llvm::StructType *here_transfer_ = llvm::StructType::create(context_, "cod.here.transfer");
  bool protected_outcomes_ = false;
  bool owned_failures_ = false;
  bool transparent_wrappers_ = false;
  bool case_scope_outcomes_ = false;
  llvm::AllocaInst *case_scan_request_ = nullptr;
  unsigned case_scan_field() const { return 7 + protected_outcomes_ + owned_failures_; }
  unsigned failure_location_field() const { return protected_outcomes_ ? 8 : 7; }
  unsigned bounds_range_field() const { return case_scan_field() + case_scope_outcomes_; }
  const CheckedProgram *program_ = nullptr;
  // Transient native parameter roles shared by declarations, calls and entry.
  struct CallLayout {
    size_t operands = 0, owners = 0;
    bool callable_destination = false, native_borrow_destination = false;
    size_t here_formals = 0;
    bool here_group = false;
    size_t lexical_here = 0;
    std::vector<size_t> allocation_owners{};
    bool exception_result = false;
    bool aggregate_destination = false;
    bool view_destination = false;
    bool fitted_destination = false;
    size_t allocation_owners_begin() const { return operands + owners; }
    size_t result_index() const { return allocation_owners_begin() + allocation_owners.size(); }
    bool value_destination() const {
      return callable_destination || aggregate_destination || view_destination || fitted_destination;
    }
    size_t native_result_index() const { return result_index() + value_destination(); }
    size_t exception_result_index() const { return native_result_index() + native_borrow_destination; }
    bool has_result_destination() const { return value_destination() || native_borrow_destination || exception_result; }
    size_t here_index() const { return exception_result_index() + exception_result; }
    size_t here_count() const { return here_formals + lexical_here; }
    size_t parameter_count() const { return here_index() + here_count() + here_group; }
  };
  std::vector<CallLayout> call_layouts_;
  bool bounds_checks_ = true;
  uint8_t lexical_ptr_bits_ = 32;
  std::vector<Type> callable_types_;
  std::map<size_t, llvm::StructType *> product_layouts_;
  std::map<std::pair<size_t, bool>, llvm::StructType *> regional_product_layouts_;
  std::map<std::pair<size_t, bool>, llvm::GlobalVariable *> dbmr_schemas_;
  std::map<const Expression *, llvm::GlobalVariable *> text_literals_;
  std::vector<llvm::Function *> methods_;
  struct DelayedDeferEntry {
    unsigned field;
    llvm::StructType *captures;
    llvm::Function *entry;
    llvm::Function *selector;
    bool has_finalizer;
  };
  struct HereEntry {
    llvm::Function *entry;
    llvm::StructType *activation;
    bool group;
    std::map<size_t, DelayedDeferEntry> delayed_actions = {};
  };
  std::map<size_t, HereEntry> here_entries_;
  const HereEntry *current_group_entry_ = nullptr;
  std::vector<llvm::GlobalVariable *> symbols_;
  // Operation facts belong to the selected body's frozen frame.
  struct BoundOperations {
    const std::map<const Expression *, CheckedOperation> *operations;
    const std::set<size_t> *exception_comparison_contexts = nullptr;
    const CheckedOperation &at(const Expression *expression) const { return operations->at(expression); }
  };
  BoundOperations checked_{};
  std::vector<llvm::Value *> arguments_;
  std::vector<llvm::AllocaInst *> storage_;
  std::vector<StorageFormat> storage_formats_;
  // A proved formal owner has one incoming resolution context, even
  // when several separately rebindable slots select targets in it.
  struct FormalOwner { size_t role; };
  struct BoundController { llvm::AllocaInst *slot; };
  struct ReceivedOwner { llvm::Value *slot; };
  struct LexicalOwner { size_t role; };
  using OwnerBinding = std::variant<FormalOwner, LexicalOwner, BoundController, ReceivedOwner>;
  struct ReferenceSlot {
    OwnerBinding owner;
    llvm::Value *offset;
    Type type;
    bool may_be_direct = false;
    llvm::Value *shared_slot = nullptr;
  };
  struct TargetLocator {
    llvm::Value *owner;
    llvm::Value *offset;
    llvm::Value *extent;
  };
  struct ResolvedAddress { llvm::Value *address; };
  struct ArrayPlace {
    llvm::Value *position;
    llvm::Value *region;
    bool may_be_direct = false;
    llvm::Value *owner = nullptr;
  };
  struct IndexedSelection {
    llvm::Value *position;
    llvm::Value *span = nullptr;
    llvm::Value *region = nullptr;
    std::uint64_t bytes = 0;
    bool may_be_direct = false;
    llvm::Value *edge_bytes = nullptr;
  };
  // A checked place role and its native slots describe one lexical binding.
  // Each payload place has its own index, independently of bindings.
  struct NativeSlot { llvm::Value *address; };
  struct DirectPlace { llvm::Value *address; };
  struct AbstractSelection { llvm::Value *address; };
  struct EmissionBinding {
    std::variant<std::monostate, ReferenceSlot, NativeSlot, DirectPlace, AbstractSelection> place;
    const ReferenceSlot *reference() const { return std::get_if<ReferenceSlot>(&place); }
    template<class T> llvm::Value *address() const {
      const auto *value = std::get_if<T>(&place);
      return value ? value->address : nullptr;
    }
  };
  std::vector<EmissionBinding> bindings_;
  std::map<size_t, llvm::Value *> owner_identities_;
  const CheckedFrame *frame_ = nullptr;
  const std::map<size_t, size_t> *region_controllers_ = nullptr;
  std::map<size_t, llvm::AllocaInst *> saved_reference_owner_slots_;
  const std::map<size_t, size_t> *exception_backings_ = nullptr;
  std::map<size_t, llvm::AllocaInst *> exception_backing_slots_;
  std::map<size_t, llvm::Value *> allocation_capabilities_;
  llvm::AllocaInst *lexical_allocations_ = nullptr;
  bool owns_lexical_allocations_ = false;
  std::map<size_t, llvm::AllocaInst *> exception_holder_slots_;
  struct CaughtException {
    llvm::Value *matched, *tip, *owner;
  };
  std::map<size_t, CaughtException> caught_exceptions_;
  std::map<size_t, llvm::AllocaInst *> region_parameter_slots_;
  std::vector<std::pair<llvm::AllocaInst *, bool>> owning_parameters_;
  ResultMode result_mode_ = ResultMode::value;
  std::vector<llvm::Value *> here_arguments_;
  llvm::Value *here_destination_ = nullptr;
  llvm::Function *function_ = nullptr;
  llvm::BasicBlock *finish_ = nullptr;
  // Live slots and suspended values share the complete pending state. Native
  // call outcomes carry a protected destination independently of local return and failure.
  template <typename T> struct CompletionState {
    T value{}, category{}, site{}, fatal{}, requested{}, available{}, cause{}, kind{}, has_return{}, transfer{};
    T failure_owner{}, failure_object{}, result_owner{}, bounds{};
    auto fields() const {
      return std::array{value, category, site, fatal, requested, available, cause, kind, has_return,
                        transfer, failure_owner, failure_object, result_owner, bounds};
    }
    template <typename Transform> auto transform(const Transform &apply) const {
      return CompletionState<decltype(apply(value))>{apply(value), apply(category), apply(site), apply(fatal),
          apply(requested), apply(available), apply(cause), apply(kind), apply(has_return), transfer ? apply(transfer) : nullptr,
          failure_owner ? apply(failure_owner) : nullptr, failure_object ? apply(failure_object) : nullptr,
          result_owner ? apply(result_owner) : nullptr, bounds ? apply(bounds) : nullptr};
    }
  };
  CompletionState<llvm::AllocaInst *> completion_;
  struct ReturnObservation {
    llvm::Value *normal, *has_value, *value;
  };
  const ResultContract *inspected_result_ = nullptr;
  const Type *aggregate_body_result_ = nullptr;
  llvm::Value *fitted_return_destination_ = nullptr;
  llvm::Value *view_return_destination_ = nullptr;
  std::optional<ReturnObservation> observed_return_;
  llvm::StructType *supplier_return_layout_ = nullptr;
  llvm::AllocaInst *supplier_return_ = nullptr;
  bool reads_supplier_return_ = false;
  enum SupplierReturnField : unsigned { supplier_normal, supplier_has_value, supplier_value, supplier_pending };
  enum HereReturnField : unsigned {
    transfer_supplier = 2, transfer_link, transfer_next,
    transfer_active, transfer_active_link, transfer_active_next
  };
  std::optional<unsigned> transfer_defer_destination_;
  std::optional<unsigned> transfer_bits_;
  std::optional<unsigned> transfer_result_;
  enum HereResultField : unsigned { result_custody_owner, result_custody_is_region };
  llvm::StructType *group_defer_destination_ = nullptr;
  llvm::StructType *delayed_defer_observation_ = nullptr;
  llvm::StructType *delayed_defer_result_ = nullptr;
  struct NamedExceptionSite {
    size_t category;
    std::string_view spelling;
  };
  struct FailureSite {
    Location location;
    std::optional<NamedExceptionSite> nominal;
  };
  std::vector<FailureSite> sites_;
  llvm::Function *named_exception_site_ = nullptr;
  enum class Projection { value, target, slot, receiver, regional_position, lexical_position };
  struct Discard {};
  struct Receive { Projection projection; };
  using ResultUse = std::variant<Discard, Receive>;

  static bool selects_position(Projection p) {
    return p == Projection::regional_position || p == Projection::lexical_position;
  }
  static bool carries_value(Projection projection) { return projection == Projection::value || projection == Projection::receiver; }
  struct CleanupAction {
    const Expression *action;
    llvm::StructType *layout;
    std::optional<size_t> native_constructor = {};
    llvm::AllocaInst *activation_record = nullptr;
    std::optional<size_t> effect_symbol = {};
    bool region_release = false;
    bool exception_release = false;
    size_t saved_arguments = 0;
  };
  struct Control {
    Control *parent;
    llvm::BasicBlock *exit;
  };
  Control *control_ = nullptr;
  struct Scope {
    Scope *parent;
    llvm::BasicBlock *cleanup;
    llvm::AllocaInst *head;
    std::vector<CleanupAction> actions;
    llvm::Value *group_defer_destination = nullptr;
    bool receives_delayed_group_defers = false;
    bool receives_group_defer_handlers = false;
  };
  enum GroupDeferDestinationField : unsigned { group_defer_head, group_defer_open };
  // The supplier dispatches a group occurrence by its own prepared entry.
  static constexpr uint64_t group_defer_action = std::numeric_limits<uint64_t>::max();
  static constexpr uint64_t delayed_group_defer_action = group_defer_action - 1;
  static constexpr uint64_t group_defer_handler = group_defer_action - 2;
  static constexpr uint32_t no_deferred_clause = std::numeric_limits<uint32_t>::max();
  llvm::StructType *cleanup_header_ = llvm::StructType::get(context_, {b_.getPtrTy(), b_.getInt64Ty()});
  Scope *scope_ = nullptr;
  struct EagerOperation {
    std::vector<Type> inputs;
    const CheckedOperation *operation;
  };

  llvm::ConstantInt *integer(std::uint64_t value) { return b_.getInt64(value); }
  llvm::Constant *null_pointer() { return llvm::ConstantPointerNull::get(b_.getPtrTy()); }
  llvm::Value *empty_scalar() { return llvm::Constant::getNullValue(scalar_); }
  llvm::BasicBlock *block(const std::string &name) { return llvm::BasicBlock::Create(context_, name, function_); }
  bool reachable() const { return !b_.GetInsertBlock()->hasTerminator(); }
  llvm::AllocaInst *slot(llvm::Type *type, const std::string &name) {
    llvm::IRBuilder<> entry(&function_->getEntryBlock(), function_->getEntryBlock().begin());
    return entry.CreateAlloca(type, nullptr, name);
  }
  llvm::Value *load(llvm::AllocaInst *place) { return b_.CreateLoad(place->getAllocatedType(), place); }
  llvm::Value *binding_slot(size_t id) {
    const auto &binding = bindings_.at(id);
    if (const auto *loan = binding.reference()) {
      if (loan->shared_slot) return loan->shared_slot;
      throw std::logic_error("regional loan has no native reference slot");
    }
    return binding.address<NativeSlot>();
  }
  llvm::Value *loan_controller(const ReferenceSlot &loan) {
    if (const auto *bound = std::get_if<BoundController>(&loan.owner)) return load(bound->slot);
    if (const auto *role = std::get_if<FormalOwner>(&loan.owner)) return owner_identities_.at(role->role);
    if (const auto *role = std::get_if<LexicalOwner>(&loan.owner))
      return lexical_span(role->role ? owner_identities_.at(role->role) : lexical_allocation_owner());
    return b_.CreateLoad(b_.getPtrTy(), std::get<ReceivedOwner>(loan.owner).slot);
  }
  void receive_owner(const ReferenceSlot &loan, llvm::Value *owner) {
    if (const auto *received = std::get_if<ReceivedOwner>(&loan.owner))
      b_.CreateStore(owner, received->slot);
  }
  llvm::Value *loan_position(const ReferenceSlot &loan) { return b_.CreateLoad(b_.getInt64Ty(), loan.offset); }
  llvm::Value *resolve_selection(llvm::Value *owner, llvm::Value *position, llvm::Value *bytes, bool may_be_direct) {
    if (!may_be_direct) return region_address(owner, position, bytes);
    auto *prior = b_.GetInsertBlock();
    auto *backed = block("loan.backed"), *ready = block("loan.ready");
    auto *direct = b_.CreateIntToPtr(position, b_.getPtrTy());
    b_.CreateCondBr(b_.CreateIsNull(owner), ready, backed);
    b_.SetInsertPoint(backed);
    auto *resolved = region_address(owner, position, bytes);
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *address = b_.CreatePHI(b_.getPtrTy(), 2);
    address->addIncoming(direct, prior);
    address->addIncoming(resolved, backed);
    return address;
  }
  TargetLocator select_target(const ReferenceSlot &slot) {
    auto *owner = loan_controller(slot);
    return {owner, loan_position(slot), graph_size(graph_target_layout(slot.type), owner)};
  }
  ResolvedAddress resolve_target(TargetLocator target) {
    return {region_address(target.owner, target.offset, target.extent)};
  }
  llvm::Value *binding_address(size_t id, std::optional<size_t> place) {
    const auto &binding = bindings_.at(id);
    if (const auto *loan = binding.reference()) {
      const auto target = select_target(*loan);
      if (loan->may_be_direct) return resolve_selection(target.owner, target.offset, target.extent, true);
      return resolve_target(target).address;
    }
    if (binding.address<NativeSlot>()) return b_.CreateLoad(b_.getPtrTy(), binding.address<NativeSlot>());
    if (binding.address<DirectPlace>()) return binding.address<DirectPlace>();
    return storage_.at(*place);
  }
  llvm::AllocaInst *span_header(const Expression &expr) {
    if (!lexical_span_frame_) return nullptr;
    const auto &fact = checked_.at(&expr);
    if (fact.type.kind != Type::array || !fact.binding) return nullptr;
    const auto found = span_headers_.find(*fact.binding);
    return found == span_headers_.end() ? nullptr : found->second;
  }
  llvm::Value *span_for_array(const Expression &expr) {
    const auto owner = lexical_span_frame_->array_bindings.at(checked_.at(&expr).binding.value());
    return lexical_span(owner_identity(owner, expr.at));
  }
  bool callback_span_owner(size_t owner) const {
    return lexical_span_frame_ && lexical_span_frame_->callback_owners.contains(owner);
  }
  llvm::Value *callback_span(const Expression &operand) {
    const auto &owners = checked_.at(&operand).owners;
    if (owners.size() != 1 || !callback_span_owner(*owners.begin())) return nullptr;
    return lexical_span(owner_identity(*owners.begin(), operand.at));
  }
  bool lexical_graph_record(const CheckedOperation &fact) const {
    return lexical_span_frame_ && fact.type.kind == Type::product && fact.view && fact.owners.size() == 1 &&
        lexical_span_frame_->backs_record(*fact.owners.begin(), fact.type.identity);
  }
  llvm::Value *lexical_graph_owner(const Expression &expr) {
    const auto &fact = checked_.at(&expr);
    if (!lexical_graph_record(fact)) return nullptr;
    return lexical_span(owner_identity(*fact.owners.begin(), expr.at));
  }
  llvm::Value *convert_value(llvm::Value *value, const Type &from, const Type &to) {
    return to.kind == Type::procedure ? value : pack(convert(value, from, to), to);
  }
  unsigned tag(const Type &type) {
    if (branded(type)) return tag(brand_backing(type));
    const auto nominal_base = 9 + program_->exception_types.size();
    if (type.kind == Type::product || type.kind == Type::native_handle) return nominal_base + type.identity;
    const auto array_base = nominal_base + program_->schemas.size();
    if (type.kind == Type::array) return array_base + type.identity;
    const auto enum_base = array_base + program_->arrays.size();
    if (type.kind == Type::enumeration) return enum_base + type.identity;
    const auto sum_base = enum_base + program_->enums.size();
    if (type.kind == Type::sum) return sum_base + type.identity;
    const auto text_base = sum_base + program_->sums.size();
    if (type.kind == Type::string) return text_base;
    if (type.kind == Type::c_string) return text_base + 1;
    if (type.kind == Type::rune) return text_base + 2;
    if (type.kind == Type::int8_backing) return text_base + 3;
    if (type.kind == Type::procedure) {
      const auto found = std::find(callable_types_.begin(), callable_types_.end(), type);
      const auto id = std::distance(callable_types_.begin(), found);
      if (found == callable_types_.end()) callable_types_.push_back(type);
      return text_base + 4 + id;
    }
    switch (type.kind) {
    case Type::integer: return 1; case Type::uint8: return 2; case Type::uint32: return 3;
    case Type::uint64: return 4; case Type::boolean: return 5; case Type::float32: return 6;
    case Type::float64: return 7; case Type::void_type: return 0;
    case Type::int32: return 8;
    case Type::exception: return 9 + type.identity;
    default: throw std::logic_error("non-scalar checked native type");
    }
  }
  llvm::Type *native_type(const Type &type) {
    if (branded(type)) return native_type(brand_backing(type));
    switch (type.kind) {
    case Type::integer: case Type::uint64: case Type::procedure: return b_.getInt64Ty();
    case Type::uint8: case Type::int8_backing: return b_.getInt8Ty();
    case Type::uint32: case Type::int32: case Type::rune: return b_.getInt32Ty();
    case Type::boolean: return b_.getInt1Ty(); case Type::float32: return b_.getFloatTy();
    case Type::float64: return b_.getDoubleTy();
    case Type::exception: return exception_;
    case Type::enumeration: return native_type(program_->enums.at(type.identity).backing);
    default: throw std::logic_error("non-scalar native payload");
    }
  }
  struct SumLayout {
    struct Alternative {
      llvm::StructType *payload;
      std::uint64_t tag;
    };
    llvm::StructType *storage;
    std::vector<Alternative> alternatives;
  };
  std::map<size_t, SumLayout> sum_layouts_;
  std::map<std::pair<size_t, bool>, SumLayout> regional_sum_layouts_;
  llvm::Type *known_inline_layout(const Type &type) {
    if (type.kind == Type::product) return product_layouts_.at(type.identity);
    if (type.kind == Type::sum) return sum_layouts_.at(type.identity).storage;
    return native_type(type);
  }
  void build_product_layout(size_t id) {
    std::vector<llvm::Type *> fields;
    for (const auto &field : program_->schemas.at(id).fields)
      fields.push_back(field.stores_target() ? b_.getPtrTy() : known_inline_layout(field.type));
    // Fieldless products still need distinct addressable targets.
    if (fields.empty()) fields.push_back(b_.getInt8Ty());
    product_layouts_.emplace(id, llvm::StructType::get(context_, fields));
  }
  SumLayout build_sum_layout(size_t id, bool regional, bool narrow = false) {
    const auto &data = module_.getDataLayout();
    std::vector<SumLayout::Alternative> alternatives;
    llvm::Type *alignment_type = b_.getInt8Ty();
    std::uint64_t bytes = 0;
    for (const auto &alternative : program_->sums.at(id).alternatives) {
      std::vector<llvm::Type *> fields;
      for (const auto &field : alternative.fields) {
        if (field.stores_target())
          fields.push_back(regional ? static_cast<llvm::Type *>(graph_edge_type(narrow)) : b_.getPtrTy());
        else fields.push_back(known_inline_layout(field.type));
      }
      auto *payload = llvm::StructType::get(context_, fields);
      if (data.getABITypeAlign(payload) > data.getABITypeAlign(alignment_type)) alignment_type = payload;
      bytes = std::max(bytes, data.getTypeAllocSize(payload).getFixedValue());
      alternatives.push_back({payload, alternatives.size()});
    }
    // A zero-length array supplies the alignment of the most strictly aligned
    // alternative. Unused payload bytes have no value.
    auto *payload = llvm::StructType::get(context_, {
        llvm::ArrayType::get(alignment_type, 0), llvm::ArrayType::get(b_.getInt8Ty(), bytes)});
    auto *storage = llvm::StructType::get(context_, {b_.getInt64Ty(), payload});
    return {storage, std::move(alternatives)};
  }
  void ensure_inline_layout(const Type &type) {
    const auto known = [&](const Type &item) {
      return item.kind == Type::product ? product_layouts_.contains(item.identity) :
          item.kind == Type::sum ? sum_layouts_.contains(item.identity) : true;
    };
    if (known(type)) return;
    std::vector<std::pair<Type, bool>> pending{{type, false}};
    while (!pending.empty()) {
      auto [item, ready] = std::move(pending.back());
      pending.pop_back();
      if (known(item)) continue;
      if (ready) {
        if (item.kind == Type::product) build_product_layout(item.identity);
        else sum_layouts_.emplace(item.identity, build_sum_layout(item.identity, false));
      } else {
        pending.emplace_back(item, true);
        program_->visit_inline_fields(item, [&](const auto &field) {
          if (!known(field.type)) pending.emplace_back(field.type, false);
        });
      }
    }
  }
  llvm::StructType *product_layout(size_t id) {
    ensure_inline_layout(Type{Type::product, {}, id});
    return product_layouts_.at(id);
  }
  llvm::StructType *regional_product_layout(size_t id, bool narrow = false) {
    auto [position, inserted] = regional_product_layouts_.try_emplace({id, narrow});
    if (inserted) {
      const auto &schema = program_->schemas.at(id);
      std::vector<llvm::Type *> fields;
      for (const auto &field : schema.fields) {
        if (field.type.kind == Type::abstract_type) fields.push_back(abstract_edge_layout(narrow));
        else if (erased_raw_extent(field.type)) fields.push_back(narrow ? stored_extent32_ : stored_extent_);
        else if (field.stores_target()) fields.push_back(graph_edge_type(narrow));
        else if (field.type.kind == Type::product && !program_->bits_payload(field.type))
          fields.push_back(regional_product_layout(field.type.identity, narrow));
        else fields.push_back(inline_layout(field.type));
      }
      if (schema.owner_root_schema && !schema.placement_root_field) fields.push_back(graph_edge_type(narrow));
      if (fields.empty()) fields.push_back(b_.getInt8Ty());
      position->second = llvm::StructType::get(context_, fields);
    }
    return position->second;
  }
  struct GraphLayout {
    llvm::Type *narrow;
    llvm::Type *wide;
  };
  llvm::IntegerType *graph_edge_type(bool narrow) { return narrow ? b_.getInt32Ty() : b_.getInt64Ty(); }
  llvm::StructType *abstract_edge_layout(bool narrow) {
    return llvm::StructType::get(context_, {graph_edge_type(narrow), b_.getInt64Ty()});
  }
  GraphLayout abstract_edge_layout() { return {abstract_edge_layout(true), abstract_edge_layout(false)}; }
  llvm::Value *graph_discriminator_address(llvm::Value *field, llvm::Value *owner) {
    return graph_field_address(abstract_edge_layout(), field, 1, owner);
  }
  void store_abstract_edge(llvm::Value *field, llvm::Value *owner, llvm::Value *target, const Type &concrete) {
    const auto discriminator = program_->schemas.at(concrete.identity).concrete_discriminator;
    if (!discriminator) throw std::logic_error("checked abstract edge has no concrete discriminator");
    store_graph_edge(field, owner, regional_locator(owner, target, 0));
    b_.CreateStore(integer(discriminator), graph_discriminator_address(field, owner));
  }
  GraphLayout graph_product_layout(size_t id) {
    return {regional_product_layout(id, true), regional_product_layout(id, false)};
  }
  llvm::Value *graph_is_narrow(llvm::Value *owner) {
    auto bits = runtime("cod_lang_graph_region_ptr_bits", b_.getInt64Ty(), {b_.getPtrTy()});
    return b_.CreateICmpEQ(b_.CreateCall(bits, {owner}), integer(32));
  }
  llvm::Value *graph_geometry(llvm::Value *narrow, uint64_t small, uint64_t large) {
    if (small == large) return integer(small);
    return b_.CreateSelect(narrow, integer(small), integer(large));
  }
  llvm::Value *graph_size(GraphLayout layout, llvm::Value *owner) {
    const auto &target = module_.getDataLayout();
    const auto small = target.getTypeAllocSize(layout.narrow).getFixedValue();
    const auto large = target.getTypeAllocSize(layout.wide).getFixedValue();
    return small == large ? integer(small) : graph_geometry(graph_is_narrow(owner), small, large);
  }
  llvm::Value *graph_alignment(GraphLayout layout, llvm::Value *owner) {
    const auto &target = module_.getDataLayout();
    const auto small = target.getABITypeAlign(layout.narrow).value();
    const auto large = target.getABITypeAlign(layout.wide).value();
    return small == large ? integer(small) : graph_geometry(graph_is_narrow(owner), small, large);
  }
  llvm::Value *graph_field_offset(GraphLayout layout, size_t field, llvm::Value *owner) {
    const auto &target = module_.getDataLayout();
    const auto small = target.getStructLayout(llvm::cast<llvm::StructType>(layout.narrow))->getElementOffset(field);
    const auto large = target.getStructLayout(llvm::cast<llvm::StructType>(layout.wide))->getElementOffset(field);
    return small == large ? integer(small) : graph_geometry(graph_is_narrow(owner), small, large);
  }
  llvm::Value *graph_field_address(GraphLayout layout, llvm::Value *row, size_t field, llvm::Value *owner) {
    return b_.CreateGEP(b_.getInt8Ty(), row, graph_field_offset(layout, field, owner));
  }
  const SumLayout &sum_layout(size_t id, bool regional = false, bool narrow = false) {
    ensure_inline_layout(Type{Type::sum, {}, id});
    if (regional && program_->sums.at(id).placement_sensitive()) {
      const auto key = std::pair{id, narrow};
      auto position = regional_sum_layouts_.find(key);
      if (position == regional_sum_layouts_.end())
        position = regional_sum_layouts_.emplace(key, build_sum_layout(id, true, narrow)).first;
      return position->second;
    }
    return sum_layouts_.at(id);
  }
  GraphLayout graph_sum_layout(size_t id) {
    return {sum_layout(id, true, true).storage, sum_layout(id, true, false).storage};
  }
  llvm::Type *inline_layout(const Type &type) {
    ensure_inline_layout(type);
    return known_inline_layout(type);
  }
  llvm::Value *sum_field_address(llvm::Value *storage, SumConstructor constructor, size_t field,
                                 llvm::Value *owner = nullptr) {
    if (owner) {
      const auto &target = module_.getDataLayout();
      const auto offset = [&](bool narrow) {
        const auto &layout = sum_layout(constructor.sum, true, narrow);
        return target.getStructLayout(layout.storage)->getElementOffset(1) +
            target.getStructLayout(layout.alternatives.at(constructor.alternative).payload)->getElementOffset(field);
      };
      const auto small = offset(true), large = offset(false);
      auto *position = small == large ? integer(small) : graph_geometry(graph_is_narrow(owner), small, large);
      return b_.CreateGEP(b_.getInt8Ty(), storage, position);
    }
    const auto &layout = sum_layout(constructor.sum);
    auto *payload = b_.CreateStructGEP(layout.storage, storage, 1);
    return b_.CreateStructGEP(layout.alternatives.at(constructor.alternative).payload, payload, field);
  }
  llvm::Value *sum_field_target(const Expression &subject, const CheckedSchema::Field &field,
                                llvm::Value *slot, bool regional) {
    if (!regional) return b_.CreateLoad(b_.getPtrTy(), slot);
    return load_regional_field(selected_owner(subject), slot, field);
  }
  llvm::Value *sum_tag_matches(llvm::Value *storage, SumConstructor constructor) {
    const auto &layout = sum_layout(constructor.sum);
    // Both placements put the tag at the start of the object.
    auto *tag = b_.CreateLoad(b_.getInt64Ty(), storage);
    return b_.CreateICmpEQ(tag, integer(layout.alternatives.at(constructor.alternative).tag));
  }
  std::map<std::pair<Type::Kind, size_t>, llvm::Function *> bits_transfers_;
  std::vector<Type> pending_bits_transfers_;
  llvm::Function *bits_transfer(const Type &type) {
    const auto key = std::pair{type.kind, type.identity};
    if (const auto found = bits_transfers_.find(key); found != bits_transfers_.end()) return found->second;
    auto *signature = llvm::FunctionType::get(b_.getVoidTy(), {b_.getPtrTy(), b_.getPtrTy()}, false);
    const auto kind = type.kind == Type::product ? "product." : "sum.";
    auto *function = llvm::Function::Create(signature, llvm::GlobalValue::InternalLinkage,
        "cod.bits.transfer." + std::string(kind) + std::to_string(type.identity), module_);
    bits_transfers_.emplace(key, function);
    pending_bits_transfers_.push_back(type);
    return function;
  }
  void emit_bits_transfers() {
    for (size_t i = 0; i < pending_bits_transfers_.size(); ++i) {
      const auto type = pending_bits_transfers_[i];
      auto *function = bits_transfers_.at({type.kind, type.identity});
      llvm::IRBuilder<> body(llvm::BasicBlock::Create(context_, "entry", function));
      auto *destination = function->getArg(0);
      auto *source = function->getArg(1);
      const auto fields = [&](llvm::StructType *layout, const auto &declarations, llvm::Value *to, llvm::Value *from) {
        for (size_t field = 0; field < declarations.size(); ++field) {
          const auto &member = declarations[field].type;
          auto *into = body.CreateStructGEP(layout, to, field);
          auto *out_of = body.CreateStructGEP(layout, from, field);
          if (scalar_type(member)) body.CreateStore(body.CreateLoad(native_type(member), out_of), into);
          else body.CreateCall(bits_transfer(member), {into, out_of});
        }
      };
      if (type.kind == Type::product) {
        fields(product_layout(type.identity), program_->schemas.at(type.identity).fields, destination, source);
        body.CreateRetVoid();
        continue;
      }

      const auto &layout = sum_layout(type.identity);
      const auto &alternatives = program_->sums.at(type.identity).alternatives;
      auto *tag = body.CreateLoad(body.getInt64Ty(), body.CreateStructGEP(layout.storage, source, 0));
      auto *from = body.CreateStructGEP(layout.storage, source, 1);
      auto *to = body.CreateStructGEP(layout.storage, destination, 1);
      auto *invalid = llvm::BasicBlock::Create(context_, "invalid.tag", function);
      auto *done = llvm::BasicBlock::Create(context_, "payload.ready", function);
      auto *select = body.CreateSwitch(tag, invalid, alternatives.size());
      body.SetInsertPoint(invalid);
      body.CreateUnreachable();
      for (size_t n = 0; n < alternatives.size(); ++n) {
        const auto &alternative = layout.alternatives[n];
        auto *active = llvm::BasicBlock::Create(context_, "active.payload", function);
        select->addCase(body.getInt64(alternative.tag), active);
        body.SetInsertPoint(active);
        fields(alternative.payload, alternatives[n].fields, to, from);
        body.CreateBr(done);
      }
      body.SetInsertPoint(done);
      body.CreateStore(tag, body.CreateStructGEP(layout.storage, destination, 0));
      body.CreateRetVoid();
    }
  }
  std::uint64_t array_prefix(llvm::Type *element) const {
    const auto &layout = module_.getDataLayout();
    return llvm::alignTo(layout.getTypeAllocSize(array_header_).getFixedValue(), layout.getABITypeAlign(element));
  }
  llvm::Value *array_length(llvm::Value *array) {
    return b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(array_header_, array, 0), "array.length");
  }
  llvm::Value *array_data(llvm::Value *array) {
    auto *offset = b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(array_header_, array, 1), "array.inline_offset");
    auto *direct = block("array.inline"), *loan = block("array.external"), *join = block("array.data");
    b_.CreateCondBr(b_.CreateIsNull(offset), loan, direct);
    b_.SetInsertPoint(direct);
    auto *inline_data = b_.CreateGEP(b_.getInt8Ty(), array, offset);
    b_.CreateBr(join);
    b_.SetInsertPoint(loan);
    auto *external = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(borrowed_array_, array, 1));
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
    auto *data = b_.CreatePHI(b_.getPtrTy(), 2);
    data->addIncoming(inline_data, direct);
    data->addIncoming(external, loan);
    return data;
  }
  llvm::Value *native_region_owner(const Expression &operand, bool include_incoming_span = false) {
    if (const auto *loan = bound_array_loan(operand)) return loan_controller(*loan);
    if (auto *span = callback_span(operand)) return span;
    const auto &owners = checked_.at(&operand).owners;
    if (owners.size() != 1) return null_pointer();
    const auto owner = *owners.begin();
    if (region_controllers_ && region_controllers_->contains(owner)) return selected_owner(operand);
    // An allocating formal already carries the backing kind for its actual owner.
    const auto incoming = allocation_capabilities_.find(null_target - 1 - owner);
    if (incoming == allocation_capabilities_.end()) return null_pointer();
    auto *regional = b_.CreateExtractValue(incoming->second, 0);
    auto *backing = b_.CreateExtractValue(incoming->second, 1);
    auto *lexical = include_incoming_span ? b_.CreateExtractValue(incoming->second, 2) : null_pointer();
    return b_.CreateSelect(regional, backing, lexical);
  }
  llvm::Value *native_array_selection(llvm::Value *data, llvm::Value *count, llvm::Value *owner,
                                      llvm::Value *offset, llvm::Value *storage) {
    auto *loan = slot(native_array_loan_, "native.array.loan");
    b_.CreateStore(data, b_.CreateStructGEP(native_array_loan_, loan, native_array_base));
    b_.CreateStore(count, b_.CreateStructGEP(native_array_loan_, loan, native_array_count));
    b_.CreateStore(owner, b_.CreateStructGEP(native_array_loan_, loan, native_array_owner));
    b_.CreateStore(offset, b_.CreateStructGEP(native_array_loan_, loan, native_array_offset));
    b_.CreateStore(storage, b_.CreateStructGEP(native_array_loan_, loan, native_array_storage));
    return loan;
  }
  llvm::Value *prepare_native_array_loan(llvm::Value *array, const Type &type, const Expression &operand, bool intrinsic_handle_owner) {
    if (program_->arrays.at(type.identity).storage != PlaceKind::value)
      implementation_gap(operand.at, "native borrowing of an array of references");
    auto *data = array_data(array);
    if (intrinsic_handle_owner)
      return native_array_selection(data, array_length(array), selected_owner(operand), integer(0), integer(0));
    auto *owner = native_region_owner(operand);
    llvm::Value *offset = integer(0);
    llvm::Value *storage = integer(0);
    if (!llvm::isa<llvm::ConstantPointerNull>(owner)) {
      auto *selected = b_.GetInsertBlock();
      auto *regional = block("native.loan.regional"), *ready = block("native.loan.ready");
      auto *direct = b_.CreateIsNull(owner);
      b_.CreateCondBr(direct, ready, regional);
      b_.SetInsertPoint(regional);
      auto *relative = regional_locator(owner, data);
      b_.CreateBr(ready);
      b_.SetInsertPoint(ready);
      auto *position = b_.CreatePHI(b_.getInt64Ty(), 2);
      position->addIncoming(integer(0), selected);
      position->addIncoming(relative, regional);
      offset = position;
      data = b_.CreateSelect(direct, data, null_pointer());
      storage = b_.CreateZExt(b_.CreateNot(direct), b_.getInt64Ty());
    }
    return native_array_selection(data, array_length(array), owner, offset, storage);
  }
  llvm::Value *prepare_native_span_loan(llvm::AllocaInst *header, const Type &type, const Expression &operand) {
    if (program_->arrays.at(type.identity).storage != PlaceKind::value)
      implementation_gap(operand.at, "native borrowing of an array of references");
    auto *span = span_for_array(operand);
    auto *position = load(header);
    auto *element = inline_layout(program_->arrays.at(type.identity).element);
    auto *prefix = integer(array_prefix(element));
    auto *array = span_address(span, position, prefix);
    return native_array_selection(null_pointer(), array_length(array), span, b_.CreateAdd(position, prefix), integer(2));
  }
  llvm::Value *pack_allocation_capability(bool regional, llvm::Value *backing, llvm::Value *span = nullptr) {
    auto *capability = b_.CreateInsertValue(llvm::PoisonValue::get(allocation_capability_), b_.getInt1(regional), 0);
    capability = b_.CreateInsertValue(capability, backing, 1);
    return b_.CreateInsertValue(capability, span ? span : null_pointer(), 2);
  }
  llvm::Value *allocation_capability(const CheckedOperation::OwnerAllocator &allocator) {
    using Allocation = CheckedOperation::OwnerAllocator;
    if (allocator.kind == Allocation::input) return allocation_capabilities_.at(allocator.place);
    const bool region = allocator.kind == Allocation::region;
    auto *backing = region ? load(storage_.at(allocator.place)) : lexical_allocation_owner();
    auto *span = !region && lexical_span_frame_ && lexical_span_frame_->owns_span ? lexical_span(backing) : nullptr;
    return pack_allocation_capability(region, backing, span);
  }
  void check_region_reservation(llvm::Value *backing, llvm::Value *bytes, llvm::Value *status,
                                const Location &at) {
    check_region_backing(status, at);
    auto *reserved = block("region.extent.reserved"), *full = block("region.extent.full");
    b_.CreateCondBr(b_.CreateICmpNE(status, integer(COD_RUNTIME_REGION_FULL)), reserved, full);
    b_.SetInsertPoint(full);
    auto remaining = runtime("cod_lang_region_remaining", b_.getInt64Ty(), {b_.getPtrTy()});
    auto *available = b_.CreateCall(remaining, {backing});
    save_abrupt(outcome(empty_scalar(), integer(exception_id(ExceptionCategory::region_capacity_exceeded)),
                        integer(site(at)), null_pointer(), bytes, available));
    b_.CreateBr(control_->exit);
    b_.SetInsertPoint(reserved);
  }
  llvm::Value *reserve_region_extent(llvm::Value *backing, llvm::Value *bytes, llvm::Value *alignment,
                                     const Location &at) {
    auto reserve = runtime("cod_lang_region_reserve", b_.getInt64Ty(),
        {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()});
    auto *offset = b_.CreateCall(reserve, {backing, bytes, alignment});
    check_region_reservation(backing, bytes, offset, at);
    return offset;
  }
  llvm::Value *reserve_region_extent(llvm::Value *backing, llvm::Value *bytes, std::uint64_t alignment,
                                     const Location &at) {
    return reserve_region_extent(backing, bytes, integer(alignment), at);
  }
  void check_region_backing(llvm::Value *offset, const Location &at) {
    auto *invalid = block("region.extent.invalid"), *unavailable = block("region.backing.unavailable");
    auto *no_space = block("region.backing.no_space"), *io_failed = block("region.backing.io_failed");
    auto *ready = block("region.backing.ready");
    auto *disposition = b_.CreateSwitch(offset, ready, 4);
    disposition->addCase(integer(COD_RUNTIME_REGION_INVALID), invalid);
    disposition->addCase(integer(COD_RUNTIME_REGION_NO_BACKING), unavailable);
    disposition->addCase(integer(COD_RUNTIME_REGION_NO_SPACE), no_space);
    disposition->addCase(integer(COD_RUNTIME_REGION_IO), io_failed);
    b_.SetInsertPoint(invalid);
    fail_path(ExceptionCategory::invalid_capacity, at);
    b_.SetInsertPoint(unavailable);
    fail_path(ExceptionCategory::out_of_memory, at);
    b_.SetInsertPoint(no_space);
    fail_path(ExceptionCategory::disk_space_exhausted, at);
    b_.SetInsertPoint(io_failed);
    fail_path(ExceptionCategory::backing_io, at);
    b_.SetInsertPoint(ready);
  }
  llvm::Value *allocate_lexical_extent(llvm::Value *owner, llvm::Value *bytes, std::uint64_t alignment,
                                      const Location &at) {
    auto allocate = runtime("cod_lang_lexical_extent_allocate", b_.getPtrTy(),
        {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()});
    auto *storage = b_.CreateCall(allocate, {owner, bytes, integer(alignment)});
    auto *ready = block("lexical.extent.ready"), *unavailable = block("lexical.extent.unavailable");
    b_.CreateCondBr(b_.CreateIsNotNull(storage), ready, unavailable);
    b_.SetInsertPoint(unavailable);
    fail_path(ExceptionCategory::out_of_memory, at);
    b_.SetInsertPoint(ready);
    return storage;
  }
  llvm::Value *lexical_span(llvm::Value *anchor) {
    return b_.CreateStructGEP(lexical_owner_layout_, anchor, 1);
  }
  llvm::Value *span_address(llvm::Value *span, llvm::Value *offset, llvm::Value *bytes) {
    auto resolve = runtime("cod_lang_lexical_span_address", b_.getPtrTy(),
        {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()});
    return b_.CreateCall(resolve, {span, offset, bytes}, "span.address");
  }
  llvm::Value *reserve_span(llvm::Value *span, llvm::Value *bytes, std::uint64_t alignment, const Location &at) {
    auto reserve = runtime("cod_lang_lexical_span_reserve", b_.getInt64Ty(),
        {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()});
    auto *offset = b_.CreateCall(reserve, {span, bytes, integer(alignment)}, "span.offset");
    auto *ready = block("span.extent.ready"), *unavailable = block("span.extent.unavailable");
    auto *valid = b_.CreateICmpULT(offset, integer(COD_RUNTIME_REGION_NO_BACKING));
    b_.CreateCondBr(valid, ready, unavailable);
    b_.SetInsertPoint(unavailable);
    fail_path(ExceptionCategory::out_of_memory, at);
    b_.SetInsertPoint(ready);
    return offset;
  }
  llvm::Value *allocate_extent(llvm::Value *capability, llvm::Value *bytes, std::uint64_t alignment, const Location &at) {
    auto *regional = b_.CreateExtractValue(capability, 0);
    auto *backing = b_.CreateExtractValue(capability, 1);
    auto *region = block("extent.region"), *lexical = block("extent.lexical"), *ready = block("extent.ready");
    b_.CreateCondBr(regional, region, lexical);
    b_.SetInsertPoint(region);
    auto *offset = reserve_region_extent(backing, bytes, alignment, at);
    auto *regional_storage = region_address(backing, offset, bytes);
    auto *regional_predecessor = b_.GetInsertBlock();
    b_.CreateBr(ready);

    b_.SetInsertPoint(lexical);
    auto *lexical_storage = allocate_lexical_extent(backing, bytes, alignment, at);
    auto *lexical_predecessor = b_.GetInsertBlock();
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *storage = b_.CreatePHI(b_.getPtrTy(), 2);
    storage->addIncoming(regional_storage, regional_predecessor);
    storage->addIncoming(lexical_storage, lexical_predecessor);
    return storage;
  }
  llvm::Value *allocate_array_extent(llvm::Value *capability, llvm::Value *bytes, uint64_t alignment,
                                      const Location &at) {
    auto *span = b_.CreateExtractValue(capability, 2);
    if (llvm::isa<llvm::ConstantPointerNull>(span)) return allocate_extent(capability, bytes, alignment, at);
    auto *direct = block("array.extent.ordinary"), *movable = block("array.extent.span"), *ready = block("array.extent.ready");
    b_.CreateCondBr(b_.CreateIsNull(span), direct, movable);
    b_.SetInsertPoint(movable);
    auto *backed = span_address(span, reserve_span(span, bytes, alignment, at), bytes);
    auto *backed_exit = b_.GetInsertBlock();
    b_.CreateBr(ready);
    b_.SetInsertPoint(direct);
    auto *ordinary = allocate_extent(capability, bytes, alignment, at);
    auto *ordinary_exit = b_.GetInsertBlock();
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *storage = b_.CreatePHI(b_.getPtrTy(), 2);
    storage->addIncoming(backed, backed_exit);
    storage->addIncoming(ordinary, ordinary_exit);
    return storage;
  }
  struct ArrayStorageLayout {
    llvm::Type *element;
    uint64_t alignment, stride, prefix, largest_count, axis_limit;
    llvm::Value *reference_owner = nullptr;
    llvm::Value *reference_stride = nullptr;
    llvm::Value *reference_count_limit = nullptr;
  };

  ArrayStorageLayout array_storage_layout(const CheckedArray &array, llvm::Value *owner, const Location &at) {
    const bool references = array.storage != PlaceKind::value;
    auto *element = references ? b_.getInt64Ty() : inline_layout(array.element);
    const auto &layout = module_.getDataLayout();
    const auto element_alignment = layout.getABITypeAlign(element);
    const auto alignment = std::max(element_alignment, layout.getABITypeAlign(array_header_)).value();
    const auto stride = layout.getTypeAllocSize(element).getFixedValue();
    const auto prefix = array_prefix(element);
    constexpr auto limit = std::uint64_t{std::numeric_limits<std::ptrdiff_t>::max()};
    if (alignment > alignof(std::max_align_t) || !stride || prefix > limit)
      implementation_gap(at, "target layout for array backing");
    ArrayStorageLayout storage{element, alignment, stride, prefix, (limit - prefix) / stride,
                               integer_limit(brand_backing(array.index), false)};
    if (references) {
      if (!owner) throw std::logic_error("reference array without its checked regional owner");
      auto *narrow = graph_is_narrow(owner);
      storage.reference_owner = owner;
      storage.reference_stride = graph_geometry(narrow, 4, 8);
      storage.reference_count_limit = graph_geometry(narrow, (limit - prefix) / 4, (limit - prefix) / 8);
    }
    return storage;
  }

  llvm::Value *array_storage_bytes(llvm::Value *count, const ArrayStorageLayout &layout) {
    auto *stride = layout.reference_stride ? layout.reference_stride : integer(layout.stride);
    return b_.CreateAdd(integer(layout.prefix), b_.CreateMul(count, stride));
  }

  llvm::Value *array_count_fits(llvm::Value *count, const ArrayStorageLayout &layout) {
    auto *physical = layout.reference_count_limit ? layout.reference_count_limit : integer(layout.largest_count);
    return b_.CreateAnd(b_.CreateICmpULE(count, physical), b_.CreateICmpULE(count, integer(layout.axis_limit)));
  }

  void initialize_array_storage(llvm::Value *storage, llvm::Value *count, const ArrayStorageLayout &layout,
                                const Type &element, const Expression &fill, llvm::Value *fill_value) {
    if (fill_value) {
      const StorageFormat fill_format{checked_.at(&fill).type};
      const bool aggregate = inline_aggregate_type(element);
      auto *ready = b_.GetInsertBlock();
      auto *data = b_.CreateGEP(b_.getInt8Ty(), storage, integer(layout.prefix));
      auto *value = layout.reference_owner || aggregate ? fill_value : fill_format.kind == Type::enumeration ? unpack(fill_value, element)
          : convert(fill_value, fill_format.type(), element);
      auto *test = block("array.fill.test"), *store = block("array.fill.store"), *complete = block("array.initialized");
      b_.CreateBr(test);
      b_.SetInsertPoint(test);
      auto *index = b_.CreatePHI(b_.getInt64Ty(), 2, "array.fill.index");
      index->addIncoming(integer(0), ready);
      b_.CreateCondBr(b_.CreateICmpULT(index, count), store, complete);
      b_.SetInsertPoint(store);
      if (layout.reference_owner) {
        auto *place = b_.CreateGEP(b_.getInt8Ty(), data, b_.CreateMul(index, layout.reference_stride));
        store_graph_edge(place, layout.reference_owner, value);
      } else {
        auto *place = b_.CreateGEP(layout.element, data, index);
        if (aggregate) b_.CreateCall(bits_transfer(element), {place, value});
        else b_.CreateStore(value, place);
      }
      auto *next = b_.CreateAdd(index, integer(1));
      index->addIncoming(next, b_.GetInsertBlock());
      b_.CreateBr(test);
      b_.SetInsertPoint(complete);
    }
    b_.CreateStore(count, b_.CreateStructGEP(array_header_, storage, 0));
    b_.CreateStore(integer(layout.prefix), b_.CreateStructGEP(array_header_, storage, 1));
  }

  void check_array_size(llvm::Value *count, llvm::Value *capability, const ArrayStorageLayout &layout,
                        const Location &at) {
    auto *fits = block("array.size.valid"), *overflow = block("array.size.overflow");
    b_.CreateCondBr(array_count_fits(count, layout), fits, overflow);
    b_.SetInsertPoint(overflow);
    auto *invalid = block("array.region.unrepresentable"), *unavailable = block("array.lexical.unrepresentable");
    b_.CreateCondBr(b_.CreateOr(b_.CreateExtractValue(capability, 0),
                                b_.CreateICmpUGT(count, integer(layout.axis_limit))), invalid, unavailable);
    b_.SetInsertPoint(invalid);
    fail_path(ExceptionCategory::invalid_capacity, at);
    b_.SetInsertPoint(unavailable);
    fail_path(ExceptionCategory::out_of_memory, at);
    b_.SetInsertPoint(fits);
  }

  llvm::Value *initialize_managed_array(const Expression &expr, const ArrayStorageLayout &layout,
                                        const Type &element, llvm::Value *capability, llvm::Value *selection,
                                        llvm::Value *requested, llvm::Value *fill_value) {
    auto *reuse = block("array.fit.hit"), *fresh = block("array.fit.miss"), *ready = block("array.fit.selected");
    b_.CreateCondBr(b_.CreateIsNotNull(selection), reuse, fresh);
    b_.SetInsertPoint(reuse);
    auto *owner = b_.CreateExtractValue(capability, 1);
    auto *hit = region_address(owner, extent_word(selection, extent_offset), extent_word(selection, extent_bytes));
    auto *fitted = extent_word(selection, extent_count);
    auto *reuse_from = b_.GetInsertBlock();
    b_.CreateBr(ready);
    b_.SetInsertPoint(fresh);
    auto *miss = allocate_extent(capability, array_storage_bytes(requested, layout), layout.alignment, expr.at);
    auto *fresh_from = b_.GetInsertBlock();
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *chosen = b_.CreatePHI(b_.getPtrTy(), 2, "array.storage");
    chosen->addIncoming(hit, reuse_from);
    chosen->addIncoming(miss, fresh_from);
    auto *count = b_.CreatePHI(b_.getInt64Ty(), 2, "array.fit.count");
    count->addIncoming(fitted, reuse_from);
    count->addIncoming(requested, fresh_from);
    initialize_array_storage(chosen, count, layout, element, *expr.children.back(), fill_value);
    return chosen;
  }

  llvm::Value *emit_managed_claim(const Expression &expr, size_t callee, llvm::Value *manager,
                                  llvm::Value *owner, llvm::Value *count) {
    const auto &instance = program_->instances.at(callee);
    if (!instance.frame.inputs.front().regional_loan_owner)
      throw std::logic_error("managed claim lacks a checked regional receiver");
    std::vector<llvm::Value *> arguments{manager};
    if (count) arguments.push_back(pack(count, Type::uint64));
    const std::array<llvm::Value *, 2> owners{owner, nullptr};
    auto *outcome = native_call(expr, methods_.at(instance.method), instance.method,
                                std::move(arguments), nullptr, owners, nullptr, nullptr, callee);
    return view_address(propagate(outcome));
  }

  llvm::Value *emit_managed_claim_dispatch(const Expression &expr, llvm::Value *manager, llvm::Value *owner,
                                           llvm::Value *tag, llvm::Value *count) {
    const auto &arms = *checked_.at(&expr).managed_claim_dispatch;
    auto *missing = block("managed.claim.missing");
    auto *done = block("managed.claim.done");
    auto *fresh = b_.GetInsertBlock();
    auto *dispatch = b_.CreateSwitch(tag, missing, arms.size() + 1);
    dispatch->addCase(b_.getInt64(0), done);
    std::vector<std::pair<llvm::Value *, llvm::BasicBlock *>> outcomes{{null_pointer(), fresh}};
    for (const auto &arm : arms) {
      auto *entry = block("managed.claim");
      dispatch->addCase(b_.getInt64(arm.discriminator), entry);
      b_.SetInsertPoint(entry);
      auto *selection = emit_managed_claim(expr, arm.callee, manager, owner, count);
      outcomes.emplace_back(selection, b_.GetInsertBlock());
      b_.CreateBr(done);
    }
    b_.SetInsertPoint(missing);
    b_.CreateUnreachable();
    b_.SetInsertPoint(done);
    auto *selection = b_.CreatePHI(b_.getPtrTy(), outcomes.size());
    for (const auto &[value, from] : outcomes) selection->addIncoming(value, from);
    return selection;
  }

  llvm::StructType *manager_selection_layout() {
    return llvm::StructType::get(context_, {b_.getInt64Ty(), b_.getInt64Ty()});
  }

  llvm::Value *emit_inherited_claim(const Expression &expr, llvm::Value *scope,
                                         llvm::Value *owner, llvm::Value *count) {
    auto *unmanaged = b_.GetInsertBlock();
    auto *managed = block("management.inherited"), *ready = block("management.selection");
    b_.CreateCondBr(b_.CreateIsNull(scope), ready, managed);
    b_.SetInsertPoint(managed);
    auto *layout = manager_selection_layout();
    auto *locator = b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(layout, scope, 0));
    auto *discriminator = b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(layout, scope, 1));
    auto *manager = b_.CreateInsertValue(empty_scalar(), locator, 0);
    auto *selection = emit_managed_claim_dispatch(expr, manager, owner, discriminator, count);
    auto *selected = b_.GetInsertBlock();
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *result = b_.CreatePHI(b_.getPtrTy(), 2);
    result->addIncoming(null_pointer(), unmanaged);
    result->addIncoming(selection, selected);
    return result;
  }

  llvm::Value *emit_array_storage(const Expression &expr, bool discard, llvm::Value *regional_owner,
                                  llvm::Value *manager = nullptr, llvm::Value *manager_owner = nullptr,
                                  llvm::Value *manager_tag = nullptr) {
    const auto &length = *expr.children.front();
    const auto &fill = *expr.children.back();
    const auto &fact = checked_.at(&expr);
    llvm::Value *current = nullptr;
    if (!manager && fact.managed_claim_dispatch) {
      auto *capability = allocation_capability(fact.extent_allocator.value());
      manager_owner = b_.CreateSelect(b_.CreateExtractValue(capability, 0),
                                      b_.CreateExtractValue(capability, 1), null_pointer());
      current = b_.CreateCall(runtime("cod_lang_region_current_manager", b_.getPtrTy(), {b_.getPtrTy()}), {manager_owner});
    }
    auto *count_value = emit_expression(length);
    if (!reachable()) return nullptr;
    const auto &array = program_->arrays.at(fact.operand_type.identity);
    const auto &element = array.element;
    const StorageFormat length_format{checked_.at(&length).type};
    auto *count = convert(count_value, length_format.type(), Type::uint64);
    llvm::Value *selection = nullptr;
    if (manager) {
      selection = emit_selected_claim(expr, manager, manager_owner, manager_tag, count);
      if (!reachable()) return nullptr;
    } else if (current) selection = emit_inherited_claim(expr, current, manager_owner, count);
    auto *capability = regional_owner ? pack_allocation_capability(true, regional_owner)
                                     : allocation_capability(fact.extent_allocator.value());
    auto *reference_owner = array.storage == PlaceKind::value ? nullptr : b_.CreateExtractValue(capability, 1);
    llvm::Value *fill_value = nullptr;
    if (fact.readiness != PayloadReadiness::raw_elements) {
      const bool aggregate = inline_aggregate_type(element);
      fill_value = reference_owner ? emit_expression(fill, Projection::target)
                                   : aggregate ? emit_aggregate_source(fill) : emit_expression(fill);
      if (!reachable()) return nullptr;
      if (reference_owner) fill_value = regional_locator(reference_owner, fill_value, 0);
      else if (aggregate && checked_.at(&fill).view) {
        // Reserving the new array can move the backing that supplied its fill.
        auto *snapshot = slot(inline_layout(element), "array.fill.snapshot");
        b_.CreateCall(bits_transfer(element), {snapshot, fill_value});
        fill_value = snapshot;
      }
    }
    const auto layout = array_storage_layout(array, reference_owner, expr.at);
    check_array_size(count, capability, layout, expr.at);
    if (selection) {
      auto *storage = initialize_managed_array(expr, layout, element, capability, selection, count, fill_value);
      return discard ? empty_scalar() : storage;
    }
    auto *bytes = array_storage_bytes(count, layout);
    llvm::Value *offset = nullptr, *storage = nullptr;
    const auto allocation = array_allocation(lexical_span_frame_, expr, fact);
    if (allocation == ArrayAllocation::span) {
      auto *span = lexical_span(b_.CreateExtractValue(capability, 1));
      offset = reserve_span(span, bytes, layout.alignment, expr.at);
      storage = span_address(span, offset, bytes);
    } else if (allocation == ArrayAllocation::callback) {
      auto *span = callback_span(expr);
      if (array.storage != PlaceKind::value || !scalar_type(element) ||
          fact.readiness != PayloadReadiness::ready)
        implementation_gap(expr.at, "this array layout in a lexical C loan's backing");
      auto *position = reserve_span(span, bytes, layout.alignment, expr.at);
      storage = span_address(span, position, bytes);
    } else if (array.storage == PlaceKind::value && scalar_type(element)) {
      storage = allocate_array_extent(capability, bytes, layout.alignment, expr.at);
    } else storage = allocate_extent(capability, bytes, layout.alignment, expr.at);
    initialize_array_storage(storage, count, layout, element, fill, fill_value);
    return discard ? empty_scalar() : offset ? offset : storage;
  }

  llvm::Value *emit_selected_claim(const Expression &expr, llvm::Value *manager, llvm::Value *owner,
                                   llvm::Value *discriminator, llvm::Value *count) {
    const auto &fact = checked_.at(&expr);
    if (fact.explicit_fresh) return null_pointer();
    if (fact.managed_claim) return emit_managed_claim(expr, *fact.managed_claim, manager, owner, count);
    return emit_managed_claim_dispatch(expr, manager, owner, discriminator, count);
  }

  template <typename Result = llvm::Value *, typename Emit>
  Result with_managed_scope(const Expression &expr, Emit emit) {
    const auto &receiver = *expr.construction_reuser;
    const auto &fact = checked_.at(&expr);
    llvm::Value *manager = nullptr, *owner = nullptr, *discriminator = nullptr;
    if (fact.explicit_fresh) {
      owner = b_.CreateExtractValue(allocation_capability(fact.extent_allocator.value()), 1);
      manager = b_.CreateInsertValue(empty_scalar(), integer(0), 0);
      discriminator = integer(0);
    } else if (checked_.at(&receiver).type.kind == Type::abstract_type) {
      auto *pair = emit_expression(receiver, Projection::slot);
      if (!reachable()) return {};
      owner = selected_owner(receiver);
      manager = b_.CreateInsertValue(empty_scalar(), load_graph_edge(pair, owner), 0);
      discriminator = b_.CreateLoad(b_.getInt64Ty(), graph_discriminator_address(pair, owner));
    } else {
      const auto selected = prepare_reference(receiver);
      if (!reachable()) return {};
      owner = selected.owner;
      manager = b_.CreateInsertValue(empty_scalar(), regional_locator(owner, selected.address), 0);
      const auto &type = checked_.at(&receiver).type;
      discriminator = integer(program_->schemas.at(type.identity).concrete_discriminator);
    }
    auto *saved = slot(manager_selection_layout(), "management.saved");
    auto install = runtime("cod_lang_region_install_manager", b_.getVoidTy(),
                         {b_.getPtrTy(), b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()});
    auto restore = runtime("cod_lang_region_restore_manager", b_.getVoidTy(), {b_.getPtrTy(), b_.getPtrTy()});
    b_.CreateCall(install, {owner, saved, b_.CreateExtractValue(manager, 0), discriminator});
    Control managing{control_, block("management.unwind")};
    control_ = &managing;
    auto result = emit(manager, owner, discriminator);
    control_ = managing.parent;
    auto *completed = reachable() ? block("management.completed") : nullptr;
    if (completed) b_.CreateBr(completed);
    b_.SetInsertPoint(managing.exit);
    b_.CreateCall(restore, {owner, saved});
    b_.CreateBr(control_->exit);
    if (!completed) return {};
    b_.SetInsertPoint(completed);
    b_.CreateCall(restore, {owner, saved});
    return result;
  }

  llvm::Value *emit_array_construction(const Expression &expr, bool discard, llvm::Value *regional_owner = nullptr) {
    if (!expr.construction_reuser || checked_.at(&expr).lexical_noreuse)
      return emit_array_storage(expr, discard, regional_owner);
    return with_managed_scope(expr, [&](auto *manager, auto *owner, auto *discriminator) {
      return emit_array_storage(expr, discard, regional_owner, manager, owner, discriminator);
    });
  }

  llvm::Value *select_fixed_managed_offset(const Expression &expr, llvm::Value *owner, llvm::Value *selection,
                                           llvm::Value *bytes, llvm::Value *alignment) {
    auto *reuse = block("fixed.fit.hit"), *fresh = block("fixed.fit.miss"), *ready = block("fixed.fit.selected");
    b_.CreateCondBr(b_.CreateIsNotNull(selection), reuse, fresh);
    b_.SetInsertPoint(reuse);
    auto *hit = extent_word(selection, extent_offset);
    auto *reuse_from = b_.GetInsertBlock();
    b_.CreateBr(ready);
    b_.SetInsertPoint(fresh);
    auto *miss = reserve_region_extent(owner, bytes, alignment, expr.at);
    auto *fresh_from = b_.GetInsertBlock();
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *offset = b_.CreatePHI(b_.getInt64Ty(), 2, "fixed.storage.offset");
    offset->addIncoming(hit, reuse_from);
    offset->addIncoming(miss, fresh_from);
    return offset;
  }

  TargetLocator fixed_reservation(const Expression &expr, llvm::Value *owner, llvm::Value *selection) {
    const auto graph = graph_target_layout(checked_.at(&expr).operand_type);
    auto *bytes = graph_size(graph, owner);
    auto *alignment = graph_alignment(graph, owner);
    auto *offset = selection ? select_fixed_managed_offset(expr, owner, selection, bytes, alignment)
                             : reserve_region_extent(owner, bytes, alignment, expr.at);
    return {owner, offset, bytes};
  }

  // Keep the manager installed across initialization. A failed claim or
  // initializer unwinds without returning a selection to the receiver.
  template <typename Result, typename Initialize>
  Result construct_regional(const Expression &expr, Initialize initialize) {
    const auto &fact = checked_.at(&expr);
    if (expr.construction_reuser)
      return with_managed_scope<Result>(expr, [&](auto *manager, auto *owner, auto *discriminator) -> Result {
        auto *selection = emit_selected_claim(expr, manager, owner, discriminator, nullptr);
        if (!reachable()) return {};
        return initialize(fixed_reservation(expr, owner, selection));
      });
    auto *owner = fact.extent_allocator ? b_.CreateExtractValue(allocation_capability(*fact.extent_allocator), 1)
                                        : selected_owner(expr);
    llvm::Value *selection = nullptr;
    if (fact.managed_claim_dispatch) {
      auto current = runtime("cod_lang_region_current_manager", b_.getPtrTy(), {b_.getPtrTy()});
      selection = emit_inherited_claim(expr, b_.CreateCall(current, {owner}), owner, nullptr);
      if (!reachable()) return {};
    }
    return initialize(fixed_reservation(expr, owner, selection));
  }

  std::optional<TargetLocator> construct_regional_scalar(const Expression &expr) {
    return construct_regional<std::optional<TargetLocator>>(expr, [&](TargetLocator target) {
      initialize_scalar(expr, target);
      return reachable() ? std::optional{target} : std::nullopt;
    });
  }

  llvm::Value *extent_word(llvm::Value *descriptor, ExtentField field) {
    return b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(raw_extent_, descriptor, field));
  }

  llvm::Value *extent_descriptor(llvm::Value *offset, llvm::Value *bytes,
                                 llvm::Value *count = nullptr, llvm::Value *before = nullptr, llvm::Value *after = nullptr) {
    auto *descriptor = slot(raw_extent_, "extent.selection");
    const std::array<llvm::Value *, 5> values{
        offset, bytes, count ? count : integer(0), before ? before : integer(0), after ? after : integer(0)};
    for (unsigned i = 0; i < values.size(); ++i)
      b_.CreateStore(values[i], b_.CreateStructGEP(raw_extent_, descriptor, i));
    return descriptor;
  }

  llvm::Value *snapshot_fitted_return(llvm::Value *descriptor) {
    if (!fitted_return_destination_) throw std::logic_error("fitted return without its caller destination");
    auto *present = b_.CreateIsNotNull(descriptor);
    auto *copy = block("fit.return.copy"), *done = block("fit.return.ready");
    b_.CreateCondBr(present, copy, done);
    b_.SetInsertPoint(copy);
    b_.CreateStore(b_.CreateLoad(raw_extent_, descriptor), fitted_return_destination_);
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
    return b_.CreateSelect(present, fitted_return_destination_, null_pointer());
  }

  llvm::Value *load_stored_extent(llvm::Value *field, llvm::Value *owner, const Type &type) {
    auto *offset = load_graph_edge(field, owner);
    auto *start = b_.GetInsertBlock();
    auto *present = block("offer.present"), *join = block("offer.selection");
    b_.CreateCondBr(b_.CreateICmpEQ(offset, integer(0)), join, present);
    b_.SetInsertPoint(present);
    llvm::Value *bytes;
    if (erased_raw_extent(type)) {
      const GraphLayout layout{stored_extent32_, stored_extent_};
      auto *length = graph_field_address(layout, field, 1, owner);
      bytes = b_.CreateLoad(b_.getInt64Ty(), length);
    } else bytes = graph_size(graph_target_layout(*type.target), owner);
    auto *descriptor = extent_descriptor(offset, bytes);
    auto *selected = b_.GetInsertBlock();
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
    auto *result = b_.CreatePHI(b_.getPtrTy(), 2);
    result->addIncoming(null_pointer(), start);
    result->addIncoming(descriptor, selected);
    return result;
  }

  llvm::Value *store_extent(llvm::Value *field, llvm::Value *owner, llvm::Value *descriptor,
                            const Type &type, bool graph_storage) {
    const bool erased = erased_raw_extent(type);
    if (!erased && !graph_storage) throw std::logic_error("stored exact raw pointer outside graph backing");
    auto *start = b_.GetInsertBlock();
    auto *present = block("offer.store.present"), *join = block("offer.store");
    b_.CreateCondBr(b_.CreateIsNull(descriptor), join, present);
    b_.SetInsertPoint(present);
    auto *target = extent_word(descriptor, extent_offset);
    if (!graph_storage) target = b_.CreateSub(target, regional_locator(owner, field));
    auto *length = erased ? b_.CreateSelect(b_.CreateICmpEQ(target, integer(0)), integer(0),
                                          extent_word(descriptor, extent_bytes)) : nullptr;
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
    auto *offset = b_.CreatePHI(b_.getInt64Ty(), 2);
    offset->addIncoming(integer(0), start);
    offset->addIncoming(target, present);
    llvm::PHINode *bytes = nullptr;
    if (erased) {
      bytes = b_.CreatePHI(b_.getInt64Ty(), 2);
      bytes->addIncoming(integer(0), start);
      bytes->addIncoming(length, present);
    }
    if (graph_storage) {
      store_graph_edge(field, owner, offset);
      if (erased) b_.CreateStore(bytes, graph_field_address({stored_extent32_, stored_extent_}, field, 1, owner));
    } else {
      b_.CreateStore(offset, b_.CreateStructGEP(stored_extent_, field, 0));
      b_.CreateStore(bytes, b_.CreateStructGEP(stored_extent_, field, 1));
    }
    return b_.CreateSelect(b_.CreateICmpEQ(offset, integer(0)), null_pointer(), descriptor);
  }

  llvm::Value *emit_erased_place(const Expression &place, const Type &type, const Location &at, bool discard = false) {
    const bool exact = type.kind == Type::raw_extent;
    llvm::Value *selection, *owner = nullptr;
    if (exact) {
      selection = emit_expression(place, discard ? ResultUse{Discard{}} : Receive{Projection::target});
    } else {
      const auto selected = prepare_reference(place);
      selection = selected.address;
      owner = selected.owner;
    }
    if (!reachable()) return nullptr;
    if (discard) return empty_scalar();
    auto *start = b_.GetInsertBlock();
    auto *present = block("erased.place.present"), *join = block("erased.place");
    b_.CreateCondBr(b_.CreateIsNull(selection), join, present);
    b_.SetInsertPoint(present);
    llvm::Value *bytes;
    if (exact) {
      bytes = extent_word(selection, extent_bytes);
    } else if (type.kind == Type::array) {
      const auto layout = array_storage_layout(program_->arrays.at(type.identity), owner, at);
      // The checked inline construction already established the valid count and extent.
      bytes = array_storage_bytes(array_length(selection), layout);
    } else if (inline_aggregate_type(type)) {
      bytes = graph_size(graph_target_layout(type), owner);
    } else {
      auto *layout = inline_layout(type);
      bytes = integer(module_.getDataLayout().getTypeAllocSize(layout).getFixedValue());
    }
    auto *offset = exact ? extent_word(selection, extent_offset) : regional_locator(owner, selection);
    auto *descriptor = extent_descriptor(offset, bytes);
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
    auto *result = b_.CreatePHI(b_.getPtrTy(), 2);
    result->addIncoming(null_pointer(), start);
    result->addIncoming(descriptor, present);
    return result;
  }

  llvm::Value *emit_extent_erasure(const Expression &expr, const CheckedOperation &fact, bool discard) {
    return emit_erased_place(*expr.children.front(), fact.operand_type, expr.at, discard);
  }

  llvm::Value *emit_extent_fit(const Expression &expr, const CheckedOperation &fact, bool discard) {
    auto *erased = emit_expression(*expr.children.front(), Projection::target);
    if (!reachable()) return nullptr;
    std::optional<ArrayStorageLayout> array;
    llvm::Value *count = nullptr;
    if (fact.operand_type.kind == Type::array) {
      const auto &length = *expr.children[1];
      auto *written = emit_expression(length);
      if (!reachable()) return nullptr;
      count = convert(written, StorageFormat{checked_.at(&length).type}.type(), Type::uint64);
      const auto &shape = program_->arrays.at(fact.operand_type.identity);
      array = array_storage_layout(shape, shape.storage == PlaceKind::value ? nullptr : selected_owner(*expr.children.front()), expr.at);
    }
    if (discard) return empty_scalar();
    auto *start = b_.GetInsertBlock(), *present = block("extent.present");
    auto *fitted = block("extent.fitted"), *join = block("extent.fit.result");
    b_.CreateCondBr(b_.CreateIsNull(erased), join, present);
    b_.SetInsertPoint(present);
    auto *offset = extent_word(erased, extent_offset);
    auto *available = extent_word(erased, extent_bytes);
    llvm::Value *alignment, *bytes;
    if (array) {
      alignment = integer(array->alignment);
      bytes = array_storage_bytes(count, *array);
    } else {
      auto *owner = inline_aggregate_type(fact.operand_type) ? selected_owner(*expr.children.front()) : nullptr;
      const auto layout = graph_target_layout(fact.operand_type);
      alignment = graph_alignment(layout, owner);
      bytes = graph_size(layout, owner);
    }
    // The regional base preserves max_align_t alignment. Compute padding
    // from the owner-relative locator without materializing the address.
    auto *padding = b_.CreateAnd(b_.CreateNeg(offset), b_.CreateSub(alignment, integer(1)));
    auto *remaining = b_.CreateSub(available, padding);
    auto *fits = b_.CreateAnd(b_.CreateICmpULE(padding, available), b_.CreateICmpULE(bytes, remaining));
    if (array) fits = b_.CreateAnd(array_count_fits(count, *array), fits);
    b_.CreateCondBr(fits, fitted, join);
    b_.SetInsertPoint(fitted);
    auto *selection = extent_descriptor(b_.CreateAdd(offset, padding), bytes, count, padding,
                                        b_.CreateSub(remaining, bytes));
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
    auto *result = b_.CreatePHI(b_.getPtrTy(), 3, "extent.result");
    result->addIncoming(null_pointer(), start);
    result->addIncoming(null_pointer(), present);
    result->addIncoming(selection, fitted);
    return result;
  }

  llvm::Value *emit_extent_member(const Expression &expr, BuiltinOperation operation, bool discard) {
    auto *selection = emit_expression(*expr.children.front(), Projection::target);
    if (!reachable()) return nullptr;
    if (discard) return empty_scalar();
    if (operation == BuiltinOperation::extent_bytes) return pack(extent_word(selection, extent_bytes), Type::uint64);
    if (operation == BuiltinOperation::extent_size) return pack(extent_word(selection, extent_count), checked_.at(&expr).type);
    auto *offset = extent_word(selection, extent_offset);
    if (operation == BuiltinOperation::extent_alignment) {
      constexpr auto guarantee = alignof(std::max_align_t);
      auto *at_base_alignment = b_.CreateICmpEQ(b_.CreateAnd(offset, integer(guarantee - 1)), integer(0));
      auto *alignment = b_.CreateSelect(at_base_alignment, integer(guarantee),
          b_.CreateAnd(offset, b_.CreateNeg(offset)));
      return pack(alignment, Type::uint64);
    }
    if (operation == BuiltinOperation::extent_prefix) {
      auto *bytes = extent_word(selection, extent_before);
      return extent_descriptor(b_.CreateSub(offset, bytes), bytes);
    }
    auto *past = b_.CreateAdd(offset, extent_word(selection, extent_bytes));
    return extent_descriptor(past, extent_word(selection, extent_after));
  }

  llvm::Value *emit_raw_layout(const Expression &expr, const CheckedOperation &fact, bool discard) {
    const bool counted = fact.builtin == BuiltinOperation::layout_array_bytes;
    const bool alignment = fact.builtin == BuiltinOperation::layout_alignment;
    const auto &receiver = counted ? *ungrouped_expression(*expr.children.front()).children.front()
                                   : *expr.children.front();
    emit_expression(receiver, Discard{});
    if (!reachable()) return nullptr;
    const auto &type = fact.operand_type;
    if (type.kind == Type::array) {
      const auto &shape = program_->arrays.at(type.identity);
      const auto layout = array_storage_layout(shape, shape.storage == PlaceKind::value ? nullptr : selected_owner(receiver), expr.at);
      if (!counted) return discard ? empty_scalar() : pack(integer(layout.alignment), Type::uint64);
      const auto &count_expression = *expr.children[1];
      auto *written = emit_expression(count_expression);
      if (!reachable()) return nullptr;
      auto *count = convert(written, checked_.at(&count_expression).type, Type::uint64);
      auto *ready = block("array.layout.ready"), *overflow = block("array.layout.overflow");
      b_.CreateCondBr(array_count_fits(count, layout), ready, overflow);
      b_.SetInsertPoint(overflow);
      fail_path(ExceptionCategory::invalid_capacity, expr.at);
      b_.SetInsertPoint(ready);
      return discard ? empty_scalar() : pack(array_storage_bytes(count, layout), Type::uint64);
    }
    if (discard) return empty_scalar();
    const auto &data = module_.getDataLayout();
    const auto measure = [&](llvm::Type *shape) -> uint64_t {
      return alignment ? data.getABITypeAlign(shape).value() : data.getTypeAllocSize(shape).getFixedValue();
    };
    if (!fact.regional_storage)
      return pack(integer(measure(inline_layout(type))), Type::uint64);
    const auto graph = graph_target_layout(type);
    auto *owner = selected_owner(receiver);
    auto *word = alignment ? graph_alignment(graph, owner) : graph_size(graph, owner);
    return pack(word, Type::uint64);
  }

  llvm::Value *emit_fitted_array_init(const Expression &expr, const CheckedOperation &fact, bool discard) {
    const auto &candidate = *expr.children.front();
    auto *selection = emit_expression(candidate, Projection::target);
    if (!reachable()) return nullptr;
    auto *owner = selected_owner(candidate);
    auto *offset = extent_word(selection, extent_offset);
    auto *bytes = extent_word(selection, extent_bytes);
    auto *count = extent_word(selection, extent_count);

    // The caller promises the written count denotes the captured shape.
    // Evaluate it normally but use the checked fit for the actual stores.
    emit_expression(*expr.children[1]);
    if (!reachable()) return nullptr;
    const auto &fill = *expr.children[2];
    const auto &array = program_->arrays.at(fact.operand_type.identity);
    const auto &element = array.element;
    llvm::Value *fill_value = nullptr;
    if (fact.readiness != PayloadReadiness::raw_elements) {
      fill_value = array.storage != PlaceKind::value ? emit_expression(fill, Projection::target)
                   : inline_aggregate_type(element) ? emit_aggregate_source(fill) : emit_expression(fill);
      if (!reachable()) return nullptr;
      if (array.storage != PlaceKind::value) fill_value = regional_locator(owner, fill_value, 0);
    }
    auto *storage = region_address(owner, offset, bytes);
    initialize_array_storage(storage, count, array_storage_layout(array, owner, expr.at), element, fill, fill_value);
    return discard ? empty_scalar() : storage;
  }

  llvm::Value *emit_fitted_scalar_init(const Expression &expr, bool read, bool discard) {
    const auto &candidate = *expr.children.front();
    auto *selection = emit_expression(candidate, Projection::target);
    if (!reachable()) return nullptr;
    auto *owner = selected_owner(candidate);
    auto *offset = extent_word(selection, extent_offset);
    auto *bytes = extent_word(selection, extent_bytes);
    const auto &input = *expr.children[1];
    auto *value = emit_expression(input);
    if (!reachable()) return nullptr;
    auto *storage = region_address(owner, offset, bytes);
    assign_place(storage, convert_result(expr, input, value), expr);
    return discard ? empty_scalar() : read ? load_place(storage, expr) : storage;
  }

  llvm::Value *emit_fitted_product_init(const Expression &expr, bool discard) {
    const auto &candidate = *expr.children.front();
    auto *selection = emit_expression(candidate, Projection::target);
    if (!reachable()) return nullptr;
    auto *owner = selected_owner(candidate);
    auto *offset = extent_word(selection, extent_offset);
    auto *bytes = extent_word(selection, extent_bytes);
    auto *storage = region_address(owner, offset, bytes);
    emit_product_initializer(expr, storage, nullptr, owner);
    if (!reachable()) return nullptr;
    return discard ? empty_scalar() : region_address(owner, offset, bytes);
  }
  llvm::Value *pack(llvm::IRBuilder<> &builder, llvm::Value *value, const Type &type) {
    if (type.kind == Type::exception) {
      auto *result = builder.CreateInsertValue(empty_scalar(), value, 2);
      return builder.CreateInsertValue(result, builder.getInt32(tag(type)), 1);
    }
    const auto backing = brand_backing(type);
    if (floating(backing)) value = builder.CreateBitCast(value, builder.getIntNTy(backing == Type::float32 ? 32 : 64));
    // StorageFormat retains the domain identity, including on a reload.
    const bool signed_byte = type == Type::int8_backing ||
        (type.kind == Type::enumeration && program_->enums.at(type.identity).backing == Type::int8_backing);
    value = signed_byte ? builder.CreateSExtOrTrunc(value, builder.getInt64Ty())
                        : builder.CreateZExtOrTrunc(value, builder.getInt64Ty());
    auto *result = builder.CreateInsertValue(empty_scalar(), value, 0);
    return builder.CreateInsertValue(result, builder.getInt32(tag(type)), 1);
  }
  llvm::Value *pack(llvm::Value *value, const Type &type) { return pack(b_, value, type); }
  llvm::Value *unpack(llvm::Value *value, const Type &type) {
    if (type.kind == Type::exception) return b_.CreateExtractValue(value, 2);
    value = b_.CreateExtractValue(value, 0);
    const auto backing = brand_backing(type);
    if (floating(backing)) {
      value = b_.CreateTruncOrBitCast(value, b_.getIntNTy(backing == Type::float32 ? 32 : 64));
      return b_.CreateBitCast(value, native_type(type));
    }
    return b_.CreateTruncOrBitCast(value, native_type(type));
  }
  // Views address the payload. Only non-primitive lexical values keep their
  // transport envelope in storage.
  llvm::Value *load_place(llvm::IRBuilder<> &builder, llvm::Value *address, StorageFormat format) {
    if (format.kind == Type::void_type) return builder.CreateLoad(scalar_, address);
    const auto type = format.type();
    return pack(builder, builder.CreateLoad(native_type(type), address), type);
  }
  void store_place(llvm::Value *address, llvm::Value *value, StorageFormat format) {
    b_.CreateStore(format.kind == Type::void_type ? value : unpack(value, format.type()), address);
  }
  void store_incoming(size_t place, llvm::Value *value) {
    store_place(storage_.at(place), value, storage_formats_.at(place));
  }
  llvm::Value *view_address(llvm::Value *value) { return b_.CreateIntToPtr(b_.CreateExtractValue(value, 0), b_.getPtrTy()); }
  llvm::Value *pack_view(llvm::Value *address, const Type &type) {
    // An untyped null and a private extent descriptor carry no value tag.
    auto *identity = b_.getInt32(type.kind == Type::null_ref || type.kind == Type::raw_extent ? 0u : tag(type));
    auto *value = b_.CreateInsertValue(empty_scalar(), b_.CreatePtrToInt(address, b_.getInt64Ty()), 0);
    return b_.CreateInsertValue(value, identity, 1);
  }
  llvm::Value *pack_view(llvm::Value *address, const Expression &expr, bool returned = false) {
    const auto &fact = checked_.at(&expr);
    return pack_view(address, returned ? fact.operand_type : fact.type);
  }
  llvm::Value *convert(llvm::Value *value, const Type &source, const Type &destination) {
    value = unpack(value, source);
    const auto from = brand_backing(source), to = brand_backing(destination);
    if (from == to || from.kind == Type::exception || supplies_enum_code(from, to)) return value;
    if (floating(from)) return b_.CreateFPExt(value, native_type(to));
    if (floating(to)) return from == Type::integer ? b_.CreateSIToFP(value, native_type(to)) : b_.CreateUIToFP(value, native_type(to));
    return b_.CreateZExt(value, native_type(to));
  }
  llvm::Value *explicit_numeric_conversion(const Expression &expr, const CheckedOperation &fact) {
    auto *value = emit_expression(*expr.children.front());
    if (!reachable()) return nullptr;
    const auto from = brand_backing(fact.operand_type), to = brand_backing(fact.type);
    if (from == Type::rune && to == Type::uint32) return value;
    if (transfers_value(from, to)) return pack(convert(value, fact.operand_type, fact.type), fact.type);
    value = unpack(value, fact.operand_type);
    auto *target = native_type(to);
    if (floating(to)) {
      if (floating(from)) return pack(b_.CreateFPTrunc(value, target), fact.type);
      return pack(from == Type::integer ? b_.CreateSIToFP(value, target) : b_.CreateUIToFP(value, target), fact.type);
    }
    const auto require_exact = [&](llvm::Value *test) {
      auto *exact = block("conversion.exact"), *inexact = block("conversion.inexact");
      b_.CreateCondBr(test, exact, inexact);
      b_.SetInsertPoint(inexact);
      fail_path(ExceptionCategory::inexact, expr.at);
      b_.SetInsertPoint(exact);
    };
    const bool signed_target = to == Type::integer;
    const auto limit_bits = llvm::cast<llvm::IntegerType>(target)->getBitWidth() - signed_target;
    if (floating(from)) {
      auto *source = native_type(from);
      const auto power = "0x1p+" + std::to_string(limit_bits);
      auto *minimum = llvm::ConstantFP::get(source, signed_target ? "-" + power : "0.0");
      auto *upper = llvm::ConstantFP::get(source, power);
      // Conversion is defined only on the half-open integer range. An
      // ordered test also excludes NaNs and infinities before FPToInt.
      require_exact(b_.CreateAnd(b_.CreateFCmpOGE(value, minimum), b_.CreateFCmpOLT(value, upper)));
      auto *result = signed_target ? b_.CreateFPToSI(value, target) : b_.CreateFPToUI(value, target);
      auto *round_trip = signed_target ? b_.CreateSIToFP(result, source) : b_.CreateUIToFP(result, source);
      require_exact(b_.CreateFCmpOEQ(value, round_trip));
      return pack(result, fact.type);
    }
    auto *wide = b_.getInt128Ty();
    const auto magnitude = llvm::APInt::getOneBitSet(128, limit_bits);
    auto *minimum = llvm::ConstantInt::get(wide, signed_target ? -magnitude : llvm::APInt(128, 0));
    auto *upper = llvm::ConstantInt::get(wide, magnitude);
    auto *extended = b_.CreateIntCast(value, wide, from == Type::integer);
    require_exact(b_.CreateAnd(b_.CreateICmpSGE(extended, minimum), b_.CreateICmpSLT(extended, upper)));
    return pack(b_.CreateIntCast(extended, target, signed_target), fact.type);
  }
  llvm::Value *emit_scalar_literal(std::uint64_t bits, const Type &destination) {
    auto *type = native_type(destination);
    const auto backing = brand_backing(destination);
    if (floating(backing)) {
      const auto &semantics = backing == Type::float32 ? llvm::APFloat::IEEEsingle() : llvm::APFloat::IEEEdouble();
      const auto width = backing == Type::float32 ? 32 : 64;
      return pack(llvm::ConstantFP::get(context_, llvm::APFloat(semantics, llvm::APInt(width, bits))), destination);
    }
    return pack(llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(type), bits), destination);
  }
  llvm::GlobalVariable *static_text_literal(const Expression &expr) {
    auto [literal, first] = text_literals_.try_emplace(&expr);
    if (first) {
      auto *bytes = llvm::ConstantDataArray::getString(context_, expr.text);
      auto *text = llvm::ConstantStruct::getAnon({integer(expr.text.size()), bytes});
      literal->second = new llvm::GlobalVariable(module_, text->getType(), true, llvm::GlobalValue::PrivateLinkage,
                                                 text, "text.literal");
    }
    return literal->second;
  }
  llvm::GlobalVariable *static_array_literal(const Expression &expr, const CheckedOperation &fact) {
    const auto &type = fact.type;
    const auto elements = std::span(expr.children).subspan(expr.kind == Expression::Kind::index ? 1 : 0);
    const auto &element = program_->arrays.at(type.identity).element;
    std::vector<llvm::Constant *> contents;
    contents.reserve(fact.rune_elements ? fact.rune_elements->size() : elements.size());
    if (fact.rune_elements) {
      for (const auto scalar : *fact.rune_elements) contents.push_back(b_.getInt32(scalar));
    } else for (const auto &source : elements) {
      if (text_type(element)) {
        const auto &written = ungrouped_expression(*source);
        const auto &text = written.kind == Expression::Kind::typed_expression
            ? ungrouped_expression(*written.children.front()) : written;
        contents.push_back(static_text_literal(text));
      } else {
        auto *value = emit_expression(*source);
        contents.push_back(llvm::cast<llvm::Constant>(convert(value, checked_.at(source.get()).type, element)));
      }
    }
    auto *element_layout = text_type(element) ? b_.getPtrTy() : native_type(element);
    auto *payload = llvm::ConstantArray::get(llvm::ArrayType::get(element_layout, contents.size()), contents);
    auto *header = llvm::ConstantStruct::get(array_header_,
        {integer(contents.size()), integer(array_prefix(element_layout))});
    auto *value = llvm::ConstantStruct::getAnon({header, payload});
    return new llvm::GlobalVariable(module_, value->getType(), true, llvm::GlobalValue::PrivateLinkage,
                                    value, "array.literal");
  }
  llvm::FunctionCallee runtime(const std::string &name, llvm::Type *result, std::vector<llvm::Type *> arguments) {
    return module_.getOrInsertFunction(name, llvm::FunctionType::get(result, arguments, false));
  }
  std::uint64_t site(const Location &at, std::optional<NamedExceptionSite> nominal = {}) {
    sites_.push_back({at, nominal});
    return sites_.size();
  }
  llvm::Value *take_pointer(llvm::IRBuilder<> &builder, llvm::Value *place) {
    auto *owner = builder.CreateLoad(builder.getPtrTy(), place);
    builder.CreateStore(null_pointer(), place);
    return owner;
  }
  void release_failure_owner(llvm::IRBuilder<> &builder, llvm::Value *owner) {
    if (owner) builder.CreateCall(runtime("cod_lang_release_exception_region", builder.getVoidTy(), {builder.getPtrTy()}), {owner});
  }
  void release_result_owner(llvm::Value *owner, bool region) {
    if (!owner) return;
    if (region)
      b_.CreateCall(runtime("cod_lang_region_release", b_.getVoidTy(), {b_.getPtrTy()}), {owner});
    else release_failure_owner(b_, owner);
  }
  void release_result_owner(llvm::Value *owner) {
    release_result_owner(owner, result_mode_ == ResultMode::owned_region);
  }
  llvm::Value *exception_storage(llvm::Value *owner) {
    return b_.CreateCall(runtime("cod_lang_exception_storage", b_.getPtrTy(), {b_.getPtrTy()}), {owner});
  }
  llvm::StructType *exception_layout(size_t category) {
    auto *payload = standard_wrapper(category)
        ? llvm::StructType::get(context_) : regional_product_layout(*program_->exception_types.at(category).schema);
    return llvm::StructType::get(context_, {exception_header_, payload});
  }
  llvm::Value *failure_owner(llvm::Value *outcome) {
    return b_.CreateExtractValue(outcome, {failure_location_field(), 0});
  }
  llvm::Value *failure_object(llvm::Value *outcome) {
    return b_.CreateExtractValue(outcome, {failure_location_field(), 1});
  }
  llvm::Value *exception_object_offset(size_t holder) {
    return b_.CreateExtractValue(unpack(load(storage_.at(holder)), program_->exception_type(0)), exception_object);
  }
  llvm::Value *is_standard_wrapper(llvm::IRBuilder<> &builder, llvm::Value *category) {
    return builder.CreateOr(
        builder.CreateICmpEQ(category, integer(exception_id(ExceptionCategory::rethrown_exception))),
        builder.CreateICmpEQ(category, integer(exception_id(ExceptionCategory::rethrown_error))));
  }
  llvm::Value *select_exception_tip(llvm::Value *value, llvm::Value *owner, std::optional<size_t> context) {
    if (!transparent_wrappers_ || !context || !owner) return value;
    const auto &caught = caught_exceptions_.at(*context);
    auto *matched = b_.CreateExtractValue(caught.matched, exception_object);
    auto *object = b_.CreateExtractValue(value, exception_object);
    auto *same = b_.CreateAnd(b_.CreateIsNotNull(owner),
        b_.CreateAnd(b_.CreateICmpEQ(owner, caught.owner), b_.CreateICmpEQ(object, matched)));
    return b_.CreateSelect(same, caught.tip, value);
  }
  llvm::Value *unwrap_exception(llvm::Value *tip, llvm::Value *owner) {
    if (!transparent_wrappers_) return tip;
    auto *walker = module_.getFunction("cod.exception.unwrap");
    if (!walker) {
      auto *signature = llvm::FunctionType::get(exception_, {exception_, b_.getPtrTy()}, false);
      walker = llvm::Function::Create(signature, llvm::GlobalValue::InternalLinkage, "cod.exception.unwrap", module_);
      auto *entry = llvm::BasicBlock::Create(context_, "entry", walker);
      auto *begin = llvm::BasicBlock::Create(context_, "begin", walker);
      auto *follow = llvm::BasicBlock::Create(context_, "follow", walker);
      auto *done = llvm::BasicBlock::Create(context_, "done", walker);
      llvm::IRBuilder<> body(entry);
      auto *incoming = walker->getArg(0);
      body.CreateCondBr(is_standard_wrapper(body, body.CreateExtractValue(incoming, exception_category)), begin, done);
      body.SetInsertPoint(begin);
      auto *storage = body.CreateCall(runtime("cod_lang_exception_storage", body.getPtrTy(), {body.getPtrTy()}),
                                     {walker->getArg(1)});
      auto address = runtime("cod_lang_region_address", body.getPtrTy(),
          {body.getPtrTy(), body.getInt64Ty(), body.getInt64Ty()});
      auto *size = llvm::ConstantExpr::getSizeOf(exception_header_);
      auto *initial = body.CreateCall(address, {storage, body.CreateExtractValue(incoming, exception_object), size});
      body.CreateBr(follow);
      body.SetInsertPoint(follow);
      auto *header = body.CreatePHI(body.getPtrTy(), 2);
      header->addIncoming(initial, begin);
      auto *link = body.CreateLoad(body.getInt64Ty(), body.CreateStructGEP(exception_header_, header, 2));
      auto *next = body.CreateSub(link, integer(1));
      auto *target = body.CreateCall(address, {storage, next, size});
      auto *category = body.CreateLoad(body.getInt64Ty(), body.CreateStructGEP(exception_header_, target, 0));
      auto *site = body.CreateLoad(body.getInt64Ty(), body.CreateStructGEP(exception_header_, target, 1));
      auto *matched = body.CreateInsertValue(llvm::Constant::getNullValue(exception_), category, exception_category);
      matched = body.CreateInsertValue(matched, site, exception_site);
      matched = body.CreateInsertValue(matched, next, exception_object);
      header->addIncoming(target, follow);
      body.CreateCondBr(is_standard_wrapper(body, category), follow, done);
      body.SetInsertPoint(done);
      auto *result = body.CreatePHI(exception_, 2);
      result->addIncoming(incoming, entry);
      result->addIncoming(matched, follow);
      body.CreateRet(result);
    }
    return b_.CreateCall(walker, {tip, owner});
  }
  struct ExceptionLink {
    llvm::Value *storage, *target;
  };
  ExceptionLink materialized_exception_object(const Expression &source) {
    const auto &fact = checked_.at(&source);
    if (fact.exception_owner) {
      const auto holder = *fact.exception_owner;
      auto *storage = exception_storage(load(exception_holder_slots_.at(holder)));
      auto *layout = exception_layout(fact.type.identity);
      return {storage, region_address(storage, exception_object_offset(holder), llvm::ConstantExpr::getSizeOf(layout))};
    }
    auto *address = emit_expression(source, Projection::target);
    if (!reachable()) return {};
    return {selected_owner(source), address};
  }
  llvm::Value *next_exception_link(llvm::Value *storage, llvm::Value *header) {
    auto *next = b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(exception_header_, header, 2));
    // An absent link maps to an out-of-range offset and the address accessor returns null.
    return region_address(storage, b_.CreateSub(next, integer(1)), llvm::ConstantExpr::getSizeOf(exception_header_));
  }
  ExceptionLink first_exception_link(size_t holder, llvm::Value *value) {
    if (!owned_failures_) return {null_pointer(), null_pointer()};
    auto *category = b_.CreateExtractValue(value, exception_category);
    auto *layout = b_.CreateICmpUGE(category, integer(exception_categories.size()));
    if (transparent_wrappers_) layout = b_.CreateOr(layout, is_standard_wrapper(b_, category));
    auto *origin = b_.GetInsertBlock(), *record = block("exception.record"), *join = block("exception.first.cause");
    b_.CreateCondBr(layout, record, join);
    b_.SetInsertPoint(record);
    auto *storage = exception_storage(load(exception_holder_slots_.at(holder)));
    auto *offset = b_.CreateExtractValue(value, exception_object);
    auto *header = region_address(storage, offset, llvm::ConstantExpr::getSizeOf(exception_header_));
    auto *target = next_exception_link(storage, header);
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
    auto *selected_storage = b_.CreatePHI(b_.getPtrTy(), 2);
    selected_storage->addIncoming(null_pointer(), origin);
    selected_storage->addIncoming(storage, record);
    auto *selected_target = b_.CreatePHI(b_.getPtrTy(), 2);
    selected_target->addIncoming(null_pointer(), origin);
    selected_target->addIncoming(target, record);
    return {selected_storage, selected_target};
  }
  llvm::Value *read_exception(const Expression &expr, const CheckedOperation::ExceptionRead &read, bool discard) {
    using Read = CheckedOperation::ExceptionRead;
    const unsigned field = read.part == Read::category ? 0 : 1;
    ExceptionLink first;
    if (const auto *borrowed = std::get_if<const Expression *>(&read.origin)) {
      const auto object = materialized_exception_object(**borrowed);
      if (!reachable()) return nullptr;
      if (!read.last_link) {
        if (discard) return empty_scalar();
        return pack(b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(exception_header_, object.target, field)), Type::uint64);
      }
      first = {object.storage, next_exception_link(object.storage, object.target)};
    } else {
      const auto holder = std::get<size_t>(read.origin);
      if (!read.last_link) {
        if (discard) return empty_scalar();
        if (read.part == Read::view) return storage_.at(holder);
        if (read.part == Read::is_null || read.part == Read::is_present)
          return pack(b_.getInt1(read.part == Read::is_present), Type::boolean);
      }
      auto *value = read.tip ? caught_exceptions_.at(holder).tip
                             : unpack(load(storage_.at(holder)), program_->exception_type(0));
      if (!read.last_link) return pack(b_.CreateExtractValue(value, field), Type::uint64);
      first = first_exception_link(holder, value);
    }
    auto [storage, target] = first;
    // The first link is handled above. Each later link dereferences the preceding, nullable target.
    std::vector<const Expression *> through;
    for (auto *link = read.last_link; ; ) {
      const auto &parent = ungrouped_expression(*link->children.front());
      if (parent.kind != Expression::Kind::field || parent.text != "cause") break;
      through.push_back(link);
      link = &parent;
    }
    for (auto link = through.rbegin(); link != through.rend(); ++link)
      target = next_exception_link(storage, checked_address(target, true, (*link)->at));
    if (read.part == Read::view) return discard ? empty_scalar() : target;
    if (read.part == Read::is_null || read.part == Read::is_present) {
      if (discard) return empty_scalar();
      return pack(read.part == Read::is_null ? b_.CreateIsNull(target) : b_.CreateIsNotNull(target), Type::boolean);
    }
    target = checked_address(target, true, expr.at);
    if (discard) return empty_scalar();
    return pack(b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(exception_header_, target, field)), Type::uint64);
  }
  llvm::StructType *exception_input_layout() {
    return llvm::StructType::get(context_, {b_.getPtrTy(), b_.getPtrTy()});
  }
  void clear_failure_owner() {
    if (owned_failures_) release_failure_owner(b_, take_pointer(b_, completion_.failure_owner));
  }
  llvm::Value *here_payload_slot(llvm::IRBuilder<> &builder, llvm::Value *transfer) {
    return builder.CreateStructGEP(here_transfer_, transfer, 1);
  }
  llvm::Value *here_bits(llvm::Value *transfer) {
    return b_.CreateStructGEP(here_transfer_, transfer, transfer_bits_.value());
  }
  llvm::Value *snapshot_return_bits(const Type &type, llvm::Value *source) {
    // The selected return can remain live while another return is prepared.
    auto *snapshot = b_.CreateAlloca(inline_layout(type), nullptr, "aggregate.pending.return");
    b_.CreateCall(bits_transfer(type), {snapshot, source});
    return pack_address(snapshot);
  }
  llvm::Value *transfer_failure_slot(llvm::IRBuilder<> &builder, llvm::Value *transfer) {
    return builder.CreateStructGEP(exception_location_,
        builder.CreateStructGEP(outcome_, here_payload_slot(builder, transfer), failure_location_field()), 0);
  }
  llvm::Value *here_result_field(llvm::IRBuilder<> &builder, llvm::Value *transfer, HereResultField field) {
    return builder.CreateStructGEP(here_transfer_, transfer, transfer_result_.value() + field);
  }
  void retire_transfer_payload(llvm::IRBuilder<> &builder, llvm::Value *transfer) {
    if (owned_failures_) release_failure_owner(builder, take_pointer(builder, transfer_failure_slot(builder, transfer)));
    if (!transfer_result_) return;
    const auto name = "cod.here.release.result";
    auto *function = module_.getFunction(name);
    if (!function) {
      auto *ptr = builder.getPtrTy();
      function = llvm::Function::Create(llvm::FunctionType::get(builder.getVoidTy(), {ptr}, false),
          llvm::GlobalValue::InternalLinkage, name, module_);
      llvm::IRBuilder<> body(llvm::BasicBlock::Create(context_, "entry", function));
      auto *node = function->getArg(0);
      auto *owner = take_pointer(body, here_result_field(body, node, result_custody_owner));
      auto *drop = llvm::BasicBlock::Create(context_, "dispose", function);
      auto *region = llvm::BasicBlock::Create(context_, "region", function);
      auto *exception = llvm::BasicBlock::Create(context_, "exception", function);
      auto *done = llvm::BasicBlock::Create(context_, "done", function);
      body.CreateCondBr(body.CreateIsNull(owner), done, drop);
      body.SetInsertPoint(drop);
      auto *kind = body.CreateLoad(body.getInt1Ty(), here_result_field(body, node, result_custody_is_region));
      body.CreateCondBr(kind, region, exception);
      body.SetInsertPoint(region);
      body.CreateCall(runtime("cod_lang_region_release", body.getVoidTy(), {ptr}), {owner});
      body.CreateBr(done);
      body.SetInsertPoint(exception);
      release_failure_owner(body, owner);
      body.CreateBr(done);
      body.SetInsertPoint(done);
      body.CreateRetVoid();
    }
    builder.CreateCall(function, {transfer});
  }
  void relink_here_transfer(llvm::IRBuilder<> &body, llvm::Value *from, llvm::Value *into,
                            unsigned backlink, unsigned following) {
    auto *function = body.GetInsertBlock()->getParent();
    auto *ptr = body.getPtrTy();
    auto *link = take_pointer(body, body.CreateStructGEP(here_transfer_, from, backlink));
    auto *replace = llvm::BasicBlock::Create(context_, "replace.link", function);
    auto *relink = llvm::BasicBlock::Create(context_, "relink.next", function);
    auto *done = llvm::BasicBlock::Create(context_, "link.complete", function);
    body.CreateCondBr(body.CreateIsNull(link), done, replace);
    body.SetInsertPoint(replace);
    auto *next = body.CreateLoad(ptr, body.CreateStructGEP(here_transfer_, from, following));
    body.CreateStore(into ? into : next, link);
    body.CreateCondBr(body.CreateIsNull(next), done, relink);
    body.SetInsertPoint(relink);
    auto *next_link = into ? body.CreateStructGEP(here_transfer_, into, following) : link;
    body.CreateStore(next_link, body.CreateStructGEP(here_transfer_, next, backlink));
    body.CreateBr(done);
    body.SetInsertPoint(done);
  }
  void unlink_here_transfer(llvm::IRBuilder<> &builder, llvm::Value *transfer) {
    if (!supplier_return_layout_) return;
    const auto name = "cod.here.unlink.transfer";
    auto *function = module_.getFunction(name);
    if (!function) {
      auto *ptr = b_.getPtrTy();
      function = llvm::Function::Create(llvm::FunctionType::get(b_.getVoidTy(), {ptr}, false),
          llvm::GlobalValue::InternalLinkage, name, module_);
      llvm::IRBuilder<> body(llvm::BasicBlock::Create(context_, "entry", function));
      auto *node = function->getArg(0);
      relink_here_transfer(body, node, nullptr, transfer_link, transfer_next);
      relink_here_transfer(body, node, nullptr, transfer_active_link, transfer_active_next);
      body.CreateRetVoid();
    }
    builder.CreateCall(function, {transfer});
  }
  void link_here_transfer(llvm::IRBuilder<> &body, llvm::Value *transfer, llvm::Value *head,
                          unsigned backlink, unsigned following) {
    auto *function = body.GetInsertBlock()->getParent();
    auto *next_link = body.CreateStructGEP(here_transfer_, transfer, following);
    auto *previous = body.CreateLoad(body.getPtrTy(), head);
    body.CreateStore(previous, next_link);
    body.CreateStore(head, body.CreateStructGEP(here_transfer_, transfer, backlink));
    body.CreateStore(transfer, head);
    auto *relink = llvm::BasicBlock::Create(context_, "relink.previous", function);
    auto *done = llvm::BasicBlock::Create(context_, "link.published", function);
    body.CreateCondBr(body.CreateIsNotNull(previous), relink, done);
    body.SetInsertPoint(relink);
    body.CreateStore(next_link, body.CreateStructGEP(here_transfer_, previous, backlink));
    body.CreateBr(done);
    body.SetInsertPoint(done);
  }
  llvm::Value *here_active_slot(llvm::IRBuilder<> &body, llvm::StructType *activation, llvm::Value *origin) {
    return body.CreateStructGEP(activation, origin, activation->getNumElements() - 1);
  }
  void publish_here_transfer(llvm::IRBuilder<> &body, llvm::StructType *activation, llvm::Value *transfer,
                             bool returns) {
    if (!supplier_return_layout_) return;
    auto *function = body.GetInsertBlock()->getParent();
    auto *supplier = body.CreateLoad(body.getPtrTy(), body.CreateStructGEP(here_transfer_, transfer, transfer_supplier));
    auto *publish = llvm::BasicBlock::Create(context_, "here.transfer.pending", function);
    auto *done = llvm::BasicBlock::Create(context_, "here.transfer.published", function);
    body.CreateCondBr(body.CreateIsNotNull(supplier), publish, done);
    body.SetInsertPoint(publish);
    // A newer occurrence from this descriptor can hide a suspended
    // supplier return. Keep the older record available if cleanup cancels it.
    auto *active = here_active_slot(body, activation, transfer);
    body.CreateStore(active, body.CreateStructGEP(here_transfer_, transfer, transfer_active));
    link_here_transfer(body, transfer, active, transfer_active_link, transfer_active_next);
    if (returns) {
      auto *pending = body.CreateStructGEP(supplier_return_layout_, supplier, supplier_pending);
      link_here_transfer(body, transfer, pending, transfer_link, transfer_next);
    }
    body.CreateBr(done);
    body.SetInsertPoint(done);
  }
  void discard_transfer(llvm::Value *transfer, llvm::Value *retained) {
    if (!owned_failures_ && !supplier_return_layout_ && !transfer_result_) return;
    auto *release = block("here.release.transfer"), *done = block("here.transfer.released");
    b_.CreateCondBr(b_.CreateAnd(b_.CreateIsNotNull(transfer), b_.CreateICmpNE(transfer, retained)), release, done);
    b_.SetInsertPoint(release);
    unlink_here_transfer(b_, transfer);
    retire_transfer_payload(b_, transfer);
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
  }
  llvm::Value *outcome(llvm::Value *value, llvm::Value *category, llvm::Value *where, llvm::Value *fatal,
      llvm::Value *requested = nullptr, llvm::Value *available = nullptr, llvm::Value *cause = nullptr,
      llvm::Value *transfer = nullptr, llvm::Value *owner = nullptr, llvm::Value *resumes_case = nullptr,
      llvm::Value *object = nullptr, llvm::Value *bounds = nullptr) {
    llvm::Value *result = llvm::UndefValue::get(outcome_);
    result = b_.CreateInsertValue(result, value, 0);
    result = b_.CreateInsertValue(result, category, 1);
    result = b_.CreateInsertValue(result, where, 2);
    result = b_.CreateInsertValue(result, fatal, 3);
    result = b_.CreateInsertValue(result, requested ? requested : integer(0), 4);
    result = b_.CreateInsertValue(result, available ? available : integer(0), 5);
    result = b_.CreateInsertValue(result, cause ? cause : integer(0), 6);
    if (protected_outcomes_) result = b_.CreateInsertValue(result, transfer ? transfer : null_pointer(), 7);
    if (owned_failures_) {
      result = b_.CreateInsertValue(result, owner ? owner : null_pointer(), {failure_location_field(), 0});
      result = b_.CreateInsertValue(result, object ? object : integer(0), {failure_location_field(), 1});
    }
    if (case_scope_outcomes_) result = b_.CreateInsertValue(result, resumes_case ? resumes_case : b_.getFalse(), case_scan_field());
    if (program_->range_failures)
      result = b_.CreateInsertValue(result, bounds ? bounds : llvm::Constant::getNullValue(bounds_range_), bounds_range_field());
    return result;
  }
  llvm::Value *failed(llvm::IRBuilder<> &builder, llvm::Value *result) {
    return builder.CreateOr(builder.CreateICmpNE(builder.CreateExtractValue(result, 1), integer(0)),
        builder.CreateICmpNE(builder.CreateExtractValue(result, 3), null_pointer()));
  }
  llvm::Value *failed(llvm::Value *result) { return failed(b_, result); }
  llvm::Value *abrupt_outcome(llvm::IRBuilder<> &builder, llvm::Value *result) {
    auto *failure = failed(builder, result);
    return protected_outcomes_ ? builder.CreateOr(failure, builder.CreateIsNotNull(builder.CreateExtractValue(result, 7)))
                               : failure;
  }
  llvm::Value *abrupt_outcome(llvm::Value *result) { return abrupt_outcome(b_, result); }
  void move_here_transfer(llvm::Value *source, llvm::Value *destination) {
    const auto name = "cod.here.move.transfer";
    auto *function = module_.getFunction(name);
    if (!function) {
      auto *ptr = b_.getPtrTy();
      function = llvm::Function::Create(llvm::FunctionType::get(b_.getVoidTy(), {ptr, ptr}, false),
          llvm::GlobalValue::InternalLinkage, name, module_);
      llvm::IRBuilder<> body(llvm::BasicBlock::Create(context_, "entry", function));
      auto *from = function->getArg(0);
      auto *into = function->getArg(1);
      body.CreateStore(body.CreateLoad(here_transfer_, from), into);
      if (owned_failures_) body.CreateStore(null_pointer(), transfer_failure_slot(body, from));
      if (transfer_result_) body.CreateStore(null_pointer(), here_result_field(body, from, result_custody_owner));
      if (supplier_return_layout_) {
        relink_here_transfer(body, from, into, transfer_link, transfer_next);
        relink_here_transfer(body, from, into, transfer_active_link, transfer_active_next);
      }
      body.CreateRetVoid();
    }
    b_.CreateCall(function, {source, destination});
  }
  struct SuspendedTransfer {
    llvm::Value *destination = nullptr;
    llvm::Value *saved = nullptr;
  };
  SuspendedTransfer suspend_transfer(llvm::Value *origin) {
    if (!protected_outcomes_) return {};
    // A receiver can invoke the same descriptor while unwinding. The
    // suspended occurrence belongs to this cleanup activation until it ends.
    auto *saved = slot(here_transfer_, "here.suspended");
    auto *present = b_.CreateIsNotNull(origin);
    auto *suspend = block("here.suspend"), *done = block("here.suspended");
    b_.CreateCondBr(present, suspend, done);
    b_.SetInsertPoint(suspend);
    move_here_transfer(origin, saved);
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
    return {origin, b_.CreateSelect(present, saved, null_pointer())};
  }
  void finish_suspended_transfer(const SuspendedTransfer &outer, llvm::Value *cancel = nullptr) {
    if (!protected_outcomes_) return;
    auto *inner = load(completion_.transfer);
    auto *kind = load(completion_.kind);
    llvm::Value *resume = b_.CreateAnd(b_.CreateIsNotNull(outer.saved), b_.CreateIsNull(inner));
    if (cancel) resume = b_.CreateAnd(resume, b_.CreateNot(cancel));
    if (here_destination_) {
      // An explicit continue in the group's own cleanup completes that
      // invocation before its earlier transfer has left the group.
      auto *local_feedback = b_.CreateAnd(b_.CreateICmpEQ(kind, b_.getInt8(1)),
                                         b_.CreateICmpEQ(outer.destination, here_destination_));
      resume = b_.CreateAnd(resume, b_.CreateNot(local_feedback));
    }
    auto *restore = block("here.resume"), *retire = block("here.retire.suspended"), *done = block("here.resolved");
    b_.CreateCondBr(resume, restore, retire);
    b_.SetInsertPoint(restore);
    move_here_transfer(outer.saved, outer.destination);
    b_.CreateBr(done);
    b_.SetInsertPoint(retire);
    discard_transfer(outer.saved, null_pointer());
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
    auto *pending = b_.CreateSelect(resume, outer.destination, inner);
    b_.CreateStore(pending, completion_.transfer);
    auto *leaves = b_.CreateAnd(b_.CreateIsNotNull(pending), b_.CreateICmpNE(kind, b_.getInt8(2)));
    if (completion_.result_owner) {
      auto *owner = load(completion_.result_owner);
      b_.CreateStore(b_.CreateSelect(leaves, null_pointer(), owner), completion_.result_owner);
      release_result_owner(b_.CreateSelect(leaves, owner, null_pointer()));
    }
    b_.CreateStore(b_.CreateSelect(leaves, b_.getInt8(3), kind), completion_.kind);
  }
  void save_abrupt(llvm::Value *result) {
    if (owned_failures_) {
      clear_failure_owner();
      b_.CreateStore(failure_owner(result), completion_.failure_owner);
      b_.CreateStore(failure_object(result), completion_.failure_object);
    }
    b_.CreateStore(b_.CreateExtractValue(result, 1), completion_.category);
    b_.CreateStore(b_.CreateExtractValue(result, 2), completion_.site);
    b_.CreateStore(b_.CreateExtractValue(result, 3), completion_.fatal);
    b_.CreateStore(b_.CreateExtractValue(result, 4), completion_.requested);
    b_.CreateStore(b_.CreateExtractValue(result, 5), completion_.available);
    b_.CreateStore(b_.CreateExtractValue(result, 6), completion_.cause);
    if (completion_.bounds)
      b_.CreateStore(b_.CreateExtractValue(result, bounds_range_field()), completion_.bounds);
    if (protected_outcomes_) {
      auto *incoming = b_.CreateExtractValue(result, 7);
      auto *previous = load(completion_.transfer);
      auto *retained = b_.CreateSelect(b_.CreateIsNotNull(incoming), incoming, previous);
      discard_transfer(previous, retained);
      b_.CreateStore(retained, completion_.transfer);
      b_.CreateStore(b_.CreateSelect(failed(result), b_.getInt8(2), b_.getInt8(3)), completion_.kind);
    } else b_.CreateStore(b_.getInt8(2), completion_.kind);
  }
  void save_local_completion(llvm::Value *value, unsigned kind, bool returned) {
    b_.CreateStore(value, completion_.value);
    clear_failure_owner();
    b_.CreateStore(integer(0), completion_.category);
    b_.CreateStore(null_pointer(), completion_.fatal);
    b_.CreateStore(b_.getInt1(returned), completion_.has_return);
    b_.CreateStore(b_.getInt8(kind), completion_.kind);
  }
  void save_return(llvm::Value *value) {
    save_local_completion(value, 1, !here_destination_);
  }
  void fail_path(ExceptionCategory category, const Location &at, llvm::Value *fatal = nullptr) {
    save_abrupt(outcome(empty_scalar(), integer(exception_id(category)), integer(site(at)), fatal ? fatal : null_pointer()));
    b_.CreateBr(control_->exit);
  }
  llvm::Value *active_exception() {
    llvm::Value *value = llvm::UndefValue::get(exception_);
    unsigned index = 0;
    for (auto *place : {completion_.category, completion_.site, completion_.requested, completion_.available, completion_.cause})
      value = b_.CreateInsertValue(value, load(place), index++);
    value = b_.CreateInsertValue(value, owned_failures_ ? load(completion_.failure_object) : integer(0), exception_object);
    if (completion_.bounds) value = b_.CreateInsertValue(value, load(completion_.bounds), exception_range);
    return value;
  }
  void raise_exception(llvm::Value *value, llvm::Value *owner = nullptr) {
    save_abrupt(outcome(empty_scalar(), b_.CreateExtractValue(value, exception_category),
        b_.CreateExtractValue(value, exception_site), null_pointer(), b_.CreateExtractValue(value, exception_requested),
        b_.CreateExtractValue(value, exception_available), b_.CreateExtractValue(value, exception_history),
        nullptr, owner, nullptr, b_.CreateExtractValue(value, exception_object),
        completion_.bounds ? b_.CreateExtractValue(value, exception_range) : nullptr));
    b_.CreateBr(control_->exit);
  }
  struct OwnedException {
    llvm::Value *value{}, *owner{};
  };
  struct PreparedExceptionCause {
    llvm::Value *owner, *value;
    llvm::AllocaInst *holder = nullptr;
  };
  PreparedExceptionCause named_exception_cause(size_t source, std::optional<size_t> context) {
    auto *holder = exception_holder_slots_.at(source);
    auto *owner = load(holder);
    auto *value = unpack(load(storage_.at(source)), program_->exception_type(0));
    return {owner, select_exception_tip(value, owner, context), holder};
  }
  PreparedExceptionCause prepare_exception_cause(const Expression &written, std::optional<size_t> context) {
    const auto &source = ungrouped_expression(written);
    if (const auto named = checked_.at(&source).exception_owner)
      return named_exception_cause(*named, context);
    const auto temporary = emit_exception_source(source);
    if (!reachable()) return {};
    auto *value = unpack(temporary.value, program_->exception_type(0));
    return {temporary.owner, select_exception_tip(value, temporary.owner, context)};
  }
  template <typename Initialize>
  OwnedException initialize_exception(const Location &at, llvm::StructType *layout, llvm::Value *category,
                                      std::uint64_t origin, const Initialize &emit_fields, llvm::Value *capacity,
                                      std::optional<PreparedExceptionCause> cause = {}) {
    auto *size = llvm::ConstantExpr::getSizeOf(layout);
    const auto alignment = module_.getDataLayout().getABITypeAlign(layout).value();
    llvm::Value *owner;
    if (cause) {
      owner = cause->owner;
    } else {
      auto *allocate = block("exception.allocate"), *insufficient = block("exception.capacity");
      b_.CreateCondBr(b_.CreateICmpULE(size, capacity), allocate, insufficient);
      b_.SetInsertPoint(insufficient);
      save_abrupt(outcome(empty_scalar(), integer(exception_id(ExceptionCategory::region_capacity_exceeded)),
                          integer(site(at)), null_pointer(), size, capacity));
      b_.CreateBr(control_->exit);
      b_.SetInsertPoint(allocate);
      auto acquire = runtime("cod_lang_acquire_exception_region", b_.getPtrTy(), std::vector<llvm::Type *>(3, b_.getInt64Ty()));
      owner = b_.CreateCall(acquire, {capacity, size, integer(alignment)}, "exception.owner");
      auto *initialize = block("exception.initialize"), *unavailable = block("exception.unavailable");
      b_.CreateCondBr(b_.CreateIsNotNull(owner), initialize, unavailable);
      b_.SetInsertPoint(unavailable);
      fail_path(ExceptionCategory::out_of_memory, at);
      b_.SetInsertPoint(initialize);
    }

    auto *source_holder = cause ? cause->holder : nullptr;
    // A temporary supplies cleanup as soon as it arrives. A named source
    // retains custody until publication, including through failed reservation.
    Control construction{control_, source_holder ? nullptr : block("exception.abandoned")};
    if (construction.exit) control_ = &construction;
    auto *storage = exception_storage(owner);
    auto *object = cause ? reserve_region_extent(storage, size, alignment, at) : integer(0);
    auto *address = region_address(storage, object, size);
    auto *payload = b_.CreateStructGEP(layout, address, 1);
    emit_fields(llvm::cast<llvm::StructType>(layout->getElementType(1)), payload, storage);
    if (construction.exit) {
      control_ = construction.parent;
      auto *completed = reachable() ? block("exception.initialized") : nullptr;
      if (completed) b_.CreateBr(completed);
      b_.SetInsertPoint(construction.exit);
      release_failure_owner(b_, owner);
      b_.CreateBr(control_->exit);
      if (!completed) return {};
      b_.SetInsertPoint(completed);
    }
    if (!reachable()) return {};

    auto *header = b_.CreateStructGEP(layout, address, 0);
    b_.CreateStore(category, b_.CreateStructGEP(exception_header_, header, 0));
    b_.CreateStore(integer(origin), b_.CreateStructGEP(exception_header_, header, 1));
    auto *link = cause ? b_.CreateAdd(b_.CreateExtractValue(cause->value, exception_object), integer(1)) : integer(0);
    b_.CreateStore(link, b_.CreateStructGEP(exception_header_, header, 2));
    // The original holder remains readable during field preparation.
    if (source_holder) b_.CreateStore(null_pointer(), source_holder);
    auto *value = b_.CreateInsertValue(llvm::Constant::getNullValue(exception_), category, exception_category);
    value = b_.CreateInsertValue(value, integer(origin), exception_site);
    return {b_.CreateInsertValue(value, object, exception_object), owner};
  }
  template <typename Initialize>
  void raise_constructed_exception(const Location &at, size_t category, const Initialize &emit_fields) {
    const auto prepared = initialize_exception(at, exception_layout(category), integer(category), site(at), emit_fields,
                                               integer(COD_LANG_EXCEPTION_REGION_DEFAULT));
    if (reachable()) raise_exception(prepared.value, prepared.owner);
  }
  OwnedException construct_exception(const Expression &expr, size_t category) {
    const auto &fact = checked_.at(&expr);
    std::vector<llvm::Value *> arguments, current_owners;
    if (fact.invokes_exception_initializer) {
      arguments = prepare_arguments(expr, nullptr, &current_owners);
      if (!reachable()) return {};
    }
    llvm::Value *capacity = integer(COD_LANG_EXCEPTION_REGION_DEFAULT);
    std::optional<PreparedExceptionCause> cause;
    using Placement = Expression::ExceptionPlacement;
    if (expr.exception_placement == Placement::cause) {
      cause = prepare_exception_cause(*expr.children.back(), checked_.at(&expr).exception_tip_context);
      if (!reachable()) return {};
    } else if (expr.exception_placement == Placement::catch_tip) {
      const auto source = *checked_.at(&expr).exception_tip_context;
      cause = named_exception_cause(source, {});
      cause->value = caught_exceptions_.at(source).tip;
    } else if (expr.exception_placement == Placement::capacity) {
      const auto &input = *expr.children.back();
      auto *prepared = emit_expression(input);
      if (!reachable()) return {};
      capacity = convert(prepared, checked_.at(&input).type, Type::uint64);
      constexpr auto limit = std::uint64_t{std::numeric_limits<std::ptrdiff_t>::max()};
      auto *valid = block("exception.capacity.valid"), *invalid = block("exception.capacity.invalid");
      b_.CreateCondBr(b_.CreateICmpULE(capacity, integer(limit)), valid, invalid);
      b_.SetInsertPoint(invalid);
      fail_path(ExceptionCategory::invalid_capacity, expr.at);
      b_.SetInsertPoint(valid);
    }
    if (fact.invokes_exception_initializer && !fact.callee) {
      b_.CreateUnreachable();
      return {};
    }
    const auto &spelling = expr.annotation ? expr.annotation->name : expr.text;
    const auto origin = site(expr.at, NamedExceptionSite{category, spelling});
    return initialize_exception(expr.at, exception_layout(category), integer(category), origin,
                                [&](llvm::StructType *layout, llvm::Value *payload, llvm::Value *region) {
      if (fact.invokes_exception_initializer) {
        const auto &instance = program_->instances.at(*fact.callee);
        const auto &fields = program_->schemas.at(*program_->exception_types.at(category).schema).fields;
        for (unsigned i = 0; i < fields.size(); ++i)
          arguments.push_back(pack_address(b_.CreateStructGEP(layout, payload, i)));
        prepare_native_inputs(expr, fact, instance, arguments, current_owners, region);
        propagate(invoke_prepared_native(methods_.at(instance.method), arguments));
        return;
      }
      if (const auto schema = program_->exception_types.at(category).schema)
        emit_product_fields(expr, *schema, layout, payload, region, false);
    }, capacity, cause);
  }
  void emit_rethrow(const Expression &expr, const CheckedOperation &fact) {
    auto cause = expr.children.empty() ? named_exception_cause(*fact.place, fact.exception_tip_context)
                                       : prepare_exception_cause(*expr.children.front(), fact.exception_tip_context);
    if (!reachable()) return;
    if (expr.children.empty()) cause.value = caught_exceptions_.at(*fact.place).tip;
    auto *seen = b_.CreateExtractValue(cause.value, exception_category);
    llvm::Value *checked = b_.getFalse();
    for (size_t category = 1; category < program_->exception_types.size(); ++category)
      if (materialized_failure(category) && program_->exception_types[category].checked)
        checked = b_.CreateOr(checked, b_.CreateICmpEQ(seen, integer(category)));
    auto *category = b_.CreateSelect(checked, integer(exception_id(ExceptionCategory::rethrown_exception)),
                                    integer(exception_id(ExceptionCategory::rethrown_error)));
    auto *layout = exception_layout(exception_id(ExceptionCategory::rethrown_error));
    const auto prepared = initialize_exception(expr.at, layout, category, site(expr.at),
        [](llvm::StructType *, llvm::Value *, llvm::Value *) {}, nullptr, cause);
    if (reachable()) raise_exception(prepared.value, prepared.owner);
  }
  void require(llvm::Value *condition, const Location &at, const std::string &message) {
    auto *good = block("numeric.valid"), *bad = block("numeric.failure");
    b_.CreateCondBr(condition, good, bad);
    b_.SetInsertPoint(bad);
    fail_path(ExceptionCategory::system, at, b_.CreateGlobalString(location_text(at) + ": " + message));
    b_.SetInsertPoint(good);
  }
  using PlaceType = Type CheckedOperation::*;
  StorageFormat place_format(const Expression &expr, PlaceType type) const {
    const auto &payload = checked_.at(&expr).*type;
    if (payload == Type::never) throw std::logic_error("no checked payload type for reachable storage access");
    return StorageFormat{payload};
  }
  llvm::Value *load_place(llvm::Value *address, const Expression &expr, PlaceType type = &CheckedOperation::type) {
    return load_place(b_, address, place_format(expr, type));
  }
  void assign_place(llvm::Value *address, llvm::Value *value, const Expression &expr,
                    PlaceType type = &CheckedOperation::type) {
    store_place(address, value, place_format(expr, type));
  }
  llvm::Value *convert_result(const Expression &expr, const Expression &input, llvm::Value *value,
      Type CheckedOperation::*destination = &CheckedOperation::operand_type) {
    const auto &context = checked_;
    const auto &from = context.at(&input).type;
    const auto &to = context.at(&expr).*destination;
    if (from == to || from == Type::never || to == Type::never) return value;
    if (from == Type::void_type) return empty_scalar();
    return convert_value(value, from, to);
  }
  llvm::Value *binary(const Expression &expr, llvm::Value *left, llvm::Value *right, const EagerOperation &choice) {
    const auto type = choice.operation->operand_type;
    left = convert(left, choice.inputs[0], type); right = convert(right, choice.inputs[1], type);
    const auto &op = choice.operation->builtin_name;
    const bool signed_value = type == Type::integer;
    llvm::Value *result = nullptr;
    if (floating(type)) {
      if (op == "+") result = b_.CreateFAdd(left, right);
      else if (op == "-") result = b_.CreateFSub(left, right);
      else if (op == "*") result = b_.CreateFMul(left, right);
      else if (op == "/") result = b_.CreateFDiv(left, right);
      else if (op == "==") result = b_.CreateFCmpOEQ(left, right);
      else if (op == "!=") result = b_.CreateFCmpUNE(left, right);
      else if (op == "<") result = b_.CreateFCmpOLT(left, right);
      else if (op == "<=") result = b_.CreateFCmpOLE(left, right);
      else if (op == ">") result = b_.CreateFCmpOGT(left, right);
      else if (op == ">=") result = b_.CreateFCmpOGE(left, right);
    } else if (op == "==") result = b_.CreateICmpEQ(left, right);
    else if (op == "!=") result = b_.CreateICmpNE(left, right);
    else if (op == "<") result = signed_value ? b_.CreateICmpSLT(left, right) : b_.CreateICmpULT(left, right);
    else if (op == "<=") result = signed_value ? b_.CreateICmpSLE(left, right) : b_.CreateICmpULE(left, right);
    else if (op == ">") result = signed_value ? b_.CreateICmpSGT(left, right) : b_.CreateICmpUGT(left, right);
    else if (op == ">=") result = signed_value ? b_.CreateICmpSGE(left, right) : b_.CreateICmpUGE(left, right);
    else if (op == "+" || op == "-" || op == "*") {
      const auto intrinsic = op == "+" ? (signed_value ? llvm::Intrinsic::sadd_with_overflow : llvm::Intrinsic::uadd_with_overflow) :
          op == "-" ? (signed_value ? llvm::Intrinsic::ssub_with_overflow : llvm::Intrinsic::usub_with_overflow) :
                      (signed_value ? llvm::Intrinsic::smul_with_overflow : llvm::Intrinsic::umul_with_overflow);
      auto *checked = llvm::unwrap(cod_llvm_build_checked_integer(
          llvm::wrap(&b_), llvm::wrap(&module_), intrinsic, llvm::wrap(left), llvm::wrap(right)));
      const auto operation = op == "+" ? "addition" : op == "-" ? "subtraction" : "multiplication";
      require(b_.CreateNot(b_.CreateExtractValue(checked, 1)), expr.at, type_name(type) + " " + operation + " overflow");
      result = b_.CreateExtractValue(checked, 0);
    } else if (op == "/" || op == "%") {
      auto *native = llvm::cast<llvm::IntegerType>(left->getType());
      require(b_.CreateICmpNE(right, llvm::ConstantInt::get(native, 0)), expr.at, "division by zero");
      if (signed_value) {
        auto *overflow = b_.CreateAnd(b_.CreateICmpEQ(left, llvm::ConstantInt::get(context_, llvm::APInt::getSignedMinValue(native->getBitWidth()))),
            b_.CreateICmpEQ(right, llvm::ConstantInt::getSigned(native, -1)));
        if (op == "/") {
          require(b_.CreateNot(overflow), expr.at, "Int64 division overflow"); result = b_.CreateSDiv(left, right);
        } else result = b_.CreateSRem(left, b_.CreateSelect(overflow, llvm::ConstantInt::get(native, 1), right));
      } else result = op == "/" ? b_.CreateUDiv(left, right) : b_.CreateURem(left, right);
    }
    if (!result) throw std::logic_error("unchecked scalar operator");
    return pack(result, choice.operation->type);
  }
  const CheckedFrame &input_frame(size_t method) const {
    return program_->instances.at(program_->methods.at(method).instance.value()).frame;
  }
  llvm::AllocaInst *lexical_allocation_owner() {
    if (!lexical_allocations_) {
      const bool movable = lexical_span_frame_ && lexical_span_frame_->owns_span;
      auto *layout = movable ? static_cast<llvm::Type *>(lexical_owner_layout_) : b_.getPtrTy();
      lexical_allocations_ = slot(layout, "owner.allocations");
      llvm::IRBuilder<> entry(lexical_allocations_->getParent(), std::next(lexical_allocations_->getIterator()));
      entry.CreateStore(llvm::Constant::getNullValue(layout), lexical_allocations_);
      if (movable && lexical_ptr_bits_ != 32) {
        auto *span = entry.CreateStructGEP(lexical_owner_layout_, lexical_allocations_, 1);
        auto *field = entry.CreateConstGEP1_64(entry.getInt8Ty(), span,
            offsetof(cod_lang_lexical_span, storage) + offsetof(cod_region_storage, graph_ptr_bits));
        entry.CreateStore(entry.getInt8(lexical_ptr_bits_), field);
      }
    }
    return lexical_allocations_;
  }
  llvm::GlobalVariable *host_argument_owner() {
    if (auto *owner = module_.getNamedGlobal("cod.host.arguments")) return owner;
    auto *owner = new llvm::GlobalVariable(module_, b_.getPtrTy(), false,
        llvm::GlobalValue::InternalLinkage, null_pointer(), "cod.host.arguments");
    owner->setThreadLocalMode(llvm::GlobalVariable::GeneralDynamicTLSModel);
    return owner;
  }

  llvm::Value *owner_identity(size_t owner, const Location &at) {
    if (owner == host_arguments_owner) return b_.CreateLoad(b_.getPtrTy(), host_argument_owner());
    if (owner == static_literal_owner) {
      if (auto *identity = module_.getNamedGlobal("cod.static.owner")) return identity;
      auto *type = b_.getInt8Ty();
      return new llvm::GlobalVariable(module_, type, true, llvm::GlobalValue::PrivateLinkage,
                                      llvm::ConstantInt::get(type, 0), "cod.static.owner");
    }
    // In a program with owner-directed allocation, the full scope's identity also
    // carries its allocation head to calls with a proved lexical destination.
    if (owner == 0 && (owns_lexical_allocations_ || (lexical_span_frame_ && lexical_span_frame_->owns_span))) return lexical_allocation_owner();
    if (const auto found = owner_identities_.find(owner); found != owner_identities_.end()) return found->second;
    if (region_controllers_) {
      const auto controller = region_controllers_->find(owner);
      if (controller != region_controllers_->end()) return load(storage_.at(controller->second));
    }
    if (const auto loan = saved_reference_owner_slots_.find(owner); loan != saved_reference_owner_slots_.end())
      return load(loan->second);
    if (exception_backings_) {
      const auto origin = exception_backings_->find(owner);
      if (origin != exception_backings_->end()) return load(exception_backing_slots_.at(origin->second));
    }
    if (is_symbol_owner(owner, program_->symbols.size())) {
      // A selected incoming view can survive a shadow in this activation.
      auto *binding = symbols_.at(owner - first_symbol_owner);
      llvm::IRBuilder<> entry(&function_->getEntryBlock(), function_->getEntryBlock().begin());
      auto *selected = entry.CreateLoad(binding->getValueType(), binding, "effect.incoming");
      auto *identity = entry.CreateExtractValue(selected, 1, "effect.owner");
      owner_identities_.emplace(owner, identity);
      return identity;
    }
    if (owner > null_target / 2) implementation_gap(at, "runtime identity for an owner without an input-bound actual context");
    // Admitted lexical cells have stable native storage. One activation-local
    // address names their owner; it is shared across all views and forwarded calls.
    auto *identity = slot(b_.getInt8Ty(), "owner.identity");
    owner_identities_.emplace(owner, identity);
    return identity;
  }
  llvm::Value *selected_owner(const Expression &expr) {
    const auto &fact = checked_.at(&expr);
    if (fact.owners.size() != 1) throw std::logic_error("unchecked reference owner reached native transport");
    const auto &selection = ungrouped_expression(expr);
    if (selection.kind == Expression::Kind::name && fact.binding) {
      if (const auto *loan = bindings_.at(*fact.binding).reference()) {
        auto *owner = loan_controller(*loan);
        if (!loan->may_be_direct) return owner;
        return b_.CreateSelect(b_.CreateIsNull(owner), owner_identity(*fact.owners.begin(), expr.at), owner);
      }
    }
    return owner_identity(*fact.owners.begin(), expr.at);
  }
  static bool uses_here_activation(const CheckedOperation::SuppliedHere &body, const HereEntry &entry) {
    return entry.group || !body.places.empty() || !body.owners.empty() || !body.lexical_here.empty();
  }
  llvm::Value *pack_regional_slot(const CheckedOperation &operand) {
    if (!operand.binding) throw std::logic_error("regional capture lacks its binding");
    const auto *loan = bindings_.at(*operand.binding).reference();
    if (!loan || !loan->shared_slot) throw std::logic_error("regional capture lacks its offset slot");
    return pack_address(loan->shared_slot);
  }
  llvm::Value *capture_loan(const Expression &place, const CheckedInstance &target, size_t index) {
    const auto &formal = target.frame.inputs.at(index);
    const auto *span = lexical_span_layouts_.frame(target.method);
    if (span && span->scalar_bindings.contains(target.storage.at(formal.place).binding)) {
      const auto &operand = checked_.at(&place);
      const auto *loan = bindings_.at(operand.binding.value()).reference();
      if (!loan || !std::holds_alternative<LexicalOwner>(loan->owner))
        implementation_gap(place.at, "capturing a word without its lexical locator");
      if (formal.binding_slot) return pack_address(loan->offset);
      const auto selected = select_target(*loan);
      return b_.CreateInsertValue(empty_scalar(), selected.offset, 0);
    }
    if (formal.regional_slot_owner) return pack_regional_slot(checked_.at(&place));
    if (formal.regional_loan_owner) {
      const auto loan = PreparedLoan::select(*this, place);
      return loan ? b_.CreateInsertValue(empty_scalar(), loan->position(*this), 0) : nullptr;
    }
    const auto &scope = *program_->methods.at(target.method).scope_inputs;
    const auto projection = scope.live_bindings.contains(index) ? Projection::slot : Projection::target;
    return pack_view(emit_expression(place, projection), place);
  }
  llvm::Value *prepare_here(const CheckedOperation::SuppliedHere &body, const Location &at) {
    const auto &entry = here_entries_.at(body.instance);
    auto *value = b_.CreateInsertValue(llvm::UndefValue::get(here_), entry.entry, 0);
    if (!uses_here_activation(body, entry))
      return b_.CreateInsertValue(value, null_pointer(), 1);
    auto *activation = slot(entry.activation, "here.activation");
    const auto &instance = program_->instances[body.instance];
    const auto &method = program_->methods[instance.method];
    if (entry.group && (owned_failures_ || supplier_return_layout_ || transfer_result_))
      b_.CreateStore(llvm::Constant::getNullValue(here_transfer_), activation);
    if (entry.group && supplier_return_layout_)
      b_.CreateStore(null_pointer(), here_active_slot(b_, entry.activation, activation));
    if (entry.group && supplier_return_)
      b_.CreateStore(supplier_return_, b_.CreateStructGEP(here_transfer_, activation, transfer_supplier));
    if (instance.registers_supplier_defer)
      b_.CreateStore(scope_->group_defer_destination,
                     b_.CreateStructGEP(here_transfer_, activation, *transfer_defer_destination_));
    const auto &inputs = *method.scope_inputs;
    const auto first_capture = inputs.here_reception->selected.size();
    for (size_t i = 0; i < body.places.size(); ++i) {
      auto *selection = capture_loan(*body.places[i], instance, first_capture + i);
      if (!reachable()) return nullptr;
      b_.CreateStore(selection, b_.CreateStructGEP(entry.activation, activation, entry.group + i));
    }
    for (size_t i = 0; i < body.owners.size(); ++i)
      b_.CreateStore(owner_identity(body.owners[i], at), b_.CreateStructGEP(entry.activation, activation, entry.group + body.places.size() + i));
    auto next_capture = entry.group + body.places.size() + body.owners.size();
    for (const auto &allocator : body.allocators)
      b_.CreateStore(allocation_capability(allocator), b_.CreateStructGEP(entry.activation, activation, next_capture++));
    for (const auto input : body.lexical_here)
      b_.CreateStore(here_arguments_.at(input), b_.CreateStructGEP(entry.activation, activation, next_capture++));
    for (const auto *site : instance.delayed_group_sites) {
      const auto &action = *instance.operations.at(site).delayed_supplier_defer;
      const auto &field = entry.delayed_actions.at(action.instance);
      const auto &target = program_->instances.at(action.instance);
      auto *captures = b_.CreateStructGEP(entry.activation, activation, field.field);
      for (size_t i = 0; i < action.places.size(); ++i) {
        auto *selection = capture_loan(*action.places[i], target, i);
        if (!reachable()) return nullptr;
        b_.CreateStore(selection, b_.CreateStructGEP(field.captures, captures, i));
      }
      for (size_t i = 0; i < action.owners.size(); ++i)
        b_.CreateStore(owner_identity(action.owners[i], site->at),
                      b_.CreateStructGEP(field.captures, captures, action.places.size() + i));
      auto index = action.places.size() + action.owners.size();
      for (const auto &allocator : action.allocators) {
        auto *capability = allocation_capability(allocator);
        b_.CreateStore(capability, b_.CreateStructGEP(field.captures, captures, index++));
      }
      for (const auto input : action.lexical_here)
        b_.CreateStore(here_arguments_.at(input), b_.CreateStructGEP(field.captures, captures, index++));
    }
    return b_.CreateInsertValue(value, activation, 1);
  }
  llvm::StructType *native_handle_pair() {
    return llvm::StructType::get(context_, {b_.getInt64Ty(), b_.getInt64Ty()});
  }
  llvm::Value *snapshot_native_return(llvm::Value *selected) {
    auto *pair = native_handle_pair();
    // A suspended completion can outlast another visit to its return site.
    auto *pending = b_.CreateAlloca(pair, nullptr, "native.pending.result");
    b_.CreateStore(b_.CreateLoad(pair, selected), pending);
    return pending;
  }

  llvm::Value *restore_native_transfer(llvm::Value *value, llvm::Value *transfer) {
    auto *address = snapshot_native_return(here_bits(transfer));
    return b_.CreateInsertValue(value, b_.CreatePtrToInt(address, b_.getInt64Ty()), 0);
  }

  llvm::AllocaInst *native_reborrow(llvm::Value *resource) {
    auto *pair = native_handle_pair();
    auto *view = slot(pair, "native.reborrow");
    for (unsigned word = 0; word < 2; ++word) b_.CreateStore(resource, b_.CreateStructGEP(pair, view, word));
    return view;
  }
  llvm::Value *snapshot_native_handle(llvm::Value *address) {
    auto *pair = native_handle_pair();
    auto *saved = slot(pair, "argument.handle");
    b_.CreateStore(b_.CreateLoad(pair, address), saved);
    return saved;
  }
  llvm::Value *native_scalar_argument(const Expression &operand, const Type &type) {
    auto *value = emit_expression(operand);
    if (!reachable()) return nullptr;
    auto *converted = convert(value, checked_.at(&operand).type, type);
    return type == Type::boolean ? b_.CreateZExt(converted, c_scalar_type(type)) : converted;
  }
  llvm::Value *prepare_native_provider_operand(const Expression &expr, size_t i, bool snapshot) {
    const auto &call = checked_.at(&expr);
    const auto &native = program_->native_operations.at(*call.native_call);
    const auto &input = native.inputs[i];
    const auto &operand = call.argument(expr, i);
    const auto &selected = ungrouped_expression(operand);
    if (auto *header = span_header(selected)) return prepare_native_span_loan(header, input.type, selected);
    if (call.arguments.at(i).native_lexical_view) {
      auto *span = callback_span(selected);
      if (!span) implementation_gap(operand.at, "C here loan whose lexical span placement is unrepresented");
      if (input.type.kind == Type::array) {
        const auto place = capture_array_place(selected);
        if (!reachable()) return nullptr;
        const auto &shape = program_->arrays.at(input.type.identity);
        const auto prefix = array_prefix(inline_layout(shape.element));
        auto *header = span_address(span, place.position, integer(prefix));
        return native_array_selection(null_pointer(), array_length(header), span,
                                      b_.CreateAdd(place.position, integer(prefix)), integer(2));
      }
      if (input.graph_record) {
        if (!lexical_graph_record(checked_.at(&selected)))
          implementation_gap(operand.at, "C record loan without a prepared lexical graph selection");
        auto *address = emit_expression(selected, Projection::target);
        if (!reachable()) return nullptr;
        address = checked_address(address, selected, operand.at);
        return native_array_selection(null_pointer(), integer(1), span, regional_locator(span, address), integer(2));
      }
      if (selected.kind != Expression::Kind::index)
        implementation_gap(operand.at, "C lexical byte loan without a prepared array selection");
      const auto place = select_indexed_place(selected);
      return reachable() ? native_array_selection(null_pointer(), integer(1), span, place.position, integer(2)) : nullptr;
    }
    auto *argument = input.borrows() ? emit_expression(operand, Projection::target) : native_scalar_argument(operand, input.type);
    if (!reachable()) return nullptr;
    if (input.type.kind == Type::array) {
      auto *array = checked_address(argument, operand, operand.at);
      if (native.has_here() && call.arguments.at(i).native_regional_view) {
        auto *data = array_data(array);
        auto *owner = selected_owner(operand);
        return native_array_selection(null_pointer(), array_length(array), owner, regional_locator(owner, data), integer(1));
      }
      return prepare_native_array_loan(array, input.type, operand, input.intrinsic_handle_owner || native.has_here());
    }
    if (input.type.kind == Type::product || (input.type == Type::uint8 && input.borrows())) {
      auto *target = checked_address(argument, operand, operand.at);
      auto *owner = selected_owner(operand);
      if (call.arguments.at(i).native_regional_view)
        return native_array_selection(null_pointer(), integer(1), owner, regional_locator(owner, target), integer(1));
      return native_array_selection(target, integer(1), owner, integer(0), integer(0));
    }
    return input.type.kind == Type::c_type_marker && snapshot ? snapshot_native_handle(argument) : argument;
  }
  std::vector<llvm::Value *> prepare_native_provider(const Expression &expr, bool delayed = false) {
    const auto &call = checked_.at(&expr);
    const auto &native = program_->native_operations.at(*call.native_call);
    std::vector<llvm::Value *> arguments(native.inputs.size());
    for (size_t written = 0; written < arguments.size(); ++written) {
      const auto i = call.argument_order.empty() ? written : call.argument_order[written];
      arguments[i] = prepare_native_provider_operand(expr, i, delayed || written + 1 < arguments.size());
      if (!reachable()) return {};
    }
    return arguments;
  }
  static std::vector<llvm::Type *> argument_types(std::span<llvm::Value *const> arguments) {
    std::vector<llvm::Type *> types;
    types.reserve(arguments.size());
    for (auto *argument : arguments) types.push_back(argument->getType());
    return types;
  }
  static llvm::Value *text_size(llvm::IRBuilder<> &builder, llvm::Value *text) {
    return builder.CreateLoad(builder.getInt64Ty(), text);
  }
  static llvm::Value *text_bytes(llvm::IRBuilder<> &builder, llvm::Value *text) {
    return builder.CreateGEP(builder.getInt64Ty(), text, builder.getInt64(1));
  }
  void check_c_string(llvm::Value *text, const Location &at) {
    auto search = runtime("memchr", b_.getPtrTy(), {b_.getPtrTy(), b_.getInt32Ty(), b_.getInt64Ty()});
    auto *zero = b_.CreateCall(search, {text_bytes(b_, text), b_.getInt32(0), text_size(b_, text)});
    auto *ready = block("cstring.valid"), *failed = block("cstring.invalid");
    b_.CreateCondBr(b_.CreateIsNull(zero), ready, failed);
    b_.SetInsertPoint(failed);
    fail_path(ExceptionCategory::type_assertion_failed, at);
    b_.SetInsertPoint(ready);
  }
  llvm::Value *native_text_view(llvm::IRBuilder<> &builder, llvm::Value *text) {
    auto &entry = builder.GetInsertBlock()->getParent()->getEntryBlock();
    llvm::IRBuilder<> allocation(&entry, entry.begin());
    auto *descriptor = allocation.CreateAlloca(native_text_view_, nullptr, "native.text");
    auto *size = text_size(builder, text);
    builder.CreateStore(text_bytes(builder, text), builder.CreateStructGEP(native_text_view_, descriptor, 0));
    builder.CreateStore(size, builder.CreateStructGEP(native_text_view_, descriptor, 1));
    builder.CreateStore(builder.CreateAdd(size, builder.getInt64(1)),
                        builder.CreateStructGEP(native_text_view_, descriptor, 2));
    return descriptor;
  }
  static llvm::Attribute::AttrKind native_byte_extension(const Type &type) {
    return type.kind == Type::enumeration && type.scalar_backing == Type::int8_backing
        ? llvm::Attribute::SExt : llvm::Attribute::ZExt;
  }
  static void extend_native_byte(llvm::CallInst *call, unsigned position, const Type &type) {
    const auto extension = native_byte_extension(type);
    call->getCalledFunction()->addParamAttr(position, extension);
    call->addParamAttr(position, extension);
  }
  llvm::CallInst *call_native_provider(llvm::IRBuilder<> &builder, const CheckedNativeOperation &native,
                                       std::vector<llvm::Value *> arguments) {
    for (size_t i = 0; i < native.inputs.size(); ++i) {
      const auto &type = native.inputs[i].type;
      if (text_type(type))
        arguments[i] = native_text_view(builder, arguments[i]);
    }
    const auto types = argument_types(arguments);
    auto *status = builder.CreateCall(runtime(native_operation_name(native) + "_call", builder.getInt32Ty(), types), arguments);
    for (size_t i = 0; i < native.inputs.size(); ++i)
      if (types[i] == builder.getInt8Ty()) extend_native_byte(status, i, native.inputs[i].type);
    return status;
  }
  llvm::Value *invoke_native_provider(const Expression &expr, std::vector<llvm::Value *> arguments, bool discard = false) {
    const auto &native = program_->native_operations.at(*checked_.at(&expr).native_call);
    llvm::AllocaInst *value = nullptr;
    const auto &result = *native.contract.result.type;
    if (result != Type::void_type) {
      value = slot(c_scalar_type(result), "native.call.value");
      arguments.push_back(value);
    }
    auto *status = call_native_provider(b_, native, std::move(arguments));
    auto *ready = block("native.call.success"), *invalid = block("native.call.invalid");
    b_.CreateCondBr(b_.CreateICmpEQ(status, b_.getInt32(static_cast<unsigned>(NativeStatus::ok))), ready, invalid);
    b_.SetInsertPoint(invalid);
    fail_path(ExceptionCategory::system, expr.at, b_.CreateGlobalString(location_text(expr.at) + ": invalid native provider status"));
    b_.SetInsertPoint(ready);
    if (discard || !value) return empty_scalar();
    auto *native_result = load(value);
    if (result == Type::boolean) return pack(b_.CreateTrunc(native_result, b_.getInt1Ty()), result);
    return pack(native_result, result);
  }
  llvm::Value *emit_native_call(const Expression &expr) {
    auto arguments = prepare_native_provider(expr);
    return reachable() ? invoke_native_provider(expr, std::move(arguments)) : nullptr;
  }
  llvm::Function *native_here_bridge(const CheckedNativeOperation &native, llvm::StructType *frame) {
    const auto name = native_operation_name(native) + "_bridge";
    if (auto *existing = module_.getFunction(name)) return existing;
    auto *pointer = b_.getPtrTy();
    auto *bridge = llvm::Function::Create(llvm::FunctionType::get(b_.getInt32Ty(), {pointer, pointer, pointer}, false),
        llvm::GlobalValue::InternalLinkage, name, module_);
    llvm::IRBuilder<> body(llvm::BasicBlock::Create(context_, "entry", bridge));
    auto *state = bridge->getArg(0);
    auto *views = bridge->getArg(1);
    auto *view_layout = native.returns_managed_array ? native_array_loan_ : native_array_view_;
    auto *arrays = llvm::StructType::get(context_, std::vector<llvm::Type *>(native.arrays().size(), view_layout));
    auto *callback = body.CreateLoad(here_, body.CreateStructGEP(frame, state, 0));
    std::vector<llvm::Value *> arguments;
    auto *owner = body.CreateLoad(pointer, body.CreateStructGEP(frame, state, 1));
    for (size_t i = 0; i < native.arrays().size(); ++i) {
      auto *native_view = body.CreateStructGEP(arrays, views, i);
      if (native.returns_managed_array) {
        const auto &array = program_->arrays.at(native.arrays()[i].type.identity);
        const auto prefix = array_prefix(inline_layout(array.element));
        auto *offset = body.CreateLoad(body.getInt64Ty(), body.CreateStructGEP(view_layout, native_view, native_array_offset));
        arguments.push_back(body.CreateInsertValue(empty_scalar(), body.CreateSub(offset, integer(prefix)), 0));
        continue;
      }
      auto *external = body.CreateAlloca(borrowed_array_, nullptr, "native.array.header");
      auto *header = body.CreateStructGEP(borrowed_array_, external, 0);
      auto *data = body.CreateLoad(pointer, body.CreateStructGEP(native_array_view_, native_view, 0));
      auto *count = body.CreateLoad(body.getInt64Ty(), body.CreateStructGEP(native_array_view_, native_view, 1));
      body.CreateStore(count, body.CreateStructGEP(array_header_, header, 0));
      body.CreateStore(body.getInt64(0), body.CreateStructGEP(array_header_, header, 1));
      body.CreateStore(data, body.CreateStructGEP(borrowed_array_, external, 1));
      auto *view = body.CreateInsertValue(empty_scalar(), body.CreatePtrToInt(external, body.getInt64Ty()), 0);
      arguments.push_back(body.CreateInsertValue(view, body.getInt32(tag(native.arrays()[i].type)), 1));
    }
    arguments.push_back(owner);
    arguments.push_back(body.CreateExtractValue(callback, 1));
    std::vector<llvm::Type *> types(native.arrays().size(), scalar_);
    types.insert(types.end(), 2, pointer);
    auto *outcome = body.CreateCall(llvm::FunctionType::get(outcome_, types, false), body.CreateExtractValue(callback, 0), arguments);
    auto *abrupt = body.CreateOr(body.CreateICmpNE(body.CreateExtractValue(outcome, 1), integer(0)),
                                  body.CreateIsNotNull(body.CreateExtractValue(outcome, 3)));
    if (protected_outcomes_) abrupt = body.CreateOr(abrupt, body.CreateIsNotNull(body.CreateExtractValue(outcome, 7)));
    auto *forward = llvm::BasicBlock::Create(context_, "callback.protected", bridge);
    auto *normal = llvm::BasicBlock::Create(context_, "callback.value", bridge);
    body.CreateCondBr(abrupt, forward, normal);
    body.SetInsertPoint(forward);
    body.CreateStore(outcome, body.CreateStructGEP(frame, state, 2));
    body.CreateRet(body.getInt32(static_cast<unsigned>(NativeHereStep::protected_completion)));
    body.SetInsertPoint(normal);
    body.CreateStore(body.CreateTruncOrBitCast(body.CreateExtractValue(outcome, {0, 0}),
                                             c_scalar_type(*native.contract.result.type)), bridge->getArg(2));
    body.CreateRet(body.getInt32(static_cast<unsigned>(NativeHereStep::value)));
    return bridge;
  }
  llvm::Value *emit_native_here(const Expression &expr) {
    const auto &fact = checked_.at(&expr);
    {
      const auto &native = program_->native_operations.at(*fact.native_call);
      const auto *input = fact.here_arguments.empty() ? nullptr : &fact.here_arguments.front();
      const auto *body = input ? std::get_if<CheckedOperation::SuppliedHere>(input) : nullptr;
      llvm::Value *callback = nullptr;
      std::vector<llvm::Value *> arguments(native.inputs.size());
      for (size_t written = 0; written < arguments.size(); ++written) {
        if (body && body->native_operands_before == written) callback = prepare_here(*body, expr.at);
        const auto i = fact.argument_order.empty() ? written : fact.argument_order[written];
        arguments[i] = prepare_native_provider_operand(expr, i, written + 1 < arguments.size());
        if (!reachable()) return nullptr;
      }
      if (!input) throw std::logic_error("native here loan lacks a bound callback");
      if (!callback)
        callback = body ? prepare_here(*body, expr.at)
                        : here_arguments_.at(std::get<CheckedOperation::ForwardedHere>(*input).input);
      auto *frame = llvm::StructType::get(context_, {here_, b_.getPtrTy(), outcome_});
      auto *state = slot(frame, "native.here.context");
      b_.CreateStore(callback, b_.CreateStructGEP(frame, state, 0));
      llvm::Value *owner;
      if (native.returns_managed_array) {
        const auto &offered = fact.argument(expr, 1);
        owner = fact.arguments.at(1).native_lexical_view
            ? owner_identity(*checked_.at(&offered).owners.begin(), offered.at)
            : b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(native_array_loan_, arguments[1], native_array_owner));
      } else {
        auto *witness = b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(native_handle_pair(), arguments.front(), 1));
        owner = b_.CreateIntToPtr(witness, b_.getPtrTy());
      }
      b_.CreateStore(owner, b_.CreateStructGEP(frame, state, 1));
      auto *completion = slot(b_.getInt32Ty(), "native.here.completion");
      b_.CreateStore(b_.getInt32(static_cast<unsigned>(NativeHereStep::invalid)), completion);
      const auto &result_type = *native.contract.result.type;
      auto *value = slot(c_scalar_type(result_type), "native.here.value");
      arguments.insert(arguments.end(), {native_here_bridge(native, frame), state, completion, value});
      auto *status = b_.CreateCall(runtime(native_operation_name(native) + "_call", b_.getInt32Ty(), argument_types(arguments)),
                                   arguments);
      auto *step = load(completion);
      auto *abrupt = block("native.here.protected"), *ordinary = block("native.here.ordinary"), *done = block("native.here.outcome");
      b_.CreateCondBr(b_.CreateICmpEQ(step, b_.getInt32(static_cast<unsigned>(NativeHereStep::protected_completion))), abrupt, ordinary);
      b_.SetInsertPoint(abrupt);
      auto *protected_result = b_.CreateLoad(outcome_, b_.CreateStructGEP(frame, state, 2));
      b_.CreateBr(done);
      b_.SetInsertPoint(ordinary);
      auto *success = block("native.here.success"), *invalid = block("native.here.invalid");
      b_.CreateCondBr(b_.CreateAnd(b_.CreateICmpEQ(step, b_.getInt32(static_cast<unsigned>(NativeHereStep::value))),
          b_.CreateICmpEQ(status, b_.getInt32(static_cast<unsigned>(NativeStatus::ok)))), success, invalid);
      b_.SetInsertPoint(invalid);
      fail_path(ExceptionCategory::system, expr.at, b_.CreateGlobalString(location_text(expr.at) + ": invalid native callback or provider status"));
      b_.SetInsertPoint(success);
      auto *ordinary_result = outcome(pack(load(value), result_type), integer(0), integer(0), null_pointer());
      b_.CreateBr(done);
      b_.SetInsertPoint(done);
      auto *result = b_.CreatePHI(outcome_, 2);
      result->addIncoming(protected_result, abrupt);
      result->addIncoming(ordinary_result, success);
      llvm::Value *completed = result;
      if (body && here_entries_.at(body->instance).group)
        completed = consume_here_transfer(result, std::array{b_.CreateExtractValue(callback, 1)});
      return propagate(completed);
    }
  }
  struct PreparedNativeCall {
    std::vector<llvm::Value *> arguments;
    llvm::AllocaInst *result_destination;
  };
  void prepare_native_inputs(const Expression &expr, const CheckedOperation &invocation,
                             const CheckedInstance &instance, std::vector<llvm::Value *> &prepared,
                             std::span<llvm::Value *const> current_owners, llvm::Value *exception_region = nullptr,
                             llvm::Value *constructor_region = nullptr) {
    const auto &layout = call_layouts_.at(instance.method);
    const auto &definition = program_->methods[instance.method];
    if (prepared.size() != layout.operands)
      throw std::logic_error(location_text(expr.at) + ": unchecked call arity for " + definition.source->name +
                             " (prepared " + std::to_string(prepared.size()) +
                             ", expected " + std::to_string(layout.operands) + ")");
    for (const auto &[owner, input] : instance.frame.owners) {
      const auto role = null_target - 1 - owner;
      const auto &inputs = instance.frame.inputs;
      const auto regional = std::ranges::find(inputs, std::optional{owner}, &CheckedInput::regional_loan_owner);
      const auto array = std::ranges::find(inputs, std::optional{owner}, &CheckedInput::adaptive_array_owner);
      const auto record = std::ranges::find(inputs, std::optional{owner}, &CheckedInput::lexical_record_owner);
      if (regional != inputs.end()) {
        const auto operand = static_cast<size_t>(regional - inputs.begin());
        if (current_owners.empty() || !current_owners[operand])
          throw std::logic_error("regional loan input lacks its prepared controller");
        prepared.push_back(current_owners[operand]);
      } else if (record != inputs.end() && !current_owners.empty() && current_owners[record - inputs.begin()]) {
        prepared.push_back(current_owners[record - inputs.begin()]);
      } else if (array != inputs.end() && !current_owners.empty() && current_owners[array - inputs.begin()]) {
        prepared.push_back(current_owners[array - inputs.begin()]);
      } else if (constructor_region && definition.product_initializer && role == 0) {
        prepared.push_back(constructor_region);
      } else if (definition.exception_initializer && role == definition.source->owner_parameters.size()) {
        if (!exception_region) throw std::logic_error("initializer lacks its prepared exception owner");
        prepared.push_back(exception_region);
      } else if (constructor_region && role < invocation.owner_arguments.size() &&
                 invocation.owner_arguments[role] == exception_construction_owner) {
        prepared.push_back(constructor_region);
      } else if (definition.caller_result_owner == role) {
        prepared.push_back(owner_identity(*invocation.owners.begin(), expr.at));
      } else if ((definition.scope_inputs && !definition.exception_initializer) || !invocation.owner_arguments.empty()) {
        prepared.push_back(owner_identity(invocation.owner_arguments.at(role), expr.at));
      } else {
        const auto operand = input.value();
        prepared.push_back(!current_owners.empty() && current_owners[operand]
            ? current_owners[operand] : selected_owner(invocation.argument(expr, operand)));
      }
    }
    for (const auto role : layout.allocation_owners) {
      const auto &arguments = invocation.allocator_arguments;
      if (arguments) {
        if (const auto selected = arguments->find(role); selected != arguments->end()) {
          const bool exception_destination =
              selected->second.kind == CheckedOperation::OwnerAllocator::exception_construction;
          if (exception_destination && !constructor_region)
            throw std::logic_error("String initialization lacks its exception backing");
          prepared.push_back(exception_destination || (constructor_region && definition.product_initializer && role == 0)
              ? pack_allocation_capability(true, constructor_region) : allocation_capability(selected->second));
          continue;
        }
      }
      if (instance.allocator_roles->contains(role))
        implementation_gap(expr.at, "call without a prepared array allocator capability");
      prepared.push_back(llvm::Constant::getNullValue(allocation_capability_));
    }
  }
  llvm::StructType *view_loan_layout() {
    return llvm::StructType::get(context_, {b_.getInt64Ty(), b_.getPtrTy()});
  }
  llvm::StructType *lexical_view_layout(const Type &type) {
    std::vector<llvm::Type *> fields;
    const auto &components = program_->views.at(type.identity).components;
    for (size_t i = 0; i < components.size(); ++i) {
      llvm::Type *field = components[i].owner ? view_loan_layout()
          : native_type(program_->view_component_type(type, i));
      fields.push_back(field);
    }
    return llvm::StructType::get(context_, fields);
  }
  llvm::Type *value_destination_type(const CallLayout &layout, const CheckedInstance &instance) {
    if (layout.fitted_destination) return raw_extent_;
    if (layout.view_destination) return lexical_view_layout(*instance.result.type);
    return layout.aggregate_destination ? inline_layout(*instance.result.type) : scalar_;
  }
  PreparedNativeCall prepare_native_call(const Expression &expr, size_t method, std::vector<llvm::Value *> prepared,
                                         std::vector<llvm::Value *> *here_sites,
                                         std::span<llvm::Value *const> current_owners, llvm::Value *exception_result,
                                         llvm::Value *constructor_region = nullptr, std::optional<size_t> method_instance = {}) {
    const auto &invocation = checked_.at(&expr);
    const auto &instance = program_->instances.at(method_instance ? *method_instance : invocation.callee.value());
    if (instance.method != method) throw std::logic_error("native call disagrees with its selected method");
    const auto &layout = call_layouts_.at(method);
    prepare_native_inputs(expr, invocation, instance, prepared, current_owners, nullptr, constructor_region);
    llvm::AllocaInst *destination = nullptr;
    if (layout.value_destination())
      destination = slot(value_destination_type(layout, instance),
                         layout.fitted_destination ? "fit.result" :
                         layout.aggregate_destination ? "aggregate.result" :
                         layout.view_destination ? "view.result" : "callable.result");
    else if (layout.native_borrow_destination)
      destination = slot(native_handle_pair(), "native.call.result");
    if (destination) prepared.push_back(destination);
    if (layout.exception_result) {
      if (!exception_result) throw std::logic_error("owning call without its checked exception result destination");
      prepared.push_back(exception_result);
    }
    if (invocation.here_arguments.size() != layout.here_formals)
      throw std::logic_error("call disagrees with its here parameter roles");
    for (const auto &input : invocation.here_arguments) {
      if (const auto *literal = std::get_if<CheckedOperation::SuppliedHere>(&input)) {
        auto *argument = prepare_here(*literal, expr.at);
        if (here_sites && here_entries_.at(literal->instance).group)
          here_sites->push_back(b_.CreateExtractValue(argument, 1));
        prepared.push_back(argument);
      } else {
        prepared.push_back(here_arguments_.at(std::get<CheckedOperation::ForwardedHere>(input).input));
      }
    }
    for (size_t slot = 0; slot < layout.lexical_here; ++slot)
      prepared.push_back(here_arguments_.at(invocation.scope_here.at(slot)));
    if (prepared.size() != layout.parameter_count())
      throw std::logic_error("native call disagrees with its parameter roles");
    return {std::move(prepared), destination};
  }
  llvm::CallInst *invoke_prepared_native(llvm::Function *target, const std::vector<llvm::Value *> &arguments) {
    if (!target || target->arg_size() != arguments.size())
      throw std::logic_error("native call disagrees with its prepared parameter roles");
    return b_.CreateCall(target, arguments);
  }
  llvm::FunctionType *function_value_signature(size_t operands) {
    return llvm::FunctionType::get(outcome_, std::vector<llvm::Type *>(operands, scalar_), false);
  }
  llvm::Value *prepare_function_value(const CheckedOperation &call) {
    const auto &operand = *call.function_value_operand;
    if (const auto *binding = std::get_if<CheckedOperation::LexicalFunctionValue>(&operand)) {
      auto *slot = binding_address(binding->binding, binding->place);
      return b_.CreateIntToPtr(b_.CreateLoad(b_.getInt64Ty(), slot), b_.getPtrTy());
    }
    auto *value = emit_expression(*std::get<const Expression *>(operand));
    return reachable() ? view_address(value) : nullptr;
  }
  llvm::Value *native_call(const Expression &expr, llvm::Function *target, size_t method, std::vector<llvm::Value *> arguments,
                           std::vector<llvm::Value *> *here_sites = nullptr,
                           std::span<llvm::Value *const> current_owners = {}, llvm::Value *exception_result = nullptr,
                           llvm::Value *constructor_region = nullptr, std::optional<size_t> method_instance = {}) {
    const auto prepared = prepare_native_call(expr, method, std::move(arguments), here_sites, current_owners,
                                              exception_result, constructor_region, method_instance);
    llvm::Value *result = invoke_prepared_native(target, prepared.arguments);
    if (auto *destination = prepared.result_destination) {
      const auto &layout = call_layouts_.at(method);
      if (layout.fitted_destination) {
        auto *present = unpack(b_.CreateExtractValue(result, 0), Type::boolean);
        auto *available = b_.CreateAnd(present, b_.CreateNot(failed(result)));
        auto *selected = b_.CreateSelect(available, destination, null_pointer());
        const auto &type = *program_->instances.at(method_instance ? *method_instance : checked_.at(&expr).callee.value()).result.type;
        result = b_.CreateInsertValue(result, pack_view(selected, type), 0);
      } else if (layout.aggregate_destination || layout.view_destination)
        result = b_.CreateInsertValue(result, pack_address(destination), 0);
      else if (layout.callable_destination)
        result = b_.CreateInsertValue(result, load(destination), 0);
      else if (here_sites && !here_sites->empty())
        // A protected break publishes into the same slot as an ordinary result.
        result = b_.CreateInsertValue(result, pack_view(destination, expr), 0);
    }
    return result;
  }
  llvm::Value *eager_builtin(const Expression &expr, const std::vector<llvm::Value *> &arguments, const EagerOperation &choice) {
    if (choice.operation->builtin == BuiltinOperation::binary) return binary(expr, arguments[0], arguments[1], choice);
    const auto type = choice.operation->operand_type;
    auto *argument = unpack(arguments.front(), type);
    if (choice.operation->builtin_name == "!") return pack(b_.CreateNot(argument), type);
    if (choice.operation->builtin_name == "+") return arguments.front();
    if (floating(type)) return pack(b_.CreateFNeg(argument), type);
    auto *zero = pack(llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(native_type(type)), 0), type);
    return binary(expr, zero, arguments.front(), EagerOperation{{type, type}, choice.operation});
  }
  llvm::Value *swap_builtin(const std::vector<llvm::Value *> &arguments, BuiltinOperation operation, Type bits = {}) {
    auto *left = view_address(arguments[0]), *right = view_address(arguments[1]);
    auto *type = operation == BuiltinOperation::reference_swap ? static_cast<llvm::Type *>(b_.getPtrTy()) :
        scalar_type(bits) ? native_type(bits) : scalar_;
    auto *left_value = b_.CreateLoad(type, left), *right_value = b_.CreateLoad(type, right);
    b_.CreateStore(right_value, left); b_.CreateStore(left_value, right);
    return outcome(empty_scalar(), integer(0), integer(0), null_pointer());
  }
  struct PreparedHereInvocation {
    llvm::Value *entry;
    std::vector<llvm::Value *> arguments;
  };
  PreparedHereInvocation prepare_here_invocation(const Expression &expr, std::vector<llvm::Value *> prepared) {
    const auto &fact = checked_.at(&expr);
    auto *descriptor = here_arguments_.at(*fact.invokes_here);
    for (const auto owner : fact.owner_arguments)
      prepared.push_back(owner_identity(owner, expr.at));
    prepared.push_back(b_.CreateExtractValue(descriptor, 1));
    return {b_.CreateExtractValue(descriptor, 0), std::move(prepared)};
  }
  llvm::Value *invoke_prepared_here(llvm::Value *entry, std::vector<llvm::Value *> arguments,
                                    const CheckedOperation &call) {
    auto *destination = !call.borrowed_result && inline_aggregate_type(call.type)
        ? slot(inline_layout(call.type), "here.call.result") : nullptr;
    if (destination) arguments.push_back(destination);
    auto *signature = llvm::FunctionType::get(outcome_, argument_types(arguments), false);
    llvm::Value *result = b_.CreateCall(signature, entry, arguments);
    return destination ? b_.CreateInsertValue(result, pack_address(destination), 0) : result;
  }
  llvm::Value *invoke(const Expression &expr, const std::vector<llvm::Value *> &arguments,
                      std::vector<llvm::Value *> *here_sites = nullptr, std::span<llvm::Value *const> current_owners = {}) {
    const auto &fact = checked_.at(&expr);
    if (fact.invokes_here) {
      auto prepared = prepare_here_invocation(expr, arguments);
      return invoke_prepared_here(prepared.entry, std::move(prepared.arguments), fact);
    }
    if (fact.builtin == BuiltinOperation::reference_swap) return swap_builtin(arguments, BuiltinOperation::reference_swap);
    if (fact.builtin == BuiltinOperation::null_test) {
      auto *target = view_address(arguments[0]);
      auto *matches = expr.text == "is not" ? b_.CreateIsNotNull(target) : b_.CreateIsNull(target);
      return outcome(pack(matches, Type::boolean), integer(0), integer(0), null_pointer());
    }
    if (fact.callee) {
      const auto method = program_->instances[*fact.callee].method;
      return native_call(expr, methods_[method], method, arguments, here_sites, current_owners);
    }
    if (fact.builtin == BuiltinOperation::unary || fact.builtin == BuiltinOperation::binary) {
      EagerOperation operation{{}, &fact};
      for (const auto &argument : fact.arguments) operation.inputs.push_back(argument.type);
      return outcome(eager_builtin(expr, arguments, operation), integer(0), integer(0), null_pointer());
    }
    if (fact.builtin == BuiltinOperation::bits_swap || fact.builtin == BuiltinOperation::reference_swap)
      return swap_builtin(arguments, fact.builtin, fact.arguments.front().type);
    if (fact.builtin != BuiltinOperation::print) throw std::logic_error("unchecked call reached native invocation");
    const auto type = brand_backing(fact.arguments.front().type);
    auto *argument = unpack(arguments.front(), type);
    std::string suffix;
    if (type == Type::boolean) { suffix = "bool"; argument = b_.CreateZExt(argument, b_.getInt32Ty()); }
    else if (type == Type::integer) suffix = "i64";
    else if (type == Type::float32) suffix = "f32";
    else if (type == Type::float64) suffix = "f64";
    else { suffix = "u64"; argument = b_.CreateZExtOrTrunc(argument, b_.getInt64Ty()); }
    b_.CreateCall(runtime("cod_lang_print_" + suffix, b_.getVoidTy(), {argument->getType()}), {argument});
    return outcome(empty_scalar(), integer(0), integer(0), null_pointer());
  }
  void save_here_transfer(HereExit exit, llvm::Value *payload,
                          llvm::Value *result_owner = nullptr, bool region_result = false) {
    if (!here_destination_) throw std::logic_error("here group has no protected destination");
    clear_failure_owner();
    discard_transfer(load(completion_.transfer), here_destination_);
    retire_transfer_payload(b_, here_destination_);
    unlink_here_transfer(b_, here_destination_);
    if (result_owner) {
      b_.CreateStore(result_owner, here_result_field(b_, here_destination_, result_custody_owner));
      b_.CreateStore(b_.getInt1(region_result), here_result_field(b_, here_destination_, result_custody_is_region));
    }
    const bool returning = exit == HereExit::return_supplier;
    b_.CreateStore(b_.getInt8(static_cast<unsigned>(exit)), b_.CreateStructGEP(here_transfer_, here_destination_, 0));
    b_.CreateStore(payload, b_.CreateStructGEP(here_transfer_, here_destination_, 1));
    publish_here_transfer(b_, current_group_entry_->activation, here_destination_, returning);
    b_.CreateStore(here_destination_, completion_.transfer);
    b_.CreateStore(b_.getInt1(returning), completion_.has_return);
    b_.CreateStore(b_.getInt8(3), completion_.kind);
  }
  llvm::Value *consume_here_transfer(llvm::Value *result, std::span<llvm::Value *const> here_sites,
                                     const CheckedOperation *call = nullptr,
                                     llvm::Value *exception_destination = nullptr) {
    auto *target = b_.CreateExtractValue(result, 7);
    llvm::Value *matches = b_.getFalse();
    for (auto *here_site : here_sites)
      matches = b_.CreateOr(matches, b_.CreateICmpEQ(target, here_site));
    auto *matched = block("here.leaves"), *ordinary = block("here.call.outcome"), *join = block("here.outcome");
    b_.CreateCondBr(b_.CreateAnd(b_.CreateIsNotNull(target), matches), matched, ordinary);
    b_.SetInsertPoint(ordinary);
    b_.CreateBr(join);
    b_.SetInsertPoint(matched);
    unlink_here_transfer(b_, target);
    auto *cancel = block("here.cleanup.failed"), *deliver = block("here.deliver");
    b_.CreateCondBr(failed(result), cancel, deliver);
    b_.SetInsertPoint(cancel);
    retire_transfer_payload(b_, target);
    auto *cleanup_failure = b_.CreateInsertValue(result, null_pointer(), 7);
    b_.CreateBr(join);
    b_.SetInsertPoint(deliver);
    auto *kind = b_.CreateLoad(b_.getInt8Ty(), b_.CreateStructGEP(here_transfer_, target, 0));
    auto *payload = b_.CreateLoad(outcome_, here_payload_slot(b_, target));
    if (owned_failures_) b_.CreateStore(null_pointer(), transfer_failure_slot(b_, target));
    auto *returning = block("here.supplier.return");
    const bool delivers_native = transfer_bits_ && call && call->borrowed_result &&
                                 call->type.kind == Type::native_handle;
    const bool delivers_bits = transfer_bits_ && call && !call->borrowed_result && inline_aggregate_type(call->type);
    const bool delivers_region = transfer_result_ && call && call->type.kind == Type::region && call->type.owned;
    const bool delivers_exception = transfer_result_ && exception_destination;
    const bool delivers_storage = delivers_native || delivers_bits || delivers_region || delivers_exception;
    auto *call_completion = delivers_storage ? block("here.call.transfer") : join;
    b_.CreateCondBr(b_.CreateICmpEQ(kind, b_.getInt8(static_cast<unsigned>(HereExit::return_supplier))),
                    returning, call_completion);
    b_.SetInsertPoint(returning);
    auto *value = b_.CreateExtractValue(payload, 0);
    if (transfer_bits_ && aggregate_body_result_)
      value = snapshot_return_bits(*aggregate_body_result_, here_bits(target));
    else if (transfer_bits_ && result_mode_ == ResultMode::borrowed_handle)
      value = restore_native_transfer(value, target);
    if (transfer_result_ && completion_.result_owner) {
      auto *owner = take_pointer(b_, here_result_field(b_, target, result_custody_owner));
      release_result_owner(take_pointer(b_, completion_.result_owner));
      b_.CreateStore(owner, completion_.result_owner);
    }
    if (here_destination_) {
      // The receiving group has no local return destination for this value.
      save_here_transfer(HereExit::return_supplier, payload);
    } else save_return(value);
    b_.CreateBr(control_->exit);
    llvm::Value *break_outcome = nullptr;
    llvm::BasicBlock *breaking = nullptr;
    if (delivers_storage) {
      b_.SetInsertPoint(call_completion);
      breaking = block("here.break.result");
      b_.CreateCondBr(b_.CreateICmpEQ(kind, b_.getInt8(static_cast<unsigned>(HereExit::break_call))), breaking, join);
      b_.SetInsertPoint(breaking);
      break_outcome = payload;
      if (delivers_exception) {
        b_.CreateStore(take_pointer(b_, here_result_field(b_, target, result_custody_owner)), exception_destination);
      } else if (delivers_region) {
        auto *owner = take_pointer(b_, here_result_field(b_, target, result_custody_owner));
        break_outcome = b_.CreateInsertValue(payload, pack_address(owner), 0);
      } else {
        auto *value = b_.CreateExtractValue(result, 0);
        if (delivers_native)
          b_.CreateStore(b_.CreateLoad(native_handle_pair(), here_bits(target)), view_address(value));
        else b_.CreateCall(bits_transfer(call->type), {view_address(value), here_bits(target)});
        break_outcome = b_.CreateInsertValue(payload, value, 0);
      }
      b_.CreateBr(join);
    }
    b_.SetInsertPoint(join);
    auto *outcome = b_.CreatePHI(outcome_, 3 + bool(breaking));
    outcome->addIncoming(result, ordinary);
    outcome->addIncoming(cleanup_failure, cancel);
    outcome->addIncoming(payload, breaking ? call_completion : deliver);
    if (breaking) outcome->addIncoming(break_outcome, breaking);
    return outcome;
  }
  llvm::Value *propagate(llvm::Value *result, bool normal_result = true) {
    auto *bad = block("call.failed"), *good = block("call.completed");
    b_.CreateCondBr(abrupt_outcome(result), bad, good);
    b_.SetInsertPoint(bad); save_abrupt(result); b_.CreateBr(control_->exit);
    b_.SetInsertPoint(good);
    if (!normal_result) {
      b_.CreateUnreachable();
      return nullptr;
    }
    return b_.CreateExtractValue(result, 0);
  }
  void collect_cleanup(const Expression &expr, Scope &scope) {
    using K = Expression::Kind;
    for (const auto &child : expr.children) collect_cleanup(*child, scope);
    if (expr.kind == K::effect) {
      const auto effect = checked_.operations->find(&expr);
      if (effect != checked_.operations->end()) {
        const auto &op = effect->second;
        if (op.type != Type::never && op.native_acquisition) {
          auto *layout = llvm::StructType::get(context_, {cleanup_header_, native_handle_pair(), scalar_});
          scope.actions.push_back({&expr, layout, op.native_acquisition->constructor,
                                   slot(layout, "native.effect.record"), op.symbol});
        } else if (op.type != Type::never && op.publishes_effect && op.symbol &&
                   program_->symbols.at(*op.symbol).region_resource()) {
          auto *layout = llvm::StructType::get(context_, {cleanup_header_, b_.getPtrTy(), b_.getPtrTy()});
          scope.actions.push_back({&expr, layout, {}, slot(layout, "region.effect.record"), op.symbol, true});
        }
      }
    }
    if (expr.kind == K::deferred && checked_.operations->contains(&expr)) {
      if (here_destination_ || checked_.at(&expr).type == Type::never) return;
      if (expr.children.front()->kind == K::block)
        scope.actions.push_back({&expr, deferred_header()});
      else scope.actions.push_back({&expr, nullptr});
      return;
    }
    if (expr.kind == K::region_binding && checked_.operations->contains(&expr) &&
        checked_.at(&expr).type != Type::never) {
      auto *layout = llvm::StructType::get(context_, {cleanup_header_, b_.getPtrTy()});
      scope.actions.push_back({&expr, layout, {}, slot(layout, "region.cleanup"), {}, true});
      return;
    }
    if (expr.kind == K::exception_binding && checked_.operations->contains(&expr) &&
        checked_.at(&expr).type != Type::never) {
      auto *layout = llvm::StructType::get(context_, {cleanup_header_, b_.getPtrTy()});
      scope.actions.push_back({&expr, layout, {}, slot(layout, "exception.cleanup"), {}, false, true});
      return;
    }
    if (expr.kind == Expression::Kind::native_handle_binding && expr.binding == "<-") {
      const auto operation = checked_.operations->find(&expr);
      if (operation != checked_.operations->end() && operation->second.type != Type::never &&
          operation->second.native_acquisition)
        scope.actions.push_back({&expr, llvm::StructType::get(context_, {cleanup_header_, b_.getInt64Ty()}),
                                 operation->second.native_acquisition->constructor});
    }
  }
  void prepare_cleanup_record(llvm::Value *head, llvm::Value *record, uint64_t action) {
    b_.CreateStore(b_.CreateLoad(b_.getPtrTy(), head), b_.CreateStructGEP(cleanup_header_, record, 0));
    b_.CreateStore(integer(action), b_.CreateStructGEP(cleanup_header_, record, 1));
  }
  // Both stack and heap records can become pending failure nodes after their
  // callback completes. Only heap records require backing retirement.
  llvm::StructType *deferred_header() {
    return llvm::StructType::get(context_, {cleanup_header_, b_.getInt1Ty(), outcome_});
  }
  llvm::StructType *group_defer_header() {
    return llvm::StructType::get(context_, {deferred_header(), b_.getPtrTy()});
  }
  llvm::Value *deferred_record(llvm::StructType *layout, bool repeated, const Location &at) {
    llvm::Value *record;
    if (repeated) {
      auto *status = slot(b_.getInt64Ty(), "defer.record.status");
      auto allocate = runtime("cod_lang_defer_allocate", b_.getPtrTy(), {b_.getInt64Ty(), b_.getPtrTy()});
      record = b_.CreateCall(allocate, {llvm::ConstantExpr::getSizeOf(layout), status});
      auto *ready = block("defer.record.ready"), *failed = block("defer.record.failed");
      b_.CreateCondBr(b_.CreateIsNotNull(record), ready, failed);
      b_.SetInsertPoint(failed);
      save_abrupt(outcome(empty_scalar(), load(status), integer(site(at)), null_pointer()));
      b_.CreateBr(control_->exit);
      b_.SetInsertPoint(ready);
    } else record = slot(layout, "defer.record");
    b_.CreateStore(b_.getInt1(repeated), b_.CreateStructGEP(deferred_header(), record, 1));
    return record;
  }
  void retire_deferred_record(llvm::Value *record) {
    auto *release = block("defer.free.record"), *done = block("defer.record.retired");
    auto *dynamic = b_.CreateLoad(b_.getInt1Ty(), b_.CreateStructGEP(deferred_header(), record, 1));
    b_.CreateCondBr(dynamic, release, done);
    b_.SetInsertPoint(release);
    b_.CreateCall(runtime("cod_lang_defer_free", b_.getVoidTy(), {b_.getPtrTy()}), {record});
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
  }
  struct DeferredCopy {
    enum class Location { pointer, packed_address, here_context } location;
    size_t argument;
    llvm::Type *type;
    const Type *bits_payload = nullptr;
  };
  std::vector<DeferredCopy> repeated_call_copies(const CheckedOperation &fact) {
    using Location = DeferredCopy::Location;
    std::vector<DeferredCopy> copies;
    if (fact.native_call) {
      const auto &inputs = program_->native_operations.at(*fact.native_call).inputs;
      for (size_t i = 0; i < inputs.size(); ++i) {
        if (inputs[i].type.kind == Type::array || inputs[i].type.kind == Type::product)
          copies.push_back({Location::pointer, i, native_array_loan_});
        else if (inputs[i].type.kind == Type::c_type_marker) copies.push_back({Location::pointer, i, native_handle_pair()});
      }
    } else if (fact.invokes_here || fact.callee) {
      // A here invocation saves its entry before the prepared offers.
      const size_t offset = fact.invokes_here ? 1 : 0;
      for (size_t i = 0; i < fact.arguments.size(); ++i) {
        const auto &argument = fact.arguments[i];
        if (argument.aggregate_value())
          copies.push_back({Location::packed_address, i + offset, inline_layout(argument.type), &argument.type});
        else if (!offset && argument.mode == ArgumentMode::borrowed_handle)
          copies.push_back({Location::packed_address, i, native_handle_pair()});
        else if (!offset && argument.mode == ArgumentMode::owning_exception)
          copies.push_back({Location::packed_address, i, exception_input_layout()});
      }
      if (fact.invokes_here || fact.here_arguments.empty()) return copies;
      const auto method = program_->instances.at(*fact.callee).method;
      const auto first_here = call_layouts_.at(method).here_index();
      for (size_t i = 0; i < fact.here_arguments.size(); ++i) {
        const auto *literal = std::get_if<CheckedOperation::SuppliedHere>(&fact.here_arguments[i]);
        if (!literal) continue;
        const auto &entry = here_entries_.at(literal->instance);
        if (uses_here_activation(*literal, entry)) copies.push_back({Location::here_context, first_here + i, entry.activation});
      }
    }
    return copies;
  }
  void copy_deferred_indirection(llvm::Value *&value, llvm::Value *destination, const DeferredCopy &copy) {
    using Location = DeferredCopy::Location;
    llvm::Value *source = value;
    if (copy.location == Location::packed_address) source = view_address(value);
    else if (copy.location == Location::here_context) source = b_.CreateExtractValue(value, 1);
    if (copy.bits_payload) b_.CreateCall(bits_transfer(*copy.bits_payload), {destination, source});
    else b_.CreateStore(b_.CreateLoad(copy.type, source), destination);
    if (copy.location == Location::packed_address)
      value = b_.CreateInsertValue(value, b_.CreatePtrToInt(destination, b_.getInt64Ty()), 0);
    else if (copy.location == Location::here_context) value = b_.CreateInsertValue(value, destination, 1);
    else value = destination;
  }
  llvm::Function *group_defer_entry(const CheckedOperation &fact, const Location &at, llvm::StructType *layout,
                                    size_t argument_count) {
    auto *signature = llvm::FunctionType::get(outcome_, {b_.getPtrTy()}, false);
    auto *entry = llvm::Function::Create(signature, llvm::GlobalValue::InternalLinkage, "cod.defer.group.action", module_);
    llvm::IRBuilder<> body(llvm::BasicBlock::Create(context_, "entry", entry));
    auto *record = entry->getArg(0);
    std::vector<llvm::Value *> arguments;
    for (size_t i = 1; i <= argument_count; ++i)
      arguments.push_back(body.CreateLoad(layout->getElementType(i), body.CreateStructGEP(layout, record, i)));
    if (fact.callee) {
      const auto &instance = program_->instances.at(*fact.callee);
      const auto &call = call_layouts_.at(instance.method);
      if (arguments.size() != call.result_index() || call.here_count())
        throw std::logic_error("supplier defer disagrees with its prepared argument layout");
      // Result storage belongs to the invocation at drain. The occurrence
      // contains only prepared inputs whose lifetime reaches that invocation.
      if (call.value_destination())
        arguments.push_back(body.CreateAlloca(value_destination_type(call, instance), nullptr, "defer.result"));
      if (call.native_borrow_destination)
        arguments.push_back(body.CreateAlloca(native_handle_pair(), nullptr, "defer.native.result"));
      llvm::AllocaInst *owned_exception = nullptr;
      if (call.exception_result) {
        owned_exception = body.CreateAlloca(body.getPtrTy(), nullptr, "defer.exception.result");
        body.CreateStore(null_pointer(), owned_exception);
        arguments.push_back(owned_exception);
      }
      auto *completion = body.CreateCall(methods_.at(instance.method), arguments);
      if (owned_exception)
        release_failure_owner(body, take_pointer(body, owned_exception));
      if (instance.result.owns_region()) {
        auto *release = llvm::BasicBlock::Create(context_, "release", entry);
        auto *done = llvm::BasicBlock::Create(context_, "done", entry);
        body.CreateCondBr(abrupt_outcome(body, completion), done, release);
        body.SetInsertPoint(release);
        auto *owner = body.CreateIntToPtr(body.CreateExtractValue(completion, {0, 0}), body.getPtrTy());
        body.CreateCall(runtime("cod_lang_region_release", body.getVoidTy(), {body.getPtrTy()}), {owner});
        body.CreateBr(done);
        body.SetInsertPoint(done);
      }
      body.CreateRet(body.CreateInsertValue(completion, empty_scalar(), 0));
      return entry;
    }
    const auto &native = program_->native_operations.at(*fact.native_call);
    if (const auto &result = *native.contract.result.type; result != Type::void_type)
      arguments.push_back(body.CreateAlloca(c_scalar_type(result), nullptr, "native.call.value"));
    auto *status = call_native_provider(body, native, std::move(arguments));
    auto *ready = llvm::BasicBlock::Create(context_, "success", entry);
    auto *invalid = llvm::BasicBlock::Create(context_, "invalid.status", entry);
    body.CreateCondBr(body.CreateICmpEQ(status, body.getInt32(static_cast<unsigned>(NativeStatus::ok))), ready, invalid);
    body.SetInsertPoint(ready);
    auto *success = llvm::Constant::getNullValue(outcome_);
    body.CreateRet(success);
    body.SetInsertPoint(invalid);
    auto *failure = body.CreateInsertValue(success, integer(exception_id(ExceptionCategory::system)), 1);
    failure = body.CreateInsertValue(failure, integer(site(at)), 2);
    failure = body.CreateInsertValue(failure,
        body.CreateGlobalString(location_text(at) + ": invalid native provider status"), 3);
    body.CreateRet(failure);
    return entry;
  }
  enum class DeferredStorage { activation, repeated, supplier };
  llvm::Value *prepare_deferred_call(const Expression &expr, CleanupAction &action, DeferredStorage storage) {
    const auto &fact = checked_.at(&expr);
    const bool supplier = storage == DeferredStorage::supplier;
    std::vector<llvm::Value *> saved;
    if (fact.function_value_operand) {
      auto *entry = prepare_function_value(fact);
      if (!reachable()) return nullptr;
      saved = prepare_arguments(expr);
      if (!reachable()) return nullptr;
      saved.insert(saved.begin(), entry);
    } else if (fact.native_call) saved = prepare_native_provider(expr, true);
    else {
      std::vector<llvm::Value *> current_owners;
      auto arguments = prepare_arguments(expr, nullptr, &current_owners, true);
      if (!reachable()) return nullptr;
      if (fact.invokes_here) {
        auto prepared = prepare_here_invocation(expr, std::move(arguments));
        saved = std::move(prepared.arguments);
        saved.insert(saved.begin(), prepared.entry);
      } else {
        const auto &instance = program_->instances.at(*fact.callee);
        if (supplier) {
          prepare_native_inputs(expr, fact, instance, arguments, current_owners);
          saved = std::move(arguments);
        } else {
          auto *destination = fact.owns_exception_result ? slot(b_.getPtrTy(), "defer.exception.result") : nullptr;
          saved = prepare_native_call(expr, instance.method, std::move(arguments), nullptr, current_owners, destination).arguments;
        }
      }
    }
    if (!reachable()) return nullptr;
    const bool dynamic = storage != DeferredStorage::activation;
    const auto copies = dynamic ? repeated_call_copies(fact) : std::vector<DeferredCopy>{};
    auto fields = argument_types(saved);
    fields.insert(fields.begin(), supplier ? group_defer_header() : deferred_header());
    for (const auto &copy : copies) fields.push_back(copy.type);
    action.layout = llvm::StructType::get(context_, fields);
    action.saved_arguments = saved.size();
    auto *record = deferred_record(action.layout, dynamic, action.action->at);
    if (supplier)
      b_.CreateStore(group_defer_entry(fact, expr.at, action.layout, saved.size()),
                     b_.CreateStructGEP(group_defer_header(), record, 1));
    for (size_t i = 0; i < copies.size(); ++i) {
      const auto &copy = copies[i];
      copy_deferred_indirection(saved[copy.argument], b_.CreateStructGEP(action.layout, record, saved.size() + 1 + i), copy);
    }
    for (size_t i = 0; i < saved.size(); ++i)
      b_.CreateStore(saved[i], b_.CreateStructGEP(action.layout, record, i + 1));
    return record;
  }
  llvm::StructType *group_defer_handler_header() {
    return llvm::StructType::get(context_, {group_defer_header(), b_.getPtrTy(), b_.getInt1Ty()});
  }
  llvm::StructType *delayed_defer_record_layout(llvm::StructType *captures, bool handler) {
    return llvm::StructType::get(context_, {handler ? group_defer_handler_header() : group_defer_header(), captures});
  }
  llvm::Value *prepare_delayed_supplier_defer(const Expression &site, const CheckedOperation::SupplierDefer &action) {
    const auto &field = current_group_entry_->delayed_actions.at(action.instance);
    auto *layout = delayed_defer_record_layout(field.captures, field.selector != nullptr);
    auto *record = deferred_record(layout, true, site.at);
    auto *source = b_.CreateStructGEP(current_group_entry_->activation, here_destination_, field.field);
    b_.CreateStore(b_.CreateLoad(field.captures, source), b_.CreateStructGEP(layout, record, 1));
    b_.CreateStore(field.entry, b_.CreateStructGEP(group_defer_header(), record, 1));
    if (field.selector) {
      auto *header = group_defer_handler_header();
      b_.CreateStore(field.selector, b_.CreateStructGEP(header, record, 1));
      b_.CreateStore(b_.getInt1(field.has_finalizer), b_.CreateStructGEP(header, record, 2));
    }
    return record;
  }
  void register_supplier_defer(const Expression &expr, const CheckedOperation &fact) {
    auto *destination = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(here_transfer_, here_destination_,
                                                                        *transfer_defer_destination_));
    auto *open = b_.CreateLoad(b_.getInt1Ty(), b_.CreateStructGEP(group_defer_destination_, destination, group_defer_open));
    auto *ready = block("supplier.defer.open"), *closed = block("supplier.defer.closed");
    b_.CreateCondBr(open, ready, closed);
    b_.SetInsertPoint(closed);
    fail_path(ExceptionCategory::unsound_runtime_typing, expr.at);
    b_.SetInsertPoint(ready);
    CleanupAction action{&expr, nullptr};
    const auto &delayed = fact.delayed_supplier_defer;
    auto *record = delayed ? prepare_delayed_supplier_defer(expr, *delayed)
                           : prepare_deferred_call(*expr.children.front(), action, DeferredStorage::supplier);
    if (!record) return;
    auto *head = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(group_defer_destination_, destination, group_defer_head));
    const auto kind = !delayed ? group_defer_action
        : expr.binding == "fallback" ? group_defer_handler : delayed_group_defer_action;
    prepare_cleanup_record(head, record, kind);
    b_.CreateStore(record, head);
  }
  void invoke_deferred_call(const Expression &expr, const CleanupAction &action, llvm::Value *record) {
    const auto &fact = checked_.at(&expr);
    std::vector<llvm::Value *> saved;
    for (size_t i = 1; i <= action.saved_arguments; ++i)
      saved.push_back(b_.CreateLoad(action.layout->getElementType(i), b_.CreateStructGEP(action.layout, record, i)));
    if (fact.function_value_operand) {
      const auto operands = llvm::ArrayRef(saved).drop_front();
      propagate(b_.CreateCall(function_value_signature(operands.size()), saved.front(), operands));
      return;
    }
    if (fact.native_call) {
      invoke_native_provider(expr, std::move(saved), true);
      return;
    }
    if (fact.invokes_here) {
      auto *entry = saved.front();
      saved.erase(saved.begin());
      propagate(invoke_prepared_here(entry, std::move(saved), fact));
      return;
    }
    const auto method = program_->instances.at(*fact.callee).method;
    const auto &layout = call_layouts_.at(method);
    std::vector<llvm::Value *> here_sites;
    for (size_t i = 0; i < fact.here_arguments.size(); ++i) {
      const auto *literal = std::get_if<CheckedOperation::SuppliedHere>(&fact.here_arguments[i]);
      if (literal && here_entries_.at(literal->instance).group)
        here_sites.push_back(b_.CreateExtractValue(saved.at(layout.here_index() + i), 1));
    }
    llvm::Value *result = invoke_prepared_native(methods_.at(method), saved);
    auto *exception_destination = layout.exception_result ? saved.at(layout.exception_result_index()) : nullptr;
    if (!here_sites.empty()) {
      // Deferred aggregate and native handle results are discarded.
      const bool receives_owner = exception_destination || (fact.type.kind == Type::region && fact.type.owned);
      result = consume_here_transfer(result, here_sites, receives_owner ? &fact : nullptr, exception_destination);
    }
    auto *value = propagate(result);
    if (exception_destination) release_failure_owner(b_, take_pointer(b_, exception_destination));
    else if (fact.type.kind == Type::region && fact.type.owned)
      b_.CreateCall(runtime("cod_lang_region_release", b_.getVoidTy(), {b_.getPtrTy()}), {view_address(value)});
  }
  struct DeferredFailures {
    llvm::AllocaInst *head, *tail;
  };
  struct DeferredOutcomes {
    DeferredFailures pending;
    llvm::AllocaInst *count, *fatal;
    bool normal_fallthrough;
  };
  void clear_failures(const DeferredFailures &list) {
    b_.CreateStore(null_pointer(), list.head);
    b_.CreateStore(null_pointer(), list.tail);
  }
  DeferredFailures empty_failures() {
    DeferredFailures list{slot(b_.getPtrTy(), "defer.failures.head"), slot(b_.getPtrTy(), "defer.failures.tail")};
    clear_failures(list);
    return list;
  }
  llvm::Value *failure_link(llvm::Value *record) {
    return b_.CreateStructGEP(cleanup_header_, record, 0);
  }
  llvm::Value *failure_value(llvm::Value *record) {
    return b_.CreateStructGEP(deferred_header(), record, 2);
  }
  void append_failure(const DeferredFailures &list, llvm::Value *record) {
    b_.CreateStore(null_pointer(), failure_link(record));
    auto *last = load(list.tail);
    auto *first = block("defer.first.failure"), *link = block("defer.link.failure");
    auto *linked = block("defer.failure.linked");
    b_.CreateCondBr(b_.CreateIsNull(last), first, link);
    b_.SetInsertPoint(first);
    b_.CreateStore(record, list.head);
    b_.CreateBr(linked);
    b_.SetInsertPoint(link);
    b_.CreateStore(record, failure_link(last));
    b_.CreateBr(linked);
    b_.SetInsertPoint(linked);
    b_.CreateStore(record, list.tail);
  }
  void prepend_failures(const DeferredFailures &prefix, const DeferredFailures &list) {
    auto *head = load(prefix.head);
    auto *join = block("defer.prepend"), *done = block("defer.prepended");
    b_.CreateCondBr(b_.CreateIsNull(head), done, join);
    b_.SetInsertPoint(join);
    auto *last = load(prefix.tail);
    b_.CreateStore(load(list.head), failure_link(last));
    b_.CreateStore(head, list.head);
    auto *tail = load(list.tail);
    b_.CreateStore(b_.CreateSelect(b_.CreateIsNull(tail), last, tail), list.tail);
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
  }
  llvm::Value *current_failure() {
    return outcome(empty_scalar(), load(completion_.category), load(completion_.site), load(completion_.fatal),
                   load(completion_.requested), load(completion_.available), load(completion_.cause), nullptr,
                   load(completion_.failure_owner), nullptr, load(completion_.failure_object),
                   completion_.bounds ? load(completion_.bounds) : nullptr);
  }
  void record_deferred_failure(const DeferredOutcomes &queue, llvm::Value *record) {
    auto *failure = current_failure();
    b_.CreateStore(null_pointer(), completion_.failure_owner);
    auto *append = block("defer.failure.append"), *terminal = block("defer.failure.fatal");
    auto *done = block("defer.failure.saved");
    b_.CreateCondBr(b_.CreateIsNull(b_.CreateExtractValue(failure, 3)), append, terminal);
    b_.SetInsertPoint(append);
    b_.CreateStore(failure, failure_value(record));
    append_failure(queue.pending, record);
    b_.CreateStore(b_.CreateAdd(load(queue.count), integer(1)), queue.count);
    b_.CreateBr(done);
    b_.SetInsertPoint(terminal);
    release_failure_owner(b_, failure_owner(load(queue.fatal)));
    b_.CreateStore(failure, queue.fatal);
    retire_deferred_record(record);
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
  }
  void update_supplier_observation(const ReturnObservation &observed) {
    const auto field = [&](unsigned index) { return b_.CreateStructGEP(supplier_return_layout_, supplier_return_, index); };
    const bool owns = inspected_result_->owns_region() || inspected_result_->owns_exception();
    b_.CreateStore(observed.normal, field(supplier_normal));
    b_.CreateStore(owns ? b_.getFalse() : observed.has_value, field(supplier_has_value));
    b_.CreateStore(owns ? empty_scalar() : observed.value, field(supplier_value));
  }
  llvm::Value *supplier_observation_field(unsigned index) {
    auto *supplier = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(here_transfer_, here_destination_, transfer_supplier));
    return b_.CreateStructGEP(supplier_return_layout_, supplier, index);
  }
  llvm::Value *visible_supplier_return() {
    const auto name = "cod.here.visible.return";
    auto *function = module_.getFunction(name);
    if (!function) {
      auto *ptr = b_.getPtrTy();
      function = llvm::Function::Create(llvm::FunctionType::get(ptr, {ptr}, false),
          llvm::GlobalValue::InternalLinkage, name, module_);
      auto *entry = llvm::BasicBlock::Create(context_, "entry", function);
      auto *test = llvm::BasicBlock::Create(context_, "test", function);
      auto *inspect = llvm::BasicBlock::Create(context_, "inspect", function);
      auto *skip = llvm::BasicBlock::Create(context_, "skip", function);
      auto *done = llvm::BasicBlock::Create(context_, "done", function);
      llvm::IRBuilder<> body(entry);
      body.CreateBr(test);
      body.SetInsertPoint(test);
      auto *candidate = body.CreatePHI(ptr, 2);
      candidate->addIncoming(function->getArg(0), entry);
      body.CreateCondBr(body.CreateIsNull(candidate), done, inspect);
      body.SetInsertPoint(inspect);
      auto *active = body.CreateLoad(ptr, body.CreateStructGEP(here_transfer_, candidate, transfer_active));
      body.CreateCondBr(body.CreateICmpEQ(body.CreateLoad(ptr, active), candidate), done, skip);
      body.SetInsertPoint(skip);
      auto *next = body.CreateLoad(ptr, body.CreateStructGEP(here_transfer_, candidate, transfer_next));
      candidate->addIncoming(next, skip);
      body.CreateBr(test);
      body.SetInsertPoint(done);
      body.CreateRet(candidate);
    }
    auto *head = b_.CreateLoad(b_.getPtrTy(), supplier_observation_field(supplier_pending));
    return b_.CreateCall(function, {head});
  }
  llvm::Value *observed_value(bool aggregate_value) {
    if (!reads_supplier_return_) return observed_return_->value;
    auto *transfer = visible_supplier_return();
    auto *base = b_.CreateLoad(scalar_, supplier_observation_field(supplier_value));
    auto *entry = b_.GetInsertBlock(), *pending = block("here.return.value"), *done = block("here.return.value.ready");
    b_.CreateCondBr(b_.CreateIsNotNull(transfer), pending, done);
    b_.SetInsertPoint(pending);
    auto *value = aggregate_value && transfer_bits_ ? pack_address(here_bits(transfer))
        : b_.CreateLoad(scalar_, b_.CreateStructGEP(outcome_, here_payload_slot(b_, transfer), 0));
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
    auto *selected = b_.CreatePHI(scalar_, 2);
    selected->addIncoming(base, entry);
    selected->addIncoming(value, pending);
    return selected;
  }
  void complete_cleanup(const std::function<void()> &emit, const DeferredOutcomes *deferred = nullptr,
                        llvm::Value *registration = nullptr) {
    // Suspend the pending completion while cleanup executes its own control flow.
    auto pending = completion_.transform([&](auto *place) { return load(place); });
    const auto suspended = suspend_transfer(pending.transfer);
    b_.CreateStore(b_.getInt8(0), completion_.kind);
    b_.CreateStore(integer(0), completion_.category);
    b_.CreateStore(null_pointer(), completion_.fatal);
    if (owned_failures_) b_.CreateStore(null_pointer(), completion_.failure_owner);
    if (completion_.result_owner) b_.CreateStore(null_pointer(), completion_.result_owner);
    b_.CreateStore(b_.getFalse(), completion_.has_return);
    if (protected_outcomes_) b_.CreateStore(null_pointer(), completion_.transfer);
    Control action{control_, block("cleanup.completed")};
    control_ = &action;
    const auto outer_return = observed_return_;
    if (inspected_result_ && (deferred || outer_return)) {
      auto *returned = b_.CreateICmpEQ(pending.kind, b_.getInt8(1));
      const bool valueless_result = inspected_result_->type == Type::void_type || inspected_result_->type == Type::never;
      auto *has_value = valueless_result ? b_.getFalse() : b_.CreateAnd(returned, pending.has_return);
      if (outer_return) {
        // Local cleanup can prepare a replacement. Unwinding a local failure
        // does not cancel the result suspended by an enclosing deferred entry.
        observed_return_ = ReturnObservation{
            b_.CreateOr(returned, outer_return->normal),
            b_.CreateSelect(returned, has_value, outer_return->has_value),
            b_.CreateSelect(returned, pending.value, outer_return->value)};
      } else {
        auto *normal = valueless_result || deferred->normal_fallthrough
            ? b_.CreateOr(returned, b_.CreateIsNull(pending.kind)) : returned;
        observed_return_ = ReturnObservation{normal, has_value, pending.value};
      }
      if (supplier_return_) update_supplier_observation(*observed_return_);
    }
    emit();
    observed_return_ = outer_return;
    if (reachable()) b_.CreateBr(action.exit);
    b_.SetInsertPoint(action.exit);
    control_ = action.parent;
    auto *restore = block("cleanup.preserve"), *replace = block("cleanup.replace"), *done = block("cleanup.done");
    auto *kind = load(completion_.kind);
    llvm::Value *resume = b_.CreateICmpEQ(kind, b_.getInt8(0));
    if (deferred) {
      auto *record = block("defer.failure"), *nonfailure = block("defer.nonfailure");
      b_.CreateCondBr(b_.CreateICmpEQ(kind, b_.getInt8(2)), record, nonfailure);
      b_.SetInsertPoint(record);
      if (protected_outcomes_) discard_transfer(take_pointer(b_, completion_.transfer), null_pointer());
      record_deferred_failure(*deferred, registration);
      b_.CreateBr(restore);
      b_.SetInsertPoint(nonfailure);
      retire_deferred_record(registration);
      // A return in the receiver's cleanup cannot consume its supplier's
      // pending transfer. A new transfer still has its own destination.
      llvm::Value *must_resume = b_.CreateIsNotNull(pending.fatal);
      if (protected_outcomes_) must_resume = b_.CreateOr(must_resume, b_.CreateIsNotNull(pending.transfer));
      resume = b_.CreateOr(resume, b_.CreateAnd(b_.CreateICmpEQ(kind, b_.getInt8(1)), must_resume));
    }
    b_.CreateCondBr(resume, restore, replace);
    b_.SetInsertPoint(restore);
    // A receiver-local cleanup return can itself be abandoned when the
    // suspended supplier transfer resumes.
    if (completion_.result_owner) release_result_owner(load(completion_.result_owner));
    const auto places = completion_.fields();
    const auto values = pending.fields();
    for (size_t i = 0; i < places.size(); ++i)
      if (places[i] && places[i] != completion_.transfer) b_.CreateStore(values[i], places[i]);
    b_.CreateBr(done);
    b_.SetInsertPoint(replace);
    release_failure_owner(b_, pending.failure_owner);
    release_result_owner(pending.result_owner);
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
    llvm::Value *cancel = nullptr;
    if (protected_outcomes_ && !deferred) {
      // An escaping ordinary finally failure cancels the transfer that
      // finally was completing. A catch outside it cannot revive that transfer.
      cancel = b_.CreateAnd(b_.CreateICmpEQ(pending.kind, b_.getInt8(3)),
                            b_.CreateICmpEQ(load(completion_.kind), b_.getInt8(2)));
    }
    finish_suspended_transfer(suspended, cancel);
    if (supplier_return_ && outer_return) update_supplier_observation(*outer_return);
  }
  struct DeferredClauses {
    std::span<const Expr> catches;
    const Expression *finalizer;
  };
  static DeferredClauses deferred_clauses(const Expression &expr) {
    auto clauses = std::span(expr.children).subspan(1);
    const Expression *finalizer = nullptr;
    if (clauses.back()->kind == Expression::Kind::block) {
      finalizer = clauses.back().get();
      clauses = clauses.first(clauses.size() - 1);
    }
    return {clauses, finalizer};
  }

  void visit_deferred_failures(const DeferredOutcomes &queue,
      const std::function<void(llvm::Value *, llvm::Value *, llvm::BasicBlock *)> &try_match) {
    // Consume the incoming chain once. Replacement failures go into the
    // now-empty queue and are invisible to this visit.
    const auto unmatched = empty_failures();
    auto *incoming = load(queue.pending.head);
    clear_failures(queue.pending);
    auto *entry = b_.GetInsertBlock();
    auto *scan = block("defer.catch.scan"), *test = block("defer.catch.test");
    auto *step = block("defer.catch.next"), *done = block("defer.catch.done");
    b_.CreateBr(scan);
    b_.SetInsertPoint(scan);
    auto *node = b_.CreatePHI(b_.getPtrTy(), 2);
    node->addIncoming(incoming, entry);
    b_.CreateCondBr(b_.CreateIsNull(node), done, test);

    b_.SetInsertPoint(test);
    auto *next = b_.CreateLoad(b_.getPtrTy(), failure_link(node));
    auto *failure = b_.CreateLoad(outcome_, failure_value(node));
    try_match(failure, node, step);
    append_failure(unmatched, node);
    b_.CreateBr(step);
    b_.SetInsertPoint(step);
    node->addIncoming(next, step);
    b_.CreateBr(scan);

    b_.SetInsertPoint(done);
    prepend_failures(unmatched, queue.pending);
  }
  void complete_deferred_match(const DeferredOutcomes &queue, llvm::Value *node, llvm::BasicBlock *step,
                               const std::function<void()> &emit) {
    // A match removes this occurrence. An escaping failure adds one back.
    b_.CreateStore(b_.CreateSub(load(queue.count), integer(1)), queue.count);
    complete_cleanup(emit, &queue, node);
    b_.CreateBr(step);
  }
  llvm::Value *deferred_exception(llvm::Value *failure) {
    llvm::Value *value = llvm::UndefValue::get(exception_);
    unsigned index = 0;
    for (const unsigned field : {1u, 2u, 4u, 5u, 6u})
      value = b_.CreateInsertValue(value, b_.CreateExtractValue(failure, field), index++);
    value = b_.CreateInsertValue(value, failure_object(failure), exception_object);
    if (program_->range_failures)
      value = b_.CreateInsertValue(value, b_.CreateExtractValue(failure, bounds_range_field()), exception_range);
    return value;
  }
  void emit_deferred_catch(const Expression &handler, llvm::Value *ordinary, llvm::Value *tip,
                           llvm::Value *owner, llvm::BasicBlock *done) {
    emit_selected_catch(handler, ordinary, tip, owner, done, [&] {
      emit_expression(*handler.children.front(), Discard{});
    });
  }
  void emit_deferred_handlers(const Expression &expr, const DeferredOutcomes &queue, llvm::Value *registration) {
    const auto clauses = deferred_clauses(expr);
    visit_deferred_failures(queue, [&](auto *failure, auto *node, auto *step) {
      auto *tip = deferred_exception(failure);
      auto *owner = failure_owner(failure);
      auto *ordinary = unwrap_exception(tip, owner);
      for (const auto &clause : clauses.catches) {
        const auto &handler = *clause;
        const auto &fact = checked_.at(&handler);
        auto *match = block("defer.catch.selected"), *miss = block("defer.catch.unmatched");
        b_.CreateCondBr(catch_matches(ordinary, tip, fact.type.identity), match, miss);
        b_.SetInsertPoint(match);
        complete_deferred_match(queue, node, step, [&] {
          auto *handled = block("defer.catch.handled");
          emit_deferred_catch(handler, ordinary, tip, owner, handled);
          b_.SetInsertPoint(handled);
        });
        b_.SetInsertPoint(miss);
      }
    });
    if (clauses.finalizer)
      complete_cleanup([&] { emit_expression(*clauses.finalizer, Discard{}); }, &queue, registration);
    else retire_deferred_record(registration);
  }
  llvm::Value *group_defer_result_destination(const ResultContract &contract) {
    if (contract.owns_exception()) return completion_.result_owner;
    if (!contract.aggregate_value() && !contract.native_borrow()) return nullptr;
    auto *layout = contract.native_borrow() ? native_handle_pair() : inline_layout(*contract.type);
    auto *first = slot(layout, "defer.group.result");
    auto *second = slot(layout, "defer.group.result.alternate");
    // The supplier can resume its old completion after this invocation.
    // One of these slots is always separate from that suspended snapshot.
    return b_.CreateSelect(b_.CreateICmpEQ(view_address(load(completion_.value)), first), second, first);
  }
  void apply_group_defer(const ResultContract &contract, llvm::Value *record, llvm::Value *destination,
                         llvm::Value *failure = nullptr, llvm::Value *ordinary = nullptr, llvm::Value *selected = nullptr) {
    llvm::Value *observation = llvm::Constant::getNullValue(delayed_defer_observation_);
    if (observed_return_) {
      observation = b_.CreateInsertValue(observation, observed_return_->normal, 0);
      if (!contract.owns_region() && !contract.owns_exception()) {
        observation = b_.CreateInsertValue(observation, observed_return_->has_value, 1);
        observation = b_.CreateInsertValue(observation, observed_return_->value, 2);
      }
    }
    auto *entry = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(group_defer_header(), record, 1));
    std::vector<llvm::Value *> arguments{record, observation};
    if (destination) arguments.push_back(destination);
    if (failure) arguments.insert(arguments.end(), {failure, ordinary, selected});
    auto *signature = llvm::FunctionType::get(delayed_defer_result_, argument_types(arguments), false);
    auto *result = b_.CreateCall(signature, entry, arguments);
    auto *value = propagate(b_.CreateExtractValue(result, 0));
    auto *replace = block("defer.group.replace"), *join = block("defer.group.complete");
    b_.CreateCondBr(b_.CreateExtractValue(result, 1), replace, join);
    b_.SetInsertPoint(replace);
    if (contract.aggregate_value()) value = pack_address(destination);
    if (contract.owns_region()) b_.CreateStore(view_address(value), completion_.result_owner);
    save_return(value);
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
  }
  void emit_group_defer_handlers(const ResultContract &contract, const DeferredOutcomes &queue,
                                 llvm::Value *registration) {
    auto *header = group_defer_handler_header();
    auto *selector = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(header, registration, 1));
    auto *signature = llvm::FunctionType::get(b_.getInt32Ty(), {b_.getInt64Ty(), b_.getInt64Ty()}, false);
    auto *no_match = b_.getInt32(no_deferred_clause);
    visit_deferred_failures(queue, [&](auto *failure, auto *node, auto *step) {
      auto *tip = deferred_exception(failure);
      auto *ordinary = unwrap_exception(tip, failure_owner(failure));
      auto *clause = b_.CreateCall(signature, selector, {
          b_.CreateExtractValue(ordinary, exception_category), b_.CreateExtractValue(tip, exception_category)});
      auto *match = block("defer.group.selected"), *miss = block("defer.group.unmatched");
      b_.CreateCondBr(b_.CreateICmpNE(clause, no_match), match, miss);
      b_.SetInsertPoint(match);
      auto *destination = group_defer_result_destination(contract);
      complete_deferred_match(queue, node, step, [&] {
        apply_group_defer(contract, registration, destination, failure, ordinary, clause);
      });
      b_.SetInsertPoint(miss);
    });
    auto *finalize = block("defer.group.finally"), *retire = block("defer.group.retire"), *done = block("defer.group.finished");
    auto *has_finalizer = b_.CreateLoad(b_.getInt1Ty(), b_.CreateStructGEP(header, registration, 2));
    b_.CreateCondBr(has_finalizer, finalize, retire);
    b_.SetInsertPoint(finalize);
    auto *destination = group_defer_result_destination(contract);
    complete_cleanup([&] {
      apply_group_defer(contract, registration, destination, llvm::Constant::getNullValue(outcome_),
                        llvm::Constant::getNullValue(exception_), no_match);
    }, &queue, registration);
    b_.CreateBr(done);
    b_.SetInsertPoint(retire);
    retire_deferred_record(registration);
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
  }
  void retain_deferred_failure(llvm::Value *aggregate, bool member, llvm::Value *failure, llvm::Value *owner) {
    std::vector<llvm::Type *> types{b_.getPtrTy()};
    types.insert(types.end(), 6, b_.getInt64Ty());
    types.insert(types.end(), {b_.getPtrTy(), b_.getInt64Ty()});
    std::vector<llvm::Value *> arguments{
      aggregate, integer(member), b_.CreateExtractValue(failure, 1), b_.CreateExtractValue(failure, 2),
      b_.CreateExtractValue(failure, 4), b_.CreateExtractValue(failure, 5),
      b_.CreateExtractValue(failure, 6), owner, failure_object(failure)
    };
    const char *name = "cod_lang_retain_deferred_failure";
    if (program_->range_failures) {
      name = "cod_lang_retain_deferred_failure_range";
      auto *bounds = b_.CreateExtractValue(failure, bounds_range_field());
      for (unsigned field = 0; field != bounds_range_->getNumElements(); ++field) {
        types.push_back(b_.getInt64Ty());
        arguments.push_back(b_.CreateExtractValue(bounds, field));
      }
    }
    b_.CreateCall(runtime(name, b_.getVoidTy(), types), arguments);
  }
  void clear_completion_transfer() {
    if (!protected_outcomes_) return;
    discard_transfer(take_pointer(b_, completion_.transfer), null_pointer());
  }
  struct DeferredBodyFailure {
    llvm::Value *value, *owner;
  };
  DeferredBodyFailure deferred_body_failure() {
    auto *body = current_failure();
    auto *body_owner = completion_.failure_owner;
    if (!protected_outcomes_) return {body, body_owner};
    // An incoming group failure belongs to the body, even when the
    // receiver's own exception slot is empty.
    auto *entry = b_.GetInsertBlock();
    auto *transfer = load(completion_.transfer);
    auto *inspect = block("defer.inspect.supplier"), *join = block("defer.body.failure");
    b_.CreateCondBr(b_.CreateAnd(b_.CreateNot(failed(body)), b_.CreateIsNotNull(transfer)), inspect, join);
    b_.SetInsertPoint(inspect);
    auto *kind = b_.CreateLoad(b_.getInt8Ty(), b_.CreateStructGEP(here_transfer_, transfer, 0));
    auto *incoming = b_.CreateICmpEQ(kind, b_.getInt8(static_cast<unsigned>(HereExit::failure)));
    auto *value = b_.CreateLoad(outcome_, here_payload_slot(b_, transfer));
    auto *from_transfer = b_.CreateSelect(incoming, value, body);
    auto *owner = b_.CreateSelect(incoming, transfer_failure_slot(b_, transfer), body_owner);
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
    auto *selected = b_.CreatePHI(outcome_, 2);
    selected->addIncoming(body, entry);
    selected->addIncoming(from_transfer, inspect);
    auto *selected_owner = b_.CreatePHI(b_.getPtrTy(), 2);
    selected_owner->addIncoming(body_owner, entry);
    selected_owner->addIncoming(owner, inspect);
    return {selected, selected_owner};
  }
  void finish_deferred_failures(const DeferredOutcomes &queue, const Location &at) {
    auto *count = load(queue.count);
    auto *fatal = load(queue.fatal);
    auto *has_fatal = b_.CreateIsNotNull(b_.CreateExtractValue(fatal, 3));
    auto *decide = block("defer.finish"), *done = block("defer.completed");
    b_.CreateCondBr(b_.CreateOr(has_fatal, b_.CreateICmpNE(count, integer(0))), decide, done);
    b_.SetInsertPoint(decide);
    auto *aggregate = slot(b_.getPtrTy(), "defer.aggregate");
    b_.CreateStore(null_pointer(), aggregate);
    auto *terminal = block("defer.deliver.fatal"), *test_body = block("defer.test.body");
    auto *retire = block("defer.retire.failures");
    b_.CreateCondBr(has_fatal, terminal, test_body);
    b_.SetInsertPoint(terminal);
    clear_completion_transfer();
    save_abrupt(fatal);
    b_.CreateBr(retire);

    b_.SetInsertPoint(test_body);
    const auto [body, body_owner] = deferred_body_failure();
    auto *publish = block("defer.publish");
    b_.CreateCondBr(b_.CreateIsNotNull(b_.CreateExtractValue(body, 3)), retire, publish);
    b_.SetInsertPoint(publish);
    auto *status = slot(b_.getInt64Ty(), "defer.aggregate.status");
    auto acquire = runtime("cod_lang_acquire_deferred_aggregate", b_.getPtrTy(), {b_.getInt64Ty(), b_.getPtrTy()});
    auto *owner = b_.CreateCall(acquire, {count, status});
    auto *ready = block("defer.aggregate.ready"), *unavailable = block("defer.aggregate.unavailable");
    auto *where = integer(site(at));
    b_.CreateCondBr(b_.CreateIsNotNull(owner), ready, unavailable);
    b_.SetInsertPoint(unavailable);
    clear_completion_transfer();
    save_abrupt(outcome(empty_scalar(), load(status), where, null_pointer()));
    b_.CreateBr(retire);
    b_.SetInsertPoint(ready);
    b_.CreateStore(owner, aggregate);
    auto *attach = block("defer.attach.body"), *deliver = block("defer.deliver.aggregate");
    b_.CreateCondBr(failed(body), attach, deliver);
    b_.SetInsertPoint(attach);
    retain_deferred_failure(owner, false, body, take_pointer(b_, body_owner));
    b_.CreateBr(deliver);
    b_.SetInsertPoint(deliver);
    clear_completion_transfer();
    save_abrupt(outcome(empty_scalar(), integer(deferred_aggregate_id), where, null_pointer(),
                        nullptr, nullptr, nullptr, nullptr, owner));
    b_.CreateBr(retire);

    b_.SetInsertPoint(retire);
    auto *check = block("defer.member.next"), *test = block("defer.member.test");
    auto *keep = block("defer.member.attach"), *release = block("defer.member.release");
    auto *step = block("defer.member.complete");
    auto *retained = load(aggregate);
    auto *head = load(queue.pending.head);
    b_.CreateBr(check);
    b_.SetInsertPoint(check);
    auto *node = b_.CreatePHI(b_.getPtrTy(), 2);
    node->addIncoming(head, retire);
    b_.CreateCondBr(b_.CreateIsNull(node), done, test);
    b_.SetInsertPoint(test);
    auto *failure = b_.CreateLoad(outcome_, failure_value(node));
    auto *child = failure_owner(failure);
    b_.CreateCondBr(b_.CreateIsNotNull(retained), keep, release);
    b_.SetInsertPoint(keep);
    retain_deferred_failure(retained, true, failure, child);
    b_.CreateBr(step);
    b_.SetInsertPoint(release);
    release_failure_owner(b_, child);
    b_.CreateBr(step);
    b_.SetInsertPoint(step);
    auto *next = b_.CreateLoad(b_.getPtrTy(), failure_link(node));
    retire_deferred_record(node);
    node->addIncoming(next, b_.GetInsertBlock());
    b_.CreateBr(check);
    b_.SetInsertPoint(done);
  }
  void drain(Scope &scope, const Location &at, bool has_deferred_actions = false,
             const ResultContract *group_result = nullptr, bool normal_fallthrough = false) {
    b_.SetInsertPoint(scope.cleanup);
    if (scope.group_defer_destination)
      b_.CreateStore(b_.getFalse(),
                     b_.CreateStructGEP(group_defer_destination_, scope.group_defer_destination, group_defer_open));
    else if (scope.actions.empty()) return;
    std::optional<DeferredOutcomes> failures;
    auto *next = scope.cleanup;
    if (has_deferred_actions || scope.group_defer_destination) {
      failures.emplace(empty_failures(), slot(b_.getInt64Ty(), "defer.failure.count"),
                       slot(outcome_, "defer.fatal"), normal_fallthrough);
      b_.CreateStore(integer(0), failures->count);
      b_.CreateStore(llvm::Constant::getNullValue(outcome_), failures->fatal);
      next = block("defer.next");
      b_.CreateBr(next);
      b_.SetInsertPoint(next);
    }
    auto *pop = block("defer.pop"), *done = block("defer.done"), *invalid = block("defer.invalid");
    auto *record = load(scope.head);
    b_.CreateCondBr(b_.CreateICmpEQ(record, null_pointer()), done, pop);
    b_.SetInsertPoint(pop);
    auto *previous = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(cleanup_header_, record, 0));
    auto *action = b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(cleanup_header_, record, 1));
    b_.CreateStore(previous, scope.head);
    auto *dispatch = b_.CreateSwitch(action, invalid, scope.actions.size());
    if (scope.group_defer_destination) {
      auto *run = block("defer.group.invoke");
      dispatch->addCase(integer(group_defer_action), run);
      b_.SetInsertPoint(run);
      complete_cleanup([&] {
        auto *entry = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(group_defer_header(), record, 1));
        auto *signature = llvm::FunctionType::get(outcome_, {b_.getPtrTy()}, false);
        propagate(b_.CreateCall(signature, entry, {record}));
      }, &failures.value(), record);
      b_.CreateBr(next);
    }
    if (scope.receives_delayed_group_defers) {
      auto *run = block("defer.group.delayed");
      dispatch->addCase(integer(delayed_group_defer_action), run);
      b_.SetInsertPoint(run);
      auto *destination = group_defer_result_destination(*group_result);
      complete_cleanup([&] { apply_group_defer(*group_result, record, destination); }, &failures.value(), record);
      b_.CreateBr(next);
    }
    if (scope.receives_group_defer_handlers) {
      auto *run = block("defer.group.visit");
      dispatch->addCase(integer(group_defer_handler), run);
      b_.SetInsertPoint(run);
      emit_group_defer_handlers(*group_result, failures.value(), record);
      b_.CreateBr(next);
    }
    for (size_t i = 0; i < scope.actions.size(); ++i) {
      const auto &descriptor = scope.actions[i];
      if (descriptor.action->kind == Expression::Kind::deferred) {
        if (!descriptor.layout) continue; // Preparation cannot reach registration.
        const auto &body = *descriptor.action->children.front();
        auto *run = block("defer.invoke");
        dispatch->addCase(integer(i), run);
        b_.SetInsertPoint(run);
        if (descriptor.action->binding == "fallback") emit_deferred_handlers(*descriptor.action, failures.value(), record);
        else complete_cleanup([&] {
          if (body.kind != Expression::Kind::block) invoke_deferred_call(body, descriptor, record);
          else if (descriptor.action->children.size() == 1) emit_expression(body, Discard{});
          else emit_finally(*descriptor.action, Discard{});
        }, &failures.value(), record);
        b_.CreateBr(next);
        continue;
      }
      if (descriptor.region_release) {
        auto *destroy = block("region.release");
        dispatch->addCase(integer(i), destroy);
        b_.SetInsertPoint(destroy);
        if (descriptor.effect_symbol) {
          auto *binding = symbols_.at(*descriptor.effect_symbol);
          auto *previous = b_.CreateLoad(binding->getValueType(), b_.CreateStructGEP(descriptor.layout, record, 2));
          b_.CreateStore(previous, binding);
        }
        release_result_owner(take_pointer(b_, b_.CreateStructGEP(descriptor.layout, record, 1)), true);
        b_.CreateBr(next);
        continue;
      }
      if (descriptor.exception_release) {
        auto *destroy = block("exception.release");
        dispatch->addCase(integer(i), destroy);
        b_.SetInsertPoint(destroy);
        auto *holder = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(descriptor.layout, record, 1));
        release_failure_owner(b_, take_pointer(b_, holder));
        b_.CreateBr(next);
        continue;
      }
      if (descriptor.native_constructor) {
        auto *destroy = block("native.destroy");
        dispatch->addCase(integer(i), destroy);
        b_.SetInsertPoint(destroy);
        auto *resource_address = b_.CreateStructGEP(descriptor.layout, record, 1);
        if (descriptor.effect_symbol) {
          auto *previous = b_.CreateLoad(scalar_, b_.CreateStructGEP(descriptor.layout, record, 2));
          b_.CreateStore(previous, symbols_.at(*descriptor.effect_symbol));
          resource_address = b_.CreateStructGEP(native_handle_pair(), resource_address, 0);
        }
        auto *resource = b_.CreateLoad(b_.getInt64Ty(), resource_address);
        const auto &handle = program_->native_constructors.at(*descriptor.native_constructor).handle;
        b_.CreateCall(runtime(native_destroy_name(handle), b_.getVoidTy(), {b_.getInt64Ty()}), {resource});
        b_.CreateBr(next);
        continue;
      }
      throw std::logic_error("missing compiled cleanup operation");
    }
    b_.SetInsertPoint(invalid);
    save_abrupt(outcome(empty_scalar(), integer(exception_id(ExceptionCategory::unsound_runtime_typing)), integer(0), null_pointer()));
    b_.CreateBr(next);
    b_.SetInsertPoint(done);
    if (failures) finish_deferred_failures(*failures, at);
  }
  llvm::Value *sequence(std::span<const Expr> expressions, ResultUse use) {
    llvm::Value *value = empty_scalar();
    for (size_t i = 0; i < expressions.size(); ++i) {
      if (!reachable()) break;
      value = emit_expression(*expressions[i], i + 1 == expressions.size() ? use : Discard{});
    }
    return value;
  }
  void collect_effects(const Expression &expr, std::set<size_t> &symbols) const {
    using K = Expression::Kind;
    if (expr.kind == K::callable) return;
    if (expr.kind == K::effect || expr.kind == K::procedure_effect) {
      const auto effect = checked_.operations->find(&expr);
      if (effect != checked_.operations->end() && effect->second.publishes_effect && !effect->second.native_acquisition &&
          !program_->symbols.at(*effect->second.symbol).region_resource())
        symbols.insert(*effect->second.symbol);
    }
    const size_t children = expr.loop() ? expr.loop_body_index() : expr.children.size();
    for (size_t i = 0; i < children; ++i) collect_effects(*expr.children[i], symbols);
  }
  struct SavedEffect {
    size_t symbol;
    llvm::Value *value;
    llvm::Value *present = nullptr;
  };
  using SavedEffects = std::vector<SavedEffect>;
  SavedEffects save_effects(const std::vector<const Expression *> &expressions) {
    std::set<size_t> symbols;
    for (const auto *expr : expressions) collect_effects(*expr, symbols);
    SavedEffects saved;
    for (const auto id : symbols) {
      auto *binding = symbols_.at(id);
      saved.push_back({id, b_.CreateLoad(binding->getValueType(), binding, "effect.previous")});
    }
    return saved;
  }
  void restore_effects(const SavedEffects &saved) {
    for (const auto &effect : saved) {
      if (!effect.present) {
        b_.CreateStore(effect.value, symbols_.at(effect.symbol));
        continue;
      }
      auto *restore = block("scoped.replay.restore");
      auto *next = block("scoped.replay.restored");
      b_.CreateCondBr(effect.present, restore, next);
      b_.SetInsertPoint(restore);
      b_.CreateStore(effect.value, symbols_.at(effect.symbol));
      b_.CreateBr(next);
      b_.SetInsertPoint(next);
    }
  }
  llvm::Value *finish_effect(const CheckedOperation &effect, llvm::Value *value) {
    if (effect.publishes_effect) b_.CreateStore(value, symbols_.at(*effect.symbol));
    return empty_scalar();
  }
  llvm::StructType *reference_effect_layout() {
    return llvm::StructType::get(context_, {scalar_, b_.getPtrTy()});
  }
  llvm::Value *reference_effect_value(llvm::Value *target, llvm::Value *owner) {
    auto *value = b_.CreateInsertValue(llvm::PoisonValue::get(reference_effect_layout()), target, 0);
    return b_.CreateInsertValue(value, owner, 1);
  }
  // Keep the tagged word and the supplying owner together. As with
  // ordinary lexical loans a position has tag zero. A fixed view keeps
  // its direct tag even when its owner also supplies movable storage.
  struct CurrentWord {
    llvm::Value *payload;
    llvm::Value *owner;
  };
  CurrentWord current_word(llvm::Value *cell) {
    return {b_.CreateExtractValue(cell, 0), b_.CreateExtractValue(cell, 1)};
  }
  llvm::Value *word_controller(CurrentWord word) {
    auto *relative = b_.CreateIsNull(b_.CreateExtractValue(word.payload, 1));
    return b_.CreateSelect(relative, lexical_span(word.owner), null_pointer());
  }
  llvm::Value *word_address(CurrentWord word) {
    return resolve_selection(word_controller(word), b_.CreateExtractValue(word.payload, 0), integer(8), true);
  }
  llvm::Value *prepare_word_effect(const Expression &source) {
    const auto &input = ungrouped_expression(source);
    const auto &fact = checked_.at(&input);
    if (input.kind == Expression::Kind::name && fact.binding) {
      const auto &binding = bindings_.at(*fact.binding);
      if (const auto *loan = binding.reference()) {
        const auto *lexical = std::get_if<LexicalOwner>(&loan->owner);
        if (lexical && !loan->may_be_direct && loan->type == Type::uint64) {
          const auto target = select_target(*loan);
          return reference_effect_value(b_.CreateInsertValue(empty_scalar(), target.offset, 0),
                                        owner_identity(lexical->role, input.at));
        }
      } else if (lexical_span_frame_ && lexical_span_frame_->fixed_word_inputs.contains(*fact.binding)) {
        return reference_effect_value(pack_view(binding_address(*fact.binding, fact.place), input), selected_owner(input));
      } else if (fact.place && storage_.at(*fact.place) &&
                 std::holds_alternative<std::monostate>(binding.place)) {
        return reference_effect_value(pack_view(storage_.at(*fact.place), input), selected_owner(input));
      }
    }
    if (input.kind == Expression::Kind::symbol && fact.symbol && program_->symbols.at(*fact.symbol).word_reference()) {
      auto *cell = symbols_.at(*fact.symbol);
      return b_.CreateLoad(cell->getValueType(), cell, "effect.word.copy");
    }
    implementation_gap(input.at, "an installed word needs a checked lexical position or fixed cell");
  }
  llvm::Value *prepare_effect_value(const Expression &effect, const CheckedOperation &fact) {
    const auto &source = *effect.children.front();
    const auto &symbol = program_->symbols.at(*fact.symbol);
    if (symbol.reference) {
      if (symbol.word_reference() && checked_.at(&source).type != Type::never) return prepare_word_effect(source);
      if (!symbol.reference_region) {
        const auto selected = prepare_reference(source);
        return reachable() ? reference_effect_value(pack_view(selected.address, source), selected.owner) : nullptr;
      }
      auto *target = emit_expression(source, Projection::target);
      return reachable() ? pack_view(target, source) : nullptr;
    }
    auto *value = emit_expression(source);
    return reachable() ? convert_result(effect, source, value) : nullptr;
  }
  llvm::Value *complete_effect_value(const CheckedOperation &fact, llvm::Value *target) {
    const auto region = program_->symbols.at(*fact.symbol).reference_region;
    if (!fact.publishes_effect || !region) return target;
    // The trusted input's target belongs to this selector at publication.
    // This is also the actual owner of a prepared null.
    auto *selector = symbols_.at(*region);
    auto *owner = b_.CreateLoad(selector->getValueType(), selector, "effect.reference.owner");
    return reference_effect_value(target, owner);
  }
  llvm::Value *emit_effect_group(const Expression &group) {
    std::vector<std::pair<const CheckedOperation *, llvm::Value *>> prepared;
    for (const auto &member : group.children) {
      const auto &operation = checked_.at(member.get());
      auto *value = prepare_effect_value(*member, operation);
      if (!reachable()) return nullptr;
      prepared.emplace_back(&operation, value);
    }
    for (auto &[operation, value] : prepared) value = complete_effect_value(*operation, value);
    for (const auto &[operation, value] : prepared) finish_effect(*operation, value);
    return empty_scalar();
  }
  void call_scope(const CheckedMethod &method, const CheckedInstance &instance) {
    const auto *delayed = method.delayed_defer;
    const auto *root = delayed ? (delayed->children.size() == 1 ? delayed->children.front().get() : delayed)
                               : method.source->body.get();
    const auto &at = delayed ? delayed->at : method.source->at;
    const auto &result = *instance.result.type;
    const bool ordinary_completion = !delayed;
    const bool supplies_value = method.here_group && result != Type::void_type;
    Scope scope{scope_, block("scope.cleanup"), slot(b_.getPtrTy(), "defer.head"), {}};
    Control control{control_, scope.cleanup};
    control_ = &control;
    scope_ = &scope;
    b_.CreateStore(null_pointer(), scope.head);
    if (instance.receives_group_defers) {
      scope.receives_delayed_group_defers = instance.receives_delayed_group_defers;
      scope.receives_group_defer_handlers = instance.receives_group_defer_handlers;
      scope.group_defer_destination = slot(group_defer_destination_, "supplier.defer.destination");
      b_.CreateStore(scope.head,
                     b_.CreateStructGEP(group_defer_destination_, scope.group_defer_destination, group_defer_head));
      b_.CreateStore(b_.getTrue(),
                     b_.CreateStructGEP(group_defer_destination_, scope.group_defer_destination, group_defer_open));
    }
    collect_cleanup(*root, scope);
    const auto effects = save_effects({root});
    if (delayed && delayed->binding == "fallback") {
      const auto count = function_->arg_size();
      emit_group_defer_clause(*delayed, function_->getArg(count - 3), function_->getArg(count - 2), function_->getArg(count - 1));
    } else if (delayed && delayed->children.size() > 1)
      emit_finally(*delayed, Discard{});
    else {
      const bool borrowed = supplies_value && instance.result.borrowed();
      const bool aggregate = supplies_value && instance.result.aggregate_value();
      const auto *tail = aggregate ? root->children.back().get() : nullptr;
      const bool reads_view = tail && checked_.at(tail).view;
      const auto projection = borrowed || reads_view ? Projection::target : Projection::value;
      auto *value = emit_expression(*root, supplies_value ? ResultUse{Receive{projection}} : Discard{});
      if (supplies_value && reachable()) {
        if (aggregate) {
          if (reads_view) value = checked_address(value, *tail, tail->at);
          save_return(snapshot_return_bits(result, value));
        } else if (borrowed && lexical_span_frame_ && lexical_span_frame_->scalar_result) {
          b_.CreateStore(pack_lexical_result(value), completion_.value);
        } else b_.CreateStore(borrowed ? pack_view(value, result) :
                              convert_value(value, checked_.at(root).type, result), completion_.value);
      }
    }
    if (reachable()) {
      if (ordinary_completion && method.source->returns_void_at_end(result)) save_return(empty_scalar());
      b_.CreateBr(scope.cleanup);
    }
    if (case_scan_request_) {
      b_.SetInsertPoint(scope.cleanup);
      auto *kind = load(completion_.kind);
      auto *scan = b_.CreateICmpEQ(kind, b_.getInt8(CompletionKind::case_scan));
      b_.CreateStore(scan, case_scan_request_);
      b_.CreateStore(b_.CreateSelect(scan, b_.getInt8(0), kind), completion_.kind);
      // The drain loops through its own header for every action. Only
      // arrival from the body can set the pending scan request.
      auto *draining = block("scope.drain");
      b_.CreateBr(draining);
      scope.cleanup = draining;
    }
    drain(scope, at, instance.has_deferred_actions, &instance.result,
          ordinary_completion && method.source->ordinary_procedure());
    restore_effects(effects);
    if (lexical_allocations_) {
      if (lexical_span_frame_ && lexical_span_frame_->owns_span) {
        auto release = runtime("cod_lang_lexical_span_release", b_.getVoidTy(), {b_.getPtrTy()});
        b_.CreateCall(release, {lexical_span(lexical_allocations_)});
      }
      auto *head = b_.CreateLoad(b_.getPtrTy(), lexical_allocations_);
      auto *release_storage = block("storage.release"), *done = block("storage.released");
      b_.CreateCondBr(b_.CreateIsNotNull(head), release_storage, done);
      b_.SetInsertPoint(release_storage);
      auto release = runtime("cod_lang_lexical_allocations_release", b_.getVoidTy(), {b_.getPtrTy()});
      b_.CreateCall(release, {head});
      b_.CreateBr(done);
      b_.SetInsertPoint(done);
    }
    scope_ = scope.parent; control_ = control.parent;
    if (ordinary_completion && method.source->completion_requires_return(result)) {
      auto *missing = block("return.missing");
      auto *unprepared = b_.CreateICmpEQ(load(completion_.kind), b_.getInt8(0));
      if (case_scan_request_) unprepared = b_.CreateAnd(unprepared, b_.CreateNot(load(case_scan_request_)));
      b_.CreateCondBr(unprepared, missing, finish_);
      b_.SetInsertPoint(missing);
      save_abrupt(outcome(empty_scalar(), integer(exception_id(ExceptionCategory::missing_return)), integer(site(at)), null_pointer()));
    }
    b_.CreateBr(finish_);
  }
  std::vector<llvm::Value *> prepare_native_constructor(const CheckedOperation::NativeAcquisition &plan) {
    const auto &expr = *plan.initializer;
    const auto &inputs = program_->native_constructors.at(plan.constructor).inputs;
    std::vector<llvm::Value *> arguments;
    for (size_t i = 0; i < inputs.size(); ++i) {
      const auto &type = inputs[i].type;
      const auto &operand = *expr.children[i];
      const bool handle = type.kind == Type::c_type_marker;
      auto *value = handle ? emit_expression(operand, Projection::target) : native_scalar_argument(operand, type);
      if (!reachable()) return {};
      if (handle && i + 1 < inputs.size()) value = snapshot_native_handle(value);
      arguments.push_back(value);
    }
    return arguments;
  }

  void invoke_native_constructor(const CheckedOperation::NativeAcquisition &plan,
                                 std::vector<llvm::Value *> arguments, llvm::Value *resource,
                                 llvm::Value *parent = nullptr) {
    const auto &expr = *plan.initializer;
    const auto &constructor = program_->native_constructors.at(plan.constructor);
    if (parent) arguments.insert(arguments.begin(), parent);
    arguments.push_back(resource);
    llvm::AllocaInst *error = nullptr;
    const CheckedSchema *failure = nullptr;
    if (constructor.failure) {
      failure = &program_->schemas.at(*program_->exception_types.at(constructor.failure->identity).schema);
      std::vector<llvm::Type *> fields;
      for (const auto &field : failure->fields) fields.push_back(c_scalar_type(field.type));
      if (fields.empty()) fields.push_back(b_.getInt8Ty());
      error = slot(llvm::StructType::get(context_, fields), "native.failure.payload");
      arguments.push_back(error);
    }
    const auto types = argument_types(arguments);
    auto *status = b_.CreateCall(runtime(native_construct_name(constructor.handle), b_.getInt32Ty(), types), arguments);
    for (size_t i = 0; i < constructor.inputs.size(); ++i) {
      const auto position = i + (parent ? 1 : 0);
      if (types[position] == b_.getInt8Ty())
        extend_native_byte(status, position, constructor.inputs[i].type);
    }
    auto *ready = block("native.acquired"), *invalid = block("native.invalid");
    auto *select = b_.CreateSwitch(status, invalid, 1 + bool(failure));
    select->addCase(b_.getInt32(static_cast<unsigned>(NativeStatus::ok)), ready);
    if (failure) {
      auto *failed = block("native.failure");
      select->addCase(b_.getInt32(static_cast<unsigned>(NativeStatus::failure)), failed);
      b_.SetInsertPoint(failed);
      auto *native_layout = llvm::cast<llvm::StructType>(error->getAllocatedType());
      raise_constructed_exception(expr.at, constructor.failure->identity, [&](llvm::StructType *layout, llvm::Value *payload, llvm::Value *) {
        for (size_t i = 0; i < failure->fields.size(); ++i) {
          const auto &type = failure->fields[i].type;
          llvm::Value *value = b_.CreateLoad(c_scalar_type(type), b_.CreateStructGEP(native_layout, error, i));
          if (type == Type::boolean) value = b_.CreateTrunc(value, b_.getInt1Ty());
          b_.CreateStore(value, b_.CreateStructGEP(layout, payload, i));
        }
      });
    }
    b_.SetInsertPoint(invalid);
    fail_path(ExceptionCategory::system, expr.at, b_.CreateGlobalString(location_text(expr.at) + ": invalid C constructor completion"));
    b_.SetInsertPoint(ready);
  }
  llvm::Value *acquire_native_handle(const Expression &binding, const CheckedOperation &fact) {
    const auto &plan = *fact.native_acquisition;
    auto arguments = prepare_native_constructor(plan);
    if (!reachable()) return nullptr;
    auto *resource = storage_.at(fact.place.value());
    invoke_native_constructor(plan, std::move(arguments), resource);
    const auto action = std::ranges::find_if(scope_->actions, [&](const auto &item) {
      return item.action == &binding && item.native_constructor == plan.constructor;
    });
    if (action == scope_->actions.end()) throw std::logic_error("uncollected native handle release");
    // Direct declarations execute once per owning scope activation. Their
    // cleanup record is already reserved when native acquisition succeeds.
    auto *record = slot(action->layout, "native.cleanup");
    prepare_cleanup_record(scope_->head, record, std::distance(scope_->actions.begin(), action));
    b_.CreateStore(load(resource), b_.CreateStructGEP(action->layout, record, 1));
    b_.CreateStore(record, scope_->head);
    return empty_scalar();
  }
  llvm::Value *replay_presence(const std::set<ReplayCondition> &conditions) {
    auto *present = block("scoped.capture.present");
    auto *ready = block("scoped.capture.decided");
    for (const auto &term : conditions) {
      auto *next = block("scoped.capture.next.condition");
      for (const auto test : term) {
        auto *record = b_.CreateLoad(b_.getPtrTy(), symbols_.at(test.symbol), "scoped.capture.selector");
        auto *selected = block("scoped.capture.select");
        b_.CreateCondBr(b_.CreateIsNotNull(record), selected, next);
        b_.SetInsertPoint(selected);
        auto *ordinal = b_.CreateLoad(b_.getInt64Ty(), record, "scoped.capture.ordinal");
        auto *matched = block("scoped.capture.matched");
        b_.CreateCondBr(b_.CreateICmpEQ(ordinal, integer(test.plan)), matched, next);
        b_.SetInsertPoint(matched);
      }
      b_.CreateBr(present);
      b_.SetInsertPoint(next);
    }
    auto *absent = b_.GetInsertBlock();
    b_.CreateBr(ready);
    b_.SetInsertPoint(present);
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *result = b_.CreatePHI(b_.getInt1Ty(), 2, "scoped.capture.enabled");
    result->addIncoming(b_.getFalse(), absent);
    result->addIncoming(b_.getTrue(), present);
    return result;
  }
  llvm::StructType *scoped_effect_layout(const ScopedHandlerPlan &plan) {
    std::vector<llvm::Type *> fields{b_.getInt64Ty()};
    if (plan.target.kind == ScopedHandlerTarget::frame) {
      const auto method = program_->instances.at(plan.target.id).method;
      const auto &target = program_->methods.at(method);
      const auto &call = call_layouts_.at(method);
      const auto explicit_inputs = target.scope_inputs->named->explicit_parameters;
      fields.insert(fields.end(), call.operands - explicit_inputs, scalar_);
      fields.insert(fields.end(), call.owners, b_.getPtrTy());
      fields.insert(fields.end(), call.allocation_owners.size(), allocation_capability_);
    }
    for (const auto symbol : plan.replay)
      fields.push_back(symbols_.at(symbol)->getValueType());
    for (const auto &[symbol, conditions] : plan.conditional_replay) {
      fields.push_back(b_.getInt1Ty());
      fields.push_back(symbols_.at(symbol)->getValueType());
    }
    return llvm::StructType::get(context_, fields);
  }
  llvm::Value *install_scoped_effect(const Expression &expr, const CheckedOperation &operation) {
    if (!operation.publishes_effect) return empty_scalar();
    const auto id = *operation.installs_handler;
    const auto &plan = program_->handler_plans.at(id);
    auto *layout = scoped_effect_layout(plan);
    auto *record = slot(layout, "scoped.effect.activation");
    unsigned field = 1;
    for (size_t i = 0; i < operation.arguments.size(); ++i) {
      const auto &input = operation.argument(expr, i);
      if (plan.target.kind == ScopedHandlerTarget::frame) {
        const auto &handler = program_->instances.at(plan.target.id);
        const auto first = program_->methods.at(handler.method).scope_inputs->named->explicit_parameters;
        auto *selection = capture_loan(input, handler, first + i);
        if (!reachable()) return nullptr;
        b_.CreateStore(selection, b_.CreateStructGEP(layout, record, field++));
        continue;
      }
      const auto projection = operation.arguments[i].binding_slot ? Projection::slot : Projection::target;
      auto *address = emit_expression(input, projection);
      if (!reachable()) return nullptr;
      b_.CreateStore(pack_view(address, input), b_.CreateStructGEP(layout, record, field++));
    }
    if (plan.target.kind == ScopedHandlerTarget::frame) {
      const auto method = program_->instances.at(plan.target.id).method;
      for (const auto &[owner, input] : input_frame(method).owners) {
        auto *identity = owner_identity(operation.owner_arguments.at(null_target - 1 - owner), expr.at);
        b_.CreateStore(identity, b_.CreateStructGEP(layout, record, field++));
      }
      for (const auto role : call_layouts_.at(method).allocation_owners) {
        auto *capability = allocation_capability(operation.allocator_arguments->at(role));
        b_.CreateStore(capability, b_.CreateStructGEP(layout, record, field++));
      }
    }
    for (const auto symbol : plan.replay) {
      auto *binding = symbols_.at(symbol);
      auto *saved = b_.CreateLoad(binding->getValueType(), binding, "scoped.replay.capture");
      b_.CreateStore(saved, b_.CreateStructGEP(layout, record, field++));
    }
    for (const auto &[symbol, conditions] : plan.conditional_replay) {
      auto *present = replay_presence(conditions);
      b_.CreateStore(present, b_.CreateStructGEP(layout, record, field++));
      auto *capture = block("scoped.capture.binding");
      auto *next = block("scoped.capture.complete");
      b_.CreateCondBr(present, capture, next);
      b_.SetInsertPoint(capture);
      auto *binding = symbols_.at(symbol);
      auto *saved = b_.CreateLoad(binding->getValueType(), binding, "scoped.replay.capture");
      b_.CreateStore(saved, b_.CreateStructGEP(layout, record, field++));
      b_.CreateBr(next);
      b_.SetInsertPoint(next);
    }
    if (field != layout->getNumElements()) throw std::logic_error("invalid scoped effect activation layout");
    b_.CreateStore(integer(id), b_.CreateStructGEP(layout, record, 0));
    b_.CreateStore(record, symbols_.at(*operation.symbol));
    return empty_scalar();
  }
  llvm::Value *apply_scoped_handler(const ScopedHandlerPlan &plan, size_t callee, bool replaying,
                                    llvm::Value *record, std::vector<llvm::Value *> arguments,
                                    llvm::Value *destination) {
    auto *layout = scoped_effect_layout(plan);
    const auto &replay = plan.replay;
    const auto inputs = layout->getNumElements() - replay.size() - 2 * plan.conditional_replay.size();
    for (unsigned field = 1; field < inputs; ++field)
      arguments.push_back(b_.CreateLoad(layout->getElementType(field), b_.CreateStructGEP(layout, record, field)));
    if (destination) arguments.push_back(destination);
    SavedEffects previous;
    if (replaying) {
      auto field = inputs;
      for (const auto symbol : replay) {
        auto *binding = symbols_.at(symbol);
        auto *type = binding->getValueType();
        previous.push_back({symbol, b_.CreateLoad(type, binding, "scoped.replay.previous")});
        auto *saved = b_.CreateLoad(type, b_.CreateStructGEP(layout, record, field++));
        b_.CreateStore(saved, binding);
      }
      for (const auto &[symbol, conditions] : plan.conditional_replay) {
        auto *binding = symbols_.at(symbol);
        auto *type = binding->getValueType();
        auto *present = b_.CreateLoad(b_.getInt1Ty(), b_.CreateStructGEP(layout, record, field++));
        auto *absent = b_.GetInsertBlock();
        auto *overlay = block("scoped.replay.overlay");
        auto *next = block("scoped.replay.applied");
        b_.CreateCondBr(present, overlay, next);
        b_.SetInsertPoint(overlay);
        auto *prior = b_.CreateLoad(type, binding, "scoped.replay.previous");
        auto *saved = b_.CreateLoad(type, b_.CreateStructGEP(layout, record, field++));
        b_.CreateStore(saved, binding);
        b_.CreateBr(next);
        b_.SetInsertPoint(next);
        auto *value = b_.CreatePHI(type, 2);
        value->addIncoming(llvm::PoisonValue::get(type), absent);
        value->addIncoming(prior, overlay);
        previous.push_back({symbol, value, present});
      }
    }
    // The raw outcome returns after the selected body's cleanup has run.
    // Restore the caller before propagating any abrupt outcome.
    auto *result = invoke_prepared_native(methods_.at(program_->instances.at(callee).method), arguments);
    restore_effects(previous);
    return result;
  }
  llvm::Value *invoke_scoped_effect(const Expression &expr, const CheckedOperation &invocation) {
    const auto symbol = *invocation.symbol;
    auto *record = b_.CreateLoad(b_.getPtrTy(), symbols_.at(symbol), "scoped.effect.selected");
    std::vector<llvm::Value *> arguments;
    for (size_t i = 0; i < invocation.argument_count(expr); ++i) {
      arguments.push_back(prepare_argument(expr, i));
      if (!reachable()) return nullptr;
    }
    auto *valid = block("scoped.effect.installed"), *missing = block("scoped.effect.unbound");
    b_.CreateCondBr(b_.CreateIsNotNull(record), valid, missing);
    b_.SetInsertPoint(missing);
    fail_path(ExceptionCategory::unsound_runtime_typing, expr.at);
    b_.SetInsertPoint(valid);
    const bool replaying = expr.kind == Expression::Kind::perform;
    auto *destination = invocation.aggregate_value() ? slot(inline_layout(invocation.type), "aggregate.result") : nullptr;
    llvm::Value *result;
    if (const auto id = invocation.invokes_handler->plan) {
      result = apply_scoped_handler(program_->handler_plans.at(*id), invocation.callee.value(),
                                    replaying, record, std::move(arguments), destination);
    } else {
      const auto &arms = invocation.invokes_handler->arms;
      auto *ready = block("scoped.effect.dispatched");
      auto *ordinal = b_.CreateLoad(b_.getInt64Ty(), record, "scoped.effect.plan");
      auto *select = b_.CreateSwitch(ordinal, missing, arms.size());
      b_.SetInsertPoint(ready);
      auto *outcome = b_.CreatePHI(outcome_, arms.size());
      for (const auto &arm : arms) {
        auto *entry = block("scoped.effect.invoke");
        select->addCase(b_.getInt64(arm.plan), entry);
        b_.SetInsertPoint(entry);
        auto adapted = arguments;
        for (const auto &conversion : arm.adaptations) {
          auto &value = adapted.at(conversion.argument);
          value = convert_value(value, invocation.arguments.at(conversion.argument).type, conversion.target);
        }
        const auto &plan = program_->handler_plans.at(arm.plan);
        auto *raw = apply_scoped_handler(plan, arm.callee, replaying, record, std::move(adapted), destination);
        outcome->addIncoming(raw, b_.GetInsertBlock());
        b_.CreateBr(ready);
      }
      b_.SetInsertPoint(ready);
      result = outcome;
    }
    auto *value = propagate(result, invocation.type != Type::never);
    return destination ? destination : value;
  }
  llvm::Value *region_address(llvm::Value *owner, llvm::Value *offset, llvm::Value *size) {
    auto address = runtime("cod_lang_region_address", b_.getPtrTy(),
        {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()});
    return b_.CreateCall(address, {owner, offset, size});
  }
  llvm::Value *regional_locator(llvm::Value *owner, llvm::Value *address, uint64_t absent = UINT64_MAX) {
    auto *base = region_address(owner, integer(0), integer(0));
    auto *offset = b_.CreateSub(b_.CreatePtrToInt(address, b_.getInt64Ty()),
                               b_.CreatePtrToInt(base, b_.getInt64Ty()));
    return b_.CreateSelect(b_.CreateIsNull(address), integer(absent), offset);
  }
  llvm::Value *pack_lexical_result(llvm::Value *target) {
    auto *owner = lexical_span(owner_identities_.at(*lexical_span_frame_->scalar_result));
    return b_.CreateInsertValue(empty_scalar(), regional_locator(owner, target), 0);
  }
  llvm::Value *load_graph_edge(llvm::Value *field, llvm::Value *owner) {
    auto *short_edge = block("graph.edge.i32"), *long_edge = block("graph.edge.i64");
    auto *ready = block("graph.edge.loaded");
    b_.CreateCondBr(graph_is_narrow(owner), short_edge, long_edge);
    b_.SetInsertPoint(short_edge);
    auto *small = b_.CreateZExt(b_.CreateLoad(b_.getInt32Ty(), field), b_.getInt64Ty());
    b_.CreateBr(ready);
    b_.SetInsertPoint(long_edge);
    auto *large = b_.CreateLoad(b_.getInt64Ty(), field);
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *offset = b_.CreatePHI(b_.getInt64Ty(), 2);
    offset->addIncoming(small, short_edge);
    offset->addIncoming(large, long_edge);
    return offset;
  }
  void store_graph_edge(llvm::Value *field, llvm::Value *owner, llvm::Value *offset) {
    auto *short_edge = block("graph.edge.i32"), *long_edge = block("graph.edge.i64");
    auto *ready = block("graph.edge.stored");
    b_.CreateCondBr(graph_is_narrow(owner), short_edge, long_edge);
    b_.SetInsertPoint(short_edge);
    b_.CreateStore(b_.CreateTrunc(offset, b_.getInt32Ty()), field);
    b_.CreateBr(ready);
    b_.SetInsertPoint(long_edge);
    b_.CreateStore(offset, field);
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
  }
  llvm::Type *regional_field_target_layout(const Type &type) {
    if (text_type(type)) return b_.getInt64Ty();
    if (type.kind == Type::product) return regional_product_layout(type.identity);
    if (type.kind == Type::array) return array_header_;
    if (type.kind == Type::sum) return sum_layout(type.identity, true).storage;
    return inline_layout(type);
  }
  GraphLayout graph_target_layout(const Type &type) {
    if (type.kind == Type::product) return graph_product_layout(type.identity);
    if (type.kind == Type::sum) return graph_sum_layout(type.identity);
    auto *layout = regional_field_target_layout(type);
    return {layout, layout};
  }
  llvm::Value *graph_target(llvm::Value *owner, llvm::Value *offset, const Type &type) {
    auto *entry = b_.GetInsertBlock();
    auto *present = block("graph.edge.present"), *joined = block("graph.edge.target");
    b_.CreateCondBr(b_.CreateICmpNE(offset, integer(0)), present, joined);
    b_.SetInsertPoint(present);
    auto *address = region_address(owner, offset, graph_size(graph_target_layout(type), owner));
    auto *resolved = b_.GetInsertBlock();
    b_.CreateBr(joined);
    b_.SetInsertPoint(joined);
    auto *target = b_.CreatePHI(b_.getPtrTy(), 2);
    target->addIncoming(null_pointer(), entry);
    target->addIncoming(address, resolved);
    return target;
  }
  llvm::Value *graph_root_offset(llvm::Value *owner) {
    auto root = runtime("cod_lang_graph_region_root_offset", b_.getInt64Ty(), {b_.getPtrTy()});
    return b_.CreateCall(root, {owner});
  }
  llvm::Value *graph_root_address(llvm::Value *owner, GraphLayout layout) {
    return region_address(owner, graph_root_offset(owner), graph_size(layout, owner));
  }
  llvm::Value *regional_target(llvm::Value *owner, llvm::Value *offset, llvm::Type *layout,
                               llvm::Value *relative_to = nullptr) {
    auto *entry = b_.GetInsertBlock();
    auto *present = block("region.field.present"), *join = block("region.field.target");
    const auto empty = relative_to ? std::uint64_t{0} : UINT64_MAX;
    b_.CreateCondBr(b_.CreateICmpNE(offset, integer(empty)), present, join);
    b_.SetInsertPoint(present);
    if (relative_to) offset = b_.CreateAdd(regional_locator(owner, relative_to), offset);
    const auto bytes = module_.getDataLayout().getTypeAllocSize(layout).getFixedValue();
    auto *address = region_address(owner, offset, integer(bytes));
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
    auto *target = b_.CreatePHI(b_.getPtrTy(), 2);
    target->addIncoming(null_pointer(), entry);
    target->addIncoming(address, present);
    return target;
  }
  llvm::Value *load_regional_field(llvm::Value *owner, llvm::Value *slot, const CheckedSchema::Field &field) {
    return graph_target(owner, load_graph_edge(slot, owner), field.type);
  }
  llvm::Value *reserve_regional_row(llvm::Value *owner, llvm::Type *layout, const Location &at) {
    const auto &target = module_.getDataLayout();
    const auto bytes = target.getTypeAllocSize(layout).getFixedValue();
    auto *offset = reserve_region_extent(owner, integer(bytes), target.getABITypeAlign(layout).value(), at);
    return region_address(owner, offset, integer(bytes));
  }
  llvm::Value *reserve_graph_row(llvm::Value *owner, GraphLayout layout, const Location &at) {
    auto *alignment = graph_alignment(layout, owner);
    auto *bytes = graph_size(layout, owner);
    return region_address(owner, reserve_region_extent(owner, bytes, alignment, at), bytes);
  }
  llvm::Value *allocate_aggregate(const Expression &expr, llvm::Type *layout, llvm::Value *region = nullptr) {
    if (region) return reserve_regional_row(region, layout, expr.at);
    const auto &fact = checked_.at(&expr);
    if (!fact.lexical_row_allocator) return storage_.at(fact.place.value());
    const auto &data = module_.getDataLayout();
    auto *capability = allocation_capability(*fact.lexical_row_allocator);
    auto *owner = b_.CreateExtractValue(capability, 1);
    auto *bytes = integer(data.getTypeAllocSize(layout).getFixedValue());
    return allocate_lexical_extent(owner, bytes, data.getABITypeAlign(layout).value(), expr.at);
  }
  struct PreparedTextLoan {
    llvm::Value *text = nullptr, *owner = nullptr, *offset = nullptr, *extent = nullptr;
  };
  PreparedTextLoan retain_text_loan(const Expression &written, llvm::Value *address, llvm::Value *selected_owner) {
    const auto &fact = checked_.at(&written);
    auto *owner = fact.regional_storage ? selected_owner : native_region_owner(written);
    if (llvm::isa<llvm::ConstantPointerNull>(owner)) return {address};
    return {address, owner, regional_locator(owner, address),
            b_.CreateAdd(text_size(b_, address), integer(sizeof(std::uint64_t) + 1))};
  }
  llvm::Value *resolve_text_loan(const PreparedTextLoan &loan) {
    if (!loan.owner) return loan.text;
    auto *current = region_address(loan.owner, loan.offset, loan.extent);
    return b_.CreateSelect(b_.CreateIsNull(loan.owner), loan.text, current);
  }
  PreparedTextLoan prepare_dbmr_path(const Expression &written) {
    const auto selection = prepare_reference(written);
    if (!reachable()) return {};
    const auto &fact = checked_.at(&written);
    if (fact.type == Type::string && ungrouped_expression(written).kind != Expression::Kind::string_literal)
      check_c_string(selection.address, written.at);
    return retain_text_loan(written, selection.address, selection.owner);
  }
  llvm::Value *dbmr_path_bytes(const PreparedTextLoan &path) {
    return text_bytes(b_, resolve_text_loan(path));
  }
  llvm::GlobalVariable *dbmr_schema(const Type &root, bool narrow, const Location &at) {
    const auto key = std::pair{root.identity, narrow};
    if (const auto found = dbmr_schemas_.find(key); found != dbmr_schemas_.end()) return found->second;
    auto *schema = DbmrSchemaEmission(*program_, module_, narrow, at).emit(root,
        [&](const Type &type, bool backed) -> llvm::Type * {
          if (type.kind == Type::array) return array_header_;
          if (backed) return regional_product_layout(type.identity, narrow);
          return inline_layout(type);
        });
    dbmr_schemas_.emplace(key, schema);
    return schema;
  }
  llvm::Value *dbmr_schema_for_width(const Type &root, llvm::Value *width, const Location &at) {
    return b_.CreateSelect(b_.CreateICmpEQ(width, integer(32)),
                           dbmr_schema(root, true, at), dbmr_schema(root, false, at));
  }
  void dbmr_completion(llvm::Value *status, const Location &at) {
    auto *ready = block("dbmr.ready");
    auto *invalid = block("dbmr.invalid");
    auto *no_space = block("dbmr.no_space");
    auto *out_of_memory = block("dbmr.out_of_memory");
    auto *io = block("dbmr.io");
    auto *completed = b_.CreateSwitch(status, io, 5);
    completed->addCase(integer(0), ready);
    completed->addCase(integer(COD_RUNTIME_REGION_INVALID), invalid);
    completed->addCase(integer(COD_RUNTIME_DBMR_WIDTH_MISMATCH), invalid);
    completed->addCase(integer(COD_RUNTIME_REGION_NO_SPACE), no_space);
    completed->addCase(integer(COD_RUNTIME_REGION_NO_BACKING), out_of_memory);
    b_.SetInsertPoint(invalid);
    fail_path(ExceptionCategory::type_assertion_failed, at);
    b_.SetInsertPoint(no_space);
    fail_path(ExceptionCategory::disk_space_exhausted, at);
    b_.SetInsertPoint(out_of_memory);
    fail_path(ExceptionCategory::out_of_memory, at);
    b_.SetInsertPoint(io);
    fail_path(ExceptionCategory::io_exception, at);
    b_.SetInsertPoint(ready);
  }
  llvm::Value *open_dbmr_region(const Expression &make, const CheckedOperation &fact) {
    const auto path = prepare_dbmr_path(*make.children.front());
    if (!reachable()) return nullptr;
    const auto &operand = *make.region_options().front()->children.front();
    auto *value = emit_expression(operand);
    if (!reachable()) return nullptr;
    auto *width = convert(value, checked_.at(&operand).type, Type::uint64);
    auto *ready = block("dbmr.width.ready"), *invalid = block("dbmr.width.invalid");
    auto *accepted = b_.CreateOr(b_.CreateICmpEQ(width, integer(32)), b_.CreateICmpEQ(width, integer(64)));
    b_.CreateCondBr(accepted, ready, invalid);
    b_.SetInsertPoint(invalid);
    fail_path(ExceptionCategory::invalid_capacity, operand.at);
    b_.SetInsertPoint(ready);
    auto *schema = dbmr_schema_for_width(fact.operand_type, width, make.at);
    auto *result = slot(b_.getPtrTy(), "dbmr.reader");
    auto open = runtime("cod_lang_dbmr_open", b_.getInt64Ty(),
        {b_.getPtrTy(), b_.getInt64Ty(), b_.getPtrTy(), b_.getPtrTy()});
    auto *status = b_.CreateCall(open, {dbmr_path_bytes(path), width, schema, result});
    dbmr_completion(status, make.at);
    return load(result);
  }
  llvm::Value *publish_dbmr_region(const Expression &expr, const CheckedOperation &fact) {
    if (fact.arguments.empty()) return emit_region_source(*expr.children.front());
    const auto args = prepare_arguments(expr);
    if (!reachable()) return nullptr;
    auto *owner = take_pointer(b_, view_address(args[0]));
    auto width = runtime("cod_lang_graph_region_ptr_bits", b_.getInt64Ty(), {b_.getPtrTy()});
    auto *schema = dbmr_schema_for_width(fact.operand_type, b_.CreateCall(width, {owner}), expr.at);
    auto publish = runtime("cod_lang_dbmr_publish", b_.getInt64Ty(), {b_.getPtrTy(), b_.getPtrTy(), b_.getPtrTy()});
    auto *status = b_.CreateCall(publish, {owner, view_address(args[1]), schema});
    dbmr_completion(status, expr.at);
    return empty_scalar();
  }
  llvm::Value *construct_region(const Expression &make) {
    const auto &fact = checked_.at(&make);
    if (make.intrinsic_region && !make.initializer_block) return open_dbmr_region(make, fact);
    llvm::Value *hint = integer(0);
    llvm::Value *maximum = integer(COD_RUNTIME_REGION_NO_LIMIT);
    llvm::Value *width = integer(32);
    PreparedTextLoan path;
    for (const auto &option : make.region_options()) {
      const auto &written = *option->children.front();
      if (option->text == "publish_hint") {
        path = prepare_dbmr_path(written);
        if (!reachable()) return nullptr;
        continue;
      }
      const auto &input = fact.stable_workspace ? *written.children.front() : written;
      auto *value = emit_expression(input);
      if (!reachable()) return nullptr;
      auto *option_value = convert(value, checked_.at(&input).type, Type::uint64);
      if (option->text == "capacity_hint") hint = option_value;
      else if (option->text == "max_backing_size") maximum = option_value;
      else if (option->text == "ptr_bits") {
        auto *valid = block("region.width.valid"), *invalid = block("region.width.invalid");
        auto *supported = b_.CreateOr(b_.CreateICmpEQ(option_value, integer(32)),
                                      b_.CreateICmpEQ(option_value, integer(64)));
        b_.CreateCondBr(supported, valid, invalid);
        b_.SetInsertPoint(invalid);
        fail_path(ExceptionCategory::invalid_capacity, option->at);
        b_.SetInsertPoint(valid);
        width = option_value;
      } else throw std::logic_error("unchecked region option reached native acquisition");
    }

    const auto schema_id = fact.operand_type.identity;
    const auto layout = graph_product_layout(schema_id);
    const auto &target = module_.getDataLayout();
    auto *narrow = b_.CreateICmpEQ(width, integer(32));
    auto *bytes = graph_geometry(narrow, target.getTypeAllocSize(layout.narrow).getFixedValue(),
                                 target.getTypeAllocSize(layout.wide).getFixedValue());
    auto *alignment = graph_geometry(narrow, target.getABITypeAlign(layout.narrow).value(),
                                      target.getABITypeAlign(layout.wide).value());
    auto *prepared = slot(b_.getPtrTy(), "region.prepared.owner");
    llvm::Value *status;
    if (path.text) {
      auto acquire = runtime("cod_lang_dbmr_region_acquire", b_.getInt64Ty(),
          {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty(), b_.getInt64Ty(), b_.getInt64Ty(), b_.getInt64Ty(),
           b_.getPtrTy()});
      auto *filename = dbmr_path_bytes(path);
      status = b_.CreateCall(acquire, {filename, hint, maximum, width, bytes, alignment, prepared});
    } else {
      auto acquire = runtime("cod_lang_graph_region_acquire", b_.getInt64Ty(),
          {b_.getInt64Ty(), b_.getInt64Ty(), b_.getInt64Ty(), b_.getInt64Ty(),
           b_.getInt64Ty(), b_.getInt64Ty(), b_.getPtrTy()});
      status = b_.CreateCall(acquire, {hint, maximum, width, bytes, alignment, integer(fact.stable_workspace), prepared});
    }
    auto *invalid = block("region.capacity.invalid");
    auto *ready = block("region.acquired"), *full = block("region.capacity.full");
    auto *unavailable = block("region.unavailable"), *unexpected = block("region.status.invalid");
    auto *disposition = b_.CreateSwitch(status, unexpected, path.text ? 6 : 4);
    disposition->addCase(integer(0), ready);
    disposition->addCase(integer(COD_RUNTIME_REGION_FULL), full);
    disposition->addCase(integer(COD_RUNTIME_REGION_INVALID), invalid);
    disposition->addCase(integer(COD_RUNTIME_REGION_NO_BACKING), unavailable);
    if (path.text) {
      auto *no_space = block("region.backing.no_space"), *io_failed = block("region.backing.io_failed");
      disposition->addCase(integer(COD_RUNTIME_REGION_NO_SPACE), no_space);
      disposition->addCase(integer(COD_RUNTIME_REGION_IO), io_failed);
      b_.SetInsertPoint(no_space);
      fail_path(ExceptionCategory::disk_space_exhausted, make.at);
      b_.SetInsertPoint(io_failed);
      fail_path(ExceptionCategory::backing_io, make.at);
    }
    b_.SetInsertPoint(invalid);
    fail_path(ExceptionCategory::invalid_capacity, make.at);
    b_.SetInsertPoint(full);
    save_abrupt(outcome(empty_scalar(), integer(exception_id(ExceptionCategory::region_capacity_exceeded)),
                        integer(site(make.at)), null_pointer(), bytes, maximum));
    b_.CreateBr(control_->exit);
    b_.SetInsertPoint(unavailable);
    fail_path(ExceptionCategory::out_of_memory, make.at);
    b_.SetInsertPoint(unexpected);
    fail_path(ExceptionCategory::unsound_runtime_typing, make.at);
    b_.SetInsertPoint(ready);
    auto *owner = load(prepared);
    if (fact.construction_binder_slot)
      b_.CreateStore(owner, storage_.at(*fact.construction_binder_slot));

    Control construction{control_, block("region.abandoned")};
    control_ = &construction;
    if (!make.initializer_items().empty()) {
      auto *root = graph_root_address(owner, layout);
      emit_product_initializers(make, root, owner);
    }
    control_ = construction.parent;
    auto *completed = reachable() ? block("region.initialized") : nullptr;
    if (completed) b_.CreateBr(completed);
    b_.SetInsertPoint(construction.exit);
    b_.CreateCall(runtime("cod_lang_region_release", b_.getVoidTy(), {b_.getPtrTy()}), {owner});
    b_.CreateBr(control_->exit);
    if (!completed) return nullptr;
    b_.SetInsertPoint(completed);

    return owner;
  }
  llvm::Value *emit_region_source(const Expression &written) {
    const auto &source = ungrouped_expression(written);
    if (source.kind == Expression::Kind::make_region) return construct_region(source);
    auto *value = emit_expression(source);
    return reachable() ? view_address(value) : nullptr;
  }
  auto region_cleanup(size_t holder) {
    const auto action = std::ranges::find_if(scope_->actions, [&](const auto &entry) {
      return entry.region_release && checked_.at(entry.action).region_holder == holder;
    });
    if (action == scope_->actions.end()) throw std::logic_error("uncollected region release");
    return action;
  }
  llvm::Value *region_custody(size_t holder) {
    if (const auto input = region_parameter_slots_.find(holder); input != region_parameter_slots_.end())
      return input->second;
    const auto action = region_cleanup(holder);
    return b_.CreateStructGEP(action->layout, action->activation_record, 1);
  }
  llvm::Value *acquire_region(const Expression &binding) {
    auto *owner = emit_region_source(*binding.children.front());
    if (!reachable()) return nullptr;
    const auto holder = checked_.at(&binding).region_holder.value();
    const auto action = region_cleanup(holder);
    auto *record = action->activation_record;
    prepare_cleanup_record(scope_->head, record, std::distance(scope_->actions.begin(), action));
    b_.CreateStore(owner, b_.CreateStructGEP(action->layout, record, 1));
    b_.CreateStore(record, scope_->head);
    b_.CreateStore(owner, storage_.at(holder));
    return empty_scalar();
  }
  llvm::Value *exception_handoff_value(size_t holder, const Type &destination) {
    if (const auto origin = caught_exceptions_.find(holder); origin != caught_exceptions_.end()) {
      const auto &caught = origin->second;
      auto *category = b_.CreateExtractValue(caught.tip, exception_category);
      auto *compatible = catch_matches(b_, category, destination.identity);
      return pack(b_.CreateSelect(compatible, caught.tip, caught.matched), destination);
    }
    return b_.CreateInsertValue(load(storage_.at(holder)), b_.getInt32(tag(destination)), 1);
  }
  OwnedException emit_exception_source(const Expression &written, const Type *destination = nullptr) {
    const auto &expr = ungrouped_expression(written);
    const auto &fact = checked_.at(&expr);
    if (fact.exception_owner) {
      const auto source = *fact.exception_owner;
      auto *value = destination ? exception_handoff_value(source, *destination) : load(storage_.at(source));
      return {value, take_pointer(b_, exception_holder_slots_.at(source))};
    }
    if (expr.kind == Expression::Kind::make_exception || fact.invokes_exception_initializer) {
      auto prepared = construct_exception(expr, fact.operand_type.identity);
      if (reachable()) prepared.value = pack(prepared.value, destination ? *destination : fact.operand_type);
      return prepared;
    }
    if (fact.type == Type::never) {
      emit_expression(expr);
      return {};
    }
    if (!fact.owns_exception_result) throw std::logic_error("unchecked owning exception source");
    if (expr.kind == Expression::Kind::block) {
      for (const auto &item : std::span(expr.children).first(expr.children.size() - 1)) {
        emit_expression(*item, Discard{});
        if (!reachable()) return {};
      }
      return emit_exception_source(*expr.children.back(), destination);
    }
    if (expr.kind == Expression::Kind::try_scope) {
      auto *owner = slot(b_.getPtrTy(), "exception.try.result");
      auto *value = emit_finally(expr, Receive{Projection::value}, owner, destination);
      if (!reachable()) return {};
      return {value, take_pointer(b_, owner)};
    }
    std::vector<llvm::Value *> current_owners;
    const auto arguments = prepare_arguments(expr, nullptr, &current_owners);
    if (!reachable()) return {};
    const auto method = program_->instances.at(*fact.callee).method;
    auto *owner = slot(b_.getPtrTy(), "exception.call.result");
    std::vector<llvm::Value *> here_sites;
    auto *result = native_call(expr, methods_.at(method), method, arguments, &here_sites, current_owners, owner);
    if (!here_sites.empty()) result = consume_here_transfer(result, here_sites, &fact, owner);
    auto *value = propagate(result);
    if (destination && *destination != fact.type)
      value = b_.CreateInsertValue(value, b_.getInt32(tag(*destination)), 1);
    return {value, load(owner)};
  }
  llvm::Value *discard_exception(const Expression &expr) {
    const auto prepared = emit_exception_source(expr);
    if (!reachable()) return nullptr;
    release_failure_owner(b_, prepared.owner);
    return empty_scalar();
  }
  void bind_exception_backing(size_t place, llvm::Value *owner) {
    const auto backing = exception_backing_slots_.find(place);
    if (backing != exception_backing_slots_.end()) b_.CreateStore(exception_storage(owner), backing->second);
  }
  llvm::Value *receive_exception_holder(const Expression &binding) {
    const auto &fact = checked_.at(&binding);
    const auto prepared = emit_exception_source(*binding.children.front(), &fact.operand_type);
    if (!reachable()) return nullptr;
    const auto place = fact.place.value();
    auto *holder = slot(b_.getPtrTy(), "exception.owner");
    exception_holder_slots_.emplace(place, holder);
    b_.CreateStore(prepared.value, storage_.at(place));
    b_.CreateStore(prepared.owner, holder);
    bind_exception_backing(place, prepared.owner);
    const auto action = std::ranges::find_if(scope_->actions, [&](const auto &entry) {
      return entry.exception_release && entry.action == &binding;
    });
    if (action == scope_->actions.end()) throw std::logic_error("uncollected exception holder release");
    auto *record = action->activation_record;
    prepare_cleanup_record(scope_->head, record, std::distance(scope_->actions.begin(), action));
    b_.CreateStore(holder, b_.CreateStructGEP(action->layout, record, 1));
    b_.CreateStore(record, scope_->head);
    return empty_scalar();
  }
  auto resource_effect_cleanup(const Expression &effect) {
    auto &actions = scope_->actions;
    const auto action = std::ranges::find(actions, &effect, &CleanupAction::action);
    if (action == actions.end()) throw std::logic_error("uncollected resource effect release");
    return action;
  }
  llvm::Value *publish_resource_effect(std::vector<CleanupAction>::iterator action,
                                      llvm::Value *selected) {
    auto &scope = *scope_;
    auto *record = action->activation_record;
    auto *binding = symbols_.at(*action->effect_symbol);
    // Preparation may itself call into a scope with a shadow. Save the
    // previous binding only at the successful publication boundary.
    b_.CreateStore(b_.CreateLoad(binding->getValueType(), binding), b_.CreateStructGEP(action->layout, record, 2));
    prepare_cleanup_record(scope.head, record, std::distance(scope.actions.begin(), action));
    b_.CreateStore(selected, binding);
    b_.CreateStore(record, scope.head);
    return empty_scalar();
  }
  llvm::Value *install_region_effect(const Expression &effect) {
    auto *owner = emit_region_source(*effect.children.front());
    if (!reachable()) return nullptr;
    const auto action = resource_effect_cleanup(effect);
    b_.CreateStore(owner, b_.CreateStructGEP(action->layout, action->activation_record, 1));
    return publish_resource_effect(action, owner);
  }
  llvm::Value *install_native_effect(const Expression &effect) {
    const auto &acquisition = *checked_.at(&effect).native_acquisition;
    auto arguments = prepare_native_constructor(acquisition);
    if (!reachable()) return nullptr;
    const auto action = resource_effect_cleanup(effect);
    auto *pair_type = native_handle_pair();
    auto *pair = b_.CreateStructGEP(action->layout, action->activation_record, 1);
    auto *resource = b_.CreateStructGEP(pair_type, pair, 0);
    invoke_native_constructor(acquisition, std::move(arguments), resource);
    b_.CreateStore(b_.CreateLoad(b_.getInt64Ty(), resource), b_.CreateStructGEP(pair_type, pair, 1));
    auto *selected = b_.CreateInsertValue(empty_scalar(), b_.CreatePtrToInt(pair, b_.getInt64Ty()), 0);
    return publish_resource_effect(action, selected);
  }
  llvm::Value *emit_attached_native_handle(const Expression &expr) {
    const auto &plan = *checked_.at(&expr).native_acquisition;
    auto *owner = emit_expression(*expr.children.back(), Projection::target);
    auto arguments = prepare_native_constructor(plan);
    if (!reachable()) return nullptr;
    auto *pair = native_handle_pair();
    auto *child = slot(pair, "native.child.borrow");
    invoke_native_constructor(plan, std::move(arguments), b_.CreateStructGEP(pair, child, 0), owner);
    auto *owner_word = b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(pair, owner, 1));
    b_.CreateStore(owner_word, b_.CreateStructGEP(pair, child, 1));
    return child;
  }
  llvm::Value *catch_matches(llvm::IRBuilder<> &builder, llvm::Value *category, size_t identity) {
    if (!identity) return builder.getTrue();
    if (identity != error_root_id) return builder.CreateICmpEQ(category, integer(identity));
    llvm::Value *matched = builder.getFalse();
    for (size_t i = 1; i < program_->exception_types.size(); ++i)
      if (matches_failure(program_->exception_types, i, identity))
        matched = builder.CreateOr(matched, builder.CreateICmpEQ(category, integer(i)));
    return matched;
  }
  llvm::Value *catch_matches(llvm::Value *ordinary, llvm::Value *tip, size_t identity) {
    return catch_matches(b_, b_.CreateExtractValue(standard_wrapper(identity) ? tip : ordinary, exception_category), identity);
  }
  void emit_selected_catch(const Expression &handler, llvm::Value *ordinary, llvm::Value *tip, llvm::Value *owner,
                           llvm::BasicBlock *done, const std::function<void()> &emit) {
    const auto &fact = checked_.at(&handler);
    const auto place = *fact.place;
    auto *matched = standard_wrapper(fact.type.identity) ? tip : ordinary;
    b_.CreateStore(pack(matched, fact.type), storage_.at(place));
    caught_exceptions_.emplace(place, CaughtException{matched, tip, owner});
    const bool pin = transparent_wrappers_ && checked_.exception_comparison_contexts->contains(place);
    if (pin)
      b_.CreateCall(runtime("cod_lang_pin_exception_identity", b_.getVoidTy(), {b_.getPtrTy()}), {owner});
    const auto pending_transfer = suspend_transfer(protected_outcomes_ ? take_pointer(b_, completion_.transfer) : nullptr);
    llvm::AllocaInst *holder = nullptr;
    if (owned_failures_) {
      holder = slot(b_.getPtrTy(), "catch.owner");
      b_.CreateStore(owner, holder);
      exception_holder_slots_.emplace(place, holder);
      bind_exception_backing(place, owner);
    }
    b_.CreateStore(b_.getInt8(0), completion_.kind);
    b_.CreateStore(integer(0), completion_.category);
    b_.CreateStore(null_pointer(), completion_.fatal);
    b_.CreateStore(b_.getFalse(), completion_.has_return);
    b_.CreateStore(empty_scalar(), completion_.value);
    Control catching{control_, protected_outcomes_ || owned_failures_ ? block("catch.completed") : done};
    control_ = &catching;
    emit();
    if (reachable()) b_.CreateBr(catching.exit);
    if (protected_outcomes_ || owned_failures_) {
      b_.SetInsertPoint(catching.exit);
      if (holder) release_failure_owner(b_, take_pointer(b_, holder));
      if (pin)
        b_.CreateCall(runtime("cod_lang_unpin_exception_identity", b_.getVoidTy(), {b_.getPtrTy()}), {owner});
      finish_suspended_transfer(pending_transfer);
      b_.CreateBr(done);
    }
    if (holder) exception_holder_slots_.erase(place);
    caught_exceptions_.erase(place);
    control_ = catching.parent;
  }
  llvm::Value *emit_finally(const Expression &expr, ResultUse use,
                            llvm::Value *exception_destination = nullptr, const Type *exception_type = nullptr) {
    const auto &result = checked_.at(&expr);
    const auto *receipt = std::get_if<Receive>(&use);
    const bool discard = !receipt;
    const bool read = receipt && carries_value(receipt->projection);
    const bool keeps_result = !discard && result.type != Type::never;
    const bool aggregate = inline_aggregate_type(result.type);
    // A value arm can name storage that is modified or released by cleanup.
    // Keep its complete bits in this invocation until the try can deliver.
    auto *bits = keeps_result && result.aggregate_value() ? slot(inline_layout(result.type), "try.bits") : nullptr;
    const bool region = result.operand_type.kind == Type::region && result.operand_type.owned;
    auto *pending_owner = region || result.owns_exception_result ? slot(b_.getPtrTy(), "try.owner") : nullptr;
    if (pending_owner) b_.CreateStore(null_pointer(), pending_owner);
    auto *native = keeps_result && result.type.kind == Type::native_handle
        ? slot(native_handle_pair(), "try.native") : nullptr;
    auto *saved = keeps_result && !bits && !region && !native
        ? slot(selects_position(receipt->projection) ? static_cast<llvm::Type *>(b_.getInt64Ty())
             : read && !aggregate ? scalar_ : static_cast<llvm::Type *>(b_.getPtrTy()), "try.value") : nullptr;
    Control guarded{control_, block("try.completed")};
    control_ = &guarded;
    const auto save_arm = [&](const Expression &arm) {
      if (pending_owner) {
        if (region) {
          auto *owner = emit_region_source(arm);
          if (reachable()) b_.CreateStore(owner, pending_owner);
        } else {
          const auto *destination = exception_type ? exception_type : &result.operand_type;
          const auto prepared = emit_exception_source(arm, destination);
          if (reachable()) {
            b_.CreateStore(prepared.owner, pending_owner);
            if (saved) b_.CreateStore(prepared.value, saved);
          }
        }
        return;
      }
      if (!keeps_result) {
        emit_expression(arm, Discard{});
        return;
      }
      if (bits) {
        auto *source = emit_aggregate_source(arm);
        if (reachable()) b_.CreateCall(bits_transfer(result.type), {bits, source});
        return;
      }
      if (native) {
        // Cleanup can rebind a source handle slot. Retain the selected pair.
        auto *source = emit_expression(arm, Projection::target);
        if (reachable()) b_.CreateStore(b_.CreateLoad(native_handle_pair(), source), native);
        return;
      }
      auto *value = aggregate ? emit_expression(arm, Projection::target)
          : receipt->projection == Projection::value ? emit_joined_bits(expr, arm)
          : emit_expression(arm, use);
      if (reachable()) b_.CreateStore(value, saved);
    };
    save_arm(*expr.children[0]);
    if (reachable()) b_.CreateBr(guarded.exit);
    b_.SetInsertPoint(guarded.exit);
    control_ = guarded.parent;
    auto *handled = block("try.handled"), *dispatch = block("catch.dispatch");
    auto *catchable = b_.CreateAnd(b_.CreateICmpNE(load(completion_.category), integer(0)), b_.CreateICmpEQ(load(completion_.fatal), null_pointer()));
    b_.CreateCondBr(catchable, dispatch, handled);
    b_.SetInsertPoint(dispatch);
    const Expression *finalizer = nullptr;
    llvm::Value *tip = nullptr, *ordinary = nullptr;
    if (expr.children.size() > 1 && expr.children[1]->kind != Expression::Kind::block) {
      tip = active_exception();
      ordinary = unwrap_exception(tip, owned_failures_ ? load(completion_.failure_owner) : nullptr);
    }
    for (size_t i = 1; i < expr.children.size(); ++i) {
      const auto &handler = *expr.children[i];
      if (handler.kind == Expression::Kind::block) {
        finalizer = &handler;
        break;
      }
      const auto &fact = checked_.at(&handler);
      auto *selected = block("catch.selected"), *next = block("catch.next");
      b_.CreateCondBr(catch_matches(ordinary, tip, fact.type.identity), selected, next);
      b_.SetInsertPoint(selected);
      auto *owner = owned_failures_ ? take_pointer(b_, completion_.failure_owner) : nullptr;
      emit_selected_catch(handler, ordinary, tip, owner, handled, [&] {
        save_arm(*handler.children.front());
      });
      b_.SetInsertPoint(next);
    }
    b_.CreateBr(handled);
    b_.SetInsertPoint(handled);
    if (finalizer) complete_cleanup([&] { emit_expression(*finalizer, Discard{}); });
    auto *done = block("try.continue");
    auto *normal = b_.CreateICmpEQ(load(completion_.kind), b_.getInt8(0));
    llvm::Value *owner = nullptr;
    if (pending_owner) {
      owner = take_pointer(b_, pending_owner);
      release_result_owner(keeps_result ? b_.CreateSelect(normal, null_pointer(), owner) : owner, region);
    }
    b_.CreateCondBr(normal, done, control_->exit);
    b_.SetInsertPoint(done);
    if (result.type == Type::never) { b_.CreateUnreachable(); return nullptr; }
    if (discard) return empty_scalar();
    if (region) return pack_address(owner);
    if (pending_owner) {
      if (!exception_destination) throw std::logic_error("owning exception try has no destination");
      b_.CreateStore(owner, exception_destination);
    }
    if (native) return read ? pack_view(native, expr) : native;
    return bits ? bits : load(saved);
  }
  void emit_group_defer_clause(const Expression &expr, llvm::Value *failure,
                               llvm::Value *ordinary, llvm::Value *selected) {
    const auto clauses = deferred_clauses(expr);
    auto *tip = deferred_exception(failure);
    auto *owner = failure_owner(failure);
    auto *joined = block("defer.clause.complete");
    auto *dispatch = b_.CreateSwitch(selected, joined, clauses.catches.size() + bool(clauses.finalizer));
    for (unsigned i = 0; i < clauses.catches.size(); ++i) {
      auto *entry = block("defer.clause");
      dispatch->addCase(b_.getInt32(i), entry);
      b_.SetInsertPoint(entry);
      emit_deferred_catch(*clauses.catches[i], ordinary, tip, owner, joined);
    }
    if (clauses.finalizer) {
      auto *entry = block("defer.finally");
      dispatch->addCase(b_.getInt32(no_deferred_clause), entry);
      b_.SetInsertPoint(entry);
      emit_expression(*clauses.finalizer, Discard{});
      if (reachable()) b_.CreateBr(joined);
    }
    b_.SetInsertPoint(joined);
  }
  llvm::Value *checked_address(llvm::Value *address, bool nullable, const Location &at) {
    if (!nullable) return address;
    auto *present = block("reference.present"), *absent = block("reference.absent");
    b_.CreateCondBr(b_.CreateICmpEQ(address, null_pointer()), absent, present);
    b_.SetInsertPoint(absent); fail_path(ExceptionCategory::null_pointer, at);
    b_.SetInsertPoint(present);
    return address;
  }
  llvm::Value *checked_address(llvm::Value *address, const Expression &expr, const Location &at) {
    return checked_address(address, (checked_.at(&expr).targets.contains(null_target)), at);
  }
  struct SelectedPlace {
    llvm::Value *address, *owner;
  };
  llvm::Value *instance_root_slot(size_t schema, llvm::Value *address, llvm::Value *owner) {
    const auto &product = program_->schemas.at(schema);
    return graph_field_address(graph_product_layout(schema), address,
                               product.placement_root_field.value_or(product.fields.size()), owner);
  }
  void capture_placement_root(const CheckedOperation::PlacementRoot &root, size_t schema,
                              llvm::Value *address, llvm::Value *owner) {
    const auto layout = graph_product_layout(root.schema);
    auto *base = graph_root_address(owner, layout);
    auto *selected = graph_field_address(layout, base, root.field, owner);
    auto *target = load_graph_edge(selected, owner);
    auto *destination = instance_root_slot(schema, address, owner);
    store_graph_edge(destination, owner, target);
    const auto &type = program_->schemas.at(root.schema).fields.at(root.field).type;
    const auto &product = program_->schemas.at(schema);
    if (type.kind == Type::abstract_type) {
      copy_abstract_discriminator(selected, destination, owner);
    } else if (product.placement_root_field &&
               product.fields.at(*product.placement_root_field).type.kind == Type::abstract_type) {
      const auto discriminator = program_->schemas.at(type.identity).concrete_discriminator;
      if (!discriminator) throw std::logic_error("checked abstract root has no concrete discriminator");
      b_.CreateStore(integer(discriminator), graph_discriminator_address(destination, owner));
    }
  }
  void copy_abstract_discriminator(llvm::Value *source, llvm::Value *destination, llvm::Value *owner) {
    auto *tag = b_.CreateLoad(b_.getInt64Ty(), graph_discriminator_address(source, owner));
    b_.CreateStore(tag, graph_discriminator_address(destination, owner));
  }
  llvm::Value *load_instance_root(llvm::Value *slot, llvm::Value *owner, const Type &type) {
    return graph_target(owner, load_graph_edge(slot, owner), type);
  }
  llvm::Value *emit_instance_root(const Expression &expr, const CheckedOperation::InstanceRoot &root) {
    const auto &fact = checked_.at(&expr);
    auto *owner = selected_owner(expr);
    auto *argument = arguments_.at(root.receiver);
    const auto &input = frame_->inputs.at(root.receiver);
    const auto schema = fact.operand_type.identity;
    auto *receiver = input.regional_loan_owner
        ? region_address(owner, b_.CreateExtractValue(argument, 0), graph_size(graph_product_layout(schema), owner))
        : view_address(argument);
    auto *slot = instance_root_slot(schema, receiver, owner);
    return load_instance_root(slot, owner, fact.type);
  }
  SelectedPlace select_region_root(const Expression &written, bool slot_result = false) {
    const auto &expr = ungrouped_expression(written);
    const auto &fact = checked_.at(&expr);
    const auto schema = fact.operand_type.identity;
    const auto layout = graph_product_layout(schema);
    auto *owner = fact.region_holder ? load(storage_.at(*fact.region_holder))
                                    : emit_expression(*expr.children.front(), Projection::target);
    if (!reachable()) return {};
    auto *base = graph_root_address(owner, layout);
    auto *member = graph_field_address(layout, base, *fact.product_field, owner);
    const auto &field = program_->schemas.at(schema).fields.at(*fact.product_field);
    if (!slot_result && field.stores_target()) {
      if (field.type.kind == Type::abstract_type)
        implementation_gap(expr.at, "reading an abstract root needs a prepared concrete selection");
      member = field.type.kind == Type::raw_extent ? load_stored_extent(member, owner, field.type)
                                                  : load_regional_field(owner, member, field);
    }
    return {member, owner};
  }
  SelectedPlace prepare_reference(const Expression &source) {
    if (!checked_.at(&source).prepared_reference) {
      auto *target = emit_expression(source, Projection::target);
      if (!reachable()) return {};
      auto *owner = lexical_graph_owner(source);
      return {target, owner ? owner : selected_owner(source)};
    }
    if (lexical_graph_record(checked_.at(&source)))
      implementation_gap(source.at, "a prepared lexical graph record returned by a call");
    const auto &expr = ungrouped_expression(source);
    const auto &fact = checked_.at(&expr);
    if (const auto *call = std::get_if<CheckedOperation::BorrowedCallOwner>(&fact.prepared_reference.value())) {
      std::vector<llvm::Value *> owners;
      auto *value = emit_ordinary_call(expr, owners);
      return reachable() ? SelectedPlace{view_address(value), owners.at(call->operand)} : SelectedPlace{};
    }
    if (expr.kind == Expression::Kind::block) {
      const std::span<const Expr> items(expr.children);
      sequence(items.first(items.size() - 1), Discard{});
      return reachable() ? prepare_reference(*items.back()) : SelectedPlace{};
    }
    if (expr.kind == Expression::Kind::field) {
      if (fact.operand_type.kind == Type::region_schema) return select_region_root(expr);
      const auto &parent = *expr.children.front();
      const auto selected = prepare_reference(parent);
      if (!reachable()) return {};
      auto *base = checked_address(selected.address, parent, parent.at);
      if (fact.sum_constructor)
        return {sum_field_address(base, *fact.sum_constructor, *fact.product_field,
                                  fact.regional_storage ? selected.owner : nullptr), selected.owner};
      auto *layout = product_layout(fact.operand_type.identity);
      return {b_.CreateStructGEP(layout, base, *fact.product_field), selected.owner};
    }
    auto *binding = symbols_.at(fact.symbol.value());
    auto *selected = b_.CreateLoad(binding->getValueType(), binding, "effect.reference.selected");
    if (program_->symbols.at(*fact.symbol).word_reference()) {
      const auto word = current_word(selected);
      return {word_address(word), word.owner};
    }
    return {view_address(b_.CreateExtractValue(selected, 0)), b_.CreateExtractValue(selected, 1)};
  }
  llvm::Value *prepare_value(const Expression &expr, size_t index, llvm::Value *value) {
    const auto &context = checked_;
    const auto &call = context.at(&expr);
    const auto &from = context.at(&call.argument(expr, index)).type;
    const auto &to = call.arguments.at(index).type;
    return from == to || from == Type::never ? value : convert_value(value, from, to);
  }
  llvm::Value *emit_aggregate_source(const Expression &expr) {
    const bool view = checked_.at(&expr).view;
    auto *input = emit_expression(expr, view ? Projection::target : Projection::value);
    if (!reachable()) return nullptr;
    return view ? checked_address(input, expr, expr.at) : input;
  }
  const ReferenceSlot *bound_array_loan(const Expression &source) {
    const auto &fact = checked_.at(&source);
    if (fact.type.kind != Type::array || !fact.binding ||
        ungrouped_expression(source).kind != Expression::Kind::name) return nullptr;
    return bindings_.at(*fact.binding).reference();
  }
  ArrayPlace capture_array_place(const Expression &source, bool known_regional = false) {
    if (const auto *loan = bound_array_loan(source))
      return {loan_position(*loan), loan_controller(*loan), loan->may_be_direct, selected_owner(source)};
    const auto &operation = ungrouped_expression(source);
    const auto &fact = checked_.at(&operation);
    if (operation.kind == Expression::Kind::field && fact.view_component) {
      const auto [position, controller] = load_view_loan(operation, fact);
      if (!reachable()) return {};
      return {position, controller, true, selected_owner(source)};
    }
    // A regional record stores the selected array position in its edge.
    // Capture that edge before the coordinate can replace it or grow the region.
    if (operation.kind == Expression::Kind::field && fact.regional_storage && fact.product_field &&
        fact.operand_type.kind == Type::product && fact.type.kind == Type::array &&
        program_->schemas.at(fact.operand_type.identity).fields.at(*fact.product_field).stores_target()) {
      auto *cell = emit_expression(operation, Projection::slot);
      if (!reachable()) return {};
      auto *owner = selected_owner(operation);
      auto *edge = load_graph_edge(cell, owner);
      auto *position = b_.CreateSelect(b_.CreateIsNull(edge), integer(UINT64_MAX), edge);
      return {position, owner, false, owner};
    }
    if (fact.lexical_array_result) {
      std::vector<llvm::Value *> owners;
      auto *value = emit_ordinary_call(operation, owners);
      return reachable() ? receive_lexical_array(operation, value) : ArrayPlace{};
    }
    const auto selected = prepare_reference(source);
    if (!reachable()) return {};
    return retain_array_place(source, selected, known_regional);
  }
  ArrayPlace retain_array_place(const Expression &source, const SelectedPlace &selected, bool known_regional = false) {
    const auto &fact = checked_.at(&source);
    if (known_regional || fact.regional_storage || fact.regional_borrowed_result)
      return {regional_locator(selected.owner, selected.address), selected.owner, false, selected.owner};
    auto *owner = native_region_owner(source, true);
    auto *direct = b_.CreatePtrToInt(selected.address, b_.getInt64Ty());
    if (llvm::isa<llvm::ConstantPointerNull>(owner)) return {direct, nullptr, false, selected.owner};
    // The incoming allocator distinguishes stable lexical acquisition from
    // storage in the actual region. Only the regional path derives an offset.
    auto *prior = b_.GetInsertBlock();
    auto *backed = block("array.loan.locator"), *ready = block("array.loan.selection");
    b_.CreateCondBr(b_.CreateIsNull(owner), ready, backed);
    b_.SetInsertPoint(backed);
    auto *offset = regional_locator(owner, selected.address);
    b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *position = b_.CreatePHI(b_.getInt64Ty(), 2);
    position->addIncoming(direct, prior);
    position->addIncoming(offset, backed);
    return {position, owner, true, selected.owner};
  }
  llvm::Value *resolve_array_place(const ArrayPlace &place, uint64_t bytes) {
    return place.region ? resolve_selection(place.region, place.position, integer(bytes), place.may_be_direct)
                        : b_.CreateIntToPtr(place.position, b_.getPtrTy());
  }
  void store_array_place(const ReferenceSlot &loan, const ArrayPlace &place) {
    receive_owner(loan, place.region ? place.region : null_pointer());
    b_.CreateStore(place.position, loan.offset);
  }
  llvm::Value *pack_array_place(const ArrayPlace &place, const Type &type) {
    auto *word = b_.CreateInsertValue(empty_scalar(), place.position, 0);
    auto *direct = b_.getInt32(tag(type));
    if (!place.region) return b_.CreateInsertValue(word, direct, 1);
    if (!place.may_be_direct) return word;
    auto *kind = b_.CreateSelect(b_.CreateIsNull(place.region), direct, b_.getInt32(0));
    return b_.CreateInsertValue(word, kind, 1);
  }
  ArrayPlace receive_lexical_array(const Expression &source, llvm::Value *value) {
    auto *anchor = owner_identity(*checked_.at(&source).owners.begin(), source.at);
    auto *relative = b_.CreateIsNull(b_.CreateExtractValue(value, 1));
    auto *span = b_.CreateSelect(relative, lexical_span(anchor), null_pointer());
    return {b_.CreateExtractValue(value, 0), span, true, anchor};
  }
  llvm::Value *pack_adaptive_loan(llvm::Value *address, const Expression &source) {
    const auto &fact = checked_.at(&source);
    auto *direct = pack_view(address, source);
    if (fact.owners.size() != 1) return direct;
    if (ungrouped_expression(source).kind == Expression::Kind::name && fact.binding) {
      if (const auto *loan = bindings_.at(*fact.binding).reference()) {
        auto *owner = loan_controller(*loan);
        if (!loan->may_be_direct)
          return b_.CreateInsertValue(empty_scalar(), regional_locator(owner, address), 0);
        // The selection word is already in the transport's representation.
        auto *locator = b_.CreateInsertValue(empty_scalar(), loan_position(*loan), 0);
        return b_.CreateSelect(b_.CreateIsNull(owner), direct, locator);
      }
    }
    const auto owner = *fact.owners.begin();
    if (fact.regional_storage || fact.regional_borrowed_result ||
        (region_controllers_ && region_controllers_->contains(owner)))
      return b_.CreateInsertValue(empty_scalar(), regional_locator(selected_owner(source), address), 0);
    return direct;
  }

  llvm::StructType *selector_snapshot_layout(const Type &type) {
    return llvm::StructType::get(b_.getInt1Ty(), inline_layout(type));
  }

  llvm::Value *prepare_selector_value(const Expression &operand, const CheckedOperation &facts) {
    if (program_->selector_abstraction(facts.type)) return emit_expression(operand);
    auto *source = emit_aggregate_source(operand);
    if (!reachable()) return nullptr;
    auto *layout = selector_snapshot_layout(facts.type);
    auto *snapshot = slot(layout, "selector.argument");
    b_.CreateStore(b_.getInt1(program_->slice_conformer(facts.type)), b_.CreateStructGEP(layout, snapshot, 0));
    b_.CreateCall(bits_transfer(facts.type), {b_.CreateStructGEP(layout, snapshot, 1), source});
    return pack_view(snapshot, facts.type);
  }

  // Only a checked slot, a delivered locator or a projection of one
  // can establish the offset. Never retain a GEP across another operand.
  class PreparedLoan {
    struct Absent {};
    struct Offset { llvm::Value *bytes; };
    llvm::Value *owner_;
    std::variant<Absent, Offset> target_;
    PreparedLoan(llvm::Value *owner, Offset offset) : owner_(owner), target_(offset) {}
    explicit PreparedLoan(llvm::Value *owner) : owner_(owner), target_(Absent{}) {}
  public:
    llvm::Value *owner() const { return owner_; }
    llvm::Value *position(LLVMEmission &emitter) const {
      if (const auto *offset = std::get_if<Offset>(&target_)) return offset->bytes;
      return emitter.integer(UINT64_MAX);
    }
    static PreparedLoan absent(llvm::Value *owner) { return PreparedLoan(owner); }
    // The checked inline row is present. Keep its position in the
    // receiver's existing adaptive representation across later arguments.
    static llvm::Value *indexed_argument(LLVMEmission &e, const Expression &source, const Type &type) {
      const auto row = e.select_indexed_place(source);
      if (!e.reachable()) return nullptr;
      if (row.span || row.edge_bytes)
        implementation_gap(source.at, "an indexed loan without compatible aggregate storage");
      if (!row.region) return e.pack_view(row.position, type);
      const PreparedLoan selected(row.region, Offset{row.position});
      return e.pack_array_place({selected.position(e), selected.owner(), row.may_be_direct}, type);
    }
    TargetLocator scalar_target(LLVMEmission &e, const Type &type) const {
      return {owner_, position(e), e.graph_size(e.graph_target_layout(type), owner_)};
    }
    static std::optional<PreparedLoan> returned_formal(LLVMEmission &e, const Expression &source) {
      const auto &expr = ungrouped_expression(source);
      if (expr.kind != Expression::Kind::name) return {};
      const auto &fact = e.checked_.at(&expr);
      if (!fact.binding) return {};
      const auto *slot = e.bindings_.at(*fact.binding).reference();
      if (!slot || slot->may_be_direct || !std::holds_alternative<FormalOwner>(slot->owner)) return {};
      // Save the current selection (including absence) before cleanup.
      // A later rebind changes the slot, not this pending return.
      return select(e, expr);
    }
    static std::optional<PreparedLoan> select(LLVMEmission &e, const Expression &source) {
      const auto &expr = ungrouped_expression(source);
      const auto &fact = e.checked_.at(&expr);
      using K = Expression::Kind;
      if (expr.kind == K::null_ref) return PreparedLoan(e.selected_owner(source));
      if (expr.kind == K::name && fact.binding) {
        if (const auto *slot = e.bindings_.at(*fact.binding).reference())
          return PreparedLoan(e.loan_controller(*slot), Offset{e.loan_position(*slot)});
      }
      if (fact.scalar_selection_result(expr.kind)) {
        const auto target = e.select_managed_scalar(expr, Projection::regional_position);
        if (!target) return {};
        return PreparedLoan(target->owner, Offset{target->offset});
      }
      if (fact.regional_borrowed_result && fact.callee) {
        std::vector<llvm::Value *> owners;
        auto *result = e.emit_ordinary_call(expr, owners);
        if (!e.reachable()) return {};
        return PreparedLoan(e.selected_owner(source), Offset{e.b_.CreateExtractValue(result, 0)});
      }
      if (expr.kind == K::index && !fact.callee && !fact.argument_sources) {
        const auto item = e.select_indexed_place(expr);
        if (!e.reachable()) return {};
        if (!item.region || text_type(fact.type))
          implementation_gap(expr.at, "a regional indexed argument without a target locator");
        auto *position = item.position;
        if (item.edge_bytes) {
          auto *edge = e.load_graph_edge(e.resolve_indexed(item), item.region);
          position = e.b_.CreateSelect(e.b_.CreateIsNull(edge), e.integer(UINT64_MAX), edge);
        }
        return PreparedLoan(item.region, Offset{position});
      }
      if (expr.kind == K::field && fact.product_field &&
          (fact.operand_type.kind == Type::product || fact.operand_type.kind == Type::region_schema)) {
        const auto &parent = *expr.children.front();
        const auto base = [&]() -> std::optional<PreparedLoan> {
          if (fact.operand_type.kind == Type::product) return select(e, parent);
          auto *owner = fact.region_holder ? e.load(e.storage_.at(*fact.region_holder))
                                          : e.emit_expression(parent, Projection::target);
          if (!e.reachable()) return {};
          return PreparedLoan(owner, Offset{e.graph_root_offset(owner)});
        }();
        if (!base) return {};
        auto *owner = base->owner_;
        auto *offset = base->position(e);
        if (e.checked_.at(&parent).targets.contains(null_target)) e.require_present(offset, expr.at);
        const auto schema = fact.operand_type.identity;
        const auto index = *fact.product_field;
        auto *field = e.b_.CreateAdd(offset, e.graph_field_offset(e.graph_product_layout(schema), index, owner));
        if (e.program_->schemas.at(schema).fields.at(index).stores_target()) {
          auto *width = e.graph_geometry(e.graph_is_narrow(owner), 4, 8);
          auto *edge = e.load_graph_edge(e.region_address(owner, field, width), owner);
          field = e.b_.CreateSelect(e.b_.CreateIsNull(edge), e.integer(UINT64_MAX), edge);
        }
        return PreparedLoan(owner, Offset{field});
      }
      implementation_gap(expr.at, "a managed argument without a checked target locator for " + type_name(fact.type));
    }
  };
  const ReferenceSlot &managed_scalar_slot(const Expression &expr, Projection projection) {
    const auto &input = ungrouped_expression(expr);
    const auto &fact = checked_.at(&input);
    if (input.kind == Expression::Kind::name && fact.binding) {
      const auto *slot = bindings_.at(*fact.binding).reference();
      if (slot && !slot->may_be_direct && scalar_type(slot->type) && slot->type == fact.type &&
          std::holds_alternative<LexicalOwner>(slot->owner) == (projection == Projection::lexical_position)) return *slot;
    }
    implementation_gap(input.at, "a scalar selection without a compatible offset slot");
  }
  bool returns_word_position(const Expression &expr) const {
    const auto &fact = checked_.at(&expr);
    if (fact.type != Type::uint64 || !fact.view || fact.mixed_view || fact.owners.size() != 1) return false;
    using K = Expression::Kind;
    return expr.kind == K::name || fact.scalar_selection_result(expr.kind) ||
        expr.kind == K::conditional || expr.kind == K::try_scope || expr.kind == K::case_expression ||
        (fact.callee && fact.borrowed_result);
  }
  // All continuing arms select the same checked scalar layout. Only
  // the position varies at the IR join. Keep its owner and extent with
  // it at each delivery, including the result of updating a live slot.
  std::optional<TargetLocator> select_managed_scalar(const Expression &expr, Projection projection) {
    using K = Expression::Kind;
    const auto &fact = checked_.at(&expr);
    if (!scalar_type(fact.type) || !fact.view || fact.mixed_view || fact.owners.size() != 1)
      implementation_gap(expr.at, "a managed expression without a common scalar target layout");
    if (expr.kind == K::make_object && fact.regional_storage && projection == Projection::regional_position)
      return construct_regional_scalar(expr);
    if (expr.kind == K::name) return select_target(managed_scalar_slot(expr, projection));
    if (expr.kind == K::rebind) {
      const auto &slot = managed_scalar_slot(fact.argument(expr, 0), projection);
      const auto selected = select_managed_scalar(fact.argument(expr, 1), projection);
      if (!selected) return {};
      b_.CreateStore(selected->offset, slot.offset);
      return selected;
    }
    if (expr.kind == K::conditional || expr.kind == K::block || expr.kind == K::case_expression ||
        expr.kind == K::try_scope) {
      auto *position = emit_expression(expr, projection);
      if (!reachable()) return {};
      auto *owner = selected_owner(expr);
      if (projection == Projection::lexical_position) owner = lexical_span(owner);
      return TargetLocator{owner, position, graph_size(graph_target_layout(fact.type), owner)};
    }
    if (projection == Projection::lexical_position) {
      const auto *callee = fact.callee && fact.borrowed_result
          ? lexical_span_layouts_.frame(program_->instances.at(*fact.callee).method) : nullptr;
      if (!callee || !callee->scalar_result)
        implementation_gap(expr.at, "a lexical selection without a proved scalar slot");
      std::vector<llvm::Value *> owners;
      auto *result = emit_ordinary_call(expr, owners);
      if (!reachable()) return {};
      auto *owner = lexical_span(selected_owner(expr));
      return TargetLocator{owner, b_.CreateExtractValue(result, 0), graph_size(graph_target_layout(fact.type), owner)};
    }
    const auto selected = PreparedLoan::select(*this, expr);
    if (!selected) return {};
    return selected->scalar_target(*this, fact.type);
  }

  // A regional pointer retains its cell layout even with no current
  // position. Copying a slot observes its position once, including null.
  bool regional_cell_source(const ReferenceSlot &slot, const Expression &input) {
    if (slot.may_be_direct || !scalar_type(slot.type) || std::holds_alternative<LexicalOwner>(slot.owner))
      return false;
    using K = Expression::Kind;
    const auto &source = checked_.at(&input);
    if (input.kind == K::null_ref) return true;
    if (source.type != slot.type || !source.view) return false;
    if (source.callee && source.regional_borrowed_result) return true;
    if (input.kind == K::name && source.binding) {
      const auto *prior = bindings_.at(*source.binding).reference();
      return prior && !prior->may_be_direct && !std::holds_alternative<LexicalOwner>(prior->owner);
    }
    if (input.kind == K::rebind && source.nullable_view) {
      const auto &place = source.argument(input, 0);
      return place.kind == K::name && regional_cell_source(slot, place) &&
          regional_cell_source(slot, source.argument(input, 1));
    }
    if (input.kind != K::field || !source.product_field) return false;
    if (source.regional_inline_element) return true;
    const auto &parent = checked_.at(&ungrouped_expression(*input.children.front()));
    if (parent.type.kind != Type::product || !parent.binding) return false;
    const auto *base = bindings_.at(*parent.binding).reference();
    return base && !base->may_be_direct && !std::holds_alternative<LexicalOwner>(base->owner);
  }
  std::optional<TargetLocator> receive_regional_cell(const ReferenceSlot &slot,
      const Expression &input, const Expression *declaration = nullptr) {
    using K = Expression::Kind;
    const auto &source = checked_.at(&input);
    const auto selection = [&]() -> std::optional<TargetLocator> {
      if (input.kind == K::null_ref) {
        auto *owner = declaration ? selected_owner(*declaration) : loan_controller(slot);
        return PreparedLoan::absent(owner).scalar_target(*this, slot.type);
      }
      if (input.kind == K::rebind) {
        const auto &destination = managed_scalar_slot(source.argument(input, 0), Projection::regional_position);
        return receive_regional_cell(destination, source.argument(input, 1));
      }
      const auto selected = PreparedLoan::select(*this, input);
      if (!selected) return {};
      return selected->scalar_target(*this, slot.type);
    }();
    if (!selection) return {};
    if (declaration) receive_owner(slot, selection->owner);
    b_.CreateStore(selection->offset, slot.offset);
    return selection;
  }
  void require_present(llvm::Value *offset, const Location &at) {
    auto *present = block("loan.present"), *absent = block("loan.absent");
    b_.CreateCondBr(b_.CreateICmpEQ(offset, integer(UINT64_MAX)), absent, present);
    b_.SetInsertPoint(absent);
    fail_path(ExceptionCategory::null_pointer, at);
    b_.SetInsertPoint(present);
  }
  llvm::Value *prepare_argument(const Expression &expr, size_t index,
                                std::vector<llvm::Value *> *current_owners = nullptr, bool save_selection = false,
                                llvm::AllocaInst *temporary_owner = nullptr) {
    const auto &call = checked_.at(&expr);
    const auto &child = call.argument(expr, index);
    const auto &argument = call.arguments.at(index);
    if (argument.loan_owner) {
      if (!current_owners) throw std::logic_error("argument loan lacks owner preparation");
      if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
      (*current_owners)[index] = owner_identity(*argument.loan_owner, child.at);
    }
    if (argument.literal_bits) return emit_scalar_literal(*argument.literal_bits, argument.type);
    const auto &operand = checked_.at(&child);
    if (argument.type.kind == Type::lexical_record) {
      auto *address = emit_expression(child, Projection::target);
      return reachable() ? pack_address(address) : nullptr;
    }
    if (argument.erase_array_extent) {
      auto *extent = emit_erased_place(child, operand.type, child.at);
      return reachable() ? pack_view(extent, argument.type) : nullptr;
    }
    const auto *formal = call.callee ? &program_->instances.at(*call.callee).frame.inputs.at(index) : nullptr;
    if (formal && formal->adaptive_address_owner && inline_aggregate_type(operand.type) &&
        !formal->binding_slot && child.kind == Expression::Kind::index &&
        !operand.callee && !operand.argument_sources) {
      const auto &array = checked_.at(child.children.front().get()).type;
      const auto &target = program_->instances.at(*call.callee);
      if (array.kind == Type::array && program_->arrays.at(array.identity).storage == PlaceKind::value &&
          target.bindings.at(target.storage.at(formal->place).binding).read_only)
        return PreparedLoan::indexed_argument(*this, child, operand.type);
    }
    if (formal && formal->adaptive_address_owner && text_type(argument.type)) {
      const auto &selected = ungrouped_expression(child);
      const auto &selection = checked_.at(&selected);
      if (selection.view_component && selected.kind == Expression::Kind::field) {
        const auto saved = load_view_loan(selected, selection);
        return reachable() ? encode_adaptive_text(saved.first, saved.second, argument.type) : nullptr;
      }
    }
    if (call.invokes_here && adaptive_here_loan(argument.type, argument.mode) &&
        operand.binding && ungrouped_expression(child).kind == Expression::Kind::name) {
      const auto *slot = bindings_.at(*operand.binding).reference();
      if (slot && !slot->may_be_direct) {
        const auto loan = PreparedLoan::select(*this, child);
        return b_.CreateInsertValue(empty_scalar(), loan->position(*this), 0);
      }
    }
    if (formal && formal->regional_slot_owner) return pack_regional_slot(operand);
    if (span_header(child)) return b_.CreateInsertValue(empty_scalar(), load(span_header(child)), 0);
    using Preparation = CheckedArgument::ReferencePreparation;
    if (argument.reference == Preparation::scalar_temporary) {
      // Allocate once per occurrence in the activation. Refresh this value
      // on each reached call, before evaluating the next written operand.
      auto *value = emit_expression(child, Projection::value);
      if (!reachable()) return nullptr;
      auto *address = slot(native_type(argument.type), "scalar.argument");
      b_.CreateStore(unpack(value, argument.type), address);
      return pack_view(address, argument.type);
    }
    const auto check_selected_target = [&](llvm::Value *target) {
      return argument.reference == Preparation::checked
          ? checked_address(target, true, child.checked_ref_argument.value()) : target;
    };
    if (formal && scalar_type(argument.type) &&
        (formal->mode == ArgumentMode::borrowed_ref || formal->mode == ArgumentMode::borrowed_read)) {
      const auto &target = program_->instances.at(*call.callee);
      const auto *span = lexical_span_layouts_.frame(target.method);
      if (span && span->tagged_word_inputs.contains(target.storage.at(formal->place).binding)) {
        const auto &source = ungrouped_expression(child);
        const auto &actual = checked_.at(&source);
        if (!current_owners) implementation_gap(child.at, "a word loan needs its supplying owner");
        if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
        if (source.kind == Expression::Kind::symbol && actual.symbol &&
            program_->symbols.at(*actual.symbol).word_reference()) {
          auto *binding = symbols_.at(*actual.symbol);
          const auto word = current_word(b_.CreateLoad(binding->getValueType(), binding, "effect.argument"));
          (*current_owners)[index] = word.owner;
          return word.payload;
        }
        if (source.kind == Expression::Kind::name && actual.binding) {
          if (const auto *loan = bindings_.at(*actual.binding).reference()) {
            const auto *lexical = std::get_if<LexicalOwner>(&loan->owner);
            if (!lexical || loan->may_be_direct || loan->type != Type::uint64)
              implementation_gap(child.at, "a word loan without a compatible lexical placement");
            (*current_owners)[index] = owner_identity(lexical->role, child.at);
            return b_.CreateInsertValue(empty_scalar(), loan_position(*loan), 0);
          }
        }
      }
      if (span && span->scalar_bindings.contains(target.storage.at(formal->place).binding)) {
        if (operand.scalar_selection_result(child.kind) && current_owners) {
          const auto selected = select_managed_scalar(child, Projection::lexical_position);
          if (!selected) return nullptr;
          if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
          (*current_owners)[index] = owner_identity(*operand.owners.begin(), child.at);
          return b_.CreateInsertValue(empty_scalar(), selected->offset, 0);
        }
        if (child.kind == Expression::Kind::field && operand.product_field && current_owners) {
          auto *backing = lexical_graph_owner(*child.children.front());
          if (!backing) implementation_gap(child.at, "a projected argument without lexical placement");
          auto *target = emit_expression(child, Projection::target);
          if (!reachable()) return nullptr;
          if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
          (*current_owners)[index] = owner_identity(*operand.owners.begin(), child.at);
          return b_.CreateInsertValue(empty_scalar(), regional_locator(backing, target), 0);
        }
        const auto *slot = operand.binding ? bindings_.at(*operand.binding).reference() : nullptr;
        if (!slot || !std::holds_alternative<LexicalOwner>(slot->owner) || !current_owners)
          implementation_gap(child.at, "this scalar argument without a lexical target locator");
        if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
        (*current_owners)[index] = owner_identity(*operand.owners.begin(), child.at);
        return b_.CreateInsertValue(empty_scalar(), loan_position(*slot), 0);
      }
      if (child.kind == Expression::Kind::field && operand.product_field &&
          lexical_graph_record(checked_.at(child.children.front().get())))
        implementation_gap(child.at, "a projected word without a compatible receiving owner");
    }
    if (formal && formal->lexical_record_owner) {
      const auto &target = program_->instances.at(*call.callee);
      const auto *span = lexical_span_layouts_.frame(target.method);
      const bool relative = span && span->backs_record(*formal->lexical_record_owner, argument.type.identity);
      if (relative != lexical_graph_record(operand))
        implementation_gap(child.at, "ordinary record loan without a proved lexical backing");
      if (relative) {
        if (!current_owners) throw std::logic_error("lexical record loan lacks owner preparation");
        const auto selected = prepare_reference(child);
        if (!reachable()) return nullptr;
        if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
        (*current_owners)[index] = owner_identity(*operand.owners.begin(), child.at);
        auto *address = check_selected_target(selected.address);
        return b_.CreateInsertValue(empty_scalar(), regional_locator(selected.owner, address), 0);
      }
    }
    if ((call.callee || call.native_call) && lexical_graph_record(operand))
      implementation_gap(child.at, "passing a lexical graph record to a callable");
    if (formal && !formal->lexical_array_view && argument.type.kind == Type::array && operand.owners.size() == 1 &&
        callback_span_owner(*operand.owners.begin())) {
      const auto &target = program_->instances.at(*call.callee);
      const auto *span = lexical_span_layouts_.frame(target.method);
      if (!span || !span->callback_bindings.contains(target.storage.at(formal->place).binding))
        implementation_gap(child.at, "ordinary call without a compatible lexical array placement");
      if (current_owners) {
        if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
        (*current_owners)[index] = owner_identity(*operand.owners.begin(), child.at);
      }
      if (!formal->binding_slot) {
        const auto selection = capture_array_place(child);
        if (!reachable()) return nullptr;
        return b_.CreateInsertValue(empty_scalar(), selection.position, 0);
      }
    }
    if (formal && formal->regional_loan_owner) {
      if (!current_owners) throw std::logic_error("regional loan argument lacks owner preparation");
      if (!formal->binding_slot) {
        const auto loan = PreparedLoan::select(*this, child);
        if (!loan) return nullptr;
        auto *position = loan->position(*this);
        if (argument.reference == Preparation::checked) require_present(position, child.checked_ref_argument.value());
        if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
        (*current_owners)[index] = loan->owner();
        return b_.CreateInsertValue(empty_scalar(), position, 0);
      }
      auto *cell = emit_expression(child, Projection::slot);
      if (!reachable()) return nullptr;
      const SelectedPlace selected{cell, selected_owner(child)};
      if (!reachable()) return nullptr;
      auto *target = check_selected_target(selected.address);
      if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
      (*current_owners)[index] = selected.owner;
      return b_.CreateInsertValue(empty_scalar(), regional_locator(selected.owner, target), 0);
    }
    if (formal && formal->adaptive_array_owner) {
      const auto place = capture_array_place(child);
      if (!reachable()) return nullptr;
      if (argument.reference == Preparation::checked) {
        const auto bytes = module_.getDataLayout().getTypeAllocSize(array_header_).getFixedValue();
        check_selected_target(resolve_array_place(place, bytes));
      }
      if (current_owners) {
        if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
        (*current_owners)[index] = formal->lexical_array_view
            ? owner_identity(*operand.owners.begin(), child.at) : place.owner;
      }
      return pack_array_place(place, argument.type);
    }
    if (argument.prepares_reference_owner) {
      if (operand.symbol && program_->symbols.at(*operand.symbol).word_reference())
        implementation_gap(child.at, "a borrowed word symbol needs a compatible position input");
      if (!current_owners) throw std::logic_error("current reference argument lacks owner preparation");
      // Both projections must survive preparation of all later operands.
      if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
      if (operand.prepared_reference) {
        const auto selected = prepare_reference(child);
        if (!reachable()) return nullptr;
        (*current_owners)[index] = selected.owner;
        return pack_view(check_selected_target(selected.address), child);
      }
      auto *binding = symbols_.at(operand.symbol.value());
      auto *selected = b_.CreateLoad(binding->getValueType(), binding, "effect.current.argument");
      (*current_owners)[index] = b_.CreateExtractValue(selected, 1, "effect.argument.owner");
      return b_.CreateExtractValue(selected, 0, "effect.argument.selection");
    }
    if (argument.mode == ArgumentMode::value && program_->selector_abstraction(argument.type))
      return prepare_selector_value(child, operand);
    if (argument.aggregate_value()) {
      auto *source = emit_aggregate_source(child);
      if (!reachable()) return nullptr;
      // Retain the current payload before later operands can mutate its source.
      auto *snapshot = slot(inline_layout(argument.type), "argument.snapshot");
      b_.CreateCall(bits_transfer(argument.type), {snapshot, source});
      return pack_address(snapshot);
    }
    if (argument.mode == ArgumentMode::borrowed_ref && materialized_exception(argument.type)) {
      if (!current_owners) throw std::logic_error("exception loan lacks owner preparation");
      const auto object = materialized_exception_object(child);
      if (!reachable()) return nullptr;
      if (current_owners->empty()) current_owners->resize(call.argument_count(expr));
      (*current_owners)[index] = object.storage;
      return pack_view(check_selected_target(object.target), argument.type);
    }
    if (argument.mode == ArgumentMode::owning_exception) {
      auto *layout = exception_input_layout();
      auto *input = slot(layout, "exception.input");
      llvm::AllocaInst *value;
      llvm::Value *owner;
      if (temporary_owner) {
        const auto prepared = emit_exception_source(child, &argument.type);
        if (!reachable()) return nullptr;
        value = slot(scalar_, "exception.input.value");
        b_.CreateStore(prepared.value, value);
        b_.CreateStore(prepared.owner, temporary_owner);
        owner = temporary_owner;
      } else {
        if (!operand.exception_owner)
          throw std::logic_error("an owning exception argument lacks its checked holder");
        const auto holder = *operand.exception_owner;
        value = storage_.at(holder);
        if (caught_exceptions_.contains(holder)) {
          // Select at this operand. The receiving frame takes custody only at entry.
          value = slot(scalar_, "exception.input.value");
          b_.CreateStore(exception_handoff_value(holder, argument.type), value);
        }
        owner = exception_holder_slots_.at(holder);
      }
      b_.CreateStore(value, b_.CreateStructGEP(layout, input, 0));
      b_.CreateStore(owner, b_.CreateStructGEP(layout, input, 1));
      auto *carrier = b_.CreateInsertValue(empty_scalar(), b_.CreatePtrToInt(input, b_.getInt64Ty()), 0);
      return b_.CreateInsertValue(carrier, b_.getInt32(tag(argument.type)), 1);
    }
    if (argument.mode == ArgumentMode::owning_region) {
      if (!temporary_owner) return pack_address(region_custody(operand.region_holder.value()));
      auto *owner = emit_region_source(child);
      if (!reachable()) return nullptr;
      b_.CreateStore(owner, temporary_owner);
      return pack_address(temporary_owner);
    }
    if (call.builtin == BuiltinOperation::dbmr_publish) {
      const auto path = prepare_dbmr_path(child);
      return reachable() ? pack_address(dbmr_path_bytes(path)) : nullptr;
    }
    if (operand.type.kind == Type::abstract_type) {
      if (operand.operand_type.kind == Type::region_schema && argument.binding_slot) {
        const auto selected = select_region_root(child, true);
        return reachable() ? pack_address(selected.address) : nullptr;
      }
      if (!operand.symbol && call.callee && !argument.binding_slot && argument.type.kind == Type::abstract_type) {
        auto *selected = emit_expression(child, Projection::slot);
        if (!reachable()) return nullptr;
        auto *owner = selected_owner(child);
        auto *snapshot = slot(abstract_edge_layout(false), "abstract.argument");
        store_graph_edge(snapshot, owner, load_graph_edge(selected, owner));
        copy_abstract_discriminator(selected, snapshot, owner);
        return pack_address(snapshot);
      }
      if (!operand.symbol)
        implementation_gap(child.at, "an abstract reference argument needs a prepared concrete selection");
      const auto *source = &child;
      while (source->kind == Expression::Kind::grouped) source = source->children.front().get();
      auto *binding = symbols_.at(*checked_.at(source).symbol);
      auto *selected = b_.CreateLoad(binding->getValueType(), binding, "effect.current");
      return b_.CreateExtractValue(selected, 0, "effect.selection");
    }
    const auto projection = argument.binding_slot ? Projection::slot
        : argument.mode == ArgumentMode::value ? Projection::value : Projection::target;
    auto *value = emit_expression(child, projection);
    if (!reachable()) return nullptr;
    if (argument.mode == ArgumentMode::value) return prepare_value(expr, index, value);
    if (argument.reference == Preparation::operation_default &&
        (argument.mode == ArgumentMode::borrowed_read || (expr.kind == Expression::Kind::transfer && index == 0)))
      value = checked_address(value, child, child.at);
    if (save_selection && argument.mode == ArgumentMode::borrowed_handle) value = snapshot_native_handle(value);
    if ((call.invokes_here && adaptive_here_loan(argument.type, argument.mode)) ||
        (formal && formal->adaptive_address_owner))
      return pack_adaptive_loan(check_selected_target(value), child);
    if (text_type(argument.type)) return pack_view(check_selected_target(value), argument.type);
    return pack_view(check_selected_target(value), child);
  }
  std::vector<llvm::Value *> prepare_arguments(const Expression &expr, llvm::Value *first_argument = nullptr,
                                               std::vector<llvm::Value *> *current_owners = nullptr, bool delayed = false) {
    const auto &fact = checked_.at(&expr);
    std::vector<llvm::Value *> arguments(fact.argument_count(expr));
    std::vector<llvm::AllocaInst *> temporary_owners;
    Control preparing{control_, nullptr};
    for (size_t i = 0; i < arguments.size(); ++i) {
      const auto mode = fact.arguments.at(i).mode;
      const bool region = mode == ArgumentMode::owning_region;
      if (!region && mode != ArgumentMode::owning_exception) continue;
      const auto &operand = checked_.at(&fact.argument(expr, i));
      if (region ? operand.region_holder.has_value() : operand.exception_owner.has_value()) continue;
      if (delayed) throw std::logic_error("deferred call has a temporary owning argument");
      if (temporary_owners.empty()) {
        temporary_owners.resize(arguments.size());
        preparing.exit = block("arguments.abandoned");
      }
      auto *owner = slot(b_.getPtrTy(), region ? "region.argument.owner" : "exception.argument.owner");
      b_.CreateStore(null_pointer(), owner);
      temporary_owners[i] = owner;
    }
    if (preparing.exit) control_ = &preparing;
    for (size_t written = 0; written < arguments.size(); ++written) {
      const auto i = fact.argument_order.empty() ? written : fact.argument_order.at(written);
      if (first_argument && i == 0) arguments[i] = first_argument;
      else arguments[i] = prepare_argument(expr, i, current_owners, delayed || written + 1 < arguments.size(),
                                          temporary_owners.empty() ? nullptr : temporary_owners[i]);
      if (!reachable()) break;
    }
    if (preparing.exit) {
      auto *ready = reachable() ? block("arguments.ready") : nullptr;
      if (ready) b_.CreateBr(ready);
      b_.SetInsertPoint(preparing.exit);
      control_ = preparing.parent;
      // Only freshly prepared owners belong to this failed call. Named
      // argument descriptors still refer to the caller's live holders.
      for (size_t written = arguments.size(); written > 0; --written) {
        const auto i = fact.argument_order.empty() ? written - 1 : fact.argument_order.at(written - 1);
        if (auto *owner = temporary_owners[i])
          release_result_owner(take_pointer(b_, owner), fact.arguments[i].mode == ArgumentMode::owning_region);
      }
      b_.CreateBr(control_->exit);
      if (ready) b_.SetInsertPoint(ready);
    }
    if (!reachable()) return {};
    return arguments;
  }
  llvm::Value *emit_call_value(const Expression &expr, const CheckedOperation &fact, bool read, bool discard) {
    std::vector<llvm::Value *> current_owners;
    auto *value = emit_ordinary_call(expr, current_owners);
    if (!reachable()) return nullptr;
    if (!fact.view && (inline_aggregate_type(fact.type) || fact.type.kind == Type::lexical_record))
      return view_address(value);
    if (!fact.borrowed_result) return value;
    auto *address = [&]() -> llvm::Value * {
      if (fact.lexical_array_result) {
        const auto place = receive_lexical_array(expr, value);
        return resolve_array_place(place, module_.getDataLayout().getTypeAllocSize(array_header_).getFixedValue());
      }
      if (fact.callee) {
        const auto *callee = lexical_span_layouts_.frame(program_->instances.at(*fact.callee).method);
        if (callee && callee->scalar_result) {
          auto *owner = lexical_span(selected_owner(expr));
          return region_address(owner, b_.CreateExtractValue(value, 0), integer(8));
        }
      }
      if (!fact.regional_borrowed_result) return view_address(value);
      auto *owner = selected_owner(expr);
      auto *bytes = fact.type.kind == Type::array
          ? integer(module_.getDataLayout().getTypeAllocSize(array_header_).getFixedValue())
          : graph_size(graph_target_layout(fact.type), owner);
      return region_address(owner, b_.CreateExtractValue(value, 0), bytes);
    }();
    return !read ? address : discard ? empty_scalar() : load_place(checked_address(address, expr, expr.at), expr);
  }

  void test_mirrored_argument(const MirroredSliceConstraint &constraint, llvm::Value *value,
                              llvm::BasicBlock *matched, llvm::BasicBlock *absent) {
    auto *descriptor = view_address(value);
    auto *dispatch = b_.CreateSwitch(b_.CreateExtractValue(value, 1), absent);
    for (const auto schema : program_->slice_schemas) {
      const auto &fields = program_->schemas.at(schema).fields;
      bool compatible = true;
      for (size_t i = 0; i < constraint.fields.size(); ++i) {
        const bool supplied = fields[i].type != Type::boolean;
        if (supplied != bool(constraint.supplied & (1u << i)) ||
            (constraint.fields[i] && *constraint.fields[i] != fields[i].type)) {
          compatible = false;
          break;
        }
      }
      if (!compatible) continue;
      const Type member{Type::product, {}, schema};
      auto *policy = block("method.slice.policy");
      dispatch->addCase(b_.getInt32(tag(member)), policy);
      b_.SetInsertPoint(policy);
      auto *payload = b_.CreateStructGEP(selector_snapshot_layout(member), descriptor, 1);
      auto *inclusive = b_.CreateLoad(b_.getInt1Ty(), b_.CreateStructGEP(product_layout(schema), payload, 3));
      b_.CreateCondBr(b_.CreateICmpEQ(inclusive, b_.getInt1(constraint.stop_inclusive)), matched, absent);
    }
  }

  llvm::Value *emit_mirrored_call(const Expression &expr, const CheckedOperation &call,
                                 std::vector<llvm::Value *> arguments, std::span<llvm::Value *const> owners) {
    const auto &fallback = program_->instances.at(*call.callee);
    prepare_native_inputs(expr, call, fallback, arguments, owners);
    auto *join = block("method.slice.call");
    std::vector<std::pair<llvm::Function *, llvm::BasicBlock *>> entries;
    for (const auto id : call.mirrored_selector_entries) {
      const auto &candidate = program_->instances.at(id);
      const auto &method = program_->methods.at(candidate.method);
      auto *next = block("method.slice.next");
      for (const auto &[slot, constraint] : method.slice_parameters) {
        auto *matched = block("method.slice.match");
        test_mirrored_argument(constraint, arguments.at(slot), matched, next);
        b_.SetInsertPoint(matched);
      }
      entries.emplace_back(methods_.at(candidate.method), b_.GetInsertBlock());
      b_.CreateBr(join);
      b_.SetInsertPoint(next);
    }
    auto *default_entry = methods_.at(fallback.method);
    entries.emplace_back(default_entry, b_.GetInsertBlock());
    b_.CreateBr(join);
    b_.SetInsertPoint(join);
    auto *target = b_.CreatePHI(b_.getPtrTy(), entries.size());
    for (const auto &[entry, block] : entries) target->addIncoming(entry, block);
    return propagate(b_.CreateCall(default_entry->getFunctionType(), target, arguments));
  }

  struct ValuePackLayout {
    llvm::Type *element;
    llvm::Align alignment;
    uint64_t stride;
  };
  ValuePackLayout value_pack_layout(const Type &element) {
    // Forwarded selectors keep the immutable snapshot in the live supplying
    // activation. The pack owns an independent slot for each selected value.
    llvm::Type *storage = program_->selector_abstraction(element)
        ? static_cast<llvm::Type *>(scalar_) : b_.getInt64Ty();
    const auto &layout = module_.getDataLayout();
    return {storage, layout.getABITypeAlign(storage), layout.getTypeAllocSize(storage).getFixedValue()};
  }
  llvm::StructType *value_pack_segment() {
    return llvm::StructType::get(context_, {b_.getPtrTy(), b_.getInt64Ty()});
  }
  llvm::StructType *value_pack_descriptor() {
    return llvm::StructType::get(context_, {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()});
  }
  llvm::Value *pack_total(llvm::Value *descriptor) {
    return b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(value_pack_descriptor(), descriptor, 2));
  }
  llvm::Value *pack_segment(llvm::Value *segments, llvm::Value *ordinal) {
    return b_.CreateGEP(value_pack_segment(), segments, ordinal);
  }
  llvm::Value *pack_field(llvm::Value *segment, unsigned field) {
    return b_.CreateStructGEP(value_pack_segment(), segment, field);
  }
  void copy_pack_segment(const ValuePackLayout &layout, llvm::Value *target, llvm::Value *source,
                         llvm::Value *count) {
    auto *copy = block("pack.copy"), *done = block("pack.copy.done");
    b_.CreateCondBr(b_.CreateIsNull(count), done, copy);
    b_.SetInsertPoint(copy);
    b_.CreateMemCpy(target, layout.alignment, source, layout.alignment, b_.CreateMul(count, integer(layout.stride)));
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
  }
  void copy_forwarded_pack(const ValuePackLayout &layout, llvm::Value *destination, llvm::Value *source) {
    auto *segments = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(value_pack_descriptor(), source, 0));
    auto *limit = b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(value_pack_descriptor(), source, 1));
    auto *start = b_.GetInsertBlock();
    auto *loop = block("pack.forward"), *copy = block("pack.forward.segment"), *done = block("pack.forward.done");
    b_.CreateBr(loop);
    b_.SetInsertPoint(loop);
    auto *ordinal = b_.CreatePHI(b_.getInt64Ty(), 2);
    auto *offset = b_.CreatePHI(b_.getInt64Ty(), 2);
    ordinal->addIncoming(integer(0), start);
    offset->addIncoming(integer(0), start);
    b_.CreateCondBr(b_.CreateICmpEQ(ordinal, limit), done, copy);
    b_.SetInsertPoint(copy);
    auto *segment = pack_segment(segments, ordinal);
    auto *data = b_.CreateLoad(b_.getPtrTy(), pack_field(segment, 0));
    auto *count = b_.CreateLoad(b_.getInt64Ty(), pack_field(segment, 1));
    copy_pack_segment(layout, b_.CreateGEP(layout.element, destination, offset), data, count);
    ordinal->addIncoming(b_.CreateAdd(ordinal, integer(1)), b_.GetInsertBlock());
    offset->addIncoming(b_.CreateAdd(offset, count), b_.GetInsertBlock());
    b_.CreateBr(loop);
    b_.SetInsertPoint(done);
  }
  void check_pack_capacity(llvm::Value *valid, const Location &at) {
    auto *accepted = block("pack.capacity"), *invalid = block("pack.invalid");
    b_.CreateCondBr(valid, accepted, invalid);
    b_.SetInsertPoint(invalid);
    fail_path(ExceptionCategory::invalid_capacity, at);
    b_.SetInsertPoint(accepted);
  }
  llvm::Value *extend_pack(const ValuePackLayout &layout, llvm::Value *total, llvm::Value *count, const Location &at) {
    auto *next = b_.CreateAdd(total, count);
    constexpr auto byte_limit = std::uint64_t{std::numeric_limits<std::ptrdiff_t>::max()};
    // The whole pack must fit in one extent when it is forwarded.
    check_pack_capacity(b_.CreateAnd(b_.CreateICmpUGE(next, total),
        b_.CreateICmpULE(next, integer(byte_limit / layout.stride))), at);
    return next;
  }
  llvm::Value *snapshot_pack(const ValuePackLayout &layout, llvm::Value *source, bool forwarding,
                             llvm::Value *count, llvm::Value *allocations, const Location &at) {
    auto *empty = b_.GetInsertBlock();
    auto *allocate = block("pack.snapshot"), *done = block("pack.snapshot.done");
    b_.CreateCondBr(b_.CreateIsNull(count), done, allocate);
    b_.SetInsertPoint(allocate);
    auto *storage = allocate_lexical_extent(allocations, b_.CreateMul(count, integer(layout.stride)),
                                            layout.alignment.value(), at);
    if (forwarding) copy_forwarded_pack(layout, storage, source);
    else copy_pack_segment(layout, storage, array_data(source), count);
    auto *copied = b_.GetInsertBlock();
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
    auto *address = b_.CreatePHI(b_.getPtrTy(), 2);
    address->addIncoming(null_pointer(), empty);
    address->addIncoming(storage, copied);
    return address;
  }
  llvm::Value *emit_value_pack_call(const Expression &expr, const CheckedOperation &call) {
    using Operand = CheckedOperation::ValuePackCall::TailOperand;
    const auto &plan = *call.value_pack_call;
    const auto layout = value_pack_layout(plan.element);
    const bool selector = program_->selector_abstraction(plan.element);
    auto *allocations = slot(b_.getPtrTy(), "pack.extents");
    auto *descriptor = slot(value_pack_descriptor(), "pack.descriptor");
    auto *segments = slot(llvm::ArrayType::get(value_pack_segment(), std::max(size_t{1}, plan.tail.size())),
                          "pack.segments");
    auto release = runtime("cod_lang_lexical_allocations_release", b_.getVoidTy(), {b_.getPtrTy()});
    Control preparation{control_, block("pack.abandoned")};
    control_ = &preparation;
    b_.CreateStore(null_pointer(), allocations);
    std::vector<llvm::Value *> arguments;
    for (size_t i = 0; i < plan.fixed_count && reachable(); ++i)
      arguments.push_back(prepare_argument(expr, i));
    llvm::Value *total = integer(0);
    for (size_t i = 0; i < plan.tail.size() && reachable(); ++i) {
      const auto &operand = *expr.children[plan.fixed_count + i];
      const auto mode = plan.tail[i];
      llvm::Value *address = null_pointer(), *count = integer(0);
      if (mode == Operand::value) {
        const auto &actual = checked_.at(&operand);
        auto *value = selector ? prepare_selector_value(operand, actual) : emit_expression(operand);
        if (!reachable()) break;
        count = integer(1);
        total = extend_pack(layout, total, count, operand.at);
        address = slot(layout.element, "pack.element");
        auto *bits = selector ? value : convert(value, actual.type, plan.element);
        b_.CreateStore(bits, address);
      } else if (mode != Operand::empty) {
        auto *source = emit_expression(operand, Projection::target);
        if (!reachable()) break;
        const bool forwarding = mode == Operand::forwarded;
        count = forwarding ? pack_total(source) : array_length(source);
        total = extend_pack(layout, total, count, operand.at);
        address = snapshot_pack(layout, source, forwarding, count, allocations, operand.at);
      }
      auto *segment = pack_segment(segments, integer(i));
      b_.CreateStore(address, pack_field(segment, 0));
      b_.CreateStore(count, pack_field(segment, 1));
    }
    auto *prepared = reachable() ? b_.GetInsertBlock() : nullptr;
    b_.SetInsertPoint(preparation.exit);
    b_.CreateCall(release, {load(allocations)});
    control_ = preparation.parent;
    b_.CreateBr(control_->exit);
    if (!prepared) return nullptr;
    b_.SetInsertPoint(prepared);
    b_.CreateStore(segments, b_.CreateStructGEP(value_pack_descriptor(), descriptor, 0));
    b_.CreateStore(integer(plan.tail.size()), b_.CreateStructGEP(value_pack_descriptor(), descriptor, 1));
    b_.CreateStore(total, b_.CreateStructGEP(value_pack_descriptor(), descriptor, 2));
    arguments.push_back(pack_address(descriptor));
    const auto &callee = program_->instances.at(*call.callee);
    auto *outcome = b_.CreateCall(methods_.at(callee.method), arguments);
    b_.CreateCall(release, {load(allocations)});
    return propagate(outcome);
  }

  llvm::Value *emit_ordinary_call(const Expression &expr, std::vector<llvm::Value *> &owners) {
    const auto &call = checked_.at(&expr);
    if (call.value_pack_call) return emit_value_pack_call(expr, call);
    if (call.function_value_operand) {
      auto *entry = prepare_function_value(call);
      if (!reachable()) return nullptr;
      const auto arguments = prepare_arguments(expr);
      if (!reachable()) return nullptr;
      return propagate(b_.CreateCall(function_value_signature(arguments.size()), entry, arguments));
    }
    const auto arguments = prepare_arguments(expr, nullptr, &owners);
    if (!reachable()) return nullptr;
    if (!call.mirrored_selector_entries.empty()) return emit_mirrored_call(expr, call, arguments, owners);
    if (const auto &arms = call.selector_field_methods) {
      const auto emit_arm = [&](const CheckedOperation::SelectorFieldMethod &arm) {
        auto *entry = methods_.at(program_->instances.at(arm.callee).method);
        auto *input = b_.CreateInsertValue(arguments.front(), b_.getInt32(tag(arm.argument)), 1);
        if (arm.argument != arm.parameter) input = convert_value(input, arm.argument, arm.parameter);
        return propagate(b_.CreateCall(entry, {input}));
      };
      if (arms->size() == 1) return emit_arm(arms->front());
      auto *join = block("selector.field.result"), *absent = block("selector.field.unreachable");
      auto *dispatch = b_.CreateSwitch(b_.CreateExtractValue(arguments.front(), 1), absent, arms->size());
      b_.SetInsertPoint(absent);
      b_.CreateUnreachable();
      std::vector<std::pair<llvm::Value *, llvm::BasicBlock *>> incoming;
      for (const auto &arm : *arms) {
        auto *body = block("selector.field.method");
        dispatch->addCase(b_.getInt32(tag(arm.selector)), body);
        b_.SetInsertPoint(body);
        auto *value = emit_arm(arm);
        incoming.emplace_back(value, b_.GetInsertBlock());
        b_.CreateBr(join);
      }
      b_.SetInsertPoint(join);
      auto *result = b_.CreatePHI(scalar_, incoming.size());
      for (const auto &[value, from] : incoming) result->addIncoming(value, from);
      return result;
    }
    if (const auto &dispatch = call.selector_dispatch) {
      auto *snapshot = view_address(arguments.at(dispatch->argument));
      auto *slice = b_.CreateLoad(b_.getInt1Ty(), snapshot, "selector.is.slice");
      auto *range_entry = methods_.at(program_->instances.at(*call.callee).method);
      auto *slice_entry = methods_.at(program_->instances.at(dispatch->slice_callee).method);
      auto *entry = b_.CreateSelect(slice, slice_entry, range_entry, "selector.entry");
      return propagate(b_.CreateCall(range_entry->getFunctionType(), entry, arguments));
    }
    std::vector<llvm::Value *> here_sites;
    auto *result = invoke(expr, arguments, &here_sites, owners);
    if (!here_sites.empty()) result = consume_here_transfer(result, here_sites, &checked_.at(&expr));
    auto *value = propagate(result, call.type != Type::never);
    if (!call.comparison_test) return value;
    const auto &[domain, code] = *call.comparison_test;
    auto *order = unpack(value, domain);
    return pack(b_.CreateICmpEQ(order, llvm::ConstantInt::get(order->getType(), code)), Type::boolean);
  }
  // A controller locates storage. Only the actual owner participates in
  // identity, even when two ways of naming a word use different controllers.
  struct ActualOwner { llvm::Value *identity; };
  struct IdentitySelection {
    ActualOwner owner;
    llvm::Value *position, *direct, *absent;
  };
  IdentitySelection select_identity(const Expression &source) {
    using K = Expression::Kind;
    const auto &expr = ungrouped_expression(source);
    const auto &fact = checked_.at(&expr);
    const auto relative = [&](ActualOwner owner, llvm::Value *offset) -> IdentitySelection {
      return {owner, offset, b_.getFalse(), b_.CreateICmpEQ(offset, integer(UINT64_MAX))};
    };
    if (expr.kind == K::null_ref) return relative({selected_owner(expr)}, integer(UINT64_MAX));
    if (scalar_type(fact.type)) {
      if (expr.kind == K::block && !expr.receiving) {
        const std::span<const Expr> items(expr.children);
        sequence(items.first(items.size() - 1), Discard{});
        return reachable() ? select_identity(*items.back()) : IdentitySelection{};
      }
      if (expr.kind == K::name && fact.binding) {
        if (const auto *loan = bindings_.at(*fact.binding).reference()) {
          auto *position = loan_position(*loan);
          if (const auto *lexical = std::get_if<LexicalOwner>(&loan->owner))
            return relative({owner_identity(lexical->role, expr.at)}, position);
          if (loan->may_be_direct) {
            auto *direct = b_.CreateIsNull(loan_controller(*loan));
            auto *absent = b_.CreateICmpEQ(position, b_.CreateSelect(direct, integer(0), integer(UINT64_MAX)));
            return {{owner_identity(*fact.owners.begin(), expr.at)}, position, direct, absent};
          }
          return relative({selected_owner(expr)}, position);
        }
      }
      if (expr.kind == K::symbol && fact.symbol && program_->symbols.at(*fact.symbol).word_reference()) {
        auto *cell = symbols_.at(*fact.symbol);
        const auto word = current_word(b_.CreateLoad(cell->getValueType(), cell, "identity.word"));
        auto *position = b_.CreateExtractValue(word.payload, 0);
        auto *direct = b_.CreateIsNotNull(b_.CreateExtractValue(word.payload, 1));
        return {{word.owner}, position, direct, b_.CreateIsNull(position)};
      }
      // Use the same result request as a retained loan. The reached
      // producer saves its position before a finally can change the slot.
      if (fact.scalar_selection_result(expr.kind) && !fact.selection_sources.empty()) {
        std::optional<Projection> common;
        for (const auto id : fact.selection_sources) {
          const auto *slot = bindings_.at(id).reference();
          if (slot && slot->may_be_direct)
            implementation_gap(expr.at, "a scalar identity join with a dynamic placement");
          const auto use = !slot ? Projection::target : std::holds_alternative<LexicalOwner>(slot->owner)
              ? Projection::lexical_position : Projection::regional_position;
          if (common && *common != use)
            implementation_gap(expr.at, "a scalar identity join with different placements");
          common = use;
        }
        if (*common != Projection::target) {
          const auto target = select_managed_scalar(expr, *common);
          return target ? relative({selected_owner(expr)}, target->offset) : IdentitySelection{};
        }
      }
      if (fact.regional_inline_element || fact.regional_borrowed_result ||
          (fact.regional_storage && (expr.kind == K::field || expr.kind == K::index))) {
        const auto target = PreparedLoan::select(*this, expr);
        return target ? relative({target->owner()}, target->position(*this)) : IdentitySelection{};
      }
      if (fact.callee && fact.borrowed_result) {
        const auto *callee = lexical_span_layouts_.frame(program_->instances.at(*fact.callee).method);
        if (callee && callee->scalar_result) {
          const auto target = select_managed_scalar(expr, Projection::lexical_position);
          return target ? relative({selected_owner(expr)}, target->offset) : IdentitySelection{};
        }
      }
    }
    if (fact.type.kind == Type::abstract_type) {
      auto *storage = emit_expression(expr, Projection::slot);
      if (!reachable()) return {};
      auto *owner = selected_owner(expr);
      auto *edge = load_graph_edge(storage, owner);
      return {{owner}, edge, b_.getFalse(), b_.CreateIsNull(edge)};
    }
    const auto place = prepare_reference(source);
    if (!reachable()) return {};
    return {{place.owner}, b_.CreatePtrToInt(place.address, b_.getInt64Ty()), b_.getTrue(),
            b_.CreateIsNull(place.address)};
  }
  llvm::Value *emit_reference_identity(const Expression &expr, bool discard) {
    const auto &fact = checked_.at(&expr);
    const auto left = select_identity(fact.argument(expr, 0));
    if (!reachable()) return nullptr;
    auto *equal = left.absent;
    if (fact.builtin == BuiltinOperation::identity) {
      const auto right = select_identity(fact.argument(expr, 1));
      if (!reachable()) return nullptr;
      if (discard) return empty_scalar();
      const auto &a = fact.arguments[0].type, &b = fact.arguments[1].type;
      auto *same_target = b_.CreateAnd(left.absent, right.absent);
      // The first field and its enclosing object can start at the same byte.
      if (a == b || (text_type(a) && text_type(b))) {
        auto *same_place = b_.CreateAnd(b_.CreateICmpEQ(left.direct, right.direct),
                                        b_.CreateICmpEQ(left.position, right.position));
        same_target = b_.CreateOr(same_target, same_place);
      }
      equal = b_.CreateAnd(b_.CreateICmpEQ(left.owner.identity, right.owner.identity), same_target);
    }
    if (discard) return empty_scalar();
    if (expr.text == "is not") equal = b_.CreateNot(equal);
    return pack(equal, Type::boolean);
  }
  llvm::Value *emit_text_transfer(const Expression &expr, llvm::Value *destination = nullptr,
                                  llvm::Value *owner = nullptr, bool exception_backing = false) {
    const auto &call = checked_.at(&expr);
    std::vector<llvm::Value *> owners;
    llvm::Value *first = destination ? pack_view(destination, call.arguments.front().type) : nullptr;
    if (destination && owner && call.callee && program_->instances.at(*call.callee).frame.inputs.front().regional_loan_owner) {
      owners.resize(call.arguments.size());
      owners.front() = owner;
      first = b_.CreateInsertValue(empty_scalar(), regional_locator(owner, destination), 0);
    }
    const auto arguments = prepare_arguments(expr, first, &owners);
    if (!reachable()) return nullptr;
    if (!exception_backing) return propagate(invoke(expr, arguments, nullptr, owners));
    const auto &instance = program_->instances.at(call.callee.value());
    return propagate(native_call(expr, methods_.at(instance.method), instance.method, arguments,
                                 nullptr, owners, nullptr, owner));
  }
  // The slot of a rebind and the target of a transfer are selected
  // before the source runs. Neither selection is repeated at delivery.
  struct OffsetSlot { llvm::Value *slot, *owner; };
  struct GraphSlot { TargetLocator field; };
  using AssignmentDestination = std::variant<std::monostate, NativeSlot, OffsetSlot, GraphSlot,
                                              TargetLocator, CurrentWord, IndexedSelection, const ReferenceSlot *>;
  AssignmentDestination prepare_assignment_destination(const Expression &expr) {
    const auto &fact = checked_.at(&expr);
    const auto &written = ungrouped_expression(fact.argument(expr, 0));
    const auto &destination = checked_.at(&written);
    if (expr.kind == Expression::Kind::rebind && written.kind == Expression::Kind::name && destination.binding) {
      if (const auto *loan = bindings_.at(*destination.binding).reference()) {
        if (loan->type == Type::string && destination.regional_storage) {
          auto *owner = loan_controller(*loan);
          auto *width = graph_geometry(graph_is_narrow(owner), 4, 8);
          return GraphSlot{{owner, loan_position(*loan), width}};
        }
        if (loan->type.kind == Type::array && (loan->may_be_direct || loan->shared_slot))
          return loan;
        return OffsetSlot{loan->offset, loan_controller(*loan)};
      }
    }
    if (expr.kind == Expression::Kind::transfer && written.kind == Expression::Kind::symbol &&
        destination.symbol && program_->symbols.at(*destination.symbol).word_reference()) {
      auto *binding = symbols_.at(*destination.symbol);
      return current_word(b_.CreateLoad(binding->getValueType(), binding, "effect.destination"));
    }
    if (expr.kind == Expression::Kind::transfer && written.kind == Expression::Kind::name && destination.binding) {
      const auto *loan = bindings_.at(*destination.binding).reference();
      if (loan && !loan->may_be_direct && scalar_type(loan->type) && !destination.nullable_view)
        return select_target(*loan);
    }
    if (expr.kind == Expression::Kind::transfer && written.kind == Expression::Kind::index) {
      const auto selected = select_indexed_place(written);
      if (!reachable()) return {};
      return selected;
    }
    auto *prepared = prepare_argument(expr, 0);
    if (!reachable()) return {};
    auto *address = view_address(prepared);
    auto *lexical = written.kind == Expression::Kind::field && destination.product_field
        ? lexical_graph_owner(*written.children.front()) : nullptr;
    // The source can move the backing after selecting a loan or its inline
    // field. An incoming regional role carries the caller's actual controller.
    const bool field = written.kind == Expression::Kind::field && destination.product_field;
    if (expr.kind == Expression::Kind::transfer && (field || written.kind == Expression::Kind::name) &&
        destination.owners.size() == 1 && program_->bits_payload(destination.type)) {
      const auto role = *destination.owners.begin();
      if (lexical || (region_controllers_ && region_controllers_->contains(role)) ||
          (frame_ && std::ranges::find(frame_->inputs, std::optional{role}, &CheckedInput::regional_loan_owner) != frame_->inputs.end())) {
        auto *owner = lexical ? lexical : selected_owner(written);
        const auto bytes = module_.getDataLayout().getTypeAllocSize(inline_layout(destination.type)).getFixedValue();
        return TargetLocator{owner, regional_locator(owner, address), integer(bytes)};
      }
    }
    auto *owner = expr.kind != Expression::Kind::rebind ? nullptr
        : lexical ? lexical : fact.regional_storage ? selected_owner(expr) : nullptr;
    if (!owner) return NativeSlot{address};
    if (written.kind == Expression::Kind::field && destination.product_field &&
        destination.operand_type.kind != Type::exception) {
      const auto &type = fact.operand_type;
      auto *bytes = type.kind == Type::abstract_type ? graph_size(abstract_edge_layout(), owner)
          : erased_raw_extent(type) ? graph_size({stored_extent32_, stored_extent_}, owner)
          : graph_geometry(graph_is_narrow(owner), 4, 8);
      return GraphSlot{{owner, regional_locator(owner, address), bytes}};
    }
    return OffsetSlot{address, owner};
  }
  llvm::Value *prepare_assignment_source(const Expression &expr, const AssignmentDestination &prepared) {
    const auto &assignment = checked_.at(&expr);
    if (std::holds_alternative<const ReferenceSlot *>(prepared)) {
      const auto source = capture_array_place(assignment.argument(expr, 1));
      if (!reachable()) return nullptr;
      auto *selection = b_.CreateInsertValue(llvm::PoisonValue::get(array_selection_),
          source.region ? source.region : null_pointer(), array_selection_owner);
      return b_.CreateInsertValue(selection, source.position, array_selection_position);
    }
    if (expr.kind != Expression::Kind::transfer || !inline_aggregate_type(assignment.operand_type))
      return prepare_argument(expr, 1);
    auto *source = emit_aggregate_source(assignment.argument(expr, 1));
    return reachable() ? pack_address(source) : nullptr;
  }
  llvm::Value *assign_prepared(const Expression &expr, AssignmentDestination prepared, llvm::Value *source) {
    if (const auto *array = std::get_if<const ReferenceSlot *>(&prepared)) {
      const ArrayPlace place{b_.CreateExtractValue(source, array_selection_position),
                             b_.CreateExtractValue(source, array_selection_owner), true};
      store_array_place(**array, place);
      const auto bytes = module_.getDataLayout().getTypeAllocSize(array_header_).getFixedValue();
      return resolve_array_place(place, bytes);
    }
    if (expr.kind == Expression::Kind::transfer) {
      auto *destination = [&]() {
        if (auto *target = std::get_if<TargetLocator>(&prepared)) return resolve_target(*target).address;
        if (auto *word = std::get_if<CurrentWord>(&prepared)) return word_address(*word);
        if (auto *element = std::get_if<IndexedSelection>(&prepared)) return resolve_indexed(*element);
        return std::get<NativeSlot>(prepared).address;
      }();
      const auto &type = checked_.at(&expr).operand_type;
      if (inline_aggregate_type(type))
        b_.CreateCall(bits_transfer(type), {destination, view_address(source)});
      else assign_place(destination, source, expr);
      return destination;
    }
    const auto *graph = std::get_if<GraphSlot>(&prepared);
    const auto *offset = std::get_if<OffsetSlot>(&prepared);
    auto *owner = graph ? graph->field.owner : offset ? offset->owner : nullptr;
    auto *destination = graph ? resolve_target(graph->field).address
        : offset ? offset->slot : std::get<NativeSlot>(prepared).address;
    auto *target = view_address(source);
    const auto &assignment = checked_.at(&expr);
    if (assignment.operand_type.kind == Type::raw_extent)
      return store_extent(destination, owner, target, assignment.operand_type, graph != nullptr);
    if (assignment.operand_type.kind == Type::abstract_type)
      store_abstract_edge(destination, owner, target, checked_.at(&assignment.argument(expr, 1)).type);
    else if (graph != nullptr)
      store_graph_edge(destination, owner, regional_locator(owner, target, 0));
    else if (owner) {
      const auto &operand = checked_.at(&assignment.argument(expr, 1));
      auto *position = operand.type == Type::null_ref ? integer(UINT64_MAX) : regional_locator(owner, target);
      b_.CreateStore(position, destination);
    } else b_.CreateStore(target, destination);
    return target;
  }
  llvm::Value *emit_here_reception(const Expression &expr, const CheckedOperation &plan) {
    std::vector<AssignmentDestination> destinations(expr.children.size());
    for (const auto index : plan.here_receiving_destinations) {
      destinations[index] = prepare_assignment_destination(*expr.children[index]);
      if (!reachable()) return nullptr;
    }
    for (size_t i = 0; i < expr.children.size(); ++i) {
      const auto &item = *expr.children[i];
      if (!std::holds_alternative<std::monostate>(destinations[i])) {
        auto *offered = prepare_assignment_source(item, destinations[i]);
        if (!reachable()) return nullptr;
        assign_prepared(item, destinations[i], offered);
      } else {
        emit_expression(item, Discard{});
        if (!reachable()) return nullptr;
      }
    }
    return empty_scalar();
  }
  template <typename Construct>
  llvm::Value *initialize_reference_target(const Expression &source, llvm::Value *storage, const Construct &initialize) {
    auto *value = emit_expression(source, Projection::receiver);
    if (!reachable()) return nullptr;
    auto *existing = b_.GetInsertBlock(), *construct = block("storage.construct"), *ready = block("storage.ready");
    auto *target = view_address(value);
    b_.CreateCondBr(b_.CreateICmpEQ(b_.CreateExtractValue(value, 1), b_.getInt32(0)), ready, construct);
    b_.SetInsertPoint(construct);
    initialize(value);
    auto *constructed = b_.GetInsertBlock(); b_.CreateBr(ready);
    b_.SetInsertPoint(ready);
    auto *selected = b_.CreatePHI(b_.getPtrTy(), 2, "storage.target");
    selected->addIncoming(target, existing); selected->addIncoming(storage, constructed);
    return selected;
  }
  llvm::Value *declare_local(const Expression &declaration) {
    const auto &binding = checked_.at(&declaration);
    if (binding.builtin == BuiltinOperation::select_raw_element) {
      const auto &element = ungrouped_expression(*declaration.children.front());
      const auto selected = select_indexed_place(element);
      if (!reachable()) return nullptr;
      auto *descriptor = extent_descriptor(selected.position, integer(selected.bytes));
      b_.CreateStore(descriptor, binding_slot(*binding.binding));
      return empty_scalar();
    }
    if (auto *header = span_header(declaration)) {
      auto *offset = emit_expression(*declaration.children.front(), Projection::target);
      if (!reachable()) return nullptr;
      b_.CreateStore(offset, header);
      return empty_scalar();
    }
    llvm::Value *reserved = nullptr;
    if (const auto allocator = binding.extent_allocator) {
      auto *layout = inline_layout(binding.operand_type);
      const auto &data = module_.getDataLayout();
      reserved = allocate_extent(allocation_capability(*allocator), integer(data.getTypeAllocSize(layout).getFixedValue()),
                                 data.getABITypeAlign(layout).value(), declaration.at);
    }
    if (binding.type == Type::never)
      return emit_expression(*declaration.children.front(), Discard{});
    if (auto *destination = bindings_.at(*binding.binding).address<AbstractSelection>()) {
      const auto &initializer = *declaration.children.front();
      auto *source = emit_expression(initializer, Projection::slot);
      if (!reachable()) return nullptr;
      auto *owner = selected_owner(initializer);
      store_graph_edge(destination, owner, load_graph_edge(source, owner));
      copy_abstract_discriminator(source, destination, owner);
      return empty_scalar();
    }
    if (const auto *loan = bindings_.at(*binding.binding).reference()) {
      if (loan->type.kind == Type::array && (loan->may_be_direct || loan->shared_slot)) {
        const auto selected = capture_array_place(*declaration.children.front());
        if (!reachable()) return nullptr;
        store_array_place(*loan, selected);
        return empty_scalar();
      }
      const auto &initializer = *declaration.children.front();
      if (scalar_type(loan->type) && std::holds_alternative<LexicalOwner>(loan->owner)) {
        if (lexical_span_frame_->scalar_storage.contains(*binding.binding)) {
          auto *layout = native_type(loan->type);
          const auto &data = module_.getDataLayout();
          auto *size = integer(data.getTypeAllocSize(layout).getFixedValue());
          auto *span = loan_controller(*loan);
          auto *offset = reserve_span(span, size, data.getABITypeAlign(layout).value(), declaration.at);
          if (initializer.kind == Expression::Kind::make_object && !checked_.at(&declaration).place) {
            initialize_scalar(initializer, TargetLocator{span, offset, size});
            if (!reachable()) return nullptr;
            b_.CreateStore(offset, loan->offset);
            return empty_scalar();
          }
          auto *value = emit_expression(initializer);
          if (!reachable()) return nullptr;
          value = convert_result(declaration, initializer, value);
          assign_place(span_address(span, offset, size), value, declaration, &CheckedOperation::operand_type);
          b_.CreateStore(offset, loan->offset);
          return empty_scalar();
        }
        if (checked_.at(&initializer).scalar_selection_result(initializer.kind)) {
          const auto selected = select_managed_scalar(initializer, Projection::lexical_position);
          if (!selected) return nullptr;
          b_.CreateStore(selected->offset, loan->offset);
          return empty_scalar();
        }
        if (checked_.at(&initializer).type == Type::null_ref) {
          b_.CreateStore(integer(UINT64_MAX), loan->offset);
          return empty_scalar();
        }
        if (initializer.kind == Expression::Kind::name) {
          const auto &prior = checked_.at(&initializer);
          const auto *source = prior.binding ? bindings_.at(*prior.binding).reference() : nullptr;
          if (!source || !std::holds_alternative<LexicalOwner>(source->owner))
            implementation_gap(initializer.at, "lexical loan without a planned target");
          b_.CreateStore(loan_position(*source), loan->offset);
          return empty_scalar();
        }
        if (const auto &call = checked_.at(&initializer); call.callee && call.borrowed_result) {
          const auto *callee = lexical_span_layouts_.frame(program_->instances.at(*call.callee).method);
          if (!callee || !callee->scalar_result) implementation_gap(initializer.at, "unproved lexical loan result");
          std::vector<llvm::Value *> owners;
          auto *result = emit_ordinary_call(initializer, owners);
          if (!reachable()) return nullptr;
          b_.CreateStore(b_.CreateExtractValue(result, 0), loan->offset);
          return empty_scalar();
        }
        if (initializer.kind == Expression::Kind::field && checked_.at(&initializer).product_field) {
          auto *backing = lexical_graph_owner(*initializer.children.front());
          if (!backing) implementation_gap(initializer.at, "a projected binding without lexical placement");
          auto *target = emit_expression(initializer, Projection::target);
          if (reachable()) b_.CreateStore(regional_locator(backing, target), loan->offset);
          return empty_scalar();
        }
        if (initializer.kind != Expression::Kind::index)
          implementation_gap(initializer.at, "this lexical loan initializer");
        const auto selected = select_indexed_place(initializer);
        if (!reachable()) return nullptr;
        if (!selected.span) throw std::logic_error("element loan without its planned lexical backing");
        b_.CreateStore(selected.position, loan->offset);
        return empty_scalar();
      }
      const auto &origin = ungrouped_expression(initializer);
      const auto &input = checked_.at(&origin);
      const auto *prior = origin.kind == Expression::Kind::name && input.binding
          ? bindings_.at(*input.binding).reference() : nullptr;
      if (declaration.declaration_kind == "ptr" && regional_cell_source(*loan, initializer)) {
        const auto target = receive_regional_cell(*loan, initializer, &declaration);
        if (!target) return nullptr;
        if (const auto saved = saved_reference_owner_slots_.find(*binding.binding + 1);
            saved != saved_reference_owner_slots_.end())
          b_.CreateStore(target->owner, saved->second);
        return empty_scalar();
      }
      // An indexed selection and each copy keep the supplying region's
      // offset. The destination slot's checked type supplies its extent.
      if (!loan->may_be_direct && (input.scalar_selection_result(origin.kind) ||
          (input.callee && input.regional_borrowed_result && scalar_type(input.type) && !input.nullable_view))) {
        const auto target = select_managed_scalar(origin, Projection::regional_position);
        if (!target) return nullptr;
        if (const auto saved = saved_reference_owner_slots_.find(*binding.binding + 1);
            saved != saved_reference_owner_slots_.end())
          b_.CreateStore(target->owner, saved->second);
        receive_owner(*loan, target->owner);
        b_.CreateStore(target->offset, loan->offset);
        return empty_scalar();
      }
      if (input.regional_inline_element || (prior && !prior->may_be_direct &&
          !std::holds_alternative<LexicalOwner>(prior->owner) && program_->bits_payload(loan->type))) {
        const auto selected = PreparedLoan::select(*this, origin);
        if (!selected) return nullptr;
        if (const auto saved = saved_reference_owner_slots_.find(*binding.binding + 1);
            saved != saved_reference_owner_slots_.end())
          b_.CreateStore(selected->owner(), saved->second);
        receive_owner(*loan, selected->owner());
        b_.CreateStore(selected->position(*this), loan->offset);
        return empty_scalar();
      }
      const auto selected = checked_.at(&initializer).type == Type::null_ref
          ? SelectedPlace{null_pointer(), selected_owner(declaration)} : prepare_reference(initializer);
      if (!reachable()) return nullptr;
      if (const auto saved = saved_reference_owner_slots_.find(*binding.binding + 1);
          saved != saved_reference_owner_slots_.end())
        b_.CreateStore(selected.owner, saved->second);
      receive_owner(*loan, selected.owner);
      b_.CreateStore(regional_locator(selected.owner, selected.address), loan->offset);
      return empty_scalar();
    }
    if (const auto owner = saved_reference_owner_slots_.find(*binding.binding + 1);
        owner != saved_reference_owner_slots_.end()) {
      const auto saved = prepare_reference(*declaration.children.front());
      if (!reachable()) return nullptr;
      b_.CreateStore(saved.owner, owner->second);
      b_.CreateStore(saved.address, binding_slot(*binding.binding));
      return empty_scalar();
    }
    const auto &source = checked_.at(declaration.children.front().get());
    const bool same_place = binding.place && binding.place == source.place;
    {
      const std::tuple<bool, bool, bool> mode = std::tuple<bool, bool, bool>{binding.view, binding.mixed_view, same_place};
      const auto [borrowed, mixed, same_place] = mode;
      const auto &binding = checked_.at(&declaration);
      auto *address = reserved;
      if (!address) address = binding.place ? static_cast<llvm::Value *>(storage_.at(*binding.place)) : null_pointer();
      if (binding.here_materialization_owner) {
        const auto &initializer = *declaration.children.front();
        auto *value = emit_expression(initializer);
        if (!reachable()) return static_cast<llvm::Value *>(nullptr);
        auto *representation = native_type(binding.operand_type);
        const auto &layout = module_.getDataLayout();
        auto *owner = owner_identity(*binding.here_materialization_owner, declaration.at);
        address = allocate_lexical_extent(owner, integer(layout.getTypeAllocSize(representation).getFixedValue()),
                                          layout.getABITypeAlign(representation).value(), declaration.at);
        assign_place(address, convert_result(declaration, initializer, value), declaration, &CheckedOperation::operand_type);
      } else if (mixed) {
        address = initialize_reference_target(*declaration.children.front(), address, [&](llvm::Value *value) {
          assign_place(address, value, declaration, &CheckedOperation::operand_type);
        });
        if (!reachable()) return static_cast<llvm::Value *>(nullptr);
      } else if (borrowed || same_place) {
        const auto &initializer = *declaration.children.front();
        address = source.exception_owner && materialized_exception(source.type)
            ? materialized_exception_object(initializer).target
            : emit_expression(initializer, Projection::target);
        if (!reachable()) return static_cast<llvm::Value *>(nullptr);
      } else if (inline_aggregate_type(binding.operand_type)) {
        auto *source = emit_aggregate_source(*declaration.children.front());
        if (!reachable()) return static_cast<llvm::Value *>(nullptr);
        b_.CreateCall(bits_transfer(binding.operand_type), {address, source});
      } else {
        const auto *initializer = declaration.children.front().get();
        auto *value = emit_expression(*initializer);
        if (!reachable()) return static_cast<llvm::Value *>(nullptr);
        value = convert_result(declaration, *initializer, value);
        assign_place(address, value, declaration, &CheckedOperation::operand_type);
      }
      if (auto *slot = bindings_.at(*binding.binding).address<NativeSlot>()) b_.CreateStore(address, slot);
      return empty_scalar();
    }
  }
  llvm::Value *emit_text_access(const Expression &expr, BuiltinOperation operation, bool discard) {
    const auto &source = *expr.children[0];
    const bool rune_access = operation == BuiltinOperation::text_rune || operation == BuiltinOperation::text_rune_width;
    PreparedTextLoan retained;
    llvm::Value *view = nullptr;
    if (rune_access) {
      const auto selected = prepare_reference(source);
      if (!reachable()) return nullptr;
      retained = retain_text_loan(source, selected.address, selected.owner);
    } else {
      view = emit_expression(source, Projection::target);
    }
    if (!reachable()) return nullptr;
    if (operation == BuiltinOperation::text_size) {
      auto *size = text_size(b_, view);
      return pack(size, Type::uint64);
    }
    auto *first = emit_expression(*expr.children[1]);
    if (!reachable()) return nullptr;
    first = unpack(first, Type::uint64);
    if (rune_access) {
      view = resolve_text_loan(retained);
      const bool width_only = operation == BuiltinOperation::text_rune_width;
      auto decode = runtime("cod_lang_read_text_scalar", b_.getInt64Ty(),
          {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty()});
      auto *value = b_.CreateCall(decode, {view, first, integer(width_only)});
      auto *ready = block("text.scalar.ready"), *invalid = block("text.scalar.invalid");
      b_.CreateCondBr(b_.CreateICmpNE(value, integer(UINT64_MAX)), ready, invalid);
      b_.SetInsertPoint(invalid);
      save_abrupt(outcome(empty_scalar(), integer(exception_id(ExceptionCategory::index_out_of_bounds)),
                         integer(site(expr.at)), null_pointer(), first, text_size(b_, view)));
      b_.CreateBr(control_->exit);
      b_.SetInsertPoint(ready);
      return pack(value, width_only ? Type::uint64 : Type::rune);
    }
    if (operation == BuiltinOperation::text_byte) {
      auto *size = text_size(b_, view);
      auto *ready = block("text.byte.ready"), *invalid = block("text.byte.invalid");
      b_.CreateCondBr(b_.CreateICmpULT(first, size), ready, invalid);
      b_.SetInsertPoint(invalid);
      save_abrupt(outcome(empty_scalar(), integer(exception_id(ExceptionCategory::index_out_of_bounds)),
                         integer(site(expr.at)), null_pointer(), first, size));
      b_.CreateBr(control_->exit);
      b_.SetInsertPoint(ready);
      auto *bytes = text_bytes(b_, view);
      auto *byte = b_.CreateLoad(b_.getInt8Ty(), b_.CreateGEP(b_.getInt8Ty(), bytes, first));
      return pack(byte, Type::uint8);
    }
    auto *past = emit_expression(*expr.children[2]);
    if (!reachable()) return nullptr;
    past = unpack(past, Type::uint64);
    auto *result = slot(b_.getPtrTy(), "text.slice");
    auto *owner = lexical_allocation_owner();
    auto slice = runtime("cod_lang_lexical_text_slice", b_.getInt32Ty(),
        {b_.getPtrTy(), b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty(), b_.getPtrTy()});
    auto *status = b_.CreateCall(slice, {owner, view, first, past, result});
    auto *ready = block("text.slice.ready"), *invalid = block("text.slice.invalid"), *failed = block("text.slice.failed");
    auto *completion = b_.CreateSwitch(status, failed, 2);
    completion->addCase(b_.getInt32(COD_TEXT_SLICE_READY), ready);
    completion->addCase(b_.getInt32(COD_TEXT_SLICE_INVALID), invalid);
    b_.SetInsertPoint(invalid);
    fail_path(ExceptionCategory::type_assertion_failed, expr.at);
    b_.SetInsertPoint(failed);
    fail_path(ExceptionCategory::out_of_memory, expr.at);
    b_.SetInsertPoint(ready);
    return discard ? empty_scalar() : load(result);
  }
  llvm::Value *emit_regional_text(const Expression &expr, bool discard) {
    const auto &input = *expr.children.front();
    const auto selected = prepare_reference(input);
    if (!reachable()) return nullptr;
    const auto &allocator = checked_.at(&expr).extent_allocator.value();
    auto *backing = b_.CreateExtractValue(allocation_capability(allocator), 1);
    const auto &plan = checked_.at(&expr).text_allocation.value();
    const bool builder = plan.kind == CheckedOperation::TextAllocation::builder_snapshot;
    llvm::Value *size;
    if (builder) {
      auto used = runtime("cod_lang_lexical_builder_size", b_.getInt64Ty(), {b_.getPtrTy()});
      size = b_.CreateCall(used, {selected.address});
    } else {
      size = text_size(b_, selected.address);
    }
    auto *extent = b_.CreateAdd(size, integer(sizeof(std::uint64_t) + 1));
    auto *result = slot(b_.getPtrTy(), "region.text");
    llvm::Value *status;
    if (builder) {
      auto finish = runtime("cod_lang_region_builder_finish", b_.getInt64Ty(),
          {b_.getPtrTy(), b_.getPtrTy(), b_.getPtrTy()});
      status = b_.CreateCall(finish, {backing, selected.address, result});
    } else {
      auto create = runtime("cod_lang_region_text_create", b_.getInt64Ty(),
          {b_.getPtrTy(), b_.getPtrTy(), b_.getPtrTy(), b_.getPtrTy()});
      status = b_.CreateCall(create, {backing, selected.address, selected.owner, result});
    }
    check_region_reservation(backing, extent, status, expr.at);
    return discard ? empty_scalar() : load(result);
  }
  llvm::Value *emit_expression(const Expression &expr, Projection projection = Projection::value) {
    return emit_expression(expr, Receive{projection});
  }
  llvm::Value *emit_expression(const Expression &expr, ResultUse use) {
    const auto &fact = checked_.at(&expr);
    const bool abrupt = fact.type == Type::never;
    auto *receipt = std::get_if<Receive>(&use);
    // An abrupt mixed branch has no target/slot result. Retain its intermediate
    // value or view through cleanup without forcing the parent's result shape.
    if (receipt && !carries_value(receipt->projection) && abrupt && fact.mixed_view)
      receipt->projection = Projection::receiver;
    llvm::Value *value;
    if (receipt && receipt->projection == Projection::receiver && !fact.mixed_view) {
      if (!fact.view) return emit_expression(expr);
      auto *target = emit_expression(expr, Projection::target);
      if (!reachable()) return nullptr;
      // Receiver-only target encoding reserves tag zero for a target address.
      value = b_.CreateInsertValue(empty_scalar(), b_.CreatePtrToInt(target, b_.getInt64Ty()), 0);
    } else value = emit_checked_expression(expr, use);
    if (abrupt) {
      if (reachable()) b_.CreateUnreachable();
      return nullptr;
    }
    return value;
  }
  static Projection result_source(const CheckedOperation &fact) {
    if (!fact.view || fact.type == Type::never) return Projection::value;
    return fact.mixed_view ? Projection::receiver : Projection::target;
  }
  llvm::Value *emit_projected_value(const Expression &expr, Projection source) {
    const auto &fact = checked_.at(&expr);
    using K = Expression::Kind;
    // Propagate an independent word demand to the protected tail. Reading
    // an arm's address after its cleanup would observe a different value.
    if (fact.case_place_requires_read || (source == Projection::target && scalar_type(fact.type) &&
        !fact.nullable_view && (expr.kind == K::block || expr.kind == K::conditional ||
        expr.kind == K::case_expression || expr.kind == K::try_scope))) source = Projection::value;
    auto *result = emit_expression(expr, source);
    if (source == Projection::value || !reachable()) return result;
    if (source == Projection::target) return load_place(checked_address(result, expr, expr.at), expr);
    // Carry bits or the selected target through the operand's own cleanup.
    // The receiver encoding reserves tag zero for a target address.
    auto *direct = block("projection.direct"), *borrowed = block("projection.target"), *done = block("projection.ready");
    b_.CreateCondBr(b_.CreateICmpEQ(b_.CreateExtractValue(result, 1), b_.getInt32(0)), borrowed, direct);
    b_.SetInsertPoint(direct);
    auto *value_path = b_.GetInsertBlock(); b_.CreateBr(done);
    b_.SetInsertPoint(borrowed);
    auto *value = load_place(checked_address(view_address(result), expr, expr.at), expr);
    auto *target_path = b_.GetInsertBlock(); b_.CreateBr(done);
    b_.SetInsertPoint(done);
    auto *selected = b_.CreatePHI(scalar_, 2, "projection.value");
    selected->addIncoming(result, value_path); selected->addIncoming(value, target_path);
    return selected;
  }
  llvm::Value *emit_joined_bits(const Expression &join, const Expression &arm) {
    const auto &fact = checked_.at(&arm);
    const auto source = checked_.at(&join).scalar_value_join ? result_source(fact) : Projection::value;
    auto *value = emit_projected_value(arm, source);
    return reachable() ? convert_result(join, arm, value, &CheckedOperation::type) : nullptr;
  }
  llvm::Value *emit_case_scope(const Expression &body) {
    const auto arguments = prepare_arguments(body);
    if (!reachable()) return nullptr;
    auto *result = invoke(body, arguments);
    propagate(result);
    return result;
  }
  void emit_case_item(llvm::BasicBlock *breaking, llvm::BasicBlock *scanning, const std::function<void()> &emit) {
    if (!breaking && !scanning) { emit(); return; }
    Control item{control_, block("case.transfer")};
    control_ = &item;
    emit();
    control_ = item.parent;
    auto *normal = b_.GetInsertBlock();
    b_.SetInsertPoint(item.exit);
    auto *dispatch = b_.CreateSwitch(load(completion_.kind), control_->exit, bool(breaking) + bool(scanning));
    if (breaking) dispatch->addCase(b_.getInt8(CompletionKind::case_break), breaking);
    if (scanning) {
      auto *resume = block("case.resume");
      dispatch->addCase(b_.getInt8(CompletionKind::case_scan), resume);
      b_.SetInsertPoint(resume);
      b_.CreateStore(empty_scalar(), completion_.value);
      b_.CreateStore(b_.getInt8(0), completion_.kind);
      b_.CreateBr(scanning);
    }
    b_.SetInsertPoint(normal);
  }
  llvm::Value *pack_address(llvm::Value *address) {
    return b_.CreateInsertValue(empty_scalar(), b_.CreatePtrToInt(address, b_.getInt64Ty()), 0);
  }
  llvm::Value *emit_membership(const Expression &expr, const CheckedOperation &test, bool discard) {
    const auto &operand = *expr.children.front();
    const auto &source = checked_.at(&operand);
    if (test.stored_concrete_test) {
      auto *slot = emit_expression(operand, Projection::slot);
      if (!reachable()) return nullptr;
      if (discard) return empty_scalar();
      auto *tag = b_.CreateLoad(b_.getInt64Ty(), graph_discriminator_address(slot, selected_owner(operand)));
      return pack(b_.CreateICmpEQ(tag, integer(*test.stored_concrete_test)), Type::boolean);
    }
    auto *target = emit_expression(operand, source.view ? Projection::target : Projection::value);
    if (!reachable()) return nullptr;
    if (discard) return empty_scalar();
    const bool nullable = source.targets.contains(null_target);
    if (!test.sum_constructor) {
      return pack(test.integer && nullable ? b_.CreateIsNotNull(target) : b_.getInt1(test.integer), Type::boolean);
    }
    if (!nullable) return pack(sum_tag_matches(target, *test.sum_constructor), Type::boolean);

    auto *start = b_.GetInsertBlock();
    auto *present = block("membership.present"), *done = block("membership.done");
    b_.CreateCondBr(b_.CreateIsNull(target), done, present);
    b_.SetInsertPoint(present);
    auto *matches = sum_tag_matches(target, *test.sum_constructor);
    b_.CreateBr(done);
    b_.SetInsertPoint(done);
    auto *result = b_.CreatePHI(b_.getInt1Ty(), 2);
    result->addIncoming(b_.getFalse(), start);
    result->addIncoming(matches, present);
    return pack(result, Type::boolean);
  }
  bool slice_pattern_accepts(const CasePattern::Slice &pattern, size_t schema) const {
    const auto &fields = program_->schemas.at(schema).fields;
    for (size_t field = 0; field < pattern.bindings.size(); ++field) {
      const bool supplied = fields[field].type != Type::boolean;
      if (supplied != bool(pattern.supplied & (1u << field))) return false;
      const auto *binding = pattern.bindings[field];
      if (binding && binding->annotation && checked_.at(binding).type != fields[field].type) return false;
    }
    return true;
  }

  void receive_slice_pattern(const CasePattern::Slice &pattern, size_t schema, llvm::Value *address,
                             llvm::BasicBlock *matched, llvm::BasicBlock *next) {
    auto *layout = product_layout(schema);
    auto *inclusive = b_.CreateLoad(b_.getInt1Ty(), b_.CreateStructGEP(layout, address, 3));
    auto *receive = block("slice.pattern.fields");
    b_.CreateCondBr(b_.CreateICmpEQ(inclusive, b_.getInt1(pattern.stop_inclusive)), receive, next);
    b_.SetInsertPoint(receive);
    for (size_t field = 0; field < pattern.bindings.size(); ++field) {
      if (const auto *site = pattern.bindings[field]) {
        const auto &binding = checked_.at(site);
        const auto &type = program_->schemas.at(schema).fields[field].type;
        auto *bits = b_.CreateLoad(native_type(type), b_.CreateStructGEP(layout, address, field));
        auto *value = pack(bits, type);
        if (binding.type.kind == Type::selector_field) {
          // The matched schema identifies the field's nominal type even
          // when the ordinary scalar transport shares its backing tag.
          const Type selector{Type::product, {}, schema};
          value = b_.CreateInsertValue(value, b_.getInt32(tag(selector)), 1);
        }
        store_incoming(*binding.place, value);
      }
    }
    b_.CreateBr(matched);
  }

  void test_slice_pattern(const CasePattern::Slice &pattern, const Type &subject, llvm::Value *value,
                          llvm::BasicBlock *matched, llvm::BasicBlock *next) {
    if (program_->slice_value(subject)) {
      if (slice_pattern_accepts(pattern, subject.identity))
        receive_slice_pattern(pattern, subject.identity, value, matched, next);
      else b_.CreateBr(next);
      return;
    }
    auto *address = view_address(value);
    auto *dispatch = b_.CreateSwitch(b_.CreateExtractValue(value, 1), next);
    for (const auto schema : program_->slice_schemas) {
      if (!slice_pattern_accepts(pattern, schema)) continue;
      const Type member{Type::product, {}, schema};
      auto *test = block("slice.pattern.policy");
      dispatch->addCase(b_.getInt32(tag(member)), test);
      b_.SetInsertPoint(test);
      auto *payload = b_.CreateStructGEP(selector_snapshot_layout(member), address, 1);
      receive_slice_pattern(pattern, schema, payload, matched, next);
    }
  }

  llvm::Value *emit_case(const Expression &expr, const Type &subject_type, bool borrowed, bool may_be_null,
                         bool reaches_end, bool result_view, bool projects, ResultUse use) {
    using K = Expression::Kind;
    const auto &subject = *expr.children.front();
    const auto *receipt = std::get_if<Receive>(&use);
    const bool discard = !receipt;
    const bool select_place = result_view && receipt && receipt->projection == Projection::target;
    const bool position = receipt && selects_position(receipt->projection);
    if (position && (!result_view || reaches_end || expr.case_breaks))
      implementation_gap(expr.at, "a case position without a continuing selection");
    if ((select_place || position) && checked_.at(&expr).case_place_requires_read)
      implementation_gap(expr.at, "the selected case place has no proved lifetime beyond its arm");
    const auto array_place = borrowed && subject_type.kind == Type::array
        ? std::optional{capture_array_place(subject)} : std::nullopt;
    // Take the subject's selection once. An arm can rebind the slot or
    // grow its backing before the next guard is reached.
    std::optional<TargetLocator> scalar;
    if (borrowed && scalar_type(subject_type) && subject.kind == K::name) {
      if (const auto id = checked_.at(&subject).binding)
        if (const auto *loan = bindings_.at(*id).reference(); loan && !loan->may_be_direct)
          scalar = select_target(*loan);
    }
    const bool lexical_reuse = checked_.at(&expr).lexical_reuse_case;
    const bool abstract = borrowed && subject_type.kind == Type::abstract_type && !lexical_reuse;
    const auto subject_projection = abstract || lexical_reuse ? Projection::slot : borrowed ? Projection::target : Projection::value;
    auto *subject_value = array_place || scalar ? nullptr : emit_expression(subject, subject_projection);
    if (!reachable()) return nullptr;
    const bool regional = checked_.at(&expr).regional_storage;
    const bool regional_subject = borrowed &&
        (regional || (subject_type.kind == Type::sum && checked_.at(&subject).regional_storage));
    auto *owner = scalar ? scalar->owner : array_place ? nullptr : lexical_graph_owner(subject);
    if (!array_place && !owner && regional_subject) owner = selected_owner(subject);
    auto *offset = scalar ? scalar->offset :
        owner ? (abstract ? load_graph_edge(subject_value, owner) : regional_locator(owner, subject_value)) : nullptr;
    auto *extent = scalar ? scalar->extent :
        owner && !abstract ? graph_size(graph_target_layout(subject_type), owner) : nullptr;
    auto *concrete_tag = abstract
        ? b_.CreateLoad(b_.getInt64Ty(), graph_discriminator_address(subject_value, owner)) : nullptr;
    auto *join = block("case.join");
    auto *breaking = expr.case_breaks ? block("case.break") : nullptr;
    std::vector<std::pair<llvm::Value *, llvm::BasicBlock *>> incoming;
    for (const auto &entry : std::span(expr.children).subspan(1)) {
      if (!reachable()) break;
      const auto &item = *entry;
      if (lexical_reuse && item.kind == K::case_arm && !item.receiving &&
          !item.slice_case_pattern && !item.case_bindings.empty()) continue;
      if (item.kind != K::case_arm) {
        emit_case_item(breaking, nullptr, [&] {
          emit_expression(item, Discard{});
        });
        continue;
      }

      const auto header_bytes = module_.getDataLayout().getTypeAllocSize(array_header_).getFixedValue();
      auto *selected = array_place ? resolve_array_place(*array_place, header_bytes)
                                   : extent ? region_address(owner, offset, extent) : subject_value;
      auto *selected_arm = block("case.matched"), *next = block("case.next");
      const auto &checked = checked_.at(&item);
      const auto pattern = checked.case_pattern;
      using P = CasePattern::Kind;
      switch (pattern.kind) {
      case P::any:
        b_.CreateBr(selected_arm);
        break;
      case P::null:
        if (may_be_null) b_.CreateCondBr(b_.CreateIsNull(selected), selected_arm, next);
        else b_.CreateBr(next);
        break;
      case P::present:
        if (may_be_null) b_.CreateCondBr(b_.CreateIsNotNull(selected), selected_arm, next);
        else b_.CreateBr(selected_arm);
        break;
      case P::slice:
        test_slice_pattern(*pattern.slice_pattern, subject_type, selected, selected_arm, next);
        break;
      case P::code:
        if (may_be_null) {
          auto *present = block("case.present");
          b_.CreateCondBr(b_.CreateIsNull(selected), next, present);
          b_.SetInsertPoint(present);
        }
        if (abstract) {
          b_.CreateCondBr(b_.CreateICmpEQ(concrete_tag, integer(pattern.code)), selected_arm, next);
        } else if (pattern.constructor) {
          b_.CreateCondBr(sum_tag_matches(selected, *pattern.constructor), selected_arm, next);
        } else if (program_->selector_abstraction(subject_type)) {
          const Type member{Type::product, {}, pattern.code};
          auto *matches = b_.CreateICmpEQ(b_.CreateExtractValue(selected, 1), b_.getInt32(tag(member)));
          b_.CreateCondBr(matches, selected_arm, next);
        } else {
          auto *payload = borrowed ? load_place(selected, subject) : selected;
          auto *bits = unpack(payload, subject_type);
          auto *code = llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(bits->getType()), pattern.code);
          b_.CreateCondBr(b_.CreateICmpEQ(bits, code), selected_arm, next);
        }
        break;
      }

      b_.SetInsertPoint(selected_arm);
      if (pattern.kind == P::code && program_->selector_abstraction(subject_type)) {
        const auto &binding = checked_.at(item.case_bindings.front().get());
        auto *payload = b_.CreateStructGEP(selector_snapshot_layout(binding.type), view_address(selected), 1);
        b_.CreateCall(bits_transfer(binding.type), {storage_.at(*binding.place), payload});
      } else if (abstract && pattern.kind == P::code) {
        const auto &binding = checked_.at(item.case_bindings.front().get());
        const auto &loan = std::get<ReferenceSlot>(bindings_.at(*binding.binding).place);
        receive_owner(loan, owner);
        b_.CreateStore(offset, loan.offset);
      } else if (pattern.kind == P::present) {
        const auto &receiver = *item.case_bindings.front();
        const auto &binding = checked_.at(&receiver);
        if (binding.place) {
          auto *value = borrowed ? load_place(selected, subject) : selected;
          assign_place(storage_.at(*binding.place), value, receiver);
        } else if (const auto *loan = bindings_.at(*binding.binding).reference()) {
          if (array_place) store_array_place(*loan, *array_place);
          else {
            if (!owner || !offset) implementation_gap(receiver.at, "a case loan without its target locator");
            receive_owner(*loan, owner);
            b_.CreateStore(offset, loan->offset);
          }
        } else {
          b_.CreateStore(selected, bindings_.at(*binding.binding).address<NativeSlot>());
        }
      }
      for (size_t i = 0; i < checked.case_payload_fields.size(); ++i) {
        const auto &receiver = *item.case_bindings[i];
        const auto &binding = checked_.at(&receiver);
        const auto constructor = *pattern.constructor;
        const auto ordinal = checked.case_payload_fields[i];
        const auto &member = program_->sums.at(constructor.sum).alternatives.at(constructor.alternative).fields.at(ordinal);
        auto *field = sum_field_address(selected, constructor, ordinal, owner);
        if (binding.view) {
          auto *target = member.stores_target() ? sum_field_target(subject, member, field, regional) : field;
          const auto &bound = bindings_.at(*binding.binding);
          if (const auto *loan = bound.reference(); loan && loan->shared_slot) {
            auto *position = owner ? regional_locator(owner, target) : b_.CreatePtrToInt(target, b_.getInt64Ty());
            store_array_place(*loan, {position, owner});
          } else b_.CreateStore(target, bound.address<NativeSlot>());
          continue;
        }
        if (inline_aggregate_type(binding.operand_type)) {
          b_.CreateCall(bits_transfer(binding.operand_type), {storage_.at(*binding.place), field});
          continue;
        }
        auto *payload = load_place(b_, field, StorageFormat{binding.operand_type});
        auto *value = convert_value(payload, binding.operand_type, binding.type);
        assign_place(storage_.at(*binding.place), value, receiver);
      }
      if (item.children.size() == 2) {
        const auto &guard = *item.children.front();
        emit_case_item(breaking, nullptr, [&] {
          auto *condition = emit_expression(guard);
          if (reachable()) {
            auto *body = block("case.accepted");
            b_.CreateCondBr(unpack(condition, Type::boolean), body, next);
            b_.SetInsertPoint(body);
          }
        });
      }
      if (reachable()) {
        const auto &body = *item.children.back();
        if (item.case_resumes && body.kind == K::value_call) {
          auto *result = emit_case_scope(body);
          if (reachable()) {
            const bool resumes = (checked_.at(&item).case_scope_resumes);
            const bool returns = (checked_.at(&item).case_arm_completes);
            if (resumes && returns) {
              auto *returned = block("case.returned");
              b_.CreateCondBr(b_.CreateExtractValue(result, case_scan_field()), next, returned);
              b_.SetInsertPoint(returned);
            }
            if (returns) {
              auto *value = b_.CreateExtractValue(result, 0);
              if (projects && checked_.at(&body).borrowed_result && !discard)
                value = load_place(checked_address(view_address(value), body, body.at), body);
              if (receipt && receipt->projection == Projection::value)
                value = convert_result(expr, body, value, &CheckedOperation::type);
              incoming.emplace_back(value, b_.GetInsertBlock());
              b_.CreateBr(join);
            } else if (resumes) b_.CreateBr(next);
            else b_.CreateUnreachable();
          }
        } else {
          emit_case_item(breaking, item.case_resumes ? next : nullptr, [&] {
            const bool paths = checked_.at(&item).case_arm_completes;
            auto *value = [&](bool completes) -> llvm::Value * {
              if (!completes) {
                emit_expression(body, Discard{});
                if (reachable()) b_.CreateUnreachable();
                return nullptr;
              }
              if (discard || position) return emit_expression(body, use);
              if (!select_place) return emit_joined_bits(expr, body);
              auto *address = emit_expression(body, Projection::target);
              return reachable() ? pack_address(address) : nullptr;
            }(paths);
            if (reachable()) {
              incoming.emplace_back(value, b_.GetInsertBlock());
              b_.CreateBr(join);
            }
          });
        }
      }
      b_.SetInsertPoint(next);
      if (!next->hasNPredecessorsOrMore(1)) b_.CreateUnreachable();
    }
    if (reachable()) {
      if (reaches_end) {
        incoming.emplace_back(empty_scalar(), b_.GetInsertBlock());
        b_.CreateBr(join);
      } else b_.CreateUnreachable();
    }
    if (breaking) {
      b_.SetInsertPoint(breaking);
      if (discard) b_.CreateStore(empty_scalar(), completion_.value);
      auto *value = discard ? empty_scalar() : load(completion_.value);
      b_.CreateStore(empty_scalar(), completion_.value);
      b_.CreateStore(b_.getInt8(0), completion_.kind);
      incoming.emplace_back(value, b_.GetInsertBlock());
      b_.CreateBr(join);
    }
    b_.SetInsertPoint(join);
    if (incoming.empty()) { b_.CreateUnreachable(); return nullptr; }
    if (discard) return empty_scalar();
    // All continuing positions share the checked target owner and layout.
    llvm::Type *layout = scalar_;
    if (position) layout = b_.getInt64Ty();
    auto *result = b_.CreatePHI(layout, incoming.size(), "case.value");
    for (const auto &[value, predecessor] : incoming) result->addIncoming(value, predecessor);
    return select_place ? view_address(result) : result;
  }
  void check_index_bounds(llvm::Value *index, llvm::Value *length, bool signed_index, const Location &at) {
    if (!bounds_checks_) return;
    auto *in_range = b_.CreateICmpULT(index, length);
    if (signed_index) in_range = b_.CreateAnd(in_range, b_.CreateICmpSGE(index, integer(0)));
    auto *valid = block("bounds.valid"), *invalid = block("bounds.failure");
    b_.CreateCondBr(in_range, valid, invalid);
    b_.SetInsertPoint(invalid);
    save_abrupt(outcome(empty_scalar(), integer(exception_id(ExceptionCategory::index_out_of_bounds)),
                        integer(site(at)), null_pointer(), index, length));
    b_.CreateBr(control_->exit);
    b_.SetInsertPoint(valid);
  }
  llvm::Value *resolve_indexed(const IndexedSelection &selection) {
    if (selection.region)
      return resolve_selection(selection.region, selection.position,
          selection.edge_bytes ? selection.edge_bytes : integer(selection.bytes), selection.may_be_direct);
    if (selection.span) return resolve_target({selection.span, selection.position, integer(selection.bytes)}).address;
    return selection.position;
  }
  IndexedSelection select_pack_element(const Expression &expr, const Expression &pack) {
    auto *descriptor = emit_expression(pack, Projection::target);
    if (!reachable()) return {};
    const auto &selector = *expr.children.back();
    auto *value = emit_expression(selector);
    if (!reachable()) return {};
    auto *index = convert(value, checked_.at(&selector).type, Type::uint64);
    check_index_bounds(index, pack_total(descriptor), false, expr.at);
    auto *segments = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(value_pack_descriptor(), descriptor, 0));
    auto *start = b_.GetInsertBlock();
    auto *loop = block("pack.index"), *next = block("pack.index.next"), *found = block("pack.index.found");
    b_.CreateBr(loop);
    b_.SetInsertPoint(loop);
    auto *ordinal = b_.CreatePHI(b_.getInt64Ty(), 2);
    auto *remaining = b_.CreatePHI(b_.getInt64Ty(), 2);
    ordinal->addIncoming(integer(0), start);
    remaining->addIncoming(index, start);
    auto *segment = pack_segment(segments, ordinal);
    auto *count = b_.CreateLoad(b_.getInt64Ty(), pack_field(segment, 1));
    b_.CreateCondBr(b_.CreateICmpULT(remaining, count), found, next);
    b_.SetInsertPoint(next);
    ordinal->addIncoming(b_.CreateAdd(ordinal, integer(1)), next);
    remaining->addIncoming(b_.CreateSub(remaining, count), next);
    b_.CreateBr(loop);
    b_.SetInsertPoint(found);
    auto *data = b_.CreateLoad(b_.getPtrTy(), pack_field(segment, 0));
    const auto layout = value_pack_layout(*checked_.at(&pack).type.target);
    return {b_.CreateGEP(layout.element, data, remaining)};
  }
  llvm::Type *indexed_element_type(ArrayElement slot) {
    if (slot.storage != PlaceKind::value) return b_.getInt64Ty();
    return text_type(slot.type) ? b_.getPtrTy() : inline_layout(slot.type);
  }
  IndexedSelection select_indexed_place(const Expression &expr, llvm::Value **early_reference = nullptr) {
    const auto &array = *expr.children[0];
    if (checked_.at(&array).type.kind == Type::arguments) return select_pack_element(expr, array);
    auto *header = span_header(array);
    auto *span = header ? span_for_array(array) : nullptr;
    const auto place = header ? ArrayPlace{load(header), nullptr}
                              : capture_array_place(array, checked_.at(&expr).regional_storage);
    if (!reachable()) return {};
    auto *region = place.region;
    const auto &array_type = checked_.at(&array).type;
    if (array_type.kind != Type::array) throw std::logic_error("indexed place without a checked array type");
    const auto &shape = program_->arrays.at(array_type.identity);
    const auto slot = shape.slot();
    const bool references = slot.storage != PlaceKind::value;
    auto *element = indexed_element_type(slot);
    const auto prefix = array_prefix(element);
    if (references && !region) throw std::logic_error("reference array index without its checked regional owner");
    if (early_reference) {
      auto *target = emit_expression(*expr.children[1], Projection::target);
      if (!reachable()) return {};
      *early_reference = regional_locator(region, target, 0);
    }
    const auto header_address = [&]() {
      return region || span ? resolve_indexed({place.position, span, region, prefix, place.may_be_direct})
                            : b_.CreateIntToPtr(place.position, b_.getPtrTy());
    };
    if (!span && checked_.at(&array).targets.contains(null_target))
      checked_address(header_address(), array, expr.at);
    const auto &index_expr = *expr.children[expr.kind == Expression::Kind::call ? 2 : 1];
    auto *index_value = emit_expression(index_expr);
    if (!reachable()) return {};
    const auto &index_type = checked_.at(&index_expr).type;
    auto *index = b_.CreateZExtOrTrunc(convert(index_value, index_type, shape.index), b_.getInt64Ty());
    const bool backed = region || span;
    auto *address = bounds_checks_ || !backed || place.may_be_direct ? header_address() : nullptr;
    if (bounds_checks_)
      check_index_bounds(index, array_length(address), brand_backing(shape.index) == Type::integer, expr.at);
    return indexed_slot(place, span, address, element, prefix, references, index);
  }
  IndexedSelection indexed_slot(const ArrayPlace &place, llvm::Value *span, llvm::Value *address,
                                llvm::Type *element, std::uint64_t prefix, bool references, llvm::Value *index) {
    auto *region = place.region;
    if (references) {
      auto *stride = graph_geometry(graph_is_narrow(region), 4, 8);
      auto *displacement = b_.CreateAdd(integer(prefix), b_.CreateMul(index, stride));
      return {b_.CreateAdd(place.position, displacement), nullptr, region, 0, false, stride};
    }
    const auto bytes = module_.getDataLayout().getTypeAllocSize(element).getFixedValue();
    if (!region && !span) return {b_.CreateGEP(element, array_data(address), index)};
    auto *displacement = b_.CreateAdd(integer(prefix), b_.CreateMul(index, integer(bytes)));
    auto *position = b_.CreateAdd(place.position, displacement);
    if (place.may_be_direct) {
      auto *direct = b_.CreateGEP(element, array_data(address), index);
      position = b_.CreateSelect(b_.CreateIsNull(region), b_.CreatePtrToInt(direct, b_.getInt64Ty()), position);
    }
    return {position, span, region, bytes, place.may_be_direct};
  }
  void emit_sum_initializer(const Expression &expr, llvm::Value *destination, llvm::Value *region,
                            std::vector<llvm::Value *> arguments) {
    const auto &fact = checked_.at(&expr);
    const auto constructor = *fact.sum_constructor;
    const auto &alternative = program_->sums.at(constructor.sum).alternatives.at(constructor.alternative);
    for (size_t index = 0; index < alternative.fields.size(); ++index) {
      auto *field = sum_field_address(destination, constructor, index, region);
      arguments.push_back(pack_view(field, alternative.fields[index].type));
    }
    const auto method = program_->instances.at(fact.callee.value()).method;
    propagate(native_call(expr, methods_.at(method), method, std::move(arguments), nullptr, {}, nullptr, region));
  }
  void emit_product_initializer(const Expression &expr, llvm::Value *destination,
                                llvm::StructType *layout, llvm::Value *region) {
    const auto &fact = checked_.at(&expr);
    const auto &schema = program_->schemas.at(fact.type.identity);
    const auto &instance = program_->instances.at(*fact.callee);
    const auto graph = region ? graph_product_layout(fact.type.identity) : GraphLayout{layout, layout};
    auto *offset = region ? regional_locator(region, destination) : nullptr;
    std::vector<llvm::AllocaInst *> slots(schema.fields.size(), nullptr);
    std::vector<llvm::Value *> arguments;
    std::vector<llvm::Value *> loan_owners;
    for (size_t ordinal = 0; ordinal < schema.fields.size(); ++ordinal) {
      if (schema.placement_root_field == ordinal) continue;
      const auto &field = schema.fields[ordinal];
      if (instance.frame.inputs.at(arguments.size()).regional_loan_owner) {
        auto *embedded = graph_field_address(graph, destination, ordinal, region);
        arguments.push_back(b_.CreateInsertValue(empty_scalar(), regional_locator(region, embedded), 0));
        loan_owners.push_back(region);
        continue;
      }
      auto *storage = slot(field.stores_target() ? b_.getPtrTy() : native_type(field.type), "initializer.field");
      slots[ordinal] = storage;
      arguments.push_back(pack_view(storage, field.type));
      loan_owners.push_back(nullptr);
    }
    propagate(native_call(expr, methods_.at(instance.method), instance.method, std::move(arguments), nullptr, loan_owners));
    if (!reachable()) return;
    if (region) destination = region_address(region, offset, graph_size(graph, region));
    for (size_t i = 0; i < slots.size(); ++i) {
      if (!slots[i]) continue;
      auto *field = region ? graph_field_address(graph, destination, i, region) : b_.CreateStructGEP(layout, destination, i);
      auto *value = load(slots[i]);
      if (region && schema.fields[i].stores_target()) store_graph_edge(field, region, regional_locator(region, value, 0));
      else b_.CreateStore(value, field);
    }
  }

  llvm::Value *host_argument_count() {
    auto *owner = b_.CreateLoad(b_.getPtrTy(), host_argument_owner());
    return b_.CreateCall(runtime("cod_lang_host_arguments_count", b_.getInt64Ty(), {b_.getPtrTy()}), {owner});
  }

  llvm::Value *emit_host_argument(const Expression &expr, bool discard) {
    auto *selected = emit_expression(*expr.children.at(1));
    if (!reachable()) return nullptr;
    auto *index = unpack(selected, Type::uint64);
    if (bounds_checks_) check_index_bounds(index, host_argument_count(), false, expr.at);
    if (discard) return empty_scalar();
    auto *owner = b_.CreateLoad(b_.getPtrTy(), host_argument_owner());
    auto getter = runtime("cod_lang_host_arguments_at", b_.getPtrTy(), {b_.getPtrTy(), b_.getInt64Ty()});
    return b_.CreateCall(getter, {owner, index});
  }

  llvm::Value *view_component_address(const Expression &expr, const CheckedOperation &fact) {
    auto *base = emit_expression(*expr.children.front(), Projection::target);
    if (!reachable()) return nullptr;
    return b_.CreateStructGEP(lexical_view_layout(fact.operand_type), base, *fact.view_component);
  }

  std::pair<llvm::Value *, llvm::Value *> load_view_loan(const Expression &expr, const CheckedOperation &fact) {
    auto *field = view_component_address(expr, fact);
    if (!reachable()) return {};
    auto *layout = view_loan_layout();
    auto *position = b_.CreateLoad(b_.getInt64Ty(), b_.CreateStructGEP(layout, field, 0));
    auto *controller = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(layout, field, 1));
    return {position, controller};
  }

  llvm::Value *encode_adaptive_text(llvm::Value *position, llvm::Value *controller, const Type &type) {
    auto *direct = b_.CreateSelect(b_.CreateIsNull(controller), b_.getInt32(tag(type)), b_.getInt32(0));
    return b_.CreateInsertValue(b_.CreateInsertValue(empty_scalar(), position, 0), direct, 1);
  }

  void emit_view_return(const Expression &source, const Type &type) {
    auto *layout = lexical_view_layout(type);
    if (source.kind != Expression::Kind::labelled_result) {
      auto *value = emit_expression(source);
      if (reachable()) b_.CreateStore(b_.CreateLoad(layout, value), view_return_destination_);
      return;
    }
    const auto &delivery = checked_.at(&source);
    for (size_t i = 0; i < delivery.view_initializers.size(); ++i) {
      const auto &item = *source.children[i];
      const auto &input = *item.children.front();
      const auto &actual = checked_.at(&input);
      if (actual.type == Type::never) {
        emit_expression(input, Discard{});
        return;
      }
      const auto &component = checked_.at(&item);
      auto *field = b_.CreateStructGEP(layout, view_return_destination_, delivery.view_initializers[i]);
      if (component.type.kind == Type::array) {
        // A lexical span starts with the same storage controller as a
        // region. Retain its offset and keep the actual owner independent.
        auto *header = span_header(input);
        const auto place = header ? ArrayPlace{load(header), span_for_array(input)} : capture_array_place(input);
        if (!reachable()) return;
        store_array_place({ReceivedOwner{b_.CreateStructGEP(view_loan_layout(), field, 1)},
                           b_.CreateStructGEP(view_loan_layout(), field, 0), component.type}, place);
        continue;
      }
      if (!text_type(component.type) && component.type.kind != Type::product) {
        auto *value = emit_expression(input);
        if (!reachable()) return;
        b_.CreateStore(convert(value, actual.type, component.type), field);
        continue;
      }
      const auto &selected_source = ungrouped_expression(input);
      const auto &selected = checked_.at(&selected_source);
      auto *loan = view_loan_layout();
      if (selected.view_component && selected_source.kind == Expression::Kind::field) {
        auto *previous = view_component_address(selected_source, selected);
        if (!reachable()) return;
        b_.CreateStore(b_.CreateLoad(loan, previous), field);
        continue;
      }
      const auto text = prepare_reference(input);
      if (!reachable()) return;
      auto *encoded = pack_adaptive_loan(text.address, input);
      auto *owner = b_.CreateSelect(b_.CreateIsNull(b_.CreateExtractValue(encoded, 1)),
                                    text.owner, null_pointer());
      auto *position = b_.CreateExtractValue(encoded, 0);
      b_.CreateStore(position, b_.CreateStructGEP(loan, field, 0));
      b_.CreateStore(owner, b_.CreateStructGEP(loan, field, 1));
    }
  }

  llvm::Value *emit_checked_expression(const Expression &expr, ResultUse use) {
    const auto *receipt = std::get_if<Receive>(&use);
    const bool discard = !receipt;
    const bool read = receipt && carries_value(receipt->projection);
    using K = Expression::Kind;
    const auto &fact = checked_.at(&expr);
    const bool position = receipt && selects_position(receipt->projection);
    const bool slot_result = receipt && receipt->projection == Projection::slot;
    // The enclosing selection supplies the owner and layout. A reached
    // null contributes the absent encoding to the same position join.
    if (position && expr.kind == K::null_ref) return integer(UINT64_MAX);
    // The normal branch and sequence paths propagate this request
    // only to the reached tail. A departing arm has no position.
    if (position && fact.type != Type::never &&
        expr.kind != K::conditional && expr.kind != K::block && expr.kind != K::case_expression && expr.kind != K::try_scope) {
      const auto target = select_managed_scalar(expr, receipt->projection);
      return target ? target->offset : nullptr;
    }
    if (fact.builtin == BuiltinOperation::host_argument_count)
      return discard ? empty_scalar() : pack(host_argument_count(), Type::uint64);
    if (fact.builtin == BuiltinOperation::host_argument_item) return emit_host_argument(expr, discard);
    if (fact.builtin == BuiltinOperation::host_process_exit) {
      auto *status = emit_expression(*expr.children.front());
      if (!reachable()) return nullptr;
      b_.CreateCall(runtime("exit", b_.getVoidTy(), {b_.getInt32Ty()}), {unpack(status, Type::int32)});
      b_.CreateUnreachable();
      return nullptr;
    }
    if (fact.exception_read) return read_exception(expr, *fact.exception_read, discard);
    if (fact.builtin == BuiltinOperation::array_rebind) {
      llvm::Value *target = nullptr;
      const auto selection = select_indexed_place(expr, expr.indexed_write_syntax ? nullptr : &target);
      if (!reachable()) return nullptr;
      if (!target) {
        auto *address = emit_expression(*expr.children[1], Projection::target);
        if (!reachable()) return nullptr;
        target = regional_locator(selection.region, address, 0);
      }
      store_graph_edge(resolve_indexed(selection), selection.region, target);
      if (discard) return empty_scalar();
      auto *address = graph_target(selection.region, target, fact.type);
      if (!read) return address;
      return load_place(checked_address(address, fact.nullable_view, expr.at), expr);
    }
    if (expr.kind == K::call && (checked_.at(&expr).builtin == BuiltinOperation::array_transfer)) {
      const auto &operation = checked_.at(&expr);
      const bool builtin = operation.builtin == BuiltinOperation::array_transfer;
      auto element = Type{Type::void_type};
      if (builtin && operation.operand_type.kind == Type::array)
        element = program_->arrays.at(operation.operand_type.identity).element;
      if (!inline_aggregate_type(element)) element = Type{Type::void_type};
      {
        const std::tuple<bool, Type::Kind, size_t> selected = std::tuple<bool, Type::Kind, size_t>{builtin, element.kind, element.identity};
        const auto [builtin, kind, identity] = selected;
        if (!builtin) return emit_checked_expression(expr, use);
        const auto destination = select_indexed_place(expr);
        if (!reachable()) return nullptr;
        const auto &source = *expr.children[1];
        const bool aggregate = kind != Type::void_type;
        auto *value = aggregate ? emit_aggregate_source(source) : emit_expression(source);
        if (!reachable()) return nullptr;
        auto *address = resolve_indexed(destination);
        if (aggregate) b_.CreateCall(bits_transfer(Type{kind, {}, identity}), {address, value});
        else if (operation.initializes_raw_element) {
          const auto &target = program_->arrays.at(operation.operand_type.identity).element;
          const auto &input = checked_.at(&source).type;
          if (input != target) value = convert_value(value, input, target);
          store_place(address, value, StorageFormat{target});
        } else assign_place(address, convert_result(expr, source, value, &CheckedOperation::type), expr);
        if (operation.initializes_raw_element) return empty_scalar();
        return !read ? address : discard ? empty_scalar() : load_place(address, expr);
      }
    }
    if (fact.enum_literal)
      return pack(llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(native_type(fact.type)), fact.integer), fact.type);
    if (expr.kind == K::typed_expression && fact.enum_decode) {
      auto *value = emit_expression(*expr.children.front());
      if (!reachable()) return nullptr;
      const auto &domain = program_->enums.at(fact.type.identity);
      const auto &input = checked_.at(expr.children.front().get()).type;
      auto *code = unpack(value, input);
      auto *valid = block("enum.code.valid"), *invalid = block("enum.code.invalid");
      auto *match = b_.CreateSwitch(code, invalid);
      for (size_t i = 0; i < domain.members.size(); ++i) {
        const auto &member = domain.members[i];
        if (member.canonical != i) continue;
        if (const auto key = exact_enum_integer(member.code, domain.backing, input))
          match->addCase(llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(code->getType()), *key), valid);
      }
      b_.SetInsertPoint(invalid);
      fail_path(ExceptionCategory::type_assertion_failed, expr.at);
      b_.SetInsertPoint(valid);
      if (discard) return empty_scalar();
      return pack(b_.CreateIntCast(code, native_type(fact.type), signed_enum_integer(input)), fact.type);
    }
    if (fact.enum_assertion) return emit_expression(*expr.children.front(), use);
    if (fact.scalar_literal) return discard ? empty_scalar() : emit_scalar_literal(fact.integer, fact.type);
    if (fact.static_array_literal) return discard ? empty_scalar() : static_array_literal(expr, fact);
    if (fact.numeric_conversion) return explicit_numeric_conversion(expr, fact);
    if (fact.native_call)
      return program_->native_operations.at(*fact.native_call).has_here() ? emit_native_here(expr) : emit_native_call(expr);
    if (fact.builtin == BuiltinOperation::unary || fact.builtin == BuiltinOperation::binary) {
      std::vector<llvm::Value *> arguments;
      EagerOperation operation{{}, &fact};
      for (const auto &child : expr.children) {
        arguments.push_back(emit_expression(*child));
        if (!reachable()) return nullptr;
        operation.inputs.push_back(checked_.at(child.get()).type);
      }
      return eager_builtin(expr, arguments, operation);
    }
    if (fact.installs_handler) return install_scoped_effect(expr, fact);
    if (fact.builtin == BuiltinOperation::erase_extent) return emit_extent_erasure(expr, fact, discard);
    if (fact.builtin == BuiltinOperation::fit_extent) return emit_extent_fit(expr, fact, discard);
    if (fact.builtin == BuiltinOperation::init_fitted_array) return emit_fitted_array_init(expr, fact, discard);
    if (fact.builtin == BuiltinOperation::init_fitted_scalar) return emit_fitted_scalar_init(expr, read, discard);
    if (fact.builtin == BuiltinOperation::init_fitted_product) return emit_fitted_product_init(expr, discard);
    if (fact.builtin == BuiltinOperation::layout_bytes || fact.builtin == BuiltinOperation::layout_alignment ||
        fact.builtin == BuiltinOperation::layout_array_bytes)
      return emit_raw_layout(expr, fact, discard);
    if (fact.builtin == BuiltinOperation::extent_bytes || fact.builtin == BuiltinOperation::extent_alignment ||
        fact.builtin == BuiltinOperation::extent_prefix || fact.builtin == BuiltinOperation::extent_leftover ||
        fact.builtin == BuiltinOperation::extent_size)
      return emit_extent_member(expr, fact.builtin, discard);
    if (fact.builtin == BuiltinOperation::array_length) {
      const auto &operand = *expr.children.front();
      if (auto *header = span_header(operand)) {
        if (discard) return empty_scalar();
        auto *address = span_address(span_for_array(operand), load(header), integer(sizeof(std::uint64_t)));
        return pack(array_length(address), fact.type);
      }
      auto *address = emit_expression(operand, Projection::target);
      if (!reachable()) return nullptr;
      address = checked_address(address, operand, expr.at);
      return discard ? empty_scalar() : pack(array_length(address), fact.type);
    }
    switch (expr.kind) {
    case K::membership: return emit_membership(expr, fact, discard);
    case K::grouped: {
      const auto &operand = *expr.children.front();
      if (discard || receipt->projection != Projection::value || fact.type.kind == Type::lexical_record)
        return emit_expression(operand, use);
      return emit_projected_value(operand, result_source(checked_.at(&operand)));
    }
    case K::typed_expression: {
      const auto &operand = *expr.children.front();
      if (fact.builtin == BuiltinOperation::raw_ref_assertion) {
        auto *address = emit_expression(operand, Projection::target);
        if (!reachable()) return nullptr;
        return !read ? address : discard ? empty_scalar() : load_place(address, expr);
      }
      if (fact.type == Type::c_string) {
        auto *view = emit_expression(operand, Projection::target);
        if (!reachable()) return nullptr;
        if (fact.check_c_string) check_c_string(view, expr.at);
        return discard ? empty_scalar() : view;
      }
      {
        const auto &input = ungrouped_expression(operand);
        const auto &result = checked_.at(&input);
        if (result.owns_exception_result) return discard_exception(input);
        emit_expression(input, Discard{});
        return reachable() ? empty_scalar() : nullptr;
      }
    }
    case K::callable: return empty_scalar();
    case K::null_ref: return null_pointer();
    case K::symbol: {
      auto *binding = symbols_.at(*fact.symbol);
      auto *value = b_.CreateLoad(binding->getValueType(), binding, "effect.current");
      if (program_->symbols.at(*fact.symbol).reference) {
        if (discard && program_->symbols.at(*fact.symbol).word_reference()) return empty_scalar();
        auto *address = program_->symbols.at(*fact.symbol).word_reference()
            ? word_address(current_word(value)) : view_address(b_.CreateExtractValue(value, 0, "effect.selection"));
        if (read) address = checked_address(address, expr, expr.at);
        if (read && discard) return empty_scalar();
        return read ? load_place(address, expr) : address;
      }
      return fact.type.kind == Type::native_handle ? view_address(value) : value;
    }
    case K::touch: return empty_scalar();
    case K::effect: {
      if (fact.native_acquisition) return install_native_effect(expr);
      if (program_->symbols.at(*fact.symbol).region_resource()) return install_region_effect(expr);
      auto *value = prepare_effect_value(expr, fact);
      if (!reachable()) return nullptr;
      return finish_effect(fact, complete_effect_value(fact, value));
    }
    case K::effect_group: return emit_effect_group(expr);
    case K::boolean:
      return pack(llvm::ConstantInt::get(llvm::cast<llvm::IntegerType>(native_type(fact.type)), fact.integer), fact.type);
    case K::string_literal: return discard ? empty_scalar() : static_text_literal(expr);
    case K::predicate_assertion: {
      auto *value = emit_expression(*expr.children.front());
      if (!reachable()) return nullptr;
      {
        const bool check = checked_.at(&expr).check_predicate_assertion;
        if (check) {
          auto *ready = block("assertion.satisfied"), *failed = block("assertion.failed");
          b_.CreateCondBr(unpack(value, Type::boolean), ready, failed);
          b_.SetInsertPoint(failed);
          fail_path(ExceptionCategory::assertion_failed, expr.at);
          b_.SetInsertPoint(ready);
        }
        return empty_scalar();
      }
    }
    case K::name: {
      if (fact.type.kind == Type::lexical_record) return binding_address(*fact.binding, fact.place);
      if (fact.function_value_entry) {
        const auto method = program_->instances.at(*fact.function_value_entry).method;
        auto *entry = methods_.at(method);
        if (entry->getFunctionType() != function_value_signature(fact.type.parameters.size()))
          throw std::logic_error("function value disagrees with its selected entry signature");
        return pack(b_.CreatePtrToInt(entry, b_.getInt64Ty()), fact.type);
      }
      if (fact.region_holder) {
        // Moving custody leaves the backing address used by earlier loans intact.
        auto *owner = take_pointer(b_, region_custody(*fact.region_holder));
        if (!discard) return pack_address(owner);
        release_result_owner(owner, true);
        return empty_scalar();
      }
      // A name has no further operation once custody has been handled.
      // Only a receiver needs its slot, target or checked payload.
      if (discard) return empty_scalar();
      if (auto *selection = bindings_.at(*fact.binding).address<AbstractSelection>()) {
        if (slot_result) return selection;
        implementation_gap(expr.at, "reading an abstract loan needs a prepared concrete selection");
      }
      if (fact.regional_storage && fact.type == Type::string) {
        const auto &place = *bindings_.at(*fact.binding).reference();
        auto *owner = loan_controller(place);
        auto *bytes = graph_geometry(graph_is_narrow(owner), 4, 8);
        auto *cell = region_address(owner, loan_position(place), bytes);
        if (slot_result) return cell;
        auto *address = graph_target(owner, load_graph_edge(cell, owner), fact.type);
        return read ? load_place(checked_address(address, expr, expr.at), expr) : address;
      }
      if (slot_result) {
        const auto *loan = bindings_.at(*fact.binding).reference();
        if (loan && (!loan->shared_slot || loan->type.kind != Type::array))
          implementation_gap(expr.at, "a caller binding slot for a retained regional loan");
        return fact.type.kind == Type::native_handle ? binding_address(*fact.binding, fact.place) : binding_slot(*fact.binding);
      }
      auto *address = binding_address(*fact.binding, fact.place);
      if (fact.reborrows_native_owner) address = native_reborrow(b_.CreateLoad(b_.getInt64Ty(), address));
      return read ? load_place(checked_address(address, expr, expr.at), expr) : address;
    }
    case K::unary: case K::binary: {
      if (fact.builtin == BuiltinOperation::identity ||
          (fact.builtin == BuiltinOperation::null_test && scalar_type(fact.arguments.front().type)))
        return emit_reference_identity(expr, discard);
      if (expr.text == "&&" || expr.text == "||") {
        auto *left = emit_expression(*expr.children[0]);
        if (!reachable()) return nullptr;
        auto *start = b_.GetInsertBlock(), *right_block = block("logical.right"), *join = block("logical.join");
        b_.CreateCondBr(unpack(left, Type::boolean), expr.text == "&&" ? right_block : join, expr.text == "&&" ? join : right_block);
        b_.SetInsertPoint(right_block);
        auto *right = emit_expression(*expr.children[1]);
        auto *right_end = b_.GetInsertBlock();
        const bool right_reaches = reachable();
        if (right_reaches) b_.CreateBr(join);
        b_.SetInsertPoint(join);
        auto *value = b_.CreatePHI(scalar_, right_reaches ? 2 : 1);
        value->addIncoming(left, start);
        if (right_reaches) value->addIncoming(right, right_end);
        return value;
      }
      [[fallthrough]];
    }
    case K::value_call: case K::call: case K::behave: case K::perform: case K::pipeline: case K::processor_composition: {
      if (fact.builtin == BuiltinOperation::raise_lookup_failure) {
        fail_path(static_cast<ExceptionCategory>(fact.operand_type.identity), expr.at);
        return nullptr;
      }
      if (fact.builtin == BuiltinOperation::dbmr_publish) return publish_dbmr_region(expr, fact);
      if (fact.owns_exception_result) return discard_exception(expr);
      if (fact.invokes_handler) return invoke_scoped_effect(expr, fact);
      if (fact.builtin == BuiltinOperation::text_size || fact.builtin == BuiltinOperation::text_byte ||
          fact.builtin == BuiltinOperation::text_slice || fact.builtin == BuiltinOperation::text_rune ||
          fact.builtin == BuiltinOperation::text_rune_width)
        return emit_text_access(expr, fact.builtin, discard);
      if (fact.builtin == BuiltinOperation::decode_utf8_span) {
        auto *target = emit_expression(*expr.children[0], Projection::target);
        if (!reachable()) return nullptr;
        auto *first = emit_expression(*expr.children[1]);
        if (!reachable()) return nullptr;
        auto *past = emit_expression(*expr.children[2]);
        if (!reachable()) return nullptr;
        auto *bytes = emit_expression(*expr.children[3], Projection::target);
        if (!reachable()) return nullptr;
        auto *scalar = slot(b_.getInt64Ty(), "decoded.scalar");
        auto decode = runtime("cod_lang_decode_utf8_span", b_.getInt64Ty(),
            {b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty(), b_.getPtrTy(), b_.getInt64Ty()});
        auto *width = b_.CreateCall(decode, {scalar, unpack(first, Type::uint64), unpack(past, Type::uint64),
                                            array_data(bytes), array_length(bytes)});
        auto *decoded = block("utf8.decoded"), *done = block("utf8.done");
        b_.CreateCondBr(b_.CreateICmpNE(width, integer(0)), decoded, done);
        b_.SetInsertPoint(decoded);
        b_.CreateStore(b_.CreateTrunc(load(scalar), b_.getInt32Ty()), target);
        b_.CreateBr(done);
        b_.SetInsertPoint(done);
        return pack(width, Type::uint64);
      }
      if (fact.builtin == BuiltinOperation::builder_append_utf8_span) {
        auto *builder = emit_expression(*expr.children[0], Projection::target);
        if (!reachable()) return nullptr;
        auto *bytes = emit_expression(*expr.children[1], Projection::target);
        if (!reachable()) return nullptr;
        auto *first = emit_expression(*expr.children[2]);
        if (!reachable()) return nullptr;
        auto *past = emit_expression(*expr.children[3]);
        if (!reachable()) return nullptr;
        auto append = runtime("cod_lang_builder_append_utf8_span", b_.getInt32Ty(),
            {b_.getPtrTy(), b_.getPtrTy(), b_.getInt64Ty(), b_.getInt64Ty(), b_.getInt64Ty()});
        auto *data = array_data(bytes);
        auto *status = b_.CreateCall(append,
            {builder, data, array_length(bytes), unpack(first, Type::uint64), unpack(past, Type::uint64)});
        auto *ready = block("builder.utf8.ready"), *failed = block("builder.utf8.failed");
        b_.CreateCondBr(b_.CreateICmpEQ(status, b_.getInt32(COD_UTF8_SPAN_OUT_OF_MEMORY)), failed, ready);
        b_.SetInsertPoint(failed);
        fail_path(ExceptionCategory::out_of_memory, expr.at);
        b_.SetInsertPoint(ready);
        return pack(b_.CreateICmpEQ(status, b_.getInt32(COD_UTF8_SPAN_APPENDED)), Type::boolean);
      }
      if (fact.builtin == BuiltinOperation::builder_append) {
        const auto &source = *expr.children[1];
        auto *builder = emit_expression(*expr.children[0], Projection::target);
        if (!reachable()) return nullptr;
        auto *piece = emit_expression(source, Projection::target);
        if (!reachable()) return nullptr;
        const auto name = program_->builder_type(checked_.at(&source).type)
            ? "cod_lang_builder_append_builder" : "cod_lang_builder_append_text";
        auto append = runtime(name, b_.getInt32Ty(), {b_.getPtrTy(), b_.getPtrTy()});
        auto *status = b_.CreateCall(append, {builder, piece});
        auto *ready = block("builder.ready"), *failed = block("builder.failed");
        b_.CreateCondBr(b_.CreateIsNotNull(status), ready, failed);
        b_.SetInsertPoint(failed);
        fail_path(ExceptionCategory::out_of_memory, expr.at);
        b_.SetInsertPoint(ready);
        return empty_scalar();
      }
      return emit_call_value(expr, fact, read, discard);
    }
    case K::case_expression: {
      const auto *subject = expr.children.front().get();
      const auto &input = checked_.at(subject), &result = checked_.at(&expr);
      {
        const std::tuple<Type::Kind, size_t, bool, bool, bool, bool, bool> layout = std::tuple<Type::Kind, size_t, bool, bool, bool, bool, bool>{input.type.kind, input.type.identity, input.view, result.case_subject_may_be_null,
               result.case_reaches_end, result.view, result.scalar_value_join};
        const auto &[kind, identity, borrowed, nullable, reaches_end, result_view, projects] = layout;
        const Type type{kind, {}, identity};
        const bool selects_place = program_->slice_value(type) || (borrowed && !program_->selector_abstraction(type));
        return emit_case(expr, type, selects_place, nullable, reaches_end, result_view, projects, use);
      }
    }
    case K::case_break: case K::case_fallthrough: {
      llvm::Value *value = empty_scalar();
      if (!expr.children.empty()) {
        const auto &operand = *expr.children.front();
        const auto &exit = checked_.at(&expr);
        const auto source = exit.scalar_value_join ? result_source(checked_.at(&operand)) : Projection::value;
        const std::pair<bool, Projection> preparations = std::pair<bool, Projection>{exit.borrowed_result, source};
        value = [&](const auto &preparation) -> llvm::Value * {
          const auto [borrow, source] = preparation;
          if (!borrow) return emit_projected_value(operand, source);
          auto *address = emit_expression(operand, Projection::target);
          return reachable() ? pack_address(address) : nullptr;
        }(preparations);
      }
      if (!reachable()) return nullptr;
      const auto kind = expr.kind == K::case_break ? CompletionKind::case_break : CompletionKind::case_scan;
      save_local_completion(value, kind, false);
      b_.CreateBr(control_->exit);
      return nullptr;
    }
    case K::case_failure:
      fail_path(ExceptionCategory::unexpected_case, expr.at);
      return nullptr;
    case K::return_test: {
      const auto &plan = fact.return_test.value();
      llvm::Value *matches;
      if (reads_supplier_return_) {
        auto *transfer = visible_supplier_return();
        auto *base = b_.CreateLoad(b_.getInt1Ty(), supplier_observation_field(
            plan.needs_prepared_value ? supplier_has_value : supplier_normal));
        // A plan that needs a payload already requires a nonvoid supplier result.
        matches = b_.CreateOr(b_.CreateIsNotNull(transfer), base);
      } else matches = plan.needs_prepared_value ? observed_return_->has_value : observed_return_->normal;
      if (plan.compared_owners) {
        const auto [result_owner, written_owner] = *plan.compared_owners;
        auto *result = owner_identity(result_owner, expr.at);
        auto *written = owner_identity(written_owner, expr.at);
        matches = b_.CreateAnd(matches, b_.CreateICmpEQ(result, written));
      }
      return pack(matches, Type::boolean);
    }
    case K::conditional: {
      const auto &test = *expr.children[0];
      const auto &prepared_test = checked_.at(&test);
      if (prepared_test.return_test && !prepared_test.return_test->possible)
        return emit_expression(*expr.children[2], use);
      auto *condition = emit_expression(test);
      if (!reachable()) return nullptr;
      auto *yes = block("if.then"), *no = block("if.else"), *join = block("if.join");
      b_.CreateCondBr(unpack(condition, Type::boolean), yes, no);
      std::vector<std::pair<llvm::Value *, llvm::BasicBlock *>> incoming;
      for (size_t i = 1; i < 3; ++i) {
        b_.SetInsertPoint(i == 1 ? yes : no);
        if (i == 1 && prepared_test.return_test && prepared_test.binding) {
          auto *value = observed_value(prepared_test.place && inline_aggregate_type(prepared_test.operand_type));
          if (!prepared_test.place)
            b_.CreateStore(view_address(value), bindings_.at(*prepared_test.binding).address<NativeSlot>());
          else if (inline_aggregate_type(prepared_test.operand_type))
            b_.CreateCall(bits_transfer(prepared_test.operand_type),
                          {storage_.at(*prepared_test.place), view_address(value)});
          else store_incoming(*prepared_test.place, value);
        }
        const auto &arm = *expr.children[i];
        auto *value = receipt && receipt->projection == Projection::value
            ? emit_joined_bits(expr, arm) : emit_expression(arm, use);
        if (reachable()) { incoming.emplace_back(value, b_.GetInsertBlock()); b_.CreateBr(join); }
      }
      b_.SetInsertPoint(join);
      if (incoming.empty()) { b_.CreateUnreachable(); return nullptr; }
      if (discard) return empty_scalar();
      auto *result_type = read ? scalar_ : static_cast<llvm::Type *>(b_.getPtrTy());
      if (position) result_type = b_.getInt64Ty();
      auto *result = b_.CreatePHI(result_type, incoming.size(), "if.value");
      for (const auto &[value, predecessor] : incoming) result->addIncoming(value, predecessor);
      return result;
    }
    case K::block: {
      if (expr.receiving) return emit_here_reception(expr, fact);
      return sequence(expr.children, use);
    }
    case K::range_value:
    case K::slice_value:
      return emit_selector(expr, fact, discard);
    case K::loop_break: case K::loop_continue: {
      const auto kind = expr.kind == K::loop_break ? CompletionKind::loop_break : CompletionKind::loop_continue;
      save_local_completion(empty_scalar(), kind, false);
      b_.CreateBr(control_->exit);
      return nullptr;
    }
    case K::while_loop: {
      auto *test = block("while.test");
      b_.CreateBr(test);
      b_.SetInsertPoint(test);
      auto *condition = emit_expression(*expr.children[0]);
      if (!reachable()) return nullptr;
      auto *body = block("while.body"), *done = block("while.done");
      b_.CreateCondBr(unpack(condition, Type::boolean), body, done);
      b_.SetInsertPoint(body);
      emit_loop_body(*expr.children[1], test, done);
      b_.SetInsertPoint(done);
      return empty_scalar();
    }
    case K::range_for: {
      if (expr.range_uses_selector) return emit_selector_loop(expr, fact);
      auto *first = emit_expression(*expr.children[0]);
      if (!reachable()) return nullptr;
      auto *last = emit_expression(*expr.children[1]);
      if (!reachable()) return nullptr;
      auto *index = storage_.at(*fact.place);
      const auto &type = fact.operand_type;
      store_incoming(*fact.place, convert_value(first, checked_.at(expr.children[0].get()).type, type));
      last = convert_value(last, checked_.at(expr.children[1].get()).type, type);
      const auto test = [&] {
        auto *current = load_place(index, expr, &CheckedOperation::operand_type);
        auto *left = unpack(current, type), *right = unpack(last, type);
        return signed_bound(type) ? b_.CreateICmpSLT(left, right) : b_.CreateICmpULT(left, right);
      };
      auto *body = block("range.body"), *empty = block("range.empty"), *done = block("range.done");
      b_.CreateCondBr(test(), body, empty);
      b_.SetInsertPoint(body);
      auto *advance = block("range.advance");
      emit_loop_body(*expr.children[expr.loop_body_index()], advance, done);
      b_.SetInsertPoint(advance);
      {
        auto *current = load_place(index, expr, &CheckedOperation::operand_type);
        auto *value = unpack(current, type);
        // The half-open test proves current < last, so increment cannot wrap.
        auto *advanced = pack(b_.CreateAdd(value, llvm::ConstantInt::get(value->getType(), 1)), type);
        store_incoming(*fact.place, advanced);
        b_.CreateCondBr(test(), body, done);
      }
      b_.SetInsertPoint(empty);
      if (expr.children.size() == 4) emit_expression(*expr.children[3], Discard{});
      if (reachable()) b_.CreateBr(done);
      b_.SetInsertPoint(done);
      if (fact.type == Type::never) { b_.CreateUnreachable(); return nullptr; }
      return empty_scalar();
    }
    case K::alias: {
      auto *target = emit_expression(*expr.children.front(), fact.binding ? ResultUse{Receive{Projection::target}} : Discard{});
      if (reachable() && fact.binding)
        b_.CreateStore(target, bindings_.at(*fact.binding).address<NativeSlot>());
      return reachable() ? empty_scalar() : nullptr;
    }
    case K::pointer_group: {
      for (const auto &declaration : expr.children) {
        if (declaration->kind == K::block) {
          emit_expression(*declaration, Discard{});
          if (!reachable()) return nullptr;
          continue;
        }
        if (declaration->kind == K::bare_ref_slot) {
          const auto id = checked_.at(declaration.get()).binding.value();
          const auto &binding = bindings_.at(id);
          if (const auto *loan = binding.reference(); loan && loan->shared_slot)
            store_array_place(*loan, {integer(0), nullptr});
          else if (binding.address<NativeSlot>()) b_.CreateStore(null_pointer(), binding.address<NativeSlot>());
          continue;
        }
        declare_local(*declaration);
        if (!reachable()) return nullptr;
      }
      return empty_scalar();
    }
    case K::transfer: case K::rebind: {
      // The destination consumes the retained selection even when the
      // statement discards its own result. Publish only after cleanup.
      if (expr.kind == K::rebind && scalar_type(fact.operand_type)) {
        const auto &destination = ungrouped_expression(fact.argument(expr, 0));
        const auto &input = fact.argument(expr, 1);
        const auto &source = checked_.at(&input);
        const auto &place = checked_.at(&destination);
        if (destination.kind == K::name && place.binding && place.nullable_view) {
          const auto *slot = bindings_.at(*place.binding).reference();
          if (slot && regional_cell_source(*slot, input)) {
            const auto selected = receive_regional_cell(*slot, input);
            if (!selected) return nullptr;
            if (discard) return empty_scalar();
            if (read) require_present(selected->offset, expr.at);
            auto *address = resolve_target(*selected).address;
            return read ? load_place(address, expr) : address;
          }
        }
        if (destination.kind == K::name && place.binding && source.scalar_selection_result(input.kind)) {
          const auto *slot = bindings_.at(*place.binding).reference();
          if (slot && !slot->may_be_direct && slot->type == source.type) {
            const auto mode = std::holds_alternative<LexicalOwner>(slot->owner)
                ? Projection::lexical_position : Projection::regional_position;
            const auto selected = select_managed_scalar(input, mode);
            if (!selected) return nullptr;
            b_.CreateStore(selected->offset, slot->offset);
            if (discard) return empty_scalar();
            auto *address = resolve_target(*selected).address;
            return read ? load_place(address, expr) : address;
          }
        }
      }
      if (fact.rebind_native_handle) {
        auto *destination = emit_expression(*expr.children.front(), Projection::slot);
        auto *source = emit_expression(*expr.children[1], Projection::target);
        if (!reachable()) return nullptr;
        auto *selection = b_.CreateLoad(native_handle_pair(), source);
        b_.CreateStore(selection, destination);
        return read ? (discard ? empty_scalar() : pack_view(destination, expr)) : destination;
      }
      if (slot_result) throw std::logic_error("assignment result has no binding slot");
      const auto assignment = [&](bool policy) -> llvm::Value * {
        if (policy) {
          auto *value = emit_text_transfer(expr);
          return !reachable() || read ? value : null_pointer();
        }
        const auto destination = prepare_assignment_destination(expr);
        if (!reachable()) return nullptr;
        auto *source = prepare_assignment_source(expr, destination);
        if (!reachable()) return nullptr;
        auto *address = assign_prepared(expr, destination, source);
        if (expr.kind == K::transfer) {
          if (!read) return address;
          return discard && inline_aggregate_type(fact.type) ? empty_scalar() : load_place(address, expr);
        }
        return !read ? address : discard ? empty_scalar() : load_place(checked_address(address, expr, expr.at), expr);
      };
      return assignment(expr.kind == K::transfer && (fact.callee || fact.arguments.front().binding_slot));
    }
    case K::return_tail: {
      if (fact.type == Type::void_type) return emit_expression(*expr.children.front(), Discard{});
      [[fallthrough]];
    }
    case K::return_value: case K::break_value: case K::continue_value: {
      llvm::Value *value = empty_scalar();
      llvm::Value *result_owner = nullptr;
      const bool region_result = fact.operand_type.kind == Type::region && fact.operand_type.owned;
      if (fact.operand_type.kind == Type::lexical_record) {
        emit_view_return(*expr.children.front(), fact.operand_type);
        if (!reachable()) return nullptr;
      } else if (fact.owns_exception_result) {
        const auto prepared = emit_exception_source(*expr.children.front(), &fact.operand_type);
        if (!reachable()) return nullptr;
        result_owner = prepared.owner;
        value = prepared.value;
      } else if (region_result) {
        result_owner = emit_region_source(*expr.children.front());
        if (!reachable()) return nullptr;
      } else if (!expr.children.empty() && fact.operand_type == Type::void_type) {
        emit_expression(*expr.children.front(), Discard{});
        if (!reachable()) return nullptr;
      } else if (!expr.children.empty() && inline_aggregate_type(fact.operand_type) && !fact.borrowed_result) {
        const auto &source = *expr.children.front();
        auto *input = emit_aggregate_source(source);
        if (!reachable()) return nullptr;
        if (fact.here_exit)
          b_.CreateCall(bits_transfer(fact.operand_type), {here_bits(here_destination_), input});
        else value = snapshot_return_bits(fact.operand_type, input);
      } else if (fact.lexical_array_result) {
        const auto place = capture_array_place(*expr.children.front());
        if (!reachable()) return nullptr;
        value = pack_array_place(place, fact.operand_type);
      } else if (fact.regional_borrowed_result && !fact.here_exit && scalar_type(fact.operand_type) &&
                 !expr.children.empty() && expr.children.front()->kind == K::null_ref) {
        const auto target = PreparedLoan::absent(selected_owner(expr)).scalar_target(*this, fact.operand_type);
        value = b_.CreateInsertValue(empty_scalar(), target.offset, 0);
      } else if (expr.kind == K::return_value && fact.borrowed_result && !fact.here_exit &&
                 !expr.children.empty() && (fact.regional_borrowed_result ||
                 (lexical_span_frame_ && lexical_span_frame_->scalar_result)) &&
                 returns_word_position(*expr.children.front())) {
        const auto projection = lexical_span_frame_ && lexical_span_frame_->scalar_result
            ? Projection::lexical_position : Projection::regional_position;
        const auto selected = select_managed_scalar(*expr.children.front(), projection);
        if (!selected) return nullptr;
        value = b_.CreateInsertValue(empty_scalar(), selected->offset, 0);
      } else if (const auto selected = fact.regional_borrowed_result && !fact.here_exit &&
                 !(lexical_span_frame_ && lexical_span_frame_->scalar_result) && !expr.children.empty()
                 ? PreparedLoan::returned_formal(*this, *expr.children.front()) : std::nullopt) {
        value = b_.CreateInsertValue(empty_scalar(), selected->position(*this), 0);
      } else if (!expr.children.empty()) {
        value = emit_expression(*expr.children.front(), fact.borrowed_result ? Projection::target : Projection::value);
        if (!reachable()) return nullptr;
        if (fact.borrowed_result) {
          if (fact.operand_type.kind == Type::native_handle) {
            if (fact.here_exit) {
              b_.CreateStore(b_.CreateLoad(native_handle_pair(), value), here_bits(here_destination_));
              value = null_pointer();
            } else value = snapshot_native_return(value);
          }
          if (fact.operand_type.kind == Type::raw_extent)
            value = snapshot_fitted_return(value);
          if (lexical_span_frame_ && lexical_span_frame_->scalar_result && !fact.here_exit && expr.kind == K::return_value) {
            value = pack_lexical_result(value);
          } else if (fact.regional_borrowed_result) {
            auto *owner = selected_owner(*expr.children.front());
            value = b_.CreateInsertValue(empty_scalar(), regional_locator(owner, value), 0);
          } else value = pack_view(value, expr, true);
        } else value = convert_result(expr, *expr.children.front(), value);
      }
      if (fact.here_exit) {
        save_here_transfer(*fact.here_exit, outcome(value, integer(0), integer(0), null_pointer()),
                           result_owner, region_result);
      } else {
        if (result_owner) {
          if (!completion_.result_owner) throw std::logic_error("owning return without a pending owner slot");
          b_.CreateStore(result_owner, completion_.result_owner);
        }
        save_return(value);
      }
      b_.CreateBr(control_->exit);
      return nullptr;
    }
    case K::index: {
      if (fact.callee || fact.argument_sources) return emit_call_value(expr, fact, read, discard);
      const auto selected = select_indexed_place(expr);
      if (!reachable()) return nullptr;
      auto *address = resolve_indexed(selected);
      if (selected.edge_bytes) {
        auto *offset = load_graph_edge(address, selected.region);
        if (discard) return empty_scalar();
        auto *target = graph_target(selected.region, offset, fact.type);
        return read ? load_place(checked_address(target, fact.nullable_view, expr.at), expr) : target;
      }
      if (text_type(fact.type)) return discard ? empty_scalar() : b_.CreateLoad(b_.getPtrTy(), address);
      if (fact.operand_type.kind == Type::arguments && program_->selector_abstraction(fact.type))
        return discard ? empty_scalar() : b_.CreateLoad(scalar_, address);
      return !read ? address : discard ? empty_scalar() : load_place(address, expr);
    }
    case K::field: {
      if (fact.type == Type::never) return emit_expression(*expr.children.front(), Discard{});
      if (fact.view_component) {
        if (fact.type.kind == Type::array) {
          const auto place = capture_array_place(expr);
          const auto bytes = module_.getDataLayout().getTypeAllocSize(array_header_).getFixedValue();
          return reachable() ? resolve_array_place(place, bytes) : nullptr;
        }
        if (text_type(fact.type) || program_->view_word_product(fact.type)) {
          const auto [position, controller] = load_view_loan(expr, fact);
          return reachable() ? resolve_selection(controller, position, integer(sizeof(uint64_t)), true) : nullptr;
        }
        auto *field = view_component_address(expr, fact);
        if (!reachable()) return nullptr;
        return !read ? field : discard ? empty_scalar() : load_place(field, expr);
      }
      if (const auto *root = std::get_if<CheckedOperation::InstanceRoot>(&fact.selected_root)) {
        auto *target = emit_instance_root(expr, *root);
        if (!read) return target;
        return discard ? empty_scalar() : load_place(target, expr);
      }
      if (fact.product_field && (program_->bounded_range(fact.operand_type) ||
                                program_->slice_value(fact.operand_type))) {
        auto *selected = emit_aggregate_source(*expr.children.front());
        if (!reachable()) return nullptr;
        auto *layout = product_layout(fact.operand_type.identity);
        auto *field = b_.CreateStructGEP(layout, selected, *fact.product_field);
        if (!read && fact.view) return field;
        return discard ? empty_scalar() : pack(b_.CreateLoad(native_type(fact.type), field), fact.type);
      }
      if (fact.operand_type.kind == Type::region_schema) {
        const auto selected = select_region_root(expr, slot_result);
        if (!reachable()) return nullptr;
        if (!read) return selected.address;
        return discard ? empty_scalar() : load_place(selected.address, expr);
      }
      if (fact.operand_type.kind == Type::exception && fact.product_field) {
        const auto category = fact.operand_type.identity;
        auto *layout = exception_layout(category);
        const auto object = materialized_exception_object(*expr.children.front());
        if (!reachable()) return nullptr;
        auto *payload = b_.CreateStructGEP(layout, object.target, 1);
        auto *member = b_.CreateStructGEP(llvm::cast<llvm::StructType>(layout->getElementType(1)),
                                          payload, *fact.product_field);
        const auto &fields = program_->schemas.at(*program_->exception_types.at(category).schema).fields;
        const auto &field = fields[*fact.product_field];
        if (!slot_result && field.stores_target()) {
          auto *offset = b_.CreateLoad(b_.getInt64Ty(), member);
          if (field.direct_text_place()) {
            member = region_address(object.storage, offset, integer(sizeof(std::uint64_t)));
            return read ? pack_view(member, fact.type) : member;
          }
          member = regional_target(object.storage, offset, regional_field_target_layout(field.type));
        }
        if (!read) return member;
        return discard ? empty_scalar() : load_place(checked_address(member, expr, expr.at), expr);
      }
      if (fact.sum_constructor && fact.product_field) {
        const auto &parent = *expr.children.front();
        auto *address = emit_expression(parent, Projection::target);
        if (!reachable()) return nullptr;
        address = checked_address(address, parent, expr.at);
        auto *field = sum_field_address(address, *fact.sum_constructor, *fact.product_field,
                                        fact.regional_storage ? selected_owner(parent) : nullptr);
        const auto &member = program_->sums.at(fact.sum_constructor->sum).alternatives.at(
            fact.sum_constructor->alternative).fields.at(*fact.product_field);
        if (!slot_result && member.stores_target())
          field = sum_field_target(parent, member, field, fact.regional_storage);
        if (!read) return field;
        field = checked_address(field, expr, expr.at);
        return discard ? empty_scalar() : load_place(field, expr);
      }
      if (fact.product_field) {
        const auto &parent = *expr.children.front();
        auto *address = emit_expression(parent, Projection::target);
        if (!reachable()) return nullptr;
        address = checked_address(address, parent, expr.at);
        const auto schema = fact.operand_type.identity;
        const auto number = *fact.product_field;
        auto *owner = fact.regional_storage ? selected_owner(expr) : lexical_graph_owner(parent);
        auto *slot = owner ? graph_field_address(graph_product_layout(schema), address, number, owner)
                           : b_.CreateStructGEP(product_layout(schema), address, number);
        const auto &description = program_->schemas[schema].fields[number];
        llvm::Value *field = slot;
        if (!slot_result && description.stores_target()) {
          if (description.type.kind == Type::abstract_type &&
              (owner || program_->schemas[schema].placement_root_field != number))
            implementation_gap(expr.at, "reading an abstract field needs a prepared concrete selection");
          if (owner) {
            if (description.type.kind == Type::raw_extent) {
              if (discard && !erased_raw_extent(description.type)) return empty_scalar();
              field = load_stored_extent(slot, owner, description.type);
            }
            else if (program_->schemas[schema].placement_root_field == number)
              field = load_instance_root(slot, owner, description.type);
            else field = load_regional_field(owner, slot, description);
          } else field = b_.CreateLoad(b_.getPtrTy(), slot);
        }
        if (!read) return field;
        field = checked_address(field, expr, expr.at);
        return discard ? empty_scalar() : load_place(field, expr);
      }
      auto *value = emit_expression(*expr.children[0]);
      if (!reachable()) return nullptr;
      const auto &type = checked_.at(expr.children[0].get()).type;
      auto *payload = unpack(value, type);
      const unsigned index = expr.text == "category" ? 0 : expr.text == "site" ? 1 : expr.text == "requested" ? 2 : expr.text == "available" ? 3 : 4;
      auto *field = b_.CreateExtractValue(payload, index);
      if (expr.text == "cause_count") field = b_.CreateCall(runtime("cod_lang_exception_count", b_.getInt64Ty(), {b_.getInt64Ty()}), {field});
      return pack(field, Type::uint64);
    }
    case K::view_binding: {
      auto *value = emit_expression(*expr.children.front());
      if (!reachable()) return nullptr;
      b_.CreateStore(value, bindings_.at(*fact.binding).address<NativeSlot>());
      return empty_scalar();
    }
    case K::region_binding:
      return acquire_region(expr);
    case K::make_region: {
      auto *owner = construct_region(expr);
      if (!reachable()) return nullptr;
      if (!discard) return pack_address(owner);
      release_result_owner(owner, true);
      return empty_scalar();
    }
    case K::exception_binding:
      return receive_exception_holder(expr);
    case K::make_exception:
      return discard_exception(expr);
    case K::native_handle_binding: {
      if (expr.binding == "=") {
        auto *source = emit_expression(*expr.children.front(), Projection::target);
        if (!reachable()) return nullptr;
        auto *value = b_.CreateLoad(native_handle_pair(), source);
        b_.CreateStore(value, storage_.at(fact.place.value()));
        return empty_scalar();
      }
      return acquire_native_handle(expr, fact);
    }
    case K::make_borrowed_handle:
      return emit_attached_native_handle(expr);
    case K::make_object: {
      if (fact.operand_type.kind == Type::array) return emit_array_construction(expr, discard);
      if (fact.lexical_noreuse && !fact.explicit_fresh) {
        emit_expression(*expr.construction_reuser, Projection::target);
        if (!reachable()) return nullptr;
        auto *address = emit_product_construction(expr, discard);
        return !reachable() || !read || discard ? address : load_place(address, expr);
      }
      if (fact.regional_storage && scalar_type(fact.operand_type)) {
        const auto target = construct_regional_scalar(expr);
        if (!target) return nullptr;
        if (discard) return empty_scalar();
        auto *address = resolve_target(*target).address;
        return read ? load_place(address, expr) : address;
      }
      if ((expr.construction_reuser && !fact.lexical_noreuse) || fact.managed_claim_dispatch)
        return construct_regional<llvm::Value *>(expr, [&](TargetLocator target) {
          return emit_product_construction(expr, discard, target.owner, target.offset);
        });
      if (fact.sum_constructor) {
        const auto constructor = *fact.sum_constructor;
        const auto &layout = sum_layout(constructor.sum, fact.regional_storage);
        auto *owner = fact.regional_storage ? selected_owner(expr) : nullptr;
        const auto graph = owner ? graph_sum_layout(constructor.sum) : GraphLayout{layout.storage, layout.storage};
        auto *address = owner ? reserve_graph_row(owner, graph, expr.at) : allocate_aggregate(expr, layout.storage);
        auto *offset = owner ? regional_locator(owner, address) : nullptr;
        const auto current = [&] {
          return owner ? region_address(owner, offset, graph_size(graph, owner)) : address;
        };
        if (expr.constructor_arguments) {
          auto arguments = prepare_arguments(expr);
          if (!reachable()) return nullptr;
          emit_sum_initializer(expr, current(), owner, std::move(arguments));
          if (!reachable()) return nullptr;
        } else {
          const auto items = expr.initializer_items();
          const auto &alternative = program_->sums.at(constructor.sum).alternatives.at(constructor.alternative);
          const bool positional = alternative.source->positional;
          for (size_t i = 0; i < fact.sum_initializers.size(); ++i) {
            const auto &item = *items[i];
            const auto &input = positional ? item : *item.children.back();
            const auto index = fact.sum_initializers[i];
            const auto &member = alternative.fields.at(index);
            const auto &type = member.type;
            const auto field_address = [&] { return sum_field_address(current(), constructor, index, owner); };
            if (member.direct_text_place()) {
              emit_text_transfer(item, field_address(), owner);
              if (!reachable()) return nullptr;
              continue;
            }
            if (member.stores_target()) {
              auto *target = emit_expression(input, Projection::target);
              if (!reachable()) return nullptr;
              auto *field = field_address();
              if (owner) store_graph_edge(field, owner, regional_locator(owner, target, 0));
              else b_.CreateStore(target, field);
              continue;
            }
            const bool aggregate = inline_aggregate_type(type);
            auto *value = aggregate ? emit_aggregate_source(input) : emit_expression(input);
            if (!reachable()) return nullptr;
            auto *field = field_address();
            if (aggregate) b_.CreateCall(bits_transfer(type), {field, value});
            else {
              const auto &source = checked_.at(&input).type;
              if (source != type) value = convert_value(value, source, type);
              store_place(field, value, StorageFormat{type});
            }
          }
        }
        const auto tag = layout.alternatives.at(constructor.alternative).tag;
        address = current();
        b_.CreateStore(integer(tag), address);
        return discard ? empty_scalar() : address;
      }
      if (fact.text_allocation) {
        using Allocation = CheckedOperation::TextAllocation;
        if (fact.regional_storage) return emit_regional_text(expr, discard);
        std::vector<llvm::Value *> operands;
        for (const auto &piece : expr.children) {
          operands.push_back(emit_expression(*piece, Projection::target));
          if (!reachable()) return nullptr;
        }
        const auto &plan = *fact.text_allocation;
        auto *owner = fact.extent_allocator
            ? b_.CreateExtractValue(allocation_capability(*fact.extent_allocator), 1)
            : lexical_allocation_owner();
        llvm::Value *value;
        if (plan.kind == Allocation::builder) {
          auto create = runtime("cod_lang_lexical_builder_create", b_.getPtrTy(),
              {b_.getPtrTy(), b_.getPtrTy(), b_.getPtrTy(), b_.getInt32Ty()});
          auto *left = operands.empty() ? null_pointer() : operands[0];
          auto *right = operands.empty() ? null_pointer() : operands[1];
          value = b_.CreateCall(create, {owner, left, right, b_.getInt32(plan.builder_inputs)});
        } else {
          const auto name = plan.kind == Allocation::builder_snapshot ? "cod_lang_lexical_builder_finish" : "cod_lang_lexical_text_create";
          auto create = runtime(name, b_.getPtrTy(), {b_.getPtrTy(), b_.getPtrTy()});
          value = b_.CreateCall(create, {owner, operands.front()});
        }
        auto *ready = block("allocation.ready"), *failed = block("allocation.failed");
        b_.CreateCondBr(b_.CreateIsNotNull(value), ready, failed);
        b_.SetInsertPoint(failed);
        fail_path(ExceptionCategory::out_of_memory, expr.at);
        b_.SetInsertPoint(ready);
        return discard ? empty_scalar() : value;
      }
      if (fact.operand_type.kind == Type::product) return emit_product_construction(expr, discard);
      llvm::Value *address;
      auto *layout = native_type(fact.operand_type);
      if (fact.extent_allocator) {
        const auto &data = module_.getDataLayout();
        auto *owner = b_.CreateExtractValue(allocation_capability(*fact.extent_allocator), 1);
        address = allocate_lexical_extent(owner, integer(data.getTypeAllocSize(layout).getFixedValue()),
                                          data.getABITypeAlign(layout).value(), expr.at);
      } else address = storage_.at(*fact.place);
      initialize_scalar(expr, DirectPlace{address});
      if (!reachable()) return nullptr;
      if (!read) return address;
      return discard ? empty_scalar() : load_place(address, expr);
    }
    case K::rethrow:
      emit_rethrow(expr, fact);
      return nullptr;
    case K::raise: {
      if (fact.bounds_failure != CheckedOperation::BoundsFailure::none) {
        emit_bounds_raise(expr, fact.bounds_failure);
        return nullptr;
      }
      const auto *construction = expr.annotation ? &expr : nullptr;
      if (!construction && expr.children.size() == 1) {
        const auto &source = ungrouped_expression(*expr.children.front());
        if (source.kind == K::make_exception) construction = &source;
      }
      if (construction) {
        const auto &plan = checked_.at(construction);
        const auto prepared = construct_exception(*construction, plan.operand_type.identity);
        if (reachable()) raise_exception(prepared.value, prepared.owner);
        return nullptr;
      }
      if (!fact.place) {
        const auto prepared = emit_exception_source(*expr.children.front());
        if (reachable()) {
          auto *value = unpack(prepared.value, program_->exception_type(0));
          raise_exception(select_exception_tip(value, prepared.owner, fact.exception_tip_context), prepared.owner);
        }
        return nullptr;
      }
      auto *value = unpack(load(storage_.at(*fact.place)), program_->exception_type(0));
      auto *holder = owned_failures_ && fact.exception_owner
          ? exception_holder_slots_.at(*fact.exception_owner) : nullptr;
      auto *owner = holder ? load(holder) : nullptr;
      if (expr.children.empty()) value = caught_exceptions_.at(*fact.place).tip;
      else value = select_exception_tip(value, owner, fact.exception_tip_context);
      if (holder) b_.CreateStore(null_pointer(), holder);
      raise_exception(value, owner);
      return nullptr;
    }
    case K::try_scope: return emit_finally(expr, fact.owns_exception_result ? Discard{} : use);
    case K::deferred: {
      if (fact.type == Type::never)
        return emit_expression(*expr.children.front(), Discard{});
      if (here_destination_) {
        register_supplier_defer(expr, fact);
        return empty_scalar();
      }
      auto &scope = *scope_;
      const auto action = std::ranges::find(scope.actions, &expr, &CleanupAction::action);
      if (action == scope.actions.end()) throw std::logic_error("uncollected deferred action");
      const auto &body = *expr.children.front();
      const auto storage = fact.repeated_defer ? DeferredStorage::repeated : DeferredStorage::activation;
      auto *record = body.kind == K::block ? deferred_record(action->layout, fact.repeated_defer, expr.at)
                                          : prepare_deferred_call(body, *action, storage);
      if (!record) return nullptr;
      prepare_cleanup_record(scope.head, record, std::distance(scope.actions.begin(), action));
      b_.CreateStore(record, scope.head);
      return empty_scalar();
    }
    default: throw std::logic_error("unchecked expression reached LLVM emission");
    }
  }
  void emit_loop_body(const Expression &body, llvm::BasicBlock *advance, llvm::BasicBlock *done) {
    // The body exits through its own cleanup before the loop handles
    // local transfers. A failure during cleanup replaces the transfer.
    Control loop{control_, block("loop.transfer")};
    control_ = &loop;
    emit_expression(body, Discard{});
    control_ = loop.parent;
    if (reachable()) b_.CreateBr(advance);
    b_.SetInsertPoint(loop.exit);
    auto *kind = load(completion_.kind);
    auto *resume = block("loop.resume");
    auto *dispatch = b_.CreateSwitch(kind, control_->exit, 2);
    dispatch->addCase(b_.getInt8(CompletionKind::loop_break), resume);
    dispatch->addCase(b_.getInt8(CompletionKind::loop_continue), resume);
    b_.SetInsertPoint(resume);
    b_.CreateStore(b_.getInt8(0), completion_.kind);
    b_.CreateCondBr(b_.CreateICmpEQ(kind, b_.getInt8(CompletionKind::loop_continue)), advance, done);
  }

  llvm::Value *emit_array_loop(const Expression &expr, const CheckedOperation &fact) {
    const auto &source = *expr.children.front();
    const auto &element = fact.operand_type;
    auto *header = span_header(source);
    auto *span = header ? span_for_array(source) : nullptr;
    const auto selected = header ? ArrayPlace{load(header), nullptr} : capture_array_place(source, fact.regional_storage);
    if (!reachable()) return nullptr;
    llvm::Type *layout = fact.regional_storage ? b_.getInt64Ty() :
        text_type(element) ? static_cast<llvm::Type *>(b_.getPtrTy()) : inline_layout(element);
    const auto view = [&] {
      if (!span && !selected.region) return b_.CreateIntToPtr(selected.position, b_.getPtrTy());
      return resolve_indexed({selected.position, span, selected.region, array_prefix(layout), selected.may_be_direct});
    };
    auto *count = array_length(view());
    auto *cursor = slot(b_.getInt64Ty(), "array.cursor");
    b_.CreateStore(integer(0), cursor);
    auto *body = block("array.body"), *advance = block("array.advance");
    auto *empty = block("array.empty"), *done = block("array.done");
    b_.CreateCondBr(b_.CreateIsNull(count), empty, body);
    b_.SetInsertPoint(body);
    auto *index = load(cursor);
    auto *data = array_data(view());
    if (fact.regional_storage) {
      const auto *target = bindings_.at(*fact.binding).reference();
      if (!target || !selected.region) throw std::logic_error("array cursor lost its target owner");
      auto *stride = graph_geometry(graph_is_narrow(selected.region), 4, 8);
      auto *cell = b_.CreateGEP(b_.getInt8Ty(), data, b_.CreateMul(index, stride));
      receive_owner(*target, selected.region);
      // Graph edges encode absence with zero. A local pointer slot uses
      // the same absent position as an ordinary nullable binding.
      auto *edge = load_graph_edge(cell, selected.region);
      b_.CreateStore(b_.CreateSelect(b_.CreateIsNull(edge), integer(UINT64_MAX), edge), target->offset);
    } else {
      auto *place = b_.CreateGEP(layout, data, index);
      auto *item = b_.CreateLoad(layout, place);
      if (text_type(element)) b_.CreateStore(item, binding_slot(*fact.binding));
      else store_incoming(*fact.place, pack(item, element));
    }
    emit_loop_body(*expr.children[expr.loop_body_index()], advance, done);
    b_.SetInsertPoint(advance);
    auto *next = b_.CreateAdd(index, integer(1));
    b_.CreateStore(next, cursor);
    b_.CreateCondBr(b_.CreateICmpULT(next, count), body, done);
    b_.SetInsertPoint(empty);
    if (expr.range_has_empty_arm()) emit_expression(*expr.children[expr.loop_body_index() + 1], Discard{});
    if (reachable()) b_.CreateBr(done);
    b_.SetInsertPoint(done);
    if (fact.type == Type::never) { b_.CreateUnreachable(); return nullptr; }
    return empty_scalar();
  }

  llvm::Value *emit_cursor_loop(const Expression &expr, const CheckedOperation &fact, const CursorCalls &sites) {
    auto *cursor = emit_call_value(sites.acquire, checked_.at(&sites.acquire), false, false);
    if (!reachable()) return nullptr;
    auto *receiver = pack_address(cursor);
    const auto step = [&](const Expression &site) { return propagate(invoke(site, {receiver})); };
    auto *body = block("cursor.body"), *advance = block("cursor.advance");
    auto *empty = block("cursor.empty"), *done = block("cursor.done");
    b_.CreateCondBr(unpack(step(sites.test), Type::boolean), body, empty);
    b_.SetInsertPoint(body);
    store_incoming(*fact.place, step(sites.read));
    emit_loop_body(*expr.children[expr.loop_body_index()], advance, done);
    b_.SetInsertPoint(advance);
    step(sites.advance);
    b_.CreateCondBr(unpack(step(sites.test), Type::boolean), body, done);
    b_.SetInsertPoint(empty);
    if (expr.range_has_empty_arm()) emit_expression(*expr.children[expr.loop_body_index() + 1], Discard{});
    if (reachable()) b_.CreateBr(done);
    b_.SetInsertPoint(done);
    if (fact.type == Type::never) { b_.CreateUnreachable(); return nullptr; }
    return empty_scalar();
  }

  llvm::Value *emit_selector_loop(const Expression &expr, const CheckedOperation &fact) {
    if (fact.cursor_calls) return emit_cursor_loop(expr, fact, *fact.cursor_calls);
    const auto &source = *expr.children.front();
    const auto &type = checked_.at(&source).type;
    if (type.kind == Type::array) return emit_array_loop(expr, fact);
    auto *address = emit_aggregate_source(source);
    if (!reachable()) return nullptr;
    const auto &fields = program_->schemas.at(type.identity).fields;
    const bool slice = program_->slice_value(type);
    auto *layout = product_layout(type.identity);
    const auto word = [&](unsigned field) {
      auto *value = b_.CreateLoad(native_type(fields[field].type), b_.CreateStructGEP(layout, address, field));
      return b_.CreateIntCast(value, b_.getInt64Ty(), signed_bound(fields[field].type));
    };
    auto *start = word(0), *stop = word(1);
    auto *step = slice ? word(2) : integer(1);
    const auto inclusive_field = slice ? 3 : 2;
    auto *inclusive = b_.CreateLoad(b_.getInt1Ty(), b_.CreateStructGEP(layout, address, inclusive_field));
    auto *descending = slice && signed_bound(fields[2].type) ? b_.CreateICmpSLT(step, integer(0)) : b_.getFalse();
    auto *magnitude = b_.CreateSelect(descending, b_.CreateNeg(step), step);
    const auto less = [&](llvm::Value *a, llvm::Value *c) {
      return signed_bound(fields[0].type) ? b_.CreateICmpSLT(a, c) : b_.CreateICmpULT(a, c);
    };
    auto *away = b_.CreateSelect(descending, less(start, stop), less(stop, start));
    auto *enters = b_.CreateAnd(b_.CreateNot(away), b_.CreateOr(inclusive, b_.CreateICmpNE(start, stop)));
    // With the chosen order, the unsigned distance fits even between signed extrema.
    auto *distance = b_.CreateSelect(descending, b_.CreateSub(start, stop), b_.CreateSub(stop, start));
    auto *remaining = slot(b_.getInt64Ty(), "range.remaining");
    auto *cursor = slot(b_.getInt64Ty(), "range.cursor");
    b_.CreateStore(distance, remaining);
    b_.CreateStore(start, cursor);

    auto *body = block("range.body"), *empty = block("range.empty"), *done = block("range.done");
    b_.CreateCondBr(enters, body, empty);
    b_.SetInsertPoint(body);
    auto *current = load(cursor);
    auto *bits = b_.CreateIntCast(current, native_type(fact.operand_type), false);
    store_incoming(*fact.place, pack(bits, fact.operand_type));
    auto *resume = block("range.resume");
    emit_loop_body(*expr.children[expr.loop_body_index()], resume, done);
    b_.SetInsertPoint(resume);
    {
      auto *left = load(remaining);
      auto *within = b_.CreateSelect(inclusive, b_.CreateICmpULE(magnitude, left),
                                     b_.CreateICmpULT(magnitude, left));
      auto *advance = block("range.advance");
      b_.CreateCondBr(within, advance, done);
      b_.SetInsertPoint(advance);
      b_.CreateStore(b_.CreateSub(left, magnitude), remaining);
      b_.CreateStore(b_.CreateAdd(current, step), cursor);
      b_.CreateBr(body);
    }
    b_.SetInsertPoint(empty);
    if (expr.range_has_empty_arm()) emit_expression(*expr.children[expr.loop_body_index() + 1], Discard{});
    if (reachable()) b_.CreateBr(done);
    b_.SetInsertPoint(done);
    if (fact.type == Type::never) { b_.CreateUnreachable(); return nullptr; }
    return empty_scalar();
  }

  llvm::Value *emit_selector(const Expression &expr, const CheckedOperation &fact, bool discard) {
    if (fact.type == Type::never) {
      for (const auto &operand : expr.children) {
        emit_expression(*operand, Discard{});
        if (!reachable()) break;
      }
      return nullptr;
    }
    const auto &fields = program_->schemas.at(fact.type.identity).fields;
    const auto operands = expr.selector_operands();
    const bool slice = expr.kind == Expression::Kind::slice_value;
    const size_t inclusive_field = slice ? 3 : 2;
    std::array<llvm::Value *, 3> values{};
    for (size_t field = 0; field < inclusive_field; ++field) {
      values[field] = operands[field] ? native_scalar_argument(*operands[field], fields[field].type) : b_.getFalse();
      if (!reachable()) return nullptr;
    }
    if (slice && operands[2]) {
      auto *valid = block("slice.step.valid"), *zero = block("slice.step.zero");
      b_.CreateCondBr(b_.CreateIsNull(values[2]), zero, valid);
      b_.SetInsertPoint(zero);
      fail_path(ExceptionCategory::invalid_slice_step, operands[2]->at);
      b_.SetInsertPoint(valid);
    }
    if (discard) return empty_scalar();
    auto *layout = product_layout(fact.type.identity);
    auto *address = slot(layout, "selector.value");
    for (size_t field = 0; field < inclusive_field; ++field)
      b_.CreateStore(values[field], b_.CreateStructGEP(layout, address, field));
    b_.CreateStore(b_.getInt1(expr.text == "..="), b_.CreateStructGEP(layout, address, inclusive_field));
    return address;
  }

  static bool signed_bound(const Type &type) {
    const auto backing = brand_backing(type);
    return backing == Type::integer || backing == Type::int32;
  }

  void emit_bounds_raise(const Expression &expr, CheckedOperation::BoundsFailure kind) {
    const auto &source = ungrouped_expression(*expr.children.front());
    const auto &index_source = *source.children[0];
    const auto index_type = checked_.at(&index_source).type;
    auto *index = native_scalar_argument(index_source, index_type);
    if (!reachable()) return;
    index = b_.CreateIntCast(index, b_.getInt64Ty(), signed_bound(index_type));
    const auto &domain = *source.children[1];
    const auto category = exception_id(ExceptionCategory::index_out_of_bounds);
    llvm::Value *stop = nullptr;
    llvm::Value *range = nullptr;
    auto location = std::optional<NamedExceptionSite>{};
    const bool slice = kind == CheckedOperation::BoundsFailure::slice;
    if (slice || kind == CheckedOperation::BoundsFailure::range) {
      auto *address = emit_aggregate_source(domain);
      if (!reachable()) return;
      const auto schema_id = checked_.at(&domain).type.identity;
      const auto &fields = program_->schemas.at(schema_id).fields;
      auto *layout = product_layout(schema_id);
      const auto word_at = [&](unsigned field) {
        auto *bits = b_.CreateLoad(native_type(fields[field].type), b_.CreateStructGEP(layout, address, field));
        return b_.CreateIntCast(bits, b_.getInt64Ty(), signed_bound(fields[field].type));
      };
      stop = word_at(1);
      auto *inclusive = b_.CreateLoad(b_.getInt1Ty(), b_.CreateStructGEP(layout, address, slice ? 3 : 2));
      const auto step_format = slice ? (signed_bound(fields[2].type) ? COD_LANG_BOUNDS_SIGNED_STEP : 0) :
          COD_LANG_BOUNDS_STEP_FREE;
      const auto base = COD_LANG_BOUNDS_RANGE | step_format |
          (signed_bound(index_type) ? COD_LANG_BOUNDS_SIGNED_INDEX : 0) |
          (signed_bound(fields[0].type) ? COD_LANG_BOUNDS_SIGNED_COORDINATE : 0);
      auto *format = b_.CreateSelect(inclusive, integer(base | COD_LANG_BOUNDS_INCLUSIVE), integer(base));
      range = b_.CreateInsertValue(llvm::UndefValue::get(bounds_range_), word_at(0), 0);
      range = b_.CreateInsertValue(range, slice ? word_at(2) : integer(0), 1);
      range = b_.CreateInsertValue(range, format, 2);
      location = NamedExceptionSite{category, source.text};
    } else {
      stop = native_scalar_argument(domain, Type::uint64);
      if (!reachable()) return;
    }
    save_abrupt(outcome(empty_scalar(), integer(category), integer(site(expr.at, location)),
                       null_pointer(), index, stop, nullptr, nullptr, nullptr, nullptr, nullptr, range));
    b_.CreateBr(control_->exit);
  }

  void emit_product_initializers(const Expression &expr, llvm::Value *address, llvm::Value *regional_owner = nullptr) {
    const auto schema_id = checked_.at(&expr).operand_type.identity;
    auto *layout = regional_owner ? regional_product_layout(schema_id) : product_layout(schema_id);
    emit_product_fields(expr, schema_id, layout, address, regional_owner);
  }

  void initialize_scalar(const Expression &expr, std::variant<DirectPlace, TargetLocator> destination) {
    const auto *initializer = expr.construction_initializer();
    if (!initializer) return;
    auto *value = emit_expression(*initializer);
    if (!reachable()) return;
    value = convert_result(expr, *initializer, value);
    const auto *target = std::get_if<TargetLocator>(&destination);
    auto *address = target ? resolve_target(*target).address : std::get<DirectPlace>(destination).address;
    assign_place(address, value, expr, &CheckedOperation::operand_type);
  }

  llvm::Value *emit_product_construction(const Expression &expr, bool discard, llvm::Value *fixed_owner = nullptr,
                                         llvm::Value *fixed_offset = nullptr) {
    const auto &fact = checked_.at(&expr);
    const auto schema = fact.operand_type.identity;
    auto *lexical = lexical_graph_owner(expr);
    auto *owner = fixed_owner ? fixed_owner : fact.regional_storage ? selected_owner(expr) : lexical;
    auto *layout = owner ? regional_product_layout(schema) : product_layout(schema);
    const auto graph = owner ? graph_product_layout(schema) : GraphLayout{layout, layout};
    llvm::Value *address;
    if (fixed_offset) address = region_address(owner, fixed_offset, graph_size(graph, owner));
    else if (lexical) {
      if (fact.callee) implementation_gap(expr.at, "a lexical graph record constructed by an initializer call");
      const auto &data = module_.getDataLayout();
      auto *shape = lexical_ptr_bits_ == 32 ? graph.narrow : graph.wide;
      auto *bytes = integer(data.getTypeAllocSize(shape).getFixedValue());
      auto *offset = reserve_span(lexical, bytes, data.getABITypeAlign(shape).value(), expr.at);
      address = region_address(lexical, offset, bytes);
    } else address = owner ? reserve_graph_row(owner, graph, expr.at) : allocate_aggregate(expr, layout);
    // A field initializer can grow the backing before the product is published.
    auto *offset = fixed_offset ? fixed_offset : owner && !discard ? regional_locator(owner, address) : nullptr;
    if (const auto *root = std::get_if<CheckedOperation::PlacementRoot>(&fact.selected_root))
      capture_placement_root(*root, schema, address, owner);
    if (std::holds_alternative<CheckedOperation::FreshPlacementRoot>(fact.selected_root)) {
      if (owner) {
        auto *destination = instance_root_slot(schema, address, owner);
        store_graph_edge(destination, owner, integer(0));
        b_.CreateStore(integer(0), graph_discriminator_address(destination, owner));
      } else {
        auto *field = b_.CreateStructGEP(layout, address, *program_->schemas[schema].placement_root_field);
        b_.CreateStore(null_pointer(), field);
      }
    }
    if (fact.callee) emit_product_initializer(expr, address, layout, owner);
    else emit_product_initializers(expr, address, owner);
    if (!reachable()) return nullptr;
    if (offset) address = region_address(owner, offset, graph_size(graph, owner));
    return discard ? empty_scalar() : address;
  }

  void emit_product_fields(const Expression &expr, size_t schema_id, llvm::StructType *layout,
                           llvm::Value *address, llvm::Value *regional_owner, bool graph_storage = true) {
    const auto &schema = program_->schemas.at(schema_id);
    const auto &data = module_.getDataLayout();
    const bool backed = regional_owner && graph_storage;
    const auto graph = backed ? graph_product_layout(schema_id) : GraphLayout{layout, layout};
    auto *row_offset = regional_owner ? regional_locator(regional_owner, address) : nullptr;
    auto *bytes = graph_size(graph, regional_owner);
    const auto field_address = [&](size_t index) {
      auto *row = row_offset ? region_address(regional_owner, row_offset, bytes) : address;
      return backed ? graph_field_address(graph, row, index, regional_owner)
                    : b_.CreateStructGEP(layout, row, index);
    };
    if (expr.kind == Expression::Kind::make_object && expr.constructor_arguments && schema.word_constructor) {
      // Evaluate once in source order before initializing the reserved target.
      std::vector<llvm::Value *> values(schema.fields.size());
      const auto &order = checked_.at(&expr).argument_order;
      for (size_t i = 0; i < expr.children.size(); ++i) {
        const auto &item = *expr.children[i];
        values[order.at(i)] = emit_expression(item.kind == Expression::Kind::named_argument ? *item.children.front() : item);
        if (!reachable()) return;
      }
      for (size_t i = 0; i < values.size(); ++i)
        store_place(field_address(i), values[i], StorageFormat{schema.fields[i].type});
      return;
    }
    for (const auto &initializer : expr.initializer_items()) {
      if (expr.kind == Expression::Kind::make_region && initializer->kind == Expression::Kind::pointer_group) {
        emit_expression(*initializer, Discard{});
        if (!reachable()) return;
        continue;
      }
      const auto &input = *initializer->children.back();
      const auto &write = checked_.at(initializer.get());
      const auto index = *write.product_field;
      const auto &member = schema.fields[index];
      const bool direct = member.storage == PlaceKind::value;
      if (regional_owner && !direct) {
        if (member.type.kind == Type::raw_extent) {
          auto *descriptor = emit_expression(input, Projection::target);
          if (!reachable()) return;
          store_extent(field_address(index), regional_owner, descriptor, member.type, backed);
          continue;
        }
        llvm::Value *target;
        if (write.initialize_nested_product) {
          const auto target_graph = graph_product_layout(write.operand_type.identity);
          target = reserve_graph_row(regional_owner, target_graph, input.at);
          auto *target_offset = regional_locator(regional_owner, target);
          emit_product_initializers(input, target, regional_owner);
          if (!reachable()) return;
          target = region_address(regional_owner, target_offset, graph_size(target_graph, regional_owner));
        } else if (write.initialize_nested_array) {
          target = emit_array_construction(input, false, regional_owner);
          if (!reachable()) return;
        } else if (write.allocates_scalar_field) {
          auto *scalar = native_type(member.type);
          auto *bytes = integer(data.getTypeAllocSize(scalar).getFixedValue());
          auto *offset = reserve_region_extent(regional_owner, bytes, data.getABITypeAlign(scalar).value(), initializer->at);
          auto *value = emit_expression(input);
          if (!reachable()) return;
          target = region_address(regional_owner, offset, bytes);
          assign_place(target, convert_result(*initializer, input, value), *initializer, &CheckedOperation::operand_type);
        } else {
          target = emit_expression(input, Projection::target);
          if (!reachable()) return;
        }
        auto *slot = field_address(index);
        if (member.type.kind == Type::abstract_type) {
          store_abstract_edge(slot, regional_owner, target, checked_.at(&input).type);
        } else if (backed) store_graph_edge(slot, regional_owner, regional_locator(regional_owner, target, 0));
        else b_.CreateStore(regional_locator(regional_owner, target), slot);
      } else if (member.direct_text_place()) {
        emit_text_transfer(*initializer, field_address(index), regional_owner, !graph_storage);
      } else if (write.initialize_nested_product) {
        auto *nested_layout = regional_owner ? regional_product_layout(member.type.identity)
                                              : product_layout(member.type.identity);
        emit_product_fields(input, member.type.identity, nested_layout, field_address(index), regional_owner, backed);
      } else if (direct && inline_aggregate_type(member.type)) {
        auto *value = emit_aggregate_source(input);
        if (!reachable()) return;
        auto *field = field_address(index);
        b_.CreateCall(bits_transfer(member.type), {field, value});
      } else {
        auto *value = emit_expression(input, direct ? Projection::value : Projection::target);
        if (!reachable()) return;
        auto *field = field_address(index);
        if (direct) assign_place(field, convert_result(*initializer, input, value), *initializer, &CheckedOperation::operand_type);
        else b_.CreateStore(value, field);
      }
      if (!reachable()) return;
    }
  }
  llvm::Function *declare(const std::string &name, const CallLayout &layout, const Expression *delayed_defer) {
    std::vector<llvm::Type *> parameters(layout.operands, scalar_);
    parameters.insert(parameters.end(), layout.owners, b_.getPtrTy());
    parameters.insert(parameters.end(), layout.allocation_owners.size(), allocation_capability_);
    if (layout.value_destination()) parameters.push_back(b_.getPtrTy());
    if (layout.native_borrow_destination) parameters.push_back(b_.getPtrTy());
    if (layout.exception_result) parameters.push_back(b_.getPtrTy());
    parameters.insert(parameters.end(), layout.here_count(), here_);
    if (layout.here_group) parameters.push_back(b_.getPtrTy());
    if (delayed_defer) {
      parameters.push_back(delayed_defer_observation_);
      if (delayed_defer->binding == "fallback")
        parameters.insert(parameters.end(), {outcome_, exception_, b_.getInt32Ty()});
    }
    return llvm::Function::Create(llvm::FunctionType::get(delayed_defer ? delayed_defer_result_ : outcome_, parameters, false),
        llvm::GlobalValue::InternalLinkage, name, module_);
  }
  llvm::Function *declare_delayed_defer_entry(const CheckedOperation::SupplierDefer &action, llvm::StructType *captures,
                                             bool handler) {
    const auto method = program_->instances[action.instance].method;
    const auto &layout = call_layouts_.at(method);
    std::vector<llvm::Type *> parameters{b_.getPtrTy(), delayed_defer_observation_};
    if (layout.has_result_destination()) parameters.push_back(b_.getPtrTy());
    if (handler) parameters.insert(parameters.end(), {outcome_, exception_, b_.getInt32Ty()});
    auto *signature = llvm::FunctionType::get(delayed_defer_result_, parameters, false);
    auto *entry = llvm::Function::Create(signature, llvm::GlobalValue::InternalLinkage, "cod.defer.group.block", module_);
    llvm::IRBuilder<> body(llvm::BasicBlock::Create(context_, "entry", entry));
    auto *saved = body.CreateStructGEP(delayed_defer_record_layout(captures, handler), entry->getArg(0), 1);
    const auto capture = [&](unsigned field) {
      return body.CreateLoad(captures->getElementType(field), body.CreateStructGEP(captures, saved, field));
    };
    std::vector<llvm::Value *> arguments;
    for (unsigned i = 0; i < layout.result_index(); ++i) arguments.push_back(capture(i));
    if (layout.has_result_destination()) arguments.push_back(entry->getArg(2));
    for (unsigned i = 0; i < layout.lexical_here; ++i)
      arguments.push_back(capture(layout.result_index() + i));
    arguments.push_back(entry->getArg(1));
    const unsigned first_clause_input = 2 + layout.has_result_destination();
    if (handler)
      for (unsigned i = 0; i < 3; ++i) arguments.push_back(entry->getArg(first_clause_input + i));
    auto *target = methods_.at(method);
    if (target->arg_size() != arguments.size()) throw std::logic_error("supplier defer disagrees with its captured inputs");
    body.CreateRet(body.CreateCall(target, arguments));
    return entry;
  }
  llvm::Function *declare_defer_selector(const DeferredClauses &clauses, const CheckedInstance &action) {
    auto *signature = llvm::FunctionType::get(b_.getInt32Ty(), {b_.getInt64Ty(), b_.getInt64Ty()}, false);
    auto *selector = llvm::Function::Create(signature, llvm::GlobalValue::InternalLinkage, "cod.defer.group.select", module_);
    llvm::IRBuilder<> body(llvm::BasicBlock::Create(context_, "entry", selector));
    for (unsigned i = 0; i < clauses.catches.size(); ++i) {
      auto *match = llvm::BasicBlock::Create(context_, "match", selector);
      auto *next = llvm::BasicBlock::Create(context_, "next", selector);
      const auto &fact = action.operations.at(clauses.catches[i].get());
      auto *category = selector->getArg(standard_wrapper(fact.type.identity) ? 1 : 0);
      body.CreateCondBr(catch_matches(body, category, fact.type.identity), match, next);
      body.SetInsertPoint(match);
      body.CreateRet(body.getInt32(i));
      body.SetInsertPoint(next);
    }
    body.CreateRet(body.getInt32(no_deferred_clause));
    return selector;
  }
  void declare_here_entry(size_t id) {
    const auto &instance = program_->instances.at(id);
    const auto &method = program_->methods.at(instance.method);
    const auto &layout = call_layouts_.at(instance.method);
    const auto &inputs = *method.scope_inputs;
    const auto &reception = inputs.here_reception.value();
    const auto offered = reception.offered;
    const auto places = layout.operands - reception.selected.size();
    const auto handed_owners = reception.owner_sources.size();
    const auto offered_owners = reception.offered_owners;
    if (layout.callable_destination || layout.native_borrow_destination || layout.exception_result || layout.here_formals)
      throw std::logic_error("unexpected parameter role in supplied here body");
    // The activation starts with the transfer record. Its address identifies
    // the originating call across every forwarding receiver.
    std::vector<llvm::Type *> fields;
    if (method.here_group) fields.push_back(here_transfer_);
    fields.insert(fields.end(), places, scalar_);
    fields.insert(fields.end(), layout.owners - handed_owners, b_.getPtrTy());
    fields.insert(fields.end(), layout.allocation_owners.size(), allocation_capability_);
    fields.insert(fields.end(), layout.lexical_here, here_);
    std::map<size_t, DelayedDeferEntry> delayed_actions;
    for (const auto *site : instance.delayed_group_sites) {
      const auto &action = *instance.operations.at(site).delayed_supplier_defer;
      std::vector<llvm::Type *> members(action.places.size(), scalar_);
      members.insert(members.end(), action.owners.size(), b_.getPtrTy());
      members.insert(members.end(), action.allocators.size(), allocation_capability_);
      members.insert(members.end(), action.lexical_here.size(), here_);
      auto *captures = llvm::StructType::get(context_, members);
      const bool handler = site->binding == "fallback";
      llvm::Function *selector = nullptr;
      bool has_finalizer = false;
      if (handler) {
        const auto clauses = deferred_clauses(*site);
        selector = declare_defer_selector(clauses, program_->instances[action.instance]);
        has_finalizer = clauses.finalizer != nullptr;
      }
      delayed_actions.emplace(action.instance, DelayedDeferEntry{
          static_cast<unsigned>(fields.size()), captures, declare_delayed_defer_entry(action, captures, handler),
          selector, has_finalizer});
      fields.push_back(captures);
    }
    if (layout.here_group && supplier_return_layout_) fields.push_back(b_.getPtrTy());
    auto *activation = llvm::StructType::get(context_, fields);
    std::vector<llvm::Type *> parameters(offered, scalar_);
    parameters.insert(parameters.end(), offered_owners, b_.getPtrTy());
    parameters.push_back(b_.getPtrTy());
    if (layout.aggregate_destination) parameters.push_back(b_.getPtrTy());
    auto *entry = llvm::Function::Create(llvm::FunctionType::get(outcome_, parameters, false),
        llvm::GlobalValue::InternalLinkage, "cod.here.entry." + std::to_string(id), module_);
    here_entries_.emplace(id, HereEntry{entry, activation, layout.here_group, std::move(delayed_actions)});
    llvm::IRBuilder<> body(llvm::BasicBlock::Create(context_, "entry", entry));
    auto *borrowed = entry->getArg(offered + offered_owners);
    std::vector<llvm::Value *> prepared;
    for (const auto position : reception.selected) prepared.push_back(entry->getArg(position));
    for (size_t i = 0; i < places; ++i)
      prepared.push_back(body.CreateLoad(scalar_, body.CreateStructGEP(activation, borrowed, layout.here_group + i)));
    for (const auto &[owner, input] : instance.frame.owners) {
      const auto role = null_target - 1 - owner;
      if (role < handed_owners) prepared.push_back(entry->getArg(offered + reception.owner_sources[role]));
      else {
        const auto field = layout.here_group + places + role - handed_owners;
        prepared.push_back(body.CreateLoad(b_.getPtrTy(), body.CreateStructGEP(activation, borrowed, field)));
      }
    }
    auto next_capture = layout.here_group + places + layout.owners - handed_owners;
    for (size_t i = 0; i < layout.allocation_owners.size(); ++i)
      prepared.push_back(body.CreateLoad(allocation_capability_, body.CreateStructGEP(activation, borrowed, next_capture++)));
    if (layout.aggregate_destination) prepared.push_back(entry->getArg(offered + offered_owners + 1));
    for (size_t i = 0; i < layout.lexical_here; ++i)
      prepared.push_back(body.CreateLoad(here_, body.CreateStructGEP(activation, borrowed, next_capture++)));
    if (layout.here_group) prepared.push_back(borrowed);
    auto *result = body.CreateCall(methods_.at(instance.method), prepared);
    if (!layout.here_group) { body.CreateRet(result); return; }
    auto *forward = llvm::BasicBlock::Create(context_, "here.failure", entry);
    auto *completed = llvm::BasicBlock::Create(context_, "here.completed", entry);
    auto *failure = body.CreateOr(body.CreateICmpNE(body.CreateExtractValue(result, 1), integer(0)),
                                  body.CreateIsNotNull(body.CreateExtractValue(result, 3)));
    auto *ordinary_failure = body.CreateAnd(failure, body.CreateIsNull(body.CreateExtractValue(result, 7)));
    body.CreateCondBr(ordinary_failure, forward, completed);
    body.SetInsertPoint(completed);
    body.CreateRet(result);
    body.SetInsertPoint(forward);
    unlink_here_transfer(body, borrowed);
    retire_transfer_payload(body, borrowed);
    body.CreateStore(body.getInt8(static_cast<unsigned>(HereExit::failure)), body.CreateStructGEP(here_transfer_, borrowed, 0));
    auto *plain_failure = body.CreateInsertValue(result, null_pointer(), 7);
    body.CreateStore(plain_failure, body.CreateStructGEP(here_transfer_, borrowed, 1));
    publish_here_transfer(body, activation, borrowed, false);
    body.CreateRet(body.CreateInsertValue(llvm::Constant::getNullValue(outcome_), borrowed, 7));
  }
  void begin(llvm::Function *function, const std::vector<CheckedStorage> &storage, const std::vector<CheckedBinding> &bindings,
             const CheckedFrame &frame, const LexicalSpanFrame *span_frame = nullptr) {
    function_ = function; frame_ = nullptr; arguments_.clear(); here_arguments_.clear(); here_destination_ = nullptr;
    for (size_t i = 0; i < frame.inputs.size(); ++i) arguments_.push_back(function->getArg(i));
    b_.SetInsertPoint(block("entry")); finish_ = block("completion"); scope_ = nullptr; control_ = nullptr;
    owner_identities_.clear();
    region_controllers_ = frame.region_controllers.empty() ? nullptr : &frame.region_controllers;
    saved_reference_owner_slots_.clear();
    for (const auto owner : frame.saved_reference_owners)
      saved_reference_owner_slots_.emplace(owner, slot(b_.getPtrTy(), "reference.loan.owner"));
    exception_backings_ = frame.exception_backings.empty() ? nullptr : &frame.exception_backings;
    exception_backing_slots_.clear();
    for (const auto &[owner, place] : frame.exception_backings)
      exception_backing_slots_.emplace(place, slot(b_.getPtrTy(), "exception.backing"));
    exception_holder_slots_.clear();
    caught_exceptions_.clear();
    region_parameter_slots_.clear();
    owning_parameters_.clear();
    result_mode_ = ResultMode::value;
    inspected_result_ = nullptr;
    aggregate_body_result_ = nullptr;
    fitted_return_destination_ = nullptr;
    view_return_destination_ = nullptr;
    observed_return_.reset();
    supplier_return_ = nullptr;
    reads_supplier_return_ = false;
    allocation_capabilities_.clear();
    lexical_allocations_ = nullptr;
    lexical_span_frame_ = span_frame;
    if (span_frame && span_frame->unrepresented_record_use)
      implementation_gap(span_frame->unrepresented_record_use->at, "this use of a movable lexical graph place");
    span_headers_.clear();
    if (span_frame)
      for (const auto &binding : span_frame->array_bindings)
        span_headers_.emplace(binding.first, slot(b_.getInt64Ty(), "span.array.offset"));
    size_t owner_index = frame.inputs.size();
    for (const auto &[owner, input] : frame.owners) owner_identities_[owner] = function->getArg(owner_index++);
    completion_ = {slot(scalar_, "return.value"), slot(b_.getInt64Ty(), "exception.category"),
        slot(b_.getInt64Ty(), "exception.site"), slot(b_.getPtrTy(), "numeric.failure"),
        slot(b_.getInt64Ty(), "exception.requested"), slot(b_.getInt64Ty(), "exception.available"),
        slot(b_.getInt64Ty(), "exception.cause"), slot(b_.getInt8Ty(), "completion.kind"),
        slot(b_.getInt1Ty(), "completion.has.return")};
    if (protected_outcomes_) {
      completion_.transfer = slot(b_.getPtrTy(), "completion.here");
      b_.CreateStore(null_pointer(), completion_.transfer);
    }
    if (owned_failures_) {
      completion_.failure_owner = slot(b_.getPtrTy(), "exception.owner");
      completion_.failure_object = slot(b_.getInt64Ty(), "exception.object");
      b_.CreateStore(null_pointer(), completion_.failure_owner);
      b_.CreateStore(integer(0), completion_.failure_object);
    }
    if (program_->range_failures) {
      completion_.bounds = slot(bounds_range_, "exception.range");
      b_.CreateStore(llvm::Constant::getNullValue(bounds_range_), completion_.bounds);
    }
    b_.CreateStore(b_.getFalse(), completion_.has_return);
    b_.CreateStore(empty_scalar(), completion_.value); b_.CreateStore(integer(0), completion_.category);
    b_.CreateStore(integer(0), completion_.site); b_.CreateStore(null_pointer(), completion_.fatal); b_.CreateStore(b_.getInt8(0), completion_.kind);
    for (auto *place : {completion_.requested, completion_.available, completion_.cause}) b_.CreateStore(integer(0), place);
    storage_.clear();
    storage_formats_.clear();
    for (size_t i = 0; i < storage.size(); ++i) {
      const auto &binding = storage[i];
      const auto &format = storage_formats_.emplace_back(binding.type);
      llvm::Type *layout = scalar_;
      if (binding.type.kind == Type::product) layout = product_layout(binding.type.identity);
      else if (binding.type.kind == Type::sum) layout = sum_layout(binding.type.identity).storage;
      else if (binding.type.kind == Type::native_handle)
        layout = binding.type.owned ? static_cast<llvm::Type *>(b_.getInt64Ty()) : native_handle_pair();
      else if (binding.type.kind == Type::region) layout = b_.getPtrTy();
      else if (format.kind != Type::void_type) layout = native_type(format.type());
      const bool backed = span_frame && span_frame->scalar_storage.contains(binding.binding);
      auto *place = binding.borrowed || backed ? nullptr : slot(layout, binding.name + ".storage");
      storage_.push_back(place);
    }
    bindings_.clear();
    bindings_.resize(bindings.size());
    const auto array_slot_loan = [&](const Type &type, llvm::Value *address) {
      return ReferenceSlot{ReceivedOwner{b_.CreateStructGEP(array_selection_, address, array_selection_owner)},
                          b_.CreateStructGEP(array_selection_, address, array_selection_position),
                          type, true, address};
    };
    const auto make_regional_loan = [&](const CheckedBinding &binding, bool span_slot = false) {
      if (binding.array_selection_slot || span_slot)
        return array_slot_loan(binding.type, slot(array_selection_, "array.binding"));
      auto *offset = slot(b_.getInt64Ty(), "region.loan.offset");
      if (binding.retained_regional_target && binding.target_owner) {
        const auto role = *binding.target_owner;
        if (frame.owners.contains(role)) return ReferenceSlot{FormalOwner{role}, offset, binding.type};
        if (const auto local = frame.region_controllers.find(role); local != frame.region_controllers.end())
          return ReferenceSlot{BoundController{storage_.at(local->second)}, offset, binding.type};
        if (const auto saved = saved_reference_owner_slots_.find(role); saved != saved_reference_owner_slots_.end())
          return ReferenceSlot{BoundController{saved->second}, offset, binding.type};
      }
      return ReferenceSlot{ReceivedOwner{slot(b_.getPtrTy(), "region.loan.owner")}, offset, binding.type};
    };
    for (size_t i = 0; i < frame.inputs.size(); ++i) {
      const auto &input = frame.inputs[i];
      const auto &place = storage.at(input.place);
      if (span_headers_.contains(place.binding)) continue;
      if (span_frame && span_frame->tagged_word_inputs.contains(place.binding)) {
        auto loan = make_regional_loan(bindings[place.binding]);
        loan.may_be_direct = true;
        const auto word = CurrentWord{arguments_[i], owner_identities_.at(place.scope)};
        receive_owner(loan, word_controller(word));
        b_.CreateStore(b_.CreateExtractValue(word.payload, 0), loan.offset);
        bindings_.at(place.binding).place = loan;
        continue;
      }
      if (span_frame && span_frame->scalar_bindings.contains(place.binding)) {
        auto *position = input.binding_slot ? view_address(arguments_[i]) : slot(b_.getInt64Ty(), "span.input.offset");
        if (!input.binding_slot) b_.CreateStore(b_.CreateExtractValue(arguments_[i], 0), position);
        bindings_.at(place.binding).place = ReferenceSlot{LexicalOwner{place.scope}, position, place.type};
        continue;
      }
      const auto &declaration = bindings[place.binding];
      auto &binding = bindings_.at(place.binding);
      if (declaration.type.kind == Type::arguments) {
        binding.place = DirectPlace{view_address(arguments_[i])};
        continue;
      }
      if (declaration.retained_abstract_target) {
        binding.place = AbstractSelection{view_address(arguments_[i])};
        continue;
      }
      if (input.binding_slot && declaration.array_selection_slot) {
        binding.place = array_slot_loan(place.type, view_address(arguments_[i]));
        continue;
      }
      if (input.regional_slot_owner) {
        auto *offset = view_address(arguments_[i]);
        binding.place = ReferenceSlot{FormalOwner{*input.regional_slot_owner}, offset, place.type, false, offset};
        continue;
      }
      if (!input.lexical_array_view && span_frame && span_frame->callback_bindings.contains(place.binding)) {
        const auto owner = span_frame->callback_bindings.at(place.binding);
        auto loan = input.lexical_record_owner
            ? ReferenceSlot{LexicalOwner{owner}, slot(b_.getInt64Ty(), "span.record.offset"), place.type}
            : make_regional_loan(declaration, true);
        receive_owner(loan, lexical_span(owner_identities_.at(owner)));
        b_.CreateStore(b_.CreateExtractValue(arguments_[i], 0), loan.offset);
        binding.place = loan;
        continue;
      }
      if (input.regional_loan_owner) {
        // A caller-slot argument exposes the array descriptor itself.
        auto loan = declaration.array_selection_slot
            ? make_regional_loan(declaration)
            : ReferenceSlot{FormalOwner{*input.regional_loan_owner}, slot(b_.getInt64Ty(), "region.loan.offset"), place.type};
        receive_owner(loan, owner_identities_.at(*input.regional_loan_owner));
        if (declaration.regional_reference_slot) loan.shared_slot = loan.offset;
        b_.CreateStore(b_.CreateExtractValue(arguments_[i], 0), loan.offset);
        binding.place = loan;
        if (declaration.direct_text_place) continue;
      } else if (const auto owner_role = input.adaptive_address_owner ? input.adaptive_address_owner : input.adaptive_array_owner) {
        auto loan = make_regional_loan(declaration);
        loan.may_be_direct = true;
        // A zero tag identifies an owner-base locator in this private loan.
        auto *locator = b_.CreateIsNull(b_.CreateExtractValue(arguments_[i], 1));
        auto *owner = owner_identities_.at(*owner_role);
        if (input.lexical_array_view) owner = lexical_span(owner);
        receive_owner(loan, b_.CreateSelect(locator, owner, null_pointer()));
        b_.CreateStore(b_.CreateExtractValue(arguments_[i], 0), loan.offset);
        binding.place = loan;
      }
      if (!input.binding_slot) continue;
      const auto address = view_address(arguments_[i]);
      // A native handle slot stores the entire two-word selection inline.
      if (place.type.kind == Type::native_handle) binding.place = DirectPlace{address};
      else binding.place = NativeSlot{address};
    }
    for (size_t i = 0; i < bindings.size(); ++i) {
      auto &binding = bindings_[i];
      const auto &declaration = bindings[i];
      if (span_headers_.contains(i) || binding.reference()) continue;
      if (span_frame && span_frame->scalar_bindings.contains(i)) {
        binding.place = ReferenceSlot{LexicalOwner{span_frame->scalar_bindings.at(i)},
                                      slot(b_.getInt64Ty(), "span.scalar.offset"), declaration.type};
        continue;
      }
      if (span_frame && span_frame->callback_bindings.contains(i)) {
        binding.place = make_regional_loan(declaration, true);
        continue;
      }
      if (declaration.retained_abstract_target) {
        if (!binding.address<AbstractSelection>())
          binding.place = AbstractSelection{slot(abstract_edge_layout(false), "abstract.selection")};
        continue;
      }
      if (declaration.regional_reference_slot) {
        auto loan = make_regional_loan(declaration);
        loan.shared_slot = loan.offset;
        binding.place = loan;
        continue;
      }
      if (declaration.array_selection_slot || (declaration.adaptive_array_target && !declaration.native_reference_slot)) {
        auto loan = make_regional_loan(declaration);
        loan.may_be_direct = true;
        binding.place = loan;
        continue;
      }
      if (span_frame && span_frame->record_bindings.contains(i) && declaration.target_owner &&
          span_frame->backs_record(*declaration.target_owner, declaration.type.identity)) {
        binding.place = ReferenceSlot{LexicalOwner{*declaration.target_owner},
                                      slot(b_.getInt64Ty(), "span.record.offset"), declaration.type};
        continue;
      }
      if (declaration.regional_case_target ||
          (declaration.retained_regional_target && !declaration.native_reference_slot)) {
        binding.place = make_regional_loan(declaration);
        continue;
      }
      if (!binding.address<NativeSlot>() && !binding.address<DirectPlace>() && !declaration.value_binding)
        binding.place = NativeSlot{slot(b_.getPtrTy(), "reference.target")};
    }
    for (size_t i = 0; i < arguments_.size(); ++i) {
      const auto &input = frame.inputs[i];
      const auto place = input.place, binding = storage.at(place).binding;
      if (const auto header = span_headers_.find(binding); header != span_headers_.end()) {
        b_.CreateStore(b_.CreateExtractValue(arguments_[i], 0), header->second);
        continue;
      }
      if (span_frame && (span_frame->callback_bindings.contains(binding) || span_frame->scalar_bindings.contains(binding) ||
                         span_frame->tagged_word_inputs.contains(binding))) continue;
      if (input.binding_slot || input.regional_loan_owner || input.adaptive_address_owner ||
          input.adaptive_array_owner || bindings[binding].retained_abstract_target ||
          bindings[binding].type.kind == Type::arguments) continue;
      if (input.mode == ArgumentMode::owning_exception) {
        auto *layout = exception_input_layout();
        auto *carrier = view_address(arguments_[i]);
        auto *source = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(layout, carrier, 0));
        auto *owner_slot = b_.CreateLoad(b_.getPtrTy(), b_.CreateStructGEP(layout, carrier, 1));
        auto *holder = slot(b_.getPtrTy(), "exception.parameter");
        auto *owner = take_pointer(b_, owner_slot);
        b_.CreateStore(owner, holder);
        bind_exception_backing(place, owner);
        auto *value = b_.CreateLoad(scalar_, source);
        store_incoming(place, b_.CreateInsertValue(value, b_.getInt32(tag(storage.at(place).type)), 1));
        exception_holder_slots_.emplace(place, holder);
        owning_parameters_.emplace_back(holder, false);
        continue;
      }
      if (input.mode == ArgumentMode::owning_region) {
        auto *owner = take_pointer(b_, view_address(arguments_[i]));
        auto *holder = slot(b_.getPtrTy(), "region.parameter");
        b_.CreateStore(owner, holder);
        b_.CreateStore(owner, storage_.at(place));
        region_parameter_slots_.emplace(place, holder);
        owning_parameters_.emplace_back(holder, true);
        continue;
      }
      if (input.mode != ArgumentMode::value) {
        auto *address = view_address(arguments_[i]);
        auto &bound = bindings_.at(binding);
        if (const auto *loan = bound.reference(); loan && loan->shared_slot)
          store_array_place(*loan, {b_.CreatePtrToInt(address, b_.getInt64Ty()), nullptr});
        else if (bindings[binding].value_binding) bound.place = DirectPlace{address};
        else b_.CreateStore(address, bound.address<NativeSlot>());
        continue;
      }
      const auto &type = storage.at(place).type;
      if (inline_aggregate_type(type))
        b_.CreateCall(bits_transfer(type), {storage_.at(place), view_address(arguments_[i])});
      else store_incoming(place, arguments_[i]);
      if (auto *reference = bindings_.at(binding).address<NativeSlot>()) b_.CreateStore(storage_.at(place), reference);
    }
  }
  void body(llvm::Function *function, const CheckedMethod &method, const CheckedInstance &layout) {
    const auto &call = call_layouts_.at(layout.method);
    const auto *delayed = method.delayed_defer;
    const size_t delayed_inputs = !delayed ? 0 : delayed->binding == "fallback" ? 4 : 1;
    if (function->arg_size() != call.parameter_count() + delayed_inputs)
      throw std::logic_error("native body disagrees with its parameter roles");
    bounds_checks_ = layout.bounds_checks;
    lexical_ptr_bits_ = layout.lexical_ptr_bits;
    begin(function, layout.storage, layout.bindings, layout.frame, lexical_span_layouts_.frame(layout.method));
    frame_ = &layout.frame;
    current_group_entry_ = call.here_group ? &here_entries_.at(*method.instance) : nullptr;
    result_mode_ = layout.result.mode;
    if (call.aggregate_destination) aggregate_body_result_ = &*layout.result.type;
    if (call.fitted_destination) fitted_return_destination_ = function->getArg(call.result_index());
    if (call.view_destination) view_return_destination_ = function->getArg(call.result_index());
    if (layout.inspects_return || layout.exposes_return_to_here) inspected_result_ = &layout.result;
    reads_supplier_return_ = layout.inspects_supplier_return;
    if (layout.exposes_return_to_here) {
      supplier_return_ = slot(supplier_return_layout_, "supplier.return");
      b_.CreateStore(llvm::Constant::getNullValue(supplier_return_layout_), supplier_return_);
    }
    if (layout.result.owns_region() || call.exception_result) {
      completion_.result_owner = slot(b_.getPtrTy(), "return.owner");
      b_.CreateStore(null_pointer(), completion_.result_owner);
    }
    for (size_t i = 0; i < call.allocation_owners.size(); ++i)
      allocation_capabilities_[call.allocation_owners[i]] = function->getArg(call.allocation_owners_begin() + i);
    case_scan_request_ = method.source->case_scan_scope ? slot(b_.getInt1Ty(), "case.scan.requested") : nullptr;
    if (case_scan_request_) b_.CreateStore(b_.getFalse(), case_scan_request_);
    for (size_t i = 0; i < call.here_count(); ++i) here_arguments_.push_back(function->getArg(call.here_index() + i));
    if (call.here_group) here_destination_ = function->getArg(call.here_index() + call.here_count());
    if (delayed) {
      auto *incoming = function->getArg(call.parameter_count());
      observed_return_ = ReturnObservation{b_.CreateExtractValue(incoming, 0), b_.CreateExtractValue(incoming, 1),
                                           b_.CreateExtractValue(incoming, 2)};
    }
    checked_ = {&layout.operations, &layout.exception_comparison_contexts};
    for (const auto &[input, pattern] : layout.frame.slice_inputs) {
      auto *ready = block("method.slice.ready");
      auto *outside_domain = block("method.slice.outside.domain");
      const auto &type = layout.storage.at(layout.frame.inputs[input].place).type;
      test_slice_pattern(pattern, type, arguments_[input], ready, outside_domain);
      b_.SetInsertPoint(outside_domain);
      b_.CreateUnreachable();
      b_.SetInsertPoint(ready);
    }
    call_scope(method, layout);
    control_ = nullptr;
    b_.SetInsertPoint(finish_);
    for (const auto &[holder, region] : std::ranges::reverse_view(owning_parameters_))
      release_result_owner(take_pointer(b_, holder), region);
    auto *value = load(completion_.value);
    if (call.fitted_destination) {
      auto *returned = b_.CreateICmpEQ(load(completion_.kind), b_.getInt8(1));
      auto *present = b_.CreateIsNotNull(view_address(value));
      value = pack(b_.CreateAnd(returned, present), Type::boolean);
    }
    if (call.native_borrow_destination) {
      auto *native = b_.getTrue();
      auto *ready = b_.CreateAnd(native, b_.CreateICmpEQ(load(completion_.kind), b_.getInt8(1)));
      auto *unpublished_value = b_.CreateSelect(native, empty_scalar(), value);
      auto *publish = block("native.return.publish"), *done = block("native.return.complete");
      auto *unpublished = b_.GetInsertBlock();
      b_.CreateCondBr(ready, publish, done);
      b_.SetInsertPoint(publish);
      auto *destination = function->getArg(call.native_result_index());
      b_.CreateStore(b_.CreateLoad(native_handle_pair(), view_address(value)), destination);
      auto *result = b_.CreateInsertValue(value, b_.CreatePtrToInt(destination, b_.getInt64Ty()), 0);
      b_.CreateBr(done);
      b_.SetInsertPoint(done);
      auto *delivered = b_.CreatePHI(scalar_, 2);
      delivered->addIncoming(unpublished_value, unpublished);
      delivered->addIncoming(result, publish);
      value = delivered;
    }
    if (call.callable_destination) b_.CreateStore(value, function->getArg(call.result_index()));
    if (call.aggregate_destination) {
      auto *ready = block("aggregate.return.publish"), *done = block("aggregate.return.complete");
      b_.CreateCondBr(b_.CreateICmpEQ(load(completion_.kind), b_.getInt8(1)), ready, done);
      b_.SetInsertPoint(ready);
      b_.CreateCall(bits_transfer(*layout.result.type), {function->getArg(call.result_index()), view_address(value)});
      b_.CreateBr(done);
      b_.SetInsertPoint(done);
      value = empty_scalar();
    }
    if (completion_.result_owner) {
      auto *owner = take_pointer(b_, completion_.result_owner);
      auto *normal = b_.CreateICmpEQ(load(completion_.kind), b_.getInt8(1));
      auto *selected = b_.CreateSelect(normal, owner, null_pointer());
      if (call.exception_result) b_.CreateStore(selected, function->getArg(call.exception_result_index()));
      else value = b_.CreateInsertValue(value, b_.CreatePtrToInt(selected, b_.getInt64Ty()), 0);
      release_result_owner(b_.CreateSelect(normal, null_pointer(), owner));
    }
    auto *result = outcome(value, load(completion_.category), load(completion_.site), load(completion_.fatal),
        load(completion_.requested), load(completion_.available), load(completion_.cause),
        protected_outcomes_ ? load(completion_.transfer) : nullptr, owned_failures_ ? load(completion_.failure_owner) : nullptr,
        case_scan_request_ ? b_.CreateAnd(load(case_scan_request_), b_.CreateICmpEQ(load(completion_.kind), b_.getInt8(0))) : nullptr,
        owned_failures_ ? load(completion_.failure_object) : nullptr,
        completion_.bounds ? load(completion_.bounds) : nullptr);
    if (delayed) {
      result = b_.CreateInsertValue(llvm::UndefValue::get(delayed_defer_result_), result, 0);
      result = b_.CreateInsertValue(result, b_.CreateICmpEQ(load(completion_.kind), b_.getInt8(1)), 1);
    }
    b_.CreateRet(result);
    case_scan_request_ = nullptr;
  }
  void emit_sites() {
    function_ = llvm::Function::Create(llvm::FunctionType::get(b_.getPtrTy(), {b_.getInt64Ty()}, false),
        llvm::GlobalValue::ExternalLinkage, "cod_lang_exception_site", module_);
    b_.SetInsertPoint(block("entry"));
    auto *unknown = block("unknown");
    auto *select = b_.CreateSwitch(function_->getArg(0), unknown, sites_.size());
    for (size_t i = 0; i < sites_.size(); ++i) {
      auto *known = block("site"); select->addCase(integer(i + 1), known); b_.SetInsertPoint(known);
      b_.CreateRet(b_.CreateGlobalString(location_text(sites_[i].location)));
    }
    b_.SetInsertPoint(unknown); b_.CreateRet(null_pointer());

    if (!named_exception_site_) return;
    function_ = named_exception_site_;
    b_.SetInsertPoint(block("entry"));
    auto *unnamed = block("unnamed");
    auto *selected_site = b_.CreateSwitch(function_->getArg(1), unnamed);
    for (size_t i = 0; i < sites_.size(); ++i) {
      const auto &nominal = sites_[i].nominal;
      if (!nominal) continue;
      auto *named = block("named");
      selected_site->addCase(integer(i + 1), named);
      b_.SetInsertPoint(named);
      auto *matches = b_.CreateICmpEQ(function_->getArg(0), integer(nominal->category));
      auto *display = b_.CreateGlobalString(program_->exception_display_name(nominal->category, nominal->spelling));
      b_.CreateRet(b_.CreateSelect(matches, display, null_pointer()));
    }
    b_.SetInsertPoint(unnamed); b_.CreateRet(null_pointer());
  }
  void emit_uncaught_failure() {
    auto *category = load(completion_.category);
    auto *where = load(completion_.site);
    if (completion_.bounds) {
      auto *details = load(completion_.bounds);
      auto *format = b_.CreateExtractValue(details, 2);
      const auto identity = exception_id(ExceptionCategory::index_out_of_bounds);
      auto *is_range = b_.CreateAnd(b_.CreateICmpEQ(category, integer(identity)),
          b_.CreateIsNotNull(b_.CreateAnd(format, integer(COD_LANG_BOUNDS_RANGE))));
      auto *range = block("uncaught.bounds.range");
      auto *ordinary = block("uncaught.ordinary");
      b_.CreateCondBr(is_range, range, ordinary);
      b_.SetInsertPoint(range);
      clear_failure_owner();
      if (!named_exception_site_) {
        auto *type = llvm::FunctionType::get(b_.getPtrTy(), {b_.getInt64Ty(), b_.getInt64Ty()}, false);
        named_exception_site_ = llvm::Function::Create(type, llvm::GlobalValue::InternalLinkage,
                                                       "cod.exception.named_site", module_);
      }
      auto *name = b_.CreateCall(named_exception_site_, {category, where});
      auto *word = b_.getInt64Ty();
      b_.CreateCall(runtime("cod_lang_uncaught_index_range", b_.getVoidTy(), {b_.getPtrTy(), word, word, word, word, word, word}),
          {name, where, load(completion_.requested), load(completion_.available), b_.CreateExtractValue(details, 0),
           b_.CreateExtractValue(details, 1), format});
      b_.CreateUnreachable();
      b_.SetInsertPoint(ordinary);
    }
    if (owned_failures_) {
      clear_failure_owner();
      auto *intrinsic = block("uncaught.intrinsic");
      const auto first_nominal = exception_categories.size();
      auto *select = b_.CreateSwitch(category, intrinsic, program_->exception_types.size() - first_nominal);
      auto report = runtime("cod_lang_uncaught_nominal", b_.getVoidTy(), {b_.getPtrTy(), b_.getInt64Ty()});
      if (!named_exception_site_ && (transparent_wrappers_ || first_nominal < program_->exception_types.size())) {
        auto *type = llvm::FunctionType::get(b_.getPtrTy(), {b_.getInt64Ty(), b_.getInt64Ty()}, false);
        named_exception_site_ = llvm::Function::Create(type, llvm::GlobalValue::InternalLinkage,
                                                       "cod.exception.named_site", module_);
      }
      for (size_t i = first_nominal; i < program_->exception_types.size(); ++i) {
        auto *nominal = block("uncaught.nominal");
        select->addCase(integer(i), nominal);
        b_.SetInsertPoint(nominal);
        auto *used_name = b_.CreateCall(named_exception_site_, {category, where});
        auto *canonical = b_.CreateGlobalString(program_->exception_display_name(i));
        auto *name = b_.CreateSelect(b_.CreateIsNotNull(used_name), used_name, canonical);
        b_.CreateCall(report, {name, where});
        b_.CreateUnreachable();
      }
      b_.SetInsertPoint(intrinsic);
      if (transparent_wrappers_) {
        // Explicit wrappers carry the written type name at their construction
        // site. An automatic wrapper uses the intrinsic diagnostic.
        auto *used_name = b_.CreateCall(named_exception_site_, {category, where});
        auto *named = block("uncaught.named"), *unnamed = block("uncaught.unnamed");
        b_.CreateCondBr(b_.CreateIsNotNull(used_name), named, unnamed);
        b_.SetInsertPoint(named);
        b_.CreateCall(report, {used_name, where});
        b_.CreateUnreachable();
        b_.SetInsertPoint(unnamed);
      }
    }
    b_.CreateCall(runtime("cod_lang_uncaught", b_.getVoidTy(), std::vector<llvm::Type *>(5, b_.getInt64Ty())),
        {category, where, load(completion_.requested), load(completion_.available), load(completion_.cause)});
    b_.CreateUnreachable();
  }
  llvm::BasicBlock *emit_exit_diagnostics(const std::string &recovered) {
    auto *fatal = block("fatal"), *exception = block("exception"), *normal = block(recovered);
    b_.CreateCondBr(b_.CreateICmpNE(load(completion_.fatal), null_pointer()), fatal, exception);
    b_.SetInsertPoint(fatal);
    clear_failure_owner();
    b_.CreateCall(runtime("cod_lang_fail", b_.getVoidTy(), {b_.getPtrTy()}), {load(completion_.fatal)});
    b_.CreateUnreachable();
    b_.SetInsertPoint(exception);
    auto *uncaught = block("uncaught");
    b_.CreateCondBr(b_.CreateICmpNE(load(completion_.category), integer(0)), uncaught, normal);
    b_.SetInsertPoint(uncaught);
    emit_uncaught_failure();
    return normal;
  }
  void emit_host_command(const CheckedProgram::HostCommand &command, llvm::GlobalVariable *active) {
    auto *main = llvm::Function::Create(llvm::FunctionType::get(b_.getInt32Ty(), {b_.getInt32Ty(), b_.getPtrTy()}, false),
        llvm::GlobalValue::ExternalLinkage, "main", module_);
    begin(main, {}, {}, {});
    auto *prepared = b_.CreateAlloca(b_.getPtrTy(), nullptr, "host.arguments");
    auto *ready = block("command"), *failed = block("failed");
    cod_llvm_prepare_host_arguments(&resources_.handles, llvm::wrap(main), llvm::wrap(prepared),
        llvm::wrap(ready), llvm::wrap(failed));
    b_.SetInsertPoint(failed);
    b_.CreateRet(b_.getInt32(70));

    b_.SetInsertPoint(ready);
    auto *arguments = b_.CreateLoad(b_.getPtrTy(), prepared);
    b_.CreateStore(arguments, host_argument_owner());
    b_.CreateStore(b_.getTrue(), active);
    auto *outcome = b_.CreateCall(methods_.at(command.method));
    b_.CreateStore(null_pointer(), host_argument_owner());
    cod_llvm_release_host_owner(&resources_.handles, llvm::wrap(arguments));
    auto *completed = block("command.completed");
    b_.CreateCondBr(abrupt_outcome(outcome), finish_, completed);
    b_.SetInsertPoint(finish_);
    save_abrupt(outcome);
    if (protected_outcomes_) discard_transfer(load(completion_.transfer), null_pointer());
    b_.SetInsertPoint(emit_exit_diagnostics("command.escaped.transfer"));
    b_.CreateCall(runtime("cod_lang_fail", b_.getVoidTy(), {b_.getPtrTy()}),
        {b_.CreateGlobalString("protected completion escaped its supplying call")});
    b_.CreateUnreachable();
    b_.SetInsertPoint(completed);
    b_.CreateStore(b_.getFalse(), active);
    b_.CreateCall(runtime("cod_lang_exception_finish", b_.getVoidTy(), {}));
    b_.CreateRet(b_.getInt32(0));
  }

  llvm::Type *c_scalar_type(const Type &type) {
    return type == Type::boolean ? b_.getInt8Ty() : native_type(type);
  }
  void emit_native_entry(const CheckedNativeEntry &entry, llvm::GlobalVariable *active) {
    const auto &method = program_->methods.at(entry.method);
    const auto &form = *method.source;
    const bool returns_value = entry.result != Type::void_type;
    std::vector<llvm::Type *> types;
    for (const auto &input : entry.inputs)
      types.push_back(input.owner ? b_.getPtrTy() : c_scalar_type(input.type));
    types.insert(types.end(), form.owner_parameters.size() + returns_value, b_.getPtrTy());
    auto *bridge = llvm::Function::Create(llvm::FunctionType::get(b_.getVoidTy(), types, false),
        llvm::GlobalValue::ExternalLinkage, native_entry_body_name(form), module_);
    for (size_t i = 0; i < entry.inputs.size(); ++i)
      if (types[i]->isIntegerTy(8))
        bridge->addParamAttr(i, native_byte_extension(entry.inputs[i].type));
    begin(bridge, {}, {}, {});
    auto *nested = b_.CreateLoad(b_.getInt1Ty(), active);
    b_.CreateStore(b_.getTrue(), active);
    std::vector<llvm::Value *> arguments;
    for (size_t i = 0; i < entry.inputs.size(); ++i) {
      const auto &input = entry.inputs[i];
      auto *supplied = bridge->getArg(i);
      if (input.owner) {
        auto *view = b_.CreateInsertValue(empty_scalar(), b_.CreatePtrToInt(supplied, b_.getInt64Ty()), 0);
        arguments.push_back(b_.CreateInsertValue(view, b_.getInt32(tag(method.parameters[i])), 1));
      }
      else arguments.push_back(pack(supplied, input.type));
    }
    for (const auto &[owner, input] : input_frame(entry.method).owners) {
      const auto role = null_target - 1 - owner;
      arguments.push_back(bridge->getArg(entry.inputs.size() + role));
    }
    auto *outcome = b_.CreateCall(methods_.at(entry.method), arguments);
    auto *completed = block("entry.completed");
    b_.CreateCondBr(abrupt_outcome(outcome), finish_, completed);
    b_.SetInsertPoint(finish_);
    save_abrupt(outcome);
    if (protected_outcomes_) discard_transfer(load(completion_.transfer), null_pointer());
    b_.SetInsertPoint(emit_exit_diagnostics("entry.escaped.transfer"));
    b_.CreateCall(runtime("cod_lang_fail", b_.getVoidTy(), {b_.getPtrTy()}),
        {b_.CreateGlobalString("protected completion escaped its supplying call")});
    b_.CreateUnreachable();
    b_.SetInsertPoint(completed);
    if (returns_value) {
      auto *result = unpack(b_.CreateExtractValue(outcome, 0), entry.result);
      if (entry.result == Type::boolean) result = b_.CreateZExt(result, b_.getInt8Ty());
      b_.CreateStore(result, bridge->getArg(types.size() - 1));
    }
    auto *release = block("entry.release.causes"), *returned = block("entry.return");
    b_.CreateStore(nested, active);
    b_.CreateCondBr(nested, returned, release);
    b_.SetInsertPoint(release);
    b_.CreateCall(runtime("cod_lang_exception_finish", b_.getVoidTy(), {}));
    b_.CreateBr(returned);
    b_.SetInsertPoint(returned);
    b_.CreateRetVoid();
  }
public:
  std::pair<std::string, std::string> emit(const CheckedProgram &program, bool emit_text, bool emit_bitcode) {
    program_ = &program;
    const auto allocates_lexically = [](const auto &operations) {
      return std::ranges::any_of(operations, [](const auto &operation) {
        const auto &fact = operation.second;
        using Allocator = CheckedOperation::OwnerAllocator;
        const auto lexical = [](const auto &allocator) { return allocator.kind == Allocator::lexical; };
        const auto supplied_lexical = [&](const auto &argument) {
          const auto *supplied = std::get_if<CheckedOperation::SuppliedHere>(&argument);
          return supplied && std::ranges::any_of(supplied->allocators, lexical);
        };
        return (fact.text_allocation && !fact.regional_storage) || fact.here_materialization_owner ||
            (fact.extent_allocator && fact.extent_allocator->kind == Allocator::lexical) ||
            (fact.lexical_row_allocator && fact.lexical_row_allocator->kind == Allocator::lexical) ||
            (fact.delayed_supplier_defer && std::ranges::any_of(fact.delayed_supplier_defer->allocators, lexical)) ||
            std::ranges::any_of(fact.here_arguments, supplied_lexical);
      });
    };
    owns_lexical_allocations_ = std::ranges::any_of(program.instances, [&](const auto &instance) {
      return allocates_lexically(instance.operations);
    });
    protected_outcomes_ = std::ranges::any_of(program.methods, [](const auto &method) { return method.here_group && method.instance.has_value(); });
    transparent_wrappers_ = std::ranges::any_of(program.instances, [](const auto &instance) {
      return std::ranges::any_of(instance.operations, [](const auto &operation) {
        using Kind = Expression::Kind;
        const auto kind = operation.first->kind;
        const auto &type = operation.second.operand_type;
        return kind == Kind::rethrow || ((kind == Kind::make_exception || kind == Kind::raise) &&
            type.kind == Type::exception && standard_wrapper(type.identity));
      });
    });
    owned_failures_ = transparent_wrappers_ || program.exception_types.size() > exception_categories.size() ||
        std::ranges::any_of(program.instances, [](const auto &instance) {
          return instance.has_deferred_actions || instance.receives_group_defers || instance.result.owns_exception() ||
              std::ranges::any_of(instance.frame.inputs, [](const auto &input) {
                return input.mode == ArgumentMode::owning_exception;
              }) || std::ranges::any_of(instance.operations, [](const auto &operation) {
                return operation.first->kind == Expression::Kind::exception_binding;
              });
        });
    case_scope_outcomes_ = std::ranges::any_of(program.methods, [](const auto &method) {
      return method.source->case_scan_scope && method.instance.has_value();
    });
    if (protected_outcomes_ || owned_failures_ || case_scope_outcomes_ || program.range_failures) {
      std::vector<llvm::Type *> fields(outcome_->element_begin(), outcome_->element_end());
      if (protected_outcomes_) fields.push_back(b_.getPtrTy());
      if (owned_failures_) fields.push_back(exception_location_);
      if (case_scope_outcomes_) fields.push_back(b_.getInt1Ty());
      if (program.range_failures) fields.push_back(bounds_range_);
      outcome_->setBody(fields);
    }
    if (program.range_failures) {
      std::vector<llvm::Type *> fields(6, b_.getInt64Ty());
      fields.push_back(bounds_range_);
      exception_ = llvm::StructType::get(context_, fields);
    }
    std::vector<llvm::Type *> fields{b_.getInt64Ty(), b_.getInt32Ty()};
    if (program.exception_values || std::ranges::any_of(program.instances, [](const auto &instance) {
          return std::ranges::any_of(instance.storage, [](const auto &place) { return place.type.kind == Type::exception; });
        })) fields.push_back(exception_);
    scalar_->setBody(fields);
    if (std::ranges::any_of(program.instances, [](const auto &instance) {
          return instance.receives_delayed_group_defers || instance.receives_group_defer_handlers;
        })) {
      delayed_defer_observation_ = llvm::StructType::get(context_, {b_.getInt1Ty(), b_.getInt1Ty(), scalar_});
      delayed_defer_result_ = llvm::StructType::get(context_, {outcome_, b_.getInt1Ty()});
    }
    std::vector<bool> emitted_methods(program.methods.size());
    std::vector<size_t> pending_methods;
    const auto retain_method = [&](size_t id) {
      if (emitted_methods[id]) return;
      emitted_methods[id] = true;
      pending_methods.push_back(id);
    };
    // Scoped profiles can be created by provisional or restricted proofs.
    // Emit them when the final operations need their executable body.
    for (size_t i = 0; i < program.methods.size(); ++i)
      if (!program.methods[i].scope_inputs &&
          !program.methods[i].has_higher_order_here() && program.methods[i].instance)
        retain_method(i);
    for (const auto &entry : program.native_entries) retain_method(entry.method);
    std::set<size_t> used_symbols;
    std::set<size_t> here_instances;
    std::set<std::pair<Type::Kind, size_t>> protected_aggregates;
    bool protected_native = false, protected_owner = false;
    const auto collect_operations = [&](const auto &operations) {
      for (const auto &[expr, operation] : operations) {
        if (operation.here_exit) {
          if (operation.owns_exception_result ||
              (operation.operand_type.kind == Type::region && operation.operand_type.owned)) protected_owner = true;
          else if (operation.operand_type.kind == Type::native_handle) protected_native = true;
          else if (!operation.borrowed_result && inline_aggregate_type(operation.operand_type))
            protected_aggregates.emplace(operation.operand_type.kind, operation.operand_type.identity);
        }
        if (operation.callee) retain_method(program.instances[*operation.callee].method);
        if (operation.function_value_entry) retain_method(program.instances.at(*operation.function_value_entry).method);
        if (operation.delayed_supplier_defer) retain_method(program.instances[operation.delayed_supplier_defer->instance].method);
        if (operation.installs_handler) {
          const auto &plan = program.handler_plans.at(*operation.installs_handler);
          if (plan.target.kind == ScopedHandlerTarget::frame)
            retain_method(program.instances.at(plan.target.id).method);
          if (operation.publishes_effect) {
            used_symbols.insert(plan.replay.begin(), plan.replay.end());
            for (const auto &[symbol, conditions] : plan.conditional_replay) {
              used_symbols.insert(symbol);
              for (const auto &term : conditions)
                for (const auto test : term) used_symbols.insert(test.symbol);
            }
          }
        }
        if (operation.invokes_handler)
          for (const auto &arm : operation.invokes_handler->arms)
            retain_method(program.instances.at(arm.callee).method);
        for (const auto &input : operation.here_arguments)
          if (const auto *literal = std::get_if<CheckedOperation::SuppliedHere>(&input)) {
            here_instances.insert(literal->instance);
            retain_method(program.instances[literal->instance].method);
          }
        const bool installation = expr->kind == Expression::Kind::effect || expr->kind == Expression::Kind::procedure_effect;
        if (operation.symbol && (expr->kind == Expression::Kind::symbol || (installation && operation.publishes_effect) ||
            operation.invokes_handler))
          used_symbols.insert(*operation.symbol);
        if (operation.symbol && installation && operation.publishes_effect && operation.type != Type::never)
          if (const auto owner = program.symbols[*operation.symbol].reference_region) used_symbols.insert(*owner);
      }
    };
    for (size_t i = 0; i < pending_methods.size(); ++i) {
      const auto &method = program.methods[pending_methods[i]];
      collect_operations(program.instances.at(method.instance.value()).operations);
    }
    for (size_t i = 0; i < program.symbols.size(); ++i) {
      const auto &symbol = program.symbols[i];
      llvm::GlobalVariable *slot = nullptr;
      if (used_symbols.contains(i) && symbol.type) {
        llvm::Type *layout = scalar_;
        if (symbol.scoped_procedure() || symbol.region_resource()) layout = b_.getPtrTy();
        else if (symbol.reference) layout = reference_effect_layout();
        slot = new llvm::GlobalVariable(module_, layout, false, llvm::GlobalValue::InternalLinkage,
            llvm::Constant::getNullValue(layout), "cod.symbol." + std::to_string(i));
        slot->setThreadLocalMode(llvm::GlobalVariable::GeneralDynamicTLSModel);
      }
      symbols_.push_back(slot);
    }
    for (const auto &instance : program.instances)
      if (!instance.complete) throw std::logic_error("incomplete checking obligation reached native emission");
    const llvm::Triple triple(llvm::sys::getDefaultTargetTriple());
    clang::DiagnosticOptions diagnostic_options;
    clang::IgnoringDiagConsumer consumer;
    clang::DiagnosticsEngine diagnostics(llvm::makeIntrusiveRefCnt<clang::DiagnosticIDs>(), diagnostic_options, &consumer, false);
    clang::TargetOptions options; options.Triple = triple.str();
    std::unique_ptr<clang::TargetInfo> target(clang::TargetInfo::CreateTargetInfo(diagnostics, options));
    if (!target) throw std::runtime_error("cannot obtain the native target data layout");
    module_.setTargetTriple(triple); module_.setDataLayout(target->getDataLayoutString());
    if (triple.isOSLinux()) lexical_span_layouts_.prepare(program);
    if (protected_outcomes_) {
      std::vector<llvm::Type *> transfer_fields{b_.getInt8Ty(), outcome_};
      if (std::ranges::any_of(program.instances, &CheckedInstance::exposes_return_to_here)) {
        supplier_return_layout_ = llvm::StructType::get(context_, {b_.getInt1Ty(), b_.getInt1Ty(), scalar_, b_.getPtrTy()});
        // Each pending supplier return links into its own activation. The
        // backlink permits retirement when cleanup replaces an older transfer.
        transfer_fields.resize(transfer_active_next + 1, b_.getPtrTy());
      }
      if (std::ranges::any_of(program.instances, &CheckedInstance::receives_group_defers)) {
        transfer_defer_destination_ = transfer_fields.size();
        transfer_fields.push_back(b_.getPtrTy());
        group_defer_destination_ = llvm::StructType::get(context_, {b_.getPtrTy(), b_.getInt1Ty()});
      }
      if (protected_owner) {
        transfer_result_ = transfer_fields.size();
        transfer_fields.push_back(b_.getPtrTy());
        transfer_fields.push_back(b_.getInt1Ty());
      }
      if (protected_native || !protected_aggregates.empty()) {
        // All occurrences use the same move operation even in forwarding
        // frames. Reserve aligned backing only in modules emitting such exits.
        const auto &data = module_.getDataLayout();
        uint64_t extent = 0;
        llvm::Type *aligned = nullptr;
        const auto include = [&](llvm::Type *layout) {
          extent = std::max(extent, data.getTypeAllocSize(layout).getFixedValue());
          if (!aligned || data.getABITypeAlign(layout) > data.getABITypeAlign(aligned)) aligned = layout;
        };
        for (const auto &[kind, id] : protected_aggregates) include(inline_layout(Type{kind, {}, id}));
        if (protected_native) include(native_handle_pair());
        transfer_bits_ = transfer_fields.size();
        transfer_fields.push_back(llvm::StructType::get(context_, {
            llvm::ArrayType::get(aligned, 0), llvm::ArrayType::get(b_.getInt8Ty(), extent)}));
      }
      here_transfer_->setBody(transfer_fields);
    }
    call_layouts_.resize(program.methods.size());
    std::map<size_t, std::set<size_t>> here_allocation_owners;
    for (size_t i = 0; i < program.methods.size(); ++i) {
      if (!emitted_methods[i]) continue;
      const auto &method = program.methods[i];
      const auto &frame = input_frame(i);
      call_layouts_[i] = {frame.inputs.size(), frame.owners.size(),
          false, false, method.here.size(), method.here_group,
          method.here_inputs() - method.here.size()};
      auto &call = call_layouts_[i];
      std::set<size_t> allocation_owners;
      {
        const auto &instance = program.instances.at(method.instance.value());
        const auto &result = instance.result;
        if (!instance.allocator_roles)
          implementation_gap(method.source->at, "emission without completed allocator requirements");
        const auto &required = *instance.allocator_roles;
        allocation_owners.insert(required.begin(), required.end());
        call.callable_destination |= !result.borrowed() && result.type->kind == Type::procedure;
        call.aggregate_destination = result.aggregate_value();
        call.view_destination = result.lexical_record();
        call.fitted_destination = result.fitted_extent();
        call.native_borrow_destination |= result.native_borrow();
        call.exception_result |= result.owns_exception();
      }
      if (!method.here.empty() && !method.scope_inputs) {
        auto &owners = here_allocation_owners[method.definition];
        owners.insert(allocation_owners.begin(), allocation_owners.end());
      } else call.allocation_owners.assign(allocation_owners.begin(), allocation_owners.end());
    }
    methods_.resize(program.methods.size());
    for (size_t i = 0; i < program.methods.size(); ++i) {
      if (!emitted_methods[i]) continue;
      const auto &method = program.methods[i];
      auto &layout = call_layouts_[i];
      // An observed supplier return can select either profile at the same call site.
      if (!method.here.empty() && !method.scope_inputs) {
        const auto &owners = here_allocation_owners.at(method.definition);
        layout.allocation_owners.assign(owners.begin(), owners.end());
      }
      auto prefix = "cod.method." + std::to_string(method.definition) + "." + method.source->name;
      if (i != method.definition) {
        prefix += method.interpretation ? ".interpretation." : ".instance.";
        prefix += std::to_string(i);
      }
      if (!method.instance || !method.type_parameters.empty())
        throw std::logic_error("seed emission requires one concrete native frame per method");
      methods_[i] = declare(prefix + ".native", layout, method.delayed_defer);
    }
    for (const auto instance : here_instances) declare_here_entry(instance);
    for (size_t i = 0; i < program.methods.size(); ++i) {
      if (!emitted_methods[i]) continue;
      const auto &method = program.methods[i];
      body(methods_[i], method, program.instances.at(method.instance.value()));
    }
    // Nested crossings share the supplying execution's exception history.
    auto *active = new llvm::GlobalVariable(module_, b_.getInt1Ty(), false, llvm::GlobalValue::InternalLinkage,
        b_.getFalse(), "cod.native.entry.active");
    active->setThreadLocalMode(llvm::GlobalVariable::GeneralDynamicTLSModel);
    for (const auto &entry : program.native_entries) emit_native_entry(entry, active);
    if (program.host_command) emit_host_command(*program.host_command, active);
    emit_sites();
    emit_bits_transfers();
    std::string errors;
    llvm::raw_string_ostream diagnostics_out(errors);
    if (llvm::verifyModule(module_, &diagnostics_out)) throw std::logic_error("invalid emitted CoD module: " + errors);
    std::string text, bitcode;
    if (emit_text) { llvm::raw_string_ostream output(text); module_.print(output, nullptr); }
    if (emit_bitcode) { llvm::raw_string_ostream output(bitcode); llvm::WriteBitcodeToFile(module_, output); }
    return {std::move(text), std::move(bitcode)};
  }
  NativeProviderLayouts provider_row_layouts() {
    NativeProviderLayouts result;
    const auto &data = module_.getDataLayout();
    const auto measure = [&](llvm::StructType *row) {
      const auto *layout = data.getStructLayout(row);
      NativeRowLayout measured{data.getTypeAllocSize(row).getFixedValue(), data.getABITypeAlign(row).value(), {}};
      for (size_t i = 0; i < row->getNumElements(); ++i) measured.offsets.push_back(layout->getElementOffset(i));
      return measured;
    };
    const auto direct = [&](const Type &type) {
      const auto &element = type.kind == Type::array ? program_->arrays.at(type.identity).element : type;
      if (element.kind == Type::product && !result.direct.contains(element.identity))
        result.direct.emplace(element.identity, measure(product_layout(element.identity)));
    };
    const auto regional = [&](size_t record) {
      if (result.regional.contains(record)) return;
      result.regional.emplace(record, std::array{measure(regional_product_layout(record, true)),
                                                  measure(regional_product_layout(record, false))});
    };
    for (const auto &native : program_->native_operations) {
      if (native.has_here()) for (const auto &input : native.arrays()) direct(input.type);
      for (const auto &input : native.inputs) {
        if (input.graph_record) {
          regional(input.type.identity);
          for (const auto &field : program_->schemas.at(input.type.identity).fields)
            if (field.stores_target() && field.type.kind == Type::product) regional(field.type.identity);
        } else direct(input.type);
      }
    }
    return result;
  }
};

} // namespace cod::language
