#include "semantic.h"

#include "token.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    Arena *arena;
    SymbolTable *symtab;
    DiagList *diags;
    Type *cur_ret;          /* current function return type */
    const char *cur_fname;
    int loop_depth;
    int in_expr_stmt_call;  /* allow discarding non-void call results */
} Analyzer;

static Type *analyze_expr(Analyzer *a, Node *n);
static void analyze_stmt(Analyzer *a, Node *n);
static void analyze_block(Analyzer *a, Node *n, int new_scope);
static int always_returns(const Node *stmt);

static void error_at(Analyzer *a, SourceLoc loc, const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    diag_add(a->diags, DIAG_ERROR, loc, "%s", buf);
}

static void warn_at(Analyzer *a, SourceLoc loc, const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    diag_add(a->diags, DIAG_WARNING, loc, "%s", buf);
}

static Type *T_INT(Analyzer *a)   { return type_int(a->arena); }
static Type *T_FLOAT(Analyzer *a) { return type_float(a->arena); }
static Type *T_CHAR(Analyzer *a)  { return type_char(a->arena); }
static Type *T_BOOL(Analyzer *a)  { return type_bool(a->arena); }
static Type *T_ERR(Analyzer *a)   { return type_error(a->arena); }

static int is_asal_name(const char *name) {
    return name && strcmp(name, "asal") == 0;
}

static Type *promote_binary(Analyzer *a, Type *l, Type *r) {
    if (l->kind == TY_FLOAT || r->kind == TY_FLOAT) return T_FLOAT(a);
    return T_INT(a);
}

static int always_returns(const Node *stmt) {
    if (!stmt) return 0;
    switch (stmt->kind) {
    case ND_RETURN_STMT:
        return 1;
    case ND_BLOCK:
        if (stmt->as.block.stmt_count <= 0) return 0;
        return always_returns(stmt->as.block.stmts[stmt->as.block.stmt_count - 1]);
    case ND_IF_STMT:
        return always_returns(stmt->as.if_stmt.then_branch) &&
               stmt->as.if_stmt.else_branch &&
               always_returns(stmt->as.if_stmt.else_branch);
    default:
        return 0;
    }
}

static void check_cond(Analyzer *a, Node *cond) {
    Type *t;
    if (!cond) return;
    t = analyze_expr(a, cond);
    if (type_is_error(t)) return;
    if (t->kind != TY_BOOL) {
        error_at(a, cond->loc, "condition must be of type mantiqi, found %s",
                 type_to_string(t));
    }
}

/* ---------- expressions ---------- */

static Type *analyze_ident(Analyzer *a, Node *n, int allow_array) {
    Symbol *s = symtab_lookup(a->symtab, n->as.ident.name);
    n->sym = s;
    if (!s) {
        error_at(a, n->loc, "undeclared identifier '%s'", n->as.ident.name);
        return n->type = T_ERR(a);
    }
    if (s->kind == SYM_FUNC) {
        error_at(a, n->loc, "'%s' is a function, not a variable", n->as.ident.name);
        return n->type = T_ERR(a);
    }
    if (s->type && s->type->kind == TY_ARRAY && !allow_array) {
        error_at(a, n->loc, "array '%s' must be indexed", n->as.ident.name);
        return n->type = T_ERR(a);
    }
    return n->type = s->type ? s->type : T_ERR(a);
}

