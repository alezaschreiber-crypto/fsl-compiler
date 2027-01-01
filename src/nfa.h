#ifndef NFA_H
#define NFA_H

#include <stdbool.h>

/* What one node of an NFA does. */
typedef enum {
    NFA_MATCH,   /* the end: the whole pattern has matched */
    NFA_LETTER,  /* waits for one particular letter */
    NFA_ANY,     /* waits for any letter */
    NFA_SPLIT    /* goes to two nodes at once, without reading anything */
} NfaKind;

typedef struct {
    NfaKind kind;
    char letter;  /* NFA_LETTER */
    int next;     /* the node to go to; not used by NFA_MATCH */
    int other;    /* NFA_SPLIT: the second node to go to */
} NfaNode;

/* The steps of a pattern. Nodes refer to each other by index, and the
 * NFA_MATCH node is always node 0. */
typedef struct {
    NfaNode *nodes;  /* heap array of `count` nodes */
    int count;
    int start;       /* the first node */
} Nfa;

/*
 * Builds the NFA for the text between the slashes of /PATTERN/, which must
 * be valid (see pattern_parse). Returns false if memory runs out, leaving
 * the NFA empty. The caller must call nfa_free.
 */
bool nfa_build(Nfa *nfa, const char *text);

/* Frees the nodes and leaves the NFA empty. */
void nfa_free(Nfa *nfa);

/*
 * An NFA can be at several nodes at once. They are kept in an array of
 * `nfa->count` bools, where active[i] is true if it is at node i. Split
 * nodes are never active, because they are passed through right away.
 */

/* Sets `active` to where the NFA is before it has read anything. */
void nfa_start(const Nfa *nfa, bool *active);

/* Sets `next` to where the NFA is after reading `letter` at the nodes in
 * `active`. The two arrays must be different. */
void nfa_step(const Nfa *nfa, const bool *active, char letter, bool *next);

/* True if everything read so far matches the whole pattern. */
bool nfa_matches(const bool *active);

#endif
