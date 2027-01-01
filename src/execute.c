#include <stddef.h>

#include "evaluate.h"
#include "execute.h"

/* Runs one assignment, such as credit = credit + 1. */
static void run_assignment(const Stmt *stmt, const SymbolTable *table,
                           State *state) {
    const Symbol *target = symbol_table_find(table, stmt->target);
    long long value = evaluate_expr(stmt->value, table, state);
    state->values[target - table->symbols] =
        wrap_to_range(value, target->low, target->high);
}

/* Runs a list of statements in order, changing `state`. Each statement sees
 * the changes made by the ones before it. */
static void run_statements(const Stmt *stmt, const SymbolTable *table,
                           State *state) {
    for (; stmt != NULL; stmt = stmt->next) {
        if (stmt->kind == STMT_ASSIGN) {
            run_assignment(stmt, table, state);
        } else if (evaluate_expr(stmt->condition, table, state)) {
            run_statements(stmt->then_branch, table, state);
        } else {
            run_statements(stmt->else_branch, table, state);
        }
    }
}

/* Returns the handler for `letter`, or NULL if there is none. */
static const Handler *find_handler(const Handler *handlers, char letter) {
    for (const Handler *h = handlers; h != NULL; h = h->next) {
        if (h->letter[0] == letter) {
            return h;
        }
    }
    return NULL;
}

bool find_next_state(State *next, const State *current, char letter,
                     const Program *program, const SymbolTable *table,
                     const MatcherList *matchers) {
    if (!state_copy(next, current)) {
        return false;
    }
    matcher_list_step(matchers, current, letter, next);

    const Handler *handler = find_handler(program->handlers, letter);
    if (handler != NULL) {
        run_statements(handler->body, table, next);
    }
    return true;
}
