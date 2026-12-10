#include "common.h"
#include "ast.h"
#include "token.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

void arena_init(Arena *a, size_t capacity) {
    a->buf = NULL;
    a->size = 0;
    a->used = 0;
    if (capacity == 0) capacity = 64 * 1024;
    a->buf = (char *)malloc(capacity);
    if (a->buf) {
        a->size = capacity;
    }
}

void *arena_alloc(Arena *a, size_t nbytes) {
    size_t align = sizeof(void *);
    size_t used = (a->used + align - 1) & ~(align - 1);
    if (nbytes == 0) nbytes = 1;
    if (used + nbytes > a->size) {
        size_t new_size = a->size ? a->size * 2 : 64 * 1024;
        while (new_size < used + nbytes) new_size *= 2;
        char *nb = (char *)realloc(a->buf, new_size);
        if (!nb) return NULL;
        a->buf = nb;
        a->size = new_size;
    }
    void *p = a->buf + used;
    a->used = used + nbytes;
    memset(p, 0, nbytes);
    return p;
}

void arena_free_all(Arena *a) {
    free(a->buf);
    a->buf = NULL;
    a->size = 0;
    a->used = 0;
}

char *xstrdup(Arena *a, const char *s) {
    if (!s) return NULL;
    size_t n = strlen(s);
    char *p = (char *)arena_alloc(a, n + 1);
    if (!p) return NULL;
    memcpy(p, s, n + 1);
    return p;
}

char *xstrndup(Arena *a, const char *s, size_t n) {
    char *p = (char *)arena_alloc(a, n + 1);
    if (!p) return NULL;
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

void diag_list_init(DiagList *list) {
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

void diag_list_push(DiagList *list, DiagSeverity sev, SourceLoc loc, const char *msg) {
    if (sev == DIAG_ERROR && diag_error_count(list) >= DIAG_MAX_ERRORS) return;
    Diagnostic d;
    d.severity = sev;
    d.loc = loc;
    if (msg) {
        size_t n = strlen(msg);
        d.message = (char *)malloc(n + 1);
        if (d.message) memcpy(d.message, msg, n + 1);
    } else {
        d.message = (char *)malloc(1);
        if (d.message) d.message[0] = '\0';
    }
    da_push(list, d);
}

void diag_add(DiagList *list, DiagSeverity sev, SourceLoc loc, const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    diag_list_push(list, sev, loc, buf);
}

void diag_print(const DiagList *list, FILE *out) {
    size_t i;
    for (i = 0; i < list->count; i++) {
        const Diagnostic *d = &list->items[i];
        const char *sev = (d->severity == DIAG_ERROR) ? "error" : "warning";
        const char *file = d->loc.file ? d->loc.file : "<unknown>";
        fprintf(out, "%s:%d:%d: %s: %s\n",
                file, d->loc.line, d->loc.col, sev, d->message ? d->message : "");
    }
}

void diag_list_free(DiagList *list) {
    size_t i;
    for (i = 0; i < list->count; i++) {
        free(list->items[i].message);
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

int diag_error_count(const DiagList *list) {
    size_t i;
    int n = 0;
    for (i = 0; i < list->count; i++) {
        if (list->items[i].severity == DIAG_ERROR) n++;
    }
    return n;
}

void token_list_init(TokenList *list) {
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

void token_list_push(TokenList *list, Token tok) {
    da_push(list, tok);
}

void token_list_free(TokenList *list) {
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

const char *token_type_name(TokenType t) {
    switch (t) {
    case TOK_ADAD: return "TOK_ADAD";
    case TOK_ASHARIYA: return "TOK_ASHARIYA";
    case TOK_HARF: return "TOK_HARF";
    case TOK_MANTIQI: return "TOK_MANTIQI";
    case TOK_KHALI: return "TOK_KHALI";
    case TOK_MUSTAQIL: return "TOK_MUSTAQIL";
    case TOK_AGAR: return "TOK_AGAR";
    case TOK_MAGAR: return "TOK_MAGAR";
    case TOK_JABTAK: return "TOK_JABTAK";
    case TOK_DOHRAO: return "TOK_DOHRAO";
    case TOK_KARO: return "TOK_KARO";
    case TOK_ROKO: return "TOK_ROKO";
    case TOK_JARI: return "TOK_JARI";
    case TOK_WAPAS: return "TOK_WAPAS";
    case TOK_LIKHO: return "TOK_LIKHO";
    case TOK_PARHO: return "TOK_PARHO";
    case TOK_SAHI: return "TOK_SAHI";
    case TOK_GHALAT: return "TOK_GHALAT";
    case TOK_ASAL: return "TOK_ASAL";
    case TOK_IDENTIFIER: return "TOK_IDENTIFIER";
    case TOK_INT_LITERAL: return "TOK_INT_LITERAL";
    case TOK_FLOAT_LITERAL: return "TOK_FLOAT_LITERAL";
    case TOK_CHAR_LITERAL: return "TOK_CHAR_LITERAL";
    case TOK_STRING_LITERAL: return "TOK_STRING_LITERAL";
    case TOK_PLUS: return "TOK_PLUS";
    case TOK_MINUS: return "TOK_MINUS";
    case TOK_STAR: return "TOK_STAR";
    case TOK_SLASH: return "TOK_SLASH";
    case TOK_PERCENT: return "TOK_PERCENT";
    case TOK_ASSIGN: return "TOK_ASSIGN";
    case TOK_EQ: return "TOK_EQ";
    case TOK_NE: return "TOK_NE";
    case TOK_LT: return "TOK_LT";
    case TOK_LE: return "TOK_LE";
    case TOK_GT: return "TOK_GT";
    case TOK_GE: return "TOK_GE";
    case TOK_AND: return "TOK_AND";
    case TOK_OR: return "TOK_OR";
    case TOK_NOT: return "TOK_NOT";
    case TOK_PLUSPLUS: return "TOK_PLUSPLUS";
    case TOK_MINUSMINUS: return "TOK_MINUSMINUS";
    case TOK_PLUS_ASSIGN: return "TOK_PLUS_ASSIGN";
    case TOK_MINUS_ASSIGN: return "TOK_MINUS_ASSIGN";
    case TOK_STAR_ASSIGN: return "TOK_STAR_ASSIGN";
    case TOK_SLASH_ASSIGN: return "TOK_SLASH_ASSIGN";
    case TOK_LPAREN: return "TOK_LPAREN";
    case TOK_RPAREN: return "TOK_RPAREN";
    case TOK_LBRACE: return "TOK_LBRACE";
    case TOK_RBRACE: return "TOK_RBRACE";
    case TOK_LBRACKET: return "TOK_LBRACKET";
    case TOK_RBRACKET: return "TOK_RBRACKET";
    case TOK_SEMI: return "TOK_SEMI";
    case TOK_COMMA: return "TOK_COMMA";
    case TOK_EOF: return "TOK_EOF";
    case TOK_ERROR: return "TOK_ERROR";
    default: return "TOK_UNKNOWN";
    }
}

Node *node_new(Arena *a, NodeKind kind, SourceLoc loc) {
    Node *n = (Node *)arena_alloc(a, sizeof(Node));
    if (!n) return NULL;
    n->kind = kind;
    n->loc = loc;
    n->type = NULL;
    n->sym = NULL;
    return n;
}
