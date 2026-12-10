#include "parser.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    const TokenList *tokens;
    size_t pos;
    Arena *arena;
    DiagList *diags;
    int panic_mode;
} Parser;

/* ---------- helpers ---------- */

static Token *peek(Parser *p) {
    if (p->pos >= p->tokens->count) {
        return &p->tokens->items[p->tokens->count - 1];
    }
    return &p->tokens->items[p->pos];
}

static Token *peek_at(Parser *p, size_t n) {
    size_t i = p->pos + n;
    if (i >= p->tokens->count) {
        return &p->tokens->items[p->tokens->count - 1];
    }
    return &p->tokens->items[i];
}

static Token *advance(Parser *p) {
    Token *t = peek(p);
    if (t->type != TOK_EOF && p->pos < p->tokens->count) {
        p->pos++;
        p->panic_mode = 0;
    }
    return t;
}

static int check(Parser *p, TokenType type) {
    return peek(p)->type == type;
}

static int match(Parser *p, TokenType type) {
    if (check(p, type)) {
        advance(p);
        return 1;
    }
    return 0;
}

static void error_at(Parser *p, const Token *tok, const char *msg) {
    if (p->panic_mode) return;
    if (diag_error_count(p->diags) >= DIAG_MAX_ERRORS) return;
    p->panic_mode = 1;
    diag_add(p->diags, DIAG_ERROR, tok->loc, "%s", msg);
}

static void error_expect(Parser *p, const char *expected) {
    Token *t = peek(p);
    char buf[256];
    snprintf(buf, sizeof(buf), "expected %s, found %s",
             expected, token_type_name(t->type));
    error_at(p, t, buf);
}

static int expect(Parser *p, TokenType type, const char *expected) {
    if (check(p, type)) {
        advance(p);
        return 1;
    }
    error_expect(p, expected);
    return 0;
}

static int is_type_token(TokenType t) {
    return t == TOK_ADAD || t == TOK_ASHARIYA || t == TOK_HARF ||
           t == TOK_MANTIQI || t == TOK_KHALI;
}

static int is_assign_op(TokenType t) {
    return t == TOK_ASSIGN || t == TOK_PLUS_ASSIGN || t == TOK_MINUS_ASSIGN ||
           t == TOK_STAR_ASSIGN || t == TOK_SLASH_ASSIGN;
}

static int starts_stmt(TokenType t) {
    return t == TOK_AGAR || t == TOK_JABTAK || t == TOK_DOHRAO || t == TOK_KARO ||
           t == TOK_WAPAS || t == TOK_LIKHO || t == TOK_PARHO || t == TOK_ROKO ||
           t == TOK_JARI || t == TOK_MUSTAQIL || is_type_token(t) ||
           t == TOK_IDENTIFIER || t == TOK_ASAL || t == TOK_LBRACE ||
           t == TOK_PLUSPLUS || t == TOK_MINUSMINUS;
}

static void synchronize(Parser *p) {
    /* Always advance at least once to avoid infinite loops. */
    if (peek(p)->type != TOK_EOF) advance(p);

    while (peek(p)->type != TOK_EOF) {
        TokenType t = peek(p)->type;
        if (t == TOK_SEMI) {
            advance(p);
            p->panic_mode = 0;
            return;
        }
        if (t == TOK_RBRACE) {
            p->panic_mode = 0;
            return;
        }
        if (starts_stmt(t)) {
            p->panic_mode = 0;
            return;
        }
        advance(p);
    }
    p->panic_mode = 0;
}

static TypeKind type_from_token(TokenType t) {
    switch (t) {
    case TOK_ADAD: return TY_INT;
    case TOK_ASHARIYA: return TY_FLOAT;
    case TOK_HARF: return TY_CHAR;
    case TOK_MANTIQI: return TY_BOOL;
    case TOK_KHALI: return TY_VOID;
    default: return TY_ERROR;
    }
}

/* Growable node pointer list (arena-backed; old buffers abandoned). */
typedef struct {
    Node **items;
    int count;
    int capacity;
    Arena *arena;
} NodeVec;

static void nv_init(NodeVec *v, Arena *a) {
    v->items = NULL;
    v->count = 0;
    v->capacity = 0;
    v->arena = a;
}

