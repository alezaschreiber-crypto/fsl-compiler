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

/* Reports that something expected is missing. If the next token is on a later
 * line, the mistake is at the end of the line just read, so blame that line.
 * Otherwise blame the current token. Before anything has been consumed,
 * `previous` is only a placeholder (TOKEN_EOF), so it is never blamed. */
static void error_missing(Parser *parser, const char *message) {
    if (parser->previous.type != TOKEN_EOF &&
        parser->current.line > parser->previous.line) {
        parser_error_at_previous(parser, message);
    } else {
        parser_error_at_current(parser, message);
    }
}

/* The scanner's error token points at its message text. Records that text
 * as a parser error at the token's line. */
static void record_scanner_error(Parser *parser) {
    char message[PARSER_MESSAGE_SIZE];
    snprintf(message, sizeof(message), "%.*s",
             parser->current.length, parser->current.start);
    parser_error_at_current(parser, message);
}

void parser_advance(Parser *parser) { //loop until it gets one good token
    parser->previous = parser->current;

    for (;;) {
        parser->current = scanner_next(&parser->scanner);
        if (parser->current.type != TOKEN_ERROR) {
            break;
        }
        record_scanner_error(parser);
    }
}
void parser_init(Parser *parser, const char *source) {
    scanner_init(&parser->scanner, source);
    parser->had_error = false;
    parser->panic_mode = false;
    parser->error_line = 0;
    parser->error_message[0] = '\0';
    parser->expression_parts = 0;
    parser->nesting = 0;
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
    error_missing(parser, message);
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
            error_missing(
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
/*-Expressions--------------------------------------------------*/
typedef enum {
    PREC_NONE,
    PREC_OR,
    PREC_AND,
    PREC_EQUALITY,
    PREC_COMPARISON,
    PREC_TERM,
    PREC_UNARY
} Precedence;

/* Returns the binary operator for `type` and sets *prec to its
 * precedence, or returns false if `type` is not a binary operator. */
static bool binary_operator(TokenType type, Operator *op, Precedence *prec) {
    switch (type) {
        case TOKEN_OR_OR:         *op = OP_OR;  *prec = PREC_OR;         return true;
        case TOKEN_AND_AND:       *op = OP_AND; *prec = PREC_AND;        return true;
        case TOKEN_EQUAL_EQUAL:   *op = OP_EQ;  *prec = PREC_EQUALITY;   return true;
        case TOKEN_BANG_EQUAL:    *op = OP_NE;  *prec = PREC_EQUALITY;   return true;
        case TOKEN_LESS:          *op = OP_LT;  *prec = PREC_COMPARISON; return true;
        case TOKEN_LESS_EQUAL:    *op = OP_LE;  *prec = PREC_COMPARISON; return true;
        case TOKEN_GREATER:       *op = OP_GT;  *prec = PREC_COMPARISON; return true;
        case TOKEN_GREATER_EQUAL: *op = OP_GE;  *prec = PREC_COMPARISON; return true;
        case TOKEN_PLUS:          *op = OP_ADD; *prec = PREC_TERM;       return true;
        case TOKEN_MINUS:         *op = OP_SUB; *prec = PREC_TERM;       return true;
        default: return false;
    }
}

static Expr *parse_precedence(Parser *parser, Precedence min_prec);

/* Number, true/false, register name, or ( expression ). */
static Expr *parse_primary(Parser *parser) {
    if (parser_match(parser, TOKEN_NUMBER)) {
        int line = parser->previous.line;
        int value = 0;
        for (int i = 0; i < parser->previous.length; i++) {
            value = value * 10 + (parser->previous.start[i] - '0'); //converting to int
            if (value > MAX_NUMBER_LITERAL) {
                parser_error_at_previous(parser, "Number is too large.");
                return NULL;
            }
        }
        Expr *expr = expr_number(value, line);
        if (expr == NULL) parser_error_at_previous(parser, "Out of memory.");
        return expr;
    }
    if (parser_match(parser, TOKEN_TRUE) || parser_match(parser, TOKEN_FALSE)) {
        bool value = parser->previous.type == TOKEN_TRUE;
        Expr *expr = expr_bool(value, parser->previous.line);
        if (expr == NULL) parser_error_at_previous(parser, "Out of memory.");
        return expr;
    }
    if (parser_match(parser, TOKEN_IDENTIFIER)) {
        Expr *expr = expr_register(parser->previous.start,
                                   parser->previous.length,
                                   parser->previous.line);
        if (expr == NULL) parser_error_at_previous(parser, "Out of memory.");
        return expr;
    }
    if (parser_match(parser, TOKEN_LEFT_PAREN)) {
        Expr *inner = parse_precedence(parser, PREC_OR);
        if (inner == NULL) {
            return NULL;
        }
        if (!parser_consume(parser, TOKEN_RIGHT_PAREN,
                            "Expect ')' after expression.")) {
            expr_free(inner);
            return NULL;
        }
        return inner;
    }
    error_missing(parser, "Expect an expression.");
    return NULL;
}

/* Prefix operators: ! and unary -. They bind tighter than any binary one.
 * Every operand, parenthesis and prefix operator comes through here, so this
 * is where the size of an expression is limited. */
static Expr *parse_unary(Parser *parser) {
    if (parser->expression_parts == MAX_EXPRESSION_PARTS) {
        parser_error_at_current(parser, "Expression is too long.");
        return NULL;
    }
    parser->expression_parts++;

    if (parser_match(parser, TOKEN_BANG) || parser_match(parser, TOKEN_MINUS)) {
        Operator op = parser->previous.type == TOKEN_BANG ? OP_NOT : OP_NEG;
        int line = parser->previous.line;
        Expr *operand = parse_unary(parser);
        if (operand == NULL) {
            return NULL;
        }
        Expr *expr = expr_unary(op, operand, line);
        if (expr == NULL) parser_error_at_previous(parser, "Out of memory.");
        return expr;
    }
    return parse_primary(parser); //after parsing !! or -, return to primary
}

/* Parses an expression whose binary operators all have precedence of at
 * least `min_prec`. */
static Expr *parse_precedence(Parser *parser, Precedence min_prec) { //Pratt algorithm
    Expr *left = parse_unary(parser);
    if (left == NULL) {
        return NULL;
    }

    for (;;) {
        Operator op;
        Precedence prec;
        if (!binary_operator(parser->current.type, &op, &prec) ||
            prec < min_prec) {
            break;
        }
        parser_advance(parser);  /* the operator */
        int line = parser->previous.line;

        /* +1 makes operators left-associative: the right side may only
         * contain operators that bind tighter. */
        Expr *right = parse_precedence(parser, (Precedence)(prec + 1));
        if (right == NULL) {
            expr_free(left);
            return NULL;
        }
        left = expr_binary(op, left, right, line);
        if (left == NULL) {
            parser_error_at_previous(parser, "Out of memory.");
            return NULL;
        }
    }
    return left;
}

Expr *parser_parse_expression(Parser *parser) {
    parser->expression_parts = 0;
    return parse_precedence(parser, PREC_OR);
}
/* Counts one more `if` or `repeat` inside the others. The caller must lower
 * `nesting` again afterwards. Reports an error and returns false if that is
 * too deep. */
static bool enter_nesting(Parser *parser) {
    if (parser->nesting == MAX_NESTING) {
        parser_error_at_previous(parser, "Blocks are nested too deeply.");
        return false;
    }
    parser->nesting++;
    return true;
}

/* ---- statements --------------------------- */

static Stmt *parse_statement(Parser *parser);

/* True if the current token may legally follow a finished statement:
 * a ';', the end of the block or file, or anything on a later line. */
static bool statement_has_ended(const Parser *parser) { //returns true if token is ; } EOF or on a later line
    return parser_check(parser, TOKEN_SEMICOLON) ||
           parser_check(parser, TOKEN_RIGHT_BRACE) ||
           parser_check(parser, TOKEN_EOF) ||
           parser->current.line > parser->previous.line;
}

/* NAME = expression   (the NAME token has just been consumed) */
static Stmt *parse_assignment(Parser *parser) { //
    Token name = parser->previous; //save name

    if (!parser_consume(parser, TOKEN_EQUAL, //requires an =
                        "Expect '=' after the register name.")) {
        return NULL;
    }
    Expr *value = parser_parse_expression(parser); //parse right hand side
    if (value == NULL) {
        return NULL;
    }
    Stmt *stmt = stmt_assign(name.start, name.length, value, name.line); //build node
    if (stmt == NULL) {
        parser_error_at_previous(parser, "Out of memory.");
    }
    return stmt;
}

/* if condition block [else block]   (`if` has just been consumed) */
static Stmt *parse_if(Parser *parser) { //called after consuming "if"
    int line = parser->previous.line;

    Expr *condition = parser_parse_expression(parser); //condition expression
    if (condition == NULL) {
        return NULL;
    }

    Stmt *then_branch = NULL; //then
    if (!parser_parse_block(parser, &then_branch)) {
        expr_free(condition);
        return NULL;
    }

    Stmt *else_branch = NULL; //else
    if (parser_match(parser, TOKEN_ELSE)) {
        if (!parser_parse_block(parser, &else_branch)) {
            expr_free(condition);
            stmt_free(then_branch);
            return NULL;
        }
    }

    /* stmt_if takes ownership of all three, even if it fails. */
    Stmt *stmt = stmt_if(condition, then_branch, else_branch, line);
    if (stmt == NULL) {
        parser_error_at_previous(parser, "Out of memory.");
    }
    return stmt;
}

static Stmt *parse_statement(Parser *parser) {
    if (parser_match(parser, TOKEN_IF)) { //if
        if (!enter_nesting(parser)) {
            return NULL;
        }
        Stmt *stmt = parse_if(parser);
        parser->nesting--;
        return stmt;
    }
    if (parser_match(parser, TOKEN_IDENTIFIER)) { //identifier- starts assignment
        return parse_assignment(parser);
    }
    parser_error_at_current(parser, //those are the only 2 valid statements
                            "Expect a statement (an assignment or 'if').");
    return NULL;
}

bool parser_parse_block(Parser *parser, Stmt **out) {
    *out = NULL; //holds result
    if (!parser_consume(parser, TOKEN_LEFT_BRACE,
                        "Expect '{' to start a block.")) {
        return false;
    }

    Stmt *head = NULL;
    Stmt *last = NULL;
    while (!parser_check(parser, TOKEN_RIGHT_BRACE) && //read statements until } or EOF
           !parser_check(parser, TOKEN_EOF)) {
        if (parser_match(parser, TOKEN_SEMICOLON)) {
            continue;  /* extra or leading semicolons are harmless */
        }
        Stmt *stmt = parse_statement(parser);
        if (stmt == NULL) {
            stmt_free(head);
            return false;
        }
        if (last == NULL) {
            head = stmt;
        } else {
            last->next = stmt;
        }
        last = stmt;

        if (!statement_has_ended(parser)) {
            parser_error_at_current(
                parser, "Expect ';' or a new line between statements.");
            stmt_free(head);
            return false;
        }
    }

    if (!parser_consume(parser, TOKEN_RIGHT_BRACE,
                        "Expect '}' to end the block.")) {
        stmt_free(head);
        return false;
    }
    *out = head;
    return true;
}
/* ---- handlers ---- */

/* Appends `handler` to the end of the program's handler list, so handlers
 * stay in source order. */
static void append_handler(Program *program, Handler *handler) {
    if (program->handlers == NULL) {
        program->handlers = handler;
        return;
    }
    Handler *last = program->handlers;
    while (last->next != NULL) {
        last = last->next;
    }
    last->next = handler;
}

/* on LETTER { statements }  -----------------------------------
 (the `on` keyword has already been consumed)
 *
 * The letter is kept as text, whatever it is, so that Phase 3 can report
 * "not a lowercase letter" with a line number. Only an identifier or a
 * number is accepted here; anything else is a syntax error. */
static void parse_handler(Parser *parser, Program *program) {
    int line = parser->previous.line;  /* line of the `on` keyword */

    if (!parser_check(parser, TOKEN_IDENTIFIER) && //accepts identifier or number
        !parser_check(parser, TOKEN_NUMBER)) {
        parser_error_at_previous(parser, "Expect an input letter after 'on'.");
        return;
    }
    parser_advance(parser);
    Token letter = parser->previous;

    Stmt *body = NULL;
    if (!parser_parse_block(parser, &body)) {
        return;
    }

    /* handler_new takes ownership of `body`, even if it fails. */
    Handler *handler = handler_new(letter.start, letter.length, body, line); //create handler for this letter
    if (handler == NULL) {
        parser_error_at_previous(parser, "Out of memory.");
        return;
    }
    append_handler(program, handler);
}

/* Run ------------------------------------------------- */
static RunItem *parse_run_items(Parser *parser, bool inside_repeat);

static void append_run_item(RunItem **head, RunItem **last, RunItem *item) {
    if (*head == NULL) {
        *head = item;
    } else {
        (*last)->next = item;
    }
    *last = item;
}

static RunItem *parse_run_item(Parser *parser) {
    if (parser_check(parser, TOKEN_STRING)) {
        Token token = parser->current;
        parser_advance(parser);
        RunItem *item = run_string(token.start + 1, token.length - 2,
                                   token.line);
        if (item == NULL) {
            parser_error_at_previous(parser, "Out of memory.");
        }
        return item;
    }

    if (!parser_match(parser, TOKEN_REPEAT)) {
        parser_error_at_current(
            parser, "Expect a quoted string or 'repeat' in the run line.");
        return NULL;
    }

    int line = parser->previous.line;
    int count;
    if (!parse_number(parser, "Expect a number after 'repeat'.", &count)) {
        return NULL;
    }
    if (!parser_consume(parser, TOKEN_LEFT_BRACE,
                        "Expect '{' after the repeat count.")) {
        return NULL;
    }

    if (!enter_nesting(parser)) {
        return NULL;
    }
    RunItem *body = parse_run_items(parser, true);
    parser->nesting--;
    if (parser->had_error) {
        run_free(body);
        return NULL;
    }
    if (body == NULL) {
            parser_error_at_previous(
                parser, "Expect one or more items inside 'repeat { }'.");
            return NULL;
    }
    if (!parser_consume(parser, TOKEN_RIGHT_BRACE,
                        "Expect '}' after repeat items.")) {
        run_free(body);
        return NULL;
    }

    /* run_repeat takes ownership of body, including on allocation failure. */
    RunItem *item = run_repeat(count, body, line);
    if (item == NULL) {
        parser_error_at_previous(parser, "Out of memory.");
    }
    return item;
}

static RunItem *parse_run_items(Parser *parser, bool inside_repeat) {
    RunItem *head = NULL;
    RunItem *last = NULL;

    while (!parser_check(parser, TOKEN_EOF) &&
           !(inside_repeat && parser_check(parser, TOKEN_RIGHT_BRACE))) {
        bool starts_item = parser_check(parser, TOKEN_STRING) ||
                           parser_check(parser, TOKEN_REPEAT);
        if (!starts_item) {
            if (inside_repeat) {
                parser_error_at_current(
                    parser, "Expect a string, 'repeat', or '}' in repeat body.");
                run_free(head);
                return NULL;
            }
            break;
        }

        RunItem *item = parse_run_item(parser);
        if (item == NULL) {
            run_free(head);
            return NULL;
        }
        append_run_item(&head, &last, item);
    }

    if (inside_repeat && parser_check(parser, TOKEN_EOF)) {
        error_missing(parser, "Expect '}' after repeat items.");
        run_free(head);
        return NULL;
    }
    return head;
}

/* The run keyword has already been consumed. */
static void parse_run(Parser *parser, Program *program) {
    int line = parser->previous.line;
    if (program->has_run) {
        parser_error_at_previous(parser, "Only one 'run' line is allowed.");
        return;
    }

    RunItem *items = parse_run_items(parser, false);
    if (parser->had_error) {
        run_free(items);
        return;
    }
    if (items == NULL) {
        parser_error_at_previous(parser, "Expect one or more items after 'run'.");
        return;
    }

    program->run = items;
    program->has_run = true;
    program->run_line = line;
}
/* ---- match declarations ---- */

/*
 * Like parser_advance, but reads the next token as a /PATTERN/. Used right
 * after `match`, when `current` is the register name: the normal scanner
 * cannot read a pattern. Afterwards `previous` is the name and `current`
 * is the pattern token. Returns false after recording an error; the parser
 * is then in error state and the caller must stop parsing.
 */
static bool advance_to_pattern(Parser *parser) {
    parser->previous = parser->current;
    parser->current = scanner_pattern(&parser->scanner);
    if (parser->current.type == TOKEN_ERROR) {
        if (*parser->scanner.start == '/') {
            record_scanner_error(parser);  /* it has no closing slash */
        } else {
            error_missing(parser, "Expect '/' to start a pattern.");
        }
        return false;
    }
    return true;
}

/* match NAME /PATTERN/   (the `match` keyword has already been consumed) */
static void parse_match_declaration(Parser *parser, Program *program) { 
    int line = parser->previous.line;  /* line of the `match` keyword */

    if (!parser_check(parser, TOKEN_IDENTIFIER)) { //current should be the register name
        parser_error_at_previous(parser, "Expect register name after 'match'.");
        return;
    }
    if (!advance_to_pattern(parser)) { //previous holds the name
        return;
    }
    Token name = parser->previous;
    Token pattern = parser->current;  /* includes both slashes */
    parser_advance(parser);           /* resume normal scanning */

    /* The AST keeps only the text between the slashes. */
    Decl *decl = decl_match(name.start, name.length, //build the node
                            pattern.start + 1, pattern.length - 2, line);
    if (decl == NULL) {
        parser_error_at_previous(parser, "Out of memory.");
        return;
    }
    append_decl(program, decl);
}

/* ---- assertions ---- */

/* Appends `assertion` to the end of the program's assertion list, so
 * assertions stay in source order. */
static void append_assertion(Program *program, Assertion *assertion) {
    if (program->asserts == NULL) {
        program->asserts = assertion;
        return;
    }
    Assertion *last = program->asserts;
    while (last->next != NULL) {
        last = last->next;
    }
    last->next = assertion;
}

/* assert final EXPRESSION   (the `assert` keyword has been consumed) */
static void parse_assert(Parser *parser, Program *program) {
    int line = parser->previous.line;  /* line of the `assert` keyword */

    if (!parser_consume(parser, TOKEN_FINAL, "Expect 'final' after 'assert'.")) {
        return;
    }
    Expr *expr = parser_parse_expression(parser);
    if (expr == NULL) {
        return;
    }
    /* assertion_new takes ownership of `expr`, even if it fails. */
    Assertion *assertion = assertion_new(expr, line);
    if (assertion == NULL) {
        parser_error_at_previous(parser, "Out of memory.");
        return;
    }
    append_assertion(program, assertion);
}

/*
 * Parses one top-level item. Later steps add cases here for `reg`,
 * `match`, `on`, `run` and `assert`. Every case must consume at least
 * one token or report an error, so the caller's loop always ends.
 */
static void parse_top_level_item(Parser *parser, Program *program) {
    if (parser_match(parser, TOKEN_REG)) {
        parse_reg_declaration(parser, program);
    } else if (parser_match(parser, TOKEN_MATCH)) {
        parse_match_declaration(parser, program);
    } else if (parser_match(parser, TOKEN_ON)) {
        parse_handler(parser, program);
    } else if (parser_match(parser, TOKEN_RUN)) {
        parse_run(parser, program);
    } else if (parser_match(parser, TOKEN_ASSERT)) {
        parse_assert(parser, program);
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
