# Phase 1 — Citu Language & Compiler Design

**Student:** Abdul Wahid · **Roll No:** BSCS23189  
**Course:** Compiler Construction · **Language:** Citu (Roman-Urdu keywords) · **Host:** C11  
**Principle:** Keep everything as simple as possible. Decisions in this document are binding for Phases 2–6.

**Binding decision — boolean keyword:** The language overview and semantic rules name the boolean type `mantiqi`. The keyword table’s Citu column listing `bool` is treated as a typo for the C equivalent; **Citu source uses `mantiqi`**, token `TOK_MANTIQI`. All other keywords match the fixed table exactly.

---

## Section 1. Example Programs

Code below is identical to the files in `/examples/`.

### 1.1 `01_hello_factorial.citu`

**Features:** `asal`, `likho`, locals, global `mustaqil`, recursive function, `agar`/`magar`, `wapas`.

```citu
/* 01_hello_factorial.citu — asal, likho, mustaqil, recursion, agar/magar */
mustaqil adad MAX_N = 10;

adad factorial(adad n) {
    agar (n <= 1) {
        wapas 1;
    } magar {
        wapas n * factorial(n - 1);
    }
}

adad asal() {
    adad n;
    n = 5;
    likho("Hello Citu!\n");
    likho("factorial(", n, ") = ", factorial(n), "\n");
    agar (n > MAX_N) {
        likho("n too large\n");
    } magar {
        likho("done\n");
    }
    wapas 0;
}
```

**Expected output (no input):**
```
Hello Citu!
factorial(5) = 120
done
```

---

### 1.2 `02_loops_arrays.citu`

**Features:** global 1-D array, `parho`, `dohrao`, `jabtak`, `karo`…`jabtak`, `roko`, `jari`, sum and max.

```citu
/* loops, arrays, parho, roko, jari */
adad a[10];

adad asal() {
    adad n;
    adad i;
    adad sum;
    adad maxv;
    likho("Enter n (1-10): ");
    parho(n);
    dohrao (i = 0; i < n; i++) {
        likho("a[", i, "] = ");
        parho(a[i]);
    }
    sum = 0;
    maxv = a[0];
    i = 0;
    jabtak (i < n) {
        sum = sum + a[i];
        agar (a[i] > maxv) { maxv = a[i]; }
        i++;
    }
    i = 0;
    karo {
        agar (a[i] < 0) { i++; jari; }
        likho("pos ", a[i], "\n");
        i++;
        agar (i >= n) { roko; }
    } jabtak (i < n);
    likho("sum = ", sum, "\n");
    likho("max = ", maxv, "\n");
    wapas 0;
}
```

**Sample input:**
```
4
3
-1
7
2
```

**Expected output:**
```
Enter n (1-10): a[0] = a[1] = a[2] = a[3] = pos 3
pos 7
pos 2
sum = 11
max = 7
```

*(Prompts and values appear with no automatic spaces/newlines between `likho` args; `-1` is skipped via `jari`.)*

---

### 1.3 `03_functions_logic.citu`

**Features:** `khali` function, `ashariya`, `harf`, `mantiqi`, `sahi`/`ghalat`, `&&`/`||`/`!`, nested `agar`/`magar`, GCD + prime check, `++` and `*=` / `+=`.

```citu
/* khali, ashariya, harf, mantiqi, gcd, ++, += */
khali greet(harf c) {
    likho("char = ", c, "\n");
}

adad gcd(adad x, adad y) {
    jabtak (y != 0) {
        adad t;
        t = y;
        y = x % y;
        x = t;
    }
    wapas x;
}

mantiqi is_prime(adad n) {
    adad i;
    agar (n <= 1) { wapas ghalat; }
    dohrao (i = 2; i * i <= n; i++) {
        agar (n % i == 0) { wapas ghalat; }
    }
    wapas sahi;
}

adad asal() {
    ashariya x;
    ashariya y;
    mantiqi ok;
    adad g;
    x = 3.5;
    y = 2.0;
    x *= y;
    likho("x = ", x, "\n");
    greet('A');
    g = gcd(48, 18);
    likho("gcd = ", g, "\n");
    ok = is_prime(7) && !is_prime(8);
    agar (ok || ghalat) {
        agar (sahi) { likho("prime logic ok\n"); }
        magar { likho("inner else\n"); }
    } magar { likho("outer else\n"); }
    g++;
    g += 1;
    likho("g = ", g, "\n");
    wapas 0;
}
```

**Expected output (no input):**
```
x = 7.000000
char = A
gcd = 6
prime logic ok
g = 8
```

*(Float printing format is chosen by the Phase 6 backend; default shown is `%f`-style.)*

### Keyword coverage

| Keyword | Program |
|---------|---------|
| adad, mustaqil, asal, likho, agar, magar, wapas | 01 |
| jabtak, dohrao, karo, roko, jari, parho | 02 |
| khali, ashariya, harf, mantiqi, sahi, ghalat | 03 |

All table keywords appear in at least one example. Hand-checked against the EBNF in Section 2.2.

---

## Section 2. Citu Language Grammar

### 2.1 Lexical rules

**Whitespace** (`[ \t\r\n]+`) and comments are skipped (not emitted as tokens):

- Line comment: `//` … end of line
- Block comment: `/*` … `*/` (no nesting)

**Longest match:** prefer `<=` over `<`, `>=` over `>`, `==` over `=`, `!=` over `!`, `&&` over `&` (single `&` is illegal), `||` over `|` (single `|` is illegal), `++` over `+`, `--` over `-`, `+=` over `+`, etc.

**Locations:** every token stores 1-based `line` and `col` of its first character.

