#include "backend_x64.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SLOTS 512
#define MAX_FLTS  256
#define MAX_PARAMS 16

typedef struct {
    char key[64];
    int offset;       /* [rbp - offset] */
    TypeKind type;
    int is_array;
    int array_len;
    int elem_size;
} Slot;

typedef struct {
    Slot slots[MAX_SLOTS];
    int nslots;
    int next_off;     /* next free offset from rbp (grows) */
    int frame_size;
    int max_call_args;
    const TacFunction *fn;
    char asm_name[128];
} Frame;

typedef struct {
    double val;
    int id;
} FltLit;

typedef struct {
    const TacProgram *prog;
    FILE *f;
    FltLit flts[MAX_FLTS];
    int nflts;
    Frame *cur;
    TacOperand pending[MAX_PARAMS];
    int npending;
} Be;

static int elem_size(TypeKind k) {
    switch (k) {
    case TY_FLOAT: return 8;
    case TY_CHAR:  return 1;
    case TY_BOOL:  return 4;
    default:       return 4;
    }
}

static int is_float_ty(TypeKind k) { return k == TY_FLOAT; }

static void key_temp(int id, char *buf, size_t n) {
    snprintf(buf, n, "t%d", id);
}

static void key_var(const char *name, char *buf, size_t n) {
    snprintf(buf, n, "%s", name ? name : "?");
}

static int find_slot(Frame *fr, const char *key) {
    int i;
    for (i = 0; i < fr->nslots; i++)
        if (strcmp(fr->slots[i].key, key) == 0) return i;
    return -1;
}

static int add_slot(Frame *fr, const char *key, TypeKind ty, int is_arr,
                    int alen, int esz) {
    Slot *s;
    int bytes, i = find_slot(fr, key);
    if (i >= 0) {
        if (is_float_ty(ty)) fr->slots[i].type = TY_FLOAT;
        return i;
    }
    if (fr->nslots >= MAX_SLOTS) return -1;
    s = &fr->slots[fr->nslots];
    snprintf(s->key, sizeof(s->key), "%s", key);
    s->type = ty;
    s->is_array = is_arr;
    s->array_len = alen;
    s->elem_size = esz;
    if (is_arr)
        bytes = alen * esz;
    else
        bytes = 8;
    /* align offset up to 8 */
    if (fr->next_off % 8 != 0)
        fr->next_off += 8 - (fr->next_off % 8);
    fr->next_off += bytes;
    s->offset = fr->next_off;
    fr->nslots++;
    return fr->nslots - 1;
}

static TypeKind infer_op_type(TacOp op) {
    switch (op) {
    case TAC_FADD: case TAC_FSUB: case TAC_FMUL: case TAC_FDIV:
    case TAC_FNEG: case TAC_ITOF:
        return TY_FLOAT;
    default:
        return TY_INT;
    }
}

static const TacFunction *find_func(const TacProgram *p, const char *name) {
    int i;
    if (!name) return NULL;
    for (i = 0; i < p->func_count; i++)
        if (strcmp(p->funcs[i].name, name) == 0) return &p->funcs[i];
    return NULL;
}

static int is_global(const TacProgram *p, const char *name) {
    int i;
    if (!name) return 0;
    for (i = 0; i < p->global_count; i++)
        if (strcmp(p->globals[i].name, name) == 0) return 1;
    return 0;
}

static const TacGlobal *get_global(const TacProgram *p, const char *name) {
    int i;
    for (i = 0; i < p->global_count; i++)
        if (strcmp(p->globals[i].name, name) == 0) return &p->globals[i];
    return NULL;
}

static TypeKind lookup_var_type(Be *be, const char *name) {
    int i;
    const TacGlobal *g;
    Frame *fr = be->cur;
    if (!name) return TY_INT;
    i = find_slot(fr, name);
    if (i >= 0) return fr->slots[i].type;
    for (i = 0; i < fr->fn->nparams; i++)
        if (strcmp(fr->fn->param_names[i], name) == 0)
            return fr->fn->param_kinds[i];
    for (i = 0; i < fr->fn->local_count; i++)
        if (strcmp(fr->fn->locals[i].name, name) == 0)
            return fr->fn->locals[i].type_kind;
    g = get_global(be->prog, name);
    if (g) return g->type_kind;
    return TY_INT;
}

static TypeKind operand_type(Be *be, TacOperand o) {
    char buf[64];
    if (o.kind == TOP_FLOAT_CONST) return TY_FLOAT;
    if (o.kind == TOP_INT_CONST) return TY_INT;
    if (o.kind == TOP_TEMP) {
        key_temp(o.u.temp_id, buf, sizeof(buf));
        {
            int i = find_slot(be->cur, buf);
            if (i >= 0) return be->cur->slots[i].type;
        }
        return TY_INT;
    }
    if (o.kind == TOP_VAR) return lookup_var_type(be, o.u.name);
    return TY_INT;
}

