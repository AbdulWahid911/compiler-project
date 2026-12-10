@echo off
setlocal EnableExtensions

set CC=gcc
set CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -Iinclude

if not exist build mkdir build
if not exist out mkdir out

echo [Citu] Compiling...
%CC% %CFLAGS% -c src/common.c -o build/common.o
if errorlevel 1 goto :fail
%CC% %CFLAGS% -c src/lexer.c -o build/lexer.o
if errorlevel 1 goto :fail
%CC% %CFLAGS% -c src/parser.c -o build/parser.o
if errorlevel 1 goto :fail
%CC% %CFLAGS% -c src/ast_print.c -o build/ast_print.o
if errorlevel 1 goto :fail
%CC% %CFLAGS% -c src/types.c -o build/types.o
if errorlevel 1 goto :fail
%CC% %CFLAGS% -c src/symtab.c -o build/symtab.o
if errorlevel 1 goto :fail
%CC% %CFLAGS% -c src/semantic.c -o build/semantic.o
if errorlevel 1 goto :fail
%CC% %CFLAGS% -c src/main.c -o build/main.o
if errorlevel 1 goto :fail

echo [Citu] Linking citu.exe...
%CC% %CFLAGS% -o citu.exe build/common.o build/lexer.o build/parser.o build/ast_print.o build/types.o build/symtab.o build/semantic.o build/main.o
if errorlevel 1 goto :fail

echo [Citu] Build OK: citu.exe
exit /b 0

:fail
echo [Citu] Build FAILED.
exit /b 1