| Token class | TokenType | Pattern / form |
|-------------|-----------|----------------|
| keyword adad | `TOK_ADAD` | `adad` |
| keyword ashariya | `TOK_ASHARIYA` | `ashariya` |
| keyword harf | `TOK_HARF` | `harf` |
| keyword mantiqi | `TOK_MANTIQI` | `mantiqi` |
| keyword khali | `TOK_KHALI` | `khali` |
| keyword mustaqil | `TOK_MUSTAQIL` | `mustaqil` |
| keyword agar | `TOK_AGAR` | `agar` |
| keyword magar | `TOK_MAGAR` | `magar` |
| keyword jabtak | `TOK_JABTAK` | `jabtak` |
| keyword dohrao | `TOK_DOHRAO` | `dohrao` |
| keyword karo | `TOK_KARO` | `karo` |
| keyword roko | `TOK_ROKO` | `roko` |
| keyword jari | `TOK_JARI` | `jari` |
| keyword wapas | `TOK_WAPAS` | `wapas` |
| keyword likho | `TOK_LIKHO` | `likho` |
| keyword parho | `TOK_PARHO` | `parho` |
| keyword sahi | `TOK_SAHI` | `sahi` |
| keyword ghalat | `TOK_GHALAT` | `ghalat` |
| keyword asal | `TOK_ASAL` | `asal` |
| identifier | `TOK_IDENTIFIER` | `[A-Za-z_][A-Za-z0-9_]*` (after keyword check) |
| int literal | `TOK_INT_LITERAL` | `[0-9]+` |
| float literal | `TOK_FLOAT_LITERAL` | `[0-9]+\.[0-9]+` |
| char literal | `TOK_CHAR_LITERAL` | `'([^'\\]|\\[nt0'\\])'` |
| string literal | `TOK_STRING_LITERAL` | `"([^"\\]|\\[nt"\\])*"` |
| + | `TOK_PLUS` | `+` |
| - | `TOK_MINUS` | `-` |
| * | `TOK_STAR` | `*` |
| / | `TOK_SLASH` | `/` |
| % | `TOK_PERCENT` | `%` |
| = | `TOK_ASSIGN` | `=` |
| == | `TOK_EQ` | `==` |
| != | `TOK_NE` | `!=` |
| < | `TOK_LT` | `<` |
| <= | `TOK_LE` | `<=` |
| > | `TOK_GT` | `>` |
| >= | `TOK_GE` | `>=` |
| && | `TOK_AND` | `&&` |
| \|\| | `TOK_OR` | `\|\|` |
| ! | `TOK_NOT` | `!` |
| ++ | `TOK_PLUSPLUS` | `++` |
| -- | `TOK_MINUSMINUS` | `--` |
| += | `TOK_PLUS_ASSIGN` | `+=` |
| -= | `TOK_MINUS_ASSIGN` | `-=` |
| *= | `TOK_STAR_ASSIGN` | `*=` |
| /= | `TOK_SLASH_ASSIGN` | `/=` |
| ( ) { } [ ] ; , | matching `TOK_*` | single character |
| end of file | `TOK_EOF` | — |
| lexical error | `TOK_ERROR` | — |

**Lexical error cases:**