static int ensure_flt(Be *be, double v) {
    int i;
    for (i = 0; i < be->nflts; i++)
        if (be->flts[i].val == v) return be->flts[i].id;
    if (be->nflts >= MAX_FLTS) return 1;
    be->flts[be->nflts].val = v;
    be->flts[be->nflts].id = be->nflts + 1;
    be->nflts++;
    return be->flts[be->nflts - 1].id;
}

static void collect_floats(Be *be) {
    int fi, i;
    for (fi = 0; fi < be->prog->func_count; fi++) {
        const TacFunction *fn = &be->prog->funcs[fi];
        for (i = 0; i < fn->instr_count; i++) {
            TacInstr *in = &fn->instrs[i];
            if (in->arg1.kind == TOP_FLOAT_CONST)
                ensure_flt(be, in->arg1.u.float_val);
            if (in->arg2.kind == TOP_FLOAT_CONST)
                ensure_flt(be, in->arg2.u.float_val);
            if (in->result.kind == TOP_FLOAT_CONST)
                ensure_flt(be, in->result.u.float_val);
        }
    }
    for (i = 0; i < be->prog->global_count; i++) {
        if (be->prog->globals[i].type_kind == TY_FLOAT &&
            be->prog->globals[i].has_init)
            ensure_flt(be, be->prog->globals[i].float_init);
    }
    ensure_flt(be, 0.0); /* for fneg */
}

static void build_frame(Be *be, Frame *fr, const TacFunction *fn) {
    int i, j;
    memset(fr, 0, sizeof(*fr));
    fr->fn = fn;
    fr->next_off = 0;
    if (strcmp(fn->name, "asal") == 0)
        snprintf(fr->asm_name, sizeof(fr->asm_name), "main");
    else
        snprintf(fr->asm_name, sizeof(fr->asm_name), "citu_%s", fn->name);

    for (i = 0; i < fn->nparams; i++)
        add_slot(fr, fn->param_names[i], fn->param_kinds[i], 0, 0, 8);

    for (i = 0; i < fn->local_count; i++) {
        TacLocal *lc = &fn->locals[i];
        if (lc->array_len > 0)
            add_slot(fr, lc->name, lc->type_kind, 1, lc->array_len,
                     elem_size(lc->type_kind));
        else
            add_slot(fr, lc->name, lc->type_kind, 0, 0, 8);
    }

    for (i = 0; i < fn->instr_count; i++) {
        TacInstr *in = &fn->instrs[i];
        TypeKind ty;
        char buf[64];

        if (in->op == TAC_CALL) {
            int n = in->arg2.kind == TOP_INT_CONST ? in->arg2.u.int_val : 0;
            if (n > fr->max_call_args) fr->max_call_args = n;
        }
        if (in->op == TAC_PRINT_INT || in->op == TAC_PRINT_FLOAT ||
            in->op == TAC_PRINT_CHAR || in->op == TAC_PRINT_STR ||
            in->op == TAC_READ_INT || in->op == TAC_READ_FLOAT ||
            in->op == TAC_READ_CHAR) {
            if (fr->max_call_args < 2) fr->max_call_args = 2;
        }

        if (in->result.kind == TOP_TEMP) {
            key_temp(in->result.u.temp_id, buf, sizeof(buf));
            if (in->op == TAC_CALL) {
                const TacFunction *cf = find_func(be->prog, in->arg1.u.name);
                ty = cf ? cf->ret_kind : TY_INT;
            } else if (in->op == TAC_ASSIGN) {
                ty = operand_type(be, in->arg1);
                if (in->arg1.kind == TOP_FLOAT_CONST) ty = TY_FLOAT;
                else if (in->arg1.kind == TOP_TEMP) {
                    int si = find_slot(fr, buf);
                    (void)si;
                    {
                        char b2[64];
                        key_temp(in->arg1.u.temp_id, b2, sizeof(b2));
                        si = find_slot(fr, b2);
                        ty = (si >= 0) ? fr->slots[si].type : TY_INT;
                    }
                } else if (in->arg1.kind == TOP_VAR)
                    ty = lookup_var_type(be, in->arg1.u.name);
                else
                    ty = TY_INT;
            } else if (in->op == TAC_ALOAD) {
                ty = lookup_var_type(be, in->arg1.u.name);
            } else if (in->op == TAC_FEQ || in->op == TAC_FNE ||
                       in->op == TAC_FLT || in->op == TAC_FLE ||
                       in->op == TAC_FGT || in->op == TAC_FGE ||
                       in->op == TAC_EQ || in->op == TAC_NE ||
                       in->op == TAC_LT || in->op == TAC_LE ||
                       in->op == TAC_GT || in->op == TAC_GE ||
                       in->op == TAC_NOT)
                ty = TY_INT;
            else
                ty = infer_op_type(in->op);
            add_slot(fr, buf, ty, 0, 0, 8);
        }

        /* ensure temps used as operands exist */
        if (in->arg1.kind == TOP_TEMP) {
            key_temp(in->arg1.u.temp_id, buf, sizeof(buf));
            if (find_slot(fr, buf) < 0) add_slot(fr, buf, TY_INT, 0, 0, 8);
        }
        if (in->arg2.kind == TOP_TEMP) {
            key_temp(in->arg2.u.temp_id, buf, sizeof(buf));
            if (find_slot(fr, buf) < 0) add_slot(fr, buf, TY_INT, 0, 0, 8);
        }
        if (in->op == TAC_ASTORE && in->result.kind == TOP_TEMP) {
            key_temp(in->result.u.temp_id, buf, sizeof(buf));
            if (find_slot(fr, buf) < 0) add_slot(fr, buf, TY_INT, 0, 0, 8);
        }
    }

    /* fix temp types in a second pass for forward refs */
    for (j = 0; j < 3; j++) {
        for (i = 0; i < fn->instr_count; i++) {
            TacInstr *in = &fn->instrs[i];
            char buf[64];
            int si;
            TypeKind ty;
            if (in->result.kind != TOP_TEMP) continue;
            key_temp(in->result.u.temp_id, buf, sizeof(buf));
            si = find_slot(fr, buf);
            if (si < 0) continue;
            if (in->op == TAC_CALL) {
                const TacFunction *cf = find_func(be->prog, in->arg1.u.name);
                if (cf && is_float_ty(cf->ret_kind))
                    fr->slots[si].type = TY_FLOAT;
            } else if (in->op == TAC_ASSIGN) {
                ty = TY_INT;
                if (in->arg1.kind == TOP_FLOAT_CONST) ty = TY_FLOAT;
                else if (in->arg1.kind == TOP_TEMP) {
                    char b2[64];
                    int s2;
                    key_temp(in->arg1.u.temp_id, b2, sizeof(b2));
                    s2 = find_slot(fr, b2);
                    if (s2 >= 0) ty = fr->slots[s2].type;
                } else if (in->arg1.kind == TOP_VAR)
                    ty = lookup_var_type(be, in->arg1.u.name);
                if (is_float_ty(ty)) fr->slots[si].type = TY_FLOAT;
            } else if (is_float_ty(infer_op_type(in->op))) {
                fr->slots[si].type = TY_FLOAT;
            } else if (in->op == TAC_ALOAD) {
                ty = lookup_var_type(be, in->arg1.u.name);
                if (is_float_ty(ty)) fr->slots[si].type = TY_FLOAT;
            }
        }
    }

    {
        int locals = fr->next_off;
        int out_args = fr->max_call_args;
        int out_bytes = 32; /* shadow */
        if (out_args > 4)
            out_bytes += 8 * (out_args - 4);
        /* also need at least 32 even for 0-arg if we call printf */
        if (out_bytes < 32) out_bytes = 32;
        fr->frame_size = locals + out_bytes;
        if (fr->frame_size % 16 != 0)
            fr->frame_size += 16 - (fr->frame_size % 16);
    }
}

