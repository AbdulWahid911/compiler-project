#include "ast_print.h"

#include "token.h"
#include "types.h"

#include <stdio.h>

static int g_typed = 0;

static const char *type_name(TypeKind k) {
    switch (k) {
    case TY_INT: return "adad";
    case TY_FLOAT: return "ashariya";
    case TY_CHAR: return "harf";
    case TY_BOOL: return "mantiqi";
    case TY_VOID: return "khali";
    default: return "?";
    }
}

static const char *op_text(TokenType t) {
    switch (t) {
    case TOK_PLUS: return "+";
    case TOK_MINUS: return "-";
    case TOK_STAR: return "*";
    case TOK_SLASH: return "/";
    case TOK_PERCENT: return "%";
    case TOK_EQ: return "==";
    case TOK_NE: return "!=";
    case TOK_LT: return "<";
    case TOK_LE: return "<=";
    case TOK_GT: return ">";
    case TOK_GE: return ">=";
    case TOK_AND: return "&&";
    case TOK_OR: return "||";
    case TOK_NOT: return "!";
    case TOK_ASSIGN: return "=";
    case TOK_PLUS_ASSIGN: return "+=";
    case TOK_MINUS_ASSIGN: return "-=";
    case TOK_STAR_ASSIGN: return "*=";
    case TOK_SLASH_ASSIGN: return "/=";
    case TOK_PLUSPLUS: return "++";
    case TOK_MINUSMINUS: return "--";
    default: return "?";
    }
}

static void indent(FILE *f, int depth) {
    int i;
    for (i = 0; i < depth; i++) fputs("  ", f);
}

static void print_type_annot(FILE *f, const Node *n) {
    if (!g_typed) return;
    if (n->kind == ND_LITERAL && n->as.literal.lit_kind == TOK_STRING_LITERAL) {
        fputs(" : str", f);
        return;
    }
    if (n->type) {
        fprintf(f, " : %s", type_to_string(n->type));
    }
}

static void print_lit_value(FILE *f, const Node *n) {
    switch (n->as.literal.lit_kind) {
    case TOK_INT_LITERAL:
        fprintf(f, "Literal int %d", n->as.literal.value.int_val);
        break;
    case TOK_FLOAT_LITERAL:
        fprintf(f, "Literal float %g", n->as.literal.value.float_val);
        break;
    case TOK_CHAR_LITERAL: {
        char c = n->as.literal.value.char_val;
        if (c == '\n') fprintf(f, "Literal char '\\n'");
        else if (c == '\t') fprintf(f, "Literal char '\\t'");
        else if (c == '\0') fprintf(f, "Literal char '\\0'");
        else if (c == '\\') fprintf(f, "Literal char '\\\\'");
        else if (c == '\'') fprintf(f, "Literal char '\\''");
        else fprintf(f, "Literal char '%c'", c);
        break;
    }
    case TOK_STRING_LITERAL:
        fprintf(f, "Literal string");
        break;
    case TOK_SAHI:
        fprintf(f, "Literal sahi");
        break;
    case TOK_GHALAT:
        fprintf(f, "Literal ghalat");
        break;
    default:
        fprintf(f, "Literal");
        break;
    }
}

static void write_node(const Node *n, FILE *f, int depth);

static void write_child(const Node *n, FILE *f, int depth) {
    if (!n) {
        indent(f, depth);
        fputs("(null)\n", f);
        return;
    }
    write_node(n, f, depth);
}

