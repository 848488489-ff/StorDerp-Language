#include "bytecode.h"

/* =========================================================================
 * Bytecode compiler
 * ========================================================================= */

typedef struct LoopCtx {
    int start;
    int *breaks, nbreaks, bcap;
    int *conts, nconts, ccap;
    struct LoopCtx *prev;
} LoopCtx;

typedef struct {
    Code *root;
    Code *cur;
    LoopCtx *loop;
    int each_id;
} Comp;

static void compile_error(const char *msg) {
    fprintf(stderr, "StorDerp: compile error: %s\n", msg);
    exit(1);
}

static int code_add_const(Code *c, Value *v) {
    for (int i = 0; i < c->nconst; i++)
        if (value_equal(c->consts[i], v)) return i;
    if (c->nconst + 1 > c->ccap) {
        c->ccap = c->ccap ? c->ccap * 2 : 16;
        c->consts = xrealloc(c->consts, c->ccap * sizeof(Value *));
    }
    c->consts[c->nconst] = v;
    return c->nconst++;
}
static int add_str_const(Code *c, const char *s) {
    return code_add_const(c, val_str(xstrdup(s)));
}
static int code_emit(Code *c, OpCode op, int arg) {
    if (c->n + 1 > c->cap) {
        c->cap = c->cap ? c->cap * 2 : 32;
        c->code = xrealloc(c->code, c->cap * sizeof(Instr));
    }
    c->code[c->n].op = (unsigned char)op;
    c->code[c->n].arg = arg;
    return c->n++;
}
static void code_patch(Code *c, int at, int target) { c->code[at].arg = target; }

static void add_func(Code *root, Func *f) {
    if (root->nfuncs + 1 > root->fcap) {
        root->fcap = root->fcap ? root->fcap * 2 : 8;
        root->funcs = xrealloc(root->funcs, root->fcap * sizeof(Func *));
    }
    root->funcs[root->nfuncs++] = f;
}

static LoopCtx *loop_push(Comp *cp) {
    LoopCtx *l = xmalloc(sizeof(LoopCtx));
    memset(l, 0, sizeof(*l));
    l->prev = cp->loop;
    cp->loop = l;
    return l;
}
static void loop_add_break(LoopCtx *l, int site) {
    if (l->nbreaks + 1 > l->bcap) {
        l->bcap = l->bcap ? l->bcap * 2 : 4;
        l->breaks = xrealloc(l->breaks, l->bcap * sizeof(int));
    }
    l->breaks[l->nbreaks++] = site;
}
static void loop_add_cont(LoopCtx *l, int site) {
    if (l->nconts + 1 > l->ccap) {
        l->ccap = l->ccap ? l->ccap * 2 : 4;
        l->conts = xrealloc(l->conts, l->ccap * sizeof(int));
    }
    l->conts[l->nconts++] = site;
}

static void compile_expr(Comp *cp, Expr *e);
static void compile_stmt(Comp *cp, Stmt *s);
static void compile_block(Comp *cp, Stmt **v, int n);

