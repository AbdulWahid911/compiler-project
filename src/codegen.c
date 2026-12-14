#include "codegen.h"

#include "symtab.h"
#include "token.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    const char *src;
    char *uniq;
    int depth;
} NameBind;

typedef struct {
    int cont_lab;
    int break_lab;
} LoopFrame;

typedef struct {
    Arena *arena;
    TacProgram *prog;
    TacFunction *fn;
    NameBind binds[256];
    int nbinds;
    int depth;
    LoopFrame loops[32];
    int nloops;
} Gen;

static TacOperand gen_expr(Gen *g, Node *n);
static void gen_stmt(Gen *g, Node *n);

static int is_float_type(const Type *t) {
    return t && t->kind == TY_FLOAT;
}

static char *dup_name(Gen *g, const char *s) {
    return xstrdup(g->arena, s);
}

static void push_scope(Gen *g) {
    g->depth++;
}

static void pop_scope(Gen *g) {
    while (g->nbinds > 0 && g->binds[g->nbinds - 1].depth == g->depth)
        g->nbinds--;
    g->depth--;
}

static int count_src(Gen *g, const char *src) {
    int i, n = 0;
    for (i = 0; i < g->nbinds; i++) {
        if (strcmp(g->binds[i].src, src) == 0) n++;
    }
    return n;
}

static char *declare_name(Gen *g, const char *src) {
    int n = count_src(g, src);
    char *uniq;
    char buf[128];
    if (n == 0) {
        uniq = dup_name(g, src);
    } else {
        snprintf(buf, sizeof(buf), "%s_%d", src, n + 1);
        uniq = dup_name(g, buf);
    }
    if (g->nbinds < 256) {
        g->binds[g->nbinds].src = src;
        g->binds[g->nbinds].uniq = uniq;
        g->binds[g->nbinds].depth = g->depth;
        g->nbinds++;
    }
    return uniq;
}

static char *lookup_name(Gen *g, const char *src) {
    int i;
    for (i = g->nbinds - 1; i >= 0; i--) {
        if (strcmp(g->binds[i].src, src) == 0)
            return g->binds[i].uniq;
    }
    /* global */
    return dup_name(g, src);
}

static void add_local(Gen *g, char *name, TypeKind tk, int alen) {
    TacFunction *fn = g->fn;
    TacLocal loc;
    if (fn->local_count >= fn->local_capacity) {
        int nc = fn->local_capacity ? fn->local_capacity * 2 : 8;
        fn->locals = (TacLocal *)realloc(fn->locals, sizeof(TacLocal) * (size_t)nc);
        fn->local_capacity = nc;
    }
    loc.name = name;
    loc.type_kind = tk;
    loc.array_len = alen;
    fn->locals[fn->local_count++] = loc;
}

static int add_string(Gen *g, const char *text) {
    TacProgram *p = g->prog;
    TacString s;
    int id;
    if (p->string_count >= p->string_capacity) {
        int nc = p->string_capacity ? p->string_capacity * 2 : 8;
        p->strings = (TacString *)realloc(p->strings, sizeof(TacString) * (size_t)nc);
        p->string_capacity = nc;
    }
    id = p->string_count + 1;
    s.id = id;
    s.text = xstrdup(g->arena, text ? text : "");
    p->strings[p->string_count++] = s;
    return id;
}

static TacOperand ensure_float(Gen *g, TacOperand op, const Type *t) {
    int tid;
    if (is_float_type(t)) return op;
    tid = tac_new_temp(g->prog);
    tac_emit(g->fn, TAC_ITOF, op, tac_none(), tac_temp(tid));
    return tac_temp(tid);
}

