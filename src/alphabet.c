#include <stdbool.h>
#include <stddef.h>

#include "alphabet.h"

/* Marks every letter in a list of run items, including the ones inside
 * `repeat`. used[0] is for 'a' and used[25] is for 'z'. */
static void mark_run_letters(bool used[ALPHABET_SIZE], const RunItem *item) {
    for (; item != NULL; item = item->next) {
        if (item->kind == RUN_REPEAT) {
            mark_run_letters(used, item->body);
        } else {  /* RUN_STRING */
            for (const char *c = item->text; *c != '\0'; c++) {
                used[*c - 'a'] = true;
            }
        }
    }
}

/* Marks every letter in the text of a pattern, and skips symbols like *. */
static void mark_pattern_letters(bool used[ALPHABET_SIZE],
                                 const char *pattern) {
    for (const char *c = pattern; *c != '\0'; c++) {
        if (*c >= 'a' && *c <= 'z') {
            used[*c - 'a'] = true;
        }
    }
}

void alphabet_collect(char letters[ALPHABET_SIZE + 1],
                      const Program *program) {
    bool used[ALPHABET_SIZE] = {false};

    for (const Handler *h = program->handlers; h != NULL; h = h->next) {
        used[h->letter[0] - 'a'] = true;
    }
    mark_run_letters(used, program->run);
    for (const Decl *d = program->decls; d != NULL; d = d->next) {
        if (d->kind == DECL_MATCH) {
            mark_pattern_letters(used, d->pattern);
        }
    }

    /* Going from 'a' to 'z' puts the letters in alphabetical order. */
    int count = 0;
    for (int i = 0; i < ALPHABET_SIZE; i++) {
        if (used[i]) {
            letters[count] = (char)('a' + i);
            count++;
        }
    }
    letters[count] = '\0';
}
