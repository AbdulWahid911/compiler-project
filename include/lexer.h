#ifndef CITU_LEXER_H
#define CITU_LEXER_H

#include "common.h"
#include "token.h"
#include <stdio.h>

/* Lexical errors are reported to diags; TOK_ERROR is never pushed to out. */
void lexer_tokenize(const char *source, const char *filename,
                   Arena *arena, TokenList *out, DiagList *diags);
void lexer_write_tokens(const TokenList *tokens, FILE *f);

#endif /* CITU_LEXER_H */
