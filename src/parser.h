#ifndef PARSER_H
#define PARSER_H

#include <stdio.h>
#include "scanner.h"

typedef struct {
    Scanner scanner;
    Token current;
    Token previous;
    int had_error;
    int error_line;
    const char *error_message;
} Parser;

void parser_init(Parser *parser, const char *source);
void parser_advance(Parser *parser);
int parser_check(const Parser *parser, TokenType type);
int parser_match(Parser *parser, TokenType type);
int parser_consume(Parser *parser, TokenType type, const char *message);
void parser_error_at_current(Parser *parser, const char *message);
void parser_error_at_previous(Parser *parser, const char *message);
void parser_print_error(const Parser *parser, FILE *out);

#endif
