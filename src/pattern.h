#ifndef PATTERN_H
#define PATTERN_H

#define MAX_PATTERN_LENGTH 1000  /* our own limit; keeps recursion shallow */
#define PATTERN_MESSAGE_SIZE 100

typedef enum {
    PATTERN_LETTER,    /* a     one particular letter */
    PATTERN_ANY,       /* .     any input letter */
    PATTERN_SEQUENCE,  /* xy    left, then right */
    PATTERN_CHOICE,    /* x|y   left or right */
    PATTERN_STAR,      /* x*    zero or more */
    PATTERN_PLUS,      /* x+    one or more */
    PATTERN_OPTIONAL   /* x?    zero or one */
} PatternKind;

/* One node of a pattern's tree. A letter and "." have no children. The
 * repeating kinds keep what they repeat in `left`. Unused fields are 0 or
 * NULL. */
typedef struct Pattern {
    PatternKind kind;
    char letter;            /* PATTERN_LETTER */
    struct Pattern *left;
    struct Pattern *right;  /* PATTERN_SEQUENCE, PATTERN_CHOICE */
} Pattern;

/*
 * Turns the text between the slashes of /PATTERN/ into a tree. Returns NULL
 * if the pattern is not valid or memory runs out, after storing the reason
 * in `message`. The caller must call pattern_free on the tree.
 */
Pattern *pattern_parse(const char *text, char message[PATTERN_MESSAGE_SIZE]);

/* Frees the whole tree. Accepts NULL. */
void pattern_free(Pattern *pattern);

#endif
