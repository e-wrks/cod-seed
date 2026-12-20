/*===--- lang_llvm_commands_c.h - Private word and block construction -----*/
#ifndef COD_LANG_LLVM_COMMANDS_C_H
#define COD_LANG_LLVM_COMMANDS_C_H

#include "lang_llvm_c.h"

#include <stdint.h>

/* Keep this compiler-private operation table aligned with NativeCommands.cod. */
typedef enum cod_llvm_command_kind {
  COD_LLVM_DECLARE = 1, COD_LLVM_BEGIN, COD_LLVM_POSITION, COD_LLVM_JUMP,
  COD_LLVM_BRANCH_EQUAL, COD_LLVM_WORD, COD_LLVM_COPY, COD_LLVM_ADDRESS,
  COD_LLVM_LOAD_TARGET, COD_LLVM_STORE_TARGET, COD_LLVM_ADD, COD_LLVM_MULTIPLY,
  COD_LLVM_PARAMETER, COD_LLVM_ARGUMENT, COD_LLVM_INVOKE, COD_LLVM_PRINT,
  COD_LLVM_RETURN, COD_LLVM_FINISH, COD_LLVM_COMPARE, COD_LLVM_SUBTRACT,
  COD_LLVM_DIVIDE, COD_LLVM_REMAINDER, COD_LLVM_BRANCH_CATCHABLE,
  COD_LLVM_ALLOCATE_WORDS = 29, COD_LLVM_OFFSET_ADDRESS, COD_LLVM_TEXT_LITERAL,
  COD_LLVM_TEXT_SIZE, COD_LLVM_TEXT_BYTE, COD_LLVM_TEXT_CONTAINS_NUL,
  COD_LLVM_TEXT_ALLOCATE, COD_LLVM_TEXT_RELEASE,
  COD_LLVM_SOURCE_SITE = 39, COD_LLVM_HERE_ENTRY, COD_LLVM_INVOKE_HERE,
  COD_LLVM_LEXICAL_EXTENT, COD_LLVM_ADVANCE_WORDS,
  COD_LLVM_EXCEPTION_ACQUIRE, COD_LLVM_EXCEPTION_ROOT,
  COD_LLVM_EXCEPTION_STORE, COD_LLVM_EXCEPTION_LOAD,
  COD_LLVM_EXCEPTION_MOVE, COD_LLVM_EXCEPTION_RELEASE, COD_LLVM_EXCEPTION_NAME,
  COD_LLVM_NATIVE_ARGUMENT, COD_LLVM_NATIVE_CALL, COD_LLVM_NATIVE_CONSTRUCT,
  COD_LLVM_NATIVE_DESTROY, COD_LLVM_NATIVE_FAILURE_PAYLOAD,
  COD_LLVM_ADVANCE_BYTES, COD_LLVM_LOAD_BYTE, COD_LLVM_STORE_BYTE,
  COD_LLVM_NATIVE_HERE_CALL,
  COD_LLVM_BYTE_ADD, COD_LLVM_BYTE_SUBTRACT, COD_LLVM_BYTE_MULTIPLY,
  COD_LLVM_BYTE_DIVIDE, COD_LLVM_BYTE_REMAINDER,
  COD_LLVM_U32_ADD, COD_LLVM_U32_SUBTRACT, COD_LLVM_U32_MULTIPLY,
  COD_LLVM_U32_DIVIDE, COD_LLVM_U32_REMAINDER,
  COD_LLVM_BUILDER_CREATE, COD_LLVM_BUILDER_APPEND, COD_LLVM_TEXT_SLICE,
  COD_LLVM_REFERENCE_SYMBOL_ADDRESS, COD_LLVM_ARRAY_DATA,
  COD_LLVM_REGION_ACQUIRE, COD_LLVM_REGION_RESERVE, COD_LLVM_REGION_ADDRESS, COD_LLVM_REGION_RELEASE,
  COD_LLVM_REGION_LOCATOR, COD_LLVM_BORROW_WORD_SLOT,
  COD_LLVM_NATIVE_ENTRY, COD_LLVM_NATIVE_ENTRY_PARAMETER, COD_LLVM_UNREACHABLE,
  COD_LLVM_DEFER_AGGREGATE, COD_LLVM_DEFER_RETAIN,
  COD_LLVM_DEFER_RECORD, COD_LLVM_DEFER_FREE,
  COD_LLVM_FUNCTION_VALUE_ENTRY, COD_LLVM_INVOKE_FUNCTION_VALUE,
  COD_LLVM_LEXICAL_SPAN_RESERVE, COD_LLVM_LEXICAL_SPAN_ADDRESS, COD_LLVM_LEXICAL_SPAN_RELEASE,
  COD_LLVM_REGION_EXTENT_ALIGNMENT, COD_LLVM_HOST_ARGUMENTS,
  COD_LLVM_HOST_ARGUMENT_COUNT, COD_LLVM_HOST_ARGUMENT_AT, COD_LLVM_HOST_PROCESS_EXIT,
  COD_LLVM_HOST_PATH, COD_LLVM_HOST_WORKING_DIRECTORY, COD_LLVM_ACTOR_COMPLETION,
  COD_LLVM_REGION_ACQUIRE_GROWABLE, COD_LLVM_REGION_ACQUIRE_WORKSPACE,
  COD_LLVM_GRAPH_ACQUIRE, COD_LLVM_GRAPH_WIDTH, COD_LLVM_GRAPH_ROOT,
  COD_LLVM_LOAD_U32, COD_LLVM_STORE_U32, COD_LLVM_REGION_TEXT_CREATE,
  COD_LLVM_DBMR_SCHEMA, COD_LLVM_DBMR_SHAPE, COD_LLVM_DBMR_GEOMETRY, COD_LLVM_DBMR_DEFINITION,
  COD_LLVM_DBMR_FIELD, COD_LLVM_DBMR_MEMBER, COD_LLVM_DBMR_OPEN, COD_LLVM_DBMR_PUBLISH,
  COD_LLVM_ARRAY_LITERAL, COD_LLVM_ARRAY_LITERAL_ELEMENT, COD_LLVM_ARRAY_LITERAL_TEXT,
  COD_LLVM_BOUNDS_COMPACT, COD_LLVM_BOUNDS_COPY, COD_LLVM_BOUNDS_STORE, COD_LLVM_BOUNDS_LOAD,
  COD_LLVM_BOUNDS_RANGE, COD_LLVM_NEGATE_WORD,
  COD_LLVM_I64_ADD, COD_LLVM_I64_SUBTRACT, COD_LLVM_I64_MULTIPLY,
  COD_LLVM_I64_DIVIDE, COD_LLVM_I64_REMAINDER,
  COD_LLVM_F32_ARITHMETIC, COD_LLVM_F64_ARITHMETIC, COD_LLVM_CONVERT_FLOAT, COD_LLVM_SIGN_EXTEND_I32,
  COD_LLVM_WRAP_ADD, COD_LLVM_WRAP_SUBTRACT, COD_LLVM_WORD_AND,
  /* 138 is the compiler's pre-publication concrete type command. */
  COD_LLVM_MANAGER_CURRENT = 139, COD_LLVM_MANAGER_INSTALL, COD_LLVM_MANAGER_RESTORE, COD_LLVM_COPY_BYTES,
  COD_LLVM_EXCEPTION_STORAGE, COD_LLVM_LEXICAL_SPAN_WIDTH, COD_LLVM_ACTION_TAG,
  COD_LLVM_INVOKE_ACTION, COD_LLVM_DBMR_ACTION_PROFILE, COD_LLVM_DBMR_ACTION_CHOICE,
  COD_LLVM_DBMR_ACTION_CONTRACT, COD_LLVM_BUILDER_APPEND_UTF8_SPAN,
  COD_LLVM_REGION_BUILDER_FINISH, COD_LLVM_READ_TEXT_SCALAR, COD_LLVM_DECODE_UTF8_SPAN,
  /* Terminal invocation. a is the direct entry or here descriptor slot.
     b, c and d must be zero. Pass on the current caller's result address. */
  COD_LLVM_TRANSFER, COD_LLVM_TRANSFER_HERE,
  COD_LLVM_F32_INTEGER, COD_LLVM_F64_INTEGER, COD_LLVM_F32_COMPARE, COD_LLVM_F64_COMPARE,
  COD_LLVM_REGION_SINGLETON
} cod_llvm_command_kind;

