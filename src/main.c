#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assertion.h"
#include "ast.h"
#include "ast_print.h"
#include "file_util.h"
#include "machine.h"
#include "output.h"
#include "parser.h"
#include "run_line.h"
#include "scanner.h"
#include "semantic.h"

#define EXIT_OUT_OF_MEMORY 71
#define EXIT_CANT_WRITE 73    /* some output could not be written */

/* Runs `letters` through the machine and checks every assert in the state
 * where it ends. Returns the exit code for main. */
static int run_asserts(const char *path, const Program *program,
                       const Machine *machine, const char *letters) {
    int final_state = find_final_state(machine, letters);
    const Assertion *failed = NULL;

    switch (check_asserts(program, machine, final_state, &failed)) {
        case ASSERTS_TRUE:
            return 0;
        case ASSERTS_FALSE:
            fprintf(stderr, "%s: line %d: This assert is false. "
                            "The run ends in state ", path, failed->line);
            write_state(machine, final_state, program->decls, " ", stderr);
            fprintf(stderr, "\n");
            return EXIT_BAD_SOURCE;
        default:  /* ASSERTS_OUT_OF_MEMORY */
            fprintf(stderr, "%s: Out of memory.\n", path);
            return EXIT_OUT_OF_MEMORY;
    }
}

/* Checks the asserts, and writes the output files next to `path` if they are
 * all true. Returns the exit code for main. */
static int finish(const char *path, const Program *program,
                  const Machine *machine) {
    char *letters = run_line_expand(program->run);
    if (letters == NULL) {
        fprintf(stderr, "%s: Out of memory.\n", path);
        return EXIT_OUT_OF_MEMORY;
    }

    int result = run_asserts(path, program, machine, letters);
    if (result == 0) {
        if (write_output_files(path, program, machine, letters)) {
            printf("%s: compiled machine '%s'\n", path,
                   program->machine_name);
        } else {
            fprintf(stderr, "%s: Cannot write the output files.\n", path);
            result = EXIT_CANT_WRITE;
        }
    }
    free(letters);
    return result;
}

/* Builds the state machine for a program that has no errors in its source,
 * and writes the output files. Returns the exit code for main. */
static int generate(const char *path, const Program *program) {
    Machine machine;
    int result = 0;

    switch (machine_build(&machine, program)) {
        case MACHINE_OK:
            result = finish(path, program, &machine);
            break;
        case MACHINE_TOO_LARGE:
            fprintf(stderr, "%s: The machine needs more than %d "
                            "transitions.\n", path, MAX_TRANSITIONS);
            result = EXIT_BAD_SOURCE;
            break;
        case MACHINE_OUT_OF_MEMORY:
            fprintf(stderr, "%s: Out of memory.\n", path);
            result = EXIT_OUT_OF_MEMORY;
            break;
    }

    machine_free(&machine);
    return result;
}

/* Parses and checks `source`, which was read from `path`. With `print_ast`,
 * prints the parsed program back as FSL instead of checking it. Returns the
 * exit code for main. */
static int compile(const char *path, const char *source, bool print_ast) {
    Parser parser;
    Program program;
    SemanticError error;
    int result = 0;

    parser_init(&parser, source);
    if (!parser_parse_program(&parser, &program)) {
        fprintf(stderr, "%s: ", path);
        parser_print_error(&parser, stderr);
        result = EXIT_BAD_SOURCE;
    } else if (print_ast) {
        ast_print_program(&program, stdout);
    } else if (!semantic_check(&program, &error)) {
        fprintf(stderr, "%s: ", path);
        semantic_print_error(&error, stderr);
        result = EXIT_BAD_SOURCE;
    } else {
        result = generate(path, &program);
    }

    program_free(&program);  /* needed even after a failed parse */
    return result;
}

/* True if `path` ends in ".fsl". */
static bool is_fsl_file(const char *path) {
    const char *dot = strrchr(path, '.');
    return dot != NULL && strcmp(dot, ".fsl") == 0;
}

int main(int argc, char *argv[]) {
    bool dump_tokens = false;
    bool print_ast = false;
    const char *path = NULL;

    if (argc == 2) {
        path = argv[1];
    } else if (argc == 3 && strcmp(argv[1], "--tokens") == 0) {
        dump_tokens = true;
        path = argv[2];
    } else if (argc == 3 && strcmp(argv[1], "--ast") == 0) {
        print_ast = true;
        path = argv[2];
    } else {
        fprintf(stderr, "Usage: %s [--tokens | --ast] file.fsl\n", argv[0]);
        return EXIT_USAGE;
    }

    /* No output file ends in .fsl, so the source is never overwritten. */
    if (!is_fsl_file(path)) {
        fprintf(stderr, "fslc: \"%s\" must be a .fsl file\n", path);
        return EXIT_USAGE;
    }

    int error_code = 0;
    char *source = read_file(path, &error_code);
    if (source == NULL && error_code == EXIT_BAD_SOURCE) {
        fprintf(stderr, "%s: The file contains a NUL byte, so it is not a "
                        "text file.\n", path);
        return error_code;
    }
    if (source == NULL) {
        fprintf(stderr, "fslc: cannot read \"%s\"\n", path);
        return error_code;
    }

    int result = 0;
    if (dump_tokens) {
        if (scanner_dump_tokens(source, stdout) > 0) {
            result = EXIT_BAD_SOURCE;
        }
    } else {
        result = compile(path, source, print_ast);
    }

    free(source);

    /* Printed text may wait in memory until fflush really writes it. */
    if (fflush(stdout) != 0 || ferror(stdout)) {
        fprintf(stderr, "fslc: cannot write to standard output\n");
        result = EXIT_CANT_WRITE;
    }
    return result;
}
