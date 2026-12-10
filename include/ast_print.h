#ifndef CITU_AST_PRINT_H
#define CITU_AST_PRINT_H

#include "ast.h"
#include <stdio.h>

void ast_write_text(const Node *root, FILE *f);
void ast_write_typed_text(const Node *root, FILE *f);

#endif /* CITU_AST_PRINT_H */