/* ---- emit helpers ---- */

static void emit_asm_name(Be *be, const char *citu_name, char *buf, size_t n) {
    if (strcmp(citu_name, "asal") == 0)
        snprintf(buf, n, "main");
    else
        snprintf(buf, n, "citu_%s", citu_name);
    (void)be;
}

static void label_name(Frame *fr, int id, char *buf, size_t n) {
    snprintf(buf, n, "%s_L%d", fr->asm_name, id);
}

static int slot_offset(Frame *fr, const char *key) {
    int i = find_slot(fr, key);
    return i >= 0 ? fr->slots[i].offset : 8;
}

/* Fill buf with "[rbp - off]" or "[rel g_name]" (no size prefix). */
static void mem_ref(Be *be, TacOperand o, char *buf, size_t n) {
    char key[64];
    if (o.kind == TOP_TEMP) {
        key_temp(o.u.temp_id, key, sizeof(key));
        snprintf(buf, n, "[rbp - %d]", slot_offset(be->cur, key));
    } else if (o.kind == TOP_VAR) {
        if (is_global(be->prog, o.u.name))
            snprintf(buf, n, "[rel g_%s]", o.u.name);
        else {
            key_var(o.u.name, key, sizeof(key));
            snprintf(buf, n, "[rbp - %d]", slot_offset(be->cur, key));
        }
    } else {
        snprintf(buf, n, "[rbp - 8]");
    }
}

