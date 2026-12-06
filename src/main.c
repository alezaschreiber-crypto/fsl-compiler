#include <stdio.h>
#include <stdlib.h>

#include "file_util.h"

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s file.fsl\n", argv[0]);
        return EXIT_USAGE;
    }

    int error_code = 0;
    char *source = read_file(argv[1], &error_code);
    if (source == NULL) {
        fprintf(stderr, "fslc: cannot read \"%s\"\n", argv[1]);
        return error_code;
    }

    printf("%s", source);
    free(source);
    return 0;
}