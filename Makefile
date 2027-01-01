CC = cc
CFLAGS = -std=c11 -Wall -Wextra -g

LIB_SRC = src/file_util.c src/scanner.c src/ast.c src/ast_print.c src/parser.c src/symbol_table.c src/semantic.c src/state.c src/evaluate.c src/execute.c src/alphabet.c src/machine.c src/output.c src/run_line.c src/assertion.c src/pattern.c src/nfa.c src/matcher.c
fslc: src/main.c $(LIB_SRC)
	$(CC) $(CFLAGS) -o fslc src/main.c $(LIB_SRC)

test_runner: tests/test_main.c $(LIB_SRC)
	$(CC) $(CFLAGS) -Isrc -o test_runner tests/test_main.c $(LIB_SRC)

test: test_runner fslc
	./test_runner
	./tests/test_cli.sh ./fslc

clean:
	rm -f fslc test_runner

.PHONY: test clean