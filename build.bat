@echo off
setlocal EnableExtensions

set CC=gcc
set CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -Iinclude

if not exist build mkdir build
if not exist out mkdir out

echo [Citu] Compiling...
for %%F in (common lexer parser ast_print types symtab semantic ir codegen tac_print opt1 cfg opt2 opt_report backend_x64 main) do (
  %CC% %CFLAGS% -c src/%%F.c -o build/%%F.o
  if errorlevel 1 goto :fail
)

echo [Citu] Linking citu.exe...
%CC% %CFLAGS% -o citu.exe build/common.o build/lexer.o build/parser.o build/ast_print.o build/types.o build/symtab.o build/semantic.o build/ir.o build/codegen.o build/tac_print.o build/opt1.o build/cfg.o build/opt2.o build/opt_report.o build/backend_x64.o build/main.o
if errorlevel 1 goto :fail

echo [Citu] Build OK: citu.exe
exit /b 0

:fail
echo [Citu] Build FAILED.
exit /b 1
