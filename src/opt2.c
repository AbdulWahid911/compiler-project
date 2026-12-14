#include "opt2.h"
#include "cfg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- bitset ---------- */

static int bs_bytes(int nbits) { return (nbits + 7) / 8; }

static void bs_zero(unsigned char *b, int nbytes) {
    memset(b, 0, (size_t)nbytes);
}

static void bs_set(unsigned char *b, int i) {
    b[i / 8] |= (unsigned char)(1u << (i % 8));
}

static void bs_clr(unsigned char *b, int i) {
    b[i / 8] &= (unsigned char)~(1u << (i % 8));
}

static int bs_get(const unsigned char *b, int i) {
    return (b[i / 8] >> (i % 8)) & 1;
}

static void bs_or(unsigned char *dst, const unsigned char *src, int n) {
    int i;
    for (i = 0; i < n; i++) dst[i] |= src[i];
}

static void bs_copy(unsigned char *dst, const unsigned char *src, int n) {
    memcpy(dst, src, (size_t)n);
}

static int bs_eq(const unsigned char *a, const unsigned char *b, int n) {
    return memcmp(a, b, (size_t)n) == 0;
}

static void bs_live_in(unsigned char *in, const unsigned char *use,
                       const unsigned char *out, const unsigned char *def,
                       int n) {
    int i;
    for (i = 0; i < n; i++)
        in[i] = (unsigned char)(use[i] | (out[i] & (unsigned char)~def[i]));
}

/* ---------- helpers ---------- */

