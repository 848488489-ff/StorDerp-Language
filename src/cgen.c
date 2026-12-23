#include "cgen.h"

typedef struct {
    Stmt **funcs;
    int nfuncs, fcap;
    int each_id;
    int loop_depth;
    int in_function;
    int indent;
    Buf out;
} CG;

static void cg_error(const char *msg) {
    fprintf(stderr, "StorDerp: compile error: %s\n", msg);
    exit(1);
}

static void cg_indent(CG *g) {
    for (int i = 0; i < g->indent; i++) buf_puts(&g->out, "    ");
}
static void cg_line(CG *g, const char *s) {
    cg_indent(g);
    buf_puts(&g->out, s);
    buf_putc(&g->out, '\n');
}

/* ---------- collect function definitions (preorder, matching the VM) ---------- */

static void collect_funcs(CG *g, Stmt *s);

static void collect_funcs_block(CG *g, Stmt **v, int n) {
    for (int i = 0; i < n; i++) collect_funcs(g, v[i]);
}
static void collect_funcs(CG *g, Stmt *s) {
    if (!s) return;
    switch (s->kind) {
        case S_IF:
            collect_funcs(g, s->as.ifs.then);
            if (s->as.ifs.els) collect_funcs(g, s->as.ifs.els);
            break;
        case S_WHILE:
            collect_funcs(g, s->as.wh.body);
            break;
        case S_EACH:
            collect_funcs(g, s->as.each.body);
            break;
        case S_BLOCK:
            collect_funcs_block(g, s->as.block.v, s->as.block.n);
            break;
        case S_FUNC:
            if (g->nfuncs + 1 > g->fcap) {
                g->fcap = g->fcap ? g->fcap * 2 : 8;
                g->funcs = xrealloc(g->funcs, g->fcap * sizeof(Stmt *));
            }
            g->funcs[g->nfuncs++] = s;
            collect_funcs(g, s->as.fn.body);
            break;
        default:
            break;
    }
}
static int find_fn(CG *g, const char *name) {
    for (int i = g->nfuncs - 1; i >= 0; i--)
        if (strcmp(g->funcs[i]->as.fn.name, name) == 0) return i;
    return -1;
}

/* ---------- C literal helpers ---------- */

static void cg_cstr(Buf *b, const char *s) {
    buf_putc(b, '"');
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        unsigned char c = *p;
        switch (c) {
            case '"': buf_puts(b, "\\\""); break;
            case '\\': buf_puts(b, "\\\\"); break;
            case '\n': buf_puts(b, "\\n"); break;
            case '\r': buf_puts(b, "\\r"); break;
            case '\t': buf_puts(b, "\\t"); break;
            default:
                if (c >= 32 && c < 127) buf_putc(b, (char)c);
                else {
                    char tmp[8];
                    snprintf(tmp, sizeof(tmp), "\\%03o", c);
                    buf_puts(b, tmp);
                }
        }
    }
    buf_putc(b, '"');
}
static void cg_num(Buf *b, double n) {
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "%.17g", n);
    buf_puts(b, tmp);
    if (!strpbrk(tmp, ".eE")) buf_puts(b, ".0");
}

/* ---------- expressions ---------- */

static void gen_expr(CG *g, Expr *e);

static void gen_arg_array(CG *g, Expr **args, int n) {
    Buf *b = &g->out;
    if (n == 0) {
        buf_puts(b, "NULL");
        return;
    }
    buf_puts(b, "(Value *[]){ ");
    for (int i = 0; i < n; i++) {
        if (i) buf_puts(b, ", ");
        gen_expr(g, args[i]);
    }
    buf_puts(b, " }");
}

