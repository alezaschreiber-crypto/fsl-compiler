#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scanner.h"
#include "file_util.h"
#include "alphabet.h"
#include "assertion.h"
#include "ast.h"
#include "ast_print.h"
#include "evaluate.h"
#include "execute.h"
#include "machine.h"
#include "matcher.h"
#include "nfa.h"
#include "output.h"
#include "parser.h"
#include "pattern.h"
#include "run_line.h"
#include "semantic.h"
#include "state.h"
#include "symbol_table.h"

static int checks_run = 0;
static int checks_failed = 0;

/* Records a pass or fail, and prints the failing line number. */
#define CHECK(condition)                                         \
    do {                                                         \
        checks_run++;                                            \
        if (!(condition)) {                                      \
            checks_failed++;                                     \
            printf("  FAIL (line %d): %s\n", __LINE__, #condition); \
        }                                                        \
    } while (0)

#define RUN_TEST(test_function)                                  \
    do {                                                         \
        printf("running %s\n", #test_function);                  \
        test_function();                                         \
    } while (0)

#define TEMP_PATH "test_tmp.txt"

/* Writes `text` to a temporary file so tests have something to read. */
static void write_temp_file(const char *text) {
    FILE *file = fopen(TEMP_PATH, "wb");
    if (file != NULL) {
        fputs(text, file);
        fclose(file);
    }
}

static void test_read_file_returns_file_contents(void) {
    write_temp_file("machine turnstile\n");
    int error_code = 0;

    char *text = read_file(TEMP_PATH, &error_code);

    CHECK(text != NULL);
    if (text != NULL) {
        CHECK(strcmp(text, "machine turnstile\n") == 0);
    }
    free(text);
    remove(TEMP_PATH);
}

static void test_read_file_empty_file_returns_empty_string(void) {
    write_temp_file("");
    int error_code = 0;

    char *text = read_file(TEMP_PATH, &error_code);

    CHECK(text != NULL);
    if (text != NULL) {
        CHECK(strlen(text) == 0);
    }
    free(text);
    remove(TEMP_PATH);
}

static void test_read_file_missing_file_reports_cant_open(void) {
    int error_code = 0;

    char *text = read_file("no_such_file.fsl", &error_code);

    CHECK(text == NULL);
    CHECK(error_code == EXIT_CANT_OPEN);
}

/* Scans `source` and checks that it produces exactly `expected`,
 * followed by TOKEN_EOF. */
static void check_token_types(const char *source,
                              const TokenType *expected, int count) {
    Scanner scanner;
    scanner_init(&scanner, source);
    for (int i = 0; i < count; i++) {
        Token token = scanner_next(&scanner);
        CHECK(token.type == expected[i]);
    }
    CHECK(scanner_next(&scanner).type == TOKEN_EOF);
}

static void test_scanner_single_character_tokens(void) {
    TokenType expected[] = {
        TOKEN_LEFT_BRACE, TOKEN_RIGHT_BRACE, TOKEN_LEFT_PAREN,
        TOKEN_RIGHT_PAREN, TOKEN_SEMICOLON, TOKEN_COLON,
        TOKEN_PLUS, TOKEN_MINUS
    };
    check_token_types("{ } ( ) ; : + -", expected, 8);
}

static void test_scanner_two_character_tokens(void) {
    TokenType expected[] = {
        TOKEN_DOT_DOT, TOKEN_EQUAL_EQUAL, TOKEN_BANG_EQUAL,
        TOKEN_LESS_EQUAL, TOKEN_GREATER_EQUAL, TOKEN_AND_AND, TOKEN_OR_OR
    };
    check_token_types(".. == != <= >= && ||", expected, 7);
}

static void test_scanner_one_character_versions_of_prefixes(void) {
    TokenType expected[] = {
        TOKEN_EQUAL, TOKEN_BANG, TOKEN_LESS, TOKEN_GREATER
    };
    check_token_types("= ! < >", expected, 4);
}

static void test_scanner_skips_comments_and_counts_lines(void) {
    Scanner scanner;
    scanner_init(&scanner, "# a comment\n\n  +  # another\n-");

    Token plus = scanner_next(&scanner);
    CHECK(plus.type == TOKEN_PLUS);
    CHECK(plus.line == 3);

    Token minus = scanner_next(&scanner);
    CHECK(minus.type == TOKEN_MINUS);
    CHECK(minus.line == 4);
}

static void test_scanner_lone_ampersand_is_an_error(void) {
    Scanner scanner;
    scanner_init(&scanner, "&");
    CHECK(scanner_next(&scanner).type == TOKEN_ERROR);
}

static void test_scanner_unknown_character_is_an_error(void) {
    Scanner scanner;
    scanner_init(&scanner, "@");
    CHECK(scanner_next(&scanner).type == TOKEN_ERROR);
}
static void test_scanner_keywords(void) {
    TokenType expected[] = {
        TOKEN_MACHINE, TOKEN_REG, TOKEN_BOOL, TOKEN_ON, TOKEN_IF,
        TOKEN_ELSE, TOKEN_RUN, TOKEN_REPEAT, TOKEN_ASSERT, TOKEN_FINAL,
        TOKEN_MATCH, TOKEN_TRUE, TOKEN_FALSE
    };
    check_token_types(
        "machine reg bool on if else run repeat assert final match true false",
        expected, 13);
}

static void test_scanner_identifier_that_starts_like_a_keyword(void) {
    TokenType expected[] = {TOKEN_IDENTIFIER, TOKEN_IDENTIFIER, TOKEN_IDENTIFIER};
    check_token_types("regs onward run2", expected, 3);
}

static void test_scanner_identifier_lexeme(void) {
    Scanner scanner;
    scanner_init(&scanner, "credit_2");
    Token token = scanner_next(&scanner);
    CHECK(token.type == TOKEN_IDENTIFIER);
    CHECK(token.length == 8);
    CHECK(strncmp(token.start, "credit_2", 8) == 0);
}

static void test_scanner_range_is_number_dotdot_number(void) {
    TokenType expected[] = {TOKEN_NUMBER, TOKEN_DOT_DOT, TOKEN_NUMBER};
    check_token_types("0..3", expected, 3);
}

static void test_scanner_string_includes_quotes(void) {
    Scanner scanner;
    scanner_init(&scanner, "\"ccp\"");
    Token token = scanner_next(&scanner);
    CHECK(token.type == TOKEN_STRING);
    CHECK(token.length == 5);
}

static void test_scanner_unterminated_string_is_an_error(void) {
    Scanner scanner;
    scanner_init(&scanner, "\"ccp");
    CHECK(scanner_next(&scanner).type == TOKEN_ERROR);
}

static void test_scanner_unterminated_string_stops_at_newline(void) {
    Scanner scanner;
    scanner_init(&scanner, "\"cc\nrun");
    CHECK(scanner_next(&scanner).type == TOKEN_ERROR);
}
static void test_scanner_pattern_includes_slashes(void) {
    Scanner scanner;
    scanner_init(&scanner, "/.*abc/");
    Token token = scanner_pattern(&scanner);
    CHECK(token.type == TOKEN_PATTERN);
    CHECK(token.length == 7);
    CHECK(strncmp(token.start, "/.*abc/", 7) == 0);
}

static void test_scanner_pattern_with_alternation(void) {
    Scanner scanner;
    scanner_init(&scanner, "/a|b/");
    Token token = scanner_pattern(&scanner);
    CHECK(token.type == TOKEN_PATTERN);
    CHECK(token.length == 5);
}

static void test_scanner_pattern_with_groups_and_quantifiers(void) {
    Scanner scanner;
    scanner_init(&scanner, "/(ab)+c?/");
    Token token = scanner_pattern(&scanner);
    CHECK(token.type == TOKEN_PATTERN);
    CHECK(token.length == 9);
}

static void test_scanner_pattern_skips_leading_whitespace(void) {
    Scanner scanner;
    scanner_init(&scanner, "   /ab/");
    Token token = scanner_pattern(&scanner);
    CHECK(token.type == TOKEN_PATTERN);
    CHECK(token.length == 4);
}

static void test_scanner_pattern_missing_closing_slash_is_an_error(void) {
    Scanner scanner;
    scanner_init(&scanner, "/abc");
    CHECK(scanner_pattern(&scanner).type == TOKEN_ERROR);
}

static void test_scanner_pattern_newline_inside_is_an_error(void) {
    Scanner scanner;
    scanner_init(&scanner, "/ab\ncd/");
    CHECK(scanner_pattern(&scanner).type == TOKEN_ERROR);
}

static void test_scanner_pattern_missing_opening_slash_is_an_error(void) {
    Scanner scanner;
    scanner_init(&scanner, "abc/");
    CHECK(scanner_pattern(&scanner).type == TOKEN_ERROR);
}

/* Mimics what the parser will do: scan `match NAME`, then ask for a
 * pattern, then go back to normal scanning. */
static void test_scanner_match_declaration_flow(void) {
    Scanner scanner;
    scanner_init(&scanner, "match code /.*abc/ on");

    CHECK(scanner_next(&scanner).type == TOKEN_MATCH);
    CHECK(scanner_next(&scanner).type == TOKEN_IDENTIFIER);
    CHECK(scanner_pattern(&scanner).type == TOKEN_PATTERN);
    CHECK(scanner_next(&scanner).type == TOKEN_ON);
}

/* ---- token names and token dump ---- */

static char dump_output[4096];

/* Dumps the tokens of `source` into dump_output. Returns the error count,
 * or -1 if a temporary file couldn't be created. */
static int dump_to_buffer(const char *source) {
    FILE *file = tmpfile();
    if (file == NULL) {
        return -1;
    }
    int errors = scanner_dump_tokens(source, file);
    rewind(file);
    size_t length = fread(dump_output, 1, sizeof(dump_output) - 1, file);
    dump_output[length] = '\0';
    fclose(file);
    return errors;
}

static void test_token_type_name_gives_readable_names(void) {
    CHECK(strcmp(token_type_name(TOKEN_NUMBER), "NUMBER") == 0);
    CHECK(strcmp(token_type_name(TOKEN_AND_AND), "AND_AND") == 0);
    CHECK(strcmp(token_type_name(TOKEN_EOF), "EOF") == 0);
}

static void test_dump_lists_each_token_with_type_and_lexeme(void) {
    int errors = dump_to_buffer("reg x");
    CHECK(errors == 0);
    CHECK(strstr(dump_output, "REG") != NULL);
    CHECK(strstr(dump_output, "'reg'") != NULL);
    CHECK(strstr(dump_output, "IDENTIFIER") != NULL);
    CHECK(strstr(dump_output, "'x'") != NULL);
    CHECK(strstr(dump_output, "EOF") != NULL);
}

static void test_dump_shows_line_numbers(void) {
    dump_to_buffer("reg\nx");
    /* the identifier is on line 2 */
    CHECK(strstr(dump_output, "   2  IDENTIFIER") != NULL);
}

static void test_dump_counts_error_tokens(void) {
    CHECK(dump_to_buffer("@ + #") == 1);
    CHECK(dump_to_buffer("@ @ @") == 3);
}

static void test_dump_reads_pattern_after_match(void) {
    int errors = dump_to_buffer("match code /.*abc/ on");
    CHECK(errors == 0);
    CHECK(strstr(dump_output, "PATTERN") != NULL);
    CHECK(strstr(dump_output, "'/.*abc/'") != NULL);
    CHECK(strstr(dump_output, "ON") != NULL);
}

/* ---- more scanner error and edge-case tests ---- */

static void test_scanner_error_token_carries_its_line_number(void) {
    Scanner scanner;
    scanner_init(&scanner, "\n\n@");
    Token token = scanner_next(&scanner);
    CHECK(token.type == TOKEN_ERROR);
    CHECK(token.line == 3);
}

static void test_scanner_unterminated_string_reports_its_own_line(void) {
    Scanner scanner;
    scanner_init(&scanner, "x\n\"abc");
    scanner_next(&scanner); /* x */
    Token token = scanner_next(&scanner);
    CHECK(token.type == TOKEN_ERROR);
    CHECK(token.line == 2);
}

static void test_scanner_continues_after_an_error(void) {
    Scanner scanner;
    scanner_init(&scanner, "@ +");
    CHECK(scanner_next(&scanner).type == TOKEN_ERROR);
    CHECK(scanner_next(&scanner).type == TOKEN_PLUS);
}

static void test_scanner_lone_dot_is_an_error(void) {
    Scanner scanner;
    scanner_init(&scanner, ".");
    CHECK(scanner_next(&scanner).type == TOKEN_ERROR);
}

static void test_scanner_lone_pipe_is_an_error(void) {
    Scanner scanner;
    scanner_init(&scanner, "|");
    CHECK(scanner_next(&scanner).type == TOKEN_ERROR);
}

static void test_scanner_empty_source_gives_eof_repeatedly(void) {
    Scanner scanner;
    scanner_init(&scanner, "");
    CHECK(scanner_next(&scanner).type == TOKEN_EOF);
    CHECK(scanner_next(&scanner).type == TOKEN_EOF);
}

static void test_scanner_only_comments_and_whitespace_gives_eof(void) {
    Scanner scanner;
    scanner_init(&scanner, "  # nothing here\n\t\n");
    CHECK(scanner_next(&scanner).type == TOKEN_EOF);
}

static void test_scanner_digits_then_letters_are_two_tokens(void) {
    TokenType expected[] = {TOKEN_NUMBER, TOKEN_IDENTIFIER};
    check_token_types("12ab", expected, 2);
}

static void test_scanner_windows_line_endings_count_one_line_each(void) {
    Scanner scanner;
    scanner_init(&scanner, "reg\r\nx");
    scanner_next(&scanner);
    Token token = scanner_next(&scanner);
    CHECK(token.type == TOKEN_IDENTIFIER);
    CHECK(token.line == 2);
}
/* ---- AST construction ---- */

static void test_ast_binary_expression_holds_its_parts(void) {
    /* credit + 1 */
    Expr *sum = expr_binary(OP_ADD, expr_register("credit", 6, 8),
                            expr_number(1, 8), 8);
    CHECK(sum != NULL);
    if (sum != NULL) {
        CHECK(sum->kind == EXPR_BINARY);
        CHECK(sum->op == OP_ADD);
        CHECK(sum->line == 8);
        CHECK(sum->left->kind == EXPR_REGISTER);
        CHECK(strcmp(sum->left->name, "credit") == 0);
        CHECK(sum->right->kind == EXPR_NUMBER);
        CHECK(sum->right->number == 1);
    }
    expr_free(sum);
}

static void test_ast_register_name_is_copied_with_given_length(void) {
    Expr *expr = expr_register("creditXYZ", 6, 1);
    CHECK(expr != NULL);
    if (expr != NULL) {
        CHECK(strcmp(expr->name, "credit") == 0);
    }
    expr_free(expr);
}

static void test_ast_unary_expression_keeps_operand_in_left(void) {
    Expr *not_locked = expr_unary(OP_NOT, expr_register("locked", 6, 2), 2);
    CHECK(not_locked != NULL);
    if (not_locked != NULL) {
        CHECK(not_locked->kind == EXPR_UNARY);
        CHECK(not_locked->op == OP_NOT);
        CHECK(not_locked->left->kind == EXPR_REGISTER);
        CHECK(not_locked->right == NULL);
    }
    expr_free(not_locked);
}

static void test_ast_bool_and_number_literals(void) {
    Expr *yes = expr_bool(true, 1);
    Expr *five = expr_number(5, 1);
    CHECK(yes != NULL && yes->kind == EXPR_BOOL && yes->boolean == true);
    CHECK(five != NULL && five->kind == EXPR_NUMBER && five->number == 5);
    expr_free(yes);
    expr_free(five);
}

static void test_ast_assignment_statement(void) {
    Stmt *stmt = stmt_assign("locked", 6, expr_bool(true, 12), 12);
    CHECK(stmt != NULL);
    if (stmt != NULL) {
        CHECK(stmt->kind == STMT_ASSIGN);
        CHECK(strcmp(stmt->target, "locked") == 0);
        CHECK(stmt->value->kind == EXPR_BOOL);
        CHECK(stmt->next == NULL);
    }
    stmt_free(stmt);
}

static void test_ast_if_statement_with_else_and_chained_statements(void) {
    Stmt *then_part = stmt_assign("a", 1, expr_number(1, 3), 3);
    Stmt *else_part = stmt_assign("b", 1, expr_number(2, 4), 4);
    Stmt *if_stmt = stmt_if(expr_bool(true, 2), then_part, else_part, 2);
    CHECK(if_stmt != NULL);
    if (if_stmt != NULL) {
        /* a second statement after the if, in the same block */
        if_stmt->next = stmt_assign("c", 1, expr_number(3, 5), 5);
        CHECK(if_stmt->kind == STMT_IF);
        CHECK(strcmp(if_stmt->then_branch->target, "a") == 0);
        CHECK(strcmp(if_stmt->else_branch->target, "b") == 0);
        CHECK(if_stmt->next != NULL);
    }
    stmt_free(if_stmt);  /* frees the whole tree, including `next` */
}

static void test_ast_if_without_else_has_null_else_branch(void) {
    Stmt *if_stmt = stmt_if(expr_bool(false, 1),
                            stmt_assign("a", 1, expr_number(0, 1), 1),
                            NULL, 1);
    CHECK(if_stmt != NULL);
    if (if_stmt != NULL) {
        CHECK(if_stmt->else_branch == NULL);
    }
    stmt_free(if_stmt);
}

static void test_ast_register_declarations(void) {
    Decl *credit = decl_number_reg("credit", 6, 0, 1, 0, 3);
    Decl *locked = decl_bool_reg("locked", 6, true, 4);
    CHECK(credit != NULL && locked != NULL);
    if (credit != NULL && locked != NULL) {
        CHECK(credit->kind == DECL_REG);
        CHECK(!credit->is_bool);
        CHECK(credit->low == 0 && credit->high == 1);
        CHECK(locked->is_bool);
        CHECK(locked->initial == 1);
        credit->next = locked;
        CHECK(credit->next->line == 4);
    }
    decl_free(credit);  /* frees both */
}

static void test_ast_match_declaration_stores_pattern_text(void) {
    /* the caller passes the text between the slashes */
    Decl *decl = decl_match("code", 4, ".*abc", 5, 6);
    CHECK(decl != NULL);
    if (decl != NULL) {
        CHECK(decl->kind == DECL_MATCH);
        CHECK(strcmp(decl->name, "code") == 0);
        CHECK(strcmp(decl->pattern, ".*abc") == 0);
    }
    decl_free(decl);
}

static void test_ast_handler_keeps_letter_text_and_body(void) {
    Handler *handler = handler_new(
        "p", 1, stmt_assign("locked", 6, expr_bool(true, 12), 12), 11);
    CHECK(handler != NULL);
    if (handler != NULL) {
        CHECK(strcmp(handler->letter, "p") == 0);
        CHECK(handler->body != NULL);
        CHECK(handler->line == 11);
    }
    handler_free(handler);
}

static void test_ast_run_items_can_nest_repeats(void) {
    /* "c" repeat 2 { "cp" } "p" */
    RunItem *first = run_string("c", 1, 1);
    RunItem *repeat = run_repeat(2, run_string("cp", 2, 1), 1);
    RunItem *last = run_string("p", 1, 1);
    CHECK(first != NULL && repeat != NULL && last != NULL);
    if (first != NULL && repeat != NULL && last != NULL) {
        first->next = repeat;
        repeat->next = last;
        CHECK(first->next->kind == RUN_REPEAT);
        CHECK(first->next->count == 2);
        CHECK(strcmp(first->next->body->text, "cp") == 0);
        CHECK(strcmp(first->next->next->text, "p") == 0);
    }
    run_free(first);
}

static void test_ast_assertion_holds_expression(void) {
    Assertion *assertion = assertion_new(
        expr_binary(OP_EQ, expr_register("locked", 6, 16),
                    expr_bool(true, 16), 16), 16);
    CHECK(assertion != NULL);
    if (assertion != NULL) {
        CHECK(assertion->expr->kind == EXPR_BINARY);
        CHECK(assertion->line == 16);
    }
    assertion_free(assertion);
}

static void test_ast_program_init_is_empty_and_free_is_safe(void) {
    Program program;
    program_init(&program);
    CHECK(program.machine_name == NULL);
    CHECK(program.decls == NULL);
    CHECK(program.handlers == NULL);
    CHECK(!program.has_run);
    program_free(&program);  /* freeing an empty program must not crash */
}

static void test_ast_program_free_releases_all_parts(void) {
    Program program;
    program_init(&program);
    program.machine_name = malloc(5);
    if (program.machine_name != NULL) {
        strcpy(program.machine_name, "demo");
    }
    program.decls = decl_bool_reg("x", 1, false, 2);
    program.handlers = handler_new("a", 1, NULL, 3);
    program.has_run = true;
    program.run = run_string("a", 1, 4);
    program.asserts = assertion_new(expr_bool(true, 5), 5);

    CHECK(program.decls != NULL && program.handlers != NULL);
    CHECK(program.run != NULL && program.asserts != NULL);
    program_free(&program);
    CHECK(program.decls == NULL);  /* program_free resets the struct */
}

static void test_ast_freeing_null_is_safe(void) {
    expr_free(NULL);
    stmt_free(NULL);
    decl_free(NULL);
    handler_free(NULL);
    run_free(NULL);
    assertion_free(NULL);
    CHECK(1);  /* reaching here means none of them crashed */
}
/* ---- parser helpers ---- */

static void test_parser_init_reads_first_token(void) {
    Parser parser;
    parser_init(&parser, "machine turnstile");
    CHECK(parser.current.type == TOKEN_MACHINE);
    CHECK(!parser.had_error);
}

static void test_parser_advance_moves_current_and_previous(void) {
    Parser parser;
    parser_init(&parser, "machine turnstile");
    parser_advance(&parser);
    CHECK(parser.previous.type == TOKEN_MACHINE);
    CHECK(parser.current.type == TOKEN_IDENTIFIER);
}

static void test_parser_check_does_not_consume(void) {
    Parser parser;
    parser_init(&parser, "reg x");
    CHECK(parser_check(&parser, TOKEN_REG));
    CHECK(parser_check(&parser, TOKEN_REG));
    CHECK(!parser_check(&parser, TOKEN_ON));
}

static void test_parser_match_consumes_only_on_success(void) {
    Parser parser;
    parser_init(&parser, "reg x");
    CHECK(!parser_match(&parser, TOKEN_ON));
    CHECK(parser.current.type == TOKEN_REG);
    CHECK(parser_match(&parser, TOKEN_REG));
    CHECK(parser.current.type == TOKEN_IDENTIFIER);
}

static void test_parser_consume_succeeds_on_expected_token(void) {
    Parser parser;
    parser_init(&parser, "reg x");
    CHECK(parser_consume(&parser, TOKEN_REG, "Expect 'reg'."));
    CHECK(!parser.had_error);
}

static void test_parser_consume_reports_error_with_line(void) {
    Parser parser;
    parser_init(&parser, "\n\nx");
    CHECK(!parser_consume(&parser, TOKEN_REG, "Expect 'reg'."));
    CHECK(parser.had_error);
    CHECK(parser.error_line == 3);
    CHECK(strcmp(parser.error_message, "Expect 'reg'.") == 0);
}

static void test_parser_keeps_only_the_first_error(void) {
    Parser parser;
    parser_init(&parser, "x");
    parser_error_at_current(&parser, "first");
    parser_error_at_current(&parser, "second");
    CHECK(parser.had_error);
    CHECK(strcmp(parser.error_message, "first") == 0);
}

static void test_parser_error_at_previous_uses_previous_line(void) {
    Parser parser;
    parser_init(&parser, "reg\nx");
    parser_advance(&parser);  /* previous is `reg` on line 1 */
    parser_error_at_previous(&parser, "bad");
    CHECK(parser.error_line == 1);
}

static void test_parser_reports_scanner_errors(void) {
    Parser parser;
    parser_init(&parser, "reg @ x");
    /* `@` is a scanner error; init already skipped past `reg`'s successor */
    parser_advance(&parser);
    CHECK(parser.had_error);
    CHECK(parser.current.type == TOKEN_IDENTIFIER);
}

static void test_parser_print_error_formats_line_and_message(void) {
    Parser parser;
    parser_init(&parser, "x");
    parser_error_at_current(&parser, "oops");

    FILE *file = tmpfile();
    CHECK(file != NULL);
    if (file != NULL) {
        char text[100];
        parser_print_error(&parser, file);
        rewind(file);
        size_t length = fread(text, 1, sizeof(text) - 1, file);
        text[length] = '\0';
        CHECK(strcmp(text, "line 1: oops\n") == 0);
        fclose(file);
    }
}

static void test_parser_print_error_prints_nothing_when_no_error(void) {
    Parser parser;
    parser_init(&parser, "x");
    FILE *file = tmpfile();
    CHECK(file != NULL);
    if (file != NULL) {
        parser_print_error(&parser, file);
        CHECK(ftell(file) == 0);
        fclose(file);
    }
}
/* ---- parsing: machine header ---- */

/* Parses `source` into `program`. Returns true if there were no errors.
 * The caller must call program_free(program). */
static bool parse_source(const char *source, Parser *parser, Program *program) {
    parser_init(parser, source);
    return parser_parse_program(parser, program);
}

static void test_parse_machine_name_and_line(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine turnstile", &parser, &program));
    CHECK(program.machine_name != NULL);
    if (program.machine_name != NULL) {
        CHECK(strcmp(program.machine_name, "turnstile") == 0);
    }
    CHECK(program.machine_line == 1);
    program_free(&program);
}

static void test_parse_machine_after_comments_and_blank_lines(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("# my machine\n\nmachine door_2\n", &parser, &program));
    CHECK(program.machine_line == 3);
    if (program.machine_name != NULL) {
        CHECK(strcmp(program.machine_name, "door_2") == 0);
    }
    program_free(&program);
}

static void test_parse_empty_program_is_an_error(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("", &parser, &program));
    CHECK(parser.error_line == 1);
    CHECK(strstr(parser.error_message, "machine NAME") != NULL);
    program_free(&program);
}

