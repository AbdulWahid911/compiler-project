#include "lexer.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *src;
    const char *filename;
    size_t pos;
    size_t len;
    int line;
    int col;
    Arena *arena;
    DiagList *diags;
} Lexer;

typedef struct {
    const char *text;
    TokenType type;
} KeywordEntry;

/* Sorted alphabetically for bsearch. */
static const KeywordEntry KEYWORDS[] = {
    {"adad", TOK_ADAD},
    {"agar", TOK_AGAR},
    {"asal", TOK_ASAL},
    {"ashariya", TOK_ASHARIYA},
    {"dohrao", TOK_DOHRAO},
    {"ghalat", TOK_GHALAT},
    {"harf", TOK_HARF},
    {"jabtak", TOK_JABTAK},
    {"jari", TOK_JARI},
    {"karo", TOK_KARO},
    {"khali", TOK_KHALI},
    {"likho", TOK_LIKHO},
    {"magar", TOK_MAGAR},
    {"mantiqi", TOK_MANTIQI},
    {"mustaqil", TOK_MUSTAQIL},
    {"parho", TOK_PARHO},
    {"roko", TOK_ROKO},
    {"sahi", TOK_SAHI},
    {"wapas", TOK_WAPAS},
};

static int keyword_cmp(const void *a, const void *b) {
    const char *key = (const char *)a;
    const KeywordEntry *ent = (const KeywordEntry *)b;
    return strcmp(key, ent->text);
}

static TokenType lookup_keyword(const char *text) {
    const KeywordEntry *e = (const KeywordEntry *)bsearch(
        text, KEYWORDS, sizeof(KEYWORDS) / sizeof(KEYWORDS[0]),
        sizeof(KeywordEntry), keyword_cmp);
    return e ? e->type : TOK_IDENTIFIER;
}

static SourceLoc loc_here(const Lexer *lx) {
    SourceLoc loc;
    loc.file = lx->filename;
    loc.line = lx->line;
    loc.col = lx->col;
    return loc;
}

static int lx_peek(const Lexer *lx) {
    if (lx->pos >= lx->len) return 0;
    return (unsigned char)lx->src[lx->pos];
}

static int lx_peek_at(const Lexer *lx, size_t n) {
    if (lx->pos + n >= lx->len) return 0;
    return (unsigned char)lx->src[lx->pos + n];
}

static int lx_advance(Lexer *lx) {
    if (lx->pos >= lx->len) return 0;
    int c = (unsigned char)lx->src[lx->pos++];
    if (c == '\n') {
        lx->line++;
        lx->col = 1;
    } else {
        lx->col++;
    }
    return c;
}

static void lx_error(Lexer *lx, SourceLoc loc, const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    diag_list_push(lx->diags, DIAG_ERROR, loc, buf);
}

static void skip_whitespace_and_comments(Lexer *lx) {
    for (;;) {
        int c = lx_peek(lx);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            lx_advance(lx);
            continue;
        }
        if (c == '/' && lx_peek_at(lx, 1) == '/') {
            while (lx_peek(lx) && lx_peek(lx) != '\n') lx_advance(lx);
            continue;
        }
        if (c == '/' && lx_peek_at(lx, 1) == '*') {
            SourceLoc start = loc_here(lx);
            lx_advance(lx);
            lx_advance(lx);
            int closed = 0;
            while (lx_peek(lx)) {
                if (lx_peek(lx) == '*' && lx_peek_at(lx, 1) == '/') {
                    lx_advance(lx);
                    lx_advance(lx);
                    closed = 1;
                    break;
                }
                lx_advance(lx);
            }
            if (!closed) {
                lx_error(lx, start, "unterminated block comment");
            }
            continue;
        }
        break;
    }
}

static int decode_escape(Lexer *lx, SourceLoc loc, int in_string, char *out) {
    int c = lx_advance(lx);
    if (!c) {
        lx_error(lx, loc, in_string ? "unterminated string literal"
                                    : "unterminated character literal");
        return 0;
    }
    switch (c) {
    case 'n': *out = '\n'; return 1;
    case 't': *out = '\t'; return 1;
    case '0': *out = '\0'; return 1;
    case '\\': *out = '\\'; return 1;
    case '\'': *out = '\''; return 1;
    case '"': *out = '"'; return 1;
    default:
        lx_error(lx, loc, "invalid escape sequence");
        *out = (char)c;
        return 1;
    }
}

