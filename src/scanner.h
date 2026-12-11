#ifndef SCANNER_H
#define SCANNER_H
#include <stdio.h>

typedef enum {
    /* Single-character tokens. */
    TOKEN_LEFT_BRACE, TOKEN_RIGHT_BRACE,
    TOKEN_LEFT_PAREN, TOKEN_RIGHT_PAREN,
    TOKEN_SEMICOLON, TOKEN_COLON,
    TOKEN_PLUS, TOKEN_MINUS,
    /* One or two character tokens. */
    TOKEN_DOT_DOT,
    TOKEN_EQUAL, TOKEN_EQUAL_EQUAL,
    TOKEN_BANG, TOKEN_BANG_EQUAL,
    TOKEN_LESS, TOKEN_LESS_EQUAL,
    TOKEN_GREATER, TOKEN_GREATER_EQUAL,
    TOKEN_AND_AND, TOKEN_OR_OR,

        /* Literals. */
    TOKEN_IDENTIFIER, TOKEN_NUMBER, TOKEN_STRING, TOKEN_PATTERN,
    /* Keywords. */
    TOKEN_MACHINE, TOKEN_REG, TOKEN_BOOL, TOKEN_ON,
    TOKEN_IF, TOKEN_ELSE, TOKEN_RUN, TOKEN_REPEAT,
    TOKEN_ASSERT, TOKEN_FINAL, TOKEN_MATCH,
    TOKEN_TRUE, TOKEN_FALSE,

    TOKEN_ERROR,
    TOKEN_EOF
} TokenType;

typedef struct {
    TokenType type;
    const char *start; /* points into the source text (or an error message) */
    int length;
    int line;
} Token;

typedef struct {
    const char *start;   /* first character of the token being scanned */
    const char *current; /* character about to be examined */
    int line;
} Scanner;

/* Prepares `scanner` to scan `source`, which must outlive the scanner. */
void scanner_init(Scanner *scanner, const char *source);

/* Returns the next token. At the end of input it keeps returning TOKEN_EOF. */
Token scanner_next(Scanner *scanner);

/*
 * Call right after the parser has consumed `match NAME`. Skips whitespace,
 * expects '/', and returns everything up to the closing '/' (both slashes
 * included) as one TOKEN_PATTERN. Returns TOKEN_ERROR if the opening '/'
 * is missing or the closing '/' isn't found on the same line.
 */
Token scanner_pattern(Scanner *scanner);

/* Returns a short readable name for a token type, such as "NUMBER". */
const char *token_type_name(TokenType type);

/*
 * Debugging aid: scans all of `source` and prints one line per token to
 * `out`, in the form  line  TYPE  'lexeme'.  Switches to pattern scanning
 * after `match NAME`, the way the parser will. Returns the number of
 * error tokens found.
 */
int scanner_dump_tokens(const char *source, FILE *out);

#endif