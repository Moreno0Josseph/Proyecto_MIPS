CC=gcc
CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -O2
all: simulator tests
simulator: main.c mips.c mips.h
	$(CC) $(CFLAGS) main.c mips.c -o simulator
tests: test_mips.c mips.c mips.h
	$(CC) $(CFLAGS) test_mips.c mips.c -o tests
test: tests
	./tests
clean:
	rm -f simulator tests