static void compile_expr(Comp *cp, Expr *e) {
    Code *c = cp->cur;
    switch (e->kind) {
        case E_NUM:
            code_emit(c, OP_CONST, code_add_const(c, val_num(e->as.num)));
            break;
        case E_STR:
            code_emit(c, OP_CONST, add_str_const(c, e->as.str));
            break;
        case E_BOOL:
            code_emit(c, e->as.b ? OP_TRUE : OP_FALSE, 0);
            break;
        case E_NIL:
            code_emit(c, OP_NIL, 0);
            break;
        case E_ARR:
            for (int i = 0; i < e->as.arr.n; i++) compile_expr(cp, e->as.arr.v[i]);
            code_emit(c, OP_NEWARR, e->as.arr.n);
            break;
        case E_VAR:
            code_emit(c, OP_LOAD, add_str_const(c, e->as.var));
            break;
        case E_INDEX:
            compile_expr(cp, e->as.index.obj);
            compile_expr(cp, e->as.index.idx);
            code_emit(c, OP_GETIDX, 0);
            break;
        case E_UN:
            compile_expr(cp, e->as.un.e);
            code_emit(c, e->as.un.op == A_NOT ? OP_NOT : OP_NEG, 0);
            break;
        case E_BIN:
            if (e->as.bin.op == A_AND || e->as.bin.op == A_OR) {
                /* short-circuit: leave the deciding operand on the stack */
                compile_expr(cp, e->as.bin.l);
                int jmp = code_emit(c, e->as.bin.op == A_AND ? OP_JUMP_FALSE_OR_POP
                                                             : OP_JUMP_TRUE_OR_POP, 0);
                compile_expr(cp, e->as.bin.r);
                code_patch(c, jmp, c->n);
                break;
            }
            compile_expr(cp, e->as.bin.l);
            compile_expr(cp, e->as.bin.r);
            switch (e->as.bin.op) {
                case A_ADD: code_emit(c, OP_ADD, 0); break;
                case A_SUB: code_emit(c, OP_SUB, 0); break;
                case A_MUL: code_emit(c, OP_MUL, 0); break;
                case A_DIV: code_emit(c, OP_DIV, 0); break;
                case A_MOD: code_emit(c, OP_MOD, 0); break;
                case A_EQ: code_emit(c, OP_EQ, 0); break;
                case A_NE: code_emit(c, OP_NE, 0); break;
                case A_LT: code_emit(c, OP_LT, 0); break;
                case A_LE: code_emit(c, OP_LE, 0); break;
                case A_GT: code_emit(c, OP_GT, 0); break;
                case A_GE: code_emit(c, OP_GE, 0); break;
                default: compile_error("unknown binary operator"); break;
            }
            break;
        case E_CALL:
            for (int i = 0; i < e->as.call.nargs; i++) compile_expr(cp, e->as.call.args[i]);
            code_emit(c, OP_CONST, add_str_const(c, e->as.call.name));
            code_emit(c, OP_CALL, e->as.call.nargs);
            break;
        default:
            compile_error("unknown expression node");
    }
}

static void compile_function(Comp *cp, Stmt *s) {
    Func *f = xmalloc(sizeof(Func));
    memset(f, 0, sizeof(*f));
    f->name = xstrdup(s->as.fn.name);
    f->nparams = s->as.fn.nparams;
    f->params = xmalloc((f->nparams ? f->nparams : 1) * sizeof(char *));
    for (int i = 0; i < f->nparams; i++) f->params[i] = xstrdup(s->as.fn.params[i]);
    add_func(cp->root, f);

    Code *saved_cur = cp->cur;
    LoopCtx *saved_loop = cp->loop;
    cp->cur = &f->code;
    cp->loop = NULL;
    compile_stmt(cp, s->as.fn.body);
    code_emit(cp->cur, OP_NIL, 0);
    code_emit(cp->cur, OP_RETURN, 0);
    cp->cur = saved_cur;
    cp->loop = saved_loop;
}

