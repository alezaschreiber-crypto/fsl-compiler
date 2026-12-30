#ifndef OUTPUT_H
#define OUTPUT_H

#include <stdbool.h>
#include <stdio.h>

#include "ast.h"
#include "machine.h"

/* Writes the simulator's definition file: one transition per line, such as
 * 0:c>1. */
void write_fsm(const Machine *machine, FILE *out);

/* Writes the simulator's inputs file: the letters of the run line, one per
 * line. Writes nothing if there is no run line. */
void write_inputs(const RunItem *run, FILE *out);

/*
 * Creates NAME.fsm and NAME.inputs, where NAME is the name of the machine,
 * in the same directory as the source file. Replaces files that already
 * exist. Returns false if a file could not be written.
 */
bool write_output_files(const char *source_path, const Program *program,
                        const Machine *machine);

#endif
