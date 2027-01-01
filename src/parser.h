#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>
#include <stdio.h>

#include "ast.h"
#include "scanner.h"

/* Longest error message the parser will store, including the '\0'. */
#define PARSER_MESSAGE_SIZE 200

/* Limits that keep recursion from using up the stack. Both are far more than
 * a real program needs. */
#define MAX_EXPRESSION_PARTS 1000  /* operands, '(', '!' and unary '-' */
#define MAX_NESTING 1000           /* `if` or `repeat` inside each other */

typedef struct {
    Scanner scanner;
    Token current;   /* the token being looked at (one token of lookahead) */
    Token previous;  /* the token most recently consumed */
    bool had_error;
    bool panic_mode; /* true after an error, until the parser resynchronizes */
    int error_line;  /* line of the first error, 0 if none */
    char error_message[PARSER_MESSAGE_SIZE]; /* text of the first error */
    int expression_parts; /* parts read so far in the current expression */
    int nesting;          /* how many `if`s or `repeat`s we are inside */
} Parser;

/* Prepares `parser` to parse `source`, which must outlive the parser,
 * and reads the first token. */
void parser_init(Parser *parser, const char *source);

/* Moves to the next token. Scanner error tokens are reported as errors
 * and skipped, so `current` is never a TOKEN_ERROR afterwards. */
void parser_advance(Parser *parser);

/* True if the current token has the given type. Consumes nothing. */
bool parser_check(const Parser *parser, TokenType type);

/* If the current token has the given type, consumes it and returns true.
 * Otherwise returns false and consumes nothing. */
bool parser_match(Parser *parser, TokenType type);

/* Consumes a token of the given type, or reports `message` as an error.
 * The error is on the current token's line, or on the previous token's line
 * if the current token is on a later one. Returns true on success. */
bool parser_consume(Parser *parser, TokenType type, const char *message);

/* Records an error at the line of the current / previous token.
 * Only the first error is kept; later ones are ignored while in panic mode.
 * Both always set had_error. */
void parser_error_at_current(Parser *parser, const char *message);
void parser_error_at_previous(Parser *parser, const char *message);

/* Writes "line N: message" for the first error to `out`.
 * Does nothing if there was no error. */
void parser_print_error(const Parser *parser, FILE *out);
/*
 * Parses a whole FSL program into `program` (which this function
 * initializes). Returns true if there were no errors. On failure
 * `program` may be partly filled; the caller should still call
 * program_free on it. The first error is available through
 * parser_print_error.
 */
bool parser_parse_program(Parser *parser, Program *program);

/* Parses one expression starting at the current token. Returns the tree,
 * or NULL after recording an error. The caller owns the result and must
 * call expr_free on it. */
Expr *parser_parse_expression(Parser *parser);
/*
 * Parses a block: '{', zero or more statements, '}'. On success returns true
 * and stores the first statement in *out (NULL for an empty block); the
 * caller owns the list and must call stmt_free. On error returns false,
 * sets *out to NULL, and frees anything already built.
 */
bool parser_parse_block(Parser *parser, Stmt **out);
#endif