static void compile_stmt(Comp *cp, Stmt *s) {
    Code *c = cp->cur;
    switch (s->kind) {
        case S_DEF:
            compile_expr(cp, s->as.def.expr);
            code_emit(c, OP_DEFINE, add_str_const(c, s->as.def.name));
            break;
        case S_ASSIGN:
            compile_expr(cp, s->as.assign.expr);
            code_emit(c, OP_STORE, add_str_const(c, s->as.assign.name));
            break;
        case S_EXPR:
            compile_expr(cp, s->as.expr);
            code_emit(c, OP_POP, 0);
            break;
        case S_IF: {
            compile_expr(cp, s->as.ifs.cond);
            int jf = code_emit(c, OP_JUMP_FALSE, 0);
            compile_stmt(cp, s->as.ifs.then);
            if (s->as.ifs.els) {
                int jend = code_emit(c, OP_JUMP, 0);
                code_patch(c, jf, c->n);
                compile_stmt(cp, s->as.ifs.els);
                code_patch(c, jend, c->n);
            } else {
                code_patch(c, jf, c->n);
            }
            break;
        }
        case S_WHILE: {
            int start = c->n;
            compile_expr(cp, s->as.wh.cond);
            int jf = code_emit(c, OP_JUMP_FALSE, 0);
            LoopCtx *l = loop_push(cp);
            l->start = start;
            compile_stmt(cp, s->as.wh.body);
            cp->loop = l->prev;
            for (int i = 0; i < l->nconts; i++) code_patch(c, l->conts[i], start);
            code_emit(c, OP_JUMP, start);
            int end = c->n;
            code_patch(c, jf, end);
            for (int i = 0; i < l->nbreaks; i++) code_patch(c, l->breaks[i], end);
            free(l->breaks); free(l->conts); free(l);
            break;
        }
        case S_EACH: {
            int id = cp->each_id++;
            char itname[64], ixname[64], lname[64];
            snprintf(itname, sizeof(itname), "__sd_each%d_iter", id);
            snprintf(ixname, sizeof(ixname), "__sd_each%d_i", id);
            snprintf(lname, sizeof(lname), "__sd_each%d_len", id);

            compile_expr(cp, s->as.each.iter);
            code_emit(c, OP_DEFINE, add_str_const(c, itname));
            /* snapshot the length once, matching the C backend and Python-like each */
            code_emit(c, OP_LOAD, add_str_const(c, itname));
            code_emit(c, OP_LEN, 0);
            code_emit(c, OP_DEFINE, add_str_const(c, lname));
            code_emit(c, OP_CONST, code_add_const(c, val_num(0)));
            code_emit(c, OP_DEFINE, add_str_const(c, ixname));

            int start = c->n;
            code_emit(c, OP_LOAD, add_str_const(c, ixname));
            code_emit(c, OP_LOAD, add_str_const(c, lname));
            code_emit(c, OP_LT, 0);
            int jf = code_emit(c, OP_JUMP_FALSE, 0);

            code_emit(c, OP_LOAD, add_str_const(c, itname));
            code_emit(c, OP_LOAD, add_str_const(c, ixname));
            code_emit(c, OP_GETIDX, 0);
            code_emit(c, OP_STORE, add_str_const(c, s->as.each.var));

            LoopCtx *l = loop_push(cp);
            l->start = start;
            compile_stmt(cp, s->as.each.body);
            cp->loop = l->prev;

            int cont = c->n;
            for (int i = 0; i < l->nconts; i++) code_patch(c, l->conts[i], cont);
            code_emit(c, OP_LOAD, add_str_const(c, ixname));
            code_emit(c, OP_CONST, code_add_const(c, val_num(1)));
            code_emit(c, OP_ADD, 0);
            code_emit(c, OP_STORE, add_str_const(c, ixname));
            code_emit(c, OP_JUMP, start);

            int end = c->n;
            code_patch(c, jf, end);
            for (int i = 0; i < l->nbreaks; i++) code_patch(c, l->breaks[i], end);
            free(l->breaks); free(l->conts); free(l);
            break;
        }
        case S_FUNC:
            compile_function(cp, s);
            break;
        case S_RETURN:
            if (s->as.ret.val) compile_expr(cp, s->as.ret.val);
            else code_emit(c, OP_NIL, 0);
            code_emit(c, OP_RETURN, 0);
            break;
        case S_BREAK:
            if (!cp->loop) compile_error("'stop' used outside of a loop");
            loop_add_break(cp->loop, code_emit(c, OP_JUMP, 0));
            break;
        case S_CONTINUE:
            if (!cp->loop) compile_error("'skip' used outside of a loop");
            loop_add_cont(cp->loop, code_emit(c, OP_JUMP, 0));
            break;
        case S_BLOCK:
            compile_block(cp, s->as.block.v, s->as.block.n);
            break;
    }
}

static void compile_block(Comp *cp, Stmt **v, int n) {
    for (int i = 0; i < n; i++) compile_stmt(cp, v[i]);
}

void compile_program(Stmt **prog, int n, Code *main) {
    memset(main, 0, sizeof(Code));
    Comp cp;
    memset(&cp, 0, sizeof(cp));
    cp.root = main;
    cp.cur = main;
    compile_block(&cp, prog, n);
    code_emit(main, OP_NIL, 0);
    code_emit(main, OP_HALT, 0);
    /* every function body sees the final function table (for forward calls) */
    for (int i = 0; i < main->nfuncs; i++) {
        main->funcs[i]->code.funcs = main->funcs;
        main->funcs[i]->code.nfuncs = main->nfuncs;
    }
}

