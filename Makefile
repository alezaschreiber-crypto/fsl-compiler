CC = cc
CFLAGS = -std=c11 -Wall -Wextra -g

SRC = src/main.c

fslc: $(SRC)
	$(CC) $(CFLAGS) -o fslc $(SRC)

clean:
	rm -f fslc

.PHONY: clean