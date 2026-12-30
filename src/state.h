#ifndef STATE_H
#define STATE_H

#include <stdbool.h>

#include "ast.h"

/*
 * One combination of register values, such as credit=0 locked=true.
 * Values are in declaration order, the same order as the symbol table, so
 * values[i] belongs to symbols[i]. A bool is stored as 0 or 1.
 */
typedef struct {
    int *values;  /* heap array of `count` values, or NULL if empty */
    int count;    /* number of registers */
} State;

/* Fills `state` with the initial value of every register in `decls`.
 * Returns false if memory runs out, leaving the state empty. The caller
 * must call state_free. */
bool state_init(State *state, const Decl *decls);

/* Makes `copy` an independent copy of `original`. Returns false if memory
 * runs out, leaving the copy empty. The caller must call state_free. */
bool state_copy(State *copy, const State *original);

/* True if both states hold the same values. They must come from the same
 * program. */
bool state_equals(const State *a, const State *b);

/* Frees the values and leaves the state empty. */
void state_free(State *state);

#endif