/* =========================================================================
 * Interpreter + stack VM
 * ========================================================================= */

static Func *find_func(Code *code, const char *name) {
    if (!code) return NULL;
    for (int i = code->nfuncs - 1; i >= 0; i--)
        if (strcmp(code->funcs[i]->name, name) == 0) return code->funcs[i];
    return NULL;
}
static Builtin *find_builtin(Interp *in, const char *name) {
    for (int i = in->nbuiltins - 1; i >= 0; i--)
        if (strcmp(in->builtins[i].name, name) == 0) return &in->builtins[i];
    return NULL;
}

typedef struct { Value **v; int n, cap; } Stack;
static void st_push(Stack *s, Value *v) {
    if (s->n + 1 > s->cap) {
        s->cap = s->cap ? s->cap * 2 : 64;
        s->v = xrealloc(s->v, s->cap * sizeof(Value *));
    }
    s->v[s->n++] = v;
}
static Value *st_pop(Stack *s) { return s->v[--s->n]; }

static Value *call_value(Interp *in, Code *caller, const char *name,
                         Value **args, int nargs) {
    Func *f = find_func(caller, name);
    if (f) {
        Env *saved = in->env;
        Env *e = env_new(in->global); /* functions see only their params, locals and globals */
        for (int i = 0; i < f->nparams; i++)
            env_define(e, f->params[i], i < nargs ? args[i] : val_nil());
        in->env = e;
        Value *ret = vm_run(in, &f->code);
        in->env = saved;
        return ret;
    }
    Builtin *b = find_builtin(in, name);
    if (b) return b->fn(in, args, nargs);
    fprintf(stderr, "StorDerp: runtime error: unknown function '%s'\n", name);
    exit(1);
}