static void gen_expr(CG *g, Expr *e) {
    Buf *b = &g->out;
    switch (e->kind) {
        case E_NUM:
            buf_puts(b, "val_num(");
            cg_num(b, e->as.num);
            buf_putc(b, ')');
            break;
        case E_STR:
            buf_puts(b, "val_str(xstrdup(");
            cg_cstr(b, e->as.str);
            buf_puts(b, "))");
            break;
        case E_BOOL:
            buf_puts(b, e->as.b ? "val_bool(1)" : "val_bool(0)");
            break;
        case E_NIL:
            buf_puts(b, "val_nil()");
            break;
        case E_ARR: {
            char tmp[32];
            snprintf(tmp, sizeof(tmp), "rt_arr(%d, ", e->as.arr.n);
            buf_puts(b, tmp);
            gen_arg_array(g, e->as.arr.v, e->as.arr.n);
            buf_putc(b, ')');
            break;
        }
        case E_VAR:
            buf_puts(b, "env_load(env, ");
            cg_cstr(b, e->as.var);
            buf_putc(b, ')');
            break;
        case E_INDEX:
            buf_puts(b, "value_index(");
            gen_expr(g, e->as.index.obj);
            buf_puts(b, ", ");
            gen_expr(g, e->as.index.idx);
            buf_putc(b, ')');
            break;
        case E_UN:
            buf_puts(b, e->as.un.op == A_NOT ? "value_not(" : "value_neg(");
            gen_expr(g, e->as.un.e);
            buf_putc(b, ')');
            break;
        case E_BIN: {
            if (e->as.bin.op == A_AND || e->as.bin.op == A_OR) {
                buf_puts(b, e->as.bin.op == A_AND ? "RT_AND(" : "RT_OR(");
                gen_expr(g, e->as.bin.l);
                buf_puts(b, ", ");
                gen_expr(g, e->as.bin.r);
                buf_putc(b, ')');
                break;
            }
            const char *fn;
            switch (e->as.bin.op) {
                case A_ADD: fn = "value_add"; break;
                case A_SUB: fn = "value_sub"; break;
                case A_MUL: fn = "value_mul"; break;
                case A_DIV: fn = "value_div"; break;
                case A_MOD: fn = "value_mod"; break;
                case A_EQ:  fn = "rt_eq"; break;
                case A_NE:  fn = "rt_ne"; break;
                case A_LT:  fn = "value_lt"; break;
                case A_LE:  fn = "value_le"; break;
                case A_GT:  fn = "value_gt"; break;
                case A_GE:  fn = "value_ge"; break;
                default: cg_error("unknown binary operator"); fn = ""; break;
            }
            buf_puts(b, fn);
            buf_putc(b, '(');
            gen_expr(g, e->as.bin.l);
            buf_puts(b, ", ");
            gen_expr(g, e->as.bin.r);
            buf_putc(b, ')');
            break;
        }
        case E_CALL: {
            int n = e->as.call.nargs;
            int fi = find_fn(g, e->as.call.name);
            char tmp[64];
            if (fi >= 0) {
                snprintf(tmp, sizeof(tmp), "sd_fn_%d(g, ", fi);
                buf_puts(b, tmp);
                gen_arg_array(g, e->as.call.args, n);
                snprintf(tmp, sizeof(tmp), ", %d)", n);
                buf_puts(b, tmp);
            } else {
                buf_puts(b, "rt_call(env, ");
                cg_cstr(b, e->as.call.name);
                snprintf(tmp, sizeof(tmp), ", %d, ", n);
                buf_puts(b, tmp);
                gen_arg_array(g, e->as.call.args, n);
                buf_putc(b, ')');
            }
            break;
        }
    }
}

/* ---------- statements ---------- */

static void gen_stmt(CG *g, Stmt *s);
static void gen_block_body(CG *g, Stmt *blk) {
    for (int i = 0; i < blk->as.block.n; i++) gen_stmt(g, blk->as.block.v[i]);
}

static void gen_stmt(CG *g, Stmt *s) {
    Buf *b = &g->out;
    switch (s->kind) {
        case S_FUNC:
            break; /* emitted as a separate C function */
        case S_DEF:
            cg_indent(g);
            buf_puts(b, "env_define(env, ");
            cg_cstr(b, s->as.def.name);
            buf_puts(b, ", ");
            gen_expr(g, s->as.def.expr);
            buf_puts(b, ");\n");
            break;
        case S_ASSIGN:
            cg_indent(g);
            buf_puts(b, "env_store(env, ");
            cg_cstr(b, s->as.assign.name);
            buf_puts(b, ", ");
            gen_expr(g, s->as.assign.expr);
            buf_puts(b, ");\n");
            break;
        case S_EXPR:
            cg_indent(g);
            buf_puts(b, "(void)(");
            gen_expr(g, s->as.expr);
            buf_puts(b, ");\n");
            break;
        case S_IF:
            cg_indent(g);
            buf_puts(b, "if (value_truthy(");
            gen_expr(g, s->as.ifs.cond);
            buf_puts(b, ")) {\n");
            g->indent++;
            gen_block_body(g, s->as.ifs.then);
            g->indent--;
            cg_indent(g);
            buf_putc(b, '}');
            if (s->as.ifs.els) {
                buf_puts(b, " else {\n");
                g->indent++;
                /* `else when` is parsed as a nested S_IF, not a block */
                if (s->as.ifs.els->kind == S_BLOCK) gen_block_body(g, s->as.ifs.els);
                else gen_stmt(g, s->as.ifs.els);
                g->indent--;
                cg_indent(g);
                buf_putc(b, '}');
            }
            buf_putc(b, '\n');
            break;
        case S_WHILE:
            cg_indent(g);
            buf_puts(b, "while (value_truthy(");
            gen_expr(g, s->as.wh.cond);
            buf_puts(b, ")) {\n");
            g->indent++;
            g->loop_depth++;
            gen_block_body(g, s->as.wh.body);
            g->loop_depth--;
            g->indent--;
            cg_indent(g);
            buf_puts(b, "}\n");
            break;
        case S_EACH: {
            int id = g->each_id++;
            char it[32], len[32], ix[32];
            snprintf(it, sizeof(it), "__sd_it%d", id);
            snprintf(len, sizeof(len), "__sd_len%d", id);
            snprintf(ix, sizeof(ix), "__sd_ix%d", id);
            cg_indent(g);
            buf_puts(b, "{\n");
            g->indent++;
            cg_indent(g);
            buf_puts(b, "Value *");
            buf_puts(b, it);
            buf_puts(b, " = ");
            gen_expr(g, s->as.each.iter);
            buf_puts(b, ";\n");
            cg_indent(g);
            buf_puts(b, "int ");
            buf_puts(b, len);
            buf_puts(b, " = value_len_int(");
            buf_puts(b, it);
            buf_puts(b, ");\n");
            cg_indent(g);
            buf_puts(b, "for (int ");
            buf_puts(b, ix);
            buf_puts(b, " = 0; ");
            buf_puts(b, ix);
            buf_puts(b, " < ");
            buf_puts(b, len);
            buf_puts(b, "; ");
            buf_puts(b, ix);
            buf_puts(b, "++) {\n");
            g->indent++;
            cg_indent(g);
            buf_puts(b, "env_store(env, ");
            cg_cstr(b, s->as.each.var);
            buf_puts(b, ", value_index(");
            buf_puts(b, it);
            buf_puts(b, ", val_num(");
            buf_puts(b, ix);
            buf_puts(b, ")));\n");
            g->loop_depth++;
            gen_block_body(g, s->as.each.body);
            g->loop_depth--;
            g->indent--;
            cg_indent(g);
            buf_puts(b, "}\n");
            g->indent--;
            cg_indent(g);
            buf_puts(b, "}\n");
            break;
        }
        case S_RETURN:
            cg_indent(g);
            if (g->in_function) {
                buf_puts(b, "return ");
                if (s->as.ret.val) gen_expr(g, s->as.ret.val);
                else buf_puts(b, "val_nil()");
                buf_puts(b, ";\n");
            } else {
                buf_puts(b, "(void)(");
                if (s->as.ret.val) gen_expr(g, s->as.ret.val);
                else buf_puts(b, "val_nil()");
                buf_puts(b, ");\n");
                cg_line(g, "return 0;");
            }
            break;
        case S_BREAK:
            if (g->loop_depth <= 0) cg_error("'stop' used outside of a loop");
            cg_line(g, "break;");
            break;
        case S_CONTINUE:
            if (g->loop_depth <= 0) cg_error("'skip' used outside of a loop");
            cg_line(g, "continue;");
            break;
        case S_BLOCK:
            cg_indent(g);
            buf_puts(b, "{\n");
            g->indent++;
            gen_block_body(g, s);
            g->indent--;
            cg_indent(g);
            buf_puts(b, "}\n");
            break;
    }
}

