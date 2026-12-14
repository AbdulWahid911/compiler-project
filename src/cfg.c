#include "cfg.h"

#include <stdlib.h>
#include <string.h>

void cfg_init(Cfg *cfg) {
    cfg->blocks = NULL;
    cfg->nblocks = 0;
    cfg->capacity = 0;
}

void cfg_free(Cfg *cfg) {
    free(cfg->blocks);
    cfg->blocks = NULL;
    cfg->nblocks = 0;
    cfg->capacity = 0;
}

static int is_jump(TacOp op) {
    return op == TAC_GOTO || op == TAC_IF_FALSE || op == TAC_IF_TRUE ||
           op == TAC_RET;
}

static void add_block(Cfg *cfg, int first, int last) {
    BasicBlock *b;
    if (cfg->nblocks >= cfg->capacity) {
        int nc = cfg->capacity ? cfg->capacity * 2 : 16;
        BasicBlock *nb = (BasicBlock *)realloc(cfg->blocks,
                                              sizeof(BasicBlock) * (size_t)nc);
        if (!nb) return;
        cfg->blocks = nb;
        cfg->capacity = nc;
    }
    b = &cfg->blocks[cfg->nblocks];
    memset(b, 0, sizeof(*b));
    b->id = cfg->nblocks;
    b->first_idx = first;
    b->last_idx = last;
    b->succ_count = 0;
    b->pred_count = 0;
    cfg->nblocks++;
}

int cfg_block_for_label(const Cfg *cfg, const TacFunction *fn, int label_id) {
    int i;
    for (i = 0; i < cfg->nblocks; i++) {
        int idx = cfg->blocks[i].first_idx;
        if (idx < fn->instr_count &&
            fn->instrs[idx].op == TAC_LABEL &&
            fn->instrs[idx].result.kind == TOP_LABEL &&
            fn->instrs[idx].result.u.label_id == label_id)
            return i;
    }
    return -1;
}

static void add_succ(BasicBlock *b, int s) {
    int i;
    if (s < 0) return;
    for (i = 0; i < b->succ_count; i++)
        if (b->succ[i] == s) return;
    if (b->succ_count < 2)
        b->succ[b->succ_count++] = s;
}

static void add_pred(BasicBlock *b, int p) {
    int i;
    if (p < 0) return;
    for (i = 0; i < b->pred_count; i++)
        if (b->pred[i] == p) return;
    if (b->pred_count < BB_MAX_PRED)
        b->pred[b->pred_count++] = p;
}

int cfg_build(TacFunction *fn, Cfg *cfg) {
    int n = fn->instr_count;
    unsigned char *leader;
    int i, start, bi;

    cfg_free(cfg);
    cfg_init(cfg);
    if (n <= 0) return 0;

    leader = (unsigned char *)calloc((size_t)n, 1);
    if (!leader) return 0;

    leader[0] = 1;
    for (i = 0; i < n; i++) {
        TacOp op = fn->instrs[i].op;
        if (op == TAC_LABEL)
            leader[i] = 1;
        if (is_jump(op) && i + 1 < n)
            leader[i + 1] = 1;
    }

    start = 0;
    for (i = 1; i < n; i++) {
        if (leader[i]) {
            add_block(cfg, start, i - 1);
            start = i;
        }
    }
    add_block(cfg, start, n - 1);
    free(leader);

    /* successors */
    for (bi = 0; bi < cfg->nblocks; bi++) {
        BasicBlock *b = &cfg->blocks[bi];
        TacInstr *last = &fn->instrs[b->last_idx];
        int fall = bi + 1 < cfg->nblocks ? bi + 1 : -1;

        if (last->op == TAC_GOTO) {
            int lab = last->result.u.label_id;
            add_succ(b, cfg_block_for_label(cfg, fn, lab));
        } else if (last->op == TAC_IF_FALSE || last->op == TAC_IF_TRUE) {
            int lab = last->result.u.label_id;
            add_succ(b, cfg_block_for_label(cfg, fn, lab));
            add_succ(b, fall);
        } else if (last->op == TAC_RET) {
            /* no successors */
        } else {
            add_succ(b, fall);
        }
    }

    /* predecessors */
    for (bi = 0; bi < cfg->nblocks; bi++) {
        BasicBlock *b = &cfg->blocks[bi];
        int s;
        for (s = 0; s < b->succ_count; s++)
            add_pred(&cfg->blocks[b->succ[s]], bi);
    }

    return cfg->nblocks;
}

void cfg_print_function(const Cfg *cfg, const char *fname, FILE *f) {
    int i, s;
    fprintf(f, "function %s\n", fname ? fname : "?");
    for (i = 0; i < cfg->nblocks; i++) {
        const BasicBlock *b = &cfg->blocks[i];
        fprintf(f, "  B%d: %d-%d  -> ", b->id, b->first_idx, b->last_idx);
        if (b->succ_count == 0) {
            fputs("(none)\n", f);
        } else {
            for (s = 0; s < b->succ_count; s++) {
                if (s) fputs(", ", f);
                fprintf(f, "B%d", b->succ[s]);
            }
            fputs("\n", f);
        }
    }
}
