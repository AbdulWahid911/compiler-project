#ifndef CITU_CFG_H
#define CITU_CFG_H

#include "ir.h"
#include <stdio.h>

typedef struct Cfg {
    BasicBlock *blocks;
    int nblocks;
    int capacity;
} Cfg;

void cfg_init(Cfg *cfg);
void cfg_free(Cfg *cfg);

/* Build leaders / blocks / succ / pred for one function. */
int cfg_build(TacFunction *fn, Cfg *cfg);

/* Block index that starts with label Ln, or -1. */
int cfg_block_for_label(const Cfg *cfg, const TacFunction *fn, int label_id);

void cfg_print_function(const Cfg *cfg, const char *fname, FILE *f);

#endif /* CITU_CFG_H */
