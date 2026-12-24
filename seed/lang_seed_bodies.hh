//===--- lang_seed_bodies.hh - Extract executable seed bodies ---------===//
#pragma once

#include "lang_declarations.hh"
#include "lang_seed_exits.hh"
#include "runtime/cod_lang_deferred_layout.h"

#include <array>
#include <bit>
#include <numeric>
#include <ranges>
#include <variant>

namespace cod::language::seed {

class BodyExtraction;

// The backend receives the executable rows while their parsed revision is
// still owned by the result. Only the adapter can construct this result.
class ExecutableProgram {
  friend class BodyExtraction;
  SourceProgram source_;
  CheckedProgram program_;

  ExecutableProgram(SourceProgram source, CheckedProgram program)
      : source_(std::move(source)), program_(std::move(program)) {}

public:
  const CheckedProgram &program() const { return program_; }
  const SourceProgram &source() const { return source_; }
};

// Completion reads only these extracted facts. It has no body or frame visitor.
struct BodyDependencies {
  using Role = std::pair<size_t, size_t>;
  using Bindings = std::set<size_t>;
  struct Requirements {
    std::set<size_t> allocations;
    Bindings replay;
    const Location *unbound_replay = nullptr;
    ConditionalReplay conditional_replay = {};
  };
  struct DrainSite {
    size_t owner;
    const Expression *registration;
  };
  struct ReplayInput {
    Bindings supplied;
    std::map<size_t, size_t> local = {};
    const Location *at = nullptr;
    bool opaque = false;
    // An absent local plan denotes inheritance only in a complete context.
    bool complete_selectors = false;
    Bindings unknown_selectors = {};
    CallCompletions::Guard guard = 0;
    std::optional<DrainSite> drain = {};
    Bindings unresolved_supplies = {};
  };
  struct ReplayEdge {
    size_t caller;
    ReplayInput input;
    std::optional<ReplaySelector> selector = {};
  };
  std::vector<Bindings> selector_writes;

  std::vector<Requirements> direct;
  std::map<Role, std::vector<Role>> allocating_callers;
  std::vector<std::vector<ReplayEdge>> replay_callers;
  std::map<size_t, size_t> family_nodes;

  // A term keeps its first-test order so a dependent selector is never read
  // before the leading selector that makes it relevant.
  static bool add_test(ReplayCondition &term, ReplaySelector test) {
    const auto prior = std::ranges::find(term, test.symbol, &ReplaySelector::symbol);
    if (prior != term.end()) return prior->plan == test.plan;
    term.push_back(test);
    return true;
  }

  void complete_replay(std::vector<Requirements> &result) const {
    struct Use {
      size_t node, symbol;
      ReplayCondition term;
      const Location *at;
    };
    std::vector<Use> pending;
    std::map<std::pair<size_t, size_t>, const Location *> unresolved;
    for (size_t node = 0; node < replay_callers.size(); ++node)
      for (const auto symbol : direct[node].replay) pending.push_back({node, symbol, {}, nullptr});
    for (size_t next = 0; next < pending.size(); ++next) {
      // New facts may grow pending while applying these frozen edges.
      const auto use = pending[next];
      if (!use.term.empty() && result[use.node].replay.contains(use.symbol)) continue;
      for (const auto &edge : replay_callers[use.node]) {
        const auto &input = edge.input;
        auto &out = result[edge.caller];
        if (input.supplied.contains(use.symbol) || out.replay.contains(use.symbol)) continue;

        ReplayCondition term;
        if (edge.selector) term.push_back(*edge.selector);
        bool possible = true;
        bool unknown = input.unresolved_supplies.contains(use.symbol);
        for (const auto test : use.term) {
          if (const auto local = input.local.find(test.symbol); local != input.local.end()) {
            if (local->second != test.plan) {
              possible = false;
              break;
            }
          } else if (input.opaque || input.unknown_selectors.contains(test.symbol) ||
                     (!input.complete_selectors && selector_writes[edge.caller].contains(test.symbol))) {
            unknown = true;
          } else if (!add_test(term, test)) {
            possible = false;
            break;
          }
        }
        if (!possible) continue;
        const auto at = input.at ? input.at : use.at;
        if (unknown) {
          unresolved.try_emplace({edge.caller, use.symbol}, at);
          continue;
        }
        if (term.empty()) {
          out.replay.insert(use.symbol);
          out.conditional_replay.erase(use.symbol);
        } else if (!out.conditional_replay[use.symbol].insert(term).second) {
          continue;
        }
        pending.push_back({edge.caller, use.symbol, std::move(term), at});
      }
    }

    for (const auto &[key, at] : unresolved) {
      const auto [node, symbol] = key;
      auto &row = result[node];
      if (!row.replay.contains(symbol) && !row.unbound_replay) row.unbound_replay = at;
    }
    std::vector<size_t> open;
    for (size_t body = 0; body < replay_callers.size(); ++body)
      if (result[body].unbound_replay) open.push_back(body);
    for (size_t next = 0; next < open.size(); ++next)
      for (const auto &edge : replay_callers[open[next]])
        if (!result[edge.caller].unbound_replay) {
          result[edge.caller].unbound_replay = result[open[next]].unbound_replay;
          open.push_back(edge.caller);
        }
  }

  std::vector<Requirements> complete() const {
    auto result = direct;
    std::vector<Role> roles;
    for (size_t body = 0; body < direct.size(); ++body)
      for (const auto role : direct[body].allocations) roles.emplace_back(body, role);
    for (size_t next = 0; next < roles.size(); ++next) {
      const auto callers = allocating_callers.find(roles[next]);
      if (callers == allocating_callers.end()) continue;
      for (const auto &[body, role] : callers->second)
        if (result[body].allocations.insert(role).second) roles.emplace_back(body, role);
    }

    // Replay follows even edges that supply an allocator locally.
    complete_replay(result);
    return result;
  }
};

// Invocation environments are relative to the receiver's entry. Composition
// happens on frozen descriptor uses, with no access to the body visitor.
struct HereReplay {
  using Slot = std::pair<size_t, size_t>;
  using Input = BodyDependencies::ReplayInput;
  struct Environment {
    BodyDependencies::Bindings supplied;
    std::map<size_t, size_t> local;
    BodyDependencies::Bindings unknown_selectors;
    bool opaque = false;
    BodyDependencies::Bindings unresolved_supplies = {};
    auto operator<=>(const Environment &) const = default;

    Input input(const Location *at) const {
      return {supplied, local, at, opaque, true, unknown_selectors, 0, {}, unresolved_supplies};
    }
  };
  struct Forward {
    Slot source;
    Environment entry;
  };
  using Invocations = std::map<Slot, std::set<Environment>>;
  Invocations direct;
  std::map<Slot, std::vector<Forward>> forwarding;

  static Environment at_entry(const Input &input, const BodyDependencies::Bindings &writes) {
    if (input.opaque) return {{}, {}, {}, true};
    Environment result{input.supplied, input.local, input.unknown_selectors, false, input.unresolved_supplies};
    if (!input.complete_selectors)
      for (const auto symbol : writes)
        if (!input.local.contains(symbol)) result.unknown_selectors.insert(symbol);
    return result;
  }

  static Environment compose(Environment outer, const Environment &inner) {
    if (inner.opaque) return inner;
    if (outer.opaque) return outer;
    outer.supplied.insert(inner.supplied.begin(), inner.supplied.end());
    for (const auto symbol : inner.supplied) outer.unresolved_supplies.erase(symbol);
    for (const auto symbol : inner.unresolved_supplies)
      if (!outer.supplied.contains(symbol)) outer.unresolved_supplies.insert(symbol);
    for (const auto symbol : inner.unknown_selectors) {
      outer.local.erase(symbol);
      outer.unknown_selectors.insert(symbol);
    }
    for (const auto &[symbol, plan] : inner.local) {
      outer.unknown_selectors.erase(symbol);
      outer.local.insert_or_assign(symbol, plan);
    }
    return outer;
  }

  Invocations complete() {
    auto invocations = std::move(direct);
    // A forwarded use adds only a new environment for a slot. Recursive
    // forwarding reuses the same canonical bindings and installed plans.
    std::vector<std::pair<Slot, const Environment *>> pending;
    for (const auto &[slot, environments] : invocations)
      for (const auto &environment : environments) pending.emplace_back(slot, &environment);
    for (size_t next = 0; next < pending.size(); ++next) {
      const auto [slot, environment] = pending[next];
      const auto uses = forwarding.find(slot);
      if (uses == forwarding.end()) continue;
      for (const auto &use : uses->second) {
        const auto [row, added] = invocations[use.source].insert(compose(use.entry, *environment));
        if (added) pending.emplace_back(use.source, &*row);
      }
    }
    return invocations;
  }
};

class BodyExtraction {
  using Allocator = CheckedOperation::OwnerAllocator;
  using Declarations = ModuleBinder::ModuleDeclarations;
  using SymbolBindings = BodyDependencies::Bindings;
  using ReplayInput = BodyDependencies::ReplayInput;
  using ReplayInputs = std::vector<ReplayInput>;
  using CallExit = CallCompletions::Exit;

  struct ReplayCompletion {
    enum Kind { normal, loop_continue, loop_break, feedback, returned, supplier_return, supplier_break,
                thrown, deferred_input, fatal, open, supplier_open, called, supplier_called } kind;
    size_t category = 0;
    CallCompletions::Subject source = {};
    std::vector<size_t> prior_catches = {};
    std::optional<size_t> input = {};
    bool through_capture = false;
    auto operator<=>(const ReplayCompletion &) const = default;

    bool call_failure() const { return kind == called || kind == supplier_called; }
    CallExit call_failure_at(size_t category) const {
      return {kind == supplier_called ? CallExit::supplier_thrown : CallExit::thrown, category,
              source.kind == CallCompletions::Subject::call_exit ? input : std::nullopt, through_capture};
    }
    bool leaves_receiver() const {
      return kind == supplier_return || kind == supplier_break || kind == supplier_called || kind == supplier_open;
    }
  };

  struct ReplayRegistration {
    CallCompletions::Guard guard;
    std::map<size_t, CallCompletions::Guard> unresolved_supplies = {};
  };

  static constexpr size_t opaque_cleanup = null_target;
  struct CleanupAction {
    const Expression *site;
    size_t earlier;
  };
  struct CleanupAlternative {
    size_t history;
    CallCompletions::Guard reached;
  };
  using CleanupChoice = std::array<CleanupAlternative, 2>;
  struct CleanupRepeat {
    // The last iteration's selected history is relative to its own entry.
    // Preceding iterations either reached the exact count or any prefix.
    size_t earlier, partial, iteration;
    uint64_t count;
    bool prefix;
  };
  using CleanupStep = std::variant<CleanupAction, CleanupChoice, CleanupRepeat>;

  struct CaseDomain {
    std::set<std::uint64_t> present;
    bool nullable = false;

    bool empty() const { return present.empty() && !nullable; }
    auto operator<=>(const CaseDomain &) const = default;
  };

  struct CaseGuardInput {
    CaseDomain domain;
    const Expression *result_site;
    bool borrowed_subject;
    std::optional<bool> result = {};
    bool can_change_discriminator = false;
    bool operator==(const CaseGuardInput &) const = default;
  };

  struct ReplayPath {
    SymbolBindings supplied;
    std::map<size_t, size_t> local;
    std::vector<std::optional<size_t>> pins;
    std::vector<ReplayCompletion> suspended;
    std::vector<size_t> iteration_inputs;
    CallCompletions::Guard guard = 0;
    bool complete_selectors = true;
    std::map<const Expression *, ReplayRegistration> registered;
    size_t cleanup = 0;
    std::vector<CaseGuardInput> case_guards = {};
    const Location *widened_case = nullptr;

    std::optional<size_t> selected(size_t symbol) const {
      const auto found = local.find(symbol);
      return found == local.end() ? std::nullopt : std::optional{found->second};
    }
    ReplayInput input(const Location &at) const {
      return {supplied, local, &at, false, complete_selectors, {}, guard};
    }
  };
  using ReplayPaths = std::vector<ReplayPath>;

  using ReplayDepartures = std::map<ReplayCompletion, ReplayPaths>;

  struct BodylessDeferredReplay {
    struct Clause {
      size_t category;
      ReplayDepartures exits;
    };
    std::vector<Clause> clauses;
    std::optional<ReplayDepartures> finalizer;
  };

  struct ProtectedReplay {
    std::optional<ReplayDepartures> parent;
    ReplayDepartures arrivals, outgoing;
    ReplayPaths normal = std::vector<ReplayPath>{};
  };

  struct PendingCallInputs {
    std::vector<CheckedArgument> arguments;
    std::optional<std::vector<const Expression *>> sources;
    std::vector<size_t> order;
  };

  struct BoundCall {
    const Expression *site;
    size_t callee;
    std::map<size_t, Allocator> owners;
    bool installs_handler = false;
    std::unique_ptr<const PendingCallInputs> pending_inputs = {};
    const CheckedFamily *family = nullptr;
    std::optional<size_t> symbolic_family = {};
    ReplayInputs replay = {};
    std::optional<Type> result_destination = {};
    bool deferred_to_supplier = false;
    bool immediate_here = false;
  };
  struct ReplayCall {
    size_t callee;
    ReplayInputs replay;
  };
  struct BoundHereInvocation {
    size_t slot;
    ReplayInputs replay;
    const Expression *native_loan = nullptr;
  };
  struct ReplayFamilyUse {
    size_t family;
    ReplayInputs replay;
  };
  struct AmbientCurrentUse {
    const Location *at;
    size_t symbol;
    std::optional<size_t> local_plan;
    ReplayInput replay;
  };
  struct Local {
    size_t binding;
    std::optional<size_t> place;
    size_t owner;
    bool native_attachment_owner = false;
  };
  struct LocalProcedure { size_t definition; };
  struct ExpiredDeferredBinding {};
  using Binding = std::variant<Local, LocalProcedure, ExpiredDeferredBinding>;
  struct HereFormal {
    const CheckedHereContract *contract;
    std::vector<size_t> offer_owners;
    std::optional<size_t> result_owner;
    size_t slot;
  };
  struct Capture {
    const Expression *use;
    Local source;
    Parameter parameter;
    Local received;
  };
  enum class HereHandoff { ordinary, native };
  struct HereSupply {
    const Expression *call;
    size_t slot;
    bool explicit_reception;
    ResultContract break_result;
    std::optional<size_t> break_owner;
    CheckedMethod::ScopeInputs::HereReception reception;
    std::optional<size_t> result_owner;
    SymbolBindings supplier_supplies;
    std::optional<SymbolBindings> before_supplier_iteration;
    HereHandoff handoff;
    bool completes_relay_exits = false;
  };
  struct Outline {
    const Form *source;
    size_t supplier, module;
    std::map<std::string, Binding> visible;
    std::map<std::string, HereFormal> visible_here;
    // A handed producer-local role has no owner key in the supplying frame.
    std::vector<std::optional<size_t>> owners;
    std::vector<OwnerParameter> owner_parameters;
    std::vector<Capture> captures;
    std::vector<Parameter> parameters;
    std::optional<HereSupply> here;
    std::optional<size_t> handler;
    std::map<size_t, Allocator> allocators = {};
    std::optional<size_t> deferred_binding_limit = {};
    std::vector<CheckedLexicalHere> lexical_here = {};
    std::vector<size_t> here_sources = {};
    struct DelayedDefer { size_t group; const Expression *site; ReplayInputs registration; };
    std::optional<DelayedDefer> delayed_defer = {};

    bool direct_scope() const { return source->implicit_scope && !source->case_scan_scope && !here && !handler; }
  };
  struct LocalDefinition {
    Outline outline;
    Type result;
    std::optional<size_t> body;
  };
  struct CompletedResult {
    ResultContract contract;
    bool may_complete_normally;

    Type operand_type() const {
      return may_complete_normally ? *contract.type : Type{Type::never};
    }
  };
  using CompletedResults = std::map<size_t, CompletedResult>;
  struct ScopeResultUse { size_t child; };
  struct ArmValue {
    Type type;
    bool view;
    const CheckedOperation *place = nullptr;
    bool place_survives = false;
  };
  struct CaseHeader {
    const Expression *site;
    CasePattern pattern;
    std::vector<size_t> payload_fields;
    size_t first_local;
    bool has_continuing_input = false;
  };
  struct CaseArm {
    CaseHeader header;
    std::variant<ArmValue, ScopeResultUse> result;
  };
  enum class CaseRemainder { none, null_only, may_be_present };
  struct BoundCase {
    const Expression *site;
    std::vector<CaseArm> arms;
    CaseRemainder remainder = CaseRemainder::none;
    bool nullable_subject = false;
    bool regional_subject = false;
    bool lexical_reuse_case = false;
  };
  struct CaseResult {
    Type type = Type::never;
    bool scalar_value_join = false;
    bool reaches_end = false;
    std::optional<CheckedOperation> place;
    std::vector<Type> arms;
  };
  struct CaseReturn {
    const Expression *site;
    BoundCase input;
  };
  using BoundOperand = std::variant<const CheckedOperation *, size_t>;
  enum class OperandUse {
    expression, ordinary_argument, native_target, case_subject, bits_initializer,
    array_view, pack_spread, raw_slot, reference_binding, discarded
  };
  struct ScalarOperands {
    std::array<BoundOperand, 2> inputs;
    size_t count;
  };
  using MembershipTarget = std::variant<Type, VisibleSumConstructor>;
  struct PreparedMembership {
    MembershipTarget target;
    size_t operand;
  };
  enum class OwnerPlacement { lexical, region, native };
  using OwnerPlacements = std::map<size_t, OwnerPlacement>;
  struct OwnerFacts {
    const CheckedFrame &frame;
    const OwnerPlacements &placements;
    std::span<const CheckedStorage> storage;
    std::span<const OwnerParameter> inputs;
    std::span<const std::optional<size_t>> supplier_owners;
    size_t symbols;

    bool const_input_owner(size_t owner) const {
      return owner == static_literal_owner || owner == host_arguments_owner ||
          (owner < null_target && owner >= null_target - inputs.size() &&
                                              inputs[null_target - 1 - owner].read_only);
    }

    std::optional<size_t> region_controller(size_t owner) const {
      const auto found = frame.region_controllers.find(owner);
      if (found == frame.region_controllers.end()) return {};
      return found->second;
    }

    std::optional<OwnerPlacement> owner_placement(size_t owner) const {
      if (!owner) return OwnerPlacement::lexical;
      if (owner == exception_construction_owner || region_controller(owner) || frame.exception_backings.contains(owner))
        return OwnerPlacement::region;
      if (const auto found = placements.find(owner); found != placements.end()) return found->second;
      // An outlined input may retain its supplier's full lexical owner.
      if (owner < null_target) {
        const auto role = null_target - 1 - owner;
        if (role < supplier_owners.size() && supplier_owners[role].value_or(0) == 0) return OwnerPlacement::lexical;
      }
      return {};
    }

    bool native_owner(size_t owner) const {
      const auto placement = owner_placement(owner);
      if (placement) return placement == OwnerPlacement::native;
      return std::ranges::any_of(storage, [owner](const CheckedStorage &place) {
        return place.scope == owner && place.type.kind == Type::native_handle;
      });
    }

    bool product_allocation_permitted(size_t owner) const {
      if (const auto place = region_controller(owner)) return !storage[*place].read_only;
      return !frame.saved_reference_owners.contains(owner) && !const_input_owner(owner) &&
          owner_placement(owner) != OwnerPlacement::native;
    }

    std::optional<Allocator> allocator_for(size_t owner) const {
      if (!owner) return Allocator{Allocator::lexical};
      if (owner == exception_construction_owner) return Allocator{Allocator::exception_construction};
      if (const auto place = region_controller(owner)) {
        if (!storage[*place].read_only) return Allocator{Allocator::region, *place};
        return {};
      }
      if (frame.exception_backings.contains(owner) || frame.saved_reference_owners.contains(owner) ||
          is_symbol_owner(owner, symbols)) return {};
      if (owner_placement(owner) == OwnerPlacement::native) return {};
      if (owner > first_symbol_owner && !const_input_owner(owner))
        return Allocator{Allocator::input, null_target - 1 - owner};
      return {};
    }
  };
  struct OrdinaryLoans {
    std::set<size_t> consumed_holders;
    std::map<size_t, size_t> owners;
    // A role can use the actual owner prepared with a specific input instead.
    std::map<size_t, size_t> prepared_owners;
    OwnerPlacements placements;
    bool regional_borrowed_result = false;
    bool lexical_array_result = false;
  };
  struct PreparedMethodLoans {
    std::vector<std::optional<CheckedArgument>> arguments;
    OrdinaryLoans loans;
    std::map<size_t, Allocator> allocators;
  };
  using CallNumeral = std::variant<IntegerNumeral, const Expression *>;
  using CallNumerals = std::map<size_t, CallNumeral>;
  struct StaticArrayInputs {
    std::optional<Type> head;
    std::vector<std::variant<Type, CallNumeral>> elements;
    std::shared_ptr<const std::vector<std::uint32_t>> rune_elements;
  };
  struct OperandMethodFamily {
    const CheckedFamily *family;
    std::vector<size_t> candidates;
    std::optional<PreparedMethodLoans> prepared_loans = {};
    std::optional<std::vector<const Expression *>> argument_sources = {};
    std::vector<size_t> argument_order = {};
    bool complete_loans = false;
    CallNumerals numeric_actuals = {};
    std::optional<size_t> caller_result_scope = {};
    size_t formal(size_t written) const { return argument_order.empty() ? written : argument_order[written]; }
    const Expression &argument(const Expression &call, size_t i) const {
      return argument_sources ? *argument_sources->at(i) : *call.children.at(i);
    }
  };
  struct FixedOperandCall {
    CheckedOperation operation;
    const CheckedHereContract *here = nullptr;
    bool complete_provider_inputs = false;
  };
  struct OperandCall {
    std::variant<OperandMethodFamily, FixedOperandCall> target;
    std::vector<BoundOperand> arguments; // In written evaluation order.
    ReplayInputs replay;
    bool deferred_to_supplier = false;
    bool deferred = false;
  };
  struct IndexedPlace {
    CheckedOperation operation;
    std::optional<size_t> selector;
  };
  struct FieldProjection {
    size_t base;
    OperandUse use;
  };
  struct CStringAssertion {
    size_t input;
  };
  struct PreparedWrite {
    CheckedOperation destination;
    std::optional<size_t> selector;
    std::optional<size_t> input;
  };
  struct TextDestination {
    const CheckedOperation *view;
    size_t owner;
    bool field;
  };
  struct TextPolicyCall {
    const CheckedFamily *family;
    ReplayInputs replay;
  };
  struct WriteOperands {
    std::variant<size_t, TextDestination> target;
    BoundOperand input;
    TextPolicyCall policy;
    bool builtin;
    OperandUse use = OperandUse::expression;
  };
  struct FieldPlacement {
    std::optional<size_t> owner;
    bool regional;
  };
  struct ReferenceField {
    FieldPlacement placement;
    PlaceKind storage;
    bool read_only;
    bool raw_target = false;
  };
  struct PreparedFieldInitializer {
    CheckedOperation write;
    size_t input;
    std::optional<ReferenceField> reference;
  };
  struct PreparedTextInitializer {
    size_t input, owner;
    bool first;
    std::optional<size_t> product_field;
    TextPolicyCall policy;
  };
  struct PendingArrayOperands {
    std::optional<size_t> length;
    std::optional<size_t> fill;
  };
  struct PendingTextOperands {
    // The ready prefix has already been checked.
    std::array<std::optional<BoundOperand>, 3> inputs;
  };
  struct PreparedTextOperation {
    CheckedOperation operation;
    PendingTextOperands operands;
    bool lexical_slice;
  };
  struct InitializerOperands {
    std::vector<size_t> candidates, order;
    std::vector<BoundOperand> arguments;
    std::optional<PreparedMethodLoans> prepared_loans;
    ReplayInputs replay;
  };
  struct PendingFieldWrites {
    std::vector<size_t> writes;
    std::vector<std::pair<size_t, size_t>> positional_operands;
    std::optional<InitializerOperands> initializer;
    std::optional<size_t> exception_placement = {};
    std::vector<std::pair<const Expression *, size_t>> region_options;
    const char *missing_field_error = nullptr;
  };
  using ConstructionOperands = std::variant<PendingFieldWrites, PendingArrayOperands, PendingTextOperands>;
  struct PreparedConstruction {
    CheckedOperation operation;
    ConstructionOperands operands;
  };
  struct LexicalScope {
    std::map<std::string, Binding> names;
    std::map<size_t, size_t> handlers;
    std::set<size_t> moved_exceptions;
    // An ordinary group tracks control locally but its names belong to the enclosing scope.
    bool grouped = false;
  };
  struct ActiveCatch {
    size_t place, protected_depth;
    bool deferred_input = false;
  };
  struct ConstructingRegion {
    std::string name;
    Type schema;
    size_t owner, slot;
    std::set<size_t> ready;
  };
  struct LexicalContext {
    std::vector<LexicalScope> scopes_{1};
    std::vector<ConstructingRegion> constructing_regions_;
    std::map<std::string, HereFormal> here_;
    SymbolBindings supplied_;
    ReplayPaths replay_paths_ = std::vector{ReplayPath{}};
    std::optional<ReplayDepartures> replay_departures_;
    std::vector<ActiveCatch> catches_;
    // A direct move preserves the originating place for the backing.
    std::map<size_t, size_t> exception_holders_;
    size_t protected_depth_ = 0;
    bool repeated_registration_ = false;
    bool completes_repetition_ = false;
    std::optional<size_t> deferred_binding_limit_;
    std::optional<SymbolBindings> before_iterations_;
    const Expression *discarded_defer_block_ = nullptr;
    const Expression *deferred_statement_ = nullptr;
    const Expression *replay_defer_block_ = nullptr;
    const Expression *replay_defer_call_ = nullptr;
    std::set<size_t> supplier_lived_receivers_;
    bool result_guarded_ = false;
    const Expression *return_operand_ = nullptr;
    const ResultContract *sealed_result_ = nullptr;
    const ResultContract *sealed_supplier_result_ = nullptr;
  };
  struct OperandRecipe;
  struct CaseOperand {
    std::variant<const CheckedOperation *, std::vector<OperandRecipe>> subject;
    LexicalContext context;
    std::optional<Type> numeric_result = {};
  };
  enum class NamedArmResult { none, region, exception };
  struct TryOperand {
    LexicalContext context;
    NamedArmResult named_result;
    std::optional<Type> region_schema;
    std::optional<Type> numeric_result = {};
  };
  struct OperandRecipe {
    const Expression *site;
    std::variant<ScopeResultUse, ScalarOperands, OperandCall, IndexedPlace, FieldProjection, CStringAssertion,
                 PreparedMembership,
                 PreparedWrite, WriteOperands, PreparedFieldInitializer, PreparedTextInitializer, PreparedConstruction,
                 PreparedTextOperation,
                 std::unique_ptr<CaseOperand>, std::unique_ptr<TryOperand>> inputs;

    bool lexical_fragment() const {
      return std::holds_alternative<std::unique_ptr<CaseOperand>>(inputs) ||
          std::holds_alternative<std::unique_ptr<TryOperand>>(inputs);
    }
  };
  struct ConstructionBinding {
    std::vector<OperandRecipe> &recipes;
    ConstructionOperands operands = PendingFieldWrites{};
  };
  struct CompletedCallOwners {
    OwnerPlacements placements;
    std::map<size_t, Allocator> allocators;
  };
  struct CompletedOperand {
    CheckedOperation operation;
    std::optional<size_t> method = {};
    std::unique_ptr<CompletedCallOwners> owners = {};
    std::optional<size_t> native_slot = {};
  };
  struct RecursiveResultUse { size_t method; };
  struct ValueReturn {
    const Expression *site;
    std::variant<Type, ScopeResultUse, RecursiveResultUse> source;
    bool applied_in_pattern = false;
    bool excluded = false;
  };
  struct SupplierReturn {
    const Expression *site;
    Type type;
  };
  struct ForeignReplayUse {
    bool supplier;
    ReplayInput input;
  };
  struct GuardedSymbolUse {
    size_t symbol;
    ReplayInput input;
  };
  struct DrainArrival {
    ReplayInput input;
    std::map<size_t, CallCompletions::Guard> unresolved_supplies;
  };
  struct ManagerScope {
    Allocator owner;
    std::set<size_t> claims;
    size_t first_call, past_call;
    size_t first_allocation, past_allocation;
  };
  struct BoundSelectorField {
    size_t input;
    const Expression *arm;
    size_t field;
  };

  struct BoundSelectorCall {
    const Expression *site;
    const CheckedFamily *family;
    size_t place;
    ReplayInputs replay;
  };

  struct BoundBody {
    CheckedInstance instance;
    OwnerPlacements input_placements;
    std::set<size_t> allocations;
    std::vector<BoundCall> calls;
    std::map<size_t, BoundSelectorField> selector_fields;
    std::vector<BoundSelectorCall> selector_calls;
    std::vector<const Expression *> managed_allocations;
    std::vector<const Expression *> abstract_acquisitions;
    std::vector<const Expression *> direct_capture_bindings;
    // Inner scopes are completed before the enclosing scope.
    std::vector<ManagerScope> manager_scopes;
    std::set<size_t> inherited_claim_calls;
    std::vector<ReplayCall> replay_calls;
    std::vector<BoundHereInvocation> here_invocations;
    std::vector<size_t> here_exit_calls;
    std::vector<ReplayFamilyUse> replay_families;
    std::vector<AmbientCurrentUse> ambient_current_uses;
    std::vector<const Expression *> handler_installations;
    std::map<const Expression *, CallCompletions::Guard> publishing;
    std::vector<size_t> ambient_calls;
    std::vector<ForeignReplayUse> foreign_calls;
    SymbolBindings incoming;
    std::map<size_t, CallCompletions::Guard> guarded_incoming;
    std::vector<GuardedSymbolUse> guarded_symbol_uses;
    std::map<const Expression *, std::vector<DrainArrival>> drain_inputs;
    bool drain_inputs_complete = false;
    std::optional<ReplayDepartures> completions;
    std::map<const Expression *, ReplayDepartures> deferred_completions;
    std::map<const Expression *, BodylessDeferredReplay> deferred_handlers;
    std::vector<CleanupStep> cleanup_steps;
    std::vector<std::vector<CleanupAlternative>> cleanup_iterations;
    std::optional<CallCompletions::Guard> unrepresented_completion;
    SymbolBindings installed_selectors;
    std::optional<Outline> outline;
    const Location *unbound_replay = nullptr;
    const Location *pending_bottom_exit = nullptr;
    const Location *pending_void_exit = nullptr;
    bool owes_fallthrough_result = false;
    const Expression *void_exit = nullptr;
    std::vector<ValueReturn> value_returns;
    std::vector<size_t> result_groups;
    std::vector<size_t> result_actions;
    std::vector<SupplierReturn> supplier_returns;
    std::optional<CallCompletions::Guard> void_fallthrough;
    std::vector<CaseReturn> case_returns;
    const Expression *scope_feedback = nullptr;
    std::set<size_t> iteration_bindings;

    bool native_here_body() const {
      return outline && outline->here && outline->here->handoff == HereHandoff::native;
    }
    bool completes_captured_here() const {
      return outline && outline->here && outline->here->handoff == HereHandoff::ordinary &&
          outline->here->completes_relay_exits;
    }
  };

  static bool bits_completion_result(const CheckedProgram &program, const ResultContract &result) {
    return result.type && result.mode == ResultMode::value &&
        (*result.type == Type::void_type || *result.type == Type::never || program.bits_payload(*result.type));
  }

  static bool fixed_function_value(const Type &type) {
    return type.kind == Type::procedure && type.pure_callable && type.value_result && type.target &&
        !type.variadic && type.capture_owners.empty() && type.capture_regions.empty() && type.owners.empty() &&
        type.argument_modes.empty() && type.owner_bounds.empty() && type.nullable_views.empty() &&
        (scalar_type(*type.target) || *type.target == Type::void_type) &&
        std::ranges::all_of(type.parameters, scalar_type);
  }

  static bool available_function_value(const CheckedOperation &value) {
    return fixed_function_value(value.type) &&
        (!value.view || (value.binding && !value.nullable_view &&
                         value.owners.size() == 1 && value.owners.contains(0)));
  }

  static bool tracks_call_completions(const CheckedProgram &program, const CheckedMethod &method) {
    const bool pending_value = !method.result.type && method.result.mode == ResultMode::value;
    return !method.source->c_linkage && method.here.empty() &&
        (pending_value || bits_completion_result(program, method.result)) &&
        !method.sum_initializer && !method.product_initializer && !method.exception_initializer;
  }

  static bool tracks_receiver_exits(const CheckedProgram &program, const CheckedMethod &method) {
    if (method.source->c_linkage || method.here.empty() || !bits_completion_result(program, method.result)) return false;
    const auto parameters = method.input_parameters();
    for (size_t i = 0; i < parameters.size(); ++i) {
      switch (argument_mode(parameters[i])) {
      case ArgumentMode::value:
        if (!program.bits_payload(method.parameters[i])) return false;
        break;
      case ArgumentMode::borrowed_read: case ArgumentMode::borrowed_ref:
      case ArgumentMode::borrowed_ptr: case ArgumentMode::borrowed_handle:
        break;
      default: return false;
      }
    }
    return true;
  }

  const Declarations &declarations_;
  const bool bounds_checks_;
  const uint8_t lexical_ptr_bits_;
  bool range_failures_ = false;
  std::optional<SymbolBindings> retained_replay_symbols_;
  CallCompletions completion_guards_;
  std::vector<CallCompletions::EnteredCall> here_exit_calls_;
  NominalLayouts nominal_layouts_;
  const std::map<size_t, Type> reference_targets_;
  std::map<size_t, size_t> selected_;
  // A constrained text parameter may have a relation alone. Only an actual
  // iterator call requires the corresponding selected family.
  using TextIterators = std::map<size_t, std::optional<size_t>>;
  using OperationViews = std::map<DeclarationUuid, size_t>;
  struct Specialization {
    CheckedMethod method;
    std::vector<Type> arguments;
    TextIterators iterators;
    OperationViews operations;
  };
  using TypeKey = std::tuple<Type::Kind, size_t, ElementMode>;
  std::map<std::tuple<size_t, std::vector<TypeKey>, TextIterators, OperationViews>, size_t> specialization_ids_;
  std::map<size_t, Specialization> specializations_;
  std::map<std::pair<size_t, OwnerPlacements>, size_t> placement_instances_;
  std::map<std::pair<size_t, OwnerPlacement>, size_t> product_initializers_;
  std::map<std::pair<size_t, OwnerPlacement>, size_t> sum_initializers_;
  std::deque<BoundBody> bodies_;
  class ExecutableBinding;
  ExecutableBinding *binding_ = nullptr;
  std::vector<Expr> caller_default_operands_;
  std::vector<LocalDefinition> local_definitions_;
  struct AmbientCall {
    const Expression *site;
    std::vector<Type> operands;
    std::optional<std::set<size_t>> local_plans;
    std::vector<CheckedOperation::HandlerInvocation::Arm> arms = {};
  };
  std::vector<ScopedHandlerTarget> handlers_;
  std::map<std::tuple<size_t, ScopedHandlerTarget::Kind, size_t>, size_t> handler_ids_;
  std::map<size_t, std::vector<size_t>> installed_handlers_;
  std::map<size_t, std::vector<size_t>> ambient_demands_;
  std::vector<AmbientCall> ambient_calls_;
  size_t generated_methods_ = 0;

  explicit BodyExtraction(Declarations &declarations, bool bounds_checks, uint8_t lexical_ptr_bits)
      : declarations_(declarations), bounds_checks_(bounds_checks), lexical_ptr_bits_(lexical_ptr_bits),
        nominal_layouts_(declarations.declarations_, declarations.members_),
        reference_targets_(singleton_reference_targets(declarations.declarations_)) {}

  static std::map<size_t, Type> singleton_reference_targets(const CheckedProgram &program) {
    std::map<size_t, Type> targets;
    for (size_t id = 0; id < program.symbols.size(); ++id) {
      const auto &symbol = program.symbols[id];
      if (!symbol.reference || symbol.reference->nullable || symbol.reference->read_only || symbol.reference->const_owner ||
          !symbol.type || symbol.type->kind != Type::abstract_type) continue;
      std::optional<Type> candidate;
      for (size_t i = 0; i < program.schemas.size(); ++i) {
        const auto &schema = program.schemas[i];
        if (schema.abstract_parents.empty()) continue;
        Type type{Type::product, schema.source->name, i};
        if (!program.conforms_to(type, *symbol.type)) continue;
        if (candidate) {
          candidate.reset();
          break;
        }
        candidate = std::move(type);
      }
      if (candidate && program.builder_type(*candidate)) targets.emplace(id, std::move(*candidate));
    }
    return targets;
  }

  static void expect(bool condition, const Location &at, const char *detail) {
    if (!condition) implementation_gap(at, detail);
  }

  static const CheckedOperation &add_operation(CheckedInstance &instance, const Expression &expr, CheckedOperation op) {
    if (op.exception_tip_context && expr.exception_placement != Expression::ExceptionPlacement::catch_tip)
      instance.exception_comparison_contexts.insert(*op.exception_tip_context);
    const auto [row, first] = instance.operations.emplace(&expr, std::move(op));
    if (!first) throw std::logic_error("seed produced an operation twice");
    return row->second;
  }

  static Type joined_scalar(const Type &left, const Type &right, const Location &at) {
    if (left == Type::never || left == right) return right;
    if (numeric_literal_type(left) && numeric_literal_type(right) && !branded(left) && !branded(right))
      if (auto type = common_value_type({left, right})) return *type;
    fail(at, "branch results need a common value type");
  }

  CaseResult complete_case(const BoundCase &input, const CompletedResults &results) const {
    CaseResult output;
    // The parser marks the owning case. Extraction admits only bare breaks,
    // each of which finishes that case with a void result.
    if (input.site->case_breaks) output.type = Type::void_type;
    bool only_places = true;
    bool common_owner = true;
    for (const auto &arm : input.arms) {
      const auto *known = std::get_if<ArmValue>(&arm.result);
      const auto type = known ? known->type :
          results.at(bodies_.at(std::get<ScopeResultUse>(arm.result).child).instance.method).operand_type();
      output.arms.push_back(type);
      if (type == Type::never) continue;
      expect(type == Type::void_type || scalar_type(type),
             arm.header.site->at, "seed needs case arms with void or independent scalar results");
      if (output.type != Type::never && output.type != type) only_places = false;
      output.type = joined_scalar(output.type, type, arm.header.site->at);
      output.scalar_value_join |= known && known->view;
      if (!scalar_type(type) || !known || !known->place) {
        only_places = false;
        continue;
      }
      const auto &place = *known->place;
      if (!output.place) {
        auto &view = output.place.emplace();
        view.type = type;
        view.view = true;
        view.owners = place.owners;
      }
      auto &view = *output.place;
      common_owner &= view.owners.size() == 1 && view.owners == place.owners;
      view.targets.insert(place.targets.begin(), place.targets.end());
      view.read_only |= place.read_only;
      view.nullable_view |= place.nullable_view;
      view.case_place_requires_read |= !known->place_survives;
      if (view.case_place_requires_read) view.selection_sources.clear();
      else view.selection_sources.insert(place.selection_sources.begin(), place.selection_sources.end());
    }
    if (!only_places) output.place.reset();
    else if (output.place)
      expect(common_owner, input.site->at, "case reference result requires one common owner");
    if (input.remainder != CaseRemainder::none) {
      if (output.type == Type::never) output.type = Type::void_type;
      output.reaches_end = output.type == Type::void_type;
      // For a value case with complete present patterns, trusted source
      // supplies the presence proof. Keep runtime null discrimination.
      if (!output.reaches_end && input.remainder == CaseRemainder::may_be_present)
        fail(input.site->at, "value case may finish without a result; provide a completing arm or a catch-all");
    }
    return output;
  }

  static CheckedOperation apply_case(CheckedInstance &instance, const BoundCase &input, const CaseResult &result) {
    for (size_t i = 0; i < input.arms.size(); ++i) {
      const auto &arm = input.arms[i].header;
      CheckedOperation op;
      op.case_pattern = arm.pattern;
      op.case_payload_fields = arm.payload_fields;
      op.type = result.arms.at(i);
      op.case_arm_completes = op.type != Type::never;
      add_operation(instance, *arm.site, std::move(op));
    }
    CheckedOperation op;
    if (result.place) op = *result.place;
    op.type = result.type;
    op.case_reaches_end = result.reaches_end;
    op.case_subject_may_be_null = input.nullable_subject;
    op.regional_storage = input.regional_subject;
    op.lexical_reuse_case = input.lexical_reuse_case;
    op.scalar_value_join = result.scalar_value_join;
    return op;
  }

  static CheckedOperation value_return(const Type &result) {
    CheckedOperation op;
    op.type = Type::never;
    op.operand_type = result;
    return op;
  }

  static void apply_case_return(CheckedInstance &instance, const CaseReturn &pending, const CaseResult &completed) {
    const auto &result = *instance.result.type;
    expect(completed.type == Type::never ||
           (scalar_type(completed.type) && transfers_value(completed.type, result)),
           pending.input.site->at, "seed needs an admitted value transfer");
    auto operation = apply_case(instance, pending.input, completed);
    add_operation(instance, *pending.input.site, std::move(operation));
    add_operation(instance, *pending.site, value_return(result));
  }

  static size_t input_owner(size_t role) { return null_target - 1 - role; }

  static size_t here_owner_ordinal(std::vector<size_t> &roles, std::optional<size_t> owner) {
    if (!owner) return 0;
    const auto found = std::ranges::find(roles, *owner);
    if (found != roles.end()) return static_cast<size_t>(found - roles.begin()) + 1;
    roles.push_back(*owner);
    return roles.size();
  }

  static std::vector<size_t> here_input_roles(const CheckedProgram &program, const CheckedHereContract &contract,
                                              const Location &at, bool native = false) {
    const auto &result = contract.result;
    expect(contract.here.empty() && !contract.feedback &&
           ((result.mode == ArgumentMode::value && result.type == Type::void_type) ||
            program.bits_payload(result.type)),
           at, "seed needs leaf here offers and a supported scalar, finite-bits or void result");
    std::vector<size_t> owners;
    for (const auto &offer : contract.inputs) {
      if (offer.mode == ArgumentMode::value && !offer.owner && program.bits_payload(offer.type)) continue;
      const bool borrowed_target = (program.bits_payload(offer.type) ||
          (offer.owner == 0 && reference_product(program, offer.type))) &&
          (offer.mode == ArgumentMode::borrowed_ref || offer.mode == ArgumentMode::borrowed_ptr);
      const bool borrowed_text = text_type(offer.type) && offer.read_only && offer.mode == ArgumentMode::borrowed_ref;
      const bool borrowed_array = offer.type.kind == Type::array && offer.mode == ArgumentMode::borrowed_ref &&
          (offer.read_only || native);
      expect((borrowed_target || borrowed_text || borrowed_array) && offer.owner,
             at, "seed needs an admitted value or borrowed offer with its declared owner role");
      here_owner_ordinal(owners, offer.owner);
    }
    expect(result.owner != 0 || std::ranges::find(owners, size_t{0}) != owners.end(), at,
           "seed needs an offered invocation owner for 'in here' feedback");
    return owners;
  }

  static Type invocation_type(const CheckedHereContract &contract) {
    Type type{Type::procedure};
    type.pure_callable = true;
    type.value_result = !contract.result.owner;
    std::vector<size_t> roles;
    for (const auto &offer : contract.inputs) {
      type.parameters.push_back(offer.type);
      type.argument_modes.push_back(offer.mode);
      type.const_views.push_back(offer.read_only);
      type.owners.push_back(here_owner_ordinal(roles, offer.owner));
    }
    type.owners.push_back(0);
    type.target = std::make_shared<Type>(contract.result.type);
    return type;
  }

  static CheckedOperation place_operand(const CheckedInstance &instance, const Local &local) {
    const auto &binding = instance.bindings.at(local.binding);
    CheckedOperation op;
    op.type = binding.type;
    op.binding = local.binding;
    op.place = local.place;
    op.owners.insert(local.owner);
    op.view_owners = binding.view_owners;
    op.view = true;
    op.read_only = binding.read_only;
    op.selector_inclusive = binding.selector_inclusive;
    op.fixed_binding = binding.fixed;
    op.regional_storage = binding.retained_abstract_target;
    op.nullable_view = binding.nullable;
    op.readiness = binding.readiness;
    if (binding.nullable) op.targets.insert(null_target);
    return op;
  }

  static void reborrow_native_owner(CheckedOperation &operation) {
    if (operation.type.kind != Type::native_handle || !operation.type.owned) return;
    operation.type.owned = false;
    operation.reborrows_native_owner = true;
  }

  static bool reference_product(const CheckedProgram &program, const Type &type) {
    return type.kind == Type::product && !program.bits_payload(type) && !program.builder_type(type);
  }
  bool reference_product(const Type &type) const { return reference_product(declarations_.declarations_, type); }

  static bool abstract_loan_formal(const Parameter &parameter, ArgumentMode mode, const Type &type) {
    return type.kind == Type::abstract_type && mode == ArgumentMode::borrowed_ref &&
        !parameter.selects_caller_place() && !parameter.owner.empty();
  }

  static bool reference_aggregate(const CheckedProgram &program, const Type &type) {
    return reference_product(program, type) || program.reference_sum(type);
  }
  bool reference_aggregate(const Type &type) const { return reference_aggregate(declarations_.declarations_, type); }

  const CheckedMethod &method(size_t id) const {
    if (const auto found = specializations_.find(id); found != specializations_.end())
      return found->second.method;
    return declarations_.method(id);
  }

  const SymbolBindings &retained_replay_symbols() {
    if (!retained_replay_symbols_) {
      auto &retained = retained_replay_symbols_.emplace();
      const auto &symbols = declarations_.declarations_.symbols;
      for (size_t id = 0; id < symbols.size(); ++id) {
        const auto &symbol = symbols[id];
        if (symbol.reference || symbol.region_resource() || symbol.scoped_procedure()) retained.insert(id);
      }
    }
    return *retained_replay_symbols_;
  }

  const std::vector<OwnerParameter> &input_owners(const BoundBody &body) const {
    return body.outline ? body.outline->owner_parameters : method(body.instance.method).input_owners();
  }

  OwnerFacts owner_facts(const BoundBody &body) const {
    const auto supplier_owners = body.outline ? std::span<const std::optional<size_t>>(body.outline->owners)
                                              : std::span<const std::optional<size_t>>{};
    return {body.instance.frame, body.input_placements, body.instance.storage, input_owners(body),
            supplier_owners, declarations_.declarations_.symbols.size()};
  }

  // Complete a signature from the frozen definition and concrete operand types.
  // Body extraction subsequently consumes this record and never revises it.
  size_t specialize(size_t caller, size_t base, std::span<const Type> actuals, const Location &at) {
    return specialize(caller, base, declarations_.method(base).parameters, actuals, at);
  }

  size_t specialize(size_t caller, size_t base, std::span<const Type> patterns, std::span<const Type> actuals, const Location &at) {
    const auto &source = declarations_.method(base);
    return specialize_arguments(caller, base, declarations_.infer_direct_types(source, patterns, actuals, at), at);
  }

  size_t specialize_arguments(size_t caller, size_t base, std::vector<Type> arguments, const Location &at) {
    const auto &source = declarations_.method(base);
    TextIterators iterators;
    // The caller supplies an implementation view, never a new short name.
    OperationViews operations;
    for (const auto &[operation, parameter] : source.required_operations) {
      const auto &type = arguments.at(parameter);
      const auto &families = declarations_.declarations_.families;
      const auto require = [&](size_t view) {
        const auto &family = families.at(view);
        std::optional<size_t> proof;
        for (const auto id : family.methods) {
          const auto &candidate = declarations_.method(id);
          if (candidate.parameters.empty() ||
              !std::ranges::all_of(candidate.parameters, [&](const auto &input) { return input == type; })) continue;
          if (proof) {
            const auto &prior = declarations_.method(*proof);
            if (prior.uuid != candidate.uuid || prior.interpretation != candidate.interpretation)
              implementation_gap(at, "competing knowhow implementations");
          } else proof = id;
        }
        if (!proof) implementation_gap(at, "specialization requires the declared knowhow operation");
        const auto [prior, fresh] = operations.emplace(family.uuid, view);
        if (!fresh && prior->second != view)
          implementation_gap(at, "different views for one operation in the same specialization");
      };
      for (const auto &[label, view] : declarations_.modules_.at(caller).knowhow_heads) {
        const auto &family = families.at(view);
        if (family.uuid != operation) continue;
        // Binding records prerequisites only to earlier local declarations.
        for (std::optional<size_t> current = view; current;) {
          const auto &head = families.at(families.at(*current).origin);
          if (head.minimums.empty()) require(*current);
          else operations.emplace(head.uuid, *current);
          // The trusted input already established each required signature.
          // Keep the same free family for ordinary overload selection.
          for (const auto &entry : head.minimums)
            operations.emplace(families.at(entry.family).uuid, entry.family);
          for (const auto member : head.additional_operations) require(member);
          for (const auto &reference : head.shared) require(reference.family);
          current = head.prerequisite_head;
        }
      }
      if (!operations.contains(operation)) implementation_gap(at, "specialization requires the selected head");
    }
    for (const auto &[ordinal, bound] : source.type_bounds) {
      const auto required = nominal_layouts_.resolve(Declarations::apply_direct_types(source, bound, arguments), at);
      const auto &actual = arguments[ordinal];
      const auto &view = declarations_.modules_.at(caller);
      if (text_type(actual) && view.string_parents.contains(required.identity)) {
        auto family = view.text_member(actual.kind, "iter");
        if (!family && actual == Type::c_string) family = view.text_member(Type::string, "iter");
        iterators.emplace(ordinal, family);
      } else if (!declarations_.declarations_.conforms_to(actual, required)) {
        // The seed retains applied traversal evidence for String, but
        // doesn't publish its plain abstract edges such as Hashable.
        if (text_type(actual) && required.kind == Type::abstract_type &&
            !declarations_.declarations_.abstract_types.at(required.identity).application)
          implementation_gap(at, "checking " + type_name(actual) + " against " + type_name(required) +
                                 " for '" + source.type_parameters[ordinal] + "'");
        fail(at, "type argument '" + type_name(arguments[ordinal]) + "' does not conform to '" +
                 type_name(required) + "' for '" + source.type_parameters[ordinal] + "'");
      }
    }
    std::vector<TypeKey> keys;
    keys.reserve(arguments.size());
    for (const auto &type : arguments) keys.emplace_back(type.kind, type.identity, type.element_mode);
    const auto next = declarations_.declarations_.methods.size() + generated_methods_;
    auto [id, first] = specialization_ids_.try_emplace(std::tuple{base, std::move(keys), iterators, operations}, next);
    if (first) {
      auto completed = Declarations::complete_direct_signature(source, arguments, [&](const Type &type) {
        return nominal_layouts_.resolve(type, at);
      });
      const auto &result = *completed.result.type;
      if (completed.result.fitted_extent()) {
        const auto &target = *result.target;
        if (target.kind == Type::array) {
          const auto &array = declarations_.declarations_.arrays.at(target.identity);
          if (array.storage == PlaceKind::value && !declarations_.declarations_.bits_payload(array.element))
            implementation_gap(source.source->at, "a fitted array result outside finite bits storage");
        } else if (!scalar_type(target) && !inline_aggregate_type(target))
          implementation_gap(source.source->at, "a fitted result needs a bounded target layout");
      }
      if (!completed.result.borrowed() && inline_aggregate_type(result) && !declarations_.declarations_.bits_payload(result))
        implementation_gap(source.source->at, "generic aggregate result outside finite bits storage");
      specializations_.emplace(next, Specialization{std::move(completed), std::move(arguments),
                                                   std::move(iterators), std::move(operations)});
      ++generated_methods_;
    }
    return id->second;
  }

  size_t specialize_managed_claim(size_t base, const Type &requested, const Location &at) {
    const auto &definition = method(base);
    if (definition.type_parameters.empty()) return base;
    const auto &target = *definition.result.type->target;
    return specialize(definition.module, base, std::span{&target, 1}, std::span{&requested, 1}, at);
  }

  size_t product_initializer(size_t base, const Type &type, OwnerPlacement placement, const Location &at) {
    const auto next = declarations_.declarations_.methods.size() + generated_methods_;
    const auto [id, first] = product_initializers_.try_emplace(std::pair{type.identity, placement}, next);
    if (first) {
      const auto &base_method = declarations_.method(base);
      auto arguments = declarations_.infer_direct_types(base_method, std::span{&*base_method.result.type, 1},
                                                        std::span{&type, 1}, at);
      auto completed = base_method;
      completed.type_parameters.clear();
      completed.result = ResultContract{Type{Type::void_type}};
      auto &inputs = completed.scope_inputs.emplace();
      inputs.owners = base_method.input_owners();
      const auto &schema = declarations_.declarations_.schemas.at(type.identity);
      expect(!schema.fields.empty(), at, "seed needs explicit fields for this generic product initializer");
      for (size_t ordinal = 0; ordinal < schema.fields.size(); ++ordinal) {
        if (schema.placement_root_field == ordinal) continue;
        const auto &field = schema.fields[ordinal];
        const bool direct = field.storage == PlaceKind::value;
        const bool inline_record = direct && reference_product(field.type) && placement == OwnerPlacement::region;
        const bool pointer = field.storage == PlaceKind::pointer && !field.source->fixed_binding && !field.source->read_only;
        expect((direct && scalar_type(field.type)) || pointer || inline_record, field.source->at,
               "field is outside the seed's supported generic initializer destinations");
        auto &parameter = inputs.parameters.emplace_back(*field.source);
        parameter.type = field.type;
        parameter.owner = inputs.owners.front().name;
        parameter.declaration_kind = direct ? "ref" : "ptr";
        parameter.read_only = false;
        parameter.fixed_binding = direct;
        parameter.caller_place = direct ? Parameter::CallerPlace::none : Parameter::CallerPlace::reference_slot;
        completed.parameters.push_back(field.type);
      }
      specializations_.emplace(next, Specialization{std::move(completed), std::move(arguments)});
      ++generated_methods_;
    }
    return demand_body(id->second, at, {{input_owner(0), placement}});
  }

  size_t sum_initializer(size_t base, OwnerPlacement placement, const Location &at) {
    const auto next = declarations_.declarations_.methods.size() + generated_methods_;
    const auto [id, first] = sum_initializers_.try_emplace(std::pair{base, placement}, next);
    if (first) {
      auto completed = declarations_.method(base);
      const auto constructor = *completed.sum_initializer;
      auto &inputs = completed.scope_inputs.emplace();
      inputs.parameters = completed.source->parameters;
      inputs.owners = completed.source->owner_parameters;
      if (inputs.owners.empty()) inputs.owners.push_back({"$destination", {}, at});
      const auto &alternative = declarations_.declarations_.sums.at(constructor.sum).alternatives.at(constructor.alternative);
      for (const auto &field : alternative.fields) {
        auto &parameter = inputs.parameters.emplace_back(*field.source);
        parameter.type = field.type;
        parameter.owner = inputs.owners.front().name;
        parameter.declaration_kind = "ref";
        parameter.fixed_binding = true;
        parameter.read_only = false;
        completed.parameters.push_back(field.type);
      }
      specializations_.emplace(next, Specialization{std::move(completed), {}});
      ++generated_methods_;
    }
    return demand_body(id->second, at, {{input_owner(0), placement}});
  }

  bool ordinary_borrowed_result(const CheckedMethod &method) const {
    return method.result.borrowed() && !method.source->c_linkage && method.result.type &&
        (method.result.native_borrow() || text_type(*method.result.type) ||
         declarations_.declarations_.bits_payload(*method.result.type) ||
         (method.here.empty() &&
          (method.result.fitted_extent() ||
           reference_aggregate(*method.result.type) || method.result.type->kind == Type::array)));
  }

  static bool arithmetic_operation_name(std::string_view operation) {
    return operation == "+" || operation == "-" || operation == "*" ||
           operation == "/" || operation == "%";
  }

  static bool fixed_eager_method(const CheckedProgram &program, const CheckedMethod &method) {
    if (!eager_operation(method.operation) || method.source->c_linkage || !method.here.empty() ||
        !method.type_parameters.empty()) return false;
    const auto inputs = method.input_parameters();
    const auto &owners = method.input_owners();
    const bool arithmetic = arithmetic_operation_name(method.operation);
    for (size_t i = 0; i < inputs.size(); ++i) {
      const auto &parameter = inputs[i];
      const auto &type = method.parameters[i];
      if (parameter.variadic || parameter.automatic_conversion || parameter.selects_caller_place()) return false;
      if (argument_mode(parameter) == ArgumentMode::value) {
        if (!program.bits_payload(type)) return false;
      } else if ((!arithmetic && method.operation != "==") || argument_mode(parameter) != ArgumentMode::borrowed_ref ||
                 !parameter.read_only || parameter.not_init_ref || parameter.owner.empty() ||
                 (type.kind != Type::product && !(method.operation == "==" && type == Type::string)) ||
                 program.builder_type(type)) {
        return false;
      }
    }
    for (size_t i = 0; i < owners.size(); ++i) {
      if (method.caller_result_owner == i) continue;
      const auto &owner = owners[i];
      if (!owner.read_only || owner.root || owner.explicit_parameter ||
          std::ranges::find(inputs, owner.name, &Parameter::owner) == inputs.end()) return false;
    }
    return true;
  }

  static bool inherited_void_procedure(const CheckedMethod &method) {
    return method.interpretation && method.operation.empty() && method.source->kind == Form::Kind::procedure &&
        !method.source->c_linkage && method.result.type == Type::void_type && method.here.empty() &&
        method.type_parameters.empty() && !method.scope_inputs;
  }

  void require_callable_body(size_t method_id, const Location &at, bool allow_omitted_result) const {
    const auto &method = this->method(method_id);
    const auto &source = *method.source;
    const auto unsupported_view = [&](const Type &type) {
      return type.kind == Type::lexical_record &&
          (source.c_linkage || !method.here.empty() || !declarations_.declarations_.supported_view_layout(type) ||
           std::ranges::any_of(type.owners, [&](size_t role) { return !method.input_owners()[role].read_only; }));
    };
    if ((method.result.type && unsupported_view(*method.result.type)) ||
        std::ranges::any_of(method.parameters, unsupported_view))
      implementation_gap(at, "lexical record delivery or borrowing");
    const bool eager = fixed_eager_method(declarations_.declarations_, method);
    expect(source.body && !source.implicit_scope && !source.supplied_scope && !source.supplied_group &&
           !source.case_scan_scope && !source.symbolic &&
           (!method.interpretation || source.owned_callable || eager || method.string_place_transfer() || inherited_void_procedure(method)) &&
           !method.sum_initializer && !method.exception_initializer &&
           (method.operation.empty() || method.operation == "<-" || method.operation == "[]" ||
            method.operation == "[]<-" || eager) &&
           method.type_parameters.empty() && source.captures.empty() &&
           (method.result.type ?
            ordinary_borrowed_result(method) || method.result.owns_region() ||
            method.result.owns_exception() ||
            method.result.lexical_record() ||
            bits_completion_result(declarations_.declarations_, method.result) ||
            (method.result.mode == ResultMode::value && !source.c_linkage && method.here.empty() &&
             fixed_function_value(*method.result.type)) :
            allow_omitted_result && !source.c_linkage && method.here.empty() && method.result.mode == ResultMode::value),
           at, "seed needs a fixed ordinary callable body");
  }

  size_t demand_body(size_t method_id, const Location &at, OwnerPlacements placements = {}) {
    const auto &method = this->method(method_id);
    if (method.result.borrowed() && reference_aggregate(*method.result.type)) {
      const auto &owners = method.input_owners();
      const auto owner = std::ranges::find(owners, method.result.owner, &OwnerParameter::name);
      expect(owner != owners.end() && placements.contains(input_owner(owner - owners.begin())),
             at, "seed needs a prepared aggregate placement for the borrowed result");
    }

    const auto [row, first] = selected_.try_emplace(method_id, bodies_.size());
    if (first) {
      auto &body = bodies_.emplace_back();
      body.instance.method = method_id;
      body.instance.result = method.result;
      body.input_placements = std::move(placements);
    } else {
      expect(bodies_[row->second].input_placements == placements, at,
             "seed needs one placement per owner role of an ordinary body");
    }
    return row->second;
  }

  void bind_ambient_target(size_t call, size_t plan) {
    auto &row = ambient_calls_.at(call);
    if (row.local_plans && !row.local_plans->contains(plan)) return;
    const auto target = handlers_.at(plan);
    const auto &site = *row.site;
    const auto adapt = [&](CheckedOperation::HandlerInvocation::Arm &arm, size_t ordinal, const Type &formal) {
      const auto &actual = row.operands.at(ordinal);
      if (actual == formal) return;
      expect(scalar_type(actual) && scalar_type(formal) && transfers_value(actual, formal),
             site.children.at(ordinal)->at, "seed needs a total value adaptation for this ambient handler");
      arm.adaptations.push_back({ordinal, formal});
    };
    if (target.kind == ScopedHandlerTarget::frame) {
      const auto &formals = bodies_.at(target.id).outline->parameters;
      CheckedOperation::HandlerInvocation::Arm arm{plan, target.id, {}};
      for (size_t i = 0; i < formals.size(); ++i) adapt(arm, i, formals[i].type);
      row.arms.push_back(std::move(arm));
    } else {
      const auto &family = declarations_.declarations_.families.at(target.id);
      const auto method_id = Frame::select_ambient_method(declarations_, site, family, row.operands);
      const auto &formals = method(method_id).parameters;
      CheckedOperation::HandlerInvocation::Arm arm{plan, demand_body(method_id, site.at), {}};
      for (size_t i = 0; i < formals.size(); ++i) adapt(arm, i, formals[i]);
      row.arms.push_back(std::move(arm));
    }
  }

  size_t demand_ambient_handler(size_t symbol, const Expression &site, std::vector<Type> operands,
                                std::optional<std::set<size_t>> local_plans) {
    const auto call = ambient_calls_.size();
    ambient_calls_.push_back({&site, std::move(operands), std::move(local_plans)});
    ambient_demands_[symbol].push_back(call);
    const auto installed = installed_handlers_.find(symbol);
    if (installed != installed_handlers_.end())
      for (const auto plan : installed->second) bind_ambient_target(call, plan);
    return call;
  }

  size_t bind_handler_plan(size_t symbol, ScopedHandlerTarget target, bool executable) {
    const auto [row, added] = handler_ids_.try_emplace({symbol, target.kind, target.id}, handlers_.size());
    const auto plan = row->second;
    if (added) {
      handlers_.push_back(target);
      if (executable) {
        installed_handlers_[symbol].push_back(plan);
        if (const auto demand = ambient_demands_.find(symbol); demand != ambient_demands_.end())
          for (const auto call : demand->second) bind_ambient_target(call, plan);
      }
    }
    return plan;
  }

  size_t demand_direct_body(size_t method_id, const Location &at, OwnerPlacements placements) {
    const auto selected = selected_.find(method_id);
    if (selected == selected_.end()) return demand_body(method_id, at, std::move(placements));

    const auto &original = bodies_[selected->second].input_placements;
    if (original == placements) return selected->second;

    const auto &target = method(method_id);
    // The direct call chooses its private convention from the prepared
    // placements. A role using the direct view can be absent from that map.
    if (target.source->c_linkage || target.scope_inputs || !target.here.empty())
      return demand_body(method_id, at, std::move(placements));

    const auto next = declarations_.declarations_.methods.size() + generated_methods_;
    const auto [id, first] = placement_instances_.try_emplace(std::pair{method_id, placements}, next);
    if (first) {
      std::vector<Type> arguments;
      if (const auto generic = specializations_.find(method_id); generic != specializations_.end())
        arguments = generic->second.arguments;
      specializations_.emplace(next, Specialization{target, std::move(arguments)});
      ++generated_methods_;
    }
    return demand_body(id->second, at, std::move(placements));
  }

  size_t select_body(size_t method, const Location &at, bool allow_omitted_result = false) {
    require_callable_body(method, at, allow_omitted_result);
    return demand_body(method, at);
  }

  void add_outline(Outline outline, ResultContract result) {
    auto &body = bodies_.emplace_back();
    body.instance.method = declarations_.declarations_.methods.size() + generated_methods_++;
    body.instance.result = std::move(result);
    body.outline = std::move(outline);
  }

  void add_literal(Outline outline, const Expression &site, const CheckedHereContract &contract,
                   std::span<const std::optional<size_t>> offer_owners) {
    auto &reception = outline.here->reception;
    const auto invocation = invocation_type(contract);
    const auto bind_role = [&](size_t source) {
      const auto owner = offer_owners[source];
      const auto found = std::ranges::find(outline.owners, owner);
      const auto role = static_cast<size_t>(found - outline.owners.begin());
      if (found == outline.owners.end()) {
        outline.owners.push_back(owner);
        outline.owner_parameters.push_back({"$here.owner." + std::to_string(role), {}, site.at, false, true});
        reception.owner_sources.push_back(source);
      }
      return role;
    };
    outline.parameters = site.definition->parameters;
    for (size_t i = 0; i < reception.selected.size(); ++i) {
      auto &parameter = outline.parameters[i];
      const auto position = reception.selected[i];
      const auto &offer = contract.inputs[position];
      parameter.type = offer.type;
      parameter.read_only |= offer.read_only;
      if (offer.owner) {
        const auto source = invocation.owners[position] - 1;
        const auto role = bind_role(source);
        parameter.declaration_kind = offer.mode == ArgumentMode::borrowed_ptr ? "ptr" : "ref";
        parameter.fixed_binding = true;
        parameter.owner = outline.owner_parameters.at(role).name;
      } else parameter.declaration_kind = "val";
    }
    ResultContract result{contract.result.type};
    if (contract.result.owner) {
      result.mode = contract.result.mode == ArgumentMode::borrowed_ptr ? ResultMode::borrowed_ptr
                                                                       : ResultMode::borrowed_ref;
      result.read_only = contract.result.read_only;
    }
    std::optional<size_t> feedback_owner;
    if (contract.result.owner == 0) {
      const auto source = std::ranges::find(offer_owners, std::optional<size_t>{}) - offer_owners.begin();
      feedback_owner = input_owner(bind_role(source));
    }
    OwnerPlacements received_placements;
    const auto supplier = owner_facts(bodies_.at(outline.supplier));
    for (size_t role = 0; role < reception.owner_sources.size(); ++role) {
      const auto actual = offer_owners[reception.owner_sources[role]];
      if (actual && supplier.native_owner(*actual))
        received_placements.emplace(input_owner(role), OwnerPlacement::native);
      else if (actual && outline.here->handoff == HereHandoff::native)
        received_placements.emplace(input_owner(role), supplier.owner_placement(*actual).value_or(OwnerPlacement::native));
    }
    add_outline(std::move(outline), std::move(result));
    bodies_.back().input_placements = std::move(received_placements);
    if (feedback_owner) bodies_.back().instance.frame.owners.try_emplace(*feedback_owner, std::nullopt);
  }

  static size_t reserve_storage(BoundBody &body, std::string name, const Type &type, size_t owner,
                                bool read_only, bool borrowed, std::optional<size_t> binding = {}) {
    auto &rows = body.instance.storage;
    const auto place = rows.size();
    // Construction scratch has a frame role even when it has no source name.
    if (!binding) {
      binding = body.instance.bindings.size();
      body.instance.bindings.push_back({type, read_only, true, true});
    }
    rows.push_back({std::move(name), type, owner, read_only, borrowed, *binding});
    return place;
  }

  static Local add_local(BoundBody &body, const std::string &name, const Type &type, bool value,
                         bool read_only, bool fixed, size_t owner, bool input = false) {
    const auto id = body.instance.bindings.size();
    auto &binding = body.instance.bindings.emplace_back(type, read_only, value, fixed);
    binding.requires_initialized = !value;
    if (!value) binding.target_owner = owner;
    const auto place = value || input ? std::optional{reserve_storage(body, name, type, owner, read_only,
                                                                      input && owner != 0, id)}
                                      : std::nullopt;
    return {id, place, owner};
  }

  static void require_local_name(std::span<const OwnerParameter> owners, const Location &at, const std::string &name) {
    expect(std::ranges::find(owners, name, &OwnerParameter::name) == owners.end(),
           at, "seed has no lexical shadow of an owner name");
  }

  static bool named_array(const CheckedProgram &program, const Type &type) {
    return type.kind == Type::array && program.arrays.at(type.identity).source != &intrinsic_array_family();
  }

  static bool intrinsic_scalar_array(const CheckedProgram &program, const Type &type) {
    if (type.kind != Type::array) return false;
    const auto &array = program.arrays.at(type.identity);
    return array.source == &intrinsic_array_family() && scalar_type(array.element);
  }

  static bool reference_array(const CheckedProgram &program, const Type &type) {
    return type.kind == Type::array && program.arrays.at(type.identity).storage != PlaceKind::value;
  }

  static Local add_input(const CheckedProgram &program, BoundBody &body, const Parameter &parameter, const Type &type,
                         ArgumentMode mode, size_t owner, bool initializer = false) {
    const bool value = mode != ArgumentMode::borrowed_ref && mode != ArgumentMode::borrowed_ptr &&
                       mode != ArgumentMode::borrowed_handle;
    const bool text_place = parameter.selects_caller_place() && !parameter.selects_caller_ref_slot() &&
        type == Type::string;
    const bool local_region = mode == ArgumentMode::owning_region;
    auto &frame = body.instance.frame;
    if (owner && !local_region) frame.owners.try_emplace(owner, frame.inputs.size());
    const auto local = add_local(body, parameter.name, type, value,
        text_place || parameter.read_only || (mode == ArgumentMode::value && parameter.fixed_binding),
        parameter.fixed_binding || mode == ArgumentMode::borrowed_handle || (type == Type::string && !text_place),
        owner, !local_region);
    if (mode == ArgumentMode::value) body.instance.storage.at(*local.place).borrowed = false;
    // A borrowed reference slot is present even when its current target is null.
    auto &binding = body.instance.bindings.at(local.binding);
    binding.nullable = (mode == ArgumentMode::borrowed_ptr && !text_place) ||
        (parameter.selects_caller_ref_slot() && parameter.declaration_kind == "ptr") || initializer;
    binding.direct_text_place = text_place;
    binding.array_selection_slot = parameter.selects_caller_ref_slot() && named_array(program, type);
    frame.inputs.push_back({*local.place, mode, parameter.selects_caller_place()});
    return local;
  }

  static bool readonly_selector_input(const CheckedProgram &program, const Parameter &parameter,
                                      ArgumentMode mode, const Type &type) {
    return (mode == ArgumentMode::borrowed_read || mode == ArgumentMode::borrowed_ref) &&
        parameter.read_only && program.selector_abstraction(type);
  }

  static bool ordinary_loan(const CheckedProgram &program, const Parameter &parameter, ArgumentMode mode, const Type &type) {
    if (type.kind == Type::raw_extent)
      return mode == ArgumentMode::borrowed_ptr && !parameter.selects_caller_place();
    if (materialized_exception(type))
      return mode == ArgumentMode::borrowed_ref && !parameter.owner.empty() &&
             !parameter.selects_caller_place();
    if (text_type(type))
      return mode == ArgumentMode::borrowed_ref && parameter.read_only &&
             !parameter.owner.empty() && !parameter.selects_caller_place();
    if (program.builder_type(type))
      return (mode == ArgumentMode::borrowed_ref || mode == ArgumentMode::borrowed_read) &&
             !parameter.selects_caller_place();
    return (mode == ArgumentMode::borrowed_read || mode == ArgumentMode::borrowed_ref ||
            mode == ArgumentMode::borrowed_ptr) &&
           (type.kind == Type::array || scalar_type(type) ||
            (inline_aggregate_type(type) && program.bits_payload(type)));
  }

  static void expose_reference_slot(const CheckedProgram &program, CheckedBinding &binding) {
    if (named_array(program, binding.type))
      binding.array_selection_slot = true;
    else binding.native_reference_slot = true;
  }

  size_t capture_owner(BoundBody &body, size_t actual, const Location &at, bool native_loan = false) {
    auto &outline = *body.outline;
    const auto known = std::ranges::find(outline.owners, std::optional{actual});
    const auto role = static_cast<size_t>(known - outline.owners.begin());
    const auto owner = input_owner(role);
    const auto &provider = bodies_.at(outline.supplier);
    if (known != outline.owners.end()) {
      // A lexical capture can supply a capability for the owner already
      // associated with a readonly reception. Receiving the loan alone cannot.
      const auto facts = owner_facts(provider);
      const auto placement = facts.owner_placement(actual);
      if (outline.here && !native_loan &&
          (placement == OwnerPlacement::region || placement == OwnerPlacement::lexical))
        if (const auto allocator = facts.allocator_for(actual)) {
          outline.owner_parameters.at(role).read_only = false;
          outline.allocators.try_emplace(role, *allocator);
        }
      return owner;
    }

    const auto &supplier = provider.instance;
    expect(!supplier.frame.exception_backings.contains(actual), at,
           "seed cannot capture a named exception owner in an outlined body");
    const auto &owners = input_owners(provider);
    const auto controller = supplier.frame.region_controllers.find(actual);
    const bool regional = controller != supplier.frame.region_controllers.end();
    const bool saved_loan = supplier.frame.saved_reference_owners.contains(actual);
    const bool read_only = saved_loan || actual == static_literal_owner || (regional ? supplier.storage.at(controller->second).read_only :
        native_loan ? owner_facts(provider).const_input_owner(actual) :
        actual && owners.at(null_target - 1 - actual).read_only);
    outline.owners.push_back(actual);
    outline.owner_parameters.push_back({"$scope.owner." + std::to_string(role), {}, at, false, read_only});
    if (outline.direct_scope() || outline.delayed_defer) {
      body.instance.frame.owners.try_emplace(owner, std::nullopt);
      if (!read_only && !native_loan) {
        const auto allocator = regional ? Allocator{Allocator::region, controller->second} : actual
            ? Allocator{Allocator::input, null_target - 1 - actual} : Allocator{Allocator::lexical};
        outline.allocators.emplace(role, allocator);
      }
    }
    if (outline.delayed_defer && regional)
      body.input_placements.emplace(owner, OwnerPlacement::region);
    if (owner_facts(provider).native_owner(actual))
      body.input_placements.emplace(owner, OwnerPlacement::native);
    if (outline.here && !native_loan) {
      const auto facts = owner_facts(provider);
      const auto placement = facts.owner_placement(actual);
      if (placement == OwnerPlacement::lexical ||
          (placement == OwnerPlacement::region && (regional || actual > first_symbol_owner))) {
        body.input_placements.emplace(owner, *placement);
        if (!read_only)
          if (const auto allocator = facts.allocator_for(actual)) outline.allocators.emplace(role, *allocator);
      }
    }
    return owner;
  }

  Local capture_local(BoundBody &body, const Expression &expr, Local original) {
    auto &outlined = *body.outline;
    const auto known = std::ranges::find(outlined.captures, original.binding,
                                        [](const Capture &capture) { return capture.source.binding; });
    if (known != outlined.captures.end()) return known->received;
    auto &supplier_body = bodies_.at(outlined.supplier);
    auto &supplier = supplier_body.instance;
    expect(!outlined.deferred_binding_limit || original.binding >= *outlined.deferred_binding_limit ||
           !supplier_body.iteration_bindings.contains(original.binding),
           expr.at, "a deferred body cannot retain an iteration-local binding");
    auto &source = supplier.bindings.at(original.binding);
    expect(source.readiness == PayloadReadiness::ready, expr.at,
           "seed cannot capture an array with raw elements");
    const bool delayed_ref = outlined.delayed_defer && (scalar_type(source.type) ||
        (inline_aggregate_type(source.type) && declarations_.declarations_.bits_payload(source.type)));
    const bool feedback_loan = outlined.here && outlined.here->result_owner == original.owner &&
        declarations_.declarations_.bits_payload(source.type);
    const bool receiving_loan = outlined.here && outlined.here->explicit_reception &&
        declarations_.declarations_.bits_payload(source.type);
    const bool direct = outlined.direct_scope();
    const bool supplying = outlined.here || outlined.delayed_defer;
    const bool direct_bits = direct && declarations_.declarations_.bits_payload(source.type);
    const bool retained_regional_record = body.native_here_body() && source.fixed &&
        source.type.kind == Type::product && !source.nullable &&
        supplier.frame.region_controllers.contains(original.owner);
    const auto placement = supplier_body.input_placements.find(original.owner);
    // A synchronous supplier observes the same live slot across entries.
    // The owner's backing can move between the capture and either read.
    const bool ordinary_here = outlined.here && outlined.here->handoff == HereHandoff::ordinary &&
        !outlined.delayed_defer;
    // A regional ref input already holds an offset. Exposing that word as
    // a native reference slot would lose the supplying controller.
    const bool regional_input = ordinary_here && original.place && source.type.kind == Type::product &&
        std::ranges::any_of(supplier.frame.inputs, [&](const auto &input) {
          return input.place == *original.place && !input.binding_slot && input.mode == ArgumentMode::borrowed_ref &&
                 input.regional_loan_owner == original.owner;
        });
    const bool captured_slot = ordinary_here || outlined.delayed_defer || outlined.handler;
    const bool regional_record_slot = (direct || captured_slot) && source.type.kind == Type::product &&
        (source.retained_regional_target || regional_input) && !source.value_binding &&
        (supplier.frame.region_controllers.contains(original.owner) ||
         (placement != supplier_body.input_placements.end() && placement->second == OwnerPlacement::region));
    const bool regional_word_slot = captured_slot && scalar_type(source.type) && !source.value_binding &&
        source.retained_regional_target && owner_facts(supplier_body).owner_placement(original.owner) == OwnerPlacement::region;
    const bool regional_slot = regional_record_slot || regional_word_slot;
    const bool live_view = (captured_slot && regional_slot) || source.type.kind == Type::array ||
        feedback_loan || receiving_loan || direct_bits ||
        (!retained_regional_record && (supplying || outlined.source->implicit_scope) && source.type.kind == Type::product &&
         declarations_.declarations_.bits_payload(source.type));
    const bool saved_reference = supplier.frame.saved_reference_owners.contains(original.owner);
    const bool local_region = (direct || outlined.delayed_defer || feedback_loan || receiving_loan ||
        retained_regional_record || regional_slot || (outlined.here && source.type.kind == Type::array)) &&
        supplier.frame.region_controllers.contains(original.owner);
    std::optional<OwnerPlacement> captured_aggregate;
    if (retained_regional_record || regional_record_slot) captured_aggregate = OwnerPlacement::region;
    else if ((source.fixed || direct) && reference_aggregate(source.type)) {
      if (local_region) captured_aggregate = OwnerPlacement::region;
      else if ((supplying || direct) && !original.owner) captured_aggregate = OwnerPlacement::lexical;
      else if (placement != supplier_body.input_placements.end() &&
               (direct || outlined.here ||
                (outlined.handler && placement->second == OwnerPlacement::region)))
        captured_aggregate = placement->second;
    }
    const bool direct_aggregate = direct && captured_aggregate.has_value();
    const bool native_lexical_loan = (direct || supplying) && source.type.kind == Type::native_handle &&
        original.place && !is_symbol_owner(original.owner, declarations_.declarations_.symbols.size());
    const bool native_attachment_owner = native_lexical_loan &&
        (source.type.owned || original.native_attachment_owner);
    const bool handle = source.type.kind == Type::native_handle && (!source.type.owned || native_attachment_owner);
    const bool text = text_type(source.type) && source.read_only;
    const bool builder = outlined.source->implicit_scope && declarations_.declarations_.builder_type(source.type);
    const bool lexical_text = outlined.source->implicit_scope && text &&
        (!original.owner || original.owner == static_literal_owner || (direct && placement != supplier_body.input_placements.end() &&
                             placement->second == OwnerPlacement::lexical));
    const bool scalar_input = (outlined.here || outlined.source->implicit_scope) && scalar_type(source.type);
    const bool incoming_loan = (handle || text || scalar_input) && original.place && original.owner > first_symbol_owner &&
        std::ranges::any_of(supplier.frame.inputs, [&](const auto &input) {
          if (input.place != *original.place || input.binding_slot) return false;
          return handle ? input.mode == ArgumentMode::borrowed_handle :
              input.mode == ArgumentMode::borrowed_ref || (scalar_input && input.mode == ArgumentMode::borrowed_read);
        });
    expect((!source.nullable || delayed_ref || feedback_loan || receiving_loan || direct_bits || direct_aggregate) &&
           (live_view || delayed_ref || captured_aggregate || builder || lexical_text || incoming_loan || native_lexical_loan ||
            (scalar_type(source.type) && (source.value_binding || source.fixed))),
           expr.at, "seed needs an admitted lexical capture");
    if (outlined.handler && scalar_type(source.type))
      expect(source.read_only || (source.fixed && source.requires_initialized), expr.at,
             "seed needs a readonly scalar or fixed scalar reference capture in a live handler");
    expect(!original.owner || original.owner == static_literal_owner || original.owner > first_symbol_owner || native_lexical_loan ||
           (local_region && (source.type.kind == Type::array || captured_aggregate || delayed_ref || feedback_loan || receiving_loan || direct_bits)) ||
           (saved_reference && (direct_bits || delayed_ref || feedback_loan || receiving_loan ||
                               (outlined.handler && scalar_type(source.type)))), expr.at,
           "seed needs an admitted capture of a local owner");
    const auto role = null_target - 1 - capture_owner(body, original.owner, expr.at, native_lexical_loan);
    Parameter parameter{expr.text, handle ? native_handle_type(source.type, false) : source.type, expr.at, false, {}};
    parameter.declaration_kind = handle ? "handle" : source.nullable ? "ptr" : "ref";
    parameter.owner = outlined.owner_parameters.at(role).name;
    parameter.read_only = source.read_only;
    parameter.fixed_binding = true;
    // Read a captured view from its live slot at execution. Preserve slot
    // mutability when the receiving outline has ordinary lexical access.
    const bool live_aggregate_slot = direct_aggregate && !source.fixed;
    const bool live_handle_slot = native_lexical_loan && !source.fixed;
    // A synchronous read of a mutable scalar formal follows its binding
    // in the supplier. This does not expose the supplier's caller's slot.
    const bool live_scalar_slot = ordinary_here && incoming_loan && scalar_input &&
        !source.value_binding && !source.fixed && !source.retained_regional_target;
    if (live_handle_slot || live_scalar_slot || ((live_view || delayed_ref || live_aggregate_slot) && !source.value_binding)) {
      parameter.caller_place = Parameter::CallerPlace::reference_slot;
      if (regional_slot) source.regional_reference_slot = true;
      else if (!live_scalar_slot) expose_reference_slot(declarations_.declarations_, source);
      if (live_handle_slot || live_scalar_slot || regional_slot || outlined.delayed_defer || outlined.handler ||
          feedback_loan || receiving_loan || direct ||
          (outlined.here && source.type.kind == Type::array))
        parameter.fixed_binding = source.fixed;
    }
    if (captured_aggregate) body.input_placements.emplace(input_owner(role), *captured_aggregate);
    if (regional_slot) body.input_placements.emplace(input_owner(role), OwnerPlacement::region);
    const auto mode = argument_mode(parameter);
    expect(handle || captured_aggregate || ordinary_loan(declarations_.declarations_, parameter, mode, parameter.type),
           expr.at, "seed needs an admitted lexical capture input");
    auto received = add_input(declarations_.declarations_, body, parameter, parameter.type, mode, input_owner(role));
    if (retained_regional_record)
      body.instance.frame.inputs.back().regional_loan_owner = input_owner(role);
    if (regional_slot && parameter.selects_caller_ref_slot()) {
      body.instance.frame.inputs.back().regional_slot_owner = input_owner(role);
      auto &captured = body.instance.bindings.at(received.binding);
      captured.retained_regional_target = true;
      captured.regional_reference_slot = true;
    }
    received.native_attachment_owner = native_attachment_owner;
    outlined.captures.push_back({&expr, original, std::move(parameter), received});
    return received;
  }

  HereFormal capture_here(BoundBody &body, const Expression &expr, const HereFormal &source) {
    auto &outline = *body.outline;
    expect(outline.here || outline.direct_scope() || outline.delayed_defer, expr.at,
           "seed has no here formal capture in a lexical procedure");
    const auto known = std::ranges::find(outline.here_sources, source.slot);
    const auto slot = static_cast<size_t>(known - outline.here_sources.begin());
    if (known == outline.here_sources.end()) {
      outline.lexical_here.push_back({expr.text, invocation_type(*source.contract), *source.contract, {}});
      outline.here_sources.push_back(source.slot);
    }
    const auto capture = [&](size_t actual) {
      const auto owner = capture_owner(body, actual, expr.at);
      body.instance.frame.owners.try_emplace(owner, std::nullopt);
      return owner;
    };
    std::vector<size_t> offered;
    for (const auto owner : source.offer_owners) offered.push_back(capture(owner));
    const auto returned = source.result_owner ? std::optional{capture(*source.result_owner)} : std::nullopt;
    return {source.contract, std::move(offered), returned, slot};
  }

  class Frame : private LexicalContext {
    friend class BodyExtraction;
    BodyExtraction &extraction_;
    BoundBody &body_;
    size_t id_;
    bool executable_;
    const CheckedMethod *method_;
    const Form &form_;
    size_t module_;
    bool preparing_caller_default_ = false;
    struct PendingReturnPattern {
      const Expression *conditional;
      LexicalScope visible;
      SymbolBindings supplied;
      std::vector<ActiveCatch> catches;
      std::optional<SymbolBindings> before_iterations;
      size_t protected_depth;
      std::optional<size_t> deferred_binding_limit;
      bool discarded;
      const Expression *prepared_return = nullptr;
      const Expression *continuation = nullptr;
      size_t next_statement = 0;
    };
    struct ReturnPatternCursor {
      std::vector<PendingReturnPattern> patterns;
      size_t next = 0;
      bool in_suffix = false;
    };
    struct LocalDeclaration {
      const Expression *group;
      size_t declarator;
      std::optional<Type> destination;

      const Expression &declaration() const { return *group->children[declarator]; }
    };
    struct ScalarReturn {
      const Expression *site;
      bool guarded;
    };
    struct AggregateReturn { const Expression *site; Type destination; };
    struct BorrowedReturn {
      const Expression *site;
      size_t owner;
      bool regional;
      bool lexical_array;
    };
    struct OwningOperandUse {
      const Expression *site;
      const ResultContract *result = nullptr;
      std::optional<HereExit> here_exit = {};
      std::optional<size_t> region_symbol = {};
    };
    struct ConditionalStatement {
      const Expression *site;
      const Expression *returned_by;
      size_t patterns_before;
      bool discard_result, discard_guard;
      std::optional<Type> numeric_result = {};
    };
    struct CaseStatement {
      const Expression *site;
      const Expression *value;
      const Expression *returned_by;
      size_t patterns_before;
      std::optional<LocalDeclaration> local = {};
      bool operand = false;
      std::optional<Type> numeric_result = {};

      const Expression &subject() const { return *site->children.front(); }
    };
    struct CaseReplay {
      ReplayPaths incoming;
      ReplayPaths continuing = {};
      struct Guarded {
        CaseDomain subject;
        std::map<CaseDomain, ReplayPaths> pending;
        std::optional<ReplayDepartures> parent_exits = {};
      };
      std::optional<Guarded> guarded = {};
    };
    struct CaseScan {
      BoundCase input;
      Type subject_type;
      const CheckedOperation *view;
      SymbolBindings incoming;
      bool borrowed, sum, allow_scope;
      std::set<std::uint64_t> covered = {};
      bool catch_all = false, covers_null = false, covers_present = false;
      size_t next = 1;
      std::optional<CaseHeader> waiting = {};
      std::optional<CaseReplay> replay = {};
      std::optional<Type> result_context;
    };
    struct CaseGuard {
      CaseStatement statement;
      CaseScan scan;

      const Expression &expression() const { return *scan.waiting->site->children.front(); }
    };
    struct CaseResultDemand {
      CaseStatement statement;
      BoundCase input;
    };
    struct CaseBlock {
      CaseStatement statement;
      CaseScan scan;
      CaseHeader header;
      const Expression *outer_return_operand = nullptr;

      const Expression &body() const { return *header.site->children.back(); }
    };
    struct StatementValue {};
    struct DeferredStatement { const Expression *site; };
    struct LoopSite {
      const Expression *statement;
      const Expression *loop;
    };
    struct TrySite {
      const Expression *statement;
      const Expression *attempt;
      NamedArmResult named_result;
      std::optional<Type> region_schema;
      std::optional<Type> numeric_result = {};
    };
    struct LoopOperand {
      LoopSite site;
      std::optional<Type> lower;

      bool contextual_bound() const {
        return site.loop->kind != Kind::while_loop && !site.loop->range_uses_selector &&
            bare_range_integer(*site.loop->children[0]) != bare_range_integer(*site.loop->children[1]);
      }

      const Expression &operand() const {
        return *site.loop->children[lower || (contextual_bound() && bare_range_integer(*site.loop->children[0])) ? 1 : 0];
      }
    };
    struct PendingValue {
      std::variant<LocalDeclaration, ScalarReturn, AggregateReturn, BorrowedReturn, OwningOperandUse, ConditionalStatement,
                   CaseStatement, CaseGuard, CaseResultDemand,
                   StatementValue, DeferredStatement, LoopOperand> consumer;
      std::vector<OperandRecipe> expression;
    };
    struct BlockPause {
      std::variant<std::monostate, PendingValue, const Expression *, ConditionalStatement, LoopSite, TrySite,
                   CaseStatement> next;
      size_t next_statement = 0;
    };
    struct ProtectedBlock {
      const Expression *statement;
      SymbolBindings incoming;
      size_t clause = 0;
      std::vector<const CheckedOperation *> normal_arms = {};
      bool finalizer_abrupt = false;
      std::optional<SymbolBindings> registration_supplies = {};
      const Expression *outer_statement = nullptr;
      size_t patterns_before = 0;
      NamedArmResult named_result = NamedArmResult::none;
      std::optional<Type> region_schema = {};
      ReplayPaths registration_paths = {};
      std::optional<ProtectedReplay> replay = {};
      bool completes_defer = false;
      std::optional<BodylessDeferredReplay> bodyless = {};
      ReplayPaths bodyless_entry = {};
      std::optional<Type> numeric_result = {};
    };
    struct ConditionalBlock {
      ConditionalStatement statement;
      size_t first_return;
      SymbolBindings supplies;
      const Expression *outer_return_operand;
      const CheckedOperation *then_result = nullptr;
      ReplayPaths paths;
    };
    struct LoopBlock {
      LoopSite site;
      CheckedOperation operation;
      SymbolBindings after_bounds;
      bool outermost;
      bool enclosing_repetition;
      std::optional<bool> body_terminates;
      std::optional<std::uint64_t> count;
      ReplayPaths inputs, nonempty;
      std::optional<ReplayDepartures> parent_departures;
      bool enclosing_replay_repetition;
      bool completes_repetition;
    };
    struct OperandBoundary {};
    // Ordinary groups may suspend before a contributing tail. Keep the
    // destination in the continuation, never a pointer into the parent.
    struct GroupBlock { std::optional<Type> numeric_result; };
    using BlockExit = std::variant<GroupBlock, ProtectedBlock, ConditionalBlock, LoopBlock, CaseBlock,
                                   OperandBoundary>;
    struct BlockCursor {
      const Expression *block;
      size_t next_statement = 0;
      bool discard_result;
      BlockExit exit;
    };
    std::vector<BlockCursor> blocks_;
    std::vector<PendingReturnPattern> pending_patterns_;
    std::optional<ReturnPatternCursor> return_patterns_;
    std::vector<ValueReturn> guarded_returns_;
    using Kind = Expression::Kind;

    const ResultContract &result_contract() const {
      return sealed_result_ ? *sealed_result_ : body_.instance.result;
    }

    const Binding *find(const std::string &name) const {
      for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope)
        if (const auto found = scope->names.find(name); found != scope->names.end()) return &found->second;
      return nullptr;
    }

    bool delayed_supplier_body() const { return body_.outline && body_.outline->delayed_defer; }
    bool supplied_body() const { return body_.outline && (body_.outline->here || body_.outline->delayed_defer); }
    bool supplied_group() const { return form_.supplied_group && !delayed_supplier_body(); }
    bool direct_scope_body() const { return body_.outline && body_.outline->direct_scope(); }
    bool open_scope_result() const {
      return !result_contract().type && (direct_scope_body() || delayed_supplier_body());
    }

    const BoundBody &lexical_result_supplier() const {
      auto *supplier = &extraction_.bodies_.at(body_.outline->supplier);
      while (supplier->outline && supplier->outline->here && supplier->outline->source->supplied_group)
        supplier = &extraction_.bodies_.at(supplier->outline->supplier);
      return *supplier;
    }

    const ResultContract &supplier_result() const {
      return sealed_supplier_result_ ? *sealed_supplier_result_ : lexical_result_supplier().instance.result;
    }

    bool inspects_supplier_return() const {
      return supplied_group() && body_.outline->deferred_binding_limit.has_value();
    }

    bool awaits_return_pattern(const Expression &test) const {
      if (test.kind != Kind::return_test || test.binding.empty()) return false;
      if (deferred_binding_limit_ && !result_contract().type && (open_scope_result() || !body_.outline)) return true;
      if (!inspects_supplier_return() || supplier_result().type) return false;
      const auto &supplier = extraction_.bodies_.at(body_.outline->supplier);
      return supplier.outline && supplier.outline->direct_scope();
    }

    static bool forwards_outer_inputs(const Outline &outline) {
      return !outline.delayed_defer && (outline.direct_scope() || outline.here);
    }

    template<typename Input>
    struct OuterInput { const Input &value; size_t supplier; };

    template<typename Input>
    std::optional<OuterInput<Input>> lookup_outer(const std::string &name,
        std::map<std::string, Input> Outline::*visible) const {
      // Each outline records what was visible at its own supplying site.
      auto id = id_;
      while (const auto &outline = extraction_.bodies_.at(id).outline) {
        const auto &entries = (*outline).*visible;
        if (const auto found = entries.find(name); found != entries.end())
          return OuterInput<Input>{found->second, outline->supplier};
        if (outline->delayed_defer) {
          const auto &group = *extraction_.bodies_.at(outline->delayed_defer->group).outline;
          const auto &sources = group.*visible;
          if (const auto found = sources.find(name); found != sources.end())
            return OuterInput<Input>{found->second, outline->supplier};
          break;
        }
        if (!forwards_outer_inputs(*outline)) break;
        id = outline->supplier;
      }
      return {};
    }

    std::vector<size_t> capture_path(size_t supplier) const {
      // Install each immediate input before adapting it for the next scope.
      std::vector<size_t> path;
      for (auto id = id_; id != supplier; id = extraction_.bodies_.at(id).outline->supplier)
        path.push_back(id);
      std::ranges::reverse(path);
      return path;
    }

    bool visible_here_formal(const std::string &name) const {
      return here_.contains(name) || lookup_outer(name, &Outline::visible_here).has_value();
    }

    Outline outline(const Form &source) const {
      Outline result{&source, id_, module_, {}, here_, {}, {}, {}, {}, {}, {}};
      result.deferred_binding_limit = deferred_binding_limit_;
      for (const auto &scope : scopes_)
        for (const auto &[name, binding] : scope.names) result.visible.insert_or_assign(name, binding);
      return result;
    }

    bool in_iteration() const { return before_iterations_.has_value(); }

    bool tracks_defer_inputs() const {
      return !supplied_group() && !delayed_supplier_body() &&
          ((method_ && !method_->here.empty()) || (body_.outline && !body_.outline->visible_here.empty()));
    }

    const SymbolBindings &call_supplies(bool deferred) const {
      return deferred && before_iterations_ ? *before_iterations_ : supplied_;
    }

    ReplayInput replay_input(const Location &at, bool deferred = false) const {
      ReplayInput input{call_supplies(deferred), {}, &at};
      if (!body_.installed_selectors.empty() && !deferred && !deferred_binding_limit_)
        for (const auto &scope : scopes_)
          for (const auto &[symbol, plan] : scope.handlers)
            if (input.supplied.contains(symbol)) input.local.insert_or_assign(symbol, plan);
      return input;
    }

    ReplayInput replay_input(const ReplayPath &path, const Location &at, bool deferred = false) const {
      const auto with_case_limit = [&](ReplayInput input) {
        if (path.widened_case) input.unresolved_supplies = extraction_.retained_replay_symbols();
        return input;
      };
      if (path.complete_selectors && !deferred && !deferred_binding_limit_) return with_case_limit(path.input(at));
      auto input = replay_input(at, deferred);
      if (!deferred && !deferred_binding_limit_) {
        input.supplied.insert(path.supplied.begin(), path.supplied.end());
        for (const auto &[symbol, plan] : path.local) input.local.insert_or_assign(symbol, plan);
      }
      input.guard = path.guard;
      const auto *registration = deferred ? replay_defer_call_ : replay_defer_block_;
      if (registration && tracks_defer_inputs() && !in_iteration())
        input.drain = BodyDependencies::DrainSite{id_, registration};
      return with_case_limit(std::move(input));
    }

    ReplayInputs replay_inputs(const Location &at, bool deferred = false) const {
      ReplayInputs inputs;
      for (const auto &path : replay_paths_) inputs.push_back(replay_input(path, at, deferred));
      return inputs;
    }

    std::optional<CallCompletions::Guard> reaching_guard() const {
      if (replay_paths_.empty()) return {};
      auto guard = replay_paths_.front().guard;
      for (const auto &path : std::span(replay_paths_).subspan(1))
        guard = extraction_.completion_guards_.either(guard, path.guard);
      return guard;
    }

    bool tracks_here_exits() const {
      return body_.native_here_body() ||
          (body_.outline && body_.outline->here && body_.outline->here->completes_relay_exits);
    }

    bool tracks_exits() const {
      return tracks_here_exits() || body_.instance.result.type == Type::never || (method_ &&
          (tracks_call_completions(declarations(), *method_) || tracks_receiver_exits(declarations(), *method_)));
    }

    bool tracks_drain() const {
      return method_ && (body_.instance.result.type == Type::never || tracks_receiver_exits(declarations(), *method_));
    }

    bool tracks_deferred_exit() const {
      return tracks_drain() && (!repeated_registration_ || completes_repetition_);
    }

    bool collecting_deferred_exits() const {
      return replay_defer_block_ && tracks_deferred_exit();
    }

    void record_unrepresented_completion(CallCompletions::Guard reached) {
      auto &prior = body_.unrepresented_completion;
      prior = prior ? extraction_.completion_guards_.either(*prior, reached) : reached;
    }

    void record_unrepresented_completion() {
      if (!tracks_exits()) return;
      if (collecting_deferred_exits()) record_open_replay_departure();
      else if (const auto reached = reaching_guard()) record_unrepresented_completion(*reached);
    }

    void record_symbol_need(size_t symbol) {
      for (const auto &path : replay_paths_) {
        if (replay_defer_block_ && tracks_defer_inputs() && !in_iteration()) {
          body_.guarded_symbol_uses.push_back({symbol, replay_input(path, replay_defer_block_->at)});
          continue;
        }
        if (path.supplied.contains(symbol) || (!path.complete_selectors && supplied_.contains(symbol))) continue;
        if (path.widened_case && extraction_.retained_replay_symbols().contains(symbol)) {
          body_.guarded_symbol_uses.push_back({symbol, replay_input(path, *path.widened_case)});
          continue;
        }
        if (!path.guard) body_.incoming.insert(symbol);
        else if (!body_.incoming.contains(symbol)) {
          const auto [row, added] = body_.guarded_incoming.try_emplace(symbol, path.guard);
          if (!added) row->second = extraction_.completion_guards_.either(row->second, path.guard);
        }
      }
    }

    std::optional<size_t> lexical_handler(size_t symbol) const {
      for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope)
        if (const auto found = scope->handlers.find(symbol); found != scope->handlers.end()) return found->second;
      return {};
    }

    std::optional<size_t> selected_handler(const ReplayPath &path, size_t symbol) const {
      const auto plan = path.selected(symbol);
      if (plan || path.complete_selectors) return plan;
      return lexical_handler(symbol);
    }

    std::optional<size_t> established_handler(size_t symbol) const {
      if (deferred_binding_limit_) return {};
      if (replay_paths_.empty()) return lexical_handler(symbol);
      const auto plan = selected_handler(replay_paths_.front(), symbol);
      if (plan && std::ranges::all_of(replay_paths_, [&](const ReplayPath &path) {
          return !path.widened_case && selected_handler(path, symbol) == plan;
        })) return plan;
      return {};
    }

    size_t storage(std::string name, const Type &type, size_t owner, bool read_only, bool borrowed,
                   std::optional<size_t> binding = {}) {
      return reserve_storage(body_, std::move(name), type, owner, read_only, borrowed, binding);
    }

    LexicalScope &declaration_scope() {
      return *std::find_if(scopes_.rbegin(), scopes_.rend(), [](const auto &scope) { return !scope.grouped; });
    }

    void enter_group(const Expression &block) {
      scopes_.emplace_back().grouped = &block != form_.body.get() && !deferred_binding_limit_;
    }

    void publish_local(const Location &at, const std::string &name, const Local &local,
                       bool capture = false) {
      auto &scope = capture ? scopes_.front() : declaration_scope();
      expect(scope.names.emplace(name, local).second, at, "duplicate name in the seed frame");
    }

    Local declare(const Location &at, const std::string &name, const Type &type, bool value,
                  bool read_only, bool fixed, size_t owner) {
      require_local_name(owners(), at, name);
      const auto local = add_local(body_, name, type, value, read_only, fixed, owner);
      if (in_iteration() && value) body_.iteration_bindings.insert(local.binding);
      publish_local(at, name, local);
      return local;
    }

    size_t owner_role(const std::string &name, const Location &at) const {
      const auto &parameters = owners();
      const auto found = std::ranges::find(parameters, name, &OwnerParameter::name);
      expect(found != parameters.end() && (!found->root || (method_ && found->structural_root)) && !found->explicit_parameter,
             at, "seed needs an input-bound owner");
      return static_cast<size_t>(found - parameters.begin());
    }

    size_t capture_outer_owner(size_t supplier, size_t actual, const Location &at) {
      for (const auto id : capture_path(supplier)) {
        auto &body = extraction_.bodies_.at(id);
        actual = extraction_.capture_owner(body, actual, at);
        body.instance.frame.owners.try_emplace(actual, std::nullopt);
      }
      return actual;
    }

    std::optional<std::pair<size_t, size_t>> outer_owner_role(const std::string &name) const {
      for (auto id = id_; const auto &outline = extraction_.bodies_.at(id).outline;) {
        const auto supplier = outline->supplier;
        const auto &parameters = extraction_.input_owners(extraction_.bodies_.at(supplier));
        const auto found = std::ranges::find(parameters, name, &OwnerParameter::name);
        if (found != parameters.end() && !found->root && !found->explicit_parameter)
          return std::pair{supplier, input_owner(found - parameters.begin())};
        if (!forwards_outer_inputs(*outline)) break;
        id = supplier;
      }
      return {};
    }

    void require_unmoved_exception(size_t holder, const Location &at) const {
      expect(std::ranges::none_of(scopes_, [&](const auto &scope) { return scope.moved_exceptions.contains(holder); }),
             at, "exception holder has been moved");
    }

    const ConstructingRegion *constructing_region(const std::string &name) const {
      for (const auto &region : std::views::reverse(constructing_regions_))
        if (region.name == name) return &region;
      return nullptr;
    }

    void require_ready_root(size_t owner, size_t root, const Location &at) const {
      for (const auto &region : constructing_regions_)
        if (region.owner == owner) {
          expect(region.ready.contains(root), at, "read of an uninitialized region root");
          return;
        }
    }

    size_t named_owner(const std::string &name, const Location &at, bool from_supplier = false,
                       bool allocate = false) {
      if (name == "static") {
        expect(!allocate, at, "the 'static' literal owner cannot allocate");
        return static_literal_owner;
      }
      if (name == "handle") fail(at, allocate ? "the native 'handle' owner cannot allocate" :
                                              "the native 'handle' owner requires a live loan");
      const bool supplier_context = from_supplier || delayed_supplier_body();
      if (name.empty() || name == "here")
        return supplier_context ? capture_outer_owner(body_.outline->supplier, 0, at) : 0;
      if (!from_supplier)
        if (const auto *region = constructing_region(name)) return region->owner;
      if (const auto *binding = from_supplier ? nullptr : find(name)) {
        const auto *local = std::get_if<Local>(binding);
        if (local && local->place && exception_holders_.contains(*local->place)) {
          require_unmoved_exception(*local->place, at);
          expect(materialized_exception(body_.instance.bindings.at(local->binding).type),
                 at, "seed needs a named materialized exception owner");
          expect(!deferred_binding_limit_ || local->binding >= *deferred_binding_limit_,
                 at, "seed cannot retain this named exception owner for deferred execution");
          if (allocate)
            expect(!body_.instance.bindings.at(local->binding).read_only, at,
                   "exception owner must be writable for placed construction");
          return exception_storage_owner(*local->place);
        }
        expect(local && local->place && region_controller(local->owner) == local->place,
               at, "seed needs an owning region or an input owner");
        return local->owner;
      }
      if (body_.outline && (supplier_context || forwards_outer_inputs(*body_.outline))) {
        if (const auto visible = lookup_outer(name, &Outline::visible)) {
          const auto *local = std::get_if<Local>(&visible->value);
          const auto &controllers = extraction_.bodies_.at(visible->supplier).instance.frame.region_controllers;
          expect(local && local->place && controllers.contains(local->owner) &&
                 controllers.at(local->owner) == local->place, at, "seed needs an owning region or an input owner");
          return capture_outer_owner(visible->supplier, local->owner, at);
        }
        if (const auto role = outer_owner_role(name)) return capture_outer_owner(role->first, role->second, at);
      }
      return input_owner(owner_role(name, at));
    }

    size_t borrowed_result_owner(const ResultContract &result, const Location &at, bool from_supplier = false) {
      if (result.owner == "static") return static_literal_owner;
      if (!delayed_supplier_body() && !from_supplier) {
        if (body_.outline && body_.outline->here) {
          if (!body_.outline->here->result_owner) {
            const auto &owners = body_.outline->owners;
            const auto found = std::ranges::find(owners, std::optional<size_t>{});
            if (found == owners.end()) throw std::logic_error("missing handed invocation owner for here feedback");
            return input_owner(found - owners.begin());
          }
          const auto owner = capture_owner(body_.outline->here->result_owner.value(), at);
          body_.instance.frame.owners.try_emplace(owner, std::nullopt);
          return owner;
        }
        return input_owner(owner_role(result.owner, at));
      }
      // Resolve the owner of the completed signature in its declaring frame.
      const auto &supplier = extraction_.bodies_.at(body_.outline->supplier).instance;
      const auto &roles = extraction_.method(supplier.method).input_owners();
      const auto role = std::ranges::find(roles, result.owner, &OwnerParameter::name);
      expect(role != roles.end() && !role->root && !role->explicit_parameter,
             at, "seed needs an input-bound owner for a supplier result");
      const auto owner = capture_owner(input_owner(role - roles.begin()), at);
      body_.instance.frame.owners.try_emplace(owner, std::nullopt);
      return owner;
    }

    const std::vector<OwnerParameter> &owners() const {
      return method_ ? method_->input_owners() : body_.outline->owner_parameters;
    }

    bool const_input_owner(size_t owner) const { return extraction_.owner_facts(body_).const_input_owner(owner); }

    bool handed_invocation_owner(size_t owner) const {
      if (!body_.outline || !body_.outline->here || owner <= first_symbol_owner || owner >= null_target) return false;
      const auto role = null_target - 1 - owner;
      const auto &inputs = body_.outline->owners;
      return role < inputs.size() && !inputs[role];
    }

    std::optional<size_t> region_controller(size_t owner) const {
      return extraction_.owner_facts(body_).region_controller(owner);
    }

    std::optional<OwnerPlacement> owner_placement(size_t owner) const {
      return extraction_.owner_facts(body_).owner_placement(owner);
    }

    bool product_allocation_permitted(size_t owner) const {
      return extraction_.owner_facts(body_).product_allocation_permitted(owner);
    }

    std::optional<Allocator> allocator_for(size_t owner) const {
      return extraction_.owner_facts(body_).allocator_for(owner);
    }

    const auto &names() const { return extraction_.declarations_.modules_.at(module_); }
    const CheckedProgram &declarations() const { return extraction_.declarations_.declarations_; }

    const CheckedFamily *family(const std::string &name) const {
      return extraction_.declarations_.ordinary_family(module_, name);
    }

    const CheckedFamily *rune_iterator(const Type &receiver, const Location &at) const {
      const auto &traversal = extraction_.declarations_.source_.rune_traversal;
      if (!traversal.problem.empty()) fail(at, "cannot use array[Rune].iter(): " + traversal.problem);
      if (traversal.provider) {
        const auto &views = extraction_.declarations_.modules_.at(*traversal.provider).public_receiver_members;
        if (const auto view = views.find({receiver.kind, receiver.identity}); view != views.end())
          if (const auto method = view->second.find("iter"); method != view->second.end())
            return &declarations().families.at(method->second);
      }
      fail(at, "bundled array[Rune].iter() is unavailable");
    }

    const CheckedFamily *text_member(Type::Kind receiver, const std::string &name) const {
      const auto family = names().text_member(receiver, name);
      return family ? &declarations().families.at(*family) : nullptr;
    }

    const CheckedFamily *dependent_iterator(const CheckedOperation &receiver, const Location &at) const {
      if (!receiver.place) return nullptr;
      const auto selected = extraction_.specializations_.find(body_.instance.method);
      if (selected == extraction_.specializations_.end() || selected->second.iterators.empty()) return nullptr;
      const auto &concrete = selected->second;
      const auto &definition = extraction_.declarations_.method(concrete.method.definition);
      const auto &inputs = body_.instance.frame.inputs;
      for (size_t i = 0; i < definition.parameters.size(); ++i) {
        if (inputs.at(i).place != *receiver.place) continue;
        const auto binder = scalar_generic_binder(definition, definition.parameters[i]);
        if (!binder) return nullptr; // Fixed String uses the producer's view.
        const auto family = concrete.iterators.find(*binder);
        if (family == concrete.iterators.end()) return nullptr;
        if (!family->second) fail(at, "missing selected iterator for '" + definition.type_parameters[*binder] + "'");
        return &declarations().families.at(*family->second);
      }
      return nullptr;
    }

    const CheckedFamily *product_member(const Type &receiver, const std::string &name) const {
      if (receiver.kind != Type::product && !(receiver.kind == Type::array && name == "iter")) return nullptr;
      // A generic product publishes once on the family, independently of
      // the concrete schema used for this receiver's storage.
      const auto *application = declarations().member_application(receiver);
      const auto key = application ? std::pair{Type::product_template, application->identity}
                                   : std::pair{receiver.kind, receiver.identity};
      const auto &views = names().receiver_members;
      const auto view = views.find(key);
      if (view == views.end()) return nullptr;
      const auto found = view->second.find(name);
      return found == view->second.end() ? nullptr : &declarations().families.at(found->second);
    }

    const CheckedFamily *view_member(const Type &receiver, const std::string &name) const {
      const auto key = std::pair{receiver.kind, receiver.identity};
      const auto &local = names().receiver_members;
      const auto &published = extraction_.declarations_.modules_.at(
          declarations().views.at(receiver.identity).module).public_receiver_members;
      const auto &views = local.contains(key) ? local : published;
      if (const auto view = views.find(key); view != views.end()) {
        if (const auto found = view->second.find(name); found != view->second.end())
          return &declarations().families.at(found->second);
      }
      return nullptr;
    }

    static bool same_view_type(const Type &left, const Type &right) {
      return left.kind == Type::lexical_record && right.kind == Type::lexical_record &&
          left.identity == right.identity && left.parameters == right.parameters;
    }

    const CheckedMethod *lexical_method() const {
      const auto *body = &body_;
      while (body->outline && body->outline->source->implicit_scope)
        body = &extraction_.bodies_.at(body->outline->supplier);
      return body->outline ? nullptr : &extraction_.method(body->instance.method);
    }

    bool eager_operator_site(const Expression &expr) const {
      if (expr.preceding_operator) return true;
      if (expr.lexical_symbol_call || short_circuit(expr) || identity_operation(expr.text) ||
          (expr.kind != Kind::call && expr.kind != Kind::unary && expr.kind != Kind::binary)) return false;
      const auto *selected = family(expr.text);
      return selected && eager_operation(selected->operation);
    }

    bool intrinsic_available(const std::string &name) const {
      return !family(name) && !find(name) && !names().native_operations.contains(name);
    }

    void confirm_intrinsic(const Expression &expr, const std::string &name) const {
      expect(intrinsic_available(name),
             expr.at, "seed needs a builtin operation without an unresolved override");
    }

    const CheckedOperation &operand(const Expression &expr, size_t index) {
      return extract(*expr.children.at(index));
    }

    static CheckedOperation operand_result(const CheckedOperation &source) {
      CheckedOperation result;
      result.type = source.type;
      result.binding = source.binding;
      result.place = source.place;
      result.exception_owner = source.exception_owner;
      result.region_holder = source.region_holder;
      if (source.prepared_reference) result.prepared_reference = CheckedOperation::ProjectReference{source.projects_region()};
      if (source.type.kind == Type::region && !source.type.owned) result.symbol = source.symbol;
      if (source.exception_read && source.exception_read->part == CheckedOperation::ExceptionRead::view)
        result.exception_read = source.exception_read;
      result.owners = source.owners;
      result.view_owners = source.view_owners;
      result.fresh_view = source.fresh_view;
      result.targets = source.targets;
      result.read_only = source.read_only;
      result.fixed_binding = source.fixed_binding;
      result.view = source.view;
      result.selector_field = source.selector_field;
      result.selector_inclusive = source.selector_inclusive;
      result.independent_bits_result = source.independent_bits_result;
      if (source.independent_bits_result) result.operand_type = source.operand_type;
      result.nullable_view = source.nullable_view;
      result.mixed_view = source.mixed_view;
      result.case_place_requires_read = source.case_place_requires_read;
      result.selection_sources = source.selection_sources;
      result.indexed_target = source.indexed_target;
      result.readiness = source.readiness;
      result.owns_exception_result = source.owns_exception_result;
      return result;
    }

    static CheckedOperation grouped_result(const CheckedOperation &source) {
      if (scalar_type(source.type) && !source.selector_field &&
          !source.nullable_view && source.readiness != PayloadReadiness::raw_slot) {
        CheckedOperation projected;
        projected.type = source.type;
        return projected;
      }
      auto result = operand_result(source);
      result.regional_storage = source.type.kind == Type::abstract_type && source.regional_storage;
      return result;
    }

    static void takes_value(const CheckedOperation &value, const Type &to, const Location &at) {
      expect(scalar_type(value.type) && transfers_value(value.type, to),
             at, "seed needs an admitted value transfer");
    }

    static bool ordinary_loan_callable(const CheckedMethod &method) {
      return !method.source->c_linkage && !method.source->symbolic && !method.scope_inputs &&
          !method.product_initializer && !method.sum_initializer && !method.exception_initializer &&
          (method.operation.empty() || method.operation == "[]" || method.operation == "[]<-" ||
           method.operation == "==" || arithmetic_operation_name(method.operation)) && method.here.empty();
    }

    static bool borrowed_bits_product(const CheckedProgram &program, const ResultContract &result) {
      return result.mode == ResultMode::borrowed_ref && result.type &&
          result.type->kind == Type::product && program.bits_payload(*result.type);
    }

    static bool regional_place_result(const CheckedProgram &program, const CheckedMethod &method) {
      const auto &result = method.result;
      if (!result.type || !result.borrowed()) return false;
      if (result.mode == ResultMode::borrowed_ref && text_type(*result.type)) return true;
      if (result.mode == ResultMode::borrowed_ref &&
          (reference_aggregate(program, *result.type) || borrowed_bits_product(program, result))) return true;
      return program.bits_payload(*result.type) &&
          (method.operation == "[]" ||
           ((result.nullable() || result.mode == ResultMode::borrowed_ref) && scalar_type(*result.type)) ||
           (result.mode == ResultMode::borrowed_ref && result.type->kind == Type::sum));
    }

    // A readonly whole product can supply a loan to a lexical view.
    // Preserve this parameter's placement at both ends of the call.
    static bool transports_view_input(const CheckedProgram &program, const CheckedMethod &method,
                                      const Parameter &parameter, const Type &type) {
      return method.result.lexical_record() && ordinary_loan_callable(method) && program.view_word_product(type) &&
             parameter.read_only && !parameter.selects_caller_place() &&
             argument_mode(parameter) == ArgumentMode::borrowed_ref &&
             program.supported_view_layout(*method.result.type);
    }

    static bool transports_ordinary_loan(const CheckedProgram &program, const CheckedMethod &method) {
      return ordinary_loan_callable(method) && method.result.type &&
          (method.operation == "[]" || regional_place_result(program, method) ||
           (method.result.mode == ResultMode::value &&
            (scalar_type(*method.result.type) || *method.result.type == Type::void_type ||
             (arithmetic_operation_name(method.operation) && program.bits_payload(*method.result.type)))));
    }

    // The same parameter fixes the placement at specialization and entry.
    // A here formal does not change the explicit operand's target owner.
    static bool regional_target_input(const CheckedMethod &method,
                                      const Parameter &parameter, const Type &type) {
      if (parameter.owner.empty() || parameter.selects_caller_place()) return false;
      const auto mode = argument_mode(parameter);
      if (mode != ArgumentMode::borrowed_read && mode != ArgumentMode::borrowed_ref &&
          mode != ArgumentMode::borrowed_ptr) return false;
      const bool supplier = !method.here.empty() && !method.source->c_linkage &&
          !method.source->symbolic && !method.scope_inputs && method.operation.empty();
      return (ordinary_loan_callable(method) || supplier) &&
          (scalar_type(type) || type.kind == Type::product || type.kind == Type::array || text_type(type));
    }

    static bool reference_aggregate_loan(const CheckedProgram &program, const Parameter &parameter,
                                         ArgumentMode mode, const Type &type) {
      return reference_aggregate(program, type) && !parameter.selects_caller_place() &&
          (mode == ArgumentMode::borrowed_read || mode == ArgumentMode::borrowed_ref || mode == ArgumentMode::borrowed_ptr);
    }

    static void takes_payload(const CheckedProgram &program, const CheckedOperation &value, const Type &to,
                              const Location &at) {
      bits_payload_type(program, value.type, to, at);
      expect(!inline_aggregate_type(to) || value.view || value.aggregate_value(), at,
             "seed needs a complete aggregate source for bits transfer");
    }

    void takes_payload(const CheckedOperation &value, const Type &to, const Location &at) const {
      takes_payload(declarations(), value, to, at);
    }

    static void takes_complete_value(const CheckedProgram &program, const CheckedOperation &value, const Type &to,
                                     const Location &at) {
      if (fixed_function_value(to)) {
        expect(value.type == to && available_function_value(value), at, "seed needs a function value with the declared signature");
      } else if (program.selector_abstraction(to)) {
        if (!program.conforms_to(value.type, to))
          fail(at, "selector value does not conform to '" + type_name(to) + "'");
        if (!program.selector_abstraction(value.type) && !program.bounded_range(value.type) &&
            !program.slice_value(value.type))
          implementation_gap(at, "passing a library-defined selector by value");
      } else if (inline_aggregate_type(to)) takes_payload(program, value, to, at);
      else takes_value(value, to, at);
    }

    void takes_complete_value(const Expression &expr, const CheckedOperation &value, const Type &to) const {
      takes_complete_value(declarations(), value, to, expr.at);
    }

    static void record_bottom_return(BoundBody &body, const Type &type, const Location &at) {
      expect(type == Type::void_type || scalar_type(type), at,
             "seed needs a scalar or void prepared return in a bottom body");
      // The whole callable may still abandon this prepared completion.
      if (!body.pending_bottom_exit) body.pending_bottom_exit = &at;
    }

    void prepare_return(const Expression &expr, const CheckedOperation &value, CheckedOperation &exit) {
      const auto &contract = result_contract();
      exit.operand_type = *contract.type;
      exit.borrowed_result = contract.borrowed();
      if (value.type == Type::never || (*contract.type == Type::void_type && value.type == Type::void_type)) return;
      if (*contract.type == Type::never) {
        record_bottom_return(body_, value.type, expr.at);
        if (scalar_type(value.type)) takes_complete_value(expr, value, value.type);
        exit.operand_type = value.type;
        return;
      }
      if (contract.mode == ResultMode::value && fixed_function_value(*contract.type)) {
        expect(value.type == *contract.type && available_function_value(value), expr.at,
               "seed needs a function value with the declared signature");
        return;
      }
      if (!contract.borrowed()) return takes_complete_value(expr, value, *contract.type);
      const auto owner = borrowed_result_owner(contract, expr.at);
      check_borrowed_result(contract, owner, value, expr.at);
      exit.regional_borrowed_result = returns_regional_loan(contract, owner);
      if (exit.regional_borrowed_result) exit.owners.insert(owner);
      exit.lexical_array_result = returns_lexical_array(contract, owner);
    }

    bool returns_regional_loan(const ResultContract &contract, size_t owner) const {
      return method_ && ordinary_loan_callable(*method_) && owner_placement(owner) == OwnerPlacement::region &&
          ((contract.mode == ResultMode::borrowed_ref && contract.type->kind == Type::array) ||
           regional_place_result(declarations(), *method_));
    }

    bool returns_lexical_array(const ResultContract &contract, size_t owner) const {
      return method_ && ordinary_loan_callable(*method_) && owner_placement(owner) == OwnerPlacement::lexical &&
          contract.mode == ResultMode::borrowed_ref && intrinsic_scalar_array(declarations(), *contract.type);
    }

    BorrowedReturn prepare_borrowed_return(const Expression &site, const ResultContract &contract,
                                           const Location &at) {
      const auto owner = borrowed_result_owner(contract, at);
      return {&site, owner, returns_regional_loan(contract, owner), returns_lexical_array(contract, owner)};
    }

    static void check_borrowed_result(const ResultContract &contract, size_t owner,
                                      const CheckedOperation &value, const Location &at) {
      if (value.type == Type::null_ref) {
        if (!contract.nullable()) fail(at, "a ref result requires a present target");
        if (!value.owners.empty() && single_owner(value, at) != owner)
          fail(at, "null result has a different owner from the declared result");
        return;
      }
      if ((value.type != *contract.type && !widens_text(value.type, *contract.type)) || !value.view)
        fail(at, "borrowed result requires a target of its declared type");
      if (single_owner(value, at) != owner)
        fail(at, "borrowed result has a different owner from the declared result");
      if (value.read_only && !contract.read_only)
        fail(at, "a readonly target cannot supply a writable result");
      if (value.targets.contains(null_target) && !contract.nullable())
        fail(at, "a ref result requires a present target");
    }

    static size_t single_owner(const CheckedOperation &view, const Location &at) {
      expect(view.view && view.owners.size() == 1, at, "seed needs a view with one established owner");
      return *view.owners.begin();
    }

    static bool admits_reference(const CheckedOperation &source, const Type &type, size_t owner,
                                 bool nullable, bool read_only, const Location &at,
                                 const CheckedProgram *stored_abstract = nullptr) {
      const bool null = source.type == Type::null_ref;
      // The private abstract field accepts a concrete, registered type.
      const bool conformer = stored_abstract && type.kind == Type::abstract_type &&
          source.type.kind == Type::product && stored_abstract->conforms_to(source.type, type);
      // Plain binding relies on the trusted source's presence proof for a typed view.
      const bool matching_type = stored_abstract && type.kind == Type::abstract_type
          ? conformer : source.type == type || widens_text(source.type, type);
      return (null ? nullable : matching_type) &&
             ((null && source.owners.empty()) || owner == single_owner(source, at)) &&
             (read_only || !source.read_only);
    }

    static void check_slot(const std::vector<CheckedBinding> &bindings,
                           const CheckedOperation &operation, const Location &at) {
      expect(operation.binding && !bindings.at(*operation.binding).value_binding &&
             !operation.fixed_binding, at, "seed needs a writable lexical reference slot");
      if (bindings.at(*operation.binding).retained_abstract_target)
        implementation_gap(at, "rebinding an ordinary abstract reference parameter");
    }

    void check_slot(const CheckedOperation &operation, const Location &at) const {
      check_slot(body_.instance.bindings, operation, at);
      expose_reference_slot(declarations(), body_.instance.bindings.at(*operation.binding));
    }

    void bind_input(const Parameter &parameter, const Type &type) {
      if (type.kind == Type::lexical_record) {
        require_local_name(owners(), parameter.at, parameter.name);
        const auto local = add_input(declarations(), body_, parameter, type, ArgumentMode::borrowed_ref, 0);
        body_.instance.storage.at(*local.place).borrowed = true;
        auto &selected = body_.instance.bindings.at(local.binding).view_owners;
        for (const auto role : type.owners) {
          selected.push_back(input_owner(role));
          body_.instance.frame.owners.try_emplace(selected.back(), std::nullopt);
        }
        publish_local(parameter.at, parameter.name, local);
        return;
      }
      if (parameter.variadic) {
        expect(method_ && supports_value_pack(*method_), parameter.at, "seed needs an independent UInt64 or Slice pack");
        require_local_name(method_->input_owners(), parameter.at, parameter.name);
        Type pack{Type::arguments};
        pack.target = std::make_shared<Type>(type);
        const auto input = add_input(declarations(), body_, parameter, pack, ArgumentMode::value, 0);
        publish_local(parameter.at, parameter.name, input);
        return;
      }
      const auto declared_mode = argument_mode(parameter);
      const auto mode = readonly_selector_input(declarations(), parameter, declared_mode, type)
          ? ArgumentMode::value : declared_mode;
      const bool slot = parameter.selects_caller_ref_slot();
      const bool native_handle = mode == ArgumentMode::borrowed_handle && type.kind == Type::native_handle;
      const auto owner = mode == ArgumentMode::owning_region ? body_.instance.bindings.size() + 1
          : parameter.owner.empty() ? size_t{0} : input_owner(owner_role(parameter.owner, parameter.at));
      const bool text_destination = method_ && method_->operation == "<-" &&
          &parameter == &method_->input_parameters().front();
      const bool text_place = text_destination && parameter.selects_caller_place() && !slot && type == Type::string;
      const bool aggregate_loan = reference_aggregate_loan(declarations(), parameter, mode, type) &&
          (body_.input_placements.contains(owner) || handed_invocation_owner(owner));
      const bool abstract_loan = method_ && !method_->source->c_linkage &&
          abstract_loan_formal(parameter, mode, type) && owner_placement(owner) == OwnerPlacement::region;
      const bool lexical_function = method_ && ordinary_loan_callable(*method_) &&
          parameter.owner.empty() && fixed_function_value(type);
      const bool value_input = method_ && method_->source->c_linkage ? scalar_type(type)
          : declarations().bits_payload(type) || declarations().selector_abstraction(type) || lexical_function;
      if (materialized_exception(type) && mode != ArgumentMode::owning_exception)
        expect(method_ && !method_->source->c_linkage && method_->here.empty() && const_input_owner(owner) &&
               ordinary_loan(declarations(), parameter, mode, type),
               parameter.at, "seed needs a synchronous exception formal with a const owner");
      expect(!parameter.not_init_ref && !parameter.variadic && !parameter.automatic_conversion &&
             (!parameter.selects_caller_place() || slot || text_place) &&
             (mode == ArgumentMode::value ? value_input :
                (mode == ArgumentMode::owning_exception && type.kind == Type::exception) ||
                (mode == ArgumentMode::owning_region && type.kind == Type::region) ||
                native_handle || aggregate_loan || abstract_loan || text_place || (method_ && method_->product_initializer) ||
                ordinary_loan(declarations(), parameter, mode, type)),
             parameter.at, "formal type is outside the seed's supported parameter profile");
      expect(std::ranges::find(owners(), parameter.name, &OwnerParameter::name) == owners().end(),
             parameter.at, "seed has no lexical shadow of an owner name");
      const auto local = add_input(declarations(), body_, parameter, type, mode, owner, method_ && method_->product_initializer && slot);
      body_.instance.bindings.at(local.binding).retained_abstract_target = abstract_loan;
      const bool ordinary_borrow = method_ && !parameter.owner.empty() &&
          (mode == ArgumentMode::borrowed_read || mode == ArgumentMode::borrowed_ref);
      const bool ordinary_loan_transport = ordinary_borrow &&
          (transports_ordinary_loan(declarations(), *method_) ||
           transports_view_input(declarations(), *method_, parameter, type));
      const bool fitted_result_transport = ordinary_borrow && ordinary_loan_callable(*method_) &&
          method_->result.fitted_extent();
      const bool initializer_record = ordinary_borrow && method_->product_initializer && reference_product(declarations(), type);
      const bool placed_input = method_ && regional_target_input(*method_, parameter, type);
      const bool managed_native_offer = body_.native_here_body() && type.kind == Type::array &&
          body_.instance.frame.inputs.size() <= body_.outline->here->reception.selected.size();
      if ((text_place || initializer_record || placed_input || managed_native_offer ||
           ((ordinary_loan_transport || fitted_result_transport) && type.kind == Type::product) ||
           (ordinary_borrow && !slot && type.kind == Type::array && ordinary_loan_callable(*method_))) &&
          owner_placement(owner) == OwnerPlacement::region) {
        body_.instance.frame.inputs.back().regional_loan_owner = owner;
        // Rebinding this formal changes its own locator, not the caller's
        // slot or the owner established for the invocation.
        // A local copy of a required product input likewise keeps its
        // own offset under this owner, including inside a here supplier.
        if (!slot && (scalar_type(type) || placed_input))
          body_.instance.bindings.at(local.binding).retained_regional_target = true;
      }
      // Fixed products can take the lexical route only after all
      // incoming edges prove a backed construction in that owner.
      if (ordinary_loan_transport && !slot &&
          ((owner_placement(owner) == OwnerPlacement::lexical && parameter.read_only &&
            const_input_owner(owner) && declarations().lexical_self_record(type)) ||
           (type.kind == Type::product && declarations().bits_payload(type) &&
            !body_.instance.frame.inputs.back().regional_loan_owner && owner_placement(owner) != OwnerPlacement::native)))
        body_.instance.frame.inputs.back().lexical_record_owner = owner;
      const bool ordinary_bits_sum = type.kind == Type::sum && declarations().bits_payload(type) && !slot;
      const bool here_loan = body_.outline && body_.outline->here && !body_.native_here_body() &&
          body_.instance.frame.inputs.size() <= body_.outline->here->reception.selected.size() &&
          adaptive_here_loan(type, mode);
      const bool ordinary_text_loan = ordinary_borrow && !slot && text_type(type) &&
          ordinary_loan_callable(*method_) && !body_.instance.frame.inputs.back().regional_loan_owner;
      const bool adaptive_scalar = scalar_type(type) && !body_.input_placements.empty() &&
          !body_.instance.frame.inputs.back().regional_loan_owner;
      if (here_loan || ordinary_text_loan || (ordinary_loan_transport && (ordinary_bits_sum || adaptive_scalar)))
        body_.instance.frame.inputs.back().adaptive_address_owner = owner;
      const bool lexical_array = owner_placement(owner) == OwnerPlacement::lexical &&
          intrinsic_scalar_array(declarations(), type);
      if (ordinary_borrow && !slot && ordinary_loan_callable(*method_) &&
          (named_array(declarations(), type) || lexical_array) &&
          !body_.instance.frame.inputs.back().regional_loan_owner) {
        body_.instance.frame.inputs.back().adaptive_array_owner = owner;
        body_.instance.frame.inputs.back().lexical_array_view = lexical_array;
        body_.instance.bindings.at(local.binding).adaptive_array_target = true;
      }
      if (mode == ArgumentMode::owning_exception) exception_holders_.emplace(*local.place, *local.place);
      if (mode == ArgumentMode::owning_region) body_.instance.frame.region_controllers.emplace(owner, *local.place);
      publish_local(parameter.at, parameter.name, local);
    }

    size_t capture_owner(size_t actual, const Location &at) {
      return extraction_.capture_owner(body_, actual, at);
    }

    CheckedOperation name(const Expression &expr) {
      expect(!constructing_region(expr.text), expr.at,
             "use a construction-local region to place storage or select an initialized root");
      const auto *binding = find(expr.text);
      if (!binding) {
        if (const auto outer = lookup_outer(expr.text, &Outline::visible)) {
          expect(!std::holds_alternative<ExpiredDeferredBinding>(outer->value), expr.at,
                 "a supplier defer cannot retain a binding local to the group invocation");
          const auto *source = std::get_if<Local>(&outer->value);
          expect(source, expr.at, "seed needs a direct lexical procedure call");
          if (extraction_.bodies_.at(outer->supplier).instance.bindings.at(source->binding).type.kind ==
              Type::lexical_record)
            implementation_gap(expr.at, "capturing a lexical record in a supplied body");
          auto local = *source;
          const auto path = capture_path(outer->supplier);
          for (const auto id : path)
            local = extraction_.capture_local(extraction_.bodies_.at(id), expr, local);
          publish_local(expr.at, expr.text, local, true);
          binding = find(expr.text);
        }
      }
      if (!binding) {
        expect(!visible_here_formal(expr.text),
               expr.at, "seed needs a direct here invocation");
        const auto selected = names().enum_members.find(expr.text);
        expect(selected != names().enum_members.end(), expr.at, "seed needs a bound operand");
        return checked_enum_literal(declarations(), selected->second);
      }
      const auto *local = std::get_if<Local>(binding);
      expect(local, expr.at, "seed needs a direct lexical procedure call");
      expect(!deferred_binding_limit_ || local->binding >= *deferred_binding_limit_ ||
             !body_.iteration_bindings.contains(local->binding),
             expr.at, "a deferred block cannot retain an iteration-local binding");
      auto op = place_operand(body_.instance, *local);
      if (body_.instance.bindings.at(local->binding).direct_text_place)
        op.regional_storage = owner_placement(local->owner) == OwnerPlacement::region;
      if (op.place && exception_holders_.contains(*op.place)) {
        require_unmoved_exception(*op.place, expr.at);
        op.exception_owner = op.place;
        if (deferred_binding_limit_ && local->binding < *deferred_binding_limit_)
          require_deferred_loan(op, expr.at);
      }
      if (deferred_binding_limit_ && body_.instance.frame.exception_backings.contains(local->owner))
        implementation_gap(expr.at, "retaining a named exception loan in deferred execution");
      reborrow_native_owner(op);
      return op;
    }

    bool visible_local(const std::string &name) const {
      return find(name) || lookup_outer(name, &Outline::visible).has_value();
    }

    const HereFormal *find_here(const Expression &expr) {
      if (const auto current = here_.find(expr.text); current != here_.end()) return &current->second;
      const auto outer = lookup_outer(expr.text, &Outline::visible_here);
      if (!outer) return nullptr;
      auto formal = outer->value;
      const auto path = capture_path(outer->supplier);
      for (const auto id : path)
        formal = extraction_.capture_here(extraction_.bodies_.at(id), expr, formal);
      return &here_.emplace(expr.text, std::move(formal)).first->second;
    }

    CheckedOperation here_invocation(const Expression &expr, const HereFormal &formal) {
      const auto &offers = formal.contract->inputs;
      expect(!expr.has_here_body() && expr.children.size() == offers.size(),
             expr.at, "here call requires an argument for every declared offer");
      CheckedOperation operation;
      operation.type = formal.contract->result.type;
      if (formal.contract->result.mode == ArgumentMode::value) bind_bits_result(operation.type, operation);
      operation.invokes_here = formal.slot;
      operation.owner_arguments = formal.offer_owners;
      if (formal.result_owner) {
        operation.borrowed_result = operation.view = true;
        operation.owners.insert(*formal.result_owner);
        operation.read_only = formal.contract->result.read_only;
        operation.nullable_view = formal.contract->result.mode == ArgumentMode::borrowed_ptr;
        if (operation.nullable_view) operation.targets.insert(null_target);
      }
      // Ordinary here inputs have explicit attached suppliers. A forwarded
      // descriptor in a literal comes from that literal's supplier frame.
      // An externally entered frame has no such bound source.
      if (form_.c_linkage && replay_reachable() && !body_.unbound_replay) body_.unbound_replay = &expr.at;
      if (formal.contract->labelled) {
        auto &sources = operation.argument_sources.emplace(offers.size(), nullptr);
        for (const auto &argument : expr.children) {
          expect(argument->kind == Kind::named_argument && argument->children.size() == 1, argument->at,
                 "a labelled here offer needs its declared label");
          const auto field = std::ranges::find(offers, argument->text, &CheckedHereContract::Component::label);
          if (field == offers.end())
            fail(argument->at, "unknown here offer label '" + argument->text + "'");
          const auto index = static_cast<size_t>(field - offers.begin());
          if (sources[index]) fail(argument->at, "duplicate here offer label '" + argument->text + "'");
          sources[index] = argument->children.front().get();
          operation.argument_order.push_back(index);
        }
      }
      if (std::ranges::is_sorted(operation.argument_order)) operation.argument_order.clear();
      return operation;
    }

    static CheckedOperation abrupt_here_offers(const Expression &expr, const CheckedOperation &operation,
                                               size_t reached) {
      auto abrupt = abrupt_place(operation);
      abrupt.arguments.clear();
      abrupt.argument_order.clear();
      abrupt.argument_sources.emplace();
      for (size_t written = 0; written <= reached; ++written) {
        const auto i = written_formal(&operation, written);
        abrupt.argument_sources->push_back(&operation.argument(expr, i));
        abrupt.arguments.push_back(operation.arguments[i]);
      }
      return abrupt;
    }

    static void record_here_invocation(BoundBody &body, const CheckedOperation &operation, ReplayInputs inputs,
                                       bool deferred) {
      if (operation.type == Type::never || inputs.empty()) return;
      if (deferred)
        for (auto &input : inputs)
          if (!input.drain) input.opaque = true;
      body.here_invocations.push_back({*operation.invokes_here, std::move(inputs)});
    }

    CheckedOperation invoke_here(const Expression &expr, const HereFormal &formal, bool deferred) {
      auto operation = here_invocation(expr, formal);
      const auto &offers = formal.contract->inputs;
      const auto invocation = invocation_type(*formal.contract);
      operation.arguments.resize(offers.size());
      for (size_t written = 0; written < offers.size(); ++written) {
        const auto i = operation.argument_order.empty() ? written : operation.argument_order[written];
        const auto &offer = offers[i];
        const auto &source = operation.argument(expr, i);
        const auto owner = offer.mode == ArgumentMode::value ? size_t{0} : formal.offer_owners.at(invocation.owners[i] - 1);
        const auto &input = bind_here_operand(source, offer, owner);
        operation.arguments[i] = {offer.mode, offer.type};
        if (input.type == Type::never) return abrupt_here_offers(expr, operation, written);
      }
      record_here_invocation(body_, operation, replay_inputs(expr.at, deferred), deferred || deferred_binding_limit_);
      return operation;
    }

    const CheckedOperation &bind_here_operand(const Expression &source, const CheckedHereContract::Component &offer,
                                               size_t owner) {
      const auto &at = source.at;
      if (source.kind == Kind::named_argument) fail(at, "an ordered here offer has no named label");
      const bool aggregate = offer.mode == ArgumentMode::value && inline_aggregate_type(offer.type);
      const auto &input = aggregate ? bits_copy_operand(source) : extract(source);
      if (input.type == Type::never) return input;
      if (offer.mode == ArgumentMode::value) takes_complete_value(source, input, offer.type);
      else {
        const bool nullable = offer.mode == ArgumentMode::borrowed_ptr;
        expect((input.type == offer.type || (nullable && input.type == Type::null_ref)) && input.view,
               at, "here call needs a view of its declared offer type");
        if (!nullable && input.targets.contains(null_target)) fail(at, "a ref offer requires a present target");
        if (!offer.read_only && input.read_only) fail(at, "a readonly target cannot supply a writable here offer");
        const bool contextual_null = input.type == Type::null_ref && input.owners.empty();
        if (!contextual_null && single_owner(input, at) != owner)
          fail(at, "borrowed here input has a different actual owner from its contract");
      }
      return input;
    }

    template<typename ResolveType, typename CheckOwner>
    static CheckedMethod::ScopeInputs::HereReception bind_here_reception(
        const Expression &site, const CheckedHereContract &contract, size_t offered_owners,
        const ResultContract &break_result, ResolveType resolve_type, CheckOwner check_owner) {
      expect(site.definition && site.receiving, site.at, "seed needs a supplied here definition");
      const auto &header = *site.receiving;
      if (header.from_for)
        expect(break_result.type == Type::void_type, site.at, "a generator for loop needs a void producer");
      const auto &parameters = site.definition->parameters;
      const auto &offers = contract.inputs;
      const bool explicit_reception = header.shape != ReceivingHeader::Shape::ordered;
      CheckedMethod::ScopeInputs::HereReception reception{offers.size(), {}, offered_owners, {}};
      if (header.shape == ReceivingHeader::Shape::labelled) {
        expect(contract.labelled, site.at, "labelled reception requires a labelled here offer");
        for (const auto &item : header.items) {
          const auto field = std::ranges::find(offers, item.selector, &CheckedHereContract::Component::label);
          expect(field != offers.end(), item.at, "receiving selector does not name the declared here offer");
          reception.selected.push_back(field - offers.begin());
        }
      } else {
        expect(parameters.size() == offers.size() &&
               (explicit_reception ? offers.size() == 1 : !contract.labelled),
               site.at, "seed needs a complete ordered reception or a single receiving destination");
        reception.selected.resize(offers.size());
        std::iota(reception.selected.begin(), reception.selected.end(), size_t{0});
      }
      if (!explicit_reception) {
        const auto invocation = invocation_type(contract);
        for (size_t i = 0; i < parameters.size(); ++i) {
          const auto &parameter = parameters[i];
          const auto &offer = offers[i];
          if (parameter.type != Type::void_type && resolve_type(parameter.type, parameter.at) != offer.type)
            fail(parameter.at, "here reception annotation does not match the declared offer type");
          const auto mode = offer.mode == ArgumentMode::value ? "val"
              : offer.mode == ArgumentMode::borrowed_ptr ? "ptr" : "ref";
          expect(parameter.declaration_kind.empty() || parameter.declaration_kind == mode,
                 parameter.at, "here parameter mode does not match the declared offer");
          if (!parameter.owner.empty() && (!offer.owner ||
              !check_owner(parameter, invocation.owners[i] - 1)))
            fail(parameter.at, "here reception annotation names a different actual owner");
        }
      }
      return reception;
    }

    CheckedOperation::SuppliedHere finish_here_supply(Outline outlined, HereSupply supply, const Expression &site,
                                                      const CheckedHereContract &contract,
                                                      std::span<const std::optional<size_t>> offer_owners,
                                                      bool deferred = false) {
      if (deferred) outlined.deferred_binding_limit = body_.instance.bindings.size();
      const auto &call = *supply.call;
      const auto handoff = supply.handoff;
      supply.supplier_supplies = call_supplies(deferred);
      if (site.definition->supplied_group) supply.before_supplier_iteration = before_iterations_;
      outlined.here = std::move(supply);
      const auto target = extraction_.bodies_.size();
      extraction_.add_literal(std::move(outlined), site, contract, offer_owners);
      auto inputs = replay_inputs(call.at, deferred);
      // The native loan's completed routes decide whether its actual entry
      // supplies are sufficient. Ordinary receivers use the here slot graph.
      if (handoff == HereHandoff::ordinary)
        for (auto &input : inputs)
          input = {call_supplies(deferred), {}, &call.at, true, false, {}, input.guard, input.drain,
                   std::move(input.unresolved_supplies)};
      body_.replay_calls.push_back({target, std::move(inputs)});
      return {target, {}, {}, {}};
    }

    CheckedOperation::SuppliedHere supply_here(const Expression &call, const Expression &site, size_t slot,
                                               const CheckedHereContract &contract,
                                               std::span<const std::optional<size_t>> offer_owners,
                                               const ResultContract &break_result, std::optional<size_t> break_owner = {},
                                               std::optional<size_t> result_owner = {}, bool deferred = false,
                                               bool completes_relay_exits = false) {
      // An immediate ordinary scope owns a full activation and its own drain.
      expect(!body_.outline || (direct_scope_body() && !delayed_supplier_body() && !sealed_result_),
             site.at, "seed does not supply a here body from this outlined body");
      auto reception = bind_here_reception(site, contract, offer_owners.size(), break_result,
          [&](const auto &type, const auto &at) { return resolve_annotation(type, at); },
          [&](const Parameter &parameter, size_t role) {
            return named_owner(parameter.owner, parameter.at) == offer_owners[role];
          });
      const bool explicit_reception = site.receiving->shape != ReceivingHeader::Shape::ordered;
      auto supplied = finish_here_supply(outline(*site.definition),
          {&call, slot, explicit_reception, break_result, break_owner, std::move(reception),
           result_owner, {}, {}, HereHandoff::ordinary, completes_relay_exits}, site, contract, offer_owners, deferred);
      if (direct_scope_body() && !result_contract().type && site.definition->supplied_group)
        body_.result_groups.push_back(supplied.instance);
      return supplied;
    }

    CheckedOperation supply_delayed_defer(const Expression &site) {
      const auto &group = *body_.outline;
      auto &supplier = extraction_.bodies_.at(group.supplier);
      const auto &result = supplier.instance.result;
      const auto &type = result.type;
      const bool bits = type && (scalar_type(*type) ||
          (inline_aggregate_type(*type) && declarations().bits_payload(*type)));
      const bool value = type && result.mode == ResultMode::value && (*type == Type::void_type || bits);
      const bool borrowed = result.native_borrow() || (bits && result.borrowed());
      const bool owned = type && (result.owns_region() || result.owns_exception());
      const bool inferred = !type && supplier.outline && supplier.outline->direct_scope() &&
          group.here->completes_relay_exits;
      expect(inferred || value || borrowed || owned, site.at,
             "seed needs an established supported supplier result for a delayed defer");
      Outline action{group.source, group.supplier, group.module, {}, {}, {}, {}, {}, {}, {}, {}};
      action.delayed_defer = Outline::DelayedDefer{id_, &site, replay_inputs(site.at)};
      action.deferred_binding_limit = supplier.instance.bindings.size();
      for (const auto &scope : scopes_) {
        for (const auto &[name, binding] : scope.names) {
          const auto *local = std::get_if<Local>(&binding);
          if (&scope == &scopes_.front() && local && std::ranges::any_of(group.captures, [&](const auto &capture) {
                return capture.received.binding == local->binding;
              })) continue;
          action.visible.insert_or_assign(name, ExpiredDeferredBinding{});
        }
      }
      const auto target = extraction_.bodies_.size();
      extraction_.add_outline(std::move(action), result);
      if (inferred) supplier.result_actions.push_back(target);
      body_.instance.registers_supplier_defer = true;
      body_.instance.delayed_group_sites.push_back(&site);
      CheckedOperation op;
      op.delayed_supplier_defer = CheckedOperation::SupplierDefer{target, {}, {}};
      return op;
    }

    static bool short_circuit(const Expression &expr) {
      return expr.text == "&&" || expr.text == "||";
    }

    static std::optional<bool> boolean_literal(const Expression &expr) {
      const auto &value = ungrouped_expression(expr);
      if (value.kind == Kind::boolean) return value.text == "true";
      return {};
    }

    static CheckedOperation abrupt_bits_result(const Type &type) {
      CheckedOperation operation;
      operation.type = Type::never;
      operation.operand_type = type;
      operation.independent_bits_result = true;
      return operation;
    }

    static CheckedOperation logical_operation(const Expression &expr, const Type &left, const Type &right) {
      expect(left == Type::never || (left == Type::boolean && (right == Type::boolean || right == Type::never)),
             expr.at, "logical operations require Boolean inputs");
      // Preserve the Boolean skip path unless a written literal requires the
      // right operand. An always-abrupt test supplies no conditional successor.
      if (left == Type::never ||
          (right == Type::never && boolean_literal(*expr.children.front()) == (expr.text == "&&")))
        return abrupt_bits_result(Type::boolean);
      CheckedOperation op;
      op.type = Type::boolean;
      return op;
    }

    static bool skips_logical_rhs(const Expression &expr) {
      const auto literal = boolean_literal(*expr.children.front());
      return literal && *literal != (expr.text == "&&");
    }

    void join_logical_replay(const Expression &expr, ReplayPaths skip, const Type &right) {
      const auto literal = boolean_literal(*expr.children.front());
      if (literal == (expr.text == "&&")) return;
      replay_paths_ = literal || right == Type::never
          ? std::move(skip) : join_replay_paths(std::move(skip), std::move(replay_paths_));
    }

    static bool builtin_comparison(std::string_view name) {
      return name == "==" || name == "!=" || name == "<" || name == ">" || name == "<=" || name == ">=";
    }

    static std::optional<std::array<CallNumeral, 2>> arithmetic_numeral_pair(
        const Expression &expr, std::string_view operation) {
      if (expr.children.size() != 2 || !arithmetic_operation_name(operation))
        return {};
      const auto left = bare_numeral(*expr.children[0]);
      const auto right = bare_numeral(*expr.children[1]);
      if (!left || !right) return {};
      return std::array{*left, *right};
    }

    CheckedOperation builtin_arithmetic_pair(const Expression &expr, std::string_view operation,
                                              const std::array<CallNumeral, 2> &numerals) {
      const auto kind = common_numeric_default(expr, numerals, [&](const Type &type) {
        return integral(type) || (operation != "%" && floating(type));
      });
      expect(kind.has_value(), expr.at, "arithmetic operands do not fit one eligible numeric default");
      for (size_t i = 0; i < numerals.size(); ++i) {
        const auto &source = *expr.children[i];
        remember(source, prepared_numeral(source, numerals[i], *kind));
      }
      return scalar_operation(expr, {*kind, *kind}, operation);
    }

    template<typename Bind>
    std::optional<ScalarOperands> bind_builtin_numeric_peer(const Expression &expr, Bind bind) {
      if (expr.children.size() != 2 || !(builtin_comparison(expr.text) || arithmetic_operation_name(expr.text)))
        return {};
      const auto left = bare_numeral(*expr.children[0]);
      const auto right = bare_numeral(*expr.children[1]);
      if (left.has_value() == right.has_value()) return {};
      const size_t literal = left ? 0 : 1;
      const size_t typed = 1 - literal;
      ScalarOperands operands{{}, 2};
      // A bare numeral has no evaluation effects. Bind its peer to learn
      // the operand type while retaining the written runtime order.
      operands.inputs[typed] = bind(*expr.children[typed]);
      const auto &source = *expr.children[literal];
      if (const auto *ready = std::get_if<const CheckedOperation *>(&operands.inputs[typed]);
          ready && (floating((*ready)->type) || fits_numeric_formal(left ? *left : *right, (*ready)->type)))
        operands.inputs[literal] = contextual_numeric_operand(source, (*ready)->type);
      else operands.inputs[literal] = bind(source);
      return operands;
    }

    CheckedOperation eager(const Expression &expr) {
      if (short_circuit(expr)) {
        expect(expr.children.size() == 2, expr.at, "logical operations require two inputs");
        const auto &left = operand(expr, 0);
        if (left.type == Type::never) return abrupt_bits_result(Type::boolean);
        auto after_left = supplied_;
        auto skip = replay_paths_;
        if (skips_logical_rhs(expr)) replay_paths_ = std::vector<ReplayPath>{};
        const auto &right = operand(expr, 1);
        supplied_ = std::move(after_left);
        join_logical_replay(expr, std::move(skip), right.type);
        return logical_operation(expr, left.type, right.type);
      }
      require_scalar_builtin(expr);
      if (const auto pair = arithmetic_numeral_pair(expr, expr.text))
        return builtin_arithmetic_pair(expr, expr.text, *pair);
      if (const auto inputs = bind_builtin_numeric_peer(expr, [&](const Expression &input) -> BoundOperand {
            return &extract(input);
          }))
        return scalar_node(expr, *inputs, [](const BoundOperand &operand) -> const CheckedOperation & {
          return *std::get<const CheckedOperation *>(operand);
        });
      std::vector<Type> types;
      for (const auto &arg : expr.children) types.push_back(extract(*arg).type);
      return scalar_operation(expr, types);
    }

    void require_scalar_builtin(const Expression &expr) const {
      expect(eager_operation(expr.text), expr.at, "seed needs a supported scalar operator");
      confirm_intrinsic(expr, expr.text);
    }

    static CheckedOperation scalar_operation(const Expression &expr, const std::vector<Type> &types,
                                              std::string_view operation = {}) {
      if (operation.empty()) operation = expr.text;
      const auto types_resolved = eager_types(operation, types);
      if (!types_resolved.error.empty()) fail(expr.at, types_resolved.error);
      auto op = types_resolved.completes ? CheckedOperation{} : abrupt_bits_result(types_resolved.result);
      if (types_resolved.completes) {
        op.type = types_resolved.result;
        op.operand_type = types_resolved.operand;
      }
      op.builtin = types_resolved.unary ? BuiltinOperation::unary : BuiltinOperation::binary;
      op.builtin_name = operation;
      return op;
    }

    static bool native_handle_view(const CheckedOperation &value) {
      return value.type.kind == Type::native_handle && !value.type.owned && value.view && value.owners.size() == 1;
    }

    static size_t native_loan(const CheckedOperation &actual, const Type &marker, const Location &at) {
      if (marker.kind != Type::c_type_marker || !matches_native_handle(actual.type, marker) || actual.type.owned)
        fail(at, "expected a native handle borrow of type '" + marker.name + "'");
      return single_owner(actual, at);
    }

    static void bind_native_owner(std::map<size_t, size_t> &owners, size_t role, size_t owner, size_t symbols,
                                  const Location &at) {
      const auto [first, inserted] = owners.emplace(role, owner);
      if (inserted) return;
      // Each operand selects its own live descriptor. The symbol ID does not
      // certify the equality of the selected owner words.
      expect(!is_symbol_owner(first->second, symbols) && !is_symbol_owner(owner, symbols), at,
             "seed needs separate C owner roles for dynamic handle loans");
      if (first->second != owner) fail(at, "C arguments for one owner need the same actual owner");
    }

    std::string symbol_name(const Expression &expr, const CheckedSymbol &symbol) const {
      auto result = "symbol '@" + expr.text + "'";
      if (symbol.name != expr.text) {
        if (symbol.intrinsic_print) result += " (canonical " COD_LANG_IO_MODULE "::@" COD_LANG_PRINT_NAME ")";
        else if (symbol.declaration)
          result += " (canonical " + symbol.declaration->filename() + "::@" + symbol.name + ")";
      }
      return result;
    }

    size_t selected_symbol(const Expression &expr) const {
      if (visible_local(expr.text) || visible_here_formal(expr.text) ||
          names().enum_members.contains(expr.text))
        fail(expr.at, "nearest binding '" + expr.text + "' is not a symbol");
      const auto selected = names().symbols.find(expr.text);
      if (selected == names().symbols.end()) fail(expr.at, "unknown symbol '@" + expr.text + "'");
      const auto &symbol = declarations().symbols.at(selected->second);
      if (form_.kind == Form::Kind::function)
        fail(expr.at, "a function cannot access dynamic bindings through " + symbol_name(expr, symbol));
      return selected->second;
    }

    void require_owning_symbol(const Expression &expr, size_t id) const {
      const auto &symbol = declarations().symbols.at(id);
      if (symbol.reference || !symbol.type || symbol.type->kind != Type::native_handle || !symbol.type->owned)
        implementation_gap(expr.at, "seed needs an owning native handle " + symbol_name(expr, symbol));
    }

    const CheckedOperation &native_operand(const Expression &source, const Type &formal,
                                           OperandUse use = OperandUse::expression) {
      if (formal.kind != Type::c_type_marker || source.kind != Kind::symbol)
        return extract(source, false, false, use);
      const auto id = selected_symbol(source);
      require_owning_symbol(source, id);
      const auto &symbol = declarations().symbols.at(id);
      if (!matches_native_handle(*symbol.type, formal))
        fail(source.at, symbol_name(source, symbol) + " cannot supply a native handle borrow of type '" + formal.name + "'");
      CheckedOperation op;
      op.symbol = id;
      op.type = native_handle_type(*symbol.type, false);
      op.view = true;
      op.owners.insert(symbol_owner_key(id));
      return remember(source, std::move(op), false, use);
    }

    const CheckedOperation &provider_operand(const Expression &source, const CheckedNativeInput &input) {
      const auto use = input.borrows() ? OperandUse::native_target : OperandUse::expression;
      const auto &actual = native_operand(source, input.type, use);
      // The loan checks presence before preparation of the next operand.
      if (actual.type != Type::never && input.borrows() &&
          (input.type.kind == Type::array || input.type.kind == Type::product || input.type == Type::uint8) &&
          actual.targets.contains(null_target))
        record_exception_departure(ExceptionCategory::null_pointer);
      return actual;
    }

    const Type &reference_target(const Expression &expr, size_t id) const {
      const auto target = extraction_.reference_targets_.find(id);
      if (target == extraction_.reference_targets_.end())
        implementation_gap(expr.at, "seed needs a unique concrete builder target for borrowed " +
            symbol_name(expr, declarations().symbols.at(id)));
      return target->second;
    }

    static CheckedOperation value_symbol(const CheckedProgram &program, const Expression &source, size_t id) {
      const auto &symbol = program.symbols.at(id);
      const bool reference = program.bits_reference(symbol);
      expect(symbol.type && (reference ||
             (!symbol.reference && (scalar_type(*symbol.type) || symbol.region_resource()))), source.at,
             "seed needs an admitted symbolic binding");
      CheckedOperation op;
      op.symbol = id;
      if (source.kind != Kind::touch) {
        op.type = *symbol.type;
        op.view = symbol.region_resource() || reference;
        if (reference) {
          op.prepared_reference = CheckedOperation::ProjectReference{};
          op.indexed_target = true;
          op.read_only = symbol.reference->read_only;
          op.nullable_view = symbol.reference->nullable;
          if (op.nullable_view) op.targets.insert(null_target);
        }
      }
      return op;
    }

    const CheckedOperation &ordinary_operand(const Expression &source, OperandUse use = OperandUse::expression,
                                             const Type *context = nullptr) {
      if (context && fixed_function_value(*context)) {
        const auto &argument = ungrouped_expression(source);
        if (argument.kind == Kind::name && !visible_local(argument.text))
          return function_value_source(source, context);
      }
      if (source.kind != Kind::symbol) return extract(source, false, false, use, context);
      require_executable_expression(source, use);
      const auto id = selected_symbol(source);
      const auto &symbol = declarations().symbols.at(id);
      if (!symbol.reference || declarations().bits_reference(symbol))
        return remember(source, value_symbol(declarations(), source, id));
      CheckedOperation operation;
      operation.type = reference_target(source, id);
      operation.symbol = id;
      operation.owners.insert(symbol_owner_key(id));
      operation.view = true;
      return remember(source, std::move(operation));
    }

    CheckedOperation provider_invocation(const Expression &expr, size_t id) const {
      const auto &native = declarations().native_operations.at(id);
      const auto &form = *native.contract.source;
      if (!native.has_here()) {
        expect(!expr.has_here_body(), expr.at, "arguments do not match the C provider's here declaration");
        expect(expr.children.size() == native.inputs.size(), expr.at, "arguments do not match the C provider declaration");
      }
      check_native_invocation_kind(&form_, form, expr.at);
      CheckedOperation op;
      op.type = *native.contract.result.type;
      op.native_call = id;
      return op;
    }

    static void record_foreign_call(BoundBody &body, Form::Kind kind, bool deferred_to_supplier, ReplayInput input) {
      // An explicit supplied callback has its own edge regardless of kind.
      if (kind == Form::Kind::function) return;
      input.opaque = true;
      input.local.clear();
      body.foreign_calls.push_back({deferred_to_supplier, std::move(input)});
    }

    static CheckedArgument bind_provider_argument(const OwnerFacts &facts, const CheckedNativeInput &input,
                                                  const CheckedOperation &actual, const Form &form,
                                                  const Expression &source, std::map<size_t, size_t> &owners) {
      const auto &at = source.at;
      if (!input.borrows()) {
        takes_value(actual, input.type, at);
        return {ArgumentMode::value, input.type};
      }
      const bool handle = input.type.kind == Type::c_type_marker;
      if (!handle) {
        const bool text = text_type(input.type) && actual.read_only &&
            (actual.type == input.type || widens_text(actual.type, input.type) ||
             (actual.type == Type::string && input.type == Type::c_string && c_string_literal(source)));
        const bool byte = input.type == Type::uint8 && actual.type == input.type && actual.view && !actual.mixed_view;
        expect(text || byte || ((input.type.kind == Type::array || input.type.kind == Type::product) && actual.type == input.type),
               at, "C provider needs a loan of the declared type and access");
        if (!input.read_only && actual.read_only) fail(at, "C provider needs a writable target");
      }
      const auto owner = handle ? native_loan(actual, input.type, at) : single_owner(actual, at);
      CheckedArgument argument{handle ? ArgumentMode::borrowed_handle : ArgumentMode::borrowed_ref, actual.type};
      if (input.intrinsic_handle_owner) {
        if (!handle && !facts.native_owner(owner))
          fail(at, "a parameter in 'handle' requires a live native loan");
        return argument;
      }
      if (input.type.kind == Type::product) {
        const auto placement = facts.owner_placement(owner);
        argument.native_regional_view = placement == OwnerPlacement::region;
        argument.native_lexical_view = input.graph_record && placement == OwnerPlacement::lexical;
        if (input.graph_record && !argument.native_regional_view && !argument.native_lexical_view)
          implementation_gap(at, "C graph record loan needs an ordinary region or backed lexical owner");
        if (!argument.native_regional_view && !argument.native_lexical_view && !facts.native_owner(owner))
          implementation_gap(at, "C record loan without represented target placement");
      }
      const auto &role = form.owner_parameters.at(*input.owner);
      if (!role.read_only && (actual.read_only || (handle ? facts.const_input_owner(owner) : !facts.allocator_for(owner))))
        fail(at, "readonly loan cannot supply a writable C provider owner");
      bind_native_owner(owners, *input.owner, owner, facts.symbols, at);
      return argument;
    }

    static CheckedOperation abrupt_provider_call(CheckedOperation operation) {
      // Earlier inputs still prepare through the provider's ordinary ABI.
      bind_bits_result(operation.type, operation);
      return abrupt_place(std::move(operation));
    }

    struct NativeHereReception {
      Outline lexical;
      CheckedMethod::ScopeInputs::HereReception reception;
      std::vector<std::pair<size_t, const Location *>> written_owners;
    };

    NativeHereReception prepare_native_here_reception(const Expression &site, const CheckedHereContract &contract,
                                                      const ResultContract &result, bool managed) {
      expect(!body_.outline || body_.outline->here || direct_scope_body(), site.at,
             "seed needs a synchronous supplier for a nested native here body");
      if (supplied_group() && site.definition->supplied_group) {
        const auto &supplied = supplier_result();
        expect(supplied.mode == ResultMode::value && supplied.type &&
               (*supplied.type == Type::void_type || scalar_type(*supplied.type)), site.at,
               "seed needs an independent scalar or void destination for a nested here return");
      }
      std::vector<std::pair<size_t, const Location *>> written_owners;
      auto reception = bind_here_reception(site, contract, 1, result,
          [&](const auto &type, const auto &at) { return resolve_annotation(type, at); },
          [&](const Parameter &parameter, size_t) {
            const auto owner = managed ? named_owner(parameter.owner, parameter.at)
                                       : established_native_owner(parameter.owner, parameter.at);
            expect(owner.has_value(), parameter.at, "native here reception requires an actual owner");
            written_owners.emplace_back(*owner, &parameter.at);
            return true;
          });
      return {outline(*site.definition), std::move(reception), std::move(written_owners)};
    }

    CheckedOperation provider_call(const Expression &expr, size_t id, bool deferred = false) {
      auto op = provider_invocation(expr, id);
      const auto &native = declarations().native_operations.at(id);
      const auto &form = *native.contract.source;
      const Expression *site = nullptr;
      size_t operands_before = 0;
      std::optional<NativeHereReception> prepared;
      std::optional<HereFormal> forwarded;
      if (native.has_here()) {
        const auto actuals = bind_named_actuals(expr, native.contract, op);
        site = &ungrouped_expression(*actuals.front());
        const auto written = std::ranges::find_if(expr.children, [&](const auto &child) {
          return &ungrouped_expression(written_argument(*child)) == site;
        });
        operands_before = std::distance(expr.children.begin(), written);
      }
      std::map<size_t, size_t> owners;
      op.arguments.resize(native.inputs.size());
      for (size_t written = 0; written < native.inputs.size(); ++written) {
        if (site && written == operands_before) {
          if (site->kind == Kind::here_body)
            prepared = prepare_native_here_reception(*site, native.contract.here.front(), native.contract.result,
                                                     native.returns_managed_array);
          else
            forwarded = forwarded_here(*site);
        }
        const auto i = op.argument_order.empty() ? written : op.argument_order[written];
        const auto &input = native.inputs[i];
        const auto &source = op.argument(expr, i);
        const auto &actual = provider_operand(source, input);
        if (actual.type == Type::never) return abrupt_provider_call(std::move(op));
        const auto facts = extraction_.owner_facts(body_);
        auto argument = bind_provider_argument(facts, input, actual, form, source, owners);
        if (native.has_here() && input.borrows() && (input.type.kind == Type::array || input.type == Type::uint8)) {
          const auto owner = single_owner(actual, source.at);
          const auto placement = facts.owner_placement(owner);
          argument.native_regional_view = placement == OwnerPlacement::region;
          argument.native_lexical_view = placement == OwnerPlacement::lexical;
          if (!argument.native_regional_view && !argument.native_lexical_view && !facts.native_owner(owner))
            implementation_gap(source.at, "C here operation loan without a represented target owner");
        }
        op.arguments[i] = std::move(argument);
      }
      if (form.kind != Form::Kind::function)
        for (auto &input : replay_inputs(expr.at, deferred))
          record_foreign_call(body_, form.kind, deferred && supplied_group(), std::move(input));
      if (site) {
        const auto &contract = native.contract.here.front();
        const auto roles = here_input_roles(declarations(), contract, expr.at, true);
        expect(roles.size() == 1 && roles.front() != 0, expr.at, "native here loan needs a single declared input owner");
        const auto owner = owners.find(roles.front() - 1);
        expect(owner != owners.end(), expr.at, "native here loan needs the prepared actual owner");
        const std::optional actual_owner{owner->second};
        if (native.returns_managed_array) {
          const auto placement = owner_placement(*actual_owner);
          if (placement != OwnerPlacement::region &&
              !(placement == OwnerPlacement::lexical && site->kind == Kind::here_body))
            implementation_gap(expr.at, "native here managed offer without a represented backing");
        }
        if (site->kind != Kind::here_body) {
          if (!forwarded) forwarded = forwarded_here(*site);
          check_here_forwarding(*site, *forwarded, contract, std::span(&actual_owner, 1), {});
          op.here_arguments.emplace_back(CheckedOperation::ForwardedHere{forwarded->slot});
          auto inputs = replay_inputs(expr.at, deferred);
          if (deferred_binding_limit_)
            for (auto &input : inputs)
              if (!input.drain) input.opaque = true;
          body_.here_invocations.push_back({forwarded->slot, std::move(inputs), &expr});
          return op;
        }
        if (!prepared) prepared = prepare_native_here_reception(*site, contract, native.contract.result,
                                                               native.returns_managed_array);
        for (const auto &[written, at] : prepared->written_owners)
          if (written != *actual_owner) fail(*at, "here reception annotation names a different actual owner");
        const bool explicit_reception = site->receiving->shape != ReceivingHeader::Shape::ordered;
        auto supplied = finish_here_supply(std::move(prepared->lexical),
            {&expr, 0, explicit_reception, native.contract.result, {}, std::move(prepared->reception),
             {}, {}, {}, HereHandoff::native}, *site, contract, std::span(&actual_owner, 1));
        supplied.native_operands_before = operands_before;
        op.here_arguments.emplace_back(std::move(supplied));
      }
      return op;
    }

    static bool text_piece(const CheckedProgram &program, const Type &type) {
      return text_type(type) || program.builder_type(type);
    }

    std::optional<BuiltinOperation> selected_text_operation(const std::string &name) const {
      const auto primitive = names().intrinsic_operations.find(name);
      if (primitive == names().intrinsic_operations.end()) return {};
      if (primitive->second == COD_LANG_BUILDER_APPEND_EXPORT) return BuiltinOperation::builder_append;
      if (primitive->second == COD_LANG_BUILDER_APPEND_UTF8_SPAN_EXPORT)
        return BuiltinOperation::builder_append_utf8_span;
      if (primitive->second == COD_LANG_DECODE_UTF8_SPAN_EXPORT) return BuiltinOperation::decode_utf8_span;
      return text_access(primitive->second);
    }

    std::optional<BuiltinOperation> text_operation_site(const Expression &expr) const {
      if (expr.kind != Kind::call) return {};
      const auto selected = selected_text_operation(expr.text);
      if (!selected || visible_local(expr.text) || visible_here_formal(expr.text)) return {};
      return selected;
    }

    static void check_text_operation_input(const CheckedProgram &program, const OwnerFacts &facts,
                                           BuiltinOperation builtin, const Location &at, size_t index,
                                           const CheckedOperation &input) {
      const bool decode = builtin == BuiltinOperation::decode_utf8_span;
      if (decode || builtin == BuiltinOperation::builder_append || builtin == BuiltinOperation::builder_append_utf8_span) {
        if (index == 0 && decode) {
          if (input.type != Type::rune || !input.binding || input.read_only)
            fail(at, "UTF-8 decoding requires a writable Rune binding");
        } else if (index == 0) {
          const auto owner = single_owner(input, at);
          if (!program.builder_type(input.type) || input.read_only || facts.const_input_owner(owner))
            fail(at, "text append requires writable builder and owner access");
        } else if (builtin == BuiltinOperation::builder_append) {
          if (!text_piece(program, input.type)) fail(at, "text append requires a text piece");
          single_owner(input, at);
        } else if (index == (decode ? 3 : 1)) {
          if (input.type.kind != Type::array || program.arrays.at(input.type.identity).element != Type::uint8)
            fail(at, "UTF-8 span requires a byte array loan");
          single_owner(input, at);
        } else if (input.type != Type::uint64) {
          fail(at, "UTF-8 span bounds must have type UInt64");
        }
      } else if (index == 0) {
        if (!text_type(input.type)) fail(at, "text access requires a readable String");
        single_owner(input, at);
      } else if (input.type != Type::uint64) {
        fail(at, "text byte offset must have type UInt64");
      }
    }

    static void finish_text_operation(const Expression &expr, CheckedOperation &op, bool lexical_slice) {
      if (op.type == Type::never || op.builtin != BuiltinOperation::text_slice) return;
      expect(lexical_slice, expr.at, "seed needs a text slice owned by the enclosing full scope");
      op.view = op.read_only = true;
      op.owners.insert(0);
      op.text_allocation = CheckedOperation::TextAllocation{CheckedOperation::TextAllocation::text_slice};
    }

    std::variant<CheckedOperation, size_t> bind_text_operation(const Expression &expr, BuiltinOperation builtin,
                                                              std::vector<OperandRecipe> *recipes = nullptr) {
      PreparedTextOperation operation{{}, {}, !in_iteration() && !supplied_body()};
      auto &op = operation.operation;
      op.builtin = builtin;
      if (builtin == BuiltinOperation::builder_append)
        expect(expr.children.size() == 2 && !expr.has_here_body(), expr.at,
               "text append requires a builder and one text piece");
      else if (builtin == BuiltinOperation::decode_utf8_span) {
        expect(expr.children.size() == 4 && !expr.has_here_body(), expr.at,
               "UTF-8 decoding requires a Rune destination, two bounds and a byte array");
        op.type = Type::uint64;
      }
      else if (builtin == BuiltinOperation::builder_append_utf8_span) {
        expect(expr.children.size() == 4 && !expr.has_here_body(), expr.at,
               "UTF-8 append requires a builder, byte array and two bounds");
        op.type = Type::boolean;
      }
      else op.type = text_access_result(builtin, expr);
      if (bind_text_operands(expr, op, operation.operands, recipes,
          [&](size_t i, const CheckedOperation &input) {
            check_text_operation_input(declarations(), extraction_.owner_facts(body_), builtin,
                                       expr.children[i]->at, i, input);
          })) {
        recipes->push_back({&expr, std::move(operation)});
        return recipes->size() - 1;
      }
      finish_text_operation(expr, op, operation.lexical_slice);
      return std::move(op);
    }

    template <std::ranges::random_access_range Inputs>
    bool prepare_independent_arguments(const Expression &expr, const Inputs &inputs, CheckedOperation &call) {
      call.arguments.resize(inputs.size());
      for (size_t written = 0; written < inputs.size(); ++written) {
        const auto i = call.argument_order.empty() ? written : call.argument_order[written];
        const auto &type = inputs[i];
        const auto &source = call.argument(expr, i);
        const auto *literal = contextual_numeric_operand(source, type);
        const auto &value = literal ? *literal : inline_aggregate_type(type) ? bits_copy_operand(source) : extract(source);
        if (value.type == Type::never) {
          call.arguments[i] = {ArgumentMode::value, Type::never};
          std::vector<const Expression *> sources;
          std::vector<CheckedArgument> arguments;
          for (size_t reached = 0; reached <= written; ++reached) {
            const auto ordinal = call.argument_order.empty() ? reached : call.argument_order[reached];
            sources.push_back(&call.argument(expr, ordinal));
            arguments.push_back(std::move(call.arguments[ordinal]));
          }
          call.arguments = std::move(arguments);
          call.argument_sources = std::move(sources);
          call.argument_order.clear();
          call.type = Type::never;
          return false;
        }
        takes_complete_value(source, value, type);
        call.arguments[i] = {ArgumentMode::value, type};
      }
      return true;
    }

    CheckedOperation call_local(const Expression &expr, const LocalProcedure &local, bool region_receiver, bool deferred) {
      auto &known = extraction_.local_definitions_.at(local.definition);
      if (!known.body) {
        known.body = extraction_.bodies_.size();
        extraction_.add_outline(std::move(known.outline), {known.result});
      }
      const auto id = *known.body;
      const auto &callee = extraction_.bodies_.at(id);
      const auto &definition = *callee.outline;
      expect(!region_receiver && !expr.has_here_body() && expr.children.size() == definition.parameters.size(),
             expr.at, "lexical procedure call needs its declared positional arguments");
      if (form_.kind == Form::Kind::function) fail(expr.at, "a function cannot invoke a procedure");
      CheckedOperation op;
      op.type = *callee.instance.result.type;
      bind_bits_result(callee.instance.result, op);
      const auto inputs = definition.parameters | std::views::transform(&Parameter::type);
      if (!prepare_independent_arguments(expr, inputs, op)) return op;
      op.callee = id;
      BoundCall edge{&expr, id, {}};
      edge.replay = replay_inputs(expr.at, deferred);
      body_.calls.push_back(std::move(edge));
      return op;
    }

    static bool implicit_scope_call(const Expression &expr) {
      return expr.kind == Kind::value_call && expr.children.size() == 1 &&
             expr.children.front()->definition && expr.children.front()->definition->implicit_scope;
    }

    CheckedOperation call_shallow_spare(const Expression &expr, const Expression &member) {
      expect(!expr.has_here_body() && expr.children.size() == 2 && member.children.size() == 1, expr.at,
             "a shallow spare needs one whole array");
      const auto &receiver = *member.children.front();
      const auto &item = *expr.children[1];
      expect(item.kind != Kind::named_argument && !item.spread && !item.checked_ref_argument, item.at,
             "a shallow spare takes a positional whole-array argument");
      CheckedOperation op;
      op.argument_sources.emplace();
      op.argument_sources->push_back(&receiver);
      const auto &manager = ordinary_operand(receiver, OperandUse::ordinary_argument);
      if (manager.type == Type::never) {
        op.arguments.push_back({ArgumentMode::value, Type::never});
        return abrupt_place(std::move(op));
      }
      const auto &spares = extraction_.declarations_.shallow_array_spares_;
      const auto provider = spares.find(manager.type.identity);
      if (manager.type.kind != Type::product || !manager.view || manager.nullable_view || provider == spares.end())
        implementation_gap(member.at, "no linked shallow array handoff for the selected manager");
      const auto owner = single_owner(manager, receiver.at);
      expect(owner_placement(owner) == OwnerPlacement::region && allocator_for(owner), receiver.at,
             "a shallow handoff needs the manager's writable actual region");
      const auto &target = extraction_.method(provider->second);
      OrdinaryLoans loans;
      op.arguments.push_back(bind_ordinary_argument(target, 0, receiver, manager, true, false, false, loans));

      op.argument_sources->push_back(&item);
      const auto &selection = ordinary_operand(item, OperandUse::array_view);
      if (selection.type == Type::never) {
        op.arguments.push_back({ArgumentMode::value, Type::never});
        return abrupt_place(std::move(op));
      }
      expect(selection.type.kind == Type::array && selection.view && !selection.read_only &&
             !selection.nullable_view && selection.readiness != PayloadReadiness::raw_slot,
             item.at, "a shallow handoff needs a writable whole-array selection");
      expect(single_owner(selection, item.at) == owner, item.at,
             "a shallow handoff needs an array in the manager's actual owner");
      auto extent = selection;
      extent.type = raw_extent_type();
      extent.readiness = PayloadReadiness::ready;
      auto argument = bind_ordinary_argument(target, 1, item, extent, true, false, false, loans);
      argument.erase_array_extent = true;
      op.arguments.push_back(std::move(argument));
      op.type = Type::void_type;
      op.operand_type = Type::void_type;
      const auto callee = extraction_.demand_direct_body(provider->second, member.at, std::move(loans.placements));
      op.callee = callee;
      op.owner_arguments.push_back(owner);
      BoundCall edge{&expr, callee, call_allocators(target, loans)};
      edge.replay = replay_inputs(member.at, false);
      body_.calls.push_back(std::move(edge));
      return op;
    }

    CheckedOperation bind_function_invocation(const Expression &expr, const CheckedOperation &value,
                                              size_t first, CheckedOperation op) {
      expect(!expr.has_here_body(), expr.at, "a function value call has no here supplier");
      op.argument_sources.emplace();
      if (value.type == Type::never) {
        op.type = Type::never;
        return op;
      }
      expect(available_function_value(value), expr.at,
             "seed needs a fixed function value with independent scalar inputs and a scalar or void result");
      const auto operands = std::span(expr.children).subspan(first);
      expect(operands.size() == value.type.parameters.size() &&
             std::ranges::none_of(operands, [](const auto &arg) {
               return arg->kind == Kind::named_argument || arg->spread || arg->checked_ref_argument;
             }), expr.at, "function value invocation needs its declared positional arguments");
      for (const auto &operand : operands) op.argument_sources->push_back(operand.get());
      op.type = *value.type.target;
      bind_bits_result(op.type, op);
      prepare_independent_arguments(expr, value.type.parameters, op);
      return op;
    }

    CheckedOperation call_function_value(const Expression &expr) {
      const auto &source = *expr.children.front();
      CheckedOperation op;
      op.function_value_operand = &source;
      return bind_function_invocation(expr, extract(source), 1, std::move(op));
    }

    static bool guarded_full_scope(const Expression &expr) {
      if (expr.kind != Kind::conditional || !implicit_scope_call(*expr.children.at(1))) return false;
      const auto &alternative = *expr.children.at(2);
      return alternative.kind == Kind::block && alternative.children.empty();
    }

    size_t call_full_scope(const Expression &expr, std::optional<Type> destination = {}) {
      const auto &callable = *expr.children.front();
      const auto &source = *callable.definition;
      const bool lexical_call = !body_.outline || direct_scope_body() || body_.outline->here || delayed_supplier_body();
      expect(lexical_call && !source.case_scan_scope && source.parameters.empty(), expr.at,
             "seed needs a supported immediate full-scope call");
      const auto callee = extraction_.bodies_.size();
      extraction_.add_outline(outline(source), {});
      BoundCall edge{&expr, callee, {}};
      edge.pending_inputs = std::make_unique<PendingCallInputs>();
      edge.replay = replay_inputs(expr.at);
      edge.immediate_here = !deferred_binding_limit_ ||
          std::ranges::any_of(edge.replay, [](const ReplayInput &input) { return input.drain.has_value(); });
      edge.result_destination = std::move(destination);
      body_.calls.push_back(std::move(edge));
      record_open_replay_departure();
      return callee;
    }

    void prepare_scope_value(const Expression &expr, const Type &destination) {
      expect(scalar_type(destination), expr.at, "seed needs an independent scalar destination for a full scope");
      require_executable_expression(expr);
      call_full_scope(expr, destination);
    }

    static bool fixed_overload_inputs(const CheckedProgram &program, const CheckedMethod &method,
                                      const CheckedMethod &first) {
      const auto parameters = method.input_parameters();
      const auto first_parameters = first.input_parameters();
      const auto &roles = method.input_owners();
      const auto &first_roles = first.input_owners();
      // The selected view supplies these signatures. Whether the winning
      // method's body can use that view is checked when the body is demanded.
      if ((method.scope_inputs && !method.exception_initializer) ||
          !method.type_parameters.empty() || !method.here.empty() || parameters.size() != method.parameters.size() ||
          roles.size() != first_roles.size()) return false;
      for (size_t i = 0; i < roles.size(); ++i)
        if (roles[i].root || roles[i].explicit_parameter || roles[i].read_only != first_roles[i].read_only)
          return false;
      for (size_t i = 0; i < parameters.size(); ++i) {
        const auto &parameter = parameters[i];
        const auto &type = method.parameters[i];
        const auto mode = argument_mode(parameter);
        const auto &prior = first_parameters[i];
        if (parameter.automatic_conversion || parameter.not_init_ref || parameter.selects_caller_place() ||
            mode != argument_mode(prior)) return false;
        if (mode == ArgumentMode::value) {
          if (!program.bits_payload(type) && !program.selector_abstraction(type)) return false;
        } else if (mode == ArgumentMode::owning_exception) {
          if (type.kind != Type::exception || parameter.read_only != prior.read_only) return false;
        } else {
          const auto role = std::ranges::find(roles, parameter.owner, &OwnerParameter::name);
          const auto first_role = std::ranges::find(first_roles, prior.owner, &OwnerParameter::name);
          if (role == roles.end() || first_role == first_roles.end() ||
              role - roles.begin() != first_role - first_roles.begin() ||
              parameter.read_only != prior.read_only ||
              (!ordinary_loan(program, parameter, mode, type) &&
               !(role->read_only && readonly_selector_input(program, parameter, mode, type)))) return false;
        }
      }
      return true;
    }

    static bool c_string_literal(const Expression &source) {
      const auto &literal = ungrouped_expression(source);
      return literal.kind == Kind::string_literal && literal.text.find('\0') == std::string::npos;
    }

    static bool fits_numeric_formal(const CallNumeral &numeral, const Type &formal) {
      if (const auto *integer = std::get_if<IntegerNumeral>(&numeral))
        return contextual_integer_match(*integer, formal).has_value();
      return floating(formal) && floating_literal_bits(*std::get<const Expression *>(numeral), formal).has_value();
    }

    static CheckedOperation prepared_numeral(const Expression &source, const CallNumeral &numeral, const Type &formal) {
      if (formal.kind == Type::numeric_brand) fail(source.at, "numeric brand requires an explicit literal type");
      if (const auto *integer = std::get_if<IntegerNumeral>(&numeral)) {
        const auto bits = contextual_integer_match(*integer, formal);
        expect(bits.has_value(), source.at, "integer literal is outside the selected parameter type");
        CheckedOperation result;
        result.type = formal;
        result.scalar_literal = true;
        result.integer = *bits;
        return result;
      }
      expect(floating(formal), source.at, "floating literal requires a floating parameter type");
      return numeric_literal(*std::get<const Expression *>(numeral), formal);
    }

    static bool matches_fixed_inputs(const CheckedProgram &program, const CheckedMethod &method,
                                     std::span<const Type> types, bool widening, const Expression *call = nullptr,
                                     const CallNumerals *numerals = nullptr,
                                     const std::map<size_t, StaticArrayInputs> *arrays = nullptr) {
      for (size_t i = 0; i < types.size(); ++i) {
        if (arrays && arrays->contains(i)) continue;
        const auto mode = argument_mode(method.input_parameters()[i]);
        const auto &formal = method.parameters[i];
        if (numerals) {
          const auto literal = numerals->find(i);
          if (literal != numerals->end()) {
            if (call && (mode != ArgumentMode::value || !fits_numeric_formal(literal->second, formal))) return false;
            continue;
          }
        }
        if (types[i] == formal || (mode == ArgumentMode::borrowed_ref &&
            (widens_text(types[i], formal) || same_view_type(types[i], formal)))) continue;
        if (!widening) return false;
        if (mode == ArgumentMode::borrowed_ref && formal == Type::c_string && call &&
            types[i] == Type::string && c_string_literal(*call->children[i])) continue;
        if (mode == ArgumentMode::owning_exception && program.covers_exception_type(types[i], formal)) continue;
        if ((mode == ArgumentMode::value || readonly_selector_input(program, method.input_parameters()[i], mode, formal)) &&
            program.selector_abstraction(formal) &&
            program.conforms_to(types[i], formal)) continue;
        if (mode != ArgumentMode::value || !accepts_argument(types[i], formal, mode)) return false;
      }
      return true;
    }

    std::optional<Type> preferred_eager_builtin(const Expression &expr, std::string_view operation,
        std::span<const size_t> methods, const std::vector<Type> &actuals, const CallNumerals *numerals) const {
      if (!arithmetic_operation_name(operation))
        return {};
      const auto &program = declarations();
      const auto literal_at = [&](size_t i) {
        return numerals && numerals->contains(i);
      };
      for (size_t i = 0; i < actuals.size(); ++i)
        if (!literal_at(i) && !integral(actuals[i]) && !floating(actuals[i])) return {};

      struct BuiltinMatch { Type width; bool exact; };
      std::vector<BuiltinMatch> builtins;
      const auto add_builtin = [&](const Type &width) {
        const bool shadows = std::ranges::any_of(methods, [&](size_t id) {
          return std::ranges::all_of(extraction_.method(id).parameters, [&](const Type &formal) { return formal == width; });
        });
        if (shadows) return;
        bool exact = true;
        for (size_t i = 0; i < actuals.size(); ++i) {
          if (literal_at(i)) {
            const auto &literal = numerals->at(i);
            if (!fits_numeric_formal(literal, width)) return;
          } else {
            if (!widens(actuals[i], width)) return;
            exact &= actuals[i] == width;
          }
        }
        builtins.push_back({width, exact});
      };
      if (numerals) {
        for (const auto kind : {Type::uint8, Type::uint32, Type::uint64, Type::integer, Type::float32, Type::float64}) {
          const Type width{kind};
          const auto allowed = eager_types(operation, std::vector<Type>(actuals.size(), width));
          if (allowed.error.empty()) add_builtin(width);
        }
      } else {
        const auto builtin = eager_types(operation, actuals);
        if (builtin.error.empty()) add_builtin(builtin.operand);
      }
      if (builtins.empty()) return {};

      const auto matches_exactly = [&](size_t id) {
        return matches_fixed_inputs(program, extraction_.method(id), actuals, false, &expr, numerals);
      };
      const bool exact = std::ranges::any_of(builtins, &BuiltinMatch::exact) ||
                         std::ranges::any_of(methods, matches_exactly);
      std::erase_if(builtins, [&](const BuiltinMatch &candidate) { return exact && !candidate.exact; });
      if (builtins.empty()) return {};

      const auto preferred = [&](auto left_at, auto right_at) {
        bool narrower = false;
        for (size_t i = 0; i < actuals.size(); ++i) {
          if (literal_at(i)) continue;
          if (!widens(left_at(i), right_at(i))) return false;
          narrower |= left_at(i) != right_at(i);
        }
        return narrower;
      };
      const auto formal_at = [&](size_t id) {
        return [&, id](size_t i) -> const Type & { return extraction_.method(id).parameters[i]; };
      };
      const auto width_at = [](const Type &width) {
        return [&width](size_t) -> const Type & { return width; };
      };
      for (const auto &candidate : builtins) {
        const auto all_builtins = std::ranges::all_of(builtins, [&](const BuiltinMatch &other) {
          return candidate.width == other.width || preferred(width_at(candidate.width), width_at(other.width));
        });
        if (all_builtins && std::ranges::all_of(methods, [&](size_t id) {
              return (exact && !matches_exactly(id)) || preferred(width_at(candidate.width), formal_at(id));
            })) return candidate.width;
      }
      for (const auto id : methods)
        if ((!exact || matches_exactly(id)) && std::ranges::all_of(builtins, [&](const BuiltinMatch &candidate) {
              return preferred(formal_at(id), width_at(candidate.width));
            })) return {};
      fail(expr.at, "ambiguous builtin and declared methods for " + overload_name(expr, extraction_.method(methods.front())));
    }

    static const Expression &written_argument(const Expression &argument) {
      if (argument.kind == Kind::named_argument && argument.children.size() == 1)
        return *argument.children.front();
      return argument;
    }

    static std::string overload_name(const Expression &expr, const CheckedMethod &first) {
      const auto &source = *first.source;
      const auto &written = expr.kind == Kind::make_exception || expr.kind == Kind::make_object
          ? expr.annotation->name : expr.text;
      const std::string prefix = source.symbolic ? "@" : "";
      auto name = "'" + prefix + written + "'";
      if (source.name != written) name += " (canonical " + source.at.filename() + "::" + prefix + source.name + ")";
      return name;
    }

    static bool nominal_receiver_overload(const CheckedProgram &program, const CheckedMethod &method) {
      if (method.parameters.empty() || method.scope_inputs || method.interpretation ||
          !method.here.empty() || !method.type_bounds.empty() ||
          (!nominal_application(method.parameters.front()) && !program.member_application(method.parameters.front()))) return false;
      const auto formals = method.input_parameters();
      if (argument_mode(formals.front()) != ArgumentMode::borrowed_ref ||
          std::ranges::any_of(formals, [](const auto &formal) {
            return formal.automatic_conversion || formal.not_init_ref || formal.selects_caller_place();
          })) return false;
      for (size_t i = 1; i < formals.size(); ++i) {
        const auto mode = argument_mode(formals[i]);
        const auto &type = method.parameters[i];
        // Registration has checked the element mode and the shared
        // owner. Substitute the element from the actual receiver first.
        if (method.source->named_receiver && method.source->kind == Form::Kind::procedure &&
            formals.size() == 2 && (mode == ArgumentMode::borrowed_ref || mode == ArgumentMode::borrowed_ptr) &&
            Declarations::method_type_parameter(method, type)) continue;
        if ((mode != ArgumentMode::value || (!scalar_type(type) && !Declarations::method_type_parameter(method, type))) &&
            (mode != ArgumentMode::borrowed_ref || !formals[i].read_only || !text_type(type))) return false;
      }
      return true;
    }

    static bool uses_mode_receiver_matching(const Declarations &declarations, std::span<const size_t> candidates) {
      const auto &program = declarations.declarations_;
      return std::ranges::any_of(candidates, [&](size_t id) {
        const auto &method = declarations.method(id);
        return !fixed_overload_inputs(program, method, method);
      }) && std::ranges::all_of(candidates, [&](size_t id) {
        return nominal_receiver_overload(program, declarations.method(id));
      });
    }

    static bool scalar_generic_overload(const CheckedMethod &method) {
      return !method.type_parameters.empty() && !method.scope_inputs && !method.interpretation &&
          method.type_bounds.empty() && method.here.empty() && method.input_owners().empty() &&
          method.parameters.size() == method.input_parameters().size() &&
          std::ranges::all_of(method.source->type_parameters, [](const auto &parameter) {
            return parameter.element_modes == 0 && !parameter.default_type;
          }) &&
          std::ranges::all_of(method.input_parameters(), [](const auto &formal) {
            return argument_mode(formal) == ArgumentMode::value && !formal.automatic_conversion &&
                !formal.not_init_ref && !formal.selects_caller_place();
          }) &&
          std::ranges::all_of(method.parameters, [&](const auto &pattern) {
            return scalar_type(pattern) || Declarations::method_type_parameter(method, pattern);
          });
    }

    static std::optional<size_t> scalar_generic_binder(const CheckedMethod &method, const Type &type) {
      if (!Declarations::method_type_parameter(method, type)) return {};
      return std::ranges::find(method.type_parameters, type.name) - method.type_parameters.begin();
    }

    static bool variadic_method(const CheckedMethod &method) {
      const auto parameters = method.input_parameters();
      return !parameters.empty() && parameters.back().variadic;
    }

    bool supports_value_pack(const CheckedMethod &method) const {
      if (!variadic_method(method) || method.parameters.empty()) return false;
      const auto &element = method.parameters.back();
      const bool slice = element.kind == Type::abstract_type && element.identity == declarations().selector_abstractions.slice;
      return (element == Type::uint64 || slice) &&
          !method.source->c_linkage && !method.scope_inputs && method.here.empty() &&
          method.input_owners().empty() && method.type_parameters.empty() &&
          method.result.type && method.result.mode == ResultMode::value &&
          (*method.result.type == Type::void_type || scalar_type(*method.result.type)) &&
          std::ranges::all_of(std::span(method.parameters).first(method.parameters.size() - 1), scalar_type) &&
          std::ranges::all_of(method.input_parameters(), [](const auto &formal) {
            return argument_mode(formal) == ArgumentMode::value && !formal.automatic_conversion &&
                !formal.selects_caller_place() && !formal.not_init_ref;
          });
    }

    CheckedOperation bind_value_pack_call(const Expression &expr, size_t method, bool deferred,
                                          std::span<const CheckedOperation *const> prepared = {}) {
      const auto &target = extraction_.method(method);
      if (deferred || expr.has_here_body() || !supports_value_pack(target))
        implementation_gap(expr.at, "this variadic call profile");
      if (form_.kind == Form::Kind::function && target.source->kind != Form::Kind::function)
        fail(expr.at, "a function cannot invoke a procedure");
      using Operand = CheckedOperation::ValuePackCall::TailOperand;
      CheckedOperation op;
      auto plan = std::make_shared<CheckedOperation::ValuePackCall>();
      plan->fixed_count = target.parameters.size() - 1;
      plan->element = target.parameters.back();
      op.value_pack_call = plan;
      if (expr.children.size() < plan->fixed_count)
        fail(expr.at, "variadic call is missing a fixed argument");
      bool dynamic_count = false;
      for (size_t i = 0; i < expr.children.size(); ++i) {
        const auto &source = *expr.children[i];
        if (source.kind == Kind::named_argument || source.checked_ref_argument)
          implementation_gap(source.at, "a non-positional value-pack operand");
        if (i < plan->fixed_count && source.spread)
          fail(source.at, "a spread cannot supply a fixed argument");
        const auto &type = target.parameters[std::min(i, plan->fixed_count)];
        if (source.kind == Kind::empty_pack) {
          op.arguments.push_back({ArgumentMode::value, Type::void_type});
          plan->tail.push_back(Operand::empty);
          continue;
        }
        if (source.spread) {
          const auto &actual = extract(source, false, false, OperandUse::pack_spread);
          op.arguments.push_back({ArgumentMode::value, actual.type});
          if (actual.type == Type::never) {
            plan->tail.push_back(Operand::abrupt);
            return abrupt_place(std::move(op));
          }
          if (actual.type.kind == Type::arguments) {
            expect(*actual.type.target == type, source.at, "a forwarded pack needs the selected element type");
            plan->tail.push_back(Operand::forwarded);
          } else {
            expect(type == Type::uint64, source.at, "seed needs a forwarded pack for this expanded Slice operand");
            expect(actual.type.kind == Type::array && actual.view && !actual.mixed_view && !actual.nullable_view,
                   source.at, "an expanded value-pack operand needs a readable UInt64 array or pack");
            const auto &shape = declarations().arrays.at(actual.type.identity);
            expect(shape.element == type && shape.storage == PlaceKind::value, source.at,
                   "an expanded value-pack operand needs readable UInt64 elements");
            plan->tail.push_back(Operand::array);
          }
          record_exception_departure(ExceptionCategory::invalid_capacity);
          record_exception_departure(ExceptionCategory::out_of_memory);
          dynamic_count = true;
          continue;
        }
        const auto &actual = prepared.empty() ? ordinary_operand(source, OperandUse::ordinary_argument, &type)
                                              : *prepared[i];
        op.arguments.push_back({ArgumentMode::value, actual.type == Type::never ? actual.type : type});
        if (i >= plan->fixed_count) plan->tail.push_back(Operand::value);
        if (actual.type == Type::never) return abrupt_place(std::move(op));
        if (declarations().selector_abstraction(type)) {
          expect(actual.type == type || declarations().slice_value(actual.type), source.at,
                 "the selected Slice pack needs a builtin slice or an ordinary Slice value");
        } else takes_value(actual, type, source.at);
        if (i >= plan->fixed_count && dynamic_count)
          record_exception_departure(ExceptionCategory::invalid_capacity);
      }
      extraction_.require_callable_body(method, expr.at, false);
      const auto callee = extraction_.demand_direct_body(method, expr.at, {});
      BoundCall edge{&expr, callee, {}};
      edge.replay = replay_inputs(expr.at);
      body_.calls.push_back(std::move(edge));
      op.callee = callee;
      op.type = *target.result.type;
      return op;
    }

    std::optional<size_t> value_pack_method(const CheckedFamily &family) const {
      const auto selected = std::ranges::find_if(family.methods, [&](size_t id) {
        return variadic_method(extraction_.method(id));
      });
      return selected == family.methods.end() ? std::nullopt : std::optional{*selected};
    }

    std::optional<size_t> direct_value_pack_method(const Expression &expr, const CheckedFamily &family) const {
      const auto selected = value_pack_method(family);
      const bool expanded = std::ranges::any_of(expr.children, [](const auto &operand) {
        return written_argument(*operand).spread;
      });
      if (expanded && !selected)
        fail(expr.at, "runtime argument expansion requires a variadic method");
      if (!selected) return {};
      const bool fixed_arity = std::ranges::any_of(family.methods, [&](size_t id) {
        const auto &method = extraction_.method(id);
        return !variadic_method(method) && method.parameters.size() == expr.children.size();
      });
      return expanded || !fixed_arity ? selected : std::nullopt;
    }

    static bool has_variadic_tail(const Declarations &declarations, const CheckedFamily &family, size_t written) {
      return std::ranges::any_of(family.methods, [&](size_t id) {
        const auto &method = declarations.method(id);
        const auto inputs = method.input_parameters();
        return method.here.empty() && !inputs.empty() && inputs.back().variadic &&
            written >= inputs.size() - 1;
      });
    }

    static std::vector<size_t> overload_candidates(const Declarations &declarations, const Expression &expr,
                                                   const CheckedFamily &family, bool admits_mode_patterns = false,
                                                   std::optional<size_t> prepared_arity = {}) {
      for (const auto &operand : expr.children) {
        const auto &actual = written_argument(*operand);
        if (actual.kind == Kind::here_body)
          fail(actual.at, "seed needs a single selected declaration for this here literal");
      }
      if (std::ranges::any_of(expr.children, [](const auto &operand) {
            return written_argument(*operand).spread;
          })) implementation_gap(expr.at, "runtime argument expansion in an ordinary call");
      expect(!expr.has_here_body() && std::ranges::none_of(expr.children, [](const auto &operand) {
        return operand->kind == Kind::named_argument;
      }), expr.at, "seed needs positional operands for an ordinary overload");
      const auto definition = [&](size_t id) -> const CheckedMethod & { return declarations.method(id); };
      std::vector<size_t> candidates;
      for (const auto id : family.methods) {
        const auto &method = definition(id);
        // A concrete loan alone cannot settle a family with a bounded
        // alternative. Do not discard that alternative during filtering.
        if (family.methods.size() > 1 && !method.type_bounds.empty() && method.here.empty())
          implementation_gap(expr.at, "overload selection with bounded type parameters");
        if (std::ranges::any_of(method.input_parameters(), &Parameter::variadic)) continue;
        if (method.here.empty() && method.parameters.size() == prepared_arity.value_or(expr.children.size()))
          candidates.push_back(id);
      }
      if (candidates.empty()) {
        if (has_variadic_tail(declarations, family, expr.children.size()))
          implementation_gap(expr.at, "binding an ordinary variadic call");
        fail(expr.at, "no method with the written arity for " + overload_name(expr, definition(family.methods.front())));
      }
      if (!(admits_mode_patterns &&
            (uses_mode_receiver_matching(declarations, candidates) ||
             std::ranges::all_of(candidates, [&](size_t id) { return scalar_generic_overload(definition(id)); }))))
        for (const auto id : candidates) {
          const auto &method = definition(id);
          expect(fixed_overload_inputs(declarations.declarations_, method, method), expr.at,
                 "seed needs fixed ordinary overload inputs");
        }
      return candidates;
    }

    static std::optional<CallNumeral> bare_numeral(const Expression &source) {
      const auto &literal = ungrouped_expression(source);
      if (source.checked_ref_argument) return {};
      if (literal.kind == Kind::real) return &literal;
      if (literal.kind != Kind::integer) return {};
      const auto numeral = integer_numeral(literal.text);
      expect(numeral.has_value(), literal.at, "integer literal is outside the supported range");
      return *numeral;
    }

    static std::optional<CallNumeral> argument_numeral(const Declarations &declarations,
                                                       const Expression &source, std::span<const size_t> candidates,
                                                       size_t ordinal) {
      if (std::ranges::none_of(candidates, [&](size_t id) {
            const auto &method = declarations.method(id);
            return numeric_literal_type(method.parameters[ordinal]) &&
                argument_mode(method.input_parameters()[ordinal]) == ArgumentMode::value;
          })) return {};
      return bare_numeral(source);
    }

    struct SelectorOverload {
      size_t argument;
      size_t slice_method;
    };

    size_t select_mode_receiver(const Expression &expr, std::span<const size_t> candidates,
                                std::vector<const CheckedOperation *> &operands,
                                const CheckedOperation *prepared_first) {
      const auto &declarations = extraction_.declarations_;
      const auto &actual = prepared_first ? *prepared_first
          : ordinary_operand(*expr.children.front(), OperandUse::ordinary_argument);
      operands.resize(expr.children.size());
      operands.front() = &actual;
      struct ReceiverCandidate {
        size_t id;
        CheckedMethod signature;
        std::vector<Type> arguments;
      };
      std::vector<ReceiverCandidate> applicable;
      for (const auto id : candidates) {
        const auto &method = declarations.method(id);
        if (!actual.view || (actual.read_only && !method.input_parameters().front().read_only)) continue;
        auto arguments = declarations.mode_receiver_arguments(method, actual.type);
        if (!arguments) continue;
        auto signature = method;
        signature.parameters.front() = actual.type;
        for (size_t i = 1; i < signature.parameters.size(); ++i) {
          auto &formal = signature.parameters[i];
          formal = Declarations::apply_direct_types(method, formal, *arguments);
          formal.element_mode = ElementMode::unspecified;
          if (argument_mode(signature.input_parameters()[i]) == ArgumentMode::value && !scalar_type(formal))
            implementation_gap(expr.at, "a nonscalar value in a nominal receiver overload");
        }
        applicable.push_back({id, std::move(signature), std::move(*arguments)});
      }
      const auto no_match = [&] {
        fail(expr.at, "no applicable method for " + overload_name(expr, declarations.method(candidates.front())));
      };
      if (applicable.empty()) no_match();
      std::vector<Type> types(expr.children.size());
      types.front() = actual.type;
      CallNumerals numerals;
      for (size_t i = 1; i < expr.children.size(); ++i) {
        const auto &source = *expr.children[i];
        if (std::ranges::any_of(applicable, [&](const ReceiverCandidate &candidate) {
              return numeric_literal_type(candidate.signature.parameters[i]) &&
                  argument_mode(candidate.signature.input_parameters()[i]) == ArgumentMode::value;
            })) {
          if (const auto numeral = bare_numeral(source)) {
            numerals.emplace(i, *numeral);
            continue;
          }
        }
        const auto &operand = ordinary_operand(source, OperandUse::ordinary_argument);
        operands[i] = &operand;
        types[i] = operand.type;
      }
      std::erase_if(applicable, [&](const ReceiverCandidate &candidate) {
        return !matches_fixed_inputs(declarations.declarations_, candidate.signature, types, true, &expr, &numerals);
      });
      if (applicable.empty()) no_match();
      // Only the access pair admitted on the named product can have
      // both variants here. Choose before the result is consumed.
      if (prepared_first && !actual.read_only && applicable.size() == 2 &&
          applicable.front().signature.source->named_receiver && applicable.back().signature.source->named_receiver &&
          applicable.front().signature.result.nullable() && applicable.back().signature.result.nullable() &&
          applicable.front().signature.result.read_only != applicable.back().signature.result.read_only)
        std::erase_if(applicable, [](const auto &candidate) {
          return candidate.signature.input_parameters().front().read_only;
        });
      if (applicable.size() != 1) implementation_gap(expr.at, "overlapping nominal receiver overloads");
      auto &selected = applicable.front();
      for (const auto &[i, numeral] : numerals)
        operands[i] = &remember(*expr.children[i], prepared_numeral(*expr.children[i], numeral, selected.signature.parameters[i]));
      return selected.arguments.empty() ? selected.id
          : extraction_.specialize_arguments(module_, selected.id, std::move(selected.arguments), expr.at);
    }

    size_t select_supplied_overload(const Expression &expr, const CheckedFamily &family,
                                    std::vector<const CheckedOperation *> &operands) {
      const auto &supplier = *expr.children.back();
      if (supplier.receiving && supplier.receiving->from_for &&
          extraction_.declarations_.method(family.methods.front()).fixed_generator()) {
        // The attached supplier is not an ordinary input. Bind its
        // receiving list only after selecting the producer.
        std::optional<size_t> selected;
        for (const auto id : family.methods) {
          const auto &method = extraction_.declarations_.method(id);
          if (!method.fixed_generator())
            implementation_gap(expr.at, "overloaded for with a non-fixed generator family");
          if (method.input_parameters().size() != expr.children.size() - 1) continue;
          if (selected) implementation_gap(expr.at, "overloaded generators with the same input count");
          selected = id;
        }
        expect(selected.has_value(), expr.at, "no generator with this number of inputs");
        return *selected;
      }
      expect(expr.children.size() == 2 && supplier.definition && supplier.receiving &&
             supplier.receiving->shape == ReceivingHeader::Shape::ordered,
             supplier.at, "seed needs an ordered supplier and one ordinary operand for this overload");
      const auto &written = *expr.children.front();
      const auto &source = written_argument(written);
      auto &decls = extraction_.declarations_;
      const auto definition = [&](size_t id) -> const CheckedMethod & { return decls.method(id); };
      std::vector<size_t> candidates;
      for (const auto id : family.methods) {
        const auto &method = definition(id);
        if (method.here.size() != 1 || method.input_parameters().size() != 1) continue;
        const auto &formal = method.input_parameters().front();
        if (written.kind == Kind::named_argument && formal.name != written.text) continue;
        const auto &contract = method.here.front();
        if (contract.labelled || contract.inputs.size() != supplier.definition->parameters.size()) continue;
        if (formal.variadic || formal.automatic_conversion || formal.selects_caller_place() ||
            argument_mode(formal) != ArgumentMode::borrowed_ref || !method.type_bounds.empty())
          implementation_gap(written.at, "supplied overload outside the borrowed receiver profile");
        candidates.push_back(id);
      }
      const auto no_match = [&] {
        fail(expr.at, "no applicable method for " + overload_name(expr, definition(family.methods.front())));
      };
      if (candidates.empty()) no_match();
      const auto &actual = ordinary_operand(source, OperandUse::ordinary_argument);
      operands.push_back(&actual);
      std::erase_if(candidates, [&](size_t id) {
        const auto &method = definition(id);
        const auto &formal = method.input_parameters().front();
        if (!actual.view || (actual.read_only && !formal.read_only)) return true;
        return method.type_parameters.empty() ? actual.type != method.parameters.front()
                                             : !decls.matches_mode_receiver(method, actual.type);
      });
      if (candidates.empty()) no_match();

      const auto prefers = [&](size_t left_id, size_t right_id) {
        const auto &left = definition(left_id);
        const auto &right = definition(right_id);
        if (left.input_parameters().front().read_only || !right.input_parameters().front().read_only ||
            left.input_owners().size() != 1 || right.input_owners().size() != 1 ||
            !Declarations::implies_owners(left, right) || !Declarations::implies_owners(right, left) ||
            Declarations::rigid_type(left, left.parameters.front()) !=
                Declarations::rigid_type(right, right.parameters.front()) ||
            !std::ranges::equal(left.source->type_parameters, right.source->type_parameters, {},
                               &TypeParameter::element_modes, &TypeParameter::element_modes)) return false;
        const auto &a = left.here.front();
        const auto &b = right.here.front();
        if (!a.here.empty() || !b.here.empty() || a.feedback || b.feedback ||
            a.result != b.result || a.throws_root != b.throws_root ||
            a.throws_categories != b.throws_categories) return false;
        for (size_t i = 0; i < a.inputs.size(); ++i) {
          const auto &x = a.inputs[i];
          const auto &y = b.inputs[i];
          if (x.mode != y.mode || x.owner != y.owner ||
              Declarations::rigid_type(left, x.type) != Declarations::rigid_type(right, y.type) ||
              (x.read_only != y.read_only &&
               (x.read_only || !y.read_only || x.mode != ArgumentMode::borrowed_ref || x.owner != 1)))
            return false;
        }
        return true;
      };
      std::optional<size_t> selected;
      for (const auto id : candidates) {
        if (std::ranges::any_of(candidates, [&](size_t other) { return prefers(other, id); })) continue;
        if (selected) fail(expr.at, "ambiguous methods for " + overload_name(expr, definition(id)));
        selected = id;
      }
      if (!selected) no_match();
      return selected.value();
    }

    size_t select_scalar_generic_overload(const Expression &expr, const CheckedFamily &family,
                                          std::span<const size_t> candidates,
                                          std::vector<const CheckedOperation *> &operands,
                                          const CheckedOperation *prepared_first) {
      const auto &first = extraction_.method(candidates.front());
      for (const auto id : candidates) {
        const auto &method = extraction_.method(id);
        if (method.type_parameters.size() != first.type_parameters.size())
          implementation_gap(expr.at, "scalar generic overloads with different type parameters");
        for (size_t i = 0; i < first.parameters.size(); ++i)
          if (scalar_generic_binder(method, method.parameters[i]) != scalar_generic_binder(first, first.parameters[i]))
            implementation_gap(expr.at, "scalar generic overloads with different inferred inputs");
      }
      std::vector<Type> actuals;
      for (const auto &argument : expr.children) {
        if (bare_numeral(*argument))
          implementation_gap(argument->at, "untyped numerals in scalar generic overloads");
        const auto &operand = prepared_first && operands.empty() ? *prepared_first
            : ordinary_operand(*argument, OperandUse::ordinary_argument);
        if (!scalar_type(operand.type)) implementation_gap(argument->at, "nonscalar generic overload input");
        operands.push_back(&operand);
        actuals.push_back(operand.type);
      }
      // The signatures have the same binder relationships. Complete that
      // substitution once, then rank the independent concrete input types.
      auto arguments = extraction_.declarations_.infer_direct_types(first, first.parameters, actuals, expr.at);
      std::vector<CheckedMethod> signatures;
      std::vector<size_t> indices;
      for (const auto id : candidates) {
        auto signature = extraction_.method(id);
        for (auto &type : signature.parameters)
          type = Declarations::apply_direct_types(signature, type, arguments);
        indices.push_back(signatures.size());
        signatures.push_back(std::move(signature));
      }
      const auto selected = rank_completed_overload(declarations(), expr,
          overload_name(expr, extraction_.method(family.methods.front())), indices, actuals, nullptr, nullptr,
          [&](size_t index) -> const CheckedMethod & { return signatures[index]; });
      return extraction_.specialize_arguments(module_, candidates[selected], std::move(arguments), expr.at);
    }

    bool matches_mirrored_inputs(const CheckedMethod &method, std::span<const Type> types,
                                std::span<const CheckedOperation *const> operands, bool &runtime) const {
      const auto &program = declarations();
      for (const auto &[slot, constraint] : method.slice_parameters) {
        const auto &type = types[slot];
        if (!program.slice_value(type)) {
          if (!program.selector_abstraction(type) || type.identity == program.selector_abstractions.range)
            return false;
          runtime = true;
          continue;
        }
        const auto &fields = program.schemas.at(type.identity).fields;
        for (size_t i = 0; i < constraint.fields.size(); ++i) {
          const bool supplied = fields[i].type != Type::boolean;
          if (supplied != bool(constraint.supplied & (1u << i)) ||
              (constraint.fields[i] && *constraint.fields[i] != fields[i].type)) return false;
        }
        if (!operands[slot] || !operands[slot]->selector_inclusive) runtime = true;
        else if (*operands[slot]->selector_inclusive != constraint.stop_inclusive) return false;
      }
      return true;
    }

    size_t prepare_mirrored_dispatch(const Expression &expr, std::span<const size_t> candidates,
                                     std::span<const Type> types, std::vector<size_t> &dispatch) {
      const auto &program = declarations();
      const auto method_at = [&](size_t id) -> const CheckedMethod & { return extraction_.method(id); };
      const auto fallback = std::ranges::find_if(candidates, [&](size_t id) {
        return method_at(id).slice_parameters.empty();
      });
      if (fallback == candidates.end())
        implementation_gap(expr.at, "a forwarded selector calling a family without a covering slot");
      const auto &common = method_at(*fallback);
      for (const auto candidate : candidates) {
        const auto &method = method_at(candidate);
        if (!fixed_overload_inputs(program, method, common) || method.parameters != common.parameters ||
            method.source->c_linkage || method.source->kind != Form::Kind::function ||
            !method.result.type || method.result.mode != ResultMode::value ||
            method.result != common.result || (!scalar_type(*method.result.type) && *method.result.type != Type::void_type) ||
            std::ranges::any_of(method.input_owners(), [](const auto &owner) { return !owner.read_only; }) ||
            !matches_fixed_inputs(program, method, types, true))
          implementation_gap(expr.at, "forwarded mirrored methods with differing call preparation or results");
        if (candidate != *fallback) dispatch.push_back(candidate);
      }
      const auto overlaps = [](const CheckedMethod &left, const CheckedMethod &right) {
        for (const auto &[slot, constraint] : left.slice_parameters) {
          const auto other = right.slice_parameters.find(slot);
          if (other != right.slice_parameters.end() && !constraint.overlaps(other->second)) return false;
        }
        return true;
      };
      for (size_t i = 0; i < dispatch.size(); ++i) {
        const auto &left = method_at(dispatch[i]);
        for (const auto other : std::span(dispatch).subspan(i + 1)) {
          const auto &right = method_at(other);
          if (!overlaps(left, right) || left.refines_slice_constraints(right) || right.refines_slice_constraints(left))
            continue;
          auto intersection = left.slice_parameters;
          for (const auto &[slot, constraint] : right.slice_parameters) {
            const auto [position, inserted] = intersection.try_emplace(slot, constraint);
            if (inserted) continue;
            for (size_t field = 0; field < constraint.fields.size(); ++field)
              if (!position->second.fields[field]) position->second.fields[field] = constraint.fields[field];
          }
          if (std::ranges::none_of(dispatch, [&](size_t candidate) {
                return method_at(candidate).slice_parameters == intersection;
              }))
            implementation_gap(expr.at, "coverage of overlapping mirrored methods for a forwarded selector");
        }
      }
      const auto specificity = [&](size_t id) {
        size_t weight = 0;
        for (const auto &[slot, constraint] : method_at(id).slice_parameters)
          weight += 1 + std::ranges::count_if(constraint.fields, [](const auto &field) { return field.has_value(); });
        return weight;
      };
      std::ranges::stable_sort(dispatch, std::greater{}, specificity);
      return *fallback;
    }

    size_t select_overload(const Expression &expr, const CheckedFamily &family,
                           std::vector<const CheckedOperation *> &operands,
                           const CheckedOperation *prepared_first, const CheckedOperation &binding,
                           std::optional<SelectorOverload> &dispatch, bool &selected_nominal_receiver,
                           std::vector<size_t> &mirrored) {
      const auto arity = binding.argument_count(expr);
      auto candidates = overload_candidates(extraction_.declarations_, expr, family, true, arity);
      if (uses_mode_receiver_matching(extraction_.declarations_, candidates)) {
        selected_nominal_receiver = true;
        return select_mode_receiver(expr, candidates, operands, prepared_first);
      }
      if (scalar_generic_overload(extraction_.method(candidates.front())))
        return select_scalar_generic_overload(expr, family, candidates, operands, prepared_first);
      // Common preparation makes the same view/access checks apply to every
      // candidate. Select from the types of the ordered, already extracted operands.
      std::vector<Type> types;
      CallNumerals numerals;
      std::map<size_t, StaticArrayInputs> literal_arrays;
      types.resize(arity);
      operands.resize(arity);
      if (prepared_first) {
        operands[0] = prepared_first;
        types[0] = prepared_first->type;
      }
      for (size_t written = prepared_first ? 1 : 0; written < arity; ++written) {
        const auto i = written_formal(&binding, written);
        const auto &source = binding.argument(expr, i);
        const auto &site = ungrouped_expression(source);
        const auto head = static_array_element_head(site);
        if (static_array_site(site, head)) {
          auto input = prepare_static_array(site, head);
          std::erase_if(candidates, [&](size_t id) {
            const auto &definition = extraction_.method(id);
            const auto &formal = definition.parameters[i];
            return formal.kind != Type::array || !definition.input_parameters()[i].read_only ||
                   !fits_static_array(input, declarations().arrays.at(formal.identity));
          });
          literal_arrays.emplace(i, std::move(input));
          continue;
        }
        if (const auto numeral = argument_numeral(extraction_.declarations_, source, candidates, i)) {
          numerals.emplace(i, *numeral);
          continue;
        }
        const auto &arg = ordinary_operand(source, OperandUse::ordinary_argument);
        operands[i] = &arg;
        types[i] = arg.type;
      }
      bool runtime_mirrored = false;
      std::erase_if(candidates, [&](size_t id) {
        bool runtime = false;
        if (!matches_mirrored_inputs(extraction_.method(id), types, operands, runtime)) return true;
        runtime_mirrored |= runtime;
        return false;
      });
      const auto variadic_fallback = !binding.argument_sources &&
          has_variadic_tail(extraction_.declarations_, family, expr.children.size())
          ? value_pack_method(family) : std::nullopt;
      if (candidates.empty() && !variadic_fallback)
        fail(expr.at, "no applicable method for " + overload_name(expr, extraction_.method(family.methods.front())));
      if (runtime_mirrored) {
        if (!numerals.empty() || !literal_arrays.empty())
          implementation_gap(expr.at, "unresolved operands alongside a forwarded mirrored selector");
        return prepare_mirrored_dispatch(expr, candidates, types, mirrored);
      }
      const auto &selectors = declarations().selector_abstractions;
      std::optional<size_t> axis;
      for (size_t i = 0; i < types.size(); ++i) {
        if (types[i].kind != Type::abstract_type || types[i].identity != selectors.axis) continue;
        if (std::ranges::none_of(candidates, [&](size_t id) {
              const auto &formal = extraction_.method(id).parameters[i];
              return formal.kind == Type::abstract_type &&
                  (formal.identity == selectors.range || formal.identity == selectors.slice);
            })) continue;
        if (axis) implementation_gap(expr.at, "dispatch from multiple abstract selector arguments");
        axis = i;
      }
      const auto rank = [&] {
        return rank_overload(extraction_.declarations_, expr, family.methods.front(), candidates, types,
                             numerals.empty() ? nullptr : &numerals,
                             literal_arrays.empty() ? nullptr : &literal_arrays, variadic_fallback);
      };
      if (axis) types[*axis] = {Type::abstract_type, "Range", selectors.range};
      const auto selected = rank();
      const auto &method = extraction_.method(selected);
      if (axis) {
        types[*axis] = {Type::abstract_type, "Slice", selectors.slice};
        const auto slice = rank();
        if (slice != selected) {
          const auto &alternative = extraction_.method(slice);
          if (variadic_method(method) || variadic_method(alternative))
            implementation_gap(expr.at, "dispatch between fixed and variadic methods from a forwarded selector");
          const auto independent = [&](const CheckedMethod &target) {
            return !target.source->c_linkage && target.here.empty() && target.input_owners().empty() &&
                target.type_parameters.empty() && target.result.type && target.result.mode == ResultMode::value &&
                (scalar_type(*target.result.type) || *target.result.type == Type::void_type) &&
                std::ranges::all_of(target.input_parameters(), [](const auto &parameter) {
                  return argument_mode(parameter) == ArgumentMode::value;
                });
          };
          expect(independent(method) && independent(alternative) && method.source->kind == alternative.source->kind &&
                 method.result.type == alternative.result.type, expr.at,
                 "selector overloads need a common independent call result in the seed");
          for (size_t i = 0; i < types.size(); ++i) if (i != *axis)
            expect(method.parameters[i] == alternative.parameters[i], expr.at,
                   "selector overloads need the same preparation for the other arguments");
          dispatch = SelectorOverload{*axis, slice};
        }
      }
      const bool packs = variadic_method(method);
      if (packs && !literal_arrays.empty())
        fail(binding.argument(expr, literal_arrays.begin()->first).at,
             "an unexpanded array cannot supply a scalar pack operand");
      for (const auto &[i, numeral] : numerals) {
        const auto ordinal = packs ? std::min(i, method.parameters.size() - 1) : i;
        const auto &source = binding.argument(expr, i);
        operands[i] = &remember(source, prepared_numeral(source, numeral, method.parameters[ordinal]));
      }
      for (const auto &[i, input] : literal_arrays)
        operands[i] = &remember_static_array(binding.argument(expr, i), input, method.parameters[i]);
      return selected;
    }

    static size_t rank_overload(const Declarations &declarations, const Expression &expr, size_t first_in_family,
                                std::vector<size_t> candidates, std::span<const Type> types,
                                const CallNumerals *numerals = nullptr,
                                const std::map<size_t, StaticArrayInputs> *arrays = nullptr,
                                std::optional<size_t> variadic_fallback = {}) {
      const auto definition = [&](size_t id) -> const CheckedMethod & { return declarations.method(id); };
      const auto call_name = [&] { return overload_name(expr, definition(first_in_family)); };
      const auto &program = declarations.declarations_;
      for (size_t i = 0; i < types.size(); ++i) {
        if (!program.selector_abstraction(types[i])) continue;
        if (std::ranges::any_of(candidates, [&](size_t id) {
              const auto &formal = definition(id).parameters[i];
              return argument_mode(definition(id).input_parameters()[i]) == ArgumentMode::value &&
                  formal != types[i] && program.conforms_to(formal, types[i]);
            })) implementation_gap(expr.at, "overload selection from an abstract selector's actual type");
      }
      // A type-incompatible signature cannot change operand preparation.
      // Keep possible lossless conversions until the ordinary ranking phase.
      std::erase_if(candidates, [&](size_t id) {
        return !matches_fixed_inputs(program, definition(id), types, true, &expr, numerals, arrays);
      });
      if (candidates.empty()) {
        if (variadic_fallback) return *variadic_fallback;
        fail(expr.at, "no applicable method for " + call_name());
      }
      const auto &first = definition(candidates.front());
      // A scalar sum constructor's owner comes from the make destination,
      // independently of the explicit operands used to select the overload.
      const bool sum_destination = first.sum_initializer && !program.sums.at(first.sum_initializer->sum).has_reference_fields;
      if (!sum_destination)
        for (const auto id : std::span(candidates).subspan(1))
          expect(fixed_overload_inputs(program, definition(id), first), expr.at,
                 "seed needs possibly applicable overloads with common input modes, access and owner roles");
      return rank_completed_overload(program, expr, call_name(), candidates, types, numerals, arrays, definition);
    }

    template <typename MethodAt>
    static size_t rank_completed_overload(const CheckedProgram &program, const Expression &expr, const std::string &call_name,
        std::span<const size_t> candidates, std::span<const Type> types, const CallNumerals *numerals,
        const std::map<size_t, StaticArrayInputs> *arrays, MethodAt definition) {
      for (const bool widening : {false, true}) {
        std::vector<size_t> applicable;
        for (const auto id : candidates)
          if (matches_fixed_inputs(program, definition(id), types, widening, &expr, numerals, arrays)) applicable.push_back(id);
        if (applicable.empty()) continue;
        std::optional<size_t> best;
        for (const auto id : applicable) {
          const auto &method = definition(id);
          const bool dominated = std::ranges::any_of(applicable, [&](size_t other) {
            const auto &alternative = definition(other);
            const auto refines = [&](const CheckedMethod &narrow, const CheckedMethod &broad) {
              return narrow.refines_slice_constraints(broad) &&
                     matches_fixed_inputs(program, broad, narrow.parameters, widening, nullptr, numerals, arrays);
            };
            return refines(alternative, method) && !refines(method, alternative);
          });
          if (dominated) continue;
          if (best)
            fail(expr.at, "ambiguous methods for " + call_name + ": " +
                 location_text(definition(*best).source->at) + " " + location_text(method.source->at));
          best = id;
        }
        if (!best) fail(expr.at, "no unique most-specific method for " + call_name);
        return *best;
      }
      fail(expr.at, "no applicable method for " + call_name);
    }

    static std::vector<const Expression *> bind_named_actuals(const Expression &call, const CheckedMethod &method,
                                                              CheckedOperation &operation) {
      const auto written = std::span(call.children).first(call.children.size() - call.has_here_body());
      const auto &formals = method.source->parameters;
      const auto here_count = method.here.size();
      std::vector<const Expression *> actuals(formals.size());
      size_t next = 0;
      bool named_suffix = false;
      if (call.has_here_body()) {
        expect(here_count != 0, call.children.back()->at, "a here literal requires a here parameter");
        actuals[next++] = call.children.back().get();
      }
      for (const auto &argument : written) {
        const Expression *actual = &written_argument(*argument);
        size_t slot = next;
        if (argument->kind == Kind::named_argument) {
          const auto formal = std::ranges::find(formals, argument->text, &Parameter::name);
          if (formal == formals.end()) fail(argument->at, "unknown argument label '" + argument->text + "'");
          expect(argument->children.size() == 1, argument->at, "seed needs an explicit operand for this call");
          slot = static_cast<size_t>(formal - formals.begin());
          named_suffix |= slot != next;
        } else if (named_suffix) {
          fail(argument->at, "an argument after a reordered label must name its parameter");
        }
        expect(slot < actuals.size(), argument->at, "too many ordinary call arguments");
        if (actuals[slot]) fail(argument->at, "duplicate argument for '" + formals[slot].name + "'");
        if (actual->kind == Kind::here_body) {
          expect(slot < here_count, actual->at, "a here literal requires a here parameter");
        } else require_executable_expression(*argument, slot < here_count ? OperandUse::expression
                                                                         : OperandUse::ordinary_argument);
        actuals[slot] = actual;
        if (slot == next) ++next;
        if (slot >= here_count) operation.argument_order.push_back(slot - here_count);
      }
      for (size_t i = 0; i < actuals.size(); ++i)
        if (!actuals[i]) fail(call.at, "missing argument for '" + formals[i].name + "'");
      if (std::ranges::is_sorted(operation.argument_order)) operation.argument_order.clear();
      operation.argument_sources.emplace(actuals.begin() + here_count, actuals.end());
      actuals.resize(here_count);
      return actuals;
    }

    static std::vector<const Expression *> bind_ordinary_actuals(const Expression &expr, const CheckedMethod &method,
                                                                  CheckedOperation &operation) {
      if (std::ranges::any_of(expr.children, [](const auto &actual) {
            return written_argument(*actual).spread;
          })) implementation_gap(expr.at, "runtime argument expansion in an ordinary call");
      if (!method.input_parameters().empty() && method.input_parameters().back().variadic)
        implementation_gap(expr.at, "binding an ordinary variadic call");
      if (!method.here.empty() || std::ranges::any_of(expr.children, [](const auto &actual) {
            return actual->kind == Kind::named_argument;
          })) return bind_named_actuals(expr, method, operation);
      for (const auto &argument : expr.children) {
        const auto &actual = written_argument(*argument);
        if (actual.kind == Kind::here_body) fail(actual.at, "a here literal requires a here parameter");
      }
      const auto count = operation.argument_sources ? operation.argument_sources->size() : expr.children.size();
      expect(!expr.has_here_body() && method.input_parameters().size() == count,
             expr.at, "ordinary call arguments do not match the selected declaration");
      return {};
    }

    static Expr caller_slice_operand(const Expression &source, const Location &call) {
      // These expressions need no activation-local storage or control destination.
      // A separate operand occurrence lets each omission bind in its own caller.
      const bool simple = source.kind == Kind::slice_value || source.kind == Kind::grouped ||
          source.kind == Kind::integer || source.kind == Kind::name || source.kind == Kind::call ||
          (source.kind == Kind::typed_expression && source.declaration_kind.empty() && source.owner_name.empty());
      if (!simple || source.spread || source.checked_ref_argument || source.lexical_symbol_call ||
          source.preceding_operator || source.collection_membership_syntax || source.indexed_write_syntax)
        implementation_gap(call, "this operand in a caller-context parameter default");
      auto operand = std::make_unique<Expression>();
      operand->kind = source.kind;
      operand->at = source.at;
      operand->span = source.span;
      operand->text = source.text;
      operand->annotation = source.annotation;
      operand->selector_fields = source.selector_fields;
      for (const auto &child : source.children) operand->children.push_back(caller_slice_operand(*child, call));
      return operand;
    }

    bool prepare_group_default(const Expression &call, const CheckedFamily &family, CheckedOperation &operation) {
      const auto count = call.children.size();
      const auto optional_header = std::ranges::find_if(family.methods, [&](size_t id) {
        const auto &header = extraction_.method(id).source->group_parameters;
        return header && count < header->size() &&
            std::ranges::all_of(std::span(*header).subspan(count), [](const Parameter &parameter) {
              return parameter.default_initializer.has_value();
            });
      });
      if (optional_header == family.methods.end()) return false;
      const auto &method = extraction_.method(*optional_header);
      const auto &header = method.source->group_parameters;
      if (preparing_caller_default_ || count != 0 || header->size() != 1 || !method.here.empty() ||
          argument_mode(header->front()) != ArgumentMode::value ||
          method.parameters.front().kind != Type::abstract_type ||
          method.parameters.front().identity != declarations().selector_abstractions.slice ||
          !std::ranges::all_of(family.methods, [&](size_t id) {
            return extraction_.method(id).source->group_parameters == header;
          })) implementation_gap(call.at, "this grouped call with an omitted parameter");
      const auto &recipe = *header->front().default_initializer;
      const auto &block = *recipe.syntax;
      if (recipe.context != Parameter::Default::Context::caller || block.children.size() != 1 ||
          block.children.front()->kind != Kind::return_value || block.children.front()->children.size() != 1)
        implementation_gap(call.at, "this parameter default in a grouped call");
      const auto &value = *block.children.front()->children.front();
      if (ungrouped_expression(value).kind != Kind::slice_value)
        implementation_gap(call.at, "a grouped default that does not directly return a Slice");
      auto operand = caller_slice_operand(value, call.at);
      operation.argument_sources.emplace(1, operand.get());
      extraction_.caller_default_operands_.push_back(std::move(operand));
      return true;
    }

    HereFormal forwarded_here(const Expression &actual) {
      require_executable_expression(actual);
      const auto *source = actual.kind == Kind::name && !visible_local(actual.text) ? find_here(actual) : nullptr;
      expect(source, actual.at, "seed needs an attached here body or an enclosing here formal");
      return *source;
    }

    static void check_here_forwarding(const Expression &actual, const HereFormal &source,
                                      const CheckedHereContract &contract, std::span<const std::optional<size_t>> offered,
                                      std::optional<size_t> result_owner) {
      const auto &supplied = *source.contract;
      const bool compatible_failures = contract.throws_root ||
          (!supplied.throws_root && std::ranges::includes(contract.throws_categories, supplied.throws_categories));
      using Component = CheckedHereContract::Component;
      expect(invocation_type(supplied) == invocation_type(contract) && compatible_failures &&
             std::ranges::equal(supplied.inputs, contract.inputs, {}, &Component::label, &Component::label) &&
             supplied.result.mode == contract.result.mode && supplied.result.read_only == contract.result.read_only,
             actual.at, "forwarded here formal has a different invocation contract");
      const bool matches_offers = std::ranges::equal(source.offer_owners, offered,
          [](size_t bound, const auto &prepared) { return prepared == bound; });
      expect(matches_offers && contract.result.owner != 0 && source.result_owner == result_owner, actual.at,
             "forwarded here formal has a different actual owner");
    }

    void prepare_here_arguments(const Expression &call, const CheckedMethod &method,
                                std::span<const Expression *const> actuals,
                                const std::map<size_t, size_t> &ordinary_owners, CheckedOperation &operation,
                                bool deferred) {
      for (size_t slot = 0; slot < actuals.size(); ++slot) {
        const auto &actual = ungrouped_expression(*actuals[slot]);
        const auto &contract = method.here[slot];
        const auto prepared_owner = [&](std::optional<size_t> role) -> std::optional<size_t> {
          if (!role || *role == 0) return {};
          const auto prepared = ordinary_owners.find(*role - 1);
          expect(prepared != ordinary_owners.end(),
                 actual.at, "here loan needs a prepared actual owner");
          return prepared->second;
        };
        std::vector<std::optional<size_t>> offered;
        for (const auto role : here_input_roles(declarations(), contract, actual.at))
          offered.push_back(prepared_owner(role));
        const auto result_owner = prepared_owner(contract.result.owner);
        expect(!result_owner || !is_symbol_owner(*result_owner, declarations().symbols.size()),
               actual.at, "here feedback needs an established ordinary result owner");
        if (actual.kind == Kind::here_body) {
          const auto break_owner = method.result.borrowed() ? std::optional{single_owner(operation, actual.at)}
                                                             : std::nullopt;
          operation.here_arguments.emplace_back(
              supply_here(call, actual, slot, contract, offered, method.result, break_owner, result_owner, deferred,
                          (replay_departures_ || direct_scope_body()) && replay_reachable() &&
                          !deferred && !deferred_binding_limit_ &&
                          tracks_receiver_exits(declarations(), method)));
          continue;
        }
        const auto source = forwarded_here(actual);
        check_here_forwarding(actual, source, contract, offered, result_owner);
        operation.here_arguments.emplace_back(CheckedOperation::ForwardedHere{source.slot});
      }
    }

    enum class CallSite { value, statement, discarded, region_binding, exception_source, deferred };

    void require_deferred_loan(const CheckedOperation &actual, const Location &at) const {
      expect(!actual.binding || !body_.iteration_bindings.contains(*actual.binding), at,
             "a deferred call cannot retain an iteration-local place");
      if (actual.owners.size() == 1 && body_.instance.frame.exception_backings.contains(*actual.owners.begin()))
        implementation_gap(at, "retaining a named exception loan in a deferred call");
      if (actual.exception_owner)
        expect(std::ranges::find(catches_, *actual.exception_owner, &ActiveCatch::place) == catches_.end(), at,
               "a deferred call cannot retain a catch-local exception holder");
      if (in_iteration())
        expect(std::ranges::none_of(actual.owners, [&](size_t owner) {
          return is_symbol_owner(owner, declarations().symbols.size());
        }), at, "seed needs a deferred loan whose owner remains live after the iteration");
    }

    void require_supplier_defer_argument(const Expression &operand, const CheckedArgument &argument) const {
      if (argument.mode == ArgumentMode::value) {
        expect(declarations().bits_payload(argument.type), operand.at,
               "seed needs a saved bits argument for this supplier defer");
        return;
      }
      const auto &outline = *body_.outline;
      const auto &supplier = extraction_.bodies_.at(outline.supplier);
      const auto &actual = body_.instance.operations.at(&operand);
      const bool native_loan = argument.mode == ArgumentMode::borrowed_handle && native_handle_view(actual);
      if (!native_loan && !argument.binding_slot && ungrouped_expression(operand).kind == Kind::name &&
          actual.binding && supplier_lived_receivers_.contains(*actual.binding)) return;
      expect(!argument.binding_slot && actual.view && !actual.mixed_view &&
             (native_loan || declarations().bits_payload(argument.type) || argument.type.kind == Type::array),
             operand.at, "seed needs a supplier-lived target for a deferred loan");
      // Ordinary argument preparation already supplies the selected pair.
      if (!native_loan && argument.prepares_reference_owner && actual.prepared_reference) return;
      if (actual.place) {
        const auto capture = std::ranges::find(outline.captures, actual.place,
            [](const Capture &capture) { return capture.received.place; });
        if (capture != outline.captures.end())
          expect(!supplier.iteration_bindings.contains(capture->source.binding), operand.at,
                 "a supplier defer cannot retain an iteration-local place");
      }
      if (actual.owners.size() == 1 && *actual.owners.begin() < null_target) {
        const auto role = null_target - 1 - *actual.owners.begin();
        if (role < outline.owners.size() && outline.owners[role] &&
            (!native_loan || !is_symbol_owner(*outline.owners[role], declarations().symbols.size()))) return;
      }
      implementation_gap(operand.at, "seed needs a supplier-lived target for a deferred loan");
    }

    void require_supplier_defer_arguments(const Expression &call, const CheckedOperation &invocation) const {
      for (size_t i = 0; i < invocation.arguments.size(); ++i)
        require_supplier_defer_argument(invocation.argument(call, i), invocation.arguments[i]);
    }

    static size_t ordinary_borrow_role(const CheckedProgram &program, const CheckedMethod &target, size_t index,
                                       const CheckedOperation &arg, const Expression &source, bool aggregate_loan) {
      const auto &parameter = target.input_parameters()[index];
      const auto mode = argument_mode(parameter);
      const auto &formal = target.parameters.at(index);
      const auto &roles = target.input_owners();
      const auto role = std::ranges::find(roles, parameter.owner, &OwnerParameter::name);
      const bool native_handle = mode == ArgumentMode::borrowed_handle && formal.kind == Type::native_handle;
      const bool text_loan = mode == ArgumentMode::borrowed_ref &&
          (widens_text(arg.type, formal) ||
           (formal == Type::c_string && arg.type == Type::string && c_string_literal(source)));
      expect(role != roles.end() && (!role->root || (target.structural_owner && role->structural_root)) &&
             !role->explicit_parameter &&
             !parameter.not_init_ref && (!parameter.selects_caller_place() || parameter.selects_caller_ref_slot()) &&
             (native_handle || aggregate_loan || ordinary_loan(program, parameter, mode, formal)) &&
             (arg.type == formal || text_loan || (mode == ArgumentMode::borrowed_ptr && arg.type == Type::null_ref)) &&
             (parameter.read_only || !arg.read_only),
             source.at, "seed needs the declared ordinary borrow and access");
      return static_cast<size_t>(role - roles.begin());
    }

    static CheckedArgument::ReferencePreparation ordinary_reference(const Parameter &parameter, const Expression &source,
                                                                   const CheckedOperation &operand) {
      using Preparation = CheckedArgument::ReferencePreparation;
      const auto mode = argument_mode(parameter);
      const bool selects_ref = (mode == ArgumentMode::borrowed_ref || mode == ArgumentMode::borrowed_read) &&
                               !parameter.selects_caller_place();
      if (const auto &check = source.checked_ref_argument) {
        expect(selects_ref, *check, "a checked ref selection requires an ordinary ref formal");
        expect(operand.type == Type::never || (operand.view && !operand.mixed_view), *check,
               "a checked ref selection requires a target view");
        if (operand.targets.contains(null_target)) return Preparation::checked;
      }
      return selects_ref ? Preparation::direct : Preparation::operation_default;
    }

    struct OrdinaryLoan {
      size_t role, operand;
      std::optional<size_t> owner;
      bool aggregate;
    };

    static bool prepares_reference_owner(const Expression &source, const CheckedOperation &arg, ArgumentMode mode) {
      return mode != ArgumentMode::value &&
          (arg.prepared_reference || (source.kind == Kind::symbol && arg.view && arg.symbol));
    }

    static void record_prepared_owner(OrdinaryLoans &loans, size_t role, size_t operand, const Location &at) {
      expect(!loans.owners.contains(role) && loans.prepared_owners.try_emplace(role, operand).second,
             at, "seed needs a separate ordinary owner role for a prepared reference");
    }

    static void record_ordinary_owner(const CheckedProgram &program, const CheckedMethod &target, const OwnerFacts &facts,
                                      OrdinaryLoan loan, const CheckedArgument &argument, bool deferred,
                                      const Location &at, OrdinaryLoans &loans) {
      if (!loan.owner) {
        expect(!loan.aggregate, at, "seed needs an admitted actual placement for an aggregate loan");
        record_prepared_owner(loans, loan.role, loan.operand, at);
        return;
      }
      const auto &role = target.input_owners()[loan.role];
      const bool exception_loan = materialized_exception(argument.type);
      const auto owner = *loan.owner;
      if (owner == static_literal_owner && !role.read_only)
        fail(at, "the 'static' literal owner requires a readonly owner parameter");
      if (owner == host_arguments_owner && !role.read_only)
        fail(at, "host arguments require a readonly owner parameter");
      if ((argument.type.kind == Type::array || argument.type.kind == Type::product) && facts.native_owner(owner)) {
        expect(role.read_only, at, "the native 'handle' owner cannot supply an allocating owner role");
        loans.placements.emplace(input_owner(loan.role), OwnerPlacement::native);
      }
      if (role.structural_root)
        expect(!deferred && facts.owner_placement(owner) == OwnerPlacement::region, at,
               "seed needs a synchronous structural receiver in its actual region");
      if (exception_loan || facts.frame.exception_backings.contains(owner))
        expect(!deferred && !target.source->c_linkage && role.read_only &&
               target.here.empty() && !target.result.borrowed(),
               at, "seed needs a synchronous exception loan with a const owner");
      if (argument.mode == ArgumentMode::borrowed_handle && argument.type.kind == Type::native_handle &&
          !role.read_only && facts.const_input_owner(owner))
        fail(at, "const owner cannot supply a writable native handle owner");
      if (program.builder_type(argument.type) && !role.read_only && facts.const_input_owner(owner))
        fail(at, "const owner cannot supply a writable builder owner");
      const bool result_owner = target.result.owner == role.name;
      const bool array_result = result_owner && target.result.mode == ResultMode::borrowed_ref &&
          target.result.type && target.result.type->kind == Type::array;
      const bool static_array_result = array_result && owner == static_literal_owner && target.result.read_only;
      const auto placement = facts.owner_placement(owner);
      if (result_owner && borrowed_bits_product(program, target.result) && ordinary_loan_callable(target)) {
        if (!role.read_only && !facts.allocator_for(owner))
          fail(at, "const owner cannot supply an allocating result owner");
        if (placement == OwnerPlacement::lexical)
          loans.placements.emplace(input_owner(loan.role), *placement);
      }
      const bool lexical_array_result = array_result && placement == OwnerPlacement::lexical &&
          intrinsic_scalar_array(program, *target.result.type);
      const bool placed_region_result = result_owner && regional_place_result(program, target) &&
          placement == OwnerPlacement::region;
      if (argument.type.kind == Type::raw_extent || (result_owner && target.result.fitted_extent()) ||
          placed_region_result || (array_result && !static_array_result && !lexical_array_result)) {
        expect(!deferred && !target.source->c_linkage && target.here.empty() &&
               placement == OwnerPlacement::region, at,
               "seed needs a synchronous bounded extent or array result in a selected region");
        loans.placements.emplace(input_owner(loan.role), OwnerPlacement::region);
        if (array_result || placed_region_result) {
          expect(ordinary_loan_callable(target), at, "seed needs an ordinary call for a regional borrowed result");
          loans.regional_borrowed_result = true;
        }
      }
      if (lexical_array_result) {
        expect(!deferred && ordinary_loan_callable(target), at,
               "seed needs an ordinary synchronous call for a lexical borrowed array result");
        loans.placements.emplace(input_owner(loan.role), OwnerPlacement::lexical);
        loans.lexical_array_result = true;
      }
      if (placement == OwnerPlacement::region &&
          regional_target_input(target, target.input_parameters()[loan.operand], argument.type))
        loans.placements.emplace(input_owner(loan.role), *placement);
      // A ref var array transports the caller's slot. Its selected rows
      // still need the actual placement when lent to another call.
      if (argument.binding_slot && !deferred && placement == OwnerPlacement::region &&
          ordinary_loan_callable(target) && named_array(program, argument.type) &&
          program.arrays.at(argument.type.identity).storage == PlaceKind::value)
        loans.placements.emplace(input_owner(loan.role), *placement);
      if (argument.type.kind == Type::array && !argument.binding_slot && ordinary_loan_callable(target) &&
          (argument.mode == ArgumentMode::borrowed_read || argument.mode == ArgumentMode::borrowed_ref)) {
        const auto &array = program.arrays.at(argument.type.identity);
        if (array.storage != PlaceKind::value) {
          expect(facts.owner_placement(owner) == OwnerPlacement::region, at,
                 "seed needs the actual regional owner of a reference array");
          loans.placements.emplace(input_owner(loan.role), OwnerPlacement::region);
        } else if (array.source == &intrinsic_array_family()) {
          if (owner == static_literal_owner)
            loans.placements.emplace(input_owner(loan.role), OwnerPlacement::lexical);
          else if (const auto placement = facts.owner_placement(owner))
            loans.placements.emplace(input_owner(loan.role), *placement);
        }
      }
      if (loan.aggregate || exception_loan) {
        const auto placement = exception_loan ? std::optional{OwnerPlacement::region} : facts.owner_placement(owner);
        expect(placement.has_value(), at, "seed needs an admitted actual placement for an aggregate loan");
        if (!role.read_only && !facts.product_allocation_permitted(owner))
          fail(at, "const owner cannot supply a writable aggregate owner");
        loans.placements.emplace(input_owner(loan.role), *placement);
      } else if (argument.binding_slot && !deferred && argument.type.kind == Type::product &&
                 program.bits_payload(argument.type) && transports_ordinary_loan(program, target) &&
                 placement == OwnerPlacement::region) {
        loans.placements.emplace(input_owner(loan.role), *placement);
      } else if (target.result.type && text_type(*target.result.type) &&
                 target.result.owner == role.name && !role.read_only) {
        if (const auto placement = facts.owner_placement(owner))
          loans.placements.emplace(input_owner(loan.role), *placement);
      }
      expect(!loans.prepared_owners.contains(loan.role), at,
             "seed needs a separate ordinary owner role for a prepared reference");
      const auto [first, inserted] = loans.owners.emplace(loan.role, owner);
      expect(inserted || !is_symbol_owner(first->second, facts.symbols), at,
             "seed needs a separate ordinary owner role for a current reference symbol");
      expect(inserted || first->second == owner, at, "one formal owner needs the same actual owner");
    }

    CheckedArgument bind_ordinary_argument(const CheckedMethod &target, size_t index,
                                            const Expression &source, const CheckedOperation &arg,
                                            bool single_method, bool region_receiver, bool deferred,
                                            OrdinaryLoans &loans) {
      const auto &parameter = target.input_parameters()[index];
      const auto mode = argument_mode(parameter);
      const auto &formal = target.parameters.at(index);
      if (formal.kind == Type::lexical_record) {
        expect(!deferred && !source.checked_ref_argument && mode == ArgumentMode::borrowed_ref &&
               (arg.view || arg.fresh_view) && same_view_type(arg.type, formal) &&
               arg.view_owners.size() == formal.owners.size(),
               source.at, "seed needs a synchronous loan of the selected lexical record type");
        expect(parameter.read_only || !arg.read_only, source.at, "a writable lexical record requires writable access");
        for (size_t i = 0; i < formal.owners.size(); ++i) {
          const auto [actual, inserted] = loans.owners.emplace(formal.owners[i], arg.view_owners[i]);
          expect(inserted || actual->second == arg.view_owners[i],
                 source.at, "one formal owner needs the same actual owner");
        }
        return {mode, formal};
      }
      if (readonly_selector_input(declarations(), parameter, mode, formal)) {
        const auto &roles = target.input_owners();
        const auto role = std::ranges::find(roles, parameter.owner, &OwnerParameter::name);
        expect(role != roles.end() && role->read_only && !role->root && !role->explicit_parameter &&
                   !deferred && !source.checked_ref_argument,
               source.at, "seed needs a synchronous readonly selector input with a const owner");
        expect(declarations().slice_value(arg.type) || declarations().bounded_range(arg.type) ||
                   declarations().selector_abstraction(arg.type),
               source.at, "an owner-qualified selector input needs a builtin selector value or a forwarded selector");
        const auto owner = arg.view ? single_owner(arg, source.at) : named_owner("", source.at);
        const auto ordinal = static_cast<size_t>(role - roles.begin());
        const auto [previous, inserted] = loans.owners.emplace(ordinal, owner);
        expect(inserted || previous->second == owner, source.at, "one formal owner needs the same actual owner");
        takes_complete_value(source, arg, formal);
        CheckedArgument argument{ArgumentMode::value, formal};
        argument.loan_owner = owner;
        return argument;
      }
      const auto reference = ordinary_reference(parameter, source, arg);
      if (deferred && mode != ArgumentMode::value) require_deferred_loan(arg, source.at);
      if (deferred && mode == ArgumentMode::value && declarations().selector_abstraction(formal))
        implementation_gap(source.at, "a saved abstract selector argument for deferred invocation");
      const bool prepared_owner = prepares_reference_owner(source, arg, mode);
      CheckedArgument argument{mode, formal, parameter.selects_caller_ref_slot(), prepared_owner, reference};
      if (prepared_owner)
        expect(!region_receiver && target.here.empty() &&
               !parameter.selects_caller_place() && (mode == ArgumentMode::borrowed_read || mode == ArgumentMode::borrowed_ref ||
               (mode == ArgumentMode::borrowed_ptr && arg.prepared_reference)),
               source.at, "seed needs a direct ordinary borrow of the prepared reference");
      if (mode == ArgumentMode::value) {
        if (!target.source->c_linkage && declarations().selector_abstraction(formal) &&
            !declarations().slice_value(arg.type) && declarations().can_snapshot_slice(arg.type)) {
          if (!declarations().conforms_to(arg.type, formal))
            fail(source.at, "selector value does not conform to '" + type_name(formal) + "'");
          takes_payload(arg, arg.type, source.at);
        } else takes_complete_value(source, arg, formal);
      }
      else if (mode == ArgumentMode::owning_exception) {
        expect(ungrouped_expression(source).kind == Kind::name && arg.exception_owner, source.at,
               "seed needs a named exception holder for a consuming argument");
        bind_consuming_exception(declarations(), source, arg, formal, parameter.read_only, loans);
      } else if (mode == ArgumentMode::owning_region) {
        expect(!deferred && single_method && target.here.empty(), source.at,
               "seed needs a fixed synchronous consuming region call");
        bind_consuming_region(source, arg, formal, parameter.read_only, loans);
      } else {
        const auto &at = source.at;
        const bool abstract_loan = !deferred && !prepared_owner && arg.regional_storage &&
            abstract_loan_formal(parameter, mode, formal);
        const bool aggregate_loan = single_method && !target.source->c_linkage &&
            (reference_aggregate_loan(declarations(), parameter, mode, formal) || abstract_loan);
        const auto ordinal = ordinary_borrow_role(declarations(), target, index, arg, source, aggregate_loan);
        if (parameter.selects_caller_ref_slot()) {
          check_slot(arg, at);
          expect(!body_.instance.bindings.at(*arg.binding).nullable, at,
                 "a non-null caller-place formal requires a ref slot");
        }
        std::optional<size_t> owner;
        if (!arg.view && !arg.mixed_view && !arg.nullable_view && !arg.discarded_view &&
            !arg.binding && !arg.indexed_target && arg.owners.empty() && arg.targets.empty() &&
            !prepared_owner && !source.checked_ref_argument && !parameter.selects_caller_place() &&
            arg.type == formal && mode == ArgumentMode::borrowed_ref &&
            parameter.read_only && target.input_owners()[ordinal].read_only && !deferred &&
            !target.source->c_linkage && target.here.empty() && target.result.type && !target.result.borrowed() &&
            ((formal == Type::rune && target.source->kind == Form::Kind::function &&
              target.result.type->kind == Type::enumeration) ||
             (target.source->named_receiver && index == 0 && target.parameters.size() == 1 &&
              ((formal == Type::uint64 && target.result.type == Type::void_type) ||
               ((formal == Type::uint32 || formal == Type::uint64) && target.result.type == Type::uint64 &&
                target.source->kind == Form::Kind::function))))) {
          takes_complete_value(source, arg, formal);
          argument.reference = CheckedArgument::ReferencePreparation::scalar_temporary;
          owner = named_owner("", at);
          argument.loan_owner = owner;
        } else if (!prepared_owner) {
          owner = materialized_exception(formal) && arg.exception_owner ? exception_storage_owner(*arg.exception_owner)
                                                                        : single_owner(arg, at);
        }
        record_ordinary_owner(declarations(), target, extraction_.owner_facts(body_),
                              {ordinal, index, owner, aggregate_loan}, argument, deferred, at, loans);
      }
      return argument;
    }

    static std::map<size_t, Allocator> call_allocators(const CheckedMethod &target, const OwnerFacts &facts,
                                                     const OrdinaryLoans &loans) {
      std::map<size_t, Allocator> allocators;
      for (const auto &[role, owner] : loans.owners) if (!target.input_owners()[role].read_only)
        if (const auto allocator = facts.allocator_for(owner)) allocators.emplace(role, *allocator);
      return allocators;
    }

    std::map<size_t, Allocator> call_allocators(const CheckedMethod &target, const OrdinaryLoans &loans) const {
      return call_allocators(target, extraction_.owner_facts(body_), loans);
    }

    static std::optional<OrdinaryLoans> text_policy_loans(const OwnerFacts &facts, const CheckedMethod &method,
                                                         size_t destination, size_t source, const Location &at) {
      OrdinaryLoans loans;
      const auto &owners = method.input_owners();
      const auto add = [&](size_t input, size_t actual) {
        const auto &formal = method.input_parameters()[input];
        const auto role = std::ranges::find(owners, formal.owner, &OwnerParameter::name);
        expect(role != owners.end() && !role->root && !role->explicit_parameter,
               at, "seed needs input-bound owners in this String transfer policy");
        if (!role->read_only && !facts.allocator_for(actual)) return false;
        const auto ordinal = static_cast<size_t>(role - owners.begin());
        return loans.owners.try_emplace(ordinal, actual).first->second == actual;
      };
      if (!add(0, destination) || !add(1, source)) return {};
      const auto role = std::ranges::find(owners, method.input_parameters().front().owner, &OwnerParameter::name);
      loans.placements.emplace(input_owner(role - owners.begin()), facts.owner_placement(destination).value());
      return loans;
    }

    struct TextPolicyTarget {
      const Type &type;
      size_t owner;
      bool field;
    };

    static CompletedOperand complete_text_policy(const BodyExtraction &extraction, const OwnerFacts &facts,
                                                 const Expression &expr, const CheckedFamily *selected,
                                                 TextPolicyTarget target, const CheckedOperation &source,
                                                 Form::Kind caller, bool initializing = false) {
      const auto &[type, destination_owner, field] = target;
      const auto preparation = CheckedArgument::ReferencePreparation::direct;
      CheckedOperation op;
      if (expr.kind == Kind::field && !expr.binding.empty())
        op.argument_sources.emplace(std::initializer_list<const Expression *>{&expr, expr.children.back().get()});
      op.arguments = {{field ? ArgumentMode::borrowed_ptr : ArgumentMode::borrowed_ref, type, field, {}, preparation},
                      {ArgumentMode::borrowed_ref, source.type, false, {}, preparation}};
      if (source.type == Type::never) {
        op.arguments.back().mode = ArgumentMode::value;
        return {abrupt_place(std::move(op))};
      }
      const auto &input = *expr.children.back();
      expect(text_type(source.type) && source.read_only && !source.nullable_view,
             input.at, "String transfer requires a readonly, non-null text target");
      expect(facts.owner_placement(destination_owner).has_value(),
             expr.at, "seed needs an established placement for the String destination");
      if (!selected || selected->methods.empty())
        fail(expr.at, expr.preceding_operator ? "no applicable String transfer predecessor for '<-'" :
                                              "a String transfer requires a visible '<-' method");
      expect(selected->declarations.empty(), expr.at, "seed needs a complete visible String transfer family");
      const auto source_owner = single_owner(source, input.at);

      std::vector<std::pair<size_t, OrdinaryLoans>> applicable;
      for (const auto id : selected->methods) {
        const auto &method = extraction.method(id);
        const auto parameters = method.input_parameters();
        expect(parameters.size() == 2 && method.type_parameters.empty() &&
               !std::ranges::any_of(parameters, &Parameter::variadic), expr.at,
               "seed needs fixed String transfer signatures");
        if (method.parameters.front() != type || parameters.front().selects_caller_place() != field ||
            (initializing && !parameters.front().initializes_caller_place())) continue;
        const auto &formal = method.parameters.back();
        if (source.type != formal && !widens_text(source.type, formal) &&
            !(source.type == Type::string && formal == Type::c_string && c_string_literal(input))) continue;
        if (auto loans = text_policy_loans(facts, method, destination_owner, source_owner, expr.at))
          applicable.emplace_back(id, std::move(*loans));
      }
      if (applicable.empty() && expr.preceding_operator)
        fail(expr.at, "no applicable initializing String transfer predecessor for '<-'");
      if (applicable.empty())
        fail(expr.at, initializing ? "no applicable init val var String transfer method" :
                                    "no applicable String transfer method for these operands");

      if (source.type == Type::string && std::ranges::any_of(applicable, [&](const auto &candidate) {
            return extraction.method(candidate.first).parameters.back() == Type::string;
          })) {
        std::erase_if(applicable, [&](const auto &candidate) {
          return extraction.method(candidate.first).parameters.back() == Type::c_string;
        });
      }
      const auto implies = [](const CheckedMethod &narrow, const CheckedMethod &broad) {
        return accepts_argument(narrow.parameters.back(), broad.parameters.back(), ArgumentMode::borrowed_ref) &&
            Declarations::implies_owners(narrow, broad);
      };
      std::pair<size_t, OrdinaryLoans> *winner = nullptr;
      for (auto &candidate : applicable) {
        const auto &method = extraction.method(candidate.first);
        if (std::ranges::any_of(applicable, [&](const auto &other) {
              const auto &alternative = extraction.method(other.first);
              return implies(alternative, method) && !implies(method, alternative);
            })) continue;
        if (winner)
          fail(expr.at, "ambiguous String transfer methods: " +
               location_text(extraction.method(winner->first).source->at) + " " + location_text(method.source->at));
        winner = &candidate;
      }
      if (!winner) fail(expr.at, "no unique most-specific String transfer method");
      const auto &method = extraction.method(winner->first);
      if (caller == Form::Kind::function && method.source->kind != Form::Kind::function)
        fail(expr.at, "a function cannot invoke a procedure");
      extraction.require_callable_body(winner->first, expr.at, false);
      auto &loans = winner->second;
      op.arguments.back().type = method.parameters.back();
      op.owner_arguments.resize(method.input_owners().size());
      for (const auto &[role, owner] : loans.owners) op.owner_arguments[role] = owner;
      bind_ordinary_result(extraction.declarations_.declarations_, method, loans, expr.at, op);
      auto allocators = call_allocators(method, facts, loans);
      return {std::move(op), winner->first,
              std::make_unique<CompletedCallOwners>(CompletedCallOwners{std::move(loans.placements), std::move(allocators)})};
    }

    static CheckedOperation apply_text_policy(BodyExtraction &extraction, BoundBody &body, const Expression &expr,
                                              const CheckedFamily *family, const ReplayInputs &replay,
                                              CompletedOperand completed) {
      if (completed.method) {
        const auto callee = extraction.demand_direct_body(*completed.method, expr.at, completed.owners->placements);
        BoundCall edge{&expr, callee, std::move(completed.owners->allocators)};
        edge.replay = replay;
        if (family->methods.size() != 1) edge.family = family;
        body.calls.push_back(std::move(edge));
        completed.operation.callee = callee;
      }
      return std::move(completed.operation);
    }

    CheckedOperation bind_text_policy(const Expression &expr, const CheckedFamily *selected, const Type &type,
                                      size_t destination_owner, bool field, const CheckedOperation &source,
                                      bool initializing = false) {
      auto completed = complete_text_policy(extraction_, extraction_.owner_facts(body_), expr, selected,
          {type, destination_owner, field}, source, form_.kind, initializing);
      return apply_text_policy(extraction_, body_, expr, selected, replay_inputs(expr.at), std::move(completed));
    }

    CheckedOperation preceding_string_transfer(const Expression &expr, const CheckedMethod &wrapper,
                                                const CheckedFamily *preceding) {
      expect(wrapper.string_place_transfer() && wrapper.input_parameters().front().initializes_caller_place() &&
             !body_.outline && !expr.has_here_body() && expr.children.size() == 2 &&
             std::ranges::none_of(expr.children, [](const auto &argument) {
               return argument->spread || argument->checked_ref_argument || argument->kind == Kind::named_argument;
             }), expr.at, "seed needs positional delegation of its initializing String caller place");
      const auto &target = operand(expr, 0);
      if (target.type == Type::never) return abrupt_write_target(expr);
      const auto &cell = body_.instance.operations.at(&ungrouped_expression(*expr.children.front()));
      const auto input_place = body_.instance.frame.inputs.front().place;
      expect(cell.place == input_place && direct_text_place(cell) && !cell.fixed_binding,
             expr.children.front()->at, "String transfer delegation requires the writable caller field");
      // The slot argument forwards the cell even when it has no current text
      // selection. An initializing predecessor owes the store on completion.
      const auto owner = single_owner(cell, expr.children.front()->at);
      const auto &source = operand(expr, 1);
      return bind_text_policy(expr, preceding, cell.type, owner, true, source, true);
    }

    static void bind_bits_result(const Type &type, CheckedOperation &operation) {
      if (!scalar_type(type) && !inline_aggregate_type(type)) return;
      operation.independent_bits_result = true;
      operation.operand_type = type;
    }

    static void bind_bits_result(const ResultContract &result, CheckedOperation &operation) {
      if (result.mode == ResultMode::value && result.type) bind_bits_result(*result.type, operation);
    }

    static void bind_caller_result_scope(const CheckedMethod &target, const OwnerFacts &facts,
                                         size_t scope, bool deferred, const Location &at, OrdinaryLoans &loans) {
      expect(!deferred && facts.owner_placement(scope) == OwnerPlacement::lexical && facts.allocator_for(scope),
             at, "seed needs a live caller scope for the path result");
      const auto destination = target.caller_result_owner.value();
      loans.owners.emplace(destination, scope);
      loans.placements.emplace(input_owner(destination), OwnerPlacement::lexical);
    }

    static void bind_ordinary_result(const CheckedProgram &program, const CheckedMethod &target,
                                     const OrdinaryLoans &loans, const Location &at, CheckedOperation &op) {
      op.type = *target.result.type;
      if (target.result.lexical_record()) {
        op.fresh_view = true;
        for (const auto role : op.type.owners) {
          const auto actual = loans.owners.find(role);
          expect(actual != loans.owners.end(), at, "lexical record result needs an established owner");
          op.view_owners.push_back(actual->second);
        }
        return;
      }
      bind_bits_result(target.result, op);
      op.owns_exception_result = target.result.owns_exception();
      if (op.owns_exception_result) op.read_only = target.result.read_only;
      if (!target.result.borrowed()) return;
      if (target.result.owner == "static") {
        op.owners.insert(static_literal_owner);
        op.borrowed_result = op.view = op.read_only = true;
        return;
      }
      const auto &roles = target.input_owners();
      const auto role = std::ranges::find(roles, target.result.owner, &OwnerParameter::name);
      const auto ordinal = static_cast<size_t>(role - roles.begin());
      if (const auto prepared = loans.prepared_owners.find(ordinal); prepared != loans.prepared_owners.end()) {
        expect(program.bits_payload(op.type) && target.here.empty() && !target.source->c_linkage,
               at, "seed needs an ordinary finite-bits result for a prepared reference owner");
        op.prepared_reference = CheckedOperation::BorrowedCallOwner{prepared->second};
      } else {
        const auto actual = loans.owners.find(ordinal);
        expect(actual != loans.owners.end() && !is_symbol_owner(actual->second, program.symbols.size()),
               at, "seed needs an established ordinary result owner");
        op.owners.insert(actual->second);
      }
      op.borrowed_result = op.view = true;
      op.regional_borrowed_result = loans.regional_borrowed_result;
      op.lexical_array_result = loans.lexical_array_result;
      op.read_only = target.result.read_only;
      op.nullable_view = target.result.nullable();
      if (op.nullable_view) op.targets.insert(null_target);
    }

    // An operation can carry an explicit implementation. Only a selected
    // head can supply the separate comparison requirement. This seed slice
    // leaves competing implementations to the checked compiler.
    const CheckedFamily *selected_knowhow(const Location &at, size_t origin, const CheckedFamily *selected) const {
      for (const auto &[name, id] : names().knowhow_heads) {
        const auto &head = declarations().families.at(id);
        if (head.origin != origin || head.methods.empty()) continue;
        if (head.methods.size() != 1) implementation_gap(at, "competing knowhow implementations");
        if (selected && !selected->methods.empty()) {
          const auto &first = extraction_.method(selected->methods.front());
          const auto &other = extraction_.method(head.methods.front());
          if (selected->methods.size() != 1 || first.definition != other.definition ||
              first.interpretation != other.interpretation)
            implementation_gap(at, "competing knowhow implementations");
        } else selected = &head;
      }
      return selected;
    }

    std::optional<CheckedOperation> call(const Expression &expr, CallSite site = CallSite::value,
                                           const CheckedOperation *prepared_first = nullptr,
                                           const Expression *dotted_receiver = nullptr,
                                           const CheckedFamily *member = nullptr) {
      const bool region_receiver = site == CallSite::region_binding;
      const bool intermediate_statement = site == CallSite::statement;
      const bool deferred = site == CallSite::deferred;
      if (expr.lexical_symbol_call) {
        expect(!region_receiver, expr.at, "a fixed independent procedure call cannot supply an owning region");
        return call_named_procedure(expr, deferred);
      }
      CheckedOperation op;
      if (dotted_receiver) {
        op.argument_sources = std::vector<const Expression *>{dotted_receiver};
        for (size_t i = 1; i < expr.children.size(); ++i)
          op.argument_sources->push_back(expr.children[i].get());
        if (prepared_first->type == Type::never) {
          op.type = Type::never;
          op.arguments.push_back({ArgumentMode::value, Type::never});
          return op;
        }
        const auto kind = prepared_first->type.kind;
        if (kind == Type::lexical_record) member = view_member(prepared_first->type, expr.text);
        else if (!member && kind == Type::array && expr.text == "iter") member = rune_iterator(prepared_first->type, expr.at);
        else if (kind != Type::product) {
          if (expr.text == "iter" && text_type(prepared_first->type)) member = dependent_iterator(*prepared_first, expr.at);
          if (!member) member = text_member(kind, expr.text);
        }
        if (!member && kind == Type::c_string) member = text_member(Type::string, expr.text);
      }
      if (expr.collection_membership_syntax)
        implementation_gap(expr.at, "infix membership requires key-first collection member selection");
      if (indexed_write(expr)) {
        if (!prepared_first) prepared_first = prepare_indexed_receiver(expr);
        if (!selects_free_indexed_operation(prepared_first)) {
          const bool rebind = expr.text == "[]=";
          if (rebind && !prepared_first)
            prepared_first = &extract(*expr.children.front(), false, false, OperandUse::array_view);
          const auto *early = rebind && !expr.indexed_write_syntax && prepared_first->type != Type::never
              ? &extract(*expr.children[1], false, false, OperandUse::reference_binding) : nullptr;
          op = bind_indexed_place(expr, nullptr, prepared_first, early).operation;
          if (op.type == Type::never) return op;
          const auto &input = *expr.children[1];
          if (rebind)
            return bind_write_source(declarations(), expr, std::move(op),
                                     early ? *early : extract(input, false, false, OperandUse::reference_binding));
          if (!implicit_scope_call(input))
            return bind_write_source(declarations(), expr, std::move(op), bits_copy_operand(input));
          prepare_scope_value(input, op.type);
          return finish_indexed_write(std::move(op));
        }
        if (expr.indexed_write_syntax && expr.children.size() > 2) {
          op.argument_order.push_back(0);
          for (size_t selector = 2; selector < expr.children.size(); ++selector)
            op.argument_order.push_back(selector);
          op.argument_order.push_back(1);
        }
      }
      if (!expr.head_qualifier.empty()) {
        const auto head = names().knowhow_heads.find(expr.head_qualifier);
        if (head == names().knowhow_heads.end()) fail(expr.at, "expected a knowhow head");
        const auto &view = declarations().families.at(head->second);
        const auto &original = declarations().families.at(view.origin);
        const auto selected = original.operation_view(declarations().families, head->second, expr.text, module_);
        if (!selected) fail(expr.at, "unavailable operation in this knowhow");
        member = &declarations().families.at(*selected);
      }
      if (!member && !dotted_receiver && !expr.preceding_operator) {
        if (const auto *local = std::get_if<LocalProcedure>(find(expr.text)))
          return call_local(expr, *local, region_receiver, deferred);
        if (const auto *local = std::get_if<Local>(find(expr.text));
            local && fixed_function_value(body_.instance.bindings.at(local->binding).type)) {
          expect(!region_receiver && !deferred, expr.at, "seed needs an immediate lexical function value call");
          const auto value = name(expr);
          CheckedOperation invocation;
          invocation.function_value_operand = CheckedOperation::LexicalFunctionValue{*value.binding, value.place};
          return bind_function_invocation(expr, value, 0, std::move(invocation));
        }
      }
      if (!member && !dotted_receiver && !expr.preceding_operator && !visible_local(expr.text)) {
        if (const auto *formal = find_here(expr)) return invoke_here(expr, *formal, deferred);
        if (const auto primitive = names().intrinsic_operations.find(expr.text);
            primitive != names().intrinsic_operations.end() &&
            (primitive->second == COD_LANG_RAISE_LOOKUP_IO_EXPORT ||
             primitive->second == COD_LANG_RAISE_LOOKUP_OOM_EXPORT)) {
          expect(expr.children.empty() && !expr.has_here_body() && !deferred && form_.kind == Form::Kind::procedure,
                 expr.at, "expected an immediate niladic path failure operation");
          const auto category = primitive->second == COD_LANG_RAISE_LOOKUP_IO_EXPORT
              ? ExceptionCategory::io_exception : ExceptionCategory::out_of_memory;
          record_exception_departure(category);
          op.type = Type::never;
          op.operand_type = declarations().exception_type(exception_id(category));
          op.builtin = BuiltinOperation::raise_lookup_failure;
          return op;
        }
        if (const auto builtin = selected_text_operation(expr.text))
          return std::get<CheckedOperation>(bind_text_operation(expr, *builtin));
        const auto native = names().native_operations.find(expr.text);
        if (native != names().native_operations.end()) return provider_call(expr, native->second, deferred);
        if (expr.text == "publish" && !family(expr.text)) return publish_region(expr, deferred);
      }
      const auto *lexical = lexical_method();
      const auto *selected = member ? member : family(expr.text);
      if (selected && declarations().families.at(selected->origin).requirement) {
        const auto current = extraction_.specializations_.find(body_.instance.method);
        if (current != extraction_.specializations_.end()) {
          const auto &operations = current->second.operations;
          if (const auto found = operations.find(selected->uuid); found != operations.end())
            selected = &declarations().families.at(found->second);
        }
      }
      const CheckedProgram::ComparisonPredicate *predicate = nullptr;
      const bool diagonal = !member && selected && declarations().diagonal_reductions.contains(selected->origin);
      if (!member && selected) {
        const auto &predicates = declarations().comparison_predicates;
        if (const auto rule = predicates.find(selected->origin); rule != predicates.end()) {
          selected = selected_knowhow(expr.at, selected->origin, selected);
          if (selected->methods.empty()) {
            predicate = &rule->second;
            selected = selected_knowhow(expr.at, predicate->prerequisite, nullptr);
          }
        }
      }
      if (expr.preceding_operator) {
        expect(lexical && lexical->operation == expr.text, expr.at,
               "default must name the enclosing operator");
        const auto predecessor = lexical->preceding_operator_family;
        selected = predecessor ? &declarations().families.at(*predecessor) : nullptr;
        if (expr.text == "<-") {
          expect(!deferred, expr.at, "String transfer delegation completes within the current invocation");
          return preceding_string_transfer(expr, *lexical, selected);
        }
        expect(eager_operation(expr.text), expr.at, "seed needs default within its fixed eager operator definition");
      } else if (lexical && selected &&
                 extraction_.declarations_.receiving_view_affects(lexical->interpretation, *selected)) {
        const auto name = selected->methods.empty() ? "'" + expr.text + "'" :
            overload_name(expr, extraction_.method(selected->methods.front()));
        implementation_gap(expr.at, "a receiving operator body needs a resolved view for " + name);
      }
      std::vector<const CheckedOperation *> operands;
      std::optional<size_t> operator_method;
      const auto &operation = selected ? selected->operation : expr.text;
      if (eager_operation(operation) && !short_circuit(expr) &&
          (expr.preceding_operator || !visible_local(expr.text))) {
        expect(!expr.has_here_body() && std::ranges::none_of(expr.children, [](const auto &argument) {
          return argument->spread || argument->checked_ref_argument || argument->kind == Kind::named_argument;
        }), expr.at, "seed needs positional operands for an eager operator");
        std::vector<size_t> candidates;
        if (selected) {
          expect(!selected->symbol && selected->declarations.empty(), expr.at,
                 "seed needs a finished ordinary operator view");
          for (const auto id : selected->methods) {
            const auto &candidate = extraction_.method(id);
            if (candidate.parameters.size() != expr.children.size()) continue;
            // Standard UInt equality supplies constrained calls. Ordinary
            // integer comparisons retain their builtin promotion rules.
            if (candidate.module == extraction_.declarations_.source_.bundled_operators &&
                candidate.operation == "==" && candidate.parameters.size() == 2 &&
                candidate.parameters[0] == candidate.parameters[1] &&
                (candidate.parameters[0] == Type::uint32 || candidate.parameters[0] == Type::uint64)) continue;
            expect(fixed_eager_method(declarations(), candidate), expr.at,
                   "seed needs fixed value or readonly record inputs for an arithmetic operator");
            candidates.push_back(id);
          }
        }
        std::vector<Type> types;
        CallNumerals numerals;
        const auto pair = arithmetic_numeral_pair(expr, operation);
        for (size_t i = 0; i < expr.children.size(); ++i) {
          const auto &source = expr.children[i];
          const auto literal = pair ? std::optional{(*pair)[i]} : bare_numeral(*source);
          if (literal && (pair || !candidates.empty() || builtin_comparison(operation) ||
              (arithmetic_operation_name(operation) && std::holds_alternative<IntegerNumeral>(*literal)))) {
            numerals.emplace(i, *literal);
            operands.push_back(nullptr);
            types.emplace_back(Type::integer);
            continue;
          }
          const auto &operand = ordinary_operand(*source, OperandUse::ordinary_argument);
          operands.push_back(&operand);
          types.push_back(operand.type);
          if (operand.type == Type::never) {
            op.type = Type::never;
            op.argument_sources.emplace();
            for (size_t reached = 0; reached < types.size(); ++reached) {
              // Unselected bare literals have no effect in an abrupt prefix.
              if (numerals.contains(reached)) continue;
              op.argument_sources->push_back(expr.children[reached].get());
              op.arguments.push_back({ArgumentMode::value, types[reached]});
            }
            return op;
          }
        }
        const auto *unresolved = numerals.empty() ? nullptr : &numerals;
        std::erase_if(candidates, [&](size_t id) {
          return !matches_fixed_inputs(declarations(), extraction_.method(id), types, true, &expr, unresolved);
        });
        if (candidates.empty()) {
          if (pair) return builtin_arithmetic_pair(expr, operation, *pair);
          for (const auto &[ordinal, numeral] : numerals) {
            const auto &source = *expr.children[ordinal];
            if (types.size() == 2 && numerals.size() == 1 &&
                (builtin_comparison(operation) ||
                 (arithmetic_operation_name(operation) && std::holds_alternative<IntegerNumeral>(numeral))) &&
                fits_numeric_formal(numeral, types[1 - ordinal]))
              types[ordinal] = contextual_numeric_operand(source, types[1 - ordinal])->type;
            else types[ordinal] = ordinary_operand(source, OperandUse::ordinary_argument).type;
          }
          if (expr.preceding_operator && !eager_types(operation, types).error.empty())
            fail(expr.at, "no applicable predecessor for '" + expr.text + "'");
          return scalar_operation(expr, types, operation);
        }
        if (const auto builtin = preferred_eager_builtin(expr, operation, candidates, types, unresolved)) {
          for (const auto &[ordinal, numeral] : numerals) {
            const auto &source = *expr.children[ordinal];
            types[ordinal] = remember(source, prepared_numeral(source, numeral, *builtin)).type;
          }
          return scalar_operation(expr, types, operation);
        }
        operator_method = rank_overload(extraction_.declarations_, expr, selected->methods.front(),
                                        std::move(candidates), types, unresolved);
        const auto &method = extraction_.method(*operator_method);
        for (const auto &[ordinal, numeral] : numerals)
          operands[ordinal] = &remember(*expr.children[ordinal],
              prepared_numeral(*expr.children[ordinal], numeral, method.parameters[ordinal]));
      }
      expect((dotted_receiver || expr.preceding_operator || !visible_local(expr.text)) && selected && !selected->symbol &&
             !selected->methods.empty() && (selected->operation.empty() || selected->declarations.empty()),
             expr.at, "seed needs an unambiguous ordinary source call");
      if (selected->operation == "<-") {
        expect(!deferred && !expr.has_here_body() && expr.children.size() == 2 &&
               std::ranges::none_of(expr.children, [](const auto &operand) {
                 return operand->kind == Kind::named_argument || operand->spread;
               }), expr.at, "seed needs positional operands for an immediate String transfer");
        const auto &target = operand(expr, 0);
        if (target.type == Type::never) return abrupt_write_target(expr);
        return explicit_text_transfer(expr, target, selected);
      }
      if (!dotted_receiver && !operator_method) {
        if (const auto place = selector_field_argument(expr)) {
          expect(!deferred && !region_receiver && !expr.has_here_body() && !body_.outline,
                 expr.at, "a direct ordinary call of a matched selector field");
          return bind_selector_field_call(expr, *selected, *place);
        }
      }
      const bool has_group_default = prepare_group_default(expr, *selected, op);
      if (has_group_default) {
        if (prepared_first || operator_method || deferred || region_receiver)
          implementation_gap(expr.at, "this call context for a grouped parameter default");
        preparing_caller_default_ = true;
        prepared_first = &ordinary_operand(op.argument(expr, 0), OperandUse::ordinary_argument);
        preparing_caller_default_ = false;
        if (prepared_first->type == Type::never) {
          op.type = Type::never;
          op.arguments.push_back({ArgumentMode::value, Type::never});
          return op;
        }
      }
      if (!has_group_default && !operator_method && !prepared_first) {
        if (const auto pack = direct_value_pack_method(expr, *selected))
          return bind_value_pack_call(expr, *pack, deferred || region_receiver);
      }
      std::optional<SelectorOverload> selector_overload;
      std::vector<size_t> mirrored_entries;
      bool selected_nominal_receiver = false;
      const bool has_mirrored_inputs = std::ranges::any_of(selected->methods, [&](size_t id) {
        return !extraction_.method(id).slice_parameters.empty();
      });
      if (has_mirrored_inputs && (operator_method || expr.has_here_body() || deferred))
        implementation_gap(expr.at, "a mirrored method call outside the direct ordinary call profile");
      auto method_id = operator_method ? *operator_method :
          selected->methods.size() == 1 && !has_mirrored_inputs ? selected->methods.front() :
          expr.has_here_body() ? select_supplied_overload(expr, *selected, operands) :
          select_overload(expr, *selected, operands, prepared_first, op, selector_overload, selected_nominal_receiver, mirrored_entries);
      if (variadic_method(extraction_.method(method_id)) && !operands.empty())
        return bind_value_pack_call(expr, method_id, deferred || region_receiver || prepared_first, operands);
      if (selector_overload && (deferred || region_receiver || expr.has_here_body()))
        implementation_gap(expr.at, "a non-immediate selector dispatch");
      const auto &definition = extraction_.method(method_id);
      expect(deferred || definition.result.owns_region() == region_receiver, expr.at,
             "an owning region result requires a direct owning declaration");
      if (definition.result.owns_exception()) {
        expect((site == CallSite::exception_source || site == CallSite::discarded || intermediate_statement || deferred) &&
               !definition.source->c_linkage &&
               definition.result.type->kind == Type::exception,
               expr.at, "seed needs a direct owning exception result with an owning or discarded destination");
      }
      if (form_.kind == Form::Kind::function && definition.source->kind != Form::Kind::function)
        fail(expr.at, "a function cannot invoke a procedure");
      const bool allow_omitted_result = (deferred || intermediate_statement || site == CallSite::value ||
                                       site == CallSite::discarded) &&
          !region_receiver && !expr.has_here_body() && !prepared_first && !operator_method;
      const auto here_actuals = has_group_default ? std::vector<const Expression *>{}
                                                  : bind_ordinary_actuals(expr, definition, op);
      if (!definition.type_parameters.empty() || std::ranges::any_of(definition.parameters, nominal_application) ||
          (definition.result.type && nominal_application(*definition.result.type))) {
        const auto parameters = definition.input_parameters();
        expect(definition.result.type && !definition.source->c_linkage &&
               std::ranges::none_of(parameters, [](const auto &parameter) {
                 return parameter.variadic || parameter.automatic_conversion || parameter.selects_caller_place();
               }), expr.at, "seed needs a fixed direct generic call with a declared result");
        std::vector<Type> actuals;
        actuals.reserve(parameters.size());
        if (operands.empty()) {
          operands.resize(parameters.size());
          if (prepared_first) operands[0] = prepared_first;
          for (size_t written = prepared_first ? 1 : 0; written < parameters.size(); ++written) {
            const auto i = written_formal(&op, written);
            operands[i] = &ordinary_operand(op.argument(expr, i), OperandUse::ordinary_argument);
          }
        }
        for (const auto *operand : operands) actuals.push_back(operand->type);
        method_id = extraction_.specialize(module_, method_id, actuals, expr.at);
      }
      extraction_.require_callable_body(method_id, expr.at, allow_omitted_result);
      const auto &target = extraction_.method(method_id);
      const auto parameters = target.input_parameters();
      OrdinaryLoans loans;
      op.arguments.resize(parameters.size());
      for (size_t written = 0; written < parameters.size(); ++written) {
        const auto i = op.argument_order.empty() ? written : op.argument_order[written];
        const auto &source = op.argument(expr, i);
        const auto mode = argument_mode(parameters[i]);
        const auto *literal = operands.empty() && mode == ArgumentMode::value && !source.checked_ref_argument
            ? contextual_numeric_operand(source, target.parameters[i]) : nullptr;
        const auto &arg = !operands.empty() ? *operands[i]
            : i == 0 && prepared_first ? *prepared_first
            : literal ? *literal
            : mode == ArgumentMode::owning_region ? region_source(source, target.parameters[i].target.get())
            : ordinary_operand(source, OperandUse::ordinary_argument,
                               target.parameters[i].kind == Type::array || fixed_function_value(target.parameters[i])
                                   ? &target.parameters[i] : nullptr);
        if (arg.type == Type::never) {
          ordinary_reference(parameters[i], source, arg);
          CheckedOperation prefix;
          prefix.type = Type::never;
          bind_bits_result(target.result, prefix);
          prefix.argument_sources.emplace();
          for (size_t reached = 0; reached <= written; ++reached) {
            const auto ordinal = op.argument_order.empty() ? reached : op.argument_order[reached];
            prefix.argument_sources->push_back(&op.argument(expr, ordinal));
            prefix.arguments.push_back(reached == written ? CheckedArgument{ArgumentMode::value, Type::never}
                                                          : std::move(op.arguments[ordinal]));
          }
          return prefix;
        }
        if (selector_overload && i == selector_overload->argument) {
          ordinary_reference(parameters[i], source, arg);
          op.arguments[i] = {ArgumentMode::value, arg.type};
        } else {
          op.arguments[i] = bind_ordinary_argument(target, i, source, arg,
                                                   operator_method.has_value() || selected->methods.size() == 1 ||
                                                   expr.has_here_body() || selected_nominal_receiver ||
                                                   nominal_receiver_overload(declarations(), definition),
                                                   region_receiver, deferred, loans);
        }
      }
      if (target.caller_result_owner)
        bind_caller_result_scope(target, extraction_.owner_facts(body_), named_owner("", expr.at), deferred, expr.at, loans);
      if (std::ranges::any_of(target.parameters, [](const Type &type) { return type.kind == Type::lexical_record; })) {
        op.owner_arguments.resize(target.input_owners().size());
        for (size_t role = 0; role < op.owner_arguments.size(); ++role) {
          const auto actual = loans.owners.find(role);
          expect(actual != loans.owners.end(), expr.at, "lexical record call needs an established owner");
          op.owner_arguments[role] = actual->second;
        }
      }
      const auto callee = extraction_.demand_direct_body(method_id, expr.at, std::move(loans.placements));
      BoundCall edge{&expr, callee, {}};
      edge.deferred_to_supplier = deferred && supplied_group();
      edge.replay = replay_inputs(expr.at, deferred);
      // The closed receiver path can call the chosen body without demanding
      // unspecialized sibling bodies for seed replay.
      if (!selector_overload && !selected_nominal_receiver && selected->methods.size() != 1 &&
          (definition.type_parameters.empty() || !nominal_receiver_overload(declarations(), definition)))
        edge.family = selected;
      edge.owners = call_allocators(target, loans);
      if (!target.result.type) {
        // A consumed argument must have its own type before the enclosing
        // operation is selected. Keep the already prepared actuals here.
        if (!deferred && (!intermediate_statement || !result_contract().type)) {
          const auto established = extraction_.binding_->selected_result(callee);
          if (!result_contract().type) body_.pending_void_exit = &expr.at;
          op.type = established.value_or(Type{Type::void_type});
          if (!established && callee == id_) {
            // A checked earlier delivery can prepare a recursive operand.
            // Seal requires exactly this type before publishing the use.
            if (return_operand_ != &expr) {
              for (const auto &delivery : body_.value_returns) {
                const auto *type = std::get_if<Type>(&delivery.source);
                if (!delivery.excluded && type && scalar_type(*type)) {
                  op.type = *type;
                  break;
                }
              }
            }
          } else if (!established) edge.result_destination = Type{Type::void_type};
          body_.calls.push_back(std::move(edge));
          op.callee = callee;
          return op;
        }
        if (edge.deferred_to_supplier) require_supplier_defer_arguments(expr, op);
        edge.pending_inputs = std::make_unique<PendingCallInputs>(
            std::move(op.arguments), std::move(op.argument_sources), std::move(op.argument_order));
        body_.calls.push_back(std::move(edge));
        return {};
      }
      edge.immediate_here = !target.here.empty() && ((!deferred && !deferred_binding_limit_) ||
          std::ranges::any_of(edge.replay, [](const ReplayInput &input) { return input.drain.has_value(); }));
      body_.calls.push_back(std::move(edge));
      op.callee = callee;
      for (const auto method : mirrored_entries) {
        extraction_.require_callable_body(method, expr.at, false);
        const auto alternative = extraction_.demand_direct_body(method, expr.at, {});
        BoundCall alternative_edge{&expr, alternative, {}};
        alternative_edge.replay = replay_inputs(expr.at);
        body_.calls.push_back(std::move(alternative_edge));
        op.mirrored_selector_entries.push_back(alternative);
      }
      if (selector_overload) {
        const auto method = selector_overload->slice_method;
        extraction_.require_callable_body(method, expr.at, false);
        const auto alternative = extraction_.demand_direct_body(method, expr.at, {});
        BoundCall alternative_edge{&expr, alternative, {}};
        alternative_edge.replay = replay_inputs(expr.at);
        body_.calls.push_back(std::move(alternative_edge));
        op.selector_dispatch = std::make_shared<CheckedOperation::SelectorDispatch>(
            CheckedOperation::SelectorDispatch{selector_overload->argument, alternative});
      }
      bind_ordinary_result(declarations(), target, loans, expr.at, op);
      if (diagonal && (op.arguments.size() != 2 || op.arguments[0].type == op.arguments[1].type))
        implementation_gap(expr.at, "same-type knowhow reduction in seed translation");
      if (predicate) {
        expect(op.type == predicate->domain && !deferred, expr.at, "an immediate comparison returning the declared enum");
        op.comparison_test.emplace(predicate->domain, predicate->code);
        op.type = Type::boolean;
      }
      prepare_here_arguments(expr, target, here_actuals, loans.owners, op, deferred);
      return op;
    }

    CheckedOperation call_dotted_member(const Expression &expr, const Expression &member) {
      const auto &source = *member.children.front();
      if (member.text == "size" && selects_host_arguments(source)) return call_function_value(expr);
      auto target = instance_root(member);
      if (!target) {
        // A reference symbol lends its current target. Keep the selected symbol
        // as the operand site for the owner and incoming requirement as well.
        const auto &inner = ungrouped_expression(source);
        const auto &site = inner.kind == Kind::symbol ? inner : source;
        const auto &receiver = ordinary_operand(site,
            member.text == "size" ? OperandUse::array_view : OperandUse::raw_slot);
        const auto *selected = product_member(receiver.type, member.text);
        if (selected || declarations().builder_type(receiver.type) || receiver.type == Type::never ||
            (expr.children.size() == 1 && (text_type(receiver.type) || receiver.type == Type::uint32 ||
             receiver.type == Type::uint64 ||
             receiver.type.kind == Type::lexical_record ||
             (member.text == "iter" && declarations().intrinsic_rune_array(receiver.type))))) {
          expect(!expr.has_here_body(), expr.at, "seed needs a member call without a supplied body");
          require_readiness(receiver, OperandUse::ordinary_argument, source.at);
          return call(expr, CallSite::value, &receiver, &site, selected).value();
        }
        target = field(member, receiver);
      }
      CheckedOperation invocation;
      invocation.function_value_operand = &member;
      return bind_function_invocation(expr, remember(member, std::move(*target)), 1, std::move(invocation));
    }

    std::optional<Type> specialized_annotation(const Type &annotation) const {
      const auto *lexical = &body_;
      while (lexical->outline) lexical = &extraction_.bodies_.at(lexical->outline->supplier);
      if (const auto found = extraction_.specializations_.find(lexical->instance.method);
          found != extraction_.specializations_.end()) {
        const auto &concrete = found->second;
        const auto &definition = extraction_.declarations_.method(concrete.method.definition);
        auto type = Declarations::apply_direct_types(definition, annotation, concrete.arguments);
        if (type.kind != Type::named) return type;
      }
      return {};
    }

    Type resolve_annotation(const Type &annotation, const Location &at) const {
      if (annotation.kind != Type::named) return annotation;
      if (auto type = specialized_annotation(annotation)) return *type;
      const auto found = names().types.find(annotation.name);
      if (found == names().types.end()) fail(at, "unknown type '" + annotation.name + "'");
      auto selected = found->second;
      if (nominal_template(selected)) {
        const auto &form = declarations().type_family(selected);
        selected.kind = application_kind(selected.kind);
        selected.name = annotation.name;
        for (const auto &argument : annotation.parameters) selected.parameters.push_back(resolve_annotation(argument, at));
        supply_nominal_defaults(selected, form, declarations().nominal_defaults);
        if (selected.parameters.size() != form.type_parameters.size())
          fail(at, "wrong number of type arguments for '" + annotation.name + "' (canonical " +
                   form.at.filename() + "::" + form.name + ")");
      } else if (!annotation.parameters.empty()) fail(at, "type '" + annotation.name + "' does not take type arguments");
      return extraction_.nominal_layouts_.resolve(apply_element_mode(std::move(selected), annotation.element_mode), at);
    }

    void bind_independent_parameters(Outline &outlined) {
      outlined.parameters = outlined.source->parameters;
      for (auto &parameter : outlined.parameters) {
        expect(!parameter.here && !parameter.variadic && !parameter.automatic_conversion &&
               !parameter.selects_caller_place() && parameter.owner.empty() && !parameter.not_init_ref &&
               (parameter.declaration_kind.empty() || parameter.declaration_kind == "val"),
               parameter.at, "seed needs independent lexical procedure inputs");
        parameter.type = resolve_annotation(parameter.type, parameter.at);
        expect(declarations().bits_payload(parameter.type), parameter.at, "seed needs a finite-bits lexical procedure input");
      }
    }

    Type bind_independent_result(const Form &source) {
      auto result = resolve_annotation(*source.result_type, source.at);
      const bool admitted = source.result_kind == "val" ? declarations().bits_payload(result)
          : source.result_kind.empty() && (scalar_type(result) || result == Type::void_type || result == Type::never);
      expect(admitted, source.at, "seed needs a scalar, void or explicit finite-bits val result");
      return result;
    }

    CheckedOperation define_local(const Expression &expr) {
      const auto &source = *expr.definition;
      expect(!body_.outline && source.ordinary_procedure() && !source.name.empty() && source.body &&
             !source.operation && !source.c_linkage && !source.symbolic && !source.explicit_captures &&
             source.owner_parameters.empty() && source.type_parameters.empty() && source.throws_types.empty() &&
             source.result_type && source.result_owner.empty(), expr.at,
             "seed needs a named lexical procedure with a fixed independent signature");
      const auto result = bind_independent_result(source);
      expect(std::ranges::find(owners(), source.name, &OwnerParameter::name) == owners().end(), expr.at,
             "seed has no lexical shadow of an owner name");
      const auto definition = extraction_.local_definitions_.size();
      const auto inserted = declaration_scope().names.emplace(source.name, LocalProcedure{definition}).second;
      expect(inserted, expr.at, "duplicate name in the seed frame");
      auto outlined = outline(source);
      bind_independent_parameters(outlined);
      extraction_.local_definitions_.push_back({std::move(outlined), result, {}});
      return {};
    }

    const Type &handler_contract(size_t id, const Expression &expr) const {
      const auto &symbol = declarations().symbols.at(id);
      expect(symbol.scoped_procedure() && symbol.type->target && !symbol.type->variadic &&
             symbol.type->owners.empty() && symbol.type->argument_modes.empty() &&
             symbol.type->value_result &&
             (declarations().bits_payload(*symbol.type->target) ||
              *symbol.type->target == Type::void_type || *symbol.type->target == Type::never),
             expr.at, "seed needs a fixed procedure symbol with independent inputs and result");
      return *symbol.type;
    }

    size_t named_procedure_family(const Expression &expr, size_t id) const {
      const auto &contract = handler_contract(id, expr);
      const auto name = symbol_name(expr, declarations().symbols.at(id));
      const auto family_id = extraction_.declarations_.procedure_family(module_, expr.text);
      if (!family_id || declarations().families.at(*family_id).symbol != id)
        fail(expr.at, "no selected lexical procedure family for " + name);
      const auto &family = declarations().families.at(*family_id);
      if (family.methods.empty() || !family.declarations.empty())
        implementation_gap(expr.at, "seed needs a complete procedure family for " + name);
      for (const auto member : family.methods) {
        const auto &method = extraction_.declarations_.method(member);
        const auto &source = *method.source;
        if (!source.body || !source.symbolic || source.c_linkage || method.interpretation ||
            !method.operation.empty() || !method.type_parameters.empty() || source.explicit_captures ||
            !method.here.empty() || !method.input_owners().empty() ||
            !std::ranges::all_of(method.input_parameters(), [](const Parameter &parameter) {
              return argument_mode(parameter) == ArgumentMode::value && !parameter.variadic &&
                  !parameter.automatic_conversion && !parameter.selects_caller_place() && !parameter.not_init_ref;
            }) || !std::ranges::all_of(method.parameters, [&](const Type &type) {
              return declarations().bits_payload(type);
            }))
          implementation_gap(expr.at, "seed needs fixed independent procedure methods for " + name);
        if (method.result.mode != ResultMode::value || method.result.type != *contract.target ||
            method.parameters.size() != contract.parameters.size() || method.throws_types != contract.throws_types ||
            (family.methods.size() == 1 && method.parameters != contract.parameters))
          implementation_gap(expr.at, "seed needs compatible fixed procedure signatures for " + name);
      }
      return *family_id;
    }

    bool prepare_handler_operands(const Expression &expr, CheckedOperation &op, bool overloaded) {
      for (const auto &source : expr.children) {
        if (overloaded)
          expect(!bare_numeric_argument(*source), source->at,
                 "seed needs an explicit numeric type for this procedure overload argument");
        const auto &value = bits_copy_operand(*source);
        op.arguments.push_back({ArgumentMode::value, value.type});
        if (value.type == Type::never) {
          // Keep only the reached preparation, with no formal storage.
          op.type = Type::never;
          op.argument_sources.emplace();
          for (const auto &reached : std::span(expr.children).first(op.arguments.size()))
            op.argument_sources->push_back(reached.get());
          return false;
        }
        takes_complete_value(*source, value, value.type);
      }
      return true;
    }

    static std::vector<Type> operand_types(const CheckedOperation &operation) {
      std::vector<Type> types;
      types.reserve(operation.arguments.size());
      for (const auto &argument : operation.arguments) types.push_back(argument.type);
      return types;
    }

    std::optional<size_t> prepare_procedure_call(const Expression &expr, const CheckedFamily &family,
                                                 CheckedOperation &op) {
      const auto first = family.methods.front();
      if (family.methods.size() == 1) {
        const auto &method = extraction_.declarations_.method(first);
        if (expr.lexical_symbol_call) bind_ordinary_actuals(expr, method, op);
        if (!prepare_independent_arguments(expr, method.parameters, op)) return {};
        return first;
      }

      auto candidates = overload_candidates(extraction_.declarations_, expr, family);
      if (!prepare_handler_operands(expr, op, true)) return {};
      const auto selected = rank_overload(extraction_.declarations_, expr, first, std::move(candidates), operand_types(op));
      const auto &formals = extraction_.declarations_.method(selected).parameters;
      for (size_t i = 0; i < formals.size(); ++i) op.arguments[i].type = formals[i];
      return selected;
    }

    CheckedOperation call_named_procedure(const Expression &expr, bool deferred) {
      const auto symbol = selected_symbol(expr);
      const auto family = named_procedure_family(expr, symbol);
      CheckedOperation op;
      op.type = *declarations().symbols.at(symbol).type->target;
      bind_bits_result(op.type, op);
      const auto method = prepare_procedure_call(expr, declarations().families.at(family), op);
      if (!method) return op;
      const auto target = extraction_.demand_body(*method, expr.at);
      BoundCall edge{&expr, target, {}};
      edge.deferred_to_supplier = deferred && supplied_group();
      edge.replay = replay_inputs(expr.at, deferred);
      edge.symbolic_family = family;
      body_.calls.push_back(std::move(edge));
      op.callee = target;
      return op;
    }

    CheckedOperation publish_handler(const Expression &expr, size_t id, ScopedHandlerTarget target) {
      body_.installed_selectors.insert(id);
      const auto plan = extraction_.bind_handler_plan(id, target, executable_);
      if (const auto reached = reaching_guard()) body_.publishing.emplace(&expr, *reached);
      if (target.kind == ScopedHandlerTarget::frame) {
        BoundCall edge{&expr, target.id, {}, true};
        edge.replay = replay_inputs(expr.at);
        body_.calls.push_back(std::move(edge));
      } else {
        body_.replay_families.push_back({target.id, replay_inputs(expr.at)});
        body_.handler_installations.push_back(&expr);
      }
      // Ordinary groups do not restore TLS. A different installation in a
      // nested group can invalidate an enclosing static plan after the join.
      for (auto &scope : std::span(scopes_).first(scopes_.size() - 1)) {
        if (const auto prior = scope.handlers.find(id); prior != scope.handlers.end() && prior->second != plan)
          scope.handlers.erase(prior);
      }
      scopes_.back().handlers.insert_or_assign(id, plan);
      CheckedOperation op;
      op.symbol = id;
      op.installs_handler = plan;
      return op;
    }

    CheckedOperation install_handler(const Expression &expr) {
      const auto id = selected_symbol(expr);
      expect(!in_iteration() && (!body_.outline || (!expr.definition && direct_scope_body())), expr.at,
             "seed needs a live handler in an ordinary procedure frame");
      if (!expr.definition) {
        return publish_handler(expr, id, {ScopedHandlerTarget::family, named_procedure_family(expr, id)});
      }
      const auto &contract = handler_contract(id, expr);
      const auto &source = *expr.definition;
      expect(source.kind == Form::Kind::procedure && source.body &&
             source.owner_parameters.empty() && source.type_parameters.empty() && !source.explicit_captures &&
             source.result_type && source.result_owner.empty(),
             expr.at, "seed needs a live handler in an ordinary procedure frame");
      auto outlined = outline(source);
      outlined.handler = id;
      bind_independent_parameters(outlined);
      const auto result = bind_independent_result(source);
      expect(result == *contract.target && std::ranges::equal(outlined.parameters, contract.parameters, {},
                 &Parameter::type) && std::ranges::equal(source.throws_types, contract.throws_types, {},
                 [&](const Type &type) { return resolve_annotation(type, source.at); }), expr.at,
             "live handler must implement the selected symbol's exact contract");
      const auto callee = extraction_.bodies_.size();
      extraction_.add_outline(std::move(outlined), {result});
      return publish_handler(expr, id, {ScopedHandlerTarget::frame, callee});
    }

    CheckedOperation invoke_handler(const Expression &expr) {
      const auto id = selected_symbol(expr);
      const auto &symbol = declarations().symbols.at(id);
      if (symbol.intrinsic_print) {
        if (expr.children.size() != 1 || expr.has_here_body())
          fail(expr.at, symbol_name(expr, symbol) + " requires one scalar argument");
        const auto &value = operand(expr, 0);
        if (value.type != Type::never && !numeric(value.type) && value.type != Type::boolean)
          fail(expr.children.front()->at, symbol_name(expr, symbol) + " requires one primitive scalar argument");
        CheckedOperation op;
        if (value.type == Type::never) op.type = Type::never;
        op.arguments.push_back({ArgumentMode::value, value.type});
        op.builtin = BuiltinOperation::print;
        return op;
      }
      const auto &contract = handler_contract(id, expr);
      const auto plan = established_handler(id);
      expect(expr.children.size() == contract.parameters.size() && !expr.has_here_body() &&
             std::ranges::none_of(expr.children, [](const auto &source) {
               return source->spread || source->kind == Kind::named_argument;
             }), expr.at, "live handler invocation needs its declared positional arguments");
      CheckedOperation op;
      op.symbol = id;
      op.type = *contract.target;
      bind_bits_result(op.type, op);
      op.invokes_handler.emplace();
      if (!plan) {
        // Keep the pre-operand choice with each path through preparation.
        record_symbol_need(id);
        const bool tracked = !replay_paths_.empty() && !deferred_binding_limit_;
        if (tracked)
          for (auto &path : replay_paths_) path.pins.push_back(selected_handler(path, id));
        const bool prepared = prepare_handler_operands(expr, op, false);
        std::optional<std::set<size_t>> local_plans;
        if (tracked) {
          local_plans.emplace();
          for (auto &path : replay_paths_) {
            const auto selected = path.pins.back();
            path.pins.pop_back();
            if (!selected) local_plans.reset();
            else if (local_plans) local_plans->insert(*selected);
            if (prepared && expr.kind == Kind::behave)
              body_.ambient_current_uses.push_back({&expr.at, id, selected, replay_input(path, expr.at)});
          }
          if (replay_paths_.size() > 1)
            replay_paths_ = join_replay_paths(std::vector<ReplayPath>{}, std::move(replay_paths_));
        } else if (prepared && expr.kind == Kind::behave) {
          for (auto &input : replay_inputs(expr.at))
            body_.ambient_current_uses.push_back({&expr.at, id, {}, std::move(input)});
        }
        if (prepared && executable_)
          body_.ambient_calls.push_back(extraction_.demand_ambient_handler(
              id, expr, operand_types(op), std::move(local_plans)));
        return op;
      }
      op.invokes_handler->plan = *plan;
      const auto target = extraction_.handlers_.at(*plan);
      const bool current = expr.kind == Kind::behave;
      if (target.kind == ScopedHandlerTarget::frame) {
        if (!prepare_independent_arguments(expr, contract.parameters, op)) return op;
        op.callee = target.id;
        if (current) body_.replay_calls.push_back({target.id, replay_inputs(expr.at)});
      } else {
        const auto method = prepare_procedure_call(expr, declarations().families.at(target.id), op);
        if (!method) return op;
        op.callee = extraction_.demand_body(*method, expr.at);
        if (current) body_.replay_families.push_back({target.id, replay_inputs(expr.at)});
      }
      return op;
    }

    static bool capacity_completes(const CheckedOperation &capacity, const Location &at) {
      if (capacity.type == Type::never) return false;
      takes_value(capacity, Type::uint64, at);
      return true;
    }

    bool bind_capacity(const Expression &input, ConstructionBinding *binding, std::optional<size_t> &pending) {
      const BoundOperand source = binding && scalar_recipe_site(input)
          ? bind_scalar_value(input, binding->recipes) : BoundOperand{&extract(input)};
      if (const auto *index = std::get_if<size_t>(&source)) {
        pending = *index;
        return true;
      }
      return capacity_completes(*std::get<const CheckedOperation *>(source), input.at);
    }

    bool check_dbmr_path(const Expression &input) {
      const auto &path = extract(input);
      if (path.type == Type::never) return false;
      expect(text_type(path.type) && path.view && path.read_only && !path.nullable_view,
             input.at, "a DBMR path requires a readonly, non-null text target");
      const auto &written = ungrouped_expression(input);
      if (written.kind == Kind::string_literal)
        expect(c_string_literal(written), written.at, "a DBMR path cannot contain NUL");
      else if (path.type == Type::string)
        record_exception_departure(ExceptionCategory::type_assertion_failed);
      return true;
    }

    CheckedOperation publish_region(const Expression &expr, bool deferred) {
      expect(!deferred && expr.children.size() == 2 && !expr.receiving &&
             std::ranges::none_of(expr.children, [](const auto &input) {
               return input->kind == Kind::named_argument || input->spread || input->checked_ref_argument;
             }), expr.at, "publish requires an owning region and a filename in a synchronous call");
      const auto &source = *expr.children.front();
      const auto &owner = region_source(source);
      CheckedOperation op;
      op.builtin = BuiltinOperation::dbmr_publish;
      if (owner.type == Type::never) return abrupt_place(std::move(op));
      expect(owner.type.kind == Type::region && owner.type.owned && owner.type.target && !owner.read_only,
             source.at, "publish requires a writable owning region");
      op.operand_type = *owner.type.target;
      if (!check_dbmr_path(*expr.children[1])) {
        // Retain the argument plan so entry is abandoned through ordinary custody cleanup.
        op.type = Type::never;
      }
      const auto &path = body_.instance.operations.at(expr.children[1].get());
      op.arguments = {{ArgumentMode::owning_region, owner.type}, {ArgumentMode::borrowed_ref, path.type}};
      if (op.type != Type::never) {
        record_exception_departure(ExceptionCategory::disk_space_exhausted);
        record_exception_departure(ExceptionCategory::io_exception);
        record_exception_departure(ExceptionCategory::type_assertion_failed);
      }
      return op;
    }

    CheckedOperation fresh_region(const Expression &expr, const Type *expected_schema,
                                  ConstructionBinding *binding = nullptr) {
      expect(expr.intrinsic_region, expr.at, "use 'make region' for intrinsic region acquisition");
      expect(expr.annotation || expected_schema, expr.at,
             "intrinsic region acquisition needs a structural root schema");
      const auto schema = expr.annotation ? resolve_annotation(*expr.annotation, expr.at) : *expected_schema;
      const auto &roots = checked_region_roots(declarations(), schema, expr.at);
      CheckedOperation op;
      op.type = owned_region_type(schema);
      op.operand_type = schema;
      op.read_only = expr.read_only;
      if (!expr.initializer_block) {
        if (!check_dbmr_path(*expr.children.front())) return abrupt_place(std::move(op));
        const auto &width = *expr.region_options().front()->children.front();
        std::optional<size_t> pending;
        if (!bind_capacity(width, binding, pending)) return abrupt_place(std::move(op));
        if (pending) std::get<PendingFieldWrites>(binding->operands).region_options.emplace_back(&width, *pending);
        record_exception_departure(ExceptionCategory::invalid_capacity);
        record_exception_departure(ExceptionCategory::io_exception);
        record_exception_departure(ExceptionCategory::type_assertion_failed);
        return op;
      }
      const auto order = product_initializers(roots, expr);

      bool file_backed = false;
      for (const auto &option : expr.region_options()) {
        const auto *input = option->children.front().get();
        if (option->text == "publish_hint") {
          if (!check_dbmr_path(*input)) return abrupt_place(std::move(op));
          file_backed = true;
          continue;
        }
        if (input->kind == Kind::call && names().workspace_limit_selections.contains(input->text) &&
            !visible_local(input->text) && !visible_here_formal(input->text)) {
          expect(option->text == "max_backing_size" && expr.region_options().size() == 1 && input->children.size() == 1 &&
                 input->children.front()->kind != Kind::named_argument && !input->receiving,
                 input->at, "the private workspace limit belongs directly on the sole region maximum");
          op.stable_workspace = true;
          input = input->children.front().get();
        }
        std::optional<size_t> pending;
        if ((op.stable_workspace || !contextual_numeric_operand(*input, Type::uint64)) &&
            !bind_capacity(*input, binding, pending)) return abrupt_place(std::move(op));
        if (option->text == "ptr_bits") record_exception_departure(ExceptionCategory::invalid_capacity);
        if (pending) std::get<PendingFieldWrites>(binding->operands).region_options.emplace_back(input, *pending);
      }
      if (file_backed) {
        record_exception_departure(ExceptionCategory::disk_space_exhausted);
        record_exception_departure(ExceptionCategory::backing_io);
      }
      std::optional<size_t> owner;
      scopes_.emplace_back();
      if (!expr.owner_name.empty()) {
        require_local_name(owners(), expr.at, expr.owner_name);
        auto loan_type = op.type;
        loan_type.owned = false;
        owner = body_.instance.bindings.size() + 1;
        const auto local = add_local(body_, expr.owner_name, loan_type, true, false, true, *owner);
        op.construction_binder_slot = *local.place;
        body_.instance.frame.region_controllers.emplace(*owner, *local.place);
        constructing_regions_.push_back({expr.owner_name, schema, *owner, *local.place, {}});
        // The binder has no ordinary first-class value or outlined capture.
        scopes_.back().names.emplace(expr.owner_name, ExpiredDeferredBinding{});
      }
      const auto bound = bind_region_initializers(expr, roots, order, owner, binding);
      if (owner) constructing_regions_.pop_back();
      scopes_.pop_back();
      if (!bound) return abrupt_place(std::move(op));
      require_field_coverage(expr, std::set(order.begin(), order.end()).size() == roots.fields.size(),
                             "seed needs an initializer for each region root", binding);
      return op;
    }

    bool bind_region_initializers(const Expression &expr, const CheckedSchema &roots, std::span<const size_t> order,
                                  std::optional<size_t> owner, ConstructionBinding *binding) {
      size_t next = 0;
      for (const auto &item : expr.initializer_items()) {
        if (item->kind == Kind::pointer_group) {
          if (extract(*item).type == Type::never) return false;
          continue;
        }
        const auto ordinal = order[next++];
        if (!bind_product_field(*item, roots.fields[ordinal], ordinal, FieldPlacement{owner, true}, binding))
          return false;
        if (owner) constructing_regions_.back().ready.insert(ordinal);
      }
      return true;
    }

    static void require_region_result(const Expression &source, const CheckedOperation &value, const Type &type,
                                      bool read_only = false) {
      if (value.type == Type::never) return;
      expect(value.type == type, source.at, "constructed region does not match the declared root schema");
      expect(!value.read_only || read_only, source.at, "owning region handoff cannot grant writable access");
    }

    std::optional<CheckedOperation> named_region_source(const Expression &source) {
      const auto *local = std::get_if<Local>(find(source.text));
      if (!local || !local->place || region_controller(local->owner) != local->place) return {};
      auto value = name(source);
      value.view = false;
      value.region_holder = local->place;
      return value;
    }

    const CheckedOperation &region_source(const Expression &source, const Type *schema = nullptr) {
      require_executable_expression(source);
      if (source.kind == Kind::grouped)
        return remember(source, grouped_result(region_source(*source.children.front(), schema)));
      if (source.kind == Kind::name)
        if (auto named = named_region_source(source)) return remember(source, std::move(*named));
      if (source.kind == Kind::symbol) {
        const auto &symbol = declarations().symbols.at(selected_symbol(source));
        if (symbol.region_resource())
          fail(source.at, "cannot take ownership from " + symbol_name(source, symbol));
      }
      if (source.kind == Kind::make_region) return remember(source, fresh_region(source, schema));
      if (source.kind == Kind::raise) return extract(source);
      if (source.kind == Kind::call)
        return remember(source, call(source, CallSite::region_binding).value());
      fail(source.at, "seed needs a named region, fresh construction or direct owning region factory");
    }

    BoundOperand bind_region_operand(const Expression &source, std::vector<OperandRecipe> &recipes,
                                    const Type *schema) {
      if (source.kind == Kind::grouped) {
        require_executable_expression(source);
        const auto value = bind_region_operand(*source.children.front(), recipes, schema);
        return finish_scalar_node(source, recipes, {{value}, 1});
      }
      if (source.kind == Kind::make_region) return bind_construction(source, AggregateTarget::object, recipes, {}, schema);
      if (source.kind == Kind::try_scope) return bind_try_operand(source, recipes, NamedArmResult::region, schema);
      if (source.kind == Kind::raise) return bind_scalar_value(source, recipes);
      if (auto call = method_operand_call(source, CallSite::region_binding))
        return bind_operand_call(source, recipes, std::move(*call));
      return &region_source(source, schema);
    }

    CheckedOperation finish_region_binding(const Expression &expr, const CheckedOperation &value) {
      expect(!supplied_body() && !in_iteration() && expr.annotation && expr.annotation->owned &&
             expr.annotation->target && expr.children.size() == 1, expr.at,
             "seed needs a fixed lexical owning region declaration");
      const auto schema = resolve_annotation(*expr.annotation->target, expr.at);
      require_region_result(*expr.children.front(), value, owned_region_type(schema), expr.read_only);
      if (value.type == Type::never) return abrupt_place();

      CheckedOperation op;
      const auto owner = body_.instance.bindings.size() + 1;
      op.region_holder = declare(expr.at, expr.text, value.type, true, expr.read_only, true, owner).place;
      body_.instance.frame.region_controllers.emplace(owner, *op.region_holder);
      return op;
    }

    CheckedOperation bind_region(const Expression &expr) {
      expect(expr.annotation && expr.annotation->target, expr.at, "an owning region binding needs a root schema");
      const auto schema = resolve_annotation(*expr.annotation->target, expr.at);
      return finish_region_binding(expr, region_source(*expr.children.front(), &schema));
    }

    CheckedOperation bind_native_acquisition(const Expression &initializer, const Type &declared) {
      const auto constructed = resolve_annotation(*initializer.annotation, initializer.at);
      const auto id = select_native_constructor(declarations(), declared, constructed, initializer);
      const auto &constructor = declarations().native_constructors.at(id);
      check_native_invocation_kind(&form_, *constructor.source, initializer.at);
      CheckedOperation op;
      op.native_acquisition.emplace(id, &initializer);
      if (constructor.parent) {
        const auto &parent = bind_native_attachment(initializer, *constructor.parent);
        op.type = native_handle_type(constructed, false);
        op.view = true;
        op.owners = parent.owners;
      }
      std::map<size_t, size_t> owners;
      for (size_t i = 0; i < constructor.inputs.size(); ++i) {
        const auto &input = constructor.inputs[i];
        const auto &at = initializer.children[i]->at;
        const bool handle = input.type.kind == Type::c_type_marker;
        const auto &actual = native_operand(*initializer.children[i], input.type,
                                            handle ? OperandUse::native_target : OperandUse::expression);
        if (actual.type == Type::never) return abrupt_place(std::move(op));
        if (!handle) {
          takes_value(actual, input.type, at);
          continue;
        }
        const auto owner = native_loan(actual, input.type, at);
        const auto &parameter = constructor.source->parameters.at(i);
        if (!parameter.read_only && actual.read_only)
          fail(at, "readonly handle cannot supply a writable C constructor argument");
        if (constructor.retained_parent == i) {
          if (!parameter.read_only && const_input_owner(owner))
            fail(at, "const owner cannot supply a writable C constructor parent");
          // Fixed lexical owners and earlier effect installations outlast the
          // child in the existing reverse acquisition order. An input loan
          // stays live through this call's cleanup. Neither adds custody.
          continue;
        }
        if (!constructor.source->owner_parameters.at(*input.owner).read_only && const_input_owner(owner))
          fail(at, "const owner cannot supply a writable C constructor owner");
        bind_native_owner(owners, *input.owner, owner, declarations().symbols.size(), at);
      }
      if (constructor.source->kind != Form::Kind::function)
        for (auto &input : replay_inputs(initializer.at))
          record_foreign_call(body_, constructor.source->kind, false, std::move(input));
      return op;
    }

    void require_region_installation(const Expression &expr, size_t id) const {
      const auto &symbol = declarations().symbols.at(id);
      if (supplied_body() || expr.binding != "<-" || expr.children.size() != 1)
        implementation_gap(expr.at, "seed needs a synchronous owning '<-' installation for " + symbol_name(expr, symbol));
    }

    CheckedOperation finish_region_installation(const Expression &expr, size_t id, const CheckedOperation &source) {
      const auto &input = *expr.children.front();
      const auto &symbol = declarations().symbols.at(id);
      require_region_result(input, source, owned_region_type(*symbol.type->target));
      CheckedOperation op;
      op.symbol = id;
      if (source.type == Type::never) op.type = Type::never;
      return op;
    }

    CheckedOperation install_effect(const Expression &expr, size_t id) {
      const auto &symbol = declarations().symbols.at(id);
      if (symbol.region_resource()) {
        require_region_installation(expr, id);
        return finish_region_installation(expr, id, region_source(*expr.children.front(), symbol.type->target.get()));
      }
      if (symbol.reference) {
        if (declarations().bits_reference(symbol)) {
          expect(expr.binding == "=" && expr.children.size() == 1, expr.at,
                 "a reference effect requires '=' and one target");
          const auto &view = operand(expr, 0);
          CheckedOperation op;
          op.symbol = id;
          if (view.type == Type::never) op.type = Type::never;
          else {
            const auto &source = *expr.children.front();
            expect(view.view && !view.mixed_view &&
                   (view.type == *symbol.type || (view.type == Type::null_ref && symbol.reference->nullable)) &&
                   (symbol.reference->read_only || !view.read_only), source.at,
                   "reference effect requires its declared type and access");
            if (!symbol.reference_region && !view.prepared_reference) {
              expect(view.type != Type::null_ref || !view.owners.empty(), source.at,
                     "a null reference effect needs an explicit owner");
              single_owner(view, source.at);
            }
          }
          return op;
        }
        const auto &target = reference_target(expr, id);
        expect(!supplied_body() && (!body_.outline || form_.implicit_scope) &&
               expr.binding == "=" && expr.children.size() == 1,
               expr.at, "seed needs a synchronous borrowed reference effect");
        const auto &view = operand(expr, 0);
        const auto owner = single_owner(view, expr.children.front()->at);
        expect(view.type == target && !view.read_only && !const_input_owner(owner),
               expr.children.front()->at, "seed needs the declared writable target of a borrowed effect");
        CheckedOperation op;
        op.symbol = id;
        return op;
      }
      if (symbol.type && scalar_type(*symbol.type)) {
        expect(expr.binding == "<-" && expr.children.size() == 1, expr.at,
               "a scalar symbol installation requires an explicit value transfer");
        const auto &value = operand(expr, 0);
        CheckedOperation op;
        op.symbol = id;
        op.operand_type = *symbol.type;
        if (value.type == Type::never) op.type = Type::never;
        else takes_value(value, *symbol.type, expr.children.front()->at);
        return op;
      }
      require_owning_symbol(expr, id);
      expect(!delayed_supplier_body(), expr.at, "seed has no owning native effect in a supplier-deferred body");
      if (expr.binding != "<-" || expr.children.size() != 1)
        fail(expr.at, "an owning effect for " + symbol_name(expr, symbol) + " requires '<-' and fresh 'make own handle' construction");
      const auto &initializer = ungrouped_expression(*expr.children.front());
      if (initializer.kind != Kind::make_owned_handle || !initializer.annotation)
        fail(initializer.at, "an owning effect for " + symbol_name(expr, symbol) + " requires fresh 'make own handle' construction");
      const auto &type = *symbol.type;
      auto op = bind_native_acquisition(initializer, {Type::c_type_marker, type.name, type.identity});
      op.symbol = id;
      op.operand_type = type;
      return op;
    }

    CheckedOperation install_effect_group(const Expression &expr) {
      std::set<size_t> destinations;
      std::vector<CheckedOperation> prepared;
      CheckedOperation result;
      for (const auto &member : expr.children) {
        require_executable_expression(*member);
        const auto id = selected_symbol(*member);
        const auto &symbol = declarations().symbols.at(id);
        expect(symbol.type && (symbol.reference || scalar_type(*symbol.type)), member->at,
               "seed needs a reference or independent scalar in an effect group");
        expect(destinations.insert(id).second, member->at,
               "seed needs distinct destinations in an effect group");
        prepared.push_back(install_effect(*member, id));
        if (prepared.back().type == Type::never) {
          result.type = Type::never;
          break;
        }
      }
      for (size_t i = 0; i < prepared.size(); ++i) {
        prepared[i].publishes_effect = result.type != Type::never;
        remember(*expr.children[i], std::move(prepared[i]));
      }
      return result;
    }

    const CheckedOperation &bind_native_attachment(const Expression &expr, const Type &parent) {
      const auto &placement = *expr.children.back();
      expect(!delayed_supplier_body(), placement.at, "seed needs a synchronous C handle attachment");
      const auto required = "make handle requires a live owned '" + parent.name + "' handle";
      if (!visible_local(placement.text)) fail(placement.at, required);
      auto operand = name(placement);
      const auto *local = std::get_if<Local>(find(placement.text));
      if (!local || !local->place || (!operand.reborrows_native_owner && !local->native_attachment_owner) ||
          !matches_native_handle(operand.type, parent))
        fail(placement.at, required);
      if (operand.read_only || const_input_owner(local->owner))
        fail(placement.at, "a readonly native handle cannot attach a child");
      return remember(placement, std::move(operand), false, OperandUse::native_target);
    }

    std::optional<size_t> established_native_owner(const std::string &name, const Location &at) const {
      const auto lexical_owner = [&](const Binding &binding, const CheckedInstance &frame) {
        const auto *local = std::get_if<Local>(&binding);
        expect(local && local->place && frame.bindings[local->binding].type.kind == Type::native_handle &&
               (frame.bindings[local->binding].type.owned || local->native_attachment_owner),
               at, "a native loan needs a live owning handle or a declared input owner");
        return local->owner;
      };
      if (const auto *binding = find(name)) return lexical_owner(*binding, body_.instance);
      if (body_.outline && forwards_outer_inputs(*body_.outline)) {
        std::optional<std::pair<size_t, size_t>> owner;
        if (const auto outer = lookup_outer(name, &Outline::visible)) {
          const auto &frame = extraction_.bodies_.at(outer->supplier).instance;
          owner = std::pair{outer->supplier, lexical_owner(outer->value, frame)};
        } else owner = outer_owner_role(name);
        if (owner) {
          // The initializer established the actual owner. This annotation
          // checks that mapping without adding another capture.
          auto [supplier, actual] = *owner;
          for (const auto id : capture_path(supplier)) {
            const auto &roles = extraction_.bodies_.at(id).outline->owners;
            const auto found = std::ranges::find(roles, std::optional{actual});
            if (found == roles.end()) return {};
            actual = input_owner(found - roles.begin());
          }
          return actual;
        }
      }
      return input_owner(owner_role(name, at));
    }

    CheckedOperation bind_native_handle(const Expression &expr) {
      expect(!delayed_supplier_body() && expr.annotation && expr.children.size() == 1, expr.at,
             "seed needs a lexical C handle declaration in an independent full scope");
      if (supplied_group() || in_iteration())
        fail(expr.at, "a here group or loop body needs a nested full scope for a C handle declaration");
      const auto marker = resolve_annotation(*expr.annotation, expr.at);
      CheckedOperation op;
      if (expr.binding == "<-") {
        const auto &initializer = ungrouped_expression(*expr.children.front());
        expect(initializer.kind == Kind::make_owned_handle && initializer.annotation, initializer.at,
               "seed needs a fresh owning C handle initializer");
        op = bind_native_acquisition(initializer, marker);
        if (op.type == Type::never) return op;
        // The low owner keys name local storage in this activation's frame.
        // They carry no allocation capability.
        const auto owner = body_.instance.bindings.size() + 1;
        op.place = declare(expr.at, expr.text, native_handle_type(marker, true), true, false, true, owner).place;
      } else {
        expect(expr.binding == "=", expr.at, "seed needs a borrowed handle declaration");
        const auto &initial = operand(expr, 0);
        if (initial.type == Type::never) return operand_result(initial);
        const auto owner = native_loan(initial, marker, expr.children.front()->at);
        if (!expr.owner_name.empty() && expr.owner_name != "handle" &&
            established_native_owner(expr.owner_name, expr.at) != owner)
          fail(expr.at, "borrowed handle initializer has a different actual owner");
        op.place = declare(expr.at, expr.text, initial.type, true, initial.read_only, expr.fixed_binding, owner).place;
      }
      return op;
    }

    enum class AggregateTarget { object, copy_scratch, inline_field };

    CheckedOperation aggregate_construction(const Type &type, size_t owner, AggregateTarget target,
                                            const Location &at) {
      CheckedOperation op;
      op.type = op.operand_type = type;
      op.view = true;
      if (target != AggregateTarget::inline_field) op.owners.insert(owner);
      if (!owner) {
        if (in_iteration() && target == AggregateTarget::object) {
          // An earlier construction can still be selected by a reference in this full scope.
          op.lexical_row_allocator = Allocator{Allocator::lexical};
        } else if (target != AggregateTarget::inline_field) {
          op.place = storage(type.kind == Type::sum ? "$sum" : "$product", type, 0, false, false);
        }
        return op;
      }

      const auto placement = owner_placement(owner);
      expect(target == AggregateTarget::object && placement && product_allocation_permitted(owner),
             at, "seed needs a known writable owner for placed construction");
      if (*placement == OwnerPlacement::region) op.regional_storage = true;
      else {
        const auto role = null_target - 1 - owner;
        op.lexical_row_allocator = Allocator{Allocator::input, role};
        body_.allocations.insert(role);
      }
      return op;
    }

    static CheckedOperation finish_field_initializer(const CheckedProgram &program, const Expression &item,
                                               CheckedOperation write, const CheckedOperation &source,
                                               const std::optional<ReferenceField> &reference) {
      if (source.type == Type::never) return abrupt_place(std::move(write));
      if (source.readiness != PayloadReadiness::ready)
        expect(reference && reference->raw_target && source.readiness == PayloadReadiness::raw_elements,
               item.children.back()->at, "an array with raw elements requires a raw stored reference");
      if (write.initialize_nested_product || write.initialize_nested_array) return write;

      const auto &input = *item.children.back();
      if (reference) {
        const auto &placement = reference->placement;
        const bool nullable = reference->storage == PlaceKind::pointer;
        const bool null = source.type == Type::null_ref;
        if (placement.regional && scalar_type(write.operand_type) && !null && !source.view) {
          expect(input.kind != Kind::conditional && input.kind != Kind::case_expression, input.at,
                 "seed needs an explicit scalar value projection for this reference field initializer");
          takes_value(source, write.operand_type, input.at);
          write.allocates_scalar_field = true;
        } else {
          expect((null && nullable && source.owners.empty()) ||
                 (placement.owner && admits_reference(source, write.operand_type, *placement.owner, nullable,
                                                      reference->read_only, input.at, &program)),
                 input.at, "reference field initializer must preserve type, owner and target access");
        }
      } else if (write.product_field && !inline_aggregate_type(write.operand_type))
        takes_value(source, write.operand_type, input.at);
      else takes_payload(program, source, write.operand_type, write.product_field ? input.at : item.at);
      return write;
    }

    BoundOperand bind_inline_product(const Expression &input, const Type &type, ConstructionBinding *parent,
                                     std::optional<FieldPlacement> placement) {
      expect(construction_type(input) == type, input.at, "seed needs a complete braced product initializer");
      if (!parent) return &remember(input, make_product(input, type, AggregateTarget::inline_field, nullptr, placement));
      ConstructionBinding child{parent->recipes};
      const auto before = child.recipes.size();
      auto operation = make_product(input, type, AggregateTarget::inline_field, &child, placement);
      return finish_construction(input, std::move(operation), std::move(child), before);
    }

    BoundOperand bind_regional_array_field(const Expression &input, const Type &type, ConstructionBinding *parent) {
      if (!parent) return &remember(input, make_array(input, type, nullptr, true), false, OperandUse::array_view);
      ConstructionBinding child{parent->recipes};
      const auto before = child.recipes.size();
      auto operation = make_array(input, type, &child, true);
      return finish_construction(input, std::move(operation), std::move(child), before, OperandUse::array_view);
    }

    bool bind_field_initializer(const Expression &item, CheckedOperation write, ConstructionBinding *binding,
                          std::optional<ReferenceField> reference = {}) {
      const auto &input = *item.children.back();
      const auto &type = write.operand_type;
      BoundOperand source;
      if (write.initialize_nested_array) source = bind_regional_array_field(input, type, binding);
      else if (write.initialize_nested_product)
        source = bind_inline_product(input, type, binding, reference ? std::optional{reference->placement} : std::nullopt);
      else if (reference && (!reference->placement.regional || !scalar_type(type)))
        source = &extract(input, false, false, reference->raw_target ? OperandUse::array_view : OperandUse::expression);
      else if (const auto *literal = reference ? nullptr : contextual_numeric_operand(input, type))
        source = literal;
      else if (binding && scalar_type(type) && scalar_recipe_site(input))
        source = bind_scalar_value(input, binding->recipes);
      else if (scalar_type(type) && implicit_scope_call(input)) {
        prepare_scope_value(input, type);
        write.allocates_scalar_field = reference.has_value();
        remember(item, std::move(write));
        return true;
      } else if (inline_aggregate_type(type)) {
        source = binding ? bind_payload_operand(input, binding->recipes) : BoundOperand{&bits_copy_operand(input)};
      } else {
        const bool contextual = !reference && write.product_field && numeric(type) &&
            ungrouped_expression(input).kind == Kind::conditional;
        source = &extract(input, false, false, OperandUse::expression, contextual ? &type : nullptr);
      }

      if (const auto *pending = std::get_if<size_t>(&source)) {
        const auto index = binding->recipes.size();
        binding->recipes.push_back({&item, PreparedFieldInitializer{std::move(write), *pending, reference}});
        std::get<PendingFieldWrites>(binding->operands).writes.push_back(index);
        return true;
      }
      const auto &ready = *std::get<const CheckedOperation *>(source);
      write = finish_field_initializer(declarations(), item, std::move(write), ready, reference);
      const auto use = !reference && !ready.targets.contains(null_target) ? OperandUse::bits_initializer
                                                                        : OperandUse::expression;
      return remember(item, std::move(write), false, use).type != Type::never;
    }

    static void require_field_coverage(const Expression &expr, bool covered,
                                       const char *error, ConstructionBinding *binding) {
      if (covered) return;
      if (!binding) implementation_gap(expr.at, error);
      auto &fields = std::get<PendingFieldWrites>(binding->operands);
      if (fields.writes.empty() && !fields.exception_placement && fields.region_options.empty())
        implementation_gap(expr.at, error);
      fields.missing_field_error = error;
    }

    bool bind_text_field(const Expression &item, size_t owner, bool first, ConstructionBinding *binding,
                         std::optional<size_t> product_field = {}) {
      const auto &input = *item.children.back();
      const auto *selected = family("<-");
      const auto source = binding && scalar_recipe_site(input) ? bind_scalar_value(input, binding->recipes)
                                                               : BoundOperand{&extract(input)};
      if (const auto *pending = std::get_if<size_t>(&source)) {
        const auto index = binding->recipes.size();
        binding->recipes.push_back({&item, PreparedTextInitializer{*pending, owner, first, product_field,
            {selected, selected ? replay_inputs(item.at) : ReplayInputs{}}}});
        std::get<PendingFieldWrites>(binding->operands).writes.push_back(index);
        return true;
      }
      const auto &ready = **std::get_if<const CheckedOperation *>(&source);
      auto write = bind_text_policy(item, selected, Type::string, owner, true, ready, first);
      write.product_field = product_field;
      return remember(item, std::move(write)).type != Type::never;
    }

    bool bind_product_field(const Expression &item, const CheckedSchema::Field &field, size_t ordinal,
                            FieldPlacement placement, ConstructionBinding *binding) {
      const auto &input = *item.children.back();
      CheckedOperation write;
      const auto &type = field.type;
      write.type = write.operand_type = type;
      write.product_field = ordinal;
      const bool reference = field.storage != PlaceKind::value;
      if (type.kind == Type::raw_extent)
        expect(placement.regional, item.at, "a stored raw pointer requires regional placement");
      if (!reference) expect(declarations().bits_payload(type), item.at,
                             "seed needs an inline bits field in a braced product initializer");
      const bool contextual_make = input.kind == Kind::make_object && input.owner_name.empty();
      if (type.kind == Type::abstract_type && contextual_make && input.initializer_block) {
        const auto concrete = construction_type(input);
        expect(concrete.kind == Type::product && declarations().conforms_to(concrete, type), input.at,
               "the selected root initializer needs a concrete conformer");
        write.operand_type = concrete;
      }
      write.initialize_nested_product = (!reference || placement.regional) && write.operand_type.kind == Type::product &&
          contextual_make && input.initializer_block;
      write.initialize_nested_array = reference && placement.regional && type.kind == Type::array &&
          contextual_make && construction_type(input) == type;
      return bind_field_initializer(item, std::move(write), binding, reference
          ? std::optional{ReferenceField{placement, field.storage, field.readonly_target(), field.source->raw_target}}
          : std::nullopt);
    }

    const CheckedSchema::Field &required_instance_root(size_t schema, const Location &at) const {
      const auto &fields = declarations().schemas.at(schema).fields;
      if (fields.size() != 1 || fields.front().storage != PlaceKind::reference ||
          (fields.front().type.kind != Type::product && fields.front().type.kind != Type::abstract_type) ||
          declarations().builder_type(fields.front().type) ||
          fields.front().source->raw_target)
        implementation_gap(at, "a structural owner schema outside one required record or abstract reference");
      return fields.front();
    }

    const std::string &placement_root_name(const Expression &expr, size_t required_schema,
                                           const CheckedSchema::Field &required) const {
      if (!expr.owner_root_view) return required.source->name;
      const auto &view = *expr.owner_root_view;
      const auto selected = resolve_annotation(view.schema, expr.at);
      expect(selected.kind == Type::region_schema && selected.identity == required_schema, expr.at,
             "the adapted owner schema must match the product's root requirement");
      expect(view.aliases.size() == 1 && view.aliases.front().second.text == required.source->name,
             expr.at, "the owner adaptation must map the required root name exactly once");
      return view.aliases.front().first.text;
    }

    std::optional<Type> bundled_lang_type(const std::string &spelling) const {
      const auto &source = extraction_.declarations_.source_;
      if (!source.bundled_cod_lang) return {};
      const auto &types = extraction_.declarations_.modules_.at(*source.bundled_cod_lang).types;
      const auto found = types.find(spelling);
      return found == types.end() ? std::nullopt : std::optional{found->second};
    }

    CheckedOperation::PlacementRoot bind_placement_root(const Expression &expr, size_t owner, const std::string &source_name,
                                                        const CheckedSchema::Field &required) const {
      const auto controller = region_controller(owner);
      if (!controller || !find(expr.owner_name))
        implementation_gap(expr.at, "instance-bound root selection outside a named owning region");
      const auto &region = body_.instance.storage.at(*controller).type;
      expect(region.target && region.target->kind == Type::region_schema, expr.at,
             "instance-bound root selection needs a structural region");
      const auto &fields = declarations().schemas.at(region.target->identity).fields;
      const auto selected = std::ranges::find_if(fields, [&](const auto &field) {
        return field.source->name == source_name;
      });
      if (selected == fields.end()) fail(expr.at, "unknown selected owner root '" + source_name + "'");
      const bool adapts_manager = expr.owner_root_view && required.type == bundled_lang_type("Reuse") &&
          selected->type.kind == Type::product && declarations().conforms_to(selected->type, required.type);
      if (selected->storage != PlaceKind::reference || (selected->type != required.type && !adapts_manager) ||
          selected->source->raw_target || (!required.readonly_target() && selected->readonly_target()))
        fail(expr.at, "owner root '" + source_name + "' must supply the required type, reference mode and target access");
      const auto ordinal = static_cast<size_t>(selected - fields.begin());
      require_ready_root(owner, ordinal, expr.at);
      return {region.target->identity, ordinal};
    }

    void prepare_product_root(CheckedOperation &operation, const Expression &expr, const CheckedSchema &schema,
                              size_t owner, bool object_placement) {
      if (const auto required = schema.owner_root_schema) {
        if (!object_placement)
          implementation_gap(expr.at, "instance-bound product construction in an inline place");
        const auto &root = required_instance_root(*required, expr.at);
        if (root.type.kind == Type::abstract_type && !schema.placement_root_field)
          implementation_gap(expr.at, "capturing an abstract owner root needs its fixed field");
        const auto &name = placement_root_name(expr, *required, root);
        if (expr.owner_root_view && name == "noreuse" && root.type == bundled_lang_type("Reuse")) {
          if (!operation.regional_storage && (owner || !schema.placement_root_field))
            implementation_gap(expr.at, "an intrinsic policy outside a fixed collection field");
          operation.selected_root = CheckedOperation::FreshPlacementRoot{};
          return;
        }
        if (operation.regional_storage)
          operation.selected_root = bind_placement_root(expr, owner, name, root);
        else implementation_gap(expr.at, "this lexical placement needs the intrinsic Reuse policy");
      } else if (expr.owner_root_view) {
        implementation_gap(expr.at, "an adapted owner view without an instance-bound product requirement");
      }
    }

    CheckedOperation make_product(const Expression &expr, const Type &type, AggregateTarget target,
                                  ConstructionBinding *binding = nullptr, std::optional<FieldPlacement> inline_placement = {},
                                  std::optional<size_t> managed_owner = {}) {
      const auto &record = declarations().schemas.at(type.identity);
      const bool copy_words = expr.constructor_arguments && record.word_constructor && !inline_placement &&
          target == AggregateTarget::object && expr.children.size() == record.fields.size();
      expect(expr.kind == Kind::make_object && (copy_words || (!expr.constructor_arguments && expr.initializer_block)),
             expr.at, "seed needs a complete product initializer");
      const auto owner = managed_owner ? *managed_owner : named_owner(expr.owner_name, expr.at, false, true);
      if (!owner && !inline_placement)
        expect(declarations().bits_payload(type) ||
               (target == AggregateTarget::object && !in_iteration() && extraction_.reference_product(type)),
               expr.at, "seed needs a complete braced product with an admitted allocation owner");
      auto op = aggregate_construction(type, owner, target, expr.at);
      if (op.regional_storage && target == AggregateTarget::object) op.extent_allocator = allocator_for(owner);
      const auto &schema = declarations().schemas.at(type.identity);
      prepare_product_root(op, expr, schema, owner, target == AggregateTarget::object && !inline_placement);
      if (copy_words) {
        for (const auto &argument : expr.children) {
          const auto position = argument->kind == Kind::named_argument
              ? product_field(schema, *argument) : op.argument_order.size();
          const auto &value = extract(written_argument(*argument), false, false, OperandUse::expression,
                                      &schema.fields[position].type);
          if (value.type == Type::never) return abrupt_place(std::move(op));
          expect(value.type == Type::uint64, argument->at, "seed needs a UInt64 constructor argument");
          op.argument_order.push_back(position);
        }
        return op;
      }
      const auto order = product_initializers(schema, expr);
      const auto placement = inline_placement.value_or(FieldPlacement{owner, op.regional_storage});
      std::set<size_t> supplied;
      if (schema.placement_root_field) supplied.insert(*schema.placement_root_field);
      for (size_t i = 0; i < order.size(); ++i) {
        const auto ordinal = order[i];
        const bool first = supplied.insert(ordinal).second;
        const auto &field = schema.fields[ordinal];
        const auto &item = *expr.initializer_items()[i];
        if (field.direct_text_place())
          expect(placement.owner.has_value(), item.at, "seed needs the containing owner of the direct String field");
        const bool completes = field.direct_text_place() ? bind_text_field(item, *placement.owner, first, binding, ordinal)
                                                        : bind_product_field(item, field, ordinal, placement, binding);
        if (!completes) return abrupt_place(std::move(op));
      }
      require_field_coverage(expr, supplied.size() == schema.fields.size(),
                             "seed needs an initializer for each product field", binding);
      return op;
    }

    CheckedOperation make_scalar(const Expression &expr, const Type &type,
                                 std::optional<size_t> managed_owner = {}) {
      expect(!expr.constructor_arguments && (!supplied_body() || delayed_supplier_body()),
             expr.at, "seed needs a scalar reservation or make by init with an admitted owner");
      const auto owner = managed_owner ? *managed_owner : named_owner(expr.owner_name, expr.at, false, true);
      CheckedOperation op;
      op.type = op.operand_type = type;
      op.view = true;
      op.owners.insert(owner);
      if (!owner && !in_iteration()) {
        op.place = storage("$scalar", type, owner, false, false);
      } else if (body_.instance.frame.exception_backings.contains(owner)) {
        op.regional_storage = true;
      } else {
        op.extent_allocator = allocator_for(owner);
        expect(op.extent_allocator.has_value(), expr.at, "scalar construction requires a writable allocation owner");
        const auto placement = owner_placement(owner);
        expect(placement.has_value(), expr.at, "scalar construction requires a known owner placement");
        op.regional_storage = *placement == OwnerPlacement::region;
      }
      if (expr.initializer_block) {
        const auto *initializer = expr.construction_initializer();
        expect(initializer && !initializer->children.empty(), expr.at,
               "a scalar initializer block must produce a value");
        const auto &input = extract(*initializer);
        if (input.type == Type::never) return abrupt_place(std::move(op));
        takes_value(input, type, initializer->at);
      }
      return op;
    }

    template<typename Check>
    bool bind_text_operands(const Expression &expr, CheckedOperation &op, PendingTextOperands &operands,
                            std::vector<OperandRecipe> *recipes, Check check) {
      bool pending = false;
      for (size_t i = 0; i < expr.children.size(); ++i) {
        const auto &input = *expr.children[i];
        const auto source = recipes && scalar_recipe_site(input) ? bind_scalar_value(input, *recipes)
                                                                 : BoundOperand{&operand(expr, i)};
        pending |= std::holds_alternative<size_t>(source);
        if (pending) operands.inputs[i] = source;
        if (const auto *ready = std::get_if<const CheckedOperation *>(&source)) {
          if ((*ready)->type == Type::never) {
            if (!pending) op = abrupt_place(std::move(op));
            break;
          }
          if (!pending) check(i, **ready);
        }
      }
      return pending;
    }

    template<typename Read, typename Check>
    static void complete_text_operands(CheckedOperation &op, const PendingTextOperands &operands, Read read, Check check) {
      for (size_t i = 0; i < operands.inputs.size(); ++i) {
        if (!operands.inputs[i]) continue;
        const auto &input = read(*operands.inputs[i]);
        if (input.type == Type::never) {
          op = abrupt_place(std::move(op));
          return;
        }
        check(i, input);
      }
    }

    static void check_text_piece(const CheckedProgram &program, const Location &at, size_t index,
                                 const CheckedOperation &piece, CheckedOperation::TextAllocation &allocation) {
      if (!text_piece(program, piece.type)) fail(at, "text construction requires a text piece");
      single_owner(piece, at);
      if (program.builder_type(piece.type)) allocation.builder_inputs |= 1u << index;
    }

    static void finish_text_allocation(CheckedOperation &operation) {
      if (operation.type == Type::never) return;
      using Allocation = CheckedOperation::TextAllocation;
      auto &plan = *operation.text_allocation;
      if (plan.kind == Allocation::text && plan.builder_inputs) {
        plan.kind = Allocation::builder_snapshot;
      }
    }

    CheckedOperation make_text(const Expression &expr, const Type &type, bool builder,
                               const std::string &contextual_owner, ConstructionBinding *binding) {
      expect((!builder || expr.owner_name.empty() || expr.owner_name == "here") &&
             !in_iteration() && !supplied_body(), expr.at, "seed needs text in an admitted allocation scope");
      const auto &written_owner = !builder && expr.owner_name.empty() ? contextual_owner : expr.owner_name;
      const auto owner = named_owner(written_owner, expr.at);
      const auto allocator = allocator_for(owner);
      const auto placement = owner_placement(owner);
      expect(placement && allocator && (!builder || *placement == OwnerPlacement::lexical),
             expr.at, "seed needs a writable allocation owner with an established placement for text");
      const auto count = expr.children.size();
      if (!expr.constructor_arguments || (builder ? count != 0 && count != 2 : count != 1))
        fail(expr.at, builder ? "a lexical text builder requires zero arguments or two positional text pieces"
                             : "make String requires one positional text operand");
      using Allocation = CheckedOperation::TextAllocation;
      CheckedOperation op;
      op.type = op.operand_type = type;
      op.view = true;
      op.read_only = !builder;
      op.owners.insert(owner);
      op.regional_storage = *placement == OwnerPlacement::region;
      auto &plan = op.text_allocation.emplace(builder ? Allocation::builder : Allocation::text);
      if (owner) op.extent_allocator = allocator;
      PendingTextOperands operands;
      if (bind_text_operands(expr, op, operands, binding ? &binding->recipes : nullptr,
          [&](size_t i, const CheckedOperation &piece) {
            check_text_piece(declarations(), expr.children[i]->at, i, piece, plan);
          }))
        binding->operands = std::move(operands);
      else finish_text_allocation(op);
      return op;
    }

    void bind_product_initializer(CheckedOperation &op, const Expression &expr, const Type &type,
                                  size_t initializer, size_t owner, OwnerPlacement placement) {
      op.callee = extraction_.product_initializer(initializer, type, placement, expr.at);
      op.owner_arguments.push_back(owner);
      BoundCall edge{&expr, *op.callee, {}};
      if (const auto allocator = allocator_for(owner)) edge.owners.emplace(0, *allocator);
      edge.replay = replay_inputs(expr.at);
      body_.calls.push_back(std::move(edge));
    }

    CheckedOperation make_initialized_product(const Expression &expr, const Type &type, size_t initializer) {
      expect(expr.constructor_arguments && expr.children.empty(), expr.at,
             "seed needs the niladic initializer for this generic product");
      const auto owner = named_owner(expr.owner_name, expr.at, false, true);
      if (body_.instance.frame.exception_backings.contains(owner))
        implementation_gap(expr.at, "allocating by a product constructor in a named exception owner");
      auto op = aggregate_construction(type, owner, AggregateTarget::object, expr.at);
      const auto placement = op.regional_storage ? OwnerPlacement::region : OwnerPlacement::lexical;
      prepare_product_root(op, expr, declarations().schemas.at(type.identity), owner, true);
      bind_product_initializer(op, expr, type, initializer, owner, placement);
      return op;
    }

    enum class OperandCompletion { normal, abrupt };

    static CheckedOperation default_literal(const auto &policies, const Expression &expr) {
      const auto next = std::ranges::upper_bound(policies, expr.at.span.first, {},
                                                 [](const auto &policy) { return policy.after; });
      if (next == policies.begin()) return numeric_literal(expr);
      return defaulted_numeric_literal(expr, std::prev(next)->choices);
    }

    std::optional<Type> static_array_element_head(const Expression &expr) const {
      if (expr.kind != Kind::index) return {};
      const auto &head = *expr.children.front();
      if (head.kind != Kind::name || find(head.text) || family(head.text) || names().values.contains(head.text))
        return {};
      if (const auto builtin = builtin_numeric_type(head.text)) return *builtin;
      if (head.text == "String") return Type::string;
      if (head.text == "CString") return Type::c_string;
      if (head.text == "Rune") return Type::rune;
      if (head.text == "bool") return Type::boolean;
      if (auto type = specialized_annotation({Type::named, head.text})) return type;
      if (const auto found = names().types.find(head.text); found != names().types.end()) return found->second;
      return {};
    }

    static bool static_array_site(const Expression &expr, const std::optional<Type> &head) {
      return expr.kind == Kind::array_literal || head.has_value();
    }

    static bool constant_array_element(const Expression &expr) {
      const auto &site = ungrouped_expression(expr);
      if (site.kind == Kind::boolean || site.kind == Kind::string_literal) return true;
      if (site.kind != Kind::typed_expression || !site.declaration_kind.empty()) return false;
      const auto &input = ungrouped_expression(*site.children.front());
      return input.kind == Kind::integer || input.kind == Kind::real || input.kind == Kind::string_literal;
    }

    template<typename Admits>
    std::optional<Type> common_numeric_default(const Expression &expr, std::span<const CallNumeral> numerals,
                                               Admits admits) const {
      const bool real = std::ranges::any_of(numerals, [](const auto &numeral) {
        return std::holds_alternative<const Expression *>(numeral);
      });
      const auto fits = [&](const Type &type) {
        return admits(type) &&
            std::ranges::all_of(numerals, [&](const auto &numeral) { return fits_numeric_formal(numeral, type); });
      };
      const auto &policies = names().numeric_defaults;
      const auto next = std::ranges::upper_bound(policies, expr.at.span.first, {},
                                                [](const auto &policy) { return policy.after; });
      if (next != policies.begin()) {
        const auto &choices = std::prev(next)->choices;
        if (const auto chosen = std::ranges::find_if(choices, fits); chosen != choices.end()) return *chosen;
        if (!real || std::ranges::any_of(choices, floating)) return {};
      }
      const Type fallback = real ? Type::float64 : Type::integer;
      return fits(fallback) ? std::optional{fallback} : std::nullopt;
    }

    Type array_numeric_default(const Expression &expr, std::span<const CallNumeral> numerals) const {
      const auto chosen = common_numeric_default(expr, numerals, [](const Type &) { return true; });
      expect(chosen.has_value(), expr.at, "array elements do not fit one eligible numeric default");
      return *chosen;
    }

    static bool accepts_array_element(const Type &from, const Type &to) {
      return transfers_value(from, to) || widens_text(from, to);
    }

    static bool fits_static_array(const StaticArrayInputs &input, const CheckedArray &array) {
      if (array.source != &intrinsic_array_family() || (input.head && *input.head != array.element)) return false;
      return std::ranges::all_of(input.elements, [&](const auto &item) {
        if (const auto *type = std::get_if<Type>(&item)) return accepts_array_element(*type, array.element);
        return fits_numeric_formal(std::get<CallNumeral>(item), array.element);
      });
    }

    StaticArrayInputs prepare_static_array(const Expression &expr, std::optional<Type> head) {
      StaticArrayInputs input{std::move(head), {}, {}};
      const auto elements = std::span(expr.children).subspan(input.head ? 1 : 0);
      if (input.head == Type::rune && elements.size() == 1 && elements.front()->kind == Kind::string_literal &&
          !elements.front()->multiline_text && !elements.front()->spread) {
        const auto &literal = *elements.front();
        auto runes = std::make_shared<std::vector<std::uint32_t>>();
        const auto *bytes = reinterpret_cast<const std::uint8_t *>(literal.text.data());
        for (size_t i = 0; i < literal.text.size();) {
          std::uint32_t scalar = 0;
          const auto width = cod_utf8_decode(bytes + i, literal.text.size() - i, &scalar);
          expect(width != 0, literal.at, "invalid UTF-8 in Rune array literal");
          runes->push_back(scalar);
          i += width;
        }
        input.rune_elements = std::move(runes);
        return input;
      }
      input.elements.reserve(elements.size());
      for (const auto &source : elements) {
        expect(!source->spread, source->at, "array literal does not expand a runtime array");
        if (const auto numeral = bare_numeral(*source)) input.elements.emplace_back(*numeral);
        else {
          expect(constant_array_element(*source), source->at, "array literal needs an image-constructible constant");
          extract(*source);
          const auto &fact = body_.instance.operations.at(&ungrouped_expression(*source));
          expect(fact.scalar_literal || fact.type == Type::boolean || text_type(fact.type), source->at,
                 "array literal needs an image-constructible constant");
          input.elements.emplace_back(fact.type);
        }
      }
      return input;
    }

    CheckedOperation static_array(const Expression &expr, const StaticArrayInputs &input, const Type *context) {
      const auto elements = std::span(expr.children).subspan(input.head ? 1 : 0);
      const CheckedArray *receiving = context && context->kind == Type::array
          ? &declarations().arrays.at(context->identity) : nullptr;
      if (receiving && receiving->source != &intrinsic_array_family())
        fail(expr.at, "array literal requires an intrinsic array type");
      if (input.head && receiving && *input.head != receiving->element)
        fail(expr.at, "explicit array element type differs from the receiving element type");
      auto element = input.head ? input.head : receiving ? std::optional{receiving->element} : std::nullopt;
      const auto index = receiving ? receiving->index : Type{Type::uint32};
      if (!element) {
        std::vector<CallNumeral> numerals;
        std::vector<Type> typed;
        std::set<std::pair<Type::Kind, size_t>> seen;
        for (const auto &item : input.elements) {
          if (const auto *type = std::get_if<Type>(&item)) {
            if (seen.emplace(type->kind, type->identity).second) typed.push_back(*type);
          } else numerals.push_back(std::get<CallNumeral>(item));
        }
        if (!typed.empty()) {
          if (std::ranges::all_of(typed, text_type))
            element = std::ranges::find(typed, Type{Type::string}) != typed.end() ? Type::string : Type::c_string;
          else element = common_value_type(typed);
          expect(element.has_value(), expr.at, "array literal has no common element type");
        } else {
          expect(!numerals.empty(), expr.at, "empty array literal requires an element type");
          element = array_numeric_default(expr, numerals);
        }
      }
      if (!scalar_type(*element) && !text_type(*element))
        implementation_gap(expr.at, "array literal element '" + type_name(*element) + "'");
      for (size_t i = 0; i < input.elements.size(); ++i) {
        const auto &source = elements[i];
        const auto &item = input.elements[i];
        if (const auto *numeral = std::get_if<CallNumeral>(&item)) {
          expect(element->kind != Type::numeric_brand, source->at, "numeric brand requires an explicit literal type");
          expect(fits_numeric_formal(*numeral, *element), source->at, "numeral does not fit the array element type");
          remember(*source, prepared_numeral(*source, *numeral, *element));
        } else if (!accepts_array_element(std::get<Type>(item), *element))
          fail(source->at, "array literal element does not match '" + type_name(*element) + "'");
      }
      const size_t count = input.rune_elements ? input.rune_elements->size() : elements.size();
      expect(integer_literal_bits({count, false}, brand_backing(index)).has_value(), expr.at,
             "array literal count does not fit its index type");
      auto family = names().types.at("array");
      family.kind = Type::array_application;
      family.parameters = {*element, index};
      CheckedOperation op;
      op.type = extraction_.nominal_layouts_.resolve(family, expr.at);
      op.static_array_literal = op.view = op.read_only = true;
      op.rune_elements = input.rune_elements;
      op.owners.insert(static_literal_owner);
      return op;
    }

    const CheckedOperation &remember_static_array(const Expression &expr, const StaticArrayInputs &input, const Type &type) {
      if (expr.kind == Kind::grouped)
        return remember(expr, grouped_result(remember_static_array(*expr.children.front(), input, type)));
      return remember(expr, static_array(expr, input, &type));
    }

    const CheckedOperation *contextual_numeric_operand(const Expression &expr, const Type &destination) {
      if (expr.kind == Kind::grouped) {
        const auto *inner = contextual_numeric_operand(*expr.children.front(), destination);
        return inner ? &remember(expr, grouped_result(*inner)) : nullptr;
      }
      const auto &literal = expr;
      if (!numeric_literal_type(destination) || (literal.kind != Kind::integer && literal.kind != Kind::real))
        return nullptr;
      if (destination.kind == Type::numeric_brand)
        fail(literal.at, "numeric brand requires an explicit literal type");
      if (literal.kind == Kind::real && !floating(destination)) return nullptr;
      if (literal.kind == Kind::integer && floating(destination)) {
        const auto numeral = integer_numeral(literal.text);
        if (!numeral || !contextual_integer_match(*numeral, destination))
          fail(literal.at, "integer literal does not fit exactly in " + type_name(destination));
      }
      return &remember(expr, numeric_literal(literal, destination));
    }

    static OperandCompletion check_array_operand(const CheckedProgram &program, const CheckedOperation &value,
                                                 const Type &destination, const Location &at, bool length) {
      if (value.type == Type::never) return OperandCompletion::abrupt;
      if (length) takes_value(value, destination, at);
      else takes_payload(program, value, destination, at);
      return OperandCompletion::normal;
    }

    std::variant<OperandCompletion, size_t> bind_array_operand(const Expression &expr, const Type &destination,
                                                               bool length, ConstructionBinding *binding) {
      BoundOperand input;
      if (const auto *literal = contextual_numeric_operand(expr, destination)) input = literal;
      else if (binding && scalar_type(destination) && scalar_recipe_site(expr))
        input = bind_scalar_value(expr, binding->recipes);
      else if (scalar_type(destination) && implicit_scope_call(expr)) {
        prepare_scope_value(expr, destination);
        return OperandCompletion::normal;
      } else if (length) input = &extract(expr);
      else input = binding ? bind_payload_operand(expr, binding->recipes) : BoundOperand{&bits_copy_operand(expr)};
      if (const auto *pending = std::get_if<size_t>(&input)) return *pending;
      return check_array_operand(declarations(), *std::get<const CheckedOperation *>(input),
                                 destination, expr.at, length);
    }

    std::optional<CheckedOperation> query_name(const std::string &name) const {
      if (const auto *binding = find(name)) {
        const auto *local = std::get_if<Local>(binding);
        if (!local) return CheckedOperation{};
        auto op = place_operand(body_.instance, *local);
        if (op.place && exception_holders_.contains(*op.place)) op.exception_owner = op.place;
        return op;
      }
      if (const auto outer = lookup_outer(name, &Outline::visible)) {
        const auto *local = std::get_if<Local>(&outer->value);
        if (!local) return CheckedOperation{};
        auto op = place_operand(extraction_.bodies_.at(outer->supplier).instance, *local);
        // An outer place's owner key belongs to the supplying frame.
        op.owners.clear();
        return op;
      }
      if (visible_here_formal(name)) return CheckedOperation{};
      return {};
    }

    size_t query_owner(const std::string &name, const Location &at) const {
      if (name == "here") return 0;
      if (const auto *binding = find(name)) {
        const auto *local = std::get_if<Local>(binding);
        expect(local && local->place && region_controller(local->owner) == local->place, at,
               "seed needs a local region or an input owner for this type query");
        return local->owner;
      }
      expect(!lookup_outer(name, &Outline::visible), at, "seed needs a current-frame owner for this type query");
      return input_owner(owner_role(name, at));
    }

    // This reader receives declaration data and lexical facts only. Its call
    // rows are private type evidence and cannot request an executable body.
    template<typename Lookup, typename Placement, typename AllocationAccess, typename Owner>
    struct ConstructionTypeQuery {
      const Declarations &declarations;
      size_t module;
      Form::Kind caller;
      Lookup lookup;
      Placement placement;
      AllocationAccess writable;
      Owner owner;

      const CheckedProgram &program() const { return declarations.declarations_; }
      const auto &names() const { return declarations.modules_.at(module); }

      Type annotation(const Type &type, const Location &at) const {
        if (type.kind != Type::named) return type;
        const auto found = names().types.find(type.name);
        if (found == names().types.end()) fail(at, "unknown type '" + type.name + "'");
        expect(type.parameters.empty() && !nominal_template(found->second), at,
               "seed needs a completed nominal type for this query annotation");
        return found->second;
      }

      void check_receptions(const CheckedMethod &method, std::span<const Expression *const> actuals,
                            const OrdinaryLoans &loans) const {
        for (size_t slot = 0; slot < actuals.size(); ++slot) {
          const auto &site = ungrouped_expression(*actuals[slot]);
          expect(site.kind == Kind::here_body && site.definition && !site.definition->supplied_group,
                 site.at, "seed needs a double-brace callback with an established receiving header for this type query");
          expect(site.receiving && site.receiving->shape == ReceivingHeader::Shape::ordered,
                 site.at, "seed needs an ordered callback reception for this type query");
          const auto &contract = method.here[slot];
          std::vector<std::optional<size_t>> offered;
          for (const auto role : here_input_roles(program(), contract, site.at)) {
            if (!role) {
              offered.push_back(std::nullopt);
              continue;
            }
            const auto actual = loans.owners.find(role - 1);
            expect(actual != loans.owners.end(), site.at, "here loan needs a prepared actual owner");
            offered.push_back(actual->second);
          }
          bind_here_reception(site, contract, offered.size(), method.result,
              [&](const Type &written, const Location &at) { return annotation(written, at); },
              [&](const Parameter &parameter, size_t role) {
                return owner(parameter.owner, parameter.at) == offered[role];
              });
        }
      }

      CheckedOperation call(const Expression &expr) const {
        const auto *family = declarations.ordinary_family(module, expr.text);
        expect(!lookup(expr.text) && !names().native_operations.contains(expr.text) &&
               !names().intrinsic_operations.contains(expr.text) && family && !family->symbol &&
               !family->methods.empty() && family->declarations.empty(), expr.at,
               "seed needs a selected ordinary declaration for this call type query");
        std::vector<CheckedOperation> operands;
        CallNumerals numerals;
        const bool single = family->methods.size() == 1;
        auto selected = family->methods.front();
        if (!single) {
          auto candidates = overload_candidates(declarations, expr, *family);
          std::vector<Type> types;
          for (size_t i = 0; i < expr.children.size(); ++i) {
            const auto &actual = *expr.children[i];
            if (const auto numeral = argument_numeral(declarations, actual, candidates, i)) {
              numerals.emplace(i, *numeral);
              operands.emplace_back();
              types.emplace_back();
              continue;
            }
            operands.push_back(read(actual, OperandUse::ordinary_argument));
            if (operands.back().type == Type::never) return abrupt_place();
            types.push_back(operands.back().type);
          }
          selected = rank_overload(declarations, expr, selected, std::move(candidates), types, &numerals);
        }
        const auto &method = declarations.method(selected);
        const auto parameters = method.input_parameters();
        expect(!method.source->c_linkage && !method.interpretation && !method.scope_inputs &&
               method.type_parameters.empty() &&
               std::ranges::none_of(parameters, [](const auto &parameter) {
                 return parameter.variadic || parameter.automatic_conversion || parameter.selects_caller_place() ||
                        parameter.not_init_ref;
               }), expr.at, "seed needs a fixed ordinary signature for a call type query");
        if (caller == Form::Kind::function && method.source->kind != Form::Kind::function)
          fail(expr.at, "a function cannot invoke a procedure");
        CheckedOperation result;
        const auto here = bind_ordinary_actuals(expr, method, result);
        OrdinaryLoans loans;
        for (size_t written = 0; written < parameters.size(); ++written) {
          const auto i = result.argument_order.empty() ? written : result.argument_order[written];
          const auto &site = result.argument(expr, i);
          const auto mode = argument_mode(parameters[i]);
          const auto &formal = method.parameters[i];
          const auto numeral = single && mode == ArgumentMode::value && numeric_literal_type(formal)
              ? bare_numeral(site) : std::nullopt;
          const auto actual = single ? (numeral ? prepared_numeral(site, *numeral, formal)
                                                : read(site, OperandUse::ordinary_argument))
              : numerals.contains(i) ? prepared_numeral(site, numerals.at(i), formal) : operands[i];
          ordinary_reference(parameters[i], site, actual);
          if (actual.type == Type::never) return abrupt_place();
          if (mode == ArgumentMode::value) {
            takes_complete_value(program(), actual, formal, site.at);
            continue;
          }
          expect(mode != ArgumentMode::owning_exception && mode != ArgumentMode::owning_region &&
                 mode != ArgumentMode::borrowed_handle &&
                 !materialized_exception(formal) && !program().builder_type(formal), site.at,
                 "seed needs an ordinary scalar, product or array operand for this query loan");
          const bool aggregate_loan = single && reference_aggregate_loan(program(), parameters[i], mode, formal);
          const auto role = ordinary_borrow_role(program(), method, i, actual, site, aggregate_loan);
          if (actual.prepared_reference) {
            expect(!aggregate_loan && here.empty(), site.at, "seed needs an ordinary prepared query loan");
            record_prepared_owner(loans, role, i, site.at);
            continue;
          }
          expect(!loans.prepared_owners.contains(role), site.at,
                 "seed needs a separate ordinary owner role for a prepared reference");
          const auto selected_owner = single_owner(actual, site.at);
          if (aggregate_loan) {
            expect(placement(selected_owner).has_value(), site.at,
                   "seed needs an admitted actual placement for an aggregate loan");
            if (!method.input_owners()[role].read_only && !writable(selected_owner))
              fail(site.at, "const owner cannot supply a writable aggregate owner");
          }
          const auto [first, inserted] = loans.owners.emplace(role, selected_owner);
          expect(inserted || first->second == selected_owner, site.at, "one formal owner needs the same actual owner");
        }
        expect(method.result.type && !nominal_application(*method.result.type),
               expr.at, "seed needs an independently declared result for a call type query");
        bind_ordinary_result(program(), method, loans, expr.at, result);
        check_receptions(method, here, loans);
        return result;
      }

      CheckedOperation read(const Expression &expr, OperandUse use = OperandUse::expression) const {
        require_executable_expression(expr, use);
        switch (expr.kind) {
        case Kind::grouped: return grouped_result(read(*expr.children.front()));
        case Kind::block:
          expect(!expr.scoped && !expr.receiving && expr.children.size() == 1, expr.at,
                 "seed needs one independently typed result in this queried block");
          return read(*expr.children.front());
        case Kind::conditional: {
          const auto test = read(*expr.children.front());
          if (test.type == Type::never) return abrupt_place();
          expect(test.type == Type::boolean, expr.children.front()->at, "conditional requires a Boolean test");
          const auto yes = read(*expr.children[1]);
          const auto no = read(*expr.children[2]);
          expect((scalar_type(yes.type) || yes.type == Type::never || yes.type == Type::null_ref) &&
                 (scalar_type(no.type) || no.type == Type::never || no.type == Type::null_ref),
                 expr.at, "seed needs independently typed scalar arms for this query");
          return join_bits_arms(expr, yes, no);
        }
        case Kind::integer: case Kind::real: return default_literal(names().numeric_defaults, expr);
        case Kind::typed_expression: {
          expect(expr.declaration_kind.empty(), expr.at, "seed needs an ordinary scalar annotation in this type query");
          const auto type = annotation(*expr.annotation, expr.at);
          expect(numeric_literal_type(type) || branded(type), expr.at, "seed needs a scalar annotation in this type query");
          const auto &input = ungrouped_expression(*expr.children.front());
          if (numeric_literal_type(type) && (input.kind == Kind::integer || input.kind == Kind::real))
            return numeric_literal(input, type);
          const auto source = read(input);
          if (source.type == Type::never) return abrupt_place();
          expect(explicit_scalar_conversion(source.type, type), expr.at, "no explicit scalar conversion between the selected types");
          CheckedOperation result;
          result.type = type;
          return result;
        }
        case Kind::boolean: {
          CheckedOperation result;
          result.type = Type::boolean;
          return result;
        }
        case Kind::name: {
          if (const auto local = lookup(expr.text)) {
            expect(local->type != Type::void_type, expr.at, "seed needs a typed lexical operand for this type query");
            return *local;
          }
          const auto selected = names().enum_members.find(expr.text);
          expect(selected != names().enum_members.end(), expr.at, "seed needs a bound operand");
          return checked_enum_literal(program(), selected->second);
        }
        case Kind::symbol: {
          if (lookup(expr.text) || names().enum_members.contains(expr.text))
            fail(expr.at, "nearest binding '" + expr.text + "' is not a symbol");
          const auto selected = names().symbols.find(expr.text);
          if (selected == names().symbols.end()) fail(expr.at, "unknown symbol '@" + expr.text + "'");
          return value_symbol(program(), expr, selected->second);
        }
        case Kind::null_ref: {
          CheckedOperation result;
          result.type = Type::null_ref;
          result.view = true;
          result.nullable_view = true;
          result.targets.insert(null_target);
          if (!expr.owner_name.empty()) result.owners.insert(owner(expr.owner_name, expr.at));
          return result;
        }
        case Kind::field: {
          const auto base = read(*expr.children.front());
          if (base.type == Type::never) return abrupt_place();
          if (base.type.kind == Type::array && expr.text == "size") return array_size(program(), expr, base);
          if (base.type.kind == Type::sum) return sum_field_operand(program(), expr, base, placement);
          return product_field_operand(program(), expr, base, placement);
        }
        case Kind::unary: case Kind::binary: {
          if (expr.kind == Kind::binary && identity_operation(expr.text)) {
            if (const auto *source = null_test_operand(expr)) return null_test_result(expr, *source, read(*source));
            return identity_pair(expr, [&](size_t i) { return read(*expr.children[i]); });
          }
          const auto first = read(*expr.children.front());
          if (first.type == Type::never) return abrupt_place();
          if (short_circuit(expr)) return logical_operation(expr, first.type, read(*expr.children.back()).type);
          expect(eager_operation(expr.text) && !lookup(expr.text) &&
                 !declarations.ordinary_family(module, expr.text) && !names().native_operations.contains(expr.text),
                 expr.at, "seed needs a selected builtin operator for this type query");
          std::vector<Type> types{first.type};
          if (expr.kind == Kind::binary) {
            const auto rhs = read(*expr.children.back());
            if (rhs.type == Type::never) return abrupt_place();
            types.push_back(rhs.type);
          }
          return scalar_operation(expr, types);
        }
        case Kind::raise: {
          expect(!expr.annotation && expr.children.size() == 1, expr.at,
                 "seed needs a named exception operand for this abrupt type query");
          const auto value = read(*expr.children.front());
          expect(value.type == Type::never || (value.type.kind == Type::exception && value.exception_owner),
                 expr.at, "seed needs a named exception holder to throw");
          return abrupt_place();
        }
        case Kind::call: return call(expr);
        default: implementation_gap(expr.at, "type query operand without independently established type evidence");
        }
      }
    };

    Type construction_type(const Expression &expr) const {
      if (!expr.construction_type_query) {
        expect(expr.annotation.has_value(), expr.at, "seed needs a declared construction type");
        const auto type = resolve_annotation(*expr.annotation, expr.at);
        if (expr.owner_root_view && (type.kind != Type::product || !declarations().schemas.at(type.identity).owner_root_schema))
          implementation_gap(expr.at, "an adapted owner view without an instance-bound product requirement");
        return type;
      }
      if (expr.owner_root_view) implementation_gap(expr.at, "an adapted owner view with a queried construction type");
      const auto &input = *expr.children.front();
      const ConstructionTypeQuery query{extraction_.declarations_, module_, form_.kind,
          [&](const auto &name) { return query_name(name); },
          [&](size_t owner) { return owner_placement(owner); },
          [&](size_t owner) { return product_allocation_permitted(owner); },
          [&](const auto &name, const auto &at) { return query_owner(name, at); }};
      auto type = query.read(input).type;
      expect(type != Type::never, input.at, "a noncompleting type operand has no constructible type");
      expect(scalar_type(type) || type.kind == Type::product, input.at,
             "seed needs a scalar or product construction type from the query");
      return type;
    }

    CheckedOperation bind_positional_sum(const Expression &expr, const CheckedSum::Alternative &alternative,
                                         CheckedOperation operation, ConstructionBinding *binding) {
      const auto items = expr.initializer_items();
      expect(expr.construction_initializer()->initializer_syntax != Expression::InitializerSyntax::statements,
             expr.at, "positional sum initializers use comma-separated operands");
      expect(items.size() == alternative.fields.size(), expr.at,
             "a positional sum initializer needs one operand per field");
      for (size_t ordinal = 0; ordinal < items.size(); ++ordinal) {
        const auto &item = *items[ordinal];
        expect(!item.initializer_field_label(), item.at, "a positional sum initializer cannot name a field");
        const auto &type = alternative.fields[ordinal].type;
        expect(declarations().bits_payload(type), item.at, "seed needs a finite-bits positional field");
        BoundOperand source;
        if (binding && scalar_type(type) && scalar_recipe_site(item))
          source = bind_scalar_value(item, binding->recipes);
        else if (inline_aggregate_type(type))
          source = binding ? bind_payload_operand(item, binding->recipes) : BoundOperand{&bits_copy_operand(item)};
        else source = &extract(item);
        operation.sum_initializers.push_back(ordinal);
        if (const auto *pending = std::get_if<size_t>(&source)) {
          std::get<PendingFieldWrites>(binding->operands).positional_operands.emplace_back(ordinal, *pending);
          continue;
        }
        const auto &ready = *std::get<const CheckedOperation *>(source);
        if (ready.type == Type::never) return abrupt_place(std::move(operation));
        takes_complete_value(item, ready, type);
      }
      return operation;
    }

    const VisibleSumConstructor *visible_constructor(const Expression &expr) const {
      if (expr.kind != Kind::make_object || !expr.annotation ||
          expr.annotation->kind != Type::named || !expr.annotation->parameters.empty()) return nullptr;
      const auto found = names().constructors.find(expr.annotation->name);
      return found == names().constructors.end() ? nullptr : &found->second;
    }

    SumConstructor complete_sum_constructor(const Expression &expr, VisibleSumConstructor visible,
                                             const Type *destination) const {
      if (!visible.generic) return {visible.nominal, visible.alternative};
      const auto display = [&] {
        const auto &source = *declarations().sum_templates.at(visible.nominal).source;
        return "'" + expr.annotation->name + "' (canonical " + source.at.filename() + "::" + source.name +
            "::" + source.sum_alternatives.at(visible.alternative).name.text + ")";
      };
      expect(destination, expr.at, "seed needs an independently determined member type for this generic sum constructor");
      const auto selected = declarations().sum_constructor(visible, *destination);
      if (!selected) fail(expr.at, display() + " does not belong to destination type '" + destination->name + "'");
      const auto initializers = names().generic_sum_initializers.find(visible.nominal);
      const bool has_initializer = initializers != names().generic_sum_initializers.end() &&
          initializers->second.contains(visible.alternative);
      if (expr.constructor_arguments) {
        if (!has_initializer) fail(expr.at, display() + " has no visible constructor overload");
        implementation_gap(expr.at, "executing a generic sum constructor overload");
      }
      if (has_initializer) fail(expr.at, display() + " has a visible constructor overload and requires make by ctor");
      return *selected;
    }

    CheckedOperation make(const Expression &expr, AggregateTarget target = AggregateTarget::object,
                          ConstructionBinding *binding = nullptr, const std::string &contextual_owner = {},
                          const Type *destination = nullptr) {
      if (expr.singleton)
        implementation_gap(expr.at, "a singleton requires a stateless owned callable and a live controller");
      if (expr.construction_reuser) {
        if (target != AggregateTarget::object || expr.construction_type_query || expr.owner_root_view)
          implementation_gap(expr.construction_reuser->at, "managed construction in this placement");
        return make_managed(expr, construction_type(expr), contextual_owner);
      }
      CheckedOperation op;
      const auto &spelling = expr.annotation ? expr.annotation->name : expr.text;
      if (const auto *visible = visible_constructor(expr)) {
        if (expr.owner_root_view) implementation_gap(expr.at, "an adapted owner view for sum construction");
        const auto selected = complete_sum_constructor(expr, *visible, destination);
        const auto &sum = declarations().sums.at(selected.sum);
        const auto &arm = sum.alternatives.at(selected.alternative);
        std::span<const size_t> constructors;
        if (const auto found = names().sum_initializers.find(selected.sum); found != names().sum_initializers.end())
          if (const auto alternative = found->second.find(selected.alternative); alternative != found->second.end())
            constructors = alternative->second;
        const auto display = [&] {
          const auto &canonical = arm.source->name;
          return "'" + spelling + "' (canonical " + canonical.at.filename() + "::" + sum.source->name +
              "::" + canonical.text + ")";
        };
        if (expr.constructor_arguments) {
          if (constructors.empty()) fail(expr.at, display() + " has no visible constructor overload");
          if (sum.has_reference_fields)
            implementation_gap(expr.at, "make by ctor for a reference-bearing sum");
          const auto owner = named_owner(expr.owner_name.empty() ? contextual_owner : expr.owner_name, expr.at, false, true);
          const auto type = Type{Type::sum, sum.source->name, selected.sum};
          op = aggregate_construction(type, owner, target, expr.at);
          if (op.lexical_row_allocator || !allocator_for(owner))
            implementation_gap(expr.at, "make by ctor outside a fixed lexical or writable regional sum placement");
          op.sum_constructor = selected;
          op.owner_arguments.push_back(owner);
          return bind_sum_initializer(expr, std::move(op), binding, constructors);
        }
        if (!constructors.empty()) fail(expr.at, display() + " has a visible constructor overload and requires make by ctor");
        expect(!family(spelling), expr.at, "seed needs an initializer-free sum alternative");
        expect(expr.initializer_block || arm.fields.empty() || sum.has_reference_fields, expr.at,
               "seed needs a complete initializer for a sum alternative with fields");
        const auto &placement = (sum.placement_sensitive() || visible->generic) && expr.owner_name.empty()
            ? contextual_owner : expr.owner_name;
        const auto owner = named_owner(placement, expr.at, false, true);
        if (sum.placement_sensitive())
          expect(target == AggregateTarget::object,
                 expr.at, "seed needs an object destination for a sum with stored references");
        const auto type = visible->generic ? *destination : Type{Type::sum, sum.source->name, selected.sum};
        op = aggregate_construction(type, owner, target, expr.at);
        op.sum_constructor = selected;
        if (!expr.initializer_block) return op;
        if (arm.source->positional)
          return bind_positional_sum(expr, arm, std::move(op), binding);
        std::set<size_t> supplied;
        for (const auto &item : expr.initializer_items()) {
          const auto *label = item->initializer_field_label();
          expect(label, item->at, "sum initializer needs a named field");
          const auto field = std::ranges::find_if(arm.fields, [&](const auto &field) { return field.source->name == label->text; });
          expect(field != arm.fields.end(), label->at, "sum initializer field is unavailable");
          const bool reference = field->storage != PlaceKind::value;
          expect(item->kind == (reference ? Kind::rebind : Kind::transfer), label->at,
                 reference ? "a stored sum reference requires binding '='" :
                             "a direct sum field requires value transfer '<-'");
          const auto ordinal = static_cast<size_t>(field - arm.fields.begin());
          const bool first = supplied.insert(ordinal).second;
          const bool repeated = reference ? !field->source->fixed_binding :
              (field->direct_text_place() || sum.has_reference_fields) && !readonly_field(*field);
          expect(first || repeated, label->at, "seed needs a single initializer for this sum field");
          op.sum_initializers.push_back(ordinal);
          if (field->direct_text_place()) {
            if (!bind_text_field(*item, owner, first, binding)) return abrupt_place(std::move(op));
            continue;
          }
          CheckedOperation initializer;
          initializer.operand_type = field->type;
          const auto edge = reference
              ? std::optional{ReferenceField{{owner, op.regional_storage}, field->storage, field->readonly_target()}}
              : std::nullopt;
          if (!bind_field_initializer(*item, std::move(initializer), binding, edge))
            return abrupt_place(std::move(op));
        }
        require_field_coverage(expr, supplied.size() == arm.fields.size(),
                               "sum construction has a field without an initializer", binding);
        return op;
      }
      if (const auto *initializer = expr.construction_initializer();
          initializer && initializer->initializer_syntax == Expression::InitializerSyntax::comma_list)
        fail(initializer->at, "a comma-separated make-by-init list requires a positional sum alternative");
      const auto type = construction_type(expr);
      if (scalar_type(type)) return make_scalar(expr, type);
      const bool builder = declarations().builder_type(type);
      if (builder || type == Type::string) return make_text(expr, type, builder, contextual_owner, binding);
      if (type.kind == Type::product) {
        const auto &schema = declarations().schemas.at(type.identity);
        if (schema.application)
          if (const auto initializer = declarations().product_templates.at(schema.application->identity).initializer)
            return make_initialized_product(expr, type, *initializer);
        return make_product(expr, type, target, binding);
      }
      return make_array(expr, type, binding);
    }

    static bool raw_array_fill(const Expression &fill) {
      return fill.kind == Kind::name && fill.text == "raw" && !fill.checked_ref_argument && !fill.spread;
    }

    OperandCompletion bind_reference_fill(const Expression &fill, const CheckedArray &array, size_t owner) {
      const auto &target = extract(fill, false, false, OperandUse::reference_binding);
      if (target.type == Type::never) return OperandCompletion::abrupt;
      const bool nullable = array.storage == PlaceKind::pointer;
      expect(target.readiness == PayloadReadiness::ready &&
             ((nullable && target.type == Type::null_ref && target.owners.empty()) ||
              admits_reference(target, array.element, owner, nullable, false, fill.at, &declarations())),
             fill.at, "an array reference fill needs a ready same-owner target with the declared access");
      return OperandCompletion::normal;
    }

    bool selects_intrinsic_fresh(const Expression &operand) const {
      return operand.kind == Kind::name && operand.text == "noreuse" &&
          !names().types.contains(operand.text) && intrinsic_available(operand.text);
    }

    bool selects_lexical_reuse_root(const CheckedOperation &operand) const {
      return operand.product_field && operand.operand_type.kind == Type::product &&
          operand.type == bundled_lang_type("Reuse") &&
          declarations().schemas.at(operand.operand_type.identity).placement_root_field == operand.product_field &&
          operand.owners.size() == 1 && owner_placement(*operand.owners.begin()) == OwnerPlacement::lexical;
    }

    CheckedOperation make_managed(const Expression &expr, const Type &type, const std::string &contextual_owner) {
      const auto &manager = *expr.construction_reuser;
      const bool fresh = selects_intrinsic_fresh(manager);
      const bool counted = type.kind == Type::array;
      const auto *count = counted && expr.children.size() == 2 ? expr.children.front().get() : nullptr;
      if (supplied_body() ||
          (counted ? (!count || !expr.constructor_arguments || expr.initializer_block) :
           (!expr.initializer_block || expr.constructor_arguments ||
            (!scalar_type(type) && type.kind != Type::product))))
        implementation_gap(manager.at, "managed acquisition for this construction shape");
      if (!counted && type.kind == Type::product) {
        const auto &schema = declarations().schemas.at(type.identity);
        if (schema.application && declarations().product_templates.at(schema.application->identity).initializer)
          implementation_gap(expr.at, "managed product construction through a named initializer");
      }

      CheckedOperation op;
      op.type = op.operand_type = type;
      op.view = true;
      op.explicit_fresh = fresh;
      const CheckedOperation *actual = nullptr;
      size_t owner;
      if (fresh) {
        owner = named_owner(expr.owner_name.empty() ? contextual_owner : expr.owner_name, expr.at, false, true);
      } else {
        actual = &ordinary_operand(manager, OperandUse::ordinary_argument);
        if (actual->type == Type::never) return abrupt_place(std::move(op));
        owner = single_owner(*actual, manager.at);
        if ((!expr.owner_name.empty() && named_owner(expr.owner_name, expr.at) != owner) ||
            (!contextual_owner.empty() && named_owner(contextual_owner, expr.at) != owner))
          fail(manager.at, "managed construction requires the manager's actual owner");
      }
      const auto allocator = allocator_for(owner);
      const auto placement = owner_placement(owner);
      if (allocator && actual && selects_lexical_reuse_root(*actual) &&
          !counted && type.kind == Type::product) {
        // A root captured in the admitted lexical placement can only be noreuse.
        op = make_product(expr, type, AggregateTarget::object, nullptr, {}, owner);
        op.lexical_noreuse = true;
        return op;
      }
      const bool lexical_fresh = fresh && placement == OwnerPlacement::lexical;
      expect(allocator && (placement == OwnerPlacement::region || lexical_fresh), manager.at,
             "managed acquisition requires an actual owner with supported allocation access");
      op.lexical_noreuse = lexical_fresh;
      op.owners.insert(owner);
      op.extent_allocator = allocator;

      const auto &claims = names().managed_claims;
      const auto accepts_shape = [&](size_t id) {
        return extraction_.method(id).parameters.size() == (counted ? 2u : 1u);
      };
      const bool abstract = actual && actual->type.kind == Type::abstract_type;
      struct PreparedClaim {
        size_t method;
        std::uint64_t discriminator;
        OrdinaryLoans loans;
      };
      std::vector<PreparedClaim> prepared;
      std::set<size_t> scope_claims;
      if (actual) {
        for (const auto id : claims) {
          if (!accepts_shape(id)) continue;
          const auto &definition = extraction_.method(id);
          const auto receiver = definition.parameters.front();
          if (!(abstract ? declarations().conforms_to(receiver, actual->type) : receiver == actual->type)) continue;
          const auto method = extraction_.specialize_managed_claim(id, type, manager.at);
          const auto &claim = extraction_.method(method);
          if (*claim.result.type->target != type)
            fail(manager.at, "the selected manager's private acquisition does not supply the requested type " + type_name(type));
          OrdinaryLoans loans;
          auto narrow = *actual;
          narrow.type = receiver;
          (void)bind_ordinary_argument(claim, 0, manager, narrow, true, false, false, loans);
          prepared.push_back({method, declarations().schemas.at(receiver.identity).concrete_discriminator, std::move(loans)});
          scope_claims.insert(id);
        }
        if (prepared.empty()) implementation_gap(manager.at, "no managed acquisition for the selected manager and request shape");
      }

      const auto first_call = body_.calls.size();
      const auto first_allocation = body_.managed_allocations.size();
      const auto complete_scope = [&] {
        body_.manager_scopes.push_back({*allocator, std::move(scope_claims), first_call, body_.calls.size(),
                                       first_allocation, body_.managed_allocations.size()});
      };
      if (count && std::get<OperandCompletion>(bind_array_operand(*count, Type::uint64, true, nullptr)) == OperandCompletion::abrupt) {
        complete_scope();
        return abrupt_place(std::move(op));
      }
      std::vector<CheckedOperation::ManagedClaimArm> dispatch;
      std::optional<size_t> direct;
      for (auto &arm : prepared) {
        const auto callee = extraction_.demand_direct_body(arm.method, manager.at, std::move(arm.loans.placements));
        BoundCall edge{&expr, callee, call_allocators(extraction_.method(arm.method), arm.loans)};
        edge.replay = replay_inputs(manager.at, false);
        body_.calls.push_back(std::move(edge));
        if (abstract) dispatch.push_back({arm.discriminator, callee});
        else direct = callee;
      }
      if (counted) {
        const auto &array = declarations().arrays.at(type.identity);
        const auto &fill = *expr.children.back();
        if (raw_array_fill(fill)) op.readiness = PayloadReadiness::raw_elements;
        else {
          const auto completed = array.storage == PlaceKind::value
              ? std::get<OperandCompletion>(bind_array_operand(fill, array.element, false, nullptr))
              : bind_reference_fill(fill, array, owner);
          if (completed == OperandCompletion::abrupt) op = abrupt_place(std::move(op));
        }
      } else {
        op = scalar_type(type) ? make_scalar(expr, type, owner)
                               : make_product(expr, type, AggregateTarget::object, nullptr, {}, owner);
        op.extent_allocator = allocator;
        op.regional_storage = !lexical_fresh;
      }
      complete_scope();
      op.explicit_fresh = fresh;
      op.lexical_noreuse = lexical_fresh;
      op.managed_claim = direct;
      if (abstract) {
        op.managed_claim_dispatch = std::make_shared<const std::vector<CheckedOperation::ManagedClaimArm>>(std::move(dispatch));
        body_.abstract_acquisitions.push_back(&expr);
      }
      return op;
    }

    CheckedOperation make_array(const Expression &expr, const Type &type, ConstructionBinding *binding,
                                bool contextual_region = false) {
      if (expr.construction_reuser)
        implementation_gap(expr.construction_reuser->at, "managed construction in this field initializer");
      CheckedOperation op;
      const auto &spelling = expr.annotation ? expr.annotation->name : expr.text;
      expect(type.kind == Type::array && expr.constructor_arguments &&
             expr.children.size() == 2 && !family(spelling),
             expr.at, "seed needs an ordinary array constructor");
      expect(!supplied_body() || delayed_supplier_body(), expr.at,
             "seed does not allocate arrays inside a here literal");
      if (!contextual_region) {
        const auto owner = named_owner(expr.owner_name, expr.at);
        const auto allocator = allocator_for(owner);
        // Ordinary blocks use the enclosing full invocation's allocation owner.
        expect(allocator && (allocator->kind != Allocator::lexical || !in_iteration()), expr.at,
               "seed needs an admitted array allocation owner");
        op.owners.insert(owner);
        op.extent_allocator = allocator;
      }
      const auto &array = declarations().arrays.at(type.identity);
      const auto &fill = *expr.children.back();
      const bool raw = raw_array_fill(fill);
      op.type = op.operand_type = type;
      op.view = true;
      if (array.storage == PlaceKind::value)
        expect(declarations().bits_payload(array.element), expr.at, "array fill requires a finite bits element");
      else {
        expect(!contextual_region && owner_placement(single_owner(op, expr.at)) == OwnerPlacement::region,
               expr.at, "seed needs an explicit regional owner for an array of references");
        op.regional_storage = true;
      }
      if (raw) op.readiness = PayloadReadiness::raw_elements;
      PendingArrayOperands pending;
      const auto prepare = [&](const Expression &input, const Type &destination, bool length,
                               std::optional<size_t> &request) {
        const auto bound = bind_array_operand(input, destination, length, binding);
        if (const auto *index = std::get_if<size_t>(&bound)) {
          request = *index;
          return true;
        }
        return std::get<OperandCompletion>(bound) == OperandCompletion::normal;
      };
      const bool completes = prepare(*expr.children.front(), Type::uint64, true, pending.length) && (raw ||
          (array.storage == PlaceKind::value ? prepare(fill, array.element, false, pending.fill)
                                             : bind_reference_fill(fill, array, single_owner(op, expr.at)) == OperandCompletion::normal));
      if (binding) binding->operands = pending;
      return completes ? std::move(op) : abrupt_place(std::move(op));
    }

    CheckedOperation init_fitted(const Expression &expr) {
      CheckedOperation op;
      op.builtin = BuiltinOperation::init_fitted_array;
      const auto &candidate = operand(expr, 0);
      if (candidate.type == Type::never) return abrupt_place(std::move(op));
      expect(candidate.type.kind == Type::raw_extent && !candidate.targets.contains(null_target), expr.at,
             "initialization requires a present fitted extent");
      expect(!candidate.read_only, expr.at, "initialization requires a writable fitted extent");
      const auto owner = single_owner(candidate, expr.at);
      expect(owner_placement(owner) == OwnerPlacement::region, expr.at,
             "seed needs a fitted extent in its actual region");
      const auto &type = *candidate.type.target;
      op.type = op.operand_type = type;
      op.owners.insert(owner);
      op.view = true;
      if (scalar_type(type)) {
        expect(expr.children.size() == 2, expr.at, "a fitted scalar needs one initializer operand");
        op.builtin = BuiltinOperation::init_fitted_scalar;
        const auto &input = *expr.children[1];
        const auto *contextual = contextual_numeric_operand(input, type);
        const auto &value = contextual ? *contextual : extract(input);
        if (value.type == Type::never) return abrupt_place(std::move(op));
        takes_value(value, type, input.at);
        return op;
      }
      if (type.kind == Type::product) {
        const auto &schema = declarations().schemas.at(type.identity);
        const auto initializer = schema.application
            ? declarations().product_templates.at(schema.application->identity).initializer : std::nullopt;
        expect(initializer.has_value(), expr.at, "seed needs an initializer for this fitted product");
        expect(expr.children.size() == 1, expr.at, "seed needs the niladic initializer for this fitted product");
        op.builtin = BuiltinOperation::init_fitted_product;
        bind_product_initializer(op, expr, type, *initializer, owner, OwnerPlacement::region);
        return op;
      }
      expect(type.kind == Type::array && expr.children.size() == 3, expr.at,
             "seed needs a fitted array and its two initializer operands");
      const auto &array = declarations().arrays.at(type.identity);
      const auto &fill = *expr.children[2];
      const bool raw = raw_array_fill(fill);
      op.discarded_view = true;
      if (raw) op.readiness = PayloadReadiness::raw_elements;
      const auto count = bind_array_operand(*expr.children[1], Type::uint64, true, nullptr);
      if (std::get<OperandCompletion>(count) == OperandCompletion::abrupt) return abrupt_place(std::move(op));
      if (!raw) {
        const auto completed = array.storage == PlaceKind::value
            ? std::get<OperandCompletion>(bind_array_operand(fill, array.element, false, nullptr))
            : bind_reference_fill(fill, array, owner);
        if (completed == OperandCompletion::abrupt) return abrupt_place(std::move(op));
      }
      return op;
    }

    const CheckedOperation &bits_copy_operand(const Expression &input) {
      if (input.kind != Kind::make_object || input.constructor_arguments || !input.owner_name.empty())
        return extract(input);
      // Only the completed payload leaves this operand. It cannot publish the scratch address.
      require_executable_expression(input);
      return remember(input, make(input, AggregateTarget::copy_scratch));
    }

    // Retain the preparation metadata used by LLVM while dropping the
    // result view. The selected operation cannot deliver a place.
    static CheckedOperation abrupt_place(CheckedOperation operation = {}) {
      operation.type = Type::never;
      operation.view = operation.indexed_target = operation.discarded_view = false;
      return operation;
    }

    static void require_readiness(const CheckedOperation &operation, OperandUse use, const Location &at) {
      if (operation.type.kind == Type::arguments)
        expect(use == OperandUse::array_view || use == OperandUse::pack_spread,
               at, "use a pack through indexing or written expansion");
      if (operation.type == Type::never || use == OperandUse::reference_binding || use == OperandUse::discarded) return;
      if (operation.readiness == PayloadReadiness::raw_elements)
        expect(use == OperandUse::array_view, at, "seed needs a local view of an array with raw elements");
      if (operation.readiness == PayloadReadiness::raw_slot)
        expect(use == OperandUse::raw_slot, at, "reading a raw array element requires a readiness assertion");
    }

    static CheckedOperation finish_index_operand(const CheckedProgram &program, const Expression &expr,
                                                 CheckedOperation place, const CheckedOperation &value) {
      if (value.type == Type::never) return abrupt_place(std::move(place));
      const auto index = place.operand_type.kind == Type::arguments ? Type{Type::uint64}
          : program.arrays.at(place.operand_type.identity).index;
      takes_value(value, index, expr.children.back()->at);
      return place;
    }

    IndexedPlace prepare_index(const Expression &expr, CheckedOperation place, const CheckedOperation &value) {
      place = finish_index_operand(declarations(), expr, std::move(place), value);
      if (place.type != Type::never &&
          !extraction_.declarations_.source_.method_module(module_).no_bounds_checks.value_or(!extraction_.bounds_checks_))
        record_exception_departure(ExceptionCategory::index_out_of_bounds);
      return {std::move(place), {}};
    }

    static bool indexed_write(const Expression &expr) {
      return expr.kind == Kind::call && !expr.preceding_operator && (expr.text == "[]<-" || expr.text == "[]=") &&
          expr.children.size() >= 2;
    }

    const CheckedOperation *prepare_indexed_receiver(const Expression &expr) {
      const auto *selected = family(expr.text);
      if (!selected || selected->operation != expr.text) return nullptr;
      return &extract(*expr.children.front(), false, false, OperandUse::array_view);
    }

    static bool selects_free_indexed_operation(const CheckedOperation *receiver) {
      return receiver && receiver->type != Type::never && receiver->type.kind != Type::array &&
          receiver->type.kind != Type::arguments;
    }

    IndexedPlace bind_indexed_place(const Expression &expr, std::vector<OperandRecipe> *recipes = nullptr,
                                    const CheckedOperation *prepared_array = nullptr,
                                    const CheckedOperation *prepared_input = nullptr) {
      const bool writing = expr.kind == Kind::call;
      expect(expr.children.size() == (writing ? 3u : 2u), expr.at, "builtin array indexing requires one index");
      const auto *selected = family(expr.text);
      // A builtin array uses its own selection with a free family in view.
      if (!selected || selected->operation != expr.text) confirm_intrinsic(expr, writing ? expr.text : "[]");
      const auto &array = prepared_array ? *prepared_array
          : extract(*expr.children.front(), false, false, OperandUse::array_view);
      CheckedOperation op;
      const bool rebind = writing && expr.text == "[]=";
      if (writing) op.builtin = rebind ? BuiltinOperation::array_rebind : BuiltinOperation::array_transfer;
      if (array.type == Type::never) return {abrupt_place(std::move(op)), {}};
      const bool pack = array.type.kind == Type::arguments;
      expect(array.view && (array.type.kind == Type::array || pack), expr.at, "indexing requires an array or pack");
      if (pack) {
        expect(!rebind, expr.at, "a value-pack element has no reference slot");
        if (writing && *array.type.target != Type::uint64)
          implementation_gap(expr.at, "indexed replacement in a Slice pack");
      }
      const CheckedArray pack_layout{nullptr, Type::uint64, pack ? *array.type.target : Type{Type::void_type}};
      const auto &shape = pack ? pack_layout : declarations().arrays.at(array.type.identity);
      const auto slot = shape.slot();
      op.type = slot.type;
      op.operand_type = array.type;
      op.view = !pack;
      op.indexed_target = true;
      op.discarded_view = !scalar_type(op.type) && op.type != Type::exception;
      op.owners = array.owners;
      op.regional_storage = array.owners.size() == 1 &&
          owner_placement(*array.owners.begin()) == OwnerPlacement::region;
      op.regional_inline_element = slot.retains_inline(op.regional_storage,
          slot.type.kind == Type::product && declarations().bits_payload(slot.type));
      op.read_only = array.read_only;
      if (slot.storage != PlaceKind::value) {
        expect(op.regional_storage, expr.at, "seed needs the actual regional owner of a reference array");
        op.nullable_view = slot.storage == PlaceKind::pointer;
        if (op.nullable_view) op.targets.insert(null_target);
      }
      if (rebind) expect(slot.storage != PlaceKind::value, expr.at, "indexed reference binding requires a reference slot");
      if (writing && !rebind)
        expect(slot.storage == PlaceKind::value, expr.at, "seed indexed value transfer requires a value slot");
      if (array.readiness == PayloadReadiness::raw_elements) {
        if (writing && !rebind) op.initializes_raw_element = true;
        else op.readiness = PayloadReadiness::raw_slot;
      }
      if (writing) {
        expect(!op.read_only, expr.at, "indexed write needs a writable array view");
        op.read_only = !rebind;
      }
      // The base is checked before the index, and an indexed write checks
      // its complete destination before any source preparation.
      if (array.targets.contains(null_target)) record_exception_departure(ExceptionCategory::null_pointer);
      if (prepared_input && prepared_input->type == Type::never) return {abrupt_place(std::move(op)), {}};

      const auto &selector = *expr.children[writing ? 2 : 1];
      if (const auto *literal = contextual_numeric_operand(selector, shape.index))
        return prepare_index(expr, std::move(op), *literal);
      if (recipes && scalar_recipe_site(selector)) {
        const auto value = bind_scalar_value(selector, *recipes);
        if (const auto *pending = std::get_if<size_t>(&value)) {
          record_open_replay_departure();
          return {std::move(op), *pending};
        }
        return prepare_index(expr, std::move(op), *std::get<const CheckedOperation *>(value));
      }
      if (implicit_scope_call(selector)) {
        prepare_scope_value(selector, shape.index);
        record_open_replay_departure();
        return {std::move(op), {}};
      }
      return prepare_index(expr, std::move(op), extract(selector));
    }

    BoundOperand bind_indexed_read(const Expression &expr, std::vector<OperandRecipe> &recipes, OperandUse use) {
      if (selects_host_arguments(*expr.children.front()))
        return &remember(expr, host_argument_item(expr), false, use);
      if (const auto head = static_array_element_head(expr))
        return &remember(expr, static_array(expr, prepare_static_array(expr, head), nullptr), false, use);
      const auto *receiver = prepare_indexed_receiver(expr);
      if (selects_free_indexed_operation(receiver))
        return &remember(expr, call(expr, CallSite::value, receiver).value(), false, use);
      auto place = bind_indexed_place(expr, &recipes, receiver);
      if (!place.selector) return &remember(expr, std::move(place.operation), false, use);
      require_readiness(place.operation, use, expr.at);
      recipes.push_back({&expr, std::move(place)});
      return recipes.size() - 1;
    }

    static CheckedOperation transfer_target(const Expression &expr, const CheckedOperation &target) {
      expect(target.view && !target.read_only && (target.indexed_target || target.binding || target.view_component),
             expr.at, "bits transfer needs a writable place");
      CheckedOperation op;
      op.type = op.operand_type = target.type;
      op.view = op.read_only = true;
      op.owners = target.owners;
      const auto mode = inline_aggregate_type(target.type) ? ArgumentMode::borrowed_read : ArgumentMode::value;
      op.arguments = {{ArgumentMode::borrowed_ptr, target.type}, {mode, target.type}};
      return op;
    }

    static void check_transfer_source(const CheckedProgram &program, const CheckedOperation &operation,
                                      const CheckedOperation &source, const Expression &expr) {
      const bool indexed = operation.builtin == BuiltinOperation::array_transfer;
      if (indexed || inline_aggregate_type(operation.type))
        takes_payload(program, source, operation.type, indexed ? expr.children.back()->at : expr.at);
      else takes_value(source, operation.type, expr.at);
    }

    static const CheckedSchema::Field &sum_field(const CheckedProgram &program, const CheckedOperation &destination) {
      const auto constructor = *destination.sum_constructor;
      return program.sums.at(constructor.sum).alternatives.at(constructor.alternative)
          .fields.at(*destination.product_field);
    }

    static bool direct_text_field(const CheckedProgram &program, const CheckedOperation &destination) {
      if (destination.type != Type::string) return false;
      if (destination.sum_constructor && destination.product_field)
        return sum_field(program, destination).direct_text_place();
      return destination.product_field && destination.operand_type.kind == Type::product &&
          program.schemas.at(destination.operand_type.identity).fields.at(*destination.product_field).direct_text_place();
    }

    bool direct_text_place(const CheckedOperation &destination) const {
      return (destination.type == Type::string && destination.binding &&
              body_.instance.bindings.at(*destination.binding).direct_text_place) ||
          direct_text_field(declarations(), destination);
    }

    static TextDestination text_destination(const Expression &expr, const CheckedOperation &target,
                                            const CheckedOperation &place, bool field) {
      const auto &at = expr.children.front()->at;
      expect(field ? !place.fixed_binding : target.type.kind == Type::product && !target.read_only,
             at, "String transfer requires a writable destination place");
      return {&target, single_owner(target, at), field};
    }

    static CompletedOperand complete_text_transfer(const BodyExtraction &extraction, const OwnerFacts &facts,
                                                   const Expression &expr, const CheckedFamily *selected,
                                                   TextDestination target, const CheckedOperation &source,
                                                   Form::Kind caller) {
      if (!target.field && source.type != Type::never && !text_type(source.type))
        return {bind_write_source(extraction.declarations_.declarations_, expr, transfer_target(expr, *target.view), source)};
      return complete_text_policy(extraction, facts, expr, selected, {target.view->type, target.owner, target.field},
                                  source, caller);
    }

    CheckedOperation explicit_text_transfer(const Expression &expr, const CheckedOperation &target,
                                            const CheckedFamily *selected) {
      const auto &destination = body_.instance.operations.at(&ungrouped_expression(*expr.children.front()));
      const auto prepared = text_destination(expr, target, destination, direct_text_place(destination));
      return bind_text_policy(expr, selected, target.type, prepared.owner, prepared.field, operand(expr, 1));
    }

    static bool product_transfer_policy(const BodyExtraction &extraction, const CheckedFamily *selected,
                                        const Type &type) {
      return type.kind == Type::product && selected &&
          std::ranges::any_of(selected->methods, [&](size_t id) {
            return extraction.method(id).parameters.front() == type;
          });
    }

    std::optional<TextDestination> selected_text_destination(const Expression &expr, const CheckedOperation &target,
                                                             const CheckedFamily *selected) const {
      if (target.type == Type::string) {
        const auto &destination = body_.instance.operations.at(&ungrouped_expression(*expr.children.front()));
        if (direct_text_place(destination)) return text_destination(expr, target, destination, true);
      }
      if (product_transfer_policy(extraction_, selected, target.type))
        return text_destination(expr, target, target, false);
      return {};
    }

    std::optional<CheckedOperation> transfer_policy(const Expression &expr, const CheckedOperation &target) {
      const auto *selected = family("<-");
      if (const auto prepared = selected_text_destination(expr, target, selected)) {
        const auto &source = operand(expr, 1);
        auto completed = complete_text_transfer(extraction_, extraction_.owner_facts(body_), expr, selected,
                                                 *prepared, source, form_.kind);
        return apply_text_policy(extraction_, body_, expr, selected, replay_inputs(expr.at), std::move(completed));
      }
      // Declared transfer methods in this profile match only text places or
      // records with text sources. Their presence leaves other builtin writes available.
      if (!selected || selected->operation != "<-") confirm_intrinsic(expr, "<-");
      return {};
    }

    static CheckedOperation reference_slot(const CheckedProgram &program, const std::vector<CheckedBinding> &bindings,
                                           const Expression &expr, const CheckedOperation &target,
                                           const CheckedOperation &destination, std::optional<size_t> &native_slot) {
      if (target.type.kind == Type::raw_extent)
        expect(destination.regional_storage && destination.product_field && destination.operand_type.kind == Type::product,
               expr.at, "bounded extent rebinding requires a stored regional field");
      CheckedOperation op;
      op.type = op.operand_type = target.type;
      op.view = true;
      op.owners = target.owners;
      op.nullable_view = target.nullable_view;
      op.read_only = target.read_only;
      op.readiness = target.readiness;
      const auto &container = destination.operand_type;
      if (destination.sum_constructor && destination.product_field) {
        expect(sum_field(program, destination).stores_target() && !destination.fixed_binding,
               expr.at, "seed needs a writable stored reference field of the sum");
        op.regional_storage = destination.regional_storage;
      } else if (destination.product_field && (container.kind == Type::product || container.kind == Type::region_schema ||
                                               container.kind == Type::exception)) {
        const auto schema = container.kind == Type::exception
            ? *program.exception_types.at(container.identity).schema : container.identity;
        const auto &field = program.schemas.at(schema).fields.at(*destination.product_field);
        expect(field.stores_target() && !destination.fixed_binding,
               expr.at, "seed needs a writable stored reference field slot");
        op.regional_storage = container.kind == Type::exception || destination.regional_storage;
      } else {
        check_slot(bindings, target, expr.at);
        const auto &binding = bindings.at(*target.binding);
        if (!binding.regional_case_target && !binding.adaptive_array_target && !binding.retained_regional_target)
          native_slot = target.binding;
        op.regional_storage = destination.regional_storage;
      }
      return op;
    }

    CheckedOperation reference_slot(const Expression &expr, const CheckedOperation &target) const {
      const auto &destination = body_.instance.operations.at(&ungrouped_expression(*expr.children.front()));
      std::optional<size_t> native_slot;
      auto operation = reference_slot(declarations(), body_.instance.bindings, expr, target, destination, native_slot);
      if (native_slot) body_.instance.bindings.at(*native_slot).native_reference_slot = true;
      return operation;
    }

    static CheckedOperation bind_reference_source(const CheckedProgram &program, const Expression &expr,
                                                  CheckedOperation slot, const CheckedOperation &source) {
      expect(source.readiness == PayloadReadiness::ready || source.readiness == slot.readiness,
             expr.children.back()->at, "reference rebinding cannot make a raw target readable");
      expect(admits_reference(source, slot.type, single_owner(slot, expr.at), slot.nullable_view,
                              slot.read_only, expr.at, slot.regional_storage ? &program : nullptr),
             expr.at, "reference rebinding must preserve type, owner and target access");
      slot.targets = source.targets;
      if (!slot.nullable_view) slot.targets.erase(null_target);
      slot.arguments = {{ArgumentMode::borrowed_ptr, slot.type, true}, {ArgumentMode::borrowed_ptr, source.type}};
      return slot;
    }

    static CheckedOperation bind_write_source(const CheckedProgram &program, const Expression &expr,
                                              CheckedOperation destination, const CheckedOperation &source) {
      if (source.type == Type::never) {
        if (expr.kind == Kind::rebind)
          destination.arguments = {{ArgumentMode::borrowed_ptr, destination.type, true},
                                   {ArgumentMode::value, Type::never}};
        return abrupt_place(std::move(destination));
      }
      if (expr.kind == Kind::rebind || destination.builtin == BuiltinOperation::array_rebind) {
        if (destination.builtin == BuiltinOperation::array_rebind) {
          expect(source.readiness == PayloadReadiness::ready, expr.children[1]->at,
                 "indexed reference binding requires a ready target");
          destination.readiness = PayloadReadiness::ready;
        }
        destination.discarded_view = !scalar_type(destination.type) && destination.type != Type::exception;
        return bind_reference_source(program, expr, std::move(destination), source);
      }
      check_transfer_source(program, destination, source, expr);
      return finish_indexed_write(std::move(destination));
    }

    static CheckedOperation finish_indexed_write(CheckedOperation destination) {
      if (destination.initializes_raw_element) {
        destination.type = Type::void_type;
        destination.view = destination.indexed_target = destination.discarded_view = false;
      }
      return destination;
    }

    static CheckedOperation abrupt_write_target(const Expression &expr) {
      CheckedOperation operation;
      operation.arguments = {{ArgumentMode::borrowed_ptr, Type::never}};
      operation.argument_sources.emplace(1, expr.children.front().get());
      return abrupt_place(std::move(operation));
    }

    CheckedOperation assign(const Expression &expr) {
      const bool rebind = expr.kind == Kind::rebind;
      if (rebind) confirm_intrinsic(expr, "=");
      const auto &target = extract(*expr.children.front(), false, false,
                                   rebind ? OperandUse::reference_binding : OperandUse::expression);
      if (target.type == Type::never) return abrupt_write_target(expr);
      if (expr.kind == Kind::transfer)
        if (auto policy = transfer_policy(expr, target)) return std::move(*policy);
      const auto &input = *expr.children[1];
      const bool scope_value = expr.kind == Kind::transfer && implicit_scope_call(input);
      const CheckedOperation *source = nullptr;
      if (expr.kind == Kind::rebind && target.type.kind != Type::native_handle) {
        auto slot = reference_slot(expr, target);
        const auto &selected = extract(input, false, false, OperandUse::reference_binding);
        return bind_write_source(declarations(), expr, std::move(slot), selected);
      }
      if (!scope_value) {
        if (!rebind) source = contextual_numeric_operand(input, target.type);
        if (!source) source = rebind ? &operand(expr, 1) : &bits_copy_operand(input);
      }
      CheckedOperation op;
      if (expr.kind == Kind::rebind) {
        op.type = op.operand_type = target.type;
        op.view = true;
        op.owners = target.owners;
        expect(ungrouped_expression(*expr.children.front()).kind == Kind::name && target.place &&
               !target.reborrows_native_owner && !target.fixed_binding, expr.at,
               "seed needs a mutable lexical borrowed handle binding");
        op.rebind_native_handle = true;
        op.place = target.place;
        if (source->type == Type::never) return abrupt_place(std::move(op));
        expect(source->type == target.type && single_owner(*source, input.at) == single_owner(target, expr.at) &&
               (target.read_only || !source->read_only), input.at,
               "borrowed handle rebinding must preserve nominal type, actual owner and target access");
        op.read_only = target.read_only;
        return op;
      }
      op = transfer_target(expr, target);
      if (!scope_value) return bind_write_source(declarations(), expr, std::move(op), *source);
      prepare_scope_value(input, target.type);
      return op;
    }

    CheckedOperation alias_scalar_place(const Expression &expr) {
      expect(!expr.annotation && expr.owner_name.empty() && !expr.fixed_binding && !expr.read_only &&
             (expr.declaration_kind.empty() || expr.declaration_kind == "val"),
             expr.at, "seed needs an unqualified alias of a lexical scalar val");
      const auto &source = operand(expr, 0);
      if (source.view_component && scalar_type(source.type)) {
        const auto local = declare(expr.at, expr.text, source.type, false, source.read_only, true,
                                   single_owner(source, expr.at));
        CheckedOperation op;
        op.binding = local.binding;
        return op;
      }
      expect(expr.children.front()->kind == Kind::name, expr.at, "seed needs a lexical scalar val alias");
      expect(source.view && source.binding && source.place && scalar_type(source.type) &&
             body_.instance.bindings.at(*source.binding).value_binding && source.owners.size() == 1 && source.owners.contains(0),
             expr.at, "seed needs an alias of a lexical scalar val");
      expect(std::ranges::find(owners(), expr.text, &OwnerParameter::name) == owners().end(),
             expr.at, "seed has no lexical shadow of an owner name");
      // Both names resolve to the same storage and carry its original access.
      const Local local{*source.binding, source.place, 0};
      expect(declaration_scope().names.emplace(expr.text, local).second, expr.at,
             "duplicate name in the seed frame");
      return {};
    }

    CheckedOperation materialize_here_scalar(const Expression &expr, const CheckedOperation &input,
                                            const Type &type, bool fixed) {
      takes_value(input, type, expr.at);
      if (!expr.owner_name.empty() && expr.owner_name != "here")
        fail(expr.at, "a fresh scalar receiving target belongs to the supplier's lexical owner");
      const auto owner = capture_owner(0, expr.at);
      body_.instance.frame.owners.try_emplace(owner, std::nullopt);
      const auto local = declare(expr.at, expr.text, type, false, expr.read_only, fixed, owner);
      supplier_lived_receivers_.insert(local.binding);
      CheckedOperation op;
      op.binding = local.binding;
      op.type = op.operand_type = type;
      op.view = true;
      op.here_materialization_owner = owner;
      return op;
    }

    std::optional<Type> sum_destination(const Expression &declaration, const Expression &input) {
      if (!declaration.annotation) return {};
      const auto *constructor = visible_constructor(ungrouped_expression(input));
      if (!constructor || !constructor->generic) return {};
      return resolve_annotation(*declaration.annotation, declaration.at);
    }

    const CheckedOperation &contextual_initializer(const Expression &expr, const std::string &owner,
                                                   const Type *destination = nullptr,
                                                   OperandUse use = OperandUse::expression) {
      if (expr.kind == Kind::grouped) {
        require_executable_expression(expr, use);
        return remember(expr, grouped_result(contextual_initializer(*expr.children.front(), owner, destination, use)),
                        false, use);
      }
      if (expr.kind == Kind::make_object && (expr.owner_name.empty() || destination)) {
        require_executable_expression(expr, use);
        return remember(expr, make(expr, AggregateTarget::object, nullptr, owner, destination), false, use);
      }
      return extract(expr, false, false, use, destination);
    }

    const CheckedOperation &function_value_source(const Expression &expr, const Type *expected = nullptr) {
      require_executable_expression(expr);
      if (expr.kind == Kind::grouped)
        return remember(expr, grouped_result(function_value_source(*expr.children.front(), expected)));
      const auto *selected = family(expr.text);
      expect(!visible_local(expr.text) && !visible_here_formal(expr.text) && selected && !selected->symbol &&
             selected->methods.size() == 1 && selected->declarations.empty(), expr.at,
             "seed needs one fixed ordinary function for this function value");
      const auto id = selected->methods.front();
      const auto &target = extraction_.method(id);
      if (target.source->kind != Form::Kind::function || target.source->c_linkage ||
          target.source->explicit_captures || !target.operation.empty() || !target.type_parameters.empty() ||
          !target.here.empty() || !target.input_owners().empty() || !target.slice_parameters.empty() ||
          target.result.mode != ResultMode::value || !target.result.type ||
          !std::ranges::all_of(target.input_parameters(), [](const Parameter &parameter) {
            return argument_mode(parameter) == ArgumentMode::value && !parameter.variadic &&
                !parameter.automatic_conversion && !parameter.selects_caller_place();
          }))
        implementation_gap(expr.at, overload_name(expr, target) +
                          " must select a capture-free ordinary function with a fixed signature");
      const auto signature = Declarations::callable_signature(target);
      if (expected && signature != *expected)
        fail(expr.at, overload_name(expr, target) + " does not match the declared function value signature");
      if (!expected && (!fixed_function_value(signature) || !signature.throws_types.empty()))
        implementation_gap(expr.at, "inferring a local function value needs a fixed scalar signature");
      CheckedOperation op;
      op.type = signature;
      op.function_value_entry = extraction_.select_body(id, expr.at);
      return remember(expr, std::move(op));
    }

    static const Type *context_type(const std::optional<Type> &type) {
      return type && numeric_literal_type(*type) ? &*type : nullptr;
    }

    const Type *return_context() const {
      const auto &contract = result_contract();
      return contract.mode == ResultMode::value ? context_type(contract.type) : nullptr;
    }

    const CheckedOperation &result_operand(const Expression &expr, const ResultContract &result) {
      const auto &value = *expr.children.front();
      if (result.type && result.mode == ResultMode::value && fixed_function_value(*result.type) &&
          ungrouped_expression(value).kind == Kind::name)
        return function_value_source(value, &*result.type);
      if (result.type && result.mode == ResultMode::value)
        if (const auto *literal = contextual_numeric_operand(value, *result.type)) return *literal;
      if (context_type(result.type) && result.mode == ResultMode::value)
        return extract(value, false, false, OperandUse::expression, &*result.type);
      if (result.type && result.type->kind == Type::array && result.mode == ResultMode::borrowed_ref)
        return extract(value, false, false, OperandUse::expression, &*result.type);
      const auto *constructor = visible_constructor(ungrouped_expression(value));
      if (constructor && constructor->generic && result.type && result.mode == ResultMode::value)
        return contextual_initializer(value, {}, &*result.type);
      return operand(expr, 0);
    }

    CheckedOperation materialize_bits_reference(const Expression &expr, const CheckedOperation &source,
                                                const Type &type, bool fixed) {
      expect(expr.binding == "=" && !expr.receiving && !supplied_group(), expr.at,
             "seed needs an ordinary reference declaration for this bits initializer");
      const bool abrupt = source.type == Type::never;
      const auto &source_type = abrupt ? source.operand_type : source.type;
      const auto owner = named_owner(expr.owner_name, expr.at, false, true);
      if (source_type == Type::never) {
        if (!owner) return abrupt_place();
        expect(scalar_type(type), expr.at, "fresh reference reservation needs a declared scalar destination");
      } else bits_payload_type(declarations(), source_type, type, expr.children.front()->at);
      CheckedOperation operation;
      operation.type = abrupt ? Type{Type::never} : type;
      operation.operand_type = type;
      if (owner) {
        operation.extent_allocator = allocator_for(owner);
        expect(operation.extent_allocator.has_value(), expr.at,
               "fresh reference initialization needs writable allocation access");
        const auto &allocator = *operation.extent_allocator;
        if (allocator.kind == Allocator::input) body_.allocations.insert(allocator.place);
      }
      if (abrupt) return operation;
      const auto local = declare(expr.at, expr.text, type, false, expr.read_only, fixed, owner);
      body_.instance.bindings.at(local.binding).nullable = expr.declaration_kind == "ptr";
      operation.binding = local.binding;
      if (!operation.extent_allocator)
        operation.place = storage(expr.text, type, 0, expr.read_only, false, local.binding);
      return operation;
    }

    CheckedOperation declaration(const Expression &expr, bool fixed, const CheckedOperation *initializer = nullptr,
                                 const Type *destination = nullptr) {
      if (expr.declaration_kind == "raw ptr") {
        expect(!expr.receiving && !supplied_body() && expr.children.size() == 1 && expr.binding == "=",
               expr.at, "seed needs an initialized local bounded extent");
        const auto &source = extract(*expr.children.front(), false, false, OperandUse::raw_slot);
        if (source.type == Type::never) return abrupt_place();
        if (source.type == Type::null_ref || (source.indexed_target && source.type.kind != Type::raw_extent)) {
          expect(expr.annotation && (!expr.owner_name.empty() || !source.owners.empty()), expr.at,
                 "a raw target selection requires an explicit target type and actual owner");
          const auto target = resolve_annotation(*expr.annotation, expr.at);
          const auto owner = expr.owner_name.empty() ? single_owner(source, expr.at) : named_owner(expr.owner_name, expr.at);
          expect(source.owners.empty() || single_owner(source, expr.at) == owner, expr.at,
                 "a raw pointer binding must preserve its actual owner");
          const bool selected = source.type != Type::null_ref;
          if (selected)
            expect(source.view && source.type == target && !source.targets.contains(null_target) &&
                   (expr.read_only || !source.read_only) && owner_placement(owner) == OwnerPlacement::region,
                   expr.at, "seed needs a selected inline element of the declared type and access in its region");
          const auto raw = raw_extent_type(target);
          const auto local = declare(expr.at, expr.text, raw, false, expr.read_only, true, owner);
          body_.instance.bindings.at(local.binding).nullable = !selected;
          auto op = local_declaration(raw, local, false);
          if (selected) op.builtin = BuiltinOperation::select_raw_element;
          return op;
        }
        expect(source.type.kind == Type::raw_extent && source.view, expr.at,
               "raw pointer initialization requires a bounded extent");
        if (expr.annotation)
          expect(resolve_annotation(*expr.annotation, expr.at) == *source.type.target &&
                 (expr.read_only || !source.read_only), expr.at,
                 "a raw pointer binding must preserve its target type and access");
        const auto owner = single_owner(source, expr.at);
        if (!expr.owner_name.empty())
          expect(owner == named_owner(expr.owner_name, expr.at), expr.at,
                 "a raw pointer binding must preserve its actual owner");
        const auto local = declare(expr.at, expr.text, source.type, false, source.read_only || expr.read_only, true, owner);
        body_.instance.bindings.at(local.binding).nullable = source.targets.contains(null_target);
        return local_declaration(source.type, local, false);
      }
      const bool function = expr.declaration_kind == "func";
      const bool value = function || expr.declaration_kind == "val";
      const bool nullable = expr.declaration_kind == "ptr";
      expect((value || nullable || expr.declaration_kind == "ref") && expr.children.size() == 1 &&
             (!value || (expr.owner_name.empty() && !expr.read_only)) && (!nullable || expr.binding == "="),
             expr.at, "seed needs an initialized ref, ptr with '=' or scalar val");
      const auto &input = *expr.children.front();
      const bool scope_value = value && expr.annotation && implicit_scope_call(input);
      const auto *initial = initializer;
      const auto declared = value && !destination && expr.annotation
          ? std::optional{resolve_annotation(*expr.annotation, expr.at)} : std::nullopt;
      const auto &written = ungrouped_expression(input);
      auto inferred = !value && !initial && !destination ? sum_destination(expr, input) : std::nullopt;
      if (!value && !initial && !destination && !inferred && expr.annotation &&
          static_array_site(written, static_array_element_head(written)))
        inferred = resolve_annotation(*expr.annotation, expr.at);
      if (inferred) destination = &*inferred;
      if (function) {
        expect(!initial && !destination && !declared && written.kind == Kind::name, expr.at,
               "seed needs a named function for an inferred local function binding");
        initial = &function_value_source(input);
      }
      if (!initial && value && (destination || declared))
        initial = contextual_numeric_operand(input, destination ? *destination : *declared);
      if (!initial && !scope_value)
        initial = !value && (!expr.owner_name.empty() || destination)
            ? &contextual_initializer(input, expr.owner_name, destination, local_reference_use(expr))
            : &extract(input, false, false, local_reference_use(expr),
                       value ? (destination ? destination : context_type(declared)) : nullptr);
      if (!value && initial && initial->case_place_requires_read)
        implementation_gap(expr.at, "the selected case place has no proved lifetime beyond its arm");
      const bool fresh_reference = !value && initial && !initial->view &&
          (scalar_type(initial->type) || initial->independent_bits_result);
      if (initial && initial->type == Type::never && !fresh_reference) return operand_result(*initial);
      const auto type = destination ? *destination : declared ? *declared :
          expr.annotation ? resolve_annotation(*expr.annotation, expr.at) :
          initial->type == Type::never ? initial->operand_type : initial->type;
      expect(type.kind != Type::raw_extent, expr.at, "a bounded extent needs a raw ptr binding");
      const bool receiving = bool(expr.receiving);
      if (value && initial && scalar_type(initial->type) && input.kind == Kind::make_object &&
          !input.initializer_block && !input.constructor_arguments) {
        expect(type == initial->type && initial->place && initial->owners.contains(0) && !receiving,
               expr.at, "a scalar val reservation needs its exact type and a fixed local lexical place");
        require_local_name(owners(), expr.at, expr.text);
        auto &place = body_.instance.storage.at(*initial->place);
        auto &binding = body_.instance.bindings.at(place.binding);
        place.name = expr.text;
        place.read_only = binding.read_only = binding.fixed = fixed;
        const Local local{place.binding, initial->place, 0};
        publish_local(expr.at, expr.text, local);
        return local_declaration(type, local, true);
      }
      if (receiving && !value && initial->binding && body_.instance.bindings.at(*initial->binding).value_binding) {
        expect(!nullable && supplied_group(), expr.at,
               "seed needs a new ref control in a single-brace group for scalar materialization");
        return materialize_here_scalar(expr, *initial, type, fixed);
      }
      if (fresh_reference) return materialize_bits_reference(expr, *initial, type, fixed);
      const bool null = initial && initial->type == Type::null_ref;
      if (!value && type != initial->type && !widens_text(initial->type, type) && !(nullable && null))
        fail(expr.at, "reference initializer does not match the declared target type");
      expect(!initial || initial->type.kind != Type::native_handle, expr.at, "a native handle view needs a handle declaration");
      size_t owner = 0;
      if (value) {
        if (scope_value) prepare_scope_value(input, type);
        else if (function) takes_complete_value(expr, *initial, type);
        else if (inline_aggregate_type(type)) takes_payload(*initial, type, input.at);
        else takes_value(*initial, type, expr.at);
      } else {
        if (scalar_type(type) && expr.annotation && !expr.read_only && initial->read_only)
          fail(input.at, "a readonly target cannot initialize a writable reference");
        if (initial->exception_read &&
            initial->exception_read->part == CheckedOperation::ExceptionRead::view)
          implementation_gap(input.at, initial->exception_read->last_link
              ? "storing an exception cause view" : "storing an exception tip view");
        if (null && !nullable) fail(expr.at, "a ref initializer requires a present target");
        if (null && !expr.annotation) fail(expr.at, "a null ptr initializer requires a target type");
        if (null && initial->owners.empty() && !expr.owner_name.empty())
          owner = named_owner(expr.owner_name, expr.at);
        else if (initial->prepared_reference) {
          expect(!receiving && !in_iteration() && expr.owner_name.empty(), input.at,
                 "seed needs a lexical binding for a prepared reference");
          owner = body_.instance.bindings.size() + 1;
          body_.instance.frame.saved_reference_owners.insert(owner);
        }
        else if (initial->exception_owner && initial->type.kind == Type::exception) {
          expect(materialized_exception(initial->type), input.at,
                 "seed needs a materialized concrete exception for a stored loan");
          owner = exception_storage_owner(*initial->exception_owner);
        } else
          owner = single_owner(*initial, expr.at);
        if (body_.instance.frame.exception_backings.contains(owner))
          expect(!receiving && !deferred_binding_limit_, expr.at,
                 "seed needs a local exception loan outside deferred execution");
        if (expr.owner_name == "handle") {
          if (null || !extraction_.owner_facts(body_).native_owner(owner))
            fail(expr.at, "a reference in 'handle' requires a live native loan");
        } else if (!expr.owner_name.empty() && owner != named_owner(expr.owner_name, expr.at, receiving))
          fail(expr.at, "reference initializer has a different owner from its declaration");
      }
      const bool abstract_loan = !value && type.kind == Type::abstract_type;
      if (abstract_loan && (!fixed || receiving || nullable || !initial->regional_storage ||
                            owner_placement(owner) != OwnerPlacement::region))
        implementation_gap(input.at, "an abstract reference outside a fixed regional loan");
      const auto local = declare(expr.at, expr.text, type, value,
                                 value ? fixed : expr.read_only || initial->read_only, fixed, owner);
      auto &binding = body_.instance.bindings.at(local.binding);
      if (value && fixed && initial) binding.selector_inclusive = initial->selector_inclusive;
      binding.nullable = nullable;
      binding.retained_abstract_target = abstract_loan;
      const bool inline_regional_array = !receiving && initial && type.kind == Type::array &&
          selected_regional_inline_array(input, *initial);
      binding.regional_inline_array = fixed && inline_regional_array;
      const bool regional_array = type.kind == Type::array && !nullable && owner_placement(owner) == OwnerPlacement::region &&
          (inline_regional_array || declarations().arrays.at(type.identity).source == &intrinsic_array_family());
      const auto placement = owner_placement(owner);
      const bool nullable_regional_array = nullable && placement == OwnerPlacement::region &&
          reference_array(declarations(), type);
      binding.adaptive_array_target = !receiving && !value && (!nullable || nullable_regional_array) &&
          ((named_array(declarations(), type) &&
            (placement == OwnerPlacement::region || (!placement && body_.instance.frame.owners.contains(owner)))) ||
           (placement == OwnerPlacement::lexical && intrinsic_scalar_array(declarations(), type)));
      if (!receiving && !value && scalar_type(type) && body_.instance.frame.saved_reference_owners.contains(owner)) {
        // An independent reception establishes the owner once. A copy
        // of that loan keeps the role and takes its own target.
        const auto &origin = ungrouped_expression(input);
        const auto &selection = body_.instance.operations.at(&origin);
        binding.retained_regional_target = initial->projects_region() ||
            (origin.kind == Kind::name && selection.binding &&
             body_.instance.bindings.at(*selection.binding).retained_regional_target);
      } else if (!receiving && !value && nullable && (extraction_.reference_product(type) || scalar_type(type)) &&
          !initial->prepared_reference && placement == OwnerPlacement::region) {
        binding.retained_regional_target = true;
      } else if (!receiving && !value && !null && initial->view && !initial->prepared_reference &&
          placement == OwnerPlacement::region) {
        const auto &selection = ungrouped_expression(input);
        const auto &selected = body_.instance.operations.at(&selection);
        const bool retained_call_result = selected.callee && selected.borrowed_result &&
            (selected.regional_borrowed_result || declarations().bits_payload(type));
        const bool retained_selection = selection.kind == Kind::name && selected.binding &&
            (body_.instance.bindings.at(*selected.binding).retained_regional_target ||
             body_.instance.bindings.at(*selected.binding).regional_case_target);
        // The inline field of a bits product inherits the placement
        // of the selected receiver even without graph field layout.
        const bool regional_reference_field = selection.kind == Kind::field && selected.product_field && [&] {
          if (scalar_type(type)) {
            const auto &base = body_.instance.operations.at(&ungrouped_expression(*selection.children.front()));
            return selected.regional_storage || (base.type.kind == Type::product && base.binding &&
                body_.instance.bindings.at(*base.binding).retained_regional_target);
          }
          return !nullable && (type.kind == Type::product || (fixed && type.kind == Type::array)) &&
              selected.regional_storage;
        }();
        binding.retained_regional_target = text_type(type) || regional_array || retained_call_result ||
            retained_selection || regional_reference_field || selected.regional_inline_element ||
            selected.scalar_selection_result(selection.kind) ||
            (selection.kind == Kind::make_object &&
             ((type.kind == Type::product && selected.regional_storage) ||
              (scalar_type(type) && (selected.regional_storage || selected.extent_allocator))));
      }
      if (initial && initial->readiness != PayloadReadiness::ready) {
        expect(local_reference_use(expr) == OperandUse::reference_binding, expr.at,
               "seed needs an ordinary local ref to retain a raw target");
        binding.readiness = initial->readiness;
      }
      if (receiving && supplied_group() && !value && !handed_invocation_owner(owner))
        supplier_lived_receivers_.insert(local.binding);
      auto operation = local_declaration(type, local, value);
      if (null && binding.retained_regional_target) operation.owners.insert(owner);
      return operation;
    }

    OperandUse local_reference_use(const Expression &declaration) const {
      return declaration.declaration_kind == "ref" && !declaration.receiving && !supplied_body()
          ? OperandUse::reference_binding : OperandUse::expression;
    }

    static CheckedOperation local_declaration(const Type &type, const Local &local, bool value) {
      CheckedOperation op;
      op.binding = local.binding;
      op.type = op.operand_type = type;
      op.place = local.place;
      op.view = !value;
      return op;
    }

    CheckedOperation bind_return_test(const Expression &test) {
      const bool in_supplier_group = inspects_supplier_return();
      expect(deferred_binding_limit_ || in_supplier_group, test.at,
             "'if returning' requires deferred execution in a lexical return destination");
      auto &returned_from = in_supplier_group ? extraction_.bodies_.at(body_.outline->supplier).instance : body_.instance;
      CheckedOperation op;
      op.type = Type::boolean;
      auto &plan = op.return_test.emplace(CheckedOperation::ReturnTest{});
      const auto &result = in_supplier_group ? supplier_result() : result_contract();
      const bool borrowed = result.mode == ResultMode::borrowed_ref || result.mode == ResultMode::borrowed_ptr;
      expect(test.declaration_kind != "val" || test.owner_name.empty(), test.at, "a val return pattern cannot name an owner");
      if (in_supplier_group && !test.owner_name.empty() && find(test.owner_name))
        fail(test.at, "a return pattern needs a visible owner");
      const auto owner = test.owner_name.empty() ? std::nullopt
          : std::optional{named_owner(test.owner_name, test.at, in_supplier_group)};
      plan.needs_prepared_value = !test.binding.empty() || owner.has_value();
      if (!test.binding.empty()) {
        const bool value = test.declaration_kind == "val" ||
            (test.declaration_kind.empty() && !owner);
        expect(result.type.has_value(), test.at, "seed needs a completed result contract for a bound return pattern");
        const auto mode = value ? ResultMode::value
            : test.declaration_kind == "ptr" ? ResultMode::borrowed_ptr : ResultMode::borrowed_ref;
        const auto type = test.annotation ? resolve_annotation(*test.annotation, test.at) : *result.type;
        expect(!test.annotation || type != Type::void_type, test.at, "a return pattern cannot bind an explicitly void result");
        expect(!type.owned && type.kind != Type::exception_holder, test.at, "a return pattern cannot bind ownership");
        if (test.annotation && *result.type != Type::void_type && type != *result.type &&
            type.kind != Type::abstract_type && result.type->kind != Type::abstract_type)
          fail(test.at, "return pattern type " + match_type_name(declarations(), type, *test.annotation) +
                        " cannot match the completed result type '" + type_name(*result.type) + "'");
        plan.possible = *result.type != Type::void_type && mode == result.mode && type == *result.type;
        if (!plan.possible) return op;
        if (value)
          expect(scalar_type(type) || (inline_aggregate_type(type) && declarations().bits_payload(type)),
                 test.at, "seed needs an admitted independent return value for this pattern");
        const auto result_owner = value ? size_t{0} : borrowed_result_owner(result, test.at, in_supplier_group);
        const auto selected_owner = owner.value_or(result_owner);
        if (selected_owner != result_owner) plan.compared_owners.emplace(result_owner, selected_owner);
        const auto local = declare(test.at, test.binding, type, value,
                                   (test.fixed_binding && value) || test.read_only || result.read_only,
                                   test.fixed_binding, selected_owner);
        body_.instance.bindings.at(local.binding).nullable = mode == ResultMode::borrowed_ptr;
        op.binding = local.binding;
        op.place = local.place;
        op.operand_type = type;
      } else if (owner) {
        plan.possible = borrowed;
        if (!plan.possible) return op;
        const auto result_owner = borrowed_result_owner(result, test.at, in_supplier_group);
        if (*owner != result_owner) plan.compared_owners.emplace(result_owner, *owner);
      }
      if (in_supplier_group) {
        returned_from.exposes_return_to_here = true;
        body_.instance.inspects_supplier_return = true;
      } else body_.instance.inspects_return = true;
      return op;
    }

    const CheckedOperation &extract_discarded_defer(const Expression &body) {
      if (!direct_scope_body() || result_contract().type) return extract(body, true);
      const auto *outer = std::exchange(discarded_defer_block_, &body);
      const auto &result = extract(body, true);
      discarded_defer_block_ = outer;
      return result;
    }

    void enter_catch(const Expression &handler) {
      expect(handler.kind == Kind::handler, handler.at, "seed needs a named exception catch");
      auto type = declarations().exception_type(0);
      if (handler.annotation) {
        const auto selected = names().types.find(handler.annotation->name);
        expect(handler.annotation->kind == Type::named && selected != names().types.end() &&
               selected->second.kind == Type::exception, handler.at, "catch needs a resolved exception category");
        type = selected->second;
      }
      if (nominal_exception(type)) exception_payload_schema(declarations(), type, handler.at);
      scopes_.emplace_back();
      const auto local = declare(handler.at, handler.text, type, true, handler.read_only, true, 0);
      exception_holders_.emplace(*local.place, *local.place);
      CheckedOperation receipt;
      receipt.type = type;
      receipt.place = local.place;
      body_.instance.operations.emplace(&handler, std::move(receipt));
      catches_.push_back({*local.place, protected_depth_});
    }

    void leave_catch() {
      catches_.pop_back();
      scopes_.pop_back();
    }

    ReplayPaths join_replay_paths(ReplayPaths first, ReplayPaths second) const {
      for (auto &path : second) {
        const auto prior = std::ranges::find_if(first, [&](const ReplayPath &alternative) {
          return path.local == alternative.local && path.pins == alternative.pins &&
              path.suspended == alternative.suspended && path.iteration_inputs == alternative.iteration_inputs &&
              path.case_guards == alternative.case_guards && path.widened_case == alternative.widened_case &&
              path.complete_selectors == alternative.complete_selectors &&
            (path.supplied == alternative.supplied ||
             (path.guard == alternative.guard && path.registered.empty() && alternative.registered.empty()));
        });
        if (prior == first.end()) first.push_back(std::move(path));
        else {
          if (prior->cleanup != path.cleanup) {
            body_.cleanup_steps.emplace_back(CleanupChoice{
                CleanupAlternative{prior->cleanup, prior->guard}, CleanupAlternative{path.cleanup, path.guard}});
            prior->cleanup = body_.cleanup_steps.size();
          }
          if (prior->guard == path.guard)
            std::erase_if(prior->supplied, [&](size_t symbol) { return !path.supplied.contains(symbol); });
          else prior->guard = extraction_.completion_guards_.either(prior->guard, path.guard);
          for (const auto &[site, registration] : path.registered) {
            const auto [record, added] = prior->registered.try_emplace(site, registration);
            if (added) continue;
            auto &merged = record->second;
            merged.guard = extraction_.completion_guards_.either(merged.guard, registration.guard);
            for (const auto &[symbol, guard] : registration.unresolved_supplies) {
              const auto [restore, fresh] = merged.unresolved_supplies.try_emplace(symbol, guard);
              if (!fresh) restore->second = extraction_.completion_guards_.either(restore->second, guard);
            }
          }
        }
      }
      return first;
    }


    void add_departure(ReplayDepartures &rows, ReplayCompletion completion, ReplayPaths paths) const {
      if (paths.empty()) return;
      const auto found = rows.find(completion);
      if (found == rows.end()) rows.emplace(completion, std::move(paths));
      else found->second = join_replay_paths(std::move(found->second), std::move(paths));
    }

    void add_departures(ReplayDepartures &rows, ReplayDepartures incoming) const {
      for (auto &[completion, paths] : incoming) add_departure(rows, completion, std::move(paths));
    }

    void require_exit(ReplayPaths &paths, CallCompletions::Test test) const {
      if (paths.empty()) return;
      const auto guard = extraction_.completion_guards_.test(std::move(test));
      for (auto &path : paths) {
        path.guard = extraction_.completion_guards_.both(path.guard, guard);
        for (auto &[site, registration] : path.registered) {
          registration.guard = extraction_.completion_guards_.both(registration.guard, guard);
          for (auto &[symbol, restoration] : registration.unresolved_supplies)
            restoration = extraction_.completion_guards_.both(restoration, guard);
        }
      }
    }

    std::vector<CallExit> remaining_call_failures(const ReplayCompletion &call,
                                                  std::optional<size_t> target = {}) const {
      std::vector<CallExit> matches;
      const auto categories = std::span(declarations().exception_types);
      for (size_t category = 1; category < categories.size(); ++category)
        if (concrete_failure(category) && (!target || matches_failure(categories, category, *target)) &&
            std::ranges::none_of(call.prior_catches, [&](size_t prior) {
              return matches_failure(categories, category, prior);
            }))
          matches.push_back(call.call_failure_at(category));
      return matches;
    }

    ReplayPaths catch_replay_arrivals(ProtectedReplay &state, size_t target) const {
      ReplayPaths paths;
      ReplayDepartures remaining;
      const auto categories = std::span(declarations().exception_types);
      for (auto row = state.arrivals.begin(); row != state.arrivals.end();) {
        const auto completion = row->first;
        if (completion.kind == ReplayCompletion::open) {
          // Ambiguous arrival, with its own prerequisites intact.
          paths = join_replay_paths(std::move(paths), row->second);
          ++row;
        } else if (completion.kind == ReplayCompletion::called) {
          auto matching = remaining_call_failures(completion, target);
          if (!matching.empty()) {
            auto arrived = row->second;
            require_exit(arrived, {completion.source, std::move(matching)});
            paths = join_replay_paths(std::move(paths), std::move(arrived));
          }
          auto rest = completion;
          rest.prior_catches.push_back(target);
          add_departure(remaining, std::move(rest), std::move(row->second));
          row = state.arrivals.erase(row);
        } else if (completion.kind == ReplayCompletion::thrown &&
                   matches_failure(categories, completion.category, target)) {
          paths = join_replay_paths(std::move(paths), std::move(row->second));
          row = state.arrivals.erase(row);
        } else ++row;
      }
      add_departures(state.arrivals, std::move(remaining));
      return paths;
    }

    ReplayPaths suspend_replay_arrivals(ProtectedReplay &state) const {
      add_departures(state.outgoing, std::move(state.arrivals));
      state.arrivals.clear();
      ReplayPaths paths = std::vector<ReplayPath>{};
      const auto suspend = [&](ReplayCompletion completion, ReplayPaths inputs) {
        if (completion.call_failure()) {
          auto alternatives = remaining_call_failures(completion);
          if (alternatives.empty()) return;
          require_exit(inputs, {completion.source, std::move(alternatives)});
        }
        for (auto &path : inputs) path.suspended.push_back(completion);
        paths = join_replay_paths(std::move(paths), std::move(inputs));
      };
      suspend({ReplayCompletion::normal}, state.normal);
      for (const auto &[completion, inputs] : state.outgoing) suspend(completion, inputs);
      return paths;
    }

    void finish_replay_cleanup(ProtectedReplay &state, bool normal) {
      auto paths = std::move(replay_paths_);
      ReplayDepartures outgoing;
      for (auto &[completion, inputs] : *replay_departures_) {
        const bool feedback = completion.kind == ReplayCompletion::feedback;
        if (completion.kind != ReplayCompletion::returned && !feedback) {
          for (auto &path : inputs) path.suspended.pop_back();
          add_departure(outgoing, completion, std::move(inputs));
          continue;
        }
        ReplayPaths local;
        for (auto &path : inputs) {
          auto prior = std::move(path.suspended.back());
          path.suspended.pop_back();
          // Local feedback can cancel this group's own transfer. A protected
          // transfer from an invoked descriptor still belongs to its supplier.
          if (prior.leaves_receiver() && (!feedback || prior.input.has_value())) {
            ReplayPaths retained;
            retained.push_back(std::move(path));
            add_departure(outgoing, std::move(prior), std::move(retained));
          } else local.push_back(std::move(path));
        }
        add_departure(outgoing, completion, std::move(local));
      }

      state.normal.clear();
      if (normal)
        for (auto &path : paths) {
          const auto completion = path.suspended.back();
          path.suspended.pop_back();
          if (completion.kind == ReplayCompletion::normal)
            state.normal = join_replay_paths(std::move(state.normal), std::vector{std::move(path)});
          else add_departure(outgoing, completion, std::vector{std::move(path)});
        }
      state.outgoing = std::move(outgoing);
    }

    const Expression &enter_protected_clause(ProtectedBlock &state) {
      const auto &clause = *state.statement->children[state.clause];
      const bool deferred = state.statement->kind == Kind::deferred;
      if (!state.replay) {
        state.replay.emplace(ProtectedReplay{std::exchange(replay_departures_, std::nullopt), {}, {}});
        if (deferred) {
          state.completes_defer = tracks_deferred_exit() &&
              (!repeated_registration_ || state.statement->binding != "fallback");
          forget_replay_paths();
          if (state.completes_defer && state.statement->binding == "fallback") {
            state.bodyless.emplace();
            state.bodyless_entry = replay_paths_;
          }
        }
      }
      if (!deferred || state.completes_defer) replay_departures_.emplace();
      else forget_replay_paths();
      if (state.bodyless) {
        // A bodyless clause starts with its own matched incoming occurrence.
        // No outcome of a sibling clause is an input to this visit.
        supplied_ = state.incoming;
        replay_paths_ = state.bodyless_entry;
        if (clause.kind == Kind::block) return clause;
        enter_catch(clause);
        catches_.back().deferred_input = true;
        return *clause.children.front();
      }
      if (state.clause == 0) {
        if (state.statement->children.size() > 1) ++protected_depth_;
        return clause;
      }
      supplied_ = state.incoming;
      if (clause.kind == Kind::block) {
        if (!deferred || state.completes_defer) replay_paths_ = suspend_replay_arrivals(*state.replay);
        return clause;
      }
      enter_catch(clause);
      if (!deferred || state.completes_defer)
        replay_paths_ = catch_replay_arrivals(*state.replay, body_.instance.operations.at(&clause).type.identity);
      return *clause.children.front();
    }

    void leave_protected_clause(ProtectedBlock &state, const CheckedOperation &result, bool discard_result = false) {
      const auto &clause = *state.statement->children[state.clause];
      const bool handler = state.clause != 0 && clause.kind != Kind::block;
      if (state.bodyless) {
        auto exits = std::move(*replay_departures_);
        if (result.type != Type::never)
          add_departure(exits, {ReplayCompletion::normal}, std::move(replay_paths_));
        if (handler)
          state.bodyless->clauses.push_back({body_.instance.operations.at(&clause).type.identity, std::move(exits)});
        else state.bodyless->finalizer = std::move(exits);
      } else if (!discard_result || state.completes_defer) {
        auto &replay = *state.replay;
        if (state.clause == 0 || handler) {
          if (result.type != Type::never) {
            if (!discard_result) state.normal_arms.push_back(&result);
            replay.normal = join_replay_paths(std::move(replay.normal), std::move(replay_paths_));
          }
          if (handler) add_departures(replay.outgoing, std::move(*replay_departures_));
          else replay.arrivals = std::move(*replay_departures_);
        } else {
          state.finalizer_abrupt = result.type == Type::never;
          finish_replay_cleanup(replay, !state.finalizer_abrupt);
        }
      }
      if (state.clause == 0) {
        if (state.statement->children.size() > 1) --protected_depth_;
      } else if (handler) leave_catch();
      ++state.clause;
    }

    static CheckedOperation complete_protected_result(const CheckedProgram &program, const ProtectedBlock &state) {
      CheckedOperation result;
      result.type = Type::never;
      for (const auto *arm : state.normal_arms) {
        const bool owning_region = arm->type.kind == Type::region && arm->type.owned && !arm->view;
        const bool owning_exception = arm->type.kind == Type::exception && arm->owns_exception_result;
        const bool owning = owning_region || owning_exception;
        const bool aggregate = inline_aggregate_type(arm->type);
        const bool native_borrow = native_handle_view(*arm);
        expect(arm->type == Type::void_type || scalar_type(arm->type) || aggregate || owning || native_borrow,
               state.statement->at, "seed needs void, bits, a native handle borrow or a prepared owning protected result");
        if (aggregate) {
          takes_payload(program, *arm, arm->type, state.statement->at);
          expect(!arm->mixed_view, state.statement->at, "seed needs a complete value or target for each aggregate arm");
        }
        if (result.type == Type::never) {
          result.type = arm->type;
          if (owning) {
            // Retain the disposer when a normal arm prepares an owner
            // and the completed finalizer makes the entire try abrupt.
            result.operand_type = arm->type;
            result.owns_exception_result = owning_exception;
            result.read_only = arm->read_only;
          } else if (arm->view) preserve_view(result, *arm);
          else if (aggregate) bind_bits_result(result.type, result);
        } else {
          expect(result.type == arm->type || (scalar_type(result.type) && scalar_type(arm->type)),
                 state.statement->at, "seed needs compatible protected results");
          if (owning || native_borrow) result.read_only |= arm->read_only;
          if (native_borrow)
            expect(result.owners == arm->owners, state.statement->at,
                   "protected native handle result requires one common actual owner");
          if (scalar_type(result.type) || aggregate) {
            const bool projects_value = result.scalar_value_join;
            result = join_bits_arms(*state.statement, result, *arm);
            result.scalar_value_join |= projects_value;
          }
        }
      }
      if (state.finalizer_abrupt) return abrupt_place(std::move(result));
      return result;
    }

    CheckedOperation protected_result(ProtectedBlock state) {
      supplied_ = std::move(state.incoming);
      auto &replay = *state.replay;
      replay_paths_ = std::move(replay.normal);
      replay_departures_ = std::move(replay.parent);
      if (replay_departures_) {
        add_departures(*replay_departures_, std::move(replay.arrivals));
        add_departures(*replay_departures_, std::move(replay.outgoing));
      }
      return complete_protected_result(declarations(), state);
    }

    void finish_deferred_exits(ProtectedBlock &state) {
      auto &replay = *state.replay;
      replay_departures_ = std::move(replay.parent);
      if (!state.completes_defer) return;
      if (state.bodyless) {
        body_.deferred_handlers.emplace(state.statement, std::move(*state.bodyless));
        return;
      }
      add_departures(replay.outgoing, std::move(replay.arrivals));
      add_departure(replay.outgoing, {ReplayCompletion::normal}, std::move(replay.normal));
      body_.deferred_completions.emplace(state.statement, std::move(replay.outgoing));
    }

    CheckedOperation try_statement(const Expression &expr, const Type *context = nullptr) {
      const bool deferred = expr.kind == Kind::deferred;
      ProtectedBlock state{&expr, supplied_, first_protected_clause(expr)};
      while (state.clause < expr.children.size()) {
        const auto &body = enter_protected_clause(state);
        const bool delivers = state.clause == 0 || expr.children[state.clause]->kind == Kind::handler;
        const auto &result = deferred ? extract_discarded_defer(body)
            : extract(body, false, false, OperandUse::expression, delivers ? context : nullptr);
        leave_protected_clause(state, result, deferred);
      }
      if (!deferred) return protected_result(std::move(state));
      finish_deferred_exits(state);
      return {};
    }

    void require_defer_registration(const Expression &expr) const {
      expect(!deferred_binding_limit_, expr.at, "defer cannot register work in its currently draining scope");
      expect(!form_.case_scan_scope && (!body_.outline || !body_.outline->handler),
             expr.at, "seed needs an independently draining invocation for defer");
      expect(expr.binding.empty() || (expr.children.size() > 1 && expr.children[1]->kind == Kind::handler),
             expr.at, "seed needs a catch on a bodyless defer");
      if (supplied_group())
        expect(!body_.outline->deferred_binding_limit, expr.at,
               "defer cannot register work into its currently draining supplier");
    }

    CheckedOperation deferred_registration(const Expression &site) {
      CheckedOperation op;
      if (supplied_group()) {
        body_.instance.registers_supplier_defer = true;
        record_exception_departure(ExceptionCategory::out_of_memory);
      } else {
        op.repeated_defer = repeated_registration_;
        body_.instance.has_deferred_actions = true;
        // Record acquisition can fail after operand effects but before the
        // successful prefix acquires this occurrence.
        if (op.repeated_defer) record_exception_departure(ExceptionCategory::out_of_memory);
        if (tracks_drain()) {
          const bool represented = body_.deferred_completions.contains(&site) || body_.deferred_handlers.contains(&site);
          std::map<size_t, size_t> registered;
          for (auto &path : replay_paths_) {
            if (!represented) {
              path.cleanup = opaque_cleanup;
              record_unrepresented_completion(path.guard);
              continue;
            }
            if (path.cleanup == opaque_cleanup) continue;
            const auto [step, added] = registered.try_emplace(path.cleanup, body_.cleanup_steps.size() + 1);
            if (added) body_.cleanup_steps.emplace_back(CleanupAction{&site, path.cleanup});
            path.cleanup = step->second;
          }
        } else record_unrepresented_completion();
        if (tracks_defer_inputs() && !in_iteration())
          for (auto &path : replay_paths_) path.registered.insert_or_assign(&site, ReplayRegistration{path.guard});
      }
      return op;
    }

    bool prepared_deferred_here(const CheckedOperation &call) const {
      if (!tracks_deferred_exit()) return false;
      if (call.invokes_here) return true;
      if (!call.callee || call.here_arguments.empty() || !std::ranges::all_of(call.here_arguments, [](const auto &actual) {
            return std::holds_alternative<CheckedOperation::ForwardedHere>(actual);
          })) return false;
      const auto &callee = extraction_.bodies_.at(*call.callee);
      return !callee.outline && tracks_receiver_exits(declarations(), extraction_.method(callee.instance.method));
    }

    void collect_prepared_deferred_exit(const Expression &site, const CheckedOperation &call) {
      const bool here = prepared_deferred_here(call);
      const bool ordinary = tracks_deferred_exit() && call.callee && call.here_arguments.empty();
      if (!here && !ordinary) return;
      const auto &invocation = *site.children.front();
      auto entry = replay_paths_;
      auto body_exits = std::exchange(replay_departures_, ReplayDepartures{});
      if (here ? record_direct_here_completion(call) || record_relay_completion(invocation, call)
               : record_ordinary_completion(invocation, call)) {
        if (call.type != Type::never)
          record_replay_departure({ReplayCompletion::normal}, replay_paths_);
        body_.deferred_completions.emplace(&site, std::move(*replay_departures_));
      }
      replay_departures_ = std::move(body_exits);
      replay_paths_ = std::move(entry);
    }

    CheckedOperation finish_deferred_call(const Expression &site, const CheckedOperation &prepared) {
      CheckedOperation result;
      if (prepared.type == Type::never && !prepared.callee) result.type = Type::never;
      else {
        collect_prepared_deferred_exit(site, prepared);
        result = deferred_registration(site);
      }
      return remember(site, std::move(result));
    }

    static bool exception_cause_completes(const CheckedOperation &source, const Location &at) {
      if (source.type == Type::never) return false;
      expect(materialized_exception(source.type) && (source.exception_owner || source.owns_exception_result),
             at, "seed needs a materialized owning exception as the cause");
      return true;
    }

    static void require_wrapper_cause_type(const CheckedProgram &program, const Expression &construction,
                                           const Type &wrapper, const Type &cause, const Location &at,
                                           const Expression *written = nullptr, std::string_view implicit = {}) {
      if (!standard_wrapper(wrapper.identity) || cause.kind != Type::exception) return;
      const bool required = program.exception_types.at(wrapper.identity).checked;
      const bool known = cause.identity != 0;
      const bool checked = program.exception_types.at(cause.identity).checked;
      if (known && checked == required) return;

      const auto name = program.exception_display_name(wrapper.identity, construction.annotation->name);
      const std::string requirement = required ? "a checked cause" : "an unchecked cause";
      std::string operand(implicit);
      if (written) {
        const auto &span = written->span;
        if (written->at.source && span.first < span.past)
          operand = written->at.source->bytes().substr(span.first, span.past - span.first);
        else operand = written->text;
      }
      const auto automatic = operand.empty() ? std::string("rethrow;") : "rethrow from " + operand + ";";
      std::string message = known
          ? name + " requires " + requirement + ", but the cause is declared " + (checked ? "checked." : "unchecked.")
          : "cannot establish " + requirement + " for " + name + " from the declared Exception type.";
      fail(at, message + " Use '" + automatic + "' to select the matching wrapper automatically.");
    }

    bool discards_initializer_tail(const Expression &expr) const {
      return expr.kind == Kind::return_tail && method_ && (method_->exception_initializer || method_->sum_initializer);
    }

    const Type *plain_throw_initializer(const Expression &expr) const {
      if (expr.kind != Kind::call || expr.has_here_body() ||
          visible_local(expr.text) || visible_here_formal(expr.text)) return nullptr;
      const auto type = names().types.find(expr.text);
      if (type == names().types.end() || !nominal_exception(type->second) ||
          !declarations().exception_initializers.contains(type->second.identity)) return nullptr;
      return &type->second;
    }

    InitializerOperands plan_exception_initializer(const Expression &expr, const Type &type) const {
      const auto family = declarations().exception_initializers.find(type.identity);
      if (family == declarations().exception_initializers.end())
        fail(expr.at, "no constructor declared for " + declarations().exception_display_name(
            type.identity, expr.annotation ? expr.annotation->name : expr.text));
      return plan_initializer(expr, family->second);
    }

    InitializerOperands plan_initializer(const Expression &expr, std::span<const size_t> constructors) const {
      const auto written = expr.initializer_items();
      InitializerOperands input;
      for (const auto id : constructors) {
        const auto &method = extraction_.method(id);
        const auto formals = method.input_parameters();
        if (formals.size() != written.size()) continue;
        std::vector<size_t> positions;
        std::vector<bool> used(formals.size());
        bool reordered = false;
        for (const auto &item : written) {
          const bool named = item->kind == Kind::named_argument;
          if (!named && reordered) break;
          const auto parameter = named ? std::ranges::find(formals, item->text, &Parameter::name)
                                       : formals.begin() + positions.size();
          const auto index = static_cast<size_t>(parameter - formals.begin());
          if (index == formals.size() || used[index]) break;
          reordered |= index != positions.size();
          used[index] = true;
          positions.push_back(index);
        }
        if (positions.size() != written.size()) continue;
        if (input.candidates.empty()) input.order = std::move(positions);
        else expect(input.order == positions, expr.at, "seed needs common argument positions for constructor overloads");
        input.candidates.push_back(id);
      }
      const auto first = constructors.front();
      if (input.candidates.empty())
        fail(expr.at, "no initializer matches the written arguments for " + overload_name(expr, extraction_.method(first)));

      const auto &exemplar = extraction_.method(input.candidates.front());
      const auto formals = exemplar.input_parameters();
      const auto has_loans = [&](size_t id) {
        return std::ranges::any_of(extraction_.method(id).input_parameters(), [](const auto &parameter) {
          return argument_mode(parameter) != ArgumentMode::value;
        });
      };
      if (std::ranges::any_of(input.candidates, has_loans)) {
        for (const auto id : input.candidates) {
          const auto &method = extraction_.method(id);
          expect(fixed_overload_inputs(declarations(), method, exemplar), expr.at,
                 "seed needs common input modes, access and owner roles for constructor loans");
          for (size_t i = 0; i < formals.size(); ++i)
            if (argument_mode(formals[i]) != ArgumentMode::value)
              expect(exemplar.parameters[i] == method.parameters[i], expr.at,
                     "seed needs one declared loan type per position in a constructor overload set");
        }
        input.prepared_loans.emplace(PreparedMethodLoans{}).arguments.resize(formals.size());
      }
      return input;
    }

    bool prepare_initializer(const Expression &expr, ConstructionBinding *binding, InitializerOperands &call) {
      const auto &exemplar = extraction_.method(call.candidates.front());
      const auto written = expr.initializer_items();
      auto *loans = call.prepared_loans ? &*call.prepared_loans : nullptr;
      for (size_t index = 0; index < written.size(); ++index) {
        const auto &item = *written[index];
        expect(item.kind != Kind::named_argument || item.children.size() == 1, item.at,
               "seed needs a written constructor argument");
        const auto &input = written_argument(item);
        require_executable_expression(input);
        const auto ordinal = call.order[index];
        if (loans && argument_mode(exemplar.input_parameters()[ordinal]) != ArgumentMode::value) {
          const auto &operand = ordinary_operand(input);
          call.arguments.push_back(&operand);
          if (operand.type == Type::never) return false;
          loans->arguments[ordinal] = bind_ordinary_argument(exemplar, ordinal, input, operand,
              call.candidates.size() == 1, false, false, loans->loans);
        } else {
          auto bound = binding ? bind_scalar_value(input, binding->recipes) : BoundOperand{&extract(input)};
          call.arguments.push_back(bound);
          if (const auto *known = std::get_if<const CheckedOperation *>(&bound); known && (*known)->type == Type::never)
            return false;
        }
      }
      if (loans) loans->allocators = call_allocators(exemplar, loans->loans);
      return true;
    }

    template<typename Read>
    static CompletedOperand complete_initializer(const BodyExtraction &extraction, const Expression &expr,
                                                 CheckedOperation op, const InitializerOperands &input, Form::Kind caller,
                                                 Read read) {
      const auto written = expr.initializer_items();
      const auto loan_at = [&](size_t ordinal) -> const CheckedArgument * {
        if (!input.prepared_loans) return nullptr;
        const auto &loan = input.prepared_loans->arguments[ordinal];
        return loan ? &*loan : nullptr;
      };
      auto &sources = op.argument_sources.emplace();
      std::vector<Type> types;
      for (size_t i = 0; i < input.arguments.size(); ++i) {
        const auto &actual = read(input.arguments[i]);
        types.push_back(actual.type);
        sources.push_back(&written_argument(*written[i]));
        if (actual.type == Type::never) {
          for (size_t before = 0; before < types.size(); ++before) {
            if (const auto *loan = loan_at(input.order[before])) op.arguments.push_back(*loan);
            else op.arguments.push_back({ArgumentMode::value, types[before]});
          }
          return {abrupt_place(std::move(op))};
        }
      }

      auto candidates = input.candidates;
      std::vector<Type> by_formal(types.size());
      std::vector<const Expression *> operands(types.size());
      for (size_t i = 0; i < input.order.size(); ++i) {
        const auto ordinal = input.order[i];
        operands[ordinal] = sources[i];
        if (const auto *loan = loan_at(ordinal)) {
          by_formal[ordinal] = loan->type;
          continue;
        }
        by_formal[ordinal] = types[i];
        if (candidates.size() > 1 && bare_numeric_argument(*sources[i]))
          expect(std::ranges::all_of(candidates, [&](size_t id) {
            return extraction.method(id).parameters[ordinal] == types[i];
          }), sources[i]->at, "seed needs completed numeric literal dispatch for this argument");
      }
      const auto first = candidates.front();
      const auto selected = candidates.size() == 1 ? first
          : rank_overload(extraction.declarations_, expr, first, std::move(candidates), by_formal);
      const auto &target = extraction.method(selected);
      if (op.sum_constructor && caller == Form::Kind::function && target.source->kind == Form::Kind::procedure)
        fail(expr.at, "a function cannot invoke a procedure");
      for (size_t i = 0; i < input.order.size(); ++i) {
        const auto ordinal = input.order[i];
        if (!loan_at(ordinal)) takes_value(read(input.arguments[i]), target.parameters[ordinal], sources[i]->at);
      }
      if (!std::ranges::is_sorted(input.order)) op.argument_order = input.order;
      sources = std::move(operands);
      for (size_t i = 0; i < target.parameters.size(); ++i) {
        if (const auto *loan = loan_at(i)) op.arguments.push_back(*loan);
        else op.arguments.push_back({ArgumentMode::value, target.parameters[i]});
      }
      return {std::move(op), selected};
    }

    static CheckedOperation apply_initializer(BodyExtraction &extraction, BoundBody &body, const Expression &expr,
                                              const InitializerOperands &input, CompletedOperand completed) {
      auto &operation = completed.operation;
      if (completed.method && operation.type != Type::never) {
        const auto placement = operation.regional_storage ? OwnerPlacement::region : OwnerPlacement::lexical;
        const auto callee = operation.sum_constructor
            ? extraction.sum_initializer(*completed.method, placement, expr.at)
            : extraction.demand_body(*completed.method, expr.at);
        BoundCall edge{&expr, callee, {}};
        if (operation.sum_constructor) {
          const auto owner = operation.owner_arguments.front();
          if (const auto allocator = extraction.owner_facts(body).allocator_for(owner))
            edge.owners.emplace(0, *allocator);
        } else if (input.prepared_loans) edge.owners = input.prepared_loans->allocators;
        edge.replay = input.replay;
        body.calls.push_back(std::move(edge));
        operation.callee = callee;
      }
      return std::move(operation);
    }

    CheckedOperation bind_sum_initializer(const Expression &expr, CheckedOperation operation,
                                         ConstructionBinding *binding, std::span<const size_t> constructors) {
      auto call = plan_initializer(expr, constructors);
      const auto before = binding ? binding->recipes.size() : 0;
      prepare_initializer(expr, binding, call);
      call.replay = replay_inputs(expr.at);
      if (binding && binding->recipes.size() != before) {
        std::get<PendingFieldWrites>(binding->operands).initializer = std::move(call);
        return operation;
      }
      const auto read = [](const BoundOperand &input) -> const CheckedOperation & {
        return *std::get<const CheckedOperation *>(input);
      };
      auto completed = complete_initializer(extraction_, expr, std::move(operation), call, form_.kind, read);
      return apply_initializer(extraction_, body_, expr, call, std::move(completed));
    }

    BoundOperand bind_exception_operand(const Expression &source, std::vector<OperandRecipe> &recipes,
                                        const Type *plain_initializer = nullptr) {
      if (source.kind == Kind::grouped) {
        require_executable_expression(source);
        const auto value = bind_exception_operand(*source.children.front(), recipes, plain_initializer);
        return finish_scalar_node(source, recipes, {{value}, 1});
      }
      if (source.kind == Kind::make_exception || plain_initializer)
        return bind_exception_construction(source, recipes, plain_initializer);
      if (source.kind == Kind::try_scope) return bind_try_operand(source, recipes, NamedArmResult::exception);
      if (auto call = method_operand_call(source, CallSite::exception_source))
        return bind_operand_call(source, recipes, std::move(*call));
      return &exception_source(source);
    }

    CheckedOperation exception_construction(const Expression &expr, ConstructionBinding *binding = nullptr,
                                            const Type *plain_initializer = nullptr) {
      const auto selected = plain_initializer ? names().types.end() : names().types.find(expr.annotation->name);
      expect(plain_initializer || (selected != names().types.end() && selected->second.kind == Type::exception),
             expr.at, "construction needs a resolved exception category");
      const auto &type = plain_initializer ? *plain_initializer : selected->second;
      const bool wrapper = standard_wrapper(type.identity);
      const bool yields_owner = expr.kind == Kind::make_exception || plain_initializer;
      const bool invokes_initializer = !wrapper && (expr.constructor_arguments || plain_initializer);
      using Placement = Expression::ExceptionPlacement;
      const CheckedSchema *schema = nullptr;
      if (wrapper) {
        if (expr.exception_placement != Placement::cause && expr.exception_placement != Placement::catch_tip)
          fail(expr.at, declarations().exception_display_name(type.identity, expr.annotation->name) + " requires a cause");
        if (!expr.initializer_items().empty())
          fail(expr.initializer_items().front()->at, declarations().exception_display_name(type.identity, expr.annotation->name) +
               " has no written constructor arguments or initializer fields");
      } else {
        schema = &exception_payload_schema(declarations(), type, expr.at);
      }
      CheckedOperation op;
      op.type = op.operand_type = type;
      op.owns_exception_result = yields_owner;
      op.invokes_exception_initializer = invokes_initializer;
      std::optional<InitializerOperands> initializer;
      const auto before = binding ? binding->recipes.size() : 0;
      if (invokes_initializer) initializer = plan_exception_initializer(expr, type);
      const auto finish = [&](bool completes) {
        if (initializer) {
          initializer->replay = replay_inputs(expr.at);
          if (binding && binding->recipes.size() != before) {
            std::get<PendingFieldWrites>(binding->operands).initializer = std::move(initializer);
          } else {
            const auto read = [](const BoundOperand &input) -> const CheckedOperation & {
              return *std::get<const CheckedOperation *>(input);
            };
            auto completed = complete_initializer(extraction_, expr, std::move(op), *initializer, form_.kind, read);
            if (!completes) completed.method.reset();
            op = apply_initializer(extraction_, body_, expr, *initializer, std::move(completed));
          }
        }
        if (!completes || (!yields_owner && !binding)) {
          op.type = Type::never;
          op.owns_exception_result = false;
        }
        return std::move(op);
      };

      if (initializer && !prepare_initializer(expr, binding, *initializer)) return finish(false);

      FieldPlacement placement{{}, true};
      if (yields_owner) {
        if (expr.exception_placement == Placement::cause) {
          const auto &written = *expr.children.back();
          const auto &cause = ungrouped_expression(written);
          if (!catches_.empty()) op.exception_tip_context = catches_.back().place;
          const auto prepared = binding ? bind_exception_operand(cause, binding->recipes)
                                        : BoundOperand{&exception_source(cause)};
          if (const auto *pending = std::get_if<size_t>(&prepared)) {
            std::get<PendingFieldWrites>(binding->operands).exception_placement = *pending;
          } else {
            const auto &source = *std::get<const CheckedOperation *>(prepared);
            require_wrapper_cause_type(declarations(), expr, type, source.type, written.at, &written);
            if (!exception_cause_completes(source, cause.at)) return finish(false);
            if (source.exception_owner) {
              const auto caught = std::ranges::find(catches_, *source.exception_owner, &ActiveCatch::place);
              expect(caught == catches_.end() || caught->protected_depth == protected_depth_, cause.at,
                     "seed cannot consume a caught exception across an intervening protected body");
              placement.owner = exception_backing_key(exception_holders_.at(*source.exception_owner));
            }
          }
        } else if (expr.exception_placement == Placement::catch_tip) {
          if (catches_.empty()) fail(expr.at, "constructor rethrow without an explicit cause requires an active catch");
          const auto &caught = catches_.back();
          require_current_catch_transfer(caught, expr.at);
          const auto &source = body_.instance.storage.at(caught.place);
          require_wrapper_cause_type(declarations(), expr, type, source.type, expr.at, nullptr, source.name);
          expect(materialized_exception(source.type), expr.at, "seed needs a materialized caught exception for rethrow");
          op.exception_tip_context = caught.place;
        } else if (expr.exception_placement == Placement::capacity) {
          std::optional<size_t> pending;
          if (!bind_capacity(*expr.children.back(), binding, pending)) return finish(false);
          if (binding) std::get<PendingFieldWrites>(binding->operands).exception_placement = pending;
        }
      }

      if (!schema || initializer) return finish(true);
      const auto fields = product_initializers(*schema, expr);
      std::set<size_t> supplied;
      for (size_t i = 0; i < fields.size(); ++i) {
        const auto ordinal = fields[i];
        const auto &item = *expr.initializer_items()[i];
        const auto &field = schema->fields[ordinal];
        const bool first = supplied.insert(ordinal).second;
        if (field.direct_text_place()) {
          expect(first || !readonly_field(field), item.at, "a readonly exception field is initialized twice");
          if (!bind_text_field(item, exception_construction_owner, first, binding, ordinal)) return finish(false);
        } else if (!bind_product_field(item, field, ordinal, placement, binding)) return finish(false);
      }
      require_field_coverage(expr, supplied.size() == schema->fields.size(),
                             "seed needs a complete exception payload", binding);
      return finish(true);
    }

    BoundOperand bind_exception_construction(const Expression &expr, std::vector<OperandRecipe> &recipes,
                                             const Type *plain_initializer = nullptr) {
      require_executable_expression(expr);
      const auto before = recipes.size();
      ConstructionBinding binding{recipes};
      auto operation = exception_construction(expr, &binding, plain_initializer);
      return finish_construction(expr, std::move(operation), std::move(binding), before);
    }

    CheckedOperation forward_exception(size_t holder, bool select_tip) const {
      auto operation = abrupt_place();
      operation.place = operation.exception_owner = holder;
      if (select_tip && !catches_.empty()) operation.exception_tip_context = catches_.back().place;
      return operation;
    }

    void require_current_catch_transfer(const ActiveCatch &caught, const Location &at) const {
      require_unmoved_exception(caught.place, at);
      expect(!deferred_binding_limit_ ||
             body_.instance.storage.at(caught.place).binding >= *deferred_binding_limit_,
             at, "a deferred block cannot retain a catch-local exception holder");
      expect(caught.protected_depth == protected_depth_, at,
             "seed cannot transfer a caught exception across an intervening protected body");
    }

    CheckedOperation rethrow_exception(const Expression &expr) {
      if (expr.children.empty()) {
        expect(!catches_.empty(), expr.at, "bare rethrow requires an active catch");
        const auto &caught = catches_.back();
        require_current_catch_transfer(caught, expr.at);
        expect(materialized_exception(body_.instance.storage.at(caught.place).type), expr.at,
               "seed needs a materialized caught exception for rethrow");
        return forward_exception(caught.place, false);
      }
      const auto &operand = *expr.children.front();
      const auto &cause = exception_source(operand);
      if (!exception_cause_completes(cause, operand.at)) return abrupt_place();
      if (cause.exception_owner) {
        const auto caught = std::ranges::find(catches_, *cause.exception_owner, &ActiveCatch::place);
        if (caught != catches_.end()) require_current_catch_transfer(*caught, operand.at);
      }
      auto operation = abrupt_place();
      if (!catches_.empty()) operation.exception_tip_context = catches_.back().place;
      return operation;
    }

    void require_throw_call_cause(const Expression &source) const {
      if (visible_local(source.text) || visible_here_formal(source.text) || family(source.text) ||
          names().native_operations.contains(source.text) || names().intrinsic_operations.contains(source.text)) return;
      const auto selected = names().types.find(source.text);
      if (selected != names().types.end() && selected->second.kind == Type::exception &&
          standard_wrapper(selected->second.identity))
        fail(source.at, declarations().exception_display_name(selected->second.identity, source.text) + " requires a cause");
    }

    CheckedOperation finish_throw_operand(const Expression &source, const CheckedOperation &value) const {
      auto result = abrupt_place();
      if ((source.kind != Kind::call && source.kind != Kind::try_scope) ||
          value.type == Type::never || value.invokes_exception_initializer) return result;
      expect(value.owns_exception_result && value.type.kind == Type::exception, source.at,
             "throw requires an owning exception result");
      if (!catches_.empty()) result.exception_tip_context = catches_.back().place;
      return result;
    }

    bool bounds_error_operand(const Expression &operand) const {
      if (operand.kind != Kind::call || visible_local(operand.text) || visible_here_formal(operand.text))
        return false;
      const auto selected = names().types.find(operand.text);
      return selected != names().types.end() && selected->second.kind == Type::exception &&
          selected->second.identity == exception_id(ExceptionCategory::index_out_of_bounds);
    }

    // A bare bound has no evaluation effects. Establish its peer before
    // defaulting it, without changing the order of the emitted expressions.
    static bool bare_range_integer(const Expression &value) {
      return ungrouped_expression(value).kind == Kind::integer;
    }

    static Type range_coordinate(const Expression &source, const Type &start, const Type &stop) {
      const auto coordinate = widens(start, stop) ? stop : start;
      expect(fixed_integer(brand_backing(coordinate)) && coordinate.kind != Type::opaque_brand &&
                 widens(start, coordinate) && widens(stop, coordinate),
             source.at, "bounded range endpoints require a common integer coordinate type");
      return coordinate;
    }

    Type complete_range_peer(const Expression &source, const Type &peer) {
      const auto &literal = *source.children[bare_range_integer(*source.children[0]) ? 0 : 1];
      if (peer == Type::never) {
        ordinary_operand(literal, OperandUse::ordinary_argument);
        return Type::never;
      }
      expect(fixed_integer(brand_backing(peer)) && peer.kind != Type::opaque_brand, source.at,
             "range endpoint requires an integer coordinate");
      contextual_numeric_operand(literal, peer);
      return peer;
    }

    Type range_bounds(const Expression &source) {
      const auto &left = *source.children[0], &right = *source.children[1];
      if (bare_range_integer(left) != bare_range_integer(right)) {
        const auto &peer = ordinary_operand(bare_range_integer(left) ? right : left, OperandUse::ordinary_argument);
        return complete_range_peer(source, peer.type);
      }
      const auto start = ordinary_operand(left, OperandUse::ordinary_argument).type;
      if (start == Type::never) return Type::never;
      const auto stop = ordinary_operand(right, OperandUse::ordinary_argument).type;
      return stop == Type::never ? Type::never : range_coordinate(source, start, stop);
    }

    CheckedOperation bounded_range(const Expression &source) {
      const auto coordinate = range_bounds(source);
      if (coordinate == Type::never) return abrupt_place();
      CheckedOperation result;
      result.type = extraction_.nominal_layouts_.range_type(coordinate);
      bind_bits_result(result.type, result);
      return result;
    }

    CheckedOperation slice_value(const Expression &source) {
      const auto operands = source.selector_operands();
      std::array<Type, 3> types{Type::void_type, Type::void_type, Type::void_type};
      for (size_t field = 0; field < operands.size(); ++field) {
        if (!operands[field]) continue;
        const auto &operand = ordinary_operand(*operands[field], OperandUse::ordinary_argument);
        if (operand.type == Type::never) return abrupt_place();
        expect(fixed_integer(field == 2 ? operand.type : brand_backing(operand.type)) &&
                   operand.type.kind != Type::opaque_brand, operands[field]->at,
               field == 2 ? "Slice step requires an integer advance" : "Slice endpoint requires an integer coordinate");
        types[field] = operand.type;
      }
      if (operands[0] && operands[1]) {
        const auto coordinate = widens(types[0], types[1]) ? types[1] : types[0];
        expect(widens(types[0], coordinate) && widens(types[1], coordinate), source.at,
               "bounded Slice endpoints require a common integer coordinate type");
        types[0] = coordinate;
        types[1] = coordinate;
      }
      if (operands[2]) record_exception_departure(ExceptionCategory::invalid_slice_step);
      CheckedOperation result;
      result.type = extraction_.nominal_layouts_.slice_type(types);
      result.selector_inclusive = source.text == "..=";
      bind_bits_result(result.type, result);
      return result;
    }

    CheckedOperation throw_bounds_error(const Expression &source) {
      expect(source.children.size() == 2 && !source.has_here_body() &&
          std::ranges::none_of(source.children, [](const auto &argument) {
            return argument->spread || argument->checked_ref_argument || argument->kind == Kind::named_argument;
          }), source.at, "IndexOutOfBoundsError requires an index and a length or bounded range");
      auto result = abrupt_place();
      using Failure = CheckedOperation::BoundsFailure;
      result.bounds_failure = Failure::compact;
      const auto &index = ordinary_operand(*source.children[0], OperandUse::ordinary_argument);
      if (index.type == Type::never) return result;
      const auto &domain = ordinary_operand(*source.children[1], OperandUse::ordinary_argument);
      if (domain.type == Type::never) return result;
      const bool slice = declarations().slice_value(domain.type);
      if (slice || declarations().bounded_range(domain.type)) {
        const auto &fields = declarations().schemas.at(domain.type.identity).fields;
        expect(!slice || (fields[0].type != Type::boolean && fields[1].type != Type::boolean),
               source.children[1]->at, "resolve an open Slice before using it as index bounds");
        takes_value(index, fields[0].type, source.children[0]->at);
        takes_payload(domain, domain.type, source.children[1]->at);
        result.bounds_failure = slice ? Failure::slice : Failure::range;
        extraction_.range_failures_ = true;
      } else {
        takes_value(index, Type::uint64, source.children[0]->at);
        takes_value(domain, Type::uint64, source.children[1]->at);
      }
      record_exception_departure(ExceptionCategory::index_out_of_bounds);
      return result;
    }

    CheckedOperation throw_exception(const Expression &expr) {
      if (expr.annotation) return exception_construction(expr);
      if (!expr.children.empty()) {
        const auto &source = ungrouped_expression(*expr.children.front());
        if (expr.children.size() == 1 && (source.kind == Kind::make_exception || source.kind == Kind::call)) {
          if (bounds_error_operand(source)) return throw_bounds_error(source);
          if (const auto *initializer = plain_throw_initializer(source)) {
            remember(source, exception_construction(source, nullptr, initializer));
            return abrupt_place();
          }
          if (source.kind == Kind::call) require_throw_call_cause(source);
          return finish_throw_operand(source, exception_source(source));
        }
        expect(expr.children.size() == 1 && source.kind == Kind::name, source.at,
               "seed needs a direct named exception holder to throw");
        const auto &value = extract(source);
        expect(value.exception_owner && value.type.kind == Type::exception, source.at,
               "seed needs a named exception holder to throw");
        return forward_exception(*value.exception_owner, true);
      }
      if (catches_.empty()) fail(expr.at, "bare throw requires an active catch");
      const auto &caught = catches_.back();
      require_current_catch_transfer(caught, expr.at);
      return forward_exception(caught.place, false);
    }

    static CheckedOperation read_exception_cause(CheckedOperation::ExceptionRead read,
                                                  CheckedOperation::ExceptionRead::Part part) {
      using Read = CheckedOperation::ExceptionRead;
      read.part = part;
      CheckedOperation op;
      op.type = part == Read::is_null || part == Read::is_present ? Type::boolean : Type::uint64;
      op.exception_read = std::move(read);
      return op;
    }

    static const Expression *null_test_operand(const Expression &expr) {
      if (expr.kind != Kind::binary || !identity_operation(expr.text)) return nullptr;
      const auto bare_null = [](const Expression &operand) {
        const auto &site = ungrouped_expression(operand);
        return site.kind == Kind::null_ref && site.owner_name.empty();
      };
      const bool left = bare_null(*expr.children[0]), right = bare_null(*expr.children[1]);
      if (left != right) return expr.children[left ? 1 : 0].get();
      return nullptr;
    }

    MembershipTarget bind_membership_target(const Expression &expr) {
      const auto &written = *expr.annotation;
      if (written.kind == Type::named && written.parameters.empty()) {
        if (method_ && std::ranges::find(method_->source->type_parameters, written.name, &TypeParameter::name) !=
                       method_->source->type_parameters.end())
          return resolve_annotation(written, expr.at);
        const auto constructor = names().constructors.find(written.name);
        if (constructor != names().constructors.end()) {
          expect(!names().types.contains(written.name), expr.at,
                 "seed needs an unambiguous type or data constructor for 'isa'");
          return constructor->second;
        }
      }
      return resolve_annotation(written, expr.at);
    }

    static CheckedOperation finish_membership(const CheckedProgram &program, const Expression &expr,
                                              const MembershipTarget &target, const CheckedOperation &source) {
      if (source.type == Type::never) return abrupt_bits_result(Type::boolean);
      CheckedOperation op;
      op.type = Type::boolean;
      if (source.type == Type::null_ref) return op;
      const auto &type = source.type;
      if (type.kind == Type::abstract_type && source.regional_storage) {
        const auto *required = std::get_if<Type>(&target);
        expect(required && required->kind == Type::product && program.conforms_to(*required, type),
               expr.at, "the stored abstract type test needs a concrete conformer");
        op.stored_concrete_test = program.schemas.at(required->identity).concrete_discriminator;
        return op;
      }
      expect(!source.mixed_view && (scalar_type(type) || inline_aggregate_type(type) ||
             type.kind == Type::array || text_type(type)), expr.at,
             "seed needs an established operand type for this 'isa' test");
      if (const auto *constructor = std::get_if<VisibleSumConstructor>(&target)) {
        op.sum_constructor = program.sum_constructor(*constructor, type);
        if (!op.sum_constructor)
          fail(expr.at, "membership test cannot match " +
                        sum_constructor_name(program, *constructor, expr.annotation->name) +
                        " on '" + type_name(type) + "'");
      } else {
        const auto &required = std::get<Type>(target);
        expect(type != Type::string || required != Type::c_string, expr.at,
               "seed needs a statically known text type for 'isa CString'");
        op.integer = program.conforms_to(type, required) || widens_text(type, required);
        if (!op.integer && required.kind != Type::abstract_type)
          fail(expr.at, "membership test cannot match " + match_type_name(program, required, *expr.annotation) +
                        " on '" + type_name(type) + "'");
      }
      return op;
    }

    static void require_identity_view(const Expression &input, const CheckedOperation &value) {
      if (value.type == Type::never) return;
      expect(value.view && !value.mixed_view, input.at,
             "reference identity needs a target view");
      if (!value.prepared_reference) single_owner(value, input.at);
    }

    template<typename Read>
    static CheckedOperation identity_pair(const Expression &expr, Read read) {
      CheckedOperation op;
      op.builtin = BuiltinOperation::identity;
      const auto prepare = [&](size_t i) {
        const auto &source = *expr.children[i];
        const auto &operand = read(i);
        require_identity_view(source, operand);
        if (operand.type == Type::never) {
          op.arguments.push_back({ArgumentMode::value, Type::never});
          return false;
        }
        const auto &type = operand.type;
        expect(scalar_type(type) || inline_aggregate_type(type) || type.kind == Type::array || text_type(type) ||
               type == Type::null_ref || (type.kind == Type::abstract_type && operand.regional_storage),
               source.at, "seed needs concrete typed storage or qualified null for this identity comparison");
        op.arguments.push_back({ArgumentMode::borrowed_ptr, operand.type});
        return true;
      };
      if (!prepare(0)) {
        op.argument_sources.emplace(1, expr.children[0].get());
        op.type = Type::never;
      } else {
        op.type = prepare(1) ? Type::boolean : Type::never;
        if (op.type != Type::never && (op.arguments[0].type.kind == Type::abstract_type ||
                                     op.arguments[1].type.kind == Type::abstract_type))
          expect(op.arguments[0].type == op.arguments[1].type, expr.at,
                 "stored abstract identity needs matching abstract types");
      }
      if (op.type == Type::never) bind_bits_result(Type::boolean, op);
      return op;
    }

    static CheckedOperation null_test_result(const Expression &expr, const Expression &input,
                                             const CheckedOperation &selected) {
      using Read = CheckedOperation::ExceptionRead;
      if (selected.exception_read && selected.exception_read->part == Read::view)
        return read_exception_cause(*selected.exception_read, expr.text == "is" ? Read::is_null : Read::is_present);
      require_identity_view(input, selected);
      CheckedOperation op;
      const bool abrupt = selected.type == Type::never;
      op.type = abrupt ? Type::never : Type::boolean;
      if (abrupt) bind_bits_result(Type::boolean, op);
      op.builtin = BuiltinOperation::null_test;
      op.argument_sources.emplace(1, &input);
      op.arguments.push_back({abrupt ? ArgumentMode::value : ArgumentMode::borrowed_ptr, selected.type});
      return op;
    }

    CheckedOperation bind_reference_identity(const Expression &expr) {
      if (const auto *input = null_test_operand(expr)) return null_test_result(expr, *input, extract(*input));
      return identity_pair(expr, [&](size_t i) -> const CheckedOperation & { return operand(expr, i); });
    }

    size_t exception_backing_key(size_t origin) const {
      return body_.instance.storage.at(origin).binding + 1;
    }

    size_t exception_storage_owner(size_t holder) {
      holder = exception_holders_.at(holder);
      const auto owner = exception_backing_key(holder);
      body_.instance.frame.exception_backings.try_emplace(owner, holder);
      return owner;
    }

    CheckedOperation exception_field(const Expression &expr, const CheckedOperation &base) {
      const auto &input = *expr.children.front();
      const bool loan = !base.exception_owner && materialized_exception(base.type) &&
                        base.view && base.owners.size() == 1;
      expect(ungrouped_expression(input).kind == Kind::name && (base.exception_owner || loan),
             expr.at, "seed needs a named exception holder or concrete loan for inspection");
      using Read = CheckedOperation::ExceptionRead;
      const auto origin = base.exception_owner ? Read::Origin{*base.exception_owner} : Read::Origin{&input};
      if (expr.text == "cause" || expr.text == "tip") {
        const bool tip = expr.text == "tip";
        expect(!tip || (base.exception_owner &&
                        std::ranges::find(catches_, *base.exception_owner, &ActiveCatch::place) != catches_.end()),
               expr.at, "the exception tip belongs to a catch binding");
        CheckedOperation op;
        op.type = declarations().exception_type(0);
        op.view = op.read_only = true;
        if (!tip) op.targets.insert(null_target);
        op.exception_read = Read{origin, tip ? nullptr : &expr, Read::view, tip};
        return op;
      }
      const auto *schema = nominal_exception(base.type)
          ? &exception_payload_schema(declarations(), base.type, expr.at) : nullptr;
      if ((expr.text == "category" || expr.text == "site") &&
          (!schema || std::ranges::none_of(schema->fields, [&](const auto &field) { return field.source->name == expr.text; })))
        return read_exception_cause(Read{origin, nullptr, Read::view},
                                    expr.text == "category" ? Read::category : Read::site);
      expect(schema, expr.at, "seed needs a nominal payload or a direct exception projection");
      const auto index = product_field(*schema, expr);
      CheckedOperation op;
      const auto &member = schema->fields[index];
      op.type = member.type;
      op.operand_type = base.type;
      op.product_field = index;
      op.exception_owner = base.exception_owner;
      op.regional_storage = member.direct_text_place();
      op.read_only = base.read_only || (member.stores_target() ? member.readonly_target() : readonly_field(member));
      op.view = op.indexed_target = true;
      op.fixed_binding = base.read_only || member.source->fixed_binding;
      op.nullable_view = member.storage == PlaceKind::pointer;
      if (op.nullable_view) op.targets.insert(null_target);
      if (base.exception_owner) op.owners.insert(exception_storage_owner(*base.exception_owner));
      else op.owners = base.owners;
      return op;
    }

    const CheckedOperation &exception_source(const Expression &expr) {
      const auto &source = ungrouped_expression(expr);
      require_executable_expression(source);
      if (source.kind == Kind::call) return remember(source, call(source, CallSite::exception_source).value());
      if (source.kind == Kind::make_exception) return remember(source, exception_construction(source));
      expect(source.kind == Kind::name, source.at, "seed needs a direct exception holder or factory");
      return extract(source);
    }

    static void check_exception_source(const CheckedProgram &program, const Expression &expr,
                                       const CheckedOperation &source, const Type &type, bool read_only) {
      expect(type.kind == Type::exception && (source.type == Type::never ||
             ((source.owns_exception_result || source.exception_owner) &&
              program.covers_exception_type(source.type, type) && (read_only || !source.read_only))),
             expr.at, "seed needs an owning exception with coverage for the destination's type and access");
    }

    void check_exception_source(const Expression &expr, const CheckedOperation &source,
                                 const Type &type, bool read_only) const {
      check_exception_source(declarations(), expr, source, type, read_only);
    }

    static void bind_consuming_exception(const CheckedProgram &program, const Expression &expr,
                                         const CheckedOperation &source, const Type &type, bool read_only,
                                         OrdinaryLoans &loans) {
      check_exception_source(program, expr, source, type, read_only);
      if (source.exception_owner)
        expect(loans.consumed_holders.insert(*source.exception_owner).second, expr.at,
               "one call cannot consume the same exception holder twice");
    }

    static void bind_consuming_region(const Expression &expr, const CheckedOperation &source,
                                      const Type &type, bool read_only, OrdinaryLoans &loans) {
      require_region_result(expr, source, type, read_only);
      expect(!source.view, expr.at, "seed needs an owning region argument");
      if (source.region_holder)
        expect(loans.consumed_holders.insert(*source.region_holder).second, expr.at,
               "one call cannot consume the same region holder twice");
    }

    void prepare_exception_source(const Expression &expr, const Type &type, bool read_only) {
      check_exception_source(expr, exception_source(expr), type, read_only);
    }

    CheckedOperation finish_exception_binding(const Expression &expr, const CheckedOperation &source) {
      expect(!in_iteration() && !deferred_binding_limit_ && !supplied_body(), expr.at,
             "seed needs a non-repeated owning exception declaration in the callable scope");
      const auto type = resolve_annotation(*expr.annotation, expr.at);
      check_exception_source(*expr.children.front(), source, type, expr.read_only);
      if (source.type == Type::never) return abrupt_place();

      CheckedOperation op;
      const auto local = declare(expr.at, expr.text, type, true, expr.read_only, true, 0);
      op.operand_type = type;
      op.place = local.place;
      const auto place = *op.place;
      const auto origin = source.exception_owner ? exception_holders_.at(*source.exception_owner) : place;
      exception_holders_.emplace(place, origin);
      if (source.exception_owner) scopes_.back().moved_exceptions.insert(*source.exception_owner);
      return op;
    }

    CheckedOperation bind_exception(const Expression &expr) {
      return finish_exception_binding(expr, exception_source(*expr.children.front()));
    }

    std::optional<OwningOperandUse> owning_operand_use(const Expression &expr) const {
      if (expr.children.size() != 1) return {};
      if (expr.kind == Kind::effect && !expr.definition) {
        const auto selected = names().symbols.find(expr.text);
        if (selected != names().symbols.end() && declarations().symbols.at(selected->second).region_resource()) {
          const auto id = selected_symbol(expr);
          require_region_installation(expr, id);
          return OwningOperandUse{&expr, nullptr, {}, id};
        }
      }
      const auto &operand = ungrouped_expression(*expr.children.front());
      if (expr.kind == Kind::raise && bounds_error_operand(operand)) return {};
      const auto kind = operand.kind;
      const bool region = kind == Kind::make_region;
      const bool protected_result = kind == Kind::try_scope;
      const bool exception_source = protected_result || kind == Kind::call || kind == Kind::make_exception;
      const bool region_source = protected_result || kind == Kind::call || kind == Kind::name || region;
      if (region_source && expr.kind == Kind::region_binding)
        return OwningOperandUse{&expr};
      if (exception_source && (expr.kind == Kind::exception_binding || expr.kind == Kind::raise))
        return OwningOperandUse{&expr};
      if (expr.kind == Kind::return_tail && supplied_group()) return {};

      const auto matches = [&](const ResultContract &result) {
        return (result.owns_region() && region_source) || (result.owns_exception() && exception_source);
      };
      if (supplied_group() && (expr.kind == Kind::return_value || expr.kind == Kind::break_value)) {
        const auto &outline = *body_.outline;
        const bool returns = expr.kind == Kind::return_value;
        const auto &result = returns ? extraction_.bodies_.at(outline.supplier).instance.result : outline.here->break_result;
        if (matches(result))
          return OwningOperandUse{&expr, &result, returns ? HereExit::return_supplier : HereExit::break_call};
        return {};
      }
      if (expr.kind == Kind::return_value || expr.kind == Kind::return_tail ||
          (supplied_group() && expr.kind == Kind::continue_value)) {
        const auto &result = result_contract();
        if (matches(result)) return OwningOperandUse{&expr, &result};
      }
      return {};
    }

    CheckedOperation finish_owning_operand_use(const OwningOperandUse &use, const CheckedOperation &source) {
      const auto &expr = *use.site;
      if (use.region_symbol) return finish_region_installation(expr, *use.region_symbol, source);
      if (expr.kind == Kind::raise)
        return finish_throw_operand(ungrouped_expression(*expr.children.front()), source);
      if (expr.kind == Kind::region_binding) return finish_region_binding(expr, source);
      if (!use.result) return finish_exception_binding(expr, source);
      if (source.type == Type::never) return abrupt_place();
      if (use.result->owns_region())
        require_region_result(*expr.children.front(), source, *use.result->type, use.result->read_only);
      else
        check_exception_source(*expr.children.front(), source, *use.result->type, use.result->read_only);
      auto operation = value_return(*use.result->type);
      operation.owns_exception_result = use.result->owns_exception();
      operation.here_exit = use.here_exit;
      return operation;
    }

    std::optional<BoundOperand> bind_protected_owner(const Expression &expr, std::vector<OperandRecipe> &recipes,
                                                      NamedArmResult named_result, const Type *schema) {
      if (expr.kind == Kind::grouped) {
        const auto input = bind_protected_owner(*expr.children.front(), recipes, named_result, schema);
        if (!input) return {};
        require_executable_expression(expr);
        return finish_scalar_node(expr, recipes, {{*input}, 1});
      }
      if (expr.kind == Kind::make_region)
        return bind_construction(expr, AggregateTarget::object, recipes, {}, schema);
      if (expr.kind == Kind::make_exception)
        return bind_exception_operand(expr, recipes);
      if (expr.kind == Kind::name && named_result == NamedArmResult::region) {
        if (auto value = named_region_source(expr)) {
          require_executable_expression(expr);
          return &remember(expr, std::move(*value));
        }
        return {};
      }
      if (expr.kind == Kind::name && named_result == NamedArmResult::exception) {
        const auto *local = std::get_if<Local>(find(expr.text));
        if (!local || !local->place || !exception_holders_.contains(*local->place)) return {};
        require_executable_expression(expr);
        auto value = name(expr);
        value.view = false;
        value.owns_exception_result = true;
        return &remember(expr, std::move(value));
      }
      if (expr.kind != Kind::call || visible_local(expr.text) || visible_here_formal(expr.text) ||
          names().native_operations.contains(expr.text)) return {};
      const auto *selected = family(expr.text);
      if (!selected || selected->methods.size() != 1) return {};
      const auto &result = extraction_.declarations_.method(selected->methods.front()).result;
      if (!result.owns_region() && !result.owns_exception()) return {};
      require_executable_expression(expr);
      const auto site = result.owns_region() ? CallSite::region_binding : CallSite::exception_source;
      if (auto pending = method_operand_call(expr, site))
        return bind_operand_call(expr, recipes, std::move(*pending));
      return &remember(expr, call(expr, site).value());
    }

    CheckedOperation assert_enum(const Expression &expr, const Type &type) {
      const auto &written = *expr.children.front();
      const auto &name = expr.annotation->name;
      if (written.kind == Kind::name && !visible_local(written.text) && !visible_here_formal(written.text) &&
          !names().binds_other_than_enum_member(written.text) &&
          !names().enum_members.contains(written.text)) {
        if (const auto member = enum_member(declarations(), type, written.text))
          return checked_enum_literal(declarations(), *member);
        fail(written.at, "unknown member '" + written.text + "' of enum " +
             enum_display_name(declarations(), type, name));
      }
      const auto &literal = ungrouped_expression(written);
      if (literal.kind == Kind::integer) {
        const auto &domain = declarations().enums.at(type.identity);
        const auto numeral = integer_numeral(literal.text);
        const auto code = numeral ? integer_literal_bits(*numeral, domain.backing) : std::nullopt;
        return checked_enum_literal(declarations(), enum_literal_from_code(declarations(), type, code, literal.at, name));
      }
      const auto &source = operand(expr, 0);
      if (enum_integer(source.type)) {
        const auto &value = body_.instance.operations.at(&literal);
        if (value.scalar_literal)
          return checked_enum_literal(declarations(),
              enum_literal_from_code(declarations(), type,
                  exact_enum_integer(value.integer, source.type, Type{type.scalar_backing}), written.at, name));
        CheckedOperation op;
        op.type = type;
        op.enum_decode = true;
        return op;
      }
      if (source.type != type && source.type != Type::never)
        fail(expr.at, "type assertion cannot match enum " + enum_display_name(declarations(), type, name));
      auto op = source;
      if (op.type == Type::never && op.independent_bits_result) bind_bits_result(type, op);
      op.enum_assertion = true;
      op.enum_literal = op.enum_decode = false;
      return op;
    }

    bool known_raw_extent(const Expression &expr) const {
      const auto &operand = ungrouped_expression(expr);
      if (operand.kind == Kind::name) {
        const auto *local = std::get_if<Local>(find(operand.text));
        return local && body_.instance.bindings.at(local->binding).type.kind == Type::raw_extent;
      }
      if (operand.kind == Kind::field) {
        const auto &receiver = ungrouped_expression(*operand.children.front());
        if ((operand.text == "prefix" || operand.text == "leftover") && known_raw_extent(receiver))
          return true;
        if (receiver.kind != Kind::name) return false;
        const auto *local = std::get_if<Local>(find(receiver.text));
        if (!local) return false;
        const auto &type = body_.instance.bindings.at(local->binding).type;
        const auto &record = type.kind == Type::region && type.target ? *type.target : type;
        if (record.kind != Type::product) return false;
        const auto &schema = declarations().schemas.at(record.identity);
        return schema.fields.at(product_field(schema, operand)).type.kind == Type::raw_extent;
      }
      return operand.kind == Kind::typed_expression && (operand.declaration_kind == "raw ptr" ||
          ((operand.declaration_kind.empty() || operand.children.size() == 2) &&
           known_raw_extent(*operand.children.front())));
    }

    bool selected_regional_inline_array(const Expression &written, const CheckedOperation &source) const {
      // Whole reference arrays are only admitted with inline, region-owned backing.
      if (reference_array(declarations(), source.type) && source.owners.size() == 1 &&
          owner_placement(*source.owners.begin()) == OwnerPlacement::region)
        return true;
      const auto &selection = ungrouped_expression(written);
      if (selection.kind == Kind::make_object) {
        const auto construction = body_.instance.operations.find(&selection);
        if (construction == body_.instance.operations.end()) return false;
        const auto &allocation = construction->second;
        return allocation.extent_allocator && allocation.owners.size() == 1 &&
            owner_placement(*allocation.owners.begin()) == OwnerPlacement::region;
      }
      if (selection.kind == Kind::field && source.regional_storage && source.product_field &&
          source.operand_type.kind == Type::product && source.owners.size() == 1 &&
          owner_placement(*source.owners.begin()) == OwnerPlacement::region) {
        const auto &field = declarations().schemas.at(source.operand_type.identity).fields.at(*source.product_field);
        return field.storage == PlaceKind::reference;
      }
      // A formal or a mutable binding has no established inline backing here.
      return selection.kind == Kind::name && source.binding &&
          body_.instance.bindings.at(*source.binding).regional_inline_array;
    }

    CheckedOperation erase_extent(const Expression &expr) {
      expect(resolve_annotation(*expr.annotation, expr.at) == Type::void_type, expr.at,
             "a bounded erasure must select raw ptr void");
      const auto &written = *expr.children.front();
      const auto &source = extract(written, false, false, OperandUse::array_view);
      CheckedOperation op;
      op.builtin = BuiltinOperation::erase_extent;
      if (source.type == Type::never) return abrupt_place(std::move(op));
      if (source.type.kind == Type::raw_extent) {
        expect(source.view && !erased_raw_extent(source.type),
               expr.at, "seed needs an exact raw target for bounded erasure");
      } else if (source.type.kind == Type::array) {
        expect(source.view && source.readiness != PayloadReadiness::raw_slot &&
               selected_regional_inline_array(written, source), expr.at,
               "seed bounded array erasure requires an established inline regional backing");
      } else {
        expect(source.view && (declarations().bits_payload(source.type) || inline_aggregate_type(source.type)),
               expr.at, "seed bounded erasure requires a selected fixed-layout place");
      }
      const auto owner = single_owner(source, expr.at);
      expect(owner == named_owner(expr.owner_name, expr.at), expr.at,
             "bounded erasure must preserve the selected place's actual owner");
      expect(owner_placement(owner) == OwnerPlacement::region, expr.at,
             "seed bounded erasure requires an actual region");
      op.type = raw_extent_type();
      op.operand_type = source.type;
      op.owners.insert(owner);
      op.view = true;
      op.nullable_view = source.nullable_view;
      op.read_only = source.read_only || expr.read_only;
      if (source.targets.contains(null_target)) op.targets.insert(null_target);
      return op;
    }

    CheckedOperation fit_extent(const Expression &expr) {
      CheckedOperation op;
      op.builtin = BuiltinOperation::fit_extent;
      const auto &source = operand(expr, 0);
      if (source.type == Type::never) return abrupt_place(std::move(op));
      expect(source.type.kind == Type::raw_extent && *source.type.target == Type::void_type,
             expr.at, "fit requires an erased bounded extent");
      const auto owner = single_owner(source, expr.at);
      expect(owner_placement(owner) == OwnerPlacement::region, expr.at,
             "seed needs an erased extent in its actual region");
      const auto &written = expr.annotation->target ? *expr.annotation->target : *expr.annotation;
      const auto type = resolve_annotation(written, expr.at);
      const bool shaped = expr.children.size() == 2;
      expect(shaped ? type.kind == Type::array && (declarations().arrays.at(type.identity).storage != PlaceKind::value ||
                      declarations().bits_payload(declarations().arrays.at(type.identity).element))
                    : scalar_type(type) || inline_aggregate_type(type),
             expr.at, shaped ? "seed needs the completed array layout for a shaped fit"
                             : "seed needs a completed target layout for a fixed-layout fit");
      op.type = raw_extent_type(type);
      op.operand_type = type;
      op.owners.insert(owner);
      op.view = op.nullable_view = true;
      op.read_only = source.read_only;
      op.targets.insert(null_target);
      if (shaped) {
        const auto count = bind_array_operand(*expr.children[1], Type::uint64, true, nullptr);
        if (std::get<OperandCompletion>(count) == OperandCompletion::abrupt) return abrupt_place(std::move(op));
      }
      return op;
    }

    CheckedOperation typed_expression(const Expression &expr) {
      if (expr.declaration_kind == "raw ptr") return erase_extent(expr);
      if (expr.declaration_kind == "ptr")
        implementation_gap(expr.at, "nullable readiness assertions in reached seed bodies");
      if ((expr.declaration_kind.empty() || expr.children.size() == 2) &&
          known_raw_extent(*expr.children.front())) return fit_extent(expr);
      if (expr.children.size() == 2) {
        expect(expr.annotation->target && expr.children[1]->kind == Kind::name, expr.at,
               "a shaped array fit requires a bounded raw ptr void operand");
      }
      auto type = resolve_annotation(*expr.annotation, expr.at);
      type.element_mode = ElementMode::unspecified;
      if (expr.declaration_kind == "ref") {
        const auto &input = *expr.children.front();
        const auto &source = extract(input, false, false, OperandUse::raw_slot);
        if (source.type == Type::never) return abrupt_place();
        expect(source.readiness == PayloadReadiness::raw_slot && source.type == type && source.view,
               expr.at, "seed needs a same-type ref assertion of a selected raw place");
        const auto owner = single_owner(source, expr.at);
        if (!expr.owner_name.empty())
          expect(owner == named_owner(expr.owner_name, expr.at), expr.at,
                 "a raw element readiness assertion must preserve its actual owner");
        expect(expr.read_only || !source.read_only, expr.at,
               "a readonly raw element requires a readonly ref assertion");
        auto result = operand_result(source);
        result.readiness = PayloadReadiness::ready;
        result.read_only = expr.read_only;
        result.builtin = BuiltinOperation::raw_ref_assertion;
        return result;
      }
      if (type.kind == Type::enumeration) return assert_enum(expr, type);
      if (type == Type::rune) {
        const auto &input = ungrouped_expression(*expr.children.front());
        uint32_t codepoint = 0;
        const auto width = input.kind == Kind::string_literal
            ? cod_utf8_decode(reinterpret_cast<const uint8_t *>(input.text.data()), input.text.size(), &codepoint)
            : 0;
        expect(width && width == input.text.size(), input.at, "a Rune literal requires exactly one Unicode scalar");
        CheckedOperation result;
        result.type = Type::rune;
        result.integer = codepoint;
        result.scalar_literal = true;
        return result;
      }
      if (numeric_literal_type(type) || branded(type)) {
        const auto &input = ungrouped_expression(*expr.children.front());
        if (numeric_literal_type(type) && (input.kind == Kind::integer || input.kind == Kind::real))
          return numeric_literal(input, type);
        const auto &source = operand(expr, 0);
        if (source.type == Type::never) return abrupt_place();
        if (!explicit_scalar_conversion(source.type, type)) {
          auto destination = "'" + type_name(type) + "'";
          if (branded(type) && expr.annotation->name != type.name) {
            const auto &definition = *declarations().brand_definitions.at(type.identity);
            destination = "'" + expr.annotation->name + "' (canonical " + definition.at.filename() + "::" + type.name + ")";
          }
          fail(expr.at, "no explicit scalar conversion from '" + type_name(source.type) + "' to " + destination);
        }
        CheckedOperation op;
        op.type = type;
        op.operand_type = source.type;
        op.numeric_conversion = true;
        return op;
      }
      if (type == Type::void_type) {
        const auto &value = ungrouped_expression(*expr.children.front());
        if (implicit_scope_call(value)) call_full_scope(value);
        else if (value.kind == Kind::call) {
          require_executable_expression(value);
          remember(value, call(value, CallSite::discarded).value());
        } else if (value.kind == Kind::make_exception) exception_source(value);
        else extract(*expr.children.front(), false, false, OperandUse::discarded);
        return {};
      }
      expect(type == Type::c_string, expr.at,
             "seed supports numeric, enum, void and CString result assertions");
      return finish_c_string_assertion(expr, operand(expr, 0));
    }

    static CheckedOperation finish_c_string_assertion(const Expression &expr, const CheckedOperation &text) {
      auto op = operand_result(text);
      if (op.type == Type::never) return op;
      expect(text_type(op.type) && op.view && op.read_only && op.owners.size() == 1,
             expr.at, "seed needs a readonly String loan for a CString assertion");
      const auto &source = ungrouped_expression(*expr.children.front());
      if (source.kind == Kind::string_literal && !c_string_literal(source))
        fail(source.at, "a CString literal cannot contain NUL");
      op.check_c_string = op.type == Type::string && source.kind != Kind::string_literal;
      op.type = Type::c_string;
      return op;
    }

    static CheckedOperation array_size(const CheckedProgram &program, const Expression &expr,
                                       const CheckedOperation &array) {
      if (array.type != Type::never)
        expect(array.view && array.type.kind == Type::array, expr.at, "array size requires a live array view");
      CheckedOperation op;
      op.type = array.type == Type::never ? Type::never : program.arrays.at(array.type.identity).index;
      op.builtin = BuiltinOperation::array_length;
      return op;
    }

    static CheckedOperation stored_field(const CheckedProgram &program, const OwnerFacts &facts,
                                         const Expression &expr, const CheckedOperation &base) {
      if (base.type == Type::never) return abrupt_place();
      if (base.type.kind == Type::array && expr.text == "size") return array_size(program, expr, base);
      if (base.readiness == PayloadReadiness::raw_slot && base.type.kind != Type::product)
        implementation_gap(expr.at, "field selection from a raw non-product place");
      const auto placement = [&](size_t owner) { return facts.owner_placement(owner); };
      const bool slice = program.slice_value(base.type);
      if (slice || program.bounded_range(base.type)) {
        const auto &schema = program.schemas.at(base.type.identity);
        const auto index = product_field(schema, expr);
        const auto &field_type = schema.fields[index].type;
        if (slice && index < 3 && field_type == Type::boolean)
          implementation_gap(expr.at, "selector fieldless alternatives are outside the seed profile");
        if (base.view) {
          auto op = product_field_operand(program, expr, base, placement);
          op.selector_field = true;
          return op;
        }
        CheckedOperation op;
        op.type = field_type;
        op.operand_type = base.type;
        op.product_field = index;
        op.read_only = true;
        op.selector_field = true;
        op.independent_bits_result = true;
        return op;
      }
      if (base.type.kind == Type::sum) return sum_field_operand(program, expr, base, placement);
      return product_field_operand(program, expr, base, placement);
    }

    std::optional<CheckedOperation> instance_root(const Expression &expr) const {
      const auto &base = *expr.children.front();
      const auto &region_use = ungrouped_expression(base);
      if (region_use.kind == Kind::name) {
        if (const auto *region = constructing_region(region_use.text)) {
          CheckedOperation borrower;
          borrower.type = owned_region_type(region->schema);
          borrower.type.owned = false;
          borrower.view = true;
          borrower.place = region->slot;
          borrower.owners.insert(region->owner);
          auto root = stored_field(declarations(), extraction_.owner_facts(body_), expr, borrower);
          require_ready_root(region->owner, *root.product_field, expr.at);
          return root;
        }
      }
      if (!method_ || !method_->structural_owner) return {};
      const auto &owner = *method_->structural_owner;
      if (base.kind != Kind::name || base.text != owners().at(owner.role).name) return {};
      const auto &root = required_instance_root(owner.schema, expr.at);
      if (root.type.kind == Type::abstract_type)
        implementation_gap(expr.at, "an abstract root selection through a structural owner formal");
      if (expr.text != root.source->name) fail(expr.at, "unknown structural owner root '" + expr.text + "'");
      if (!owner.receiver) implementation_gap(expr.at, "structural owner root without a unique receiving instance");
      expect(owner_placement(input_owner(owner.role)) == OwnerPlacement::region, expr.at,
             "seed needs the regional placement of the receiving instance");
      CheckedOperation op;
      op.type = root.type;
      op.operand_type = method_->parameters.at(*owner.receiver);
      op.owners.insert(input_owner(owner.role));
      op.selected_root = CheckedOperation::InstanceRoot{*owner.receiver};
      op.view = op.indexed_target = op.fixed_binding = true;
      const auto &schema = declarations().schemas.at(op.operand_type.identity);
      op.read_only = root.readonly_target() || method_->input_parameters()[*owner.receiver].read_only ||
          (schema.placement_root_field && schema.fields[*schema.placement_root_field].readonly_target());
      return op;
    }

    CheckedOperation raw_layout(const Expression &expr, const CheckedOperation &source, BuiltinOperation operation) const {
      const auto &target = *source.type.target;
      const auto owner = single_owner(source, expr.at);
      const auto placement = owner_placement(owner);
      const bool array = target.kind == Type::array;
      expect(array || scalar_type(target) || target.kind == Type::product || target.kind == Type::sum,
             expr.at, "a layout query requires a concrete raw target type");
      expect(operation == BuiltinOperation::layout_alignment ||
             array == (operation == BuiltinOperation::layout_array_bytes), expr.at,
             array ? "an array layout size requires an explicit element count"
                   : "a fixed-layout target takes no element count");
      if (array) {
        const auto &shape = declarations().arrays.at(target.identity);
        expect(shape.storage == PlaceKind::value ? declarations().bits_payload(shape.element)
                                                  : placement == OwnerPlacement::region,
               expr.at, "seed needs the represented element layout for a shaped raw query");
      }
      if (target.kind == Type::product || target.kind == Type::sum)
        expect(placement == OwnerPlacement::region, expr.at,
               "seed raw aggregate layout queries require an actual regional placement");
      CheckedOperation op;
      op.type = Type::uint64;
      op.operand_type = target;
      op.builtin = operation;
      op.regional_storage = placement == OwnerPlacement::region;
      return op;
    }

    size_t view_component(const Type &type, const Expression &expr) const {
      const auto &fields = declarations().views.at(type.identity).components;
      const auto selected = std::ranges::find_if(fields, [&](const CheckedView::Component &field) {
        return field.source->name == expr.text;
      });
      if (selected == fields.end()) fail(expr.at, "unknown lexical record component '" + expr.text + "'");
      return static_cast<size_t>(selected - fields.begin());
    }

    void prepare_view_return(const Expression &source, const Type &type) {
      if (source.kind != Kind::labelled_result) {
        const auto &value = extract(source);
        expect(value.type == Type::never || (value.fresh_view && same_view_type(value.type, type) &&
               std::ranges::equal(type.owners, value.view_owners, {}, input_owner, std::identity{})),
               source.at, "return needs a freshly delivered lexical record with the declared owners");
        return;
      }
      const auto &fields = declarations().views.at(type.identity).components;
      std::set<size_t> initialized;
      CheckedOperation delivery;
      delivery.type = type;
      for (const auto &item : source.children) {
        const auto ordinal = view_component(type, *item);
        if (!initialized.insert(ordinal).second)
          fail(item->at, "repeated lexical record component '" + item->text + "'");
        const auto &field = fields.at(ordinal);
        const auto &input = *item->children.front();
        const auto &component_type = declarations().view_component_type(type, ordinal);
        const auto *numeral = field.owner ? nullptr : contextual_numeric_operand(input, component_type);
        const auto &value = numeral ? *numeral : extract(input);
        delivery.view_initializers.push_back(ordinal);
        if (value.type == Type::never) {
          delivery.type = Type::never;
          break;
        }
        CheckedOperation component;
        component.type = component_type;
        if (field.owner) {
          const auto owner = input_owner(type.owners.at(*field.owner));
          if (component_type.kind == Type::product &&
              (!value.read_only || !value.place || ungrouped_expression(input).kind != Kind::name ||
               std::ranges::none_of(body_.instance.frame.inputs, [&](const CheckedInput &formal) {
                 return formal.place == *value.place && formal.mode == ArgumentMode::borrowed_ref && !formal.binding_slot;
               })))
            implementation_gap(input.at, "view product component requires a whole readonly input");
          expect(value.view && !value.targets.contains(null_target) &&
                 admits_reference(value, component_type, owner, false, true, input.at),
                 input.at, "lexical record component requires a present loan in its declared owner");
        } else takes_complete_value(input, value, component_type);
        remember(*item, std::move(component));
      }
      expect(delivery.type == Type::never || initialized.size() == fields.size(),
             source.at, "missing lexical record component");
      remember(source, std::move(delivery));
    }

    CheckedOperation field(const Expression &expr, const CheckedOperation &base) {
      if (base.type.kind == Type::lexical_record) {
        expect(base.view, expr.at, "lexical record projection needs a live record");
        const auto index = view_component(base.type, expr);
        const auto &component = declarations().views.at(base.type.identity).components.at(index);
        CheckedOperation op;
        op.type = declarations().view_component_type(base.type, index);
        op.operand_type = base.type;
        op.view_component = index;
        op.view = true;
        op.read_only = base.read_only || component.source->read_only ||
            (!component.owner && component.source->fixed_binding);
        op.fixed_binding = component.source->fixed_binding;
        op.owners = component.owner ? std::set{base.view_owners.at(*component.owner)} : base.owners;
        return op;
      }
      if (base.type.kind == Type::raw_extent) {
        if (expr.text == "layout_nbytes" || expr.text == "layout_alignment")
          return raw_layout(expr, base, expr.text == "layout_nbytes" ? BuiltinOperation::layout_bytes
                                                                    : BuiltinOperation::layout_alignment);
        expect(base.view && !base.targets.contains(null_target), expr.at,
               "extent geometry requires a selected present range");
        CheckedOperation op;
        if (expr.text == "size") {
          expect(base.type.target->kind == Type::array, expr.at, "array size requires a typed fitted extent");
          op.type = declarations().arrays.at(base.type.target->identity).index;
          op.builtin = BuiltinOperation::extent_size;
        } else if (expr.text == "nbytes" || expr.text == "alignment") {
          op.type = Type::uint64;
          op.builtin = expr.text == "nbytes" ? BuiltinOperation::extent_bytes : BuiltinOperation::extent_alignment;
        } else {
          expect(expr.text == "prefix" || expr.text == "leftover", expr.at, "unknown bounded extent member");
          op = operand_result(base);
          op.type = raw_extent_type();
          op.builtin = expr.text == "prefix" ? BuiltinOperation::extent_prefix : BuiltinOperation::extent_leftover;
        }
        return op;
      }
      using Read = CheckedOperation::ExceptionRead;
      if (base.exception_read && base.exception_read->part == Read::view) {
        if (expr.text == "cause") {
          auto op = operand_result(base);
          op.exception_read->last_link = &expr;
          op.targets.insert(null_target);
          return op;
        }
        expect(expr.text == "category" || expr.text == "site", expr.at,
               "seed needs direct category or creation site inspection of the cause");
        return read_exception_cause(*base.exception_read, expr.text == "category" ? Read::category : Read::site);
      }
      if (base.type.kind == Type::exception) return exception_field(expr, base);
      return stored_field(declarations(), extraction_.owner_facts(body_), expr, base);
    }

    template<typename Placement>
    static CheckedOperation sum_field_operand(const CheckedProgram &program, const Expression &expr,
                                              const CheckedOperation &base, Placement placement_of) {
      expect(base.view, expr.at, "seed needs a borrowed sum for field selection");
      const auto &sum = program.sums.at(base.type.identity);
      CheckedOperation op;
      if (sum.placement_sensitive()) {
        const auto placement = placement_of(single_owner(base, expr.at));
        expect(placement.has_value(), expr.at, "seed needs an established placement for this sum field");
        op.regional_storage = *placement == OwnerPlacement::region;
      }
      for (size_t alternative = 0; alternative < sum.alternatives.size(); ++alternative) {
        const auto &fields = sum.alternatives[alternative].fields;
        const auto field = std::ranges::find_if(fields, [&](const auto &member) {
          return member.source->name == expr.text;
        });
        if (field == fields.end()) continue;
        expect(!op.sum_constructor, expr.at, "seed needs a field name declared in one sum alternative");
        op.sum_constructor = SumConstructor{base.type.identity, alternative};
        op.product_field = field - fields.begin();
      }
      if (!op.sum_constructor) fail(expr.at, "unknown field '" + expr.text + "' of '" + base.type.name + "'");
      const auto &member = sum.alternatives.at(op.sum_constructor->alternative).fields.at(*op.product_field);
      op.type = member.type;
      op.operand_type = base.type;
      op.view = op.indexed_target = true;
      op.read_only = base.read_only || (member.stores_target() ? member.readonly_target() : readonly_field(member));
      op.fixed_binding = base.read_only ||
          (member.storage == PlaceKind::value ? readonly_field(member) : member.source->fixed_binding);
      op.owners = base.owners;
      if (!sum.placement_sensitive() && base.prepared_reference) op.prepared_reference = CheckedOperation::ProjectReference{};
      op.nullable_view = member.storage == PlaceKind::pointer;
      if (op.nullable_view) op.targets.insert(null_target);
      return op;
    }

    template<typename Placement>
    static CheckedOperation product_field_operand(const CheckedProgram &program, const Expression &expr,
                                                   const CheckedOperation &base, Placement placement_of) {
      const bool region_root = base.type.kind == Type::region && base.type.target &&
          (base.type.owned ? base.place.has_value() : base.view);
      expect(region_root || (base.type.kind == Type::product && base.view),
             expr.at, "seed needs a field of a product or typed region");
      const auto &type = region_root ? *base.type.target : base.type;
      const auto &schema = program.schemas.at(type.identity);
      const auto index = product_field(schema, expr);
      const auto &member = schema.fields[index];
      if (base.readiness == PayloadReadiness::raw_slot && member.stores_target())
        implementation_gap(expr.at, "following a stored reference in a raw record requires slot readiness");
      CheckedOperation op;
      op.type = member.type;
      op.operand_type = type;
      op.product_field = index;
      if (region_root) {
        expect(!member.direct_text_place(), expr.at, "seed needs a lexical direct String field");
        op.region_holder = base.place;
        op.regional_storage = member.stores_target();
        if (!base.type.owned) op.prepared_reference = CheckedOperation::ProjectReference{member.stores_target()};
      }
      else if (!program.bits_payload(type)) {
        const auto placement = placement_of(single_owner(base, expr.at));
        expect(placement.has_value() && reference_product(program, type),
               expr.at, "seed needs an established placement for this reference-bearing product field");
        op.regional_storage = *placement == OwnerPlacement::region;
      } else if (base.prepared_reference) op.prepared_reference = CheckedOperation::ProjectReference{base.projects_region()};
      op.regional_inline_element = base.regional_inline_element && !member.stores_target();
      op.view = op.indexed_target = true;
      op.read_only = base.read_only || (member.stores_target() ? member.readonly_target() : readonly_field(member));
      op.fixed_binding = base.read_only || (member.direct_text_place() ? readonly_field(member) : member.source->fixed_binding);
      op.owners = base.owners;
      if (member.type.kind == Type::raw_extent)
        expect(op.regional_storage, expr.at, "a stored raw pointer needs its actual region");
      if (member.source->raw_target && member.type.kind == Type::array)
        op.readiness = PayloadReadiness::raw_elements;
      else if (base.readiness == PayloadReadiness::raw_slot) op.readiness = PayloadReadiness::raw_slot;
      op.nullable_view = member.storage == PlaceKind::pointer;
      if (op.nullable_view) op.targets.insert(null_target);
      return op;
    }

    CaseScan start_case(const Expression &expr, const CheckedOperation &subject, bool allow_scope,
                        const Type *result_context = nullptr) {
      const auto placement = declarations().reference_sum(subject.type) && subject.view && subject.owners.size() == 1
          ? owner_placement(*subject.owners.begin()) : std::nullopt;
      const bool sum = placement || (subject.type.kind == Type::sum && declarations().bits_payload(subject.type) &&
          (subject.view || subject.aggregate_value()));
      const bool enumeration = subject.type.kind == Type::enumeration;
      const bool abstract = subject.type.kind == Type::abstract_type && subject.regional_storage && !subject.nullable_view;
      const bool lexical_reuse = selects_lexical_reuse_root(subject);
      const bool borrowed = subject.view && (abstract || lexical_reuse || placement || declarations().bits_payload(subject.type) ||
          (subject.owners.size() == 1 && (subject.type.kind == Type::array || subject.type.kind == Type::raw_extent ||
            (extraction_.reference_product(subject.type) &&
             owner_placement(*subject.owners.begin()).has_value()))));
      expect(sum || enumeration || subject.type == Type::boolean || fixed_integer(subject.type) || borrowed ||
             declarations().selector_abstraction(subject.type) || declarations().slice_value(subject.type),
             expr.at, "seed needs a scalar, sum, selector or an admitted borrowed case subject");
      BoundCase input{&expr, {}};
      input.nullable_subject = subject.targets.contains(null_target);
      input.lexical_reuse_case = lexical_reuse;
      input.regional_subject = abstract || placement == OwnerPlacement::region ||
          (borrowed && (subject.type.kind == Type::product || scalar_type(subject.type) ||
                        reference_array(declarations(), subject.type)) &&
           subject.owners.size() == 1 && owner_placement(*subject.owners.begin()) == OwnerPlacement::region);
      if (expr.case_resumes)
        expect(scalar_type(subject.type) && (!subject.view || (borrowed && !subject.nullable_view)), expr.at,
               "seed case fallthrough needs scalar bits or a live non-null scalar place");
      CaseScan scan{std::move(input), subject.type, subject.view ? &subject : nullptr, supplied_, borrowed, sum, allow_scope};
      if (result_context) scan.result_context = *result_context;
      if ((enumeration || subject.type == Type::boolean || (sum && declarations().bits_payload(subject.type))) &&
          !expr.case_breaks && !expr.case_resumes &&
          std::ranges::all_of(std::span(expr.children).subspan(1), [&](const auto &arm) {
            return arm->kind == Kind::case_arm && !arm->children.empty() &&
                (!allow_scope || !implicit_scope_call(*arm->children.back()));
          })) {
        scan.replay = CaseReplay{};
        if (std::ranges::any_of(std::span(expr.children).subspan(1), [](const auto &arm) {
              return arm->children.size() == 2;
            })) {
          auto &guarded = scan.replay->guarded.emplace(CaseReplay::Guarded{});
          auto &domain = guarded.subject;
          domain.nullable = scan.input.nullable_subject;
          if (enumeration)
            for (const auto &member : declarations().enums.at(subject.type.identity).members)
              domain.present.insert(member.code);
          else if (subject.type == Type::boolean) domain.present = {0, 1};
          else {
            const auto alternatives = declarations().sums.at(subject.type.identity).alternatives.size();
            for (size_t tag = 0; tag < alternatives; ++tag) domain.present.insert(tag);
          }
          guarded.pending.emplace(domain, std::move(replay_paths_));
        } else scan.replay->incoming = replay_paths_;
      } else forget_replay_paths();
      return scan;
    }

    bool covers_present_case_values(const CaseScan &scan) const {
      if (scan.covers_present) return true;
      if (scan.sum) return scan.covered.size() == declarations().sums.at(scan.subject_type.identity).alternatives.size();
      if (scan.subject_type == Type::boolean) return scan.covered.size() == 2;
      if (scan.subject_type == Type::uint8) return scan.covered.size() == 256;
      if (scan.subject_type.kind != Type::enumeration) return false;
      const auto &domain = declarations().enums.at(scan.subject_type.identity);
      return std::ranges::all_of(domain.members, [&](const auto &member) { return scan.covered.contains(member.code); });
    }

    bool case_arm_has_input(const CaseScan &scan, const CasePattern &pattern) const {
      if (scan.catch_all) return false;
      using P = CasePattern::Kind;
      const bool unmatched_null = scan.input.nullable_subject && !scan.covers_null;
      switch (pattern.kind) {
      case P::null: return unmatched_null;
      case P::any: return unmatched_null || !covers_present_case_values(scan);
      case P::present: return !covers_present_case_values(scan);
      case P::slice: return !scan.covers_present;
      case P::code: return !scan.covers_present && !scan.covered.contains(pattern.code);
      }
      throw std::logic_error("unrepresented bound case pattern");
    }

    static const Expression &case_guard_result(const Expression &guard) {
      auto *site = &ungrouped_expression(guard);
      while (ordinary_block(*site) && !site->children.empty())
        site = &ungrouped_expression(*site->children.back());
      return *site;
    }

    static CaseDomain match_case_domain(CaseDomain &remaining, const CasePattern &pattern) {
      using P = CasePattern::Kind;
      switch (pattern.kind) {
      case P::any: return std::exchange(remaining, {});
      case P::null: return {{}, std::exchange(remaining.nullable, false)};
      case P::present: return {std::exchange(remaining.present, {}), false};
      case P::slice: break;
      case P::code:
        if (remaining.present.erase(pattern.code)) return {{pattern.code}, false};
        return {};
      }
      throw std::logic_error("unrepresented bound case pattern");
    }

    void add_case_arrivals(CaseReplay::Guarded &scan, CaseDomain domain, ReplayPaths paths) {
      if (domain.empty() || paths.empty()) return;
      auto &existing = scan.pending[std::move(domain)];
      existing = join_replay_paths(std::move(existing), std::move(paths));
    }

    void enter_case_arm_replay(CaseScan &scan, const CasePattern &pattern, const Expression &arm) {
      if (!scan.replay) return;
      if (!scan.replay->guarded) {
        replay_paths_ = case_arm_has_input(scan, pattern) ? scan.replay->incoming : ReplayPaths{};
        return;
      }
      auto &guarded = *scan.replay->guarded;
      auto incoming = std::exchange(guarded.pending, {});
      const auto *guard = arm.children.size() == 2 ? &case_guard_result(*arm.children.front()) : nullptr;
      replay_paths_.clear();
      for (auto &[domain, paths] : incoming) {
        auto remaining = domain;
        auto matched = match_case_domain(remaining, pattern);
        if (matched.empty()) {
          add_case_arrivals(guarded, std::move(remaining), std::move(paths));
          continue;
        }
        if (!remaining.empty()) add_case_arrivals(guarded, std::move(remaining), paths);
        if (guard)
          for (auto &path : paths) path.case_guards.push_back({matched, guard, scan.borrowed});
        replay_paths_ = join_replay_paths(std::move(replay_paths_), std::move(paths));
      }
      if (guard && replay_departures_)
        guarded.parent_exits = std::exchange(replay_departures_, ReplayDepartures{});
    }

    void finish_case_guard(CaseScan &scan, const Expression &guard, bool abrupt) {
      if (!scan.replay || !scan.replay->guarded) return;
      auto &guarded = *scan.replay->guarded;
      if (guarded.parent_exits) {
        auto exits = std::exchange(replay_departures_, std::move(guarded.parent_exits));
        guarded.parent_exits.reset();
        for (auto &[completion, paths] : *exits) {
          for (auto &path : paths) path.case_guards.pop_back();
          add_departure(*replay_departures_, completion, std::move(paths));
        }
      }
      auto completed = std::exchange(replay_paths_, {});
      if (abrupt) return;
      const auto literal = boolean_literal(case_guard_result(guard));
      for (auto &path : completed) {
        auto input = std::move(path.case_guards.back());
        path.case_guards.pop_back();
        const auto result = literal ? literal : input.result;
        if (result != true) {
          auto declined = path;
          if (input.can_change_discriminator && !input.domain.present.empty() &&
              input.domain.present != guarded.subject.present) {
            if (input.domain.nullable) add_case_arrivals(guarded, {{}, true}, std::vector{path});
            input.domain = {guarded.subject.present, false};
            declined.widened_case = &guard.at;
          }
          add_case_arrivals(guarded, std::move(input.domain), std::vector{std::move(declined)});
        }
        if (result != false) replay_paths_.push_back(std::move(path));
      }
    }

    static void cover_case_pattern(CaseScan &scan, const CasePattern &pattern) {
      if (pattern.kind == CasePattern::Kind::any) scan.catch_all = true;
      else if (pattern.kind == CasePattern::Kind::null) scan.covers_null = true;
      else if (pattern.kind == CasePattern::Kind::present) scan.covers_present = true;
      else if (pattern.kind == CasePattern::Kind::code) scan.covered.insert(pattern.code);
    }

    Type selector_pattern_type(const Type &written, const Location &at) {
      if (written.kind == Type::named && !names().types.contains(written.name)) {
        const auto count = written.name == "RangeValue" ? 1u : written.name == "SliceValue" ? 3u : 0u;
        if (count) {
          expect(written.parameters.size() == count, at, "wrong number of selector type arguments");
          std::array<Type, 3> fields;
          for (size_t i = 0; i < count; ++i) {
            fields[i] = resolve_annotation(written.parameters[i], at);
            expect(fixed_integer(brand_backing(fields[i])) && fields[i].kind != Type::opaque_brand,
                   at, "selector pattern needs integer fields with their declared brands");
          }
          if (count == 1) return extraction_.nominal_layouts_.range_type(fields.front());
          expect(fields[0] == fields[1] && fixed_integer(fields[2]), at,
                 "a bounded SliceValue pattern needs one coordinate type and an integer advance");
          return extraction_.nominal_layouts_.slice_type(fields);
        }
      }
      return resolve_annotation(written, at);
    }

    std::optional<size_t> selector_field_argument(const Expression &expr) const {
      if (expr.children.size() != 1) return {};
      const auto &source = ungrouped_expression(*expr.children.front());
      const auto *binding = source.kind == Kind::name ? find(source.text) : nullptr;
      const auto *local = binding ? std::get_if<Local>(binding) : nullptr;
      return local && local->place && body_.selector_fields.contains(*local->place) ? local->place : std::nullopt;
    }

    CheckedOperation bind_selector_field_call(const Expression &expr, const CheckedFamily &family, size_t place) {
      const auto &source = *expr.children.front();
      const auto &operand = ordinary_operand(source, OperandUse::ordinary_argument);
      expect(!source.spread && !source.checked_ref_argument && operand.place == place,
             source.at, "an ordinary value argument for the matched selector field");
      const ResultContract *result = nullptr;
      for (const auto id : family.methods) {
        const auto &candidate = extraction_.method(id);
        if (candidate.parameters.size() != 1) continue;
        const auto &parameter = candidate.input_parameters().front();
        const auto &contract = candidate.result;
        expect(!parameter.variadic && !parameter.automatic_conversion && !candidate.source->c_linkage &&
                   candidate.source->kind == Form::Kind::function && candidate.here.empty() &&
                   candidate.type_parameters.empty() && candidate.input_owners().empty() &&
                   argument_mode(parameter) == ArgumentMode::value && contract.type &&
                   contract.mode == ResultMode::value && scalar_type(*contract.type),
               expr.at, "a fixed function with an independent scalar result for the matched selector field");
        expect(!result || *result == contract, expr.at,
               "one result contract across methods for the matched selector field");
        result = &contract;
      }
      if (!result) fail(expr.at, "no applicable method for " + expr.text);
      CheckedOperation operation;
      operation.type = *result->type;
      bind_bits_result(*result, operation);
      operation.arguments.push_back({ArgumentMode::value, operand.type});
      body_.selector_calls.push_back({&expr, &family, place, replay_inputs(expr.at)});
      return operation;
    }

    std::shared_ptr<CasePattern::Slice> bind_slice_case(const Expression &arm, const CaseScan &scan) {
      const auto &program = declarations();
      const auto &subject = scan.subject_type;
      const bool concrete = program.slice_value(subject);
      expect(concrete || (program.selector_abstraction(subject) &&
                          subject.identity != program.selector_abstractions.range),
             arm.at, "a mirrored slice pattern needs a Slice or AxisSelector subject");
      auto pattern = std::make_shared<CasePattern::Slice>(CasePattern::Slice{
          arm.selector_fields, arm.text == "..="});
      size_t written = 0;
      for (size_t field = 0; field < pattern->bindings.size(); ++field) {
        if (!(arm.selector_fields & (1u << field))) continue;
        const auto &binding = *arm.case_bindings.at(written++);
        if (binding.declaration_kind.empty()) continue;
        if (!binding.annotation && !concrete) {
          const auto &operand = body_.instance.operations.at(scan.input.site->children.front().get());
          const auto &inputs = body_.instance.frame.inputs;
          const auto incoming = std::ranges::find_if(inputs, [&](const auto &input) {
            return operand.place == input.place && input.mode == ArgumentMode::value;
          });
          expect(incoming != inputs.end() && method_ && !body_.outline,
                 binding.at, "a matched selector field from a fixed ordinary selector input");
          const auto local = declare(binding.at, binding.text, Type::selector_field, true, false,
                                     binding.fixed_binding, 0);
          remember(binding, place_operand(body_.instance, local));
          body_.selector_fields.emplace(*local.place, BoundSelectorField{
              static_cast<size_t>(incoming - inputs.begin()), &arm, field});
          pattern->bindings[field] = &binding;
          continue;
        }
        const auto type = binding.annotation ? resolve_annotation(*binding.annotation, binding.at)
                                             : program.schemas.at(subject.identity).fields[field].type;
        expect(fixed_integer(brand_backing(type)) && type.kind != Type::opaque_brand,
               binding.at, "a slice field pattern needs an integer type with its declared brand");
        const auto local = declare(binding.at, binding.text, type, true, false, binding.fixed_binding, 0);
        remember(binding, place_operand(body_.instance, local));
        pattern->bindings[field] = &binding;
      }
      return pattern;
    }

    CaseHeader bind_case_header(CaseScan &scan, const Expression &arm) {
      expect(arm.kind == Kind::case_arm && (arm.children.size() == 1 || arm.children.size() == 2),
             arm.at, "seed needs a case arm with a body");
      if (arm.case_resumes) {
        const auto &body = *arm.children.back();
        expect(ordinary_block(body) && !body.children.empty() && body.children.back()->direct_case_fallthrough,
               arm.at, "seed needs direct terminal fallthrough in an ordinary case arm");
      }
      const bool direct_receiver = !arm.slice_case_pattern && !arm.receiving && !arm.case_bindings.empty();
      std::optional<Type> selector_member, concrete_record;
      CasePattern pattern;
      if (direct_receiver && declarations().selector_abstraction(scan.subject_type)) {
        const auto &binding = *arm.case_bindings.front();
        expect(binding.declaration_kind == "val" && binding.annotation && binding.owner_name.empty(),
               binding.at, "seed needs an explicitly typed value receiver for a selector match");
        selector_member = selector_pattern_type(*binding.annotation, binding.at);
        expect(declarations().bounded_range(*selector_member) || declarations().can_snapshot_slice(*selector_member),
               binding.at, "seed selector match needs a concrete selector with a copyable payload");
        expect(declarations().conforms_to(*selector_member, scan.subject_type), binding.at,
               "the concrete selector pattern cannot match this abstraction");
        pattern = {CasePattern::Kind::code, selector_member->identity};
      } else if (direct_receiver && scan.subject_type.kind == Type::abstract_type) {
        const auto &binding = *arm.case_bindings.front();
        expect(scan.borrowed && scan.input.regional_subject && binding.declaration_kind == "ref" && binding.annotation,
               binding.at, "an abstract case needs a concrete regional reference receiver");
        concrete_record = resolve_annotation(*binding.annotation, binding.at);
        expect(concrete_record->kind == Type::product && declarations().conforms_to(*concrete_record, scan.subject_type),
               binding.at, "the concrete reference pattern cannot match this abstraction");
        pattern = {CasePattern::Kind::code, declarations().schemas.at(concrete_record->identity).concrete_discriminator};
      } else if (arm.slice_case_pattern) pattern = {CasePattern::Kind::slice};
      else if (direct_receiver) pattern = {CasePattern::Kind::present};
      else if (arm.integer_case_pattern) {
        const auto literal = arm.annotation ? resolve_annotation(*arm.annotation, arm.at) : scan.subject_type;
        pattern = bind_integer_case_pattern(declarations(), scan.subject_type, literal, arm);
      } else pattern = bind_case_pattern(declarations(), scan.subject_type, arm, names().constructors);
      enter_case_arm_replay(scan, pattern, arm);
      const auto first_local = body_.instance.bindings.size();
      std::vector<size_t> payload_fields;
      scopes_.emplace_back();
      if (arm.slice_case_pattern) {
        pattern.slice_pattern = bind_slice_case(arm, scan);
      } else if (selector_member) {
        const auto &binding = *arm.case_bindings.front();
        const auto local = declare(binding.at, binding.text, *selector_member, true, binding.read_only,
                                   binding.fixed_binding, 0);
        remember(binding, place_operand(body_.instance, local));
      } else if (direct_receiver) {
        const auto &binding = *arm.case_bindings.front();
        const bool snapshot = binding.declaration_kind == "val";
        if (!snapshot) expect(scan.borrowed, binding.at, "seed needs a borrowed target for a ref pattern");
        const bool raw = scan.subject_type.kind == Type::raw_extent;
        expect(raw == (binding.declaration_kind == "raw ptr"), binding.at,
               "a bounded raw extent requires a raw ptr receiver");
        if (binding.annotation && !concrete_record) {
          const auto annotation = resolve_annotation(*binding.annotation, binding.at);
          if (annotation != scan.subject_type && annotation.kind != Type::abstract_type &&
              scan.subject_type.kind != Type::abstract_type)
            fail(binding.at, "case pattern type " + match_type_name(declarations(), annotation, *binding.annotation) +
                             " cannot match the subject type '" + type_name(scan.subject_type) + "'");
          expect(annotation == scan.subject_type, binding.at, "seed needs an exact typed case receiver");
        }
        auto owner = size_t{0};
        bool read_only = false;
        if (snapshot) {
          expect((fixed_integer(scan.subject_type) || scan.subject_type == Type::boolean) &&
                 !scan.input.nullable_subject &&
                 (!scan.view || scan.view->readiness == PayloadReadiness::ready),
                 binding.at, "seed needs initialized readable scalar bits for a val pattern");
          if (scan.view) takes_complete_value(binding, *scan.view, scan.subject_type);
        } else {
          owner = single_owner(*scan.view, binding.at);
          if (!binding.owner_name.empty() && named_owner(binding.owner_name, binding.at) != owner)
            fail(binding.at, "ref pattern requires the subject's actual owner");
          read_only = binding.annotation ? binding.read_only : scan.view->read_only;
          if (scan.view->read_only && !read_only)
            fail(binding.at, "a readonly target cannot supply a writable ref pattern");
        }
        const auto &type = concrete_record ? *concrete_record : scan.subject_type;
        const auto local = declare(binding.at, binding.text, type, snapshot, read_only,
                                   binding.fixed_binding, owner);
        if (!snapshot && scan.input.regional_subject &&
            (type.kind == Type::product || scalar_type(type) || reference_array(declarations(), type)))
          body_.instance.bindings.at(local.binding).regional_case_target = true;
        auto operation = place_operand(body_.instance, local);
        if (scan.replay) add_operation(body_.instance, binding, std::move(operation));
        else remember(binding, std::move(operation));
      } else if (arm.receiving) {
        const auto constructor = *pattern.constructor;
        const auto &alternative = declarations().sums.at(constructor.sum).alternatives.at(constructor.alternative);
        const auto receiving = bind_case_fields(declarations(), arm, alternative, [&](const Type &type) {
          return resolve_annotation(type, arm.at);
        });
        for (size_t i = 0; i < receiving.size(); ++i) {
          const auto &receiver = *arm.case_bindings.at(i);
          const auto &saved = receiving[i];
          const auto &field = alternative.fields.at(saved.field);
          const bool reference = saved.storage != PlaceKind::value;
          if (reference) {
            expect(scan.view, receiver.at, "seed needs an addressable sum subject for a ref field receiver");
            if (!saved.read_only && scan.view->read_only)
              fail(receiver.at, "a readonly sum subject cannot supply a writable ref receiver");
          }
          const auto owner = reference ? single_owner(*scan.view, receiver.at) : 0;
          const auto &written_owner = receiver.owner_name;
          if (reference && !written_owner.empty() && named_owner(written_owner, receiver.at) != owner)
            fail(receiver.at, field.direct_text_place() ? "String reception requires the subject's actual owner" :
                                                         "sum field reception requires the subject's actual owner");
          const auto local = declare(receiver.at, receiver.text, saved.type, !reference, saved.read_only,
                                     receiver.fixed_binding, owner);
          body_.instance.bindings.at(local.binding).nullable = saved.storage == PlaceKind::pointer;
          auto binding = reference ? place_operand(body_.instance, local) : CheckedOperation{};
          binding.place = local.place;
          binding.type = saved.type;
          binding.operand_type = field.type;
          payload_fields.push_back(saved.field);
          if (scan.replay) add_operation(body_.instance, receiver, std::move(binding));
          else remember(receiver, std::move(binding));
        }
      }
      return {&arm, pattern, std::move(payload_fields), first_local};
    }

    // Record a proved leaf while checking the expression. Neither a
    // completed inner join nor a common owner proves outer survival.
    void record_selection_source(const Expression &expr, CheckedOperation &target) const {
      if (!target.view || !scalar_type(target.type) || target.nullable_view || target.mixed_view ||
          target.readiness != PayloadReadiness::ready || target.case_place_requires_read) return;
      const auto &ops = body_.instance.operations;
      const auto record = [&](const CheckedOperation &source) {
        if (!source.binding) return;
        const auto &binding = body_.instance.bindings.at(*source.binding);
        if (binding.value_binding || (!binding.nullable && binding.target_owner && target.owners.size() == 1 &&
            target.owners.contains(*binding.target_owner)))
          target.selection_sources.insert(*source.binding);
      };
      if (expr.kind == Kind::name) return record(target);
      if (expr.kind == Kind::rebind) {
        const auto &input = ops.at(&target.argument(expr, 1));
        target.selection_sources = input.selection_sources;
        target.case_place_requires_read |= input.case_place_requires_read;
        return;
      }
      if (expr.kind != Kind::field || !target.product_field) return;
      const auto &row = *expr.children.front();
      if (row.kind != Kind::index || row.children.front()->kind != Kind::name) return;
      const auto &item = ops.at(&row);
      if (item.indexed_target && !item.callee && !item.argument_sources &&
          (!item.regional_storage || item.regional_inline_element) &&
          item.type.kind == Type::product && declarations().bits_payload(item.type) && item.owners == target.owners)
        record(ops.at(row.children.front().get()));
    }

    void finish_case_body(CaseScan &scan, CaseArm arm, const CheckedOperation *result = nullptr) {
      const auto &site = *arm.header.site;
      if (site.case_resumes && arm.header.has_continuing_input) {
        const auto *terminal = site.children.back()->children.back().get();
        if (body_.instance.operations.contains(terminal)) {
          // A later test reads the selected place after the arm's effects.
          if (scan.view) scan.covered.clear();
        } else if (site.children.size() == 1) {
          cover_case_pattern(scan, arm.header.pattern);
        }
      }
      if (auto *known = std::get_if<ArmValue>(&arm.result); known && result && result->view) {
        known->place = result;
        const auto &body = *arm.header.site->children.back();
        known->place_survives = ordinary_block(body) && !body.children.empty() &&
            !result->case_place_requires_read && !result->selection_sources.empty() &&
            *result->selection_sources.rbegin() < arm.header.first_local;
      }
      if (scan.replay && result && result->type != Type::never) {
        // A scalar returned as a nullable view can still need a checked load
        // during value projection. Retain its conservative failure edge.
        if (result->view && result->targets.contains(null_target)) record_open_replay_departure();
        auto &continuing = scan.replay->continuing;
        continuing = join_replay_paths(std::move(continuing), std::move(replay_paths_));
      }
      scan.input.arms.push_back(std::move(arm));
      scopes_.pop_back();
    }

    void bind_case_body(CaseScan &scan, CaseHeader header, bool abrupt_guard) {
      const auto &value = *header.site->children.back();
      if (abrupt_guard) {
        finish_case_body(scan, {std::move(header), ArmValue{Type::never, false}});
      } else if (scan.allow_scope && implicit_scope_call(value)) {
        require_executable_expression(value);
        finish_case_body(scan, {std::move(header), ScopeResultUse{call_full_scope(value)}});
      } else {
        const auto &result = extract(value, false, false, OperandUse::expression, context_type(scan.result_context));
        finish_case_body(scan, {std::move(header), ArmValue{result.type, result.view}}, &result);
      }
    }

    static bool check_case_guard(const Expression &guard, const Type &type) {
      expect(type == Type::boolean || type == Type::never, guard.at, "seed needs a Boolean result for the case guard");
      return type == Type::never;
    }

    using CaseArms = std::variant<CaseScan, PendingValue, CaseBlock>;

    CaseArms bind_case_arms(CaseScan scan, const CaseStatement *statement = nullptr, bool abrupt_guard = false) {
      const auto &expr = *scan.input.site;
      while (scan.waiting || scan.next < expr.children.size()) {
        auto resumed = std::exchange(scan.waiting, std::nullopt);
        if (!resumed) supplied_ = scan.incoming;
        if (!resumed && scan.input.lexical_reuse_case) {
          const auto &candidate = *expr.children[scan.next];
          if (candidate.kind == Kind::case_arm && !candidate.receiving &&
              !candidate.slice_case_pattern && !candidate.case_bindings.empty()) {
            const auto &receiver = *candidate.case_bindings.front();
            expect(receiver.declaration_kind == "ref" && receiver.annotation, receiver.at,
                   "a Reuse case needs a concrete reference receiver");
            const auto member = resolve_annotation(*receiver.annotation, receiver.at);
            expect(member.kind == Type::product && declarations().conforms_to(member, scan.subject_type),
                   receiver.at, "the concrete reference pattern cannot match this abstraction");
            // The admitted lexical placement root is the intrinsic noreuse policy.
            ++scan.next;
            continue;
          }
        }
        auto header = resumed ? std::move(*resumed) : bind_case_header(scan, *expr.children[scan.next++]);
        const auto &arm = *header.site;
        const bool guarded = arm.children.size() == 2;
        bool abrupt = resumed && abrupt_guard;
        if (guarded && !resumed) {
          const auto &guard = *arm.children.front();
          std::vector<OperandRecipe> recipes;
          const auto result = statement && scalar_recipe_site(guard)
              ? bind_scalar_value(guard, recipes) : BoundOperand{&extract(guard)};
          if (const auto *ready = std::get_if<const CheckedOperation *>(&result)) {
            abrupt = check_case_guard(guard, (*ready)->type);
          } else {
            scan.waiting.emplace(std::move(header));
            return PendingValue{CaseGuard{*statement, std::move(scan)}, std::move(recipes)};
          }
        }
        if (guarded) finish_case_guard(scan, *arm.children.front(), abrupt);
        header.has_continuing_input = !abrupt && (arm.case_resumes || (guarded && scan.view)) &&
                                      case_arm_has_input(scan, header.pattern);
        if (abrupt || (!guarded && !arm.case_resumes)) {
          cover_case_pattern(scan, header.pattern);
        } else if (guarded && scan.view && header.has_continuing_input) {
          // A declining guard can change the selected borrowed tag before
          // the next header. Retain coverage only from following tests.
          scan.covered.clear();
        }
        if (statement && !abrupt && ordinary_block(*arm.children.back()))
          return CaseBlock{*statement, std::move(scan), std::move(header)};
        bind_case_body(scan, std::move(header), abrupt);
      }
      supplied_ = std::move(scan.incoming);
      if (!scan.catch_all) {
        if (!covers_present_case_values(scan))
          scan.input.remainder = CaseRemainder::may_be_present;
        else if (scan.input.nullable_subject && !scan.covers_null)
          scan.input.remainder = CaseRemainder::null_only;
      }
      if (!scan.replay) record_open_replay_departure();
      return scan;
    }

    CaseScan bind_case(const Expression &expr, const CheckedOperation &subject, bool allow_scope = false,
                       const Type *result_context = nullptr) {
      return std::get<CaseScan>(bind_case_arms(start_case(expr, subject, allow_scope, result_context)));
    }

    CheckedOperation complete_bound_case(CaseScan scan) {
      const auto result = extraction_.complete_case(scan.input, {});
      if (scan.replay) {
        auto &replay = *scan.replay;
        replay_paths_ = std::move(replay.continuing);
        // An unmatched null can leave a void case normally. A value case
        // uses its existing completion rule before the consumer can resume.
        if (result.reaches_end) {
          if (replay.guarded)
            for (auto &[domain, paths] : replay.guarded->pending)
              replay_paths_ = join_replay_paths(std::move(replay_paths_), std::move(paths));
          else replay_paths_ = join_replay_paths(std::move(replay_paths_), std::move(replay.incoming));
        }
      }
      return apply_case(body_.instance, scan.input, result);
    }

    CheckedOperation check_case(const Expression &expr, const Type *result_context) {
      const auto &subject = extract(*expr.children.front(), false, false, OperandUse::case_subject);
      if (subject.type == Type::never) return abrupt_place();
      return complete_bound_case(bind_case(expr, subject, false, result_context));
    }

    bool returned_case_with_scopes(const Expression &value) const {
      return !body_.outline && body_.instance.result.type && scalar_type(*body_.instance.result.type) &&
          value.kind == Kind::case_expression &&
          std::ranges::any_of(std::span(value.children).subspan(1), [](const auto &arm) {
            return arm->kind == Kind::case_arm && !arm->children.empty() && implicit_scope_call(*arm->children.back());
          });
    }

    void record_case_return(const Expression &returned, BoundCase input) {
      record_open_replay_departure();
      if (std::ranges::any_of(input.arms, [](const CaseArm &arm) {
            const auto *value = std::get_if<ArmValue>(&arm.result);
            return !value || value->type != Type::never;
          })) record_replay_departure({ReplayCompletion::returned}, replay_paths_);
      expect(input.remainder != CaseRemainder::may_be_present, input.site->at,
             "seed needs an exhaustive returned case with a full-scope arm");
      body_.case_returns.push_back({&returned, std::move(input)});
    }

    bool record_pending_return(const Expression &expr) {
      if (expr.kind != Kind::return_value) return false;
      const bool unknown_result = !result_contract().type;
      if ((open_scope_result() || (unknown_result && !body_.outline)) && !expr.children.empty() &&
          implicit_scope_call(*expr.children.front())) {
        expect(!result_guarded_, expr.at, "seed needs a completed result before a guarded full-scope return");
        record_scope_return(expr, *expr.children.front());
        return true;
      }
      if (open_scope_result() || (unknown_result && !body_.outline && !expr.children.empty())) {
        if (expr.children.empty()) {
          if (result_guarded_) guarded_returns_.push_back({&expr, Type::void_type});
          else if (delayed_supplier_body()) body_.value_returns.push_back({&expr, Type::void_type});
          if (delayed_supplier_body()) record_replay_departure({ReplayCompletion::returned}, replay_paths_);
          return result_guarded_ || delayed_supplier_body();
        }
        const auto pending_before = pending_patterns_.size();
        const auto &value = *expr.children.front();
        const auto *outer = std::exchange(return_operand_, &ungrouped_expression(value));
        const auto &result = extract(value);
        return_operand_ = outer;
        auto &returns = result_guarded_ || pending_patterns_.size() != pending_before
            ? guarded_returns_ : body_.value_returns;
        if (&returns == &body_.value_returns && result.callee == id_)
          returns.push_back({&expr, RecursiveResultUse{body_.instance.method}});
        else returns.push_back({&expr, result.type});
        if (scalar_type(result.type) || result.type == Type::void_type)
          record_replay_departure({ReplayCompletion::returned}, replay_paths_);
        else if (result.type != Type::never) record_open_replay_departure();
        return true;
      }
      if (expr.children.size() != 1) return false;
      const auto &value = *expr.children.front();
      if (!returned_case_with_scopes(value)) return false;
      require_executable_expression(value);
      const auto &subject = extract(*value.children.front(), false, false, OperandUse::case_subject);
      record_case_return(expr, bind_case(value, subject, true).input);
      return true;
    }

    void record_scope_return(const Expression &site, const Expression &value) {
      record_open_replay_departure();
      require_executable_expression(value);
      body_.value_returns.push_back({&site, ScopeResultUse{call_full_scope(value)}});
    }

    static bool contains_return(const Expression &expression) {
      return expression.kind == Kind::return_value || std::ranges::any_of(expression.children, [](const auto &child) {
        return contains_return(*child);
      });
    }

    static bool reads_pattern_value(const Expression &expression, const std::string &name) {
      switch (expression.kind) {
      case Kind::name: return expression.text == name;
      case Kind::grouped: case Kind::unary: case Kind::binary:
        return std::ranges::any_of(expression.children, [&](const auto &child) {
          return reads_pattern_value(*child, name);
        });
      default: return false;
      }
    }

    static bool scalar_pattern_literal(const Expression &expression) {
      const auto &atom = ungrouped_expression(expression);
      if (atom.kind == Kind::typed_expression) return scalar_pattern_literal(*atom.children.front());
      return atom.kind == Kind::integer || atom.kind == Kind::real || atom.kind == Kind::boolean;
    }

    const Expression *collect_delayed_pattern_return(const Expression &expr) {
      const auto &test = *expr.children.front();
      const auto &arm = *expr.children[1];
      expect(ordinary_block(arm), test.at, "seed needs a braced supplier return pattern arm");
      if (arm.children.empty() || arm.children.back()->kind != Kind::return_value) {
        expect(!contains_return(arm), test.at,
               "seed needs independent supplier result evidence for this return pattern arm");
        return nullptr;
      }
      const auto prefix = std::span(arm.children).first(arm.children.size() - 1);
      expect(std::ranges::all_of(prefix, [](const auto &statement) {
        return statement->kind == Kind::call && !statement->has_here_body() &&
            std::ranges::none_of(statement->children, [](const auto &argument) {
              return written_argument(*argument).kind == Kind::here_body || contains_return(*argument);
            });
      }), test.at, "seed needs independent supplier result evidence for this return pattern arm");
      // The independent literal supplies its type now. The ordinary prefix
      // and any dependent operand bind on the first visit to the sealed arm.
      const auto &returned = *arm.children.back();
      const auto add_return = [&](Type type) {
        if (inspects_supplier_return()) body_.supplier_returns.push_back({&returned, type});
        else body_.value_returns.push_back({&returned, type, true});
      };
      if (returned.children.empty()) {
        add_return(Type::void_type);
        return nullptr;
      }
      const auto &written = *returned.children.front();
      if (reads_pattern_value(written, test.binding)) return nullptr;
      expect(scalar_pattern_literal(written), written.at,
             "seed needs an independently typed literal or a dependent scalar supplier return");
      const auto &value = extract(written);
      const auto &atom = ungrouped_expression(written);
      expect(atom.kind != Kind::typed_expression || value.scalar_literal || value.enum_literal,
             written.at, "seed needs a literal type annotation without a value conversion in this return pattern");
      add_return(value.type);
      return &returned;
    }

    CheckedOperation postpone_return_pattern(const Expression &expr, bool discarded) {
      const auto &test = *expr.children.front();
      // The persistent outer scope supplies parameters and captures. Retain
      // only the inner binding identities visible at this occurrence.
      LexicalScope visible;
      for (const auto &scope : std::span(scopes_).subspan(1)) {
        for (const auto &[name, binding] : scope.names) visible.names.insert_or_assign(name, binding);
        for (const auto &[symbol, handler] : scope.handlers) visible.handlers.insert_or_assign(symbol, handler);
      }
      const auto ordinal = pending_patterns_.size();
      pending_patterns_.push_back({&expr, std::move(visible), supplied_, catches_, before_iterations_,
                                   protected_depth_, deferred_binding_limit_, discarded});
      const bool observing_supplier = inspects_supplier_return();
      if (delayed_supplier_body() || observing_supplier || !body_.outline)
        pending_patterns_[ordinal].prepared_return = collect_delayed_pattern_return(expr);
      // The postponed arm is in the active drain. Its independent result
      // evidence is ready, while its entered exits still depend on the match.
      if (observing_supplier) record_unrepresented_completion();

      // The false arm cannot refer to the binder, so its operations can
      // be collected now. An inferred supplier takes its independent returns.
      auto incoming = supplied_;
      const bool outside = std::exchange(result_guarded_, result_guarded_ || !delayed_supplier_body());
      scopes_.emplace_back();
      const auto &otherwise = extract(*expr.children[2], discarded);
      scopes_.pop_back();
      result_guarded_ = outside;
      supplied_ = std::move(incoming);
      if (otherwise.type == Type::never) {
        expect(discarded && discarded_defer_block_ && deferred_statement_ == &expr,
               test.at, "seed needs an independent continuation after a pending return test");
        if (delayed_supplier_body()) {
          const auto &statements = discarded_defer_block_->children;
          const auto position = std::ranges::find_if(statements, [&](const auto &statement) {
            return statement.get() == &expr;
          });
          expect(position != statements.end() && std::ranges::none_of(std::ranges::subrange(position + 1, statements.end()),
                 [](const auto &statement) { return contains_return(*statement); }), test.at,
                 "seed needs independent supplier result evidence after an abrupt return pattern arm");
        }
        pending_patterns_[ordinal].continuation = discarded_defer_block_;
      }
      CheckedOperation op;
      if (!discarded) {
        expect(otherwise.type == Type::void_type ||
               (scalar_type(otherwise.type) && return_operand_ == &expr),
               test.at, "seed needs an independent consumer for a pending return test value");
        op.type = otherwise.type;
      }
      return op;
    }

    bool here_view_result() const {
      if (!body_.outline || !body_.outline->here) return false;
      const auto &contract = result_contract();
      return contract.borrowed() || inline_aggregate_type(*contract.type);
    }

    static void preserve_view(CheckedOperation &result, const CheckedOperation &view) {
      result.view = true;
      result.read_only = view.read_only;
      result.owners = view.owners;
      result.targets = view.targets;
      result.nullable_view = view.nullable_view;
      result.mixed_view = view.mixed_view;
      result.case_place_requires_read = view.case_place_requires_read;
      result.selection_sources = view.selection_sources;
    }

    bool instance_bound_view(const CheckedOperation &op) const {
      return op.view && !op.mixed_view && op.readiness == PayloadReadiness::ready &&
          op.owners.size() == 1 && op.type.kind == Type::product &&
          declarations().schemas.at(op.type.identity).owner_root_schema.has_value();
    }

    static CheckedOperation join_bits_arms(const Expression &expr, const CheckedOperation &yes,
                                           const CheckedOperation &no) {
      CheckedOperation result;
      if (yes.type == Type::never || no.type == Type::never) {
        const auto &completes = yes.type == Type::never ? no : yes;
        result.type = completes.type;
        if (completes.view) preserve_view(result, completes);
        return result;
      }
      const auto &typed = yes.type == Type::null_ref ? no : yes;
      const auto &other = yes.type == Type::null_ref ? yes : no;
      const bool null_arm = other.type == Type::null_ref;
      if (!null_arm && typed.type != other.type && scalar_type(typed.type) && scalar_type(other.type)) {
        result.type = joined_scalar(typed.type, other.type, expr.at);
        result.scalar_value_join = typed.view || other.view;
        return result;
      }
      expect(typed.type == other.type || (null_arm && typed.view && scalar_type(typed.type)),
             expr.at, "seed needs compatible conditional results");
      result.type = typed.type;
      if (typed.view && other.view && !typed.mixed_view && !other.mixed_view) {
        expect(typed.owners.size() == 1 && (typed.owners == other.owners || (null_arm && other.owners.empty())),
               expr.at, "conditional reference result requires one common owner");
        preserve_view(result, typed);
        result.read_only |= other.read_only;
        result.nullable_view |= other.nullable_view;
        result.targets.insert(other.targets.begin(), other.targets.end());
        result.case_place_requires_read |= other.case_place_requires_read;
        if (other.selection_sources.empty()) result.selection_sources.clear();
        else if (!result.selection_sources.empty())
          result.selection_sources.insert(other.selection_sources.begin(), other.selection_sources.end());
      } else if (inline_aggregate_type(result.type)) bind_bits_result(result.type, result);
      else result.scalar_value_join = typed.view || other.view;
      return result;
    }

    static bool scalar_operator(const Expression &expr) {
      return expr.kind == Kind::unary || expr.kind == Kind::binary;
    }

    static bool transfer_expression(const Expression &expr) {
      return (expr.kind == Kind::transfer && expr.children.size() == 2) || indexed_write(expr);
    }

    bool c_string_assertion_site(const Expression &expr) const {
      if (expr.kind != Kind::typed_expression || !expr.annotation) return false;
      const auto &written = *expr.annotation;
      if (written == Type::c_string) return true;
      if (written.kind != Type::named || !written.parameters.empty()) return false;
      const auto selected = names().types.find(written.name);
      const bool alias = selected != names().types.end() && selected->second == Type::c_string;
      const bool formal = method_ && std::ranges::find(method_->source->type_parameters, written.name, &TypeParameter::name) !=
          method_->source->type_parameters.end();
      return (alias || formal) && resolve_annotation(written, expr.at) == Type::c_string;
    }

    static bool augmented_transfer(const Expression &expr) {
      return expr.kind == Kind::block && augmented_transfer_token(expr.text);
    }

    bool discarded_operand(const Expression &expr) const {
      if (expr.kind != Kind::typed_expression || expr.annotation != Type::void_type || expr.children.size() != 1)
        return false;
      const auto &operand = ungrouped_expression(*expr.children.front());
      return operand.kind == Kind::index || pending_field_site(operand) || c_string_assertion_site(operand) ||
          operand.kind == Kind::make_exception || operand.kind == Kind::try_scope ||
          transfer_expression(operand) ||
          constructor_operands(operand) || sum_ctor_site(operand) || rebind_recipe_site(operand) || augmented_transfer(operand) ||
          (operand.kind == Kind::binary && identity_operation(operand.text)) ||
          (operand.kind == Kind::call && !operand.children.empty());
    }

    bool operand_statement(const Expression &expr) const {
      const auto &value = ungrouped_expression(expr);
      return value.kind == Kind::index || pending_field_site(value) || c_string_assertion_site(value) ||
          value.kind == Kind::predicate_assertion || value.kind == Kind::make_exception ||
          (value.kind == Kind::raise && value.annotation) || transfer_expression(value) ||
          constructor_operands(value) || sum_ctor_site(value) || rebind_recipe_site(value) ||
          augmented_transfer(value) || discarded_operand(value) || text_operation_site(value).has_value();
    }

    bool scalar_recipe_site(const Expression &expr) const {
      const auto &value = ungrouped_expression(expr);
      return value.kind == Kind::case_expression || value.kind == Kind::try_scope || value.kind == Kind::membership ||
          scalar_operator(value) ||
          implicit_scope_call(value) || operand_statement(value) ||
          (value.kind == Kind::call && !value.children.empty());
    }

    bool pending_field_site(const Expression &expr) const {
      return expr.kind == Kind::field && scalar_recipe_site(*expr.children.front());
    }

    bool loan_recipe_site(const Expression &expr) const {
      const auto &value = ungrouped_expression(expr);
      return value.kind == Kind::call || pending_field_site(value) || constructor_operands(value) ||
          c_string_assertion_site(value) || value.kind == Kind::try_scope;
    }

    static bool braced_construction_site(const Expression &expr) {
      return expr.kind == Kind::make_object && expr.initializer_block && !expr.constructor_arguments;
    }

    static bool constructor_operands(const Expression &expr) {
      return expr.kind == Kind::make_object && expr.constructor_arguments && !expr.children.empty();
    }

    bool sum_ctor_site(const Expression &expr) const {
      return expr.constructor_arguments && visible_constructor(expr);
    }

    bool construction_site(const Expression &expr) const {
      return braced_construction_site(expr) || sum_ctor_site(expr) || constructor_operands(expr);
    }

    bool rebind_recipe_site(const Expression &expr) const {
      return expr.kind == Kind::rebind && expr.children.size() == 2 &&
          (construction_site(*expr.children.back()) || pending_field_site(*expr.children.front()));
    }

    BoundOperand finish_construction(const Expression &expr, CheckedOperation construction,
                                      ConstructionBinding binding, size_t before,
                                      OperandUse use = OperandUse::expression) {
      auto &recipes = binding.recipes;
      require_readiness(construction, use, expr.at);
      if (recipes.size() == before) {
        if (expr.kind == Kind::raise) construction.type = Type::never;
        return &remember(expr, std::move(construction), false, use);
      }
      construction.discarded_view = construction.view;
      recipes.push_back({&expr, PreparedConstruction{std::move(construction), std::move(binding.operands)}});
      return recipes.size() - 1;
    }

    BoundOperand bind_construction(const Expression &expr, AggregateTarget target,
                                    std::vector<OperandRecipe> &recipes, const std::string &contextual_owner = {},
                                    const Type *destination = nullptr, OperandUse use = OperandUse::expression) {
      require_executable_expression(expr, use);
      const auto before = recipes.size();
      ConstructionBinding binding{recipes};
      auto construction = expr.kind == Kind::make_region ? fresh_region(expr, destination, &binding)
                                                       : make(expr, target, &binding, contextual_owner, destination);
      return finish_construction(expr, std::move(construction), std::move(binding), before, use);
    }

    BoundOperand bind_payload_operand(const Expression &input, std::vector<OperandRecipe> &recipes) {
      if (input.kind == Kind::grouped) {
        require_executable_expression(input);
        const auto source = bind_payload_operand(*input.children.front(), recipes);
        return finish_scalar_node(input, recipes, {{source}, 1});
      }
      if (auto call = method_operand_call(input, CallSite::value))
        return bind_operand_call(input, recipes, std::move(*call));
      if (constructor_operands(input) || sum_ctor_site(input))
        return bind_construction(input, AggregateTarget::object, recipes);
      if (braced_construction_site(input)) {
        const auto target = input.owner_name.empty() ? AggregateTarget::copy_scratch : AggregateTarget::object;
        return bind_construction(input, target, recipes);
      }
      if (input.kind == Kind::index || pending_field_site(input)) return bind_scalar_value(input, recipes);
      return &bits_copy_operand(input);
    }

    BoundOperand bind_write(const Expression &expr, std::vector<OperandRecipe> &recipes, OperandUse use) {
      CheckedOperation destination;
      std::optional<size_t> selector;
      if (expr.kind == Kind::call && expr.text == "[]=" && !expr.indexed_write_syntax)
        return &remember(expr, call(expr).value(), false, use);
      const bool rebind = expr.kind == Kind::rebind || (expr.kind == Kind::call && expr.text == "[]=");
      if (expr.kind == Kind::call) {
        const auto *receiver = prepare_indexed_receiver(expr);
        if (selects_free_indexed_operation(receiver))
          return &remember(expr, call(expr, CallSite::value, receiver).value(), false, use);
        auto place = bind_indexed_place(expr, &recipes, receiver);
        destination = std::move(place.operation);
        selector = place.selector;
      } else {
        if (rebind) confirm_intrinsic(expr, "=");
        const auto &left = *expr.children.front();
        const auto target_use = rebind ? OperandUse::reference_binding : OperandUse::expression;
        const auto bound = pending_field_site(left) ? bind_scalar_value(left, recipes, target_use)
                                                  : BoundOperand{&extract(left, false, false, target_use)};
        if (const auto *pending = std::get_if<size_t>(&bound)) {
          const auto *selected = rebind ? nullptr : family("<-");
          const bool builtin = rebind || (selected && selected->operation == "<-") || intrinsic_available("<-");
          const auto &input = *expr.children.back();
          BoundOperand source;
          if (!construction_site(input)) source = bind_scalar_value(input, recipes, target_use);
          else if (rebind)
            source = bind_construction(input, AggregateTarget::object, recipes, {}, nullptr, target_use);
          else source = bind_payload_operand(input, recipes);
          recipes.push_back({&expr, WriteOperands{*pending, source, {selected, selected ? replay_inputs(expr.at) : ReplayInputs{}},
                                                  builtin, use}});
          return recipes.size() - 1;
        }
        const auto &target = **std::get_if<const CheckedOperation *>(&bound);
        if (!rebind && target.type != Type::never) {
          const auto *selected = family("<-");
          if (const auto prepared = selected_text_destination(expr, target, selected)) {
            const auto &input = *expr.children.back();
            const auto source = scalar_recipe_site(input) ? bind_scalar_value(input, recipes) : BoundOperand{&operand(expr, 1)};
            if (const auto *ready = std::get_if<const CheckedOperation *>(&source)) {
              auto completed = complete_text_transfer(extraction_, extraction_.owner_facts(body_), expr, selected,
                                                       *prepared, **ready, form_.kind);
              return &remember(expr, apply_text_policy(extraction_, body_, expr, selected, replay_inputs(expr.at), std::move(completed)));
            }
            recipes.push_back({&expr, WriteOperands{*prepared, source, {selected, selected ? replay_inputs(expr.at) : ReplayInputs{}},
                                                    false}});
            return recipes.size() - 1;
          }
          if (!selected || selected->operation != "<-") confirm_intrinsic(expr, "<-");
        }
        destination = target.type == Type::never ? abrupt_write_target(expr)
            : rebind ? reference_slot(expr, target) : transfer_target(expr, target);
      }
      if (destination.type == Type::never) return &remember(expr, std::move(destination));
      const auto &input = *expr.children[1];
      std::optional<size_t> pending_input;
      if (!rebind && implicit_scope_call(input) && !scalar_type(destination.type)) {
        prepare_scope_value(input, destination.type);
        destination = finish_indexed_write(std::move(destination));
      } else {
        BoundOperand source;
        if (rebind) source = construction_site(input)
            ? bind_construction(input, AggregateTarget::object, recipes, {}, nullptr, OperandUse::reference_binding)
            : bind_scalar_value(input, recipes, OperandUse::reference_binding);
        else if (const auto *literal = contextual_numeric_operand(input, destination.type)) source = literal;
        else if (scalar_type(destination.type) && scalar_recipe_site(input)) source = bind_scalar_value(input, recipes);
        else source = bind_payload_operand(input, recipes);
        if (const auto *ready = std::get_if<const CheckedOperation *>(&source))
          destination = bind_write_source(declarations(), expr, std::move(destination), **ready);
        else pending_input = std::get<size_t>(source);
      }
      if (selector || pending_input) {
        require_readiness(destination, use, expr.at);
        recipes.push_back({&expr, PreparedWrite{std::move(destination), selector, pending_input}});
        return recipes.size() - 1;
      }
      return &remember(expr, std::move(destination), false, use);
    }

    std::optional<OperandCall> method_operand_call(const Expression &expr, CallSite site) const {
      if (const auto *lexical = lexical_method(); lexical && lexical->interpretation) return {};
      // Infix membership must never enter the free family named contains.
      if (expr.kind != Kind::call || expr.lexical_symbol_call || expr.collection_membership_syntax ||
          eager_operator_site(expr) || expr.text == "[]<-" || expr.children.empty() || selector_field_argument(expr) ||
          expr.has_here_body() || visible_local(expr.text) || visible_here_formal(expr.text) ||
          names().native_operations.contains(expr.text) || names().intrinsic_operations.contains(expr.text) ||
          std::ranges::any_of(expr.children, [](const auto &argument) {
            return written_argument(*argument).kind == Kind::here_body || argument->spread;
          })) return {};
      const auto *selected = family(expr.text);
      if (!selected || selected->symbol || selected->operation == "<-" || !selected->declarations.empty()) return {};

      OperandMethodFamily methods{selected, {}};
      const bool single_method = selected->methods.size() == 1;
      const bool named = std::ranges::any_of(expr.children, [](const auto &argument) {
        return argument->kind == Kind::named_argument;
      });
      if (named && !single_method) return {};
      const CheckedMethod *first = nullptr;
      for (const auto id : selected->methods) {
        const auto &method = extraction_.declarations_.method(id);
        const auto parameters = method.input_parameters();
        if (!method.here.empty() || std::ranges::any_of(parameters, &Parameter::variadic)) return {};
        if (parameters.size() != expr.children.size()) continue;
        if (!method.type_parameters.empty() || method.interpretation || method.scope_inputs || !method.result.type) return {};
        if (method.result.lexical_record() || std::ranges::any_of(method.parameters,
            [](const Type &type) { return type.kind == Type::lexical_record; })) return {};
        if (method.result.borrowed() && !scalar_type(*method.result.type) &&
            (!single_method || site == CallSite::deferred || !extraction_.ordinary_borrowed_result(method))) return {};
        if (method.result.owns_exception()) {
          if ((site != CallSite::exception_source && site != CallSite::deferred) ||
              method.source->c_linkage || !single_method || method.result.type->kind != Type::exception) return {};
        } else if (site == CallSite::region_binding) {
          if (!single_method || !method.result.owns_region() || method.source->c_linkage) return {};
        } else {
          if (site == CallSite::exception_source) return {};
          if (site != CallSite::deferred && !method.result.borrowed()) {
            const auto &result = *method.result.type;
            if (method.result.mode != ResultMode::value ||
                (!scalar_type(result) && result != Type::void_type &&
                 !(method.result.aggregate_value() && declarations().bits_payload(result)))) return {};
          }
        }
        if (!single_method && !fixed_overload_inputs(declarations(), method, first ? *first : method)) return {};
        for (size_t i = 0; i < parameters.size(); ++i) {
          const auto &parameter = parameters[i];
          if (parameter.automatic_conversion || parameter.not_init_ref ||
              (parameter.selects_caller_place() && !parameter.selects_caller_ref_slot())) return {};
          if (argument_mode(parameter) == ArgumentMode::value) {
            if (!declarations().bits_payload(method.parameters[i])) return {};
          } else if (first && first->parameters[i] != method.parameters[i]) return {};
        }
        if (!first) first = &method;
        methods.candidates.push_back(id);
      }
      if (!first) return {};
      if (named) {
        CheckedOperation binding;
        bind_ordinary_actuals(expr, *first, binding);
        methods.argument_order = std::move(binding.argument_order);
        methods.argument_sources = std::move(binding.argument_sources);
      }
      const auto parameters = first->input_parameters();
      bool borrowed_input = false, dependent_scalar = false, nested_loan = false;
      bool plain_call = single_method && site != CallSite::deferred && !first->source->c_linkage;
      for (size_t i = 0; i < parameters.size(); ++i) {
        const auto &argument = methods.argument(expr, i);
        const auto mode = argument_mode(parameters[i]);
        if (mode == ArgumentMode::value) dependent_scalar |= scalar_recipe_site(argument);
        else {
          borrowed_input = true;
          if (mode == ArgumentMode::owning_region) nested_loan = true;
          else if (mode == ArgumentMode::owning_exception) {
            const auto kind = ungrouped_expression(argument).kind;
            nested_loan |= kind == Kind::make_exception || kind == Kind::try_scope || kind == Kind::call;
          } else {
            plain_call &= !parameters[i].selects_caller_place() && mode != ArgumentMode::borrowed_handle &&
                !materialized_exception(first->parameters[i]);
            nested_loan |= loan_recipe_site(argument);
          }
        }
      }
      if (borrowed_input) {
        methods.complete_loans = plain_call && nested_loan;
        if (!methods.complete_loans) {
          if (!dependent_scalar) return {};
          methods.prepared_loans.emplace(PreparedMethodLoans{}).arguments.resize(parameters.size());
        }
      }
      return OperandCall{std::move(methods), {}, {}};
    }

    std::optional<OperandCall> operand_invocation(const Expression &expr, bool deferred = false) {
      if (!deferred)
        if (auto ordinary = method_operand_call(expr, CallSite::value)) return ordinary;
      if (expr.collection_membership_syntax) return {};
      if (expr.kind != Kind::call || expr.lexical_symbol_call || expr.has_here_body() || visible_local(expr.text) ||
          std::ranges::none_of(expr.children, [&](const auto &argument) {
            return scalar_recipe_site(written_argument(*argument));
          }) || std::ranges::any_of(expr.children, [](const auto &argument) {
            const auto &actual = written_argument(*argument);
            return actual.kind == Kind::here_body || actual.spread;
          })) return {};
      if (deferred)
        if (auto ordinary = method_operand_call(expr, CallSite::deferred)) return ordinary;
      if (std::ranges::any_of(expr.children, [](const auto &argument) {
            return written_argument(*argument).checked_ref_argument.has_value();
          })) return {};
      if (const auto *formal = find_here(expr)) {
        const auto &contract = *formal->contract;
        if ((deferred && supplied_group()) || std::ranges::none_of(contract.inputs, [](const auto &input) {
              return input.mode == ArgumentMode::value && scalar_type(input.type);
            })) return {};
        auto operation = here_invocation(expr, *formal);
        for (const auto &offer : contract.inputs) operation.arguments.push_back({offer.mode, offer.type});
        return OperandCall{FixedOperandCall{std::move(operation), &contract}, {}, {}};
      }

      const auto selected = names().native_operations.find(expr.text);
      if (selected == names().native_operations.end() || names().intrinsic_operations.contains(expr.text)) return {};
      const auto &native = declarations().native_operations.at(selected->second);
      if (native.has_here() || std::ranges::none_of(native.inputs, [&](const auto &input) {
            return input.borrows() ? !deferred && text_type(input.type) : scalar_type(input.type);
          }) || std::ranges::any_of(native.inputs, [](const auto &input) {
            return !input.borrows() && !scalar_type(input.type);
          }) || std::ranges::any_of(expr.children, [](const auto &input) {
            return input->kind == Kind::named_argument;
          })) return {};
      auto operation = provider_invocation(expr, selected->second);
      if (!deferred) return OperandCall{FixedOperandCall{std::move(operation), nullptr, true}, {}, {}};
      for (const auto &input : native.inputs) {
        const auto mode = !input.borrows() ? ArgumentMode::value
            : input.type.kind == Type::c_type_marker ? ArgumentMode::borrowed_handle : ArgumentMode::borrowed_ref;
        operation.arguments.push_back({mode, input.type});
      }
      return OperandCall{FixedOperandCall{std::move(operation)}, {}, {}};
    }

    static size_t written_formal(const CheckedOperation *invocation, size_t index) {
      return invocation && !invocation->argument_order.empty() ? invocation->argument_order[index] : index;
    }

    static bool bare_numeric_argument(const Expression &expr) {
      const auto *literal = &ungrouped_expression(expr);
      if (literal->kind == Kind::unary && literal->text == "-" && literal->children.size() == 1)
        literal = literal->children.front().get();
      const auto &text = literal->text;
      if (literal->kind == Kind::integer)
        return !text.ends_with("u8") && !text.ends_with("u32") && !text.ends_with("u64") && !text.ends_with("i64");
      return literal->kind == Kind::real && !text.ends_with("f32") && !text.ends_with("f64");
    }

    static CheckedArgument complete_loan_argument(const CheckedProgram &program, const OwnerFacts &facts,
                                                  const CheckedMethod &target, size_t index,
                                                  const Expression &source, const CheckedOperation &actual,
                                                  OrdinaryLoans &loans) {
      const auto &formal = target.input_parameters()[index];
      const auto mode = argument_mode(formal);
      const auto &type = target.parameters[index];
      const auto reference = ordinary_reference(formal, source, actual);
      if (mode == ArgumentMode::owning_exception) {
        bind_consuming_exception(program, source, actual, type, formal.read_only, loans);
        return {mode, type};
      }
      if (mode == ArgumentMode::owning_region) {
        bind_consuming_region(source, actual, type, formal.read_only, loans);
        return {mode, type};
      }
      const bool prepared_owner = prepares_reference_owner(source, actual, mode);
      if (prepared_owner)
        expect(mode == ArgumentMode::borrowed_read || mode == ArgumentMode::borrowed_ref ||
               (mode == ArgumentMode::borrowed_ptr && actual.prepared_reference),
               source.at, "seed needs a direct ordinary borrow of the prepared reference");
      const bool aggregate_loan = reference_aggregate_loan(program, formal, mode, type);
      const auto ordinal = ordinary_borrow_role(program, target, index, actual, source, aggregate_loan);
      const CheckedArgument argument{mode, type, false, prepared_owner, reference};
      const auto owner = prepared_owner ? std::nullopt : std::optional{single_owner(actual, source.at)};
      record_ordinary_owner(program, target, facts, {ordinal, index, owner, aggregate_loan},
                            argument, false, source.at, loans);
      return argument;
    }

    template<typename Read>
    static CompletedOperand complete_operand_call(const BodyExtraction &extraction, const OwnerFacts &facts,
                                                  const Expression &expr, const OperandCall &call,
                                                  Form::Kind caller, Read read, bool pending) {
      if (const auto *fixed = std::get_if<FixedOperandCall>(&call.target)) {
        const auto &operation = fixed->operation;
        if (fixed->complete_provider_inputs) {
          const auto &native = extraction.declarations_.declarations_.native_operations.at(*operation.native_call);
          auto completed = operation;
          std::map<size_t, size_t> owners;
          for (size_t i = 0; i < call.arguments.size(); ++i) {
            const auto &actual = read(call.arguments[i]);
            if (actual.type == Type::never) return {abrupt_provider_call(std::move(completed))};
            completed.arguments.push_back(bind_provider_argument(facts, native.inputs[i], actual,
                                                                 *native.contract.source, *expr.children[i], owners));
          }
          return {std::move(completed)};
        }
        for (size_t written = 0; written < call.arguments.size(); ++written) {
          const auto &actual = read(call.arguments[written]);
          if (operation.invokes_here && actual.type == Type::never)
            return {abrupt_here_offers(expr, operation, written)};
          const auto i = written_formal(&operation, written);
          if (std::holds_alternative<size_t>(call.arguments[written]))
            takes_value(actual, operation.arguments[i].type, operation.argument(expr, i).at);
        }
        return {operation};
      }
      const auto &methods = std::get<OperandMethodFamily>(call.target);
      const auto &prepared = methods.prepared_loans;
      std::vector<Type> types;
      types.reserve(call.arguments.size());
      for (size_t written = 0; written < call.arguments.size(); ++written) {
        const auto &type = read(call.arguments[written]).type;
        types.push_back(type);
        if (type == Type::never) break;
        const auto i = methods.formal(written);
        const auto &source = methods.argument(expr, i);
        if (pending && !methods.numeric_actuals.contains(i) && bare_numeric_argument(source)) {
          expect(std::ranges::all_of(methods.candidates, [&](size_t id) {
            return extraction.declarations_.method(id).parameters[i] == type;
          }), source.at, "seed needs completed numeric literal dispatch for this argument");
        }
      }
      const bool abrupt = types.back() == Type::never;
      // An incomplete argument list cannot select an overload. The known
      // fixed signature still governs preparation of the reached prefix.
      expect(!abrupt || methods.candidates.size() == 1, expr.at,
             "seed needs one fixed signature for an abruptly prepared call");
      const auto method = abrupt || methods.family->methods.size() == 1 ? methods.candidates.front()
          : rank_overload(extraction.declarations_, expr, methods.family->methods.front(), methods.candidates, types,
                          methods.numeric_actuals.empty() ? nullptr : &methods.numeric_actuals);
      const auto &selected = extraction.declarations_.method(method);
      if (caller == Form::Kind::function && selected.source->kind != Form::Kind::function)
        fail(expr.at, "a function cannot invoke a procedure");

      CheckedOperation operation;
      // A nested call's result carries the owner needed to prepare its loan.
      // Complete the recorded arguments before deriving the callee result and owner layout.
      std::optional<OrdinaryLoans> completed_loans;
      if (methods.complete_loans) completed_loans.emplace();
      if (abrupt) {
        operation.type = Type::never;
        bind_bits_result(selected.result, operation);
        operation.argument_sources.emplace();
        for (size_t written = 0; written < types.size(); ++written)
          operation.argument_sources->push_back(&methods.argument(expr, methods.formal(written)));
      } else {
        operation.argument_sources = methods.argument_sources;
        operation.argument_order = methods.argument_order;
      }
      operation.arguments.resize(types.size());
      for (size_t written = 0; written < types.size(); ++written) {
        const auto i = methods.formal(written);
        auto &argument = operation.arguments[abrupt ? written : i];
        if (prepared && prepared->arguments[i]) {
          argument = *prepared->arguments[i];
          continue;
        }
        const auto &formal = selected.parameters[i];
        const auto &source = methods.argument(expr, i);
        if (const auto numeral = methods.numeric_actuals.find(i); numeral != methods.numeric_actuals.end()) {
          argument = {ArgumentMode::value, formal};
          argument.literal_bits = prepared_numeral(source, numeral->second, formal).integer;
          continue;
        }
        const auto &actual = read(call.arguments[written]);
        if (completed_loans && argument_mode(selected.input_parameters()[i]) != ArgumentMode::value) {
          if (actual.type != Type::never) {
            argument = complete_loan_argument(extraction.declarations_.declarations_, facts, selected, i,
                                              source, actual, *completed_loans);
            continue;
          }
          ordinary_reference(selected.input_parameters()[i], source, actual);
        }
        if (actual.type != Type::never)
          takes_complete_value(extraction.declarations_.declarations_, actual, formal, source.at);
        argument = {ArgumentMode::value, formal};
      }
      if (abrupt) return {std::move(operation)};
      if (selected.caller_result_owner) {
        if (!completed_loans) completed_loans = prepared ? prepared->loans : OrdinaryLoans{};
        bind_caller_result_scope(selected, facts, methods.caller_result_scope.value(), call.deferred, expr.at,
                                 *completed_loans);
      }
      const OrdinaryLoans no_loans;
      const auto &loans = completed_loans ? *completed_loans : prepared ? prepared->loans : no_loans;
      bind_ordinary_result(extraction.declarations_.declarations_, selected, loans, expr.at, operation);
      std::unique_ptr<CompletedCallOwners> owners;
      if (completed_loans) {
        auto allocators = call_allocators(selected, facts, loans);
        owners = std::make_unique<CompletedCallOwners>(
            CompletedCallOwners{std::move(completed_loans->placements), std::move(allocators)});
      }
      return {std::move(operation), method, std::move(owners)};
    }

    static CheckedOperation apply_operand_call(BodyExtraction &extraction, BoundBody &body, const Expression &expr,
                                              const OperandCall &call, CompletedOperand completed) {
      auto &operation = completed.operation;
      if (operation.native_call && operation.type != Type::never) {
        const auto &native = extraction.declarations_.declarations_.native_operations.at(*operation.native_call);
        for (const auto &path : call.replay)
          record_foreign_call(body, native.contract.source->kind, call.deferred_to_supplier, path);
      }
      if (operation.invokes_here)
        record_here_invocation(body, operation, call.replay, call.deferred);
      if (!completed.method) return std::move(operation);
      const auto &methods = std::get<OperandMethodFamily>(call.target);
      extraction.require_callable_body(*completed.method, expr.at, false);
      const auto *placements = completed.owners ? &completed.owners->placements
          : methods.prepared_loans ? &methods.prepared_loans->loans.placements : nullptr;
      const auto callee = placements ? extraction.demand_direct_body(*completed.method, expr.at, *placements)
                                     : extraction.demand_body(*completed.method, expr.at);
      BoundCall edge{&expr, callee, {}};
      if (completed.owners) edge.owners = std::move(completed.owners->allocators);
      else if (methods.prepared_loans) edge.owners = methods.prepared_loans->allocators;
      edge.deferred_to_supplier = call.deferred_to_supplier;
      edge.replay = call.replay;
      if (methods.family->methods.size() != 1) edge.family = methods.family;
      body.calls.push_back(std::move(edge));
      operation.callee = callee;
      return std::move(operation);
    }

    BoundOperand bind_operand_call(const Expression &expr, std::vector<OperandRecipe> &recipes, OperandCall call,
                                  bool deferred = false) {
      auto *fixed = std::get_if<FixedOperandCall>(&call.target);
      auto *operation = fixed ? &fixed->operation : nullptr;
      const auto *native = operation && operation->native_call
          ? &declarations().native_operations.at(*operation->native_call) : nullptr;
      const auto here = fixed && fixed->here ? std::optional{invocation_type(*fixed->here)} : std::nullopt;
      auto *methods = std::get_if<OperandMethodFamily>(&call.target);
      if (methods && std::ranges::any_of(methods->candidates, [&](size_t method) {
            return extraction_.method(method).caller_result_owner.has_value();
          }))
        methods->caller_result_scope = named_owner("", expr.at);
      auto *prepared = methods && methods->prepared_loans ? &*methods->prepared_loans : nullptr;
      const auto *exemplar = methods && (prepared || methods->complete_loans)
          ? &extraction_.declarations_.method(methods->candidates.front()) : nullptr;
      call.deferred_to_supplier = deferred && supplied_group();
      call.deferred = deferred || deferred_binding_limit_;
      std::map<size_t, size_t> owners;
      call.arguments.resize(expr.children.size());
      for (size_t written = 0; written < call.arguments.size(); ++written) {
        const auto i = methods ? methods->formal(written) : written_formal(operation, written);
        const auto &argument = methods ? methods->argument(expr, i) : operation->argument(expr, i);
        if (native && fixed->complete_provider_inputs) {
          const auto &input = native->inputs[i];
          const auto actual = !input.borrows() || (text_type(input.type) && scalar_recipe_site(argument))
              ? bind_scalar_value(argument, recipes) : BoundOperand{&provider_operand(argument, input)};
          call.arguments[written] = actual;
          if (const auto *ready = std::get_if<const CheckedOperation *>(&actual); ready && (*ready)->type == Type::never) {
            call.arguments.resize(written + 1);
            break;
          }
          continue;
        }
        if (!operation) {
          if (methods->candidates.size() == 1) {
            const auto &formal = extraction_.method(methods->candidates.front()).parameters[i];
            if (fixed_function_value(formal)) {
              const auto &input = ordinary_operand(argument, OperandUse::ordinary_argument, &formal);
              call.arguments[written] = &input;
              if (input.type == Type::never) {
                call.arguments.resize(written + 1);
                break;
              }
              continue;
            }
          }
          const Type *array_context = nullptr;
          const auto &site = ungrouped_expression(argument);
          if (static_array_site(site, static_array_element_head(site))) {
            if (methods->candidates.size() != 1)
              implementation_gap(site.at, "array literal dispatch in a delayed operand call");
            const auto &formal = extraction_.method(methods->candidates.front()).parameters[i];
            if (formal.kind == Type::array) array_context = &formal;
          }
          if (const auto numeral = argument_numeral(extraction_.declarations_, argument, methods->candidates, i)) {
            methods->numeric_actuals.emplace(i, *numeral);
            // Fixed-call completion will select the type before materializing the argument.
            static const CheckedOperation untyped;
            call.arguments[written] = &untyped;
            continue;
          }
          if (exemplar && argument_mode(exemplar->input_parameters()[i]) != ArgumentMode::value && methods->complete_loans) {
            const auto mode = argument_mode(exemplar->input_parameters()[i]);
            if (mode == ArgumentMode::owning_exception)
              call.arguments[written] = bind_exception_operand(argument, recipes);
            else if (mode == ArgumentMode::owning_region)
              call.arguments[written] = bind_region_operand(argument, recipes,
                  methods->candidates.size() == 1 ? exemplar->parameters[i].target.get() : nullptr);
            else
              call.arguments[written] = !array_context && loan_recipe_site(argument)
                  ? bind_scalar_value(argument, recipes, OperandUse::ordinary_argument)
                  : BoundOperand{&ordinary_operand(argument, OperandUse::ordinary_argument, array_context)};
          } else if (prepared && argument_mode(exemplar->input_parameters()[i]) != ArgumentMode::value) {
            const auto &actual = argument_mode(exemplar->input_parameters()[i]) == ArgumentMode::owning_region
                ? region_source(argument, methods->candidates.size() == 1 ? exemplar->parameters[i].target.get() : nullptr)
                : ordinary_operand(argument, OperandUse::ordinary_argument, array_context);
            call.arguments[written] = &actual;
            if (actual.type == Type::never) ordinary_reference(exemplar->input_parameters()[i], argument, actual);
            else {
              auto checked = bind_ordinary_argument(*exemplar, i, argument, actual, methods->family->methods.size() == 1,
                                                    false, deferred, prepared->loans);
              if (call.deferred_to_supplier) require_supplier_defer_argument(argument, checked);
              prepared->arguments[i] = std::move(checked);
            }
          } else {
            if (argument.checked_ref_argument)
              fail(*argument.checked_ref_argument, "a checked ref selection requires an ordinary ref formal");
            call.arguments[written] = argument.kind == Kind::symbol ? BoundOperand{&ordinary_operand(argument)}
                                                                   : bind_scalar_value(argument, recipes);
          }
          if (const auto *ready = std::get_if<const CheckedOperation *>(&call.arguments[written]);
              ready && (*ready)->type == Type::never) {
            call.arguments.resize(written + 1);
            break;
          }
          continue;
        }
        auto &formal = operation->arguments[i];
        if (formal.mode != ArgumentMode::value || !scalar_type(formal.type)) {
          const CheckedOperation *actual;
          if (native) {
            const auto &input = native->inputs[i];
            actual = &provider_operand(argument, input);
            formal = bind_provider_argument(extraction_.owner_facts(body_), input, *actual,
                                            *native->contract.source, argument, owners);
          } else {
            const auto owner = formal.mode == ArgumentMode::value ? size_t{0}
                : operation->owner_arguments.at(here->owners[i] - 1);
            actual = &bind_here_operand(argument, fixed->here->inputs[i], owner);
          }
          if (deferred && formal.mode != ArgumentMode::value) require_deferred_loan(*actual, argument.at);
          call.arguments[written] = actual;
          if (here && actual->type == Type::never) {
            call.arguments.resize(written + 1);
            break;
          }
          continue;
        }
        if (argument.kind == Kind::named_argument) fail(argument.at, "an ordered here offer has no named label");
        auto actual = bind_scalar_value(argument, recipes);
        call.arguments[written] = actual;
        if (const auto *ready = std::get_if<const CheckedOperation *>(&actual)) {
          if (here && (*ready)->type == Type::never) {
            call.arguments.resize(written + 1);
            break;
          }
          takes_value(**ready, formal.type, argument.at);
        }
      }
      if (prepared) prepared->allocators = call_allocators(*exemplar, prepared->loans);
      if (operation && call.deferred_to_supplier) require_supplier_defer_arguments(expr, *operation);
      call.replay = replay_inputs(expr.at, deferred);
      if (std::ranges::any_of(call.arguments, [](const auto &operand) { return std::holds_alternative<size_t>(operand); })) {
        recipes.push_back({&expr, std::move(call)});
        return recipes.size() - 1;
      }
      auto completed = complete_operand_call(extraction_, extraction_.owner_facts(body_), expr, call, form_.kind,
          [](const BoundOperand &argument) -> const CheckedOperation & {
            return *std::get<const CheckedOperation *>(argument);
          }, false);
      return &remember(expr, apply_operand_call(extraction_, body_, expr, call, std::move(completed)), deferred);
    }

    template<typename Read>
    static CheckedOperation scalar_node(const Expression &expr, const ScalarOperands &operands, Read read) {
      if (expr.kind == Kind::grouped) return grouped_result(read(operands.inputs.front()));
      if (expr.kind == Kind::block)
        return operand_result(read(operands.inputs.front()));
      if (expr.kind == Kind::typed_expression || expr.kind == Kind::return_tail) {
        CheckedOperation operation;
        if (read(operands.inputs.front()).type == Type::never) operation.type = Type::never;
        return operation;
      }
      if (expr.kind == Kind::predicate_assertion)
        return predicate_assertion(expr, read(operands.inputs.front()).type);
      if (expr.kind == Kind::binary && identity_operation(expr.text)) {
        if (const auto *input = null_test_operand(expr))
          return null_test_result(expr, *input, read(operands.inputs.front()));
        return identity_pair(expr, [&](size_t i) -> const CheckedOperation & { return read(operands.inputs[i]); });
      }
      if (short_circuit(expr))
        return logical_operation(expr, read(operands.inputs[0]).type, read(operands.inputs[1]).type);
      std::vector<Type> types;
      for (const auto &operand : std::span(operands.inputs).first(operands.count)) types.push_back(read(operand).type);
      return scalar_operation(expr, types);
    }

    BoundOperand finish_scalar_node(const Expression &expr, std::vector<OperandRecipe> &recipes,
                                      ScalarOperands operands, OperandUse use = OperandUse::expression) {
      if (std::ranges::any_of(std::span(operands.inputs).first(operands.count), [](const auto &operand) {
            return std::holds_alternative<size_t>(operand);
          })) {
        recipes.push_back({&expr, std::move(operands)});
        return recipes.size() - 1;
      }
      auto operation = scalar_node(expr, operands, [](const BoundOperand &operand) -> const CheckedOperation & {
        return *std::get<const CheckedOperation *>(operand);
      });
      return &remember(expr, std::move(operation), false, use);
    }

    BoundOperand bind_scalar_value(const Expression &expr, std::vector<OperandRecipe> &recipes,
                                   OperandUse use = OperandUse::expression, const Type *context = nullptr) {
      require_executable_expression(expr, use);
      if (c_string_assertion_site(expr)) {
        const auto input = bind_scalar_value(*expr.children.front(), recipes);
        if (const auto *ready = std::get_if<const CheckedOperation *>(&input))
          return &remember(expr, finish_c_string_assertion(expr, **ready));
        recipes.push_back({&expr, CStringAssertion{std::get<size_t>(input)}});
        return recipes.size() - 1;
      }
      if (expr.kind == Kind::binary && identity_operation(expr.text)) {
        if (const auto *input = null_test_operand(expr)) {
          const auto selected = bind_scalar_value(*input, recipes);
          return finish_scalar_node(expr, recipes, {{selected}, 1});
        }
        const auto left = bind_scalar_value(*expr.children[0], recipes);
        if (const auto *ready = std::get_if<const CheckedOperation *>(&left); ready && (*ready)->type == Type::never)
          return finish_scalar_node(expr, recipes, {{left}, 1});
        const auto right = bind_scalar_value(*expr.children[1], recipes);
        return finish_scalar_node(expr, recipes, {{left, right}, 2});
      }
      if (expr.kind == Kind::membership) {
        auto target = bind_membership_target(expr);
        const auto &subject = *expr.children.front();
        const auto input = bind_scalar_value(subject, recipes);
        if (const auto *pending = std::get_if<size_t>(&input)) {
          recipes.push_back({&expr, PreparedMembership{std::move(target), *pending}});
          return recipes.size() - 1;
        }
        return &remember(expr, finish_membership(declarations(), expr, target, *std::get<const CheckedOperation *>(input)));
      }
      if (expr.kind == Kind::make_exception || (expr.kind == Kind::raise && expr.annotation))
        return bind_exception_construction(expr, recipes);
      if (expr.kind == Kind::predicate_assertion) {
        const auto test = bind_scalar_value(*expr.children.front(), recipes);
        return finish_scalar_node(expr, recipes, {{test}, 1});
      }
      if (expr.kind == Kind::case_expression) {
        forget_replay_paths();
        std::vector<OperandRecipe> subject_recipes;
        const auto subject = bind_case_subject(expr, subject_recipes);
        auto selection = std::make_unique<CaseOperand>();
        if (context) selection->numeric_result = *context;
        if (const auto *ready = std::get_if<const CheckedOperation *>(&subject)) selection->subject = *ready;
        else selection->subject = std::move(subject_recipes);
        // Only subject preparation can establish supplies after the case.
        // Its arms bind separately against their original lexical inputs.
        selection->context = *this;
        recipes.push_back({&expr, std::move(selection)});
        return recipes.size() - 1;
      }
      if (expr.kind == Kind::try_scope) return bind_try_operand(expr, recipes, NamedArmResult::none, nullptr, context);
      if (implicit_scope_call(expr)) {
        recipes.push_back({&expr, ScopeResultUse{call_full_scope(expr)}});
        return recipes.size() - 1;
      }
      if (expr.kind == Kind::field) {
        if (expr.text == "size" && selects_host_arguments(*expr.children.front()))
          return &remember(expr, host_argument_count(expr), false, use);
        if (auto root = instance_root(expr)) return &remember(expr, std::move(*root), false, use);
        const auto base = bind_scalar_value(*expr.children.front(), recipes,
            expr.text == "size" ? OperandUse::array_view : OperandUse::raw_slot);
        if (const auto *ready = std::get_if<const CheckedOperation *>(&base))
          return &remember(expr, field(expr, **ready), false, use);
        recipes.push_back({&expr, FieldProjection{std::get<size_t>(base), use}});
        return recipes.size() - 1;
      }
      if (expr.kind == Kind::index) return bind_indexed_read(expr, recipes, use);
      if (constructor_operands(expr) || sum_ctor_site(expr))
        return bind_construction(expr, AggregateTarget::object, recipes, {}, nullptr, use);
      if (transfer_expression(expr) || rebind_recipe_site(expr)) return bind_write(expr, recipes, use);
      if (augmented_transfer(expr)) {
        expect(!expr.scoped && !expr.receiving && expr.children.size() == 2 &&
               expr.children.front()->kind == Kind::alias && expr.children.back()->kind == Kind::transfer,
               expr.at, "seed needs a prepared augmented transfer");
        scopes_.emplace_back();
        extract(*expr.children.front());
        const auto value = bind_scalar_value(*expr.children.back(), recipes);
        scopes_.pop_back();
        return finish_scalar_node(expr, recipes, {{value}, 1});
      }
      if (discarded_operand(expr) || discards_initializer_tail(expr)) {
        const auto &written = *expr.children.front();
        const auto &operand = ungrouped_expression(written);
        if (operand.kind == Kind::make_exception) {
          const auto value = bind_exception_construction(operand, recipes);
          return finish_scalar_node(expr, recipes, {{value}, 1});
        }
        if (operand.kind == Kind::call && !transfer_expression(operand) && !text_operation_site(operand)) {
          auto call = operand_invocation(operand);
          if (!call) return &extract(expr);
          require_executable_expression(operand);
          const auto value = bind_operand_call(operand, recipes, std::move(*call));
          return finish_scalar_node(expr, recipes, {{value}, 1});
        }
        const auto value = bind_scalar_value(written, recipes, OperandUse::discarded);
        return finish_scalar_node(expr, recipes, {{value}, 1});
      }
      if (const auto builtin = text_operation_site(expr)) {
        auto operation = bind_text_operation(expr, *builtin, &recipes);
        if (const auto *pending = std::get_if<size_t>(&operation)) return *pending;
        return &remember(expr, std::move(std::get<CheckedOperation>(operation)));
      }
      if (eager_operator_site(expr)) return &extract(expr, false, false, use);
      if (auto call = operand_invocation(expr)) return bind_operand_call(expr, recipes, std::move(*call));
      const bool grouped = expr.kind == Kind::grouped;
      if (!grouped && !scalar_operator(expr)) return &extract(expr, false, false, use, context);
      ScalarOperands operands{{}, expr.children.size()};
      if (short_circuit(expr)) {
        expect(operands.count == 2, expr.at, "logical operations require two inputs");
        operands.inputs[0] = bind_scalar_value(*expr.children[0], recipes);
        const auto *left = std::get_if<const CheckedOperation *>(&operands.inputs[0]);
        if (left && (*left)->type == Type::never)
          return &remember(expr, abrupt_bits_result(Type::boolean));
        auto after_left = supplied_;
        auto skip = replay_paths_;
        if (skips_logical_rhs(expr)) replay_paths_ = std::vector<ReplayPath>{};
        else if (!left) forget_replay_paths();
        operands.inputs[1] = bind_scalar_value(*expr.children[1], recipes);
        // A possible right operand cannot supply a binding after the join.
        supplied_ = std::move(after_left);
        const auto *right = std::get_if<const CheckedOperation *>(&operands.inputs[1]);
        if (skips_logical_rhs(expr)) replay_paths_ = std::move(skip);
        else if (left && right) join_logical_replay(expr, std::move(skip), (*right)->type);
        else forget_replay_paths();
      } else {
        expect(operands.count && operands.count <= operands.inputs.size(), expr.at,
               "seed needs a unary or binary scalar operand");
        if (!grouped) {
          require_scalar_builtin(expr);
          if (const auto pair = arithmetic_numeral_pair(expr, expr.text))
            return &remember(expr, builtin_arithmetic_pair(expr, expr.text, *pair), false, use);
          if (const auto inputs = bind_builtin_numeric_peer(expr, [&](const Expression &input) {
                return bind_scalar_value(input, recipes);
              }))
            return finish_scalar_node(expr, recipes, *inputs);
        }
        const auto operand_use = grouped && (use == OperandUse::case_subject || use == OperandUse::array_view ||
                                             use == OperandUse::raw_slot || use == OperandUse::reference_binding ||
                                             use == OperandUse::discarded) ? use : OperandUse::expression;
        for (size_t i = 0; i < operands.count; ++i)
          operands.inputs[i] = bind_scalar_value(*expr.children[i], recipes, operand_use, grouped ? context : nullptr);
      }
      return finish_scalar_node(expr, recipes, std::move(operands), use);
    }

    using LocalProgress = std::variant<Type, PendingValue, CaseStatement>;

    BoundOperand bind_try_operand(const Expression &site, std::vector<OperandRecipe> &recipes,
                                   NamedArmResult named_result = NamedArmResult::none, const Type *schema = nullptr,
                                   const Type *context = nullptr) {
      record_open_replay_departure();
      forget_replay_paths();
      require_executable_expression(site);
      recipes.push_back({&site, std::make_unique<TryOperand>(TryOperand{
          *this, named_result, schema ? std::optional<Type>{*schema} : std::nullopt,
          context ? std::optional<Type>{*context} : std::nullopt})});
      return recipes.size() - 1;
    }

    LocalProgress bind_local_declarations(const Expression &group, size_t first, bool resumable = false) {
      for (size_t i = first; i < group.children.size(); ++i) {
        const auto &item = *group.children[i];
        expect(item.kind == Kind::pointer, item.at, "seed needs an initialized local declaration");
        const CheckedOperation *ready = nullptr;
        std::optional<Type> destination;
        if (resumable && !item.receiving && item.children.size() == 1) {
          const auto &initializer = *item.children.front();
          const auto &value = ungrouped_expression(initializer);
          const bool scalar_local = item.declaration_kind == "val" && item.owner_name.empty() && !item.read_only;
          if (scalar_local && item.annotation && (value.kind == Kind::case_expression || value.kind == Kind::try_scope ||
                                                  value.kind == Kind::conditional))
            destination = resolve_annotation(*item.annotation, item.at);
          if (scalar_local && value.kind == Kind::case_expression)
            return CaseStatement{&value, &initializer, nullptr, pending_patterns_.size(),
                                 LocalDeclaration{&group, i, destination}, false, destination};
          const bool construction = construction_site(initializer);
          const bool reference = (item.declaration_kind == "ref" || item.declaration_kind == "ptr") &&
              (construction || value.kind == Kind::index);
          const bool scalar = (scalar_local || item.declaration_kind == "ref" || item.declaration_kind == "ptr") &&
              scalar_recipe_site(initializer) && (!scalar_local || !item.annotation || !implicit_scope_call(initializer));
          if (reference || scalar) {
            std::vector<OperandRecipe> recipes;
            if (reference && construction) destination = sum_destination(item, initializer);
            const auto value = reference && construction
                ? bind_construction(initializer, AggregateTarget::object, recipes, item.owner_name,
                                    destination ? &*destination : nullptr, local_reference_use(item))
                : bind_scalar_value(initializer, recipes, local_reference_use(item), context_type(destination));
            if (const auto *operation = std::get_if<const CheckedOperation *>(&value)) ready = *operation;
            else {
              if (!destination && scalar && item.annotation) destination = resolve_annotation(*item.annotation, item.at);
              return PendingValue{LocalDeclaration{&group, i, std::move(destination)}, std::move(recipes)};
            }
          }
        }
        if (remember(item, declaration(item, group.fixed_binding, ready, destination ? &*destination : nullptr)).type == Type::never)
          return Type{Type::never};
      }
      return Type{Type::void_type};
    }

    static Type bind_borrowed_return(BoundBody &body, const ResultContract &result, BorrowedReturn returned,
                                     const CheckedOperation &source) {
      if (source.type != Type::never)
        check_borrowed_result(result, returned.owner, source, returned.site->children.front()->at);
      auto operation = value_return(*result.type);
      operation.borrowed_result = true;
      operation.regional_borrowed_result = returned.regional;
      if (returned.regional) operation.owners.insert(returned.owner);
      operation.lexical_array_result = returned.lexical_array;
      add_operation(body.instance, *returned.site, std::move(operation));
      return Type::never;
    }

    bool scalar_value_return(const Expression &expr) const {
      const auto &result = result_contract();
      return (expr.kind == Kind::return_value || expr.kind == Kind::return_tail) &&
          expr.children.size() == 1 &&
          (result.type ? result.mode == ResultMode::value &&
                         (scalar_type(*result.type) || *result.type == Type::void_type || *result.type == Type::never)
                       : (open_scope_result() || !body_.outline) &&
                         (expr.kind == Kind::return_value || direct_scope_body() || !body_.outline));
    }

    static Type bind_scalar_return(BoundBody &body, const ResultContract &contract, ScalarReturn returned, const Type &type,
                                   std::vector<ValueReturn> &guarded_returns) {
      const auto &expr = *returned.site;
      if (type == Type::never) {
        CheckedOperation abrupt;
        abrupt.type = Type::never;
        return add_operation(body.instance, expr, std::move(abrupt)).type;
      }
      if (!contract.type) {
        if (expr.kind == Kind::return_tail && type == Type::void_type)
          return add_operation(body.instance, expr, {}).type;
        auto &returns = returned.guarded ? guarded_returns : body.value_returns;
        returns.push_back({&expr, type});
      } else {
        if (*contract.type == Type::never) {
          record_bottom_return(body, type, expr.at);
          if (expr.kind != Kind::return_tail || type != Type::void_type)
            return add_operation(body.instance, expr, value_return(type)).type;
        }
        if (expr.kind == Kind::return_tail && type == Type::void_type) {
          CheckedOperation operation;
          operation.type = type;
          return add_operation(body.instance, expr, std::move(operation)).type;
        }
        const auto &destination = *contract.type;
        expect((type == Type::void_type && destination == Type::void_type) ||
               (scalar_type(type) && transfers_value(type, destination)), expr.children.front()->at,
               "seed needs an admitted value transfer");
        add_operation(body.instance, expr, value_return(destination));
      }
      return Type::never;
    }

    Type bind_ready_scalar_return(ScalarReturn returned, const Type &type) {
      if ((returned.site->kind == Kind::return_value || method_) &&
          (scalar_type(type) || (returned.site->kind == Kind::return_value && type == Type::void_type)))
        record_replay_departure({ReplayCompletion::returned}, replay_paths_);
      return bind_scalar_return(body_, result_contract(), returned, type, guarded_returns_);
    }

    static Type bind_aggregate_return(const CheckedProgram &program, BoundBody &body, const AggregateReturn &returned,
                                      const CheckedOperation &source) {
      if (source.type == Type::never) add_operation(body.instance, *returned.site, abrupt_place());
      else {
        takes_payload(program, source, returned.destination, returned.site->children.front()->at);
        add_operation(body.instance, *returned.site, value_return(returned.destination));
      }
      return Type::never;
    }

    void record_aggregate_return(const CheckedOperation &source) {
      if (source.type == Type::never) return;
      if (source.view && source.targets.contains(null_target)) record_exception_departure(ExceptionCategory::null_pointer);
      record_replay_departure({ReplayCompletion::returned}, replay_paths_);
    }

    static bool check_conditional_test(const Expression &expr, const Type &type) {
      expect(type == Type::boolean || type == Type::never, expr.at, "conditional requires a Boolean operand");
      return type == Type::never;
    }

    static CheckedOperation predicate_assertion(const Expression &expr, const Type &type) {
      if (expr.children.size() > 1)
        implementation_gap(expr.children[1]->at, "quoted assertion messages are outside the seed translation profile");
      const auto &predicate = *expr.children.front();
      expect(type == Type::boolean || type == Type::never, predicate.at, "assert requires a Boolean predicate");
      CheckedOperation op;
      if (type == Type::never) op.type = Type::never;
      else {
        const auto known = boolean_literal(predicate);
        op.check_predicate_assertion = known != true;
        if (known == false) op.type = Type::never;
      }
      return op;
    }

    CheckedOperation statement_result(const CheckedOperation &value, bool final) const {
      CheckedOperation result;
      result.type = value.type;
      if (final && value.aggregate_value()) bind_bits_result(value.operand_type, result);
      if (final && (value.owns_exception_result || value.type.kind == Type::region)) {
        result.owns_exception_result = value.owns_exception_result;
        result.read_only = value.read_only;
      }
      if (final && value.view &&
          (scalar_type(value.type) || value.type == Type::null_ref || value.type.kind == Type::region ||
           (inline_aggregate_type(value.type) && declarations().bits_payload(value.type)) ||
           (text_type(value.type) && value.read_only && value.owners.size() == 1) ||
           native_handle_view(value) || instance_bound_view(value) || here_view_result())) {
        preserve_view(result, value);
        if (value.prepared_reference) result.prepared_reference = CheckedOperation::ProjectReference{value.projects_region()};
      }
      return result;
    }

    bool inferred_conditional_return(const ConditionalStatement &condition) const {
      return condition.returned_by && condition.returned_by->kind == Kind::return_value && !result_contract().type;
    }

    CheckedOperation finish_conditional_statement(const ConditionalStatement &condition, const CheckedOperation &result,
                                                   bool final) {
      if (!condition.returned_by) return statement_result(result, final);
      for (auto *group = condition.returned_by->children.front().get(); group != condition.site;
           group = group->children.front().get()) {
        require_executable_expression(*group);
        remember(*group, grouped_result(result));
      }
      const bool guarded = inferred_conditional_return(condition) &&
          (result_guarded_ || pending_patterns_.size() != condition.patterns_before);
      CheckedOperation end;
      end.type = bind_ready_scalar_return({condition.returned_by, guarded}, result.type);
      return end;
    }

    CheckedOperation finish_abrupt_condition(const ConditionalStatement &condition, bool final) {
      const auto &result = remember(*condition.site, unselected_arm());
      return finish_conditional_statement(condition, result, final);
    }

    CheckedOperation collect_conditional_statement(const ConditionalStatement &condition, bool final) {
      const auto &statement = *condition.site;
      const auto *previous_operand = return_operand_;
      if (inferred_conditional_return(condition)) return_operand_ = &statement;
      const auto &result = remember(statement, bind_conditional_arms(statement, false, condition.discard_result,
                                                                     condition.discard_guard, context_type(condition.numeric_result)));
      return_operand_ = previous_operand;
      return finish_conditional_statement(condition, result, final);
    }

    using CaseProgress = std::variant<CheckedOperation, PendingValue, CaseBlock, LocalDeclaration>;

    CaseProgress finish_case_statement(const CaseStatement &selection, CheckedOperation operation, bool final) {
      const auto &site = *selection.site;
      const auto *returned = selection.returned_by;
      const auto &result = remember(site, std::move(operation));
      for (auto *group = selection.value; group != &site; group = group->children.front().get()) {
        require_executable_expression(*group);
        remember(*group, grouped_result(result));
      }
      if (selection.local) return *selection.local;
      if (selection.operand) return operand_result(result);
      if (!returned) return statement_result(result, final);
      const auto &contract = result_contract();
      if (result.type == Type::never) {
        remember(*returned, value_return(contract.type.value_or(Type::void_type)));
        return statement_result(result, final);
      }
      const bool guarded = !contract.type && (result_guarded_ || selection.patterns_before != pending_patterns_.size());
      CheckedOperation end;
      end.type = bind_ready_scalar_return({returned, guarded}, result.type);
      return end;
    }

    CaseProgress collect_case_arms(const CaseStatement &selection, CaseScan scan, bool final, bool abrupt_guard = false) {
      const bool allow_scope = scan.allow_scope;
      const auto *previous_operand = return_operand_;
      if (selection.returned_by && !result_contract().type) return_operand_ = selection.site;
      auto progress = bind_case_arms(std::move(scan), &selection, abrupt_guard);
      return_operand_ = previous_operand;
      if (auto *pending = std::get_if<PendingValue>(&progress)) return std::move(*pending);
      if (auto *arm = std::get_if<CaseBlock>(&progress)) return std::move(*arm);
      auto &bound = std::get<CaseScan>(progress);
      auto &input = bound.input;
      if ((selection.local || selection.operand) && std::ranges::any_of(input.arms, [](const CaseArm &arm) {
            return std::holds_alternative<ScopeResultUse>(arm.result);
          }))
        return PendingValue{CaseResultDemand{selection, std::move(input)}, {}};
      if (selection.returned_by && allow_scope) {
        record_case_return(*selection.returned_by, std::move(input));
        CheckedOperation end;
        end.type = Type::never;
        return end;
      }
      return finish_case_statement(selection, complete_bound_case(std::move(bound)), final);
    }

    CaseProgress collect_case_statement(const CaseStatement &selection, const CheckedOperation &subject, bool final) {
      if (subject.type == Type::never) {
        CheckedOperation operation;
        operation.type = Type::never;
        return finish_case_statement(selection, std::move(operation), final);
      }
      const auto *returned = selection.returned_by;
      const bool allow_scope = selection.local || selection.operand ||
          (returned && returned->kind == Kind::return_value && returned_case_with_scopes(*selection.value));
      const auto *result_context = returned ? return_context() : context_type(selection.numeric_result);
      return collect_case_arms(selection, start_case(*selection.site, subject, allow_scope, result_context), final);
    }

    BoundOperand bind_case_subject(const Expression &site, std::vector<OperandRecipe> &recipes) {
      const auto &subject = *site.children.front();
      return scalar_recipe_site(subject) ? bind_scalar_value(subject, recipes, OperandUse::case_subject)
                                         : BoundOperand{&extract(subject, false, false, OperandUse::case_subject)};
    }

    CaseProgress prepare_case_statement(const CaseStatement &selection, bool final) {
      require_executable_expression(*selection.site);
      std::vector<OperandRecipe> recipes;
      const auto subject = bind_case_subject(*selection.site, recipes);
      if (const auto *ready = std::get_if<const CheckedOperation *>(&subject))
        return collect_case_statement(selection, **ready, final);
      forget_replay_paths();
      return PendingValue{selection, std::move(recipes)};
    }

    static bool ordinary_block(const Expression &expr) {
      return expr.kind == Kind::block && !expr.scoped && !expr.receiving && !augmented_transfer(expr);
    }

    bool resumable_arms(const Expression &expr) const {
      if (expr.kind != Kind::conditional || !ordinary_block(*expr.children[1]) || !ordinary_block(*expr.children[2]))
        return false;
      const auto &test = *expr.children.front();
      // An inferred payload match has its own continuation after result sealing.
      return !awaits_return_pattern(test);
    }

    const ProtectedBlock *protected_result_arm() const {
      const auto *arm = std::get_if<ProtectedBlock>(&blocks_.back().exit);
      if (!arm || arm->statement->kind != Kind::try_scope) return nullptr;
      const auto &clause = *arm->statement->children.at(arm->clause);
      return arm->clause == 0 || clause.kind == Kind::handler ? arm : nullptr;
    }

    CheckedOperation bind_block_statements(const Expression &expr, size_t first, bool discard_iteration_result,
                                           BlockPause *pause = nullptr, const Type *result_context = nullptr) {
      CheckedOperation op;
      for (size_t i = first; i < expr.children.size(); ++i) {
        const auto &item = *expr.children[i];
        require_return_destination(item);
        if (pause && method_ && &expr == form_.body.get() &&
            (item.kind == Kind::pointer_group || item.kind == Kind::region_binding))
          body_.direct_capture_bindings.push_back(&item);
        if (return_patterns_ && !return_patterns_->in_suffix &&
            return_patterns_->patterns[return_patterns_->next - 1].prepared_return == &item) {
          const auto &value = body_.instance.operations.at(item.children.front().get());
          if (inspects_supplier_return()) {
            const auto type = *supplier_result().type;
            takes_complete_value(*item.children.front(), value, type);
            auto returned = value_return(type);
            returned.here_exit = HereExit::return_supplier;
            op.type = remember(item, std::move(returned)).type;
          } else {
            op.type = bind_ready_scalar_return({&item, false}, value.type);
          }
          break;
        }
        const auto &statement = item.kind == Kind::return_tail ? *item.children.front() : item;
        const bool procedure_statement = form_.ordinary_procedure() && &expr == form_.body.get();
        const bool intermediate = i + 1 < expr.children.size();
        const auto *numeric_result = scalar_value_return(item) ? return_context() : intermediate ? nullptr : result_context;
        const auto *result_arm = pause && !intermediate && !discard_iteration_result ? protected_result_arm() : nullptr;
        if (pause) {
          const auto &expression = ungrouped_expression(statement);
          if (expression.loop()) {
            pause->next = LoopSite{&item, &expression};
            pause->next_statement = i + 1;
            break;
          }
          if (expression.kind == Kind::try_scope && expression.binding != "fallback") {
            auto named_result = result_arm ? result_arm->named_result : NamedArmResult::none;
            auto schema = result_arm ? result_arm->region_schema : std::nullopt;
            if (item.kind == Kind::return_tail) {
              if (result_contract().owns_exception()) named_result = NamedArmResult::exception;
              if (result_contract().owns_region()) {
                named_result = NamedArmResult::region;
                schema = *result_contract().type->target;
              }
            }
            TrySite attempt{&item, &expression, named_result, std::move(schema)};
            if (numeric_result) attempt.numeric_result = *numeric_result;
            pause->next = std::move(attempt);
            pause->next_statement = i + 1;
            break;
          }
        }
        if (pause && (ordinary_block(item) ||
                      (item.kind == Kind::deferred && item.children.front()->kind == Kind::block && !supplied_group()))) {
          pause->next = &item;
          pause->next_statement = i + 1;
          break;
        }
        if (pause && statement.kind == Kind::pointer_group) {
          require_executable_expression(item);
          if (&statement != &item) require_executable_expression(statement);
          auto progress = bind_local_declarations(statement, 0, true);
          if (const auto *completed = std::get_if<Type>(&progress)) {
            op.type = finish_local_group(item, statement, *completed).type;
            if (op.type == Type::never) break;
            continue;
          }
          if (auto *pending = std::get_if<PendingValue>(&progress)) pause->next = std::move(*pending);
          else pause->next = std::move(std::get<CaseStatement>(progress));
          pause->next_statement = i + 1;
          break;
        }
        if (pause)
          if (const auto use = owning_operand_use(item)) {
            require_executable_expression(item);
            std::vector<OperandRecipe> recipes;
            const auto &input = ungrouped_expression(*item.children.front());
            const auto *initializer = item.kind == Kind::raise ? plain_throw_initializer(input) : nullptr;
            if (item.kind == Kind::raise && input.kind == Kind::call && !initializer) require_throw_call_cause(input);
            const bool region = item.kind == Kind::region_binding || use->region_symbol ||
                                (use->result && use->result->owns_region());
            std::optional<Type> local_schema;
            if (item.kind == Kind::region_binding && item.annotation && item.annotation->target)
              local_schema = resolve_annotation(*item.annotation->target, item.at);
            const Type *schema = local_schema ? &*local_schema
                : use->region_symbol ? declarations().symbols.at(*use->region_symbol).type->target.get()
                : region && use->result ? use->result->type->target.get() : nullptr;
            const auto source = region ? bind_region_operand(input, recipes, schema)
                                       : bind_exception_operand(input, recipes, initializer);
            if (const auto *ready = std::get_if<const CheckedOperation *>(&source)) {
              op = remember(item, finish_owning_operand_use(*use, **ready));
              if (op.type == Type::never) break;
              continue;
            }
            pause->next = PendingValue{*use, std::move(recipes)};
            pause->next_statement = i + 1;
            break;
          }
        if (pause && !supplied_group() && (item.kind == Kind::return_value || item.kind == Kind::return_tail) &&
            item.children.size() == 1 &&
            (braced_construction_site(*item.children.front()) || sum_ctor_site(*item.children.front()) ||
             ungrouped_expression(*item.children.front()).kind == Kind::try_scope)) {
          const auto &contract = result_contract();
          if (contract.mode == ResultMode::value && contract.type && inline_aggregate_type(*contract.type)) {
            require_executable_expression(item);
            const AggregateReturn returned{&item, *contract.type};
            const auto &source = *item.children.front();
            std::vector<OperandRecipe> recipes;
            const auto value = ungrouped_expression(source).kind == Kind::try_scope
                ? bind_scalar_value(source, recipes)
                : bind_construction(source, AggregateTarget::object, recipes, {}, &*contract.type);
            if (const auto *ready = std::get_if<const CheckedOperation *>(&value)) {
              op.type = bind_aggregate_return(declarations(), body_, returned, **ready);
              record_aggregate_return(**ready);
            } else {
              pause->next = PendingValue{returned, std::move(recipes)};
              pause->next_statement = i + 1;
            }
            break;
          }
        }
        if (pause && !supplied_group() && result_contract().borrowed() &&
            (item.kind == Kind::return_value || item.kind == Kind::return_tail) && item.children.size() == 1) {
          const auto &input = *item.children.front();
          const bool construction = braced_construction_site(input) || constructor_operands(input);
          if (construction || (loan_recipe_site(input) && scalar_recipe_site(input))) {
            require_executable_expression(item);
            const auto &contract = result_contract();
            const auto returned = prepare_borrowed_return(item, contract, input.at);
            std::vector<OperandRecipe> recipes;
            const auto value = construction
                ? bind_construction(input, AggregateTarget::object, recipes, {}, &*contract.type)
                : bind_scalar_value(input, recipes);
            if (const auto *ready = std::get_if<const CheckedOperation *>(&value)) {
              if ((*ready)->type != Type::never) record_open_replay_departure();
              op.type = bind_borrowed_return(body_, contract, returned, **ready);
            } else {
              pause->next = PendingValue{returned, std::move(recipes)};
              pause->next_statement = i + 1;
            }
            break;
          }
        }
        const auto *returned = pause && !supplied_group() && scalar_value_return(item) ? item.children.front().get() : nullptr;
        const auto &written = returned ? *returned : item;
        const auto &selection = ungrouped_expression(written);
        if (pause && selection.kind == Kind::case_expression) {
          require_executable_expression(item);
          CaseStatement choice{&selection, &written, returned ? &item : nullptr, pending_patterns_.size()};
          if (numeric_result) choice.numeric_result = *numeric_result;
          pause->next = std::move(choice);
          pause->next_statement = i + 1;
          break;
        }
        if (returned && !implicit_scope_call(*returned) && scalar_recipe_site(*returned)) {
          require_executable_expression(item);
          const bool inferred = item.kind == Kind::return_value && !result_contract().type;
          const auto before = pending_patterns_.size();
          const auto *previous_operand = return_operand_;
          if (inferred) return_operand_ = &ungrouped_expression(*item.children.front());
          std::vector<OperandRecipe> recipes;
          const auto value = bind_scalar_value(*item.children.front(), recipes, OperandUse::expression, numeric_result);
          return_operand_ = previous_operand;
          const ScalarReturn returned{&item, inferred && (result_guarded_ || pending_patterns_.size() != before)};
          if (const auto *ready = std::get_if<const CheckedOperation *>(&value))
            op.type = bind_ready_scalar_return(returned, (*ready)->type);
          else {
            pause->next = PendingValue{returned, std::move(recipes)};
            pause->next_statement = i + 1;
          }
          break;
        }
        const auto &conditional = returned ? ungrouped_expression(*returned) : item;
        const bool suspendable_arms = pause && resumable_arms(conditional);
        const bool scalar_test = pause && conditional.kind == Kind::conditional &&
            scalar_recipe_site(*conditional.children.front());
        if (suspendable_arms || scalar_test) {
          require_executable_expression(item);
          if (&conditional != &item) require_executable_expression(conditional);
          ConditionalStatement condition{
              &conditional, returned ? &item : nullptr, pending_patterns_.size(),
              !returned && (discard_iteration_result || (intermediate && guarded_full_scope(item))),
              !returned && intermediate && item.braced_if_with_empty_alternative()};
          if (numeric_result) condition.numeric_result = *numeric_result;
          if (conditional.children.front()->kind == Kind::return_test) {
            pause->next = condition;
            pause->next_statement = i + 1;
            break;
          }
          const auto *previous_operand = return_operand_;
          if (inferred_conditional_return(condition)) return_operand_ = &conditional;
          std::vector<OperandRecipe> recipes;
          const BoundOperand test = scalar_test ? bind_scalar_value(*conditional.children.front(), recipes)
                                                 : &operand(conditional, 0);
          return_operand_ = previous_operand;
          if (const auto *ready = std::get_if<const CheckedOperation *>(&test)) {
            if (check_conditional_test(conditional, (*ready)->type)) {
              op = finish_abrupt_condition(condition, !intermediate);
              break;
            }
            if (!suspendable_arms) {
              op = collect_conditional_statement(condition, !intermediate);
              if (op.type == Type::never) break;
              continue;
            }
            pause->next = condition;
          } else pause->next = PendingValue{condition, std::move(recipes)};
          pause->next_statement = i + 1;
          break;
        }
        if (pause) {
          std::vector<OperandRecipe> recipes;
          if (item.kind == Kind::deferred && item.children.front()->kind == Kind::call) {
            const auto &invocation = *item.children.front();
            if (auto call = operand_invocation(invocation, true)) {
              require_executable_expression(item);
              require_defer_registration(item);
              require_executable_expression(invocation);
              const auto *outer = std::exchange(replay_defer_call_, &item);
              const auto prepared = bind_operand_call(invocation, recipes, std::move(*call), true);
              replay_defer_call_ = outer;
              if (const auto *ready = std::get_if<const CheckedOperation *>(&prepared)) {
                op = finish_deferred_call(item, **ready);
                if (op.type == Type::never) break;
                continue;
              }
              pause->next = PendingValue{DeferredStatement{&item}, std::move(recipes)};
              pause->next_statement = i + 1;
              break;
            }
          }
          std::optional<BoundOperand> value;
          const auto &operand = ungrouped_expression(item);
          if (result_arm) value = bind_protected_owner(item, recipes, result_arm->named_result,
              result_arm->region_schema ? &*result_arm->region_schema : nullptr);
          const bool scope_value = !intermediate && !discard_iteration_result && !procedure_statement &&
              !(supplied_group() && &expr == form_.body.get()) && implicit_scope_call(operand);
          if (!value) {
            if (operand_statement(item) || (!intermediate && scalar_operator(operand)) || scope_value ||
                (discards_initializer_tail(item) && scalar_recipe_site(statement)))
              value = bind_scalar_value(item, recipes, intermediate && operand.kind == Kind::rebind
                                                         ? OperandUse::discarded : OperandUse::expression);
            else if (auto call = operand_invocation(item)) {
              require_executable_expression(item);
              value = bind_operand_call(item, recipes, std::move(*call));
            }
          }
          if (value) {
            if (const auto *ready = std::get_if<const CheckedOperation *>(&*value)) {
              op = statement_result(**ready, !intermediate);
              if (op.type == Type::never) break;
              continue;
            }
            pause->next = PendingValue{StatementValue{}, std::move(recipes)};
            pause->next_statement = i + 1;
            break;
          }
        }
        const auto ordinal = pending_patterns_.size();
        if ((intermediate || discard_iteration_result || procedure_statement) && implicit_scope_call(item)) {
          require_executable_expression(item);
          call_full_scope(item);
          op.type = Type::void_type;
          continue;
        }
        if (!intermediate && &expr == form_.body.get() && supplied_group() && implicit_scope_call(item)) {
          const auto &result = result_contract();
          expect(result.mode == ResultMode::value, item.at, "seed needs scalar feedback from an immediate full scope");
          prepare_scope_value(item, *result.type);
          body_.scope_feedback = &item;
          return op;
        }
        if (intermediate && item.kind == Kind::call) {
          require_executable_expression(item);
          auto call_operation = call(item, CallSite::statement);
          // Later statements consume no result from a pending call.
          if (!call_operation) {
            record_open_replay_departure();
            continue;
          }
          op.type = remember(item, std::move(*call_operation)).type;
        } else {
          const bool discard = discard_iteration_result || (intermediate &&
              (guarded_full_scope(item) || ungrouped_expression(item).kind == Kind::make_exception));
          const auto *outer = deferred_statement_;
          if (&expr == discarded_defer_block_) deferred_statement_ = &item;
          const auto &result = extract(item, discard,
                                       intermediate && item.braced_if_with_empty_alternative(),
                                       intermediate && ungrouped_expression(item).kind == Kind::rebind
                                           ? OperandUse::discarded : OperandUse::expression,
                                       intermediate ? nullptr : result_context);
          deferred_statement_ = outer;
          if (ordinal < pending_patterns_.size()) {
            auto &pattern = pending_patterns_[ordinal];
            if (pattern.conditional == &item && pattern.continuation == &expr) {
              pattern.next_statement = i + 1;
              break;
            }
          }
          op = statement_result(result, !intermediate);
        }
        if (op.type == Type::never) break;
      }
      return op;
    }

    // Retain the operand check for a literal-excluded return without
    // letting it determine the type of a different path.
    void finish_arm_returns(const Expression &test, bool positive, size_t first) {
      if (body_.outline || result_contract().type || boolean_literal(test) != !positive) return;
      for (size_t i = first; i < body_.value_returns.size(); ++i)
        body_.value_returns[i].excluded = true;
    }

    CheckedOperation bind_conditional_arms(const Expression &expr, bool returning, bool discard_result,
                                           bool discard_guard, const Type *result_context = nullptr) {
      const auto &test = *expr.children.front();
      CheckedOperation op;
      if (returning) scopes_.emplace_back();
      else enter_group(*expr.children[1]);
      const bool possible = !returning || remember(test, bind_return_test(test)).return_test->possible;
      if (discard_result && guarded_full_scope(expr)) {
        if (possible) {
          const auto &call = *expr.children[1];
          require_executable_expression(call);
          // The ignored statement result needs no callee type during extraction.
          call_full_scope(call);
        }
        scopes_.pop_back();
        extract(*expr.children[2]);
        return op;
      }
      auto after_test = supplied_;
      auto before_arms = replay_paths_;
      const auto bind_arm = [&](const Expression &arm) -> const CheckedOperation & {
        const auto first = body_.value_returns.size();
        const auto &answer = extract(arm, discard_result, false, OperandUse::expression, result_context);
        finish_arm_returns(test, &arm == expr.children[1].get(), first);
        return answer;
      };
      const auto &yes = possible ? bind_arm(*expr.children[1]) : unselected_arm();
      scopes_.pop_back();
      auto after_yes = std::exchange(supplied_, std::move(after_test));
      auto yes_paths = std::exchange(replay_paths_, std::move(before_arms));
      enter_group(*expr.children[2]);
      const auto &no = bind_arm(*expr.children[2]);
      scopes_.pop_back();
      return join_conditional_arms(expr, yes, no, std::move(after_yes), std::move(yes_paths),
                                   discard_result || discard_guard);
    }

    static const CheckedOperation &unselected_arm() {
      static const auto unreachable = [] {
        CheckedOperation op;
        op.type = Type::never;
        return op;
      }();
      return unreachable;
    }

    CheckedOperation join_conditional_arms(const Expression &expr, const CheckedOperation &yes,
                                           const CheckedOperation &no, SymbolBindings after_yes,
                                           ReplayPaths yes_paths, bool discard_result) {
      if (!discard_result && !result_contract().type && !body_.outline) {
        // A pending direct self call contributes no type at a choice.
        const auto complete_arm = [&](const Expression &arm, const Type &other) {
          if (!scalar_type(other)) return;
          const auto &tail = case_guard_result(arm);
          if (tail.kind != Kind::call) return;
          auto &call = body_.instance.operations.at(&tail);
          if (call.callee != id_ || call.type != Type::void_type) return;
          call.type = other;
          body_.instance.operations.at(&arm).type = other;
        };
        if (yes.type == Type::void_type) complete_arm(*expr.children[1], no.type);
        if (no.type == Type::void_type) complete_arm(*expr.children[2], yes.type);
      }
      if (!discard_result && (yes.type == Type::boolean || no.type == Type::boolean)) {
        const auto remember_guard_result = [&](ReplayPaths &paths, const Expression &arm) {
          const auto in_guard = [&](const ReplayPath &path) {
            return !path.case_guards.empty() && path.case_guards.back().result_site == &expr;
          };
          if (std::ranges::none_of(paths, in_guard)) return;
          const auto literal = boolean_literal(case_guard_result(arm));
          if (!literal) return;
          for (auto &path : paths)
            if (in_guard(path)) path.case_guards.back().result = literal;
        };
        if (yes.type == Type::boolean) remember_guard_result(yes_paths, *expr.children[1]);
        if (no.type == Type::boolean) remember_guard_result(replay_paths_, *expr.children[2]);
      }
      if (no.type == Type::never) {
        supplied_ = std::move(after_yes);
        replay_paths_ = std::move(yes_paths);
      } else if (yes.type != Type::never) {
        std::erase_if(supplied_, [&](size_t symbol) { return !after_yes.contains(symbol); });
        replay_paths_ = join_replay_paths(std::move(yes_paths), std::move(replay_paths_));
      }
      CheckedOperation op;
      if (discard_result) {
        op.type = yes.type == Type::never && no.type == Type::never ? Type::never : Type::void_type;
        return op;
      }
      if ((scalar_type(yes.type) || yes.type == Type::never || yes.type == Type::null_ref) &&
          (scalar_type(no.type) || no.type == Type::never || no.type == Type::null_ref))
        return join_bits_arms(expr, yes, no);
      expect(yes.type == no.type || yes.type == Type::never || no.type == Type::never,
             expr.at, "seed needs compatible conditional results");
      const auto &completes = yes.type == Type::never ? no : yes;
      const auto &other = yes.type == Type::never ? yes : no;
      op.type = completes.type;
      if (completes.view && (other.type == Type::never || (other.view && other.owners == completes.owners))) {
        const bool instance_view = instance_bound_view(completes) &&
            (other.type == Type::never || instance_bound_view(other));
        if (text_type(op.type) && completes.read_only && completes.owners.size() == 1 &&
            (other.type == Type::never || other.read_only))
          preserve_view(op, completes);
        else if (instance_view || here_view_result() ||
                 (native_handle_view(completes) && (other.type == Type::never || native_handle_view(other)))) {
          preserve_view(op, completes);
          if (other.type != Type::never) {
            op.read_only |= other.read_only;
            op.targets.insert(other.targets.begin(), other.targets.end());
            if (instance_view) op.nullable_view |= other.nullable_view;
          }
        }
      }
      return op;
    }

    static CheckedOperation while_header(const Expression &loop, const Type &type) {
      if (type == Type::never) return abrupt_place();
      expect(type == Type::boolean, loop.children[0]->at, "while requires a bool condition");
      return {};
    }

    CheckedOperation prepare_loop_header(const Expression &expr) {
      if (expr.kind != Kind::while_loop && !expr.range_uses_selector)
        return range_header(range_bounds(expr));
      const auto &first = operand(expr, 0);
      if (first.type == Type::never) return operand_result(first);
      if (expr.kind == Kind::while_loop) return while_header(expr, first.type);
      return selector_range_header(expr, first.type);
    }

    static CheckedOperation range_header(const Type &coordinate) {
      CheckedOperation op;
      if (coordinate == Type::never) op.type = Type::never;
      else op.operand_type = coordinate;
      return op;
    }

    CheckedOperation authored_iteration(const Expression &loop, const Type &type) {
      const auto &program = declarations();
      std::optional<Type> item;
      const auto consider = [&](size_t parent) {
        const auto &application = program.abstract_types.at(parent).application;
        if (!application || application->identity != program.iterable_template) return;
        if (item && *item != application->parameters.front())
          implementation_gap(loop.at, "multiple applicable Iterable contracts");
        item = application->parameters.front();
      };
      if (text_type(type)) {
        for (auto parent : names().string_parents) consider(parent);
      } else if (type.kind == Type::array) {
        if (auto parent = program.arrays.at(type.identity).applied_parent) consider(*parent);
      } else {
        for (auto parent : program.schemas.at(type.identity).abstract_parents) consider(parent);
      }
      const auto &source = *loop.children.front();
      if (!item || !scalar_type(*item)) implementation_gap(source.at, "expected an Iterable with a scalar item");
      auto sites = std::make_shared<CursorCalls>();
      const auto bind = [&](Expression &site, const char *name, const Expression &receiver) -> const CheckedOperation & {
        const auto &actual = body_.instance.operations.at(&receiver);
        const auto *member = actual.type.kind == Type::lexical_record ? view_member(actual.type, name)
                             : text_type(actual.type) ? text_member(Type::string, name)
                             : product_member(actual.type, name);
        if (!member || member->methods.size() != 1) implementation_gap(source.at, "expected one cursor method");
        site.kind = Kind::call;
        site.at = source.at;
        site.text = name;
        auto operation = call(site, CallSite::value, &actual, &receiver, member);
        if (!operation) implementation_gap(source.at, "cursor method needs a declared result");
        return remember(site, std::move(*operation));
      };
      const auto &cursor = bind(sites->acquire, "iter", source);
      if (!cursor.fresh_view || bind(sites->test, "has_current", sites->acquire).type != Type::boolean ||
          bind(sites->read, "current", sites->acquire).type != *item ||
          bind(sites->advance, "advance", sites->acquire).type != Type::void_type)
        implementation_gap(source.at, "cursor methods outside the scalar iteration profile");
      CheckedOperation op;
      op.operand_type = *item;
      op.cursor_calls = std::move(sites);
      return op;
    }

    CheckedOperation selector_range_header(const Expression &loop, const Type &type) {
      if (type == Type::never) return abrupt_place();
      if (text_type(type) || (type.kind == Type::array && product_member(type, "iter")))
        return authored_iteration(loop, type);
      if (type.kind == Type::array) {
        const auto &source = body_.instance.operations.at(loop.children.front().get());
        const auto &array = declarations().arrays.at(type.identity);
        expect(source.view && source.readiness != PayloadReadiness::raw_elements &&
                   !source.targets.contains(null_target), loop.at, "array traversal requires a readable array");
        CheckedOperation op;
        op.operand_type = array.element;
        if (array.storage != PlaceKind::value) {
          if (array.element.kind != Type::product || source.owners.size() != 1 ||
              owner_placement(*source.owners.begin()) != OwnerPlacement::region)
            implementation_gap(loop.at, "array traversal needs a stored regional product selection");
          op.regional_storage = true;
        } else if (!scalar_type(array.element) && !text_type(array.element)) {
          implementation_gap(loop.at, "array traversal with this element contract");
        } else if (text_type(array.element)) {
          expect(source.owners.contains(static_literal_owner), loop.at, "seed needs static array text");
        }
        return op;
      }
      if (type.kind == Type::product && !declarations().bounded_range(type) && !declarations().slice_value(type))
        return authored_iteration(loop, type);
      expect(declarations().bounded_range(type) || declarations().slice_value(type), loop.children[0]->at,
             "range loop requires a Range or fully bounded Slice");
      const auto &fields = declarations().schemas.at(type.identity).fields;
      expect(fields[0].type != Type::boolean && fields[1].type != Type::boolean, loop.children[0]->at,
             "resolve an open Slice before iterating it");
      CheckedOperation op;
      op.operand_type = fields[0].type;
      return op;
    }

    using LoopProgress = std::variant<PendingValue, CheckedOperation>;

    LoopProgress bind_loop_header(LoopOperand bound, std::optional<Type> completed = {}) {
      while (true) {
        if (!completed) {
          const auto &source = bound.operand();
          std::vector<OperandRecipe> recipes;
          const BoundOperand value = scalar_recipe_site(source) ? bind_scalar_value(source, recipes) : &extract(source);
          const auto *ready = std::get_if<const CheckedOperation *>(&value);
          if (!ready) return PendingValue{std::move(bound), std::move(recipes)};
          completed = (*ready)->type;
        }
        if (bound.site.loop->kind == Kind::while_loop) return while_header(*bound.site.loop, *completed);
        if (bound.site.loop->range_uses_selector) return selector_range_header(*bound.site.loop, *completed);
        if (bound.contextual_bound()) return range_header(complete_range_peer(*bound.site.loop, *completed));
        if (bound.lower && *completed != Type::never)
          return range_header(range_coordinate(*bound.site.loop, *bound.lower, *completed));
        if (*completed == Type::never) {
          CheckedOperation op;
          op.type = Type::never;
          return op;
        }
        bound.lower = std::exchange(completed, std::nullopt);
      }
    }

    std::optional<std::uint64_t> range_literal(const Expression &written) const {
      const auto &site = ungrouped_expression(written);
      const auto &operation = body_.instance.operations.at(&site);
      if (operation.scalar_literal && integral(operation.type)) return operation.integer;
      if (site.kind != Kind::unary || site.text != "-") return {};
      if (operation.builtin != BuiltinOperation::unary || operation.type != Type::integer) return {};
      const auto &operand = ungrouped_expression(*site.children.front());
      if (operand.kind == Kind::integer) return std::uint64_t{0} - body_.instance.operations.at(&operand).integer;
      return {};
    }

    std::optional<std::uint64_t> range_count(const Expression &range, Type type) const {
      const auto first = range_literal(*range.children[0]), last = range_literal(*range.children[1]);
      if (!first || !last) return {};
      const bool nonempty = type == Type::integer
          ? std::bit_cast<std::int64_t>(*first) < std::bit_cast<std::int64_t>(*last) : *first < *last;
      return nonempty ? *last - *first : 0;
    }

    void start_range_arm(const LoopBlock &state, bool reached, bool repeating = false) {
      replay_paths_ = reached ? state.inputs : ReplayPaths{};
      for (size_t i = 0; i < replay_paths_.size(); ++i) {
        auto &path = replay_paths_[i];
        path.iteration_inputs.push_back(i);
        if (repeating) path.cleanup = 0;
      }
      // Local transfers need a destination even without an enclosing collector.
      replay_departures_.emplace();
    }

    void restore_iteration_bindings(const LoopBlock &state, ReplayPaths &paths) {
      for (auto &path : paths) {
        const auto &entry = state.inputs.at(path.iteration_inputs.back());
        path.iteration_inputs.pop_back();
        // The arm cannot install directly. A nested full scope restores its
        // own bindings. Keep the reached guard and successful registrations.
        path.supplied = entry.supplied;
        path.local = entry.local;
        path.complete_selectors = entry.complete_selectors;
      }
    }

    void finish_range_arm(LoopBlock &state, bool completes) {
      if (completes) restore_iteration_bindings(state, replay_paths_);
      else replay_paths_.clear();
      if (state.parent_departures)
        for (auto &[departure, paths] : *replay_departures_) {
          restore_iteration_bindings(state, paths);
          add_departure(*state.parent_departures, departure, std::move(paths));
        }
    }

    void complete_range_registrations(const LoopBlock &state, bool completes) {
      // Collect the relative successful histories for each incoming path.
      // An abrupt iteration contributes its own prefix after those of any
      // completed iterations. All indices refer to already recorded steps.
      std::vector<size_t> iterations;
      for (size_t i = 0; i < state.inputs.size(); ++i) {
        iterations.push_back(body_.cleanup_iterations.size());
        body_.cleanup_iterations.emplace_back();
      }
      if (completes)
        for (const auto &path : replay_paths_)
          body_.cleanup_iterations[iterations[path.iteration_inputs.back()]].push_back({path.cleanup, path.guard});

      const auto attach = [&](ReplayPath &path, bool prefix) {
        const auto input = path.iteration_inputs.back();
        const auto earlier = state.inputs[input].cleanup;
        const auto iteration = iterations[input];
        const auto &normal = body_.cleanup_iterations[iteration];
        const auto count = *state.count - 1;
        const auto partial = path.cleanup;
        if (!partial && (!count || std::ranges::all_of(normal,
              [](const CleanupAlternative &alternative) { return alternative.history == 0; }))) {
          path.cleanup = earlier;
          return;
        }
        body_.cleanup_steps.emplace_back(CleanupRepeat{earlier, partial, iteration, count, prefix});
        path.cleanup = body_.cleanup_steps.size();
      };
      if (completes)
        for (auto &path : replay_paths_) attach(path, false);
      for (auto &[departure, paths] : *replay_departures_)
        for (auto &path : paths) attach(path, true);
    }

    LoopBlock begin_loop_body(LoopSite site, CheckedOperation op) {
      const auto &expr = *site.loop;
      const bool outermost = !in_iteration();
      auto after_bounds = supplied_;
      const auto count = expr.kind == Kind::range_for && !expr.range_uses_selector
          ? range_count(expr, op.operand_type) : std::nullopt;
      if (outermost) before_iterations_ = after_bounds;
      scopes_.emplace_back();
      if (expr.kind == Kind::range_for) {
        if (op.regional_storage) {
          const auto &source = body_.instance.operations.at(expr.children.front().get());
          const auto &array = declarations().arrays.at(source.type.identity);
          op.binding = declare(expr.at, expr.text, op.operand_type, false, true, true, *source.owners.begin()).binding;
          auto &item = body_.instance.bindings.at(*op.binding);
          item.nullable = array.storage == PlaceKind::pointer;
          item.retained_regional_target = true;
        } else if (text_type(op.operand_type))
          op.binding = declare(expr.at, expr.text, op.operand_type, false, true, true, static_literal_owner).binding;
        else op.place = declare(expr.at, expr.text, op.operand_type, true, true, true, 0).place;
      }
      const bool completes_repetition = count && *count != 0 && replay_departures_ && tracks_deferred_exit();
      const bool enclosing_replay_repetition = std::exchange(completes_repetition_, completes_repetition);
      const bool enclosing_repetition = std::exchange(repeated_registration_, true);
      LoopBlock state{site, std::move(op), std::move(after_bounds), outermost, enclosing_repetition, {},
                      count, std::move(replay_paths_), {}, std::exchange(replay_departures_, std::nullopt),
                      enclosing_replay_repetition, completes_repetition};
      start_range_arm(state, count != 0, completes_repetition);
      return state;
    }

    void finish_loop_body(LoopBlock &state, const Type &type) {
      repeated_registration_ = state.enclosing_repetition;
      completes_repetition_ = state.enclosing_replay_repetition;
      scopes_.pop_back();
      // A continue completes an iteration. A break retains only its executed
      // prefix, like other departures, until the repetition has been recorded.
      if (type == Type::never) replay_paths_.clear();
      auto &exits = *replay_departures_;
      auto resumed = exits.extract({ReplayCompletion::loop_continue});
      const bool advances = type != Type::never || !resumed.empty();
      if (!resumed.empty())
        replay_paths_ = join_replay_paths(std::move(replay_paths_), std::move(resumed.mapped()));
      if (state.completes_repetition) complete_range_registrations(state, advances);
      auto broken = exits.extract({ReplayCompletion::loop_break});
      state.body_terminates = !advances && broken.empty();
      if (!broken.empty())
        replay_paths_ = join_replay_paths(std::move(replay_paths_), std::move(broken.mapped()));
      finish_range_arm(state, !*state.body_terminates);
      state.nonempty = std::move(replay_paths_);
    }

    void begin_empty_range_arm(const LoopBlock &state) {
      supplied_ = state.after_bounds;
      start_range_arm(state, !state.count || *state.count == 0);
    }

    CheckedOperation finish_loop(LoopBlock state, bool empty_terminates = false) {
      if (state.site.loop->range_has_empty_arm()) finish_range_arm(state, !empty_terminates);
      else replay_paths_ = !state.count || *state.count == 0 ? std::move(state.inputs) : ReplayPaths{};
      replay_paths_ = join_replay_paths(std::move(state.nonempty), std::move(replay_paths_));
      replay_departures_ = std::move(state.parent_departures);
      if (*state.body_terminates && empty_terminates) state.operation.type = Type::never;
      supplied_ = std::move(state.after_bounds);
      if (state.outermost) before_iterations_.reset();
      return std::move(state.operation);
    }

    bool selects_host_operation(const std::string &name, HostedSelection kind) const {
      const auto found = names().host_selections.find(name);
      return found != names().host_selections.end() && found->second == kind &&
          !visible_local(name) && !visible_here_formal(name);
    }

    bool selects_host_arguments(const Expression &expr) const {
      const auto &written = ungrouped_expression(expr);
      return written.kind == Kind::name &&
          selects_host_operation(written.text, HostedSelection::arguments);
    }

    CheckedOperation host_argument_count(const Expression &expr) {
      expect(declarations().host_command.has_value(), expr.at, "host arguments require a selected command");
      CheckedOperation op;
      op.type = Type::uint64;
      op.builtin = BuiltinOperation::host_argument_count;
      return op;
    }

    CheckedOperation host_argument_item(const Expression &expr) {
      expect(declarations().host_command.has_value(), expr.at, "host arguments require a selected command");
      expect(expr.children.size() == 2, expr.at, "host arguments require one index");
      const auto &index = operand(expr, 1);
      if (index.type == Type::never) return abrupt_place(CheckedOperation{});
      expect(index.type == Type::uint64, expr.at, "host argument index must have type UInt64");
      if (!extraction_.declarations_.source_.method_module(module_).no_bounds_checks.value_or(!extraction_.bounds_checks_))
        record_exception_departure(ExceptionCategory::index_out_of_bounds);
      CheckedOperation op;
      op.type = Type::c_string;
      op.builtin = BuiltinOperation::host_argument_item;
      op.view = op.read_only = true;
      op.owners.insert(host_arguments_owner);
      return op;
    }

    CheckedOperation host_process_exit(const Expression &expr) {
      expect(expr.children.size() == 1 && !expr.has_here_body(), expr.at, "exit requires one status");
      const auto &status = operand(expr, 0);
      expect(status.type == Type::int32 || status.type == Type::never, expr.at, "exit status must have type Int32");
      CheckedOperation op;
      op.type = Type::never;
      op.builtin = BuiltinOperation::host_process_exit;
      return op;
    }

    CheckedOperation operation(const Expression &expr, bool discard_iteration_result,
                               bool discard_statement_guard, OperandUse use, const Type *result_context) {
      CheckedOperation op;
      switch (expr.kind) {
      case Kind::tail_transfer: implementation_gap(expr.at, "explicit tail transfer");
      case Kind::integer: case Kind::real: return default_literal(names().numeric_defaults, expr);
      case Kind::string_literal:
        op.type = Type::string;
        op.view = op.read_only = true;
        op.owners.insert(static_literal_owner);
        return op;
      case Kind::boolean:
        op.type = Type::boolean;
        op.integer = expr.text == "true";
        return op;
      case Kind::null_ref:
        op.type = Type::null_ref;
        op.view = true;
        op.nullable_view = true;
        op.targets.insert(null_target);
        if (!expr.owner_name.empty())
          op.owners.insert(named_owner(expr.owner_name, expr.at, !find(expr.owner_name) &&
              (supplied_group() || (body_.outline && body_.outline->here && expr.owner_name != "here"))));
        return op;
      case Kind::name: return name(expr);
      case Kind::symbol: case Kind::touch: return value_symbol(declarations(), expr, selected_symbol(expr));
      case Kind::callable: return define_local(expr);
      case Kind::membership: {
        const auto target = bind_membership_target(expr);
        return finish_membership(declarations(), expr, target, operand(expr, 0));
      }
      case Kind::binary:
        if (identity_operation(expr.text)) return bind_reference_identity(expr);
        [[fallthrough]];
      case Kind::unary: return eager_operator_site(expr) ? call(expr).value() : eager(expr);
      case Kind::call:
        if (!expr.explicit_arguments.empty()) implementation_gap(expr.explicit_arguments.front().at, "explicit generic call arguments");
        if (selects_host_operation(expr.text, HostedSelection::exit))
          return host_process_exit(expr);
        return call(expr, discard_iteration_result ? CallSite::discarded : CallSite::value).value();
      case Kind::value_call: {
        if (!expr.explicit_arguments.empty()) implementation_gap(expr.explicit_arguments.front().at, "explicit generic call arguments");
        const auto &callee = ungrouped_expression(*expr.children.front());
        if (expr.named_dotted) return call_dotted_member(expr, callee);
        if (callee.kind == Kind::field && callee.text == "spare") return call_shallow_spare(expr, callee);
        if (callee.kind == Kind::field && callee.text == "layout_nbytes") {
          const auto &receiver = extract(*callee.children.front());
          if (receiver.type == Type::never) {
            CheckedOperation query;
            query.builtin = BuiltinOperation::layout_array_bytes;
            return abrupt_place(query);
          }
          if (receiver.type.kind == Type::raw_extent) {
            expect(expr.children.size() == 2 && !expr.has_here_body(), expr.at,
                   "an array layout query requires one count");
            auto query = raw_layout(expr, receiver, BuiltinOperation::layout_array_bytes);
            const auto count = bind_array_operand(*expr.children[1], Type::uint64, true, nullptr);
            if (std::get<OperandCompletion>(count) == OperandCompletion::abrupt) return abrupt_place(query);
            record_exception_departure(ExceptionCategory::invalid_capacity);
            return query;
          }
        }
        return call_function_value(expr);
      }
      case Kind::make_exception:
        expect(discard_iteration_result, expr.at, "seed needs an owning or discarded exception destination");
        return exception_construction(expr);
      case Kind::labelled_result:
        fail(expr.at, "labelled delivery needs a declared lexical record result");
      case Kind::view_binding: {
        const auto &value = operand(expr, 0);
        if (value.type == Type::never) return value_return(Type::never);
        expect(value.fresh_view,
               expr.at, "lexical record binding needs a freshly delivered record");
        if (expr.annotation) {
          const auto selected = names().types.find(expr.annotation->name);
          expect(selected != names().types.end() && selected->second.kind == Type::lexical_record,
                 expr.at, "annotated lexical record binding needs a selected type and input owner roles");
          const auto &positions = declarations().views.at(selected->second.identity).source->view_owner_positions;
          const auto &arguments = expr.annotation->parameters;
          expect(selected->second.identity == value.type.identity &&
                 arguments.size() == value.type.parameters.size() + positions.size(),
                 expr.at, "lexical record result differs from the annotated type or owners");
          size_t next_type = 0, next_owner = 0;
          for (size_t i = 0; i < arguments.size(); ++i) {
            const auto &argument = arguments[i];
            if (next_owner < positions.size() && positions[next_owner] == i) {
              expect(argument.kind == Type::named && !argument.target && argument.parameters.empty() &&
                     argument.element_mode == ElementMode::unspecified &&
                     named_owner(argument.name, expr.at) == value.view_owners.at(next_owner++),
                     expr.at, "lexical record result differs from the annotated owners");
            } else {
              expect(resolve_annotation(argument, expr.at) == value.type.parameters.at(next_type++),
                     expr.at, "lexical record result differs from the annotated type arguments");
            }
          }
        }
        const auto local = declare(expr.at, expr.text, value.type, false, false, true, 0);
        body_.instance.bindings.at(local.binding).view_owners = value.view_owners;
        CheckedOperation op;
        op.type = Type::void_type;
        op.binding = local.binding;
        return op;
      }
      case Kind::make_object: return make(expr);
      case Kind::init_reserved: return init_fitted(expr);
      case Kind::region_binding: return bind_region(expr);
      case Kind::exception_binding: return bind_exception(expr);
      case Kind::native_handle_binding: return bind_native_handle(expr);
      case Kind::make_borrowed_handle:
        return bind_native_acquisition(expr, resolve_annotation(*expr.annotation, expr.at));
      case Kind::effect: return expr.definition ? install_handler(expr) : install_effect(expr, selected_symbol(expr));
      case Kind::effect_group: return install_effect_group(expr);
      case Kind::procedure_effect: return install_handler(expr);
      case Kind::behave: case Kind::perform: return invoke_handler(expr);
      case Kind::array_literal: return static_array(expr, prepare_static_array(expr, {}), result_context);
      case Kind::index: {
        if (selects_host_arguments(*expr.children.front())) return host_argument_item(expr);
        if (const auto head = static_array_element_head(expr)) return static_array(expr, prepare_static_array(expr, head), result_context);
        const auto *receiver = prepare_indexed_receiver(expr);
        if (selects_free_indexed_operation(receiver)) return call(expr, CallSite::value, receiver).value();
        return bind_indexed_place(expr, nullptr, receiver).operation;
      }
      case Kind::field:
        if (expr.text == "size" && selects_host_arguments(*expr.children.front())) return host_argument_count(expr);
        if (auto root = instance_root(expr)) return std::move(*root);
        return field(expr, extract(*expr.children.front(), false, false,
            expr.text == "size" ? OperandUse::array_view : OperandUse::raw_slot));
      case Kind::case_expression:
        return check_case(expr, result_context);
      case Kind::case_break:
        expect(expr.children.empty(), expr.at, "seed needs a payload-free case break");
        [[fallthrough]];
      case Kind::loop_break: case Kind::loop_continue:
      case Kind::case_failure:
        op.type = Type::never;
        return op;
      case Kind::case_fallthrough:
        expect(expr.direct_case_fallthrough, expr.at, "seed needs direct terminal fallthrough in an ordinary case arm");
        op.type = Type::never;
        return op;
      case Kind::raise: return throw_exception(expr);
      case Kind::rethrow: return rethrow_exception(expr);
      case Kind::try_scope: return try_statement(expr, result_context);
      case Kind::deferred: {
        require_defer_registration(expr);
        const auto &body = *expr.children.front();
        if (supplied_group() && body.kind == Kind::block) return supply_delayed_defer(expr);
        if (body.kind == Kind::block) {
          auto supplied = supplied_;
          auto paths = replay_paths_;
          supplied_ = call_supplies(true);
          deferred_binding_limit_ = body_.instance.bindings.size();
          const auto *outer = std::exchange(replay_defer_block_, &expr);
          try_statement(expr);
          replay_defer_block_ = outer;
          deferred_binding_limit_.reset();
          supplied_ = std::move(supplied);
          replay_paths_ = std::move(paths);
        } else if (body.kind == Kind::value_call) {
          expect(!supplied_group(), body.at, "seed needs an independently draining function value defer");
          require_executable_expression(body);
          const auto &prepared = remember(body, call_function_value(body), true);
          if (prepared.type == Type::never) return operand_result(prepared);
        } else {
          expect(body.kind == Kind::call, body.at, "seed needs a direct deferred call");
          require_executable_expression(body);
          const auto *outer = std::exchange(replay_defer_call_, &expr);
          auto invocation = call(body, CallSite::deferred);
          replay_defer_call_ = outer;
          if (invocation) {
            if (invocation->type == Type::never && !invocation->callee)
              return operand_result(remember(body, std::move(*invocation), true));
            expect(invocation->callee || invocation->invokes_here ||
                   (invocation->native_call && !declarations().native_operations.at(*invocation->native_call).has_here()),
                   body.at, "seed needs a fixed CoD, here or ordinary C provider invocation for defer");
            if (!invocation->callee)
              for (size_t i = 0; i < invocation->arguments.size(); ++i) {
                if (invocation->arguments[i].mode == ArgumentMode::value) continue;
                const auto &source = invocation->argument(body, i);
                require_deferred_loan(body_.instance.operations.at(&source), source.at);
              }
            if (supplied_group()) {
              expect(!invocation->invokes_here && invocation->here_arguments.empty(),
                     body.at, "seed needs a direct supplier-deferred call without here operands");
              require_supplier_defer_arguments(body, *invocation);
            }
            const auto &prepared = remember(body, std::move(*invocation), true);
            collect_prepared_deferred_exit(expr, prepared);
          }
        }
        return deferred_registration(expr);
      }
      case Kind::rebind: case Kind::transfer: return assign(expr);
      case Kind::alias: return alias_scalar_place(expr);
      case Kind::grouped:
        return grouped_result(extract(*expr.children.front(), discard_iteration_result, false,
                                      use == OperandUse::ordinary_argument || use == OperandUse::bits_initializer
                                          ? OperandUse::expression : use, result_context));
      case Kind::typed_expression: return typed_expression(expr);
      case Kind::predicate_assertion: return predicate_assertion(expr, operand(expr, 0).type);
      case Kind::block: {
        expect(!expr.scoped, expr.at, "seed has no extracted full-scope body");
        if (expr.receiving) {
          for (size_t i = 0; i < expr.children.size(); ++i) {
            const auto &item = *expr.children[i];
            extract(item);
            if (item.kind == Kind::transfer || item.kind == Kind::rebind) op.here_receiving_destinations.push_back(i);
          }
          return op;
        }
        enter_group(expr);
        auto result = bind_block_statements(expr, 0, discard_iteration_result, nullptr, result_context);
        scopes_.pop_back();
        return result;
      }
      case Kind::pointer_group:
        op.type = std::get<Type>(bind_local_declarations(expr, 0));
        return op;
      case Kind::conditional: {
        const auto &test = *expr.children.front();
        const bool returning = test.kind == Kind::return_test;
        if (awaits_return_pattern(test))
          return postpone_return_pattern(expr, discard_iteration_result || discard_statement_guard);
        if (!returning) {
          const auto &input = operand(expr, 0);
          if (check_conditional_test(expr, input.type)) return operand_result(input);
        }
        return bind_conditional_arms(expr, returning, discard_iteration_result, discard_statement_guard, result_context);
      }
      case Kind::range_value: return bounded_range(expr);
      case Kind::slice_value: return slice_value(expr);
      case Kind::range_for: case Kind::while_loop: {
        auto header = prepare_loop_header(expr);
        if (header.type == Type::never) return header;
        auto state = begin_loop_body({&expr, &expr}, std::move(header));
        finish_loop_body(state, extract(*expr.children[expr.loop_body_index()], true).type);
        if (expr.range_has_empty_arm()) {
          begin_empty_range_arm(state);
          const bool empty_terminates = extract(*expr.children[expr.loop_body_index() + 1], true).type == Type::never;
          return finish_loop(std::move(state), empty_terminates);
        }
        return finish_loop(std::move(state));
      }
      case Kind::return_tail: {
        if (discards_initializer_tail(expr))
          return extract(*expr.children.front(), true).type == Type::never ? abrupt_place() : CheckedOperation{};
        expect(!supplied_group(), expr.at, "seed needs a local callable result at the tail");
        const auto &result = result_contract();
        const auto &value = ungrouped_expression(*expr.children.front());
        if (result.lexical_record()) {
          prepare_view_return(*expr.children.front(), *result.type);
          return value_return(*result.type);
        }
        if (result.owns_exception() && (value.kind == Kind::call || value.kind == Kind::name || value.kind == Kind::make_exception)) {
          prepare_exception_source(value, *result.type, result.read_only);
          op.owns_exception_result = true;
          op.operand_type = *result.type;
          op.type = Type::never;
          return op;
        }
        if (result.type && result.mode == ResultMode::value && implicit_scope_call(value)) {
          require_executable_expression(value);
          call_full_scope(value, *result.type);
          return *result.type == Type::void_type ? CheckedOperation{} : value_return(*result.type);
        }
        const auto &tail = result_operand(expr, result);
        op.type = tail.type;
        if (tail.type != Type::never && tail.type != Type::void_type) {
          expect(result.type.has_value(), expr.at, "seed needs a declared result for a value tail");
          expect(!result.owns_region(), expr.at, "seed needs a direct fresh region return");
          prepare_return(*expr.children.front(), tail, op);
          op.type = Type::never;
        }
        return op;
      }
      case Kind::break_value: case Kind::return_value: case Kind::continue_value: {
        if (supplied_group() && expr.kind != Kind::continue_value) {
          const auto &outline = *body_.outline;
          const bool returns = expr.kind == Kind::return_value;
          const auto &supplier = extraction_.bodies_.at(outline.supplier);
          const auto &result = returns ? supplier_result() : outline.here->break_result;
          if (returns && !result.type && supplier.outline && supplier.outline->direct_scope()) {
            expect(inspects_supplier_return() || outline.here->completes_relay_exits, expr.at,
                   "seed needs a represented direct-scope here transfer");
            const auto type = expr.children.empty() ? Type{Type::void_type} : operand(expr, 0).type;
            if (type == Type::never) return abrupt_place();
            expect(type == Type::void_type || scalar_type(type), expr.at,
                   "seed needs an independent scalar full-scope result");
            body_.supplier_returns.push_back({&expr, type});
            auto pending = value_return(type);
            pending.here_exit = HereExit::return_supplier;
            return pending;
          }
          const bool borrowed = result.borrowed();
          const bool owning = result.owns_region() || result.owns_exception();
          expect(result.type &&
                 (owning || (borrowed ? result.native_borrow() || declarations().bits_payload(*result.type)
                                     : result.mode == ResultMode::value &&
                                       (*result.type == Type::void_type || declarations().bits_payload(*result.type)))),
                 expr.at, "seed needs a supported declared result for this here transfer");
          if (expr.children.empty()) {
            expect(*result.type == Type::void_type, expr.at, "here transfer needs a value");
          } else {
            const auto &source = *expr.children.front();
            if (result.owns_exception()) prepare_exception_source(source, *result.type, result.read_only);
            else if (result.owns_region())
              require_region_result(source, region_source(source, result.type->target.get()),
                                    *result.type, result.read_only);
            else if (!borrowed && implicit_scope_call(source)) {
              if (returns && *result.type == Type::void_type) {
                require_executable_expression(source);
                call_full_scope(source, *result.type);
              } else prepare_scope_value(source, *result.type);
            } else {
              const auto &value = result_operand(expr, result);
              if (!borrowed) {
                const bool void_return = returns && *result.type == Type::void_type && value.type == Type::void_type;
                if (!void_return &&
                    value.type != Type::never) takes_complete_value(source, value, *result.type);
              } else if (value.type != Type::never) {
                const auto owner = returns ? borrowed_result_owner(result, source.at, true)
                                           : capture_owner(outline.here->break_owner.value(), source.at);
                check_borrowed_result(result, owner, value, source.at);
              }
            }
          }
          op = value_return(*result.type);
          op.borrowed_result = borrowed;
          op.owns_exception_result = result.owns_exception();
          op.here_exit = returns ? HereExit::return_supplier : HereExit::break_call;
          return op;
        }
        expect(supplied_group() ? expr.kind == Kind::continue_value : expr.kind == Kind::return_value,
               expr.at, "this control transfer requires a single-brace here group");
        const auto &result = result_contract();
        if (!result.type) {
          const auto type = expr.children.empty() ? Type{Type::void_type} : operand(expr, 0).type;
          expect(type == Type::void_type || type == Type::never, expr.at, "seed needs a declared result for a value return");
          if (type == Type::void_type) body_.void_exit = &expr;
          return value_return(Type{Type::void_type});
        }
        if (result.mode == ResultMode::value && expr.children.size() == 1 &&
            implicit_scope_call(*expr.children.front())) {
          const auto &source = *expr.children.front();
          if (expr.kind == Kind::return_value && *result.type == Type::void_type) {
            require_executable_expression(source);
            call_full_scope(source, *result.type);
          } else prepare_scope_value(source, *result.type);
          return value_return(*result.type);
        }
        if (result.lexical_record()) {
          expect(expr.children.size() == 1, expr.at, "return needs a lexical record result");
          prepare_view_return(*expr.children.front(), *result.type);
        } else if (result.owns_exception()) {
          expect(expr.children.size() == 1, expr.at, "return needs an owning exception result");
          prepare_exception_source(*expr.children.front(), *result.type, result.read_only);
          op.owns_exception_result = true;
        } else if (result.owns_region()) {
          expect(expr.children.size() == 1, expr.at, "return needs an owning region");
          const auto &source = *expr.children.front();
          require_region_result(source, region_source(source, result.type->target.get()), *result.type, result.read_only);
        } else if (expr.children.empty()) {
          if (result.type == Type::never) {
            record_bottom_return(body_, Type::void_type, expr.at);
            return value_return(Type::void_type);
          }
          expect(result.type == Type::void_type, expr.at, "return needs a value");
        } else prepare_return(*expr.children.front(), result_operand(expr, result), op);
        op.type = Type::never;
        if (*result.type != Type::never) op.operand_type = *result.type;
        return op;
      }
      default:
        implementation_gap(expr.at, "seed has no executable extraction for this source form");
      }
    }

    static void record_extent_allocation(BoundBody &body, const Expression &site, const CheckedOperation &operation) {
      const auto &allocator = operation.extent_allocator;
      // Fixed objects reserve before their initializers, even when those
      // initializers throw. Arrays and text may exit before reservation.
      const bool reserves_first = scalar_type(operation.operand_type) ||
          (operation.operand_type.kind == Type::product && site.kind == Kind::make_object);
      if (!allocator || (operation.type == Type::never && !reserves_first)) return;
      if (allocator->kind == Allocator::input) body.allocations.insert(allocator->place);
      if (!site.construction_reuser) body.managed_allocations.push_back(&site);
    }

    void record_replay_departure(ReplayCompletion completion, ReplayPaths paths) {
      if (replay_departures_) add_departure(*replay_departures_, completion, std::move(paths));
    }

    bool replay_reachable() const { return !replay_paths_.empty(); }

    static void forget_selectors(ReplayPaths &paths) {
      for (auto &path : paths) {
        // Losing a local supply on an open path gives no evidence that
        // a registered action must capture that binding from its caller.
        for (auto &[site, registration] : path.registered)
          for (const auto symbol : path.supplied)
            registration.unresolved_supplies.insert_or_assign(symbol, registration.guard);
        path.complete_selectors = false;
        path.local.clear();
        path.supplied.clear();
      }
    }

    void forget_replay_paths() {
      forget_selectors(replay_paths_);
    }

    void record_open_replay_departure() {
      if (!replay_departures_ || !replay_reachable()) return;
      auto paths = replay_paths_;
      forget_selectors(paths);
      record_replay_departure({ReplayCompletion::open}, std::move(paths));
    }

    void record_exception_departure(ExceptionCategory category) {
      if (replay_departures_)
        record_replay_departure({ReplayCompletion::thrown, exception_id(category)}, replay_paths_);
    }

    static CallExit handoff_result(CallCompletions::Subject target, CallExit::Kind kind,
                                   std::optional<size_t> input, bool through_capture) {
      return {kind, 0, target.kind == CallCompletions::Subject::call_exit ? input : std::nullopt, through_capture};
    }

    void record_call_failures(CallCompletions::Subject target, std::optional<size_t> input = {},
                              bool through_capture = false) {
      const auto called = input ? ReplayCompletion::supplier_called : ReplayCompletion::called;
      record_replay_departure({called, 0, target, {}, input, through_capture}, replay_paths_);
      auto open = replay_paths_;
      require_exit(open, {target, {handoff_result(target, input ? CallExit::supplier_open : CallExit::open,
                                                  input, through_capture)}});
      forget_selectors(open);
      record_replay_departure({input ? ReplayCompletion::supplier_open : ReplayCompletion::open,
                               0, {}, {}, input, through_capture}, std::move(open));
    }

    void record_here_transfer(CallCompletions::Subject target, CallExit::Kind transfer,
                              ReplayCompletion::Kind completion, std::optional<size_t> input = {},
                              bool through_capture = false) {
      auto departing = replay_paths_;
      require_exit(departing, {target, {handoff_result(target, transfer, input, through_capture)}});
      record_replay_departure({completion, 0, {}, {}, input, through_capture}, std::move(departing));
    }

    void record_fatal_call_exit(CallCompletions::Subject target) {
      auto fatal = replay_paths_;
      require_exit(fatal, {target, {{CallExit::fatal}}});
      record_replay_departure({ReplayCompletion::fatal}, std::move(fatal));
    }

    void record_supplier_exits(CallCompletions::Subject target, size_t input, bool through_capture = false) {
      record_call_failures(target, input, through_capture);
      record_here_transfer(target, CallExit::supplier_return, ReplayCompletion::supplier_return, input, through_capture);
      record_here_transfer(target, CallExit::supplier_break, ReplayCompletion::supplier_break, input, through_capture);
    }

    bool record_direct_here_completion(const CheckedOperation &op) {
      if (!op.invokes_here) return false;
      if (op.type == Type::never) return true;
      const bool ordinary = method_ && tracks_receiver_exits(declarations(), *method_);
      if ((!ordinary && !body_.completes_captured_here()) ||
          (deferred_binding_limit_ && !collecting_deferred_exits())) return false;
      const CallCompletions::Subject target{id_, CallCompletions::Subject::formal_exit, *op.invokes_here};
      record_call_failures(target);
      record_supplier_exits(target, *op.invokes_here);
      if (ordinary) record_supplier_exits(target, *op.invokes_here, true);
      record_fatal_call_exit(target);
      // A direct invocation resumes only with feedback. An open ordinary
      // result represents an unresolved continuation as well as failure.
      require_exit(replay_paths_, {target, {{CallExit::normal}, {CallExit::open}}});
      return true;
    }

    bool record_relay_completion(const Expression &expr, const CheckedOperation &op) {
      if (expr.kind != Kind::call || !op.callee || op.here_arguments.empty()) return false;
      const auto &callee = extraction_.bodies_.at(*op.callee);
      if (callee.outline || !tracks_receiver_exits(declarations(), extraction_.method(callee.instance.method))) return false;
      if (op.type == Type::never) return true;
      using Completion = CallCompletions;
      std::vector<Completion::Actual> actuals;
      std::set<size_t> forwarded;
      bool attaches_group = false;
      bool can_capture_here = false;
      for (const auto &actual : op.here_arguments) {
        if (const auto *supplied = std::get_if<CheckedOperation::SuppliedHere>(&actual)) {
          const auto &outline = *extraction_.bodies_.at(supplied->instance).outline;
          if (!outline.here->completes_relay_exits) return false;
          const bool group = outline.source->supplied_group;
          actuals.emplace_back(Completion::Attached{supplied->instance, group});
          attaches_group |= group;
          can_capture_here |= !outline.visible_here.empty();
        } else {
          if (!method_ || !tracks_receiver_exits(declarations(), *method_) ||
              (deferred_binding_limit_ && !collecting_deferred_exits())) return false;
          const auto input = std::get<CheckedOperation::ForwardedHere>(actual).input;
          actuals.emplace_back(Completion::Forwarded{input});
          forwarded.insert(input);
        }
      }
      if (!replay_reachable()) return true;
      const auto id = extraction_.here_exit_calls_.size();
      extraction_.here_exit_calls_.push_back({id_, *op.callee, std::move(actuals)});
      body_.here_exit_calls.push_back(id);
      const Completion::Subject target{id, Completion::Subject::call_exit};
      record_call_failures(target);
      if (can_capture_here && method_ && tracks_receiver_exits(declarations(), *method_))
        for (size_t input = 0; input < method_->here.size(); ++input) forwarded.insert(input);
      for (const auto input : forwarded) {
        record_supplier_exits(target, input);
        record_supplier_exits(target, input, true);
      }
      if (attaches_group)
        record_here_transfer(target, CallExit::supplier_return, ReplayCompletion::returned);
      record_fatal_call_exit(target);
      require_exit(replay_paths_, {target, {{CallExit::normal}, {CallExit::open}}});
      return true;
    }

    bool record_ordinary_completion(const Expression &expr, const CheckedOperation &op) {
      if (expr.kind != Kind::call || (expr.lexical_symbol_call && op.type != Type::never) ||
          !op.callee || op.invokes_handler || op.native_call ||
          !op.here_arguments.empty() || deferred_binding_limit_ ||
          std::ranges::any_of(replay_paths_, [](const ReplayPath &path) { return !path.complete_selectors; }))
        return false;
      const auto &callee = extraction_.bodies_.at(*op.callee);
      if (callee.outline || !tracks_call_completions(declarations(), extraction_.method(callee.instance.method))) return false;
      if (std::ranges::any_of(op.arguments, [&](const CheckedArgument &arg) {
            return arg.mode != ArgumentMode::value ||
                (!declarations().bits_payload(arg.type) && !declarations().selector_abstraction(arg.type));
          })) return false;
      if (op.type == Type::never && callee.instance.result.type != Type::never) return true;
      const CallCompletions::Subject target{*op.callee};
      record_call_failures(target);
      record_fatal_call_exit(target);
      if (!op.mirrored_selector_entries.empty()) {
        const auto initial = replay_paths_;
        require_exit(replay_paths_, {target, {{CallExit::normal}}});
        auto joined = std::move(replay_paths_);
        for (const auto entry : op.mirrored_selector_entries) {
          replay_paths_ = initial;
          const CallCompletions::Subject selected{entry};
          record_call_failures(selected);
          record_fatal_call_exit(selected);
          require_exit(replay_paths_, {selected, {{CallExit::normal}}});
          joined = join_replay_paths(std::move(joined), std::move(replay_paths_));
        }
        replay_paths_ = std::move(joined);
        return true;
      }
      if (const auto &dispatch = op.selector_dispatch) {
        const CallCompletions::Subject slice{dispatch->slice_callee};
        record_call_failures(slice);
        record_fatal_call_exit(slice);
        auto slice_paths = replay_paths_;
        require_exit(slice_paths, {slice, {{CallExit::normal}}});
        require_exit(replay_paths_, {target, {{CallExit::normal}}});
        replay_paths_ = join_replay_paths(std::move(replay_paths_), std::move(slice_paths));
      } else if (op.type != Type::never)
        require_exit(replay_paths_, {target, {{CallExit::normal}}});
      return true;
    }

    // These operations add no exceptional edge beyond those of their
    // already prepared operands. Other operations keep an open completion.
    bool replay_has_no_extra_exit(const Expression &expr, const CheckedOperation &op, OperandUse use) const {
      if (use == OperandUse::bits_initializer) return true;
      const auto prepared = [&](const Expression &operand) {
        const auto found = body_.instance.operations.find(&operand);
        return found != body_.instance.operations.end() && !found->second.targets.contains(null_target);
      };
      switch (expr.kind) {
      case Kind::integer: case Kind::real: case Kind::boolean: case Kind::string_literal: case Kind::null_ref:
      case Kind::array_literal:
      case Kind::block: case Kind::grouped: case Kind::conditional: case Kind::return_test:
      case Kind::try_scope: case Kind::range_for: case Kind::while_loop:
      case Kind::case_expression:
      case Kind::effect_group: case Kind::pointer_group: case Kind::index: case Kind::native_handle_binding:
        return true;
      case Kind::rebind:
        return op.rebind_native_handle;
      case Kind::name:
        return op.function_value_entry || use == OperandUse::native_target || native_handle_view(op) || op.exception_owner ||
               (use == OperandUse::case_subject && op.view) ||
               (declarations().bits_payload(op.type) && !op.nullable_view) ||
               (op.type.kind == Type::array && !op.targets.contains(null_target));
      case Kind::field:
        if (op.product_field && inline_aggregate_type(op.operand_type) && declarations().bits_payload(op.operand_type))
          return prepared(*expr.children.front());
        // A named live exception supplies its own backing. Direct inline
        // payload access adds no checked dereference after base preparation.
        if (!op.exception_owner || !op.product_field || !nominal_exception(op.operand_type)) return false;
        return declarations().schemas.at(*declarations().exception_types.at(op.operand_type.identity).schema)
            .fields.at(*op.product_field).storage == PlaceKind::value;
      case Kind::symbol: case Kind::touch:
        return use == OperandUse::native_target ||
               (op.symbol && !declarations().symbols.at(*op.symbol).reference &&
                (expr.kind == Kind::touch || scalar_type(op.type)));
      case Kind::pointer:
        // Binding an independent local adds no failure to an abruptly
        // prepared initializer.
        if (expr.declaration_kind == "ptr" && op.binding && op.view && !expr.children.empty() &&
            declarations().bits_payload(op.type) && !op.extent_allocator && !op.here_materialization_owner &&
            !op.mixed_view && !body_.instance.frame.saved_reference_owners.contains(*op.binding + 1))
          return true;
        return (scalar_type(op.type) && !op.view) ||
               (inline_aggregate_type(op.type) && declarations().bits_payload(op.type) &&
                !op.extent_allocator && !op.here_materialization_owner && !op.mixed_view && !expr.children.empty() &&
                prepared(*expr.children.front())) ||
               (expr.declaration_kind == "val" && op.type == Type::never);
      case Kind::make_object:
        return inline_aggregate_type(op.operand_type) && declarations().bits_payload(op.operand_type) &&
               !op.callee && !op.regional_storage && !op.lexical_row_allocator;
      case Kind::transfer:
        return !op.callee && op.arguments.size() == 2 && !op.arguments.front().binding_slot &&
               declarations().bits_payload(op.arguments.front().type) &&
               prepared(op.argument(expr, 0)) && prepared(op.argument(expr, 1));
      case Kind::binary:
        return short_circuit(expr);
      case Kind::typed_expression:
        return op.scalar_literal || (expr.annotation && *expr.annotation == Type::void_type);
      case Kind::effect: case Kind::procedure_effect:
        return op.installs_handler || (op.symbol && scalar_type(*declarations().symbols.at(*op.symbol).type));
      default:
        return false;
      }
    }

    void observe_replay_completion(const Expression &expr, const CheckedOperation &op, bool prepared_defer,
                                   OperandUse use) {
      if (!replay_departures_) {
        if (direct_scope_body() && !prepared_defer) record_relay_completion(expr, op);
        return;
      }
      // Print has no language exit beyond preparing its scalar operand.
      if (op.builtin == BuiltinOperation::print) return;
      if (expr.kind == Kind::loop_break || expr.kind == Kind::loop_continue) {
        record_replay_departure({expr.kind == Kind::loop_break ? ReplayCompletion::loop_break
                                                               : ReplayCompletion::loop_continue}, replay_paths_);
        return;
      }
      if (op.numeric_conversion) {
        if (integral(brand_backing(op.type)) && !widens(brand_backing(op.operand_type), brand_backing(op.type)))
          record_exception_departure(ExceptionCategory::inexact);
        return;
      }
      if (op.native_acquisition) {
        if (op.type == Type::never) return;
        record_replay_departure({ReplayCompletion::fatal}, replay_paths_);
        const auto &constructor = declarations().native_constructors.at(op.native_acquisition->constructor);
        if (constructor.failure) {
          // Translating COD_NATIVE_FAILURE constructs a fresh exception. Keep
          // both failure paths of its reservation until target layout is known.
          record_exception_departure(ExceptionCategory::region_capacity_exceeded);
          record_exception_departure(ExceptionCategory::out_of_memory);
          record_replay_departure({ReplayCompletion::thrown, constructor.failure->identity}, replay_paths_);
        }
        return;
      }
      if (expr.kind == Kind::call && op.native_call) {
        if (prepared_defer || op.type == Type::never) return;
        // Invalid status is fatal. A here bridge can also deliver the exact
        // protected outcome left by the callback after its cleanup.
        record_replay_departure({ReplayCompletion::fatal}, replay_paths_);
        if (declarations().native_operations.at(*op.native_call).has_here()) {
          if (const auto *literal = std::get_if<CheckedOperation::SuppliedHere>(&op.here_arguments.front())) {
            record_call_failures({literal->instance});
            record_here_transfer({literal->instance}, CallExit::supplier_return, ReplayCompletion::returned);
          } else if ((!deferred_binding_limit_ || collecting_deferred_exits()) &&
                     method_ && tracks_receiver_exits(declarations(), *method_)) {
            const auto input = std::get<CheckedOperation::ForwardedHere>(op.here_arguments.front()).input;
            const CallCompletions::Subject formal{id_, CallCompletions::Subject::formal_exit, input};
            record_call_failures(formal);
            record_supplier_exits(formal, input);
            record_supplier_exits(formal, input, true);
            // The provider can return normally without invoking the callback.
          } else record_open_replay_departure();
        }
        return;
      }
      if (tracks_here_exits() && (op.here_exit || expr.kind == Kind::continue_value)) {
        const auto input = expr.children.empty() ? body_.instance.operations.end()
                                                 : body_.instance.operations.find(expr.children.front().get());
        if (input != body_.instance.operations.end() && input->second.type == Type::never) return;
        if (op.here_exit == HereExit::return_supplier)
          record_replay_departure({ReplayCompletion::supplier_return}, replay_paths_);
        else if (op.here_exit == HereExit::break_call)
          record_replay_departure({ReplayCompletion::supplier_break}, replay_paths_);
        else if (expr.kind == Kind::continue_value)
          // Feedback ends the callback after cleanup. It is not a
          // fallthrough from an enclosing protected construct.
          record_replay_departure({ReplayCompletion::feedback}, replay_paths_);
        if (!expr.children.empty()) {
          if (input == body_.instance.operations.end() ||
              (!scalar_type(op.operand_type) && (op.borrowed_result || !declarations().bits_payload(op.operand_type))))
            record_open_replay_departure();
          else if (inline_aggregate_type(op.operand_type) && input->second.view &&
                   input->second.targets.contains(null_target))
            record_exception_departure(ExceptionCategory::null_pointer);
        }
        return;
      }
      if (expr.kind == Kind::deferred && !op.delayed_supplier_defer) return;
      if (op.function_value_operand && (prepared_defer || op.type == Type::never)) return;
      // The selected descriptor and its operands are already prepared.
      // Its invocation contributes exits only at the receiver's drain.
      if (prepared_defer && prepared_deferred_here(op)) return;
      if (prepared_defer && (op.invokes_here || op.callee) &&
          std::ranges::all_of(op.arguments, [&](const CheckedArgument &argument) {
            return argument.mode == ArgumentMode::value && declarations().bits_payload(argument.type);
          })) return;
      if (!prepared_defer && (record_direct_here_completion(op) || record_relay_completion(expr, op))) return;
      // A single-brace callback can return to this invocation even if every
      // explicit successor in its ordinary body throws.
      if (std::ranges::any_of(op.here_arguments, [&](const CheckedOperation::HereArgument &argument) {
            const auto *actual = std::get_if<CheckedOperation::SuppliedHere>(&argument);
            return actual && extraction_.bodies_.at(actual->instance).outline->source->supplied_group;
          })) record_unrepresented_completion();
      if (!prepared_defer && record_ordinary_completion(expr, op)) return;
      if (expr.kind == Kind::call && op.type == Type::never && op.argument_sources &&
          std::ranges::any_of(*op.argument_sources, [&](const Expression *source) {
            const auto found = body_.instance.operations.find(source);
            return found != body_.instance.operations.end() && found->second.type == Type::never;
          })) return;
      if (op.builtin == BuiltinOperation::unary || op.builtin == BuiltinOperation::binary) {
        const auto &name = op.builtin_name;
        if (op.type != Type::never && !floating(op.operand_type) &&
            ((op.builtin == BuiltinOperation::unary && name == "-") ||
             (op.builtin == BuiltinOperation::binary &&
              (name == "+" || name == "-" || name == "*" || name == "/" || name == "%"))))
          record_replay_departure({ReplayCompletion::fatal}, replay_paths_);
        return;
      }
      if (expr.kind == Kind::call && op.builtin == BuiltinOperation::array_transfer) {
        if (op.type != Type::never && inline_aggregate_type(op.type)) {
          const auto source = body_.instance.operations.find(expr.children[2].get());
          if (source == body_.instance.operations.end()) record_open_replay_departure();
          else if (source->second.view && source->second.targets.contains(null_target))
            record_exception_departure(ExceptionCategory::null_pointer);
        }
        return;
      }
      if (expr.kind == Kind::raise && !expr.annotation && !catches_.empty() &&
          catches_.back().deferred_input && op.exception_owner == catches_.back().place) {
        record_replay_departure({ReplayCompletion::deferred_input}, replay_paths_);
        return;
      }
      if (expr.kind == Kind::raise && expr.annotation && nominal_exception(op.operand_type) &&
          !op.invokes_exception_initializer && expr.initializer_items().empty() &&
          expr.exception_placement == Expression::ExceptionPlacement::default_region) {
        // Allocation and the constructed throw depart from the same state.
        record_replay_departure({ReplayCompletion::thrown, exception_id(ExceptionCategory::out_of_memory)}, replay_paths_);
        record_replay_departure({ReplayCompletion::thrown, op.operand_type.identity}, replay_paths_);
        return;
      }
      if (expr.kind == Kind::predicate_assertion) {
        const auto value = body_.instance.operations.find(expr.children.front().get());
        if (value != body_.instance.operations.end() && value->second.type != Type::never &&
            op.check_predicate_assertion && boolean_literal(*expr.children.front()) != true)
          record_replay_departure({ReplayCompletion::thrown, exception_id(ExceptionCategory::assertion_failed)},
                                  replay_paths_);
        return;
      }
      if (expr.kind == Kind::case_failure) {
        record_exception_departure(ExceptionCategory::unexpected_case);
        return;
      }
      if (expr.kind == Kind::return_tail && op.type == Type::void_type) return;
      if ((expr.kind == Kind::return_value || (expr.kind == Kind::return_tail && method_)) &&
          !supplied_group() && !op.owns_exception_result) {
        const auto value = expr.children.empty() ? body_.instance.operations.end()
                                                 : body_.instance.operations.find(expr.children.front().get());
        if (!op.borrowed_result && inline_aggregate_type(op.operand_type) && value != body_.instance.operations.end())
          record_aggregate_return(value->second);
        else if (expr.children.empty() ||
                 ((scalar_type(op.operand_type) || op.operand_type == Type::void_type) &&
                  value != body_.instance.operations.end() && value->second.type != Type::never))
          record_replay_departure({ReplayCompletion::returned}, replay_paths_);
        else if (value == body_.instance.operations.end() || value->second.type != Type::never) {
          record_replay_departure({ReplayCompletion::returned}, replay_paths_);
          record_open_replay_departure();
        }
        return;
      }
      if (!replay_has_no_extra_exit(expr, op, use)) record_open_replay_departure();
    }

    void note_case_guard_write() {
      for (auto &path : replay_paths_)
        for (auto &guard : path.case_guards)
          if (guard.borrowed_subject) guard.can_change_discriminator = true;
    }

    const CheckedOperation &remember(const Expression &expr, CheckedOperation op, bool prepared_defer = false,
                                     OperandUse use = OperandUse::expression) {
      require_readiness(op, use, expr.at);
      record_selection_source(expr, op);
      // A call or value write may change a borrowed discriminator through
      // another alias. A lexical rebind leaves the selected address intact.
      if (!prepared_defer && (op.callee || op.native_call || op.native_acquisition || op.invokes_here ||
          op.invokes_handler || expr.kind == Kind::value_call ||
          (expr.kind == Kind::transfer && use != OperandUse::bits_initializer) ||
          op.builtin == BuiltinOperation::array_transfer)) note_case_guard_write();
      observe_replay_completion(expr, op, prepared_defer, use);
      if (expr.kind == Kind::make_object) record_extent_allocation(body_, expr, op);
      if (op.symbol) {
        if (expr.kind == Kind::symbol || expr.kind == Kind::touch) record_symbol_need(*op.symbol);
        if ((expr.kind == Kind::effect || expr.kind == Kind::procedure_effect) &&
            op.publishes_effect && op.type != Type::never) {
          const auto owner = declarations().symbols.at(*op.symbol).reference_region;
          if (owner) record_symbol_need(*owner);
          supplied_.insert(*op.symbol);
          for (auto &path : replay_paths_) {
            path.supplied.insert(*op.symbol);
            if (op.installs_handler) path.local.insert_or_assign(*op.symbol, *op.installs_handler);
            if (!in_iteration()) {
              const bool restores_during_drain = op.native_acquisition ||
                  declarations().symbols.at(*op.symbol).region_resource();
              for (auto &[site, registration] : path.registered) {
                // A resource installed after registration is released first.
                if (restores_during_drain)
                  registration.unresolved_supplies.insert_or_assign(*op.symbol, registration.guard);
                else registration.unresolved_supplies.erase(*op.symbol);
              }
            }
          }
        }
      }
      if (op.view && !scalar_type(op.type) && op.type != Type::exception)
        op.discarded_view = true;
      return add_operation(body_.instance, expr, std::move(op));
    }

    static void require_executable_expression(const Expression &expr, OperandUse use = OperandUse::expression) {
      expect((!expr.checked_ref_argument || use == OperandUse::ordinary_argument) && (!expr.spread || use == OperandUse::pack_spread) &&
             (expr.definition ? expr.kind == Kind::callable || expr.kind == Kind::effect ||
                                 expr.kind == Kind::procedure_effect : expr.kind != Kind::callable) &&
             (!expr.receiving || expr.kind == Kind::block),
             expr.at, "seed has no extracted transport for this expression");
    }

    void require_return_destination(const Expression &expr) const {
      if (expr.kind != Kind::return_value) return;
      const auto *owner = &body_;
      while (owner->outline && (owner->outline->source->supplied_group || owner->outline->delayed_defer))
        owner = &extraction_.bodies_.at(owner->outline->supplier);
      if (!owner->outline && extraction_.method(owner->instance.method).sum_initializer)
        fail(expr.at, "a return cannot target a data constructor");
    }

    const CheckedOperation &extract(const Expression &expr, bool discard_iteration_result = false,
                                    bool discard_statement_guard = false, OperandUse use = OperandUse::expression,
                                    const Type *result_context = nullptr) {
      require_executable_expression(expr, use);
      require_return_destination(expr);
      if (result_context && !discard_iteration_result &&
          (expr.kind == Kind::integer || expr.kind == Kind::real))
        if (const auto *literal = contextual_numeric_operand(expr, *result_context)) return *literal;
      // The lexical path ends at a return independently of its pending result.
      static const CheckedOperation terminal = [] {
        CheckedOperation operation;
        operation.type = Type::never;
        return operation;
      }();
      if ((direct_scope_body() || !body_.outline) && !result_contract().type && expr.kind == Kind::return_tail) {
        const auto &value = *expr.children.front();
        if (implicit_scope_call(value)) {
          record_scope_return(expr, value);
          return terminal;
        }
        const auto &tail = operand(expr, 0);
        if (tail.type == Type::void_type) return remember(expr, {});
        body_.value_returns.push_back({&expr, tail.type});
        return terminal;
      }
      if (record_pending_return(expr)) return terminal;
      return remember(expr, operation(expr, discard_iteration_result, discard_statement_guard, use, result_context),
                      false, use);
    }

  public:
    static size_t select_ambient_method(const Declarations &declarations, const Expression &expr,
                                        const CheckedFamily &family, std::span<const Type> operands) {
      if (family.methods.size() > 1)
        for (const auto &source : expr.children)
          expect(!bare_numeric_argument(*source), source->at,
                 "seed needs an explicit numeric type for this procedure overload argument");
      return rank_overload(declarations, expr, family.methods.front(), family.methods, operands);
    }

    struct PendingReturnBindings {
      LexicalScope inputs;
      std::map<std::string, HereFormal> here;
      std::map<size_t, size_t> exception_holders;
      std::vector<PendingReturnPattern> patterns;
      std::vector<ValueReturn> guarded_returns;
    };

    struct ValueContinuation {
      PendingValue pending;
      std::vector<BlockCursor> blocks;
      LexicalContext context;
      std::vector<PendingReturnPattern> patterns;
      std::vector<ValueReturn> guarded_returns;
      std::optional<ReturnPatternCursor> return_patterns;
    };

    struct FinishedOperandBlock {
      std::vector<ValueReturn> guarded_returns;
    };
    using BodyBinding = std::variant<std::monostate, ValueContinuation, PendingReturnBindings, FinishedOperandBlock>;
    struct CompletedLoopOperand { LoopOperand bound; Type type; };
    struct CompletedConditionalTest { bool abrupt; };
    struct CompletedCaseSubject { CaseStatement selection; Type type; };
    struct CompletedCaseGuard { bool abrupt; };
    struct CompletedCaseResult { CaseResult result; };
    struct CompletedScopeInitializer { Type type; };
    struct CompletedStatement { Type type; };
    struct CompletedScalarReturn { Type type; bool prepared; };
    using AppliedValue = std::variant<Local, const CheckedOperation *, Type, OwningOperandUse, CompletedConditionalTest,
                                      CompletedStatement, DeferredStatement, CompletedLoopOperand,
                                      CompletedCaseSubject, CompletedCaseGuard, CompletedCaseResult,
                                      CompletedScopeInitializer, CompletedScalarReturn>;

    static const BoundCase *requested_case_result(const ValueContinuation &continuation) {
      const auto *request = std::get_if<CaseResultDemand>(&continuation.pending.consumer);
      return request ? &request->input : nullptr;
    }

    static BodyBinding collect_body(BodyExtraction &extraction, size_t id, bool executable) {
      Frame frame(extraction, id, executable);
      return frame.extract_body();
    }

    static BodyBinding collect_case_operand(BodyExtraction &extraction, size_t id, const Expression &site,
                                            CaseOperand operand) {
      Frame frame(extraction, id, true);
      static_cast<LexicalContext &>(frame) = std::move(operand.context);
      // Finish at the case result within the original invocation. The
      // boundary has no source statements or lexical scope of its own.
      frame.blocks_.push_back({&site, site.children.size(), false, OperandBoundary{}});
      const CaseStatement selection{&site, &site, nullptr, 0, {}, true, std::move(operand.numeric_result)};
      if (auto *recipes = std::get_if<std::vector<OperandRecipe>>(&operand.subject))
        return frame.suspend_value(PendingValue{selection, std::move(*recipes)});

      const auto &subject = *std::get<const CheckedOperation *>(operand.subject);
      std::optional<CheckedOperation> end;
      if (auto waiting = frame.advance_case(frame.collect_case_statement(selection, subject, true), true, end))
        return frame.suspend_value(std::move(*waiting));
      return frame.collect_blocks(std::move(end));
    }

    static BodyBinding collect_try_operand(BodyExtraction &extraction, size_t id, const Expression &site,
                                           TryOperand operand) {
      Frame frame(extraction, id, true);
      static_cast<LexicalContext &>(frame) = std::move(operand.context);
      frame.blocks_.push_back({&site, site.children.size(), false, OperandBoundary{}});
      ProtectedBlock state{&site, frame.supplied_};
      state.named_result = operand.named_result;
      state.region_schema = std::move(operand.region_schema);
      state.numeric_result = std::move(operand.numeric_result);
      frame.enter_protected_block(std::move(state));
      return frame.collect_blocks();
    }

    static std::vector<CompletedOperand> complete_operand_recipes(const BodyExtraction &extraction, const BoundBody &body,
                                                                 Form::Kind caller, const PendingValue &pending,
                                                                 const CompletedResults &results) {
      std::vector<CompletedOperand> values;
      values.reserve(pending.expression.size());
      const auto &program = extraction.declarations_.declarations_;
      const auto read = [&](const BoundOperand &operand) -> const CheckedOperation & {
        if (const auto *ready = std::get_if<const CheckedOperation *>(&operand)) return **ready;
        return values.at(std::get<size_t>(operand)).operation;
      };
      for (const auto &recipe : pending.expression) {
        const auto &site = *recipe.site;
        if (const auto *scope = std::get_if<ScopeResultUse>(&recipe.inputs)) {
          const auto method = extraction.bodies_.at(scope->child).instance.method;
          CheckedOperation operand;
          operand.type = results.at(method).operand_type();
          const bool initializer = pending.expression.size() == 1 &&
              std::holds_alternative<LocalDeclaration>(pending.consumer);
          const bool void_statement = operand.type == Type::void_type &&
              std::holds_alternative<StatementValue>(pending.consumer);
          expect(scalar_type(operand.type) || operand.type == Type::never || void_statement, site.at, initializer
                 ? "seed needs an independently completing scalar result for this local initializer"
                 : "seed needs an independently completing scalar result for this operand");
          values.push_back({std::move(operand)});
          continue;
        }
        if (recipe.lexical_fragment())
          values.push_back({body.instance.operations.at(&site)});
        else if (const auto *call = std::get_if<OperandCall>(&recipe.inputs))
          values.push_back(complete_operand_call(extraction, extraction.owner_facts(body), site, *call, caller, read, true));
        else if (const auto *test = std::get_if<PreparedMembership>(&recipe.inputs))
          values.push_back({finish_membership(program, site, test->target, values.at(test->operand).operation)});
        else if (const auto *indexed = std::get_if<IndexedPlace>(&recipe.inputs)) {
          values.push_back({finish_index_operand(program, site, indexed->operation, values.at(*indexed->selector).operation)});
        } else if (const auto *field = std::get_if<FieldProjection>(&recipe.inputs)) {
          const auto &base = values.at(field->base).operation;
          auto operation = stored_field(program, extraction.owner_facts(body), site, base);
          require_readiness(operation, field->use, site.at);
          values.push_back({std::move(operation)});
        } else if (const auto *text = std::get_if<CStringAssertion>(&recipe.inputs)) {
          values.push_back({finish_c_string_assertion(site, values.at(text->input).operation)});
        } else if (const auto *write = std::get_if<PreparedWrite>(&recipe.inputs)) {
          auto destination = write->destination;
          if (write->selector)
            destination = finish_index_operand(program, site, std::move(destination), values.at(*write->selector).operation);
          if (destination.type != Type::never && write->input)
            destination = bind_write_source(program, site, std::move(destination), values.at(*write->input).operation);
          values.push_back({std::move(destination)});
        } else if (const auto *write = std::get_if<WriteOperands>(&recipe.inputs)) {
          if (const auto *prepared = std::get_if<TextDestination>(&write->target)) {
            values.push_back(complete_text_transfer(extraction, extraction.owner_facts(body), site,
                                                   write->policy.family, *prepared, read(write->input), caller));
            continue;
          }
          const auto &target = values.at(std::get<size_t>(write->target)).operation;
          if (target.type == Type::never) {
            values.push_back({abrupt_write_target(site)});
            continue;
          }
          const auto &source = read(write->input);
          if (site.kind == Kind::transfer) {
            const bool field = direct_text_field(program, target);
            if (field || product_transfer_policy(extraction, write->policy.family, target.type)) {
              const auto prepared = text_destination(site, target, target, field);
              values.push_back(complete_text_transfer(extraction, extraction.owner_facts(body), site,
                                                     write->policy.family, prepared, source, caller));
              continue;
            }
            expect(write->builtin, site.at, "seed needs a builtin operation without an unresolved override");
          }
          std::optional<size_t> native_slot;
          auto destination = site.kind == Kind::rebind
              ? reference_slot(program, body.instance.bindings, site, target, target, native_slot) : transfer_target(site, target);
          require_readiness(destination, write->use, site.at);
          values.push_back({bind_write_source(program, site, std::move(destination), source), {}, {}, native_slot});
        } else if (const auto *field = std::get_if<PreparedFieldInitializer>(&recipe.inputs)) {
          values.push_back({finish_field_initializer(program, site, field->write, values.at(field->input).operation,
                                               field->reference)});
        } else if (const auto *field = std::get_if<PreparedTextInitializer>(&recipe.inputs)) {
          const auto &source = values.at(field->input).operation;
          auto completed = complete_text_policy(extraction, extraction.owner_facts(body), site, field->policy.family,
                                                 {Type::string, field->owner, true}, source, caller, field->first);
          completed.operation.product_field = field->product_field;
          values.push_back(std::move(completed));
        } else if (const auto *text = std::get_if<PreparedTextOperation>(&recipe.inputs)) {
          auto operation = text->operation;
          const auto facts = extraction.owner_facts(body);
          complete_text_operands(operation, text->operands, read, [&](size_t i, const CheckedOperation &input) {
            check_text_operation_input(program, facts, text->operation.builtin, site.children[i]->at, i, input);
          });
          finish_text_operation(site, operation, text->lexical_slice);
          values.push_back({std::move(operation)});
        } else if (const auto *construction = std::get_if<PreparedConstruction>(&recipe.inputs)) {
          auto operation = construction->operation;
          std::optional<size_t> initializer;
          if (const auto *fields = std::get_if<PendingFieldWrites>(&construction->operands)) {
            if (fields->initializer) {
              auto completed = complete_initializer(extraction, site, std::move(operation), *fields->initializer, caller, read);
              operation = std::move(completed.operation);
              initializer = completed.method;
            }
            for (const auto &[input, pending] : fields->region_options) {
              if (capacity_completes(values.at(pending).operation, input->at)) continue;
              operation = abrupt_place(std::move(operation));
              break;
            }
            if (operation.type != Type::never && fields->exception_placement) {
              const auto &placement = values.at(*fields->exception_placement).operation;
              const auto &written = *site.children.back();
              const bool cause = site.exception_placement == Expression::ExceptionPlacement::cause;
              if (cause) require_wrapper_cause_type(program, site, operation.operand_type, placement.type, written.at, &written);
              const bool completes = cause ? exception_cause_completes(placement, written.at) : capacity_completes(placement, written.at);
              if (!completes) operation = abrupt_place(std::move(operation));
            }
            if (std::ranges::any_of(fields->writes, [&](size_t field) {
                  return values.at(field).operation.type == Type::never;
                }))
              operation = abrupt_place(std::move(operation));
            if (operation.type != Type::never && !fields->positional_operands.empty()) {
              const auto constructor = *operation.sum_constructor;
              const auto &alternative = program.sums.at(constructor.sum).alternatives.at(constructor.alternative);
              for (const auto &[ordinal, input] : fields->positional_operands) {
                const auto &source = values.at(input).operation;
                if (source.type == Type::never) {
                  operation = abrupt_place(std::move(operation));
                  break;
                }
                takes_payload(program, source, alternative.fields[ordinal].type, site.initializer_items()[ordinal]->at);
              }
            }
            if (operation.type != Type::never && fields->missing_field_error)
              implementation_gap(site.at, fields->missing_field_error);
          } else if (const auto *text = std::get_if<PendingTextOperands>(&construction->operands)) {
            complete_text_operands(operation, *text, read, [&](size_t i, const CheckedOperation &piece) {
              check_text_piece(program, site.children[i]->at, i, piece, *operation.text_allocation);
            });
            finish_text_allocation(operation);
          } else {
            const auto &operands = std::get<PendingArrayOperands>(construction->operands);
            if (operands.length && check_array_operand(program, values.at(*operands.length).operation, Type::uint64,
                                                       site.children.front()->at, true) == OperandCompletion::abrupt)
              operation = abrupt_place(std::move(operation));
            if (operation.type != Type::never && operands.fill) {
              const auto &element = program.arrays.at(operation.operand_type.identity).element;
              if (check_array_operand(program, values.at(*operands.fill).operation, element,
                                      site.children.back()->at, false) == OperandCompletion::abrupt)
                operation = abrupt_place(std::move(operation));
            }
          }
          if (site.kind == Kind::raise) operation.type = Type::never;
          if (operation.type == Type::never) operation.owns_exception_result = false;
          values.push_back({std::move(operation), initializer});
        } else values.push_back({scalar_node(site, std::get<ScalarOperands>(recipe.inputs), read)});
      }
      return values;
    }

    static AppliedValue apply_operand_recipes(BodyExtraction &extraction, BoundBody &body,
                                           ValueContinuation &continuation, std::vector<CompletedOperand> values) {
      const auto &pending = continuation.pending;
      const auto type = values.back().operation.type;
      for (size_t i = 0; i < pending.expression.size(); ++i) {
        const auto &recipe = pending.expression[i];
        // The ABI adapter and lexical fragments own these operation rows.
        if (std::holds_alternative<ScopeResultUse>(recipe.inputs) || recipe.lexical_fragment()) continue;
        if (const auto slot = values[i].native_slot)
          body.instance.bindings.at(*slot).native_reference_slot = true;
        const TextPolicyCall *policy = nullptr;
        if (const auto *write = std::get_if<WriteOperands>(&recipe.inputs)) policy = &write->policy;
        else if (const auto *field = std::get_if<PreparedTextInitializer>(&recipe.inputs)) policy = &field->policy;
        if (policy) {
          add_operation(body.instance, *recipe.site, apply_text_policy(extraction, body, *recipe.site,
              policy->family, policy->replay, std::move(values[i])));
          continue;
        }
        const auto *call = std::get_if<OperandCall>(&recipe.inputs);
        auto operation = call
            ? apply_operand_call(extraction, body, *recipe.site, *call, std::move(values[i]))
            : std::move(values[i].operation);
        if (const auto *construction = std::get_if<PreparedConstruction>(&recipe.inputs)) {
          record_extent_allocation(body, *recipe.site, operation);
          if (const auto *fields = std::get_if<PendingFieldWrites>(&construction->operands); fields && fields->initializer)
            operation = apply_initializer(extraction, body, *recipe.site, *fields->initializer,
                                          {std::move(operation), values[i].method});
        }
        add_operation(body.instance, *recipe.site, std::move(operation));
      }
      if (const auto *condition = std::get_if<ConditionalStatement>(&pending.consumer))
        return CompletedConditionalTest{check_conditional_test(*condition->site, type)};
      if (const auto *selection = std::get_if<CaseStatement>(&pending.consumer))
        return CompletedCaseSubject{*selection, type};
      if (const auto *guard = std::get_if<CaseGuard>(&pending.consumer))
        return CompletedCaseGuard{check_case_guard(guard->expression(), type)};
      if (std::holds_alternative<StatementValue>(pending.consumer)) return CompletedStatement{type};
      if (const auto *deferred = std::get_if<DeferredStatement>(&pending.consumer)) return *deferred;
      if (const auto *loop = std::get_if<LoopOperand>(&pending.consumer)) return CompletedLoopOperand{*loop, type};
      if (const auto *returned = std::get_if<AggregateReturn>(&pending.consumer))
        return bind_aggregate_return(extraction.declarations_.declarations_, body, *returned,
                                     body.instance.operations.at(pending.expression.back().site));
      if (const auto *returned = std::get_if<BorrowedReturn>(&pending.consumer)) {
        const auto &contract = continuation.context.sealed_result_ ? *continuation.context.sealed_result_ : body.instance.result;
        return bind_borrowed_return(body, contract, *returned, body.instance.operations.at(pending.expression.back().site));
      }
      if (const auto *use = std::get_if<OwningOperandUse>(&pending.consumer)) return *use;
      const auto *local = std::get_if<LocalDeclaration>(&pending.consumer);
      if (!local) {
        const auto &contract = continuation.context.sealed_result_ ? *continuation.context.sealed_result_ : body.instance.result;
        const auto end = bind_scalar_return(body, contract, std::get<ScalarReturn>(pending.consumer), type,
                                            continuation.guarded_returns);
        return CompletedScalarReturn{end, scalar_type(type)};
      }

      const auto &decl = local->declaration();
      const auto &initializer = pending.expression.back();
      const bool scope_result = std::holds_alternative<ScopeResultUse>(initializer.inputs);
      if (decl.declaration_kind != "val" && !scope_result)
        return &body.instance.operations.at(initializer.site);
      if (type == Type::never) {
        CheckedOperation abrupt;
        abrupt.type = type;
        add_operation(body.instance, decl, std::move(abrupt));
        return type;
      }
      if (decl.declaration_kind != "val") return CompletedScopeInitializer{type};
      const auto &destination = local->destination ? *local->destination : type;
      if (inline_aggregate_type(destination)) {
        const auto &source = body.instance.operations.at(initializer.site);
        takes_payload(extraction.declarations_.declarations_, source, destination, decl.children.front()->at);
      } else
        expect(scalar_type(type) && scalar_type(destination) && transfers_value(type, destination),
               decl.at, "seed needs an admitted value transfer");
      require_local_name(extraction.input_owners(body), decl.at, decl.text);
      const bool fixed = local->group->fixed_binding;
      const auto binding = add_local(body, decl.text, destination, true, fixed, fixed, 0);
      add_operation(body.instance, decl, local_declaration(destination, binding, true));
      return binding;
    }

    static BodyBinding collect_remainder(BodyExtraction &extraction, size_t id, ValueContinuation continuation,
                                         const AppliedValue &applied) {
      Frame frame(extraction, id, true);
      frame.blocks_ = std::move(continuation.blocks);
      static_cast<LexicalContext &>(frame) = std::move(continuation.context);
      frame.pending_patterns_ = std::move(continuation.patterns);
      frame.guarded_returns_ = std::move(continuation.guarded_returns);
      frame.return_patterns_ = std::move(continuation.return_patterns);
      if (const auto *returned = std::get_if<CompletedScalarReturn>(&applied)) {
        if (returned->prepared && (frame.method_ ||
            std::get<ScalarReturn>(continuation.pending.consumer).site->kind == Kind::return_value))
          frame.record_replay_departure({ReplayCompletion::returned}, frame.replay_paths_);
        CheckedOperation operation;
        operation.type = returned->type;
        return frame.collect_blocks(std::move(operation));
      }
      if (const auto *end = std::get_if<Type>(&applied)) {
        if (const auto *local = std::get_if<LocalDeclaration>(&continuation.pending.consumer))
          return frame.collect_blocks(frame.finish_local_group(frame.local_group_statement(), *local->group, *end));
        if (std::holds_alternative<AggregateReturn>(continuation.pending.consumer)) {
          const auto &source = frame.body_.instance.operations.at(continuation.pending.expression.back().site);
          frame.record_aggregate_return(source);
        }
        CheckedOperation operation;
        operation.type = *end;
        return frame.collect_blocks(std::move(operation));
      }
      const auto &pending = continuation.pending;
      const auto &cursor = frame.blocks_.back();
      const bool final = cursor.next_statement == cursor.block->children.size();
      if (const auto *use = std::get_if<OwningOperandUse>(&applied)) {
        const auto &source = frame.body_.instance.operations.at(pending.expression.back().site);
        const auto &result = frame.remember(*use->site, frame.finish_owning_operand_use(*use, source));
        if (final || result.type == Type::never) return frame.collect_blocks(frame.statement_result(result, final));
        return frame.collect_blocks();
      }
      if (const auto *loop = std::get_if<CompletedLoopOperand>(&applied)) {
        auto progress = frame.bind_loop_header(loop->bound, loop->type);
        if (auto *pending = std::get_if<PendingValue>(&progress)) return frame.suspend_value(std::move(*pending));
        return frame.collect_blocks(frame.start_loop(loop->bound.site, std::move(std::get<CheckedOperation>(progress))));
      }
      if (const auto *deferred = std::get_if<DeferredStatement>(&applied)) {
        const auto &call = frame.body_.instance.operations.at(deferred->site->children.front().get());
        auto result = frame.finish_deferred_call(*deferred->site, call);
        if (result.type == Type::never) return frame.collect_blocks(std::move(result));
        return frame.collect_blocks();
      }
      if (const auto *statement = std::get_if<CompletedStatement>(&applied)) {
        if (final || statement->type == Type::never) {
          const auto &value = pending.expression.back();
          CheckedOperation scope_result;
          scope_result.type = statement->type;
          const auto &operation = std::holds_alternative<ScopeResultUse>(value.inputs) ? scope_result
              : frame.body_.instance.operations.at(value.site);
          return frame.collect_blocks(frame.statement_result(operation, final));
        }
        return frame.collect_blocks();
      }
      if (const auto *test = std::get_if<CompletedConditionalTest>(&applied)) {
        const auto &condition = std::get<ConditionalStatement>(pending.consumer);
        if (test->abrupt) return frame.collect_blocks(frame.finish_abrupt_condition(condition, final));
        if (frame.resumable_arms(*condition.site)) {
          frame.enter_conditional_block(condition);
          return frame.collect_blocks();
        }
        auto end = frame.collect_conditional_statement(condition, final);
        if (final || end.type == Type::never) return frame.collect_blocks(std::move(end));
        return frame.collect_blocks();
      }
      const auto finish_case = [&](CaseProgress progress) -> BodyBinding {
        std::optional<CheckedOperation> end;
        if (auto waiting = frame.advance_case(std::move(progress), final, end))
          return frame.suspend_value(std::move(*waiting));
        return frame.collect_blocks(std::move(end));
      };
      if (const auto *selection = std::get_if<CompletedCaseSubject>(&applied)) {
        const auto &site = selection->selection.subject();
        // A direct scope's call row is sealed later. Its completed scalar
        // result needs no borrowed-target information for arm selection.
        CheckedOperation scalar;
        scalar.type = selection->type;
        const auto &subject = implicit_scope_call(site) ? scalar : frame.body_.instance.operations.at(&site);
        return finish_case(frame.collect_case_statement(selection->selection, subject, final));
      }
      if (const auto *guard = std::get_if<CompletedCaseGuard>(&applied)) {
        auto &waiting = std::get<CaseGuard>(continuation.pending.consumer);
        return finish_case(frame.collect_case_arms(waiting.statement, std::move(waiting.scan), final, guard->abrupt));
      }
      if (const auto *completed = std::get_if<CompletedCaseResult>(&applied)) {
        const auto &request = std::get<CaseResultDemand>(pending.consumer);
        auto operation = apply_case(frame.body_.instance, request.input, completed->result);
        return finish_case(frame.finish_case_statement(request.statement, std::move(operation), final));
      }
      const auto &local = std::get<LocalDeclaration>(pending.consumer);
      const auto &decl = local.declaration();
      if (const auto *scope = std::get_if<CompletedScopeInitializer>(&applied)) {
        // The ABI adapter still owns the child invocation row.
        CheckedOperation initializer;
        initializer.type = scope->type;
        frame.remember(decl, frame.declaration(decl, local.group->fixed_binding, &initializer));
      } else if (const auto *initializer = std::get_if<const CheckedOperation *>(&applied)) {
        const auto &result = frame.remember(decl, frame.declaration(decl, local.group->fixed_binding, *initializer,
                                                  local.destination ? &*local.destination : nullptr));
        if (result.type == Type::never)
          return frame.collect_blocks(frame.finish_local_group(frame.local_group_statement(), *local.group, result.type));
      } else frame.publish_local(decl.at, decl.text, std::get<Local>(applied));
      auto next = frame.continue_local_group(local);
      if (auto *waiting = std::get_if<PendingValue>(&next)) return frame.suspend_value(std::move(*waiting));
      if (const auto *selection = std::get_if<CaseStatement>(&next))
        return finish_case(frame.prepare_case_statement(*selection, final));
      if (std::get<Type>(next) == Type::never)
        return frame.collect_blocks(frame.body_.instance.operations.at(local.group));
      return frame.collect_blocks();
    }

    static BodyBinding collect_return_patterns(BodyExtraction &extraction, size_t id, PendingReturnBindings pending,
                                               const CompletedResult &result, size_t destination) {
      expect(result.may_complete_normally, pending.patterns.front().conditional->children.front()->at,
             "seed needs independent result evidence before a bound return pattern");
      if (destination == id)
        publish_guarded_returns(extraction.bodies_.at(id).instance, pending.guarded_returns, result.contract);
      Frame fragment(extraction, id, true);
      fragment.scopes_.front() = std::move(pending.inputs);
      fragment.here_ = std::move(pending.here);
      fragment.exception_holders_ = std::move(pending.exception_holders);
      if (destination == id) fragment.sealed_result_ = &result.contract;
      else fragment.sealed_supplier_result_ = &result.contract;
      fragment.return_patterns_.emplace(ReturnPatternCursor{std::move(pending.patterns)});
      if (fragment.enter_return_pattern()) return fragment.collect_blocks();
      return {};
    }

  private:
    Frame(BodyExtraction &extraction, size_t id, bool executable)
        : extraction_(extraction), body_(extraction.bodies_[id]), id_(id), executable_(executable),
          method_(body_.outline ? nullptr : &extraction.method(body_.instance.method)),
          form_(method_ ? *method_->source : *body_.outline->source),
          module_(method_ ? method_->module : body_.outline->module) {}

    const CheckedOperation &extract_product_field_initializers() {
      const auto &body = *form_.body;
      expect(body.kind == Kind::block, body.at, "seed needs a block of field initializers");
      const auto parameters = method_->input_parameters();
      size_t required = 0;
      for (const auto &field : parameters)
        required += reference_product(declarations(), field.type) && !field.selects_caller_ref_slot()
            ? declarations().schemas.at(field.type.identity).fields.size() : 1;
      std::set<std::pair<std::string, std::string>> written;
      for (const auto &item : body.children) {
        const auto &statement = item->kind == Kind::return_tail ? *item->children.front() : *item;
        expect(statement.kind == Kind::typed_expression && statement.annotation == Type::void_type,
               item->at, "seed needs a discarded field initializer");
        const auto &write = ungrouped_expression(*statement.children.front());
        expect((write.kind == Kind::rebind || write.kind == Kind::transfer) &&
               write.children.size() == 2,
               item->at, "seed needs an initialization of a named product field");
        const auto &destination = *write.children.front();
        const auto &base = destination.kind == Kind::field ? *destination.children.front() : destination;
        const auto field = std::ranges::find(parameters, base.text, &Parameter::name);
        expect(base.kind == Kind::name && field != parameters.end(), item->at,
               "seed needs an initialization of a named product field");
        const bool embedded = reference_product(declarations(), field->type) && !field->selects_caller_ref_slot();
        expect(embedded ? destination.kind == Kind::field : destination.kind == Kind::name, item->at,
               "seed needs an initialization of a scalar or pointer field");
        std::string embedded_name;
        bool pointer = field->selects_caller_ref_slot();
        if (embedded) {
          const auto &schema = declarations().schemas.at(field->type.identity);
          const auto &member = schema.fields[product_field(schema, destination)];
          embedded_name = member.source->name;
          pointer = member.storage == PlaceKind::pointer;
          expect(pointer || (member.storage == PlaceKind::value && scalar_type(member.type)), item->at,
                 "seed needs an initialization of a scalar or pointer field");
        }
        expect(written.emplace(field->name, embedded_name).second, item->at,
               "seed needs one initialization per product field");
        const auto &value = *write.children[1];
        if (pointer)
          expect(write.kind == Kind::rebind && value.kind == Kind::null_ref, item->at,
                 "seed needs null initialization for a pointer field");
        else
          expect(write.kind == Kind::transfer && (bare_numeral(value) || constant_array_element(value)), item->at,
                 "seed needs literal initialization for a scalar field");
        extract(*item);
      }
      expect(written.size() == required, body.at, "seed needs an initializer for every product field");
      return remember(body, CheckedOperation{});
    }

    void bind_mirrored_inputs(std::span<const Parameter> parameters) {
      for (const auto &[slot, constraint] : method_->slice_parameters) {
        const auto &pattern = *parameters[slot].mirrored_slice;
        CasePattern::Slice receipt{constraint.supplied, constraint.stop_inclusive};
        size_t written = 0;
        for (size_t field = 0; field < constraint.fields.size(); ++field) {
          if (!(constraint.supplied & (1u << field))) continue;
          const auto &binding = *pattern.case_bindings.at(written++);
          if (binding.declaration_kind.empty()) continue;
          const auto type = constraint.fields[field].value_or(Type::selector_field);
          const auto place = declare(binding.at, binding.text, type, true, false, binding.fixed_binding, 0);
          remember(binding, place_operand(body_.instance, place));
          receipt.bindings[field] = &binding;
          if (!constraint.fields[field])
            body_.selector_fields.emplace(*place.place, BoundSelectorField{slot, &pattern, field});
        }
        CheckedOperation operation;
        operation.case_pattern.slice_pattern = std::make_shared<CasePattern::Slice>(receipt);
        remember(pattern, std::move(operation));
        body_.instance.frame.slice_inputs.emplace(slot, receipt);
      }
    }

    BodyBinding extract_body() {
      if (tracks_defer_inputs() || tracks_exits()) replay_departures_.emplace();
      if (delayed_supplier_body()) {
        const auto &action = *body_.outline->delayed_defer->site;
        deferred_binding_limit_ = 0;
        enter_protected_block({&action, supplied_, first_protected_clause(action)});
        return collect_blocks();
      }
      if (method_) {
        const auto parameters = method_->input_parameters();
        for (size_t i = 0; i < parameters.size(); ++i) {
          if (parameters[i].name.empty() && parameters[i].mirrored_slice) {
            auto unnamed = parameters[i];
            unnamed.name = "$slice." + std::to_string(i);
            bind_input(unnamed, method_->parameters[i]);
          } else bind_input(parameters[i], method_->parameters[i]);
        }
        bind_mirrored_inputs(parameters);
        if (const auto destination = method_->caller_result_owner)
          body_.instance.frame.owners.try_emplace(input_owner(*destination), std::nullopt);
        if (method_->sum_initializer) body_.instance.frame.owners.try_emplace(input_owner(0), std::nullopt);
        if (const auto initializer = method_->exception_initializer) {
          const auto &fields = declarations().schemas.at(*declarations().exception_types.at(*initializer).schema).fields;
          for (const auto &field : fields) {
            auto input = *field.source;
            input.owner = method_->input_owners().back().name;
            input.declaration_kind = "ref";
            input.fixed_binding = true;
            bind_input(input, field.type);
          }
        }
        for (size_t i = 0; i < method_->here.size(); ++i) {
          const auto &formal = form_.parameters.at(i);
          const auto &contract = method_->here[i];
          const auto bound_owner = [&](std::optional<size_t> role) -> std::optional<size_t> {
            if (!role) return {};
            if (*role == 0) return size_t{0};
            const auto owner = input_owner(*role - 1);
            expect(body_.instance.frame.owners.contains(owner), formal.at, "here declaration has no established owner");
            return owner;
          };
          std::vector<size_t> offered;
          for (const auto role : here_input_roles(declarations(), contract, formal.at))
            offered.push_back(*bound_owner(role));
          const auto result_owner = bound_owner(contract.result.owner);
          expect(!find(formal.name) && here_.emplace(formal.name, HereFormal{&contract, std::move(offered), result_owner, i}).second,
                 formal.at, "duplicate here parameter name");
        }
      } else {
        for (const auto &offered : body_.outline->parameters) bind_input(offered, offered.type);
      }
      const bool discard_group_result = supplied_group() && result_contract().type == Type::void_type;
      if (executable_ && (method_ ? !method_->product_initializer && result_contract().type.has_value()
                                  : direct_scope_body() || body_.outline->here.has_value()) &&
          form_.body->kind == Kind::block && !form_.body->scoped && !form_.body->receiving) {
        enter_block(*form_.body, discard_group_result);
        return collect_blocks();
      }
      const auto &end = method_ && method_->product_initializer ? extract_product_field_initializers()
                                                               : extract(*form_.body, discard_group_result);
      finish_body(end);
      return take_pending_patterns();
    }

    const CheckedOperation &finish_local_group(const Expression &statement, const Expression &group, const Type &type) {
      CheckedOperation end;
      end.type = type;
      if (&statement != &group) remember(group, end);
      return remember(statement, std::move(end));
    }

    const Expression &local_group_statement() const {
      const auto &cursor = blocks_.back();
      return *cursor.block->children[cursor.next_statement - 1];
    }

    LocalProgress continue_local_group(const LocalDeclaration &local) {
      auto next = bind_local_declarations(*local.group, local.declarator + 1, true);
      if (const auto *type = std::get_if<Type>(&next)) finish_local_group(local_group_statement(), *local.group, *type);
      return next;
    }

    ValueContinuation suspend_value(PendingValue pending) {
      note_case_guard_write();
      record_open_replay_departure();
      return {std::move(pending), std::move(blocks_), std::move(static_cast<LexicalContext &>(*this)),
              std::move(pending_patterns_), std::move(guarded_returns_), std::move(return_patterns_)};
    }

    void enter_block(const Expression &block, bool discard_result = false, BlockExit exit = {}) {
      require_executable_expression(block);
      expect(!block.scoped && !block.receiving, block.at, "seed needs an ordinary lexical block");
      enter_group(block);
      blocks_.push_back({&block, 0, discard_result, std::move(exit)});
    }

    void enter_protected_block(ProtectedBlock state) {
      const auto &block = enter_protected_clause(state);
      const bool deferred = state.statement->kind == Kind::deferred;
      if (deferred && (open_scope_result() || (!body_.outline && !result_contract().type))) discarded_defer_block_ = &block;
      enter_block(block, deferred, std::move(state));
    }

    static size_t first_protected_clause(const Expression &statement) {
      return statement.binding == "fallback" ? 1 : 0;
    }

    void enter_deferred_block(const Expression &statement) {
      require_defer_registration(statement);
      auto after_registration = supplied_;
      supplied_ = call_supplies(true);
      deferred_binding_limit_ = body_.instance.bindings.size();
      ProtectedBlock state{&statement, supplied_, first_protected_clause(statement)};
      state.registration_supplies.emplace(std::move(after_registration));
      state.registration_paths = replay_paths_;
      replay_defer_block_ = &statement;
      enter_protected_block(std::move(state));
    }

    const CheckedOperation *finish_protected_block(ProtectedBlock state, const CheckedOperation &result) {
      const bool deferred = state.statement->kind == Kind::deferred;
      leave_protected_clause(state, result, deferred);
      if (state.clause < state.statement->children.size()) {
        enter_protected_block(std::move(state));
        return nullptr;
      }
      const auto &statement = *state.statement;
      if (deferred) {
        finish_deferred_exits(state);
        if (!state.registration_supplies) return nullptr;
        discarded_defer_block_ = nullptr;
        deferred_binding_limit_.reset();
        replay_defer_block_ = nullptr;
        supplied_ = std::move(*state.registration_supplies);
        replay_paths_ = std::move(state.registration_paths);
        return &remember(statement, deferred_registration(statement));
      }
      return &remember(statement, protected_result(std::move(state)));
    }

    void enter_conditional_block(ConditionalStatement condition) {
      const auto *outer = return_operand_;
      if (inferred_conditional_return(condition)) return_operand_ = condition.site;
      ConditionalBlock state{condition, body_.value_returns.size(), supplied_, outer, nullptr, replay_paths_};
      const auto &test = *condition.site->children.front();
      if (test.kind == Kind::return_test) {
        require_executable_expression(test);
        scopes_.emplace_back();
        if (!remember(test, bind_return_test(test)).return_test->possible) {
          scopes_.pop_back();
          state.then_result = &unselected_arm();
          enter_block(*condition.site->children[2], condition.discard_result, std::move(state));
          return;
        }
      }
      enter_block(*condition.site->children[1], condition.discard_result, std::move(state));
    }

    void enter_case_block(CaseBlock state) {
      state.outer_return_operand = return_operand_;
      if (state.statement.returned_by && !result_contract().type) return_operand_ = state.statement.site;
      const auto &body = state.body();
      // The header already owns its receiver scope. The ordinary block adds
      // the body scope, and both survive an operand suspension in that body.
      enter_block(body, false, std::move(state));
    }

    CaseProgress finish_case_block(CaseBlock state, const CheckedOperation &result, bool final) {
      return_operand_ = state.outer_return_operand;
      finish_case_body(state.scan, {std::move(state.header), ArmValue{result.type, result.view}}, &result);
      return collect_case_arms(state.statement, std::move(state.scan), final);
    }

    std::optional<PendingValue> advance_case(CaseProgress progress, bool final, std::optional<CheckedOperation> &end) {
      end.reset();
      while (const auto *local = std::get_if<LocalDeclaration>(&progress)) {
        const auto &decl = local->declaration();
        const auto &initializer = body_.instance.operations.at(decl.children.front().get());
        if (remember(decl, declaration(decl, local->group->fixed_binding, &initializer)).type == Type::never) {
          end = finish_local_group(local_group_statement(), *local->group, Type::never);
          return {};
        }
        auto next = continue_local_group(*local);
        if (auto *pending = std::get_if<PendingValue>(&next)) return std::move(*pending);
        const auto *selection = std::get_if<CaseStatement>(&next);
        if (!selection) {
          if (std::get<Type>(next) == Type::never) end = body_.instance.operations.at(local->group);
          return {};
        }
        progress = prepare_case_statement(*selection, final);
      }
      if (auto *pending = std::get_if<PendingValue>(&progress)) return std::move(*pending);
      if (auto *arm = std::get_if<CaseBlock>(&progress)) enter_case_block(std::move(*arm));
      else {
        auto &result = std::get<CheckedOperation>(progress);
        if (final || result.type == Type::never) end = std::move(result);
      }
      return {};
    }

    std::optional<CheckedOperation> finish_conditional_block(ConditionalBlock state, const CheckedOperation &arm,
                                                            bool final) {
      const auto condition = state.statement;
      const auto &statement = *condition.site;
      finish_arm_returns(*statement.children.front(), !state.then_result, state.first_return);
      if (!state.then_result) {
        state.first_return = body_.value_returns.size();
        if (statement.children.front()->kind == Kind::return_test) scopes_.pop_back();
        state.then_result = &arm;
        // Start the alternate arm with the supplies established by the test.
        state.supplies = std::exchange(supplied_, std::move(state.supplies));
        state.paths = std::exchange(replay_paths_, std::move(state.paths));
        enter_block(*statement.children[2], condition.discard_result, std::move(state));
        return {};
      }
      return_operand_ = state.outer_return_operand;
      const auto &result = remember(statement, join_conditional_arms(statement, *state.then_result, arm,
          std::move(state.supplies), std::move(state.paths), condition.discard_result || condition.discard_guard));
      return finish_conditional_statement(condition, result, final);
    }

    const CheckedOperation &remember_wrapped_statement(const Expression &statement, const Expression &inner,
                                                       CheckedOperation op) {
      const auto &result = remember(inner, std::move(op));
      for (auto *wrapper = &statement; wrapper != &inner; wrapper = wrapper->children.front().get()) {
        CheckedOperation outer;
        outer.type = result.type;
        remember(*wrapper, std::move(outer));
      }
      return body_.instance.operations.at(&statement);
    }

    const CheckedOperation &remember_loop(LoopSite site, CheckedOperation op) {
      return remember_wrapped_statement(*site.statement, *site.loop, std::move(op));
    }

    std::optional<CheckedOperation> start_loop(LoopSite site, CheckedOperation header) {
      if (header.type == Type::never) return statement_result(remember_loop(site, std::move(header)), false);
      enter_block(*site.loop->children[site.loop->loop_body_index()], true, begin_loop_body(site, std::move(header)));
      return {};
    }

    const CheckedOperation *finish_loop_block(LoopBlock state, const Type &type) {
      const auto site = state.site;
      if (state.body_terminates.has_value())
        return &remember_loop(site, finish_loop(std::move(state), type == Type::never));
      finish_loop_body(state, type);
      if (!site.loop->range_has_empty_arm()) return &remember_loop(site, finish_loop(std::move(state)));
      begin_empty_range_arm(state);
      enter_block(*site.loop->children[site.loop->loop_body_index() + 1], true, std::move(state));
      return nullptr;
    }

    std::optional<CheckedOperation> finish_nested_block(BlockCursor &finished, const CheckedOperation &result, bool final) {
      const CheckedOperation *statement = &result;
      if (auto *condition = std::get_if<ConditionalBlock>(&finished.exit))
        return finish_conditional_block(std::move(*condition), result, final);
      if (auto *loop = std::get_if<LoopBlock>(&finished.exit))
        statement = finish_loop_block(std::move(*loop), result.type);
      else if (auto *state = std::get_if<ProtectedBlock>(&finished.exit)) {
        const auto *outer = state->outer_statement;
        const auto *attempt = state->statement;
        const auto patterns_before = state->patterns_before;
        statement = finish_protected_block(std::move(*state), result);
        if (statement && outer && outer != attempt) {
          const bool tail = outer->kind == Kind::return_tail;
          for (auto *group = tail ? outer->children.front().get() : outer;
               group != attempt; group = group->children.front().get())
            remember(*group, grouped_result(*statement));
          if (tail) {
            const auto &contract = result_contract();
            const auto &source = body_.instance.operations.at(outer->children.front().get());
            CheckedOperation end;
            if (const auto use = owning_operand_use(*outer))
              return remember(*outer, finish_owning_operand_use(*use, source));
            if (contract.borrowed() && (scalar_type(source.type) || inline_aggregate_type(source.type))) {
              const auto returned = prepare_borrowed_return(*outer, contract, outer->at);
              end.type = bind_borrowed_return(body_, contract, returned, source);
              return end;
            }
            if (contract.aggregate_value() && source.type != Type::void_type) {
              end.type = bind_aggregate_return(declarations(), body_, {outer, *contract.type}, source);
              record_aggregate_return(source);
              return end;
            }
            const bool guarded = !contract.type && (result_guarded_ || patterns_before != pending_patterns_.size());
            end.type = bind_ready_scalar_return({outer, guarded}, statement->type);
            return end;
          }
          statement = &body_.instance.operations.at(outer);
        }
      }
      if (statement) return statement_result(*statement, final);
      return {};
    }

    BodyBinding collect_blocks(std::optional<CheckedOperation> end = {}) {
      while (true) {
        auto &active = blocks_.back();
        if (!end) {
          BlockPause pause;
          const Type *context = nullptr;
          if (const auto *group = std::get_if<GroupBlock>(&active.exit)) context = context_type(group->numeric_result);
          else if (const auto *arm = std::get_if<CaseBlock>(&active.exit)) context = context_type(arm->scan.result_context);
          else if (const auto *choice = std::get_if<ConditionalBlock>(&active.exit))
            context = context_type(choice->statement.numeric_result);
          else if (const auto *guard = protected_result_arm()) context = context_type(guard->numeric_result);
          auto result = bind_block_statements(*active.block, active.next_statement, active.discard_result, &pause, context);
          if (!std::holds_alternative<std::monostate>(pause.next)) active.next_statement = pause.next_statement;
          if (auto *pending = std::get_if<PendingValue>(&pause.next)) return suspend_value(std::move(*pending));
          if (const auto *conditional = std::get_if<ConditionalStatement>(&pause.next)) {
            enter_conditional_block(*conditional);
            continue;
          }
          if (const auto *selection = std::get_if<CaseStatement>(&pause.next)) {
            const bool final = active.next_statement == active.block->children.size();
            if (auto pending = advance_case(prepare_case_statement(*selection, final), final, end))
              return suspend_value(std::move(*pending));
            continue;
          }
          if (const auto *site = std::get_if<LoopSite>(&pause.next)) {
            for (auto *wrapper = site->statement; wrapper != site->loop; wrapper = wrapper->children.front().get())
              require_executable_expression(*wrapper);
            require_executable_expression(*site->loop);
            auto progress = bind_loop_header({*site, {}});
            if (auto *pending = std::get_if<PendingValue>(&progress)) return suspend_value(std::move(*pending));
            end = start_loop(*site, std::move(std::get<CheckedOperation>(progress)));
            continue;
          }
          if (const auto *attempt = std::get_if<TrySite>(&pause.next)) {
            for (auto *site = attempt->statement; ; site = site->children.front().get()) {
              require_executable_expression(*site);
              if (site == attempt->attempt) break;
            }
            ProtectedBlock state{attempt->attempt, supplied_};
            state.outer_statement = attempt->statement;
            state.patterns_before = pending_patterns_.size();
            state.named_result = attempt->named_result;
            state.region_schema = std::move(attempt->region_schema);
            state.numeric_result = std::move(attempt->numeric_result);
            enter_protected_block(std::move(state));
            continue;
          }
          if (const auto *site = std::get_if<const Expression *>(&pause.next)) {
            const auto *nested = *site;
            if (nested->kind == Kind::deferred) {
              require_executable_expression(*nested);
              enter_deferred_block(*nested);
            } else if (context && active.next_statement == active.block->children.size()) {
              enter_block(*nested, active.discard_result, GroupBlock{*context});
            } else enter_block(*nested, active.discard_result);
            continue;
          }
          end = std::move(result);
        }

        auto finished = std::move(active);
        blocks_.pop_back();
        if (std::holds_alternative<OperandBoundary>(finished.exit)) {
          expect(pending_patterns_.empty(), finished.block->at,
                 "seed needs an independent result contract for a return pattern in a case or try operand");
          return FinishedOperandBlock{std::move(guarded_returns_)};
        }
        scopes_.pop_back();
        if (blocks_.empty() && return_patterns_) {
          if (!return_patterns_->in_suffix) {
            const auto &matched = remember(*finished.block, std::move(*end));
            finish_return_pattern(matched.type);
          }
          end.reset();
          if (blocks_.empty() && !enter_return_pattern()) return {};
          continue;
        }
        const auto &result = remember(*finished.block, std::move(*end));
        if (blocks_.empty()) {
          if (auto *action = std::get_if<ProtectedBlock>(&finished.exit)) {
            finish_protected_block(std::move(*action), result);
            if (blocks_.empty()) return take_pending_patterns();
            end.reset();
            continue;
          }
          finish_body(result);
          return take_pending_patterns();
        }
        const auto &parent = blocks_.back();
        const bool final = parent.next_statement == parent.block->children.size();
        if (auto *arm = std::get_if<CaseBlock>(&finished.exit)) {
          if (auto pending = advance_case(finish_case_block(std::move(*arm), result, final), final, end))
            return suspend_value(std::move(*pending));
          continue;
        }
        end = finish_nested_block(finished, result, final);
        if (end && !final && end->type != Type::never) end.reset();
      }
    }

    BodyBinding take_pending_patterns() {
      if (!executable_ || pending_patterns_.empty()) return {};
      return PendingReturnBindings{std::move(scopes_.front()), std::move(here_), std::move(exception_holders_),
                                   std::move(pending_patterns_), std::move(guarded_returns_)};
    }

    void finish_body(const CheckedOperation &end) {
      if (tracks_defer_inputs()) {
        body_.drain_inputs_complete = true;
        const auto add_drain = [&](const ReplayPaths &paths) {
          for (const auto &path : paths)
            for (const auto &[site, registration] : path.registered) {
              auto input = path.input(site->at);
              input.guard = registration.guard;
              body_.drain_inputs[site].push_back({std::move(input), registration.unresolved_supplies});
            }
        };
        if (end.type != Type::never) add_drain(replay_paths_);
        if (replay_departures_)
          for (const auto &[departure, paths] : *replay_departures_) {
            if (departure.call_failure()) {
              auto candidates = remaining_call_failures(departure);
              if (candidates.empty()) continue;
              auto escaping = paths;
              require_exit(escaping, {departure.source, std::move(candidates)});
              add_drain(escaping);
            } else add_drain(paths);
          }
      }
      if (tracks_exits()) {
        if (end.type != Type::never) record_replay_departure({ReplayCompletion::normal}, replay_paths_);
        body_.completions = std::move(replay_departures_);
      }
      expect(body_.instance.frame.owners.size() == owners().size(), form_.at,
             "seed needs an input for every formal owner");
      if (body_.instance.result.type) {
        const auto &result = *body_.instance.result.type;
        if (result == Type::never) {
          if (end.type != Type::never && !body_.pending_bottom_exit) body_.pending_bottom_exit = &form_.at;
          return;
        }
        if (end.type != Type::never && result != Type::void_type && !body_.scope_feedback) {
          if (form_.ordinary_procedure()) {
            body_.owes_fallthrough_result = true;
            return;
          }
          expect(form_.supplied_group, form_.at, "seed needs a reachable return for this result");
          const auto &tail = *form_.body->children.back();
          const auto &value = body_.instance.operations.at(&tail);
          const auto &contract = body_.instance.result;
          if (contract.borrowed())
            check_borrowed_result(contract, borrowed_result_owner(contract, tail.at), value, tail.at);
          else takes_complete_value(tail, value, result);
        }
      } else {
        expect(end.type == Type::void_type || end.type == Type::never,
               form_.at, "seed needs a declared result for a value tail");
        if (end.type == Type::void_type && !body_.void_exit) {
          if (!body_.result_groups.empty()) body_.void_fallthrough = reaching_guard();
          else body_.void_exit = form_.body.get();
        }
      }
    }
    static void publish_guarded_returns(CheckedInstance &instance, const std::vector<ValueReturn> &guarded_returns,
                                        const ResultContract &result) {
      for (const auto &returned : guarded_returns) {
        const auto &type = std::get<Type>(returned.source);
        expect(type == Type::never || (type == Type::void_type && *result.type == Type::void_type) ||
               transfers_value(type, *result.type), returned.site->at,
               "a return controlled by a pending match needs a compatible independent result");
        add_operation(instance, *returned.site, value_return(*result.type));
      }
    }

    bool enter_return_pattern() {
      auto &cursor = *return_patterns_;
      cursor.in_suffix = false;
      while (cursor.next < cursor.patterns.size()) {
        auto &pending = cursor.patterns[cursor.next++];
        const auto &conditional = *pending.conditional;
        const auto &test = *conditional.children.front();
        scopes_.resize(1);
        scopes_.push_back(std::move(pending.visible));
        scopes_.emplace_back();
        supplied_ = std::move(pending.supplied);
        catches_ = std::move(pending.catches);
        before_iterations_ = std::move(pending.before_iterations);
        protected_depth_ = pending.protected_depth;
        deferred_binding_limit_ = pending.deferred_binding_limit;
        if (!remember(test, bind_return_test(test)).return_test->possible) continue;
        enter_block(*conditional.children[1], pending.discarded);
        return true;
      }
      return false;
    }

    void finish_return_pattern(const Type &matched) {
      auto &cursor = *return_patterns_;
      const auto &pending = cursor.patterns[cursor.next - 1];
      const auto &conditional = *pending.conditional;
      expect(pending.discarded || matched == Type::never || matched == body_.instance.operations.at(&conditional).type,
             conditional.at, "seed needs compatible conditional results");
      scopes_.pop_back();
      if (!pending.continuation || matched == Type::never) return;
      // Only a completing match reaches the as-yet unbound statements in this block.
      cursor.in_suffix = true;
      blocks_.push_back({pending.continuation, pending.next_statement, true, {}});
    }
  };

  std::optional<Allocator> call_allocator(const BoundCall &call, size_t role) const {
    if (!call.installs_handler) {
      const auto &outline = bodies_[call.callee].outline;
      const auto &allocators = outline && outline->direct_scope() ? outline->allocators : call.owners;
      const auto found = allocators.find(role);
      return found == allocators.end() ? std::nullopt : std::optional{found->second};
    }
    // The outlined handler's operands are established at its installation.
    // A required input role has already passed the capture's access check.
    const auto &target = *bodies_[call.callee].outline;
    const auto owner = target.owners.at(role).value();
    return owner ? Allocator{Allocator::input, null_target - 1 - owner} : Allocator{Allocator::lexical};
  }

  bool may_share_manager(const BoundBody &body, const Allocator &left, const Allocator &right) const {
    if (left == right) return true;
    if (left.kind != Allocator::input || right.kind != Allocator::input) return false;
    const auto facts = owner_facts(body);
    const auto left_placement = facts.owner_placement(input_owner(left.place));
    const auto right_placement = facts.owner_placement(input_owner(right.place));
    return (!left_placement || *left_placement == OwnerPlacement::region) &&
           (!right_placement || *right_placement == OwnerPlacement::region);
  }

  bool collect_local_manager_claims(const BoundBody &body, const Allocator &owner,
                                    size_t ordinal, bool allocation, std::set<size_t> &claims) const {
    // Inner selections appear first. A different input role can share the
    // controller, but only an exact role proves the incoming link shadowed.
    for (const auto &scope : body.manager_scopes) {
      const auto first = allocation ? scope.first_allocation : scope.first_call;
      const auto past = allocation ? scope.past_allocation : scope.past_call;
      if (ordinal < first || ordinal >= past || !may_share_manager(body, scope.owner, owner)) continue;
      claims.insert(scope.claims.begin(), scope.claims.end());
      if (scope.owner == owner) return true;
    }
    return false;
  }

  struct ManagerReach {
    using Input = std::pair<size_t, Allocator>;
    size_t completed = 0;
    std::map<Input, std::set<size_t>> known;
    std::deque<std::pair<Input, size_t>> pending;

    void enter(size_t callee, size_t role, size_t claim) {
      const Input input{callee, {Allocator::input, role}};
      if (known[input].insert(claim).second) pending.emplace_back(input, claim);
    }
  };

  template <typename Pass>
  void visit_manager_input(const BoundCall &call, Pass pass) const {
    for (const auto &[formal, _] : bodies_[call.callee].instance.frame.owners) {
      const auto role = null_target - 1 - formal;
      if (const auto owner = call_allocator(call, role)) pass(role, *owner);
    }
  }

  void prepare_inherited_claim(BoundBody &body, size_t allocation, size_t claim, ManagerReach &reach) {
    const auto *site = body.managed_allocations[allocation];
    auto &op = body.instance.operations.at(site);
    const auto type = op.operand_type;
    const bool counted = type.kind == Type::array;
    if (!counted && !scalar_type(type) && !(type.kind == Type::product && !site->constructor_arguments))
      implementation_gap(site->at, "an inherited managed acquisition for this construction shape");
    const auto &definition = method(claim);
    const auto &concrete = definition.parameters.front();
    const auto discriminator = declarations_.declarations_.schemas.at(concrete.identity).concrete_discriminator;
    const auto &candidates = declarations_.modules_.at(definition.module).managed_claims;
    const auto matching = std::ranges::find_if(candidates, [&](size_t id) {
      const auto &candidate = method(id);
      return candidate.parameters.front() == concrete && candidate.parameters.size() == (counted ? 2u : 1u);
    });
    if (matching == candidates.end())
      implementation_gap(site->at, "the inherited manager has no linked claim for the requested construction shape");
    const auto closed = specialize_managed_claim(*matching, type, site->at);
    if (*method(closed).result.type->target != type)
      implementation_gap(site->at, "the inherited manager has no linked claim for the requested type " + type_name(type));
    const auto callee = demand_direct_body(closed, site->at, {{input_owner(0), OwnerPlacement::region}});
    auto arms = op.managed_claim_dispatch ? *op.managed_claim_dispatch
                                         : std::vector<CheckedOperation::ManagedClaimArm>{};
    const auto prior = std::ranges::find(arms, discriminator, &CheckedOperation::ManagedClaimArm::discriminator);
    if (prior != arms.end()) {
      if (prior->callee != callee)
        implementation_gap(site->at, "inherited interpretations select different claims for this manager");
      return;
    }
    arms.push_back({discriminator, callee});
    op.managed_claim_dispatch = std::make_shared<const std::vector<CheckedOperation::ManagedClaimArm>>(std::move(arms));
    const auto owner = op.extent_allocator.value();
    body.inherited_claim_calls.insert(body.calls.size());
    body.calls.push_back({site, callee, {{0, owner}}});
    // The selected claim itself runs under this binding, including its
    // bookkeeping allocations. A fit miss bypasses only the direct reserve.
    reach.enter(callee, 0, claim);
  }

  bool prepare_inherited_managers(ManagerReach &reach) {
    const auto ready = bodies_.size();
    // Newly checked bodies seed written selections once. Later rounds
    // consume only new (body, input role, claim) facts and newly demanded bodies.
    for (; reach.completed < ready; ++reach.completed) {
      auto &body = bodies_[reach.completed];
      if (body.manager_scopes.empty()) continue;
      for (size_t edge = 0; edge < body.calls.size(); ++edge) {
        const auto &call = body.calls[edge];
        visit_manager_input(call, [&](size_t role, const Allocator &owner) {
          std::set<size_t> claims;
          collect_local_manager_claims(body, owner, edge, false, claims);
          for (const auto claim : claims) reach.enter(call.callee, role, claim);
        });
      }
      for (size_t allocation = 0; allocation < body.managed_allocations.size(); ++allocation) {
        const auto &op = body.instance.operations.at(body.managed_allocations[allocation]);
        std::set<size_t> claims;
        collect_local_manager_claims(body, op.extent_allocator.value(), allocation, true, claims);
        for (const auto claim : claims) prepare_inherited_claim(body, allocation, claim, reach);
      }
    }
    std::deque<std::pair<ManagerReach::Input, size_t>> waiting_for_body;
    while (!reach.pending.empty()) {
      const auto [input, claim] = reach.pending.front();
      reach.pending.pop_front();
      const auto &[id, actual] = input;
      if (id >= ready) {
        waiting_for_body.emplace_back(input, claim);
        continue;
      }
      auto &body = bodies_[id];
      for (size_t edge = 0; edge < body.calls.size(); ++edge) {
        if (body.inherited_claim_calls.contains(edge)) continue;
        const auto &call = body.calls[edge];
        visit_manager_input(call, [&](size_t role, const Allocator &owner) {
          if (actual != owner) return;
          std::set<size_t> local;
          if (!collect_local_manager_claims(body, owner, edge, false, local))
            reach.enter(call.callee, role, claim);
        });
      }
      for (size_t allocation = 0; allocation < body.managed_allocations.size(); ++allocation) {
        const auto &op = body.instance.operations.at(body.managed_allocations[allocation]);
        if (op.extent_allocator.value() != actual) continue;
        std::set<size_t> local;
        if (!collect_local_manager_claims(body, actual, allocation, true, local))
          prepare_inherited_claim(body, allocation, claim, reach);
      }
    }
    reach.pending = std::move(waiting_for_body);
    return ready < bodies_.size();
  }

  const SymbolBindings &supplier_drain_supplies(const Outline &outline) const {
    const auto &site = *outline.here;
    // The loop shares the supplier's drain. Nested scopes restore their own bindings.
    if (site.before_supplier_iteration) return *site.before_supplier_iteration;
    return site.supplier_supplies;
  }

  template<typename Consume>
  void apply_replay_input(const ReplayInput &input, const CallCompletions::Completed &completions,
                          Consume consume) const {
    if (!completions.reached(input.guard)) return;
    if (!input.drain) {
      consume(input);
      return;
    }
    const auto &body = bodies_[input.drain->owner];
    if (!body.drain_inputs_complete) {
      auto open = input;
      open.opaque = true;
      open.local.clear();
      consume(open);
      return;
    }
    const auto action = body.drain_inputs.find(input.drain->registration);
    if (action == body.drain_inputs.end()) return;
    for (const auto &arrival : action->second) {
      if (!completions.reached(arrival.input.guard)) continue;
      auto applied = arrival.input;
      applied.unresolved_supplies.insert(input.unresolved_supplies.begin(), input.unresolved_supplies.end());
      for (const auto &[symbol, guard] : arrival.unresolved_supplies)
        if (completions.reached(guard)) {
          applied.supplied.erase(symbol);
          applied.unresolved_supplies.insert(symbol);
        }
      applied.at = input.at;
      applied.opaque = input.opaque;
      if (applied.opaque) applied.local.clear();
      consume(applied);
    }
  }

  struct NativeLoanRoutes {
    std::vector<std::vector<size_t>> callers;
    std::vector<size_t> open;

    std::vector<bool> complete() const {
      std::vector<bool> reaches_open(callers.size());
      std::vector<size_t> pending;
      const auto mark = [&](size_t node) {
        if (reaches_open[node]) return;
        reaches_open[node] = true;
        pending.push_back(node);
      };
      for (const auto node : open) mark(node);
      for (size_t i = 0; i < pending.size(); ++i)
        for (const auto caller : callers[pending[i]]) mark(caller);
      return reaches_open;
    }
  };

  struct NativeLoans {
    std::set<size_t> closed_literals;
    std::set<std::pair<size_t, const Expression *>> closed_forwarding;
    std::vector<size_t> exposed_bodies;
  };

  NativeLoans complete_native_loans(size_t executable) const {
    // Without a native handoff there are no exposed descriptors to trace.
    if (std::ranges::none_of(bodies_ | std::views::take(executable), [](const BoundBody &body) {
          return body.native_here_body() || std::ranges::any_of(body.here_invocations, [](const auto &use) {
            return use.native_loan != nullptr;
          });
        })) return {};
    const auto &program = declarations_.declarations_;
    struct Loan {
      size_t receiver;
      const Expression *site;
      size_t source;
      bool literal;
      bool function;
    };
    std::vector<Loan> loans;

    // Node IDs above the body range identify the receiver's actual here
    // input slots. A slot depends on its literal or on the forwarded slot.
    std::vector<size_t> first_slot{executable};
    for (size_t id = 0; id < executable; ++id) {
      const auto &body = bodies_[id];
      const auto count = body.outline ? body.outline->here_sources.size() : method(body.instance.method).here.size();
      first_slot.push_back(first_slot.back() + count);
    }
    NativeLoanRoutes routes{std::vector<std::vector<size_t>>(first_slot.back()), {}};
    std::vector<std::vector<size_t>> slot_sources(first_slot.back() - executable);
    const auto slot = [&](size_t body, size_t ordinal) -> std::optional<size_t> {
      if (body >= executable || ordinal >= first_slot[body + 1] - first_slot[body]) return {};
      return first_slot[body] + ordinal;
    };
    const auto depend = [&](size_t user, std::optional<size_t> target) {
      if (target) routes.callers.at(*target).push_back(user);
      else routes.open.push_back(user);
    };
    const auto body_target = [&](size_t body) -> std::optional<size_t> {
      if (body >= executable) return {};
      return body;
    };
    const auto bind_slot = [&](size_t receiver, size_t ordinal, std::optional<size_t> source) {
      if (const auto target = slot(receiver, ordinal)) {
        if (source) slot_sources[*target - executable].push_back(*source);
        depend(*target, source);
      } else if (receiver < executable) {
        routes.open.push_back(receiver);
      }
    };

    for (size_t id = 0; id < executable; ++id) {
      const auto &body = bodies_[id];
      if (body.outline) {
        const auto &outline = *body.outline;
        for (size_t i = 0; i < outline.here_sources.size(); ++i)
          bind_slot(id, i, slot(outline.supplier, outline.here_sources[i]));
      }
      for (const auto &call : body.calls)
        if (call.pending_inputs) depend(id, body_target(call.callee));
      for (const auto call : body.ambient_calls) {
        const auto &arms = ambient_calls_.at(call).arms;
        if (arms.empty()) routes.open.push_back(id);
        for (const auto &arm : arms) depend(id, body_target(arm.callee));
      }
      for (const auto &[site, operation] : body.instance.operations) {
        if (operation.native_call && operation.type != Type::never &&
            program.native_operations.at(*operation.native_call).contract.source->kind != Form::Kind::function)
          routes.open.push_back(id);
        if (operation.native_acquisition && operation.type != Type::never) {
          const auto &constructor = program.native_constructors.at(operation.native_acquisition->constructor);
          // Every successful owning acquisition registers a separate hook.
          if (!constructor.parent || constructor.source->kind != Form::Kind::function) routes.open.push_back(id);
        }
        if (operation.callee) depend(id, body_target(*operation.callee));
        if (operation.managed_claim) depend(id, body_target(*operation.managed_claim));
        if (operation.selector_dispatch) depend(id, body_target(operation.selector_dispatch->slice_callee));
        for (const auto entry : operation.mirrored_selector_entries) depend(id, body_target(entry));
        if (operation.selector_field_methods)
          for (const auto &arm : *operation.selector_field_methods) depend(id, body_target(arm.callee));
        if (operation.managed_claim_dispatch)
          for (const auto &arm : *operation.managed_claim_dispatch) depend(id, body_target(arm.callee));
        // A function value needs no symbol capture, but its body may do native work.
        if (operation.function_value_operand && operation.type != Type::never) routes.open.push_back(id);
        if (operation.invokes_here) depend(id, slot(id, *operation.invokes_here));
        if (operation.delayed_supplier_defer) depend(id, body_target(operation.delayed_supplier_defer->instance));
        for (size_t i = 0; i < operation.here_arguments.size(); ++i) {
          const auto &actual = operation.here_arguments[i];
          const auto *literal = std::get_if<CheckedOperation::SuppliedHere>(&actual);
          const auto source = literal ? body_target(literal->instance)
                                      : slot(id, std::get<CheckedOperation::ForwardedHere>(actual).input);
          if (operation.callee) bind_slot(*operation.callee, i, source);
          else if (operation.native_call && source) {
            depend(id, source);
            const auto &native = program.native_operations.at(*operation.native_call);
            loans.push_back({id, site, *source, literal != nullptr, native.contract.source->kind == Form::Kind::function});
          } else routes.open.push_back(id);
        }
      }
    }
    if (loans.empty()) return {};
    for (size_t i = 0; i < slot_sources.size(); ++i)
      if (slot_sources[i].empty()) routes.open.push_back(executable + i);

    const auto reaches_open = routes.complete();
    // A C function may independently call generated function entries. Their
    // implicit cleanup can still reach a descriptor currently lent to C.
    const bool open_entry = std::ranges::any_of(program.native_entries, [&](const auto &entry) {
      return program.methods.at(entry.method).source->kind == Form::Kind::function &&
          reaches_open.at(selected_.at(entry.method));
    });

    NativeLoans result;
    std::vector<bool> exposed(first_slot.back());
    std::vector<size_t> pending_sources;
    const auto expose = [&](size_t source) {
      if (exposed[source]) return;
      exposed[source] = true;
      if (source >= executable) pending_sources.push_back(source);
    };
    for (const auto &loan : loans) {
      if (!loan.function || open_entry || reaches_open[loan.source]) expose(loan.source);
      else if (loan.literal) result.closed_literals.insert(loan.source);
      else result.closed_forwarding.emplace(loan.receiver, loan.site);
    }
    // A foreign callback uses the descriptor originally supplied to the
    // slot. Follow the frozen forwarding edges, including lexical captures.
    for (size_t i = 0; i < pending_sources.size(); ++i)
      for (const auto source : slot_sources[pending_sources[i] - executable]) expose(source);
    for (size_t id = 0; id < executable; ++id)
      if (exposed[id]) result.exposed_bodies.push_back(id);
    return result;
  }

  void complete_here_replay(BodyDependencies &graph, std::span<const size_t> reached,
                            const CallCompletions::Completed &completions, const NativeLoans &loans) const {
    struct Attachment {
      HereReplay::Slot receiver;
      const ReplayInputs *inputs;
      const Location *at;
    };
    HereReplay routes;
    std::map<size_t, Attachment> attachments;
    const HereReplay::Environment opaque{{}, {}, {}, true};
    const auto forward = [&](size_t body, size_t source, const BoundCall &call, size_t destination) {
      const HereReplay::Slot incoming{body, source};
      if (!call.immediate_here) {
        routes.direct[incoming].insert(opaque);
        return;
      }
      auto &users = routes.forwarding[{call.callee, destination}];
      for (const auto &input : call.replay)
        apply_replay_input(input, completions, [&](const ReplayInput &entered) {
          users.push_back({incoming, HereReplay::at_entry(entered, bodies_[body].installed_selectors)});
        });
    };

    for (const auto id : reached) {
      const auto &body = bodies_[id];
      for (const auto &invocation : body.here_invocations) {
        auto &inputs = routes.direct[{id, invocation.slot}];
        const bool open_loan = invocation.native_loan && !loans.closed_forwarding.contains({id, invocation.native_loan});
        for (const auto &input : invocation.replay)
          apply_replay_input(input, completions, [&](const ReplayInput &entered) {
            inputs.insert(open_loan ? opaque : HereReplay::at_entry(entered, body.installed_selectors));
          });
      }
      for (const auto &supplied : body.replay_calls) {
        if (!loans.closed_literals.contains(supplied.callee)) continue;
        const auto &outline = *bodies_[supplied.callee].outline;
        for (size_t slot = 0; slot < outline.here_sources.size(); ++slot) {
          auto &users = routes.forwarding[{supplied.callee, slot}];
          for (const auto &input : supplied.replay)
            apply_replay_input(input, completions, [&](const ReplayInput &entered) {
              users.push_back({{id, outline.here_sources[slot]}, HereReplay::at_entry(entered, body.installed_selectors)});
            });
        }
      }
      if (body.outline && !body.outline->direct_scope() && !loans.closed_literals.contains(id)) {
        // An escaping/draining entry or a captured descriptor in another
        // literal needs its own invocation route before it can supply facts.
        const auto &outline = *body.outline;
        for (size_t slot = 0; slot < outline.here_sources.size(); ++slot)
          routes.forwarding[{id, slot}].push_back({{outline.supplier, outline.here_sources[slot]}, opaque});
      }
      for (const auto &call : body.calls) {
        const auto &callee = bodies_[call.callee];
        bool reached_call = false;
        for (const auto &input : call.replay)
          apply_replay_input(input, completions, [&](const ReplayInput &) { reached_call = true; });
        if (reached_call && callee.outline && callee.outline->direct_scope() && callee.outline->supplier == id) {
          const auto &captures = callee.outline->here_sources;
          for (size_t slot = 0; slot < captures.size(); ++slot) forward(id, captures[slot], call, slot);
        }
        const auto operation = body.instance.operations.find(call.site);
        if (operation == body.instance.operations.end()) continue;
        const auto &actuals = operation->second.here_arguments;
        for (size_t slot = 0; slot < actuals.size(); ++slot) {
          if (const auto *source = std::get_if<CheckedOperation::ForwardedHere>(&actuals[slot])) {
            if (reached_call) forward(id, source->input, call, slot);
          } else if (call.immediate_here) {
            const auto literal = std::get<CheckedOperation::SuppliedHere>(actuals[slot]).instance;
            attachments.emplace(literal, Attachment{{call.callee, slot}, &call.replay, &call.site->at});
          }
        }
      }
    }

    const auto invocations = routes.complete();
    graph.replay_callers.resize(bodies_.size());
    for (const auto id : reached) {
      for (const auto &supplied : bodies_[id].replay_calls) {
        const auto &outline = bodies_[supplied.callee].outline;
        if (!outline || !outline->here) continue;
        auto &callers = graph.replay_callers.at(supplied.callee);
        const auto attachment = attachments.find(supplied.callee);
        const auto retain_handoff = [&] {
          for (const auto &input : supplied.replay) {
            auto entered = &input;
            ReplayInput open;
            if (outline->here->handoff == HereHandoff::native && !loans.closed_literals.contains(supplied.callee)) {
              open = {outline->here->supplier_supplies, {}, input.at, true, false, {}, input.guard, input.drain};
              entered = &open;
            }
            apply_replay_input(*entered, completions, [&](const ReplayInput &actual) {
              callers.push_back({id, actual});
            });
          }
        };
        if (attachment == attachments.end()) {
          retain_handoff();
          continue;
        }
        if (attachment->second.inputs->empty()) continue;
        const auto entered = invocations.find(attachment->second.receiver);
        if (entered == invocations.end()) continue;
        for (const auto &invocation : entered->second) {
          // An open route cannot establish the receiver's supplies at entry.
          if (invocation.opaque) {
            retain_handoff();
            continue;
          }
          for (const auto &input : *attachment->second.inputs) {
            apply_replay_input(input, completions, [&](const ReplayInput &entered) {
              const auto entry = HereReplay::at_entry(entered, bodies_[id].installed_selectors);
              callers.push_back({id, HereReplay::compose(entry, invocation).input(attachment->second.at)});
            });
          }
        }
      }
    }
  }

  template<typename Use>
  void visit_completion_exits(const ReplayDepartures &departures, const SymbolBindings &categories, Use use) {
    const auto types = std::span(declarations_.declarations_.exception_types);
    for (const auto &[exit, paths] : departures) {
      if (exit.call_failure()) {
        for (const auto category : categories) {
          if (std::ranges::any_of(exit.prior_catches, [&](size_t prior) {
                return matches_failure(types, category, prior);
              })) continue;
          const auto incoming = exit.call_failure_at(category);
          const auto fact = completion_guards_.test({exit.source, {incoming}});
          const CallExit delivered{incoming.kind, category, exit.input, exit.through_capture};
          for (const auto &path : paths)
            use(path, delivered, false, completion_guards_.both(path.guard, fact));
        }
        continue;
      }
      const auto outcome = exit.kind == ReplayCompletion::thrown || exit.kind == ReplayCompletion::deferred_input
          ? CallExit{CallExit::thrown, exit.category}
          : exit.kind == ReplayCompletion::open ? CallExit{CallExit::open}
          : exit.kind == ReplayCompletion::supplier_open ? CallExit{CallExit::supplier_open, 0, exit.input, exit.through_capture}
          : exit.kind == ReplayCompletion::fatal ? CallExit{CallExit::fatal}
          : exit.kind == ReplayCompletion::supplier_return ? CallExit{CallExit::supplier_return, 0, exit.input, exit.through_capture}
          : exit.kind == ReplayCompletion::supplier_break ? CallExit{CallExit::supplier_break, 0, exit.input, exit.through_capture}
          : CallExit{CallExit::normal};
      for (const auto &path : paths)
        use(path, outcome, exit.kind == ReplayCompletion::returned, path.guard);
    }
  }

  struct DeferredExit {
    CallExit outcome;
    bool returns;
    CallCompletions::Guard reached;
  };

  static bool protected_supplier_exit(CallExit exit) {
    return exit.kind == CallExit::supplier_return || exit.kind == CallExit::supplier_break ||
        exit.kind == CallExit::supplier_thrown || exit.kind == CallExit::supplier_open;
  }

  struct DrainOutcome {
    CallExit pending;
    bool owes_result = false;
    bool residual = false;
    bool fatal = false;
    bool opaque = false;
    std::vector<size_t> queued = {};
    auto operator<=>(const DrainOutcome &) const = default;
  };

  struct DrainChange {
    std::optional<CallExit> replacement = {};
    bool residual = false, fatal = false, opaque = false;
    auto operator<=>(const DrainChange &) const = default;
  };

  static DrainChange deferred_change(const DeferredExit &action) {
    switch (action.outcome.kind) {
    case CallExit::normal:
      return action.returns ? DrainChange{action.outcome} : DrainChange{};
    case CallExit::thrown: return {.residual = true};
    case CallExit::fatal: return {.fatal = true};
    case CallExit::open: return {.opaque = true};
    default: return {action.outcome};
    }
  }

  static DrainOutcome apply_drain_change(DrainOutcome state, const DrainChange &change) {
    if (change.replacement && (protected_supplier_exit(*change.replacement) ||
        (state.pending.kind != CallExit::fatal && !protected_supplier_exit(state.pending)))) {
      state.pending = *change.replacement;
      state.owes_result = false;
    }
    state.residual |= change.residual;
    state.fatal |= change.fatal;
    state.opaque |= change.opaque;
    return state;
  }

  static DrainOutcome apply_deferred_exit(DrainOutcome state, const DeferredExit &action, bool keep_categories) {
    auto change = deferred_change(action);
    if (keep_categories && change.residual) {
      state.queued.push_back(action.outcome.category);
      change.residual = false;
    }
    return apply_drain_change(std::move(state), change);
  }

  using DrainArrivals = std::map<DrainOutcome, CallCompletions::Guard>;
  using DrainChanges = std::map<DrainChange, CallCompletions::Guard>;

  template<typename State>
  void join_drain_arrival(std::map<State, CallCompletions::Guard> &arrivals, State state,
                          CallCompletions::Guard reached) {
    const auto [row, added] = arrivals.try_emplace(std::move(state), reached);
    if (!added) row->second = completion_guards_.either(row->second, reached);
  }

  void join_drain_changes(DrainChanges &to, const DrainChanges &from, CallCompletions::Guard reached = 0) {
    for (const auto &[change, guard] : from)
      join_drain_arrival(to, change, completion_guards_.both(reached, guard));
  }

  DrainChanges sequence_drain_changes(const DrainChanges &newest, const DrainChanges &older) {
    DrainChanges result;
    for (const auto &[first, reached] : newest)
      for (const auto &[second, follows] : older) {
        auto merged = first;
        // A receiver-local return cannot replace a supplier transfer.
        // Two receiver-local returns have the same completion kind.
        if (second.replacement && (protected_supplier_exit(*second.replacement) || !first.replacement))
          merged.replacement = second.replacement;
        merged.residual |= second.residual;
        merged.fatal |= second.fatal;
        merged.opaque |= second.opaque;
        join_drain_arrival(result, merged, completion_guards_.both(reached, follows));
      }
    return result;
  }

  DrainChanges repeat_drain_changes(DrainChanges block, uint64_t count, bool prefixes) {
    const DrainChanges identity{{DrainChange{}, 0}};
    auto exact = identity;
    DrainChanges earlier;
    auto block_prefixes = identity;
    // For each binary block carry its exact length and its shorter prefixes.
    // Composition also allows distinct outcomes for successive occurrences.
    for (; count; count >>= 1) {
      if (count & 1) {
        if (prefixes) join_drain_changes(earlier, sequence_drain_changes(exact, block_prefixes));
        exact = sequence_drain_changes(exact, block);
      }
      if (count > 1) {
        if (prefixes) join_drain_changes(block_prefixes, sequence_drain_changes(block, block_prefixes));
        block = sequence_drain_changes(block, block);
      }
    }
    if (prefixes) join_drain_changes(exact, earlier);
    return exact;
  }

  template<typename CompleteAction>
  std::vector<DrainChanges> complete_repetitions(const BoundBody &body, CompleteAction complete_action) {
    const auto size = body.cleanup_steps.size();
    std::vector<bool> needed(size + 1);
    const auto require = [&](size_t history) { if (history != opaque_cleanup) needed[history] = true; };
    for (size_t i = size; i; --i) {
      const auto &step = body.cleanup_steps[i - 1];
      if (const auto *repeat = std::get_if<CleanupRepeat>(&step)) {
        require(repeat->partial);
        if (repeat->count)
          for (const auto &arm : body.cleanup_iterations[repeat->iteration]) require(arm.history);
        if (needed[i]) require(repeat->earlier);
      } else if (needed[i]) {
        if (const auto *action = std::get_if<CleanupAction>(&step)) require(action->earlier);
        else for (const auto &arm : std::get<CleanupChoice>(step)) require(arm.history);
      }
    }

    std::vector<DrainChanges> histories(size + 1), repeats(size + 1);
    histories[0].emplace(DrainChange{}, 0);
    const DrainChanges unknown{{DrainChange{.opaque = true}, 0}};
    const auto history = [&](size_t i) -> const DrainChanges & {
      return i == opaque_cleanup ? unknown : histories[i];
    };
    std::map<std::tuple<size_t, uint64_t, bool>, DrainChanges> powers;
    for (size_t i = 1; i <= size; ++i) {
      const auto &step = body.cleanup_steps[i - 1];
      if (const auto *repeat = std::get_if<CleanupRepeat>(&step)) {
        const auto [power, fresh] = powers.try_emplace({repeat->iteration, repeat->count, repeat->prefix});
        if (fresh) {
          DrainChanges iteration;
          if (repeat->count)
            for (const auto &arm : body.cleanup_iterations[repeat->iteration])
              join_drain_changes(iteration, history(arm.history), arm.reached);
          power->second = repeat_drain_changes(std::move(iteration), repeat->count, repeat->prefix);
        }
        repeats[i] = sequence_drain_changes(history(repeat->partial), power->second);
        if (needed[i]) histories[i] = sequence_drain_changes(repeats[i], history(repeat->earlier));
      } else if (needed[i]) {
        if (const auto *action = std::get_if<CleanupAction>(&step)) {
          DrainChanges changes;
          for (const auto &exit : complete_action(action->site))
            join_drain_arrival(changes, deferred_change(exit), exit.reached);
          histories[i] = sequence_drain_changes(changes, history(action->earlier));
        } else {
          for (const auto &arm : std::get<CleanupChoice>(step))
            join_drain_changes(histories[i], history(arm.history), arm.reached);
        }
      }
    }
    return repeats;
  }

  struct DeferredHandlerExits {
    struct Clause {
      size_t category;
      std::vector<DeferredExit> exits;
    };
    std::vector<Clause> clauses;
    std::optional<std::vector<DeferredExit>> finalizer;
  };

  template<typename Continue>
  void visit_bodyless_defer(DrainOutcome state, CallCompletions::Guard reached,
                            const DeferredHandlerExits &handler, bool keep_categories, Continue proceed) {
    const auto types = std::span(declarations_.declarations_.exception_types);
    auto incoming = std::exchange(state.queued, {});
    std::vector<size_t> unmatched;
    DrainArrivals active;
    active.emplace(std::move(state), reached);
    for (const auto category : incoming) {
      if (standard_wrapper(category)) {
        // This category does not identify the original matched object.
        unmatched.push_back(category);
        DrainArrivals open;
        for (const auto &[before, guard] : active) {
          auto next = before;
          next.opaque = true;
          join_drain_arrival(open, std::move(next), guard);
        }
        active = std::move(open);
        continue;
      }
      const auto clause = std::ranges::find_if(handler.clauses, [&](const auto &candidate) {
        return matches_failure(types, category, candidate.category);
      });
      if (clause == handler.clauses.end()) {
        unmatched.push_back(category);
        continue;
      }
      DrainArrivals next;
      for (const auto &[before, guard] : active)
        for (auto exit : clause->exits) {
          if (exit.outcome.kind == CallExit::thrown && exit.outcome.category == 0)
            exit.outcome.category = category;
          join_drain_arrival(next, apply_deferred_exit(before, exit, keep_categories),
                             completion_guards_.both(guard, exit.reached));
        }
      active = std::move(next);
    }
    for (const auto &[before, guard] : active) {
      auto joined = before;
      if (keep_categories) joined.queued.insert(joined.queued.begin(), unmatched.begin(), unmatched.end());
      else joined.residual |= !unmatched.empty();
      if (!handler.finalizer) proceed(std::move(joined), guard);
      else
        for (const auto &exit : *handler.finalizer)
          proceed(apply_deferred_exit(joined, exit, keep_categories), completion_guards_.both(guard, exit.reached));
    }
  }

  static bool deferred_extent_fits(const BoundBody &body) {
    const auto limit = cod_lang_deferred_max_members() + 1;
    const auto add = [&](uint64_t left, uint64_t right) {
      return left >= limit - right ? limit : left + right;
    };
    const auto multiply = [&](uint64_t count, uint64_t members) {
      return members && count > limit / members ? limit : count * members;
    };
    std::vector<uint64_t> counts(body.cleanup_steps.size() + 1);
    const auto bound = [&](size_t history) { return history == opaque_cleanup ? limit : counts[history]; };
    for (size_t i = 0; i < body.cleanup_steps.size(); ++i) {
      const auto &step = body.cleanup_steps[i];
      auto &members = counts[i + 1];
      if (const auto *action = std::get_if<CleanupAction>(&step)) members = add(1, bound(action->earlier));
      else if (const auto *choice = std::get_if<CleanupChoice>(&step))
        for (const auto &arm : *choice) members = std::max(members, bound(arm.history));
      else {
        const auto &repeat = std::get<CleanupRepeat>(step);
        uint64_t iteration = 0;
        for (const auto &arm : body.cleanup_iterations[repeat.iteration])
          iteration = std::max(iteration, bound(arm.history));
        members = add(add(bound(repeat.earlier), bound(repeat.partial)), multiply(repeat.count, iteration));
      }
    }
    for (const auto &[exit, paths] : *body.completions)
      for (const auto &path : paths)
        if (path.cleanup != opaque_cleanup && bound(path.cleanup) == limit) return false;
    return true;
  }

  template<typename Publish>
  void complete_deferred_exits(const BoundBody &body, const SymbolBindings &categories, Publish publish) {
    const bool extent_fits = deferred_extent_fits(body);
    const auto finish = [&](const DrainOutcome &state, CallCompletions::Guard reached) {
      if (state.fatal) {
        publish(CallExit{CallExit::fatal}, reached);
        return;
      }
      if (state.opaque) publish(CallExit{CallExit::open}, reached);
      if ((!state.residual && state.queued.empty()) || state.pending.kind == CallExit::fatal) {
        if (!state.owes_result || state.opaque) publish(state.pending, reached);
        else publish({CallExit::thrown, exception_id(ExceptionCategory::missing_return)}, reached);
      } else {
        publish(CallExit{CallExit::thrown, deferred_aggregate_id}, reached);
        publish(CallExit{CallExit::thrown, exception_id(ExceptionCategory::out_of_memory)}, reached);
        // The registration bound includes actions that might never fail.
        // It cannot prove a typed capacity failure.
        if (!extent_fits) publish(CallExit{CallExit::open}, reached);
      }
    };

    // Keep FIFO categories only while an earlier bodyless handler can
    // inspect them. Other drains retain just the presence of a residual.
    std::vector<bool> observes_queue(body.cleanup_steps.size() + 1);
    const auto observes = [&](size_t history) {
      return history != opaque_cleanup && observes_queue[history];
    };
    for (size_t i = 0; i < body.cleanup_steps.size(); ++i) {
      const auto &step = body.cleanup_steps[i];
      if (const auto *choice = std::get_if<CleanupChoice>(&step))
        observes_queue[i + 1] = std::ranges::any_of(*choice, [&](const auto &path) { return observes(path.history); });
      else if (const auto *action = std::get_if<CleanupAction>(&step))
        observes_queue[i + 1] = body.deferred_handlers.contains(action->site) || observes(action->earlier);
      else observes_queue[i + 1] = observes(std::get<CleanupRepeat>(step).earlier);
    }

    // History edges point to earlier successful registrations. Join equal
    // pending states before sending them to the older actions they share.
    std::vector<DrainArrivals> arriving(body.cleanup_steps.size() + 1);
    const auto enter = [&](size_t history, DrainOutcome state, CallCompletions::Guard reached) {
      if (!observes(history) && !state.queued.empty()) {
        state.residual = true;
        state.queued.clear();
      }
      if (history == 0) finish(state, reached);
      else if (history == opaque_cleanup) {
        state.opaque = true;
        finish(state, reached);
      } else join_drain_arrival(arriving.at(history), std::move(state), reached);
    };
    visit_completion_exits(*body.completions, categories,
        [&](const ReplayPath &path, CallExit exit, bool returned, auto reached) {
          const bool owes_result = body.owes_fallthrough_result && exit.kind == CallExit::normal && !returned;
          enter(path.cleanup, {exit, owes_result}, reached);
        });

    const auto complete = [&](const ReplayDepartures &raw) {
      std::vector<DeferredExit> result;
      visit_completion_exits(raw, categories, [&](const auto &, CallExit outcome, bool returns, auto reached) {
        result.push_back({outcome, returns, reached});
      });
      return result;
    };
    std::map<const Expression *, std::vector<DeferredExit>> actions;
    const auto complete_action = [&](const Expression *site) -> const std::vector<DeferredExit> & {
      const auto [row, added] = actions.try_emplace(site);
      if (added) row->second = complete(body.deferred_completions.at(site));
      return row->second;
    };
    const auto repeated = body.cleanup_iterations.empty()
        ? std::vector<DrainChanges>{} : complete_repetitions(body, complete_action);
    std::map<const Expression *, DeferredHandlerExits> handlers;
    for (size_t history = body.cleanup_steps.size(); history != 0; --history) {
      if (arriving[history].empty()) continue;
      const auto &step = body.cleanup_steps[history - 1];
      if (const auto *choice = std::get_if<CleanupChoice>(&step)) {
        for (const auto &alternative : *choice)
          for (const auto &[state, reached] : arriving[history])
            enter(alternative.history, state, completion_guards_.both(reached, alternative.reached));
        continue;
      }
      if (const auto *repeat = std::get_if<CleanupRepeat>(&step)) {
        for (const auto &[state, reached] : arriving[history])
          for (const auto &[change, guard] : repeated[history]) {
            auto applied = change;
            if (observes(repeat->earlier) && applied.residual) {
              // The finite ordinary transition carries residual presence.
              // An older bodyless handler needs the actual FIFO categories.
              applied.opaque = true;
              applied.residual = false;
            }
            enter(repeat->earlier, apply_drain_change(state, applied), completion_guards_.both(reached, guard));
          }
        continue;
      }
      const auto &registered = std::get<CleanupAction>(step);
      const bool keep_categories = observes(registered.earlier);
      const auto proceed = [&](DrainOutcome state, CallCompletions::Guard guard) {
        enter(registered.earlier, std::move(state), guard);
      };
      if (const auto handler = body.deferred_handlers.find(registered.site); handler != body.deferred_handlers.end()) {
        const auto [row, added] = handlers.try_emplace(registered.site);
        if (added) {
          for (const auto &clause : handler->second.clauses)
            row->second.clauses.push_back({clause.category, complete(clause.exits)});
          if (handler->second.finalizer) row->second.finalizer = complete(*handler->second.finalizer);
        }
        for (const auto &[state, reached] : arriving[history])
          visit_bodyless_defer(state, reached, row->second, keep_categories, proceed);
      } else {
        const auto &exits = complete_action(registered.site);
        for (const auto &[state, reached] : arriving[history])
          for (const auto &action : exits)
            proceed(apply_deferred_exit(state, action, keep_categories), completion_guards_.both(reached, action.reached));
      }
    }
  }

  CallCompletions::Completed complete_call_exits(const CompletedResults &results) {
    SymbolBindings categories;
    const auto add_categories = [&](const ReplayDepartures &departures) {
      for (const auto &[exit, paths] : departures)
        if (exit.kind == ReplayCompletion::thrown) categories.insert(exit.category);
    };
    for (const auto &body : bodies_) {
      if (body.completions) add_categories(*body.completions);
      if (body.owes_fallthrough_result)
        categories.insert(exception_id(ExceptionCategory::missing_return));
      for (const auto &[site, departures] : body.deferred_completions) add_categories(departures);
      for (const auto &[site, handler] : body.deferred_handlers) {
        for (const auto &clause : handler.clauses) add_categories(clause.exits);
        if (handler.finalizer) add_categories(*handler.finalizer);
      }
      if (!body.deferred_completions.empty() || !body.deferred_handlers.empty()) {
        categories.insert(deferred_aggregate_id);
        categories.insert(exception_id(ExceptionCategory::out_of_memory));
      }
    }

    using Completion = CallCompletions;
    std::vector<Completion::Rule> rules;
    std::vector<Completion::BodyRules> body_rules;
    std::vector<std::pair<const Location *, Completion::Guard>> bottom_checks, void_checks;
    body_rules.reserve(bodies_.size());
    for (size_t id = 0; id < bodies_.size(); ++id) {
      const auto &body = bodies_[id];
      const auto first = rules.size();
      const auto &exits = body.completions;
      const auto publish = [&](CallExit outcome, Completion::Guard reached) {
        rules.push_back({{{id}, outcome}, reached});
      };
      if (!exits || body.unrepresented_completion) {
        const auto reached = exits ? body.unrepresented_completion.value_or(0) : 0;
        // An open exit cannot establish a result through a pending call.
        if (!body.pending_void_exit) publish({CallExit::normal}, reached);
        publish({CallExit::open}, reached);
      }
      if (exits) {
        if (body.cleanup_steps.empty())
          visit_completion_exits(*exits, categories,
              [&](const auto &, CallExit outcome, bool returned, auto reached) {
                if (body.owes_fallthrough_result && outcome.kind == CallExit::normal && !returned) {
                  // An unrepresented drain may prepare a value before delivery.
                  outcome = body.unrepresented_completion ? CallExit{CallExit::open}
                      : CallExit{CallExit::thrown, exception_id(ExceptionCategory::missing_return)};
                }
                publish(outcome, reached);
              });
        else complete_deferred_exits(body, categories, publish);
      }
      const auto captures = body.completes_captured_here() ? std::span<const size_t>(body.outline->here_sources)
                                                         : std::span<const size_t>{};
      body_rules.push_back({first, rules.size(), body.here_exit_calls, captures});
      // A scalar already has an independent typed delivery. A provisional
      // void shape still owes an actual normal exit through the dependency.
      if (body.pending_void_exit && completed_result(body, results).type == Type::void_type)
        void_checks.emplace_back(body.pending_void_exit, completion_guards_.test({{id}, {{CallExit::normal}}}));
      if (body.pending_bottom_exit)
        bottom_checks.emplace_back(body.pending_bottom_exit,
            completion_guards_.test({{id}, {{CallExit::normal}, {CallExit::open}}}));

      // Body-wide consumers use conservative formal facts. Applications
      // replace the relevant queries with the exact supplied outlines.
      const bool ordinary = !body.outline && tracks_receiver_exits(declarations_.declarations_, method(body.instance.method));
      const auto inputs = ordinary ? method(body.instance.method).here.size() : captures.size();
      for (size_t input = 0; input < inputs; ++input) {
        const Completion::Subject formal{id, Completion::Subject::formal_exit, input};
        for (const auto kind : {CallExit::normal, CallExit::fatal, CallExit::open, CallExit::supplier_open,
                                CallExit::supplier_return, CallExit::supplier_break})
          rules.push_back({{formal, {kind}}, {}});
        if (ordinary) rules.push_back({{formal, {CallExit::supplier_open, 0, {}, true}}, {}});
      }
    }
    completion_guards_.bind_receivers(here_exit_calls_, body_rules, categories, rules);
    auto completed = completion_guards_.complete(rules);
    for (const auto &[at, guard] : void_checks)
      expect(completed.reached(guard), *at, "seed needs independent normal delivery for a pending call result");
    for (const auto &[at, guard] : bottom_checks)
      expect(!completed.reached(guard), *at, bottom_result_description);
    return completed;
  }

  CallCompletions::Completed collect_replay_edges(BodyDependencies &graph, size_t executable,
                                                  const CompletedResults &results) {
    if (installed_handlers_.empty()) {
      if (std::ranges::any_of(bodies_, [&](const BoundBody &body) {
            return body.pending_bottom_exit || body.pending_void_exit || (body.void_fallthrough && *body.void_fallthrough &&
                completed_result(body, results).type != Type::void_type);
          }))
        return complete_call_exits(results);
      return {};
    }
    const auto loans = complete_native_loans(executable);
    std::vector<size_t> pending;
    std::vector<size_t> ambient_callers;
    std::vector<bool> seen(executable);
    std::vector<BodyDependencies::ReplayEdge> foreign_callers;
    std::vector<size_t> foreign_targets;
    struct OpenFamily {
      size_t caller;
      const Location *at;
      ReplayInputs inputs;
    };
    std::vector<OpenFamily> open_families;
    struct FamilyEdges {
      std::vector<size_t> members;
      std::vector<BodyDependencies::ReplayEdge> callers;
    };
    std::map<size_t, FamilyEdges> families;
    const auto demand = [&](size_t body) {
      if (body >= seen.size()) seen.resize(bodies_.size());
      if (seen[body]) return;
      seen[body] = true;
      pending.push_back(body);
    };
    const auto edge = [&](size_t callee, size_t caller, const ReplayInput &input) {
      if (callee >= graph.replay_callers.size()) graph.replay_callers.resize(bodies_.size());
      graph.replay_callers[callee].push_back({caller, input});
      demand(callee);
    };
    const auto &program = declarations_.declarations_;
    const auto demand_family = [&](size_t family) -> FamilyEdges & {
      const auto [row, added] = families.try_emplace(family);
      if (added) {
        const auto &view = program.families.at(family);
        for (const auto method : view.methods) {
          const auto member = demand_body(method, view.at);
          row->second.members.push_back(member);
          demand(member);
        }
      }
      return row->second;
    };
    for (const auto &row : handler_ids_) {
      const auto target = handlers_.at(row.second);
      if (target.kind == ScopedHandlerTarget::frame) demand(target.id);
      else demand_family(target.id);
    }
    std::ranges::sort(pending);

    for (size_t i = 0; i < pending.size(); ++i) {
      const auto id = pending[i];
      // The executable closure is already bound. Other members of a
      // reached family contribute uses without creating executable rows.
      if (id >= executable) Frame::collect_body(*this, id, false);
      auto &body = bodies_[id];
      if (!body.ambient_current_uses.empty()) ambient_callers.push_back(id);
      for (const auto &call : body.replay_calls) {
        const auto &outline = bodies_[call.callee].outline;
        if (outline && outline->here) demand(call.callee);
        else for (const auto &path : call.replay) edge(call.callee, id, path);
      }
      for (const auto &call : body.replay_families)
        for (const auto &path : call.replay) demand_family(call.family).callers.push_back({id, path});
      for (const auto *site : body.instance.delayed_group_sites) {
        const auto &action = *body.instance.operations.at(site).delayed_supplier_defer;
        const auto &registration = bodies_[action.instance].outline->delayed_defer->registration;
        for (const auto &path : registration)
          edge(action.instance, body.outline->supplier,
               {supplier_drain_supplies(*body.outline), {}, &site->at, true, false, {}, path.guard});
      }
      for (const auto &call : body.calls) {
        const auto caller = call.deferred_to_supplier ? body.outline->supplier : id;
        ReplayInputs drain;
        if (call.deferred_to_supplier)
          for (const auto &path : call.replay)
            drain.push_back({supplier_drain_supplies(*body.outline), {}, &call.site->at, true, false, {}, path.guard});
        const auto &inputs = call.deferred_to_supplier ? drain : call.replay;
        if (call.symbolic_family) {
          for (const auto &input : inputs)
            demand_family(*call.symbolic_family).callers.push_back({caller, input});
          continue;
        }
        for (const auto &input : inputs) edge(call.callee, caller, input);
        if (!call.family || inputs.empty()) continue;
        const auto &selected = method(bodies_[call.callee].instance.method);
        for (const auto member : call.family->methods) {
          const auto &source = declarations_.method(member);
          if (source.definition == selected.definition && source.interpretation == selected.interpretation) continue;
          if (!source.here.empty()) {
            open_families.push_back({caller, &source.source->at, inputs});
            continue;
          }
          const auto target = select_body(member, source.source->at, true);
          for (const auto &input : inputs) edge(target, caller, input);
        }
      }

      if (body.foreign_calls.empty()) continue;
      if (foreign_callers.empty()) {
        // Native code can enter a generated C entry or invoke a descriptor
        // handed to a native bridge. CoD-only descriptors are reached by
        // following calls and forwarding from those entries and relays.
        for (const auto &entry : program.native_entries) foreign_targets.push_back(selected_.at(entry.method));
        foreign_targets.insert(foreign_targets.end(), loans.exposed_bodies.begin(), loans.exposed_bodies.end());
        for (const auto target : foreign_targets) demand(target);
      }
      for (const auto &call : body.foreign_calls) {
        auto input = call.input;
        if (call.supplier) input.supplied = supplier_drain_supplies(*body.outline);
        foreign_callers.push_back({call.supplier ? body.outline->supplier : id, std::move(input)});
      }
    }
    auto completions = complete_call_exits(results);
    const auto apply_edges = [&](std::vector<BodyDependencies::ReplayEdge> &edges) {
      if (std::ranges::none_of(edges, [](const auto &edge) { return edge.input.drain.has_value(); })) {
        std::erase_if(edges, [&](const auto &edge) { return !completions.reached(edge.input.guard); });
        return;
      }
      std::vector<BodyDependencies::ReplayEdge> entered;
      for (const auto &edge : edges)
        apply_replay_input(edge.input, completions, [&](const ReplayInput &input) {
          entered.push_back({edge.caller, input, edge.selector});
        });
      edges = std::move(entered);
    };
    for (auto &callers : graph.replay_callers) apply_edges(callers);
    for (auto &[family, edges] : families) apply_edges(edges.callers);
    apply_edges(foreign_callers);
    for (const auto &family : open_families)
      for (const auto &input : family.inputs)
        apply_replay_input(input, completions, [&](const ReplayInput &) {
          if (!bodies_[family.caller].unbound_replay) bodies_[family.caller].unbound_replay = family.at;
        });
    complete_here_replay(graph, pending, completions, loans);
    // Include installations found in replay-only bodies. At this point
    // every such installation's capture edge has already visited its target.
    std::map<size_t, std::set<size_t>> current_views;
    if (!ambient_callers.empty())
      for (const auto &body : bodies_)
        for (const auto &[site, guard] : body.publishing) {
          if (!completions.reached(guard)) continue;
          const auto &operation = body.instance.operations.at(site);
          current_views[*operation.symbol].insert(*operation.installs_handler);
        }

    const auto foreign = bodies_.size();
    graph.replay_callers.resize(foreign + !foreign_callers.empty());
    for (const auto id : ambient_callers) {
      auto &body = bodies_[id];
      for (const auto &call : body.ambient_current_uses) {
        apply_replay_input(call.replay, completions, [&](const ReplayInput &input) {
          const auto add_view = [&](size_t ordinal, std::optional<ReplaySelector> guard = {}) {
            const auto target = handlers_.at(ordinal);
            BodyDependencies::ReplayEdge edge{id, input, guard};
            if (target.kind == ScopedHandlerTarget::frame)
              graph.replay_callers.at(target.id).push_back(std::move(edge));
            else families.at(target.id).callers.push_back(std::move(edge));
          };
          auto selected = call.local_plan;
          if (call.replay.drain)
            if (const auto found = input.local.find(call.symbol); found != input.local.end()) selected = found->second;
          if (selected) {
            add_view(*selected);
            return;
          }
          const auto view = current_views.find(call.symbol);
          if (view == current_views.end() ||
              (view->second.size() > 1 && !input.complete_selectors &&
               body.installed_selectors.contains(call.symbol))) {
            if (!body.unbound_replay) body.unbound_replay = call.at;
            return;
          }
          const bool dynamic_view = view->second.size() > 1;
          for (const auto ordinal : view->second)
            add_view(ordinal, dynamic_view ? std::optional{ReplaySelector{call.symbol, ordinal}} : std::nullopt);
        });
      }
    }
    if (!foreign_callers.empty()) {
      for (const auto target : foreign_targets) graph.replay_callers[target].push_back({foreign, {}});
      graph.replay_callers[foreign] = std::move(foreign_callers);
    }
    // Allocate family graph nodes after all replay-only bodies have stable
    // indices. Each member feeds its view once; each use subtracts its supplies.
    for (auto &[family, edges] : families) {
      const auto node = graph.replay_callers.size();
      graph.family_nodes.emplace(family, node);
      graph.replay_callers.push_back(std::move(edges.callers));
      for (const auto member : edges.members) graph.replay_callers[member].push_back({node, {}});
    }
    return completions;
  }

  std::pair<BodyDependencies, CallCompletions::Completed> freeze_dependencies(size_t executable,
                                                                            const CompletedResults &results) {
    BodyDependencies graph;
    auto completions = collect_replay_edges(graph, executable, results);
    for (const auto &body : bodies_) {
      auto incoming = body.incoming;
      for (const auto &[symbol, guard] : body.guarded_incoming)
        if (!graph.replay_callers.empty() && completions.reached(guard)) incoming.insert(symbol);
      auto unbound = body.unbound_replay;
      std::map<size_t, const Location *> unresolved;
      if (!graph.replay_callers.empty())
        for (const auto &use : body.guarded_symbol_uses)
          apply_replay_input(use.input, completions, [&](const ReplayInput &input) {
            if (input.supplied.contains(use.symbol)) return;
            if (input.unresolved_supplies.contains(use.symbol)) {
              unresolved.try_emplace(use.symbol, input.at);
            } else incoming.insert(use.symbol);
          });
      for (const auto &[symbol, at] : unresolved)
        if (!unbound && !incoming.contains(symbol)) unbound = at;
      graph.direct.push_back({body.allocations, std::move(incoming), unbound});
    }
    if (graph.replay_callers.size() > bodies_.size()) graph.direct.resize(graph.replay_callers.size());
    if (!graph.replay_callers.empty()) {
      graph.selector_writes.resize(graph.replay_callers.size());
      for (size_t id = 0; id < bodies_.size(); ++id) graph.selector_writes[id] = std::move(bodies_[id].installed_selectors);
    }

    for (size_t id = 0; id < executable; ++id) {
      const auto &body = bodies_[id];
      if (const auto &outline = body.outline; outline && (outline->delayed_defer || outline->here))
        for (const auto &[role, actual] : outline->allocators)
          if (actual.kind == Allocator::input)
            graph.allocating_callers[{id, role}].emplace_back(outline->supplier, actual.place);
      for (const auto &call : body.calls) {
        for (const auto &[owner, input] : bodies_[call.callee].instance.frame.owners) {
          const auto role = null_target - 1 - owner;
          const auto actual = call_allocator(call, role);
          if (actual && actual->kind == Allocator::input)
            graph.allocating_callers[{call.callee, role}].emplace_back(id, actual->place);
        }
      }
    }
    return {std::move(graph), std::move(completions)};
  }

  // Read completed operation facts. A captured field belongs to the original
  // vector even when the root used to initialize it is subsequently rebound.
  struct CaptureFacts {
    std::map<size_t, const Expression *> local_inputs;
    std::set<size_t> writable_slots;
    std::map<size_t, const Expression *> fresh_regions;
    std::set<const Expression *> direct_placements;
    struct RootWrite {
      const Expression *site;
      const CheckedOperation *destination;
      const CheckedOperation *input;
    };
    std::vector<RootWrite> root_writes;
    std::vector<const Expression *> region_uses;
    std::set<const Expression *> root_receivers;

    explicit CaptureFacts(const BoundBody &body) {
      using Kind = Expression::Kind;
      const auto &instance = body.instance;
      const auto &operations = instance.operations;
      for (const auto &[site, op] : operations) {
        if (site->kind == Kind::pointer && op.binding && site->children.size() == 1 && !site->receiving)
          local_inputs.emplace(*op.binding, &ungrouped_expression(*site->children.front()));
        if (op.type.kind == Type::region && site->kind != Kind::make_region) region_uses.push_back(site);
        if (site->kind == Kind::field && op.operand_type.kind == Type::region_schema)
          root_receivers.insert(site->children.front().get());
        if (site->kind == Kind::rebind && op.view && site->children.size() == 2) {
          const auto destination = operations.find(&ungrouped_expression(*site->children.front()));
          const auto input = operations.find(&ungrouped_expression(*site->children.back()));
          if (destination != operations.end()) {
            const auto &place = destination->second;
            if (place.binding) writable_slots.insert(*place.binding);
            if (place.operand_type.kind == Type::region_schema && place.product_field)
              root_writes.push_back({site, &place, input == operations.end() ? nullptr : &input->second});
          }
        }
        for (size_t i = 0; i < op.arguments.size(); ++i) {
          if (!op.arguments[i].binding_slot || i >= op.argument_count(*site)) continue;
          const auto input = operations.find(&ungrouped_expression(op.argument(*site, i)));
          if (input != operations.end() && input->second.binding) writable_slots.insert(*input->second.binding);
        }
      }
      for (const auto *binding : body.direct_capture_bindings) {
        if (binding->kind == Kind::region_binding) {
          const auto &source = ungrouped_expression(*binding->children.front());
          if (const auto row = operations.find(binding); row != operations.end() && row->second.region_holder &&
              source.kind == Kind::make_region && !source.read_only)
            fresh_regions.emplace(*row->second.region_holder, &source);
        } else {
          for (const auto &local : binding->children) {
            if (local->declaration_kind != "ref" || local->children.size() != 1 || local->receiving) continue;
            const auto &source = ungrouped_expression(*local->children.front());
            if (source.kind == Kind::make_object) direct_placements.insert(&source);
          }
        }
      }
    }

    const Expression *origin(const CheckedInstance &instance, const Expression &source, bool fixed_only) const {
      auto *site = &ungrouped_expression(source);
      for (size_t hops = 0; site->kind == Expression::Kind::name && hops < local_inputs.size(); ++hops) {
        const auto row = instance.operations.find(site);
        if (row == instance.operations.end() || !row->second.binding) return nullptr;
        const auto binding = *row->second.binding;
        const auto &place = instance.bindings[binding];
        if (writable_slots.contains(binding) || place.native_reference_slot || place.array_selection_slot) return nullptr;
        const auto input = local_inputs.find(binding);
        if (input == local_inputs.end()) break;
        if (fixed_only && !place.fixed) return nullptr;
        site = input->second;
      }
      return site;
    }

    static bool may_precede(const Expression &site, const Expression &capture) {
      return site.at.source != capture.at.source || site.at.span.first < capture.at.span.first;
    }

    std::optional<std::set<size_t>> managers(const CheckedInstance &instance, const Expression &argument) const {
      const auto *capture = origin(instance, argument, false);
      if (!capture || !direct_placements.contains(capture)) return {};
      const auto &op = instance.operations.at(capture);
      if (std::holds_alternative<CheckedOperation::FreshPlacementRoot>(op.selected_root))
        return std::set<size_t>{};
      const auto *root = std::get_if<CheckedOperation::PlacementRoot>(&op.selected_root);
      if (!root || op.owners.size() != 1 || op.managed_claim || op.managed_claim_dispatch) return {};
      const auto owner = *op.owners.begin();
      const auto controller = instance.frame.region_controllers.find(owner);
      if (controller == instance.frame.region_controllers.end()) return {};
      const auto fresh = fresh_regions.find(controller->second);
      if (fresh == fresh_regions.end()) return {};

      // A full structural loan can expose the root slot. Selecting the
      // target of a root alone lends that target, independently of the slot.
      for (const auto *site : region_uses) {
        if (!may_precede(*site, *capture) || root_receivers.contains(site)) continue;
        const auto &use = instance.operations.at(site);
        if (use.owners.contains(owner) || use.region_holder == controller->second) return {};
      }
      std::set<size_t> concrete;
      for (const auto &item : fresh->second->initializer_items()) {
        const auto init = instance.operations.find(item.get());
        if (init == instance.operations.end() || init->second.product_field != root->field) continue;
        if (init->second.operand_type.kind == Type::product) concrete.insert(init->second.operand_type.identity);
        else if (const auto value = instance.operations.find(&ungrouped_expression(*item->children.back()));
                 value != instance.operations.end() && value->second.type.kind == Type::product)
          concrete.insert(value->second.type.identity);
        else return {};
      }
      if (concrete.empty()) return {};
      for (const auto &write : root_writes) {
        const auto &place = *write.destination;
        if (place.operand_type.identity != root->schema || place.product_field != root->field ||
            (!place.owners.empty() && !place.owners.contains(owner)) || !may_precede(*write.site, *capture)) continue;
        if (!write.input || write.input->type.kind != Type::product) return {};
        concrete.insert(write.input->type.identity);
      }
      return concrete;
    }
  };

  std::optional<size_t> captured_manager_input(const BoundBody &body, const CaptureFacts &facts,
                                               const Expression &manager) const {
    const auto &instance = body.instance;
    const auto *origin = facts.origin(instance, manager, true);
    if (!origin || origin->kind != Expression::Kind::field) return {};
    const auto &field = instance.operations.at(origin);
    if (!field.product_field || field.operand_type.kind != Type::product ||
        declarations_.declarations_.schemas.at(field.operand_type.identity).placement_root_field != field.product_field)
      return {};
    const auto *receiver = facts.origin(instance, *origin->children.front(), true);
    if (!receiver || receiver->kind != Expression::Kind::name) return {};
    const auto &view = instance.operations.at(receiver);
    for (size_t i = 0; i < instance.frame.inputs.size(); ++i) {
      const auto &input = instance.frame.inputs[i];
      if (!input.binding_slot && view.place == input.place) return i;
    }
    return {};
  }

  void complete_abstract_acquisitions() const {
    const auto &program = declarations_.declarations_;
    std::map<size_t, CaptureFacts> facts;
    const auto captures = [&](size_t id) -> const CaptureFacts & {
      return facts.try_emplace(id, bodies_[id]).first->second;
    };
    for (size_t id = 0; id < bodies_.size(); ++id) {
      const auto &body = bodies_[id];
      for (const auto *site : body.abstract_acquisitions) {
        const auto &manager = *site->construction_reuser;
        const auto &operation = body.instance.operations.at(site);
        const auto &type = body.instance.operations.at(&manager).type;
        std::set<size_t> missing;
        for (size_t identity = 0; identity < program.schemas.size(); ++identity) {
          const auto &schema = program.schemas[identity];
          if (schema.abstract_parents.empty()) continue;
          const Type concrete{Type::product, schema.source->name, identity};
          if (program.conforms_to(concrete, type) && std::ranges::none_of(*operation.managed_claim_dispatch,
              [&](const auto &arm) { return arm.discriminator == schema.concrete_discriminator; }))
            missing.insert(identity);
        }
        if (missing.empty()) continue;
        const auto reject = [&](size_t identity) {
          implementation_gap(manager.at, "no managed acquisition for " +
              program.schemas[identity].source->name + " in the selected composition");
        };
        const auto input = captured_manager_input(body, captures(id), manager);
        if (!input || std::ranges::any_of(program.native_entries,
            [&](const auto &entry) { return entry.method == body.instance.method; }))
          reject(*missing.begin());
        bool incoming = false;
        for (size_t caller_id = 0; caller_id < bodies_.size(); ++caller_id) {
          const auto &caller = bodies_[caller_id];
          if (std::ranges::any_of(caller.instance.operations,
              [&](const auto &row) { return row.second.function_value_entry == id; }))
            reject(*missing.begin());
          for (const auto &edge : caller.calls) {
            if (edge.callee != id) continue;
            incoming = true;
            const auto operation = caller.instance.operations.find(edge.site);
            if (operation == caller.instance.operations.end() || edge.installs_handler ||
                edge.symbolic_family || operation->second.callee != id ||
                *input >= operation->second.argument_count(*edge.site))
              reject(*missing.begin());
            const auto &argument = operation->second.argument(*edge.site, *input);
            const auto possible = captures(caller_id).managers(caller.instance, argument);
            if (!possible) reject(*missing.begin());
            for (const auto identity : *possible)
              if (missing.contains(identity)) reject(identity);
          }
        }
        if (!incoming) reject(*missing.begin());
      }
    }
  }

  std::vector<Type> selector_field_inputs(size_t target, const BoundSelectorCall &call) const {
    using Kind = Expression::Kind;
    const auto &program = declarations_.declarations_;
    const auto &body = bodies_.at(target);
    const auto &field = body.selector_fields.at(call.place);
    const auto &at = call.site->at;
    const auto &instance = body.instance;
    const auto &pattern = *instance.operations.at(field.arm).case_pattern.slice_pattern;
    const auto place = instance.frame.inputs.at(field.input).place;
    const auto changes_selection = [&](const auto &row) {
      const auto &site = *row.first;
      if ((site.kind != Kind::transfer && site.kind != Kind::augmented_transfer && site.kind != Kind::rebind) ||
          site.children.empty()) return false;
      const auto destination = instance.operations.find(&ungrouped_expression(*site.children.front()));
      return destination != instance.operations.end() &&
          (destination->second.place == place || destination->second.place == call.place);
    };
    if (std::ranges::any_of(instance.operations, changes_selection) ||
        std::ranges::any_of(program.native_entries, [&](const auto &entry) { return entry.method == instance.method; }))
      implementation_gap(at, "input coverage of the matched selector field");

    std::vector<Type> types;
    bool incoming = false;
    for (const auto &caller : bodies_) {
      const auto &operations = caller.instance.operations;
      if (std::ranges::any_of(operations, [&](const auto &row) { return row.second.function_value_entry == target; }))
        implementation_gap(at, "an indirect entry to a matched selector field");
      for (const auto &edge : caller.calls) {
        if (edge.callee != target) continue;
        incoming = true;
        const auto invocation = operations.find(edge.site);
        expect(!edge.installs_handler && !edge.symbolic_family && invocation != operations.end() &&
                   invocation->second.callee == target && field.input < invocation->second.argument_count(*edge.site),
               at, "a direct input for the matched selector field");
        const auto &argument = invocation->second.argument(*edge.site, field.input);
        const auto &selection = operations.at(&argument).type;
        if (program.bounded_range(selection) ||
            (program.can_snapshot_slice(selection) && !program.slice_value(selection)))
          continue;
        expect(program.slice_value(selection), argument.at, "a completed concrete selector at this input");
        const auto &fields = program.schemas.at(selection.identity).fields;
        const auto &written = ungrouped_expression(argument);
        if (written.kind == Kind::slice_value && (written.text == "..=") != pattern.stop_inclusive) continue;
        bool matches = true;
        for (size_t i = 0; i < pattern.bindings.size(); ++i) {
          const auto &type = fields[i].type;
          const auto *binding = pattern.bindings[i];
          if ((type != Type::boolean) != bool(pattern.supplied & (1u << i)) ||
              (binding && binding->annotation && instance.operations.at(binding).type != type)) {
            matches = false;
            break;
          }
        }
        if (matches && std::ranges::find(types, selection) == types.end())
          types.push_back(selection);
      }
    }
    if (!incoming) implementation_gap(at, "an open entry to a matched selector field");
    return types;
  }

  bool prepare_selector_field_calls() {
    const auto collected = bodies_.size();
    for (size_t id = 0; id < collected; ++id) {
      auto &body = bodies_[id];
      for (const auto &call : body.selector_calls) {
        const auto &site = *call.site;
        auto &operation = body.instance.operations.at(&site);
        const auto &field = body.selector_fields.at(call.place);
        const auto selectors = selector_field_inputs(id, call);
        expect(!selectors.empty(), site.at, "a reachable input to the matched selector field");
        auto arms = std::make_shared<std::vector<CheckedOperation::SelectorFieldMethod>>();
        auto methods = call.family->methods;
        std::erase_if(methods, [&](size_t method_id) { return method(method_id).parameters.size() != 1; });
        for (const auto &selector : selectors) {
          const auto type = declarations_.declarations_.schemas.at(selector.identity).fields[field.field].type;
          const auto selected = Frame::rank_overload(declarations_, site, methods.front(), methods, std::span(&type, 1));
          require_callable_body(selected, site.at, false);
          const auto callee = demand_direct_body(selected, site.at, {});
          arms->push_back({selector, type, method(selected).parameters.front(), callee});
          BoundCall edge{&site, callee, {}};
          edge.replay = call.replay;
          body.calls.push_back(std::move(edge));
        }
        operation.callee = arms->front().callee;
        operation.selector_field_methods = std::move(arms);
      }
    }
    return bodies_.size() != collected;
  }

  void check_selector_field_coverage() const {
    for (size_t id = 0; id < bodies_.size(); ++id) {
      const auto &body = bodies_[id];
      for (const auto &call : body.selector_calls) {
        const auto &operation = body.instance.operations.at(call.site);
        const auto selectors = selector_field_inputs(id, call);
        if (!operation.selector_field_methods || std::ranges::any_of(selectors, [&](const auto &selector) {
              return std::ranges::find(*operation.selector_field_methods, selector,
                                       &CheckedOperation::SelectorFieldMethod::selector) ==
                  operation.selector_field_methods->end();
            })) implementation_gap(call.site->at, "an uncovered input to the matched selector field");
      }
    }
  }

  class ExecutableBinding {
    BodyExtraction &extraction_;
    CompletedResults results_;
    size_t next_ = 0;
    std::set<size_t> visited_ahead_;
    std::set<size_t> active_;
    std::vector<std::pair<size_t, Frame::PendingReturnBindings>> pending_patterns_;

    const CompletedResult &result(size_t id) const {
      return results_.at(extraction_.bodies_[id].instance.method);
    }

    Frame::BodyBinding resume_values(size_t id, Frame::BodyBinding binding) {
      while (auto *continuation = std::get_if<Frame::ValueContinuation>(&binding)) {
        if (const auto *input = Frame::requested_case_result(*continuation)) {
          for (const auto &arm : input->arms)
            if (const auto *scope = std::get_if<ScopeResultUse>(&arm.result)) complete_child(id, scope->child);
          auto result = extraction_.complete_case(*input, results_);
          binding = Frame::collect_remainder(extraction_, id, std::move(*continuation),
                                             Frame::CompletedCaseResult{std::move(result)});
          continue;
        }
        auto &pending = continuation->pending;
        for (auto &recipe : pending.expression) {
          if (const auto *scope = std::get_if<ScopeResultUse>(&recipe.inputs)) {
            complete_child(id, scope->child);
            continue;
          }
          Frame::BodyBinding fragment;
          if (auto *selection = std::get_if<std::unique_ptr<CaseOperand>>(&recipe.inputs)) {
            fragment = Frame::collect_case_operand(extraction_, id, *recipe.site, std::move(**selection));
            selection->reset();
          } else if (auto *attempt = std::get_if<std::unique_ptr<TryOperand>>(&recipe.inputs)) {
            fragment = Frame::collect_try_operand(extraction_, id, *recipe.site, std::move(**attempt));
            attempt->reset();
          } else continue;
          auto bound = resume_values(id, std::move(fragment));
          auto &returns = std::get<Frame::FinishedOperandBlock>(bound).guarded_returns;
          continuation->guarded_returns.insert(continuation->guarded_returns.end(),
              std::make_move_iterator(returns.begin()), std::make_move_iterator(returns.end()));
        }
        auto &body = extraction_.bodies_[id];
        const auto &caller = body.outline ? *body.outline->source : *extraction_.method(body.instance.method).source;
        auto values = Frame::complete_operand_recipes(extraction_, body, caller.kind, pending, results_);
        const auto applied = Frame::apply_operand_recipes(extraction_, body, *continuation, std::move(values));
        binding = Frame::collect_remainder(extraction_, id, std::move(*continuation), applied);
      }
      return binding;
    }

    size_t pattern_destination(size_t id) const {
      const auto &outline = extraction_.bodies_[id].outline;
      if (outline && outline->here && outline->source->supplied_group && outline->deferred_binding_limit)
        return outline->supplier;
      return id;
    }

    void collect_patterns(size_t id, Frame::PendingReturnBindings pending) {
      const auto destination = pattern_destination(id);
      auto binding = resume_values(id, Frame::collect_return_patterns(
          extraction_, id, std::move(pending), result(destination), destination));
      if (!std::holds_alternative<std::monostate>(binding))
        throw std::logic_error("a sealed result left an unbound return pattern");
    }

    void collect(size_t id) {
      active_.insert(id);
      auto binding = resume_values(id, Frame::collect_body(extraction_, id, true));
      active_.erase(id);
      auto *patterns = std::get_if<Frame::PendingReturnBindings>(&binding);
      if (!patterns) return;
      const auto &body = extraction_.bodies_[id];
      if (pattern_destination(id) != id ||
          (body.outline && body.outline->delayed_defer && !body.instance.result.type) ||
          !body.result_groups.empty() || std::ranges::any_of(body.value_returns, [](const ValueReturn &returned) {
            return std::holds_alternative<ScopeResultUse>(returned.source);
          })) {
        pending_patterns_.emplace_back(id, std::move(*patterns));
        return;
      }
      extraction_.complete_result(id, results_);
      collect_patterns(id, std::move(*patterns));
    }

    void collect_fresh(size_t id) {
      if (id >= next_ && visited_ahead_.insert(id).second) collect(id);
    }

    void complete_return_children(size_t id) {
      for (const auto &returned : extraction_.bodies_[id].value_returns)
        if (const auto *scope = std::get_if<ScopeResultUse>(&returned.source)) complete_child(id, scope->child);
    }

    void complete_child(size_t parent, size_t id) {
      if (id <= parent) throw std::logic_error("full-scope result dependency is not a lexical child");
      const auto &body = extraction_.bodies_.at(id);
      if (results_.contains(body.instance.method)) return;
      // The driver can pull a fresh lexical child ahead of the first-visit
      // cursor. Result completion itself has no binding operation.
      collect_fresh(id);
      if (results_.contains(body.instance.method)) return;
      for (const auto group : body.result_groups) collect_fresh(group);
      for (const auto action : body.result_actions) {
        collect_fresh(action);
        complete_return_children(action);
      }
      complete_return_children(id);
      results_.emplace(body.instance.method, extraction_.complete_scope_result(body, results_));
    }

  public:
    explicit ExecutableBinding(BodyExtraction &extraction) : extraction_(extraction) {
      extraction_.binding_ = this;
    }

    ~ExecutableBinding() { extraction_.binding_ = nullptr; }

    std::optional<Type> selected_result(size_t id) {
      const auto &body = extraction_.bodies_[id];
      if (active_.contains(id)) return std::nullopt;
      if (!results_.contains(body.instance.method)) {
        collect_fresh(id);
        for (const auto group : body.result_groups) collect_fresh(group);
        for (const auto action : body.result_actions) {
          collect_fresh(action);
          complete_return_children(action);
        }
        complete_return_children(id);
        extraction_.complete_result(id, results_);
      }
      return result(id).operand_type();
    }

    void collect_reached_bodies(ManagerReach &manager_reach) {
      do {
        while (next_ < extraction_.bodies_.size() || !pending_patterns_.empty()) {
          for (; next_ < extraction_.bodies_.size(); ++next_)
            if (!visited_ahead_.erase(next_)) collect(next_);
          auto patterns = std::exchange(pending_patterns_, {});
          for (const auto &row : patterns) extraction_.complete_result(pattern_destination(row.first), results_);
          for (auto &[id, pending] : patterns) collect_patterns(id, std::move(pending));
        }
      } while (extraction_.prepare_inherited_managers(manager_reach));
    }

    CompletedResults run() {
      ManagerReach manager_reach;
      collect_reached_bodies(manager_reach);
      // Complete the field calls from the incoming edges. A selected method
      // can introduce more edges when its body is collected for the first time.
      if (extraction_.prepare_selector_field_calls()) {
        collect_reached_bodies(manager_reach);
        extraction_.check_selector_field_coverage();
      }
      extraction_.complete_abstract_acquisitions();
      return std::move(results_);
    }
  };

  bool bundled_path_default(size_t module, const Form &form) const {
    const auto &program = declarations_.declarations_;
    if (declarations_.source_.bundled_os_path != module || !form.body) return false;
    const auto &install = *form.body;
    if (install.kind != Expression::Kind::effect || install.definition || install.text != "fs_root_parent" ||
        install.binding != "<-" || install.children.size() != 1) return false;
    const auto &value = ungrouped_expression(*install.children.front());
    if (value.kind != Expression::Kind::typed_expression || !value.annotation ||
        value.annotation->name != "RootParentMode" || value.children.size() != 1) return false;
    const auto &member = ungrouped_expression(*value.children.front());
    if (member.kind != Expression::Kind::name || member.text != "FollowHost") return false;
    const auto &names = declarations_.modules_.at(module);
    const auto symbol = names.symbols.find(install.text);
    const auto mode = names.types.find(value.annotation->name);
    return symbol != names.symbols.end() && mode != names.types.end() &&
        program.symbols.at(symbol->second).type == mode->second &&
        enum_member(program, mode->second, member.text).has_value();
  }

  CompletedResults extract() {
    const auto &program = declarations_.declarations_;
    const auto &entry = declarations_.source_.modules.front();
    expect(program.host_command || !program.native_entries.empty(), {entry.path.string()},
           "seed translation requires a command or C entry");
    bool path_default_seen = false;
    for (size_t module = 0; module < declarations_.source_.modules.size(); ++module) {
      for (const auto &form : declarations_.source_.modules[module].forms()) {
        if (form->kind != Form::Kind::expression) continue;
        if (module == 0 && program.host_command) continue;
        if (!program.host_command && !path_default_seen && bundled_path_default(module, *form)) {
          path_default_seen = true;
          continue;
        }
        fail(form->at, "seed has no executable module initializer");
      }
    }
    if (program.host_command)
      select_body(program.host_command->method, program.host_command->source->at);
    for (const auto &entry : program.native_entries) select_body(entry.method, program.methods[entry.method].source->at);
    auto results = ExecutableBinding(*this).run();
    check_inherited_void_procedures();
    return results;
  }

  // A shared source body keeps its bound callees. Verify each reached edge in
  // the receiving view before using that body, including through private helpers.
  void check_inherited_void_procedures() const {
    std::set<std::pair<size_t, size_t>> visited;
    std::vector<size_t> pending;
    const auto &families = declarations_.declarations_.families;
    for (size_t root = 0; root < bodies_.size(); ++root) {
      if (bodies_[root].outline) continue;
      const auto &entry = method(bodies_[root].instance.method);
      if (!inherited_void_procedure(entry)) continue;
      const auto enqueue = [&](size_t plan) {
        if (visited.emplace(entry.interpretation, plan).second) pending.push_back(plan);
      };
      enqueue(root);
      while (!pending.empty()) {
        const auto plan = pending.back();
        pending.pop_back();
        const auto &body = bodies_.at(plan);
        if (body.outline || !body.foreign_calls.empty() || !body.here_invocations.empty() ||
            !body.replay_families.empty() || !body.ambient_calls.empty() ||
            std::ranges::any_of(body.instance.operations, [](const auto &operation) {
              return operation.second.function_value_operand || operation.second.invokes_handler;
            }))
          implementation_gap(entry.source->at, "seed cannot prove the receiving view of an indirect procedure call");
        for (const auto &edge : body.calls) {
          const auto &target = bodies_.at(edge.callee);
          if (target.outline || edge.symbolic_family)
            implementation_gap(edge.site->at, "seed cannot prove the receiving view of a supplied procedure call");
          const auto &callee = method(target.instance.method);
          const auto *family = edge.family ? edge.family : callee.family ? &families.at(*callee.family) : nullptr;
          if (family && declarations_.receiving_view_affects(entry.interpretation, *family))
            implementation_gap(edge.site->at, "a reached callable changes in the receiving procedure view");
          enqueue(edge.callee);
        }
      }
    }
  }

  static const ResultContract &completed_result(const BoundBody &body, const CompletedResults &results) {
    return body.instance.result.type ? body.instance.result : results.at(body.instance.method).contract;
  }

  void seal_outline(CheckedProgram &program, size_t id, const CompletedResults &results,
                    const std::set<size_t> &allocations) {
    auto &body = bodies_.at(id);
    auto &outline = *body.outline;
    auto &supplier = bodies_.at(outline.supplier);
    auto &method = program.methods.at(body.instance.method);
    if (method.source) throw std::logic_error("outlined method already completed before emission");
    method.source = outline.source;
    method.module = outline.module;
    method.definition = body.instance.method;
    method.result = completed_result(body, results);
    if (outline.delayed_defer) {
      method.delayed_defer = outline.delayed_defer->site;
      if (method.delayed_defer->binding == "fallback") supplier.instance.receives_group_defer_handlers = true;
      else supplier.instance.receives_delayed_group_defers = true;
      if (body.instance.inspects_return) supplier.instance.inspects_return = true;
    }
    if (outline.handler) method.throws_types = program.symbols.at(*outline.handler).type->throws_types;
    CheckedMethod::ScopeInputs scope{};
    scope.parameters = std::move(outline.parameters);
    scope.owners = std::move(outline.owner_parameters);
    scope.lexical_here = std::move(outline.lexical_here);
    CheckedOperation::SuppliedHere *supplied = nullptr;
    CheckedOperation::SupplierDefer *delayed = nullptr;
    if (outline.delayed_defer) {
      delayed = &*bodies_.at(outline.delayed_defer->group).instance.operations.at(method.delayed_defer).delayed_supplier_defer;
      delayed->lexical_here = std::move(outline.here_sources);
      // Capture owner words in the outlined frame's parameter order.
      for (const auto &[owner, input] : body.instance.frame.owners)
        delayed->owners.push_back(outline.owners.at(null_target - 1 - owner).value());
      for (const auto role : allocations) {
        const auto actual = outline.allocators.find(role);
        expect(actual != outline.allocators.end(), method.delayed_defer->at,
               "supplier defer has no prepared owner capability for a required allocation");
        delayed->allocators.push_back(actual->second);
      }
    }
    if (auto &here = outline.here) {
      if (body.instance.registers_supplier_defer) supplier.instance.receives_group_defers = true;
      auto &handoff = supplier.instance.operations.at(here->call).here_arguments.at(here->slot);
      supplied = &std::get<CheckedOperation::SuppliedHere>(handoff);
      supplied->lexical_here = std::move(outline.here_sources);
      for (const auto &owner : std::span(outline.owners).subspan(here->reception.owner_sources.size()))
        supplied->owners.push_back(owner.value());
      for (const auto role : allocations) {
        const auto actual = outline.allocators.find(role);
        expect(actual != outline.allocators.end(), outline.source->at,
               "supplied here body has no prepared owner capability for a required allocation");
        supplied->allocators.push_back(actual->second);
      }
      scope.here_reception = std::move(here->reception);
      method.here_group = outline.source->supplied_group;
    } else if (!outline.delayed_defer) {
      scope.named = CheckedMethod::ScopeInputs::NamedEntry{scope.parameters.size()};
    }
    for (auto &capture : outline.captures) {
      auto operand = place_operand(supplier.instance, capture.source);
      reborrow_native_owner(operand);
      const auto [row, inserted] = supplier.instance.operations.emplace(capture.use, std::move(operand));
      if (!inserted) throw std::logic_error("lexical capture already has a supplier operand");
      if (supplied) supplied->places.push_back(capture.use);
      if (delayed) delayed->places.push_back(capture.use);
      if (capture.parameter.selects_caller_ref_slot()) scope.live_bindings.insert(scope.parameters.size());
      scope.parameters.push_back(std::move(capture.parameter));
    }
    method.scope_inputs = std::move(scope);
  }

  void prepare_local_captures(const CheckedProgram &program, const BoundCall &call, CheckedOperation &operation) const {
    const auto &body = bodies_.at(call.callee);
    const auto &outline = *body.outline;
    const auto parameters = program.methods.at(body.instance.method).input_parameters();
    for (const auto &owner : outline.owners) operation.owner_arguments.push_back(owner.value());
    operation.scope_here = outline.here_sources;
    auto &arguments = operation.argument_sources.emplace();
    if (!call.installs_handler && call.site->kind != Expression::Kind::value_call)
      for (const auto &argument : call.site->children) arguments.push_back(argument.get());
    const auto first_capture = parameters.size() - outline.captures.size();
    for (size_t i = 0; i < outline.captures.size(); ++i) {
      const auto &capture = outline.captures[i];
      const auto &parameter = parameters[first_capture + i];
      operation.arguments.push_back({argument_mode(parameter), parameter.type, parameter.selects_caller_ref_slot()});
      arguments.push_back(capture.use);
    }
  }

  Type returned_type(const ValueReturn &returned, const CompletedResults &results) const {
    if (const auto *type = std::get_if<Type>(&returned.source)) return *type;
    if (const auto *call = std::get_if<RecursiveResultUse>(&returned.source))
      return results.at(call->method).operand_type();
    const auto child = std::get<ScopeResultUse>(returned.source).child;
    const auto found = results.find(bodies_.at(child).instance.method);
    if (found == results.end())
      throw std::logic_error("return consumes an uncompleted lexical scope");
    return found->second.operand_type();
  }

  CompletedResult complete_scope_result(const BoundBody &body, const CompletedResults &results) const {
    std::vector<Type> values;
    const Location *last = nullptr;
    const auto *void_exit = body.void_exit;
    const auto add_return = [&](const Expression &site, Type type) {
      if (type == Type::never) return;
      if (type == Type::void_type) {
        if (!void_exit) void_exit = &site;
        return;
      }
      expect(scalar_type(type), site.at, "seed needs an independent scalar full-scope result");
      values.push_back(std::move(type));
      last = &site.at;
    };
    for (const auto &returned : body.value_returns)
      if (!returned.excluded && !std::holds_alternative<RecursiveResultUse>(returned.source))
        add_return(*returned.site, returned_type(returned, results));
    for (const auto group : body.result_groups)
      for (const auto &returned : bodies_[group].supplier_returns) add_return(*returned.site, returned.type);
    for (const auto action : body.result_actions)
      for (const auto &returned : bodies_[action].value_returns) add_return(*returned.site, returned_type(returned, results));
    if (values.empty())
      return {ResultContract{Type{Type::void_type}}, void_exit || body.void_fallthrough.has_value()};
    const auto common = values.size() == 1 ? std::optional{values.front()} : common_value_type(values);
    expect(common.has_value(), *last, "full-scope returns have no unique lossless common result");
    if (void_exit)
      implementation_gap(void_exit->at, "seed needs a value on every normal result path");
    return {ResultContract{common}, true};
  }

  void complete_result(size_t id, CompletedResults &results) const {
    const auto &body = bodies_.at(id);
    const auto method = body.instance.method;
    if (body.instance.result.type || results.contains(method)) return;
    if (body.outline && body.outline->delayed_defer) {
      const auto supplier = body.outline->supplier;
      complete_result(supplier, results);
      results.emplace(method, results.at(bodies_[supplier].instance.method));
      return;
    }
    // A returned scope is a fresh lexical child with its own frozen result.
    for (const auto &returned : body.value_returns) {
      if (const auto *scope = std::get_if<ScopeResultUse>(&returned.source)) {
        if (scope->child <= id) throw std::logic_error("full-scope result dependency is not a lexical child");
        complete_result(scope->child, results);
      }
    }
    if (!body.outline || body.outline->direct_scope()) {
      for (const auto action : body.result_actions)
        for (const auto &returned : bodies_[action].value_returns)
          if (const auto *scope = std::get_if<ScopeResultUse>(&returned.source)) complete_result(scope->child, results);
      const auto result = complete_scope_result(body, results);
      if (!body.outline)
        expect(result.may_complete_normally, this->method(method).source->at,
               "seed needs independent evidence of a normal result");
      results.emplace(method, result);
      return;
    }
    bool normal_void_exit = body.void_exit;
    for (const auto &returned : body.value_returns) {
      const auto type = returned_type(returned, results);
      expect(type == Type::void_type || type == Type::never, returned.site->at,
             "seed needs a declared result for a value return");
      if (type == Type::void_type) normal_void_exit = true;
    }
    const auto &source = body.outline ? *body.outline->source : *this->method(method).source;
    expect(normal_void_exit, source.at, "seed needs independent evidence of a normal no-value exit");
    results.emplace(method, CompletedResult{ResultContract{Type{Type::void_type}}, true});
  }

  CompletedResults complete_results(size_t executable, CompletedResults results) const {
    for (size_t id = 0; id < executable; ++id) complete_result(id, results);
    return results;
  }

  using CompletedCases = std::map<std::pair<size_t, const Expression *>, CaseResult>;

  CompletedCases complete_case_returns(size_t executable, const CompletedResults &results) const {
    CompletedCases cases;
    for (size_t id = 0; id < executable; ++id)
      for (const auto &pending : bodies_[id].case_returns)
        cases.emplace(std::pair{id, pending.site}, complete_case(pending.input, results));
    return cases;
  }

  void seal(CheckedProgram &program, size_t executable, size_t emitted_plans, const CompletedResults &results,
            const CompletedCases &cases,
            const std::vector<BodyDependencies::Requirements> &completed,
            const std::map<size_t, size_t> &family_nodes, const CallCompletions::Completed &completions) {
    const auto replay = [&](ScopedHandlerTarget target) -> const BodyDependencies::Requirements & {
      const auto node = target.kind == ScopedHandlerTarget::frame ? target.id : family_nodes.at(target.id);
      return completed.at(node);
    };
    for (const auto target : std::span(handlers_).first(emitted_plans)) {
      const auto &capture = replay(target);
      program.handler_plans.push_back({target, capture.replay, capture.conditional_replay});
    }
    const auto validate_capture = [&](const Location &at, size_t id) {
      const auto &plan = program.handler_plans.at(id);
      const auto &capture = replay(plan.target);
      if (capture.unbound_replay)
        implementation_gap(at, "seed cannot complete a live handler's replay inventory; "
                           "unrepresented dependency at " + location_text(*capture.unbound_replay));
      const auto validate_binding = [&](size_t id) {
        const auto &symbol = program.symbols.at(id);
        if (!symbol.type || (symbol.reference ? !program.bits_reference(symbol)
                                              : !scalar_type(*symbol.type) && !symbol.region_resource() &&
                                                !symbol.scoped_procedure())) {
          const auto canonical = symbol.declaration ? symbol.declaration->filename() + "::" : "";
          implementation_gap(at, "seed needs a supported binding in live handler "
                             "replay for " + canonical + "@" + symbol.name);
        }
      };
      for (const auto id : plan.replay) validate_binding(id);
      for (const auto &[id, conditions] : plan.conditional_replay) validate_binding(id);
    };
    for (const auto &[method, result] : results)
      if (method < program.methods.size()) program.methods[method].result = result.contract;
    for (const auto &entry : program.native_entries)
      expect(completed[selected_.at(entry.method)].allocations.empty(), program.methods[entry.method].source->at,
             "a C entry cannot import an allocator capability");
    // A managed claim can receive its signature index before its count
    // prepares and demands other bodies. Keep signature and body order separate.
    auto method_count = program.methods.size();
    for (size_t i = 0; i < executable; ++i)
      method_count = std::max(method_count, bodies_[i].instance.method + 1);
    program.methods.resize(method_count);
    for (auto &[id, specialization] : specializations_) {
      if (id >= method_count) break;
      auto &method = program.methods[id];
      method = std::move(specialization.method);
      if (!method.result.type)
        if (const auto result = results.find(id); result != results.end()) method.result = result->second.contract;
    }
    for (size_t i = 0; i < executable; ++i) {
      const auto &body = bodies_[i];
      if (const auto &outline = body.outline) {
        expect(outline->handler || outline->direct_scope() || outline->delayed_defer || outline->here ||
               completed[i].allocations.empty(), outline->source->at,
               "seed needs an ordinary outlined body without imported allocators");
        seal_outline(program, i, results, completed[i].allocations);
      }
    }
    for (size_t i = 0; i < executable; ++i) {
      auto &body = bodies_[i];
      const auto validate_publication = [&](const Expression &site, size_t plan) {
        const auto registered = body.publishing.find(&site);
        if (registered != body.publishing.end() && completions.reached(registered->second))
          validate_capture(site.at, plan);
      };
      if (!body.instance.result.type) body.instance.result = results.at(body.instance.method).contract;
      if (body.void_fallthrough && body.instance.result.type != Type::void_type &&
          completions.reached(*body.void_fallthrough))
        implementation_gap(body.outline->source->body->at, "seed needs a value on every normal full-scope exit");
      if (!body.supplier_returns.empty()) {
        const auto &destination = completed_result(bodies_.at(body.outline->supplier), results);
        for (const auto &returned : body.supplier_returns)
          body.instance.operations.at(returned.site).operand_type = *destination.type;
      }
      for (const auto id : body.ambient_calls) {
        auto &call = ambient_calls_.at(id);
        expect(!call.arms.empty(), call.site->at, "seed needs a reached installation for this ambient handler");
        body.instance.operations.at(call.site).invokes_handler->arms = std::move(call.arms);
      }
      for (const auto *site : body.handler_installations)
        validate_publication(*site, *body.instance.operations.at(site).installs_handler);
      for (const auto &returned : body.value_returns) {
        if (returned.applied_in_pattern) continue;
        if (returned.excluded && !transfers_value(returned_type(returned, results), *body.instance.result.type))
          implementation_gap(returned.site->at, "seed needs an admitted value transfer");
        const bool void_tail = returned.site->kind == Expression::Kind::return_tail &&
            returned_type(returned, results) == Type::void_type;
        add_operation(body.instance, *returned.site,
                      void_tail ? CheckedOperation{} : value_return(*body.instance.result.type));
        if (void_tail && body.outline) body.instance.operations.at(body.outline->source->body.get()).type = Type::void_type;
      }
      for (const auto &pending : body.case_returns)
        apply_case_return(body.instance, pending, cases.at({i, pending.site}));
      for (const auto &call : body.calls) {
        if (call.callee == i && !call.pending_inputs && results.contains(body.instance.method)) {
          auto &operand = body.instance.operations.at(call.site);
          const auto &final_type = *body.instance.result.type;
          if (operand.type == Type::void_type) operand.type = final_type;
          else if (operand.type != final_type)
            implementation_gap(call.site->at, "seed needs an unchanged recursive operand type");
        }
        if (call.result_destination) {
          const auto type = results.at(bodies_[call.callee].instance.method).operand_type();
          const auto &destination = *call.result_destination;
          const bool compatible = destination == Type::void_type ? type == Type::void_type
              : scalar_type(type) && transfers_value(type, destination);
          expect(type == Type::never || compatible, call.site->at,
                 "call result cannot supply the required result type");
        }
        if (call.pending_inputs) {
          const auto target = bodies_[call.callee].instance.method;
          CheckedOperation operation;
          operation.type = results.at(target).operand_type();
          if (body.scope_feedback == call.site)
            body.instance.operations.at(body.outline->source->body.get()).type = operation.type;
          operation.callee = call.callee;
          operation.arguments = call.pending_inputs->arguments;
          operation.argument_sources = call.pending_inputs->sources;
          operation.argument_order = call.pending_inputs->order;
          if (!body.instance.operations.emplace(call.site, std::move(operation)).second)
            throw std::logic_error("pending call already has a typed operation");
        }
        auto &operation = body.instance.operations.at(call.site);
        const auto &callee = completed[call.callee];
        if (call.installs_handler) validate_publication(*call.site, *operation.installs_handler);
        if (const auto &outline = bodies_[call.callee].outline; outline && !outline->here)
          prepare_local_captures(program, call, operation);
        if (callee.allocations.empty()) continue;
        auto arguments = std::make_shared<std::map<size_t, Allocator>>();
        for (const auto role : callee.allocations) {
          const auto actual = call_allocator(call, role);
          expect(actual.has_value(), call.site->at, "required allocation has no prepared owner capability");
          arguments->emplace(role, *actual);
        }
        operation.allocator_arguments = std::move(arguments);
      }
      body.instance.allocator_roles = completed[i].allocations;
      for (auto &input : body.instance.frame.inputs) {
        const auto &binding = body.instance.bindings.at(body.instance.storage.at(input.place).binding);
        if (!binding.native_reference_slot || binding.array_selection_slot || binding.direct_text_place) continue;
        input.regional_loan_owner.reset();
        input.adaptive_address_owner.reset();
        input.lexical_record_owner.reset();
        input.adaptive_array_owner.reset();
        input.lexical_array_view = false;
      }
      const auto &method = program.methods.at(body.instance.method);
      const auto &module = declarations_.source_.method_module(method.module);
      const auto &traversal = declarations_.source_.rune_traversal;
      if (traversal.provider == method.module && traversal.exception_values) program.exception_values = true;
      const auto module_width = module.lexical_ptr_bits.value_or(lexical_ptr_bits_);
      body.instance.lexical_ptr_bits = method.source->body
          ? method.source->body->lexical_ptr_bits.value_or(module_width) : module_width;
      body.instance.bounds_checks = !module.no_bounds_checks.value_or(!bounds_checks_);
      body.instance.complete = true;
      program.methods[body.instance.method].instance = i;
      program.instances.push_back(std::move(body.instance));
    }
  }

public:
  static ExecutableProgram bind(Declarations declarations, bool bounds_checks, uint8_t lexical_ptr_bits = 32) {
    BodyExtraction extraction(declarations, bounds_checks, lexical_ptr_bits);
    auto early_results = extraction.extract();
    const auto executable = extraction.bodies_.size();
    const auto emitted_plans = extraction.handlers_.size();
    const auto results = extraction.complete_results(executable, std::move(early_results));
    const auto cases = extraction.complete_case_returns(executable, results);
    const auto [graph, completions] = extraction.freeze_dependencies(executable, results);
    const auto dependencies = graph.complete();
    auto program = std::move(declarations.declarations_);
    program.caller_default_operands = std::move(extraction.caller_default_operands_);
    program.range_failures = extraction.range_failures_;
    extraction.seal(program, executable, emitted_plans, results, cases, dependencies, graph.family_nodes, completions);
    return {std::move(declarations.source_), std::move(program)};
  }
};

} // namespace cod::language::seed