static void nv_push(NodeVec *v, Node *n) {
    if (v->count >= v->capacity) {
        int nc = v->capacity ? v->capacity * 2 : 8;
        Node **ni = (Node **)arena_alloc(v->arena, sizeof(Node *) * (size_t)nc);
        if (v->items && v->count > 0) {
            memcpy(ni, v->items, sizeof(Node *) * (size_t)v->count);
        }
        v->items = ni;
        v->capacity = nc;
    }
    v->items[v->count++] = n;
}

/* Forward decls */
static Node *parse_expression(Parser *p);
static Node *parse_statement(Parser *p);
static Node *parse_block(Parser *p);
static Node *parse_lvalue(Parser *p);
static Node *parse_local_decl(Parser *p, int consume_semi);
static Node *parse_assign_no_semi(Parser *p);
static Node *parse_inc_dec_no_semi(Parser *p);

/* ---------- expressions ---------- */

static Node *make_literal_from_token(Parser *p, Token *t) {
    Node *n = node_new(p->arena, ND_LITERAL, t->loc);
    n->as.literal.lit_kind = t->type;
    if (t->type == TOK_INT_LITERAL) n->as.literal.value.int_val = t->value.int_val;
    else if (t->type == TOK_FLOAT_LITERAL) n->as.literal.value.float_val = t->value.float_val;
    else if (t->type == TOK_CHAR_LITERAL) n->as.literal.value.char_val = t->value.char_val;
    else if (t->type == TOK_STRING_LITERAL) n->as.literal.value.string_val = t->value.string_val;
    else if (t->type == TOK_SAHI) {
        n->as.literal.lit_kind = TOK_SAHI;
        n->as.literal.value.bool_val = 1;
    } else if (t->type == TOK_GHALAT) {
        n->as.literal.lit_kind = TOK_GHALAT;
        n->as.literal.value.bool_val = 0;
    }
    return n;
}

static Node *parse_arg_list_into(Parser *p, NodeVec *args) {
    /* Arg = STRING | Expr */
    if (check(p, TOK_STRING_LITERAL)) {
        Token *t = advance(p);
        nv_push(args, make_literal_from_token(p, t));
    } else {
        Node *e = parse_expression(p);
        if (e) nv_push(args, e);
    }
    while (match(p, TOK_COMMA)) {
        if (check(p, TOK_STRING_LITERAL)) {
            Token *t = advance(p);
            nv_push(args, make_literal_from_token(p, t));
        } else {
            Node *e = parse_expression(p);
            if (e) nv_push(args, e);
        }
    }
    return NULL;
}

static Node *parse_primary(Parser *p) {
    Token *t = peek(p);

    if (t->type == TOK_INT_LITERAL || t->type == TOK_FLOAT_LITERAL ||
        t->type == TOK_CHAR_LITERAL || t->type == TOK_SAHI || t->type == TOK_GHALAT) {
        advance(p);
        return make_literal_from_token(p, t);
    }

    if (t->type == TOK_IDENTIFIER || t->type == TOK_ASAL) {
        Token *name = advance(p);
        if (match(p, TOK_LPAREN)) {
            NodeVec args;
            nv_init(&args, p->arena);
            if (!check(p, TOK_RPAREN)) {
                parse_arg_list_into(p, &args);
            }
            expect(p, TOK_RPAREN, "')'");
            Node *call = node_new(p->arena, ND_CALL, name->loc);
            call->as.call.name = name->lexeme;
            call->as.call.args = args.items;
            call->as.call.arg_count = args.count;
            return call;
        }
        if (match(p, TOK_LBRACKET)) {
            Node *idx = parse_expression(p);
            expect(p, TOK_RBRACKET, "']'");
            Node *id = node_new(p->arena, ND_IDENTIFIER, name->loc);
            id->as.ident.name = name->lexeme;
            Node *ix = node_new(p->arena, ND_INDEX_EXPR, name->loc);
            ix->as.index_expr.array = id;
            ix->as.index_expr.index = idx;
            return ix;
        }
        Node *id = node_new(p->arena, ND_IDENTIFIER, name->loc);
        id->as.ident.name = name->lexeme;
        return id;
    }

    if (match(p, TOK_LPAREN)) {
        Node *e = parse_expression(p);
        expect(p, TOK_RPAREN, "')'");
        return e;
    }

    error_at(p, t, "expected expression");
    synchronize(p);
    return NULL;
}

