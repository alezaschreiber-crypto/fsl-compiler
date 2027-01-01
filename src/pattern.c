#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pattern.h"

/*
 * The grammar, from the loosest operator to the tightest:
 *
 *   choice   -> sequence ( "|" sequence )*
 *   sequence -> repeated+
 *   repeated -> atom ( "*" | "+" | "?" )*
 *   atom     -> letter | "." | "(" choice ")"
 *
 * There is one function for each rule. Each returns NULL after an error.
 */

/* Where we are in the pattern, and where to put an error message. */
typedef struct {
    const char *current;  /* the next character to read */
    char *message;        /* room for PATTERN_MESSAGE_SIZE characters */
} PatternParser;

/* Creates a node that owns `left` and `right`. If memory runs out, frees
 * them, records the error and returns NULL. */
static Pattern *new_node(PatternParser *parser, PatternKind kind,
                         Pattern *left, Pattern *right) {
    Pattern *node = calloc(1, sizeof(Pattern));
    if (node == NULL) {
        pattern_free(left);
        pattern_free(right);
        snprintf(parser->message, PATTERN_MESSAGE_SIZE, "Out of memory.");
        return NULL;
    }
    node->kind = kind;
    node->left = left;
    node->right = right;
    return node;
}

static Pattern *parse_choice(PatternParser *parser);

/* Explains why the next character cannot start an atom. */
static void report_bad_atom(PatternParser *parser) {
    char c = *parser->current;
    if (c == '\0') {
        snprintf(parser->message, PATTERN_MESSAGE_SIZE,
                 "Expect a letter, '.' or '(' but the pattern ended.");
    } else if (c == '*' || c == '+' || c == '?') {
        snprintf(parser->message, PATTERN_MESSAGE_SIZE,
                 "There is nothing before '%c' to repeat.", c);
    } else {
        snprintf(parser->message, PATTERN_MESSAGE_SIZE,
                 "Expect a letter, '.' or '(' but got '%c'.", c);
    }
}

/* atom -> letter | "." | "(" choice ")" */
static Pattern *parse_atom(PatternParser *parser) {
    char c = *parser->current;

    if (c >= 'a' && c <= 'z') {
        parser->current++;
        Pattern *node = new_node(parser, PATTERN_LETTER, NULL, NULL);
        if (node != NULL) {
            node->letter = c;
        }
        return node;
    }
    if (c == '.') {
        parser->current++;
        return new_node(parser, PATTERN_ANY, NULL, NULL);
    }
    if (c == '(') {
        parser->current++;
        Pattern *inside = parse_choice(parser);
        if (inside == NULL) {
            return NULL;
        }
        if (*parser->current != ')') {
            snprintf(parser->message, PATTERN_MESSAGE_SIZE,
                     "A '(' has no matching ')'.");
            pattern_free(inside);
            return NULL;
        }
        parser->current++;
        return inside;  /* the tree's shape replaces the parentheses */
    }

    report_bad_atom(parser);
    return NULL;
}

/* repeated -> atom ( "*" | "+" | "?" )* */
static Pattern *parse_repeated(PatternParser *parser) {
    Pattern *node = parse_atom(parser);
    while (node != NULL) {
        PatternKind kind;
        switch (*parser->current) {
            case '*': kind = PATTERN_STAR; break;
            case '+': kind = PATTERN_PLUS; break;
            case '?': kind = PATTERN_OPTIONAL; break;
            default:  return node;
        }
        parser->current++;
        node = new_node(parser, kind, node, NULL);
    }
    return NULL;
}

/* True if the next character ends a sequence. */
static bool at_sequence_end(const PatternParser *parser) {
    char c = *parser->current;
    return c == '\0' || c == '|' || c == ')';
}

/* sequence -> repeated+ */
static Pattern *parse_sequence(PatternParser *parser) {
    Pattern *left = parse_repeated(parser);
    while (left != NULL && !at_sequence_end(parser)) {
        Pattern *right = parse_repeated(parser);
        if (right == NULL) {
            pattern_free(left);
            return NULL;
        }
        left = new_node(parser, PATTERN_SEQUENCE, left, right);
    }
    return left;
}

/* choice -> sequence ( "|" sequence )* */
static Pattern *parse_choice(PatternParser *parser) {
    Pattern *left = parse_sequence(parser);
    while (left != NULL && *parser->current == '|') {
        parser->current++;
        Pattern *right = parse_sequence(parser);
        if (right == NULL) {
            pattern_free(left);
            return NULL;
        }
        left = new_node(parser, PATTERN_CHOICE, left, right);
    }
    return left;
}

Pattern *pattern_parse(const char *text, char message[PATTERN_MESSAGE_SIZE]) {
    if (strlen(text) > MAX_PATTERN_LENGTH) {
        snprintf(message, PATTERN_MESSAGE_SIZE,
                 "The pattern is longer than %d characters.",
                 MAX_PATTERN_LENGTH);
        return NULL;
    }

    PatternParser parser = {text, message};
    Pattern *pattern = parse_choice(&parser);
    if (pattern != NULL && *parser.current != '\0') {
        /* parse_choice only stops early at a ')' that it did not open. */
        snprintf(message, PATTERN_MESSAGE_SIZE, "A ')' has no matching '('.");
        pattern_free(pattern);
        return NULL;
    }
    return pattern;
}

void pattern_free(Pattern *pattern) {
    if (pattern == NULL) {
        return;
    }
    pattern_free(pattern->left);
    pattern_free(pattern->right);
    free(pattern);
}