static void addr_of_slot(Be *be, TacOperand o, const char *reg) {
    char key[64];
    FILE *f = be->f;
    if (o.kind == TOP_TEMP) {
        key_temp(o.u.temp_id, key, sizeof(key));
        fprintf(f, "    lea %s, [rbp - %d]\n", reg, slot_offset(be->cur, key));
    } else if (o.kind == TOP_VAR) {
        if (is_global(be->prog, o.u.name))
            fprintf(f, "    lea %s, [rel g_%s]\n", reg, o.u.name);
        else {
            key_var(o.u.name, key, sizeof(key));
            fprintf(f, "    lea %s, [rbp - %d]\n", reg,
                    slot_offset(be->cur, key));
        }
    }
}

/* load int into eax */
static void load_int(Be *be, TacOperand o) {
    FILE *f = be->f;
    char mem[128];
    if (o.kind == TOP_INT_CONST) {
        fprintf(f, "    mov eax, %d\n", o.u.int_val);
        return;
    }
    if (o.kind == TOP_FLOAT_CONST) {
        fprintf(f, "    mov eax, 0\n");
        return;
    }
    mem_ref(be, o, mem, sizeof(mem));
    fprintf(f, "    mov eax, dword %s\n", mem);
}

/* load int into ecx */
static void load_int_ecx(Be *be, TacOperand o) {
    FILE *f = be->f;
    char mem[128];
    if (o.kind == TOP_INT_CONST) {
        fprintf(f, "    mov ecx, %d\n", o.u.int_val);
        return;
    }
    mem_ref(be, o, mem, sizeof(mem));
    fprintf(f, "    mov ecx, dword %s\n", mem);
}

static void store_int(Be *be, TacOperand dst) {
    FILE *f = be->f;
    char mem[128];
    mem_ref(be, dst, mem, sizeof(mem));
    fprintf(f, "    mov dword %s, eax\n", mem);
}

static void load_float(Be *be, TacOperand o) {
    FILE *f = be->f;
    char mem[128];
    int id;
    if (o.kind == TOP_FLOAT_CONST) {
        id = ensure_flt(be, o.u.float_val);
        fprintf(f, "    movsd xmm0, [rel flt%d]\n", id);
        return;
    }
    if (o.kind == TOP_INT_CONST) {
        fprintf(f, "    mov eax, %d\n", o.u.int_val);
        fprintf(f, "    cvtsi2sd xmm0, eax\n");
        return;
    }
    mem_ref(be, o, mem, sizeof(mem));
    fprintf(f, "    movsd xmm0, qword %s\n", mem);
}

static void load_float_xmm1(Be *be, TacOperand o) {
    FILE *f = be->f;
    char mem[128];
    int id;
    if (o.kind == TOP_FLOAT_CONST) {
        id = ensure_flt(be, o.u.float_val);
        fprintf(f, "    movsd xmm1, [rel flt%d]\n", id);
        return;
    }
    if (o.kind == TOP_INT_CONST) {
        fprintf(f, "    mov eax, %d\n", o.u.int_val);
        fprintf(f, "    cvtsi2sd xmm1, eax\n");
        return;
    }
    mem_ref(be, o, mem, sizeof(mem));
    fprintf(f, "    movsd xmm1, qword %s\n", mem);
}

static void store_float(Be *be, TacOperand dst) {
    FILE *f = be->f;
    char mem[128];
    mem_ref(be, dst, mem, sizeof(mem));
    fprintf(f, "    movsd qword %s, xmm0\n", mem);
}

static void emit_prologue(Be *be, Frame *fr) {
    FILE *f = be->f;
    int i;
    const char *iregs[] = { "ecx", "edx", "r8d", "r9d" };
    const char *xregs[] = { "xmm0", "xmm1", "xmm2", "xmm3" };

    fprintf(f, "%s:\n", fr->asm_name);
    fprintf(f, "    push rbp\n");
    fprintf(f, "    mov rbp, rsp\n");
    fprintf(f, "    sub rsp, %d\n", fr->frame_size);

    for (i = 0; i < fr->fn->nparams && i < 4; i++) {
        int off = slot_offset(fr, fr->fn->param_names[i]);
        if (is_float_ty(fr->fn->param_kinds[i]))
            fprintf(f, "    movsd qword [rbp - %d], %s\n", off, xregs[i]);
        else
            fprintf(f, "    mov dword [rbp - %d], %s\n", off, iregs[i]);
    }
    for (; i < fr->fn->nparams; i++) {
        /* home/shadow is [rbp+16 .. rbp+47]; 5th arg at [rbp+48], … */
        int stack_off = 48 + 8 * (i - 4);
        int off = slot_offset(fr, fr->fn->param_names[i]);
        if (is_float_ty(fr->fn->param_kinds[i])) {
            fprintf(f, "    movsd xmm0, qword [rbp + %d]\n", stack_off);
            fprintf(f, "    movsd qword [rbp - %d], xmm0\n", off);
        } else {
            fprintf(f, "    mov eax, dword [rbp + %d]\n", stack_off);
            fprintf(f, "    mov dword [rbp - %d], eax\n", off);
        }
    }
}