static void lex_string(Lexer *lx, TokenList *out) {
    SourceLoc loc = loc_here(lx);
    size_t start = lx->pos;
    lx_advance(lx); /* " */

    char decoded[4096];
    size_t dlen = 0;
    int ok = 1;

    while (lx_peek(lx) && lx_peek(lx) != '"' && lx_peek(lx) != '\n') {
        char ch;
        if (lx_peek(lx) == '\\') {
            SourceLoc el = loc_here(lx);
            lx_advance(lx);
            if (!decode_escape(lx, el, 1, &ch)) {
                ok = 0;
                break;
            }
        } else {
            ch = (char)lx_advance(lx);
        }
        if (dlen + 1 < sizeof(decoded)) decoded[dlen++] = ch;
    }

    if (lx_peek(lx) == '"') {
        lx_advance(lx);
    } else if (ok) {
        lx_error(lx, loc, "unterminated string literal");
        ok = 0;
    }

    if (!ok) return;

    size_t raw_len = lx->pos - start;
    Token tok;
    memset(&tok, 0, sizeof(tok));
    tok.type = TOK_STRING_LITERAL;
    tok.lexeme = xstrndup(lx->arena, lx->src + start, raw_len);
    tok.value.string_val = xstrndup(lx->arena, decoded, dlen);
    tok.loc = loc;
    token_list_push(out, tok);
}

static void lex_char(Lexer *lx, TokenList *out) {
    SourceLoc loc = loc_here(lx);
    size_t start = lx->pos;
    lx_advance(lx); /* ' */

    char value = 0;
    int count = 0;
    int ok = 1;

    if (!lx_peek(lx) || lx_peek(lx) == '\n') {
        lx_error(lx, loc, "unterminated character literal");
        return;
    }

    if (lx_peek(lx) == '\'') {
        lx_error(lx, loc, "empty character literal");
        lx_advance(lx);
        return;
    }

    if (lx_peek(lx) == '\\') {
        SourceLoc el = loc_here(lx);
        lx_advance(lx);
        if (!decode_escape(lx, el, 0, &value)) return;
        count = 1;
    } else {
        value = (char)lx_advance(lx);
        count = 1;
    }

    /* Extra characters before closing quote => multi-char error. */
    while (lx_peek(lx) && lx_peek(lx) != '\'' && lx_peek(lx) != '\n') {
        count++;
        lx_advance(lx);
        ok = 0;
    }

    if (lx_peek(lx) == '\'') {
        lx_advance(lx);
    } else {
        lx_error(lx, loc, "unterminated character literal");
        return;
    }

    if (!ok || count != 1) {
        lx_error(lx, loc, "invalid character literal");
        return;
    }

    size_t raw_len = lx->pos - start;
    Token tok;
    memset(&tok, 0, sizeof(tok));
    tok.type = TOK_CHAR_LITERAL;
    tok.lexeme = xstrndup(lx->arena, lx->src + start, raw_len);
    tok.value.char_val = value;
    tok.loc = loc;
    token_list_push(out, tok);
}

