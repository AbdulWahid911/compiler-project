#ifndef CITU_BACKEND_X64_H
#define CITU_BACKEND_X64_H

#include "ir.h"
#include <stdio.h>

/* Write NASM Win64 assembly for the program to f. */
void backend_generate(const TacProgram *prog, FILE *f);

#endif /* CITU_BACKEND_X64_H */
