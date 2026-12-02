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