Value *vm_run(Interp *in, Code *code) {
    Stack st;
    st.v = NULL; st.n = 0; st.cap = 0;
    int pc = 0;
    Value *result = val_nil();

    while (pc < code->n) {
        Instr *ins = &code->code[pc];
        switch ((OpCode)ins->op) {
            case OP_CONST: st_push(&st, code->consts[ins->arg]); pc++; break;
            case OP_NIL: st_push(&st, val_nil()); pc++; break;
            case OP_TRUE: st_push(&st, val_bool(1)); pc++; break;
            case OP_FALSE: st_push(&st, val_bool(0)); pc++; break;
            case OP_LOAD:
                st_push(&st, env_load(in->env, code->consts[ins->arg]->as.str));
                pc++;
                break;
            case OP_STORE: {
                Value *v = st_pop(&st);
                env_store(in->env, code->consts[ins->arg]->as.str, v);
                pc++;
                break;
            }
            case OP_DEFINE: {
                Value *v = st_pop(&st);
                env_define(in->env, code->consts[ins->arg]->as.str, v);
                pc++;
                break;
            }
            case OP_ADD: { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, value_add(a, b)); pc++; break; }
            case OP_SUB: { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, value_sub(a, b)); pc++; break; }
            case OP_MUL: { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, value_mul(a, b)); pc++; break; }
            case OP_DIV: { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, value_div(a, b)); pc++; break; }
            case OP_MOD: { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, value_mod(a, b)); pc++; break; }
            case OP_EQ:  { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, val_bool(value_equal(a, b))); pc++; break; }
            case OP_NE:  { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, val_bool(!value_equal(a, b))); pc++; break; }
            case OP_LT:  { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, value_lt(a, b)); pc++; break; }
            case OP_LE:  { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, value_le(a, b)); pc++; break; }
            case OP_GT:  { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, value_gt(a, b)); pc++; break; }
            case OP_GE:  { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, value_ge(a, b)); pc++; break; }
            case OP_AND: { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, val_bool(value_truthy(a) && value_truthy(b))); pc++; break; }
            case OP_OR:  { Value *b = st_pop(&st), *a = st_pop(&st); st_push(&st, val_bool(value_truthy(a) || value_truthy(b))); pc++; break; }
            case OP_NOT: { Value *a = st_pop(&st); st_push(&st, value_not(a)); pc++; break; }
            case OP_NEG: { Value *a = st_pop(&st); st_push(&st, value_neg(a)); pc++; break; }
            case OP_JUMP: pc = ins->arg; break;
            case OP_JUMP_FALSE: {
                Value *a = st_pop(&st);
                pc = value_truthy(a) ? pc + 1 : ins->arg;
                break;
            }
            case OP_JUMP_FALSE_OR_POP: {
                Value *a = st.v[st.n - 1];
                if (!value_truthy(a)) pc = ins->arg;
                else { st_pop(&st); pc++; }
                break;
            }
            case OP_JUMP_TRUE_OR_POP: {
                Value *a = st.v[st.n - 1];
                if (value_truthy(a)) pc = ins->arg;
                else { st_pop(&st); pc++; }
                break;
            }
            case OP_NEWARR: {
                int n = ins->arg;
                Value *arr = val_arr();
                Value **items = xmalloc((size_t)(n ? n : 1) * sizeof(Value *));
                for (int i = 0; i < n; i++) items[i] = st_pop(&st);
                for (int i = n - 1; i >= 0; i--) arr_push(arr, items[i]);
                free(items);
                st_push(&st, arr);
                pc++;
                break;
            }
            case OP_GETIDX: {
                Value *idx = st_pop(&st), *obj = st_pop(&st);
                st_push(&st, value_index(obj, idx));
                pc++;
                break;
            }
            case OP_SETIDX: {
                Value *val = st_pop(&st), *idx = st_pop(&st), *obj = st_pop(&st);
                int i = (int)value_as_num(idx);
                if (obj->type == VAL_ARR) {
                    if (i < 0) i += obj->as.arr.len;
                    if (i >= 0 && i < obj->as.arr.len) obj->as.arr.v[i] = val;
                }
                st_push(&st, val);
                pc++;
                break;
            }
            case OP_LEN: {
                Value *a = st_pop(&st);
                st_push(&st, val_num(value_len_int(a)));
                pc++;
                break;
            }
            case OP_CALL: {
                int argc = ins->arg;
                Value *namev = st_pop(&st);
                const char *name = namev->as.str;
                Value **args = xmalloc((size_t)(argc ? argc : 1) * sizeof(Value *));
                for (int i = argc - 1; i >= 0; i--) args[i] = st_pop(&st);
                Value *r = call_value(in, code, name, args, argc);
                free(args);
                st_push(&st, r);
                pc++;
                break;
            }
            case OP_RETURN:
                result = st_pop(&st);
                free(st.v);
                return result;
            case OP_POP:
                st_pop(&st);
                pc++;
                break;
            case OP_HALT:
                free(st.v);
                return result;
        }
    }
    free(st.v);
    return result;
}

/* =========================================================================
 * .sdbc serialization ("StorDerp ByteCode", similar in spirit to .pyc)
 * ========================================================================= */

