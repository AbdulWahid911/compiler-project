#ifndef CITU_PARSER_H
#define CITU_PARSER_H

#include "ast.h"
#include "common.h"
#include "token.h"

Node *parser_parse(const TokenList *tokens, Arena *arena, DiagList *diags);

#endif /* CITU_PARSER_H */
