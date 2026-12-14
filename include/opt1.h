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

#endif /* CITU_OPT1_H */
