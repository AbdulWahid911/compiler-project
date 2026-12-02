@echo off
REM Citu Compiler — Phase 1 placeholder build script (MinGW-w64 gcc)
REM Usage: build.bat

setlocal
set CC=gcc
set CFLAGS=-std=c11 -Wall -Wextra -Iinclude

echo [Citu] Phase 1: skeleton only — no src/*.c to compile yet.
echo [Citu] Checking headers with gcc -fsyntax-only ...

%CC% %CFLAGS% -fsyntax-only -x c include/common.h
if errorlevel 1 goto :fail
%CC% %CFLAGS% -fsyntax-only -x c include/token.h
if errorlevel 1 goto :fail
%CC% %CFLAGS% -fsyntax-only -x c include/types.h
if errorlevel 1 goto :fail
%CC% %CFLAGS% -fsyntax-only -x c include/ast.h
if errorlevel 1 goto :fail
%CC% %CFLAGS% -fsyntax-only -x c include/symtab.h
if errorlevel 1 goto :fail
%CC% %CFLAGS% -fsyntax-only -x c include/ir.h
if errorlevel 1 goto :fail

echo [Citu] All headers passed syntax check.
echo [Citu] Done.
exit /b 0

:fail
echo [Citu] Header check FAILED.
exit /b 1
