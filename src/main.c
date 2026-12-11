#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file_util.h"
#include "scanner.h"
#include <stdbool.h>
#define EXIT_BAD_SOURCE 65  /* the FSL program has errors */

int main(int argc, char *argv[]) {
    bool dump_tokens = false;
    const char *path = NULL;

    if (argc == 2) {
        path = argv[1];
    } else if (argc == 3 && strcmp(argv[1], "--tokens") == 0) {
        dump_tokens = true;
        path = argv[2];
    } else {
        fprintf(stderr, "Usage: %s [--tokens] file.fsl\n", argv[0]);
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
        printf("%s", source);
    }

    free(source);
    return result;
}