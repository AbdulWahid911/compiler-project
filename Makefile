# Citu Compiler — Phase 2 (lexer + parser)

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Wpedantic -Iinclude
LDFLAGS =

SRCS = src/common.c src/lexer.c src/parser.c src/ast_print.c src/main.c
OBJS = $(SRCS:src/%.c=build/%.o)
TARGET = citu.exe

.PHONY: all clean check-headers dirs

all: dirs $(TARGET)

dirs:
	@if not exist build mkdir build
	@if not exist out mkdir out

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

build/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	-if exist build rd /S /Q build
	-if exist $(TARGET) del /Q $(TARGET)
	-if exist out\* del /Q out\*

check-headers:
	$(CC) $(CFLAGS) -fsyntax-only -x c include/common.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/token.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/types.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/ast.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/symtab.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/ir.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/lexer.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/parser.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/ast_print.h
