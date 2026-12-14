#include "ir.h"

#include <stdlib.h>
#include <string.h>

void tac_program_init(TacProgram *p) {
    memset(p, 0, sizeof(*p));
    p->next_temp = 1;
    p->next_label = 1;
}

void tac_program_free(TacProgram *p) {
    int i;
    for (i = 0; i < p->func_count; i++) {
        free(p->funcs[i].instrs);
        free(p->funcs[i].locals);
        free(p->funcs[i].param_names);
        free(p->funcs[i].param_kinds);
    }
    free(p->funcs);
    free(p->globals);
    free(p->strings);
    memset(p, 0, sizeof(*p));
}

TacOperand tac_none(void) {
    TacOperand o;
    memset(&o, 0, sizeof(o));
    o.kind = TOP_NONE;
    return o;
}

TacOperand tac_temp(int id) {
    TacOperand o = tac_none();
    o.kind = TOP_TEMP;
    o.u.temp_id = id;
    return o;
}

TacOperand tac_var(char *name) {
    TacOperand o = tac_none();
    o.kind = TOP_VAR;
    o.u.name = name;
    return o;
}

TacOperand tac_int(int v) {
    TacOperand o = tac_none();
    o.kind = TOP_INT_CONST;
    o.u.int_val = v;
    return o;
}

TacOperand tac_float(double v) {
    TacOperand o = tac_none();
    o.kind = TOP_FLOAT_CONST;
    o.u.float_val = v;
    return o;
}

TacOperand tac_label(int id) {
    TacOperand o = tac_none();
    o.kind = TOP_LABEL;
    o.u.label_id = id;
    return o;
}

TacOperand tac_str(int id) {
    TacOperand o = tac_none();
    o.kind = TOP_STRING_LABEL;
    o.u.string_id = id;
    return o;
}

TacOperand tac_name(char *name) {
    TacOperand o = tac_none();
    o.kind = TOP_NAME;
    o.u.name = name;
    return o;
}

void tac_emit(TacFunction *fn, TacOp op, TacOperand a1, TacOperand a2, TacOperand res) {
    TacInstr ins;
    if (fn->instr_count >= fn->instr_capacity) {
        int nc = fn->instr_capacity ? fn->instr_capacity * 2 : 32;
        fn->instrs = (TacInstr *)realloc(fn->instrs, sizeof(TacInstr) * (size_t)nc);
        fn->instr_capacity = nc;
    }
    ins.op = op;
    ins.arg1 = a1;
    ins.arg2 = a2;
    ins.result = res;
    fn->instrs[fn->instr_count++] = ins;
}

int tac_new_temp(TacProgram *p) {
    return p->next_temp++;
}

int tac_new_label(TacProgram *p) {
    return p->next_label++;
}

/* Stubs for later phases */
int opt_constant_folding(TacFunction *fn) { (void)fn; return 0; }
int opt_copy_propagation(TacFunction *fn) { (void)fn; return 0; }
int opt_dead_code_elimination(TacFunction *fn) { (void)fn; return 0; }