static Type *analyze_call(Analyzer *a, Node *n) {
    Symbol *s;
    Type *ft;
    int i;

    if (is_asal_name(n->as.call.name)) {
        error_at(a, n->loc, "cannot call 'asal' from user code");
        /* still try to type-check args to avoid cascades where useful */
    }

    s = symtab_lookup(a->symtab, n->as.call.name);
    n->sym = s;
    if (!s) {
        error_at(a, n->loc, "undeclared function '%s'", n->as.call.name);
        for (i = 0; i < n->as.call.arg_count; i++)
            (void)analyze_expr(a, n->as.call.args[i]);
        return n->type = T_ERR(a);
    }
    if (s->kind != SYM_FUNC || !s->type || s->type->kind != TY_FUNC) {
        error_at(a, n->loc, "'%s' is not a function", n->as.call.name);
        for (i = 0; i < n->as.call.arg_count; i++)
            (void)analyze_expr(a, n->as.call.args[i]);
        return n->type = T_ERR(a);
    }

    ft = s->type;
    if (n->as.call.arg_count != ft->param_count) {
        error_at(a, n->loc, "'%s' expects %d argument(s), got %d",
                 n->as.call.name, ft->param_count, n->as.call.arg_count);
    }

    for (i = 0; i < n->as.call.arg_count; i++) {
        Type *at = analyze_expr(a, n->as.call.args[i]);
        if (i < ft->param_count && !type_is_error(at)) {
            if (!can_assign(ft->params[i], at)) {
                error_at(a, n->as.call.args[i]->loc,
                         "argument %d of '%s' has type %s, expected %s",
                         i + 1, n->as.call.name,
                         type_to_string(at), type_to_string(ft->params[i]));
            }
        }
    }

    n->type = ft->ret ? ft->ret : T_ERR(a);
    if (n->type->kind == TY_VOID && !a->in_expr_stmt_call) {
        error_at(a, n->loc, "khali function '%s' used as a value", n->as.call.name);
        return n->type = T_ERR(a);
    }
    return n->type;
}

static Type *analyze_index(Analyzer *a, Node *n) {
    Node *arr = n->as.index_expr.array;
    Node *idx = n->as.index_expr.index;
    Type *at;
    Type *it;

    if (arr && arr->kind == ND_IDENTIFIER) {
        at = analyze_ident(a, arr, 1);
    } else {
        at = analyze_expr(a, arr);
    }

    it = analyze_expr(a, idx);

    if (type_is_error(at)) return n->type = T_ERR(a);

    if (at->kind != TY_ARRAY) {
        error_at(a, n->loc, "'%s' is not an array",
                 (arr && arr->kind == ND_IDENTIFIER && arr->as.ident.name)
                     ? arr->as.ident.name : "?");
        return n->type = T_ERR(a);
    }

    if (!type_is_error(it)) {
        if (it->kind != TY_INT && it->kind != TY_CHAR) {
            error_at(a, idx->loc, "array index must be adad, found %s",
                     type_to_string(it));
        } else if (idx->kind == ND_LITERAL &&
                   idx->as.literal.lit_kind == TOK_INT_LITERAL) {
            int v = idx->as.literal.value.int_val;
            if (v < 0 || v >= at->array_len) {
                warn_at(a, idx->loc,
                        "array index %d is out of bounds for '%s[%d]'",
                        v,
                        (arr && arr->kind == ND_IDENTIFIER) ? arr->as.ident.name : "?",
                        at->array_len);
            }
        }
    }

    n->sym = arr ? arr->sym : NULL;
    return n->type = at->elem ? at->elem : T_ERR(a);
}