static void lex_number(Lexer *lx, TokenList *out) {
    SourceLoc loc = loc_here(lx);
    size_t start = lx->pos;

    while (isdigit(lx_peek(lx))) lx_advance(lx);

    if (lx_peek(lx) == '.') {
        if (!isdigit(lx_peek_at(lx, 1))) {
            /* Trailing dot: malformed float. Consume '.' then stop. */
            lx_advance(lx);
            size_t raw_len = lx->pos - start;
            char *raw = xstrndup(lx->arena, lx->src + start, raw_len);
            lx_error(lx, loc, "malformed float literal '%s'", raw ? raw : "");
            return;
        }
        lx_advance(lx); /* . */
        while (isdigit(lx_peek(lx))) lx_advance(lx);

        if (isalpha(lx_peek(lx)) || lx_peek(lx) == '_') {
            while (isalnum(lx_peek(lx)) || lx_peek(lx) == '_') lx_advance(lx);
            size_t raw_len = lx->pos - start;
            char *raw = xstrndup(lx->arena, lx->src + start, raw_len);
            lx_error(lx, loc, "malformed number '%s'", raw ? raw : "");
            return;
        }

        size_t raw_len = lx->pos - start;
        char *raw = xstrndup(lx->arena, lx->src + start, raw_len);
        Token tok;
        memset(&tok, 0, sizeof(tok));
        tok.type = TOK_FLOAT_LITERAL;
        tok.lexeme = raw;
        tok.value.float_val = atof(raw);
        tok.loc = loc;
        token_list_push(out, tok);
        return;
    }

    if (isalpha(lx_peek(lx)) || lx_peek(lx) == '_') {
        while (isalnum(lx_peek(lx)) || lx_peek(lx) == '_') lx_advance(lx);
        size_t raw_len = lx->pos - start;
        char *raw = xstrndup(lx->arena, lx->src + start, raw_len);
        lx_error(lx, loc, "malformed number '%s'", raw ? raw : "");
        return;
    }

    size_t raw_len = lx->pos - start;
    char *raw = xstrndup(lx->arena, lx->src + start, raw_len);

    errno = 0;
    long v = strtol(raw, NULL, 10);
    if (errno == ERANGE || v > (long)INT_MAX || v < (long)INT_MIN) {
        lx_error(lx, loc, "integer literal '%s' out of 32-bit range", raw);
        return;
    }

    Token tok;
    memset(&tok, 0, sizeof(tok));
    tok.type = TOK_INT_LITERAL;
    tok.lexeme = raw;
    tok.value.int_val = (int)v;
    tok.loc = loc;
    token_list_push(out, tok);
}

static void lex_ident_or_keyword(Lexer *lx, TokenList *out) {
    SourceLoc loc = loc_here(lx);
    size_t start = lx->pos;
    lx_advance(lx);
    while (isalnum(lx_peek(lx)) || lx_peek(lx) == '_') lx_advance(lx);

    size_t raw_len = lx->pos - start;
    char *raw = xstrndup(lx->arena, lx->src + start, raw_len);

    Token tok;
    memset(&tok, 0, sizeof(tok));
    tok.type = lookup_keyword(raw);
    tok.lexeme = raw;
    tok.loc = loc;
    if (tok.type == TOK_SAHI) tok.value.int_val = 1;
    if (tok.type == TOK_GHALAT) tok.value.int_val = 0;
    token_list_push(out, tok);
}

static void emit_op(Lexer *lx, TokenList *out, TokenType type, size_t nchars) {
    SourceLoc loc = loc_here(lx);
    size_t start = lx->pos;
    size_t i;
    for (i = 0; i < nchars; i++) lx_advance(lx);
    Token tok;
    memset(&tok, 0, sizeof(tok));
    tok.type = type;
    tok.lexeme = xstrndup(lx->arena, lx->src + start, nchars);
    tok.loc = loc;
    token_list_push(out, tok);
}