static void test_parse_machine_must_be_first(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("reg x : bool = true\nmachine t", &parser, &program));
    CHECK(parser.error_line == 1);
    CHECK(strstr(parser.error_message, "must start with") != NULL);
    CHECK(program.machine_name == NULL);
    program_free(&program);
}

static void test_parse_machine_without_name_is_an_error(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine\n\n5", &parser, &program));
    CHECK(parser.error_line == 1);  /* the line of `machine` itself */
    CHECK(strstr(parser.error_message, "machine name") != NULL);
    program_free(&program);
}

static void test_parse_keyword_is_not_a_machine_name(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine reg", &parser, &program));
    CHECK(program.machine_name == NULL);
    program_free(&program);
}

static void test_parse_second_machine_line_is_an_error(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine a\nmachine b", &parser, &program));
    CHECK(parser.error_line == 2);
    CHECK(strstr(parser.error_message, "Only one 'machine'") != NULL);
    program_free(&program);
}

static void test_parse_scanner_error_before_machine_fails(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("@ machine x", &parser, &program));
    CHECK(parser.had_error);
    CHECK(parser.error_line == 1);
    program_free(&program);
}
/* ---- parsing: reg declarations ---- */

static void test_parse_turnstile_registers(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\n"
                       "reg credit : 0..1 = 0\n"
                       "reg locked : bool = true\n", &parser, &program));
    Decl *credit = program.decls;
    CHECK(credit != NULL);
    if (credit != NULL) {
        CHECK(credit->kind == DECL_REG);
        CHECK(strcmp(credit->name, "credit") == 0);
        CHECK(!credit->is_bool);
        CHECK(credit->low == 0 && credit->high == 1 && credit->initial == 0);
        CHECK(credit->line == 2);

        Decl *locked = credit->next;
        CHECK(locked != NULL);
        if (locked != NULL) {
            CHECK(strcmp(locked->name, "locked") == 0);
            CHECK(locked->is_bool);
            CHECK(locked->initial == 1);
            CHECK(locked->line == 3);
            CHECK(locked->next == NULL);
        }
    }
    program_free(&program);
}

static void test_parse_run_string_and_following_top_level_item(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nrun \"ccp\"\nreg x : bool = false",
                       &parser, &program));
    CHECK(program.has_run);
    CHECK(program.run_line == 2);
    CHECK(program.run != NULL && program.run->kind == RUN_STRING);
    if (program.run != NULL) {
        CHECK(strcmp(program.run->text, "ccp") == 0);
        CHECK(program.run->next == NULL);
    }
    CHECK(program.decls != NULL);
    program_free(&program);
}

static void test_parse_run_nested_repeats_across_lines(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nrun \"c\" repeat 2 {\n \"p\" repeat 3 { \"a\" }\n}\n\"b\"",
                       &parser, &program));
    CHECK(program.run != NULL && program.run->next != NULL);
    if (program.run != NULL && program.run->next != NULL) {
        RunItem *repeat = program.run->next;
        CHECK(repeat->kind == RUN_REPEAT && repeat->count == 2);
        CHECK(repeat->body != NULL && repeat->body->next != NULL);
        if (repeat->body != NULL && repeat->body->next != NULL) {
            CHECK(repeat->body->next->kind == RUN_REPEAT);
            CHECK(repeat->body->next->count == 3);
        }
        CHECK(repeat->next != NULL && strcmp(repeat->next->text, "b") == 0);
    }
    program_free(&program);
}

static void test_parse_run_requires_at_least_one_item(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nrun\nreg x : bool = true", &parser, &program));
    CHECK(parser.error_line == 2);
    program_free(&program);
}

static void test_parse_run_rejects_unclosed_repeat(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nrun repeat 2 { \"a\"", &parser, &program));
    CHECK(parser.had_error);
    program_free(&program);
}

static void test_parse_run_rejects_second_run(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nrun \"a\"\nrun \"b\"", &parser, &program));
    CHECK(strstr(parser.error_message, "Only one") != NULL);
    program_free(&program);
}

static void test_parse_bool_register_false(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nreg door : bool = false", &parser, &program));
    CHECK(program.decls != NULL && program.decls->initial == 0);
    program_free(&program);
}

static void test_parse_register_range_and_initial_value(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nreg n : 2..9 = 5", &parser, &program));
    if (program.decls != NULL) {
        CHECK(program.decls->low == 2);
        CHECK(program.decls->high == 9);
        CHECK(program.decls->initial == 5);
    }
    program_free(&program);
}

static void test_parse_range_without_spaces_or_with_spaces(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nreg a:0..3=0\nreg b : 0 .. 3 = 0",
                       &parser, &program));
    CHECK(program.decls != NULL && program.decls->next != NULL);
    program_free(&program);
}

static void test_parse_out_of_range_initial_is_left_for_semantic_check(void) {
    Parser parser;
    Program program;
    /* Shape is valid; the range check belongs to Phase 3. */
    CHECK(parse_source("machine t\nreg n : 0..3 = 9", &parser, &program));
    program_free(&program);
}

static void test_parse_reg_missing_name(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg : bool = true", &parser, &program));
    CHECK(parser.error_line == 2);
    CHECK(strstr(parser.error_message, "register name") != NULL);
    program_free(&program);
}

static void test_parse_reg_keyword_is_not_a_register_name(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg on : bool = true", &parser, &program));
    program_free(&program);
}

static void test_parse_reg_missing_colon(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg x bool = true", &parser, &program));
    CHECK(strstr(parser.error_message, "':'") != NULL);
    program_free(&program);
}

static void test_parse_reg_missing_type(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg x : = 0", &parser, &program));
    CHECK(strstr(parser.error_message, "LOW..HIGH") != NULL);
    program_free(&program);
}

static void test_parse_reg_missing_dotdot(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg x : 0 3 = 0", &parser, &program));
    CHECK(strstr(parser.error_message, "'..'") != NULL);
    program_free(&program);
}

static void test_parse_reg_missing_equals(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg x : 0..3 0", &parser, &program));
    CHECK(strstr(parser.error_message, "'='") != NULL);
    program_free(&program);
}

static void test_parse_reg_missing_initial_value(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg x : 0..3 =", &parser, &program));
    CHECK(strstr(parser.error_message, "initial value") != NULL);
    program_free(&program);
}

static void test_parse_bool_register_needs_true_or_false(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg x : bool = 1", &parser, &program));
    CHECK(parser.error_line == 2);
    CHECK(strstr(parser.error_message, "'true' or 'false'") != NULL);
    program_free(&program);
}

static void test_parse_number_register_rejects_true_as_initial(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg x : 0..3 = true", &parser, &program));
    CHECK(parser.error_line == 2);
    program_free(&program);
}

static void test_parse_negative_number_is_a_syntax_error(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg x : -1..3 = 0", &parser, &program));
    program_free(&program);
}

static void test_parse_huge_number_is_rejected(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg x : 0..99999999999999999999 = 0",
                        &parser, &program));
    CHECK(strstr(parser.error_message, "too large") != NULL);
    program_free(&program);
}

static void test_parse_reg_error_keeps_earlier_declarations_freeable(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nreg a : bool = true\nreg b : oops",
                        &parser, &program));
    CHECK(program.decls != NULL);  /* `a` was parsed before the error */
    program_free(&program);
}
/* ---- parsing: expressions ---- */

static Expr *parse_expr_source(const char *source, Parser *parser) {
    parser_init(parser, source);
    return parser_parse_expression(parser);
}

static void test_expr_number_literal(void) {
    Parser parser;
    Expr *e = parse_expr_source("42", &parser);
    CHECK(e != NULL && e->kind == EXPR_NUMBER && e->number == 42);
    expr_free(e);
}

static void test_expr_bool_literals(void) {
    Parser parser;
    Expr *t = parse_expr_source("true", &parser);
    CHECK(t != NULL && t->kind == EXPR_BOOL && t->boolean);
    expr_free(t);
    Expr *f = parse_expr_source("false", &parser);
    CHECK(f != NULL && f->kind == EXPR_BOOL && !f->boolean);
    expr_free(f);
}

static void test_expr_register_name(void) {
    Parser parser;
    Expr *e = parse_expr_source("credit", &parser);
    CHECK(e != NULL && e->kind == EXPR_REGISTER);
    if (e != NULL) CHECK(strcmp(e->name, "credit") == 0);
    expr_free(e);
}

static void test_expr_addition(void) {
    Parser parser;
    Expr *e = parse_expr_source("credit + 1", &parser);
    CHECK(e != NULL && e->kind == EXPR_BINARY && e->op == OP_ADD);
    if (e != NULL) {
        CHECK(e->left->kind == EXPR_REGISTER);
        CHECK(e->right->kind == EXPR_NUMBER);
    }
    expr_free(e);
}

static void test_expr_multiplication_free_precedence_term_binds_tighter(void) {
    Parser parser;
    /* a == b + 1 parses as a == (b + 1) */
    Expr *e = parse_expr_source("a == b + 1", &parser);
    CHECK(e != NULL && e->op == OP_EQ);
    if (e != NULL) CHECK(e->right->op == OP_ADD);
    expr_free(e);
}

static void test_expr_and_binds_tighter_than_or(void) {
    Parser parser;
    /* a || b && c parses as a || (b && c) */
    Expr *e = parse_expr_source("a || b && c", &parser);
    CHECK(e != NULL && e->op == OP_OR);
    if (e != NULL) CHECK(e->right->op == OP_AND);
    expr_free(e);
}

static void test_expr_comparison_binds_tighter_than_and(void) {
    Parser parser;
    Expr *e = parse_expr_source("a < 1 && b >= 2", &parser);
    CHECK(e != NULL && e->op == OP_AND);
    if (e != NULL) {
        CHECK(e->left->op == OP_LT);
        CHECK(e->right->op == OP_GE);
    }
    expr_free(e);
}

static void test_expr_subtraction_is_left_associative(void) {
    Parser parser;
    /* a - b - c parses as (a - b) - c */
    Expr *e = parse_expr_source("a - b - c", &parser);
    CHECK(e != NULL && e->op == OP_SUB);
    if (e != NULL) {
        CHECK(e->left->kind == EXPR_BINARY);
        CHECK(e->right->kind == EXPR_REGISTER);
    }
    expr_free(e);
}

static void test_expr_parentheses_override_precedence(void) {
    Parser parser;
    Expr *e = parse_expr_source("(a + b) == c", &parser);
    CHECK(e != NULL && e->op == OP_EQ);
    if (e != NULL) CHECK(e->left->op == OP_ADD);
    expr_free(e);
}

static void test_expr_unary_not_and_negation(void) {
    Parser parser;
    Expr *e = parse_expr_source("!locked", &parser);
    CHECK(e != NULL && e->kind == EXPR_UNARY && e->op == OP_NOT);
    expr_free(e);
    Expr *n = parse_expr_source("-x", &parser);
    CHECK(n != NULL && n->kind == EXPR_UNARY && n->op == OP_NEG);
    expr_free(n);
}

static void test_expr_unary_binds_tighter_than_binary(void) {
    Parser parser;
    /* !a && b parses as (!a) && b */
    Expr *e = parse_expr_source("!a && b", &parser);
    CHECK(e != NULL && e->op == OP_AND);
    if (e != NULL) CHECK(e->left->kind == EXPR_UNARY);
    expr_free(e);
}

static void test_expr_stops_before_unrelated_token(void) {
    Parser parser;
    Expr *e = parse_expr_source("a + 1 }", &parser);
    CHECK(e != NULL);
    CHECK(parser_check(&parser, TOKEN_RIGHT_BRACE));
    expr_free(e);
}

static void test_expr_missing_operand_is_an_error(void) {
    Parser parser;
    Expr *e = parse_expr_source("a +", &parser);
    CHECK(e == NULL);
    CHECK(parser.had_error);
    CHECK(strstr(parser.error_message, "Expect an expression") != NULL);
}

static void test_expr_missing_close_paren_is_an_error(void) {
    Parser parser;
    Expr *e = parse_expr_source("(a + 1", &parser);
    CHECK(e == NULL);
    CHECK(strstr(parser.error_message, "')'") != NULL);
}

static void test_expr_empty_is_an_error(void) {
    Parser parser;
    CHECK(parse_expr_source("", &parser) == NULL);
    CHECK(parser.had_error);
}

static void test_expr_error_reports_line(void) {
    Parser parser;
    Expr *e = parse_expr_source("a +\n\n)", &parser);
    CHECK(e == NULL);
    CHECK(parser.error_line == 1);  /* the line that ends with `+` */
}
/* ---- parsing: statements and blocks ---- */

static bool parse_block_source(const char *source, Parser *parser, Stmt **out) {
    parser_init(parser, source);
    return parser_parse_block(parser, out);
}

static void test_block_single_assignment(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source("{ locked = true }", &parser, &block));
    CHECK(block != NULL);
    if (block != NULL) {
        CHECK(block->kind == STMT_ASSIGN);
        CHECK(strcmp(block->target, "locked") == 0);
        CHECK(block->value->kind == EXPR_BOOL);
        CHECK(block->next == NULL);
    }
    stmt_free(block);
}

static void test_block_empty_gives_null_list(void) {
    Parser parser;
    Stmt *block = (Stmt *)1;  /* must be overwritten */
    CHECK(parse_block_source("{ }", &parser, &block));
    CHECK(block == NULL);
    CHECK(parse_block_source("{ # nothing here\n }", &parser, &block));
    CHECK(block == NULL);
}

static void test_block_statements_separated_by_semicolon(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source("{ a = 1; b = 2 }", &parser, &block));
    CHECK(block != NULL && block->next != NULL);
    if (block != NULL && block->next != NULL) {
        CHECK(strcmp(block->target, "a") == 0);
        CHECK(strcmp(block->next->target, "b") == 0);
        CHECK(block->next->next == NULL);
    }
    stmt_free(block);
}

static void test_block_statements_separated_by_newline(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source("{\n  a = 1\n  b = 2\n}", &parser, &block));
    CHECK(block != NULL && block->next != NULL);
    stmt_free(block);
}

