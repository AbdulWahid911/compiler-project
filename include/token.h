#ifndef CITU_TOKEN_H
#define CITU_TOKEN_H

#include "common.h"

typedef enum TokenType {
    /* Keywords */
    TOK_ADAD,
    TOK_ASHARIYA,
    TOK_HARF,
    TOK_MANTIQI,
    TOK_KHALI,
    TOK_MUSTAQIL,
    TOK_AGAR,
    TOK_MAGAR,
    TOK_JABTAK,
    TOK_DOHRAO,
    TOK_KARO,
    TOK_ROKO,
    TOK_JARI,
    TOK_WAPAS,
    TOK_LIKHO,
    TOK_PARHO,
    TOK_SAHI,
    TOK_GHALAT,
    TOK_ASAL,

    /* Literals and identifier */
    TOK_IDENTIFIER,
    TOK_INT_LITERAL,
    TOK_FLOAT_LITERAL,
    TOK_CHAR_LITERAL,
    TOK_STRING_LITERAL,

    /* Operators and punctuation */
    TOK_PLUS,          /* +   */
    TOK_MINUS,         /* -   */
    TOK_STAR,          /* *   */
    TOK_SLASH,         /* /   */
    TOK_PERCENT,       /* %   */
    TOK_ASSIGN,        /* =   */
    TOK_EQ,            /* ==  */
    TOK_NE,            /* !=  */
    TOK_LT,            /* <   */
    TOK_LE,            /* <=  */
    TOK_GT,            /* >   */
    TOK_GE,            /* >=  */
    TOK_AND,           /* &&  */
    TOK_OR,            /* ||  */
    TOK_NOT,           /* !   */
    TOK_PLUSPLUS,      /* ++  */
    TOK_MINUSMINUS,    /* --  */
    TOK_PLUS_ASSIGN,   /* +=  */
    TOK_MINUS_ASSIGN,  /* -=  */
    TOK_STAR_ASSIGN,   /* *=  */
    TOK_SLASH_ASSIGN,  /* /=  */
    TOK_LPAREN,        /* (   */
    TOK_RPAREN,        /* )   */
    TOK_LBRACE,        /* {   */
    TOK_RBRACE,        /* }   */
    TOK_LBRACKET,      /* [   */
    TOK_RBRACKET,      /* ]   */
    TOK_SEMI,          /* ;   */
    TOK_COMMA,         /* ,   */

    TOK_EOF,
    TOK_ERROR
} TokenType;

typedef struct Token {
    TokenType type;
    const char *lexeme;   /* points into source or arena */
    union {
        int    int_val;
        double float_val;
        char   char_val;
        char  *string_val;
    } value;
    SourceLoc loc;
} Token;

typedef struct TokenList {
    Token *items;
    size_t count;
    size_t capacity;
} TokenList;

void token_list_init(TokenList *list);
void token_list_push(TokenList *list, Token tok);
void token_list_free(TokenList *list);
const char *token_type_name(TokenType t);

#endif /* CITU_TOKEN_H */