static TacOperand gen_binary(Gen *g, Node *n) {
    TacOperand L, R;
    Type *lt = n->as.binary.left->type;
    Type *rt = n->as.binary.right->type;
    Type *rest = n->type;
    int use_float;
    int tid;
    TacOp op;

    /* Short-circuit: generate left first; right only on the fall-through path. */
    if (n->as.binary.op == TOK_AND) {
        int Lend = tac_new_label(g->prog);
        tid = tac_new_temp(g->prog);
        tac_emit(g->fn, TAC_ASSIGN, tac_int(0), tac_none(), tac_temp(tid));
        L = gen_expr(g, n->as.binary.left);
        tac_emit(g->fn, TAC_IF_FALSE, L, tac_none(), tac_label(Lend));
        R = gen_expr(g, n->as.binary.right);
        tac_emit(g->fn, TAC_IF_FALSE, R, tac_none(), tac_label(Lend));
        tac_emit(g->fn, TAC_ASSIGN, tac_int(1), tac_none(), tac_temp(tid));
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lend));
        return tac_temp(tid);
    }
    if (n->as.binary.op == TOK_OR) {
        int Lend = tac_new_label(g->prog);
        tid = tac_new_temp(g->prog);
        tac_emit(g->fn, TAC_ASSIGN, tac_int(1), tac_none(), tac_temp(tid));
        L = gen_expr(g, n->as.binary.left);
        tac_emit(g->fn, TAC_IF_TRUE, L, tac_none(), tac_label(Lend));
        R = gen_expr(g, n->as.binary.right);
        tac_emit(g->fn, TAC_IF_TRUE, R, tac_none(), tac_label(Lend));
        tac_emit(g->fn, TAC_ASSIGN, tac_int(0), tac_none(), tac_temp(tid));
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lend));
        return tac_temp(tid);
    }

    L = gen_expr(g, n->as.binary.left);
    R = gen_expr(g, n->as.binary.right);
    use_float = is_float_type(lt) || is_float_type(rt) || is_float_type(rest);

    switch (n->as.binary.op) {
    case TOK_PLUS: case TOK_MINUS: case TOK_STAR: case TOK_SLASH:
        if (use_float) {
            L = ensure_float(g, L, lt);
            R = ensure_float(g, R, rt);
            if (n->as.binary.op == TOK_PLUS) op = TAC_FADD;
            else if (n->as.binary.op == TOK_MINUS) op = TAC_FSUB;
            else if (n->as.binary.op == TOK_STAR) op = TAC_FMUL;
            else op = TAC_FDIV;
        } else {
            if (n->as.binary.op == TOK_PLUS) op = TAC_ADD;
            else if (n->as.binary.op == TOK_MINUS) op = TAC_SUB;
            else if (n->as.binary.op == TOK_STAR) op = TAC_MUL;
            else op = TAC_DIV;
        }
        tid = tac_new_temp(g->prog);
        tac_emit(g->fn, op, L, R, tac_temp(tid));
        return tac_temp(tid);

    case TOK_PERCENT:
        tid = tac_new_temp(g->prog);
        tac_emit(g->fn, TAC_MOD, L, R, tac_temp(tid));
        return tac_temp(tid);

    case TOK_LT: case TOK_LE: case TOK_GT: case TOK_GE:
    case TOK_EQ: case TOK_NE:
        if (is_float_type(lt) || is_float_type(rt)) {
            L = ensure_float(g, L, lt);
            R = ensure_float(g, R, rt);
            if (n->as.binary.op == TOK_LT) op = TAC_FLT;
            else if (n->as.binary.op == TOK_LE) op = TAC_FLE;
            else if (n->as.binary.op == TOK_GT) op = TAC_FGT;
            else if (n->as.binary.op == TOK_GE) op = TAC_FGE;
            else if (n->as.binary.op == TOK_EQ) op = TAC_FEQ;
            else op = TAC_FNE;
        } else {
            if (n->as.binary.op == TOK_LT) op = TAC_LT;
            else if (n->as.binary.op == TOK_LE) op = TAC_LE;
            else if (n->as.binary.op == TOK_GT) op = TAC_GT;
            else if (n->as.binary.op == TOK_GE) op = TAC_GE;
            else if (n->as.binary.op == TOK_EQ) op = TAC_EQ;
            else op = TAC_NE;
        }
        tid = tac_new_temp(g->prog);
        tac_emit(g->fn, op, L, R, tac_temp(tid));
        return tac_temp(tid);

    default:
        return tac_none();
    }
}