static Node *parse_unary(Parser *p) {
    if (check(p, TOK_NOT) || check(p, TOK_MINUS)) {
        Token *op = advance(p);
        Node *operand = parse_unary(p);
        Node *n = node_new(p->arena, ND_UNARY_OP, op->loc);
        n->as.unary.op = op->type;
        n->as.unary.operand = operand;
        return n;
    }
    /* ++/-- are not allowed in expressions (prefix). */
    if (check(p, TOK_PLUSPLUS) || check(p, TOK_MINUSMINUS)) {
        error_at(p, peek(p), "'++'/'--' not allowed inside expressions");
        synchronize(p);
        return NULL;
    }
    {
        Node *n = parse_primary(p);
        /* Postfix ++/-- inside a larger expression is also illegal. */
        if (check(p, TOK_PLUSPLUS) || check(p, TOK_MINUSMINUS)) {
            error_at(p, peek(p), "'++'/'--' not allowed inside expressions");
            advance(p); /* consume so rest of expression/statement can parse */
            p->panic_mode = 0;
        }
        return n;
    }
}

static Node *parse_multiplicative(Parser *p) {
    Node *left = parse_unary(p);
    while (check(p, TOK_STAR) || check(p, TOK_SLASH) || check(p, TOK_PERCENT)) {
        Token *op = advance(p);
        Node *right = parse_unary(p);
        Node *n = node_new(p->arena, ND_BINARY_OP, op->loc);
        n->as.binary.op = op->type;
        n->as.binary.left = left;
        n->as.binary.right = right;
        left = n;
    }
    return left;
}

static Node *parse_additive(Parser *p) {
    Node *left = parse_multiplicative(p);
    while (check(p, TOK_PLUS) || check(p, TOK_MINUS)) {
        Token *op = advance(p);
        Node *right = parse_multiplicative(p);
        Node *n = node_new(p->arena, ND_BINARY_OP, op->loc);
        n->as.binary.op = op->type;
        n->as.binary.left = left;
        n->as.binary.right = right;
        left = n;
    }
    return left;
}

static Node *parse_relational(Parser *p) {
    Node *left = parse_additive(p);
    while (check(p, TOK_LT) || check(p, TOK_LE) || check(p, TOK_GT) || check(p, TOK_GE)) {
        Token *op = advance(p);
        Node *right = parse_additive(p);
        Node *n = node_new(p->arena, ND_BINARY_OP, op->loc);
        n->as.binary.op = op->type;
        n->as.binary.left = left;
        n->as.binary.right = right;
        left = n;
    }
    return left;
}

static Node *parse_equality(Parser *p) {
    Node *left = parse_relational(p);
    while (check(p, TOK_EQ) || check(p, TOK_NE)) {
        Token *op = advance(p);
        Node *right = parse_relational(p);
        Node *n = node_new(p->arena, ND_BINARY_OP, op->loc);
        n->as.binary.op = op->type;
        n->as.binary.left = left;
        n->as.binary.right = right;
        left = n;
    }
    return left;
}

static Node *parse_and(Parser *p) {
    Node *left = parse_equality(p);
    while (check(p, TOK_AND)) {
        Token *op = advance(p);
        Node *right = parse_equality(p);
        Node *n = node_new(p->arena, ND_BINARY_OP, op->loc);
        n->as.binary.op = op->type;
        n->as.binary.left = left;
        n->as.binary.right = right;
        left = n;
    }
    return left;
}

static Node *parse_or(Parser *p) {
    Node *left = parse_and(p);
    while (check(p, TOK_OR)) {
        Token *op = advance(p);
        Node *right = parse_and(p);
        Node *n = node_new(p->arena, ND_BINARY_OP, op->loc);
        n->as.binary.op = op->type;
        n->as.binary.left = left;
        n->as.binary.right = right;
        left = n;
    }
    return left;
}

