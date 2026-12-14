#include "opt1.h"

#include <string.h>

static int is_int_const(TacOperand o) {
    return o.kind == TOP_INT_CONST;
}

static int is_float_const(TacOperand o) {
    return o.kind == TOP_FLOAT_CONST;
}

static void remove_at(TacFunction *fn, int i) {
    int n = fn->instr_count - i - 1;
    if (n > 0)
        memmove(&fn->instrs[i], &fn->instrs[i + 1],
                sizeof(TacInstr) * (size_t)n);
    fn->instr_count--;
}

static int temp_reads(TacFunction *fn, int tid) {
    int i, n = 0;
    for (i = 0; i < fn->instr_count; i++) {
        TacInstr *in = &fn->instrs[i];
        if (in->arg1.kind == TOP_TEMP && in->arg1.u.temp_id == tid) n++;
        if (in->arg2.kind == TOP_TEMP && in->arg2.u.temp_id == tid) n++;
        /* astore keeps the value in result */
        if (in->op == TAC_ASTORE &&
            in->result.kind == TOP_TEMP && in->result.u.temp_id == tid)
            n++;
    }
    return n;
}

static int fold_one(TacFunction *fn, int i, OptStats *st) {
    TacInstr *in = &fn->instrs[i];
    int a, b, r;
    unsigned ua, ub;
    double fa, fb, fr;
    int is_fcmp = 0;

    /* itof of int constant */
    if (in->op == TAC_ITOF && is_int_const(in->arg1)) {
        in->op = TAC_ASSIGN;
        in->arg1 = tac_float((double)in->arg1.u.int_val);
        in->arg2 = tac_none();
        st->folded++;
        return 1;
    }

    /* unary not / neg on constant */
    if (in->op == TAC_NOT && is_int_const(in->arg1)) {
        in->op = TAC_ASSIGN;
        in->arg1 = tac_int(in->arg1.u.int_val ? 0 : 1);
        st->folded++;
        return 1;
    }
    if (in->op == TAC_NEG && is_int_const(in->arg1)) {
        ua = (unsigned)in->arg1.u.int_val;
        in->op = TAC_ASSIGN;
        in->arg1 = tac_int((int)(0u - ua));
        st->folded++;
        return 1;
    }
    if (in->op == TAC_FNEG && is_float_const(in->arg1)) {
        in->op = TAC_ASSIGN;
        in->arg1 = tac_float(-in->arg1.u.float_val);
        st->folded++;
        return 1;
    }

    /* binary int ops */
    if ((in->op == TAC_ADD || in->op == TAC_SUB || in->op == TAC_MUL ||
         in->op == TAC_DIV || in->op == TAC_MOD ||
         in->op == TAC_EQ || in->op == TAC_NE ||
         in->op == TAC_LT || in->op == TAC_LE ||
         in->op == TAC_GT || in->op == TAC_GE) &&
        is_int_const(in->arg1) && is_int_const(in->arg2)) {
        a = in->arg1.u.int_val;
        b = in->arg2.u.int_val;
        ua = (unsigned)a;
        ub = (unsigned)b;
        if ((in->op == TAC_DIV || in->op == TAC_MOD) && b == 0)
            return 0;
        switch (in->op) {
        case TAC_ADD: r = (int)(ua + ub); break;
        case TAC_SUB: r = (int)(ua - ub); break;
        case TAC_MUL: r = (int)(ua * ub); break;
        case TAC_DIV: r = a / b; break;
        case TAC_MOD: r = a % b; break;
        case TAC_EQ:  r = (a == b); break;
        case TAC_NE:  r = (a != b); break;
        case TAC_LT:  r = (a < b); break;
        case TAC_LE:  r = (a <= b); break;
        case TAC_GT:  r = (a > b); break;
        case TAC_GE:  r = (a >= b); break;
        default: return 0;
        }
        in->op = TAC_ASSIGN;
        in->arg1 = tac_int(r);
        in->arg2 = tac_none();
        st->folded++;
        return 1;
    }

    /* binary float ops / float compares */
    if ((in->op == TAC_FADD || in->op == TAC_FSUB || in->op == TAC_FMUL ||
         in->op == TAC_FDIV ||
         in->op == TAC_FEQ || in->op == TAC_FNE ||
         in->op == TAC_FLT || in->op == TAC_FLE ||
         in->op == TAC_FGT || in->op == TAC_FGE) &&
        is_float_const(in->arg1) && is_float_const(in->arg2)) {
        fa = in->arg1.u.float_val;
        fb = in->arg2.u.float_val;
        switch (in->op) {
        case TAC_FADD: fr = fa + fb; break;
        case TAC_FSUB: fr = fa - fb; break;
        case TAC_FMUL: fr = fa * fb; break;
        case TAC_FDIV: fr = fa / fb; break;
        case TAC_FEQ:  r = (fa == fb); is_fcmp = 1; break;
        case TAC_FNE:  r = (fa != fb); is_fcmp = 1; break;
        case TAC_FLT:  r = (fa < fb); is_fcmp = 1; break;
        case TAC_FLE:  r = (fa <= fb); is_fcmp = 1; break;
        case TAC_FGT:  r = (fa > fb); is_fcmp = 1; break;
        case TAC_FGE:  r = (fa >= fb); is_fcmp = 1; break;
        default: return 0;
        }
        in->op = TAC_ASSIGN;
        in->arg1 = is_fcmp ? tac_int(r) : tac_float(fr);
        in->arg2 = tac_none();
        st->folded++;
        return 1;
    }

    return 0;
}

