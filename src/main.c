#include <stdio.h>
#include <stdlib.h>

/* Exit codes, so a script can tell what went wrong. */
#define EXIT_USAGE 64      /* wrong number of arguments */
#define EXIT_CANT_OPEN 74  /* file could not be opened */
#define EXIT_CANT_READ 75  /* file could not be read */

/*
 * Reads the whole file at `path` into a newly allocated,
 * null-terminated string. Returns NULL on failure and sets
 * *error_code to one of the exit codes above.
 * The caller must free the returned string.
 */
static char *read_file(const char *path, int *error_code) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        *error_code = EXIT_CANT_OPEN;
        return NULL;
    }

    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        *error_code = EXIT_CANT_READ;
        return NULL;
    }
    long size = ftell(file);
    if (size < 0) {
        fclose(file);
        *error_code = EXIT_CANT_READ;
        return NULL;
    }
    rewind(file);

    char *buffer = malloc((size_t)size + 1);
    if (buffer == NULL) {
        fclose(file);
        *error_code = EXIT_CANT_READ;
        return NULL;
    }

    size_t bytes_read = fread(buffer, 1, (size_t)size, file);
    fclose(file);
    if (bytes_read < (size_t)size) {
        free(buffer);
        *error_code = EXIT_CANT_READ;
        return NULL;
    }

    buffer[bytes_read] = '\0';
    return buffer;
}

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