static TacOperand gen_expr(Gen *g, Node *n) {
    int tid;

    if (!n) return tac_none();

    switch (n->kind) {
    case ND_LITERAL:
        if (n->as.literal.lit_kind == TOK_INT_LITERAL)
            return tac_int(n->as.literal.value.int_val);
        if (n->as.literal.lit_kind == TOK_FLOAT_LITERAL)
            return tac_float(n->as.literal.value.float_val);
        if (n->as.literal.lit_kind == TOK_CHAR_LITERAL)
            return tac_int((unsigned char)n->as.literal.value.char_val);
        if (n->as.literal.lit_kind == TOK_SAHI)
            return tac_int(1);
        if (n->as.literal.lit_kind == TOK_GHALAT)
            return tac_int(0);
        if (n->as.literal.lit_kind == TOK_STRING_LITERAL) {
            int sid = add_string(g, n->as.literal.value.string_val);
            return tac_str(sid);
        }
        return tac_none();

    case ND_IDENTIFIER:
        return tac_var(lookup_name(g, n->as.ident.name));

    case ND_INDEX_EXPR: {
        TacOperand arr, idx;
        char *aname;
        if (n->as.index_expr.array && n->as.index_expr.array->kind == ND_IDENTIFIER)
            aname = lookup_name(g, n->as.index_expr.array->as.ident.name);
        else
            aname = dup_name(g, "?");
        arr = tac_var(aname);
        idx = gen_expr(g, n->as.index_expr.index);
        tid = tac_new_temp(g->prog);
        tac_emit(g->fn, TAC_ALOAD, arr, idx, tac_temp(tid));
        return tac_temp(tid);
    }

    case ND_UNARY_OP: {
        TacOperand x = gen_expr(g, n->as.unary.operand);
        tid = tac_new_temp(g->prog);
        if (n->as.unary.op == TOK_NOT) {
            tac_emit(g->fn, TAC_NOT, x, tac_none(), tac_temp(tid));
        } else if (n->as.unary.op == TOK_MINUS) {
            if (is_float_type(n->as.unary.operand->type) || is_float_type(n->type)) {
                x = ensure_float(g, x, n->as.unary.operand->type);
                tac_emit(g->fn, TAC_FNEG, x, tac_none(), tac_temp(tid));
            } else {
                tac_emit(g->fn, TAC_NEG, x, tac_none(), tac_temp(tid));
            }
        }
        return tac_temp(tid);
    }

    case ND_BINARY_OP:
        return gen_binary(g, n);

    case ND_CALL: {
        int i;
        TacOperand args[32];
        int nargs = n->as.call.arg_count;
        Type *ft = n->sym && n->sym->type ? n->sym->type : NULL;

        for (i = 0; i < nargs && i < 32; i++) {
            args[i] = gen_expr(g, n->as.call.args[i]);
            if (ft && i < ft->param_count &&
                is_float_type(ft->params[i]) &&
                !is_float_type(n->as.call.args[i]->type)) {
                args[i] = ensure_float(g, args[i], n->as.call.args[i]->type);
            }
        }
        for (i = 0; i < nargs && i < 32; i++)
            tac_emit(g->fn, TAC_PARAM, args[i], tac_none(), tac_none());

        if (n->type && n->type->kind == TY_VOID) {
            tac_emit(g->fn, TAC_CALL, tac_name(dup_name(g, n->as.call.name)),
                     tac_int(nargs), tac_none());
            return tac_none();
        }
        tid = tac_new_temp(g->prog);
        tac_emit(g->fn, TAC_CALL, tac_name(dup_name(g, n->as.call.name)),
                 tac_int(nargs), tac_temp(tid));
        return tac_temp(tid);
    }

    default:
        return tac_none();
    }
}