static char *dup_str(const char *s) {
    char *p;
    size_t n;
    if (!s) return NULL;
    n = strlen(s) + 1;
    p = (char *)malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

static void remove_at(TacFunction *fn, int i) {
    int n = fn->instr_count - i - 1;
    if (n > 0)
        memmove(&fn->instrs[i], &fn->instrs[i + 1],
                sizeof(TacInstr) * (size_t)n);
    fn->instr_count--;
}

static int operand_eq(TacOperand a, TacOperand b) {
    if (a.kind != b.kind) return 0;
    switch (a.kind) {
    case TOP_TEMP: return a.u.temp_id == b.u.temp_id;
    case TOP_VAR: case TOP_NAME:
        if (!a.u.name || !b.u.name) return a.u.name == b.u.name;
        return strcmp(a.u.name, b.u.name) == 0;
    case TOP_INT_CONST: return a.u.int_val == b.u.int_val;
    case TOP_FLOAT_CONST: return a.u.float_val == b.u.float_val;
    case TOP_LABEL: return a.u.label_id == b.u.label_id;
    case TOP_STRING_LABEL: return a.u.string_id == b.u.string_id;
    default: return 1;
    }
}

static int is_global_name(const TacProgram *prog, const char *name) {
    int i;
    if (!prog || !name) return 0;
    for (i = 0; i < prog->global_count; i++)
        if (strcmp(prog->globals[i].name, name) == 0) return 1;
    return 0;
}

static int is_array_local(const TacFunction *fn, const char *name) {
    int i;
    if (!name) return 0;
    for (i = 0; i < fn->local_count; i++)
        if (strcmp(fn->locals[i].name, name) == 0)
            return fn->locals[i].array_len > 0;
    return 0;
}

static TypeKind local_type(const TacFunction *fn, const TacProgram *prog,
                           const char *name) {
    int i;
    for (i = 0; i < fn->local_count; i++)
        if (strcmp(fn->locals[i].name, name) == 0)
            return fn->locals[i].type_kind;
    for (i = 0; i < fn->nparams; i++)
        if (strcmp(fn->param_names[i], name) == 0)
            return fn->param_kinds[i];
    for (i = 0; i < prog->global_count; i++)
        if (strcmp(prog->globals[i].name, name) == 0)
            return prog->globals[i].type_kind;
    return TY_INT;
}

/* ---------- var table for liveness (no globals, no arrays) ---------- */

typedef struct {
    int n;
    int *temp_id;
    char **name;
    TypeKind *type;
} VarTab;

static void vt_free(VarTab *vt) {
    int i;
    for (i = 0; i < vt->n; i++) free(vt->name[i]);
    free(vt->temp_id);
    free(vt->name);
    free(vt->type);
    memset(vt, 0, sizeof(*vt));
}

static int vt_find_temp(const VarTab *vt, int tid) {
    int i;
    for (i = 0; i < vt->n; i++)
        if (vt->temp_id[i] >= 0 && vt->temp_id[i] == tid) return i;
    return -1;
}

static int vt_find_name(const VarTab *vt, const char *name) {
    int i;
    if (!name) return -1;
    for (i = 0; i < vt->n; i++)
        if (vt->name[i] && strcmp(vt->name[i], name) == 0) return i;
    return -1;
}

static int vt_add(VarTab *vt, int tid, const char *name, TypeKind ty) {
    int i = vt->n;
    int *nt = (int *)realloc(vt->temp_id, sizeof(int) * (size_t)(i + 1));
    char **nn = (char **)realloc(vt->name, sizeof(char *) * (size_t)(i + 1));
    TypeKind *nty = (TypeKind *)realloc(vt->type, sizeof(TypeKind) * (size_t)(i + 1));
    if (!nt || !nn || !nty) return -1;
    vt->temp_id = nt;
    vt->name = nn;
    vt->type = nty;
    vt->temp_id[i] = tid;
    vt->name[i] = name ? dup_str(name) : NULL;
    vt->type[i] = ty;
    vt->n = i + 1;
    return i;
}

static int vt_index_operand(const VarTab *vt, TacOperand o) {
    if (o.kind == TOP_TEMP) return vt_find_temp(vt, o.u.temp_id);
    if (o.kind == TOP_VAR) return vt_find_name(vt, o.u.name);
    return -1;
}

static void vt_build(VarTab *vt, TacFunction *fn, const TacProgram *prog) {
    int i, max_t = 0;
    memset(vt, 0, sizeof(*vt));
    (void)prog;

    for (i = 0; i < fn->nparams; i++)
        vt_add(vt, -1, fn->param_names[i], fn->param_kinds[i]);

    for (i = 0; i < fn->local_count; i++) {
        if (fn->locals[i].array_len > 0) continue;
        vt_add(vt, -1, fn->locals[i].name, fn->locals[i].type_kind);
    }

    for (i = 0; i < fn->instr_count; i++) {
        TacInstr *in = &fn->instrs[i];
        if (in->arg1.kind == TOP_TEMP && in->arg1.u.temp_id > max_t)
            max_t = in->arg1.u.temp_id;
        if (in->arg2.kind == TOP_TEMP && in->arg2.u.temp_id > max_t)
            max_t = in->arg2.u.temp_id;
        if (in->result.kind == TOP_TEMP && in->result.u.temp_id > max_t)
            max_t = in->result.u.temp_id;
    }
    for (i = 1; i <= max_t; i++)
        vt_add(vt, i, NULL, TY_INT);
}

/* ---------- copy / const maps (per block, string keys) ---------- */

#define MAP_MAX 128

typedef struct {
    int n;
    char key[MAP_MAX][64];
    TacOperand val[MAP_MAX];
    int valid[MAP_MAX];
} CopyMap;

static void map_clear(CopyMap *m) { m->n = 0; }

static char *key_of(TacOperand o, char *buf, size_t n) {
    if (o.kind == TOP_TEMP) {
        snprintf(buf, n, "t%d", o.u.temp_id);
        return buf;
    }
    if (o.kind == TOP_VAR && o.u.name) {
        snprintf(buf, n, "%s", o.u.name);
        return buf;
    }
    return NULL;
}

static int map_find(CopyMap *m, const char *key) {
    int i;
    for (i = 0; i < m->n; i++)
        if (m->valid[i] && strcmp(m->key[i], key) == 0) return i;
    return -1;
}

static void map_set(CopyMap *m, const char *key, TacOperand val) {
    int i = map_find(m, key);
    if (i < 0) {
        if (m->n >= MAP_MAX) return;
        i = m->n++;
        snprintf(m->key[i], sizeof(m->key[i]), "%s", key);
    }
    m->val[i] = val;
    m->valid[i] = 1;
}

static void map_invalidate_key(CopyMap *m, const char *key) {
    int i;
    if (!key) return;
    for (i = 0; i < m->n; i++) {
        if (!m->valid[i]) continue;
        if (strcmp(m->key[i], key) == 0) {
            m->valid[i] = 0;
            continue;
        }
        /* also drop copies whose source is this key */
        if (m->val[i].kind == TOP_VAR && m->val[i].u.name &&
            strcmp(m->val[i].u.name, key) == 0)
            m->valid[i] = 0;
        if (m->val[i].kind == TOP_TEMP) {
            char buf[64];
            snprintf(buf, sizeof(buf), "t%d", m->val[i].u.temp_id);
            if (strcmp(buf, key) == 0) m->valid[i] = 0;
        }
    }
}

static void map_invalidate_operand(CopyMap *m, TacOperand o) {
    char buf[64], *k = key_of(o, buf, sizeof(buf));
    if (k) map_invalidate_key(m, k);
}

static void map_invalidate_globals(CopyMap *m, const TacProgram *prog) {
    int i;
    for (i = 0; i < prog->global_count; i++)
        map_invalidate_key(m, prog->globals[i].name);
}

static int map_lookup(CopyMap *m, TacOperand o, TacOperand *out) {
    char buf[64], *k = key_of(o, buf, sizeof(buf));
    int i;
    if (!k) return 0;
    i = map_find(m, k);
    if (i < 0 || !m->valid[i]) return 0;
    *out = m->val[i];
    return 1;
}

static int can_replace_use(TacOperand *slot, CopyMap *m,
                           const TacProgram *prog, const TacFunction *fn,
                           int const_only) {
    TacOperand v;
    TypeKind want;
    if (!map_lookup(m, *slot, &v)) return 0;
    if (const_only && v.kind != TOP_INT_CONST && v.kind != TOP_FLOAT_CONST)
        return 0;
    /* type care for named float vars */
    if (slot->kind == TOP_VAR && slot->u.name) {
        want = local_type(fn, prog, slot->u.name);
        if (want == TY_FLOAT && v.kind == TOP_INT_CONST) return 0;
        if ((want == TY_INT || want == TY_CHAR || want == TY_BOOL) &&
            v.kind == TOP_FLOAT_CONST)
            return 0;
    }
    *slot = v;
    return 1;
}

static int replace_uses_in_instr(TacInstr *in, CopyMap *m,
                                 const TacProgram *prog, const TacFunction *fn,
                                 int const_only) {
    int ch = 0;
    /* never replace assignment target — only operands */
    switch (in->op) {
    case TAC_LABEL: case TAC_GOTO:
        return 0;
    case TAC_ASTORE:
        /* arg1 is array name — do not propagate into array identity;
           replace index and value */
        ch |= can_replace_use(&in->arg2, m, prog, fn, const_only);
        ch |= can_replace_use(&in->result, m, prog, fn, const_only);
        break;
    case TAC_ALOAD:
        ch |= can_replace_use(&in->arg2, m, prog, fn, const_only);
        break;
    case TAC_IF_FALSE: case TAC_IF_TRUE:
        ch |= can_replace_use(&in->arg1, m, prog, fn, const_only);
        break;
    case TAC_PARAM: case TAC_RET:
    case TAC_PRINT_INT: case TAC_PRINT_FLOAT: case TAC_PRINT_CHAR:
        ch |= can_replace_use(&in->arg1, m, prog, fn, const_only);
        break;
    case TAC_ASSIGN:
        ch |= can_replace_use(&in->arg1, m, prog, fn, const_only);
        break;
    case TAC_CALL:
        /* arg1 is name, arg2 is arity — leave them */
        break;
    default:
        ch |= can_replace_use(&in->arg1, m, prog, fn, const_only);
        ch |= can_replace_use(&in->arg2, m, prog, fn, const_only);
        break;
    }
    return ch;
}

static void note_def_fn(CopyMap *m, TacInstr *in, const TacProgram *prog,
                        const TacFunction *fn) {
    char buf[64];

    if (in->op == TAC_CALL)
        map_invalidate_globals(m, prog);

    if (in->op == TAC_ASTORE)
        return;

    if (in->op == TAC_READ_INT || in->op == TAC_READ_FLOAT ||
        in->op == TAC_READ_CHAR) {
        if (in->result.kind == TOP_VAR || in->result.kind == TOP_TEMP)
            map_invalidate_operand(m, in->result);
        return;
    }

    if (in->result.kind == TOP_TEMP || in->result.kind == TOP_VAR) {
        map_invalidate_operand(m, in->result);

        if (in->op == TAC_ASSIGN) {
            if (in->arg1.kind == TOP_VAR && in->arg1.u.name &&
                is_array_local(fn, in->arg1.u.name))
                return;
            if (in->arg1.kind == TOP_TEMP || in->arg1.kind == TOP_VAR ||
                in->arg1.kind == TOP_INT_CONST ||
                in->arg1.kind == TOP_FLOAT_CONST) {
                char *k = key_of(in->result, buf, sizeof(buf));
                if (k) map_set(m, k, in->arg1);
            }
        }
    }
}

/* ---------- Optimizer 1: local passes ---------- */

static int copy_prop_block(TacFunction *fn, const TacProgram *prog,
                           int first, int last, OptReport *rep) {
    CopyMap map;
    int i, changed = 0;
    map_clear(&map);
    for (i = first; i <= last; i++) {
        TacInstr *in = &fn->instrs[i];
        if (replace_uses_in_instr(in, &map, prog, fn, 0)) {
            changed = 1;
            if (rep) rep->copy_prop++;
        }
        note_def_fn(&map, in, prog, fn);
    }
    return changed;
}

static int const_prop_block(TacFunction *fn, const TacProgram *prog,
                            int first, int last, OptReport *rep) {
    CopyMap map;
    int i, changed = 0;
    map_clear(&map);
    for (i = first; i <= last; i++) {
        TacInstr *in = &fn->instrs[i];
        if (replace_uses_in_instr(in, &map, prog, fn, 1)) {
            changed = 1;
            if (rep) rep->const_prop++;
        }
        note_def_fn(&map, in, prog, fn);
    }
    return changed;
}

static int is_pure_cse_op(TacOp op) {
    switch (op) {
    case TAC_ADD: case TAC_SUB: case TAC_MUL:
    case TAC_FADD: case TAC_FSUB: case TAC_FMUL:
    case TAC_NEG: case TAC_FNEG: case TAC_NOT: case TAC_ITOF:
    case TAC_LT: case TAC_LE: case TAC_GT: case TAC_GE:
    case TAC_EQ: case TAC_NE:
    case TAC_FLT: case TAC_FLE: case TAC_FGT: case TAC_FGE:
    case TAC_FEQ: case TAC_FNE:
        return 1;
    default:
        return 0;
    }
}

typedef struct {
    int used;
    TacOp op;
    TacOperand a1, a2;
    TacOperand result;
} CseEntry;

static int cse_block(TacFunction *fn, int first, int last, OptReport *rep) {
    CseEntry tab[64];
    int ntab = 0;
    int i, j, changed = 0;
    memset(tab, 0, sizeof(tab));

    for (i = first; i <= last; i++) {
        TacInstr *in = &fn->instrs[i];

        /* invalidate CSE entries when an operand is redefined */
        if (in->result.kind == TOP_TEMP || in->result.kind == TOP_VAR) {
            for (j = 0; j < ntab; j++) {
                if (!tab[j].used) continue;
                if (operand_eq(tab[j].a1, in->result) ||
                    operand_eq(tab[j].a2, in->result) ||
                    operand_eq(tab[j].result, in->result))
                    tab[j].used = 0;
            }
        }
        if (in->op == TAC_CALL || in->op == TAC_READ_INT ||
            in->op == TAC_READ_FLOAT || in->op == TAC_READ_CHAR ||
            in->op == TAC_ASTORE) {
            /* kill all — globals / memory */
            for (j = 0; j < ntab; j++) tab[j].used = 0;
        }

        if (!is_pure_cse_op(in->op)) continue;
        if (in->result.kind != TOP_TEMP && in->result.kind != TOP_VAR)
            continue;

        for (j = 0; j < ntab; j++) {
            if (!tab[j].used) continue;
            if (tab[j].op == in->op &&
                operand_eq(tab[j].a1, in->arg1) &&
                operand_eq(tab[j].a2, in->arg2)) {
                in->op = TAC_ASSIGN;
                in->arg1 = tab[j].result;
                in->arg2 = tac_none();
                changed = 1;
                if (rep) rep->cse++;
                break;
            }
        }
        if (is_pure_cse_op(in->op) && ntab < 64) {
            tab[ntab].used = 1;
            tab[ntab].op = in->op;
            tab[ntab].a1 = in->arg1;
            tab[ntab].a2 = in->arg2;
            tab[ntab].result = in->result;
            ntab++;
        }
    }
    return changed;
}

static int optimizer1_function(TacFunction *fn, const TacProgram *prog,
                               OptReport *rep) {
    Cfg cfg;
    int bi, changed = 0;
    OptStats st;
    memset(&st, 0, sizeof(st));

    cfg_init(&cfg);
    cfg_build(fn, &cfg);

    for (bi = 0; bi < cfg.nblocks; bi++) {
        BasicBlock *b = &cfg.blocks[bi];
        if (copy_prop_block(fn, prog, b->first_idx, b->last_idx, rep))
            changed = 1;
    }

    /* rebuild after possible operand edits (indices unchanged) */
    for (bi = 0; bi < cfg.nblocks; bi++) {
        BasicBlock *b = &cfg.blocks[bi];
        if (const_prop_block(fn, prog, b->first_idx, b->last_idx, rep))
            changed = 1;
    }

    if (opt1_fold_and_algebra(fn, &st)) {
        changed = 1;
        if (rep) {
            rep->folded += st.folded;
            rep->algebra += st.algebra;
        }
        cfg_build(fn, &cfg);
    }

    for (bi = 0; bi < cfg.nblocks; bi++) {
        BasicBlock *b = &cfg.blocks[bi];
        if (cse_block(fn, b->first_idx, b->last_idx, rep))
            changed = 1;
    }

    cfg_free(&cfg);
    return changed;
}

/* ---------- liveness + DCE ---------- */

static void mark_use(unsigned char *use, unsigned char *def, VarTab *vt,
                     TacOperand o) {
    int idx = vt_index_operand(vt, o);
    if (idx < 0) return;
    if (!bs_get(def, idx))
        bs_set(use, idx);
}

static void mark_def(unsigned char *def, VarTab *vt, TacOperand o) {
    int idx = vt_index_operand(vt, o);
    if (idx >= 0) bs_set(def, idx);
}

static void instr_use_def(TacInstr *in, VarTab *vt,
                          unsigned char *use, unsigned char *def) {
    switch (in->op) {
    case TAC_LABEL: case TAC_GOTO:
        break;
    case TAC_ASSIGN:
        mark_use(use, def, vt, in->arg1);
        mark_def(def, vt, in->result);
        break;
    case TAC_ADD: case TAC_SUB: case TAC_MUL: case TAC_DIV: case TAC_MOD:
    case TAC_FADD: case TAC_FSUB: case TAC_FMUL: case TAC_FDIV:
    case TAC_EQ: case TAC_NE: case TAC_LT: case TAC_LE: case TAC_GT: case TAC_GE:
    case TAC_FEQ: case TAC_FNE: case TAC_FLT: case TAC_FLE: case TAC_FGT: case TAC_FGE:
        mark_use(use, def, vt, in->arg1);
        mark_use(use, def, vt, in->arg2);
        mark_def(def, vt, in->result);
        break;
    case TAC_NEG: case TAC_FNEG: case TAC_NOT: case TAC_ITOF:
        mark_use(use, def, vt, in->arg1);
        mark_def(def, vt, in->result);
        break;
    case TAC_IF_FALSE: case TAC_IF_TRUE:
        mark_use(use, def, vt, in->arg1);
        break;
    case TAC_PARAM: case TAC_RET:
    case TAC_PRINT_INT: case TAC_PRINT_FLOAT: case TAC_PRINT_CHAR:
        mark_use(use, def, vt, in->arg1);
        break;
    case TAC_PRINT_STR:
        break;
    case TAC_CALL:
        if (in->result.kind == TOP_TEMP || in->result.kind == TOP_VAR)
            mark_def(def, vt, in->result);
        break;
    case TAC_ALOAD:
        mark_use(use, def, vt, in->arg2); /* index */
        mark_def(def, vt, in->result);
        break;
    case TAC_ASTORE:
        mark_use(use, def, vt, in->arg2);
        mark_use(use, def, vt, in->result);
        break;
    case TAC_READ_INT: case TAC_READ_FLOAT: case TAC_READ_CHAR:
        mark_def(def, vt, in->result);
        break;
    default:
        break;
    }
}

static int is_removable_def(TacInstr *in) {
    switch (in->op) {
    case TAC_ASSIGN:
    case TAC_ADD: case TAC_SUB: case TAC_MUL:
    case TAC_FADD: case TAC_FSUB: case TAC_FMUL:
    case TAC_NEG: case TAC_FNEG: case TAC_NOT: case TAC_ITOF:
    case TAC_EQ: case TAC_NE: case TAC_LT: case TAC_LE: case TAC_GT: case TAC_GE:
    case TAC_FEQ: case TAC_FNE: case TAC_FLT: case TAC_FLE: case TAC_FGT: case TAC_FGE:
    case TAC_ALOAD:
        return 1;
    case TAC_DIV: case TAC_MOD:
        return in->arg2.kind == TOP_INT_CONST && in->arg2.u.int_val != 0;
    case TAC_FDIV:
        return in->arg2.kind == TOP_FLOAT_CONST && in->arg2.u.float_val != 0.0;
    default:
        return 0;
    }
}

static int def_is_local_or_temp(TacInstr *in, const TacProgram *prog,
                               const TacFunction *fn) {
    if (in->result.kind == TOP_TEMP) return 1;
    if (in->result.kind == TOP_VAR && in->result.u.name) {
        if (is_global_name(prog, in->result.u.name)) return 0;
        if (is_array_local(fn, in->result.u.name)) return 0;
        return 1;
    }
    return 0;
}

static int dce_function(TacFunction *fn, const TacProgram *prog, OptReport *rep) {
    Cfg cfg;
    VarTab vt;
    int nbytes, bi, i, changed = 0;
    unsigned char **use, **def, **lin, **lout;
    unsigned char *live;

    cfg_init(&cfg);
    cfg_build(fn, &cfg);
    vt_build(&vt, fn, prog);
    if (vt.n == 0 && cfg.nblocks == 0) {
        cfg_free(&cfg);
        return 0;
    }
    nbytes = bs_bytes(vt.n > 0 ? vt.n : 1);

    use = (unsigned char **)calloc((size_t)cfg.nblocks, sizeof(*use));
    def = (unsigned char **)calloc((size_t)cfg.nblocks, sizeof(*def));
    lin = (unsigned char **)calloc((size_t)cfg.nblocks, sizeof(*lin));
    lout = (unsigned char **)calloc((size_t)cfg.nblocks, sizeof(*lout));
    for (bi = 0; bi < cfg.nblocks; bi++) {
        use[bi] = (unsigned char *)calloc((size_t)nbytes, 1);
        def[bi] = (unsigned char *)calloc((size_t)nbytes, 1);
        lin[bi] = (unsigned char *)calloc((size_t)nbytes, 1);
        lout[bi] = (unsigned char *)calloc((size_t)nbytes, 1);
        for (i = cfg.blocks[bi].first_idx; i <= cfg.blocks[bi].last_idx; i++)
            instr_use_def(&fn->instrs[i], &vt, use[bi], def[bi]);
    }

    /* fixed-point liveness */
    {
        int again = 1;
        unsigned char *old = (unsigned char *)malloc((size_t)nbytes);
        while (again) {
            again = 0;
            for (bi = cfg.nblocks - 1; bi >= 0; bi--) {
                int s;
                BasicBlock *b = &cfg.blocks[bi];
                bs_copy(old, lin[bi], nbytes);
                bs_zero(lout[bi], nbytes);
                for (s = 0; s < b->succ_count; s++)
                    bs_or(lout[bi], lin[b->succ[s]], nbytes);
                bs_live_in(lin[bi], use[bi], lout[bi], def[bi], nbytes);
                if (!bs_eq(old, lin[bi], nbytes)) again = 1;
            }
        }
        free(old);
    }

    /* walk each block backward */
    live = (unsigned char *)malloc((size_t)nbytes);
    for (bi = 0; bi < cfg.nblocks; bi++) {
        BasicBlock *b = &cfg.blocks[bi];
        bs_copy(live, lout[bi], nbytes);
        for (i = b->last_idx; i >= b->first_idx; i--) {
            TacInstr *in = &fn->instrs[i];
            int idx;
            int removable = 0;

            if (in->op == TAC_CALL &&
                (in->result.kind == TOP_TEMP || in->result.kind == TOP_VAR)) {
                idx = vt_index_operand(&vt, in->result);
                if (idx >= 0 && !bs_get(live, idx)) {
                    /* keep call, drop result */
                    in->result = tac_none();
                    if (rep) rep->dce_instr++;
                    changed = 1;
                }
            } else if (is_removable_def(in) &&
                       def_is_local_or_temp(in, prog, fn)) {
                idx = vt_index_operand(&vt, in->result);
                if (idx >= 0 && !bs_get(live, idx))
                    removable = 1;
            }

            if (removable) {
                remove_at(fn, i);
                if (rep) rep->dce_instr++;
                changed = 1;
                /* adjust remaining indices in this block */
                b->last_idx--;
                {
                    int bj;
                    for (bj = bi + 1; bj < cfg.nblocks; bj++) {
                        cfg.blocks[bj].first_idx--;
                        cfg.blocks[bj].last_idx--;
                    }
                }
                continue;
            }

            /* update live: remove defs, add uses */
            {
                unsigned char *uu = (unsigned char *)calloc((size_t)nbytes, 1);
                unsigned char *dd = (unsigned char *)calloc((size_t)nbytes, 1);
                int k;
                instr_use_def(in, &vt, uu, dd);
                for (k = 0; k < vt.n; k++) {
                    if (bs_get(dd, k)) bs_clr(live, k);
                    if (bs_get(uu, k)) bs_set(live, k);
                }
                free(uu);
                free(dd);
            }
        }
    }

    free(live);
    for (bi = 0; bi < cfg.nblocks; bi++) {
        free(use[bi]); free(def[bi]); free(lin[bi]); free(lout[bi]);
    }
    free(use); free(def); free(lin); free(lout);
    vt_free(&vt);
    cfg_free(&cfg);
    return changed;
}

static int remove_dead_locals(TacFunction *fn, OptReport *rep) {
    int i, changed = 0;
    for (i = 0; i < fn->local_count; ) {
        const char *name = fn->locals[i].name;
        int used = 0, j;
        if (fn->locals[i].array_len > 0) { i++; continue; }
        for (j = 0; j < fn->instr_count; j++) {
            TacInstr *in = &fn->instrs[j];
            if (in->arg1.kind == TOP_VAR && in->arg1.u.name &&
                strcmp(in->arg1.u.name, name) == 0) { used = 1; break; }
            if (in->arg2.kind == TOP_VAR && in->arg2.u.name &&
                strcmp(in->arg2.u.name, name) == 0) { used = 1; break; }
            if (in->result.kind == TOP_VAR && in->result.u.name &&
                strcmp(in->result.u.name, name) == 0) { used = 1; break; }
        }
        if (!used) {
            int n = fn->local_count - i - 1;
            if (n > 0)
                memmove(&fn->locals[i], &fn->locals[i + 1],
                        sizeof(TacLocal) * (size_t)n);
            fn->local_count--;
            if (rep) rep->dead_locals++;
            changed = 1;
        } else {
            i++;
        }
    }
    return changed;
}

static int remove_unreachable_blocks(TacFunction *fn, OptReport *rep) {
    Cfg cfg;
    unsigned char *reach;
    int bi, changed = 0;
    int *stack, sp;

    cfg_init(&cfg);
    cfg_build(fn, &cfg);
    if (cfg.nblocks == 0) { cfg_free(&cfg); return 0; }

    reach = (unsigned char *)calloc((size_t)cfg.nblocks, 1);
    stack = (int *)malloc(sizeof(int) * (size_t)cfg.nblocks);
    sp = 0;
    reach[0] = 1;
    stack[sp++] = 0;
    while (sp > 0) {
        int b = stack[--sp], s;
        for (s = 0; s < cfg.blocks[b].succ_count; s++) {
            int t = cfg.blocks[b].succ[s];
            if (t >= 0 && !reach[t]) {
                reach[t] = 1;
                stack[sp++] = t;
            }
        }
    }

    /* delete instructions of unreachable blocks, high to low */
    for (bi = cfg.nblocks - 1; bi >= 0; bi--) {
        if (reach[bi]) continue;
        {
            BasicBlock *b = &cfg.blocks[bi];
            int k;
            for (k = b->last_idx; k >= b->first_idx; k--)
                remove_at(fn, k);
            if (rep) rep->unreachable_blocks++;
            changed = 1;
        }
    }

    free(reach);
    free(stack);
    cfg_free(&cfg);

    /* unused labels */
    {
        OptStats st;
        memset(&st, 0, sizeof(st));
        if (opt1_jump_cleanup(fn, &st)) {
            changed = 1;
            if (rep) rep->jumps_removed += st.jumps_removed;
        }
    }
    return changed;
}

static int optimizer2_function(TacFunction *fn, const TacProgram *prog,
                               OptReport *rep) {
    int changed = 0;
    OptStats st;
    memset(&st, 0, sizeof(st));

    if (dce_function(fn, prog, rep)) changed = 1;
    if (remove_dead_locals(fn, rep)) changed = 1;
    if (remove_unreachable_blocks(fn, rep)) changed = 1;

    if (opt1_jump_cleanup(fn, &st)) {
        changed = 1;
        if (rep) {
            rep->jumps_removed += st.jumps_removed;
            /* unreachable/labels already partly counted */
        }
    }
    return changed;
}

/* ---------- public API ---------- */

static int count_instrs(const TacProgram *prog) {
    int i, n = 0;
    for (i = 0; i < prog->func_count; i++)
        n += prog->funcs[i].instr_count;
    return n;
}

static void append_cfg_dump(OptReport *rep, TacProgram *prog) {
    Cfg cfg;
    int i;
    char buf[4096];
    size_t cap = 8192, len = 0;
    char *text = (char *)malloc(cap);
    if (!text) return;
    text[0] = '\0';
    cfg_init(&cfg);
    for (i = 0; i < prog->func_count; i++) {
        cfg_build(&prog->funcs[i], &cfg);
        {
            int bi, s;
            int n = snprintf(buf, sizeof(buf), "function %s\n",
                             prog->funcs[i].name);
            if (len + (size_t)n + 1 > cap) {
                cap *= 2;
                text = (char *)realloc(text, cap);
            }
            memcpy(text + len, buf, (size_t)n);
            len += (size_t)n;
            text[len] = '\0';
            for (bi = 0; bi < cfg.nblocks; bi++) {
                BasicBlock *b = &cfg.blocks[bi];
                n = snprintf(buf, sizeof(buf), "  B%d: %d-%d  -> ",
                             b->id, b->first_idx, b->last_idx);
                if (b->succ_count == 0)
                    n += snprintf(buf + n, sizeof(buf) - (size_t)n, "(none)\n");
                else {
                    for (s = 0; s < b->succ_count; s++) {
                        if (s) n += snprintf(buf + n, sizeof(buf) - (size_t)n, ", ");
                        n += snprintf(buf + n, sizeof(buf) - (size_t)n, "B%d",
                                      b->succ[s]);
                    }
                    n += snprintf(buf + n, sizeof(buf) - (size_t)n, "\n");
                }
                if (len + (size_t)n + 1 > cap) {
                    cap *= 2;
                    text = (char *)realloc(text, cap);
                }
                memcpy(text + len, buf, (size_t)n);
                len += (size_t)n;
                text[len] = '\0';
            }
            if (len + 2 > cap) {
                cap *= 2;
                text = (char *)realloc(text, cap);
            }
            text[len++] = '\n';
            text[len] = '\0';
        }
    }
    cfg_free(&cfg);
    free(rep->cfg_text);
    rep->cfg_text = text;
}

void opt2_run(TacProgram *prog, OptReport *report) {
    int round, fi, changed;
    OptReport local;
    if (!report) {
        opt_report_init(&local);
        report = &local;
    }

    for (round = 0; round < 10; round++) {
        changed = 0;
        for (fi = 0; fi < prog->func_count; fi++) {
            if (optimizer1_function(&prog->funcs[fi], prog, report))
                changed = 1;
        }
        if (round == 0)
            report->instr_after_opt1_local = count_instrs(prog);

        for (fi = 0; fi < prog->func_count; fi++) {
            if (optimizer2_function(&prog->funcs[fi], prog, report))
                changed = 1;
        }
        if (round == 0)
            report->instr_after_opt2_once = count_instrs(prog);

        report->rounds = round + 1;
        if (!changed) break;
    }

    report->instr_final = count_instrs(prog);
    append_cfg_dump(report, prog);

    if (report == &local)
        opt_report_free(&local);
}

int opt_copy_propagation(TacFunction *fn) {
    /* standalone stub: needs program for globals — no-op without prog */
    (void)fn;
    return 0;
}

int opt_constant_folding(TacFunction *fn) {
    OptStats st;
    memset(&st, 0, sizeof(st));
    return opt1_fold_and_algebra(fn, &st);
}

int opt_dead_code_elimination(TacFunction *fn) {
    (void)fn;
    return 0;
}