static Type *analyze_expr(Analyzer *a, Node *n) {
    Type *lt, *rt, *ot;

    if (!n) return T_ERR(a);

    switch (n->kind) {
    case ND_LITERAL:
        switch (n->as.literal.lit_kind) {
        case TOK_INT_LITERAL:   return n->type = T_INT(a);
        case TOK_FLOAT_LITERAL: return n->type = T_FLOAT(a);
        case TOK_CHAR_LITERAL:  return n->type = T_CHAR(a);
        case TOK_SAHI:
        case TOK_GHALAT:        return n->type = T_BOOL(a);
        case TOK_STRING_LITERAL:
            /* strings only legal inside likho; no language type */
            return n->type = NULL;
        default:
            return n->type = T_ERR(a);
        }

    case ND_IDENTIFIER:
        return analyze_ident(a, n, 0);

    case ND_CALL:
        return analyze_call(a, n);

    case ND_INDEX_EXPR:
        return analyze_index(a, n);

    case ND_UNARY_OP:
        ot = analyze_expr(a, n->as.unary.operand);
        if (type_is_error(ot)) return n->type = T_ERR(a);
        if (n->as.unary.op == TOK_NOT) {
            if (ot->kind != TY_BOOL) {
                error_at(a, n->loc, "operator '!' requires mantiqi operand, found %s",
                         type_to_string(ot));
                return n->type = T_ERR(a);
            }
            return n->type = T_BOOL(a);
        }
        if (n->as.unary.op == TOK_MINUS) {
            if (!type_is_numeric(ot)) {
                error_at(a, n->loc, "unary '-' requires numeric operand, found %s",
                         type_to_string(ot));
                return n->type = T_ERR(a);
            }
            if (ot->kind == TY_FLOAT) return n->type = T_FLOAT(a);
            return n->type = T_INT(a); /* harf promoted */
        }
        return n->type = T_ERR(a);

    case ND_BINARY_OP:
        lt = analyze_expr(a, n->as.binary.left);
        rt = analyze_expr(a, n->as.binary.right);
        if (type_is_error(lt) || type_is_error(rt)) return n->type = T_ERR(a);

        switch (n->as.binary.op) {
        case TOK_PLUS: case TOK_MINUS: case TOK_STAR: case TOK_SLASH:
            if (!type_is_numeric(lt) || !type_is_numeric(rt)) {
                error_at(a, n->loc, "arithmetic operator requires numeric operands");
                return n->type = T_ERR(a);
            }
            if (n->as.binary.op == TOK_SLASH &&
                n->as.binary.right->kind == ND_LITERAL &&
                n->as.binary.right->as.literal.lit_kind == TOK_INT_LITERAL &&
                n->as.binary.right->as.literal.value.int_val == 0) {
                warn_at(a, n->loc, "division by zero");
            }
            if (n->as.binary.op == TOK_SLASH &&
                n->as.binary.right->kind == ND_LITERAL &&
                n->as.binary.right->as.literal.lit_kind == TOK_FLOAT_LITERAL &&
                n->as.binary.right->as.literal.value.float_val == 0.0) {
                warn_at(a, n->loc, "division by zero");
            }
            return n->type = promote_binary(a, lt, rt);

        case TOK_PERCENT:
            if ((lt->kind != TY_INT && lt->kind != TY_CHAR) ||
                (rt->kind != TY_INT && rt->kind != TY_CHAR)) {
                error_at(a, n->loc, "operator '%%' requires integer operands");
                return n->type = T_ERR(a);
            }
            if (n->as.binary.right->kind == ND_LITERAL &&
                n->as.binary.right->as.literal.lit_kind == TOK_INT_LITERAL &&
                n->as.binary.right->as.literal.value.int_val == 0) {
                warn_at(a, n->loc, "division by zero");
            }
            return n->type = T_INT(a);

        case TOK_LT: case TOK_LE: case TOK_GT: case TOK_GE:
            if (!type_is_numeric(lt) || !type_is_numeric(rt)) {
                error_at(a, n->loc, "relational operator requires numeric operands");
                return n->type = T_ERR(a);
            }
            return n->type = T_BOOL(a);

        case TOK_EQ: case TOK_NE:
            if (lt->kind == TY_BOOL && rt->kind == TY_BOOL)
                return n->type = T_BOOL(a);
            if (type_is_numeric(lt) && type_is_numeric(rt))
                return n->type = T_BOOL(a);
            error_at(a, n->loc, "equality operands must both be numeric or both mantiqi");
            return n->type = T_ERR(a);

        case TOK_AND: case TOK_OR:
            if (lt->kind != TY_BOOL || rt->kind != TY_BOOL) {
                error_at(a, n->loc, "logical operator requires mantiqi operands");
                return n->type = T_ERR(a);
            }
            return n->type = T_BOOL(a);

        default:
            return n->type = T_ERR(a);
        }

    default:
        error_at(a, n->loc, "internal: unexpected expression node");
        return n->type = T_ERR(a);
    }
}