static void test_block_extra_semicolons_are_ignored(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source("{ ; a = 1;; b = 2; }", &parser, &block));
    CHECK(block != NULL && block->next != NULL && block->next->next == NULL);
    stmt_free(block);
}

static void test_block_statements_record_their_lines(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source("{\n a = 1\n b = 2\n}", &parser, &block));
    if (block != NULL && block->next != NULL) {
        CHECK(block->line == 2);
        CHECK(block->next->line == 3);
    }
    stmt_free(block);
}

static void test_block_assignment_keeps_full_expression(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source("{ credit = credit + 1 }", &parser, &block));
    if (block != NULL) {
        CHECK(block->value->kind == EXPR_BINARY);
        CHECK(block->value->op == OP_ADD);
    }
    stmt_free(block);
}

static void test_block_turnstile_if_else(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source(
        "{\n"
        "  if credit == 1 { locked = false; credit = 0 }\n"
        "  else { credit = credit + 1 }\n"
        "}", &parser, &block));
    CHECK(block != NULL);
    if (block != NULL) {
        CHECK(block->kind == STMT_IF);
        CHECK(block->condition->op == OP_EQ);
        CHECK(block->then_branch != NULL && block->then_branch->next != NULL);
        CHECK(strcmp(block->then_branch->target, "locked") == 0);
        CHECK(strcmp(block->then_branch->next->target, "credit") == 0);
        CHECK(block->else_branch != NULL);
        CHECK(strcmp(block->else_branch->target, "credit") == 0);
        CHECK(block->next == NULL);
    }
    stmt_free(block);
}

static void test_block_if_without_else(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source("{ if a { x = 1 } }", &parser, &block));
    if (block != NULL) {
        CHECK(block->kind == STMT_IF);
        CHECK(block->then_branch != NULL);
        CHECK(block->else_branch == NULL);
    }
    stmt_free(block);
}

static void test_block_nested_if(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source(
        "{ if a { if b { x = 1 } else { x = 2 } } }", &parser, &block));
    if (block != NULL && block->then_branch != NULL) {
        CHECK(block->then_branch->kind == STMT_IF);
        CHECK(block->then_branch->else_branch != NULL);
    }
    stmt_free(block);
}

static void test_block_statement_after_if_on_next_line(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(parse_block_source("{ if a { x = 1 }\n y = 2 }", &parser, &block));
    CHECK(block != NULL && block->next != NULL);
    stmt_free(block);
}

static void test_block_missing_separator_is_an_error(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(!parse_block_source("{ a = 1 b = 2 }", &parser, &block));
    CHECK(block == NULL);
    CHECK(strstr(parser.error_message, "between statements") != NULL);
}

static void test_block_statement_after_if_on_same_line_needs_separator(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(!parse_block_source("{ if a { x = 1 } y = 2 }", &parser, &block));
    CHECK(block == NULL);
}

static void test_block_missing_open_brace(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(!parse_block_source("a = 1 }", &parser, &block));
    CHECK(strstr(parser.error_message, "'{'") != NULL);
}

static void test_block_missing_close_brace(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(!parse_block_source("{ a = 1", &parser, &block));
    CHECK(block == NULL);
    CHECK(strstr(parser.error_message, "'}'") != NULL);
}

static void test_block_assignment_missing_equals(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(!parse_block_source("{ a 1 }", &parser, &block));
    CHECK(strstr(parser.error_message, "'='") != NULL);
}

static void test_block_assignment_missing_value_reports_line(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(!parse_block_source("{\n a = 1\n b =\n}", &parser, &block));
    CHECK(parser.error_line == 3);  /* the line of `b =` */
    CHECK(strstr(parser.error_message, "Expect an expression") != NULL);
}

static void test_block_statement_cannot_start_with_a_number(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(!parse_block_source("{ 5 = 1 }", &parser, &block));
    CHECK(strstr(parser.error_message, "Expect a statement") != NULL);
}

static void test_block_if_without_block_is_an_error(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(!parse_block_source("{ if a = 1 }", &parser, &block));
    CHECK(strstr(parser.error_message, "'{'") != NULL);
}

static void test_block_else_without_block_is_an_error(void) {
    Parser parser;
    Stmt *block = NULL;
    CHECK(!parse_block_source("{ if a { } else b = 1 }", &parser, &block));
    CHECK(block == NULL);
}

static void test_block_error_inside_nested_block_frees_everything(void) {
    Parser parser;
    Stmt *block = NULL;
    /* Run under valgrind: nothing built before the error may leak. */
    CHECK(!parse_block_source(
        "{ x = 1; if a { y = 2; z = } }", &parser, &block));
    CHECK(block == NULL);
}
/* ---- parsing: handlers ---- */

static void test_parse_turnstile_handlers(void) {
    Parser parser;
    Program program;
    CHECK(parse_source(
        "machine turnstile\n"
        "reg credit : 0..1 = 0\n"
        "reg locked : bool = true\n"
        "\n"
        "on c {\n"
        "  if credit == 1 { locked = false; credit = 0 }\n"
        "  else { credit = credit + 1 }\n"
        "}\n"
        "\n"
        "on p {\n"
        "  locked = true\n"
        "}\n", &parser, &program));

    Handler *c = program.handlers;
    CHECK(c != NULL);
    if (c != NULL) {
        CHECK(strcmp(c->letter, "c") == 0);
        CHECK(c->line == 5);
        CHECK(c->body != NULL && c->body->kind == STMT_IF);

        Handler *p = c->next;
        CHECK(p != NULL);
        if (p != NULL) {
            CHECK(strcmp(p->letter, "p") == 0);
            CHECK(p->line == 10);
            CHECK(p->body != NULL && p->body->kind == STMT_ASSIGN);
            CHECK(p->next == NULL);
        }
    }
    program_free(&program);
}

static void test_parse_handlers_stay_in_source_order(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\non z { }\non a { }\non m { }",
                       &parser, &program));
    Handler *h = program.handlers;
    CHECK(h != NULL && strcmp(h->letter, "z") == 0);
    if (h != NULL) h = h->next;
    CHECK(h != NULL && strcmp(h->letter, "a") == 0);
    if (h != NULL) h = h->next;
    CHECK(h != NULL && strcmp(h->letter, "m") == 0);
    program_free(&program);
}

static void test_parse_empty_handler_body_is_null(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\non c { }", &parser, &program));
    CHECK(program.handlers != NULL);
    if (program.handlers != NULL) {
        CHECK(program.handlers->body == NULL);
    }
    program_free(&program);
}

static void test_parse_handler_with_several_statements(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\non c {\n a = 1\n b = 2\n c = 3\n}",
                       &parser, &program));
    Stmt *s = program.handlers != NULL ? program.handlers->body : NULL;
    int count = 0;
    while (s != NULL) {
        count++;
        s = s->next;
    }
    CHECK(count == 3);
    program_free(&program);
}

static void test_parse_handler_letter_validity_is_left_for_semantic_check(void) {
    Parser parser;
    Program program;
    /* uppercase, multi-letter and numeric letters all parse; Phase 3
     * rejects them */
    CHECK(parse_source("machine t\non Z { }\non ab { }\non 5 { }",
                       &parser, &program));
    Handler *h = program.handlers;
    CHECK(h != NULL && strcmp(h->letter, "Z") == 0);
    if (h != NULL) h = h->next;
    CHECK(h != NULL && strcmp(h->letter, "ab") == 0);
    if (h != NULL) h = h->next;
    CHECK(h != NULL && strcmp(h->letter, "5") == 0);
    program_free(&program);
}

static void test_parse_duplicate_handlers_are_left_for_semantic_check(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\non c { }\non c { }", &parser, &program));
    CHECK(program.handlers != NULL && program.handlers->next != NULL);
    program_free(&program);
}

static void test_parse_handler_may_come_before_its_register(void) {
    Parser parser;
    Program program;
    /* Whether `x` is declared is checked after the whole program is parsed. */
    CHECK(parse_source("machine t\non c { x = 1 }\nreg x : 0..1 = 0",
                       &parser, &program));
    CHECK(program.handlers != NULL && program.decls != NULL);
    program_free(&program);
}

static void test_parse_handler_missing_letter(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\non\n\n{ }", &parser, &program));
    CHECK(parser.error_line == 2);  /* the line of `on` */
    CHECK(strstr(parser.error_message, "input letter") != NULL);
    program_free(&program);
}

static void test_parse_handler_keyword_is_not_a_letter(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\non if { }", &parser, &program));
    CHECK(strstr(parser.error_message, "input letter") != NULL);
    program_free(&program);
}

static void test_parse_handler_missing_block(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\non c", &parser, &program));
    CHECK(strstr(parser.error_message, "'{'") != NULL);
    program_free(&program);
}

static void test_parse_handler_statement_without_braces(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\non c x = 1", &parser, &program));
    CHECK(strstr(parser.error_message, "'{'") != NULL);
    program_free(&program);
}

static void test_parse_handler_unclosed_block(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\non c { x = 1", &parser, &program));
    CHECK(strstr(parser.error_message, "'}'") != NULL);
    program_free(&program);
}

static void test_parse_handler_error_in_body_reports_its_line(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\non c {\n x = 1\n y =\n}",
                        &parser, &program));
    CHECK(parser.error_line == 4);  /* the line of `y =` */
    program_free(&program);
}

static void test_parse_handler_error_keeps_earlier_handlers_freeable(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\non a { x = 1 }\non b { y = }",
                        &parser, &program));
    CHECK(program.handlers != NULL);  /* `a` was parsed before the error */
    program_free(&program);           /* run under valgrind: no leaks */
}
static void test_parse_run_handout_repeat_example(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nrun \"c\" repeat 2 { \"cp\" } \"p\"",
                       &parser, &program));
    RunItem *first = program.run;
    CHECK(first != NULL && first->kind == RUN_STRING);
    RunItem *repeat = first != NULL ? first->next : NULL;
    CHECK(repeat != NULL && repeat->kind == RUN_REPEAT && repeat->count == 2);
    if (repeat != NULL) {
        CHECK(repeat->body != NULL && strcmp(repeat->body->text, "cp") == 0);
        CHECK(repeat->next != NULL && strcmp(repeat->next->text, "p") == 0);
    }
    program_free(&program);
}

static void test_parse_run_repeat_needs_at_least_one_item(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nrun repeat 2 { }", &parser, &program));
    CHECK(strstr(parser.error_message, "repeat") != NULL);
    program_free(&program);
}

static void test_parse_run_repeat_missing_count(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nrun repeat { \"a\" }", &parser, &program));
    CHECK(strstr(parser.error_message, "number after") != NULL);
    program_free(&program);
}

static void test_parse_run_repeat_missing_open_brace(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nrun repeat 2 \"a\"", &parser, &program));
    CHECK(strstr(parser.error_message, "'{'") != NULL);
    program_free(&program);
}

static void test_parse_run_repeat_count_too_large(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nrun repeat 99999999999 { \"a\" }",
                        &parser, &program));
    CHECK(strstr(parser.error_message, "too large") != NULL);
    program_free(&program);
}

static void test_parse_run_stray_token_inside_repeat(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nrun repeat 2 { \"a\" x }",
                        &parser, &program));
    CHECK(strstr(parser.error_message, "repeat body") != NULL);
    program_free(&program);
}

static void test_parse_complete_turnstile_program(void) {
    Parser parser;
    Program program;
    CHECK(parse_source(
        "machine turnstile\n"
        "reg credit : 0..1 = 0\n"
        "reg locked : bool = true\n"
        "on c {\n"
        "  if credit == 1 { locked = false; credit = 0 }\n"
        "  else { credit = credit + 1 }\n"
        "}\n"
        "on p {\n"
        "  locked = true\n"
        "}\n"
        "run \"ccp\"\n", &parser, &program));
    CHECK(program.decls != NULL && program.decls->next != NULL);
    CHECK(program.handlers != NULL && program.handlers->next != NULL);
    CHECK(program.has_run);
    CHECK(program.run != NULL && strcmp(program.run->text, "ccp") == 0);
    program_free(&program);
}
static void test_parse_run_scanner_error_does_not_leak_items(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nrun \"a\" @ \"b\"", &parser, &program));
    CHECK(strstr(parser.error_message, "Unexpected") != NULL);
    program_free(&program);  /* run under valgrind: must report no leaks */
}
/* ---- parsing: assert ---- */

static void test_parse_assert_final_expression(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nassert final locked == true",
                       &parser, &program));
    Assertion *a = program.asserts;
    CHECK(a != NULL);
    if (a != NULL) {
        CHECK(a->line == 2);
        CHECK(a->expr->kind == EXPR_BINARY);
        CHECK(a->expr->op == OP_EQ);
        CHECK(strcmp(a->expr->left->name, "locked") == 0);
        CHECK(a->expr->right->kind == EXPR_BOOL);
        CHECK(a->next == NULL);
    }
    program_free(&program);
}

static void test_parse_asserts_stay_in_source_order(void) {
    Parser parser;
    Program program;
    CHECK(parse_source(
        "machine t\nassert final a\nassert final b\nassert final c",
        &parser, &program));
    Assertion *a = program.asserts;
    CHECK(a != NULL && a->line == 2 && strcmp(a->expr->name, "a") == 0);
    a = a != NULL ? a->next : NULL;
    CHECK(a != NULL && a->line == 3 && strcmp(a->expr->name, "b") == 0);
    a = a != NULL ? a->next : NULL;
    CHECK(a != NULL && a->line == 4 && strcmp(a->expr->name, "c") == 0);
    program_free(&program);
}

static void test_parse_assert_with_complex_expression(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nassert final credit == 0 && !locked",
                       &parser, &program));
    CHECK(program.asserts != NULL);
    if (program.asserts != NULL) {
        CHECK(program.asserts->expr->op == OP_AND);
        CHECK(program.asserts->expr->right->kind == EXPR_UNARY);
    }
    program_free(&program);
}

static void test_parse_assert_may_come_before_and_after_run(void) {
    Parser parser;
    Program program;
    CHECK(parse_source(
        "machine t\nassert final a\nrun \"c\"\nassert final b",
        &parser, &program));
    CHECK(program.has_run);
    CHECK(program.asserts != NULL && program.asserts->next != NULL);
    program_free(&program);
}

static void test_parse_assert_ends_before_next_item(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nassert final a\non c { }",
                       &parser, &program));
    CHECK(program.asserts != NULL);
    CHECK(program.handlers != NULL);
    program_free(&program);
}

static void test_parse_assert_missing_final(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nassert x == 1", &parser, &program));
    CHECK(parser.error_line == 2);
    CHECK(strstr(parser.error_message, "'final'") != NULL);
    program_free(&program);
}

static void test_parse_assert_missing_expression(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nassert final", &parser, &program));
    CHECK(strstr(parser.error_message, "Expect an expression") != NULL);
    program_free(&program);
}

static void test_parse_assert_error_keeps_earlier_assertions_freeable(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nassert final a\nassert final +",
                        &parser, &program));
    CHECK(program.asserts != NULL);  /* the first one was parsed */
    program_free(&program);          /* run under valgrind: no leaks */
}

/* ---- parsing: match declarations ---- */

static void test_parse_match_declaration(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nmatch code /.*abc/", &parser, &program));
    Decl *d = program.decls;
    CHECK(d != NULL);
    if (d != NULL) {
        CHECK(d->kind == DECL_MATCH);
        CHECK(strcmp(d->name, "code") == 0);
        CHECK(strcmp(d->pattern, ".*abc") == 0);  /* no slashes */
        CHECK(d->line == 2);
        CHECK(d->next == NULL);
    }
    program_free(&program);
}

static void test_parse_match_resumes_normal_scanning_after_pattern(void) {
    Parser parser;
    Program program;
    CHECK(parse_source(
        "machine t\nmatch code /.*abc/\nreg x : bool = true\non a { }",
        &parser, &program));
    CHECK(program.decls != NULL && program.decls->kind == DECL_MATCH);
    CHECK(program.decls != NULL && program.decls->next != NULL);
    if (program.decls != NULL && program.decls->next != NULL) {
        CHECK(program.decls->next->kind == DECL_REG);
    }
    CHECK(program.handlers != NULL);
    program_free(&program);
}

static void test_parse_match_pattern_with_all_regex_operators(void) {
    Parser parser;
    Program program;
    /* . | * + ? and parentheses are plain text to the parser */
    CHECK(parse_source("machine t\nmatch p /(a|b)+c?.*/", &parser, &program));
    CHECK(program.decls != NULL);
    if (program.decls != NULL) {
        CHECK(strcmp(program.decls->pattern, "(a|b)+c?.*") == 0);
    }
    program_free(&program);
}

static void test_parse_match_empty_pattern_is_left_for_regex_check(void) {
    Parser parser;
    Program program;
    CHECK(parse_source("machine t\nmatch p //", &parser, &program));
    CHECK(program.decls != NULL && strcmp(program.decls->pattern, "") == 0);
    program_free(&program);
}

static void test_parse_match_and_reg_share_declaration_order(void) {
    Parser parser;
    Program program;
    CHECK(parse_source(
        "machine t\nreg a : bool = true\nmatch m /a/\nreg b : bool = false",
        &parser, &program));
    Decl *d = program.decls;
    CHECK(d != NULL && d->kind == DECL_REG && strcmp(d->name, "a") == 0);
    d = d != NULL ? d->next : NULL;
    CHECK(d != NULL && d->kind == DECL_MATCH && strcmp(d->name, "m") == 0);
    d = d != NULL ? d->next : NULL;
    CHECK(d != NULL && d->kind == DECL_REG && strcmp(d->name, "b") == 0);
    program_free(&program);
}

static void test_parse_match_missing_name(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nmatch\nreg x : bool = true",
                        &parser, &program));
    CHECK(parser.error_line == 2);
    CHECK(strstr(parser.error_message, "register name") != NULL);
    program_free(&program);
}

static void test_parse_match_keyword_is_not_a_name(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nmatch on /a/", &parser, &program));
    CHECK(strstr(parser.error_message, "register name") != NULL);
    program_free(&program);
}

static void test_parse_match_pattern_without_name_is_an_error(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nmatch /abc/", &parser, &program));
    program_free(&program);
}

static void test_parse_match_missing_pattern(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nmatch code", &parser, &program));
    CHECK(strstr(parser.error_message, "'/'") != NULL);
    program_free(&program);
}

static void test_parse_match_unterminated_pattern(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nmatch code /abc", &parser, &program));
    CHECK(parser.error_line == 2);
    CHECK(strstr(parser.error_message, "Unterminated pattern") != NULL);
    program_free(&program);
}

static void test_parse_match_pattern_cannot_span_lines(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nmatch code /ab\ncd/", &parser, &program));
    CHECK(strstr(parser.error_message, "Unterminated pattern") != NULL);
    program_free(&program);
}

static void test_parse_match_error_keeps_earlier_declarations_freeable(void) {
    Parser parser;
    Program program;
    CHECK(!parse_source("machine t\nmatch a /x/\nmatch b", &parser, &program));
    CHECK(program.decls != NULL);  /* `a` was parsed before the error */
    program_free(&program);        /* run under valgrind: no leaks */
}

/* ---- parsing: a complete program using every feature ---- */

static void test_parse_program_with_match_assert_and_run(void) {
    Parser parser;
    Program program;
    CHECK(parse_source(
        "machine door\n"
        "reg open : bool = false\n"
        "match code /.*abc/\n"
        "on a { open = false }\n"
        "on b { open = code }\n"
        "run \"abc\"\n"
        "assert final open == true\n", &parser, &program));
    CHECK(program.decls != NULL && program.decls->next != NULL);
    CHECK(program.handlers != NULL && program.handlers->next != NULL);
    CHECK(program.has_run);
    CHECK(program.asserts != NULL);
    program_free(&program);
}
/* ---- printing the AST ---- */

#define PRINT_BUFFER_SIZE 4096

/* Parses `source` and stores the printed program in `buffer`. Returns false
 * if the source does not parse or the temporary file cannot be opened. */
