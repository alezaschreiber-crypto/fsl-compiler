#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

int main(void) {
    RUN_TEST(test_read_file_returns_file_contents);
    RUN_TEST(test_read_file_empty_file_returns_empty_string);
    RUN_TEST(test_read_file_missing_file_reports_cant_open);

    printf("\n%d checks, %d failed\n", checks_run, checks_failed);
    return checks_failed == 0 ? 0 : 1;
}