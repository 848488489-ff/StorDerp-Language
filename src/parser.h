#ifndef STORDERP_PARSER_H
#define STORDERP_PARSER_H

#include "lexer.h"

typedef struct Expr Expr;
typedef struct Stmt Stmt;

typedef enum { E_NUM, E_STR, E_BOOL, E_NIL, E_ARR, E_VAR, E_BIN, E_UN, E_CALL, E_INDEX } EK;
typedef enum { A_ADD, A_SUB, A_MUL, A_DIV, A_MOD,
               A_EQ, A_NE, A_LT, A_LE, A_GT, A_GE,
               A_AND, A_OR, A_NOT, A_NEG } Op;

struct Expr {
    EK kind; int line;
    union {
        double num;
        char *str;
        int b;
        struct { Expr **v; int n; } arr;
        char *var;
        struct { Op op; Expr *l, *r; } bin;
        struct { Op op; Expr *e; } un;
        struct { char *name; Expr **args; int nargs; } call;
        struct { Expr *obj, *idx; } index;
    } as;
};

typedef enum { S_DEF, S_ASSIGN, S_EXPR, S_IF, S_WHILE, S_EACH, S_FUNC, S_RETURN, S_BREAK, S_CONTINUE, S_BLOCK } SK;

struct Stmt {
    SK kind; int line;
    union {
        struct { char *name; Expr *expr; } def;
        struct { Expr *expr; char *name; } assign;
        Expr *expr;
        struct { Expr *cond; Stmt *then, *els; } ifs;
        struct { Expr *cond; Stmt *body; } wh;
        struct { char *var; Expr *iter; Stmt *body; } each;
        struct { char *name; char **params; int nparams; Stmt *body; } fn;
        struct { Expr *val; } ret;
        struct { Stmt **v; int n; } block;
    } as;
};

typedef struct { Token *toks; int n; int pos; } Parser;

Stmt **parse_program(Parser *p, int *count);

#endif