static void gen_assign_ops(Gen *g, Node *lhs, TokenType op, Node *rhs) {
    TacOperand R, L, t1, t2, idx;
    char *aname;
    TacOp aop;
    int use_float;
    Type *lt = lhs->type;
    Type *rt = rhs->type;

    R = gen_expr(g, rhs);

    if (op == TOK_ASSIGN) {
        if (is_float_type(lt) && !is_float_type(rt))
            R = ensure_float(g, R, rt);

        if (lhs->kind == ND_INDEX_EXPR) {
            aname = lookup_name(g, lhs->as.index_expr.array->as.ident.name);
            idx = gen_expr(g, lhs->as.index_expr.index);
            tac_emit(g->fn, TAC_ASTORE, tac_var(aname), idx, R);
        } else {
            L = tac_var(lookup_name(g, lhs->as.ident.name));
            tac_emit(g->fn, TAC_ASSIGN, R, tac_none(), L);
        }
        return;
    }

    /* compound += -= *= /= */
    use_float = is_float_type(lt) || is_float_type(rt);
    if (op == TOK_PLUS_ASSIGN) aop = use_float ? TAC_FADD : TAC_ADD;
    else if (op == TOK_MINUS_ASSIGN) aop = use_float ? TAC_FSUB : TAC_SUB;
    else if (op == TOK_STAR_ASSIGN) aop = use_float ? TAC_FMUL : TAC_MUL;
    else aop = use_float ? TAC_FDIV : TAC_DIV;

    if (lhs->kind == ND_INDEX_EXPR) {
        aname = lookup_name(g, lhs->as.index_expr.array->as.ident.name);
        idx = gen_expr(g, lhs->as.index_expr.index);
        t1 = tac_temp(tac_new_temp(g->prog));
        tac_emit(g->fn, TAC_ALOAD, tac_var(aname), idx, t1);
        if (use_float) {
            t1 = ensure_float(g, t1, lt);
            R = ensure_float(g, R, rt);
        }
        t2 = tac_temp(tac_new_temp(g->prog));
        tac_emit(g->fn, aop, t1, R, t2);
        tac_emit(g->fn, TAC_ASTORE, tac_var(aname), idx, t2);
    } else {
        L = tac_var(lookup_name(g, lhs->as.ident.name));
        if (use_float) {
            L = ensure_float(g, L, lt);
            R = ensure_float(g, R, rt);
        } else {
            /* L is var — for int compound, use var directly */
            L = tac_var(lookup_name(g, lhs->as.ident.name));
        }
        t1 = tac_temp(tac_new_temp(g->prog));
        tac_emit(g->fn, aop, L, R, t1);
        tac_emit(g->fn, TAC_ASSIGN, t1, tac_none(),
                 tac_var(lookup_name(g, lhs->as.ident.name)));
    }
}

static void gen_inc_dec(Gen *g, Node *n) {
    Node *tgt = n->as.inc_dec.target;
    int delta = (n->as.inc_dec.op == TOK_PLUSPLUS) ? 1 : -1;
    TacOperand one = tac_int(delta);
    TacOperand t1, t2, idx;
    char *aname;

    if (tgt->kind == ND_INDEX_EXPR) {
        aname = lookup_name(g, tgt->as.index_expr.array->as.ident.name);
        idx = gen_expr(g, tgt->as.index_expr.index);
        t1 = tac_temp(tac_new_temp(g->prog));
        tac_emit(g->fn, TAC_ALOAD, tac_var(aname), idx, t1);
        t2 = tac_temp(tac_new_temp(g->prog));
        tac_emit(g->fn, TAC_ADD, t1, one, t2);
        tac_emit(g->fn, TAC_ASTORE, tac_var(aname), idx, t2);
    } else {
        TacOperand v = tac_var(lookup_name(g, tgt->as.ident.name));
        t1 = tac_temp(tac_new_temp(g->prog));
        tac_emit(g->fn, TAC_ADD, v, one, t1);
        tac_emit(g->fn, TAC_ASSIGN, t1, tac_none(), v);
    }
}