static void emit_epilogue(Be *be) {
    fprintf(be->f, "    mov rsp, rbp\n");
    fprintf(be->f, "    pop rbp\n");
    fprintf(be->f, "    ret\n");
}

static void emit_call_setup(Be *be, int nargs, TypeKind *arg_tys) {
    FILE *f = be->f;
    int i;
    const char *iregs[] = { "ecx", "edx", "r8d", "r9d" };
    const char *xregs[] = { "xmm0", "xmm1", "xmm2", "xmm3" };

    /* stack args first (higher indices) so we don't clobber */
    for (i = nargs - 1; i >= 4; i--) {
        int stack_off = 32 + 8 * (i - 4);
        if (is_float_ty(arg_tys[i])) {
            load_float(be, be->pending[i]);
            fprintf(f, "    movsd qword [rsp + %d], xmm0\n", stack_off);
        } else {
            load_int(be, be->pending[i]);
            fprintf(f, "    mov dword [rsp + %d], eax\n", stack_off);
        }
    }
    /* register args: load into temps then assign — careful with xmm/int overlap.
       Load float args into xmm first, int into regs. Use reverse order for ints
       that share with rcx used by lea later — just load 0..3. */
    for (i = 0; i < nargs && i < 4; i++) {
        if (is_float_ty(arg_tys[i])) {
            if (i == 0) load_float(be, be->pending[i]);
            else if (i == 1) load_float_xmm1(be, be->pending[i]);
            else {
                char mem[128];
                int id;
                TacOperand o = be->pending[i];
                if (o.kind == TOP_FLOAT_CONST) {
                    id = ensure_flt(be, o.u.float_val);
                    fprintf(f, "    movsd %s, [rel flt%d]\n", xregs[i], id);
                } else {
                    mem_ref(be, o, mem, sizeof(mem));
                    fprintf(f, "    movsd %s, qword %s\n", xregs[i], mem);
                }
            }
        }
    }
    for (i = 0; i < nargs && i < 4; i++) {
        if (!is_float_ty(arg_tys[i])) {
            if (i == 0) {
                load_int(be, be->pending[i]);
                fprintf(f, "    mov ecx, eax\n");
            } else if (i == 1) {
                load_int(be, be->pending[i]);
                fprintf(f, "    mov edx, eax\n");
            } else {
                load_int(be, be->pending[i]);
                fprintf(f, "    mov %s, eax\n", iregs[i]);
            }
        }
    }
}

static void array_base(Be *be, const char *name, const char *reg) {
    FILE *f = be->f;
    char key[64];
    int si;
    if (is_global(be->prog, name)) {
        fprintf(f, "    lea %s, [rel g_%s]\n", reg, name);
        return;
    }
    key_var(name, key, sizeof(key));
    si = find_slot(be->cur, key);
    if (si >= 0 && be->cur->slots[si].is_array) {
        /* lowest address of the array block */
        int off = be->cur->slots[si].offset;
        int bytes = be->cur->slots[si].array_len * be->cur->slots[si].elem_size;
        /* slot offset is the HIGH end; base is offset - bytes */
        fprintf(f, "    lea %s, [rbp - %d]\n", reg, off);
        /* Actually we stored offset as the high end after adding bytes.
           Index 0 should be at lowest address = rbp - offset.
           Wait: we did next_off += bytes; offset = next_off.
           So the array occupies [rbp-offset, rbp-offset+bytes).
           Index 0 at rbp-offset. Good — lea rdx, [rbp-offset]. */
        (void)bytes;
    } else {
        fprintf(f, "    lea %s, [rbp - %d]\n", reg, slot_offset(be->cur, key));
    }
}

