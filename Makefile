# Citu Compiler — Phase 6 (TAC + opt + x86-64 backend)

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Wpedantic -Iinclude
LDFLAGS =

SRCS = src/common.c src/lexer.c src/parser.c src/ast_print.c \
       src/types.c src/symtab.c src/semantic.c \
       src/ir.c src/codegen.c src/tac_print.c src/opt1.c \
       src/cfg.c src/opt2.c src/opt_report.c src/backend_x64.c src/main.c
OBJS = $(SRCS:src/%.c=build/%.o)
TARGET = citu.exe

.PHONY: all clean check-headers dirs

all: dirs $(TARGET)

dirs:
	mkdir -p build out

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

build/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build $(TARGET)
	mkdir -p out
	rm -f out/*

check-headers:
	$(CC) $(CFLAGS) -fsyntax-only -x c include/common.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/token.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/types.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/ast.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/symtab.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/ir.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/opt1.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/opt2.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/cfg.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/lexer.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/parser.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/ast_print.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/semantic.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/codegen.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/backend_x64.h
