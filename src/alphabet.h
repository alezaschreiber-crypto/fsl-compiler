#ifndef ALPHABET_H
#define ALPHABET_H

#include "ast.h"

#define ALPHABET_SIZE 26  /* the simulator accepts inputs 'a' to 'z' */

/*
 * Fills `letters` with every letter the machine can read, as a string in
 * alphabetical order without repeats, such as "cp". These are the letters
 * that have a handler, or appear in the run line or in a `match` pattern.
 * Every state needs one transition for each of them.
 *
 * The program must have passed semantic_check.
 */
void alphabet_collect(char letters[ALPHABET_SIZE + 1],
                      const Program *program);

#endif