/* DBMR_SCHEMA defines both immutable width descriptors under module-wide ID a.
   It precedes function bodies in its defining unit. Its b is the shape count
   and c the number of following metadata records. A value of 1 in d chooses
   the package-qualified schema encoding. Each shape
   supplies ASCII kind/name literal/member count/backed, then 32- and 64-bit
   size/alignment. A non-scalar shape supplies its defining module literal
   and the optional enum backing name. Each field supplies its name, offsets
   and target ordinal times 16 plus storage/access/binding flags (storage
   0=value, 1=reference, 2=pointer, bit 2=readonly and bit 3=fixed). Enum
   members supply spelling, canonical spelling and stored code. Literal
   indices are one-based, including for defining paths. For scalar names
   and enum backing names, the high bit can select canonical builtin IDs
   1..8 (bool, UInt8, UInt32, UInt64, Int32, Int64, Float32, Float64).
   DBMR_OPEN writes status and owner in a and a+1, from text b, width c and
   schema ID d. DBMR_PUBLISH writes status a and consumes owner b, with
   text c and schema ID d. */

/* A DBMR_ACTION_PROFILE at the end of the schema recipe gives the
   length a of the declared shape prefix. Following shapes used only by
   executable action selections are validated but do not enter the
   serialized schema identity. A D shape is an inline action. Its name
   operand identifies the checked call contract, its DBMR_ACTION_CONTRACT.a is
   the native arity and b is the result shape ordinal. Each DBMR_ACTION_CHOICE names a
   prepared action entry a and a receiver shape ordinal b. */