/* ---------- lvalues / assignments ---------- */

static int check_modifiable(Analyzer *a, Node *n, const char *what) {
    Symbol *s = NULL;
    if (!n) return 0;

    if (n->kind == ND_IDENTIFIER) {
        /* allow_array=1 so we can diagnose whole-array assignment separately */
        (void)analyze_ident(a, n, 1);
        s = n->sym;
        if (!s) return 0;
        if (s->kind == SYM_CONST || s->is_const) {
            error_at(a, n->loc, "cannot %s mustaqil '%s'", what, s->name);
            return 0;
        }
        if (s->type && s->type->kind == TY_ARRAY) {
            error_at(a, n->loc, "cannot %s array '%s' as a whole", what, s->name);
            return 0;
        }
        n->type = s->type;
        return 1;
    }

    if (n->kind == ND_INDEX_EXPR) {
        Type *t = analyze_index(a, n);
        if (type_is_error(t)) return 0;
        s = n->as.index_expr.array ? n->as.index_expr.array->sym : NULL;
        if (s && (s->kind == SYM_CONST || s->is_const)) {
            error_at(a, n->loc, "cannot %s mustaqil '%s'", what, s->name);
            return 0;
        }
        return 1;
    }

    error_at(a, n->loc, "%s target is not a modifiable lvalue", what);
    return 0;
}

static void analyze_assign(Analyzer *a, Node *n) {
    Type *lt, *rt;
    if (!check_modifiable(a, n->as.assign.lhs, "assign to")) {
        (void)analyze_expr(a, n->as.assign.rhs);
        return;
    }
    lt = n->as.assign.lhs->type;
    rt = analyze_expr(a, n->as.assign.rhs);
    if (type_is_error(lt) || type_is_error(rt)) return;

    if (n->as.assign.op == TOK_ASSIGN) {
        if (!can_assign(lt, rt)) {
            error_at(a, n->loc, "cannot assign %s to %s",
                     type_to_string(rt), type_to_string(lt));
        }
        return;
    }

    /* compound += -= *= /= */
    if (lt->kind != TY_INT && lt->kind != TY_FLOAT) {
        error_at(a, n->loc, "compound assignment target must be adad or ashariya");
        return;
    }
    if (!type_is_numeric(rt) || !can_assign(lt, rt)) {
        error_at(a, n->loc, "invalid compound assignment from %s to %s",
                 type_to_string(rt), type_to_string(lt));
    }
}

static void analyze_inc_dec(Analyzer *a, Node *n) {
    Type *t;
    if (!check_modifiable(a, n->as.inc_dec.target, "increment/decrement")) return;
    t = n->as.inc_dec.target->type;
    if (type_is_error(t)) return;
    if (t->kind != TY_INT) {
        error_at(a, n->loc, "'++'/'--' requires adad target, found %s",
                 type_to_string(t));
    }
}

/* ---------- declarations ---------- */

static Type *make_var_type(Analyzer *a, TypeKind tk, int array_len, SourceLoc loc) {
    Type *base;
    if (tk == TY_VOID) {
        error_at(a, loc, "variable cannot have type khali");
        return T_ERR(a);
    }
    base = type_from_kind(a->arena, tk);
    if (array_len > 0) {
        if (tk != TY_INT && tk != TY_FLOAT && tk != TY_CHAR && tk != TY_BOOL) {
            error_at(a, loc, "invalid array element type");
            return T_ERR(a);
        }
        return type_array(a->arena, base, array_len);
    }
    return base;
}

