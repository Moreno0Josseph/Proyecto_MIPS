CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2

.PHONY: all test clean

all: simulator tests

simulator: main.c mips.c mips.h
	$(CC) $(CFLAGS) main.c mips.c -o $@

tests: test_mips.c mips.c mips.h
	$(CC) $(CFLAGS) test_mips.c mips.c -o $@

test: tests
	./tests

clean:
	$(RM) simulator tests
