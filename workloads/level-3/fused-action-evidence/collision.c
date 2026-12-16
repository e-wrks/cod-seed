// Inject two different canonical byte strings after hashing. Exercise
// the actual private compiler's check before any invocation is emitted.
#include "cod_llvm_commands.c"
#include <assert.h>
int main(void) {
    uint64_t tag = cod_llvm_stable_action_bit + 9;
    cod_llvm_function entries[] = {{.action_tag=1}, {.action_tag=2}};
    cod_llvm_action_selection pair[] = {
        {.tag=tag, .entry=0, .meaning={(const uint8_t *)"left",4}},
        {.tag=tag, .entry=1, .meaning={(const uint8_t *)"last",4}}
    };
    cod_llvm_construction test = {.functions=entries, .function_count=2,
        .action_selections=pair, .action_selection_capacity=2, .action_selection_count=2};
    assert(!cod_llvm_finish_action_selections(&test));
    puts("collision rejected at image construction");
}