static void declare_var(Analyzer *a, Node *n) {
    Type *ty;
    Symbol *s;
    SymbolKind sk;
    const char *name = n->as.var_decl.name;

    ty = make_var_type(a, n->as.var_decl.type_kind, n->as.var_decl.array_len, n->loc);
    n->type = ty;

    if (n->as.var_decl.is_const && !n->as.var_decl.init) {
        error_at(a, n->loc, "mustaqil declaration requires an initializer");
    }

    sk = n->as.var_decl.is_const ? SYM_CONST : SYM_VAR;
    s = symtab_declare(a->symtab, name, sk, ty,
                       n->as.var_decl.is_const,
                       n->as.var_decl.array_len, n->loc);
    if (!s) {
        Symbol *prev = symtab_lookup_current(a->symtab, name);
        error_at(a, n->loc, "redeclaration of '%s' (first declared at line %d)",
                 name, prev ? prev->loc.line : 0);
    } else {
        n->sym = s;
    }

    if (n->as.var_decl.init) {
        Type *it = analyze_expr(a, n->as.var_decl.init);
        if (!type_is_error(ty) && !type_is_error(it) && !can_assign(ty, it)) {
            error_at(a, n->as.var_decl.init->loc,
                     "cannot initialize %s with %s",
                     type_to_string(ty), type_to_string(it));
        }
    }
}

static void analyze_function(Analyzer *a, Node *n) {
    Type *ret;
    Type **ptypes;
    Type *ft;
    Symbol *s;
    int i;
    char label[128];
    Type *prev_ret = a->cur_ret;
    const char *prev_fname = a->cur_fname;
    int prev_loop = a->loop_depth;

    ret = type_from_kind(a->arena, n->as.func_decl.ret_kind);
    ptypes = NULL;
    if (n->as.func_decl.param_count > 0) {
        ptypes = (Type **)arena_alloc(a->arena,
                    sizeof(Type *) * (size_t)n->as.func_decl.param_count);
        for (i = 0; i < n->as.func_decl.param_count; i++) {
            Node *p = n->as.func_decl.params[i];
            if (p->as.param.type_kind == TY_VOID) {
                error_at(a, p->loc, "parameter cannot have type khali");
                ptypes[i] = T_ERR(a);
            } else {
                ptypes[i] = type_from_kind(a->arena, p->as.param.type_kind);
            }
            p->type = ptypes[i];
        }
    }
    ft = type_func(a->arena, ret, ptypes, n->as.func_decl.param_count);
    n->type = ft;

    if (is_asal_name(n->as.func_decl.name)) {
        if (n->as.func_decl.ret_kind != TY_INT || n->as.func_decl.param_count != 0) {
            error_at(a, n->loc, "'asal' must have signature adad asal()");
        }
    }

    s = symtab_declare(a->symtab, n->as.func_decl.name, SYM_FUNC, ft, 0, 0, n->loc);
    if (!s) {
        Symbol *prev = symtab_lookup_current(a->symtab, n->as.func_decl.name);
        error_at(a, n->loc, "redeclaration of '%s' (first declared at line %d)",
                 n->as.func_decl.name, prev ? prev->loc.line : 0);
    } else {
        n->sym = s;
    }

    /* Params + body top-level locals share one scope. */
    symtab_enter_scope(a->symtab);
    snprintf(label, sizeof(label), "function %s", n->as.func_decl.name);
    symtab_set_scope_label(a->symtab, xstrdup(a->arena, label));

    for (i = 0; i < n->as.func_decl.param_count; i++) {
        Node *p = n->as.func_decl.params[i];
        Symbol *ps = symtab_declare(a->symtab, p->as.param.name, SYM_PARAM,
                                    p->type, 0, 0, p->loc);
        if (!ps) {
            Symbol *prev = symtab_lookup_current(a->symtab, p->as.param.name);
            error_at(a, p->loc, "redeclaration of '%s' (first declared at line %d)",
                     p->as.param.name, prev ? prev->loc.line : 0);
        } else {
            p->sym = ps;
        }
    }

    a->cur_ret = ret;
    a->cur_fname = n->as.func_decl.name;
    a->loop_depth = 0;

    if (n->as.func_decl.body) {
        analyze_block(a, n->as.func_decl.body, 0); /* no new scope */
        if (ret->kind != TY_VOID && !always_returns(n->as.func_decl.body)) {
            warn_at(a, n->loc,
                    "function '%s' may reach end without returning a value",
                    n->as.func_decl.name);
        }
    }

    symtab_exit_scope(a->symtab);
    a->cur_ret = prev_ret;
    a->cur_fname = prev_fname;
    a->loop_depth = prev_loop;
}

