# Citu Compiler

Simple multi-phase compiler for **Citu** (C-like language with Roman Urdu keywords), written in C11 for Windows (MinGW-w64).

## Status

- [x] Phase 1 — design, examples, headers
- [x] Phase 2 — Lexer and parser
- [x] Phase 3 — Semantic analysis
- [x] Phase 4 — TAC codegen + slight opt1 cleanup
- [x] Phase 5 — Optimizer (opt2: copy/const prop, CSE, liveness, DCE)
- [ ] Phase 6 — x86-64 backend

## Build

```bat
build.bat
REM or:
mingw32-make
```

## CLI

```bat
citu.exe prog.citu
citu.exe prog.citu --emit-tac --emit-opt1 --emit-opt2 --emit-report -O2
```

| Flag | Output under `out/` |
|------|---------------------|
| `--emit-tokens` | `<base>.tokens` |
| `--emit-ast` | `<base>.ast.txt` |
| `--emit-sym` | `<base>.sym.txt` |
| `--emit-typed-ast` | `<base>.ast.typed.txt` |
| `--emit-tac` | `<base>.tac` |
| `--emit-opt1` | `<base>.opt1.tac` |
| `--emit-opt2` | `<base>.opt2.tac` |
| `--emit-report` | `<base>.opt.report.txt` |
| `-O1` | run opt1 + short stats line |
| `-O2` | run opt1 then opt2 + `opt2: N -> M` line |
| `--out-dir DIR` | output folder (default `out`) |

Exit codes: `0` ok, `1` errors, `2` bad usage.

## Tests

```bat
cd tests
run_tests.bat
```

## Docs

See `docs/Phase1_Citu_Design.md` and `PROJECT_SPEC.md`.