/* A DECLARE with d >= 3 gives an action entry a canonical selection
   literal at the one-based index d - 2. ACTION_TAG produces the stable
   word for such an entry. Other action entries use d == 2 and keep
   their executable-local words. */

/* TEXT_ALLOCATE.d selects the input layout (0 for String, 1 for builder).
   REGION_TEXT_CREATE.a receives the status and a+1 the new text address.
   b/c hold the owner and text. A nonzero d selects source owner slot d-1.
   REGION_BUILDER_FINISH uses the same result words with owner b and builder c.
   BUILDER_CREATE.a receives the builder and b holds the allocation head address.
   c and d are both zero for an empty builder. For two prepared pieces
   each encodes 2 * (slot + 1) plus 1 for a builder or 0 for text.
   BUILDER_APPEND.a receives success, b/c hold the builder and piece,
   and d selects the piece layout as in TEXT_ALLOCATE.
   TEXT_SLICE.a holds the allocation head address and receives the result
   pointer (null on failure). Its b/c/d hold the text and the ordered
   bounds. After the call c reports whether the range was invalid. */

/* ARRAY_DATA resolves the private view in slot b and writes the data address
   to slot a. The header holds count and the aligned offset of inline elements.
   A zero offset selects the original data pointer in the third word of a
   synchronous foreign view. ARRAY_LITERAL puts the immutable view in a.
   b and c delimit the defining site. d is four times the count plus the
   element layout (0 word, 1 byte, 2 four bytes, 3 invalid).
   Each following ARRAY_LITERAL_ELEMENT supplies bits in a,
   or ARRAY_LITERAL_TEXT delimits its text site in b and c, with the optional
   unit-local spelling index in d, as in TEXT_LITERAL. */

