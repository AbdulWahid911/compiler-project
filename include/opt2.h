#ifndef CITU_OPT2_H
#define CITU_OPT2_H

#include "ir.h"
#include "opt1.h"
#include <stdio.h>

typedef struct OptReport {
    char file[256];
    int rounds;
    int folded;
    int algebra;
    int merged;
    int copy_prop;
    int const_prop;
    int cse;
    int dce_instr;
    int dead_locals;
    int unreachable_blocks;
    int jumps_removed;
    int instr_orig;
    int instr_after_opt1;
    int instr_after_opt1_local; /* after first Optimizer 1 pass */
    int instr_after_opt2_once;  /* after first Optimizer 2 pass */
    int instr_final;
    char *cfg_text; /* malloc'd CFG dump for the report */
} OptReport;

void opt_report_init(OptReport *r);
void opt_report_free(OptReport *r);
void opt_report_write(const OptReport *r, FILE *f);

/* Runs opt1 once (if not already applied by caller), then Optimizer 1+2
   until stable. Caller usually runs opt1 first and sets instr counts. */
void opt2_run(TacProgram *prog, OptReport *report);

int opt_copy_propagation(TacFunction *fn);
int opt_constant_folding(TacFunction *fn);
int opt_dead_code_elimination(TacFunction *fn);

#endif /* CITU_OPT2_H */