/* t = C  followed by an instr that uses t once -> plug C in, drop the assign.
   Needed so linearized expression trees still fold (e.g. 2*3+4 -> 10). */
static int fold_temp_const(TacFunction *fn, int i, OptStats *st) {
    TacInstr *a, *b;
    int tid;
    int c_int = 0;
    double c_float = 0.0;
    int is_float = 0;

    if (i + 1 >= fn->instr_count) return 0;
    a = &fn->instrs[i];
    b = &fn->instrs[i + 1];

    if (a->op != TAC_ASSIGN) return 0;
    if (a->result.kind != TOP_TEMP) return 0;
    if (is_int_const(a->arg1)) {
        c_int = a->arg1.u.int_val;
        is_float = 0;
    } else if (is_float_const(a->arg1)) {
        c_float = a->arg1.u.float_val;
        is_float = 1;
    } else {
        return 0;
    }

    tid = a->result.u.temp_id;
    if (temp_reads(fn, tid) != 1) return 0;

    /* replace the single use in the next instruction only */
    if (b->arg1.kind == TOP_TEMP && b->arg1.u.temp_id == tid) {
        b->arg1 = is_float ? tac_float(c_float) : tac_int(c_int);
    } else if (b->arg2.kind == TOP_TEMP && b->arg2.u.temp_id == tid) {
        b->arg2 = is_float ? tac_float(c_float) : tac_int(c_int);
    } else if (b->op == TAC_ASTORE &&
               b->result.kind == TOP_TEMP && b->result.u.temp_id == tid) {
        b->result = is_float ? tac_float(c_float) : tac_int(c_int);
    } else {
        return 0;
    }

    remove_at(fn, i);
    st->folded++;
    return 1;
}

