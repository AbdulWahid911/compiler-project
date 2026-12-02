# Citu Compiler — Phase 1 placeholder Makefile
# Later phases will compile src/*.c into citu.exe

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Iinclude
SRCS    =
OBJS    =
TARGET  = citu.exe

.PHONY: all clean check-headers

all:
	@echo Phase 1: no compiler sources yet. Headers live in include/
	@echo Next: Phase 2 will add src/lexer.c and wire this Makefile.

check-headers:
	$(CC) $(CFLAGS) -fsyntax-only -x c include/common.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/token.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/types.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/ast.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/symtab.h
	$(CC) $(CFLAGS) -fsyntax-only -x c include/ir.h
	@echo All headers OK.

clean:
	-del /Q $(TARGET) 2>NUL
	-del /Q *.o 2>NUL
	-if exist out rd /S /Q out
	-if not exist out mkdir out
