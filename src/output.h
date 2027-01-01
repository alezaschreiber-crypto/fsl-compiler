#ifndef OUTPUT_H
#define OUTPUT_H

#include <stdbool.h>
#include <stdio.h>

#include "ast.h"
#include "machine.h"

/* Writes the simulator's definition file: one transition per line, such as
 * 0:c>1. */
void write_fsm(const Machine *machine, FILE *out);

/* Writes one state's number and every register in declaration order, such
 * as 0 credit=0 locked=true. `decls` must come from the program that
 * `machine` was built from. */
void write_state(const Machine *machine, int number, const Decl *decls,
                 FILE *out);

/* Writes what each state number means: one state per line. */
void write_map(const Machine *machine, const Decl *decls, FILE *out);

/* Writes the simulator's inputs file: each of `letters` on its own line. */
void write_inputs(const char *letters, FILE *out);

/*
 * Creates NAME.fsm, NAME.inputs and NAME.map, where NAME is the name of the
 * machine, in the same directory as the source file. `letters` is the
 * expanded run line. Replaces files that already exist. If any file cannot
 * be written, removes the ones it created and returns false, so there are
 * either three complete files or none.
 */
bool write_output_files(const char *source_path, const Program *program,
                        const Machine *machine, const char *letters);

#endif