static Node *parse_expression(Parser *p) {
    /* Reject assignment operators appearing in expression context. */
    Node *e = parse_or(p);
    if (is_assign_op(peek(p)->type)) {
        error_at(p, peek(p), "assignment is a statement, not an expression");
        /* Consume illegal assignments so the enclosing statement can take ';'. */
        while (is_assign_op(peek(p)->type)) {
            advance(p);
            (void)parse_or(p);
        }
        p->panic_mode = 0;
    }
    return e;
}

/* ---------- lvalue / assign / inc ---------- */

static Node *parse_lvalue(Parser *p) {
    if (!(check(p, TOK_IDENTIFIER) || check(p, TOK_ASAL))) {
        error_expect(p, "identifier");
        return NULL;
    }
    Token *name = advance(p);
    Node *id = node_new(p->arena, ND_IDENTIFIER, name->loc);
    id->as.ident.name = name->lexeme;
    if (match(p, TOK_LBRACKET)) {
        Node *idx = parse_expression(p);
        expect(p, TOK_RBRACKET, "']'");
        Node *ix = node_new(p->arena, ND_INDEX_EXPR, name->loc);
        ix->as.index_expr.array = id;
        ix->as.index_expr.index = idx;
        return ix;
    }
    return id;
}

static Node *parse_inc_dec_no_semi(Parser *p) {
    if (check(p, TOK_PLUSPLUS) || check(p, TOK_MINUSMINUS)) {
        Token *op = advance(p);
        Node *target = parse_lvalue(p);
        Node *n = node_new(p->arena, ND_INC_DEC, op->loc);
        n->as.inc_dec.op = op->type;
        n->as.inc_dec.is_prefix = 1;
        n->as.inc_dec.target = target;
        return n;
    }
    Node *target = parse_lvalue(p);
    if (check(p, TOK_PLUSPLUS) || check(p, TOK_MINUSMINUS)) {
        Token *op = advance(p);
        Node *n = node_new(p->arena, ND_INC_DEC, target ? target->loc : op->loc);
        n->as.inc_dec.op = op->type;
        n->as.inc_dec.is_prefix = 0;
        n->as.inc_dec.target = target;
        return n;
    }
    error_at(p, peek(p), "expected '++' or '--'");
    return NULL;
}

static Node *parse_assign_no_semi(Parser *p) {
    Node *lhs = parse_lvalue(p);
    if (!is_assign_op(peek(p)->type)) {
        error_expect(p, "assignment operator");
        return NULL;
    }
    Token *op = advance(p);
    Node *rhs = parse_expression(p);
    Node *n = node_new(p->arena, ND_ASSIGN, lhs ? lhs->loc : op->loc);
    n->as.assign.op = op->type;
    n->as.assign.lhs = lhs;
    n->as.assign.rhs = rhs;
    return n;
}

/* Global/const initializer: Literal with optional leading '-' on numeric. */
static Node *parse_global_initializer(Parser *p) {
    SourceLoc loc = peek(p)->loc;
    int neg = 0;
    if (match(p, TOK_MINUS)) neg = 1;

    Token *t = peek(p);
    if (t->type == TOK_INT_LITERAL || t->type == TOK_FLOAT_LITERAL ||
        t->type == TOK_CHAR_LITERAL || t->type == TOK_SAHI || t->type == TOK_GHALAT) {
        advance(p);
        Node *lit = make_literal_from_token(p, t);
        if (neg) {
            if (t->type != TOK_INT_LITERAL && t->type != TOK_FLOAT_LITERAL) {
                error_at(p, t, "unary '-' only allowed on numeric global initializers");
            }
            Node *u = node_new(p->arena, ND_UNARY_OP, loc);
            u->as.unary.op = TOK_MINUS;
            u->as.unary.operand = lit;
            return u;
        }
        return lit;
    }
    error_at(p, t, "global initializer must be a literal");
    synchronize(p);
    return NULL;
}