/* ---------- statements ---------- */

static void analyze_block(Analyzer *a, Node *n, int new_scope) {
    int i;
    char label[64];
    if (!n) return;
    if (new_scope) {
        symtab_enter_scope(a->symtab);
        snprintf(label, sizeof(label), "block, line %d", n->loc.line);
        symtab_set_scope_label(a->symtab, xstrdup(a->arena, label));
    }
    for (i = 0; i < n->as.block.stmt_count; i++) {
        analyze_stmt(a, n->as.block.stmts[i]);
    }
    if (new_scope) symtab_exit_scope(a->symtab);
}

static void analyze_stmt(Analyzer *a, Node *n) {
    int i;
    if (!n) return;

    switch (n->kind) {
    case ND_BLOCK:
        analyze_block(a, n, 1);
        break;

    case ND_VAR_DECL:
        declare_var(a, n);
        break;

    case ND_IF_STMT:
        check_cond(a, n->as.if_stmt.cond);
        analyze_stmt(a, n->as.if_stmt.then_branch);
        if (n->as.if_stmt.else_branch)
            analyze_stmt(a, n->as.if_stmt.else_branch);
        break;

    case ND_WHILE_STMT:
        check_cond(a, n->as.while_stmt.cond);
        a->loop_depth++;
        analyze_stmt(a, n->as.while_stmt.body);
        a->loop_depth--;
        break;

    case ND_DO_WHILE_STMT:
        a->loop_depth++;
        analyze_stmt(a, n->as.do_while_stmt.body);
        a->loop_depth--;
        check_cond(a, n->as.do_while_stmt.cond);
        break;

    case ND_FOR_STMT: {
        char label[64];
        symtab_enter_scope(a->symtab);
        snprintf(label, sizeof(label), "dohrao, line %d", n->loc.line);
        symtab_set_scope_label(a->symtab, xstrdup(a->arena, label));

        if (n->as.for_stmt.init) {
            if (n->as.for_stmt.init->kind == ND_VAR_DECL)
                declare_var(a, n->as.for_stmt.init);
            else if (n->as.for_stmt.init->kind == ND_ASSIGN)
                analyze_assign(a, n->as.for_stmt.init);
            else if (n->as.for_stmt.init->kind == ND_INC_DEC)
                analyze_inc_dec(a, n->as.for_stmt.init);
            else
                analyze_stmt(a, n->as.for_stmt.init);
        }
        if (n->as.for_stmt.cond) check_cond(a, n->as.for_stmt.cond);

        a->loop_depth++;
        analyze_stmt(a, n->as.for_stmt.body);
        if (n->as.for_stmt.update) {
            if (n->as.for_stmt.update->kind == ND_ASSIGN)
                analyze_assign(a, n->as.for_stmt.update);
            else if (n->as.for_stmt.update->kind == ND_INC_DEC)
                analyze_inc_dec(a, n->as.for_stmt.update);
            else
                analyze_stmt(a, n->as.for_stmt.update);
        }
        a->loop_depth--;
        symtab_exit_scope(a->symtab);
        break;
    }

    case ND_BREAK_STMT:
        if (a->loop_depth <= 0)
            error_at(a, n->loc, "'roko' used outside a loop");
        break;

    case ND_CONTINUE_STMT:
        if (a->loop_depth <= 0)
            error_at(a, n->loc, "'jari' used outside a loop");
        break;

    case ND_RETURN_STMT:
        if (!a->cur_ret) {
            error_at(a, n->loc, "return outside of function");
            break;
        }
        if (a->cur_ret->kind == TY_VOID) {
            if (n->as.return_stmt.expr) {
                (void)analyze_expr(a, n->as.return_stmt.expr);
                error_at(a, n->loc, "khali function cannot return a value");
            }
        } else {
            if (!n->as.return_stmt.expr) {
                error_at(a, n->loc, "missing return value");
            } else {
                Type *t = analyze_expr(a, n->as.return_stmt.expr);
                if (!type_is_error(t) && !can_assign(a->cur_ret, t)) {
                    error_at(a, n->loc, "cannot return %s from function returning %s",
                             type_to_string(t), type_to_string(a->cur_ret));
                }
            }
        }
        break;

    case ND_PRINT_STMT:
        for (i = 0; i < n->as.print_stmt.arg_count; i++) {
            Node *arg = n->as.print_stmt.args[i];
            Type *t;
            if (arg->kind == ND_LITERAL &&
                arg->as.literal.lit_kind == TOK_STRING_LITERAL) {
                continue;
            }
            t = analyze_expr(a, arg);
            if (type_is_error(t)) continue;
            if (!t || (t->kind != TY_INT && t->kind != TY_FLOAT &&
                       t->kind != TY_CHAR && t->kind != TY_BOOL)) {
                error_at(a, arg->loc, "cannot print value of type %s",
                         t ? type_to_string(t) : "khali");
            }
        }
        break;

    case ND_READ_STMT: {
        Node *tgt = n->as.read_stmt.target;
        Type *t;
        if (!check_modifiable(a, tgt, "read into")) break;
        t = tgt->type;
        if (type_is_error(t)) break;
        if (t->kind != TY_INT && t->kind != TY_FLOAT && t->kind != TY_CHAR) {
            error_at(a, tgt->loc, "parho target must be adad, ashariya or harf, found %s",
                     type_to_string(t));
        }
        break;
    }

    case ND_ASSIGN:
        analyze_assign(a, n);
        break;

    case ND_INC_DEC:
        analyze_inc_dec(a, n);
        break;

    case ND_EXPR_STMT:
        a->in_expr_stmt_call = 1;
        if (n->as.expr_stmt.expr)
            (void)analyze_expr(a, n->as.expr_stmt.expr);
        a->in_expr_stmt_call = 0;
        break;

    default:
        error_at(a, n->loc, "internal: unexpected statement node");
        break;
    }
}