/* REGION_ACQUIRE reads capacity in b and writes a controller in a.
   REGION_ACQUIRE_GROWABLE reads the hint, logical maximum, and initial
   payload extent in b/c/d. It writes status in a and the controller in a+1.
   REGION_ACQUIRE_WORKSPACE reads only the maximum and initial extent in b/c.
   The stable workspace has the same status and controller result slots.
   REGION_RESERVE reads controller b and extent c with alignment d.
   REGION_ADDRESS resolves offset c and extent d against controller b.
   REGION_RELEASE empties the owning slot a before releasing its controller.
   REGION_LOCATOR encodes the proved non-null address c under controller b.
   A nonzero d specifies the selected field address in that same region as the
   displacement base. Otherwise the base is the beginning of the region.
   REGION_EXTENT_ALIGNMENT writes the guaranteed alignment in a for the
   regional offset in b. It needs no resolved address. */

/* GRAPH_ACQUIRE reads five consecutive words starting at b: hint, limit,
   width, root size, root alignment. c selects the stable workspace allocator.
   A nonzero d selects publication-hint text slot d-1 and requires c to be zero.
   It writes status in a and controller in a+1. GRAPH_WIDTH and GRAPH_ROOT
   write the format and root byte offset of controller b into a.
   LOAD_U32 reads only four bytes and zero-extends into a command slot.
   STORE_U32 writes only four bytes. Their operands match LOAD/STORE_BYTE. */

/* LEXICAL_SPAN_RESERVE and LEXICAL_SPAN_ADDRESS have the corresponding
   region command operands, with a lexical anchor instead of a controller.
   The anchor starts with the stable allocation head followed by the span.
   LEXICAL_SPAN_RELEASE takes the same anchor in a and releases its span. */

/* REFERENCE_SYMBOL_ADDRESS writes the address of a private zero-initialized
   TLS pair to slot a. The defining module (b) and declaration (c) identify
   the symbol for the entire artifact. The words hold target and actual owner. */

/* BORROW_WORD_SLOT binds a previously unused slot a to the live address in
   slot b. The command belongs to the entry block, before any use of slot a. */

/* HOST_ARGUMENTS writes the current command's snapshot owner to slot a.
   The producer proves command ownership at the use. Operands b/c/d are zero.
   HOST_ARGUMENT_COUNT writes the count of owner b to slot a; c/d are zero.
   HOST_ARGUMENT_AT borrows the immutable CString payload from owner b at
   checked UInt64 index c into slot a; d is zero. CoD checks bounds before
   selection, and the payload is valid for the lifetime of that owner. */

/* HOST_PROCESS_EXIT passes the prepared Int32 in slot a to the host C exit
   and terminates the block. Operands b/c/d are zero. */

/* HOST_PATH borrows the immutable launch path b from the invocation owner
   into slot a. Paths 1/2 are executable/launch directory. Paths 4/8/16/32
   are nullable entry module/launcher executable/entry directory/project
   root. Operands c/d are zero. Demand is limited to the selected path. */

/* HOST_WORKING_DIRECTORY uses the caller's lexical head in a and replaces
   it with an immutable CString payload or null on failure. Slot b is set
   when the OS lookup failed, separately from allocation failure. c/d are zero. */

/* ACTOR_COMPLETION selects a private command control operation in b.
   REQUEST latches completion for this activation; a is zero. PENDING
   writes the activation's request count into a, allowing a local guard
   or scope to distinguish an earlier request from one reached in its
   own body. CALLED writes the last entered CoD call's reason as 0/1
   into a. c/d are zero. */
typedef enum cod_llvm_actor_completion_operation {
  COD_LLVM_ACTOR_REQUEST, COD_LLVM_ACTOR_PENDING, COD_LLVM_ACTOR_CALLED
} cod_llvm_actor_completion_operation;

/* NATIVE_ENTRY names an adapter body in literal a, selects private function b,
   and describes c written inputs followed by d / 16 owner activation pointers
   and an optional result pointer of width d % 16. Its next c rows are
   NATIVE_ENTRY_PARAMETER, with a holding the input width (0 for a pointer). */

