#include <stdio.h>
#include <string.h>

#include "parser.h"

/* Records an error at `line`. Keeps only the first one. */
static void record_error(Parser *parser, int line, const char *message) {
    parser->had_error = true;
    if (parser->panic_mode) {
        return;
    }
    parser->panic_mode = true;
    parser->error_line = line;
    snprintf(parser->error_message, PARSER_MESSAGE_SIZE, "%s", message);
}

void parser_error_at_current(Parser *parser, const char *message) {
    record_error(parser, parser->current.line, message);
}

void parser_error_at_previous(Parser *parser, const char *message) {
    record_error(parser, parser->previous.line, message);
}

void parser_advance(Parser *parser) { //loops until it gets one good token, because must return current as a valid token
    parser->previous = parser->current;

    for (;;) {
        parser->current = scanner_next(&parser->scanner);
        if (parser->current.type != TOKEN_ERROR) {
            break;
        }
        /* The scanner's error token points at its message text. */
        char message[PARSER_MESSAGE_SIZE];
        snprintf(message, sizeof(message), "%.*s",
                 parser->current.length, parser->current.start);
        parser_error_at_current(parser, message);
    }
}

void parser_init(Parser *parser, const char *source) {
    scanner_init(&parser->scanner, source);
    parser->had_error = false;
    parser->panic_mode = false;
    parser->error_line = 0;
    parser->error_message[0] = '\0';
    /* Give `previous` a harmless value before the first advance. */
    parser->previous.type = TOKEN_EOF;
    parser->previous.start = source;
    parser->previous.length = 0;
    parser->previous.line = 1;
    parser->current = parser->previous;
    parser_advance(parser);
}

bool parser_check(const Parser *parser, TokenType type) {
    return parser->current.type == type;
}

bool parser_match(Parser *parser, TokenType type) {
    if (!parser_check(parser, type)) {
        return false;
    }
    parser_advance(parser);
    return true;
}

bool parser_consume(Parser *parser, TokenType type, const char *message) {
    if (parser_check(parser, type)) {
        parser_advance(parser);
        return true;
    }
    parser_error_at_current(parser, message);
    return false;
}

void parser_print_error(const Parser *parser, FILE *out) {
    if (!parser->had_error) {
        return;
    }
    fprintf(out, "line %d: %s\n", parser->error_line, parser->error_message);
}
/* machine NAME */
static bool parse_machine_header(Parser *parser, Program *program) {
    if (!parser_consume(parser, TOKEN_MACHINE,
                        "Program must start with 'machine NAME'.")) {
        return false;
    }
    /* If the name is missing, blame the line of `machine`, not whatever
     * token happens to come next. */
    if (!parser_check(parser, TOKEN_IDENTIFIER)) {
        parser_error_at_previous(parser, "Expect machine name after 'machine'.");
        return false;
    }
    parser_advance(parser);

    program->machine_name =
        copy_text(parser->previous.start, parser->previous.length);
    if (program->machine_name == NULL) {
        parser_error_at_previous(parser, "Out of memory.");
        return false;
    }
    program->machine_line = parser->previous.line;
    return true;
}

/*
 * Parses one top-level item. Later steps add cases here for `reg`,
 * `match`, `on`, `run` and `assert`. Every case must consume at least
 * one token or report an error, so the caller's loop always ends.
 */
static void parse_top_level_item(Parser *parser, Program *program) {
    (void)program; /* unused until later steps */

    if (parser_check(parser, TOKEN_MACHINE)) {
        parser_error_at_current(
            parser, "Only one 'machine' line is allowed, and it must be first.");
        return;
    }
    parser_error_at_current(
        parser, "Expect a declaration, handler, 'run' or 'assert'.");
}

bool parser_parse_program(Parser *parser, Program *program) {
    program_init(program);

    if (parse_machine_header(parser, program)) {
        while (!parser_check(parser, TOKEN_EOF) && !parser->had_error) {
            parse_top_level_item(parser, program);
        }
    }
    return !parser->had_error;
}