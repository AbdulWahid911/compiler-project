# PROJECT: Citu Compiler (Compiler Construction Course): SIMPLE VERSION

## 0. Role and rules
Build a complete but SIMPLE compiler for **Citu**, a C-like language whose keywords are Roman Urdu. The compiler is written in **C11**. Delivery is in phases.

**Right now we are ONLY doing Phase 1: design, documentation, and project skeleton.**
Do NOT write the lexer, parser, semantic analyzer, or any compiler logic. Produce only: the design document, 3 example programs, header files (declarations only), and the repo skeleton.

- Student: Abdul Wahid, Roll No: BSCS23189
- OS: Windows 10/11
- Tools: MinGW-w64 gcc, mingw32-make, plus a `build.bat` fallback. No flex/bison/ANTLR. Later phases use a hand-written lexer and recursive-descent parser.
- Backend (Phase 6): x86-64 NASM, Windows x64 calling convention, `nasm -f win64`, linked with MinGW `gcc` to produce `.exe`.
- Principle: **keep everything as simple as possible.** If something is ambiguous, choose the simplest option and write it down. Every decision here is binding for Phases 2-6.
- Style: `snake_case` for functions/variables, `PascalCase` for typedef'd structs, `UPPER_CASE` for enum constants and macros.
- The repo layout goes at the repo ROOT. First delete any leftover Next.js/other scaffolding. Do NOT create a nested `citu-compiler/` folder.
- Markdown only for docs (no PDF/DOCX).

## 1. Language overview
Statically typed, C-like, procedural.
- Types: `adad` (32-bit int), `ashariya` (64-bit double), `harf` (8-bit char), `mantiqi` (bool), `khali` (void, only as a function return type)
- Global and local variables; global and local `mustaqil` constants
- Fixed-size 1-D arrays: `adad a[10];` (positive integer-literal size, no initializer lists, cannot be passed to functions; arrays are global or local only, so helper functions use global arrays)
- Functions with parameters and recursion. NO forward declarations: a function must be defined before it is called (a function may call itself).
- Entry point: `adad asal() { ... }`
- Statements end with `;`, blocks use `{ }`, comments are `//` and `/* */`
- Plain ASCII source, file extension `.citu`
- No pointers, no structs, no string variables (string literals appear only inside `likho`)

## 2. Keywords (fixed, do not change)
| Citu | C | Meaning |
|---|---|---|
| adad | int | integer |
| ashariya | double | floating |
| harf | char | character |
| mantiqi | bool | boolean |
| khali | void | no value |
| mustaqil | const | constant |
| agar | if | if |
| magar | else | else |
| jabtak | while | while loop |
| dohrao | for | for loop |
| karo | do | do-while: `karo { ... } jabtak (cond);` |
| roko | break | break |
| jari | continue | continue |
| wapas | return | return |
| likho | printf | print |
| parho | scanf | read |
| sahi | true | true |
| ghalat | false | false |
| asal | main | entry function name |

**Note (Phase 1 binding):** The original prompt table listed the boolean Citu keyword as `bool`; this copy records the binding decision that the Citu keyword is **`mantiqi`** (consistent with §1 and semantic rules). See `docs/Phase1_Citu_Design.md`.

Keywords are case-sensitive and reserved. `asal` is valid only as the entry function name.
Operators/punctuation: `+ - * / % = == != < <= > >= && || ! ++ -- += -= *= /= ( ) { } [ ] ; ,`
(There is NO `%=`.)

## 3. Binding language rules

**I/O (type-driven, no format strings, no `&`):**
- `likho(arg1, arg2, ...);` Each arg is a string literal or an expression of type adad, ashariya, harf or mantiqi. Args print in order, with no automatic spaces and no automatic newline. A newline is printed only via `"\n"` inside a string literal. A mantiqi prints as 1 or 0. Example: `likho("n = ", n, "\n");`
- `parho(target);` Exactly one target: a variable or an array element of type adad, ashariya or harf. Never a constant/mustaqil, never mantiqi. Examples: `parho(n);` `parho(a[i]);`
- The compiler (Phase 6) chooses the printf/scanf format from the static type. TAC uses: `print_int, print_float, print_char, print_str, read_int, read_float, read_char`.

**Statements and expressions:**
- Assignment (`=`, `+=`, `-=`, `*=`, `/=`) is a STATEMENT only, never an expression. `a = b = 1` is a syntax error.
- `++` and `--` (prefix and postfix) apply only to adad variables or array elements, and are allowed only as standalone statements and in the `dohrao` update clause. Never inside larger expressions.
- `dohrao (init; cond; update)`: init and update are each empty or a single assignment / `++` / `--`; init may also be a local variable declaration. cond may be empty (meaning true).
- Relational and logical operators produce `mantiqi`. `&&` and `||` SHORT-CIRCUIT (the TAC design must show this with labels and jumps).
- Globals may be initialized only with literals, otherwise default to zero. A global `mustaqil` must have a literal initializer.
- Dangling else: `magar` binds to the nearest unmatched `agar`.
- Implicit conversions: harf -> adad -> ashariya allowed. ashariya -> adad and adad -> harf are errors (the language has no casts). mantiqi converts to nothing and nothing converts to mantiqi. Conditions must be of type mantiqi.
- adad / adad is integer division. `%` works only on adad.
- A `khali` function cannot return a value; a non-khali function must return on all paths (document this as a Phase 3 warning, not an error, to stay simple).

## 4. Deliverables: repo structure
```
/ (repo root)
├── README.md
├── PROJECT_SPEC.md
├── Makefile
├── build.bat
├── .gitignore
├── docs/
│   └── Phase1_Citu_Design.md
├── examples/
│   ├── 01_hello_factorial.citu
│   ├── 02_loops_arrays.citu
│   └── 03_functions_logic.citu
├── include/
│   ├── common.h
│   ├── token.h
│   ├── ast.h
│   ├── types.h
│   ├── symtab.h
│   └── ir.h
├── src/.gitkeep
├── tests/.gitkeep
└── out/
```

## 5–6.
See the original Phase 1 prompt and `docs/Phase1_Citu_Design.md` for the four design sections, quality checklist, intermediate formats, and CLI plan.