static int wr_bytes(FILE *f, const void *p, size_t n) {
    return fwrite(p, 1, n, f) == n ? 0 : -1;
}
static int rd_bytes(FILE *f, void *p, size_t n) {
    return fread(p, 1, n, f) == n ? 0 : -1;
}
static int wr_i32(FILE *f, int v) {
    unsigned char b[4];
    unsigned int u = (unsigned int)v;
    b[0] = (unsigned char)(u & 255);
    b[1] = (unsigned char)((u >> 8) & 255);
    b[2] = (unsigned char)((u >> 16) & 255);
    b[3] = (unsigned char)((u >> 24) & 255);
    return wr_bytes(f, b, 4);
}
static int rd_i32(FILE *f, int *v) {
    unsigned char b[4];
    if (rd_bytes(f, b, 4) < 0) return -1;
    unsigned int u = (unsigned int)b[0] | ((unsigned int)b[1] << 8) |
                     ((unsigned int)b[2] << 16) | ((unsigned int)b[3] << 24);
    *v = (int)u;
    return 0;
}
static int wr_f64(FILE *f, double d) {
    unsigned long long u;
    memcpy(&u, &d, 8);
    unsigned char b[8];
    for (int i = 0; i < 8; i++) b[i] = (unsigned char)((u >> (8 * i)) & 255);
    return wr_bytes(f, b, 8);
}
static int rd_f64(FILE *f, double *d) {
    unsigned char b[8];
    if (rd_bytes(f, b, 8) < 0) return -1;
    unsigned long long u = 0;
    for (int i = 0; i < 8; i++) u |= (unsigned long long)b[i] << (8 * i);
    memcpy(d, &u, 8);
    return 0;
}
static int wr_str(FILE *f, const char *s) {
    int len = (int)strlen(s);
    if (wr_i32(f, len) < 0) return -1;
    return wr_bytes(f, s, (size_t)len);
}
static char *rd_str(FILE *f) {
    int len;
    if (rd_i32(f, &len) < 0 || len < 0 || len > 64 * 1024 * 1024) return NULL;
    char *s = xmalloc((size_t)len + 1);
    if (len > 0 && rd_bytes(f, s, (size_t)len) < 0) { free(s); return NULL; }
    s[len] = 0;
    return s;
}
static int wr_value(FILE *f, Value *v) {
    if (wr_i32(f, v->type) < 0) return -1;
    switch (v->type) {
        case VAL_NIL: return 0;
        case VAL_NUM: return wr_f64(f, v->as.num);
        case VAL_BOOL: return wr_i32(f, v->as.b);
        case VAL_STR: return wr_str(f, v->as.str);
        case VAL_ARR:
            if (wr_i32(f, v->as.arr.len) < 0) return -1;
            for (int i = 0; i < v->as.arr.len; i++)
                if (wr_value(f, v->as.arr.v[i]) < 0) return -1;
            return 0;
        default: return -1;
    }
}
static Value *rd_value(FILE *f) {
    int tag;
    if (rd_i32(f, &tag) < 0) return NULL;
    if (tag == VAL_NIL) return val_nil();
    if (tag == VAL_NUM) { double d; if (rd_f64(f, &d) < 0) return NULL; return val_num(d); }
    if (tag == VAL_BOOL) { int b; if (rd_i32(f, &b) < 0) return NULL; return val_bool(b); }
    if (tag == VAL_STR) { char *s = rd_str(f); return s ? val_str(s) : NULL; }
    if (tag == VAL_ARR) {
        int n;
        if (rd_i32(f, &n) < 0 || n < 0 || n > 64 * 1024 * 1024) return NULL;
        Value *arr = val_arr();
        for (int i = 0; i < n; i++) {
            Value *item = rd_value(f);
            if (!item) return NULL;
            arr_push(arr, item);
        }
        return arr;
    }
    return NULL;
}
static int wr_code(FILE *f, Code *c) {
    if (wr_i32(f, c->nconst) < 0) return -1;
    for (int i = 0; i < c->nconst; i++)
        if (wr_value(f, c->consts[i]) < 0) return -1;
    if (wr_i32(f, c->n) < 0) return -1;
    for (int i = 0; i < c->n; i++) {
        unsigned char op = c->code[i].op;
        if (wr_bytes(f, &op, 1) < 0) return -1;
        if (wr_i32(f, c->code[i].arg) < 0) return -1;
    }
    return 0;
}
static int rd_code(FILE *f, Code *c) {
    memset(c, 0, sizeof(Code));
    if (rd_i32(f, &c->nconst) < 0 || c->nconst < 0 || c->nconst > 64 * 1024 * 1024) return -1;
    c->ccap = c->nconst ? c->nconst : 0;
    c->consts = xmalloc((size_t)(c->ccap ? c->ccap : 1) * sizeof(Value *));
    for (int i = 0; i < c->nconst; i++) {
        c->consts[i] = rd_value(f);
        if (!c->consts[i]) return -1;
    }
    if (rd_i32(f, &c->n) < 0 || c->n < 0 || c->n > 256 * 1024 * 1024) return -1;
    c->cap = c->n ? c->n : 0;
    c->code = xmalloc((size_t)(c->cap ? c->cap : 1) * sizeof(Instr));
    for (int i = 0; i < c->n; i++) {
        unsigned char op;
        if (rd_bytes(f, &op, 1) < 0) return -1;
        if (rd_i32(f, &c->code[i].arg) < 0) return -1;
        c->code[i].op = op;
    }
    return 0;
}

