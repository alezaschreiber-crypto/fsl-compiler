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
    if (!parser_check(parser, TOKEN_IDENTIFIER)) { //check if next token is an identifier
        parser_error_at_previous(parser, "Expect machine name after 'machine'.");
        return false;
    }
    parser_advance(parser); //now we know current is the identifier, move past it

    program->machine_name = //copy name into the tree
        copy_text(parser->previous.start, parser->previous.length);
    if (program->machine_name == NULL) { //copy_text returns null if program fails
        parser_error_at_previous(parser, "Out of memory.");
        return false;
    }
    program->machine_line = parser->previous.line; //store machine line
    return true;
}

/*reg----------------------*/
/* Largest number literal the parser accepts. Keeps arithmetic far from
 * int overflow; real register ranges are tiny anyway (max 100 transitions). */
#define MAX_NUMBER_LITERAL 1000000

/* Appends `decl` to the end of the program's declaration list, so
 * declarations stay in source order. */
static void append_decl(Program *program, Decl *decl) { //called once whole declaration has been parsed
    if (program->decls == NULL) {
        program->decls = decl;
        return;
    }
    Decl *last = program->decls;
    while (last->next != NULL) {
        last = last->next;
    }
    last->next = decl;
}

/* Consumes a NUMBER token and stores its value in *value. If the next
 * token isn't a number, reports `message`. Returns false on error. */
static bool parse_number(Parser *parser, const char *message, int *value) { 
    if (!parser_consume(parser, TOKEN_NUMBER, message)) {
        return false;
    }
    long result = 0;
    for (int i = 0; i < parser->previous.length; i++) { //convert digits into an int
        result = result * 10 + (parser->previous.start[i] - '0');
        if (result > MAX_NUMBER_LITERAL) {
            parser_error_at_previous(parser, "Number is too large.");
            return false;
        }
    }
    *value = (int)result;
    return true;
}

/* reg NAME : bool = true|false      or      reg NAME : LOW..HIGH = INITIAL
 * The `reg` keyword has already been consumed. */
static void parse_reg_declaration(Parser *parser, Program *program) { //called when parser_match(TOKEN_REG) is true
    int line = parser->previous.line;  /* line of the `reg` keyword */

    if (!parser_consume(parser, TOKEN_IDENTIFIER, //register name
                        "Expect register name after 'reg'.")) {
        return;
    }
    Token name = parser->previous;

    if (!parser_consume(parser, TOKEN_COLON, //:
                        "Expect ':' after the register name.")) {
        return;
    }

    Decl *decl = NULL;
    if (parser_match(parser, TOKEN_BOOL)) { //if token after : is a bool, take a bool path
        if (!parser_consume(parser, TOKEN_EQUAL,
                            "Expect '=' and an initial value after 'bool'.")) {
            return;
        }
        if (parser_match(parser, TOKEN_TRUE)) {
            decl = decl_bool_reg(name.start, name.length, true, line);
        } else if (parser_match(parser, TOKEN_FALSE)) {
            decl = decl_bool_reg(name.start, name.length, false, line);
        } else {
            parser_error_at_current(
                parser, "Expect 'true' or 'false' as the initial value.");
            return;
        }
    } else { //if number, take range path
        int low, high, initial;
        if (!parse_number(parser,
                          "Expect 'bool' or a range LOW..HIGH after ':'.",
                          &low)) {
            return;
        }
        if (!parser_consume(parser, TOKEN_DOT_DOT,
                            "Expect '..' between the range bounds.")) {
            return;
        }
        if (!parse_number(parser, "Expect the upper bound after '..'.",
                          &high)) {
            return;
        }
        if (!parser_consume(parser, TOKEN_EQUAL,
                            "Expect '=' and an initial value after the range.")) {
            return;
        }
        if (!parse_number(parser,
                          "Expect a number as the initial value.", &initial)) {
            return;
        }
        decl = decl_number_reg(name.start, name.length,
                               low, high, initial, line); //build the declaration
    }

    if (decl == NULL) {
        parser_error_at_previous(parser, "Out of memory.");
        return;
    }
    append_decl(program, decl); //append it 
}

/*
 * Parses one top-level item. Later steps add cases here for `reg`,
 * `match`, `on`, `run` and `assert`. Every case must consume at least
 * one token or report an error, so the caller's loop always ends.
 */
static void parse_top_level_item(Parser *parser, Program *program) {

    if (parser_match(parser, TOKEN_REG)) {
        parse_reg_declaration(parser, program);
    } else if (parser_check(parser, TOKEN_MACHINE)) {
        parser_error_at_current(
            parser, "Only one 'machine' line is allowed, and it must be first.");
    } else {
        parser_error_at_current(
            parser, "Expect a declaration, handler, 'run' or 'assert'.");
    }
}

bool parser_parse_program(Parser *parser, Program *program) { //entry point
    program_init(program); //initialize the program

    if (parse_machine_header(parser, program)) {
        while (!parser_check(parser, TOKEN_EOF) && !parser->had_error) { //header must parse first
            parse_top_level_item(parser, program); //then the rest
        }
    }
    return !parser->had_error;
}