#include <stdlib.h>

#include "matcher.h"

bool matcher_list_build(MatcherList *list, const Decl *decls) {
    *list = (MatcherList){0};

    size_t match_count = 0;
    for (const Decl *d = decls; d != NULL; d = d->next) {
        if (d->kind == DECL_MATCH) {
            match_count++;
        }
    }
    if (match_count == 0) {
        return true;
    }
    list->items = calloc(match_count, sizeof(Matcher));
    if (list->items == NULL) {
        return false;
    }

    int slot = 0;  /* counts every register, not only the match registers */
    for (const Decl *d = decls; d != NULL; d = d->next) {
        if (d->kind == DECL_MATCH) {
            Matcher *matcher = &list->items[list->count];
            if (!nfa_build(&matcher->nfa, d->pattern)) {
                matcher_list_free(list);
                return false;
            }
            matcher->slot = slot;
            matcher->first_node = list->node_count;
            list->node_count += matcher->nfa.count;
            list->count++;
        }
        slot++;
    }
    return true;
}

void matcher_list_free(MatcherList *list) {
    for (int i = 0; i < list->count; i++) {
        nfa_free(&list->items[i].nfa);
    }
    free(list->items);
    *list = (MatcherList){0};
}

void matcher_list_start(const MatcherList *list, State *state) {
    for (int i = 0; i < list->count; i++) {
        const Matcher *matcher = &list->items[i];
        bool *active = state->active + matcher->first_node;
        nfa_start(&matcher->nfa, active);
        state->values[matcher->slot] = nfa_matches(active);
    }
}

void matcher_list_step(const MatcherList *list, const State *current,
                       char letter, State *next) {
    for (int i = 0; i < list->count; i++) {
        const Matcher *matcher = &list->items[i];
        const bool *before = current->active + matcher->first_node;
        bool *after = next->active + matcher->first_node;
        nfa_step(&matcher->nfa, before, letter, after);
        next->values[matcher->slot] = nfa_matches(after);
    }
}
