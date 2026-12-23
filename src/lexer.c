#include "lexer.h"
#include <ctype.h>

static void lex_add(Lexer *lx, TokType t, double num, char *str, int line) {
    if (lx->n + 1 > lx->cap) {
        lx->cap = lx->cap ? lx->cap * 2 : 256;
        lx->toks = xrealloc(lx->toks, lx->cap * sizeof(Token));
    }
    lx->toks[lx->n].type = t;
    lx->toks[lx->n].num = num;
    lx->toks[lx->n].str = str;
    lx->toks[lx->n].line = line;
    lx->n++;
}
static int is_ident_start(int c) { return isalpha(c) || c == '_'; }
static int is_ident_char(int c) { return isalnum(c) || c == '_'; }

void lex(Lexer *lx, const char *src) {
    const char *p = src;
    int line = 1;
    while (*p) {
        char c = *p;
        if (c == '\n') { line++; p++; continue; }
        if (c == ' ' || c == '\t' || c == '\r') { p++; continue; }
        if (c == '/' && p[1] == '/') { while (*p && *p != '\n') p++; continue; }
        if (isdigit(c) || (c == '.' && isdigit(p[1]))) {
            char *end; double d = strtod(p, &end);
            lex_add(lx, T_NUM, d, NULL, line); p = end; continue;
        }
        if (c == '"' || c == '\'') {
            char q = c; p++;
            Buf b; buf_init(&b);
            while (*p && *p != q) {
                if (*p == '\\') {
                    p++;
                    switch (*p) {
                        case 'n': buf_putc(&b, '\n'); break;
                        case 't': buf_putc(&b, '\t'); break;
                        case 'r': buf_putc(&b, '\r'); break;
                        case '\\': buf_putc(&b, '\\'); break;
                        case '"': buf_putc(&b, '"'); break;
                        case '\'': buf_putc(&b, '\''); break;
                        default: buf_putc(&b, *p); break;
                    }
                    p++;
                } else if (*p == '\n') { line++; buf_putc(&b, *p); p++; }
                else { buf_putc(&b, *p); p++; }
            }
            if (*p == q) p++;
            lex_add(lx, T_STR, 0, buf_take(&b), line); continue;
        }
        if (is_ident_start(c)) {
            const char *start = p;
            while (is_ident_char(*p)) p++;
            char *id = xstrndup(start, (size_t)(p - start));
            if (strcmp(id, "when") == 0) { lex_add(lx, T_WHEN, 0, NULL, line); }
            else if (strcmp(id, "else") == 0) { lex_add(lx, T_ELSE, 0, NULL, line); }
            else if (strcmp(id, "loop") == 0) { lex_add(lx, T_LOOP, 0, NULL, line); }
            else if (strcmp(id, "each") == 0) { lex_add(lx, T_EACH, 0, NULL, line); }
            else if (strcmp(id, "in") == 0) { lex_add(lx, T_IN, 0, NULL, line); }
            else if (strcmp(id, "func") == 0) { lex_add(lx, T_FUNC, 0, NULL, line); }
            else if (strcmp(id, "give") == 0) { lex_add(lx, T_GIVE, 0, NULL, line); }
            else if (strcmp(id, "stop") == 0) { lex_add(lx, T_STOP, 0, NULL, line); }
            else if (strcmp(id, "skip") == 0) { lex_add(lx, T_SKIP, 0, NULL, line); }
            else if (strcmp(id, "true") == 0) { lex_add(lx, T_TRUE, 0, NULL, line); }
            else if (strcmp(id, "false") == 0) { lex_add(lx, T_FALSE, 0, NULL, line); }
            else if (strcmp(id, "nil") == 0) { lex_add(lx, T_NIL, 0, NULL, line); }
            else { lex_add(lx, T_IDENT, 0, id, line); continue; }
            continue;
        }
        if (c == '%') {
            const char *start = p + 1;
            const char *q = start;
            while (is_ident_char(*q)) q++;
            if (q > start && *q == '%') {
                lex_add(lx, T_VAR, 0, xstrndup(start, (size_t)(q - start)), line);
                p = q + 1;
                continue;
            }
            fprintf(stderr, "StorDerp: malformed variable reference near '%c' on line %d\n", c, line);
            exit(1);
        }
        if (c == '&') {
            char n = p[1];
            switch (n) {
                case '+': lex_add(lx, T_ADD, 0, NULL, line); p += 2; break;
                case '-': lex_add(lx, T_SUB, 0, NULL, line); p += 2; break;
                case '*': lex_add(lx, T_MUL, 0, NULL, line); p += 2; break;
                case '/': lex_add(lx, T_DIV, 0, NULL, line); p += 2; break;
                case '%': lex_add(lx, T_MOD, 0, NULL, line); p += 2; break;
                case '=':
                    if (p[2] == '=') { lex_add(lx, T_EQ, 0, NULL, line); p += 3; }
                    else { lex_add(lx, T_EQ, 0, NULL, line); p += 2; }
                    break;
                case '!':
                    if (p[2] == '=') { lex_add(lx, T_NE, 0, NULL, line); p += 3; }
                    else { lex_add(lx, T_NE, 0, NULL, line); p += 2; }
                    break;
                case '<':
                    if (p[2] == '=') { lex_add(lx, T_LE, 0, NULL, line); p += 3; }
                    else { lex_add(lx, T_LT, 0, NULL, line); p += 2; }
                    break;
                case '>':
                    if (p[2] == '=') { lex_add(lx, T_GE, 0, NULL, line); p += 3; }
                    else { lex_add(lx, T_GT, 0, NULL, line); p += 2; }
                    break;
                default:
                    if (strncmp(p + 1, "and", 3) == 0 && !is_ident_char(p[4])) { lex_add(lx, T_AND, 0, NULL, line); p += 4; }
                    else if (strncmp(p + 1, "or", 2) == 0 && !is_ident_char(p[3])) { lex_add(lx, T_OR, 0, NULL, line); p += 3; }
                    else if (strncmp(p + 1, "not", 3) == 0 && !is_ident_char(p[4])) { lex_add(lx, T_NOT, 0, NULL, line); p += 4; }
                    else { fprintf(stderr, "StorDerp: unknown operator '&%c' on line %d\n", n, line); exit(1); }
            }
            continue;
        }
        switch (c) {
            case '!': lex_add(lx, T_BANG, 0, NULL, line); p++; break;
            case '=': lex_add(lx, T_ASSIGN, 0, NULL, line); p++; break;
            case '(': lex_add(lx, T_LPAREN, 0, NULL, line); p++; break;
            case ')': lex_add(lx, T_RPAREN, 0, NULL, line); p++; break;
            case '[': lex_add(lx, T_LBRACK, 0, NULL, line); p++; break;
            case ']': lex_add(lx, T_RBRACK, 0, NULL, line); p++; break;
            case '{': lex_add(lx, T_LBRACE, 0, NULL, line); p++; break;
            case '}': lex_add(lx, T_RBRACE, 0, NULL, line); p++; break;
            case ',': lex_add(lx, T_COMMA, 0, NULL, line); p++; break;
            case ';': lex_add(lx, T_SEMI, 0, NULL, line); p++; break;
            default:
                fprintf(stderr, "StorDerp: unexpected character '%c' on line %d\n", c, line);
                exit(1);
        }
    }
    lex_add(lx, T_EOF, 0, NULL, line);
}
