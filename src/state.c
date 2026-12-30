#include <stdlib.h>

#include "state.h"

/* Gives `state` room for `count` values, all 0. */
static bool allocate_values(State *state, int count) {
    state->values = NULL;
    state->count = 0;
    if (count == 0) {
        return true;  /* a program with no registers has one empty state */
    }
    state->values = calloc((size_t)count, sizeof(int));
    if (state->values == NULL) {
        return false;
    }
    state->count = count;
    return true;
}

bool state_init(State *state, const Decl *decls) {
    int count = 0;
    for (const Decl *d = decls; d != NULL; d = d->next) {
        count++;
    }
    if (!allocate_values(state, count)) {
        return false;
    }

    int i = 0;
    for (const Decl *d = decls; d != NULL; d = d->next) {
        /* A match register has no initial value, so it stays 0 (false)
         * until patterns are supported in Phase 5. */
        if (d->kind == DECL_REG) {
            state->values[i] = d->initial;
        }
        i++;
    }
    return true;
}

bool state_copy(State *copy, const State *original) {
    if (!allocate_values(copy, original->count)) {
        return false;
    }
    for (int i = 0; i < original->count; i++) {
        copy->values[i] = original->values[i];
    }
    return true;
}

bool state_equals(const State *a, const State *b) {
    if (a->count != b->count) {
        return false;
    }
    for (int i = 0; i < a->count; i++) {
        if (a->values[i] != b->values[i]) {
            return false;
        }
    }
    return true;
}

void state_free(State *state) {
    free(state->values);
    state->values = NULL;
    state->count = 0;
}
