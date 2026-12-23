#ifndef STORDERP_CGEN_H
#define STORDERP_CGEN_H

#include "parser.h"

/* Transpile a StorDerp AST into a standalone C translation unit.
 * Returns a heap-allocated string; the caller owns it. */
char *cgen_program(Stmt **prog, int n);

#endif
