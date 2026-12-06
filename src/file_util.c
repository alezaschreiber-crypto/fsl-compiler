#include <stdio.h>
#include <stdlib.h>

#include "file_util.h"

char *read_file(const char *path, int *error_code) {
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