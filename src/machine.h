#ifndef MACHINE_H
#define MACHINE_H

#include "ast.h"
#include "state.h"

#define MAX_TRANSITIONS 100  /* the simulator does not accept more */

/* One arrow of the machine: reading `letter` in state number `from` leads
 * to state number `to`. */
typedef struct {
    int from;
    char letter;
    int to;
} Transition;

/* The finished state machine. A state's number is its index in `states`,
 * so states[0] holds the initial values. */
typedef struct {
    State *states;            /* heap array of `state_count` states */
    int state_count;
    Transition *transitions;  /* heap array, or NULL if there are none */
    int transition_count;
} Machine;

/* How building a machine ended. */
typedef enum {
    MACHINE_OK,
    MACHINE_TOO_LARGE,     /* it needs more than MAX_TRANSITIONS */
    MACHINE_OUT_OF_MEMORY
} MachineResult;

/*
 * Finds every state that `program` can reach, and one transition for each
 * state and letter. New states are numbered in the order they are found,
 * trying states in number order and letters in alphabetical order.
 *
 * The program must have passed semantic_check. If the result is not
 * MACHINE_OK, the machine is left empty. The caller must call machine_free.
 */
MachineResult machine_build(Machine *machine, const Program *program);

/* Frees everything in the machine and leaves it empty. */
void machine_free(Machine *machine);

#endif
