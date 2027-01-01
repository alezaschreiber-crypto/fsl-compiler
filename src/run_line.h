#ifndef RUN_LINE_H
#define RUN_LINE_H

#include "ast.h"

#define MAX_RUN_LETTERS 1000000  /* our own limit, for nested repeats */

/* Returns how many letters `run` has after repeating everything. If that is
 * more than MAX_RUN_LETTERS, returns MAX_RUN_LETTERS + 1. */
long long run_line_length(const RunItem *run);

/*
 * Returns every letter of `run` as one string, with each `repeat` written
 * out: "c" repeat 2 { "cp" } becomes "ccpcp". No run line gives an empty
 * string. The program must have passed semantic_check, which limits the
 * length. Returns NULL if memory runs out. The caller must free the string.
 */
char *run_line_expand(const RunItem *run);

#endif
