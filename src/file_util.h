#ifndef FILE_UTIL_H
#define FILE_UTIL_H

/* Exit codes, so a script can tell what went wrong. */
#define EXIT_USAGE 64      /* wrong number of arguments */
#define EXIT_CANT_OPEN 74  /* file could not be opened */
#define EXIT_CANT_READ 75  /* file could not be read */

/*
 * Reads the whole file at `path` into a newly allocated,
 * null-terminated string. Returns NULL on failure and sets
 * *error_code to EXIT_CANT_OPEN or EXIT_CANT_READ.
 * The caller must free the returned string.
 */
char *read_file(const char *path, int *error_code);

#endif