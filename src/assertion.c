#include <stddef.h>

#include "assertion.h"
#include "evaluate.h"
#include "symbol_table.h"

/* Returns the state that `letter` leads to from state number `from`. */
static int follow_transition(const Machine *machine, int from, char letter) {
    for (int i = 0; i < machine->transition_count; i++) {
        const Transition *t = &machine->transitions[i];
        if (t->from == from && t->letter == letter) {
            return t->to;
        }
    }
    return from;  /* not reached: every state has every letter */
}

int find_final_state(const Machine *machine, const char *letters) {
    int state = 0;
    for (const char *c = letters; *c != '\0'; c++) {
        state = follow_transition(machine, state, *c);
    }
    return state;
}

AssertResult check_asserts(const Program *program, const Machine *machine,
                           int final_state, const Assertion **failed) {
    SymbolTable table;
    if (!symbol_table_build(&table, program->decls)) {
        return ASSERTS_OUT_OF_MEMORY;
    }

    AssertResult result = ASSERTS_TRUE;
    const State *state = &machine->states[final_state];
    for (const Assertion *a = program->asserts; a != NULL; a = a->next) {
        if (!evaluate_expr(a->expr, &table, state)) {
            *failed = a;
            result = ASSERTS_FALSE;
            break;
        }
    }

    symbol_table_free(&table);
    return result;
}
