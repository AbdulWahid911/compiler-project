#ifndef CITU_SEMANTIC_H
#define CITU_SEMANTIC_H

#include "ast.h"
#include "common.h"
#include "symtab.h"
#include <stdbool.h>

bool semantic_analyze(Node *program, Arena *arena, SymbolTable *symtab, DiagList *diags);

#endif /* CITU_SEMANTIC_H */