static bool print_to_buffer(const char *source, char buffer[PRINT_BUFFER_SIZE]) {
    Parser parser;
    Program program;
    FILE *file = NULL;
    buffer[0] = '\0';

    bool ok = parse_source(source, &parser, &program);
    if (ok) {
        file = tmpfile();
        ok = file != NULL;
    }
    if (ok) {
        ast_print_program(&program, file);
        rewind(file);
        size_t length = fread(buffer, 1, PRINT_BUFFER_SIZE - 1, file);
        buffer[length] = '\0';
        fclose(file);
    }
    program_free(&program);
    return ok;
}

/* True if printing `source`, parsing that text and printing it again gives
 * the same text both times. */
static bool round_trips(const char *source) {
    char first[PRINT_BUFFER_SIZE];
    char second[PRINT_BUFFER_SIZE];
    return print_to_buffer(source, first) &&
           print_to_buffer(first, second) &&
           strcmp(first, second) == 0;
}

static void test_print_turnstile_exact_output(void) {
    char text[PRINT_BUFFER_SIZE];
    CHECK(print_to_buffer(
        "machine turnstile\n"
        "reg credit : 0..1 = 0   # a comment\n"
        "reg locked : bool = true\n"
        "on c {\n"
        "  if credit == 1 { locked = false; credit = 0 }\n"
        "  else { credit = credit + 1 }\n"
        "}\n"
        "on p { locked = true }\n"
        "run \"ccp\"\n"
        "assert final locked\n", text));
    CHECK(strcmp(text,
        "machine turnstile\n"
        "\n"
        "reg credit : 0..1 = 0\n"
        "reg locked : bool = true\n"
        "\n"
        "on c {\n"
        "  if credit == 1 {\n"
        "    locked = false\n"
        "    credit = 0\n"
        "  } else {\n"
        "    credit = credit + 1\n"
        "  }\n"
        "}\n"
        "\n"
        "on p {\n"
        "  locked = true\n"
        "}\n"
        "\n"
        "run \"ccp\"\n"
        "\n"
        "assert final locked\n") == 0);
}

static void test_print_machine_line_only(void) {
    char text[PRINT_BUFFER_SIZE];
    CHECK(print_to_buffer("machine t", text));
    CHECK(strcmp(text, "machine t\n") == 0);
}

static void test_print_shows_expression_grouping(void) {
    char text[PRINT_BUFFER_SIZE];
    CHECK(print_to_buffer("machine t\nassert final a == b + 1", text));
    CHECK(strstr(text, "assert final a == (b + 1)\n") != NULL);
    CHECK(print_to_buffer("machine t\nassert final a - b - c", text));
    CHECK(strstr(text, "assert final (a - b) - c\n") != NULL);
    CHECK(print_to_buffer("machine t\nassert final a - (b - c)", text));
    CHECK(strstr(text, "assert final a - (b - c)\n") != NULL);
}

static void test_print_unary_operators(void) {
    char text[PRINT_BUFFER_SIZE];
    CHECK(print_to_buffer("machine t\nassert final !(a && b)", text));
    CHECK(strstr(text, "assert final !(a && b)\n") != NULL);
    CHECK(print_to_buffer("machine t\nassert final !a && b", text));
    CHECK(strstr(text, "assert final !a && b\n") != NULL);
    CHECK(print_to_buffer("machine t\nassert final - -a == !!b", text));
    CHECK(strstr(text, "assert final --a == !!b\n") != NULL);
}

static void test_print_match_pattern_has_its_slashes(void) {
    char text[PRINT_BUFFER_SIZE];
    CHECK(print_to_buffer("machine t\nmatch code /(a|b)+c?.*/", text));
    CHECK(strstr(text, "match code /(a|b)+c?.*/\n") != NULL);
}

static void test_print_nested_repeat(void) {
    char text[PRINT_BUFFER_SIZE];
    CHECK(print_to_buffer(
        "machine t\nrun \"c\" repeat 2 {\n \"p\" repeat 3 { \"a\" } }\n\"b\"",
        text));
    CHECK(strstr(text,
        "run \"c\" repeat 2 { \"p\" repeat 3 { \"a\" } } \"b\"\n") != NULL);
}

static void test_print_empty_else_is_dropped(void) {
    char text[PRINT_BUFFER_SIZE];
    CHECK(print_to_buffer("machine t\non c { if a { x = 1 } else { } }", text));
    CHECK(strstr(text, "else") == NULL);
}

static void test_print_round_trip_every_operator(void) {
    CHECK(round_trips("machine t\nassert final a + 1 - 2 == b || c != d"));
    CHECK(round_trips("machine t\nassert final a < 1 && b <= 2"));
    CHECK(round_trips("machine t\nassert final a > 1 && b >= 2"));
    CHECK(round_trips("machine t\nassert final !(a || -b == 0) && true"));
}

static void test_print_round_trip_nested_blocks(void) {
    CHECK(round_trips(
        "machine t\n"
        "on a { if x { if y { z = 1 } else { z = 2; w = 3 } }\n q = 4 }\n"
        "on b { if x { } else { z = 5 } }\n"
        "on c { }\n"));
}

static void test_print_round_trip_program_with_every_item(void) {
    CHECK(round_trips(
        "machine door\n"
        "assert final open == true\n"
        "on b { open = code }\n"
        "run repeat 2 { \"ab\" } \"\" \"c\"\n"
        "match code /.*abc/\n"
        "reg open : bool = false\n"
        "reg n : 2..5 = 3\n"
        "assert final n >= 2\n"));
}

/* ---- syntax errors report the right line and message ---- */

/* True if parsing `source` fails with an error on `line` whose message
 * contains `message`. Prints the actual result when it does not match. */
static bool fails_with(const char *source, int line, const char *message) {
    Parser parser;
    Program program;
    bool parsed = parse_source(source, &parser, &program);
    program_free(&program);

    if (!parsed && parser.error_line == line &&
        strstr(parser.error_message, message) != NULL) {
        return true;
    }
    if (parsed) {
        printf("  expected an error on line %d, but it parsed\n", line);
    } else {
        printf("  expected line %d: ...%s...\n  but got  line %d: %s\n",
               line, message, parser.error_line, parser.error_message);
    }
    return false;
}

static void test_syntax_error_line_counts_blank_lines_and_comments(void) {
    CHECK(fails_with("# a comment\n\nmachine t\n\n# another\nreg x bool = true\n",
                     6, "Expect ':'"));
}

static void test_syntax_error_first_item_is_not_machine(void) {
    CHECK(fails_with("\n\nreg x : bool = true\n", 3, "machine NAME"));
}

static void test_syntax_error_extra_word_after_machine_name(void) {
    CHECK(fails_with("machine t extra\n", 1, "Expect a declaration"));
}

static void test_syntax_error_assignment_outside_a_handler(void) {
    CHECK(fails_with("machine t\nreg x : 0..1 = 0\nx = 1\n",
                     3, "Expect a declaration"));
}

static void test_syntax_error_single_dot_in_range(void) {
    CHECK(fails_with("machine t\n\nreg x : 0.3 = 1\n", 3, "'..'"));
}

static void test_syntax_error_wrong_kind_of_initial_value(void) {
    CHECK(fails_with("machine t\nreg x : 0..3 = true\n",
                     2, "Expect a number"));
    CHECK(fails_with("machine t\nreg x : bool = 1\n",
                     2, "Expect 'true' or 'false'"));
}

static void test_syntax_error_double_equals_in_assignment(void) {
    CHECK(fails_with("machine t\non c {\n  x == 1\n}\n", 3, "Expect '='"));
}

static void test_syntax_error_two_statements_on_one_line(void) {
    CHECK(fails_with("machine t\non c {\n  x = 1\n  y = 2 z = 3\n}\n",
                     4, "between statements"));
}

static void test_syntax_error_else_without_if(void) {
    CHECK(fails_with("machine t\non c {\n  else { x = 1 }\n}\n",
                     3, "Expect a statement"));
}

static void test_syntax_error_deep_inside_nested_blocks(void) {
    CHECK(fails_with("machine t\n"
                     "on c {\n"
                     "  if a {\n"
                     "    if b {\n"
                     "      x = 1 + * 2\n"
                     "    }\n"
                     "  }\n"
                     "}\n", 5, "Unexpected character"));
}

static void test_syntax_error_handler_inside_handler(void) {
    CHECK(fails_with("machine t\non c {\n  on p { }\n}\n",
                     3, "Expect a statement"));
}

static void test_syntax_error_extra_closing_brace(void) {
    CHECK(fails_with("machine t\non c { x = 1 }\n}\n",
                     3, "Expect a declaration"));
}

static void test_syntax_error_single_ampersand_or_bar(void) {
    CHECK(fails_with("machine t\non c {\n  x = a & b\n}\n", 3, "'&&'"));
    CHECK(fails_with("machine t\non c {\n  x = a | b\n}\n", 3, "'||'"));
}

static void test_syntax_error_unterminated_run_string(void) {
    CHECK(fails_with("machine t\n\nrun \"ab\n", 3, "Unterminated string"));
}

static void test_syntax_error_second_run_reports_its_own_line(void) {
    CHECK(fails_with("machine t\nrun \"a\"\n\nrun \"b\"\n",
                     4, "Only one 'run'"));
}

static void test_syntax_error_bad_item_inside_multiline_repeat(void) {
    CHECK(fails_with("machine t\nrun repeat 2 {\n  \"a\"\n  x\n}\n",
                     4, "repeat body"));
}

static void test_syntax_error_only_the_first_error_is_reported(void) {
    CHECK(fails_with("machine t\nreg x : bool = true\n$\nreg y bool\n",
                     3, "Unexpected character"));
    CHECK(fails_with("machine t\non c { x 1 }\non p { y 2 }\n",
                     2, "Expect '='"));
}

static void test_syntax_error_missing_at_end_of_line_blames_that_line(void) {
    CHECK(fails_with("machine t\nreg x : 0..3\n\n\non c { }\n",
                     2, "Expect '='"));
    CHECK(fails_with("machine t\nreg x : bool =\n\non c { }\n",
                     2, "Expect 'true' or 'false'"));
    CHECK(fails_with("machine t\non c {\n  x = (1 + 2\n}\n", 3, "Expect ')'"));
    CHECK(fails_with("machine t\nassert final\n\nrun \"a\"\n",
                     2, "Expect an expression"));
}

static void test_syntax_error_missing_closing_brace_blames_last_code_line(void) {
    CHECK(fails_with("machine t\non c {\n  x = 1\n\n# the end\n",
                     3, "Expect '}'"));
    CHECK(fails_with("machine t\nrun repeat 2 {\n  \"a\"\n\n\n",
                     3, "Expect '}'"));
}

static void test_syntax_error_wrong_token_on_same_line_blames_that_line(void) {
    CHECK(fails_with("machine t\nreg\nx bool = true\n", 3, "Expect ':'"));
}

static void test_syntax_error_missing_pattern_blames_the_match_line(void) {
    CHECK(fails_with("machine t\nmatch m\non a { }\n", 2, "Expect '/' to start"));
    CHECK(fails_with("machine t\nmatch m", 2, "Expect '/' to start"));
    CHECK(fails_with("machine t\nmatch m abc\n", 2, "Expect '/' to start"));
    /* Here the pattern exists, and its own line has the mistake. */
    CHECK(fails_with("machine t\nmatch m\n/ab\n", 3, "Unterminated pattern"));
}

/* ---- nesting limits ---- */

/* Fills `out` with `before`, then `count` copies of `part`, then `after`. */
static void repeat_text(char *out, const char *before, const char *part,
                        int count, const char *after) {
    strcpy(out, before);
    char *end = out + strlen(out);
    for (int i = 0; i < count; i++) {
        strcpy(end, part);
        end += strlen(part);
    }
    strcpy(end, after);
}

static void test_expression_size_limit(void) {
    char source[10 * MAX_EXPRESSION_PARTS];
    Parser parser;
    Program program;

    /* The first 0 and the last 0 are two parts, and each "+0" adds one. */
    repeat_text(source, "machine t\nrun \"a\"\nassert final 0", "+0",
                MAX_EXPRESSION_PARTS - 1, " == 0\n");
    CHECK(fails_with(source, 3, "Expression is too long"));
    repeat_text(source, "machine t\nrun \"a\"\nassert final 0", "+0",
                MAX_EXPRESSION_PARTS - 2, " == 0\n");
    CHECK(parse_source(source, &parser, &program));
    program_free(&program);

    repeat_text(source, "machine t\nassert final ", "!",
                MAX_EXPRESSION_PARTS, "true\n");
    CHECK(fails_with(source, 2, "Expression is too long"));
    repeat_text(source, "machine t\nassert final ", "(",
                MAX_EXPRESSION_PARTS, "true\n");
    CHECK(fails_with(source, 2, "Expression is too long"));
}

static void test_expression_size_starts_again_for_each_expression(void) {
    char source[20 * MAX_EXPRESSION_PARTS];
    Parser parser;
    Program program;
    repeat_text(source, "machine t\nrun \"a\"\n", "assert final true\n",
                MAX_EXPRESSION_PARTS + 1, "");
    CHECK(parse_source(source, &parser, &program));
    program_free(&program);
}

static void test_nested_if_limit(void) {
    char source[20 * MAX_NESTING];
    repeat_text(source, "machine t\non a {\n", "if true { ",
                MAX_NESTING + 1, "");
    CHECK(fails_with(source, 3, "nested too deeply"));
}

static void test_nested_repeat_limit(void) {
    char source[20 * MAX_NESTING];
    repeat_text(source, "machine t\nrun ", "repeat 1 { ", MAX_NESTING + 1, "");
    CHECK(fails_with(source, 2, "nested too deeply"));
}

static void test_nesting_level_goes_down_again(void) {
    /* Many blocks in a row are not nested. */
    char source[20 * MAX_NESTING];
    Parser parser;
    Program program;
    repeat_text(source, "machine t\non a {\n", "if true { }\n",
                MAX_NESTING + 1, "}\n");
    CHECK(parse_source(source, &parser, &program));
    program_free(&program);
    repeat_text(source, "machine t\nrun ", "repeat 1 { \"\" } ",
                MAX_NESTING + 1, "\n");
    CHECK(parse_source(source, &parser, &program));
    program_free(&program);
}

/* ---- symbol table ---- */

/* Parses `source` and builds its symbol table. The caller must free both
 * `program` and `table`, even if this returns false. */
static bool build_table(const char *source, Program *program,
                        SymbolTable *table) {
    Parser parser;
    bool parsed = parse_source(source, &parser, program);
    bool built = symbol_table_build(table, program->decls);
    return parsed && built;
}

static void test_symbol_table_number_register(void) {
    Program program;
    SymbolTable table;
    CHECK(build_table("machine t\nreg credit : 2..5 = 3", &program, &table));
    CHECK(table.count == 1);
    const Symbol *s = symbol_table_find(&table, "credit");
    CHECK(s != NULL);
    if (s != NULL) {
        CHECK(strcmp(s->name, "credit") == 0);
        CHECK(s->type == TYPE_NUMBER);
        CHECK(!s->is_match);
        CHECK(s->low == 2 && s->high == 5);
        CHECK(s->line == 2);
    }
    symbol_table_free(&table);
    program_free(&program);
}

static void test_symbol_table_bool_register(void) {
    Program program;
    SymbolTable table;
    CHECK(build_table("machine t\nreg locked : bool = true", &program, &table));
    const Symbol *s = symbol_table_find(&table, "locked");
    CHECK(s != NULL);
    if (s != NULL) {
        CHECK(s->type == TYPE_BOOL);
        CHECK(!s->is_match);
        CHECK(s->low == 0 && s->high == 1);
    }
    symbol_table_free(&table);
    program_free(&program);
}

static void test_symbol_table_match_is_a_read_only_bool(void) {
    Program program;
    SymbolTable table;
    CHECK(build_table("machine t\nmatch code /.*abc/", &program, &table));
    const Symbol *s = symbol_table_find(&table, "code");
    CHECK(s != NULL);
    if (s != NULL) {
        CHECK(s->type == TYPE_BOOL);
        CHECK(s->is_match);
    }
    symbol_table_free(&table);
    program_free(&program);
}

static void test_symbol_table_keeps_source_order(void) {
    Program program;
    SymbolTable table;
    CHECK(build_table(
        "machine t\nreg b : bool = true\nmatch m /a/\non c { }\n"
        "reg a : 0..1 = 0", &program, &table));
    CHECK(table.count == 3);
    if (table.count == 3) {
        CHECK(strcmp(table.symbols[0].name, "b") == 0);
        CHECK(strcmp(table.symbols[1].name, "m") == 0);
        CHECK(strcmp(table.symbols[2].name, "a") == 0);
    }
    symbol_table_free(&table);
    program_free(&program);
}

static void test_symbol_table_find_unknown_name_returns_null(void) {
    Program program;
    SymbolTable table;
    CHECK(build_table("machine t\nreg credit : 0..1 = 0", &program, &table));
    CHECK(symbol_table_find(&table, "debit") == NULL);
    CHECK(symbol_table_find(&table, "cred") == NULL);    /* only a prefix */
    CHECK(symbol_table_find(&table, "Credit") == NULL);  /* case matters */
    symbol_table_free(&table);
    program_free(&program);
}

static void test_symbol_table_without_registers_is_empty(void) {
    Program program;
    SymbolTable table;
    CHECK(build_table("machine t\non c { }", &program, &table));
    CHECK(table.count == 0);
    CHECK(symbol_table_find(&table, "x") == NULL);
    symbol_table_free(&table);
    program_free(&program);
}

static void test_symbol_table_find_returns_first_of_duplicates(void) {
    Program program;
    SymbolTable table;
    CHECK(build_table("machine t\nreg x : 0..1 = 0\nreg x : bool = true",
                      &program, &table));
    CHECK(table.count == 2);
    const Symbol *s = symbol_table_find(&table, "x");
    CHECK(s != NULL && s->line == 2);
    symbol_table_free(&table);
    program_free(&program);
}

static void test_symbol_table_free_twice_is_safe(void) {
    Program program;
    SymbolTable table;
    CHECK(build_table("machine t\nreg x : 0..1 = 0", &program, &table));
    symbol_table_free(&table);
    CHECK(table.symbols == NULL && table.count == 0);
    symbol_table_free(&table);
    program_free(&program);
}

/* ---- semantic checks ---- */

/* True if `source` parses and passes every semantic check. */
static bool passes_checks(const char *source) {
    Parser parser;
    Program program;
    SemanticError error;
    bool ok = parse_source(source, &parser, &program) &&
              semantic_check(&program, &error);
    program_free(&program);
    return ok;
}

/* True if `source` parses, but the semantic checks fail with an error on
 * `line` whose message contains `message`. Prints the actual result when it
 * does not match. */
static bool check_fails_with(const char *source, int line,
                             const char *message) {
    Parser parser;
    Program program;
    SemanticError error;
    bool parsed = parse_source(source, &parser, &program);
    bool passed = parsed && semantic_check(&program, &error);
    program_free(&program);

    if (!parsed) {
        printf("  expected a semantic error, but it did not parse: %s\n",
               parser.error_message);
        return false;
    }
    if (passed) {
        printf("  expected an error on line %d, but it passed\n", line);
        return false;
    }
    if (error.line != line || strstr(error.message, message) == NULL) {
        printf("  expected line %d: ...%s...\n  but got  line %d: %s\n",
               line, message, error.line, error.message);
        return false;
    }
    return true;
}

static void test_check_accepts_turnstile(void) {
    CHECK(passes_checks(
        "machine turnstile\n"
        "reg credit : 0..1 = 0\n"
        "reg locked : bool = true\n"
        "on c {\n"
        "  if credit == 1 { locked = false; credit = 0 }\n"
        "  else { credit = credit + 1 }\n"
        "}\n"
        "on p { locked = true }\n"
        "run \"ccp\"\n"));
}

static void test_check_accepts_program_without_registers(void) {
    CHECK(passes_checks("machine t\n"));
}

static void test_check_accepts_names_that_only_look_alike(void) {
    CHECK(passes_checks("machine t\n"
                        "reg x : 0..1 = 0\n"
                        "reg X : 0..1 = 0\n"
                        "reg xx : 0..1 = 0\n"));
}

static void test_check_accepts_register_named_like_the_machine(void) {
    CHECK(passes_checks("machine door\nreg door : bool = true\n"));
}

