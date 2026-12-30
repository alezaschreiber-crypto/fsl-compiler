#include <stdlib.h>

#include "alphabet.h"
#include "execute.h"
#include "machine.h"
#include "symbol_table.h"

#define NOT_FOUND (-1)

/* Returns the number of the state equal to `state`, or NOT_FOUND. */
static int find_state(const Machine *machine, const State *state) {
    for (int i = 0; i < machine->state_count; i++) {
        if (state_equals(&machine->states[i], state)) {
            return i;
        }
    }
    return NOT_FOUND;
}

/* Adds `state` to the end of the list. On success the machine owns its
 * values. Returns false if memory runs out. */
static bool add_state(Machine *machine, State state) {
    size_t new_count = (size_t)machine->state_count + 1;
    State *bigger = realloc(machine->states, new_count * sizeof(State));
    if (bigger == NULL) {
        return false;
    }
    machine->states = bigger;
    machine->states[machine->state_count] = state;
    machine->state_count++;
    return true;
}

/* Adds one transition to the end of the list. Returns false if memory runs
 * out. */
static bool add_transition(Machine *machine, int from, char letter, int to) {
    size_t new_count = (size_t)machine->transition_count + 1;
    Transition *bigger = realloc(machine->transitions,
                                 new_count * sizeof(Transition));
    if (bigger == NULL) {
        return false;
    }
    machine->transitions = bigger;
    machine->transitions[machine->transition_count] =
        (Transition){from, letter, to};
    machine->transition_count++;
    return true;
}

/* Finds where `letter` leads from state number `from`, and adds that
 * transition. If it leads to a new state, adds the state too. */
static bool follow_letter(Machine *machine, int from, char letter,
                          const Program *program, const SymbolTable *table) {
    State next;
    if (!find_next_state(&next, &machine->states[from], letter, program,
                         table)) {
        return false;
    }

    int to = find_state(machine, &next);
    if (to != NOT_FOUND) {
        state_free(&next);  /* we already have this state */
    } else {
        to = machine->state_count;  /* the next unused number */
        if (!add_state(machine, next)) {
            state_free(&next);
            return false;
        }
    }
    return add_transition(machine, from, letter, to);
}

/* Fills an empty machine, starting from the initial values. */
static bool find_all_states(Machine *machine, const Program *program,
                            const SymbolTable *table) {
    State initial;
    if (!state_init(&initial, program->decls)) {
        return false;
    }
    if (!add_state(machine, initial)) {
        state_free(&initial);
        return false;
    }

    char letters[ALPHABET_SIZE + 1];
    alphabet_collect(letters, program);

    /* state_count grows while this loop runs, so it also reaches the states
     * that are added along the way. It ends when no new ones are found. */
    for (int from = 0; from < machine->state_count; from++) {
        for (const char *letter = letters; *letter != '\0'; letter++) {
            if (!follow_letter(machine, from, *letter, program, table)) {
                return false;
            }
        }
    }
    return true;
}

bool machine_build(Machine *machine, const Program *program) {
    *machine = (Machine){0};

    SymbolTable table;
    if (!symbol_table_build(&table, program->decls)) {
        return false;
    }
    bool ok = find_all_states(machine, program, &table);
    if (!ok) {
        machine_free(machine);
    }
    symbol_table_free(&table);
    return ok;
}

void machine_free(Machine *machine) {
    for (int i = 0; i < machine->state_count; i++) {
        state_free(&machine->states[i]);
    }
    free(machine->states);
    free(machine->transitions);
    *machine = (Machine){0};
}
