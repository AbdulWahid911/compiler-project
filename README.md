# Citu Compiler

A simple multi-phase compiler for **Citu**, a C-like language with Roman Urdu keywords.  
Course project — Compiler Construction.

| Field | Value |
|-------|-------|
| Student | Abdul Wahid |
| Roll No | BSCS23189 |
| Host language | C11 |
| Target (Phase 6) | x86-64 NASM, Windows x64 (`nasm -f win64` + MinGW `gcc`) |

**Current status: Phase 1 complete** — design document, example programs, header declarations, and repo skeleton only. No lexer/parser/codegen yet.

## Language (short)

- Types: `adad` (int32), `ashariya` (double), `harf` (char), `mantiqi` (bool), `khali` (void return)
- Entry: `adad asal() { ... }`
- I/O: `likho(...)` / `parho(target)` — type-driven, no format strings
- Source files: plain ASCII, extension `.citu`

Full rules: [`docs/Phase1_Citu_Design.md`](docs/Phase1_Citu_Design.md)

## Repo layout

```
README.md  PROJECT_SPEC.md  Makefile  build.bat  .gitignore
docs/Phase1_Citu_Design.md
examples/*.citu
include/*.h          # declarations only
src/                 # Phases 2–6
tests/
out/                 # generated artifacts (gitignored)
```

## Windows build (Phases 2+)

**Tools:** MinGW-w64 `gcc`, `mingw32-make`, and (Phase 6) NASM.

```bat
REM After Phase 2 sources exist:
mingw32-make
REM or:
build.bat
```

**Phase 1 check** (headers only):

```bat
build.bat
REM or:
mingw32-make check-headers
```

Requires `gcc` on `PATH` (`-std=c11 -Wall -Wextra -Iinclude -fsyntax-only`).

## Planned CLI

```
citu.exe prog.citu [--emit-tokens] [--emit-ast] [--emit-tac] [-O1|-O2] [-o prog.exe]
```

| Flag | Output under `out/` |
|------|---------------------|
| `--emit-tokens` | `<base>.tokens` |
| `--emit-ast` | `<base>.ast.txt` |
| `--emit-tac` | `<base>.tac` |
| `-O1` | `<base>.opt1.tac` |
| `-O2` | `<base>.opt2.tac`, `<base>.opt.report.txt` |
| `-o` | executable path (default `out/<base>.exe`) |

Backend chain: `.asm` → `nasm -f win64` → `.obj` → `gcc … -o .exe`.

## Examples

| File | Demonstrates |
|------|----------------|
| `examples/01_hello_factorial.citu` | recursion, `mustaqil`, `agar`/`magar` |
| `examples/02_loops_arrays.citu` | loops, array, `parho`, `roko`/`jari` |
| `examples/03_functions_logic.citu` | `khali`, floats, bool logic, GCD/prime |

## Phases

1. Design & skeleton ← **you are here**
2. Lexer + recursive-descent parser
3. Semantic analysis
4. TAC generation
5. Simple optimizer
6. x86-64 NASM backend