1. Illegal character (e.g. `@`, `` ` ``, single `&` / `|`)
2. Unterminated string or character literal
3. Unterminated block comment
4. Malformed number (e.g. `1.` or `.5` — float **requires** digits on both sides of `.`; also `12abc` glued digit+ident)
5. Empty or bad char escape (e.g. `'`, `'ab'`, `'\x'`)
6. Integer literal outside 32-bit signed range

**Binding (Phase 2):** lexical errors are reported to `DiagList` and scanning continues; **`TOK_ERROR` is never inserted into `TokenList`**.

Keywords are case-sensitive. `asal` is lexed as `TOK_ASAL` and is valid **only** as the entry function name (enforced in Phase 3).

---

### 2.2 Syntax rules (EBNF)

Conventions: `"..."` terminal/keyword, `Name` nonterminal, `[ X ]` optional, `{ X }` zero-or-more, `( A | B )` choice. **No left recursion.** `{ }` on binary operators encodes left-associativity for recursive descent.

```ebnf
Program       = { GlobalDecl } EOF ;

GlobalDecl    = ConstDecl
              | VarDecl
              | FuncDecl ;

(* After seeing type [mustaqil] TypeSpec IDENT, look ahead:
   '('  => FuncDecl
   '[' | ';' | '=' => VarDecl / ConstDecl
   Needs up to 3-token lookahead at top level. *)

TypeSpec      = "adad" | "ashariya" | "harf" | "mantiqi" | "khali" ;
              (* khali only legal as function return type *)

ConstDecl     = "mustaqil" TypeSpec IDENT "=" GlobalInit ";" ;
              (* TypeSpec ≠ khali; initializer required syntactically *)

VarDecl       = TypeSpec IDENT [ "[" INT_LITERAL "]" ] [ "=" GlobalInit ] ";" ;
              (* globals: initializer is GlobalInit if present; array: no initializer;
                 TypeSpec ≠ khali; elem = adad|ashariya|harf|mantiqi;
                 array size INT_LITERAL must be > 0 *)

GlobalInit    = [ "-" ] Literal ;
              (* Phase 2 binding: one optional leading '-' on numeric literals only;
                 sahi/ghalat/char may not be negated *)

FuncDecl      = TypeSpec ( IDENT | "asal" ) "(" [ ParamList ] ")" Block ;
ParamList     = Param { "," Param } ;
Param         = TypeSpec IDENT ;   (* no arrays as parameters *)

Block         = "{" { Stmt } "}" ;

Stmt          = LocalDecl
              | AssignStmt
              | IncDecStmt
              | CallStmt
              | IfStmt
              | WhileStmt
              | ForStmt
              | DoWhileStmt
              | BreakStmt
              | ContinueStmt
              | ReturnStmt
              | PrintStmt
              | ReadStmt
              | Block ;

LocalDecl     = [ "mustaqil" ] TypeSpec IDENT [ "[" INT_LITERAL "]" ] [ "=" Expr ] ";" ;
              (* locals may use a full Expr initializer; local mustaqil needs initializer;
                 arrays: positive INT_LITERAL size, no initializer *)

AssignStmt    = LValue AssignOp Expr ";" ;
AssignOp      = "=" | "+=" | "-=" | "*=" | "/=" ;
              (* assignment is a STATEMENT only — never an Expr *)

IncDecStmt    = ( "++" | "--" ) LValue ";"
              | LValue ( "++" | "--" ) ";" ;

CallStmt      = IDENT "(" [ ArgList ] ")" ";" ;

IfStmt        = "agar" "(" Expr ")" Stmt [ "magar" Stmt ] ;
WhileStmt     = "jabtak" "(" Expr ")" Stmt ;
ForStmt       = "dohrao" "(" [ ForInit ] ";" [ Expr ] ";" [ ForUpdate ] ")" Stmt ;
ForInit       = LocalDeclNoSemi | AssignNoSemi | IncDecNoSemi ;
ForUpdate     = AssignNoSemi | IncDecNoSemi ;
              (* LocalDeclNoSemi / AssignNoSemi / IncDecNoSemi = same forms without trailing ';' *)
DoWhileStmt   = "karo" Stmt "jabtak" "(" Expr ")" ";" ;
BreakStmt     = "roko" ";" ;
ContinueStmt  = "jari" ";" ;
ReturnStmt    = "wapas" [ Expr ] ";" ;
PrintStmt     = "likho" "(" ArgList ")" ";" ;
ReadStmt      = "parho" "(" LValue ")" ";" ;

ArgList       = Arg { "," Arg } ;
Arg           = STRING_LITERAL | Expr ;

LValue        = IDENT [ "[" Expr "]" ] ;

(* Expression grammar — precedence encoded; no left recursion *)
Expr          = LogicOr ;
LogicOr       = LogicAnd { "||" LogicAnd } ;
LogicAnd      = Equality { "&&" Equality } ;
Equality      = Relational { ( "==" | "!=" ) Relational } ;
Relational    = Additive { ( "<" | "<=" | ">" | ">=" ) Additive } ;
Additive      = Term { ( "+" | "-" ) Term } ;
Term          = Unary { ( "*" | "/" | "%" ) Unary } ;
Unary         = ( "!" | "-" ) Unary | Primary ;
Primary       = IDENT [ "(" [ ArgList ] ")" | "[" Expr "]" ]
              | Literal
              | "(" Expr ")" ;

Literal       = INT_LITERAL | FLOAT_LITERAL | CHAR_LITERAL
              | "sahi" | "ghalat" ;
              (* STRING_LITERAL only appears inside likho ArgList, not as Expr *)
```

**Lookahead notes:**

| Site | Lookahead | Why |
|------|-----------|-----|
| Top-level / local decl vs function | **3 tokens** | `TypeSpec IDENT (` → function; `TypeSpec IDENT [`;`/`=`/`[` → variable |
| `Stmt` start | **1 token** | keyword / IDENT / `{` / `++` / `--` |
| After `IDENT` in Primary | **1 token** | `(` call, `[` index, else bare ident |
| `ForInit` | **1–2 tokens** | type keyword ⇒ decl; IDENT/`++`/`--` ⇒ assign or inc |
| Assignment vs call vs inc | **2 tokens** | `IDENT =` / `IDENT +=` / `IDENT (` / `IDENT ++` / `IDENT [` |

One-token lookahead is enough for almost all statement dispatch; **3-token lookahead is required** only to distinguish function vs variable at declaration sites.

---

### 2.3 Precedence / associativity

| Rank | Operators | Associativity | Produces |
|------|-----------|---------------|----------|
| 1 (highest) | unary `!` `-` | right | mantiqi / numeric |
| 2 | `*` `/` `%` | left | numeric |
| 3 | `+` `-` | left | numeric |
| 4 | `<` `<=` `>` `>=` | left | mantiqi |
| 5 | `==` `!=` | left | mantiqi |
| 6 | `&&` | left (short-circuit) | mantiqi |
| 7 (lowest) | `\|\|` | left (short-circuit) | mantiqi |

Assignment and `++`/`--` are **not** expression operators.

---

### 2.4 Dangling-else rule

`magar` binds to the **nearest unmatched** `agar`. Equivalent to parsing:

```ebnf
IfStmt = "agar" "(" Expr ")" Stmt [ "magar" Stmt ] ;
```

with the optional `magar` greedily attached to the innermost `agar` that lacks one.

---

### 2.5 Static semantic rules (Phase 3)

**Implicit conversions** (allowed only as shown; no casts in the language):

| From \ To | adad | ashariya | harf | mantiqi | khali |
|-----------|------|----------|------|---------|-------|
| adad | id | yes | **error** | **error** | — |
| ashariya | **error** | id | **error** | **error** | — |
| harf | yes | yes (via adad) | id | **error** | — |
| mantiqi | **error** | **error** | **error** | id | — |

- Conditions of `agar` / `jabtak` / `dohrao` / `karo` must have type **mantiqi**.
- `adad / adad` is integer division. `%` only on **adad** × **adad**.
- **Declare before use** in the current or an outer scope. No forward declarations: a function must be **defined** before any call (self-recursion allowed).
- Scopes: global → function parameters → block. Locals shadow outer names. No duplicate name in the **same** scope.
- `asal` must exist exactly once as `adad asal()` (zero parameters).
- Call: arity and parameter types must match (with allowed conversions).
- Return: `khali` forbids a value; non-`khali` return expr must convert to the return type. **Missing return on some paths → warning (not error)** in Phase 3.
- `roko` / `jari` only inside a loop.
- Array index expression must be **adad** (after conversion from `harf` if needed). Arrays cannot be parameters or assigned as wholes.
- `mustaqil`: must have initializer; never appear as assign/`++`/`--`/`parho` target. Global `mustaqil` initializer must be a **literal**.
- Global non-const scalars: literal initializer or default **zero**. Arrays: no initializer lists; elements default to zero.
- `likho` args: string literal, or expr of type adad / ashariya / harf / mantiqi (`mantiqi` prints as `1`/`0`).
- `parho` target: modifiable variable or array element of type adad / ashariya / harf only.
- `asal` keyword may not be used as an ordinary identifier.
- Calling `asal` from user code is an error (Phase 3).
- `asal` with a non-`adad asal()` signature is an error at its declaration.

**Phase 3 binding — typed AST / conversions:** Implicit conversions are **not** inserted as AST nodes. Each expression node stores its result `Type*`; Phase 4 compares operand types and emits `itof` when needed. `Node.sym` links identifiers/calls/decls to their `Symbol*` after analysis.

---

### 2.6 Diagnostic format

```
<file>:<line>:<col>: error: <message>
<file>:<line>:<col>: warning: <message>
```

Stop reporting new **errors** after `DIAG_MAX_ERRORS` (20). Warnings do not count toward that cap.

**Lexical (examples):**
```
examples/bad.citu:3:8: error: illegal character '@'
examples/bad.citu:4:1: error: unterminated string literal
examples/bad.citu:5:3: error: malformed float literal
```

**Syntax (examples):**
```
examples/bad.citu:6:10: error: expected ';' after statement
examples/bad.citu:7:5: error: expected ')' after condition
examples/bad.citu:8:1: error: unexpected token 'magar'
```

**Semantic (examples):**
```
examples/bad.citu:9:12: error: undeclared identifier 'x'
examples/bad.citu:10:5: error: cannot assign to mustaqil 'MAX_N'
examples/bad.citu:11:14: warning: control reaches end of non-khali function 'f'
```

---

## Section 3. Data Structures (in C)

Style: `snake_case` functions/fields, `PascalCase` typedef structs (via `typedef struct Name Name`), `UPPER_CASE` enums/macros. All headers use include guards. Arena allocates tokens/AST/symbols — **no per-node free**.

**Canonical source:** every listing below is meant to match `include/*.h` byte-for-field. If this document and a header ever disagree, **the header file wins** and must be updated together with this section.

---

### 3.1 `SourceLoc`, `Arena`, `Diagnostic`, `DiagList` — `include/common.h`

**Purpose:** locations, bump allocator, error list, dynamic-array macros.  
**Produced/consumed:** all phases. **Alloc:** arena buffer via `malloc` in `arena_init`; freed once in `arena_free_all`. Diag messages may use `malloc`/`free` independently.

```c
#ifndef CITU_COMMON_H
#define CITU_COMMON_H

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef struct SourceLoc {
    const char *file;
    int line;
    int col;
} SourceLoc;

typedef struct Arena {
    char *buf;
    size_t size;
    size_t used;
} Arena;

void arena_init(Arena *a, size_t capacity);
void *arena_alloc(Arena *a, size_t nbytes);
void arena_free_all(Arena *a);

typedef enum DiagSeverity {
    DIAG_ERROR,
    DIAG_WARNING
} DiagSeverity;

typedef struct Diagnostic {
    DiagSeverity severity;
    SourceLoc loc;
    char *message;
} Diagnostic;

typedef struct DiagList {
    Diagnostic *items;
    size_t count;
    size_t capacity;
} DiagList;

#define DIAG_MAX_ERRORS 20

void diag_list_init(DiagList *list);
void diag_list_push(DiagList *list, DiagSeverity sev, SourceLoc loc, const char *msg);
void diag_list_free(DiagList *list);
int  diag_error_count(const DiagList *list);

#define DA_INIT_CAP 16

#define da_grow(list, elem_size)                                               \
    do {                                                                       \
        if ((list)->count >= (list)->capacity) {                               \
            size_t _nc = (list)->capacity ? (list)->capacity * 2 : DA_INIT_CAP; \
            void *_ni = realloc((list)->items, _nc * (elem_size));             \
            if (_ni) {                                                         \
                (list)->items = _ni;                                           \
                (list)->capacity = _nc;                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

#define da_push(list, item)                                                    \
    do {                                                                       \
        da_grow((list), sizeof(*(list)->items));                               \
        (list)->items[(list)->count++] = (item);                               \
    } while (0)

#endif /* CITU_COMMON_H */
```

**Complexity:** `arena_alloc` O(1) amortized; `da_push` O(1) amortized.

---

### 3.2 Tokens — `include/token.h`

**Phase 2** produces `TokenList`; later phases consume it.

```c
#ifndef CITU_TOKEN_H
#define CITU_TOKEN_H

#include "common.h"

typedef enum TokenType {
    /* Keywords */
    TOK_ADAD,
    TOK_ASHARIYA,
    TOK_HARF,
    TOK_MANTIQI,
    TOK_KHALI,
    TOK_MUSTAQIL,
    TOK_AGAR,
    TOK_MAGAR,
    TOK_JABTAK,
    TOK_DOHRAO,
    TOK_KARO,
    TOK_ROKO,
    TOK_JARI,
    TOK_WAPAS,
    TOK_LIKHO,
    TOK_PARHO,
    TOK_SAHI,
    TOK_GHALAT,
    TOK_ASAL,

    /* Literals and identifier */
    TOK_IDENTIFIER,
    TOK_INT_LITERAL,
    TOK_FLOAT_LITERAL,
    TOK_CHAR_LITERAL,
    TOK_STRING_LITERAL,

    /* Operators and punctuation */
    TOK_PLUS,          /* +   */
    TOK_MINUS,         /* -   */
    TOK_STAR,          /* *   */
    TOK_SLASH,         /* /   */
    TOK_PERCENT,       /* %   */
    TOK_ASSIGN,        /* =   */
    TOK_EQ,            /* ==  */
    TOK_NE,            /* !=  */
    TOK_LT,            /* <   */
    TOK_LE,            /* <=  */
    TOK_GT,            /* >   */
    TOK_GE,            /* >=  */
    TOK_AND,           /* &&  */
    TOK_OR,            /* ||  */
    TOK_NOT,           /* !   */
    TOK_PLUSPLUS,      /* ++  */
    TOK_MINUSMINUS,    /* --  */
    TOK_PLUS_ASSIGN,   /* +=  */
    TOK_MINUS_ASSIGN,  /* -=  */
    TOK_STAR_ASSIGN,   /* *=  */
    TOK_SLASH_ASSIGN,  /* /=  */
    TOK_LPAREN,        /* (   */
    TOK_RPAREN,        /* )   */
    TOK_LBRACE,        /* {   */
    TOK_RBRACE,        /* }   */
    TOK_LBRACKET,      /* [   */
    TOK_RBRACKET,      /* ]   */
    TOK_SEMI,          /* ;   */
    TOK_COMMA,         /* ,   */

    TOK_EOF,
    TOK_ERROR
} TokenType;

typedef struct Token {
    TokenType type;
    const char *lexeme;   /* points into source or arena */
    union {
        int    int_val;
        double float_val;
        char   char_val;
        char  *string_val;
    } value;
    SourceLoc loc;
} Token;

typedef struct TokenList {
    Token *items;
    size_t count;
    size_t capacity;
} TokenList;

void token_list_init(TokenList *list);
void token_list_push(TokenList *list, Token tok);
void token_list_free(TokenList *list);
const char *token_type_name(TokenType t);

#endif /* CITU_TOKEN_H */
```

---

### 3.3 AST — `include/ast.h`

**Phase 2** builds the tree; **Phase 3** fills `Type *type` and `Symbol *sym` (on decls/idents/calls); later phases walk it. Implicit conversions are not reified as AST nodes (see §2.5 Phase 3 binding).

**Tree shape (program):**

```
Program
├── VarDecl/ConstDecl/FuncDecl ...
└── FuncDecl asal
    └── Block
        ├── VarDecl / Stmt ...
        └── ...
```

**Full AST of `factorial` (from example 01):**

```
FuncDecl name=factorial ret=adad
└── Param name=n type=adad
└── Block
    └── IfStmt
        ├── cond: BinaryOp <=
        │         ├── Ident n
        │         └── Literal int 1
        ├── then: Block
        │         └── ReturnStmt
        │             └── Literal int 1
        └── else: Block
                  └── ReturnStmt
                      └── BinaryOp *
                          ├── Ident n
                          └── Call factorial
                              └── BinaryOp -
                                  ├── Ident n
                                  └── Literal int 1
```

```c
#ifndef CITU_AST_H
#define CITU_AST_H

#include "common.h"
#include "token.h"
#include "types.h"

typedef enum NodeKind {
    ND_PROGRAM,
    ND_FUNC_DECL,
    ND_PARAM,
    ND_VAR_DECL,
    ND_BLOCK,
    ND_IF_STMT,
    ND_WHILE_STMT,
    ND_FOR_STMT,
    ND_DO_WHILE_STMT,
    ND_BREAK_STMT,
    ND_CONTINUE_STMT,
    ND_RETURN_STMT,
    ND_PRINT_STMT,
    ND_READ_STMT,
    ND_EXPR_STMT,
    ND_ASSIGN,
    ND_INC_DEC,
    ND_BINARY_OP,
    ND_UNARY_OP,
    ND_CALL,
    ND_IDENTIFIER,
    ND_INDEX_EXPR,
    ND_LITERAL
} NodeKind;

typedef struct Node Node;

struct Node {
    NodeKind kind;
    SourceLoc loc;
    Type *type;   /* filled in Phase 3; NULL until then */

    union {
        struct {                  /* ND_PROGRAM */
            Node **decls;
            int decl_count;
        } program;

        struct {                  /* ND_FUNC_DECL */
            TypeKind ret_kind;    /* raw keyword kind before Type* built */
            const char *name;
            Node **params;
            int param_count;
            Node *body;           /* ND_BLOCK */
            int is_asal;
        } func_decl;

        struct {                  /* ND_PARAM */
            TypeKind type_kind;
            const char *name;
        } param;

        struct {                  /* ND_VAR_DECL */
            TypeKind type_kind;
            const char *name;
            int is_const;         /* mustaqil */
            int is_global;
            int array_len;        /* 0 = scalar; >0 = array */
            Node *init;           /* optional initializer expression */
        } var_decl;

        struct {                  /* ND_BLOCK */
            Node **stmts;
            int stmt_count;
        } block;

        struct {                  /* ND_IF_STMT */
            Node *cond;
            Node *then_branch;
            Node *else_branch;    /* may be NULL */
        } if_stmt;

        struct {                  /* ND_WHILE_STMT */
            Node *cond;
            Node *body;
        } while_stmt;

        struct {                  /* ND_FOR_STMT */
            Node *init;           /* decl, assign, inc/dec, or NULL */
            Node *cond;           /* NULL => true */
            Node *update;         /* assign, inc/dec, or NULL */
            Node *body;
        } for_stmt;

        struct {                  /* ND_DO_WHILE_STMT */
            Node *body;
            Node *cond;
        } do_while_stmt;

        struct {                  /* ND_BREAK_STMT / ND_CONTINUE_STMT: empty */ 
            int unused;
        } jump_stmt;

        struct {                  /* ND_RETURN_STMT */
            Node *expr;           /* NULL for bare wapas; */
        } return_stmt;

        struct {                  /* ND_PRINT_STMT */
            Node **args;
            int arg_count;
        } print_stmt;

        struct {                  /* ND_READ_STMT */
            Node *target;         /* Identifier or IndexExpr */
        } read_stmt;

        struct {                  /* ND_EXPR_STMT — call used as statement */
            Node *expr;
        } expr_stmt;

        struct {                  /* ND_ASSIGN */
            TokenType op;         /* = += -= *= /= */
            Node *lhs;
            Node *rhs;
        } assign;

        struct {                  /* ND_INC_DEC */
            TokenType op;         /* ++ or -- */
            int is_prefix;        /* 1 = prefix, 0 = postfix */
            Node *target;         /* Identifier or IndexExpr */
        } inc_dec;

        struct {                  /* ND_BINARY_OP */
            TokenType op;
            Node *left;
            Node *right;
        } binary;

        struct {                  /* ND_UNARY_OP */
            TokenType op;         /* ! or - */
            Node *operand;
        } unary;

        struct {                  /* ND_CALL */
            const char *name;
            Node **args;
            int arg_count;
        } call;

        struct {                  /* ND_IDENTIFIER */
            const char *name;
        } ident;

        struct {                  /* ND_INDEX_EXPR */
            Node *array;          /* Identifier */
            Node *index;
        } index_expr;

        struct {                  /* ND_LITERAL */
            TokenType lit_kind;   /* INT/FLOAT/CHAR/STRING/SAHI/GHALAT */
            union {
                int    int_val;
                double float_val;
                char   char_val;
                char  *string_val;
                int    bool_val;  /* 1 = sahi, 0 = ghalat */
            } value;
        } literal;
    } as;
};

Node *node_new(Arena *a, NodeKind kind, SourceLoc loc);

#endif /* CITU_AST_H */
```

**Alloc:** every `Node` from the arena. **Free:** `arena_free_all` at end of compilation.

---

### 3.4 Types — `include/types.h`

**Phase 3** creates and attaches `Type` values (also arena-allocated).

```c
#ifndef CITU_TYPES_H
#define CITU_TYPES_H

#include "common.h"

typedef enum TypeKind {
    TY_INT,      /* adad     */
    TY_FLOAT,    /* ashariya */
    TY_CHAR,     /* harf     */
    TY_BOOL,     /* mantiqi  */
    TY_VOID,     /* khali    */
    TY_ARRAY,
    TY_FUNC,
    TY_ERROR
} TypeKind;

typedef struct Type Type;

struct Type {
    TypeKind kind;
    Type *elem;          /* TY_ARRAY: element type */
    int array_len;       /* TY_ARRAY: fixed length (> 0) */
    Type *ret;           /* TY_FUNC: return type */
    Type **params;       /* TY_FUNC: parameter types */
    int param_count;     /* TY_FUNC: arity */
};

Type *type_int(Arena *a);
Type *type_float(Arena *a);
Type *type_char(Arena *a);
Type *type_bool(Arena *a);
Type *type_void(Arena *a);
Type *type_error(Arena *a);
Type *type_array(Arena *a, Type *elem, int len);
Type *type_func(Arena *a, Type *ret, Type **params, int nparams);
int   type_equal(const Type *a, const Type *b);
const char *type_kind_name(TypeKind k);

#endif /* CITU_TYPES_H */
```

---

### 3.5 Symbol table — `include/symtab.h`

**Phase 3** builds/looks up; **Phase 5/6** reads `stack_offset`.

Hash table with chaining, `SCOPE_BUCKETS = 64`, FNV-1a or simple string hash (Phase 3 choice: **simple polynomial hash mod 64**).

| Function | Effect | Time |
|----------|--------|------|
| `symtab_enter_scope` | push new `Scope`, `level++` | O(1) |
| `symtab_exit_scope` | pop current scope | O(1) (buckets abandoned to arena) |
| `symtab_declare` | insert in current scope; fail if duplicate | O(1) average |
| `symtab_lookup` | walk current → parents | O(depth) average |
| `symtab_lookup_current` | current scope only | O(1) average |

```c
#ifndef CITU_SYMTAB_H
#define CITU_SYMTAB_H

#include "common.h"
#include "types.h"

typedef enum SymbolKind {
    SYM_VAR,
    SYM_PARAM,
    SYM_FUNC,
    SYM_CONST
} SymbolKind;

typedef struct Symbol {
    const char *name;
    SymbolKind kind;
    Type *type;
    int scope_level;
    int is_const;
    int array_size;       /* 0 if not array */
    int stack_offset;     /* filled in Phase 5/6; 0 until then */
    SourceLoc loc;
    struct Symbol *next;  /* hash-chain link */
} Symbol;

#define SCOPE_BUCKETS 64

typedef struct Scope {
    Symbol *buckets[SCOPE_BUCKETS];
    struct Scope *parent;
    int level;
} Scope;

typedef struct SymbolTable {
    Scope *current;
    Arena *arena;
} SymbolTable;

void    symtab_init(SymbolTable *st, Arena *arena);
void    symtab_enter_scope(SymbolTable *st);
void    symtab_exit_scope(SymbolTable *st);
Symbol *symtab_declare(SymbolTable *st, const char *name, SymbolKind kind,
                       Type *type, int is_const, int array_size, SourceLoc loc);
Symbol *symtab_lookup(SymbolTable *st, const char *name);
Symbol *symtab_lookup_current(SymbolTable *st, const char *name);

#endif /* CITU_SYMTAB_H */
```

---

### 3.6 IR / TAC — `include/ir.h`

**Phase 4** emits unoptimized TAC; **Phase 5** optimizes; **Phase 6** consumes.

Naming: temps `t1..tn`, labels `L1..Ln`, string literals `str1..strn`.

```c
#ifndef CITU_IR_H
#define CITU_IR_H

#include "common.h"

/* ---- Three-address code opcodes ---- */
typedef enum TacOp {
    TAC_ASSIGN,       /* r = a */
    TAC_ADD,          /* r = a + b */
    TAC_SUB,          /* r = a - b */
    TAC_MUL,          /* r = a * b */
    TAC_DIV,          /* r = a / b */
    TAC_MOD,          /* r = a % b */
    TAC_NEG,          /* r = -a */
    TAC_NOT,          /* r = !a */
    TAC_ITOF,         /* r = itof a */
    TAC_EQ,           /* r = a == b */
    TAC_NE,           /* r = a != b */
    TAC_LT,           /* r = a <  b */
    TAC_LE,           /* r = a <= b */
    TAC_GT,           /* r = a >  b */
    TAC_GE,           /* r = a >= b */
    TAC_LABEL,        /* Ln: */
    TAC_GOTO,         /* goto Ln */
    TAC_IF_FALSE,     /* ifFalse a goto Ln */
    TAC_IF_TRUE,      /* if a goto Ln */
    TAC_PARAM,        /* param a */
    TAC_CALL,         /* r = call f, n   or   call f, n */
    TAC_RET,          /* ret   or   ret a */
    TAC_FUNC,         /* func name, nparams */
    TAC_ENDFUNC,      /* endfunc */
    TAC_ALOAD,        /* r = a[i] */
    TAC_ASTORE,       /* a[i] = t */
    TAC_PRINT_INT,
    TAC_PRINT_FLOAT,
    TAC_PRINT_CHAR,
    TAC_PRINT_STR,
    TAC_READ_INT,
    TAC_READ_FLOAT,
    TAC_READ_CHAR
} TacOp;

typedef enum TacOperandKind {
    TOP_NONE,
    TOP_TEMP,         /* t1..tn */
    TOP_VAR,          /* variable name */
    TOP_INT_CONST,
    TOP_FLOAT_CONST,
    TOP_LABEL,        /* L1..Ln */
    TOP_STRING_LABEL, /* str1..strn */
    TOP_NAME          /* function name for call/func */
} TacOperandKind;

typedef struct TacOperand {
    TacOperandKind kind;
    union {
        int    temp_id;
        char  *name;
        int    int_val;
        double float_val;
        int    label_id;
        int    string_id;
    } u;
} TacOperand;

typedef struct TacInstr {
    TacOp op;
    TacOperand arg1;
    TacOperand arg2;
    TacOperand result;
} TacInstr;

typedef struct TacFunction {
    char *name;
    int nparams;
    TacInstr *instrs;
    int instr_count;
    int instr_capacity;
    int temp_count;
    int label_count;
} TacFunction;

typedef struct TacProgram {
    TacFunction *funcs;
    int func_count;
    int func_capacity;
    int string_count;   /* str1..strn pool size */
} TacProgram;

/* Simple basic block for the optimizer (indices into TacFunction.instrs) */
#define BB_MAX_PRED 64
typedef struct BasicBlock {
    int id;
    int first_idx;
    int last_idx;
    int succ[2];        /* up to 2 successors */
    int succ_count;
    int pred[BB_MAX_PRED];
    int pred_count;
} BasicBlock;

void tac_program_init(TacProgram *p);
void tac_program_free(TacProgram *p);

/* Optimizer pass function pointer */
typedef int (*OptPassFn)(TacFunction *fn);

typedef struct OptPass {
    const char *name;
    OptPassFn run;
} OptPass;

/* Declared passes (implemented in later phases) */
int opt_constant_folding(TacFunction *fn);
int opt_copy_propagation(TacFunction *fn);
int opt_dead_code_elimination(TacFunction *fn);

#endif /* CITU_IR_H */
```

---

### 3.7 Optimizer

**Phase 4 part 2 (`opt1`):** small cleanup (`include/opt1.h`, `src/opt1.c`). Flags `-O1` / `--emit-opt1` → `.opt1.tac` (Section 4.1.1).

**Phase 5 (`opt2`):** CFG + local + global passes (`include/cfg.h`, `include/opt2.h`, `src/cfg.c`, `src/opt2.c`, `src/opt_report.c`).

Pipeline with `-O2`: TAC → opt1 → (Optimizer 1 → Optimizer 2)× until stable (max 10) → `.opt2.tac` / `.opt.report.txt`.

**CFG (`src/cfg.c`):** leaders at function start, every label, and every instruction after `goto` / `if` / `ifFalse` / `ret`. Successors from jumps; predecessors are the reverse.

**Optimizer 1 (per basic block, facts die at block end):**

1. Copy propagation (`x = y` → later uses of `x` become `y` until `x` or `y` is redefined; `call` kills copies involving globals; `read_*` kills the destination)
2. Constant propagation (same, constants only; then reuse `opt1_fold_and_algebra`)
3. Local CSE for pure ops (not `div`/`mod`/`fdiv`/loads/calls); second occurrence becomes a copy of the first result

**Optimizer 2 (whole function):**

1. Liveness: for each block  
   `live_out(B) = ∪ live_in(S)` over successors S  
   `live_in(B)  = use(B) ∪ (live_out(B) − def(B))`  
   Bits = locals + params + temps (not globals, not arrays). Globals are always treated as live.
2. DCE of dead temp/local defs with no side effects; dead `call` results become void calls; never remove `param`/`call`/`print_*`/`read_*`/`ret`/jumps/array stores; keep `div`/`mod`/`fdiv` unless divisor is a nonzero constant
3. Unreachable blocks + jump cleanup (`opt1_jump_cleanup`)

**Never optimize (intentionally left alone):** globals as dead stores; array memory; calls/prints/reads/params/returns (except dropping an unused call *result*); division by a non-constant; float algebraic identities from opt1.

---

### 3.8 Codegen / backend (`src/backend_x64.c`)

- **Slots:** every local, param and temp is an 8-byte stack slot at `[rbp - off]`. Arrays use contiguous element sizes (adad/mantiqi 4, ashariya 8, harf 1) with index 0 at the low address of the block.
- **No register allocator:** each TAC op loads into `eax`/`ecx` or `xmm0`/`xmm1`, computes, stores back.
- **Names:** `asal` → `main`; other functions → `citu_<name>`; globals → `g_<name>`; labels → `<asmname>_L<n>`.
- **`.data`:** string bytes as numeric `db`, float literals as `dq` with scientific form (so NASM does not treat `2` as an integer bit pattern), printf/scanf format strings.
- **Win64 frame:** `push rbp; mov rbp, rsp; sub rsp, N` with `N` multiple of 16. Includes locals + at least 32 bytes shadow for outgoing calls. 5th+ incoming args at `[rbp+48]`, `[rbp+56]`, …
- **Calls:** buffer `param` ops; on `call`, place args in `rcx/rdx/r8/r9` or `xmm0..xmm3` by position, extras at `[rsp+32+]`. Float `printf` duplicates the value into `xmm1` and `rdx`.
- **`fneg`:** `0.0 - x` via `subsd`. Float compares use `ucomisd`; `feq`/`fne` also check the parity flag (NaN only partly handled).

---

### 3.9 Diagnostics & memory

Already covered in `common.h`: `Diagnostic`, `DiagList`, `DIAG_MAX_ERRORS = 20`, `Arena` with `arena_init` / `arena_alloc` / `arena_free_all`.

---

### 3.10 Phase pipeline table

| Phase | Input | Output | Data structures | Source files |
|-------|-------|--------|-----------------|--------------|
| 1 Design | — | docs, headers, examples | — | `include/*.h` |
| 2 Lexer+Parser | `.citu` | `.tokens`, `.ast.txt`, AST | `Token`, `TokenList`, `Node` | `src/lexer.c`, `src/parser.c`, `src/main.c` |
| 3 Semantic | AST | `.sym.txt`, `.ast.typed.txt` | `Type`, `SymbolTable` | `src/semantic.c` |
| 4 TAC gen + opt1 | typed AST | `.tac`, `.opt1.tac` | `TacProgram`, `OptStats` | `src/codegen.c`, `src/opt1.c` |
| 5 Optimize | TAC | `.opt2.tac`, `.opt.report.txt` | `Cfg`, `BasicBlock`, `OptReport` | `src/cfg.c`, `src/opt2.c`, `src/opt_report.c` |
| 6 Backend | TAC | `.asm` → `.obj` → `.exe` | stack slots, float/string pools | `src/backend_x64.c`, `main.c` |

---

## Section 4. Intermediate File Format

All artifacts: `out/<basename>.<ext>` (source `foo.citu` → `out/foo.tac`, etc.).

| Stage | File | Format |
|-------|------|--------|
| Lexer | `.tokens` | header `# CITU TOKENS v1`, then `line<TAB>col<TAB>TOKEN_TYPE<TAB>lexeme` |
| Parser | `.ast.txt` | indented dump, 2 spaces per level |
| Semantic | `.sym.txt`, `.ast.typed.txt` | scope-wise symbols; AST with `: type` |
| Code gen 1 | `.tac` | one TAC instruction per line (`# CITU TAC v1`) |
| Code gen 2 | `.opt1.tac` | same format, header `# CITU TAC v1 (opt1)`; see 4.1.1 |
| Optimizer | `.opt2.tac`, `.opt.report.txt` | `# CITU TAC v1 (opt2)`; report `# CITU OPT REPORT v1` |
| Backend | `.asm` | NASM Win64; `extern printf, scanf`; `global main` |
| Assembler | `.obj` | `nasm -f win64` |
| Linker | `.exe` | `gcc out/x.obj -o out/x.exe` |

---

### 4.1 Complete TAC instruction table

Printed text uses the same `+ - * /` symbols for int and float; the IR opcode distinguishes them (`add` vs `fadd`, …).

| Opcode | Syntax | Meaning |
|--------|--------|---------|
| assign | `t = x` | copy |
| add/sub/mul/div/mod | `t = a op b` | integer arithmetic |
| fadd/fsub/fmul/fdiv | `t = a op b` | float arithmetic |
| neg / fneg | `t = -a` | unary minus (int / float) |
| not | `t = not a` | logical not |
| itof | `t = itof a` | adad/harf → ashariya |
| eq/ne/lt/le/gt/ge | `t = a rel b` | int compare → 0/1 |
| feq/fne/flt/fle/fgt/fge | `t = a rel b` | float compare → 0/1 |
| label | `Ln:` | target (not indented) |
| goto | `goto Ln` | jump |
| ifFalse | `ifFalse x goto Ln` | jump if x is 0 |
| if | `if x goto Ln` | jump if x ≠ 0 |
| param | `param a` | outgoing arg |
| call | `t = call f, n` / `call f, n` | call; n = argc |
| ret | `ret` / `ret a` | return |
| aload | `t = a[i]` | array load |
| astore | `a[i] = t` | array store |
| print_int/float/char/str | `print_* x` | I/O write |
| read_int/float/char | `read_* x` | I/O read |

File also has header lines: `strN = "..."`, `global name : type[= init]`, `func name, nparams`, `local name : type`, `endfunc`.

**Shadowing:** inside a function, the first binding of a name keeps the source name; further shadowed bindings become `name_2`, `name_3`, …

**Short-circuit `&&` / `||` (Phase 4 binding):**
```
t1 = 0
ifFalse a goto L1
ifFalse b goto L1
t1 = 1
L1:
```
```
t1 = 1
if a goto L2
if b goto L2
t1 = 0
L2:
```
Right-hand code is emitted only on the fall-through path after the left-hand test.

#### 4.1.1 Slightly optimized TAC (`.opt1.tac`)

Produced by `opt1_run` when `-O1` or `--emit-opt1` is set. Same text format as `.tac`, first line `# CITU TAC v1 (opt1)`.

Rules, applied per function, in order, repeated until stable (max 10 rounds):

1. **Constant folding** — if both operands of an arithmetic / relational / `not` / `neg` / `itof` are constants, replace with `t = <constant>` (32-bit wrap for int; skip int `div`/`mod` by 0; float ops folded with IEEE arithmetic; float compares yield int 0/1). Also, adjacent `t = C` whose only use is the next instruction is plugged into that instruction so trees like `2*3+4` still fold fully (local to one use; not general copy propagation).
2. **Simple integer algebra** — `x+0`, `0+x`, `x-0`, `x*1`, `1*x`, `x/1` → `t = x`; `x*0`, `0*x` → `t = 0`. Never on float ops.
3. **Temp merge** — adjacent `t1 = …` then `x = t1` (x a named var) becomes `x = …` only if `t1` is read exactly once in the function.
4. **Jump cleanup** — remove `goto`/`if`/`ifFalse` to the next label; fold constant conditions; delete code after `goto`/`ret` until the next label; remove labels with no jump target.
5. **Extra final `ret`** — the generator’s trailing `ret` is removed by the unreachable rule when a real `ret` already precedes it.

Never reorder, never drop named-variable stores, never touch `param`/`print_*`/`read_*`/`astore` as side-effect ops (call *results* may still merge into a following assign).

**Constant expression example** — source `adad x = 2 * 3 + 4;`:

Before (typical 1-to-1 TAC):
```
  t1 = 2 * 3
  t2 = t1 + 4
  x = t2
```
After opt1 (fold then merge):
```
  x = 10
```

---

### 4.2 Worked example — factorial program

#### `.tokens` (first ~20 lines of `01_hello_factorial`)

Comments are skipped; locations are 1-based from the real source file (`examples/01_hello_factorial.citu`, comment on line 1).

```
# CITU TOKENS v1
2	1	TOK_MUSTAQIL	mustaqil
2	10	TOK_ADAD	adad
2	15	TOK_IDENTIFIER	MAX_N
2	21	TOK_ASSIGN	=
2	23	TOK_INT_LITERAL	10
2	25	TOK_SEMI	;
4	1	TOK_ADAD	adad
4	6	TOK_IDENTIFIER	factorial
4	15	TOK_LPAREN	(
4	16	TOK_ADAD	adad
4	21	TOK_IDENTIFIER	n
4	22	TOK_RPAREN	)
4	24	TOK_LBRACE	{
5	5	TOK_AGAR	agar
5	10	TOK_LPAREN	(
5	11	TOK_IDENTIFIER	n
5	13	TOK_LE	<=
5	16	TOK_INT_LITERAL	1
5	17	TOK_RPAREN	)
5	19	TOK_LBRACE	{
```

#### `.ast.txt` (factorial function excerpt)

```
Program
  ConstDecl mustaqil adad MAX_N = 10
  FuncDecl adad factorial
    Param adad n
    Block
      IfStmt
        BinaryOp <=
          Identifier n
          Literal int 1
        Block
          ReturnStmt
            Literal int 1
        Block
          ReturnStmt
            BinaryOp *
              Identifier n
              Call factorial
                BinaryOp -
                  Identifier n
                  Literal int 1
  FuncDecl adad asal
    Block
      ...
```

#### `.tac` (factorial, unoptimized — Phase 4 style)

```
# CITU TAC v1
global MAX_N : adad = 10

func factorial, 1
local n : adad
  t1 = n <= 1
  ifFalse t1 goto L1
  ret 1
  goto L2
L1:
  t2 = n - 1
  param t2
  t3 = call factorial, 1
  t4 = n * t3
  ret t4
L2:
  ret 0
endfunc
```

**Hand check (unoptimized):** if `n <= 1`, return 1; else compute `fact(n-1)` via `param`/`call`, multiply by `n`, return. Final `ret 0` is the safety return at end of function. The `goto L2` after `ret 1` is dead; `L2` only exists for that join.

#### `.opt1.tac` (factorial after jump cleanup)

```
# CITU TAC v1 (opt1)
global MAX_N : adad = 10

func factorial, 1
local n : adad
  t1 = n <= 1
  ifFalse t1 goto L1
  ret 1
L1:
  t2 = n - 1
  param t2
  t3 = call factorial, 1
  t4 = n * t3
  ret t4
endfunc
```

**Hand check (optimized):** Same control flow. `goto L2` is unreachable after `ret 1` and is deleted; with no remaining jump to `L2`, that label and the trailing `ret 0` go away. Temps `t1`…`t4` stay (each is used by a jump, `param`, mul, or `ret`, not a plain `x = t`). Result for any `n` matches the unoptimized TAC.

#### `.asm` snippet — `factorial` (Win64)

```nasm
factorial:
    push rbp
    mov rbp, rsp
    sub rsp, 48              ; locals + shadow space alignment
    mov dword [rbp-4], ecx   ; n in ecx
    cmp dword [rbp-4], 1
    jg .L1
    mov eax, 1
    jmp .L2
.L1:
    mov eax, dword [rbp-4]
    dec eax
    mov ecx, eax
    call factorial
    imul eax, dword [rbp-4]
.L2:
    leave
    ret
```

#### Short-circuit `&&` example

Source: `ok = is_prime(7) && !is_prime(8);`

```
param 7
t1 = call is_prime, 1
ifFalse t1 goto L3
param 8
t2 = call is_prime, 1
t3 = !t2
t4 = t3
goto L4
L3:
t4 = 0
L4:
ok = t4
```

(`||` is dual: `if t1 goto Ltrue; … t = 0; goto Ljoin; Ltrue: t = 1; Ljoin:`.)

---

### 4.3 opt2 examples and report

**Copy propagation** — source `b = 7; a = b; c = a; likho(c);` becomes `print_int 7` after opt2 (copies + DCE).

**Loop (`jabtak` counter)** — `i` and `s` stay live across the back edge; opt2 keeps the increment and the `i < 3` test. Removing `i` would change the trip count, so liveness must see the loop successor.

**Hand check `01_hello_factorial` after opt2:** `asal` prints the same strings; `print_int 5` and `param 5` replace `n` (const prop); `factorial` still returns 1 when `n <= 1`, else `n * factorial(n-1)`. `5 > MAX_N` is false for the sample, so the “done” branch runs — same observable result as unoptimized TAC.

**Hand check loop sketch:** for `s = 0; i = 0; jabtak (i < 3) { s = s + i; i++; }` the CFG has a header block testing `i < 3`, a body that updates `s`/`i`, and a back-edge. Live-out of the body includes `i` and `s` because the header and later `print_int s` need them — so neither store is deleted.

Report shape (abbreviated):

```
# CITU OPT REPORT v1
file: 02_loops_arrays.citu
rounds: N

pass                        fired
constant folding            …
…
instructions: A -> B   (-P%)
  after opt1: C

function asal
  B0: … -> …
```

### 4.4 CLI (current through Phase 5)

```
citu.exe <file.citu> [--emit-tokens] [--emit-ast] [--emit-sym] [--emit-typed-ast]
         [--emit-tac] [--emit-opt1] [--emit-opt2] [--emit-report]
         [-O1] [-O2] [--out-dir <dir>]
```

| Flag | Writes / effect |
|------|-----------------|
| `--emit-tac` | `out/<base>.tac` (before opts) |
| `--emit-opt1` | run opt1, write `.opt1.tac` |
| `--emit-opt2` | run opt1+opt2, write `.opt2.tac` |
| `--emit-report` | write `.opt.report.txt` (includes CFG) |
| `-O1` | opt1 + stats line |
| `-O2` | opt1+opt2 + `opt2: N -> M instructions` |
| `--emit-asm` | write `out/<base>.asm` |
| `--build` / `-o exe` | nasm + gcc link → exe (`OK: built …`) |
| `--keep-temps` | keep `.obj` |

### 4.5 Assembly sketch — `factorial`

```
citu_factorial:
    push rbp
    mov rbp, rsp
    sub rsp, 80
    mov [rbp - 8], ecx        ; n
    ; … cmp / je / imul / call citu_factorial …
    mov rsp, rbp
    pop rbp
    ret
```

**Build commands:**
```
citu.exe prog.citu --emit-asm
citu.exe prog.citu --build
citu.exe prog.citu --build -O2 -o out\prog.exe
```

---

*End of Phase 1 design document. Do not implement lexer/parser until Phase 2.*