static void test_check_duplicate_reg(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "\n"
                           "reg x : 0..1 = 0\n",
                           4, "'x' is already declared on line 2"));
}

static void test_check_duplicate_reg_with_different_type(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "reg x : bool = true\n", 3, "already declared"));
}

static void test_check_duplicate_between_reg_and_match(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg code : bool = true\n"
                           "match code /ab/\n", 3, "already declared"));
    CHECK(check_fails_with("machine t\n"
                           "match code /ab/\n"
                           "reg code : bool = true\n", 3, "already declared"));
}

static void test_check_duplicate_far_apart(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg a : 0..1 = 0\n"
                           "reg b : 0..1 = 0\n"
                           "on c { a = 1 }\n"
                           "reg a : 0..1 = 0\n",
                           5, "'a' is already declared on line 2"));
}

static void test_check_reports_first_duplicate_only(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg a : 0..1 = 0\n"
                           "reg b : 0..1 = 0\n"
                           "reg b : 0..1 = 0\n"
                           "reg a : 0..1 = 0\n", 4, "'b'"));
}

static void test_check_accepts_initial_value_at_either_end_of_range(void) {
    CHECK(passes_checks("machine t\nreg x : 2..5 = 2\n"));
    CHECK(passes_checks("machine t\nreg x : 2..5 = 5\n"));
}

static void test_check_accepts_range_with_a_single_value(void) {
    CHECK(passes_checks("machine t\nreg x : 3..3 = 3\n"));
}

static void test_check_initial_value_above_range(void) {
    CHECK(check_fails_with("machine t\n\nreg x : 0..3 = 9\n",
                           3, "9 for register 'x' is outside its range 0..3"));
    CHECK(check_fails_with("machine t\nreg x : 0..3 = 4\n",
                           2, "outside its range"));
}

static void test_check_initial_value_below_range(void) {
    CHECK(check_fails_with("machine t\nreg x : 2..5 = 1\n",
                           2, "outside its range 2..5"));
}

static void test_check_backwards_range(void) {
    CHECK(check_fails_with("machine t\nreg x : 5..2 = 3\n",
                           2, "5..2 for register 'x' is backwards"));
}

static void test_check_bad_initial_value_after_good_registers(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg a : 0..1 = 1\n"
                           "reg b : bool = true\n"
                           "match m /a/\n"
                           "reg c : 0..1 = 2\n", 5, "'c'"));
}

static void test_check_duplicate_is_reported_before_bad_initial_value(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 7\n"
                           "reg x : 0..1 = 0\n", 3, "already declared"));
}

static void test_check_accepts_register_declared_after_its_handler(void) {
    CHECK(passes_checks("machine t\non c { x = 1 }\nreg x : 0..1 = 0\n"));
}

static void test_check_accepts_reading_a_match_register(void) {
    CHECK(passes_checks("machine t\n"
                        "reg open : bool = false\n"
                        "match code /ab/\n"
                        "on b { open = code }\n"));
}

static void test_check_undeclared_register_assigned(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "on c {\n"
                           "  x = 1\n"
                           "  y = 1\n"
                           "}\n", 5, "'y' is not declared"));
}

static void test_check_undeclared_register_in_assigned_value(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "on c { x = x + y }\n", 3, "'y' is not declared"));
}

static void test_check_undeclared_register_under_unary_operator(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg a : bool = true\n"
                           "on c { a = !b }\n", 3, "'b' is not declared"));
}

static void test_check_undeclared_register_in_if_condition(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "on c {\n"
                           "  if y == 1 { x = 1 }\n"
                           "}\n", 4, "'y' is not declared"));
}

static void test_check_undeclared_register_in_then_and_else(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "on c {\n"
                           "  if x == 1 {\n"
                           "    y = 1\n"
                           "  }\n"
                           "}\n", 5, "'y' is not declared"));
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "on c {\n"
                           "  if x == 1 { x = 0 }\n"
                           "  else {\n"
                           "    z = 1\n"
                           "  }\n"
                           "}\n", 6, "'z' is not declared"));
}

static void test_check_undeclared_register_in_later_handler(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "on a { x = 1 }\n"
                           "on b { y = 1 }\n", 4, "'y' is not declared"));
}

static void test_check_undeclared_register_in_assert(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "run \"a\"\n"
                           "assert final x == 0\n"
                           "assert final y == 0\n", 5, "'y' is not declared"));
}

static void test_check_undeclared_register_case_matters(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg credit : 0..1 = 0\n"
                           "on c { Credit = 1 }\n",
                           3, "'Credit' is not declared"));
}

static void test_check_undeclared_reports_leftmost_name_first(void) {
    CHECK(check_fails_with("machine t\non c { a = b + d }\n", 2, "'a'"));
    CHECK(check_fails_with("machine t\n"
                           "reg a : 0..1 = 0\n"
                           "on c { a = b + d }\n", 3, "'b'"));
}

/* Registers used by the type tests: numbers x and y, bools a and b, and the
 * match register m. They take up lines 1 to 6, so a handler starts on 7. */
#define TYPE_TEST_REGISTERS     \
    "machine t\n"               \
    "reg x : 0..3 = 0\n"        \
    "reg y : 0..3 = 0\n"        \
    "reg a : bool = true\n"     \
    "reg b : bool = true\n"     \
    "match m /ab/\n"

static void test_check_types_accepts_every_operator(void) {
    CHECK(passes_checks(TYPE_TEST_REGISTERS
                        "on c {\n"
                        "  x = x + y - 1\n"
                        "  x = -y\n"
                        "  a = x < y\n"
                        "  a = x <= y\n"
                        "  a = x > y\n"
                        "  a = x >= y\n"
                        "  a = x == y\n"
                        "  a = x != y\n"
                        "  a = a == b\n"
                        "  a = a != b\n"
                        "  a = a && b || !m\n"
                        "}\n"));
}

static void test_check_types_accepts_nested_expression(void) {
    CHECK(passes_checks(TYPE_TEST_REGISTERS
                        "on c { if (x + 1 == y) == (a || m) { x = 1 } }\n"));
}

static void test_check_types_arithmetic_needs_numbers(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { x = true + 1 }\n",
                           7, "'+' needs a number, but got a bool"));
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { x = x - a }\n",
                           7, "'-' needs a number, but got a bool"));
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { x = -a }\n",
                           7, "'-' needs a number, but got a bool"));
}

static void test_check_types_ordering_needs_numbers(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { a = a < b }\n",
                           7, "'<' needs a number, but got a bool"));
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { a = x >= m }\n",
                           7, "'>=' needs a number, but got a bool"));
}

static void test_check_types_logic_needs_bools(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { a = x && b }\n",
                           7, "'&&' needs a bool, but got a number"));
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { a = a || 1 }\n",
                           7, "'||' needs a bool, but got a number"));
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { a = !x }\n",
                           7, "'!' needs a bool, but got a number"));
}

static void test_check_types_equality_needs_matching_types(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { a = x == true }\n",
                           7, "'==' cannot compare a number with a bool"));
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { a = a != 1 }\n",
                           7, "'!=' cannot compare a bool with a number"));
}

static void test_check_types_chained_comparison_is_an_error(void) {
    /* 1 < x < 3 means (1 < x) < 3, which compares a bool with a number */
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { a = 1 < x < 3 }\n",
                           7, "'<' needs a number, but got a bool"));
}

static void test_check_types_if_condition_must_be_bool(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c {\n  if x { y = 1 }\n}\n",
                           8, "'if' needs a bool, but got a number"));
}

static void test_check_types_assert_must_be_bool(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS
                           "run \"c\"\nassert final x + 1\n",
                           8, "'assert' needs a bool, but got a number"));
}

static void test_check_types_assignment_must_match_register(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { x = true }\n",
                           7, "Cannot assign a bool to number register 'x'"));
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { a = 1 }\n",
                           7, "Cannot assign a number to bool register 'a'"));
}

static void test_check_types_match_register_is_read_only(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS "on c { m = true }\n",
                           7, "'m' is a match register"));
}

static void test_check_types_error_inside_nested_blocks(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS
                           "on c {\n"
                           "  if a {\n"
                           "    x = 1\n"
                           "  } else {\n"
                           "    if b {\n"
                           "      x = false\n"
                           "    }\n"
                           "  }\n"
                           "}\n", 12, "Cannot assign a bool"));
}

static void test_check_undeclared_is_reported_before_wrong_type(void) {
    CHECK(check_fails_with(TYPE_TEST_REGISTERS
                           "on c {\n  x = true\n  z = 1\n}\n",
                           9, "'z' is not declared"));
}

static void test_check_accepts_handlers_for_first_and_last_letter(void) {
    CHECK(passes_checks("machine t\non a { }\non z { }\n"));
}

static void test_check_handler_uppercase_letter(void) {
    CHECK(check_fails_with("machine t\n\non Z { }\n",
                           3, "'Z' is not a lowercase letter"));
}

static void test_check_handler_more_than_one_letter(void) {
    CHECK(check_fails_with("machine t\non ab { }\n",
                           2, "'ab' is not a lowercase letter"));
}

static void test_check_handler_digit(void) {
    CHECK(check_fails_with("machine t\non 5 { }\n",
                           2, "'5' is not a lowercase letter"));
}

static void test_check_duplicate_handler(void) {
    CHECK(check_fails_with("machine t\n"
                           "on c { }\n"
                           "on p { }\n"
                           "on c { }\n",
                           4, "'c' already has a handler on line 2"));
}

static void test_check_bad_handler_letter_is_reported_before_its_body(void) {
    CHECK(check_fails_with("machine t\non Z {\n  y = 1\n}\n",
                           2, "'Z' is not a lowercase letter"));
}

static void test_check_accepts_run_without_assert(void) {
    CHECK(passes_checks("machine t\nrun \"abz\"\n"));
}

static void test_check_accepts_assert_above_its_run(void) {
    CHECK(passes_checks("machine t\n"
                        "reg x : 0..1 = 0\n"
                        "assert final x == 0\n"
                        "run \"a\"\n"));
}

static void test_check_accepts_empty_run_string(void) {
    CHECK(passes_checks("machine t\nrun \"\"\n"));
}

static void test_check_accepts_run_letter_without_a_handler(void) {
    CHECK(passes_checks("machine t\non a { }\nrun \"ab\"\n"));
}

static void test_check_run_string_with_bad_character(void) {
    CHECK(check_fails_with("machine t\nrun \"abC\"\n",
                           2, "\"abC\" may only contain lowercase letters"));
    CHECK(check_fails_with("machine t\nrun \"a1\"\n",
                           2, "may only contain lowercase letters"));
    CHECK(check_fails_with("machine t\nrun \"a b\"\n",
                           2, "may only contain lowercase letters"));
}

static void test_check_run_bad_string_on_a_later_line(void) {
    CHECK(check_fails_with("machine t\nrun \"ab\"\n    \"cd\"\n    \"E\"\n",
                           4, "\"E\" may only contain"));
}

static void test_check_run_bad_string_inside_nested_repeat(void) {
    CHECK(check_fails_with("machine t\n"
                           "run repeat 2 {\n"
                           "  \"a\"\n"
                           "  repeat 3 {\n"
                           "    \"B\"\n"
                           "  }\n"
                           "}\n", 5, "\"B\" may only contain"));
}

static void test_check_run_bad_string_after_a_repeat(void) {
    CHECK(check_fails_with("machine t\nrun repeat 2 { \"a\" }\n\"B\"\n",
                           3, "\"B\" may only contain"));
}

static void test_check_assert_without_run(void) {
    CHECK(check_fails_with("machine t\n"
                           "reg x : 0..1 = 0\n"
                           "assert final x == 0\n"
                           "assert final x == 1\n",
                           3, "'assert' needs a 'run' line"));
}

/* ---- states ---- */

/* Parses `source` and creates its initial state. The caller must free
 * `state`, even if this returns false. */
static bool build_state(const char *source, State *state) {
    Parser parser;
    Program program;
    bool parsed = parse_source(source, &parser, &program);
    bool built = state_init(state, program.decls, 0);
    program_free(&program);
    return parsed && built;
}

static void test_state_init_uses_initial_values_in_order(void) {
    State state;
    CHECK(build_state("machine t\n"
                      "reg a : 0..5 = 3\n"
                      "reg b : bool = true\n"
                      "reg c : bool = false\n", &state));
    CHECK(state.count == 3);
    if (state.count == 3) {
        CHECK(state.values[0] == 3);
        CHECK(state.values[1] == 1);
        CHECK(state.values[2] == 0);
    }
    state_free(&state);
}

static void test_state_init_keeps_a_slot_for_match_registers(void) {
    State state;
    CHECK(build_state("machine t\nmatch m /ab/\nreg x : 0..5 = 4\n", &state));
    CHECK(state.count == 2);
    if (state.count == 2) {
        CHECK(state.values[0] == 0);
        CHECK(state.values[1] == 4);
    }
    state_free(&state);
}

static void test_state_equals_compares_every_value(void) {
    const char *source = "machine t\nreg a : 0..5 = 1\nreg b : 0..5 = 2\n";
    State first;
    State second;
    CHECK(build_state(source, &first));
    CHECK(build_state(source, &second));
    CHECK(state_equals(&first, &second));
    if (second.count == 2) {
        second.values[1] = 3;  /* only the last value differs */
        CHECK(!state_equals(&first, &second));
        second.values[1] = 2;
        second.values[0] = 0;  /* only the first value differs */
        CHECK(!state_equals(&first, &second));
    }
    state_free(&first);
    state_free(&second);
}

static void test_state_copy_is_independent(void) {
    State original;
    State copy;
    CHECK(build_state("machine t\nreg a : 0..5 = 1\n", &original));
    CHECK(state_copy(&copy, &original));
    CHECK(state_equals(&original, &copy));
    if (copy.count == 1) {
        copy.values[0] = 5;
        CHECK(original.values[0] == 1);  /* the original did not change */
    }
    state_free(&copy);
    state_free(&original);
}

static void test_state_without_registers(void) {
    State state;
    State copy;
    CHECK(build_state("machine t\non a { }\n", &state));
    CHECK(state.count == 0);
    CHECK(state_copy(&copy, &state));
    CHECK(state_equals(&state, &copy));
    state_free(&copy);
    state_free(&state);
}

/* ---- evaluating expressions ---- */

/* Evaluates `expression` using the initial values of these registers. */
static long long evaluate_source(const char *expression) {
    Parser parser;
    Program program;
    SymbolTable table;
    State state;
    long long result = -999;  /* no test expects this value */

    bool ready = parse_source("machine t\n"
                              "reg x : 0..9 = 3\n"
                              "reg yes : bool = true\n"
                              "reg no : bool = false\n"
                              "reg y : 0..9 = 5\n", &parser, &program);
    ready = symbol_table_build(&table, program.decls) && ready;
    ready = state_init(&state, program.decls, 0) && ready;

    Expr *expr = parse_expr_source(expression, &parser);
    if (ready && expr != NULL) {
        result = evaluate_expr(expr, &table, &state);
    }

    expr_free(expr);
    state_free(&state);
    symbol_table_free(&table);
    program_free(&program);
    return result;
}

static void test_evaluate_literals_and_registers(void) {
    CHECK(evaluate_source("42") == 42);
    CHECK(evaluate_source("true") == 1);
    CHECK(evaluate_source("false") == 0);
    CHECK(evaluate_source("x") == 3);    /* first register */
    CHECK(evaluate_source("yes") == 1);
    CHECK(evaluate_source("no") == 0);
    CHECK(evaluate_source("y") == 5);    /* last register */
}

static void test_evaluate_arithmetic(void) {
    CHECK(evaluate_source("x + 1") == 4);
    CHECK(evaluate_source("x - y") == -2);
    CHECK(evaluate_source("-x") == -3);
    CHECK(evaluate_source("10 - 3 - 2") == 5);    /* (10 - 3) - 2 */
    CHECK(evaluate_source("10 - (3 - 2)") == 9);
    CHECK(evaluate_source("x + 100") == 103);     /* not wrapped here */
}

static void test_evaluate_comparisons(void) {
    /* Each operator with a smaller, an equal and a larger left side. */
    CHECK(evaluate_source("x == 2") == 0);
    CHECK(evaluate_source("x == 3") == 1);
    CHECK(evaluate_source("x != 2") == 1);
    CHECK(evaluate_source("x != 3") == 0);
    CHECK(evaluate_source("x < 4") == 1);
    CHECK(evaluate_source("x < 3") == 0);
    CHECK(evaluate_source("x < 2") == 0);
    CHECK(evaluate_source("x <= 4") == 1);
    CHECK(evaluate_source("x <= 3") == 1);
    CHECK(evaluate_source("x <= 2") == 0);
    CHECK(evaluate_source("x > 4") == 0);
    CHECK(evaluate_source("x > 3") == 0);
    CHECK(evaluate_source("x > 2") == 1);
    CHECK(evaluate_source("x >= 4") == 0);
    CHECK(evaluate_source("x >= 3") == 1);
    CHECK(evaluate_source("x >= 2") == 1);
}

static void test_evaluate_logic(void) {
    CHECK(evaluate_source("yes && yes") == 1);
    CHECK(evaluate_source("yes && no") == 0);
    CHECK(evaluate_source("no && yes") == 0);
    CHECK(evaluate_source("no && no") == 0);
    CHECK(evaluate_source("yes || yes") == 1);
    CHECK(evaluate_source("yes || no") == 1);
    CHECK(evaluate_source("no || yes") == 1);
    CHECK(evaluate_source("no || no") == 0);
    CHECK(evaluate_source("!yes") == 0);
    CHECK(evaluate_source("!no") == 1);
    CHECK(evaluate_source("yes == no") == 0);
    CHECK(evaluate_source("x + 1 == 4 && !no") == 1);
}

static void test_wrap_to_range(void) {
    CHECK(wrap_to_range(0, 0, 3) == 0);   /* already inside */
    CHECK(wrap_to_range(3, 0, 3) == 3);
    CHECK(wrap_to_range(4, 0, 3) == 0);   /* one above the top */
    CHECK(wrap_to_range(-1, 0, 3) == 3);  /* one below the bottom */
    CHECK(wrap_to_range(-4, 0, 3) == 0);  /* exactly one lap down */
    CHECK(wrap_to_range(9, 0, 3) == 1);   /* more than one lap up */
    CHECK(wrap_to_range(-9, 0, 3) == 3);  /* more than one lap down */
}

static void test_wrap_to_range_that_does_not_start_at_zero(void) {
    CHECK(wrap_to_range(5, 2, 5) == 5);
    CHECK(wrap_to_range(6, 2, 5) == 2);
    CHECK(wrap_to_range(1, 2, 5) == 5);
    CHECK(wrap_to_range(0, 2, 5) == 4);
    CHECK(wrap_to_range(8, 7, 7) == 7);   /* only one value fits */
}

/* ---- running handlers ---- */

/* Starts `source` in its initial state, reads every letter of `input`, and
 * returns true if the registers end up holding `expected`, which has one
 * value per register. Also checks that no step changes the state before it. */
static bool ends_with(const char *source, const char *input,
                      const int *expected) {
    Parser parser;
    Program program;
    SymbolTable table;
    MatcherList matchers;
    State state;
    State before;
    SemanticError error;

    bool ok = parse_source(source, &parser, &program);
    ok = ok && semantic_check(&program, &error);
    ok = symbol_table_build(&table, program.decls) && ok;
    ok = matcher_list_build(&matchers, program.decls) && ok;
    ok = state_init(&state, program.decls, matchers.node_count) && ok;
    if (ok) {
        matcher_list_start(&matchers, &state);
    }

    for (const char *c = input; ok && *c != '\0'; c++) {
        State next;
        ok = state_copy(&before, &state);
        ok = find_next_state(&next, &state, *c, &program, &table,
                             &matchers) && ok;
        ok = ok && state_equals(&before, &state);
        state_free(&before);
        state_free(&state);
        state = next;  /* `state` now owns the values of `next` */
    }
    for (int i = 0; ok && i < state.count; i++) {
        ok = state.values[i] == expected[i];
    }

    state_free(&state);
    matcher_list_free(&matchers);
    symbol_table_free(&table);
    program_free(&program);
    return ok;
}