static void write_node(const Node *n, FILE *f, int depth) {
    int i;
    indent(f, depth);

    switch (n->kind) {
    case ND_PROGRAM:
        fputs("Program\n", f);
        for (i = 0; i < n->as.program.decl_count; i++)
            write_child(n->as.program.decls[i], f, depth + 1);
        break;

    case ND_FUNC_DECL:
        fprintf(f, "FuncDecl %s %s", type_name(n->as.func_decl.ret_kind),
                n->as.func_decl.name ? n->as.func_decl.name : "?");
        print_type_annot(f, n);
        fputs("\n", f);
        for (i = 0; i < n->as.func_decl.param_count; i++)
            write_child(n->as.func_decl.params[i], f, depth + 1);
        write_child(n->as.func_decl.body, f, depth + 1);
        break;

    case ND_PARAM:
        fprintf(f, "Param %s %s", type_name(n->as.param.type_kind),
                n->as.param.name ? n->as.param.name : "?");
        print_type_annot(f, n);
        fputs("\n", f);
        break;

    case ND_VAR_DECL:
        if (n->as.var_decl.is_const) {
            fprintf(f, "ConstDecl mustaqil %s %s",
                    type_name(n->as.var_decl.type_kind),
                    n->as.var_decl.name ? n->as.var_decl.name : "?");
        } else if (n->as.var_decl.array_len > 0) {
            fprintf(f, "VarDecl %s %s[%d]",
                    type_name(n->as.var_decl.type_kind),
                    n->as.var_decl.name ? n->as.var_decl.name : "?",
                    n->as.var_decl.array_len);
        } else {
            fprintf(f, "VarDecl %s %s",
                    type_name(n->as.var_decl.type_kind),
                    n->as.var_decl.name ? n->as.var_decl.name : "?");
        }
        print_type_annot(f, n);
        if (n->as.var_decl.init) {
            if (!g_typed && n->as.var_decl.init->kind == ND_LITERAL &&
                n->as.var_decl.init->as.literal.lit_kind == TOK_INT_LITERAL) {
                fprintf(f, " = %d\n", n->as.var_decl.init->as.literal.value.int_val);
            } else if (!g_typed && n->as.var_decl.init->kind == ND_UNARY_OP &&
                       n->as.var_decl.init->as.unary.op == TOK_MINUS &&
                       n->as.var_decl.init->as.unary.operand &&
                       n->as.var_decl.init->as.unary.operand->kind == ND_LITERAL &&
                       n->as.var_decl.init->as.unary.operand->as.literal.lit_kind == TOK_INT_LITERAL) {
                fprintf(f, " = -%d\n",
                        n->as.var_decl.init->as.unary.operand->as.literal.value.int_val);
            } else {
                fputs("\n", f);
                write_child(n->as.var_decl.init, f, depth + 1);
            }
        } else {
            fputs("\n", f);
        }
        break;

    case ND_BLOCK:
        fputs("Block\n", f);
        for (i = 0; i < n->as.block.stmt_count; i++)
            write_child(n->as.block.stmts[i], f, depth + 1);
        break;

    case ND_IF_STMT:
        fputs("IfStmt\n", f);
        write_child(n->as.if_stmt.cond, f, depth + 1);
        write_child(n->as.if_stmt.then_branch, f, depth + 1);
        if (n->as.if_stmt.else_branch)
            write_child(n->as.if_stmt.else_branch, f, depth + 1);
        break;

    case ND_WHILE_STMT:
        fputs("WhileStmt\n", f);
        write_child(n->as.while_stmt.cond, f, depth + 1);
        write_child(n->as.while_stmt.body, f, depth + 1);
        break;

    case ND_FOR_STMT:
        fputs("ForStmt\n", f);
        if (n->as.for_stmt.init) write_child(n->as.for_stmt.init, f, depth + 1);
        if (n->as.for_stmt.cond) write_child(n->as.for_stmt.cond, f, depth + 1);
        if (n->as.for_stmt.update) write_child(n->as.for_stmt.update, f, depth + 1);
        write_child(n->as.for_stmt.body, f, depth + 1);
        break;

    case ND_DO_WHILE_STMT:
        fputs("DoWhileStmt\n", f);
        write_child(n->as.do_while_stmt.body, f, depth + 1);
        write_child(n->as.do_while_stmt.cond, f, depth + 1);
        break;

    case ND_BREAK_STMT:
        fputs("BreakStmt\n", f);
        break;

    case ND_CONTINUE_STMT:
        fputs("ContinueStmt\n", f);
        break;

    case ND_RETURN_STMT:
        fputs("ReturnStmt\n", f);
        if (n->as.return_stmt.expr)
            write_child(n->as.return_stmt.expr, f, depth + 1);
        break;

    case ND_PRINT_STMT:
        fputs("PrintStmt\n", f);
        for (i = 0; i < n->as.print_stmt.arg_count; i++)
            write_child(n->as.print_stmt.args[i], f, depth + 1);
        break;

    case ND_READ_STMT:
        fputs("ReadStmt\n", f);
        write_child(n->as.read_stmt.target, f, depth + 1);
        break;

    case ND_EXPR_STMT:
        fputs("ExprStmt\n", f);
        write_child(n->as.expr_stmt.expr, f, depth + 1);
        break;

    case ND_ASSIGN:
        fprintf(f, "Assign %s\n", op_text(n->as.assign.op));
        write_child(n->as.assign.lhs, f, depth + 1);
        write_child(n->as.assign.rhs, f, depth + 1);
        break;

    case ND_INC_DEC:
        fprintf(f, "IncDec %s%s\n",
                n->as.inc_dec.is_prefix ? "prefix " : "postfix ",
                op_text(n->as.inc_dec.op));
        write_child(n->as.inc_dec.target, f, depth + 1);
        break;

    case ND_BINARY_OP:
        fprintf(f, "BinaryOp %s", op_text(n->as.binary.op));
        print_type_annot(f, n);
        fputs("\n", f);
        write_child(n->as.binary.left, f, depth + 1);
        write_child(n->as.binary.right, f, depth + 1);
        break;

    case ND_UNARY_OP:
        fprintf(f, "UnaryOp %s", op_text(n->as.unary.op));
        print_type_annot(f, n);
        fputs("\n", f);
        write_child(n->as.unary.operand, f, depth + 1);
        break;

    case ND_CALL:
        fprintf(f, "Call %s", n->as.call.name ? n->as.call.name : "?");
        print_type_annot(f, n);
        fputs("\n", f);
        for (i = 0; i < n->as.call.arg_count; i++)
            write_child(n->as.call.args[i], f, depth + 1);
        break;

    case ND_IDENTIFIER:
        fprintf(f, "Identifier %s", n->as.ident.name ? n->as.ident.name : "?");
        print_type_annot(f, n);
        fputs("\n", f);
        break;

    case ND_INDEX_EXPR:
        fputs("IndexExpr", f);
        print_type_annot(f, n);
        fputs("\n", f);
        write_child(n->as.index_expr.array, f, depth + 1);
        write_child(n->as.index_expr.index, f, depth + 1);
        break;

    case ND_LITERAL:
        print_lit_value(f, n);
        print_type_annot(f, n);
        fputs("\n", f);
        break;

    default:
        fputs("UnknownNode\n", f);
        break;
    }
}

void ast_write_text(const Node *root, FILE *f) {
    g_typed = 0;
    if (!root) { fputs("(null)\n", f); return; }
    write_node(root, f, 0);
}

void ast_write_typed_text(const Node *root, FILE *f) {
    g_typed = 1;
    if (!root) { fputs("(null)\n", f); return; }
    write_node(root, f, 0);
    g_typed = 0;
}
