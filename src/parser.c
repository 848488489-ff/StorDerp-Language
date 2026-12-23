#include "parser.h"

static Token *p_peek(Parser *p) { return &p->toks[p->pos]; }
static Token *p_next(Parser *p) { return &p->toks[p->pos++]; }
static int p_check(Parser *p, TokType t) { return p->toks[p->pos].type == t; }
static void p_error(Parser *p, const char *msg) {
    fprintf(stderr, "StorDerp: parse error: %s (line %d)\n", msg, p->toks[p->pos].line);
    exit(1);
}
static Token *p_expect(Parser *p, TokType t, const char *what) {
    if (!p_check(p, t)) p_error(p, what);
    return p_next(p);
}
static void p_skip_semi(Parser *p) { if (p_check(p, T_SEMI)) p_next(p); }

static Expr *new_expr(EK k, int line) {
    Expr *e = xmalloc(sizeof(Expr));
    e->kind = k; e->line = line;
    return e;
}
static Stmt *new_stmt(SK k, int line) {
    Stmt *s = xmalloc(sizeof(Stmt));
    s->kind = k; s->line = line;
    return s;
}

static Expr *parse_expr(Parser *p);
static Stmt *parse_stmt(Parser *p);

static Expr *parse_primary(Parser *p) {
    Token *t = p_peek(p);
    if (t->type == T_NUM) { p_next(p); Expr *e = new_expr(E_NUM, t->line); e->as.num = t->num; return e; }
    if (t->type == T_STR) { p_next(p); Expr *e = new_expr(E_STR, t->line); e->as.str = t->str; return e; }
    if (t->type == T_TRUE || t->type == T_FALSE) {
        p_next(p); Expr *e = new_expr(E_BOOL, t->line); e->as.b = (t->type == T_TRUE); return e;
    }
    if (t->type == T_NIL) { p_next(p); return new_expr(E_NIL, t->line); }
    if (t->type == T_VAR) { p_next(p); Expr *e = new_expr(E_VAR, t->line); e->as.var = t->str; return e; }
    if (t->type == T_LBRACK) {
        p_next(p);
        Expr *e = new_expr(E_ARR, t->line);
        e->as.arr.v = NULL; e->as.arr.n = 0;
        int cap = 0;
        while (!p_check(p, T_RBRACK) && !p_check(p, T_EOF)) {
            Expr *item = parse_expr(p);
            if (e->as.arr.n + 1 > cap) {
                cap = cap ? cap * 2 : 4;
                e->as.arr.v = xrealloc(e->as.arr.v, cap * sizeof(Expr *));
            }
            e->as.arr.v[e->as.arr.n++] = item;
            if (p_check(p, T_COMMA)) p_next(p);
            else break;
        }
        p_expect(p, T_RBRACK, "expected ']'");
        return e;
    }
    if (t->type == T_LPAREN) {
        p_next(p);
        Expr *e = parse_expr(p);
        p_expect(p, T_RPAREN, "expected ')'");
        return e;
    }
    p_error(p, "expected expression");
    return NULL;
}

static Expr *parse_postfix_tail(Parser *p, Expr *e) {
    for (;;) {
        if (p_check(p, T_LBRACK)) {
            p_next(p);
            Expr *idx = parse_expr(p);
            p_expect(p, T_RBRACK, "expected ']'");
            Expr *n = new_expr(E_INDEX, e->line);
            n->as.index.obj = e;
            n->as.index.idx = idx;
            e = n;
        } else break;
    }
    return e;
}

static Expr *parse_postfix(Parser *p) {
    return parse_postfix_tail(p, parse_primary(p));
}

