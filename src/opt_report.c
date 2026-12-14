#include "opt2.h"

#include <stdlib.h>
#include <string.h>

void opt_report_init(OptReport *r) {
    memset(r, 0, sizeof(*r));
}

void opt_report_free(OptReport *r) {
    free(r->cfg_text);
    r->cfg_text = NULL;
}

void opt_report_write(const OptReport *r, FILE *f) {
    int saved, pct;

    fprintf(f, "# CITU OPT REPORT v1\n");
    fprintf(f, "file: %s\n", r->file[0] ? r->file : "?");
    fprintf(f, "rounds: %d\n\n", r->rounds);

    fprintf(f, "pass                        fired\n");
    fprintf(f, "constant folding            %d\n", r->folded);
    fprintf(f, "algebra                     %d\n", r->algebra);
    fprintf(f, "temp merge                  %d\n", r->merged);
    fprintf(f, "copy propagation            %d\n", r->copy_prop);
    fprintf(f, "constant propagation        %d\n", r->const_prop);
    fprintf(f, "common subexpression        %d\n", r->cse);
    fprintf(f, "dead code (instructions)    %d\n", r->dce_instr);
    fprintf(f, "dead locals removed         %d\n", r->dead_locals);
    fprintf(f, "unreachable blocks          %d\n", r->unreachable_blocks);
    fprintf(f, "jumps removed               %d\n\n", r->jumps_removed);

    saved = r->instr_orig - r->instr_final;
    if (r->instr_orig > 0)
        pct = (saved * 100) / r->instr_orig;
    else
        pct = 0;
    fprintf(f, "instructions: %d -> %d   (%s%d%%)\n",
            r->instr_orig, r->instr_final,
            saved >= 0 ? "-" : "+", pct >= 0 ? pct : -pct);
    fprintf(f, "  after opt1:          %d\n", r->instr_after_opt1);
    fprintf(f, "  after Optimizer 1:   %d\n", r->instr_after_opt1_local);
    fprintf(f, "  after Optimizer 2:   %d\n\n", r->instr_after_opt2_once);

    if (r->cfg_text)
        fputs(r->cfg_text, f);
}