static Node *parse_var_like(Parser *p, int is_global, int is_const, TypeKind tk,
                            Token *name_tok, int consume_semi) {
    Node *n = node_new(p->arena, ND_VAR_DECL, name_tok->loc);
    n->as.var_decl.type_kind = tk;
    n->as.var_decl.name = name_tok->lexeme;
    n->as.var_decl.is_const = is_const;
    n->as.var_decl.is_global = is_global;
    n->as.var_decl.array_len = 0;
    n->as.var_decl.init = NULL;

    if (match(p, TOK_LBRACKET)) {
        if (!check(p, TOK_INT_LITERAL)) {
            error_at(p, peek(p), "array size must be a positive integer literal");
            synchronize(p);
            return n;
        }
        Token *sz = advance(p);
        if (sz->value.int_val <= 0) {
            error_at(p, sz, "array size must be a positive integer literal");
        }
        n->as.var_decl.array_len = sz->value.int_val;
        expect(p, TOK_RBRACKET, "']'");
        if (check(p, TOK_ASSIGN)) {
            error_at(p, peek(p), "array declarations cannot have initializers");
            synchronize(p);
            return n;
        }
    } else if (match(p, TOK_ASSIGN)) {
        if (is_global || is_const) {
            /* Globals (and mustaqil) require a literal initializer (+ optional '-'). */
            n->as.var_decl.init = parse_global_initializer(p);
        } else {
            n->as.var_decl.init = parse_expression(p);
        }
    } else if (is_const) {
        error_at(p, peek(p), "mustaqil declaration requires an initializer");
    }

    if (consume_semi) expect(p, TOK_SEMI, "';'");
    return n;
}

static TypeKind parse_type_spec(Parser *p) {
    Token *t = peek(p);
    if (!is_type_token(t->type)) {
        error_expect(p, "type");
        return TY_ERROR;
    }
    advance(p);
    return type_from_token(t->type);
}

static Node *parse_local_decl(Parser *p, int consume_semi) {
    int is_const = 0;
    SourceLoc loc = peek(p)->loc;
    (void)loc;
    if (match(p, TOK_MUSTAQIL)) is_const = 1;
    TypeKind tk = parse_type_spec(p);
    if (!(check(p, TOK_IDENTIFIER) || check(p, TOK_ASAL))) {
        error_expect(p, "identifier");
        synchronize(p);
        return NULL;
    }
    Token *name = advance(p);
    return parse_var_like(p, 0, is_const, tk, name, consume_semi);
}

static Node *parse_params(Parser *p, NodeVec *params) {
    if (check(p, TOK_RPAREN)) return NULL;
    do {
        TypeKind tk = parse_type_spec(p);
        if (!(check(p, TOK_IDENTIFIER) || check(p, TOK_ASAL))) {
            error_expect(p, "parameter name");
            break;
        }
        Token *name = advance(p);
        Node *par = node_new(p->arena, ND_PARAM, name->loc);
        par->as.param.type_kind = tk;
        par->as.param.name = name->lexeme;
        nv_push(params, par);
    } while (match(p, TOK_COMMA));
    return NULL;
}

static Node *parse_block(Parser *p) {
    Token *lbrace = peek(p);
    if (!expect(p, TOK_LBRACE, "'{'")) {
        synchronize(p);
        return NULL;
    }
    NodeVec stmts;
    nv_init(&stmts, p->arena);
    while (!check(p, TOK_RBRACE) && !check(p, TOK_EOF)) {
        Node *s = parse_statement(p);
        if (s) nv_push(&stmts, s);
        if (diag_error_count(p->diags) >= DIAG_MAX_ERRORS) break;
    }
    expect(p, TOK_RBRACE, "'}'");
    Node *b = node_new(p->arena, ND_BLOCK, lbrace->loc);
    b->as.block.stmts = stmts.items;
    b->as.block.stmt_count = stmts.count;
    return b;
}

static Node *parse_if(Parser *p) {
    Token *kw = advance(p); /* agar */
    expect(p, TOK_LPAREN, "'('");
    Node *cond = parse_expression(p);
    expect(p, TOK_RPAREN, "')'");
    Node *then_b = parse_statement(p);
    Node *else_b = NULL;
    /* Dangling else: magar binds to nearest unmatched agar (greedy). */
    if (match(p, TOK_MAGAR)) {
        else_b = parse_statement(p);
    }
    Node *n = node_new(p->arena, ND_IF_STMT, kw->loc);
    n->as.if_stmt.cond = cond;
    n->as.if_stmt.then_branch = then_b;
    n->as.if_stmt.else_branch = else_b;
    return n;
}