static int algebra_one(TacFunction *fn, int i, OptStats *st) {
    TacInstr *in = &fn->instrs[i];
    TacOperand x;

    /* only integer arithmetic */
    if (in->op == TAC_ADD) {
        if (is_int_const(in->arg2) && in->arg2.u.int_val == 0) {
            x = in->arg1;
        } else if (is_int_const(in->arg1) && in->arg1.u.int_val == 0) {
            x = in->arg2;
        } else {
            return 0;
        }
    } else if (in->op == TAC_SUB) {
        if (is_int_const(in->arg2) && in->arg2.u.int_val == 0)
            x = in->arg1;
        else
            return 0;
    } else if (in->op == TAC_MUL) {
        if (is_int_const(in->arg2) && in->arg2.u.int_val == 1) {
            x = in->arg1;
        } else if (is_int_const(in->arg1) && in->arg1.u.int_val == 1) {
            x = in->arg2;
        } else if (is_int_const(in->arg2) && in->arg2.u.int_val == 0) {
            in->op = TAC_ASSIGN;
            in->arg1 = tac_int(0);
            in->arg2 = tac_none();
            st->algebra++;
            return 1;
        } else if (is_int_const(in->arg1) && in->arg1.u.int_val == 0) {
            in->op = TAC_ASSIGN;
            in->arg1 = tac_int(0);
            in->arg2 = tac_none();
            st->algebra++;
            return 1;
        } else {
            return 0;
        }
    } else if (in->op == TAC_DIV) {
        if (is_int_const(in->arg2) && in->arg2.u.int_val == 1)
            x = in->arg1;
        else
            return 0;
    } else {
        return 0;
    }

    in->op = TAC_ASSIGN;
    in->arg1 = x;
    in->arg2 = tac_none();
    st->algebra++;
    return 1;
}

static int defines_temp(TacInstr *in, int *tid_out) {
    if (in->result.kind != TOP_TEMP) return 0;
    /* only the ops listed in the opt1 merge rule */
    if (in->op == TAC_ASSIGN ||
        in->op == TAC_ADD || in->op == TAC_SUB || in->op == TAC_MUL ||
        in->op == TAC_DIV || in->op == TAC_MOD ||
        in->op == TAC_FADD || in->op == TAC_FSUB || in->op == TAC_FMUL ||
        in->op == TAC_FDIV ||
        in->op == TAC_NEG || in->op == TAC_FNEG || in->op == TAC_NOT ||
        in->op == TAC_ITOF ||
        in->op == TAC_EQ || in->op == TAC_NE || in->op == TAC_LT ||
        in->op == TAC_LE || in->op == TAC_GT || in->op == TAC_GE ||
        in->op == TAC_FEQ || in->op == TAC_FNE || in->op == TAC_FLT ||
        in->op == TAC_FLE || in->op == TAC_FGT || in->op == TAC_FGE ||
        in->op == TAC_ALOAD || in->op == TAC_CALL) {
        *tid_out = in->result.u.temp_id;
        return 1;
    }
    return 0;
}

static int merge_one(TacFunction *fn, int i, OptStats *st) {
    TacInstr *a, *b;
    int tid;

    if (i + 1 >= fn->instr_count) return 0;
    a = &fn->instrs[i];
    b = &fn->instrs[i + 1];

    if (!defines_temp(a, &tid)) return 0;
    if (b->op != TAC_ASSIGN) return 0;
    if (b->arg1.kind != TOP_TEMP || b->arg1.u.temp_id != tid) return 0;
    if (b->result.kind != TOP_VAR) return 0;
    if (temp_reads(fn, tid) != 1) return 0;

    /* t = ...  ;  x = t  =>  x = ... */
    a->result = b->result;
    remove_at(fn, i + 1);
    st->merged++;
    return 1;
}

static int label_id_of(TacOperand o) {
    if (o.kind == TOP_LABEL) return o.u.label_id;
    return -1;
}

