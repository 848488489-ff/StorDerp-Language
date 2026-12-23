#include "common.h"

void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) { fprintf(stderr, "StorDerp: out of memory\n"); exit(1); }
    return p;
}
void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n ? n : 1);
    if (!q) { fprintf(stderr, "StorDerp: out of memory\n"); exit(1); }
    return q;
}
char *xstrdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *d = xmalloc(n);
    memcpy(d, s, n);
    return d;
}
char *xstrndup(const char *s, size_t n) {
    char *d = xmalloc(n + 1);
    memcpy(d, s, n);
    d[n] = 0;
    return d;
}

void buf_init(Buf *b) { b->data = NULL; b->len = 0; b->cap = 0; }
void buf_putc(Buf *b, char c) {
    if (b->len + 2 > b->cap) {
        b->cap = b->cap ? b->cap * 2 : 64;
        b->data = xrealloc(b->data, b->cap);
    }
    b->data[b->len++] = c;
    b->data[b->len] = 0;
}
void buf_puts(Buf *b, const char *s) { while (*s) buf_putc(b, *s++); }
char *buf_take(Buf *b) {
    if (!b->data) { b->data = xmalloc(1); b->data[0] = 0; }
    return b->data;
}

/* Values are immutable-by-identity and never freed individually, so they
 * come from a simple chunked bump allocator instead of one malloc() each. */
typedef struct ValChunk {
    struct ValChunk *next;
    int used;
    Value vals[4096];
} ValChunk;

static Value *alloc_value(void) {
    static ValChunk *chunks = NULL;
    if (!chunks || chunks->used >= 4096) {
        ValChunk *c = xmalloc(sizeof(ValChunk));
        c->next = chunks;
        c->used = 0;
        chunks = c;
    }
    return &chunks->vals[chunks->used++];
}

Value *val_nil(void) { Value *v = alloc_value(); v->type = VAL_NIL; return v; }
Value *val_num(double n) { Value *v = alloc_value(); v->type = VAL_NUM; v->as.num = n; return v; }
Value *val_bool(int b) { Value *v = alloc_value(); v->type = VAL_BOOL; v->as.b = b ? 1 : 0; return v; }
Value *val_str(char *s) { Value *v = alloc_value(); v->type = VAL_STR; v->as.str = s; return v; }
Value *val_arr(void) {
    Value *v = alloc_value();
    v->type = VAL_ARR;
    v->as.arr.v = NULL; v->as.arr.len = 0; v->as.arr.cap = 0;
    return v;
}
void arr_push(Value *arr, Value *item) {
    if (arr->as.arr.len + 1 > arr->as.arr.cap) {
        arr->as.arr.cap = arr->as.arr.cap ? arr->as.arr.cap * 2 : 8;
        arr->as.arr.v = xrealloc(arr->as.arr.v, arr->as.arr.cap * sizeof(Value *));
    }
    arr->as.arr.v[arr->as.arr.len++] = item;
}

static void fmt_number(Buf *b, double n) {
    char tmp[64];
    if (n == floor(n) && fabs(n) < 1e15) snprintf(tmp, sizeof(tmp), "%.0f", n);
    else snprintf(tmp, sizeof(tmp), "%g", n);
    buf_puts(b, tmp);
}
void value_print_to(Buf *b, Value *v) {
    switch (v->type) {
        case VAL_NIL: buf_puts(b, "nil"); break;
        case VAL_NUM: fmt_number(b, v->as.num); break;
        case VAL_BOOL: buf_puts(b, v->as.b ? "true" : "false"); break;
        case VAL_STR: buf_puts(b, v->as.str); break;
        case VAL_ARR:
            buf_putc(b, '[');
            for (int i = 0; i < v->as.arr.len; i++) {
                if (i) buf_puts(b, ", ");
                value_print_to(b, v->as.arr.v[i]);
            }
            buf_putc(b, ']');
            break;
        default: buf_puts(b, "<value>"); break;
    }
}
char *value_to_string(Value *v) {
    Buf b; buf_init(&b);
    value_print_to(&b, v);
    return buf_take(&b);
}
int value_truthy(Value *v) {
    switch (v->type) {
        case VAL_NIL: return 0;
        case VAL_BOOL: return v->as.b;
        case VAL_NUM: return v->as.num != 0;
        case VAL_STR: return v->as.str[0] != 0;
        case VAL_ARR: return v->as.arr.len != 0;
        default: return 1;
    }
}
int value_equal(Value *l, Value *r) {
    if (l->type != r->type) {
        if ((l->type == VAL_NUM && r->type == VAL_BOOL) || (l->type == VAL_BOOL && r->type == VAL_NUM)) {
            double a = l->type == VAL_NUM ? l->as.num : l->as.b;
            double b = r->type == VAL_NUM ? r->as.num : r->as.b;
            return a == b;
        }
        return 0;
    }
    switch (l->type) {
        case VAL_NIL: return 1;
        case VAL_NUM: return l->as.num == r->as.num;
        case VAL_BOOL: return l->as.b == r->as.b;
        case VAL_STR: return strcmp(l->as.str, r->as.str) == 0;
        case VAL_ARR: {
            if (l->as.arr.len != r->as.arr.len) return 0;
            for (int i = 0; i < l->as.arr.len; i++)
                if (!value_equal(l->as.arr.v[i], r->as.arr.v[i])) return 0;
            return 1;
        }
        default: return l == r;
    }
}

/* ---------------- shared operations ---------------- */

