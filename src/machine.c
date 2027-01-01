#include <stdbool.h>
#include <stdlib.h>

#include "alphabet.h"
#include "execute.h"
#include "machine.h"
#include "matcher.h"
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
static MachineResult follow_letter(Machine *machine, int from, char letter,
                                   const Program *program,
                                   const SymbolTable *table,
                                   const MatcherList *matchers) {
    if (machine->transition_count == MAX_TRANSITIONS) {
        return MACHINE_TOO_LARGE;  /* no room for this transition */
    }

    State next;
    if (!find_next_state(&next, &machine->states[from], letter, program,
                         table, matchers)) {
        return MACHINE_OUT_OF_MEMORY;
    }

    int to = find_state(machine, &next);
    if (to != NOT_FOUND) {
        state_free(&next);  /* we already have this state */
    } else {
        to = machine->state_count;  /* the next unused number */
        if (!add_state(machine, next)) {
            state_free(&next);
            return MACHINE_OUT_OF_MEMORY;
        }
    }
    if (!add_transition(machine, from, letter, to)) {
        return MACHINE_OUT_OF_MEMORY;
    }
    return MACHINE_OK;
}

/* Fills an empty machine, starting from the initial values. */
static MachineResult find_all_states(Machine *machine, const Program *program,
                                     const SymbolTable *table,
                                     const MatcherList *matchers) {
    State initial;
    if (!state_init(&initial, program->decls, matchers->node_count)) {
        return MACHINE_OUT_OF_MEMORY;
    }
    matcher_list_start(matchers, &initial);
    if (!add_state(machine, initial)) {
        state_free(&initial);
        return MACHINE_OUT_OF_MEMORY;
    }

    char letters[ALPHABET_SIZE + 1];
    alphabet_collect(letters, program);

    /* state_count grows while this loop runs, so it also reaches the states
     * that are added along the way. It ends when no new ones are found. */
    for (int from = 0; from < machine->state_count; from++) {
        for (const char *letter = letters; *letter != '\0'; letter++) {
            MachineResult result = follow_letter(machine, from, *letter,
                                                 program, table, matchers);
            if (result != MACHINE_OK) {
                return result;
            }
        }
    }
    return MACHINE_OK;
}

MachineResult machine_build(Machine *machine, const Program *program) {
    *machine = (Machine){0};

    SymbolTable table;
    if (!symbol_table_build(&table, program->decls)) {
        return MACHINE_OUT_OF_MEMORY;
    }
    MatcherList matchers;
    if (!matcher_list_build(&matchers, program->decls)) {
        symbol_table_free(&table);
        return MACHINE_OUT_OF_MEMORY;
    }

    MachineResult result = find_all_states(machine, program, &table,
                                           &matchers);
    if (result != MACHINE_OK) {
        machine_free(machine);
    }
    matcher_list_free(&matchers);
    symbol_table_free(&table);
    return result;
}

void machine_free(Machine *machine) {
    for (int i = 0; i < machine->state_count; i++) {
        state_free(&machine->states[i]);
    }
    free(machine->states);
    free(machine->transitions);
    *machine = (Machine){0};
}
