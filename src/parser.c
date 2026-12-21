#include "parser.h"

static void parser_read_next_token(Parser *parser) {
    parser->current = scanner_next(&parser->scanner);
    while (parser->current.type == TOKEN_ERROR) {
        parser_error_at_current(parser, parser->current.start);
        parser->current = scanner_next(&parser->scanner);
    }
}

void parser_init(Parser *parser, const char *source) {
    scanner_init(&parser->scanner, source);
    parser->current = (Token){TOKEN_EOF, "", 0, 1};
    parser->previous = parser->current;
    parser->had_error = 0;
    parser->error_line = 0;
    parser->error_message = NULL;
    parser_read_next_token(parser);
}

void parser_advance(Parser *parser) {
    parser->previous = parser->current;
    parser_read_next_token(parser);
}

int parser_check(const Parser *parser, TokenType type) {
    return parser->current.type == type;
}

int parser_match(Parser *parser, TokenType type) {
    if (!parser_check(parser, type)) return 0;
    parser_advance(parser);
    return 1;
}

int parser_consume(Parser *parser, TokenType type, const char *message) {
    if (parser_check(parser, type)) {
        parser_advance(parser);
        return 1;
    }
    parser_error_at_current(parser, message);
    return 0;
}

void parser_error_at_current(Parser *parser, const char *message) {
    if (parser->had_error) return;
    parser->had_error = 1;
    parser->error_line = parser->current.line;
    parser->error_message = message;
}

void parser_error_at_previous(Parser *parser, const char *message) {
    if (parser->had_error) return;
    parser->had_error = 1;
    parser->error_line = parser->previous.line;
    parser->error_message = message;
}

void parser_print_error(const Parser *parser, FILE *out) {
    if (parser->had_error)
        fprintf(out, "line %d: %s\n", parser->error_line, parser->error_message);
}
