#ifndef CITU_OPT1_H
#define CITU_OPT1_H

#include "ir.h"

typedef struct OptStats {
    int folded;
    int algebra;
    int merged;
    int jumps_removed;
    int unreachable;
    int labels_removed;
} OptStats;

void opt1_run(TacProgram *prog, OptStats *stats);

/* Helpers reused by opt2 (one sweep each; return 1 if anything changed). */
int opt1_fold_and_algebra(TacFunction *fn, OptStats *st);
int opt1_jump_cleanup(TacFunction *fn, OptStats *st);

#endif /* CITU_OPT1_H */