double value_as_num(Value *v) {
    if (v->type == VAL_NUM) return v->as.num;
    if (v->type == VAL_BOOL) return v->as.b;
    if (v->type == VAL_NIL) return 0;
    fprintf(stderr, "StorDerp: runtime error: expected a number, got %s\n",
            v->type == VAL_STR ? "string" : "array");
    exit(1);
}

Value *value_add(Value *a, Value *b) {
    if (a->type == VAL_STR || b->type == VAL_STR) {
        char *sa = value_to_string(a);
        char *sb = value_to_string(b);
        Buf buf; buf_init(&buf);
        buf_puts(&buf, sa);
        buf_puts(&buf, sb);
        free(sa); free(sb);
        return val_str(buf_take(&buf));
    }
    if (a->type == VAL_ARR && b->type == VAL_ARR) {
        Value *r = val_arr();
        for (int i = 0; i < a->as.arr.len; i++) arr_push(r, a->as.arr.v[i]);
        for (int i = 0; i < b->as.arr.len; i++) arr_push(r, b->as.arr.v[i]);
        return r;
    }
    return val_num(value_as_num(a) + value_as_num(b));
}
Value *value_sub(Value *a, Value *b) { return val_num(value_as_num(a) - value_as_num(b)); }
Value *value_mul(Value *a, Value *b) { return val_num(value_as_num(a) * value_as_num(b)); }
Value *value_div(Value *a, Value *b) {
    double d = value_as_num(b);
    if (d == 0) { fprintf(stderr, "StorDerp: runtime error: division by zero\n"); exit(1); }
    return val_num(value_as_num(a) / d);
}
Value *value_mod(Value *a, Value *b) {
    double d = value_as_num(b);
    if (d == 0) { fprintf(stderr, "StorDerp: runtime error: modulo by zero\n"); exit(1); }
    return val_num(fmod(value_as_num(a), d));
}

static int cmp_values(Value *a, Value *b, int *is_str) {
    if (a->type == VAL_STR && b->type == VAL_STR) {
        *is_str = 1;
        return strcmp(a->as.str, b->as.str);
    }
    *is_str = 0;
    double x = value_as_num(a), y = value_as_num(b);
    return x < y ? -1 : x > y ? 1 : 0;
}
Value *value_lt(Value *a, Value *b) { int s; return val_bool(cmp_values(a, b, &s) < 0); }
Value *value_le(Value *a, Value *b) { int s; return val_bool(cmp_values(a, b, &s) <= 0); }
Value *value_gt(Value *a, Value *b) { int s; return val_bool(cmp_values(a, b, &s) > 0); }
Value *value_ge(Value *a, Value *b) { int s; return val_bool(cmp_values(a, b, &s) >= 0); }
Value *value_neg(Value *a) { return val_num(-value_as_num(a)); }
Value *value_not(Value *a) { return val_bool(!value_truthy(a)); }

int value_len_int(Value *v) {
    if (v->type == VAL_ARR) return v->as.arr.len;
    if (v->type == VAL_STR) return (int)strlen(v->as.str);
    return 0;
}
Value *value_index(Value *obj, Value *idx) {
    int i = (int)value_as_num(idx);
    if (obj->type == VAL_ARR) {
        if (i < 0) i += obj->as.arr.len;
        if (i >= 0 && i < obj->as.arr.len) return obj->as.arr.v[i];
        return val_nil();
    }
    if (obj->type == VAL_STR) {
        int len = (int)strlen(obj->as.str);
        if (i < 0) i += len;
        if (i >= 0 && i < len) {
            char s[2] = { obj->as.str[i], 0 };
            return val_str(xstrdup(s));
        }
        return val_nil();
    }
    return val_nil();
}

Env *env_new(Env *parent) {
    Env *e = xmalloc(sizeof(Env));
    e->parent = parent; e->names = NULL; e->vals = NULL; e->n = 0; e->cap = 0;
    return e;
}
/* Names are kept by pointer (program name strings live for the whole run),
 * so identical string literals usually match with a single pointer compare. */
static int name_eq(const char *a, const char *b) { return a == b || strcmp(a, b) == 0; }

Value *env_get(Env *e, const char *name) {
    for (Env *cur = e; cur; cur = cur->parent)
        for (int i = cur->n - 1; i >= 0; i--)
            if (name_eq(cur->names[i], name)) return cur->vals[i];
    return NULL;
}
void env_define(Env *e, const char *name, Value *v) {
    /* redefining a name in the same scope updates its slot (keeps loops O(1) in env size) */
    for (int i = e->n - 1; i >= 0; i--)
        if (name_eq(e->names[i], name)) { e->vals[i] = v; return; }
    if (e->n + 1 > e->cap) {
        e->cap = e->cap ? e->cap * 2 : 8;
        e->names = xrealloc(e->names, e->cap * sizeof(char *));
        e->vals = xrealloc(e->vals, e->cap * sizeof(Value *));
    }
    e->names[e->n] = (char *)name;
    e->vals[e->n] = v;
    e->n++;
}
int env_assign(Env *e, const char *name, Value *v) {
    for (Env *cur = e; cur; cur = cur->parent)
        for (int i = cur->n - 1; i >= 0; i--)
            if (name_eq(cur->names[i], name)) { cur->vals[i] = v; return 1; }
    return 0;
}
Value *env_load(Env *e, const char *name) {
    Value *v = env_get(e, name);
    return v ? v : val_nil();
}
void env_store(Env *e, const char *name, Value *v) {
    if (!env_assign(e, name, v)) env_define(e, name, v);
}
