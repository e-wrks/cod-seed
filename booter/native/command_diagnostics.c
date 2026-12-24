#include "cod_providers.h"

#include "cod_region_storage.h"
#include "compile_diagnostic.h"
#include "path_owner.h"
#include "provider_output.h"

#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *diagnostic_phase(uint8_t stage) {
    switch (stage) {
    case 0: return "native lowering";
    case 1: return "source read";
    case 2: return "module selection";
    case 3: return "name binding";
    case 4: return "operand checking";
    case 5: return "completion checking";
    default: return "compilation";
    }
}

static const char *llvm_error(uint32_t code) {
    switch (code) {
    case llvm_invalid_command_range: return "invalid command range";
    case llvm_construction_failed: return "construction failed";
    case llvm_verification_failed: return "verification failed";
    case llvm_emission_failed: return "emission failed";
    case llvm_publication_failed: return "could not publish object";
    case llvm_bitcode_publication_failed: return "could not publish LLVM bitcode";
    case llvm_ir_publication_failed: return "could not publish LLVM IR";
    default: return "operation failed";
    }
}

static const char *scratch_error(uint32_t code) {
    switch (code) {
    case COD_REGION_STORAGE_INVALID: return "invalid layout";
    case COD_REGION_STORAGE_TOO_LARGE: return "layout is too large";
    case COD_REGION_STORAGE_NO_MEMORY: return "out of memory";
    case COD_REGION_STORAGE_FULL: return "layout exceeds region capacity";
    case COD_REGION_STORAGE_NO_SPACE: return "filesystem space exhausted";
    case COD_REGION_STORAGE_IO: return "backing I/O failed";
    default: return "allocation failed";
    }
}

static const char *provider_error(uint32_t code) {
    switch (code) {
    case provider_output_conflict: return "C provider declarations have conflicting native names";
    case provider_output_invalid: return "C provider declaration metadata is incomplete";
    case provider_output_io: return "could not publish the generated C provider files";
    case provider_output_memory: return "could not allocate workspace for C provider generation";
    case provider_output_reserved_name: return "provider field uses a reserved C name";
    case provider_output_target_layout: return "could not establish the target C record layout";
    default: return "C provider generation failed";
    }
}

static const char *unsupported_source_form(uint32_t code) {
    switch (code) {
    case 28: return "owning exception local";
    case 29: return "owning exception parameter";
    case 30: return "owning exception result";
    case 33: return "owning make exception expression";
    case 35: return "borrowed reference result";
    case 37: return "ordinary construction";
    case 40: return "bodyless deferred exception handler";
    case 41: return "lexical callable value";
    case 42: return "throw with an explicit cause";
    case 43: return "braced exception construction in throw";
    case 44: return "rethrow with an explicit cause";
    case 45: return "named call argument";
    case 46: return "reference assignment in a construction initializer";
    case 48: return "repeated lexical construction in an ordinary loop body";
    case 51: return "repeated handle acquisition in an ordinary loop body";
    case 58: return "unproved C constructor operand type";
    case 63: return "supplier-owned allocation in a single-brace here body";
    case 65: return "selection of an imported here signature";
    case 71: return "unproved native here feedback type";
    case 111: return "type-qualified method";
    case 126: return "cooperative type-qualified method";
    case 152: return "generic type instantiation";
    case 153: return "nullable pointer result checking";
    case 157: return "generic product constructor binding";
    case 158: return "generic interface recipe";
    case 159: return "concrete generic layout";
    case 161: return "checking a generic constructor body";
    case 165: return "generic constructor placement";
    case 237: return "private workspace limit outside the sole region maximum";
    case 242: return "imported parent order";
    case 243: return "lexical record";
    case 244: return "named dotted method definition";
    case 246: return "lexical record value component layout";
    default: return NULL;
    }
}

