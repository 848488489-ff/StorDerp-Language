#ifndef STORDERP_COMMON_H
#define STORDERP_COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <math.h>

/* growable string buffer */
typedef struct { char *data; size_t len, cap; } Buf;
void buf_init(Buf *b);
void buf_putc(Buf *b, char c);
void buf_puts(Buf *b, const char *s);
char *buf_take(Buf *b);

/* allocation helpers (abort on OOM) */
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);

/* dynamic value model (no first-class functions; calls are resolved by name) */
typedef struct Value Value;
typedef struct Env Env;

enum { VAL_NIL, VAL_NUM, VAL_BOOL, VAL_STR, VAL_ARR };

struct Value {
    int type;
    union {
        double num;
        int b;
        char *str;
        struct { Value **v; int len, cap; } arr;
    } as;
};

struct Env {
    Env *parent;
    char **names;
    Value **vals;
    int n, cap;
};

Value *val_nil(void);
Value *val_num(double n);
Value *val_bool(int b);
Value *val_str(char *s);
Value *val_arr(void);
void arr_push(Value *arr, Value *item);

void value_print_to(Buf *b, Value *v);
char *value_to_string(Value *v);
int value_truthy(Value *v);
int value_equal(Value *l, Value *r);

/* shared operations, used by both the bytecode VM and the C backend */
double value_as_num(Value *v);
Value *value_add(Value *a, Value *b);
Value *value_sub(Value *a, Value *b);
Value *value_mul(Value *a, Value *b);
Value *value_div(Value *a, Value *b);
Value *value_mod(Value *a, Value *b);
Value *value_lt(Value *a, Value *b);
Value *value_le(Value *a, Value *b);
Value *value_gt(Value *a, Value *b);
Value *value_ge(Value *a, Value *b);
Value *value_neg(Value *a);
Value *value_not(Value *a);
Value *value_index(Value *obj, Value *idx);
int value_len_int(Value *v);

Env *env_new(Env *parent);
Value *env_get(Env *e, const char *name);
void env_define(Env *e, const char *name, Value *v);
int env_assign(Env *e, const char *name, Value *v);
Value *env_load(Env *e, const char *name);   /* nil when undefined */
void env_store(Env *e, const char *name, Value *v); /* assign, or define here */

#endif
