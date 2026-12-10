#include "types.h"

#include <stdio.h>
#include <string.h>

static Type g_int    = { TY_INT,    NULL, 0, NULL, NULL, 0 };
static Type g_float  = { TY_FLOAT,  NULL, 0, NULL, NULL, 0 };
static Type g_char   = { TY_CHAR,   NULL, 0, NULL, NULL, 0 };
static Type g_bool   = { TY_BOOL,   NULL, 0, NULL, NULL, 0 };
static Type g_void   = { TY_VOID,   NULL, 0, NULL, NULL, 0 };
static Type g_error  = { TY_ERROR,  NULL, 0, NULL, NULL, 0 };

Type *type_int(Arena *a)   { (void)a; return &g_int; }
Type *type_float(Arena *a) { (void)a; return &g_float; }
Type *type_char(Arena *a)  { (void)a; return &g_char; }
Type *type_bool(Arena *a)  { (void)a; return &g_bool; }
Type *type_void(Arena *a)  { (void)a; return &g_void; }
Type *type_error(Arena *a) { (void)a; return &g_error; }

Type *type_from_kind(Arena *a, TypeKind k) {
    switch (k) {
    case TY_INT:   return type_int(a);
    case TY_FLOAT: return type_float(a);
    case TY_CHAR:  return type_char(a);
    case TY_BOOL:  return type_bool(a);
    case TY_VOID:  return type_void(a);
    default:       return type_error(a);
    }
}

Type *type_array(Arena *a, Type *elem, int len) {
    Type *t = (Type *)arena_alloc(a, sizeof(Type));
    if (!t) return type_error(a);
    t->kind = TY_ARRAY;
    t->elem = elem;
    t->array_len = len;
    t->ret = NULL;
    t->params = NULL;
    t->param_count = 0;
    return t;
}

Type *type_func(Arena *a, Type *ret, Type **params, int nparams) {
    Type *t = (Type *)arena_alloc(a, sizeof(Type));
    Type **copy = NULL;
    int i;
    if (!t) return type_error(a);
    if (nparams > 0) {
        copy = (Type **)arena_alloc(a, sizeof(Type *) * (size_t)nparams);
        for (i = 0; i < nparams; i++) copy[i] = params[i];
    }
    t->kind = TY_FUNC;
    t->elem = NULL;
    t->array_len = 0;
    t->ret = ret;
    t->params = copy;
    t->param_count = nparams;
    return t;
}

int type_equal(const Type *a, const Type *b) {
    int i;
    if (a == b) return 1;
    if (!a || !b) return 0;
    if (a->kind != b->kind) return 0;
    if (a->kind == TY_ARRAY) {
        return a->array_len == b->array_len && type_equal(a->elem, b->elem);
    }
    if (a->kind == TY_FUNC) {
        if (a->param_count != b->param_count) return 0;
        if (!type_equal(a->ret, b->ret)) return 0;
        for (i = 0; i < a->param_count; i++) {
            if (!type_equal(a->params[i], b->params[i])) return 0;
        }
        return 1;
    }
    return 1;
}

int type_is_error(const Type *t) {
    return !t || t->kind == TY_ERROR;
}

int type_is_numeric(const Type *t) {
    if (!t) return 0;
    return t->kind == TY_INT || t->kind == TY_FLOAT || t->kind == TY_CHAR;
}

int can_assign(const Type *to, const Type *from) {
    if (type_is_error(to) || type_is_error(from)) return 1;
    if (!to || !from) return 0;
    if (to->kind == TY_ARRAY || from->kind == TY_ARRAY) return 0;
    if (to->kind == TY_FUNC || from->kind == TY_FUNC) return 0;
    if (to->kind == TY_VOID || from->kind == TY_VOID) return 0;
    if (type_equal(to, from)) return 1;
    /* harf -> adad, adad -> ashariya, harf -> ashariya */
    if (to->kind == TY_INT && from->kind == TY_CHAR) return 1;
    if (to->kind == TY_FLOAT && from->kind == TY_INT) return 1;
    if (to->kind == TY_FLOAT && from->kind == TY_CHAR) return 1;
    return 0;
}

const char *type_kind_name(TypeKind k) {
    switch (k) {
    case TY_INT: return "adad";
    case TY_FLOAT: return "ashariya";
    case TY_CHAR: return "harf";
    case TY_BOOL: return "mantiqi";
    case TY_VOID: return "khali";
    case TY_ARRAY: return "array";
    case TY_FUNC: return "func";
    case TY_ERROR: return "<error>";
    default: return "?";
    }
}

const char *type_to_string(const Type *t) {
    static char bufs[8][192];
    static int rot = 0;
    char *buf;
    int i, n;

    rot = (rot + 1) % 8;
    buf = bufs[rot];
    buf[0] = '\0';

    if (!t) {
        snprintf(buf, 192, "<null>");
        return buf;
    }
    switch (t->kind) {
    case TY_INT:
    case TY_FLOAT:
    case TY_CHAR:
    case TY_BOOL:
    case TY_VOID:
    case TY_ERROR:
        snprintf(buf, 192, "%s", type_kind_name(t->kind));
        return buf;
    case TY_ARRAY:
        snprintf(buf, 192, "%s[%d]",
                 t->elem ? type_kind_name(t->elem->kind) : "?", t->array_len);
        return buf;
    case TY_FUNC:
        n = snprintf(buf, 192, "(");
        for (i = 0; i < t->param_count; i++) {
            n += snprintf(buf + n, (size_t)(192 - n), "%s%s",
                          i ? ", " : "",
                          t->params[i] ? type_kind_name(t->params[i]->kind) : "?");
        }
        snprintf(buf + n, (size_t)(192 - n), ") -> %s",
                 t->ret ? type_kind_name(t->ret->kind) : "?");
        return buf;
    default:
        snprintf(buf, 192, "?");
        return buf;
    }
}
