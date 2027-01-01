#include <stdlib.h>
#include <string.h>

#include "run_line.h"

long long run_line_length(const RunItem *run) {
    long long length = 0;
    for (const RunItem *item = run; item != NULL; item = item->next) {
        if (item->kind == RUN_REPEAT) {
            length += item->count * run_line_length(item->body);
        } else {  /* RUN_STRING */
            length += (long long)strlen(item->text);
        }
        /* Stopping here keeps nested repeats from overflowing. */
        if (length > MAX_RUN_LETTERS) {
            return MAX_RUN_LETTERS + 1;
        }
    }
    return length;
}

/* Copies `count` letters to `end`, and returns the new end. */
static char *append_letters(char *end, const char *letters, size_t count) {
    memcpy(end, letters, count);
    return end + count;
}

/* Writes the letters of `run` starting at `end`, and returns the new end. */
static char *append_items(char *end, const RunItem *run) {
    for (const RunItem *item = run; item != NULL; item = item->next) {
        if (item->kind == RUN_STRING) {
            end = append_letters(end, item->text, strlen(item->text));
        } else if (item->count > 0) {  /* RUN_REPEAT */
            /* Write the body once, then copy those letters again until
             * there are `count` of them. */
            const char *body = end;
            end = append_items(end, item->body);
            size_t body_length = (size_t)(end - body);
            for (int i = 1; i < item->count; i++) {
                end = append_letters(end, body, body_length);
            }
        }
    }
    return end;
}

char *run_line_expand(const RunItem *run) {
    char *letters = malloc((size_t)run_line_length(run) + 1);
    if (letters == NULL) {
        return NULL;
    }
    char *end = append_items(letters, run);
    *end = '\0';
    return letters;
}