static Node *parse_while(Parser *p) {
    Token *kw = advance(p); /* jabtak */
    expect(p, TOK_LPAREN, "'('");
    Node *cond = parse_expression(p);
    expect(p, TOK_RPAREN, "')'");
    Node *body = parse_statement(p);
    Node *n = node_new(p->arena, ND_WHILE_STMT, kw->loc);
    n->as.while_stmt.cond = cond;
    n->as.while_stmt.body = body;
    return n;
}

static Node *parse_for(Parser *p) {
    Token *kw = advance(p); /* dohrao */
    expect(p, TOK_LPAREN, "'('");

    Node *init = NULL;
    if (!check(p, TOK_SEMI)) {
        if (check(p, TOK_MUSTAQIL) || is_type_token(peek(p)->type)) {
            init = parse_local_decl(p, 0);
        } else if (check(p, TOK_PLUSPLUS) || check(p, TOK_MINUSMINUS)) {
            init = parse_inc_dec_no_semi(p);
        } else {
            /* Could be assign or postfix ++/-- */
            size_t save = p->pos;
            /* Look ahead: IDENT ... ++/--  or IDENT ... assign */
            if (check(p, TOK_IDENTIFIER) || check(p, TOK_ASAL)) {
                size_t i = 1;
                if (peek_at(p, i)->type == TOK_LBRACKET) {
                    /* skip [ expr ] roughly by finding ] */
                    i++;
                    int depth = 1;
                    while (peek_at(p, i)->type != TOK_EOF && depth > 0) {
                        if (peek_at(p, i)->type == TOK_LBRACKET) depth++;
                        else if (peek_at(p, i)->type == TOK_RBRACKET) depth--;
                        i++;
                    }
                }
                TokenType after = peek_at(p, i)->type;
                if (after == TOK_PLUSPLUS || after == TOK_MINUSMINUS) {
                    init = parse_inc_dec_no_semi(p);
                } else if (is_assign_op(after)) {
                    init = parse_assign_no_semi(p);
                } else {
                    p->pos = save;
                    error_at(p, peek(p), "invalid dohrao init");
                    synchronize(p);
                }
            } else {
                error_at(p, peek(p), "invalid dohrao init");
                synchronize(p);
            }
        }
    }
    expect(p, TOK_SEMI, "';'");

    Node *cond = NULL;
    if (!check(p, TOK_SEMI)) {
        cond = parse_expression(p);
    }
    expect(p, TOK_SEMI, "';'");

    Node *update = NULL;
    if (!check(p, TOK_RPAREN)) {
        if (check(p, TOK_PLUSPLUS) || check(p, TOK_MINUSMINUS)) {
            update = parse_inc_dec_no_semi(p);
        } else if (check(p, TOK_IDENTIFIER) || check(p, TOK_ASAL)) {
            size_t i = 1;
            if (peek_at(p, i)->type == TOK_LBRACKET) {
                i++;
                int depth = 1;
                while (peek_at(p, i)->type != TOK_EOF && depth > 0) {
                    if (peek_at(p, i)->type == TOK_LBRACKET) depth++;
                    else if (peek_at(p, i)->type == TOK_RBRACKET) depth--;
                    i++;
                }
            }
            TokenType after = peek_at(p, i)->type;
            if (after == TOK_PLUSPLUS || after == TOK_MINUSMINUS) {
                update = parse_inc_dec_no_semi(p);
            } else if (is_assign_op(after)) {
                update = parse_assign_no_semi(p);
            } else {
                error_at(p, peek(p), "invalid dohrao update");
                synchronize(p);
            }
        } else {
            error_at(p, peek(p), "invalid dohrao update");
            synchronize(p);
        }
    }
    expect(p, TOK_RPAREN, "')'");
    Node *body = parse_statement(p);

    Node *n = node_new(p->arena, ND_FOR_STMT, kw->loc);
    n->as.for_stmt.init = init;
    n->as.for_stmt.cond = cond;
    n->as.for_stmt.update = update;
    n->as.for_stmt.body = body;
    return n;
}