static void lex_operator(Lexer *lx, TokenList *out) {
    int c = lx_peek(lx);
    int n = lx_peek_at(lx, 1);

    if (c == '+' && n == '+') { emit_op(lx, out, TOK_PLUSPLUS, 2); return; }
    if (c == '-' && n == '-') { emit_op(lx, out, TOK_MINUSMINUS, 2); return; }
    if (c == '+' && n == '=') { emit_op(lx, out, TOK_PLUS_ASSIGN, 2); return; }
    if (c == '-' && n == '=') { emit_op(lx, out, TOK_MINUS_ASSIGN, 2); return; }
    if (c == '*' && n == '=') { emit_op(lx, out, TOK_STAR_ASSIGN, 2); return; }
    if (c == '/' && n == '=') { emit_op(lx, out, TOK_SLASH_ASSIGN, 2); return; }
    if (c == '=' && n == '=') { emit_op(lx, out, TOK_EQ, 2); return; }
    if (c == '!' && n == '=') { emit_op(lx, out, TOK_NE, 2); return; }
    if (c == '<' && n == '=') { emit_op(lx, out, TOK_LE, 2); return; }
    if (c == '>' && n == '=') { emit_op(lx, out, TOK_GE, 2); return; }
    if (c == '&' && n == '&') { emit_op(lx, out, TOK_AND, 2); return; }
    if (c == '|' && n == '|') { emit_op(lx, out, TOK_OR, 2); return; }

    if (c == '&' || c == '|') {
        SourceLoc loc = loc_here(lx);
        lx_error(lx, loc, "illegal character '%c' (did you mean '%c%c'?)", c, c, c);
        lx_advance(lx);
        return;
    }

    TokenType type = TOK_ERROR;
    switch (c) {
    case '+': type = TOK_PLUS; break;
    case '-': type = TOK_MINUS; break;
    case '*': type = TOK_STAR; break;
    case '/': type = TOK_SLASH; break;
    case '%': type = TOK_PERCENT; break;
    case '=': type = TOK_ASSIGN; break;
    case '<': type = TOK_LT; break;
    case '>': type = TOK_GT; break;
    case '!': type = TOK_NOT; break;
    case '(': type = TOK_LPAREN; break;
    case ')': type = TOK_RPAREN; break;
    case '{': type = TOK_LBRACE; break;
    case '}': type = TOK_RBRACE; break;
    case '[': type = TOK_LBRACKET; break;
    case ']': type = TOK_RBRACKET; break;
    case ';': type = TOK_SEMI; break;
    case ',': type = TOK_COMMA; break;
    default: break;
    }

    if (type == TOK_ERROR) {
        SourceLoc loc = loc_here(lx);
        lx_error(lx, loc, "illegal character '%c'", c);
        lx_advance(lx);
        return;
    }
    emit_op(lx, out, type, 1);
}

void lexer_tokenize(const char *source, const char *filename,
                    Arena *arena, TokenList *out, DiagList *diags) {
    Lexer lx;
    lx.src = source ? source : "";
    lx.filename = filename ? filename : "<input>";
    lx.pos = 0;
    lx.len = strlen(lx.src);
    lx.line = 1;
    lx.col = 1;
    lx.arena = arena;
    lx.diags = diags;

    token_list_init(out);

    while (lx.pos < lx.len) {
        skip_whitespace_and_comments(&lx);
        if (lx.pos >= lx.len) break;

        int c = lx_peek(&lx);
        if (c == '"') {
            lex_string(&lx, out);
        } else if (c == '\'') {
            lex_char(&lx, out);
        } else if (isdigit(c)) {
            lex_number(&lx, out);
        } else if (c == '.' && isdigit(lx_peek_at(&lx, 1))) {
            /* Leading-dot float is illegal. */
            SourceLoc loc = loc_here(&lx);
            size_t start = lx.pos;
            lx_advance(&lx);
            while (isdigit(lx_peek(&lx))) lx_advance(&lx);
            char *raw = xstrndup(arena, lx.src + start, lx.pos - start);
            lx_error(&lx, loc, "malformed float literal '%s'", raw ? raw : "");
        } else if (isalpha(c) || c == '_') {
            lex_ident_or_keyword(&lx, out);
        } else {
            lex_operator(&lx, out);
        }
    }

    Token eof;
    memset(&eof, 0, sizeof(eof));
    eof.type = TOK_EOF;
    eof.lexeme = "";
    eof.loc.file = lx.filename;
    eof.loc.line = lx.line;
    eof.loc.col = lx.col;
    token_list_push(out, eof);
}

void lexer_write_tokens(const TokenList *tokens, FILE *f) {
    size_t i;
    fprintf(f, "# CITU TOKENS v1\n");
    for (i = 0; i < tokens->count; i++) {
        const Token *t = &tokens->items[i];
        if (t->type == TOK_EOF) continue;
        fprintf(f, "%d\t%d\t%s\t%s\n",
                t->loc.line, t->loc.col, token_type_name(t->type),
                t->lexeme ? t->lexeme : "");
    }
}
