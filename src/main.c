#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "ast_print.h"
#include "file_util.h"
#include "machine.h"
#include "parser.h"
#include "scanner.h"
#include "semantic.h"

#define EXIT_BAD_SOURCE 65     /* the FSL program has errors */
#define EXIT_OUT_OF_MEMORY 71

/* Builds the state machine for a program that has no errors in its source.
 * Returns the exit code for main. */
static int generate(const char *path, const Program *program) {
    Machine machine;
    int result = 0;

    switch (machine_build(&machine, program)) {
        case MACHINE_OK:
            /* Writing the output files will go here (step 37). */
            printf("%s: no errors found\n", path);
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

    int error_code = 0;
    char *source = read_file(path, &error_code);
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
    return result;
}
