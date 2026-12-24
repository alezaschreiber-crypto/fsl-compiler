#ifndef AST_PRINT_H
#define AST_PRINT_H

#include <stdio.h>

#include "ast.h"

/*
 * Writes `program` to `out` as FSL source text. The text is grouped by kind
 * (machine, declarations, handlers, run, asserts) and evenly indented, so it
 * may look different from the original file, but parsing it again gives the
 * same tree. `program` must have been parsed without errors.
 */
void ast_print_program(const Program *program, FILE *out);

#endif
