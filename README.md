# Citu Compiler

Simple multi-phase compiler for **Citu** (C-like, Roman Urdu keywords), written in C11.

| Field | Value |
|-------|-------|
| Student | Abdul Wahid |
| Roll No | BSCS23189 |
| Host | C11 (MinGW-w64 gcc) |
| Target (Phase 6) | x86-64 NASM, Windows x64 |

## Status

- [x] Phase 1 — design, examples, headers
- [x] Phase 2 — Lexer and parser
- [x] Phase 3 — Semantic analysis
- [ ] Phase 4 — TAC generation
- [ ] Phase 5 — Optimizer
- [ ] Phase 6 — x86-64 backend

## Build

```bat
build.bat
REM or:
mingw32-make
```

## CLI (Phase 3)

```bat
citu.exe prog.citu
citu.exe prog.citu --emit-tokens --emit-ast --emit-sym --emit-typed-ast
```

| Flag | Output |
|------|--------|
| `--emit-tokens` | `out/<base>.tokens` |
| `--emit-ast` | `out/<base>.ast.txt` |
| `--emit-sym` | `out/<base>.sym.txt` |
| `--emit-typed-ast` | `out/<base>.ast.typed.txt` |
| `--out-dir DIR` | output directory (default `out`) |

Exit: `0` success (warnings OK), `1` errors, `2` usage/I/O.

## Tests

```bat
cd tests
run_tests.bat
```

## Docs

`docs/Phase1_Citu_Design.md`, `PROJECT_SPEC.md`
