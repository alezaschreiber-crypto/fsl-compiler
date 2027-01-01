#ifndef MATCHER_H
#define MATCHER_H

#include <stdbool.h>

#include "ast.h"
#include "nfa.h"
#include "state.h"

/* Everything needed to update one `match` register. */
typedef struct {
    Nfa nfa;         /* built from the register's pattern */
    int slot;        /* the register's index in State.values */
    int first_node;  /* where its nodes begin in State.active */
} Matcher;

/* All `match` registers of a program, in source order. */
typedef struct {
    Matcher *items;  /* heap array of `count` matchers, or NULL if empty */
    int count;
    int node_count;  /* nodes of all patterns together */
} MatcherList;

/* Builds a matcher for every `match` in `decls`. The program must have
 * passed semantic_check. Returns false if memory runs out, leaving the list
 * empty. The caller must call matcher_list_free. */
bool matcher_list_build(MatcherList *list, const Decl *decls);

/* Frees the list and leaves it empty. */
void matcher_list_free(MatcherList *list);

/* Sets every `match` register of `state` to its value before any input. */
void matcher_list_start(const MatcherList *list, State *state);

/* Updates every `match` register of `next` for reading `letter` in the state
 * `current`. Other registers are not changed. */
void matcher_list_step(const MatcherList *list, const State *current,
                       char letter, State *next);

#endif
