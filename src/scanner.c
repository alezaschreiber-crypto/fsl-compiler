#include <stdbool.h>
#include <string.h>

#include "scanner.h"
#include <stddef.h>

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
static bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

static bool is_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

typedef struct {
    const char *text;
    TokenType type;
} Keyword;

static const Keyword keywords[] = {
    {"machine", TOKEN_MACHINE}, {"reg", TOKEN_REG},
    {"bool", TOKEN_BOOL},       {"on", TOKEN_ON},
    {"if", TOKEN_IF},           {"else", TOKEN_ELSE},
    {"run", TOKEN_RUN},         {"repeat", TOKEN_REPEAT},
    {"assert", TOKEN_ASSERT},   {"final", TOKEN_FINAL},
    {"match", TOKEN_MATCH},     {"true", TOKEN_TRUE},
    {"false", TOKEN_FALSE},
};

/* Returns the keyword type for the current lexeme, or TOKEN_IDENTIFIER. */
static TokenType identifier_type(const Scanner *scanner) {
    size_t length = (size_t)(scanner->current - scanner->start);
    for (size_t i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++) {
        if (strlen(keywords[i].text) == length &&
            strncmp(scanner->start, keywords[i].text, length) == 0) {
            return keywords[i].type;
        }
    }
    return TOKEN_IDENTIFIER;
}

static Token identifier(Scanner *scanner) {
    while (is_alpha(peek(scanner)) || is_digit(peek(scanner))) {
        advance(scanner);
    }
    return make_token(scanner, identifier_type(scanner));
}

/* FSL numbers are whole numbers only. */
static Token number(Scanner *scanner) {
    while (is_digit(peek(scanner))) {
        advance(scanner);
    }
    return make_token(scanner, TOKEN_NUMBER);
}

/* The opening quote is already consumed. The token includes both quotes. */
static Token string(Scanner *scanner) {
    while (peek(scanner) != '"' && peek(scanner) != '\n' &&
           !is_at_end(scanner)) {
        advance(scanner);
    }
    if (peek(scanner) != '"') {
        return error_token(scanner, "Unterminated string.");
    }
    advance(scanner); /* the closing quote */
    return make_token(scanner, TOKEN_STRING);
}

Token scanner_next(Scanner *scanner) {
    skip_whitespace(scanner); //skip any whitespace
    scanner->start = scanner->current; //mark where the new token starts

    if (is_at_end(scanner)) {
        return make_token(scanner, TOKEN_EOF);
    }

    char c = advance(scanner); //reads the next character
    if (is_alpha(c)) return identifier(scanner); //if alpha, scans until it hits a non-alpha
    if (is_digit(c)) return number(scanner); //if digit, scan until it hits non-digit
    switch (c) { //a single character symbol becomes a token right away
        case '{': return make_token(scanner, TOKEN_LEFT_BRACE);
        case '}': return make_token(scanner, TOKEN_RIGHT_BRACE);
        case '(': return make_token(scanner, TOKEN_LEFT_PAREN);
        case ')': return make_token(scanner, TOKEN_RIGHT_PAREN);
        case ';': return make_token(scanner, TOKEN_SEMICOLON);
        case ':': return make_token(scanner, TOKEN_COLON);
        case '+': return make_token(scanner, TOKEN_PLUS);
        case '-': return make_token(scanner, TOKEN_MINUS);
        case '.': //moves on only if followed by a second dot
            if (match(scanner, '.')) return make_token(scanner, TOKEN_DOT_DOT);
            return error_token(scanner, "Unexpected '.'; did you mean '..'?");
        case '=': //checks if = or ==
            return make_token(scanner, 
                match(scanner, '=') ? TOKEN_EQUAL_EQUAL : TOKEN_EQUAL);
        case '!': //checks if ! or !=
            return make_token(scanner,
                match(scanner, '=') ? TOKEN_BANG_EQUAL : TOKEN_BANG);
        case '<': //checks if < or <=
            return make_token(scanner,
                match(scanner, '=') ? TOKEN_LESS_EQUAL : TOKEN_LESS);
        case '>': // > or ?=
            return make_token(scanner,
                match(scanner, '=') ? TOKEN_GREATER_EQUAL : TOKEN_GREATER);
        case '&': //only processes if &&
            if (match(scanner, '&')) return make_token(scanner, TOKEN_AND_AND);
            return error_token(scanner, "Unexpected '&'; did you mean '&&'?");
        case '|': //only processes if ||
            if (match(scanner, '|')) return make_token(scanner, TOKEN_OR_OR);
            return error_token(scanner, "Unexpected '|'; did you mean '||'?");
        case '"': return string(scanner); //if string, use string functino to consume entire string
    }

    return error_token(scanner, "Unexpected character.");
}