bool semantic_analyze(Node *program, Arena *arena, SymbolTable *symtab, DiagList *diags) {
    Analyzer a;
    int i;
    Symbol *asal;
    int saw_asal = 0;

    if (!program || program->kind != ND_PROGRAM) return false;

    a.arena = arena;
    a.symtab = symtab;
    a.diags = diags;
    a.cur_ret = NULL;
    a.cur_fname = NULL;
    a.loop_depth = 0;
    a.in_expr_stmt_call = 0;

    for (i = 0; i < program->as.program.decl_count; i++) {
        Node *d = program->as.program.decls[i];
        if (d->kind == ND_VAR_DECL) {
            declare_var(&a, d);
        } else if (d->kind == ND_FUNC_DECL) {
            if (is_asal_name(d->as.func_decl.name)) saw_asal = 1;
            analyze_function(&a, d);
        }
    }

    asal = symtab_lookup(symtab, "asal");
    if (!asal || asal->kind != SYM_FUNC) {
        SourceLoc loc = program->loc;
        if (!loc.file && program->as.program.decl_count > 0)
            loc = program->as.program.decls[0]->loc;
        error_at(&a, loc, "program must define 'adad asal()'");
        (void)saw_asal;
    } else if (!asal->type || asal->type->kind != TY_FUNC ||
               !asal->type->ret || asal->type->ret->kind != TY_INT ||
               asal->type->param_count != 0) {
        error_at(&a, asal->loc, "program must define 'adad asal()'");
    }

    return diag_error_count(diags) == 0;
}
