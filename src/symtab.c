#include "symtab.h"

#include <stdio.h>
#include <string.h>

static unsigned hash_name(const char *s) {
    unsigned h = 2166136261u;
    while (s && *s) {
        h ^= (unsigned char)(*s++);
        h *= 16777619u;
    }
    return h;
}

static void record_scope(SymbolTable *st, Scope *sc) {
    if (st->all_count >= st->all_capacity) {
        int nc = st->all_capacity ? st->all_capacity * 2 : 8;
        Scope **ni = (Scope **)arena_alloc(st->arena, sizeof(Scope *) * (size_t)nc);
        if (st->all_scopes && st->all_count > 0) {
            memcpy(ni, st->all_scopes, sizeof(Scope *) * (size_t)st->all_count);
        }
        st->all_scopes = ni;
        st->all_capacity = nc;
    }
    st->all_scopes[st->all_count++] = sc;
}

void symtab_init(SymbolTable *st, Arena *arena) {
    Scope *g;
    st->arena = arena;
    st->all_scopes = NULL;
    st->all_count = 0;
    st->all_capacity = 0;
    g = (Scope *)arena_alloc(arena, sizeof(Scope));
    g->parent = NULL;
    g->level = 0;
    g->label = "global";
    st->current = g;
    record_scope(st, g);
}

void symtab_enter_scope(SymbolTable *st) {
    Scope *sc = (Scope *)arena_alloc(st->arena, sizeof(Scope));
    sc->parent = st->current;
    sc->level = st->current ? st->current->level + 1 : 0;
    sc->label = "block";
    st->current = sc;
    record_scope(st, sc);
}

void symtab_set_scope_label(SymbolTable *st, const char *label) {
    if (st->current && label) st->current->label = label;
}

void symtab_exit_scope(SymbolTable *st) {
    if (st->current && st->current->parent) {
        st->current = st->current->parent;
    }
}

static Symbol *find_in_scope(Scope *sc, const char *name) {
    unsigned h;
    Symbol *s;
    if (!sc || !name) return NULL;
    h = hash_name(name) % SCOPE_BUCKETS;
    for (s = sc->buckets[h]; s; s = s->next) {
        if (strcmp(s->name, name) == 0) return s;
    }
    return NULL;
}

Symbol *symtab_lookup_current(SymbolTable *st, const char *name) {
    return find_in_scope(st->current, name);
}

Symbol *symtab_lookup(SymbolTable *st, const char *name) {
    Scope *sc;
    for (sc = st->current; sc; sc = sc->parent) {
        Symbol *s = find_in_scope(sc, name);
        if (s) return s;
    }
    return NULL;
}

Symbol *symtab_declare(SymbolTable *st, const char *name, SymbolKind kind,
                       Type *type, int is_const, int array_size, SourceLoc loc) {
    unsigned h;
    Symbol *s;
    if (!st->current || !name) return NULL;
    if (find_in_scope(st->current, name)) return NULL;

    s = (Symbol *)arena_alloc(st->arena, sizeof(Symbol));
    s->name = name;
    s->kind = kind;
    s->type = type;
    s->scope_level = st->current->level;
    s->is_const = is_const;
    s->array_size = array_size;
    s->stack_offset = 0;
    s->loc = loc;
    h = hash_name(name) % SCOPE_BUCKETS;
    s->next = st->current->buckets[h];
    st->current->buckets[h] = s;
    return s;
}

static const char *kind_str(SymbolKind k) {
    switch (k) {
    case SYM_VAR: return "var";
    case SYM_PARAM: return "param";
    case SYM_FUNC: return "func";
    case SYM_CONST: return "const";
    default: return "?";
    }
}

void symtab_dump(const SymbolTable *st, FILE *f) {
    int i, b;
    fprintf(f, "# CITU SYMBOLS v1\n");
    for (i = 0; i < st->all_count; i++) {
        Scope *sc = st->all_scopes[i];
        fprintf(f, "scope %d (%s)\n", sc->level, sc->label ? sc->label : "?");
        for (b = 0; b < SCOPE_BUCKETS; b++) {
            Symbol *s;
            for (s = sc->buckets[b]; s; s = s->next) {
                fprintf(f, "  %-12s %-6s %-20s line %d\n",
                        s->name ? s->name : "?",
                        kind_str(s->kind),
                        type_to_string(s->type),
                        s->loc.line);
            }
        }
    }
}
