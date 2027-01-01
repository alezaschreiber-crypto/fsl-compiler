#ifndef STATE_H
#define STATE_H

#include <stdbool.h>

#include "ast.h"

/*
 * One state of the machine: a value for every register, such as credit=0
 * locked=true, and how far every `match` pattern has got.
 *
 * Values are in declaration order, the same order as the symbol table, so
 * values[i] belongs to symbols[i]. A bool is stored as 0 or 1.
 */
typedef struct {
    int *values;       /* heap array of `count` values, or NULL if empty */
    int count;         /* number of registers */
    bool *active;      /* heap array of `active_count`, or NULL if empty: the
                        * active nodes of every pattern (see matcher.h) */
    int active_count;  /* 0 if the program has no `match` */
} State;

/* Fills `state` with the initial value of every register in `decls`, and
 * makes room for `active_count` pattern nodes. Match registers start as 0
 * and need matcher_list_start. Returns false if memory runs out, leaving the
 * state empty. The caller must call state_free. */
bool state_init(State *state, const Decl *decls, int active_count);

/* Makes `copy` an independent copy of `original`. Returns false if memory
 * runs out, leaving the copy empty. The caller must call state_free. */
bool state_copy(State *copy, const State *original);

/* True if both states hold the same values and their patterns have got
 * equally far. They must come from the same program. */
bool state_equals(const State *a, const State *b);

/* Frees the arrays and leaves the state empty. */
void state_free(State *state);

#endif