static void emit_instr(Be *be, TacInstr *in) {
    FILE *f = be->f;
    Frame *fr = be->cur;
    char lbuf[128], aname[128];
    TypeKind ty;
    int id;

    switch (in->op) {
    case TAC_LABEL:
        label_name(fr, in->result.u.label_id, lbuf, sizeof(lbuf));
        fprintf(f, "%s:\n", lbuf);
        break;

    case TAC_GOTO:
        label_name(fr, in->result.u.label_id, lbuf, sizeof(lbuf));
        fprintf(f, "    jmp %s\n", lbuf);
        break;

    case TAC_IF_FALSE:
        load_int(be, in->arg1);
        label_name(fr, in->result.u.label_id, lbuf, sizeof(lbuf));
        fprintf(f, "    cmp eax, 0\n");
        fprintf(f, "    je %s\n", lbuf);
        break;

    case TAC_IF_TRUE:
        load_int(be, in->arg1);
        label_name(fr, in->result.u.label_id, lbuf, sizeof(lbuf));
        fprintf(f, "    cmp eax, 0\n");
        fprintf(f, "    jne %s\n", lbuf);
        break;

    case TAC_ASSIGN:
        ty = operand_type(be, in->result);
        if (is_float_ty(ty) || is_float_ty(operand_type(be, in->arg1)) ||
            in->arg1.kind == TOP_FLOAT_CONST) {
            load_float(be, in->arg1);
            store_float(be, in->result);
        } else {
            load_int(be, in->arg1);
            store_int(be, in->result);
        }
        break;

    case TAC_ADD:
        load_int(be, in->arg1);
        load_int_ecx(be, in->arg2);
        fprintf(f, "    add eax, ecx\n");
        store_int(be, in->result);
        break;
    case TAC_SUB:
        load_int(be, in->arg1);
        load_int_ecx(be, in->arg2);
        fprintf(f, "    sub eax, ecx\n");
        store_int(be, in->result);
        break;
    case TAC_MUL:
        load_int(be, in->arg1);
        load_int_ecx(be, in->arg2);
        fprintf(f, "    imul eax, ecx\n");
        store_int(be, in->result);
        break;
    case TAC_DIV:
        load_int(be, in->arg1);
        load_int_ecx(be, in->arg2);
        fprintf(f, "    cdq\n");
        fprintf(f, "    idiv ecx\n");
        store_int(be, in->result);
        break;
    case TAC_MOD:
        load_int(be, in->arg1);
        load_int_ecx(be, in->arg2);
        fprintf(f, "    cdq\n");
        fprintf(f, "    idiv ecx\n");
        fprintf(f, "    mov eax, edx\n");
        store_int(be, in->result);
        break;

    case TAC_NEG:
        load_int(be, in->arg1);
        fprintf(f, "    neg eax\n");
        store_int(be, in->result);
        break;
    case TAC_NOT:
        load_int(be, in->arg1);
        fprintf(f, "    cmp eax, 0\n");
        fprintf(f, "    sete al\n");
        fprintf(f, "    movzx eax, al\n");
        store_int(be, in->result);
        break;

    case TAC_EQ: case TAC_NE: case TAC_LT: case TAC_LE:
    case TAC_GT: case TAC_GE: {
        const char *set = "sete";
        if (in->op == TAC_NE) set = "setne";
        else if (in->op == TAC_LT) set = "setl";
        else if (in->op == TAC_LE) set = "setle";
        else if (in->op == TAC_GT) set = "setg";
        else if (in->op == TAC_GE) set = "setge";
        load_int(be, in->arg1);
        load_int_ecx(be, in->arg2);
        fprintf(f, "    cmp eax, ecx\n");
        fprintf(f, "    %s al\n", set);
        fprintf(f, "    movzx eax, al\n");
        store_int(be, in->result);
        break;
    }

    case TAC_FADD: case TAC_FSUB: case TAC_FMUL: case TAC_FDIV: {
        const char *op = "addsd";
        if (in->op == TAC_FSUB) op = "subsd";
        else if (in->op == TAC_FMUL) op = "mulsd";
        else if (in->op == TAC_FDIV) op = "divsd";
        load_float(be, in->arg1);
        load_float_xmm1(be, in->arg2);
        fprintf(f, "    %s xmm0, xmm1\n", op);
        store_float(be, in->result);
        break;
    }
    case TAC_FNEG:
        load_float(be, in->arg1);
        id = ensure_flt(be, 0.0);
        fprintf(f, "    movsd xmm1, [rel flt%d]\n", id);
        fprintf(f, "    subsd xmm1, xmm0\n");
        fprintf(f, "    movapd xmm0, xmm1\n");
        store_float(be, in->result);
        break;
    case TAC_ITOF:
        load_int(be, in->arg1);
        fprintf(f, "    cvtsi2sd xmm0, eax\n");
        store_float(be, in->result);
        break;

    case TAC_FEQ: case TAC_FNE: case TAC_FLT: case TAC_FLE:
    case TAC_FGT: case TAC_FGE: {
        load_float(be, in->arg1);
        load_float_xmm1(be, in->arg2);
        fprintf(f, "    ucomisd xmm0, xmm1\n");
        if (in->op == TAC_FEQ) {
            fprintf(f, "    sete al\n");
            fprintf(f, "    setnp cl\n");
            fprintf(f, "    and al, cl\n");
        } else if (in->op == TAC_FNE) {
            fprintf(f, "    setne al\n");
            fprintf(f, "    setp cl\n");
            fprintf(f, "    or al, cl\n");
        } else if (in->op == TAC_FLT) {
            fprintf(f, "    setb al\n");
        } else if (in->op == TAC_FLE) {
            fprintf(f, "    setbe al\n");
        } else if (in->op == TAC_FGT) {
            fprintf(f, "    seta al\n");
        } else {
            fprintf(f, "    setae al\n");
        }
        fprintf(f, "    movzx eax, al\n");
        store_int(be, in->result);
        break;
    }

    case TAC_PARAM:
        if (be->npending < MAX_PARAMS)
            be->pending[be->npending++] = in->arg1;
        break;

    case TAC_CALL: {
        int nargs = in->arg2.kind == TOP_INT_CONST ? in->arg2.u.int_val : 0;
        const TacFunction *cf = find_func(be->prog, in->arg1.u.name);
        TypeKind arg_tys[MAX_PARAMS];
        int i;
        for (i = 0; i < nargs && i < MAX_PARAMS; i++) {
            if (cf && i < cf->nparams)
                arg_tys[i] = cf->param_kinds[i];
            else
                arg_tys[i] = operand_type(be, be->pending[i]);
        }
        if (be->npending < nargs) nargs = be->npending;
        emit_call_setup(be, nargs, arg_tys);
        emit_asm_name(be, in->arg1.u.name, aname, sizeof(aname));
        fprintf(f, "    call %s\n", aname);
        be->npending = 0;
        if (in->result.kind == TOP_TEMP || in->result.kind == TOP_VAR) {
            if (cf && is_float_ty(cf->ret_kind))
                store_float(be, in->result);
            else
                store_int(be, in->result);
        }
        break;
    }

    case TAC_RET:
        if (in->arg1.kind != TOP_NONE) {
            if (is_float_ty(fr->fn->ret_kind))
                load_float(be, in->arg1);
            else
                load_int(be, in->arg1);
        } else {
            fprintf(f, "    xor eax, eax\n");
        }
        emit_epilogue(be);
        break;

    case TAC_ALOAD: {
        const char *an = in->arg1.u.name;
        TypeKind at = lookup_var_type(be, an);
        int es = elem_size(at);
        load_int(be, in->arg2);
        fprintf(f, "    movsxd rax, eax\n");
        array_base(be, an, "rdx");
        if (es == 8) {
            fprintf(f, "    movsd xmm0, [rdx + rax*8]\n");
            store_float(be, in->result);
        } else if (es == 1) {
            fprintf(f, "    movsx eax, byte [rdx + rax]\n");
            store_int(be, in->result);
        } else {
            fprintf(f, "    mov eax, dword [rdx + rax*4]\n");
            store_int(be, in->result);
        }
        break;
    }

    case TAC_ASTORE: {
        const char *an = in->arg1.u.name;
        TypeKind at = lookup_var_type(be, an);
        int es = elem_size(at);
        /* value in result, index in arg2 */
        if (es == 8) {
            load_int(be, in->arg2);
            fprintf(f, "    movsxd r8, eax\n");
            array_base(be, an, "rdx");
            load_float(be, in->result);
            fprintf(f, "    movsd [rdx + r8*8], xmm0\n");
        } else if (es == 1) {
            load_int(be, in->result);
            fprintf(f, "    mov r8d, eax\n");
            load_int(be, in->arg2);
            fprintf(f, "    movsxd rax, eax\n");
            array_base(be, an, "rdx");
            fprintf(f, "    mov byte [rdx + rax], r8b\n");
        } else {
            load_int(be, in->result);
            fprintf(f, "    mov r8d, eax\n");
            load_int(be, in->arg2);
            fprintf(f, "    movsxd rax, eax\n");
            array_base(be, an, "rdx");
            fprintf(f, "    mov dword [rdx + rax*4], r8d\n");
        }
        break;
    }

    case TAC_PRINT_INT:
        load_int(be, in->arg1);
        fprintf(f, "    mov edx, eax\n");
        fprintf(f, "    lea rcx, [rel fmt_int]\n");
        fprintf(f, "    call printf\n");
        break;
    case TAC_PRINT_CHAR:
        load_int(be, in->arg1);
        fprintf(f, "    mov edx, eax\n");
        fprintf(f, "    lea rcx, [rel fmt_char]\n");
        fprintf(f, "    call printf\n");
        break;
    case TAC_PRINT_STR:
        fprintf(f, "    lea rdx, [rel str%d]\n", in->arg1.u.string_id);
        fprintf(f, "    lea rcx, [rel fmt_str]\n");
        fprintf(f, "    call printf\n");
        break;
    case TAC_PRINT_FLOAT:
        load_float(be, in->arg1);
        fprintf(f, "    movapd xmm1, xmm0\n");
        fprintf(f, "    movq rdx, xmm1\n");
        fprintf(f, "    lea rcx, [rel fmt_float]\n");
        fprintf(f, "    call printf\n");
        break;

    case TAC_READ_INT:
        addr_of_slot(be, in->result, "rdx");
        fprintf(f, "    mov qword [rdx], 0\n");
        fprintf(f, "    lea rcx, [rel fmt_scan_int]\n");
        fprintf(f, "    call scanf\n");
        break;
    case TAC_READ_FLOAT:
        addr_of_slot(be, in->result, "rdx");
        fprintf(f, "    lea rcx, [rel fmt_scan_float]\n");
        fprintf(f, "    call scanf\n");
        break;
    case TAC_READ_CHAR:
        addr_of_slot(be, in->result, "rdx");
        fprintf(f, "    mov qword [rdx], 0\n");
        fprintf(f, "    lea rcx, [rel fmt_scan_char]\n");
        fprintf(f, "    call scanf\n");
        /* sign-extend low byte into the int slot */
        addr_of_slot(be, in->result, "rdx");
        fprintf(f, "    movsx eax, byte [rdx]\n");
        fprintf(f, "    mov dword [rdx], eax\n");
        break;

    default:
        fprintf(f, "    ; unhandled op %d\n", (int)in->op);
        break;
    }
}