static void gen_stmt(Gen *g, Node *n) {
    int i;

    if (!n) return;

    switch (n->kind) {
    case ND_BLOCK:
        push_scope(g);
        for (i = 0; i < n->as.block.stmt_count; i++)
            gen_stmt(g, n->as.block.stmts[i]);
        pop_scope(g);
        break;

    case ND_VAR_DECL: {
        char *uname = declare_name(g, n->as.var_decl.name);
        TypeKind tk = n->as.var_decl.type_kind;
        add_local(g, uname, tk, n->as.var_decl.array_len);
        if (n->as.var_decl.init) {
            TacOperand v = gen_expr(g, n->as.var_decl.init);
            if (tk == TY_FLOAT && n->as.var_decl.init->type &&
                !is_float_type(n->as.var_decl.init->type))
                v = ensure_float(g, v, n->as.var_decl.init->type);
            tac_emit(g->fn, TAC_ASSIGN, v, tac_none(), tac_var(uname));
        }
        break;
    }

    case ND_ASSIGN:
        gen_assign_ops(g, n->as.assign.lhs, n->as.assign.op, n->as.assign.rhs);
        break;

    case ND_INC_DEC:
        gen_inc_dec(g, n);
        break;

    case ND_IF_STMT: {
        TacOperand c = gen_expr(g, n->as.if_stmt.cond);
        int Lelse = tac_new_label(g->prog);
        int Lend;
        tac_emit(g->fn, TAC_IF_FALSE, c, tac_none(), tac_label(Lelse));
        gen_stmt(g, n->as.if_stmt.then_branch);
        if (n->as.if_stmt.else_branch) {
            Lend = tac_new_label(g->prog);
            tac_emit(g->fn, TAC_GOTO, tac_none(), tac_none(), tac_label(Lend));
            tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lelse));
            gen_stmt(g, n->as.if_stmt.else_branch);
            tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lend));
        } else {
            tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lelse));
        }
        break;
    }

    case ND_WHILE_STMT: {
        int Lstart = tac_new_label(g->prog);
        int Lend = tac_new_label(g->prog);
        TacOperand c;
        g->loops[g->nloops].cont_lab = Lstart;
        g->loops[g->nloops].break_lab = Lend;
        g->nloops++;
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lstart));
        c = gen_expr(g, n->as.while_stmt.cond);
        tac_emit(g->fn, TAC_IF_FALSE, c, tac_none(), tac_label(Lend));
        gen_stmt(g, n->as.while_stmt.body);
        tac_emit(g->fn, TAC_GOTO, tac_none(), tac_none(), tac_label(Lstart));
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lend));
        g->nloops--;
        break;
    }

    case ND_DO_WHILE_STMT: {
        int Lstart = tac_new_label(g->prog);
        int Lcont = tac_new_label(g->prog);
        int Lend = tac_new_label(g->prog);
        TacOperand c;
        g->loops[g->nloops].cont_lab = Lcont;
        g->loops[g->nloops].break_lab = Lend;
        g->nloops++;
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lstart));
        gen_stmt(g, n->as.do_while_stmt.body);
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lcont));
        c = gen_expr(g, n->as.do_while_stmt.cond);
        tac_emit(g->fn, TAC_IF_TRUE, c, tac_none(), tac_label(Lstart));
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lend));
        g->nloops--;
        break;
    }

    case ND_FOR_STMT: {
        int Lstart = tac_new_label(g->prog);
        int Lcont = tac_new_label(g->prog);
        int Lend = tac_new_label(g->prog);
        TacOperand c;
        push_scope(g);
        g->loops[g->nloops].cont_lab = Lcont;
        g->loops[g->nloops].break_lab = Lend;
        g->nloops++;
        if (n->as.for_stmt.init) gen_stmt(g, n->as.for_stmt.init);
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lstart));
        if (n->as.for_stmt.cond) {
            c = gen_expr(g, n->as.for_stmt.cond);
            tac_emit(g->fn, TAC_IF_FALSE, c, tac_none(), tac_label(Lend));
        }
        gen_stmt(g, n->as.for_stmt.body);
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lcont));
        if (n->as.for_stmt.update) gen_stmt(g, n->as.for_stmt.update);
        tac_emit(g->fn, TAC_GOTO, tac_none(), tac_none(), tac_label(Lstart));
        tac_emit(g->fn, TAC_LABEL, tac_none(), tac_none(), tac_label(Lend));
        g->nloops--;
        pop_scope(g);
        break;
    }

    case ND_BREAK_STMT:
        if (g->nloops > 0)
            tac_emit(g->fn, TAC_GOTO, tac_none(), tac_none(),
                     tac_label(g->loops[g->nloops - 1].break_lab));
        break;

    case ND_CONTINUE_STMT:
        if (g->nloops > 0)
            tac_emit(g->fn, TAC_GOTO, tac_none(), tac_none(),
                     tac_label(g->loops[g->nloops - 1].cont_lab));
        break;

    case ND_RETURN_STMT:
        if (n->as.return_stmt.expr) {
            TacOperand v = gen_expr(g, n->as.return_stmt.expr);
            if (g->fn->ret_kind == TY_FLOAT &&
                n->as.return_stmt.expr->type &&
                !is_float_type(n->as.return_stmt.expr->type))
                v = ensure_float(g, v, n->as.return_stmt.expr->type);
            tac_emit(g->fn, TAC_RET, v, tac_none(), tac_none());
        } else {
            tac_emit(g->fn, TAC_RET, tac_none(), tac_none(), tac_none());
        }
        break;

    case ND_PRINT_STMT:
        for (i = 0; i < n->as.print_stmt.arg_count; i++) {
            Node *arg = n->as.print_stmt.args[i];
            TacOperand v;
            if (arg->kind == ND_LITERAL &&
                arg->as.literal.lit_kind == TOK_STRING_LITERAL) {
                int sid = add_string(g, arg->as.literal.value.string_val);
                tac_emit(g->fn, TAC_PRINT_STR, tac_str(sid), tac_none(), tac_none());
                continue;
            }
            v = gen_expr(g, arg);
            if (arg->type && arg->type->kind == TY_FLOAT)
                tac_emit(g->fn, TAC_PRINT_FLOAT, v, tac_none(), tac_none());
            else if (arg->type && arg->type->kind == TY_CHAR)
                tac_emit(g->fn, TAC_PRINT_CHAR, v, tac_none(), tac_none());
            else
                tac_emit(g->fn, TAC_PRINT_INT, v, tac_none(), tac_none());
        }
        break;

    case ND_READ_STMT: {
        Node *tgt = n->as.read_stmt.target;
        Type *t = tgt->type;
        TacOp rop = TAC_READ_INT;
        if (t && t->kind == TY_FLOAT) rop = TAC_READ_FLOAT;
        else if (t && t->kind == TY_CHAR) rop = TAC_READ_CHAR;

        if (tgt->kind == ND_INDEX_EXPR) {
            TacOperand idx = gen_expr(g, tgt->as.index_expr.index);
            char *aname = lookup_name(g, tgt->as.index_expr.array->as.ident.name);
            int tid = tac_new_temp(g->prog);
            tac_emit(g->fn, rop, tac_none(), tac_none(), tac_temp(tid));
            tac_emit(g->fn, TAC_ASTORE, tac_var(aname), idx, tac_temp(tid));
        } else {
            TacOperand v = tac_var(lookup_name(g, tgt->as.ident.name));
            tac_emit(g->fn, rop, tac_none(), tac_none(), v);
        }
        break;
    }

    case ND_EXPR_STMT:
        (void)gen_expr(g, n->as.expr_stmt.expr);
        break;

    default:
        break;
    }
}