Token scanner_pattern(Scanner *scanner) {
    skip_whitespace(scanner);
    scanner->start = scanner->current;

    if (peek(scanner) != '/') {
        return error_token(scanner, "Expected '/' to start a pattern.");
    }
    advance(scanner); /* the opening slash */

    /* Inside a pattern, characters like . | * + ? are ordinary text here.
     * They are interpreted later by the regex parser. */
    while (peek(scanner) != '/' && peek(scanner) != '\n' &&
           !is_at_end(scanner)) {
        advance(scanner);
    }
    if (peek(scanner) != '/') {
        return error_token(scanner, "Unterminated pattern; expected closing '/'.");
    }
    advance(scanner); /* the closing slash */
    return make_token(scanner, TOKEN_PATTERN);
}
const char *token_type_name(TokenType type) { // lookup to make the enum readable 
    switch (type) {
        case TOKEN_LEFT_BRACE:    return "LEFT_BRACE";
        case TOKEN_RIGHT_BRACE:   return "RIGHT_BRACE";
        case TOKEN_LEFT_PAREN:    return "LEFT_PAREN";
        case TOKEN_RIGHT_PAREN:   return "RIGHT_PAREN";
        case TOKEN_SEMICOLON:     return "SEMICOLON";
        case TOKEN_COLON:         return "COLON";
        case TOKEN_PLUS:          return "PLUS";
        case TOKEN_MINUS:         return "MINUS";
        case TOKEN_DOT_DOT:       return "DOT_DOT";
        case TOKEN_EQUAL:         return "EQUAL";
        case TOKEN_EQUAL_EQUAL:   return "EQUAL_EQUAL";
        case TOKEN_BANG:          return "BANG";
        case TOKEN_BANG_EQUAL:    return "BANG_EQUAL";
        case TOKEN_LESS:          return "LESS";
        case TOKEN_LESS_EQUAL:    return "LESS_EQUAL";
        case TOKEN_GREATER:       return "GREATER";
        case TOKEN_GREATER_EQUAL: return "GREATER_EQUAL";
        case TOKEN_AND_AND:       return "AND_AND";
        case TOKEN_OR_OR:         return "OR_OR";
        case TOKEN_IDENTIFIER:    return "IDENTIFIER";
        case TOKEN_NUMBER:        return "NUMBER";
        case TOKEN_STRING:        return "STRING";
        case TOKEN_PATTERN:       return "PATTERN";
        case TOKEN_MACHINE:       return "MACHINE";
        case TOKEN_REG:           return "REG";
        case TOKEN_BOOL:          return "BOOL";
        case TOKEN_ON:            return "ON";
        case TOKEN_IF:            return "IF";
        case TOKEN_ELSE:          return "ELSE";
        case TOKEN_RUN:           return "RUN";
        case TOKEN_REPEAT:        return "REPEAT";
        case TOKEN_ASSERT:        return "ASSERT";
        case TOKEN_FINAL:         return "FINAL";
        case TOKEN_MATCH:         return "MATCH";
        case TOKEN_TRUE:          return "TRUE";
        case TOKEN_FALSE:         return "FALSE";
        case TOKEN_ERROR:         return "ERROR";
        case TOKEN_EOF:           return "EOF";
    }
    return "UNKNOWN";
}

int scanner_dump_tokens(const char *source, FILE *out) { //calls scanner and prints each token; counts error tokens
    Scanner scanner;
    scanner_init(&scanner, source);

    int error_count = 0;
    bool after_match = false;     /* previous token was `match` */
    bool expect_pattern = false;  /* next token is a /PATTERN/ */

    for (;;) { //indefinite loop
        Token token = expect_pattern ? scanner_pattern(&scanner) //if expect_pattern is true, use scanner_pattern
                                     : scanner_next(&scanner);

        /* A name right after `match` is followed by a pattern. */
        expect_pattern = (token.type == TOKEN_IDENTIFIER && after_match); //expect a patttern if this token is an identifier and the one before it was match 
        after_match = (token.type == TOKEN_MATCH); //if this token is a match, set after-match true to check if identifer follows

        fprintf(out, "%4d  %-14s '%.*s'\n", token.line, //prints line number, token type, text
                token_type_name(token.type), token.length, token.start);

        if (token.type == TOKEN_ERROR) {
            error_count++;
        }
        if (token.type == TOKEN_EOF) {
            break;
        }
    }
    return error_count;
}