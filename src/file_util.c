#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file_util.h"

char *read_file(const char *path, int *error_code) {
    FILE *file = fopen(path, "rb"); //open file, reading in binary mode so no newline
    if (file == NULL) {
        *error_code = EXIT_CANT_OPEN;
        return NULL;
    }

    if (fseek(file, 0L, SEEK_END) != 0) { //jump to end of file
        fclose(file);
        *error_code = EXIT_CANT_READ;
        return NULL;
    }
    long size = ftell(file); //check how far from the start to see size of file
    if (size < 0) {
        fclose(file);
        *error_code = EXIT_CANT_READ;
        return NULL;
    }
    rewind(file); //back to start

    char *buffer = malloc((size_t)size + 1); //malloc returns null if memory runs out
    if (buffer == NULL) {
        fclose(file);
        *error_code = EXIT_CANT_READ;
        return NULL;
    }

    size_t bytes_read = fread(buffer, 1, (size_t)size, file); //read up to size items of 1 byte each, returns how many it got 
    fclose(file);
    if (bytes_read < (size_t)size) { //short read- something went wrong
        free(buffer);
        *error_code = EXIT_CANT_READ;
        return NULL;
    }

    if (memchr(buffer, '\0', bytes_read) != NULL) {
        free(buffer);
        *error_code = EXIT_BAD_SOURCE;
        return NULL;
    }

    buffer[bytes_read] = '\0'; //make it a valid c string
    return buffer;
}