static void add_global(Gen *g, Node *n) {
    TacProgram *p = g->prog;
    TacGlobal gl;
    memset(&gl, 0, sizeof(gl));
    gl.name = dup_name(g, n->as.var_decl.name);
    gl.type_kind = n->as.var_decl.type_kind;
    gl.array_len = n->as.var_decl.array_len;
    gl.is_const = n->as.var_decl.is_const;
    if (n->as.var_decl.init) {
        Node *init = n->as.var_decl.init;
        gl.has_init = 1;
        if (init->kind == ND_UNARY_OP && init->as.unary.op == TOK_MINUS &&
            init->as.unary.operand && init->as.unary.operand->kind == ND_LITERAL) {
            Node *lit = init->as.unary.operand;
            if (lit->as.literal.lit_kind == TOK_FLOAT_LITERAL) {
                gl.float_init = -lit->as.literal.value.float_val;
            } else {
                gl.int_init = -lit->as.literal.value.int_val;
            }
        } else if (init->kind == ND_LITERAL) {
            if (init->as.literal.lit_kind == TOK_FLOAT_LITERAL)
                gl.float_init = init->as.literal.value.float_val;
            else if (init->as.literal.lit_kind == TOK_CHAR_LITERAL)
                gl.int_init = (unsigned char)init->as.literal.value.char_val;
            else if (init->as.literal.lit_kind == TOK_SAHI)
                gl.int_init = 1;
            else if (init->as.literal.lit_kind == TOK_GHALAT)
                gl.int_init = 0;
            else
                gl.int_init = init->as.literal.value.int_val;
        }
    }
    if (p->global_count >= p->global_capacity) {
        int nc = p->global_capacity ? p->global_capacity * 2 : 8;
        p->globals = (TacGlobal *)realloc(p->globals, sizeof(TacGlobal) * (size_t)nc);
        p->global_capacity = nc;
    }
    p->globals[p->global_count++] = gl;
}