#define TURNSTILE                                               \
    "machine turnstile\n"                                       \
    "reg credit : 0..1 = 0\n"                                   \
    "reg locked : bool = true\n"                                \
    "on c {\n"                                                  \
    "  if credit == 1 { locked = false; credit = 0 }\n"         \
    "  else { credit = credit + 1 }\n"                          \
    "}\n"                                                       \
    "on p { locked = true }\n"

static void test_next_state_turnstile(void) {
    /* Every transition of the turnstile, as {credit, locked}. */
    CHECK(ends_with(TURNSTILE, "", (int[]){0, 1}));      /* state 0 */
    CHECK(ends_with(TURNSTILE, "c", (int[]){1, 1}));     /* 0:c>1 */
    CHECK(ends_with(TURNSTILE, "p", (int[]){0, 1}));     /* 0:p>0 */
    CHECK(ends_with(TURNSTILE, "cc", (int[]){0, 0}));    /* 1:c>2 */
    CHECK(ends_with(TURNSTILE, "cp", (int[]){1, 1}));    /* 1:p>1 */
    CHECK(ends_with(TURNSTILE, "ccc", (int[]){1, 0}));   /* 2:c>3 */
    CHECK(ends_with(TURNSTILE, "ccp", (int[]){0, 1}));   /* 2:p>0 */
    CHECK(ends_with(TURNSTILE, "cccc", (int[]){0, 0}));  /* 3:c>2 */
    CHECK(ends_with(TURNSTILE, "cccp", (int[]){1, 1}));  /* 3:p>1 */
}

static void test_next_state_letter_without_a_handler(void) {
    CHECK(ends_with(TURNSTILE, "z", (int[]){0, 1}));
    CHECK(ends_with(TURNSTILE, "czc", (int[]){0, 0}));
}

static void test_next_state_empty_handler(void) {
    CHECK(ends_with("machine t\nreg x : 0..3 = 2\non a { }\n", "a",
                    (int[]){2}));
}

static void test_next_state_assignment_wraps(void) {
    const char *source = "machine t\n"
                         "reg x : 2..5 = 5\n"
                         "on u { x = x + 1 }\n"
                         "on d { x = x - 1 }\n";
    CHECK(ends_with(source, "u", (int[]){2}));
    CHECK(ends_with(source, "ud", (int[]){5}));
    CHECK(ends_with(source, "d", (int[]){4}));
}

static void test_next_state_runs_statements_in_order(void) {
    /* y gets the new x, not the old one. */
    CHECK(ends_with("machine t\n"
                    "reg x : 0..9 = 1\n"
                    "reg y : 0..9 = 0\n"
                    "on a { x = x + 1; y = x }\n", "a", (int[]){2, 2}));
}

static void test_next_state_if_without_else(void) {
    const char *source = "machine t\n"
                         "reg x : 0..9 = 0\n"
                         "reg y : 0..9 = 0\n"
                         "on a { if x == 1 { y = 5 }; x = x + 1 }\n";
    CHECK(ends_with(source, "a", (int[]){1, 0}));   /* condition false */
    CHECK(ends_with(source, "aa", (int[]){2, 5}));  /* condition true */
}

static void test_next_state_nested_if(void) {
    const char *source = "machine t\n"
                         "reg x : 0..2 = 0\n"
                         "reg y : 0..9 = 0\n"
                         "on a {\n"
                         "  if x < 2 {\n"
                         "    if x == 0 { y = 1 } else { y = 2 }\n"
                         "  } else { y = 3 }\n"
                         "  x = x + 1\n"
                         "}\n";
    CHECK(ends_with(source, "a", (int[]){1, 1}));
    CHECK(ends_with(source, "aa", (int[]){2, 2}));
    CHECK(ends_with(source, "aaa", (int[]){0, 3}));
}

/* ---- the alphabet ---- */

/* True if the letters collected from `source` are exactly `expected`. */
static bool has_alphabet(const char *source, const char *expected) {
    Parser parser;
    Program program;
    SemanticError error;
    char letters[ALPHABET_SIZE + 1];

    bool ok = parse_source(source, &parser, &program) &&
              semantic_check(&program, &error);
    if (ok) {
        alphabet_collect(letters, &program);
        ok = strcmp(letters, expected) == 0;
    }
    program_free(&program);
    return ok;
}

static void test_alphabet_from_handlers_is_sorted(void) {
    CHECK(has_alphabet("machine t\non p { }\non c { }\n", "cp"));
}

static void test_alphabet_from_run_line(void) {
    CHECK(has_alphabet("machine t\nrun \"hello\"\n", "ehlo"));
}

static void test_alphabet_combines_handlers_and_run(void) {
    /* c is in both, p only has a handler, b is only in the run line. */
    CHECK(has_alphabet("machine t\non p { }\non c { }\nrun \"cb\"\n", "bcp"));
}

static void test_alphabet_looks_inside_nested_repeats(void) {
    CHECK(has_alphabet("machine t\n"
                       "run \"d\" repeat 2 { \"c\" repeat 3 { \"b\" } } \"a\"\n",
                       "abcd"));
}

static void test_alphabet_can_be_empty_or_full(void) {
    CHECK(has_alphabet("machine t\n", ""));
    CHECK(has_alphabet("machine t\nrun \"zyxwvutsrqponmlkjihgfedcba\"\n",
                       "abcdefghijklmnopqrstuvwxyz"));
}

/* ---- finding every state ---- */

/* Parses, checks and builds the machine for `source`. The caller must free
 * `machine`, even if this returns false. */
static bool build_machine(const char *source, Machine *machine) {
    Parser parser;
    Program program;
    SemanticError error;
    *machine = (Machine){0};

    bool ok = parse_source(source, &parser, &program) &&
              semantic_check(&program, &error) &&
              machine_build(machine, &program) == MACHINE_OK;
    program_free(&program);
    return ok;
}

/* True if the machine for `source` has exactly the transitions in
 * `expected`, in the same order, written like "0:c>1 0:p>0 ". */
static bool has_transitions(const char *source, const char *expected) {
    Machine machine;
    char actual[1000] = "";
    size_t length = 0;

    bool ok = build_machine(source, &machine);
    for (int i = 0; i < machine.transition_count; i++) {
        const Transition *t = &machine.transitions[i];
        if (length < sizeof(actual)) {
            length += (size_t)snprintf(actual + length,
                                       sizeof(actual) - length, "%d:%c>%d ",
                                       t->from, t->letter, t->to);
        }
    }
    machine_free(&machine);
    return ok && strcmp(actual, expected) == 0;
}

static void test_machine_turnstile_transitions(void) {
    /* The output the handout expects. */
    CHECK(has_transitions(TURNSTILE, "0:c>1 0:p>0 1:c>2 1:p>1 "
                                     "2:c>3 2:p>0 3:c>2 3:p>1 "));
}

static void test_machine_turnstile_states(void) {
    const int expected[4][2] = {{0, 1}, {1, 1}, {0, 0}, {1, 0}};
    Machine machine;
    CHECK(build_machine(TURNSTILE, &machine));
    CHECK(machine.state_count == 4);
    if (machine.state_count == 4) {
        for (int i = 0; i < 4; i++) {
            CHECK(machine.states[i].values[0] == expected[i][0]);
            CHECK(machine.states[i].values[1] == expected[i][1]);
        }
    }
    machine_free(&machine);
}

static void test_machine_numbers_states_by_letter_order(void) {
    /* `b` is written first, but `a` is tried first, so x=1 is state 1. */
    CHECK(has_transitions("machine t\n"
                          "reg x : 0..2 = 0\n"
                          "on b { x = 2 }\n"
                          "on a { x = 1 }\n",
                          "0:a>1 0:b>2 1:a>1 1:b>2 2:a>1 2:b>2 "));
}

static void test_machine_finishes_a_state_before_the_next(void) {
    /* State 0 finds both 1 and 2 before state 1 finds 3. */
    CHECK(has_transitions("machine t\n"
                          "reg x : 0..3 = 0\n"
                          "on a { if x == 0 { x = 1 } else { x = 3 } }\n"
                          "on b { x = 2 }\n",
                          "0:a>1 0:b>2 1:a>3 1:b>2 "
                          "2:a>3 2:b>2 3:a>3 3:b>2 "));
}

static void test_machine_counter_wraps_back_to_the_start(void) {
    CHECK(has_transitions("machine t\nreg x : 0..3 = 0\non a { x = x + 1 }\n",
                          "0:a>1 1:a>2 2:a>3 3:a>0 "));
}

static void test_machine_leaves_out_unreachable_states(void) {
    /* x can hold 0 to 9, but only 5 and 7 ever happen. */
    CHECK(has_transitions("machine t\nreg x : 0..9 = 5\non a { x = 7 }\n",
                          "0:a>1 1:a>1 "));
}

static void test_machine_letter_without_a_handler(void) {
    CHECK(has_transitions("machine t\n"
                          "reg x : 0..1 = 0\n"
                          "on a { x = 1 }\n"
                          "run \"az\"\n",
                          "0:a>1 0:z>0 1:a>1 1:z>1 "));
}

static void test_machine_without_registers_or_letters(void) {
    CHECK(has_transitions("machine t\non a { }\n", "0:a>0 "));

    Machine machine;
    CHECK(build_machine("machine t\nreg x : 0..3 = 2\n", &machine));
    CHECK(machine.state_count == 1);  /* the initial state always exists */
    CHECK(machine.transition_count == 0);
    machine_free(&machine);
}

static void test_machine_with_exactly_100_transitions(void) {
    Machine machine;
    /* 100 states with 1 letter */
    CHECK(build_machine("machine t\nreg x : 0..99 = 0\non a { x = x + 1 }\n",
                        &machine));
    CHECK(machine.state_count == 100);
    CHECK(machine.transition_count == 100);
    machine_free(&machine);

    /* 50 states with 2 letters */
    CHECK(build_machine("machine t\nreg x : 0..49 = 0\n"
                        "on a { x = x + 1 }\non b { }\n", &machine));
    CHECK(machine.state_count == 50);
    CHECK(machine.transition_count == 100);
    machine_free(&machine);
}

/* True if building the machine for `source` stops at the transition limit
 * and leaves the machine empty. */
static bool is_too_large(const char *source) {
    Parser parser;
    Program program;
    SemanticError error;
    Machine machine;

    bool ok = parse_source(source, &parser, &program) &&
              semantic_check(&program, &error);
    if (ok) {
        ok = machine_build(&machine, &program) == MACHINE_TOO_LARGE &&
             machine.state_count == 0 && machine.transition_count == 0;
        machine_free(&machine);
    }
    program_free(&program);
    return ok;
}

static void test_machine_over_the_transition_limit(void) {
    /* 101 states with 1 letter, then 51 states with 2 letters */
    CHECK(is_too_large("machine t\nreg x : 0..100 = 0\non a { x = x + 1 }\n"));
    CHECK(is_too_large("machine t\nreg x : 0..50 = 0\n"
                       "on a { x = x + 1 }\non b { }\n"));
    /* A huge machine must stop early instead of searching for all of it. */
    CHECK(is_too_large("machine t\nreg x : 0..1000000 = 0\n"
                       "reg y : 0..1000000 = 0\n"
                       "on a { x = x + 1 }\non b { y = y + 1 }\n"));
}

static void test_machine_large_range_with_few_states(void) {
    /* Only states that are reached count, not the size of the range. */
    CHECK(has_transitions("machine t\nreg x : 0..1000000 = 5\n"
                          "on a { x = 7 }\n", "0:a>1 1:a>1 "));
}

/* ---- output files ---- */

#define OUTPUT_BUFFER_SIZE 1000

/* Compiles `source` and stores what would go in the .fsm and .inputs files. */
static bool write_to_buffers(const char *source, char fsm[OUTPUT_BUFFER_SIZE],
                             char inputs[OUTPUT_BUFFER_SIZE]) {
    Parser parser;
    Program program;
    Machine machine;
    fsm[0] = '\0';
    inputs[0] = '\0';

    bool ok = build_machine(source, &machine);
    ok = parse_source(source, &parser, &program) && ok;
    FILE *fsm_file = tmpfile();
    FILE *inputs_file = tmpfile();
    char *letters = run_line_expand(program.run);
    ok = ok && fsm_file != NULL && inputs_file != NULL && letters != NULL;
    if (ok) {
        write_fsm(&machine, fsm_file);
        rewind(fsm_file);
        fsm[fread(fsm, 1, OUTPUT_BUFFER_SIZE - 1, fsm_file)] = '\0';

        write_inputs(letters, inputs_file);
        rewind(inputs_file);
        inputs[fread(inputs, 1, OUTPUT_BUFFER_SIZE - 1, inputs_file)] = '\0';
    }

    if (fsm_file != NULL) {
        fclose(fsm_file);
    }
    if (inputs_file != NULL) {
        fclose(inputs_file);
    }
    free(letters);
    machine_free(&machine);
    program_free(&program);
    return ok;
}

static void test_write_turnstile(void) {
    char fsm[OUTPUT_BUFFER_SIZE];
    char inputs[OUTPUT_BUFFER_SIZE];
    CHECK(write_to_buffers(TURNSTILE "run \"ccp\"\n", fsm, inputs));
    CHECK(strcmp(fsm, "0:c>1\n0:p>0\n1:c>2\n1:p>1\n"
                      "2:c>3\n2:p>0\n3:c>2\n3:p>1\n") == 0);
    CHECK(strcmp(inputs, "c\nc\np\n") == 0);
}

static void test_write_inputs_joins_run_strings(void) {
    char fsm[OUTPUT_BUFFER_SIZE];
    char inputs[OUTPUT_BUFFER_SIZE];
    CHECK(write_to_buffers("machine t\nrun \"ab\" \"\" \"c\"\n", fsm, inputs));
    CHECK(strcmp(inputs, "a\nb\nc\n") == 0);
}

static void test_write_nothing_without_letters_or_run(void) {
    char fsm[OUTPUT_BUFFER_SIZE];
    char inputs[OUTPUT_BUFFER_SIZE];
    CHECK(write_to_buffers("machine t\n", fsm, inputs));
    CHECK(strcmp(fsm, "") == 0);
    CHECK(strcmp(inputs, "") == 0);
}

/* True if the .map file for `source` would be exactly `expected`. */
static bool has_map(const char *source, const char *expected) {
    Parser parser;
    Program program;
    Machine machine;
    char actual[OUTPUT_BUFFER_SIZE] = "";

    bool ok = build_machine(source, &machine);
    ok = parse_source(source, &parser, &program) && ok;
    FILE *file = tmpfile();
    ok = ok && file != NULL;
    if (ok) {
        write_map(&machine, program.decls, file);
        rewind(file);
        actual[fread(actual, 1, OUTPUT_BUFFER_SIZE - 1, file)] = '\0';
    }

    if (file != NULL) {
        fclose(file);
    }
    machine_free(&machine);
    program_free(&program);
    return ok && strcmp(actual, expected) == 0;
}

static void test_write_map_turnstile(void) {
    /* The output the handout expects. */
    CHECK(has_map(TURNSTILE, "0 credit=0 locked=true\n"
                             "1 credit=1 locked=true\n"
                             "2 credit=0 locked=false\n"
                             "3 credit=1 locked=false\n"));
}

static void test_write_map_uses_declaration_order(void) {
    CHECK(has_map("machine t\n"
                  "reg z : bool = false\n"
                  "reg a : 0..20 = 15\n"
                  "reg m : 0..1 = 1\n", "0 z=false a=15 m=1\n"));
}

static void test_write_map_match_register_is_a_bool(void) {
    /* before any input, after "a", and after anything longer */
    CHECK(has_map("machine t\nmatch m /a/\n",
                  "0 m=false\n1 m=true\n2 m=false\n"));
}

static void test_write_map_without_registers(void) {
    CHECK(has_map("machine t\non a { }\n", "0\n"));
}

/* True if the .dot file for `source` would be exactly `expected`. */
static bool has_dot(const char *source, const char *expected) {
    Parser parser;
    Program program;
    Machine machine;
    char actual[OUTPUT_BUFFER_SIZE] = "";

    bool ok = build_machine(source, &machine);
    ok = parse_source(source, &parser, &program) && ok;
    FILE *file = tmpfile();
    ok = ok && file != NULL;
    if (ok) {
        write_dot(&machine, &program, file);
        rewind(file);
        actual[fread(actual, 1, OUTPUT_BUFFER_SIZE - 1, file)] = '\0';
    }

    if (file != NULL) {
        fclose(file);
    }
    machine_free(&machine);
    program_free(&program);
    return ok && strcmp(actual, expected) == 0;
}

static void test_write_dot_turnstile(void) {
    /* \\n is a backslash and an n, which Graphviz draws as a new line. */
    CHECK(has_dot(TURNSTILE,
                  "digraph \"turnstile\" {\n"
                  "  0 [label=\"0\\ncredit=0\\nlocked=true\"];\n"
                  "  1 [label=\"1\\ncredit=1\\nlocked=true\"];\n"
                  "  2 [label=\"2\\ncredit=0\\nlocked=false\"];\n"
                  "  3 [label=\"3\\ncredit=1\\nlocked=false\"];\n"
                  "  0 -> 1 [label=\"c\"];\n"
                  "  0 -> 0 [label=\"p\"];\n"
                  "  1 -> 2 [label=\"c\"];\n"
                  "  1 -> 1 [label=\"p\"];\n"
                  "  2 -> 3 [label=\"c\"];\n"
                  "  2 -> 0 [label=\"p\"];\n"
                  "  3 -> 2 [label=\"c\"];\n"
                  "  3 -> 1 [label=\"p\"];\n"
                  "}\n"));
}

static void test_write_dot_without_registers_or_letters(void) {
    CHECK(has_dot("machine t\n", "digraph \"t\" {\n"
                                 "  0 [label=\"0\"];\n"
                                 "}\n"));
}

/* ---- expanding the run line ---- */

/* True if the run line of `source` expands to exactly `expected`. */
static bool expands_to(const char *source, const char *expected) {
    Parser parser;
    Program program;
    SemanticError error;
    char *letters = NULL;

    bool ok = parse_source(source, &parser, &program) &&
              semantic_check(&program, &error);
    if (ok) {
        letters = run_line_expand(program.run);
    }
    ok = letters != NULL && strcmp(letters, expected) == 0 &&
         run_line_length(program.run) == (long long)strlen(expected);
    free(letters);
    program_free(&program);
    return ok;
}

static void test_expand_handout_example(void) {
    CHECK(expands_to("machine t\nrun \"c\" repeat 2 { \"cp\" } \"p\"\n",
                     "ccpcpp"));
}

static void test_expand_without_repeat(void) {
    CHECK(expands_to("machine t\nrun \"ab\" \"\" \"c\"\n", "abc"));
    CHECK(expands_to("machine t\nrun \"\"\n", ""));
    CHECK(expands_to("machine t\n", ""));  /* no run line */
}

static void test_expand_nested_repeats(void) {
    CHECK(expands_to("machine t\n"
                     "run repeat 2 { \"a\" repeat 3 { \"b\" } \"c\" }\n",
                     "abbbcabbbc"));
}

static void test_expand_repeat_once_or_never(void) {
    CHECK(expands_to("machine t\nrun \"a\" repeat 1 { \"b\" } \"c\"\n",
                     "abc"));
    CHECK(expands_to("machine t\nrun \"a\" repeat 0 { \"b\" } \"c\"\n",
                     "ac"));
}

static void test_check_run_line_length_limit(void) {
    /* Exactly the limit is allowed, and one more letter is not. */
    CHECK(passes_checks("machine t\nrun repeat 1000000 { \"a\" }\n"));
    CHECK(check_fails_with("machine t\n\nrun repeat 1000000 { \"a\" } \"b\"\n",
                           3, "more than 1000000 letters"));
}

static void test_check_run_line_length_does_not_overflow(void) {
    CHECK(check_fails_with(
        "machine t\n"
        "run repeat 1000000 { repeat 1000000 { repeat 1000000 {\n"
        "    repeat 1000000 { \"a\" } } } }\n",
        2, "more than 1000000 letters"));
}

