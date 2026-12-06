#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scanner.h"
#include "file_util.h"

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

    printf("\n%d checks, %d failed\n", checks_run, checks_failed);
    return checks_failed == 0 ? 0 : 1;
}