static void report(const char *input, uint8_t status, const cod_booter_diagnostic *diagnostic) {
    if (diagnostic->os_error) {
        fprintf(stderr, "%s: error: source open failed (system error %" PRIu64 ")\n", input, diagnostic->os_error);
        return;
    }
    if (!diagnostic->stage && !diagnostic->code && !diagnostic->first.line) {
        fprintf(stderr, "%s: error: compilation failed (status %u)\n", input, (unsigned)status);
        return;
    }
    const char *unsupported = diagnostic->stage == 3 ? unsupported_source_form(diagnostic->code) : NULL;
    fputs(input, stderr);
    if (diagnostic->first.line)
        fprintf(stderr, ":%" PRIu64 ":%" PRIu64, diagnostic->first.line, diagnostic->first.column);
    if (diagnostic->stage == 6)
        fprintf(stderr, ": error: LLVM backend %s (code %" PRIu32 ")\n", llvm_error(diagnostic->code), diagnostic->code);
    else if (diagnostic->stage == 7)
        fprintf(stderr, ": error: compiler scratch %s (code %" PRIu32 ")\n", scratch_error(diagnostic->code), diagnostic->code);
    else if (diagnostic->stage == provider_output_stage)
        fprintf(stderr, ": error: %s\n", provider_error(diagnostic->code));
    else if (diagnostic->stage == 0 && diagnostic->code == 248)
        fputs(": error: validating a published DBMR against its expected schema is outside the supported compiler profile\n", stderr);
    else if (unsupported)
        fprintf(stderr, ": error: %s is outside the supported compiler profile\n", unsupported);
    else if (diagnostic->stage == 4 && diagnostic->code == 2)
        fputs(": error: operand checking failed (code 2). The operand does not match the required type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 6)
        fputs(": error: operand checking failed (code 6). The actual owner disagrees with the required owner\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 7)
        fputs(": error: operand checking failed (code 7). A writable place is required\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 10)
        fputs(": error: operand checking failed (code 10). The result does not match the required return type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 255)
        fputs(": error: lexical record is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 233)
        fputs(": error: public String method requires a published String type view\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 235)
        fputs(": error: this compiler requires the builtin conformance and public receiver view in the module defining the bound\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 236)
        fputs(": error: public integer method requires a published view of its receiver type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 213)
        fputs(": error: this implementation needs one compatible overload for the using signature\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 211)
        fputs(": error: a shared operation or head prerequisite needs a unique implementation for this type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 217)
        fputs(": error: circular knowhow head prerequisite\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 228)
        fputs(": error: expected a selected knowhow head in this constraint\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 228)
        fputs(": error: no selected knowhow implementation matches these arguments\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 231)
        fputs(": error: argument type does not satisfy the required nominal bound\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 238)
        fputs(": error: hash collection requires function-callable Eq for this key type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 232)
        fputs(": error: no selected method implements the required operation\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 229)
        fputs(": error: multiple selected knowhow implementations match these arguments\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 166)
        fputs(": error: a knowhow implementation requires an imported knowhow head\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 192)
        fputs(": error: supply a body for every required knowhow operation and no other operation\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 194)
        fputs(": error: cannot verify this method against the symbolic procedure contract\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 195)
        fputs(": error: cannot prove this action handoff under the declared parameter, owner and exit contracts\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 193)
        fputs(": error: this method does not satisfy the required knowhow signature\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 245)
        fputs(": error: a lexical record value component requires a fixed-size bits type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 247)
        fputs(": error: this binding requires a lexical record type\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 198)
        fputs(": error: the lexical record has no result component with this label\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 199)
        fputs(": error: this result component is supplied more than once\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 200)
        fputs(": error: a lexical record result component is missing\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code >= 151 && diagnostic->code <= 155) {
        static const char *const types[] = {"UInt8", "UInt32", "UInt64", "Float32", "Float64"};
        fprintf(stderr, ": error: numeric type suffix has been retired. Write the numeral followed by :%s\n",
                types[diagnostic->code - 151]);
    }
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 178)
        fputs(": error: integer literal is outside the selected scalar type's range\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 179)
        fputs(": error: a brand requires a builtin numeric type or String\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 238)
        fputs(": error: 'handle' is reserved for the native C owner\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 239)
        fputs(": error: the native 'handle' owner cannot allocate\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 249)
        fputs(": error: readonly region acquisition requires a readonly receiver\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 250)
        fputs(": error: numeric default requires a numeric type\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 251)
        fputs(": error: floating literal is outside the selected scalar type's range\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 252)
        fputs(": error: 'static' is reserved for the image literal owner\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 253)
        fputs(": error: the 'static' literal owner cannot allocate\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 240)
        fputs(": error: 'handle' cannot supply the nominal parent of a dependent handle\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 241)
        fputs(": error: a Rune literal requires exactly one Unicode scalar\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 241)
        fputs(": error: 'in handle' requires a live native loan\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 242)
        fputs(": error: numeric brand requires an explicit literal type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 243)
        fputs(": error: literal does not fit an eligible numeric default\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 244)
        fputs(": error: reference does not belong to the declared 'static' literal owner\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 245)
        fputs(": error: array literal requires image-constructible constants in the checked profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 246)
        fputs(": error: empty array literal requires an element type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 247)
        fputs(": error: array literal has too many elements for its index domain\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 29)
        fputs(": error: the constructor cannot access an inherited field before super(...) completes\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 30)
        fputs(": error: this compiler supports super(...) in a constructor block or conditional arm\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 31)
        fputs(": error: the constructor can finish without initializing the storage parent\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 32)
        fputs(": error: the storage parent cannot be initialized twice\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 26)
        fputs(": error: the constructor cannot access this field before initialization\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 23)
        fputs(": error: this scope can finish without returning a required value\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 24)
        fputs(": error: the booter cannot establish whether this scope returns a value on all normal paths\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 25)
        fputs(": error: the constructor can finish without initializing every field\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 1)
        fputs(": error: this checked exception must be caught or declared by the enclosing callable\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 28)
        fputs(": error: catch IOException or declare it on the enclosing callable\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 22)
        fputs(": error: bottom type (`⊥`): never returns normally\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 183)
        fputs(": error: bottom type (`⊥`): never returns normally. Only scalar and void returns can be prepared in a bottom body\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 158)
        fputs(": error: generic declarations use 'forall' or '∀' before '['. Use 'where' at a call.\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 159)
        fputs(": error: explicit call arguments use 'where' before '['. Use '∀' or 'forall' on a declaration.\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 161)
        fputs(": error: replace own func or own proc with a functor declaration or an explicit receiver method\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 163)
        fputs(": error: expected make ℩ Type in owner without arguments or an initializer\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 164)
        fputs(": error: this cap member kind has no checked contract in this compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 223)
        fputs(": error: cap dependency must name a visible cap and cannot be cyclic\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 232)
        fputs(": error: no visible member of this cap has the requested name\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 218)
        fputs(": error: duplicate declaration of a cap member\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 233)
        fputs(": error: the name selects distinct visible cap members\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 162)
        fputs(": error: a cap-qualified functor requires a checked procedure cap outside this compiler profile\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 160)
        fputs(": error: expected a nonempty bracketed list of generic parameters or requirements\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 156)
        fputs(": error: write 'const func' on a readonly instance method\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 157)
        fputs(": error: write 'const proc' on a readonly instance method\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 36)
        fputs(": error: expected a loop header of the form 'for (name in selector)'\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 37)
        fputs(": error: expected a native handle constructor argument list\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 38)
        fputs(": error: borrowed handle construction requires 'in' followed by a live owning handle\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 39)
        fputs(": error: expected another positional here receiver\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 40)
        fputs(": error: a call can supply only one trailing here body\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 41)
        fputs(": error: a val parameter has independent storage and cannot declare 'in'\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 53)
        fputs(": error: a val result has independent storage and cannot declare 'in'\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 54)
        fputs(": error: expected ',' or ']' in the type list\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 56)
        fputs(": error: type application nesting exceeds the parser limit\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 74)
        fputs(": error: a required type parameter cannot follow a defaulted parameter\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 75)
        fputs(": error: expected val, ref or ptr joined by '|' in the element-mode set\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 76)
        fputs(": error: duplicate element mode\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 77)
        fputs(": error: parenthesize this combination of action and expression operators\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 78)
        fputs(": error: declare the receiver before .(()) and put the remaining parameters in the list\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 254)
        fputs(": error: a type default can use only earlier type parameters\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 255)
        fputs(": error: cyclic nominal type defaults\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 217)
        fputs(": error: expected an ordinary CodeBlock in the quoted statement\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 42)
        fputs(": error: expected ']' after the subscript expression\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 43)
        fputs(": error: unsupported intrinsic syntax, expected 'intrinsic (len)(array)'\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 44)
        fputs(": error: expected ',' or '}' after module selection\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 45)
        fputs(": error: expected an enum member or its integer code\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 46)
        fputs(": error: expected 'of' after the case subject\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 47)
        fputs(": error: expected '->' after the case arm header\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 48)
        fputs(": error: case pattern is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 49)
        fputs(": error: the unbraced throwing arm requires an unguarded catch-all\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 57)
        fputs(": error: only arms are allowed as direct case items\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 202)
        fputs(": error: ordinary module items must precede the postpon suffix\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 203)
        fputs(": error: postpon is only allowed at module top level\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 204)
        fputs(": error: expected a block after postpon\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 205)
        fputs(": error: a postpon body requires single braces\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 231)
        fputs(": error: expected 'as' between the actual and required owner roots\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 232)
        fputs(": error: expected '(owner:Schema { actual as required })'\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 206)
        fputs(": error: this binding is established after the postpon suffix runs\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 207)
        fputs(": error: a root deferred catch with postpon is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 208)
        fputs(": error: dependency startup requires a retained module activation here\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 209)
        fputs(": error: dependency startup requires an ordinary command entry in this object profile\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 210)
        fputs(": error: this module binding is unproved on a recovering startup path\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 211)
        fputs(": error: module cleanup registration from a startup catch is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 212)
        fputs(": error: this value symbol type is outside the supported scalar symbol profile\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 228)
        fputs(": error: this installation needs a root procedure scope and stable scalar captures in this profile\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 227)
        fputs(": error: this call requires an installed here symbol\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 213)
        fputs(": error: this scalar symbol supply is unproved at its use\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 214)
        fputs(": error: this owning region name has already been consumed\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 215)
        fputs(": error: local region holder transfer requires matching access in this compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 216)
        fputs(": error: region holder transfer requires the same nominal schema\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 217)
        fputs(": error: a transferred region may be released before this deferred use\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 218)
        fputs(": error: region custody is unproved at this use after consuming call entry\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 5) && diagnostic->code == 219)
        fputs(": error: this procedure use needs a checked handler in its own invocation context\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 229)
        fputs(": error: expected exactly one infix left 1200 (==) declaration in cod/operators\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 231)
        fputs(": error: invalid standard equality or ordering vocabulary\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 224)
        fputs(": error: missing fixity declaration for this standard monad operator\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 225)
        fputs(": error: expected one matching standard fixity declaration in the monad module\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 226)
        fputs(": error: this infix spelling requires the corresponding standard monad operator family\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 227)
        fputs(": error: action signature must expand a declared formal parameter pack with '...'\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 224)
        fputs(": error: expected left, right or nonassoc in the infix declaration\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 225)
        fputs(": error: expected a nonnegative decimal infix rank\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 226)
        fputs(": error: expected a symbolic operator in the infix declaration\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 230)
        fputs(": error: structural owner binding is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 50)
        fputs(": error: expected ref after not init\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 51)
        fputs(": error: expected a quoted assertion diagnostic\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 113)
        fputs(": error: invalid UTF-8 text literal or escape\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 115)
        fputs(": error: expected a named option of the form 'expression -> label' in region construction\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 233)
        fputs(": error: 'capacity' is ambiguous for region construction. Use 'capacity_hint' for an estimate or 'max_backing_size' for a hard limit\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 234)
        fputs(": error: expected a region option named 'capacity_hint', 'ptr_bits', 'max_backing_size', or 'publish_hint'\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 235)
        fputs(": error: duplicate region construction option\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 238)
        fputs(": error: write a compiler setting as 'default (value -> option_name)'\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 239)
        fputs(": error: unknown compiler option\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 240)
        fputs(": error: duplicate compiler option\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 241)
        fputs(": error: this compiler option requires a supported compile-time value of its declared type\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 242)
        fputs(": error: set graph_capacity in the command's __main__.cod or use --graph-capacity\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 243)
        fputs(": error: set string_table_cap in the command's __main__.cod or use --string-table-cap\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 244)
        fputs(": error: set max_diagnostics in the command's __main__.cod or use --max-diagnostics\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 245)
        fputs(": error: ptr_bits requires 32 or 64\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 249)
        fputs(": error: invalid value for the compiler option\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 250)
        fputs(": error: owner here must appear once at the start of an owning full scope\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 251)
        fputs(": error: expected 'owner here(width -> ptr_bits)'\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 252)
        fputs(": error: owner here accepts only ptr_bits\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 246)
        fputs(": error: put intrinsic region options directly after 'region', before any explicit schema\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 247)
        fputs(": error: open a DBMR with 'make const region(path, width -> ptr_bits)' and no root initializer block\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 77)
        fputs(": error: catch annotation must name an exception type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 177)
        fputs(": error: supplier defer cannot capture this callback offer or enclosing catch binding\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 7)
        fputs(": error: native handle binding is unproved on this path\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 13)
        fputs(": error: this module declaration is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 154)
        fputs(": error: a type application requires a generic product name\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 155)
        fputs(": error: wrong number of generic type arguments\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 160)
        fputs(": error: this member type requires make by ctor\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 162)
        fputs(": error: wrong number of arguments for this member type's constructor\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 163)
        fputs(": error: a constructor field initializer must bind under the destination owner\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 164)
        fputs(": error: constructor must initialize every field with its declared mode and access\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 156)
        fputs(": error: generic product name requires type arguments\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 129)
        fputs(": error: two distinct variadic methods in one callable family\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 125)
        fputs(": error: call preparation for a parameter default is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 130)
        fputs(": error: variadic calls and bodies are outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 131)
        fputs(": error: checking conformance to a callable promise is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 132)
        fputs(": error: a callable promise supplies no implementation on this path\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 133)
        fputs(": error: rebinding a native handle is outside the checked compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 134)
        fputs(": error: ref groups and bare ref slots are outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 135)
        fputs(": error: not init ref parameters are outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 136)
        fputs(": error: initializing a reserved target is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 137)
        fputs(": error: predicate assertion messages are outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 138)
        fputs(": error: reference identity checking is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 139)
        fputs(": error: a readable loan of the nominal sum case subject could not be proved\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 140)
        fputs(": error: constructor is not selected for the case subject's nominal sum type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 141)
        fputs(": error: case receipt or projection requires a checked field of the selected type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 202)
        fputs(": error: the reserved target still has an uninitialized field at the end of the group\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 203)
        fputs(": error: this field is already initialized in the group\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 204)
        fputs(": error: joint initialization requires direct field writes and permits peer identities only on edges\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 206)
        fputs(": error: this helper requires a live cod/lang::@transfer with the checked destination owner\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 205)
        fputs(": error: this fresh target conflicts with the root already registered for the source\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 149)
        fputs(": error: inline bits construction is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 150)
        fputs(": error: construction does not match the receiving type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 151)
        fputs(": error: no such initializer field in the selected construction\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 176)
        fputs(": error: no such root field in the selected region schema\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 236)
        fputs(": error: expected distinct callable kinds 'func' or 'proc' joined by '|'\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 236)
        fputs(": error: placement requires an initialized matching reference root declared in the selected lexical owner\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 234)
        fputs(": error: placement already initializes this fixed field\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 235)
        fputs(": error: managed construction through 'by' is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 142)
        fputs(": error: declaration conflicts with a protected symbol name\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 143)
        fputs(": error: this if returning pattern or supplier route is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 180)
        fputs(": error: if returning requires deferred execution in a lexical return destination\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 181)
        fputs(": error: this return pattern needs an independently completed scalar value result\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 182)
        fputs(": error: return pattern type cannot match the completed result type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 184)
        fputs(": error: this return pattern arm needs independent result evidence outside the supported operand profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 201)
        fputs(": error: the selected case place has no proved lifetime beyond its arm\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 185)
        fputs(": error: case pattern type cannot match the subject type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 186)
        fputs(": error: action signatures and receiver call methods are outside the supported checking profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 188)
        fputs(": error: a type-family specialization must narrow its defining mode domain\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 189)
        fputs(": error: bits constraints are outside the supported checking profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 190)
        fputs(": error: declared value-place aliases are outside the supported checking profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 191)
        fputs(": error: type-family specialization overlaps another narrower head\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 194)
        fputs(": error: membership test cannot match the operand type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 195)
        fputs(": error: type membership is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 146)
        fputs(": error: type synonym cycle has no defining type\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 149)
        fputs(": error: expected a call after 'effect return'\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 196)
        fputs(": error: this return destination is outside the supported tail transfer profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 237)
        fputs(": error: cannot prove this call can enter after cleanup of the transferring invocation\n", stderr);
    else if (diagnostic->stage == 1 && diagnostic->code == 148)
        fputs(": error: grouped fixed references are outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 148)
        fputs(": error: a fixed reference cannot be rebound\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 145)
        fputs(": error: a negative enum code requires an unsuffixed signed 64-bit operand\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 47)
        fputs(": error: a delayed action cannot use a loop index after its iteration ends\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 147)
        fputs(": error: effect installation here requires a nested explicit {{ ... }} scope\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 49)
        fputs(": error: a declaration in a loop body or else requires an explicit {{ ... }} scope\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 50)
        fputs(": error: a function cannot call a native handle constructor\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 52)
        fputs(": error: owning native construction requires fresh acquisition in a lexical own handle initializer or owning effect. "
              "A borrowed initializer requires a live handle\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 53)
        fputs(": error: native handle CType does not match the required type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 54)
        fputs(": error: native acquisition mode does not match the owning or borrow-only CType\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 55)
        fputs(": error: no C constructor declared for this CType\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 57)
        fputs(": error: wrong number of C constructor arguments\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 59)
        fputs(": error: native handle does not have the required actual owner\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 60)
        fputs(": error: C constructor argument has an incompatible bits type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 61)
        fputs(": error: a declaration in a here body requires an explicit {{ ... }} scope\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 62)
        fputs(": error: no enclosing loop, case or single-brace here body accepts this transfer\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 248)
        fputs(": error: a loop requires bare 'break' or 'continue'\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 64)
        fputs(": error: the selected call has no supported first here parameter\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 170)
        fputs(": error: a here argument requires a here parameter at this position\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 176)
        fputs(": error: arguments after an out-of-order label must also be labelled\n", stderr);
    else if ((diagnostic->stage == 3 && diagnostic->code == 171) ||
             (diagnostic->stage == 4 && diagnostic->code == 172))
        fputs(": error: this argument supplies a parameter more than once\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 172)
        fputs(": error: the forwarded here argument does not match the selected callback signature\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 173)
        fputs(": error: a required call argument is missing\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 174)
        fputs(": error: the selected declaration has no parameter with this label\n", stderr);
    else if ((diagnostic->stage == 3 || diagnostic->stage == 4) && diagnostic->code == 175)
        fputs(": error: too many arguments for the selected declaration\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 25)
        fputs(": error: native access does not satisfy the declared loan contract\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 66)
        fputs(": error: here receiver count does not match the selected callback signature\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 67)
        fputs(": error: here receiver type does not match the selected callback signature\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 68)
        fputs(": error: native here completion requires a u8 value\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 69)
        fputs(": error: the selected C provider needs a here argument supported by this compiler command\n", stderr);
    else if ((diagnostic->stage == 3 && diagnostic->code == 70) ||
             (diagnostic->stage == 4 && diagnostic->code == 16))
        fputs(": error: a function cannot invoke a procedure\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 72)
        fputs(": error: an owner requires an input that selects it\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 73)
        fputs(": error: allocation through an owner requires a writable-target input or declared result under that owner\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 75)
        fputs(": error: conflicting public alias\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 78)
        fputs(": error: enum backing type must be a fixed-width integer\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 79)
        fputs(": error: enum member code is outside the backing type's range\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 80)
        fputs(": error: enum member identity requires an earlier member\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 81)
        fputs(": error: duplicate enum member code\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 82)
        fputs(": error: duplicate enum member name\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 83)
        fputs(": error: selected enum member conflicts with a module binding\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 84)
        fputs(": error: this type assertion is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 85)
        fputs(": error: no such member of the asserted enum type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 87)
        fputs(": error: the enum assertion operand's type remains unproved\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 88)
        fputs(": error: native here feedback must have the declared enum type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 90)
        fputs(": error: a case-arm declaration requires an explicit {{ ... }} scope\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 91)
        fputs(": error: continue cannot cross a case body\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 92)
        fputs(": error: fallthrough requires an active case arm\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 93)
        fputs(": error: bool or nominal enum case subject type is unproved\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 94)
        fputs(": error: case pattern does not match the subject type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 95)
        fputs(": error: no such member in the case subject's enum\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 96)
        fputs(": error: case guard requires bool\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 97)
        fputs(": error: CString assertion requires String text\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 98)
        fputs(": error: text literal contains an interior NUL and cannot supply CString\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 99)
        fputs(": error: C provider requires a proved CString argument\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 100)
        fputs(": error: C provider requires a proved String argument\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 101)
        fputs(": error: text results require a readonly, non-null owner-qualified reference\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 102)
        fputs(": error: expected a text operand\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 103)
        fputs(": error: const owner cannot allocate storage\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 104)
        fputs(": error: effect operator does not match the declared symbol\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 105)
        fputs(": error: invalid nominal parent type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 106)
        fputs(": error: abstract parent declarations form a cycle\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 108)
        fputs(": error: duplicate direct parent type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 109)
        fputs(": error: inconsistent order of inherited types\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 107)
        fputs(": error: a direct place parameter requires writable val var String storage\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 127)
        fputs(": error: named super requires a strict ancestor of the declaring type\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 120)
        fputs(": error: no successor for this cooperative type-qualified call\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 114)
        fputs(": error: independent type-qualified method families conflict at this call\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 115)
        fputs(": error: incompatible or unsupported type-qualified override contract\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 113)
        fputs(": error: no implementation of this type-qualified method\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 112)
        fputs(": error: duplicate type-qualified method\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 110)
        fputs(": error: a direct String place requires a String or CString source\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 116)
        fputs(": error: named region checking is outside the current compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 117)
        fputs(": error: this fixed local binding mode is outside the current compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 118)
        fputs(": error: sum constructor initializers are outside the current compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 119)
        fputs(": error: owning region result checking is outside the current compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 121)
        fputs(": error: reference-slot formal checking is outside the current compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 122)
        fputs(": error: fixed formal binding checking is outside the current compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 123)
        fputs(": error: symbolic procedure declaration checking is outside the current compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 144)
        fputs(": error: a here symbol requires an inline installation or a behave invocation\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 128)
        fputs(": error: this here symbol signature is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 124)
        fputs(": error: scoped symbolic procedure checking is outside the current compiler profile\n", stderr);
    else if (diagnostic->stage == 3 && diagnostic->code == 169)
        fputs(": error: scoped handler signature does not match the declared procedure symbol\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 18)
        fputs(": error: condition must have type bool\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 168)
        fputs(": error: could not prove the generic method's field operations for the selected member type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 167)
        fputs(": error: this generic method has no completed body for the selected member type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 152)
        fputs(": error: generic call instantiation is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 197)
        fputs(": error: the selected method cannot supply the declared here parameter\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 253)
        fputs(": error: no linked claim for this allocation under the active Reuse scope\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 254)
        fputs(": error: the selected name must denote an owned callable to supply a receiver\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 147)
        fputs(": error: assertion condition is provably false\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 20)
        fputs(": error: narrow integer execution is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 21)
        fputs(": error: const owner cannot supply allocation access to the callee\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 23)
        fputs(": error: case subject type is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 24)
        fputs(": error: native case pattern is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 25)
        fputs(": error: value case may finish without a result\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 18)
        fputs(": error: a case transfer across cleanup is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 27)
        fputs(": error: this type assertion is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 28)
        fputs(": error: no such member in the enum\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 29)
        fputs(": error: incompatible enum type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 30)
        fputs(": error: product storage form is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 31)
        fputs(": error: no such field in the product\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 32)
        fputs(": error: readonly field is initialized more than once\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 33)
        fputs(": error: product construction is missing a field initializer\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 171)
        fputs(": error: region construction is missing a root initializer\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 248)
        fputs(": error: region root is read before initialization\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 223)
        fputs(": error: no prepared method for the imported selector's field type\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 249)
        fputs(": error: resolve an open Slice before using it as index bounds\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 250)
        fputs(": error: resolve an open Slice before iterating it\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 252)
        fputs(": error: selector fieldless alternatives are outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 34)
        fputs(": error: operation requires immutable String or CString text\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 35)
        fputs(": error: argument or binding requires a proved CString\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 36)
        fputs(": error: text contains an interior NUL and cannot supply CString\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 37)
        fputs(": error: this text operation is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 38)
        fputs(": error: borrowed text result does not retain its declared owner\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 39)
        fputs(": error: this transfer requires an applicable local '(<-)' policy\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 40)
        fputs(": error: a first String field write requires an 'init val var' policy\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 41)
        fputs(": error: ambiguous '(<-)' method selection\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 42)
        fputs(": error: duplicate signature in '(<-)' family\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 43)
        fputs(": error: selected transfer form is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 44)
        fputs(": error: transfer method selection requires an unproved owner equality\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 187)
        fputs(": error: no applicable predecessor for '(+)'\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 188)
        fputs(": error: the selected '(+)' method needs an unresolved receiving interpretation\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 189)
        fputs(": error: owning native handle effect has no proved live binding here\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 45)
        fputs(": error: selected callable has no supported native import signature\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 46)
        fputs(": error: ambiguous ordinary method selection\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 47)
        fputs(": error: duplicate signature in ordinary method family\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 48)
        fputs(": error: ordinary method family is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 49)
        fputs(": error: imported reference-slot call requires a checked rebind contract\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 50)
        fputs(": error: scoped text call requires a proved concrete receiver in the selected writer family\n", stderr);
    else if (diagnostic->stage == 4 && diagnostic->code == 51)
        fputs(": error: no such field in the exception payload\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 12)
        fputs(": error: ref argument requires a proven non-null target\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 13)
        fputs(": error: target must be initialized before this read or borrow\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 14)
        fputs(": error: initialization proof exceeds available compiler workspace\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 16)
        fputs(": error: ref initialization requires a proven non-null target\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 17)
        fputs(": error: local binding is not established on every path to this use\n", stderr);
    else if (diagnostic->stage == 5 && diagnostic->code == 19)
        fputs(": error: 'init val var' place must be initialized on every successful exit\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_cycle_unproved)
        fputs(": error: cyclic module construction remains unproved\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_dependency_rejected)
        fputs(": error: selected source dependency could not be checked\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_dependency_unsupported)
        fputs(": error: selected source dependency is outside the supported object profile\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_entry_dependency)
        fputs(": error: an entry module cannot be selected as a dependency\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_conflicting_string_members)
        fputs(": error: selected String views define conflicting members\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_conflicting_integer_members)
        fputs(": error: selected integer views define conflicting members\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_conflicting_record_members)
        fputs(": error: selected record views define conflicting members\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_record_overloads_unsupported)
        fputs(": error: overloaded record members are outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_graph_storage_failed)
        fputs(": error: could not allocate dependency graph storage\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_depth_unproved)
        fputs(": error: dependency depth exceeds the current compiler profile\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == 12)
        fputs(": error: this import interpretation is outside the supported compiler profile\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == 27)
        fputs(": error: distinct knowhow operations share this short name. Qualify the calls or select distinct aliases.\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == 13)
        fputs(": error: this member is unavailable through the selected type or head\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == 14)
        fputs(": error: no such member of the selected enum type\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == 15)
        fputs(": error: conflicting enum member selections\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == 17)
        fputs(": error: no such constructor of the selected sum type\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == 18)
        fputs(": error: conflicting sum constructor selections\n", stderr);
    else if (diagnostic->stage == 2 && diagnostic->code == module_package_delivery_failed)
        fputs(": error: could not retain package resolution diagnostics\n", stderr);
    else
        fprintf(stderr, ": error: %s failed (code %" PRIu32 ")\n", diagnostic_phase(diagnostic->stage), diagnostic->code);
    if (diagnostic->related.line)
        fprintf(stderr, "%s:%" PRIu64 ":%" PRIu64 ": related location\n",
                input, diagnostic->related.line, diagnostic->related.column);
}

static void write_path_bytes(const unsigned char *bytes, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const unsigned char byte = bytes[i];
        if (byte < 32 || byte == 127) fprintf(stderr, "\\x%02x", (unsigned)byte);
        else if (byte == '\\' || byte == '\'') {
            fputc('\\', stderr);
            fputc(byte, stderr);
        } else fputc(byte, stderr);
    }
}

static void report_package(const cod_booter_package_diagnostic *diagnostic) {
    const unsigned char *importer = diagnostic->bytes;
    const unsigned char *spelling = importer + diagnostic->importer_size;
    const unsigned char *candidate = spelling + diagnostic->spelling_size;
    const unsigned char *other = candidate + diagnostic->candidate_size;
    write_path_bytes(importer, diagnostic->importer_size);
    fprintf(stderr, ":%" PRIu64 ":%" PRIu64 ": %s: ", diagnostic->first.line,
            diagnostic->first.column, diagnostic->kind == package_shadow ? "warning" : "error");
    switch (diagnostic->kind) {
    case package_shadow: fputs("package module '", stderr); break;
    case package_ambiguity: fputs("ambiguous package module '", stderr); break;
    case package_missing: fputs("module is absent from the project packages and active bundled library: '", stderr); break;
    case package_lookup_failure: fputs("could not inspect or open package module '", stderr); break;
    case package_input_failure: fputs("could not load package inputs for module '", stderr); break;
    case invalid_module_path: fputs("invalid source module path '", stderr); break;
    }
    write_path_bytes(spelling, diagnostic->spelling_size);
    fputc('\'', stderr);
    if (diagnostic->candidate_size) {
        fputs(diagnostic->kind == package_shadow ? " selects '" :
              diagnostic->kind == package_ambiguity ? " claimed by '" : " at '", stderr);
        write_path_bytes(candidate, diagnostic->candidate_size);
        fputc('\'', stderr);
    }
    if (diagnostic->other_size) {
        fputs(diagnostic->kind == package_shadow ? " and shadows '" : " and '", stderr);
        write_path_bytes(other, diagnostic->other_size);
        fputc('\'', stderr);
    }
    if (diagnostic->os_error)
        fprintf(stderr, " (system error %" PRIu64 ")", diagnostic->os_error);
    fputc('\n', stderr);
}

static void report_symbol(const cod_booter_symbol_diagnostic *diagnostic) {
    const unsigned char *importer = diagnostic->bytes;
    const unsigned char *spelling = importer + diagnostic->importer_size;
    const unsigned char *module = spelling + diagnostic->spelling_size;
    const unsigned char *definition = module + diagnostic->module_size;
    const bool missing_claim = diagnostic->location.code == 152;
    const bool missing_startup_procedure = diagnostic->location.code == 220;
    const bool missing_call_startup_procedure = diagnostic->location.code == 222;
    const bool missing_exit = diagnostic->location.code == 227;
    const bool unsupported_infix_alias = diagnostic->location.code == 226;
    write_path_bytes(importer, diagnostic->importer_size);
    fprintf(stderr, ":%" PRIu64 ":%" PRIu64 ": error: ",
            diagnostic->location.first.line, diagnostic->location.first.column);
    if (missing_exit)
        fputs("no installed here symbol for '", stderr);
    else if (diagnostic->location.stage == 3 && diagnostic->location.code == 232)
        fputs("private cap member is inaccessible through '", stderr);
    else if (diagnostic->location.stage == 5 && diagnostic->location.code == 215)
        fputs("the cap omits a required symbol at '", stderr);
    else if (diagnostic->location.code == 213)
        fputs("this scalar symbol supply is unproved at its use '", stderr);
    else if (missing_startup_procedure)
        fputs("no proved active startup procedure for '", stderr);
    else if (missing_call_startup_procedure)
        fputs("call '", stderr);
    else if (diagnostic->location.code == 221)
        fputs("cross-module invocation of an installed local body is outside the supported profile for '", stderr);
    else if (unsupported_infix_alias)
        fputs("this infix spelling requires the corresponding standard monad operator family, but '", stderr);
    else
        fputs(missing_claim ? "no linked managed acquisition for manager '" :
                             "declaration conflicts with a protected symbol name '", stderr);
    write_path_bytes(spelling, diagnostic->spelling_size);
    fputs(missing_call_startup_procedure ? "' needs the startup procedure '" :
        unsupported_infix_alias ? "' selects '" : "' (canonical '", stderr);
    write_path_bytes(module, diagnostic->module_size);
    fputs(unsupported_infix_alias ? "::(" : missing_claim ? "::" : "::@", stderr);
    write_path_bytes(definition, diagnostic->definition_size);
    fputs(missing_call_startup_procedure ? "'\n" : unsupported_infix_alias ? ")'\n" : "')\n", stderr);
}

typedef cod_enum_CompilerStatusx2ecod_14_CompilerStatus compiler_status;

static void report_diagnostic_notes(const cod_booter_diagnostic_event *event, size_t index) {
    for (const cod_booter_diagnostic_note *note = event->first_note; note; note = note->next) {
        if (note->finding - event->first_finding == index)
            fprintf(stderr, "%s:%" PRIu64 ":%" PRIu64 ": note: %s\n",
                note->path, note->first.line, note->first.column,
                note->text);
    }
}

static void report_command(const char *input, compiler_status status, cod_booter_diagnostic_sink *diagnostic) {
    bool package_failure = false;
    bool has_source_reports = false;
    uint8_t latest_source_stage = 0;
    uint64_t retained = 0;
    for (cod_booter_diagnostic_event *event = diagnostic->first_event; event;) {
        cod_booter_diagnostic_event *next = event->next;
        if (event->kind == cod_booter_package_report) {
            const cod_booter_package_diagnostic *package = (const cod_booter_package_diagnostic *)event;
            report_package(package);
            ++retained;
            report_diagnostic_notes(event, 0);
            package_failure |= package->kind != package_shadow;
        } else if (event->kind == cod_booter_symbol_report) {
            const cod_booter_symbol_diagnostic *symbol = (const cod_booter_symbol_diagnostic *)event;
            report_symbol(symbol);
            ++retained;
            report_diagnostic_notes(event, 0);
            has_source_reports = true;
            latest_source_stage = symbol->location.stage;
        } else {
            const cod_booter_source_diagnostics *batch = (const cod_booter_source_diagnostics *)event;
            const char *path = (const char *)(batch->reports + batch->count);
            for (size_t i = 0; i < batch->count; ++i) {
                report(path, status, &batch->reports[i]);
                report_diagnostic_notes(event, i);
            }
            retained += batch->count;
            has_source_reports = true;
            latest_source_stage = batch->reports[0].stage;
        }
        event = next;
    }
    if (status != cod_enum_CompilerStatusx2ecod_14_CompilerStatus_member_Complete) {
        const bool detailed_package_failure = package_failure && diagnostic->primary.stage == 2 &&
            diagnostic->primary.code == module_package_diagnostic;
        const bool incomplete = status == cod_enum_CompilerStatusx2ecod_14_CompilerStatus_member_DiagnosticsIncomplete;
        if (!detailed_package_failure && !diagnostic->primary_retained &&
            (!incomplete || diagnostic->primary.code != 0) &&
            (!has_source_reports || diagnostic->primary.stage != latest_source_stage))
            report(input, status, &diagnostic->primary);
        if (incomplete) {
            if (diagnostic->finding_limit != 0 && retained >= diagnostic->finding_limit)
                fprintf(stderr, "%s: diagnostic limit %" PRIu64 " reached; coverage incomplete\n",
                    input, diagnostic->finding_limit);
            else
                fprintf(stderr, "%s: semantic checks remain; diagnostic coverage incomplete\n", input);
        }
        if (diagnostic->snapshot_failed)
            fprintf(stderr, "%s: error: could not retain the complete source diagnostics\n", input);
    }
    if (diagnostic->package_delivery_failed &&
        (diagnostic->primary.stage != 2 || diagnostic->primary.code != module_package_delivery_failed))
        fprintf(stderr, "%s: error: could not retain package resolution diagnostics\n", input);
}


cod_native_status cod_native_LauncherDiagnostics_construct_impl(uint64_t limit, uint64_t *resource,
    cod_native_LauncherDiagnostics_failure *failure) {
    cod_booter_diagnostic_sink *sink = calloc(1, sizeof(*sink));
    if (!sink) {
        failure->os_error = ENOMEM;
        return COD_NATIVE_FAILURE;
    }
    sink->finding_limit = limit;
    *resource = (uint64_t)(uintptr_t)sink;
    return COD_NATIVE_OK;
}

void cod_native_LauncherDiagnostics_destroy_impl(uint64_t resource) {
    cod_booter_diagnostic_sink *sink = (cod_booter_diagnostic_sink *)(uintptr_t)resource;
    for (cod_booter_diagnostic_event *event = sink->first_event; event;) {
        for (cod_booter_diagnostic_note *note = event->first_note; note;) {
            cod_booter_diagnostic_note *next = note->next;
            free(note);
            note = next;
        }
        cod_booter_diagnostic_event *next = event->next;
        free(event);
        event = next;
    }
    free(sink);
}

cod_native_status cod_native_DiagnosticDestination_construct_impl(cod_native_LauncherDiagnostics_borrow loan,
    uint64_t *resource) {
    if (!loan.payload || loan.payload != loan.owner) return COD_NATIVE_BOUNDARY_ERROR;
    cod_booter_diagnostic_sink *sink = (cod_booter_diagnostic_sink *)(uintptr_t)loan.payload;
    *resource = (uint64_t)(uintptr_t)&sink->primary;
    return COD_NATIVE_OK;
}

cod_native_status cod_native_finish_command_impl(cod_native_Path_borrow input,
    cod_native_DiagnosticDestination_borrow destination, compiler_status status, int32_t *result) {
    const cod_booter_path_owner *path = cod_booter_path_selected(input);
    if (!path || !destination.owner ||
        destination.payload != destination.owner + offsetof(cod_booter_diagnostic_sink, primary))
        return COD_NATIVE_BOUNDARY_ERROR;
    report_command(path->bytes, status, (cod_booter_diagnostic_sink *)(uintptr_t)destination.owner);
    *result = status;
    return COD_NATIVE_OK;
}
