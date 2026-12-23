#ifndef STORDERP_CRT_RUNTIME_H
#define STORDERP_CRT_RUNTIME_H

/* Runtime support for programs produced by the StorDerp -> C backend. */
#include "bytecode.h"

Value *rt_call(Env *env, const char *name, int nargs, Value **args);
Value *rt_arr(int n, Value **items);

static inline Value *rt_eq(Value *a, Value *b) { return val_bool(value_equal(a, b)); }
static inline Value *rt_ne(Value *a, Value *b) { return val_bool(!value_equal(a, b)); }

/* short-circuit logical operators (GNU C statement expressions) */
#define RT_AND(l, r) ({ Value *_sd_a = (l); value_truthy(_sd_a) ? (r) : _sd_a; })
#define RT_OR(l, r)  ({ Value *_sd_a = (l); value_truthy(_sd_a) ? _sd_a : (r); })

#endif