static Node *parse_do_while(Parser *p) {
    Token *kw = advance(p); /* karo */
    Node *body = parse_statement(p);
    expect(p, TOK_JABTAK, "'jabtak'");
    expect(p, TOK_LPAREN, "'('");
    Node *cond = parse_expression(p);
    expect(p, TOK_RPAREN, "')'");
    expect(p, TOK_SEMI, "';' after karo-jabtak");
    Node *n = node_new(p->arena, ND_DO_WHILE_STMT, kw->loc);
    n->as.do_while_stmt.body = body;
    n->as.do_while_stmt.cond = cond;
    return n;
}

static Node *parse_return(Parser *p) {
    Token *kw = advance(p);
    Node *expr = NULL;
    if (!check(p, TOK_SEMI)) {
        expr = parse_expression(p);
    }
    expect(p, TOK_SEMI, "';'");
    Node *n = node_new(p->arena, ND_RETURN_STMT, kw->loc);
    n->as.return_stmt.expr = expr;
    return n;
}

static Node *parse_likho(Parser *p) {
    Token *kw = advance(p);
    expect(p, TOK_LPAREN, "'('");
    NodeVec args;
    nv_init(&args, p->arena);
    if (check(p, TOK_RPAREN)) {
        error_at(p, peek(p), "likho requires at least one argument");
    } else {
        parse_arg_list_into(p, &args);
    }
    expect(p, TOK_RPAREN, "')'");
    expect(p, TOK_SEMI, "';'");
    Node *n = node_new(p->arena, ND_PRINT_STMT, kw->loc);
    n->as.print_stmt.args = args.items;
    n->as.print_stmt.arg_count = args.count;
    return n;
}

static Node *parse_parho(Parser *p) {
    Token *kw = advance(p);
    expect(p, TOK_LPAREN, "'('");
    Node *target = parse_lvalue(p);
    expect(p, TOK_RPAREN, "')'");
    expect(p, TOK_SEMI, "';'");
    Node *n = node_new(p->arena, ND_READ_STMT, kw->loc);
    n->as.read_stmt.target = target;
    return n;
}

static Node *parse_statement(Parser *p) {
    Token *t = peek(p);

    if (t->type == TOK_LBRACE) return parse_block(p);
    if (t->type == TOK_AGAR) return parse_if(p);
    if (t->type == TOK_JABTAK) return parse_while(p);
    if (t->type == TOK_DOHRAO) return parse_for(p);
    if (t->type == TOK_KARO) return parse_do_while(p);
    if (t->type == TOK_WAPAS) return parse_return(p);
    if (t->type == TOK_LIKHO) return parse_likho(p);
    if (t->type == TOK_PARHO) return parse_parho(p);

    if (t->type == TOK_ROKO) {
        advance(p);
        expect(p, TOK_SEMI, "';'");
        return node_new(p->arena, ND_BREAK_STMT, t->loc);
    }
    if (t->type == TOK_JARI) {
        advance(p);
        expect(p, TOK_SEMI, "';'");
        return node_new(p->arena, ND_CONTINUE_STMT, t->loc);
    }

    if (t->type == TOK_MUSTAQIL || is_type_token(t->type)) {
        return parse_local_decl(p, 1);
    }

    if (t->type == TOK_PLUSPLUS || t->type == TOK_MINUSMINUS) {
        Node *n = parse_inc_dec_no_semi(p);
        expect(p, TOK_SEMI, "';'");
        return n;
    }

    if (t->type == TOK_IDENTIFIER || t->type == TOK_ASAL) {
        /* Disambiguate: call / assign / postfix ++/-- */
        size_t i = 1;
        if (peek_at(p, i)->type == TOK_LBRACKET) {
            i++;
            int depth = 1;
            while (peek_at(p, i)->type != TOK_EOF && depth > 0) {
                TokenType tt = peek_at(p, i)->type;
                if (tt == TOK_LBRACKET) depth++;
                else if (tt == TOK_RBRACKET) depth--;
                i++;
            }
        }
        TokenType after = peek_at(p, i)->type;

        if (after == TOK_LPAREN && peek_at(p, 1)->type == TOK_LPAREN) {
            /* call statement: IDENT ( ... ) ; */
            Token *name = advance(p);
            expect(p, TOK_LPAREN, "'('");
            NodeVec args;
            nv_init(&args, p->arena);
            if (!check(p, TOK_RPAREN)) parse_arg_list_into(p, &args);
            expect(p, TOK_RPAREN, "')'");
            expect(p, TOK_SEMI, "';'");
            Node *call = node_new(p->arena, ND_CALL, name->loc);
            call->as.call.name = name->lexeme;
            call->as.call.args = args.items;
            call->as.call.arg_count = args.count;
            Node *es = node_new(p->arena, ND_EXPR_STMT, name->loc);
            es->as.expr_stmt.expr = call;
            return es;
        }

        if (after == TOK_PLUSPLUS || after == TOK_MINUSMINUS) {
            Node *n = parse_inc_dec_no_semi(p);
            expect(p, TOK_SEMI, "';'");
            return n;
        }

        if (is_assign_op(after)) {
            Node *n = parse_assign_no_semi(p);
            expect(p, TOK_SEMI, "';'");
            return n;
        }

        error_at(p, t, "expected assignment, call, or '++'/'--' statement");
        synchronize(p);
        return NULL;
    }

    error_at(p, t, "unexpected token in statement");
    synchronize(p);
    return NULL;
}

