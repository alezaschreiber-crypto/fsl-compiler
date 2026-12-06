#include <stdbool.h>
#include <string.h>

#include "scanner.h"

void scanner_init(Scanner *scanner, const char *source) {
    scanner->start = source;
    scanner->current = source;
    scanner->line = 1;
}

static bool is_at_end(const Scanner *scanner) {
    return *scanner->current == '\0';
}

static char peek(const Scanner *scanner) {
    return *scanner->current;
}

static char advance(Scanner *scanner) {
    scanner->current++;
    return scanner->current[-1];
}

/* Consumes the next character only if it equals `expected`. */
static bool match(Scanner *scanner, char expected) {
    if (is_at_end(scanner) || *scanner->current != expected) {
        return false;
    }
    scanner->current++;
    return true;
}

static Token make_token(const Scanner *scanner, TokenType type) {
    Token token;
    token.type = type;
    token.start = scanner->start;
    token.length = (int)(scanner->current - scanner->start);
    token.line = scanner->line;
    return token;
}

/* `message` must be a string literal, since the token only points to it. */
static Token error_token(const Scanner *scanner, const char *message) {
    Token token;
    token.type = TOKEN_ERROR;
    token.start = message;
    token.length = (int)strlen(message);
    token.line = scanner->line;
    return token;
}

/* Skips spaces, tabs, newlines and # comments. */
static void skip_whitespace(Scanner *scanner) {
    for (;;) {
        char c = peek(scanner);
        switch (c) {
            case ' ':
            case '\r':
            case '\t':
                advance(scanner);
                break;
            case '\n':
                scanner->line++;
                advance(scanner);
                break;
            case '#':
                /* Stop before the newline so the line counter sees it. */
                while (peek(scanner) != '\n' && !is_at_end(scanner)) {
                    advance(scanner);
                }
                break;
            default:
                return;
        }
    }
}

Token scanner_next(Scanner *scanner) {
    skip_whitespace(scanner);
    scanner->start = scanner->current;

    if (is_at_end(scanner)) {
        return make_token(scanner, TOKEN_EOF);
    }

    char c = advance(scanner);
    switch (c) {
        case '{': return make_token(scanner, TOKEN_LEFT_BRACE);
        case '}': return make_token(scanner, TOKEN_RIGHT_BRACE);
        case '(': return make_token(scanner, TOKEN_LEFT_PAREN);
        case ')': return make_token(scanner, TOKEN_RIGHT_PAREN);
        case ';': return make_token(scanner, TOKEN_SEMICOLON);
        case ':': return make_token(scanner, TOKEN_COLON);
        case '+': return make_token(scanner, TOKEN_PLUS);
        case '-': return make_token(scanner, TOKEN_MINUS);
        case '.':
            if (match(scanner, '.')) return make_token(scanner, TOKEN_DOT_DOT);
            return error_token(scanner, "Unexpected '.'; did you mean '..'?");
        case '=':
            return make_token(scanner,
                match(scanner, '=') ? TOKEN_EQUAL_EQUAL : TOKEN_EQUAL);
        case '!':
            return make_token(scanner,
                match(scanner, '=') ? TOKEN_BANG_EQUAL : TOKEN_BANG);
        case '<':
            return make_token(scanner,
                match(scanner, '=') ? TOKEN_LESS_EQUAL : TOKEN_LESS);
        case '>':
            return make_token(scanner,
                match(scanner, '=') ? TOKEN_GREATER_EQUAL : TOKEN_GREATER);
        case '&':
            if (match(scanner, '&')) return make_token(scanner, TOKEN_AND_AND);
            return error_token(scanner, "Unexpected '&'; did you mean '&&'?");
        case '|':
            if (match(scanner, '|')) return make_token(scanner, TOKEN_OR_OR);
            return error_token(scanner, "Unexpected '|'; did you mean '||'?");
    }

    return error_token(scanner, "Unexpected character.");
}