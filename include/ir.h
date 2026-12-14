#ifndef CITU_IR_H
#define CITU_IR_H

#include "common.h"
#include "types.h"

typedef enum TacOp {
    TAC_ASSIGN,
    TAC_ADD, TAC_SUB, TAC_MUL, TAC_DIV, TAC_MOD,
    TAC_FADD, TAC_FSUB, TAC_FMUL, TAC_FDIV,
    TAC_NEG, TAC_FNEG, TAC_NOT, TAC_ITOF,
    TAC_EQ, TAC_NE, TAC_LT, TAC_LE, TAC_GT, TAC_GE,
    TAC_FEQ, TAC_FNE, TAC_FLT, TAC_FLE, TAC_FGT, TAC_FGE,
    TAC_LABEL, TAC_GOTO, TAC_IF_FALSE, TAC_IF_TRUE,
    TAC_PARAM, TAC_CALL, TAC_RET,
    TAC_ALOAD, TAC_ASTORE,
    TAC_PRINT_INT, TAC_PRINT_FLOAT, TAC_PRINT_CHAR, TAC_PRINT_STR,
    TAC_READ_INT, TAC_READ_FLOAT, TAC_READ_CHAR
} TacOp;

typedef enum TacOperandKind {
    TOP_NONE,
    TOP_TEMP,
    TOP_VAR,
    TOP_INT_CONST,
    TOP_FLOAT_CONST,
    TOP_LABEL,
    TOP_STRING_LABEL,
    TOP_NAME
} TacOperandKind;

typedef struct TacOperand {
    TacOperandKind kind;
    union {
        int    temp_id;
        char  *name;
        int    int_val;
        double float_val;
        int    label_id;
        int    string_id;
    } u;
} TacOperand;

typedef struct TacInstr {
    TacOp op;
    TacOperand arg1;
    TacOperand arg2;
    TacOperand result;
} TacInstr;

typedef struct TacLocal {
    char *name;
    TypeKind type_kind;
    int array_len;   /* 0 = scalar */
} TacLocal;

typedef struct TacFunction {
    char *name;
    TypeKind ret_kind;
    int nparams;
    char **param_names;
    TypeKind *param_kinds;
    TacLocal *locals;
    int local_count;
    int local_capacity;
    TacInstr *instrs;
    int instr_count;
    int instr_capacity;
} TacFunction;

typedef struct TacGlobal {
    char *name;
    TypeKind type_kind;
    int array_len;
    int is_const;
    int has_init;
    int int_init;
    double float_init;
} TacGlobal;

typedef struct TacString {
    int id;
    char *text;
} TacString;

typedef struct TacProgram {
    TacGlobal *globals;
    int global_count;
    int global_capacity;
    TacString *strings;
    int string_count;
    int string_capacity;
    TacFunction *funcs;
    int func_count;
    int func_capacity;
    int next_temp;
    int next_label;
} TacProgram;

#define BB_MAX_PRED 64

typedef struct BasicBlock {
    int id;
    int first_idx;
    int last_idx;
    int succ[2];
    int succ_count;
    int pred[BB_MAX_PRED];
    int pred_count;
} BasicBlock;

void tac_program_init(TacProgram *p);
void tac_program_free(TacProgram *p);

TacOperand tac_none(void);
TacOperand tac_temp(int id);
TacOperand tac_var(char *name);
TacOperand tac_int(int v);
TacOperand tac_float(double v);
TacOperand tac_label(int id);
TacOperand tac_str(int id);
TacOperand tac_name(char *name);

void tac_emit(TacFunction *fn, TacOp op, TacOperand a1, TacOperand a2, TacOperand res);
int  tac_new_temp(TacProgram *p);
int  tac_new_label(TacProgram *p);

typedef int (*OptPassFn)(TacFunction *fn);
typedef struct OptPass {
    const char *name;
    OptPassFn run;
} OptPass;

int opt_constant_folding(TacFunction *fn);
int opt_copy_propagation(TacFunction *fn);
int opt_dead_code_elimination(TacFunction *fn);

#endif /* CITU_IR_H */