static Node *parse_function(Parser *p, TypeKind ret, Token *name_tok) {
    expect(p, TOK_LPAREN, "'('");
    NodeVec params;
    nv_init(&params, p->arena);
    parse_params(p, &params);
    expect(p, TOK_RPAREN, "')'");
    Node *body = parse_block(p);
    if (!body) {
        error_at(p, peek(p), "missing function body");
    }
    Node *fn = node_new(p->arena, ND_FUNC_DECL, name_tok->loc);
    fn->as.func_decl.ret_kind = ret;
    fn->as.func_decl.name = name_tok->lexeme;
    fn->as.func_decl.params = params.items;
    fn->as.func_decl.param_count = params.count;
    fn->as.func_decl.body = body;
    fn->as.func_decl.is_asal = (name_tok->type == TOK_ASAL) ||
                               (name_tok->lexeme && strcmp(name_tok->lexeme, "asal") == 0);
    return fn;
}

static Node *parse_global_decl(Parser *p) {
    int is_const = 0;
    if (match(p, TOK_MUSTAQIL)) is_const = 1;

    TypeKind tk = parse_type_spec(p);
    if (!(check(p, TOK_IDENTIFIER) || check(p, TOK_ASAL))) {
        error_expect(p, "identifier");
        synchronize(p);
        return NULL;
    }
    Token *name = advance(p);

    /* 3-token style: type name ( => function */
    if (check(p, TOK_LPAREN)) {
        if (is_const) {
            error_at(p, name, "mustaqil cannot be applied to a function");
        }
        return parse_function(p, tk, name);
    }

    return parse_var_like(p, 1, is_const, tk, name, 1);
}

static Node *parse_program(Parser *p) {
    SourceLoc loc = peek(p)->loc;
    NodeVec decls;
    nv_init(&decls, p->arena);

    while (!check(p, TOK_EOF)) {
        if (diag_error_count(p->diags) >= DIAG_MAX_ERRORS) break;
        Node *d = parse_global_decl(p);
        if (d) nv_push(&decls, d);
        else if (peek(p)->type != TOK_EOF) {
            /* parse_global_decl already synchronized on error */
            if (p->panic_mode) synchronize(p);
        }
    }

    Node *prog = node_new(p->arena, ND_PROGRAM, loc);
    prog->as.program.decls = decls.items;
    prog->as.program.decl_count = decls.count;
    return prog;
}

Node *parser_parse(const TokenList *tokens, Arena *arena, DiagList *diags) {
    Parser p;
    p.tokens = tokens;
    p.pos = 0;
    p.arena = arena;
    p.diags = diags;
    p.panic_mode = 0;

    if (!tokens || tokens->count == 0) {
        SourceLoc loc = {NULL, 1, 1};
        diag_add(diags, DIAG_ERROR, loc, "no tokens to parse");
        return NULL;
    }

    Node *prog = parse_program(&p);
    if (diag_error_count(diags) > 0) return prog; /* caller skips writing AST */
    return prog;
}