static Expr *parse_unary(Parser *p) {
    if (p_check(p, T_NOT)) {
        Token *t = p_next(p);
        Expr *e = new_expr(E_UN, t->line);
        e->as.un.op = A_NOT;
        e->as.un.e = parse_unary(p);
        return e;
    }
    if (p_check(p, T_SUB)) {
        Token *t = p_next(p);
        Expr *e = new_expr(E_UN, t->line);
        e->as.un.op = A_NEG;
        e->as.un.e = parse_unary(p);
        return e;
    }
    if (p_check(p, T_IDENT)) {
        Token *id = p_peek(p);
        if (p->toks[p->pos + 1].type == T_LPAREN) {
            p_next(p); p_next(p);
            Expr *e = new_expr(E_CALL, id->line);
            e->as.call.name = id->str;
            e->as.call.args = NULL; e->as.call.nargs = 0;
            int cap = 0;
            while (!p_check(p, T_RPAREN) && !p_check(p, T_EOF)) {
                Expr *a = parse_expr(p);
                if (e->as.call.nargs + 1 > cap) {
                    cap = cap ? cap * 2 : 4;
                    e->as.call.args = xrealloc(e->as.call.args, cap * sizeof(Expr *));
                }
                e->as.call.args[e->as.call.nargs++] = a;
                if (p_check(p, T_COMMA)) p_next(p);
                else break;
            }
            p_expect(p, T_RPAREN, "expected ')'");
            return parse_postfix_tail(p, e);
        }
        p_error(p, "bare identifier must be written as %name% or name(...)");
    }
    return parse_postfix(p);
}

static Op tok_to_op(TokType t) {
    switch (t) {
        case T_ADD: return A_ADD; case T_SUB: return A_SUB;
        case T_MUL: return A_MUL; case T_DIV: return A_DIV;
        case T_MOD: return A_MOD; case T_EQ: return A_EQ;
        case T_NE: return A_NE; case T_LT: return A_LT;
        case T_LE: return A_LE; case T_GT: return A_GT;
        case T_GE: return A_GE; case T_AND: return A_AND;
        case T_OR: return A_OR; default: return A_ADD;
    }
}
static int prec_of(TokType t) {
    switch (t) {
        case T_OR: return 1;
        case T_AND: return 2;
        case T_EQ: case T_NE: return 3;
        case T_LT: case T_LE: case T_GT: case T_GE: return 4;
        case T_ADD: case T_SUB: return 5;
        case T_MUL: case T_DIV: case T_MOD: return 6;
        default: return 0;
    }
}
static Expr *parse_binary(Parser *p, int min_prec) {
    Expr *left = parse_unary(p);
    for (;;) {
        int pr = prec_of(p_peek(p)->type);
        if (pr == 0 || pr < min_prec) break;
        Token *op = p_next(p);
        Expr *right = parse_binary(p, pr + 1);
        Expr *e = new_expr(E_BIN, op->line);
        e->as.bin.op = tok_to_op(op->type);
        e->as.bin.l = left;
        e->as.bin.r = right;
        left = e;
    }
    return left;
}
static Expr *parse_expr(Parser *p) { return parse_binary(p, 1); }

static Stmt *parse_block(Parser *p) {
    p_expect(p, T_LBRACE, "expected '{'");
    Stmt *s = new_stmt(S_BLOCK, p_peek(p)->line);
    s->as.block.v = NULL; s->as.block.n = 0;
    int cap = 0;
    while (!p_check(p, T_RBRACE) && !p_check(p, T_EOF)) {
        Stmt *st = parse_stmt(p);
        if (st) {
            if (s->as.block.n + 1 > cap) {
                cap = cap ? cap * 2 : 8;
                s->as.block.v = xrealloc(s->as.block.v, cap * sizeof(Stmt *));
            }
            s->as.block.v[s->as.block.n++] = st;
        }
    }
    p_expect(p, T_RBRACE, "expected '}'");
    return s;
}