static void gen_function(Gen *g, Node *n) {
    TacProgram *p = g->prog;
    TacFunction fn;
    int i;

    memset(&fn, 0, sizeof(fn));
    fn.name = dup_name(g, n->as.func_decl.name);
    fn.ret_kind = n->as.func_decl.ret_kind;
    fn.nparams = n->as.func_decl.param_count;
    if (fn.nparams > 0) {
        fn.param_names = (char **)malloc(sizeof(char *) * (size_t)fn.nparams);
        fn.param_kinds = (TypeKind *)malloc(sizeof(TypeKind) * (size_t)fn.nparams);
        for (i = 0; i < fn.nparams; i++) {
            fn.param_names[i] = dup_name(g, n->as.func_decl.params[i]->as.param.name);
            fn.param_kinds[i] = n->as.func_decl.params[i]->as.param.type_kind;
        }
    }

    if (p->func_count >= p->func_capacity) {
        int nc = p->func_capacity ? p->func_capacity * 2 : 8;
        p->funcs = (TacFunction *)realloc(p->funcs, sizeof(TacFunction) * (size_t)nc);
        p->func_capacity = nc;
    }
    p->funcs[p->func_count] = fn;
    g->fn = &p->funcs[p->func_count];
    p->func_count++;

    g->nbinds = 0;
    g->depth = 0;
    g->nloops = 0;
    push_scope(g);

    for (i = 0; i < n->as.func_decl.param_count; i++) {
        char *pn = declare_name(g, n->as.func_decl.params[i]->as.param.name);
        add_local(g, pn, n->as.func_decl.params[i]->as.param.type_kind, 0);
    }

    if (n->as.func_decl.body) {
        /* function body shares param scope — do not push another for outer block */
        Node *body = n->as.func_decl.body;
        for (i = 0; i < body->as.block.stmt_count; i++)
            gen_stmt(g, body->as.block.stmts[i]);
    }

    /* always end with a ret */
    if (fn.ret_kind == TY_VOID)
        tac_emit(g->fn, TAC_RET, tac_none(), tac_none(), tac_none());
    else if (fn.ret_kind == TY_FLOAT)
        tac_emit(g->fn, TAC_RET, tac_float(0.0), tac_none(), tac_none());
    else
        tac_emit(g->fn, TAC_RET, tac_int(0), tac_none(), tac_none());

    pop_scope(g);
    g->fn = NULL;
}

void codegen_generate(Node *program, Arena *arena, TacProgram *out) {
    Gen g;
    int i;

    tac_program_init(out);
    memset(&g, 0, sizeof(g));
    g.arena = arena;
    g.prog = out;

    if (!program || program->kind != ND_PROGRAM) return;

    for (i = 0; i < program->as.program.decl_count; i++) {
        Node *d = program->as.program.decls[i];
        if (d->kind == ND_VAR_DECL)
            add_global(&g, d);
    }
    for (i = 0; i < program->as.program.decl_count; i++) {
        Node *d = program->as.program.decls[i];
        if (d->kind == ND_FUNC_DECL)
            gen_function(&g, d);
    }
}
