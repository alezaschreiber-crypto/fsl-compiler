#ifndef SEMANTIC_H
#define SEMANTIC_H

#include <stdbool.h>
#include <stdio.h>

#include "ast.h"

/* Longest error message that will be stored, including the '\0'. */
#define SEMANTIC_MESSAGE_SIZE 200

/* The first problem found in a program that parsed correctly. */
typedef struct {
    int line;  /* 0 if the problem has no line (out of memory) */
    char message[SEMANTIC_MESSAGE_SIZE];
} SemanticError;

/*
 * Checks that a parsed program makes sense. Returns true if it does.
 * Otherwise returns false and describes the first problem in *error.
 */
bool semantic_check(const Program *program, SemanticError *error);

/* Writes "line N: message" for `error` to `out`. */
void semantic_print_error(const SemanticError *error, FILE *out);

#endif