static Stmt *parse_stmt(Parser *p) {
    Token *t = p_peek(p);
    if (t->type == T_WHEN) {
        p_next(p);
        p_expect(p, T_LPAREN, "expected '(' after when");
        Expr *cond = parse_expr(p);
        p_expect(p, T_RPAREN, "expected ')'");
        Stmt *then = parse_block(p);
        Stmt *els = NULL;
        if (p_check(p, T_ELSE)) {
            p_next(p);
            if (p_check(p, T_WHEN)) els = parse_stmt(p); /* else when (...) { ... } */
            else els = parse_block(p);
        }
        Stmt *s = new_stmt(S_IF, t->line);
        s->as.ifs.cond = cond; s->as.ifs.then = then; s->as.ifs.els = els;
        return s;
    }
    if (t->type == T_LOOP) {
        p_next(p);
        p_expect(p, T_LPAREN, "expected '(' after loop");
        Expr *cond = parse_expr(p);
        p_expect(p, T_RPAREN, "expected ')'");
        Stmt *body = parse_block(p);
        Stmt *s = new_stmt(S_WHILE, t->line);
        s->as.wh.cond = cond; s->as.wh.body = body;
        return s;
    }
    if (t->type == T_EACH) {
        p_next(p);
        Token *v = p_expect(p, T_VAR, "expected %var% after each");
        p_expect(p, T_IN, "expected 'in'");
        Expr *iter = parse_expr(p);
        Stmt *body = parse_block(p);
        Stmt *s = new_stmt(S_EACH, t->line);
        s->as.each.var = v->str; s->as.each.iter = iter; s->as.each.body = body;
        return s;
    }
    if (t->type == T_FUNC) {
        p_next(p);
        Token *name = p_expect(p, T_IDENT, "expected function name");
        p_expect(p, T_LPAREN, "expected '('");
        char **params = NULL; int np = 0; int cap = 0;
        while (!p_check(p, T_RPAREN) && !p_check(p, T_EOF)) {
            Token *pt = p_peek(p);
            if (pt->type != T_VAR && pt->type != T_IDENT) p_error(p, "expected parameter");
            p_next(p);
            if (np + 1 > cap) { cap = cap ? cap * 2 : 4; params = xrealloc(params, cap * sizeof(char *)); }
            params[np++] = pt->str;
            if (p_check(p, T_COMMA)) p_next(p);
            else break;
        }
        p_expect(p, T_RPAREN, "expected ')'");
        Stmt *body = parse_block(p);
        Stmt *s = new_stmt(S_FUNC, t->line);
        s->as.fn.name = name->str; s->as.fn.params = params; s->as.fn.nparams = np; s->as.fn.body = body;
        return s;
    }
    if (t->type == T_GIVE) {
        p_next(p);
        Expr *e = NULL;
        if (!p_check(p, T_RBRACE) && !p_check(p, T_SEMI) && !p_check(p, T_EOF))
            e = parse_expr(p);
        Stmt *s = new_stmt(S_RETURN, t->line);
        s->as.ret.val = e;
        p_skip_semi(p);
        return s;
    }
    if (t->type == T_STOP) { p_next(p); p_skip_semi(p); return new_stmt(S_BREAK, t->line); }
    if (t->type == T_SKIP) { p_next(p); p_skip_semi(p); return new_stmt(S_CONTINUE, t->line); }
    if (t->type == T_LBRACE) return parse_block(p);
    if (t->type == T_SEMI) { p_next(p); return NULL; }
    if (t->type == T_IDENT && p->toks[p->pos + 1].type == T_BANG) {
        p_next(p); p_next(p);
        Expr *e = parse_expr(p);
        Stmt *s = new_stmt(S_DEF, t->line);
        s->as.def.name = t->str; s->as.def.expr = e;
        p_skip_semi(p);
        return s;
    }
    Expr *e = parse_expr(p);
    if (p_check(p, T_ASSIGN)) {
        p_next(p);
        Token *name = p_expect(p, T_IDENT, "expected variable name after '='");
        Stmt *s = new_stmt(S_ASSIGN, t->line);
        s->as.assign.expr = e; s->as.assign.name = name->str;
        p_skip_semi(p);
        return s;
    }
    Stmt *s = new_stmt(S_EXPR, t->line);
    s->as.expr = e;
    p_skip_semi(p);
    return s;
}

Stmt **parse_program(Parser *p, int *count) {
    Stmt **prog = NULL; int n = 0, cap = 0;
    while (!p_check(p, T_EOF)) {
        Stmt *s = parse_stmt(p);
        if (s) {
            if (n + 1 > cap) { cap = cap ? cap * 2 : 16; prog = xrealloc(prog, cap * sizeof(Stmt *)); }
            prog[n++] = s;
        }
    }
    *count = n;
    return prog;
}