static void emit_string_bytes(FILE *f, const char *s) {
    int first = 1;
    if (!s) {
        fprintf(f, "0");
        return;
    }
    for (; *s; s++) {
        if (!first) fprintf(f, ", ");
        first = 0;
        fprintf(f, "%d", (unsigned char)*s);
    }
    if (!first) fprintf(f, ", ");
    fprintf(f, "0");
}

static void emit_data(Be *be) {
    FILE *f = be->f;
    int i;

    fprintf(f, "section .data\n");
    fprintf(f, "fmt_int: db \"%%d\", 0\n");
    fprintf(f, "fmt_float: db \"%%f\", 0\n");
    fprintf(f, "fmt_char: db \"%%c\", 0\n");
    fprintf(f, "fmt_str: db \"%%s\", 0\n");
    fprintf(f, "fmt_scan_int: db \"%%d\", 0\n");
    fprintf(f, "fmt_scan_float: db \"%%lf\", 0\n");
    fprintf(f, "fmt_scan_char: db \" %%c\", 0\n");

    for (i = 0; i < be->nflts; i++) {
        /* NASM needs a decimal point (or exponent) or dq stores an integer. */
        fprintf(f, "flt%d: dq %.17e\n", be->flts[i].id, be->flts[i].val);
    }

    for (i = 0; i < be->prog->string_count; i++) {
        fprintf(f, "str%d: db ", be->prog->strings[i].id);
        emit_string_bytes(f, be->prog->strings[i].text);
        fprintf(f, "\n");
    }

    for (i = 0; i < be->prog->global_count; i++) {
        const TacGlobal *g = &be->prog->globals[i];
        if (g->array_len > 0) continue;
        if (!g->has_init) continue;
        if (g->type_kind == TY_FLOAT)
            fprintf(f, "g_%s: dq %.17g\n", g->name, g->float_init);
        else
            fprintf(f, "g_%s: dd %d\n", g->name, g->int_init);
    }

    fprintf(f, "\nsection .bss\n");
    for (i = 0; i < be->prog->global_count; i++) {
        const TacGlobal *g = &be->prog->globals[i];
        int es, bytes;
        if (g->array_len > 0) {
            es = elem_size(g->type_kind);
            bytes = g->array_len * es;
            fprintf(f, "g_%s: resb %d\n", g->name, bytes);
        } else if (!g->has_init) {
            if (g->type_kind == TY_FLOAT)
                fprintf(f, "g_%s: resq 1\n", g->name);
            else
                fprintf(f, "g_%s: resd 1\n", g->name);
        }
    }
    fprintf(f, "\n");
}

static void emit_function(Be *be, const TacFunction *fn) {
    Frame fr;
    int i;
    be->cur = &fr;
    be->npending = 0;
    build_frame(be, &fr, fn);
    emit_prologue(be, &fr);
    for (i = 0; i < fn->instr_count; i++)
        emit_instr(be, &fn->instrs[i]);
    /* if last instr wasn't ret, still emit epilogue */
    if (fn->instr_count == 0 || fn->instrs[fn->instr_count - 1].op != TAC_RET) {
        fprintf(be->f, "    xor eax, eax\n");
        emit_epilogue(be);
    }
    fprintf(be->f, "\n");
}

void backend_generate(const TacProgram *prog, FILE *f) {
    Be be;
    int i;
    memset(&be, 0, sizeof(be));
    be.prog = prog;
    be.f = f;

    collect_floats(&be);

    fprintf(f, "default rel\n");
    fprintf(f, "bits 64\n");
    fprintf(f, "extern printf\n");
    fprintf(f, "extern scanf\n");
    fprintf(f, "global main\n\n");

    emit_data(&be);

    fprintf(f, "section .text\n\n");
    for (i = 0; i < prog->func_count; i++)
        emit_function(&be, &prog->funcs[i]);
}