/* DECLARE.d = 1 marks an outlined here entry, whose first parameter is
   the address of a borrowed descriptor. HERE_ENTRY writes that outline's
   address to a slot. The command producer stores it in descriptor word 0
   and owns the layout of the remaining capture and destination words.

   INVOKE and INVOKE_HERE write the result payload at b and the category
   and site at c and d. The site and target immediately follow the category.
   INVOKE_HERE.a names the slot containing the descriptor address. Its
   preceding ARGUMENT records supply only the offers, in offer order.
   RETURN reads payload, category, site, and target from a through d.
   RETURN.d of zero supplies the constant zero as the target.
   Target zero denotes ordinary success or failure. A nonzero target is
   the address identifying a live lexical destination, even during unwind. */

/* An artifact with fresh owning exception construction adds a pointer to
   its private outcome. RETURN uses the pending owner. INVOKE and INVOKE_HERE
   publish the returned owner in the call owner slot. A function enters with
   an empty pending owner. The producer owns transfers and disposal around
   every cleanup edge.
   ACQUIRE has a result slot, checked root size and alignment. ROOT resolves
   an acquired owner and checked root extent. STORE and LOAD use word slots
   with a byte offset and width into the prepared root. MOVE vacates the
   source, and RELEASE vacates and drops any live owner in its operand.
   DEFER_AGGREGATE writes the acquired owner to a and the failure category
   to c for the member count in b. DEFER_RETAIN takes that owner slot, a
   body (0) or member (1) operand, category, site and bounds words at c,
   and the holder owner slot d, vacating the latter after transfer.
   NAME associates a category and unit-relative byte with a one-based
   retained raw spelling. It contributes diagnostic metadata only. */
#define COD_LLVM_PENDING_EXCEPTION_OWNER 8u
#define COD_LLVM_CALL_EXCEPTION_OWNER 9u

/* COMPACT reads the requested index from a and available count from b.
   RANGE reads five prepared words from a: index, stop, start, step, format.
   A nonzero b adds COD_LANG_BOUNDS_SIGNED_INDEX to the range format.
   COPY moves the active payload from group b to group a. STORE/LOAD move
   between group a and the record at b, at word offset c. The compact result
   carries the first two words only. The full range adds start, step and its
   format to the same groups, independent of the protected transfer target. */
#define COD_LLVM_PENDING_BOUNDS 10u
#define COD_LLVM_CALL_BOUNDS 15u
#define COD_LLVM_COMPACT_BOUNDS_WORDS 2u
#define COD_LLVM_MAX_BOUNDS_WORDS 5u

/* NEGATE_WORD writes a from b. Format c is 0 for signed Int64, or the
   floating-point width (32 or 64). Slot d receives arithmetic status. */

/* NATIVE_ENTRY_PARAMETER a is a scalar byte width or zero for a pointer.
   Values 32 and 64 identify floating parameters with those bit widths. */

/* F32/F64_ARITHMETIC writes packed IEEE bits to a from slots b and c.
   Operand d is the existing ADD, SUBTRACT, MULTIPLY or DIVIDE opcode.
   CONVERT_FLOAT writes a from b. Operand c is unsigned (0), signed (1)
   or the floating source width. Operand d is the destination width.
   F32/F64_INTEGER converts b to a, with exactness in slot c. Operand d
   is the magnitude width (8, 32, 64 for unsigned results, 63 for Int64).
   F32/F64_COMPARE uses the first six COMPARE predicates on packed floats. */

/* DEFER_RECORD writes the allocated record to a, takes a constant word
   count in b and writes the failure category to c. DEFER_FREE uses a. */

/* FUNCTION_VALUE_ENTRY writes the selected private niladic entry b to word
   slot a. INVOKE_FUNCTION_VALUE reads that word from a and delivers the
   ordinary invocation outcome to the same slots as INVOKE. */

/* DECLARE.d = 2 registers a private entry in the artifact's action table.
   ACTION_TAG writes its one-based table index to a from entry ordinal b.
   INVOKE_ACTION reads the index from a. Its prepared word arguments start
   with the retained locator and the actual owner controller. */

