#ifndef CITU_IR_H
#define CITU_IR_H

#include "common.h"

/* ---- Three-address code opcodes ---- */
typedef enum TacOp {
    TAC_ASSIGN,       /* r = a */
    TAC_ADD,          /* r = a + b */
    TAC_SUB,          /* r = a - b */
    TAC_MUL,          /* r = a * b */
    TAC_DIV,          /* r = a / b */
    TAC_MOD,          /* r = a % b */
    TAC_NEG,          /* r = -a */
    TAC_NOT,          /* r = !a */
    TAC_ITOF,         /* r = itof a */
    TAC_EQ,           /* r = a == b */
    TAC_NE,           /* r = a != b */
    TAC_LT,           /* r = a <  b */
    TAC_LE,           /* r = a <= b */
    TAC_GT,           /* r = a >  b */
    TAC_GE,           /* r = a >= b */
    TAC_LABEL,        /* Ln: */
    TAC_GOTO,         /* goto Ln */
    TAC_IF_FALSE,     /* ifFalse a goto Ln */
    TAC_IF_TRUE,      /* if a goto Ln */
    TAC_PARAM,        /* param a */
    TAC_CALL,         /* r = call f, n   or   call f, n */
    TAC_RET,          /* ret   or   ret a */
    TAC_FUNC,         /* func name, nparams */
    TAC_ENDFUNC,      /* endfunc */
    TAC_ALOAD,        /* r = a[i] */
    TAC_ASTORE,       /* a[i] = t */
    TAC_PRINT_INT,
    TAC_PRINT_FLOAT,
    TAC_PRINT_CHAR,
    TAC_PRINT_STR,
    TAC_READ_INT,
    TAC_READ_FLOAT,
    TAC_READ_CHAR
} TacOp;

typedef enum TacOperandKind {
    TOP_NONE,
    TOP_TEMP,         /* t1..tn */
    TOP_VAR,          /* variable name */
    TOP_INT_CONST,
    TOP_FLOAT_CONST,
    TOP_LABEL,        /* L1..Ln */
    TOP_STRING_LABEL, /* str1..strn */
    TOP_NAME          /* function name for call/func */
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

typedef struct TacFunction {
    char *name;
    int nparams;
    TacInstr *instrs;
    int instr_count;
    int instr_capacity;
    int temp_count;
    int label_count;
} TacFunction;

typedef struct TacProgram {
    TacFunction *funcs;
    int func_count;
    int func_capacity;
    int string_count;   /* str1..strn pool size */
} TacProgram;

/* Simple basic block for the optimizer (indices into TacFunction.instrs) */
typedef struct BasicBlock {
    int id;
    int first_idx;
    int last_idx;
    int succ[2];        /* up to 2 successors; -1 if unused */
    int succ_count;
} BasicBlock;

void tac_program_init(TacProgram *p);
void tac_program_free(TacProgram *p);

/* Optimizer pass function pointer */
typedef int (*OptPassFn)(TacFunction *fn);

typedef struct OptPass {
    const char *name;
    OptPassFn run;
} OptPass;

/* Declared passes (implemented in later phases) */
int opt_constant_folding(TacFunction *fn);
int opt_copy_propagation(TacFunction *fn);
int opt_dead_code_elimination(TacFunction *fn);

#endif /* CITU_IR_H */
