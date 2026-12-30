#ifndef OUTPUT_H
#define OUTPUT_H

#include <stdbool.h>
#include <stdio.h>

#include "ast.h"
#include "machine.h"

/* Writes the simulator's definition file: one transition per line, such as
 * 0:c>1. */
void write_fsm(const Machine *machine, FILE *out);

/* Writes what each state number means: one state per line, with every
 * register in declaration order, such as 0 credit=0 locked=true. `decls`
 * must come from the program that `machine` was built from. */
void write_map(const Machine *machine, const Decl *decls, FILE *out);

/* Writes the simulator's inputs file: the letters of the run line, one per
 * line. Writes nothing if there is no run line. */
void write_inputs(const RunItem *run, FILE *out);

/*
 * Creates NAME.fsm, NAME.inputs and NAME.map, where NAME is the name of the
 * machine, in the same directory as the source file. Replaces files that already
 * exist. Returns false if a file could not be written.
 */
bool write_output_files(const char *source_path, const Program *program,
                        const Machine *machine);

#endif