static void test_expand_huge_repeat_of_nothing(void) {
    /* This must finish quickly instead of looping 10^18 times. */
    CHECK(expands_to("machine t\n"
                     "run repeat 1000000 { repeat 1000000 {\n"
                     "    repeat 1000000 { \"\" } } }\n", ""));
}

/* ---- asserts ---- */

/* Runs `source` and checks its asserts. Returns the line of the first one
 * that is false, 0 if all are true, or -1 if anything else goes wrong. */
static int failed_assert_line(const char *source) {
    Parser parser;
    Program program;
    Machine machine;
    const Assertion *failed = NULL;
    int line = -1;

    bool ok = build_machine(source, &machine);
    ok = parse_source(source, &parser, &program) && ok;
    char *letters = run_line_expand(program.run);
    if (ok && letters != NULL) {
        int final_state = find_final_state(&machine, letters);
        switch (check_asserts(&program, &machine, final_state, &failed)) {
            case ASSERTS_TRUE:          line = 0; break;
            case ASSERTS_FALSE:         line = failed->line; break;
            case ASSERTS_OUT_OF_MEMORY: break;
        }
    }
    free(letters);
    machine_free(&machine);
    program_free(&program);
    return line;
}

static void test_final_state_follows_the_letters(void) {
    Machine machine;
    CHECK(build_machine(TURNSTILE, &machine));
    if (machine.state_count == 4) {
        CHECK(find_final_state(&machine, "") == 0);
        CHECK(find_final_state(&machine, "c") == 1);
        CHECK(find_final_state(&machine, "cc") == 2);
        CHECK(find_final_state(&machine, "ccc") == 3);
        CHECK(find_final_state(&machine, "ccp") == 0);
    }
    machine_free(&machine);
}

static void test_assert_true_at_the_end(void) {
    CHECK(failed_assert_line(TURNSTILE "run \"ccp\"\n"
                             "assert final locked == true\n"
                             "assert final credit == 0 && locked\n") == 0);
}

static void test_assert_reports_the_first_false_one(void) {
    /* The turnstile is 8 lines, so the asserts are on lines 10 to 12. */
    CHECK(failed_assert_line(TURNSTILE "run \"ccp\"\n"
                             "assert final locked\n"
                             "assert final credit == 1\n"
                             "assert final !locked\n") == 11);
}

static void test_assert_looks_at_the_end_not_the_middle(void) {
    /* x is 1 after the first a, but 2 at the end. */
    const char *source = "machine t\nreg x : 0..3 = 0\non a { x = x + 1 }\n";
    char program[200];
    snprintf(program, sizeof(program), "%srun \"aa\"\nassert final x == 2\n",
             source);
    CHECK(failed_assert_line(program) == 0);
    snprintf(program, sizeof(program), "%srun \"aa\"\nassert final x == 1\n",
             source);
    CHECK(failed_assert_line(program) == 5);
}

static void test_assert_with_repeat_and_empty_run(void) {
    /* 10 steps through 0, 1, 2 and 3 end at 2. */
    CHECK(failed_assert_line("machine t\nreg x : 0..3 = 0\n"
                             "on a { x = x + 1 }\n"
                             "run repeat 10 { \"a\" }\n"
                             "assert final x == 2\n") == 0);
    CHECK(failed_assert_line("machine t\nreg x : 0..3 = 3\nrun \"\"\n"
                             "assert final x == 3\n") == 0);
}

static void test_assert_may_come_before_the_run_line(void) {
    CHECK(failed_assert_line("machine t\nreg x : 0..3 = 0\n"
                             "assert final x == 1\n"
                             "run \"a\"\non a { x = 1 }\n") == 0);
}

/* ---- match patterns ---- */

/* Writes `tree` at `end` with parentheses around every operator, so that
 * the text shows the shape of the tree. Returns the new end. */
static char *describe_pattern(char *end, const Pattern *tree) {
    if (tree->kind == PATTERN_LETTER) {
        *end++ = tree->letter;
        return end;
    }
    if (tree->kind == PATTERN_ANY) {
        *end++ = '.';
        return end;
    }

    *end++ = '(';
    end = describe_pattern(end, tree->left);
    switch (tree->kind) {
        case PATTERN_STAR:     *end++ = '*'; break;
        case PATTERN_PLUS:     *end++ = '+'; break;
        case PATTERN_OPTIONAL: *end++ = '?'; break;
        case PATTERN_CHOICE:   *end++ = '|'; break;
        default:               break;  /* a sequence has no symbol */
    }
    if (tree->right != NULL) {
        end = describe_pattern(end, tree->right);
    }
    *end++ = ')';
    return end;
}

/* True if `pattern` parses into the tree that `expected` describes. Only for
 * short patterns. */
static bool pattern_is(const char *pattern, const char *expected) {
    char message[PATTERN_MESSAGE_SIZE];
    char actual[200];
    Pattern *tree = pattern_parse(pattern, message);
    if (tree == NULL) {
        return false;
    }
    char *end = describe_pattern(actual, tree);
    *end = '\0';
    pattern_free(tree);
    return strcmp(actual, expected) == 0;
}

/* True if `pattern` is rejected with a message that contains `expected`. */
static bool pattern_fails(const char *pattern, const char *expected) {
    char message[PATTERN_MESSAGE_SIZE] = "";
    Pattern *tree = pattern_parse(pattern, message);
    bool failed = tree == NULL;
    pattern_free(tree);
    return failed && strstr(message, expected) != NULL;
}

static void test_match_pattern_single_items(void) {
    CHECK(pattern_is("a", "a"));
    CHECK(pattern_is(".", "."));
    CHECK(pattern_is("a*", "(a*)"));
    CHECK(pattern_is("a+", "(a+)"));
    CHECK(pattern_is("a?", "(a?)"));
    CHECK(pattern_is("(a)", "a"));
}

static void test_match_pattern_sequence_and_choice_go_left_to_right(void) {
    CHECK(pattern_is("abc", "((ab)c)"));
    CHECK(pattern_is("a|b|c", "((a|b)|c)"));
}

static void test_match_pattern_precedence(void) {
    CHECK(pattern_is("ab*", "(a(b*))"));      /* * only repeats the b */
    CHECK(pattern_is("ab|cd", "((ab)|(cd))"));
    CHECK(pattern_is("a|b*", "(a|(b*))"));
}

static void test_match_pattern_parentheses_change_the_shape(void) {
    CHECK(pattern_is("(ab)*", "((ab)*)"));
    CHECK(pattern_is("a(b|c)d", "((a(b|c))d)"));
    CHECK(pattern_is("((a))", "a"));
}

static void test_match_pattern_repeated_operators(void) {
    CHECK(pattern_is("a*?", "((a*)?)"));
}

static void test_match_pattern_handout_example(void) {
    CHECK(pattern_is(".*abc", "((((.*)a)b)c)"));
}

static void test_match_pattern_rejects_missing_parts(void) {
    CHECK(pattern_fails("", "the pattern ended"));
    CHECK(pattern_fails("a|", "the pattern ended"));
    CHECK(pattern_fails("|a", "got '|'"));
    CHECK(pattern_fails("a||b", "got '|'"));
    CHECK(pattern_fails("()", "got ')'"));
}

static void test_match_pattern_rejects_nothing_to_repeat(void) {
    CHECK(pattern_fails("*a", "nothing before '*'"));
    CHECK(pattern_fails("a|+", "nothing before '+'"));
    CHECK(pattern_fails("(?a)", "nothing before '?'"));
}

static void test_match_pattern_rejects_unmatched_parentheses(void) {
    CHECK(pattern_fails("(ab", "'(' has no matching ')'"));
    CHECK(pattern_fails("((a)", "'(' has no matching ')'"));
    CHECK(pattern_fails("ab)", "')' has no matching '('"));
    CHECK(pattern_fails("a)*(b", "')' has no matching '('"));
}

static void test_match_pattern_rejects_other_characters(void) {
    CHECK(pattern_fails("aBc", "got 'B'"));
    CHECK(pattern_fails("a b", "got ' '"));
    CHECK(pattern_fails("a[bc]", "got '['"));
    CHECK(pattern_fails("7", "got '7'"));
}

static void test_match_pattern_length_limit(void) {
    char pattern[MAX_PATTERN_LENGTH + 2];
    char message[PATTERN_MESSAGE_SIZE];
    memset(pattern, 'a', sizeof(pattern));

    pattern[MAX_PATTERN_LENGTH] = '\0';
    Pattern *tree = pattern_parse(pattern, message);
    CHECK(tree != NULL);
    pattern_free(tree);

    pattern[MAX_PATTERN_LENGTH] = 'a';
    pattern[MAX_PATTERN_LENGTH + 1] = '\0';
    CHECK(pattern_fails(pattern, "longer than 1000"));
}

static void test_check_bad_pattern_has_name_and_line(void) {
    CHECK(check_fails_with("machine t\nmatch ok /a/\nmatch code /a(b/\n",
                           3, "Bad pattern for 'code': A '('"));
    CHECK(check_fails_with("machine t\nmatch code //\n",
                           2, "Bad pattern for 'code': Expect a letter"));
    CHECK(passes_checks("machine t\nmatch code /(a|b)+c?.*/\n"));
}

/* ---- running patterns ---- */

/* True if the whole `input` matches `pattern`. Only for short patterns. */
static bool matches(const char *pattern, const char *input) {
    Nfa nfa;
    bool active[100];
    bool next[100];
    if (!nfa_build(&nfa, pattern) || nfa.count > 100) {
        printf("  FAIL could not build the NFA for /%s/\n", pattern);
        checks_failed++;
        nfa_free(&nfa);
        return false;
    }

    nfa_start(&nfa, active);
    for (const char *c = input; *c != '\0'; c++) {
        nfa_step(&nfa, active, *c, next);
        memcpy(active, next, sizeof(active));
    }
    bool result = nfa_matches(active);
    nfa_free(&nfa);
    return result;
}

static void test_nfa_letters_and_any(void) {
    CHECK(matches("a", "a"));
    CHECK(!matches("a", "b"));
    CHECK(!matches("a", ""));
    CHECK(!matches("a", "aa"));   /* the whole input must match */
    CHECK(matches(".", "z"));
    CHECK(!matches(".", ""));
}

static void test_nfa_sequence(void) {
    CHECK(matches("abc", "abc"));
    CHECK(!matches("abc", "ab"));
    CHECK(!matches("abc", "acb"));
    CHECK(!matches("abc", "abcc"));
}

static void test_nfa_choice(void) {
    CHECK(matches("ab|cd", "ab"));
    CHECK(matches("ab|cd", "cd"));
    CHECK(!matches("ab|cd", "ad"));
    CHECK(!matches("ab|cd", "abcd"));
}

static void test_nfa_repeats(void) {
    CHECK(matches("a*", ""));
    CHECK(matches("a*", "aaa"));
    CHECK(!matches("a*", "aab"));
    CHECK(!matches("a+", ""));
    CHECK(matches("a+", "a"));
    CHECK(matches("a+", "aaa"));
    CHECK(matches("a?", ""));
    CHECK(matches("a?", "a"));
    CHECK(!matches("a?", "aa"));
}

static void test_nfa_groups(void) {
    CHECK(matches("(ab)+", "abab"));
    CHECK(!matches("(ab)+", "aba"));
    CHECK(matches("a(b|c)*d", "abcbd"));
    CHECK(matches("a(b|c)*d", "ad"));
}

static void test_nfa_handout_example(void) {
    /* True whenever the last three letters are a, b, c. */
    CHECK(!matches(".*abc", ""));
    CHECK(!matches(".*abc", "ab"));
    CHECK(matches(".*abc", "abc"));
    CHECK(!matches(".*abc", "abca"));
    CHECK(matches(".*abc", "ababc"));
    CHECK(matches(".*abc", "abcabc"));
}

static void test_nfa_nested_repeats_finish(void) {
    CHECK(matches("(a*)*", ""));
    CHECK(matches("(a*)*", "aa"));
    CHECK(matches("((a?)+)*b", "aab"));
    CHECK(!matches("((a?)+)*b", "aa"));
}

static void test_nfa_can_be_at_several_nodes(void) {
    /* After "a", /.*ab/ waits for: any letter, a new a, or the b. */
    Nfa nfa;
    bool active[10];
    bool next[10];
    CHECK(nfa_build(&nfa, ".*ab"));
    CHECK(nfa.count == 5);  /* match, b, a, split, any */
    if (nfa.count == 5) {
        int waiting = 0;
        nfa_start(&nfa, active);
        nfa_step(&nfa, active, 'a', next);
        for (int i = 0; i < nfa.count; i++) {
            waiting += next[i];
        }
        CHECK(waiting == 3);
    }
    nfa_free(&nfa);
}

static void test_nfa_longest_pattern(void) {
    /* The longest allowed pattern must fit in the array of nodes. */
    char pattern[MAX_PATTERN_LENGTH + 1];
    for (int i = 0; i < MAX_PATTERN_LENGTH; i++) {
        pattern[i] = i % 2 == 0 ? 'a' : '*';
    }
    pattern[MAX_PATTERN_LENGTH] = '\0';

    Nfa nfa;
    CHECK(nfa_build(&nfa, pattern));
    CHECK(nfa.count == MAX_PATTERN_LENGTH + 1);
    nfa_free(&nfa);
}

/* ---- match registers ---- */

static void test_match_handout_example(void) {
    /* State 1 has seen a, state 2 has seen ab, and state 3 has seen abc. */
    const char *source = "machine t\nmatch code /.*abc/\n";
    CHECK(has_transitions(source, "0:a>1 0:b>0 0:c>0 1:a>1 1:b>2 1:c>0 "
                                  "2:a>1 2:b>0 2:c>3 3:a>1 3:b>0 3:c>0 "));
    /* States 0 to 2 look the same but have matched different amounts. */
    CHECK(has_map(source, "0 code=false\n1 code=false\n"
                          "2 code=false\n3 code=true\n"));
}

static void test_match_is_updated_before_the_handler(void) {
    /* The handler already sees that the input so far is "ab". */
    CHECK(ends_with("machine t\n"
                    "match m /ab/\n"
                    "reg x : 0..3 = 0\n"
                    "on b { if m { x = 1 } else { x = 2 } }\n",
                    "ab", (int[]){1, 1}));
    CHECK(ends_with("machine t\n"
                    "match m /ab/\n"
                    "reg x : 0..3 = 0\n"
                    "on b { if m { x = 1 } else { x = 2 } }\n",
                    "b", (int[]){0, 2}));
}

static void test_match_is_updated_without_a_handler(void) {
    const char *source = "machine t\nmatch m /a+/\n";
    CHECK(ends_with(source, "a", (int[]){1}));
    CHECK(ends_with(source, "aa", (int[]){1}));
    CHECK(ends_with(source, "ab", (int[]){0}));
}

static void test_match_can_be_true_before_any_input(void) {
    CHECK(ends_with("machine t\nmatch m /a*/\n", "", (int[]){1}));
    CHECK(ends_with("machine t\nmatch m /a+/\n", "", (int[]){0}));
}

static void test_several_match_registers(void) {
    /* Registers between them must not mix up which value belongs to which. */
    const char *source = "machine t\n"
                         "reg x : 0..9 = 7\n"
                         "match first /a.*/\n"
                         "reg y : 0..9 = 8\n"
                         "match last /.*b/\n";
    CHECK(ends_with(source, "", (int[]){7, 0, 8, 0}));
    CHECK(ends_with(source, "a", (int[]){7, 1, 8, 0}));
    CHECK(ends_with(source, "ab", (int[]){7, 1, 8, 1}));
    CHECK(ends_with(source, "b", (int[]){7, 0, 8, 1}));
}

static void test_match_any_uses_only_the_alphabet(void) {
    /* x and y are the only letters, so "." adds no others. */
    CHECK(has_transitions("machine t\nmatch m /./\non x { }\nrun \"y\"\n",
                          "0:x>1 0:y>1 1:x>2 1:y>2 2:x>2 2:y>2 "));
}

static void test_match_in_an_assert(void) {
    CHECK(failed_assert_line("machine t\nmatch code /.*abc/\n"
                             "run \"xxabc\"\nassert final code\n") == 0);
    CHECK(failed_assert_line("machine t\nmatch code /.*abc/\n"
                             "run \"xxabcx\"\nassert final code\n") == 4);
}

static void test_alphabet_includes_pattern_letters(void) {
    CHECK(has_alphabet("machine t\nmatch m /(d|.)*b+/\non c { }\nrun \"a\"\n",
                       "abcd"));
}

