#ifndef EXECUTE_H
#define EXECUTE_H

#include <stdbool.h>

#include "ast.h"
#include "state.h"
#include "symbol_table.h"

/*
 * Fills `next` with the state the machine is in after reading `letter` in
 * the state `current`, which is not changed. A letter without a handler
 * leaves every register the same.
 *
 * The program must have passed semantic_check, and `table` and `current`
 * must come from that program. Returns false if memory runs out, leaving
 * `next` empty. The caller must call state_free on `next`.
 */
bool find_next_state(State *next, const State *current, char letter,
                     const Program *program, const SymbolTable *table);

#endif
