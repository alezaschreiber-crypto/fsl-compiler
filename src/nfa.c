#include <stdlib.h>
#include <string.h>

#include "nfa.h"
#include "pattern.h"

#define MATCH_NODE 0

/* ---- building ---- */

/* Adds a node and returns its index. nfa_build already made enough room. */
static int add_node(Nfa *nfa, NfaKind kind, char letter, int next, int other) {
    nfa->nodes[nfa->count] = (NfaNode){kind, letter, next, other};
    nfa->count++;
    return nfa->count - 1;
}

/* Adds the nodes for `pattern`. When it has matched, the NFA goes on to the
 * node `next`. Returns the node where `pattern` starts. */
static int add_pattern(Nfa *nfa, const Pattern *pattern, int next) {
    int left;
    int right;
    int split;

    switch (pattern->kind) {
        case PATTERN_LETTER:
            return add_node(nfa, NFA_LETTER, pattern->letter, next, 0);
        case PATTERN_ANY:
            return add_node(nfa, NFA_ANY, 0, next, 0);
        case PATTERN_SEQUENCE:
            /* The left side leads to the right side, so that goes first. */
            right = add_pattern(nfa, pattern->right, next);
            return add_pattern(nfa, pattern->left, right);
        case PATTERN_CHOICE:
            left = add_pattern(nfa, pattern->left, next);
            right = add_pattern(nfa, pattern->right, next);
            return add_node(nfa, NFA_SPLIT, 0, left, right);
        case PATTERN_OPTIONAL:
            /* Either do it or skip it. */
            left = add_pattern(nfa, pattern->left, next);
            return add_node(nfa, NFA_SPLIT, 0, left, next);
        default:  /* PATTERN_STAR, PATTERN_PLUS */
            /* After each time, the split either repeats or goes on. We only
             * know where the repeated part starts after adding it. */
            split = add_node(nfa, NFA_SPLIT, 0, 0, next);
            left = add_pattern(nfa, pattern->left, split);
            nfa->nodes[split].next = left;
            /* A star may be skipped, so it starts at the split. A plus must
             * happen once first. */
            return pattern->kind == PATTERN_STAR ? split : left;
    }
}

bool nfa_build(Nfa *nfa, const char *text) {
    *nfa = (Nfa){0};

    char message[PATTERN_MESSAGE_SIZE];
    Pattern *pattern = pattern_parse(text, message);
    if (pattern == NULL) {
        return false;
    }

    /* Every character adds at most one node, and NFA_MATCH is one more. */
    nfa->nodes = calloc(strlen(text) + 1, sizeof(NfaNode));
    if (nfa->nodes == NULL) {
        pattern_free(pattern);
        return false;
    }
    add_node(nfa, NFA_MATCH, 0, 0, 0);  /* becomes MATCH_NODE */
    nfa->start = add_pattern(nfa, pattern, MATCH_NODE);
    pattern_free(pattern);
    return true;
}

void nfa_free(Nfa *nfa) {
    free(nfa->nodes);
    *nfa = (Nfa){0};
}

/* ---- running ---- */

static void clear_all(const Nfa *nfa, bool *active) {
    for (int i = 0; i < nfa->count; i++) {
        active[i] = false;
    }
}

/* Makes `node` active. A split also activates both nodes it leads to. */
static void activate(const Nfa *nfa, int node, bool *active) {
    if (active[node]) {
        return;  /* also stops loops such as the one in (a*)* */
    }
    active[node] = true;
    if (nfa->nodes[node].kind == NFA_SPLIT) {
        activate(nfa, nfa->nodes[node].next, active);
        activate(nfa, nfa->nodes[node].other, active);
    }
}

/* Split nodes do not wait for a letter, so they are not places to be. They
 * are only marked while `activate` runs. */
static void clear_splits(const Nfa *nfa, bool *active) {
    for (int i = 0; i < nfa->count; i++) {
        if (nfa->nodes[i].kind == NFA_SPLIT) {
            active[i] = false;
        }
    }
}

void nfa_start(const Nfa *nfa, bool *active) {
    clear_all(nfa, active);
    activate(nfa, nfa->start, active);
    clear_splits(nfa, active);
}

void nfa_step(const Nfa *nfa, const bool *active, char letter, bool *next) {
    clear_all(nfa, next);
    for (int i = 0; i < nfa->count; i++) {
        const NfaNode *node = &nfa->nodes[i];
        bool accepts = node->kind == NFA_ANY ||
                       (node->kind == NFA_LETTER && node->letter == letter);
        if (active[i] && accepts) {
            activate(nfa, node->next, next);
        }
    }
    clear_splits(nfa, next);
}

bool nfa_matches(const bool *active) {
    return active[MATCH_NODE];
}
