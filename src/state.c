#include <stdlib.h>

#include "state.h"

/* Gives `state` room for `count` values and `active_count` pattern nodes,
 * all 0. An array without any elements stays NULL. */
static bool allocate_arrays(State *state, int count, int active_count) {
    *state = (State){0};
    if (count > 0) {
        state->values = calloc((size_t)count, sizeof(int));
        if (state->values == NULL) {
            return false;
        }
    }
    if (active_count > 0) {
        state->active = calloc((size_t)active_count, sizeof(bool));
        if (state->active == NULL) {
            state_free(state);
            return false;
        }
    }
    state->count = count;
    state->active_count = active_count;
    return true;
}

bool state_init(State *state, const Decl *decls, int active_count) {
    int count = 0;
    for (const Decl *d = decls; d != NULL; d = d->next) {
        count++;
    }
    if (!allocate_arrays(state, count, active_count)) {
        return false;
    }

    int i = 0;
    for (const Decl *d = decls; d != NULL; d = d->next) {
        if (d->kind == DECL_REG) {
            state->values[i] = d->initial;
        }
        i++;
    }
    return true;
}

bool state_copy(State *copy, const State *original) {
    if (!allocate_arrays(copy, original->count, original->active_count)) {
        return false;
    }
    for (int i = 0; i < original->count; i++) {
        copy->values[i] = original->values[i];
    }
    for (int i = 0; i < original->active_count; i++) {
        copy->active[i] = original->active[i];
    }
    return true;
}

bool state_equals(const State *a, const State *b) {
    if (a->count != b->count || a->active_count != b->active_count) {
        return false;
    }
    for (int i = 0; i < a->count; i++) {
        if (a->values[i] != b->values[i]) {
            return false;
        }
    }
    for (int i = 0; i < a->active_count; i++) {
        if (a->active[i] != b->active[i]) {
            return false;
        }
    }
    return true;
}

void state_free(State *state) {
    free(state->values);
    free(state->active);
    *state = (State){0};
}