int opt1_jump_cleanup(TacFunction *fn, OptStats *st) {
    int i, changed = 0;

    /* goto / if / ifFalse immediately followed by that label */
    for (i = 0; i + 1 < fn->instr_count; ) {
        TacInstr *a = &fn->instrs[i];
        TacInstr *b = &fn->instrs[i + 1];
        int lab;

        if (b->op == TAC_LABEL) {
            lab = label_id_of(b->result);
            if (a->op == TAC_GOTO && label_id_of(a->result) == lab) {
                remove_at(fn, i);
                st->jumps_removed++;
                changed = 1;
                continue;
            }
            if ((a->op == TAC_IF_FALSE || a->op == TAC_IF_TRUE) &&
                label_id_of(a->result) == lab) {
                remove_at(fn, i);
                st->jumps_removed++;
                changed = 1;
                continue;
            }
        }
        i++;
    }

    /* constant conditions on if / ifFalse */
    for (i = 0; i < fn->instr_count; ) {
        TacInstr *a = &fn->instrs[i];
        if (a->op == TAC_IF_FALSE && is_int_const(a->arg1)) {
            if (a->arg1.u.int_val != 0) {
                remove_at(fn, i);
                st->jumps_removed++;
                changed = 1;
                continue;
            } else {
                a->op = TAC_GOTO;
                a->arg1 = tac_none();
                /* result already holds the label */
                st->jumps_removed++;
                changed = 1;
                i++;
                continue;
            }
        }
        if (a->op == TAC_IF_TRUE && is_int_const(a->arg1)) {
            if (a->arg1.u.int_val == 0) {
                remove_at(fn, i);
                st->jumps_removed++;
                changed = 1;
                continue;
            } else {
                a->op = TAC_GOTO;
                a->arg1 = tac_none();
                st->jumps_removed++;
                changed = 1;
                i++;
                continue;
            }
        }
        i++;
    }

    /* unreachable after goto / ret until next label */
    for (i = 0; i < fn->instr_count; i++) {
        TacInstr *a = &fn->instrs[i];
        if (a->op == TAC_GOTO || a->op == TAC_RET) {
            while (i + 1 < fn->instr_count &&
                   fn->instrs[i + 1].op != TAC_LABEL) {
                remove_at(fn, i + 1);
                st->unreachable++;
                changed = 1;
            }
        }
    }

    /* unused labels last */
    for (i = 0; i < fn->instr_count; ) {
        if (fn->instrs[i].op == TAC_LABEL) {
            int lab = label_id_of(fn->instrs[i].result);
            int used = 0;
            int j;
            for (j = 0; j < fn->instr_count; j++) {
                TacInstr *in = &fn->instrs[j];
                if (in->op == TAC_GOTO || in->op == TAC_IF_FALSE ||
                    in->op == TAC_IF_TRUE) {
                    if (label_id_of(in->result) == lab) {
                        used = 1;
                        break;
                    }
                }
            }
            if (!used) {
                remove_at(fn, i);
                st->labels_removed++;
                changed = 1;
                continue;
            }
        }
        i++;
    }

    return changed;
}

static void optimize_function(TacFunction *fn, OptStats *st) {
    int round, changed;

    for (round = 0; round < 10; round++) {
        int i;
        changed = 0;

        for (i = 0; i < fn->instr_count; i++)
            if (fold_one(fn, i, st)) changed = 1;

        for (i = 0; i < fn->instr_count; ) {
            if (fold_temp_const(fn, i, st))
                changed = 1;
            else
                i++;
        }

        for (i = 0; i < fn->instr_count; i++)
            if (algebra_one(fn, i, st)) changed = 1;

        for (i = 0; i < fn->instr_count; ) {
            if (merge_one(fn, i, st)) {
                changed = 1;
                /* stay at i: new pair may form */
            } else {
                i++;
            }
        }

        if (opt1_jump_cleanup(fn, st)) changed = 1;

        if (!changed) break;
    }
}

int opt1_fold_and_algebra(TacFunction *fn, OptStats *st) {
    int i, changed = 0;
    OptStats local;
    if (!st) {
        memset(&local, 0, sizeof(local));
        st = &local;
    }
    for (i = 0; i < fn->instr_count; i++)
        if (fold_one(fn, i, st)) changed = 1;
    for (i = 0; i < fn->instr_count; ) {
        if (fold_temp_const(fn, i, st))
            changed = 1;
        else
            i++;
    }
    for (i = 0; i < fn->instr_count; i++)
        if (algebra_one(fn, i, st)) changed = 1;
    return changed;
}

void opt1_run(TacProgram *prog, OptStats *stats) {
    int i;
    OptStats local;
    if (!stats) stats = &local;
    memset(stats, 0, sizeof(*stats));
    if (!prog) return;
    for (i = 0; i < prog->func_count; i++)
        optimize_function(&prog->funcs[i], stats);
}