#define SDBC_MAGIC "SDRPBC01"
#define SDBC_MAGIC_LEN 8

int code_serialize(Code *main, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "StorDerp: cannot write bytecode file '%s'\n", path);
        return -1;
    }
    int ok = 0;
    if (wr_bytes(f, SDBC_MAGIC, SDBC_MAGIC_LEN) < 0) ok = -1;
    if (ok == 0 && wr_i32(f, main->nfuncs) < 0) ok = -1;
    if (ok == 0 && wr_code(f, main) < 0) ok = -1;
    for (int i = 0; ok == 0 && i < main->nfuncs; i++) {
        Func *fn = main->funcs[i];
        if (wr_str(f, fn->name) < 0) { ok = -1; break; }
        if (wr_i32(f, fn->nparams) < 0) { ok = -1; break; }
        for (int j = 0; j < fn->nparams; j++)
            if (wr_str(f, fn->params[j]) < 0) { ok = -1; break; }
        if (ok == 0 && wr_code(f, &fn->code) < 0) ok = -1;
    }
    if (fclose(f) != 0) ok = -1;
    if (ok < 0) {
        fprintf(stderr, "StorDerp: failed to write bytecode file '%s'\n", path);
        return -1;
    }
    return 0;
}

Code *code_deserialize(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "StorDerp: cannot open bytecode file '%s'\n", path);
        return NULL;
    }
    char magic[SDBC_MAGIC_LEN];
    if (rd_bytes(f, magic, SDBC_MAGIC_LEN) < 0 || memcmp(magic, SDBC_MAGIC, SDBC_MAGIC_LEN) != 0) {
        fprintf(stderr, "StorDerp: '%s' is not a StorDerp bytecode file (bad magic)\n", path);
        fclose(f);
        return NULL;
    }
    int nfuncs;
    if (rd_i32(f, &nfuncs) < 0 || nfuncs < 0 || nfuncs > 1024 * 1024) {
        fprintf(stderr, "StorDerp: corrupted bytecode file '%s'\n", path);
        fclose(f);
        return NULL;
    }
    Code mc;
    if (rd_code(f, &mc) < 0) {
        fprintf(stderr, "StorDerp: corrupted bytecode file '%s'\n", path);
        fclose(f);
        return NULL;
    }
    Code *root = xmalloc(sizeof(Code));
    *root = mc;
    root->funcs = NULL;
    root->nfuncs = 0;
    root->fcap = nfuncs;
    if (nfuncs) root->funcs = xmalloc((size_t)nfuncs * sizeof(Func *));
    for (int i = 0; i < nfuncs; i++) {
        Func *fn = xmalloc(sizeof(Func));
        memset(fn, 0, sizeof(*fn));
        fn->name = rd_str(f);
        if (!fn->name || rd_i32(f, &fn->nparams) < 0 || fn->nparams < 0 || fn->nparams > 65535) {
            fprintf(stderr, "StorDerp: corrupted bytecode file '%s'\n", path);
            fclose(f);
            return NULL;
        }
        fn->params = xmalloc((size_t)(fn->nparams ? fn->nparams : 1) * sizeof(char *));
        for (int j = 0; j < fn->nparams; j++) {
            fn->params[j] = rd_str(f);
            if (!fn->params[j]) {
                fprintf(stderr, "StorDerp: corrupted bytecode file '%s'\n", path);
                fclose(f);
                return NULL;
            }
        }
        if (rd_code(f, &fn->code) < 0) {
            fprintf(stderr, "StorDerp: corrupted bytecode file '%s'\n", path);
            fclose(f);
            return NULL;
        }
        root->funcs[root->nfuncs++] = fn;
    }
    fclose(f);
    for (int i = 0; i < root->nfuncs; i++) {
        root->funcs[i]->code.funcs = root->funcs;
        root->funcs[i]->code.nfuncs = root->nfuncs;
    }
    return root;
}