/* NATIVE_ARGUMENT passes a checked scalar word from slot a with byte width b.
   Width zero passes the address held in that slot, including a handle pair.
   NATIVE_CALL uses the retained defining identifier (a, one-based), result
   slot b, transport status slot c and result byte width d (0 for void).
   NATIVE_CONSTRUCT uses that transport status and takes its output pointers
   from the argument tape. NATIVE_DESTROY takes the resource word from b.
   NATIVE_FAILURE_PAYLOAD copies c bytes from b into the owned object at a
   after its exception prefix.
   NATIVE_HERE_CALL consumes one handle address from the argument tape.
   It uses the retained identifier a, result slot b and descriptor slot c.
   Operand d is 16 times the number of packed byte offers plus the scalar
   result width. It writes the ordinary invocation completion slots. The
   producer supplies the call site in slot 4 for an invalid native exit. */

/* Fatal outcomes occupy the top of the category range. */
typedef enum cod_llvm_fatal_reason {
  COD_LLVM_FAULT_ADD, COD_LLVM_FAULT_MULTIPLY, COD_LLVM_FAULT_SUBTRACT,
  COD_LLVM_FAULT_ZERO_DIVISOR, COD_LLVM_FAULT_INVALID_NATIVE,
  COD_LLVM_FAULT_BYTE_ADD, COD_LLVM_FAULT_BYTE_MULTIPLY, COD_LLVM_FAULT_BYTE_SUBTRACT,
  COD_LLVM_FAULT_U32_ADD, COD_LLVM_FAULT_U32_MULTIPLY, COD_LLVM_FAULT_U32_SUBTRACT,
  COD_LLVM_FAULT_I64_SUBTRACT, COD_LLVM_FAULT_I64_ADD,
  COD_LLVM_FAULT_I64_MULTIPLY, COD_LLVM_FAULT_I64_DIVIDE, COD_LLVM_FAULT_COUNT
} cod_llvm_fatal_reason;

#define COD_LLVM_INVALID_NATIVE_CATEGORY (UINT64_MAX - COD_LLVM_FAULT_INVALID_NATIVE)
#define COD_LLVM_FIRST_FATAL_CATEGORY (UINT64_MAX - (COD_LLVM_FAULT_COUNT - 1))

typedef struct cod_llvm_command {
  uint8_t opcode;
  uint64_t a, b, c, d;
} cod_llvm_command;

typedef struct cod_llvm_literal_spelling {
  const uint8_t *bytes;
  size_t size;
} cod_llvm_literal_spelling;

/* A checked command unit borrows its records and one indexed source revision
   for construction. Block labels and slots are unit-local. Callable IDs
   are artifact-wide. Direct INVOKE and TRANSFER may reference another unit's definition.
   Multi-unit artifacts supply each source's display name for runtime sites. */
typedef struct cod_llvm_command_unit {
  const void *records;
  size_t count, labels, slots;
  const uint8_t *source;
  size_t source_size;
  const char *source_name;
  /* TEXT_LITERAL.d selects an optional retained spelling (one-based).
     Its byte span is still relative to the original revision. */
  const cod_llvm_literal_spelling *literals;
  size_t literal_count;
} cod_llvm_command_unit;

#ifdef __cplusplus
extern "C" {
#endif

/* Construct a closed artifact in a fresh session. All declarations must
   have bodies and exactly one is the entry. Release the session on failure. */
bool cod_llvm_construct_units(cod_llvm_session *session, const cod_llvm_command_unit *units,
                             size_t unit_count, size_t function_count);
bool cod_llvm_construct_word_records(cod_llvm_session *session, const void *records, size_t count,
                                     size_t labels, size_t slots);
bool cod_llvm_construct_source_records(cod_llvm_session *session, const void *records, size_t count,
                                       size_t labels, size_t slots, const uint8_t *source, size_t source_size);
bool cod_llvm_construct_words(cod_llvm_session *session, const cod_llvm_command *commands, size_t count,
                              size_t labels, size_t slots);

#ifdef __cplusplus
}
#endif

#endif
