# Requires Flex, Bison (Yacc-compatible parser generator), and GCC.
CC = gcc
FLEX = flex
BISON = bison
CFLAGS = -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L

all: plaintalk

plaintalk: parser.tab.c lex.yy.c main.c plaintalk.h
	$(CC) $(CFLAGS) -o $@ parser.tab.c lex.yy.c main.c

parser.tab.c parser.tab.h: parser.y plaintalk.h
	$(BISON) -d -Wall -o parser.tab.c parser.y

lex.yy.c: scanner.l parser.tab.h plaintalk.h
	$(FLEX) -o lex.yy.c scanner.l

test: plaintalk
	@echo "== basic output =="
	./plaintalk tests/01_hello.pt
	@echo "== arithmetic and variables =="
	./plaintalk tests/02_arithmetic.pt
	@echo "== character =="
	./plaintalk tests/03_character.pt

clean:
	rm -f plaintalk parser.tab.c parser.tab.h lex.yy.c

.PHONY: all test clean