int main(void) {
    RUN_TEST(test_read_file_returns_file_contents);
    RUN_TEST(test_read_file_empty_file_returns_empty_string);
    RUN_TEST(test_read_file_missing_file_reports_cant_open);

    RUN_TEST(test_scanner_single_character_tokens);
    RUN_TEST(test_scanner_two_character_tokens);
    RUN_TEST(test_scanner_one_character_versions_of_prefixes);
    RUN_TEST(test_scanner_skips_comments_and_counts_lines);
    RUN_TEST(test_scanner_lone_ampersand_is_an_error);
    RUN_TEST(test_scanner_unknown_character_is_an_error);

    RUN_TEST(test_scanner_keywords);
    RUN_TEST(test_scanner_identifier_that_starts_like_a_keyword);
    RUN_TEST(test_scanner_identifier_lexeme);
    RUN_TEST(test_scanner_range_is_number_dotdot_number);
    RUN_TEST(test_scanner_string_includes_quotes);
    RUN_TEST(test_scanner_unterminated_string_is_an_error);
    RUN_TEST(test_scanner_unterminated_string_stops_at_newline);
    
    RUN_TEST(test_scanner_pattern_includes_slashes);
    RUN_TEST(test_scanner_pattern_with_alternation);
    RUN_TEST(test_scanner_pattern_with_groups_and_quantifiers);
    RUN_TEST(test_scanner_pattern_skips_leading_whitespace);
    RUN_TEST(test_scanner_pattern_missing_closing_slash_is_an_error);
    RUN_TEST(test_scanner_pattern_newline_inside_is_an_error);
    RUN_TEST(test_scanner_pattern_missing_opening_slash_is_an_error);
    RUN_TEST(test_scanner_match_declaration_flow);

    RUN_TEST(test_token_type_name_gives_readable_names);
    RUN_TEST(test_dump_lists_each_token_with_type_and_lexeme);
    RUN_TEST(test_dump_shows_line_numbers);
    RUN_TEST(test_dump_counts_error_tokens);
    RUN_TEST(test_dump_reads_pattern_after_match);
    RUN_TEST(test_scanner_error_token_carries_its_line_number);
    RUN_TEST(test_scanner_unterminated_string_reports_its_own_line);
    RUN_TEST(test_scanner_continues_after_an_error);
    RUN_TEST(test_scanner_lone_dot_is_an_error);
    RUN_TEST(test_scanner_lone_pipe_is_an_error);
    RUN_TEST(test_scanner_empty_source_gives_eof_repeatedly);
    RUN_TEST(test_scanner_only_comments_and_whitespace_gives_eof);
    RUN_TEST(test_scanner_digits_then_letters_are_two_tokens);
    RUN_TEST(test_scanner_windows_line_endings_count_one_line_each);
    RUN_TEST(test_ast_binary_expression_holds_its_parts);
    RUN_TEST(test_ast_register_name_is_copied_with_given_length);
    RUN_TEST(test_ast_unary_expression_keeps_operand_in_left);
    RUN_TEST(test_ast_bool_and_number_literals);
    RUN_TEST(test_ast_assignment_statement);
    RUN_TEST(test_ast_if_statement_with_else_and_chained_statements);
    RUN_TEST(test_ast_if_without_else_has_null_else_branch);
    RUN_TEST(test_ast_register_declarations);
    RUN_TEST(test_ast_match_declaration_stores_pattern_text);
    RUN_TEST(test_ast_handler_keeps_letter_text_and_body);
    RUN_TEST(test_ast_run_items_can_nest_repeats);
    RUN_TEST(test_ast_assertion_holds_expression);
    RUN_TEST(test_ast_program_init_is_empty_and_free_is_safe);
    RUN_TEST(test_ast_program_free_releases_all_parts);
    RUN_TEST(test_ast_freeing_null_is_safe);

    RUN_TEST(test_parser_init_reads_first_token);
    RUN_TEST(test_parser_advance_moves_current_and_previous);
    RUN_TEST(test_parser_check_does_not_consume);
    RUN_TEST(test_parser_match_consumes_only_on_success);
    RUN_TEST(test_parser_consume_succeeds_on_expected_token);
    RUN_TEST(test_parser_consume_reports_error_with_line);
    RUN_TEST(test_parser_keeps_only_the_first_error);
    RUN_TEST(test_parser_error_at_previous_uses_previous_line);
    RUN_TEST(test_parser_reports_scanner_errors);
    RUN_TEST(test_parser_print_error_formats_line_and_message);
    RUN_TEST(test_parser_print_error_prints_nothing_when_no_error);

    RUN_TEST(test_parse_machine_name_and_line);
    RUN_TEST(test_parse_machine_after_comments_and_blank_lines);
    RUN_TEST(test_parse_empty_program_is_an_error);
    RUN_TEST(test_parse_machine_must_be_first);
    RUN_TEST(test_parse_machine_without_name_is_an_error);
    RUN_TEST(test_parse_keyword_is_not_a_machine_name);
    RUN_TEST(test_parse_second_machine_line_is_an_error);
    RUN_TEST(test_parse_scanner_error_before_machine_fails);

    RUN_TEST(test_parse_turnstile_registers);
    RUN_TEST(test_parse_bool_register_false);
    RUN_TEST(test_parse_register_range_and_initial_value);
    RUN_TEST(test_parse_range_without_spaces_or_with_spaces);
    RUN_TEST(test_parse_out_of_range_initial_is_left_for_semantic_check);
    RUN_TEST(test_parse_reg_missing_name);
    RUN_TEST(test_parse_reg_keyword_is_not_a_register_name);
    RUN_TEST(test_parse_reg_missing_colon);
    RUN_TEST(test_parse_reg_missing_type);
    RUN_TEST(test_parse_reg_missing_dotdot);
    RUN_TEST(test_parse_reg_missing_equals);
    RUN_TEST(test_parse_reg_missing_initial_value);
    RUN_TEST(test_parse_bool_register_needs_true_or_false);
    RUN_TEST(test_parse_number_register_rejects_true_as_initial);
    RUN_TEST(test_parse_negative_number_is_a_syntax_error);
    RUN_TEST(test_parse_huge_number_is_rejected);
    RUN_TEST(test_parse_reg_error_keeps_earlier_declarations_freeable);

    RUN_TEST(test_expr_number_literal);
    RUN_TEST(test_expr_bool_literals);
    RUN_TEST(test_expr_register_name);
    RUN_TEST(test_expr_addition);
    RUN_TEST(test_expr_multiplication_free_precedence_term_binds_tighter);
    RUN_TEST(test_expr_and_binds_tighter_than_or);
    RUN_TEST(test_expr_comparison_binds_tighter_than_and);
    RUN_TEST(test_expr_subtraction_is_left_associative);
    RUN_TEST(test_expr_parentheses_override_precedence);
    RUN_TEST(test_expr_unary_not_and_negation);
    RUN_TEST(test_expr_unary_binds_tighter_than_binary);
    RUN_TEST(test_expr_stops_before_unrelated_token);
    RUN_TEST(test_expr_missing_operand_is_an_error);
    RUN_TEST(test_expr_missing_close_paren_is_an_error);
    RUN_TEST(test_expr_empty_is_an_error);
    RUN_TEST(test_expr_error_reports_line);

    RUN_TEST(test_block_single_assignment);
    RUN_TEST(test_block_empty_gives_null_list);
    RUN_TEST(test_block_statements_separated_by_semicolon);
    RUN_TEST(test_block_statements_separated_by_newline);
    RUN_TEST(test_block_extra_semicolons_are_ignored);
    RUN_TEST(test_block_statements_record_their_lines);
    RUN_TEST(test_block_assignment_keeps_full_expression);
    RUN_TEST(test_block_turnstile_if_else);
    RUN_TEST(test_block_if_without_else);
    RUN_TEST(test_block_nested_if);
    RUN_TEST(test_block_statement_after_if_on_next_line);
    RUN_TEST(test_block_missing_separator_is_an_error);
    RUN_TEST(test_block_statement_after_if_on_same_line_needs_separator);
    RUN_TEST(test_block_missing_open_brace);
    RUN_TEST(test_block_missing_close_brace);
    RUN_TEST(test_block_assignment_missing_equals);
    RUN_TEST(test_block_assignment_missing_value_reports_line);
    RUN_TEST(test_block_statement_cannot_start_with_a_number);
    RUN_TEST(test_block_if_without_block_is_an_error);
    RUN_TEST(test_block_else_without_block_is_an_error);
    RUN_TEST(test_block_error_inside_nested_block_frees_everything);

    RUN_TEST(test_parse_turnstile_handlers);
    RUN_TEST(test_parse_handlers_stay_in_source_order);
    RUN_TEST(test_parse_empty_handler_body_is_null);
    RUN_TEST(test_parse_handler_with_several_statements);
    RUN_TEST(test_parse_handler_letter_validity_is_left_for_semantic_check);
    RUN_TEST(test_parse_duplicate_handlers_are_left_for_semantic_check);
    RUN_TEST(test_parse_handler_may_come_before_its_register);
    RUN_TEST(test_parse_handler_missing_letter);
    RUN_TEST(test_parse_handler_keyword_is_not_a_letter);
    RUN_TEST(test_parse_handler_missing_block);
    RUN_TEST(test_parse_handler_statement_without_braces);
    RUN_TEST(test_parse_handler_unclosed_block);
    RUN_TEST(test_parse_handler_error_in_body_reports_its_line);
    RUN_TEST(test_parse_handler_error_keeps_earlier_handlers_freeable);

    RUN_TEST(test_parse_run_string_and_following_top_level_item);
    RUN_TEST(test_parse_run_nested_repeats_across_lines);
    RUN_TEST(test_parse_run_requires_at_least_one_item);
    RUN_TEST(test_parse_run_rejects_unclosed_repeat);
    RUN_TEST(test_parse_run_rejects_second_run);
    RUN_TEST(test_parse_run_handout_repeat_example);
    RUN_TEST(test_parse_run_repeat_needs_at_least_one_item);
    RUN_TEST(test_parse_run_repeat_missing_count);
    RUN_TEST(test_parse_run_repeat_missing_open_brace);
    RUN_TEST(test_parse_run_repeat_count_too_large);
    RUN_TEST(test_parse_run_stray_token_inside_repeat);
    RUN_TEST(test_parse_run_scanner_error_does_not_leak_items);
    RUN_TEST(test_parse_complete_turnstile_program);

    RUN_TEST(test_parse_assert_final_expression);
    RUN_TEST(test_parse_asserts_stay_in_source_order);
    RUN_TEST(test_parse_assert_with_complex_expression);
    RUN_TEST(test_parse_assert_may_come_before_and_after_run);
    RUN_TEST(test_parse_assert_ends_before_next_item);
    RUN_TEST(test_parse_assert_missing_final);
    RUN_TEST(test_parse_assert_missing_expression);
    RUN_TEST(test_parse_assert_error_keeps_earlier_assertions_freeable);
    RUN_TEST(test_parse_match_declaration);
    RUN_TEST(test_parse_match_resumes_normal_scanning_after_pattern);
    RUN_TEST(test_parse_match_pattern_with_all_regex_operators);
    RUN_TEST(test_parse_match_empty_pattern_is_left_for_regex_check);
    RUN_TEST(test_parse_match_and_reg_share_declaration_order);
    RUN_TEST(test_parse_match_missing_name);
    RUN_TEST(test_parse_match_keyword_is_not_a_name);
    RUN_TEST(test_parse_match_pattern_without_name_is_an_error);
    RUN_TEST(test_parse_match_missing_pattern);
    RUN_TEST(test_parse_match_unterminated_pattern);
    RUN_TEST(test_parse_match_pattern_cannot_span_lines);
    RUN_TEST(test_parse_match_error_keeps_earlier_declarations_freeable);
    RUN_TEST(test_parse_program_with_match_assert_and_run);
    RUN_TEST(test_print_turnstile_exact_output);
    RUN_TEST(test_print_machine_line_only);
    RUN_TEST(test_print_shows_expression_grouping);
    RUN_TEST(test_print_unary_operators);
    RUN_TEST(test_print_match_pattern_has_its_slashes);
    RUN_TEST(test_print_nested_repeat);
    RUN_TEST(test_print_empty_else_is_dropped);
    RUN_TEST(test_print_round_trip_every_operator);
    RUN_TEST(test_print_round_trip_nested_blocks);
    RUN_TEST(test_print_round_trip_program_with_every_item);
    RUN_TEST(test_syntax_error_line_counts_blank_lines_and_comments);
    RUN_TEST(test_syntax_error_first_item_is_not_machine);
    RUN_TEST(test_syntax_error_extra_word_after_machine_name);
    RUN_TEST(test_syntax_error_assignment_outside_a_handler);
    RUN_TEST(test_syntax_error_single_dot_in_range);
    RUN_TEST(test_syntax_error_wrong_kind_of_initial_value);
    RUN_TEST(test_syntax_error_double_equals_in_assignment);
    RUN_TEST(test_syntax_error_two_statements_on_one_line);
    RUN_TEST(test_syntax_error_else_without_if);
    RUN_TEST(test_syntax_error_deep_inside_nested_blocks);
    RUN_TEST(test_syntax_error_handler_inside_handler);
    RUN_TEST(test_syntax_error_extra_closing_brace);
    RUN_TEST(test_syntax_error_single_ampersand_or_bar);
    RUN_TEST(test_syntax_error_unterminated_run_string);
    RUN_TEST(test_syntax_error_second_run_reports_its_own_line);
    RUN_TEST(test_syntax_error_bad_item_inside_multiline_repeat);
    RUN_TEST(test_syntax_error_only_the_first_error_is_reported);
    RUN_TEST(test_syntax_error_missing_at_end_of_line_blames_that_line);
    RUN_TEST(test_syntax_error_missing_closing_brace_blames_last_code_line);
    RUN_TEST(test_syntax_error_wrong_token_on_same_line_blames_that_line);
    RUN_TEST(test_syntax_error_missing_pattern_blames_the_match_line);
    RUN_TEST(test_expression_size_limit);
    RUN_TEST(test_expression_size_starts_again_for_each_expression);
    RUN_TEST(test_nested_if_limit);
    RUN_TEST(test_nested_repeat_limit);
    RUN_TEST(test_nesting_level_goes_down_again);
    RUN_TEST(test_symbol_table_number_register);
    RUN_TEST(test_symbol_table_bool_register);
    RUN_TEST(test_symbol_table_match_is_a_read_only_bool);
    RUN_TEST(test_symbol_table_keeps_source_order);
    RUN_TEST(test_symbol_table_find_unknown_name_returns_null);
    RUN_TEST(test_symbol_table_without_registers_is_empty);
    RUN_TEST(test_symbol_table_find_returns_first_of_duplicates);
    RUN_TEST(test_symbol_table_free_twice_is_safe);
    RUN_TEST(test_check_accepts_turnstile);
    RUN_TEST(test_check_accepts_program_without_registers);
    RUN_TEST(test_check_accepts_names_that_only_look_alike);
    RUN_TEST(test_check_accepts_register_named_like_the_machine);
    RUN_TEST(test_check_duplicate_reg);
    RUN_TEST(test_check_duplicate_reg_with_different_type);
    RUN_TEST(test_check_duplicate_between_reg_and_match);
    RUN_TEST(test_check_duplicate_far_apart);
    RUN_TEST(test_check_reports_first_duplicate_only);
    RUN_TEST(test_check_accepts_initial_value_at_either_end_of_range);
    RUN_TEST(test_check_accepts_range_with_a_single_value);
    RUN_TEST(test_check_initial_value_above_range);
    RUN_TEST(test_check_initial_value_below_range);
    RUN_TEST(test_check_backwards_range);
    RUN_TEST(test_check_bad_initial_value_after_good_registers);
    RUN_TEST(test_check_duplicate_is_reported_before_bad_initial_value);
    RUN_TEST(test_check_accepts_register_declared_after_its_handler);
    RUN_TEST(test_check_accepts_reading_a_match_register);
    RUN_TEST(test_check_undeclared_register_assigned);
    RUN_TEST(test_check_undeclared_register_in_assigned_value);
    RUN_TEST(test_check_undeclared_register_under_unary_operator);
    RUN_TEST(test_check_undeclared_register_in_if_condition);
    RUN_TEST(test_check_undeclared_register_in_then_and_else);
    RUN_TEST(test_check_undeclared_register_in_later_handler);
    RUN_TEST(test_check_undeclared_register_in_assert);
    RUN_TEST(test_check_undeclared_register_case_matters);
    RUN_TEST(test_check_undeclared_reports_leftmost_name_first);
    RUN_TEST(test_check_types_accepts_every_operator);
    RUN_TEST(test_check_types_accepts_nested_expression);
    RUN_TEST(test_check_types_arithmetic_needs_numbers);
    RUN_TEST(test_check_types_ordering_needs_numbers);
    RUN_TEST(test_check_types_logic_needs_bools);
    RUN_TEST(test_check_types_equality_needs_matching_types);
    RUN_TEST(test_check_types_chained_comparison_is_an_error);
    RUN_TEST(test_check_types_if_condition_must_be_bool);
    RUN_TEST(test_check_types_assert_must_be_bool);
    RUN_TEST(test_check_types_assignment_must_match_register);
    RUN_TEST(test_check_types_match_register_is_read_only);
    RUN_TEST(test_check_types_error_inside_nested_blocks);
    RUN_TEST(test_check_undeclared_is_reported_before_wrong_type);
    RUN_TEST(test_check_accepts_handlers_for_first_and_last_letter);
    RUN_TEST(test_check_handler_uppercase_letter);
    RUN_TEST(test_check_handler_more_than_one_letter);
    RUN_TEST(test_check_handler_digit);
    RUN_TEST(test_check_duplicate_handler);
    RUN_TEST(test_check_bad_handler_letter_is_reported_before_its_body);
    RUN_TEST(test_check_accepts_run_without_assert);
    RUN_TEST(test_check_accepts_assert_above_its_run);
    RUN_TEST(test_check_accepts_empty_run_string);
    RUN_TEST(test_check_accepts_run_letter_without_a_handler);
    RUN_TEST(test_check_run_string_with_bad_character);
    RUN_TEST(test_check_run_bad_string_on_a_later_line);
    RUN_TEST(test_check_run_bad_string_inside_nested_repeat);
    RUN_TEST(test_check_run_bad_string_after_a_repeat);
    RUN_TEST(test_check_assert_without_run);
    RUN_TEST(test_state_init_uses_initial_values_in_order);
    RUN_TEST(test_state_init_keeps_a_slot_for_match_registers);
    RUN_TEST(test_state_equals_compares_every_value);
    RUN_TEST(test_state_copy_is_independent);
    RUN_TEST(test_state_without_registers);

    RUN_TEST(test_evaluate_literals_and_registers);
    RUN_TEST(test_evaluate_arithmetic);
    RUN_TEST(test_evaluate_comparisons);
    RUN_TEST(test_evaluate_logic);
    RUN_TEST(test_wrap_to_range);
    RUN_TEST(test_wrap_to_range_that_does_not_start_at_zero);

    RUN_TEST(test_next_state_turnstile);
    RUN_TEST(test_next_state_letter_without_a_handler);
    RUN_TEST(test_next_state_empty_handler);
    RUN_TEST(test_next_state_assignment_wraps);
    RUN_TEST(test_next_state_runs_statements_in_order);
    RUN_TEST(test_next_state_if_without_else);
    RUN_TEST(test_next_state_nested_if);

    RUN_TEST(test_alphabet_from_handlers_is_sorted);
    RUN_TEST(test_alphabet_from_run_line);
    RUN_TEST(test_alphabet_combines_handlers_and_run);
    RUN_TEST(test_alphabet_looks_inside_nested_repeats);
    RUN_TEST(test_alphabet_can_be_empty_or_full);

    RUN_TEST(test_machine_turnstile_transitions);
    RUN_TEST(test_machine_turnstile_states);
    RUN_TEST(test_machine_numbers_states_by_letter_order);
    RUN_TEST(test_machine_finishes_a_state_before_the_next);
    RUN_TEST(test_machine_counter_wraps_back_to_the_start);
    RUN_TEST(test_machine_leaves_out_unreachable_states);
    RUN_TEST(test_machine_letter_without_a_handler);
    RUN_TEST(test_machine_without_registers_or_letters);
    RUN_TEST(test_machine_with_exactly_100_transitions);
    RUN_TEST(test_machine_over_the_transition_limit);
    RUN_TEST(test_machine_large_range_with_few_states);

    RUN_TEST(test_write_turnstile);
    RUN_TEST(test_write_inputs_joins_run_strings);
    RUN_TEST(test_write_nothing_without_letters_or_run);
    RUN_TEST(test_write_map_turnstile);
    RUN_TEST(test_write_map_uses_declaration_order);
    RUN_TEST(test_write_map_match_register_is_a_bool);
    RUN_TEST(test_write_map_without_registers);
    RUN_TEST(test_write_dot_turnstile);
    RUN_TEST(test_write_dot_without_registers_or_letters);

    RUN_TEST(test_expand_handout_example);
    RUN_TEST(test_expand_without_repeat);
    RUN_TEST(test_expand_nested_repeats);
    RUN_TEST(test_expand_repeat_once_or_never);
    RUN_TEST(test_check_run_line_length_limit);
    RUN_TEST(test_check_run_line_length_does_not_overflow);
    RUN_TEST(test_expand_huge_repeat_of_nothing);

    RUN_TEST(test_final_state_follows_the_letters);
    RUN_TEST(test_assert_true_at_the_end);
    RUN_TEST(test_assert_reports_the_first_false_one);
    RUN_TEST(test_assert_looks_at_the_end_not_the_middle);
    RUN_TEST(test_assert_with_repeat_and_empty_run);
    RUN_TEST(test_assert_may_come_before_the_run_line);

    RUN_TEST(test_match_pattern_single_items);
    RUN_TEST(test_match_pattern_sequence_and_choice_go_left_to_right);
    RUN_TEST(test_match_pattern_precedence);
    RUN_TEST(test_match_pattern_parentheses_change_the_shape);
    RUN_TEST(test_match_pattern_repeated_operators);
    RUN_TEST(test_match_pattern_handout_example);
    RUN_TEST(test_match_pattern_rejects_missing_parts);
    RUN_TEST(test_match_pattern_rejects_nothing_to_repeat);
    RUN_TEST(test_match_pattern_rejects_unmatched_parentheses);
    RUN_TEST(test_match_pattern_rejects_other_characters);
    RUN_TEST(test_match_pattern_length_limit);
    RUN_TEST(test_check_bad_pattern_has_name_and_line);

    RUN_TEST(test_nfa_letters_and_any);
    RUN_TEST(test_nfa_sequence);
    RUN_TEST(test_nfa_choice);
    RUN_TEST(test_nfa_repeats);
    RUN_TEST(test_nfa_groups);
    RUN_TEST(test_nfa_handout_example);
    RUN_TEST(test_nfa_nested_repeats_finish);
    RUN_TEST(test_nfa_can_be_at_several_nodes);
    RUN_TEST(test_nfa_longest_pattern);

    RUN_TEST(test_match_handout_example);
    RUN_TEST(test_match_is_updated_before_the_handler);
    RUN_TEST(test_match_is_updated_without_a_handler);
    RUN_TEST(test_match_can_be_true_before_any_input);
    RUN_TEST(test_several_match_registers);
    RUN_TEST(test_match_any_uses_only_the_alphabet);
    RUN_TEST(test_match_in_an_assert);
    RUN_TEST(test_alphabet_includes_pattern_letters);

    


    printf("\n%d checks, %d failed\n", checks_run, checks_failed);
    return checks_failed == 0 ? 0 : 1;
}
