#ifndef CITU_CODEGEN_H
#define CITU_CODEGEN_H

#include "ast.h"
#include "common.h"
#include "ir.h"
#include <stdio.h>

void codegen_generate(Node *program, Arena *arena, TacProgram *out);
void tac_write_text(const TacProgram *prog, FILE *f);
void tac_write_opt1_text(const TacProgram *prog, FILE *f);
void tac_write_opt2_text(const TacProgram *prog, FILE *f);

#endif /* CITU_CODEGEN_H */
