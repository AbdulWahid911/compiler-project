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
