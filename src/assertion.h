#ifndef ASSERTION_H
#define ASSERTION_H

#include "ast.h"
#include "machine.h"

/* How checking the asserts ended. */
typedef enum {
    ASSERTS_TRUE,
    ASSERTS_FALSE,         /* at least one assert is false */
    ASSERTS_OUT_OF_MEMORY
} AssertResult;

/* Returns the number of the state that `machine` ends in after reading
 * `letters`, starting from state 0. Every letter must be in the machine's
 * alphabet, which is always true for the program's own run line. */
int find_final_state(const Machine *machine, const char *letters);

/*
 * Checks every `assert final` of `program` in state number `final_state`.
 * If the result is ASSERTS_FALSE, stores the first assert that is false in
 * *failed. `machine` must have been built from `program`.
 */
AssertResult check_asserts(const Program *program, const Machine *machine,
                           int final_state, const Assertion **failed);

#endif
