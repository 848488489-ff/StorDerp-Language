#ifndef STORDERP_LEXER_H
#define STORDERP_LEXER_H

#include "common.h"

typedef enum {
    T_EOF, T_NUM, T_STR, T_IDENT, T_VAR,
    T_WHEN, T_ELSE, T_LOOP, T_EACH, T_IN, T_FUNC, T_GIVE, T_STOP, T_SKIP,
    T_TRUE, T_FALSE, T_NIL,
    T_BANG, T_ASSIGN,
    T_ADD, T_SUB, T_MUL, T_DIV, T_MOD,
    T_EQ, T_NE, T_LT, T_LE, T_GT, T_GE,
    T_AND, T_OR, T_NOT,
    T_LPAREN, T_RPAREN, T_LBRACK, T_RBRACK, T_LBRACE, T_RBRACE,
    T_COMMA, T_SEMI
} TokType;

typedef struct { TokType type; double num; char *str; int line; } Token;
typedef struct { Token *toks; int n, cap; } Lexer;

void lex(Lexer *lx, const char *src);

#endif
