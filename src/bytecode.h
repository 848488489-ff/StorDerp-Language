#ifndef STORDERP_BYTECODE_H
#define STORDERP_BYTECODE_H

#include "parser.h"

typedef enum {
    OP_CONST, OP_NIL, OP_TRUE, OP_FALSE,
    OP_LOAD, OP_STORE, OP_DEFINE,
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE,
    OP_AND, OP_OR, OP_NOT, OP_NEG,
    OP_JUMP, OP_JUMP_FALSE, OP_JUMP_FALSE_OR_POP, OP_JUMP_TRUE_OR_POP,
    OP_CALL, OP_RETURN,
    OP_NEWARR, OP_GETIDX, OP_SETIDX, OP_LEN,
    OP_POP, OP_HALT
} OpCode;

typedef struct { unsigned char op; int arg; } Instr;

typedef struct Func Func;

typedef struct Code {
    Instr *code;
    int n, cap;
    Value **consts;
    int nconst, ccap;
    /* function table shared by the root Code and every function's Code */
    Func **funcs;
    int nfuncs, fcap;
} Code;

struct Func {
    char *name;
    char **params;
    int nparams;
    Code code;
};

typedef struct Interp Interp;
typedef struct {
    char *name;
    int nparams;
    Value *(*fn)(Interp *in, Value **args, int nargs);
} Builtin;

struct Interp {
    Env *global;
    Env *env;
    Builtin *builtins;
    int nbuiltins, bcap;
};

void interp_init(Interp *in);
void interp_add_builtin(Interp *in, const char *name, int nparams,
                        Value *(*fn)(Interp *, Value **, int));

/* AST -> bytecode. Function definitions are stored in main->funcs. */
void compile_program(Stmt **prog, int n, Code *main);

/* Execute bytecode. Returns the value passed to the top-level give, or nil. */
Value *vm_run(Interp *in, Code *code);

/* .sdbc (StorDerp bytecode) serialization */
int code_serialize(Code *main, const char *path);
Code *code_deserialize(const char *path);

#endif
