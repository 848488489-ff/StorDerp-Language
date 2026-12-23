#include "crt_runtime.h"
#include "sdb_stdlib.h"

static Interp crt_interp;
static int crt_ready = 0;

static void crt_init(void) {
    if (crt_ready) return;
    interp_init(&crt_interp);
    register_builtins(&crt_interp);
    crt_ready = 1;
}

Value *rt_call(Env *env, const char *name, int nargs, Value **args) {
    crt_init();
    Env *saved = crt_interp.env;
    crt_interp.env = env;
    Value *r = NULL;
    for (int i = crt_interp.nbuiltins - 1; i >= 0; i--) {
        if (strcmp(crt_interp.builtins[i].name, name) == 0) {
            r = crt_interp.builtins[i].fn(&crt_interp, args, nargs);
            break;
        }
    }
    if (!r) {
        fprintf(stderr, "StorDerp: runtime error: unknown function '%s'\n", name);
        exit(1);
    }
    crt_interp.env = saved;
    return r;
}

Value *rt_arr(int n, Value **items) {
    Value *arr = val_arr();
    for (int i = 0; i < n; i++) arr_push(arr, items[i]);
    return arr;
}
