#ifndef CITU_AST_H
#define CITU_AST_H

#include "common.h"
#include "token.h"
#include "types.h"

typedef struct Symbol Symbol; /* from symtab.h — filled in Phase 3 */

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
    Type *type;     /* filled in Phase 3; NULL until then */
    Symbol *sym;    /* filled in Phase 3 for decls / idents / calls; NULL until then */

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