/* ---------- top-level assembly ---------- */

static void gen_function(CG *g, int idx, Stmt *fn) {
    char tmp[128];
    snprintf(tmp, sizeof(tmp), "static Value *sd_fn_%d(Env *g, Value **args, int nargs) {", idx);
    cg_line(g, tmp);
    g->indent++;
    cg_line(g, "Env *env = env_new(g);");
    int saved_loop = g->loop_depth, saved_fn = g->in_function;
    g->loop_depth = 0;
    g->in_function = 1;
    for (int i = 0; i < fn->as.fn.nparams; i++) {
        cg_indent(g);
        buf_puts(&g->out, "env_define(env, ");
        cg_cstr(&g->out, fn->as.fn.params[i]);
        snprintf(tmp, sizeof(tmp), ", %d < nargs ? args[%d] : val_nil());", i, i);
        buf_puts(&g->out, tmp);
        buf_putc(&g->out, '\n');
    }
    gen_block_body(g, fn->as.fn.body);
    cg_line(g, "return val_nil();");
    g->loop_depth = saved_loop;
    g->in_function = saved_fn;
    g->indent--;
    cg_line(g, "}");
}

char *cgen_program(Stmt **prog, int n) {
    CG g;
    memset(&g, 0, sizeof(g));
    buf_init(&g.out);
    for (int i = 0; i < n; i++) collect_funcs(&g, prog[i]);

    buf_puts(&g.out, "/* Generated by the StorDerp compiler. Do not edit by hand. */\n");
    buf_puts(&g.out, "#include \"crt_runtime.h\"\n\n");

    for (int i = 0; i < g.nfuncs; i++) {
        char tmp[96];
        snprintf(tmp, sizeof(tmp), "static Value *sd_fn_%d(Env *g, Value **args, int nargs);\n", i);
        buf_puts(&g.out, tmp);
    }
    if (g.nfuncs) buf_putc(&g.out, '\n');

    for (int i = 0; i < g.nfuncs; i++) gen_function(&g, i, g.funcs[i]);
    if (g.nfuncs) buf_putc(&g.out, '\n');

    cg_line(&g, "int main(int argc, char **argv) {");
    g.indent++;
    cg_line(&g, "(void)argc; (void)argv;");
    cg_line(&g, "Env *g = env_new(NULL);");
    cg_line(&g, "Env *env = g;");
    g.loop_depth = 0;
    g.in_function = 0;
    for (int i = 0; i < n; i++) gen_stmt(&g, prog[i]);
    cg_line(&g, "return 0;");
    g.indent--;
    cg_line(&g, "}");
    free(g.funcs);
    return buf_take(&g.out);
}
