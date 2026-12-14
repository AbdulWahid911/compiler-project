# Citu Compiler

Simple multi-phase compiler for **Citu** (C-like language with Roman Urdu keywords), written in C11 for Windows (MinGW-w64).

## Status

- [x] Phase 1 — design, examples, headers
- [x] Phase 2 — Lexer and parser
- [x] Phase 3 — Semantic analysis
- [x] Phase 4 — TAC codegen + slight opt1 cleanup
- [x] Phase 5 — Optimizer (opt2: copy/const prop, CSE, liveness, DCE)
- [x] Phase 6 — Windows executable output (NASM x86-64 + MinGW link)

## Build the compiler

```bat
build.bat
REM or:
mingw32-make
```

Needs `gcc` (MinGW-w64) and `nasm` on `PATH`.

## How to compile a Citu program

```bat
citu.exe examples\01_hello_factorial.citu --build
citu.exe examples\01_hello_factorial.citu --build -O2 -o out\fact.exe
out\01_hello_factorial.exe
```

1. `citu.exe` emits NASM (`out\<base>.asm`)
2. `nasm -f win64` makes an object
3. `gcc` links with the C runtime (`printf` / `scanf`) into an `.exe`

## CLI

| Flag | Meaning |
|------|---------|
| `--emit-tac` / `--emit-opt1` / `--emit-opt2` | write TAC files |
| `--emit-asm` | write `.asm` only |
| `--build` | asm + obj + exe |
| `-o path.exe` | exe path (implies `--build`) |
| `-O1` / `-O2` | optimize before backend |
| `--keep-temps` | keep `.obj` |
| `--out-dir DIR` | output folder (default `out`) |

## Tests

```bat
cd tests
run_tests.bat
```

## Docs

See `docs/Phase1_Citu_Design.md` and `PROJECT_SPEC.md`.
