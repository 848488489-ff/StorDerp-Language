# StorDerp Usage Manual (English)

> Language version: StorDerp 1.0.0
>
> Other documents: [English README](../README.md) (default) · [中文 README](../README.zh-CN.md) · [中文使用手册](USAGE.zh-CN.md)

This is the complete usage manual for StorDerp: syntax, type system, standard library, command line, both execution modes, `.sdbc` bytecode files, troubleshooting, tests, and performance. Everything described here matches the 1.0.0 implementation in this repository.

---

## Table of contents

1. [Introduction](#1-introduction)
2. [Building and installing](#2-building-and-installing)
3. [Five-minute tour](#3-five-minute-tour)
4. [Execution modes and CLI](#4-execution-modes-and-cli)
5. [Lexical rules](#5-lexical-rules)
6. [Values and types](#6-values-and-types)
7. [Expressions and operators](#7-expressions-and-operators)
8. [Statements](#8-statements)
9. [Functions and scoping](#9-functions-and-scoping)
10. [Standard library reference](#10-standard-library-reference)
11. [Examples and real data analysis](#11-examples-and-real-data-analysis)
12. [Errors and troubleshooting](#12-errors-and-troubleshooting)
13. [Tests](#13-tests)
14. [Performance](#14-performance)
15. [Project layout](#15-project-layout)
16. [Known limitations](#16-known-limitations)
17. [Extending StorDerp](#17-extending-storderp)

---

## 1. Introduction

StorDerp is a small dynamically typed language written in C, aimed at three jobs:

- **Sorting** — C-speed built-ins `sort` / `rsort`, plus full support for hand-written bubble/insertion/quick sort for comparison or teaching.
- **Data analysis** — `sum`, `mean`, `median`, `mode`, `variance`, `stddev`, `percentile`, `range_stats`, `unique`, `count`, plus `parse_csv` / `read_file` / `read_lines` to work on CSV files directly.
- **Quick scripts** — a single `.sd` file runs immediately in the interpreter, or can be transpiled to C and built into a standalone native executable with one command.

Core design:

| Aspect | Detail |
| --- | --- |
| Implementation | C (C11 + GNU extensions, built with GCC) |
| Value model | Dynamic: `nil`, booleans, numbers (IEEE-754 double), strings, arrays |
| Execution | **Interpreted** (bytecode + stack VM) and **compiled** (AST → C → gcc → native exe) |
| Bytecode file | `.sdbc` with magic `SDRPBC01`, similar in spirit to Python's `.pyc` |
| Semantic parity | Both modes share `value.c` (operations, comparison, indexing, environments) and `stdlib.c` (all built-ins) |
| Syntax flavor | `a ! 8` defines, `%a%` references, `&+ &- &* &/ ...` operate, `%a% &* 2 = b` computes and assigns, `export(...)` prints |

All source code lives in `src/`, split across multiple files by responsibility (see [Project layout](#15-project-layout)); nothing is dumped into `main.c`.

---

## 2. Building and installing

### 2.1 Requirements

- **GCC** (MinGW-w64 / MSYS2 / Linux / macOS) with support for `-std=gnu11`. Verified on Windows with MinGW-W64 i686 GCC 16.1.0.
- **Python 3** (optional): only for the test runner `tests/run_tests.py`.
- No `make`, CMake, or third-party libraries required.

### 2.2 One-command build

Windows (`cmd` or PowerShell):

```bat
cd D:\桌面\StorDerp-Language
build.bat
```

MSYS2 / Linux / macOS:

```sh
cd /path/to/StorDerp-Language
sh build.sh
```

Both scripts run the equivalent of:

```sh
gcc -O2 -std=gnu11 -Wall -Wextra -Wno-format-truncation -o storderp.exe \
    src/main.c src/value.c src/lexer.c src/parser.c src/bytecode.c src/stdlib.c src/cgen.c -lm
```

On Linux/macOS the output is still named `storderp.exe` (the scripts keep the suffix for path consistency); run `./storderp.exe`.

### 2.3 Installation and `STORDERP_HOME`

`storderp.exe` can interpret scripts from any directory. **Compiled mode** (`compile` / `--compile`) additionally needs the runtime sources under `src/` (`crt_runtime.c` and friends) to generate and build C programs. Lookup order:

1. `src/` under the directory named by the `STORDERP_HOME` environment variable;
2. `src/` next to `storderp.exe`;
3. `src/` in the parent of the directory containing `storderp.exe` (e.g. exe in `bin/`, sources in `src/`);
4. `src/` in the current working directory.

If you copy `storderp.exe` somewhere else, set `STORDERP_HOME` to the repository root or bring `src/` along. Native executables produced by `compile` are fully standalone: they need neither `storderp.exe` nor `src/`.

### 2.4 Environment variables

| Variable | Purpose | Default |
| --- | --- | --- |
| `CC` | C compiler invoked by `compile` | `gcc` |
| `STORDERP_HOME` | StorDerp installation directory (used to locate `src/`) | unset |

---

## 3. Five-minute tour

Create `hello.sd`:

```storderp
// Define with !, reference variables as %name%
a ! 8
%a% &* 2 = b
export("Hello from StorDerp!")
export("a = %a%, b = %b%")
export("a + b = ", %a% &+ %b%)
```

Run it three ways:

```sh
./storderp.exe run hello.sd        # interpret (parse -> bytecode -> VM)
./storderp.exe hello.sd            # same, implicit "run"
./storderp.exe bc hello.sd         # write hello.sdbc
./storderp.exe runbc hello.sdbc    # execute saved bytecode
./storderp.exe compile hello.sd    # generate hello.exe (C + gcc)
./hello.exe                        # run the standalone native program
```

Output:

```text
Hello from StorDerp!
a = 8, b = 16
a + b =  24
```

> Note the two spaces before `24` on the last line: the string argument ends with a space, and `export` also separates arguments with one space. `export` prints arguments separated by a single space and adds a trailing newline.

---

## 4. Execution modes and CLI

### 4.1 Command overview

```text
storderp <file.sd>                      compile to bytecode and run (interpreter)
storderp run <file.sd>                  same as above
storderp compile <file.sd> [-o out]     transpile to C, compile with gcc, run natively
storderp bc <file.sd> [-o out.sdbc]     compile and save bytecode (.sdbc, like .pyc)
storderp runbc <file.sdbc>              execute a saved bytecode file
storderp c <file.sd> [-o out.c]         write the generated C source (default <name>.c)
storderp --interpret <file.sd>          alias for run
storderp --compile <file.sd> [-o out]   alias for compile
storderp --emit-bc <file.sd> [-o out]   alias for bc
storderp --version | --help
```

Additional accepted aliases: `--interp` (run), `--build` (compile), `--bytecode` (bc), `--run-bc` (runbc), `--emit-c` (as a command, equivalent to `c`).

Options:

| Option | Commands | Meaning |
| --- | --- | --- |
| `-o <path>` / `--output <path>` | `compile`, `bc`, `c` | output path |
| `--emit-c <path>` | `compile` | also save the generated C translation unit |

Default output names: the input file's base name (directory and final extension stripped).

- `bc foo.sd` → `foo.sdbc` in the current directory
- `c foo.sd` → `foo.c` in the current directory
- `compile foo.sd` → `foo.exe` on Windows, `foo` elsewhere

CLI conventions:

- Errors go to **stderr** prefixed with `StorDerp: `; normal output goes to **stdout** (including the informational messages of `bc` and `c`).
- Every error (lexical, parse, compile, runtime, C build failure, missing `src/`) returns exit code `1`; success returns `0`; `exit(code)` returns `code`; top-level `give` ends the program normally with code `0`.
- Paths may contain spaces and non-ASCII characters (see 4.5).

### 4.2 Interpreted mode (`run` / implicit / `--interpret`)

Pipeline:

1. `src/lexer.c` tokenizes the source (illegal characters, malformed `%var%`, and unknown `&` operators fail immediately).
2. `src/parser.c` builds an AST.
3. `src/bytecode.c` compiles the AST to stack bytecode (functions go into a shared function table, `each` is lowered to a counted loop, `stop`/`skip` become jumps validated against loop context, `&and`/`&or` become short-circuit jumps).
4. `vm_run` (in the same file) executes the bytecode.

Interpreted mode starts instantly and needs no gcc — ideal for scripts and debugging.

### 4.3 Bytecode files `.sdbc` (`bc` / `runbc`)

`bc` serializes compiled code to a binary `.sdbc` file, like Python's `.pyc`:

```sh
./storderp.exe bc examples/fib.sd -o fib.sdbc
# StorDerp: wrote bytecode to fib.sdbc (123 instructions, 30 constants, 3 functions)
./storderp.exe runbc fib.sdbc
```

Format (all integers little-endian 32-bit, floats little-endian IEEE-754 double):

```text
offset  content
0       8-byte magic "SDRPBC01"
8       int32  nfuncs
12      Code   main
...     function table, each entry:
          string name         (int32 length + bytes, no NUL)
          int32  nparams
          string params[nparams]
          Code   code
```

`Code`:

```text
int32 nconst
nconst Values (int32 type tag + payload):
    VAL_NIL(0)  nothing
    VAL_NUM(1)  float64
    VAL_BOOL(2) int32
    VAL_STR(3)  string
    VAL_ARR(4)  int32 length + recursively encoded items
int32 n
n instructions: 1-byte opcode + int32 argument each
```

Loader checks:

- missing file → `cannot open bytecode file`
- first 8 bytes not `SDRPBC01` (including empty files) → `is not a StorDerp bytecode file (bad magic)`
- truncation or invalid counts/tags → `corrupted bytecode file`

Important: the loader validates structure and magic only. It does **not** verify that each opcode is valid or that jump targets lie inside the code (`.sdbc` is meant as a trusted local build artifact). Do not run `.sdbc` files from untrusted sources.

`.sdbc` is platform-independent on any little-endian IEEE-754 machine (x86/x64/ARM). It stores no timestamps or source paths, so identical sources produce identical bytes.

### 4.4 Compiled mode (`compile` / `--compile`)

Pipeline:

1. Lex and parse to an AST.
2. `src/cgen.c` translates the AST into one self-contained C file `main.c`:
   - user functions become `static Value *sd_fn_<index>(Env *g, Value **args, int nargs)`;
   - calls are resolved at generation time to `sd_fn_<index>` using a last-definition-wins map; unknown names go through the shared built-in dispatcher `rt_call(env, "name", ...)`;
   - `&and` / `&or` use GNU statement-expression macros `RT_AND` / `RT_OR` to short-circuit and return the deciding operand;
   - a top-level `give` emits `return 0;`.
3. StorDerp creates an ASCII temp directory `storderp_build_<pid>`, copies the runtime files `common.h`, `lexer.h`, `parser.h`, `bytecode.h`, `sdb_stdlib.h`, `crt_runtime.h`, `value.c`, `stdlib.c`, `crt_runtime.c` plus the generated `main.c`, and runs:

   ```sh
   gcc -O2 -std=gnu11 -o prog.exe main.c crt_runtime.c stdlib.c value.c -lm
   ```

   (on Linux/macOS the output is `prog` without `.exe`).
4. It copies `prog.exe` to the `-o` path (default `<input base>.exe`) and removes the temp directory.

Why a temp directory: MinGW gcc on Windows is fragile with non-ASCII and space-containing paths. Building in a pure-ASCII temp directory avoids that entirely while still allowing arbitrary Chinese/space-containing input and output paths.

The resulting native executable statically links the StorDerp value model, standard library, and runtime; it needs neither `storderp.exe` nor `src/` at runtime.

Common invocations:

```sh
./storderp.exe compile examples/hello.sd -o hello.exe
./storderp.exe compile examples/hello.sd -o hello.exe --emit-c hello_gen.c
./storderp.exe c examples/hello.sd -o hello.c
```

C output from `--emit-c` or `c` can be compiled by hand (`-I` pointing at `src`):

```sh
gcc -O2 -std=gnu11 -I src hello.c src/value.c src/stdlib.c src/crt_runtime.c -lm -o hello_from_c.exe
```

If gcc is not on PATH, `compile` reports `C compilation failed` and reminds you to install gcc or set `CC`.

### 4.5 Other directories, Unicode paths, standalone use

- Input `.sd` paths and `-o` output paths may be relative, absolute, or contain spaces and Unicode. `compile` always builds inside an ASCII temp directory.
- `storderp.exe run/compile` works from any working directory. Relative paths **inside a script** (`read_file("data.csv")`) are resolved against the **process working directory**, not the script's directory. For example `examples/csv_report.sd` reads `examples/data/scores.csv`, so run it from the repository root.
- If you copy `storderp.exe` elsewhere, set `STORDERP_HOME` for `compile`:

  ```sh
  set STORDERP_HOME=D:\桌面\StorDerp-Language
  C:\tools\storderp.exe compile hello.sd -o hello.exe
  ```

### 4.6 Semantic parity between modes

Interpreted and compiled programs share the exact same C implementations of:

- runtime operations in `src/value.c`: `value_add/sub/mul/div/mod/lt/le/gt/ge/neg/not/equal/index/len/as_num/truthy`, display formatting, and environment operations;
- the standard library in `src/stdlib.c`: every built-in, including `export`'s `%var%` interpolation.

Therefore a program's stdout is byte-identical across `run`, `runbc`, and `compile`, and error messages match as well (apart from C build diagnostics). The test suite compares all three modes for every case.

One theoretical difference: the C compiler may fold floating-point constants while the VM evaluates bytecode step by step. There is no observable difference for normal double arithmetic.

---

## 5. Lexical rules

### 5.1 Whitespace and comments

- Spaces, tabs, `\r`, `\n` are whitespace and usually insignificant.
- Comments run from `//` to end of line. There are no `/* */` block comments.
- Statements are separated by newlines or optional semicolons `;`. A lone semicolon is an empty statement.

### 5.2 Identifiers

- Identifiers start with a letter or underscore and continue with letters, digits, or underscores: `[A-Za-z_][A-Za-z0-9_]*`.
- Keywords (cannot be used as **bare** identifiers):

  `when` `else` `loop` `each` `in` `func` `give` `stop` `skip` `true` `false` `nil`

- As **variable names** they are always written `%name%`. `%when%` is lexically legal (the scanner between `%` accepts any identifier characters) but not recommended.
- Function names, parameter names, assignment targets, and the `name` in `name ! expr` are bare identifiers; function **calls** are `name(...)`. A bare identifier anywhere else is a parse error:

  ```text
  StorDerp: parse error: bare identifier must be written as %name% or name(...) (line N)
  ```

### 5.3 Variable references `%name%`

- Written `%name%`.
- `%` must be followed by identifier characters and a closing `%`, otherwise:

  ```text
  StorDerp: malformed variable reference near '%' on line N
  ```

  Examples that trigger it: `% a%`, `%1a%`, `%%`, a lone `%`, `a % b`. Note `%` is not the modulo operator — that is `&%`.
- Reading an undefined variable yields `nil`; it is not an error (see 9.2 for scoping).

### 5.4 Number literals

- Start with a digit, or `.` followed by a digit (`.5` is valid); parsed as a `double` with C `strtod` rules.
- Decimals and exponents: `3.14`, `1e6`, `2.5E-3`, `.5`.
- All numbers are doubles; there is no separate integer type.
- **There is no negative literal**: `-5` is an illegal character. Write `&-5` or `&-(2 &+ 3)`.

### 5.5 String literals

- Single quotes `'...'` and double quotes `"..."` are equivalent; contents are stored as bytes (UTF-8 text is kept as-is).
- Escapes: `\n`, `\t`, `\r`, `\\`, `\"`, `\'`. Any other `\x` drops the backslash and keeps `x` (`"\q"` becomes `q`).
- Literal newlines are allowed inside strings and count toward line numbers.
- An unterminated string silently consumes the rest of the file (no error). Known limitation; keep an eye on syntax highlighting.

### 5.6 Operators and punctuation

| Token | Meaning |
| --- | --- |
| `&+` | add / string concatenation / array concatenation |
| `&-` | subtract; unary negation (prefix) |
| `&*` | multiply |
| `&/` | divide |
| `&%` | modulo (`fmod`) |
| `&==` | equal (also accepts `&=`) |
| `&!=` | not equal (also accepts `&!`) |
| `&<` `&<=` | less than, less or equal |
| `&>` `&>=` | greater than, greater or equal |
| `&and` | logical and (short-circuit, returns an operand) |
| `&or` | logical or (short-circuit, returns an operand) |
| `&not` | logical not (prefix, returns a boolean) |
| `!` | variable definition: `name ! expr` |
| `=` | assignment: `expr = name` |
| `( )` `[ ]` `{ }` `,` `;` | grouping, arrays/indexing, blocks, comma, optional semicolon |

Notes:

- `&and` / `&or` / `&not` must not be followed by an identifier character, so `&not%x%` works (the next char is `%`) and `&and(` works.
- Unknown `&x` pairs report `unknown operator '&x' on line N` (e.g. `&^`).
- Any other unknown character reports `unexpected character 'c' on line N`.

---

## 6. Values and types

StorDerp is dynamically typed with five value types; `type(x)` returns these names:

| Type | Type name | Literal examples | Notes |
| --- | --- | --- | --- |
| nil | `nil` | `nil` | undefined variables, out-of-range indexes, functions without a value |
| bool | `bool` | `true` `false` | |
| number | `number` | `42`, `3.14`, `.5`, `1e9` | IEEE-754 double |
| string | `string` | `"hi"`, `'hi'` | NUL-terminated byte sequence |
| array | `array` | `[1, "a", true, [2]]` | mutable, nestable, heterogeneous |

There are no dictionaries/objects, tuples, structs, or first-class functions. `type()` with no argument returns `"nil"`.

### 6.1 Display format

`export`, `str()`, string concatenation, and `%var%` interpolation all use one format:

| Value | Display |
| --- | --- |
| `nil` | `nil` |
| `true` / `false` | `true` / `false` |
| integral number (`|n| < 1e15` and equal to its integer truncation) | decimal without a decimal point: `42`, `-5`, `1000000` |
| other numbers | C `%g` (6 significant digits): `2.66667`, `1.5e+20` |
| string | raw contents, **no quotes** |
| array | `[item1, item2, ...]`, items formatted recursively; strings inside arrays are not quoted either |

So `export([1, "two", [3]])` prints `[1, two, [3]]`. Because non-integral numbers use `%g`, round for display with `round(x &* 100) &/ 100` (see `examples/minetrack_report.sd`).

### 6.2 Truthiness

Used by `when`, `loop`, `&and`, `&or`, `&not`:

| Value | Truthy? |
| --- | --- |
| `nil` | false |
| `false` / `true` | false / true |
| `0` (including `-0`) | false; other numbers true |
| `""` | false; non-empty strings true |
| `[]` | false; non-empty arrays true |

### 6.3 Equality (`&==` `&!=`)

- Compares types first, with a special case **between numbers and booleans**: `true &== 1` and `false &== 0` are true; `nil &== false` is false.
- Two numbers compare numerically: `1 &== 1.0` is true.
- Two strings compare by bytes.
- Two arrays are equal when lengths match and items are recursively equal.
- Two `nil`s are equal.
- Different types are otherwise unequal (`1 &== "1"` is false).

`&!=` is the negation of `&==`.

### 6.4 Ordering (`&<` `&<=` `&>` `&>=`)

- When both operands are strings, comparison is lexicographic via `strcmp` (`"apple" &< "banana"` is true).
- Otherwise operands are converted to numbers: numbers as-is, `true` 1, `false` 0, `nil` 0; a string or array in this numeric comparison raises `expected a number, got string/array`.

### 6.5 Arithmetic

- `&+`:
  - if either side is a string → both sides convert to display strings and concatenate (`"x" &+ 1` → `"x1"`, `1 &+ "x"` → `"1x"`);
  - if both sides are arrays → a new array with both sides' elements (shallow concatenation; inputs unchanged);
  - otherwise numeric addition.
- `&-`, `&*`: numeric.
- `&/`: numeric; divisor 0 raises `runtime error: division by zero` and exits with code 1.
- `&%`: `fmod`; result sign follows the dividend (`7 &% 3 == 1`, `&-7 &% 3 == -1`, `7.5 &% 2 == 1.5`); divisor 0 raises `modulo by zero`.
- Numeric coercion: numbers as-is, `true`/`false` → 1/0, `nil` → 0; strings and arrays raise `expected a number, got string/array`.
- Unary `&-` negates (numeric coercion); `&not` returns boolean negation of truthiness.

### 6.6 Indexing

- Syntax `obj[index]`, chainable: `%arr%[4][1]`.
- Works on arrays and strings; any other type yields `nil` without error.
- The index is converted to a number and truncated toward zero (`%a%[1.9]` acts like `%a%[1]`).
- Negative indexes count from the end: `%arr%[&-1]` is the last item, `%str%[&-1]` the last byte.
- Out of range yields `nil` without error.
- Indexing a string returns a 1-byte string.
- An index that cannot be coerced to a number (e.g. the string `"1"`) raises `expected a number, got string`.
- To **modify** an element you cannot write `%arr%[i] = x` (assignment's left side is an arbitrary expression and its right side must be a variable name); use `set(%arr%, %i%, %x%)`.

### 6.7 Length

`len(x)` and internal loop length: arrays give element count, strings give byte length (`strlen`), everything else gives 0.

---

## 7. Expressions and operators

### 7.1 Expression forms

| Form | Example | Notes |
| --- | --- | --- |
| literals | `42` `"s"` `true` `nil` | |
| array literals | `[1, 2, "x"]`, `[]` | items evaluated left to right at runtime; commas optional between items (`[1 2]` parses as two items) but recommended; **no trailing comma** |
| variable reference | `%a%` | undefined yields `nil` |
| call | `fib(10)`, `foo()` | arguments evaluated left to right |
| index | `%arr%[0]`, `f()[1]`, `%m%[i][j]` | postfix on any primary/call |
| grouping | `(2 &+ 3) &* 4` | overrides precedence |
| unary | `&-x`, `&not x` | prefix, right-associative, stackable (`&not &not x`) |
| binary | `%a% &+ %b%` | see precedence |

Array literal items are separated by commas; the parser also accepts whitespace-separated items (`[1 2 3]`), but always write commas. A trailing comma (`[1, 2,]`) fails with `expected expression`.

### 7.2 Precedence and associativity

Low to high:

| Level | Operators | Associativity | Meaning |
| --- | --- | --- | --- |
| 1 | `&or` | left | short-circuit or |
| 2 | `&and` | left | short-circuit and |
| 3 | `&==` `&!=` | left | equality |
| 4 | `&<` `&<=` `&>` `&>=` | left | ordering |
| 5 | `&+` `&-` | left | add/concat, subtract |
| 6 | `&*` `&/` `&%` | left | multiply, divide, modulo |
| 7 | `&not`, unary `&-` | right (prefix) | logical not, negation |
| 8 | `expr[index]`, `name(args)` | left (postfix) | indexing, calls |

Notes:

- Unary operators bind tighter than any binary operator, so `&not %a% &== %b%` means `(&not %a%) &== %b%`, not `&not (%a% &== %b%)`. Use parentheses for the latter.
- Equality binds looser than arithmetic: `1 &+ 2 &== 3` means `(1 &+ 2) &== 3`.
- Parentheses override everything.

### 7.3 Short-circuit evaluation and return values

`&and` and `&or` short-circuit and **return the deciding operand itself** (not a forced boolean), like Python/JavaScript:

| Expression | Result |
| --- | --- |
| `false &and f()` | `false`; `f()` is not called |
| `0 &and f()` | `0`; `f()` is not called |
| `1 &and 2` | `2` |
| `true &and f()` | return value of `f()` |
| `true &or f()` | `true`; `f()` is not called |
| `"" &or "fallback"` | `"fallback"` |
| `"ok" &or f()` | `"ok"` |

`&and` returns the left operand when it is falsy, else the right; `&or` returns the left operand when it is truthy, else the right. `tests/cases/control_flow.sd` covers these cases, including `0 &and (1 &/ 0)` proving the right side is skipped.

### 7.4 Evaluation order

- Function arguments evaluate left to right (the call for `p(1)` completes before `p(2)` is evaluated).
- Binary operators evaluate left then right (short-circuit operators skip the right side when decided).
- Array literal items evaluate left to right.

---

## 8. Statements

Statements are separated by newlines or optional semicolons. Blocks `{ ... }` are statement sequences and **do not create variable scopes**: a variable defined inside a `when` branch or loop body with `!` is simply a variable of the enclosing function (or the global scope at top level) and remains visible after the block, provided the block actually ran.

### 8.1 Definition: `name ! expr`

```storderp
a ! 8
s ! "hello"
arr ! [1, 2, 3]
x ! fib(10)
```

- Defines `name` in the current scope with the value of `expr`; if the current scope already has that name, its slot is updated (outer scopes are not searched).
- Inside a function, `name ! ...` always creates/updates a local variable, shadowing any global of the same name (see 9.2).
- The left side must be a bare identifier, not `%name%` or another expression.

### 8.2 Compute and assign: `expr = name`

```storderp
%a% &* 2 = b            // compute a*2, store in b
%a% &+ %b% = sum        // compute a+b, store in sum
%counter% &+ 1 = counter
```

- The left side is any expression; the right side must be a single bare identifier.
- Semantics (`env_store`):
  1. Walk the scope chain (current scope → enclosing function/global) for the nearest existing variable with that name; if found, update it.
  2. If no such variable exists anywhere, create it in the **current scope**.

### 8.3 `!` versus `=`

| Form | Behavior |
| --- | --- |
| `x ! expr` | Define/update `x` in the current scope only. In a function this creates a local and never changes a same-named global. |
| `expr = x` | Find the nearest existing `x` along the scope chain and update it; only create a new variable in the current scope if none exists. |

To mutate a global from inside a function, use `= name`:

```storderp
counter ! 0
func bump(step) {
    %counter% &+ %step% = counter   // updates the global
    give %counter%
}
```

Using `counter ! ...` in the function would instead create a local that shadows the global:

```storderp
g ! 10
func shadow() {
    g ! 5          // local g; the global g stays 10
    give %g%
}
```

In-place built-ins (`set`, `push`, `pop`, `sort`, ...) mutate arrays without reassignment.

### 8.4 `when` conditionals

```storderp
when (cond) {
    ...
} else when (cond2) {
    ...
} else {
    ...
}
```

- The condition must be parenthesized; each branch must be a braced block.
- `else when` (written `else when (...) { ... }`, same line or next line) gives multi-way branches; the final `else` is optional.
- Conditions use the truthiness rules above.

### 8.5 `loop`

```storderp
loop (cond) {
    ...
}
```

- A while loop: evaluates `cond` before every iteration; stops when falsy or when the body executes `stop`.
- A false condition means zero iterations.
- There is no C-style `for (init; cond; step)`; use a counter with `loop`, or use `each`.

```storderp
i ! 0
s ! 0
loop (%i% &< 100) {
    %s% &+ %i% = s
    %i% &+ 1 = i
}
```

### 8.6 `each`

```storderp
each %v% in expr {
    ...
}
```

- The loop variable must be written `%var%`; the expression after `in` can be anything.
- `expr` is evaluated once; the **length is snapshotted** at loop start, so `push`ing into the original array during iteration does not add iterations.
- Supports arrays and strings: arrays yield elements; strings yield 1-byte strings per byte. Other types (e.g. `nil`, numbers) have length 0 and the body never runs.
- The loop variable is updated using the "assign to an existing variable, else define in the current scope" rule (same as `=`), so it keeps the last value after the loop, and keeps its previous value/undefined if the loop runs zero times.
- The loop variable is not scoped to the loop; it lives in the current function/global scope.

```storderp
each %ch% in "abc" {
    export("char: %ch%")
}
```

### 8.7 `stop` and `skip`

- `stop`: break out of the **innermost** `loop` or `each`.
- `skip`: skip the rest of this iteration and continue with the next condition check / next item.
- Both may appear inside `when` branches within a loop and affect only the innermost loop.
- Using them outside a loop (including in a function body that is not inside a loop) is a compile error:

  ```text
  StorDerp: compile error: 'stop' used outside of a loop
  StorDerp: compile error: 'skip' used outside of a loop
  ```

  This is enforced by `run`, `bc`, and `compile` alike.
- Inside a function, loop context is local to the function: a `stop` inside a loop in a function is always valid regardless of where the function is called from.

### 8.8 `give`

- In a function: `give expr` immediately ends the call and returns `expr`; bare `give` returns `nil`.
- Falling off the end of a function body without executing `give` returns `nil`.
- `give` inside `loop` / `each` / `when` returns from the entire function, not just the loop.
- At **top level** (outside any function): `give` immediately ends the whole program with exit code 0 (with or without a value), including from inside a top-level `when` branch. Use `exit(code)` when you need a specific exit code.

### 8.9 Expression statements and empty statements

- A standalone expression is a statement whose result is discarded: `push(%arr%, 1)`, `write_file("a.txt", "x")`, `set(...)`.
- A lone semicolon is an empty statement.

---

## 9. Functions and scoping

### 9.1 Defining functions

```storderp
func fib(n) {
    when (%n% &<= 1) { give %n% }
    give fib(%n% &- 1) &+ fib(%n% &- 2)
}
```

- Function names are bare identifiers; calls are `fib(10)`.
- Parameters may be written bare (`n`) or as `%n%`; both are equivalent:

  ```storderp
  func add(%x%, %y%) {
      give %x% &+ %y%
  }
  ```

- Parameters bind positionally. Calling with **fewer** arguments makes the missing parameters `nil`; calling with **more** arguments ignores extras.
- Functions are not values: you cannot assign them to variables, pass them as arguments, or return them. Calls resolve by name at runtime/generation time.
- Functions can be defined anywhere in the script, including after their call site, because definitions are collected into the function table at compile time:

  ```storderp
  export(is_even(10))     // legal before the definition
  func is_even(n) {
      when (%n% &== 0) { give true }
      give is_odd(%n% &- 1)
  }
  func is_odd(n) {
      when (%n% &== 0) { give false }
      give is_even(%n% &- 1)
  }
  ```

- Function definitions are declarative: the table is complete before the program starts executing (collected in source order, including `func` nodes nested inside `when`/`loop`/`each`/other functions). A definition is not a runtime statement.
- When the same name is defined multiple times, the **last** definition wins (identically in both modes). User functions shadow built-ins for resolution: defining `func min(a, b)` makes every `min(...)` call in your program invoke it instead of built-in `min`.

### 9.2 Scoping rules

- The top-level scope (global) holds top-level variables.
- Every function call creates a fresh local environment whose parent is the **global** environment. So a function sees its parameters, its locals, and globals — but **not the caller's locals** (no closures, no dynamic scoping):

  ```storderp
  func outer() {
      t ! 7
      give inner()
  }
  func inner() {
      give %t%        // nil: outer's local t is invisible
  }
  ```

- Nested function definitions are hoisted to globals and likewise cannot see the enclosing function's locals:

  ```storderp
  func outer(x) {
      func inner(y) { give %y% &* 2 }
      give inner(%x%) &+ 1
  }
  // inner is a global function; inner(5) works anywhere
  ```

- Lookup order: current function's locals (nearest definition/assignment of that name) → globals; if neither exists, `nil`.
- Blocks `{ ... }` do not create variable scopes.
- Each call gets fresh parameter/local slots, so recursive calls do not interfere — recursion and mutual recursion work.

### 9.3 Recursion

Both modes support recursion (bounded by the C stack; each StorDerp call recurses into `vm_run` in the interpreter):

```storderp
func fact(n) {
    when (%n% &<= 1) { give 1 }
    give %n% &* fact(%n% &- 1)
}
```

---

## 10. Standard library reference

All built-ins are implemented in `src/stdlib.c` and registered there. They behave identically in both execution modes. Calling a built-in with the wrong argument count usually does **not** raise an error: missing arguments are handled per function (most numeric functions return 0 or empty), extras are ignored. A few functions return defaults for wrong types, while the statistics functions that require an array as their first argument print `StorDerp: expected an array argument` and exit if it is not an array.

Below, `arr` is an array, `s` a string, `i` an integer index (numbers truncate toward zero).

### 10.1 Output

| Function | Description |
| --- | --- |
| `export(v1, v2, ...)` | Prints arguments to stdout in order, separated by a single space, with a trailing newline. String arguments get `%var%` interpolation (below); other arguments use the display format. Returns `nil`. With no arguments prints just a newline. |
| `print(...)` | Exact synonym of `export`. |

**`%var%` interpolation rules** (only for **string arguments** of `export`/`print`; a string is scanned once):

- Every `%name%` (`name` = one or more letters, digits, underscores) is looked up in the **current environment** (current function locals + globals):
  - found: replaced with its display form (strings inserted raw, arrays as `[a, b]`, numbers in display format);
  - not found: kept literally as `%name%` (no error).
- Unpaired `%` or anything that is not a valid `%name%` stays as-is (`100%`, `%a b%`, undefined `%zzz%`).
- The result is not re-scanned (if a variable's value contains `%x%`, it is not expanded again).
- Other functions (`str`, `write_file`, `&+`, ...) do **not** interpolate.

```storderp
name ! "world"
export("hello %name%!")
n ! 123
export("quotes: \"hi\" slash: \\", "n+1=", %n% &+ 1)
```

### 10.2 Arrays and general utilities

| Function | Arguments | Return / behavior |
| --- | --- | --- |
| `len(x)` | any | array length; string byte length; `0` otherwise. |
| `push(arr, v)` | array, any | appends `v` in place and returns `arr`. Returns `nil` if fewer args or the first is not an array. |
| `pop(arr)` | array | removes and returns the last element; empty array or non-array returns `nil`. |
| `sort(arr)` | array | **in-place** ascending sort, returns the same array. When both compared elements are strings, uses lexicographic order; otherwise numeric comparison (coercion: numbers as-is, booleans 0/1, `nil` 0, strings/arrays 0 in mixed comparisons). Uses C `qsort`; not stable. Non-array first arg exits with an error. |
| `rsort(arr)` | array | in-place descending sort, returns the same array, same rules as `sort`. |
| `reverse(arr)` | array | in-place reversal (order, not sorting), returns the same array. |
| `unique(arr)` | array | new array keeping first occurrences of distinct items; equality follows `&==` deep equality. |
| `count(arr, v)` | array, any | number of items deeply equal to `v`; returns `0` if fewer args or the first is not an array. |
| `range(...)` | `()` / `(end)` / `(start, end)` | array of numbers from `start` (default 0) to `end` (default 0), step 1, exclusive of `end`; `start >= end` gives `[]`. |
| `get(obj, idx[, default])` | array/string, number, optional default | same rules as `%obj%[idx]` (negative from end, out of range gives default or `nil`); `default` is `nil` when omitted. Non-numeric `idx` acts as 0. |
| `set(arr, idx, v)` | array, number, any | in-place `arr[idx] = v` (negative from end; out of range ignored). Returns `arr`. |
| `insert(arr, idx, v)` | array, number, any | inserts `v` at `idx` (elements from `idx` shift right); `idx < 0` becomes 0, `idx > len` becomes `len`. Returns `arr`. |
| `remove(arr, idx)` | array, number | removes the element at index `idx` (negative from end; out of range ignored), returns `arr`. Removes by index, not by value. |
| `to_numbers(arr)` | array | new array of numbers: numbers unchanged, booleans 0/1, strings via `atof` (`"x"` → 0, `""` → 0), `nil`/arrays → 0. Non-array first arg exits with an error. |
| `join(arr, sep)` | array, string | converts each element to its display string and joins with `sep`. Returns `""` on wrong types. |
| `contains(x, y)` | string+string or array+any | strings: substring test (case-sensitive); arrays: deep membership test. Returns bool. |
| `range_stats(arr)` | array | returns `[min, max, max-min]`; empty array → `[]`. Non-array first arg exits with an error. |

### 10.3 Statistics

All functions below except `percentile` require an array as the first argument, otherwise they print `expected an array argument` and exit. Non-numeric elements are converted numerically (`as_num`: booleans 0/1, `nil` 0, strings/arrays 0), so **never** pass a column containing empty strings straight to these functions — filter or skip empty values first (see `examples/minetrack_report.sd`).

| Function | Description |
| --- | --- |
| `sum(arr)` | sum of elements; empty array → `0`. |
| `avg(arr)` / `mean(arr)` | arithmetic mean (`avg` and `mean` are two names for the same function); empty array → `0`. |
| `min(arr)` | minimum; empty array → `nil`. |
| `max(arr)` | maximum; empty array → `nil`. |
| `median(arr)` | sorts a copy, returns the middle element or the average of the two middle elements for even length; empty → `nil`. Does not modify the input. |
| `mode(arr)` | most frequent value after sorting (numeric comparison); ties pick the smaller value; empty → `nil`. |
| `variance(arr)` | **population variance** (divide by n), not sample variance (n-1); empty → `0`. |
| `stddev(arr)` | population standard deviation (`sqrt(variance)`). |
| `percentile(arr, p)` | p-th percentile for `p` in 0..100 (clamped; default 50). Uses **linear interpolation**: after sorting, `pos = p/100 * (n-1)`, result `sorted[lo] + (sorted[hi]-sorted[lo]) * (pos-lo)` with `lo=floor(pos)`, `hi=ceil(pos)`. Matches NumPy's default `linear` method and Excel's `PERCENTILE.INC`. Empty → `nil`. Input is not modified. |

### 10.4 Math

| Function | Description |
| --- | --- |
| `abs(x)` | absolute value (`fabs`). |
| `floor(x)` | floor. |
| `ceil(x)` | ceiling. |
| `round(x)` | round to nearest integer using C `round` semantics: halfway cases away from zero (`round(2.5) == 3`, `round(-2.5) == -3`). |
| `sqrt(x)` | square root (negatives yield `nan`/`-nan`, printed as `-nan` or `nan`). |
| `pow(x, y)` | `x` to the power `y`; returns 0 with too few arguments. |

### 10.5 Strings

Strings are **byte** sequences (ASCII case conversion, byte slicing); multibyte UTF-8 characters are not split by character (`len("中")` is 3). On wrong argument types these functions return `""`/`[]`/`0`/`false`/`-1` without error.

| Function | Description |
| --- | --- |
| `upper(s)` | ASCII uppercase; non-string → `""`. |
| `lower(s)` | ASCII lowercase; non-string → `""`. |
| `trim(s)` | strips leading/trailing whitespace (`isspace`: space, `\t`, `\n`, `\r`, etc.). |
| `split(s, sep)` | splits into an array of strings by `sep`, keeping empty fields (`split("a,b,,c", ",")` → `["a","b","","c"]`); `sep == ""` returns `[s]`. |
| `join(arr, sep)` | see 10.2. |
| `contains(s, sub)` | substring test, see 10.2. |
| `index_of(s, sub)` | byte offset of the first occurrence (number), or `-1` if absent / wrong types. |
| `slice(s, start[, end])` | substring from byte offset `start` (default 0) to `end` (default length), exclusive; `start<0` clamps to 0, `end>len` clamps to `len`, `end<start` returns `""`. Strings only (arrays return `""`). |
| `replace(s, from, to)` | replaces every non-overlapping `from` with `to`; empty `from` returns `s` unchanged; replacements are not re-scanned. |
| `str(x)` | converts to its display string (rules in 6.1); no args → `""`. |

### 10.6 Conversions and types

| Function | Description |
| --- | --- |
| `str(x)` | see above. |
| `num(x)` | to number: numbers unchanged; booleans 0/1; strings via `atof` (`"42.5"` → 42.5, `"abc"` → 0, `"12abc"` → 12); `nil`/arrays → 0; no args → 0. |
| `type(x)` | returns `"nil"`, `"bool"`, `"number"`, `"string"`, or `"array"`; no args → `"nil"`. |

### 10.7 Files, CSV, and input

| Function | Description |
| --- | --- |
| `read_file(path)` | reads the whole file in binary mode and returns a string. On failure prints `runtime error: cannot open file 'path'` and exits. Non-string path returns `""`. |
| `write_file(path, data)` | writes `value_to_string(data)` to the file (overwrite/create, binary, no extra newline). Returns `true` on success, `false` if the file cannot be opened; non-string path or missing args → `false`. |
| `read_lines(path)` | reads the file and splits into lines by `\n`, stripping a trailing `\r` from each line; no trailing empty line (`"a\nb\n"` → `["a","b"]`, `"a\nb"` → `["a","b"]`); empty file → `[]`. Fails like `read_file` when the file cannot be opened. |
| `parse_csv(text[, sep])` | parses CSV text into a 2-D array (rows of cell strings). `sep` defaults to `","`; any non-empty literal separator works (empty falls back to `","`). Splits rows on `\n` (stripping a trailing `\r`), splits each row on the literal separator, keeps empty cells (`"a,,b"` → `["a","","b"]`), an empty line becomes `[""]`, and a trailing newline adds no extra row. **Does not** support quoted fields, escaped quotes, embedded newlines, or UTF-8 BOM stripping. |
| `input([prompt])` | if a string `prompt` is given, prints it verbatim (**no** `%var%` interpolation, no newline) and flushes stdout; reads one line from stdin, strips trailing `\n`/`\r`, and returns it; on EOF returns `""`. At most 4095 bytes are read per call (the remainder of a longer line stays buffered for the next call). |

`parse_csv` plus the statistics functions is the main way to analyze tabular data. Empty player counts become `""` and strings would count as 0 in stats, so check `trim(cell) &== ""` and skip before calling stats functions.

### 10.8 System

| Function | Description |
| --- | --- |
| `exit([code])` | terminate immediately with exit code `code` (number truncated to int; default 0). |
| `clock()` | accumulated CPU time of the process in seconds (`clock()/CLOCKS_PER_SEC`); useful for rough timing of a script's own work. |

---

## 11. Examples and real data analysis

Everything under `examples/` runs in all three modes:

```sh
./storderp.exe run examples/<name>.sd
./storderp.exe compile examples/<name>.sd -o examples/<name>.exe && ./examples/<name>.exe
```

Note: `examples/csv_report.sd` and `examples/minetrack_report.sd` use relative paths and must be run from the repository root (`cd` into `StorDerp-Language` first).

### 11.1 `examples/hello.sd`

```storderp
a ! 8
%a% &* 2 = b
export("Hello from StorDerp!")
export("a = %a%, b = %b%")
export("a + b = ", %a% &+ %b%)
```

Output:

```text
Hello from StorDerp!
a = 8, b = 16
a + b =  24
```

### 11.2 `examples/fib.sd`

Recursive `fib(n)` prints `fib(0)` through `fib(11)`; the iterative `fib_fast(40)` prints `102334155`. Demonstrates functions, recursion, `when` early return, `give`, and `loop`.

### 11.3 `examples/sort.sd`

Hand-written bubble sort vs built-in `sort` / `rsort`, plus string sorting. Output:

```text
original    : [42, 7, 19, 3, 25, 11, 2, 31, 7, 16]
bubble sort : [2, 3, 7, 7, 11, 16, 19, 25, 31, 42]
built-in asc: [2, 3, 7, 7, 11, 16, 19, 25, 31, 42]
built-in dsc: [42, 31, 25, 19, 16, 11, 7, 7, 3, 2]
words       : [apple, banana, orange, pear]
```

### 11.4 `examples/analyze.sd`

Descriptive statistics over a sales dataset (`sum`/`mean`/`median`/`mode`/`min`/`max`/`stddev`/`percentile`/`range_stats`), then filtering above-average values and normalizing to 0..100:

```text
=== Sales Analysis ===
count      :  12
total      : 1425
mean       : 118.75
median     : 124.5
mode       : 78
min..max   : 78 .. 155
range      : [78, 155, 77]
Q1 / Q3    : 98.25 / 135.5
stddev     : 23.4632
above mean : [128, 145, 132, 155, 121, 140, 134]
mean of above-mean days: 136.429
normalized : [65, 23, 87, 12, 70, 42, 100, 27, 56, 81, 0, 73]
```

### 11.5 `examples/csv_report.sd` (score sheet CSV)

Reads `examples/data/scores.csv`:

```csv
name,math,english,science
ann,92,85,88
bob,75,80,70
cid,88,94,91
dee,60,72,68
eve,100,96,98
```

Output:

```text
columns: [name, math, english, science]
--------------------------------------------
ann: total=265 average=88.3333
bob: total=225 average=75
cid: total=273 average=91
dee: total=200 average=66.6667
eve: total=294 average=98
--------------------------------------------
class mean math    : 83
class mean english : 85.4
class mean science : 83
top student        : eve (294)
```

### 11.6 `examples/minetrack_report.sd` (real MineTrack data)

This example analyzes CSV data from `data.minetrack.me`, comparing **2b2t.org** and **Hypixel (`mc.hypixel.net`)** player counts across a full day. The CSV columns are `timestamp,ip,playerCount`, and `playerCount` may be empty.

The script reads the CSV path from standard input (no prompt printed) and processes rows:

- skips rows with fewer than 3 columns;
- for `2b2t.org` and `mc.hypixel.net`:
  - rows whose `playerCount` is empty after `trim` increment that server's `empty` counter and are skipped;
  - other values are converted with `num()` and collected into arrays;
- for each server's valid samples it computes: sample count, empty count, min, max, mean (`round(mean*100)/100`, two decimals), P90, P95 (`percentile`, linear interpolation), and sum (`sum`).

Run it with:

```sh
./storderp.exe run examples/minetrack_report.sd < "D:/Downloads/complex data.csv"
# or
./storderp.exe compile examples/minetrack_report.sd -o minetrack_report.exe
./minetrack_report.exe < "D:/Downloads/complex data.csv"
```

On Windows you can also type the path interactively:

```text
./storderp.exe run examples/minetrack_report.sd
D:\Downloads\complex data.csv
```

Actual output on the 13,686,525-byte, 397,054-row dataset (timestamps from 2024-12-31T23:59:59Z to 2025-01-01T23:59:55Z, 28,361 distinct timestamp values — i.e. one full UTC day):

```text
=== 2b2t.org ===
samples=19969 empty=8392
min=708 max=1037 mean=873.37
P90=1009 P95=1019
sum=17440243
=== mc.hypixel.net ===
samples=28183 empty=178
min=22891 max=48160 mean=33650.8
P90=46283.8 P95=47335
sum=948380632
```

As a table:

| Metric | 2b2t.org | mc.hypixel.net (Hypixel) |
| --- | ---: | ---: |
| Valid samples | 19,969 | 28,183 |
| Empty values (skipped) | 8,392 | 178 |
| Minimum players | 708 | 22,891 |
| Maximum players | 1,037 | 48,160 |
| Mean players | 873.37 | 33,650.8 |
| P90 (linear interpolation) | 1,009 | 46,283.8 |
| P95 (linear interpolation) | 1,019 | 47,335 |
| Sum of valid samples | 17,440,243 | 948,380,632 |

The two sums add up to `17,440,243 + 948,380,632 = 965,820,875`.

These numbers agree with an independent Python 3 + NumPy calculation (`np.percentile(..., method="linear")`: 2b2t P90=1009.0, P95=1019.0; Hypixel P90=46283.8, P95=47335.0). Interpreted and compiled modes produce identical results; on this machine the 14 MB CSV takes about 3.8 seconds in either mode (dominated by character-level parsing and building the 397,054 × 3 string matrix).

`tests/cases/minetrack.sd` mirrors the same logic on the small `tests/fixtures/minetrack_sample.csv` (including empty values), with expected output in `tests/cases/minetrack.out`.

---

## 12. Errors and troubleshooting

### 12.1 Error categories and prefixes

| Stage | Prefix | Examples |
| --- | --- | --- |
| Lexer | `StorDerp: ` | `unexpected character '@' on line 1`, `unknown operator '&^' on line 1`, `malformed variable reference near '%' on line 2` |
| Parser | `StorDerp: parse error: ` | `bare identifier must be written as %name% or name(...) (line 18)`, `expected ')' (line 2)`, `expected expression (line 5)` |
| Bytecode compile / C codegen | `StorDerp: compile error: ` | `'stop' used outside of a loop`, `'skip' used outside of a loop` |
| Runtime | `StorDerp: runtime error: ` | `division by zero`, `modulo by zero`, `unknown function 'foo'`, `cannot open file 'nope.txt'`, `expected a number, got array` |
| Standard library argument checks | `StorDerp: ` | `expected an array argument` |
| Files / bytecode | `StorDerp: ` | `cannot open file 'x.sd'`, `cannot open bytecode file 'x.sdbc'`, `'x.sdbc' is not a StorDerp bytecode file (bad magic)`, `corrupted bytecode file 'x.sdbc'` |
| Compiled-mode build | `StorDerp: ` | `C compilation failed (command: ...)`, `cannot locate the runtime sources (src directory).` |

Every error exits with code 1 (except `exit(code)`). Errors go to stderr and never mix into stdout.

### 12.2 Common syntax traps

| Wrong | Symptom | Right |
| --- | --- | --- |
| `-5` | `unexpected character '-'` | `&-5` or `&-(2 &+ 3)` |
| `x = 5` (meaning define) | parse error on bare `x` | `x ! 5`, or `5 = x` |
| `%a% ! 5` | `expected expression` (the `!` left side must be a bare name) | `a ! 5` |
| `%arr[0]%` | `malformed variable reference` | `%arr%[0]` |
| `%arr%[0] = 5` | parse error: the right side of `=` must be a bare name | `set(%arr%, 0, 5)` |
| `%a% &+ %b% = %c%` | `expected variable name after '='` | `%a% &+ %b% = c` |
| `a &+ b` | `bare identifier...` | `%a% &+ %b%` |
| `export(s)` | `bare identifier...` | `export(%s%)` |
| `%a% + %b%` | `unexpected character '+'` | `%a% &+ %b%` |
| `&a%` | `unknown operator '&a'` | `%a%` |
| `[1, 2,]` | `expected expression` (no trailing comma) | `[1, 2]` |
| `&not %a% &== %b%` | means `(&not %a%) &== %b%` | `&not (%a% &== %b%)` |
| `x ! ...` in a function to change a global | global unchanged (local created) | `expr = x` |

### 12.3 Common runtime pitfalls

- **Undefined variables never error**: `%nope%` is `nil`; `export("x=%nope%")` prints the literal `x=%nope%`; `%nope% &+ 1` is `1`. Typos often show up as silent `nil`; use tests with expected output.
- **`num("")` / `num("abc")` return 0**: check for empty CSV cells before numeric conversion, or empty values silently contribute 0 to `sum`/`mean`/`percentile`.
- **`sort` on mixed types**: strings compare as 0 against numbers; keep array element types homogeneous.
- **String interpolation only happens in `export`/`print`**: `write_file("out.txt", "value=%x%")` writes the literal `value=%x%`. Build the string with concatenation: `"value=" &+ str(%x%)`.
- **`&%` is modulo, not `%`**: `%` is reserved for `%var%`; a lone `%` is a malformed variable reference.
- **Top-level `give`**: ends the script immediately with exit code 0, even from inside a top-level `when` branch. Use `exit(code)` for other exit codes.
- **File paths**: relative paths in scripts resolve against the **current working directory**. `examples/csv_report.sd` expects to be run from the repository root (or from any directory containing `examples/data/scores.csv`).
- **CSV BOM and quotes**: UTF-8 BOM bytes become part of the first cell (`\xEF\xBB\xBFname` is not `"name"`); save without BOM. `parse_csv` cannot handle commas/quotes/newlines inside quoted fields; preprocess such files externally.
- **Compiled mode can't find `src`**: set `STORDERP_HOME` when `storderp.exe` is moved out of the repository.
- **Compiled mode gcc failure**: check that `gcc` is on PATH or set `CC` to the full gcc path. Use `--emit-c out.c` and compile manually to see full gcc diagnostics.
- **`runbc` bad magic**: the file is not `.sdbc` or is corrupt/truncated; regenerate it with `bc`.

---

## 13. Tests

An automated test suite lives in `tests/`, written with the Python standard library only:

```sh
cd D:\桌面\StorDerp-Language
python tests/run_tests.py              # everything (interp + bytecode + compile + errors + CLI)
python tests/run_tests.py --no-compile # interpreter + bytecode only (no gcc needed, fast)
python tests/run_tests.py -k arrays    # only cases whose name contains "arrays"
python tests/run_tests.py --cli-only   # only CLI checks
python tests/run_tests.py -v           # print commands and details
```

What is covered:

1. **Output cases** `tests/cases/*.sd` with expected `*.out`. For each case the runner creates an isolated temp working directory, copies everything from `tests/fixtures/`, runs the case three ways, and compares stdout byte for byte (newlines normalized):
   - interpreter: `storderp run <case.sd>`
   - bytecode: `storderp bc <case.sd> -o <name>.sdbc` then `storderp runbc <name>.sdbc`
   - compiled: `storderp compile <case.sd> -o <name>.exe` then run `<name>.exe`

   Current cases:

   | Case | Coverage |
   | --- | --- |
   | `basics.sd` | literals, arithmetic/comparison/logic, precedence, string escapes, `%var%` interpolation, arrays and indexing (negative, out of range, nested), `nil`, semicolons |
   | `control_flow.sd` | `when`/`else when`/`else`, `loop`, `each` (arrays, strings, nesting, length snapshot, lingering loop variable), `skip`/`stop`, short-circuit evaluation and return values |
   | `functions.sd` | recursion, mutual recursion, forward calls, parameter styles, missing arguments, bare `give`, `give` inside loops, global assignment, local shadowing, `export` interpolation inside functions, nested function hoisting, user function shadowing a built-in |
   | `arrays.sd` | `sort`/`rsort`/`reverse`/`unique`/`count`/`range`, all statistics functions (including empty-array edges), `push`/`pop`/`set`/`insert`/`remove`/`get`, `to_numbers`, `join`, array `&+` |
   | `strings_math.sd` | `upper`/`lower`/`trim`/`split`/`join`/`contains`/`index_of`/`slice`/`replace`/`len`, `num`/`str`/`type`, string comparison, `abs`/`floor`/`ceil`/`round`/`sqrt`/`pow`, `&not` precedence |
   | `io_csv.sd` | `write_file`/`read_file`/`read_lines`/`parse_csv` (comma and custom semicolon separators, missing trailing newline), whitespace handling |
   | `early_exit.sd` / `early_exit_if.sd` | top-level `give` ends the program at top level and inside nested blocks |
   | `minetrack.sd` | reproduces the MineTrack logic (empty skipping, P90/P95/sum) on `tests/fixtures/minetrack_sample.csv` |

   `io_csv.sd` writes `sample.txt`, `data.csv`, and `no_nl.txt` in its temp working directory, so the repository stays clean.

2. **Error cases** `tests/errors/*.sd` with `*.err` holding a substring expected in stderr. The runner verifies that the interpreter, bytecode path (`bc` failure or `runbc` failure), and compile path (`compile` failure or generated-program failure) all fail with a non-zero exit code and the expected stderr substring. Cases: `stop_outside`, `skip_outside`, `func_stop_outside`, `div_zero`, `mod_zero`, `parse_error`, `bad_lex`, `bad_operator`, `unknown_func`, `missing_file`, `type_add`, `type_mul`.

3. **`.sdbc` integrity**: magic `SDRPBC01` present; wrong magic, truncated file, header-only file, and empty file all rejected with the right message; missing file reports `cannot open`.

4. **CLI behavior**: `--version`, `--help`, no arguments, unknown option, missing source, `-o` without argument, extra argument, implicit `run`, `--interpret`/`--emit-bc`/`--compile` aliases, default output names (`bc`/`c`/`compile`), `compile --emit-c` producing C that compiles standalone, Unicode/space directory and filenames, compiling from another working directory, and copying `storderp.exe` to an isolated directory and compiling with `STORDERP_HOME`.

The runner prints `N/N passed, F failed, S skipped`, lists failures, and exits with 1 if anything failed. All scratch files live under the system temp directory and are removed afterwards.

Adding tests:

- Output case: add `tests/cases/name.sd` (and any input files in `tests/fixtures/`) plus `tests/cases/name.out` (UTF-8, LF newlines, trailing newline), then `python tests/run_tests.py -k name`.
- Error case: add `tests/errors/name.sd` and `tests/errors/name.err` (expected stderr substring on one line).

> Running `tests/cases/io_csv.sd` by hand creates `sample.txt`, `data.csv`, `no_nl.txt` in the current directory; run it inside a scratch directory. The test runner isolates it automatically.

---

## 14. Performance

Both execution paths are built on C implementations of the value operations: the interpreter's VM is a compact `switch` dispatch loop, and compiled programs are generated C optimized with gcc `-O2`. Values come from a chunked allocator (4096 `Value`s per chunk, bump-allocated, no per-value `malloc`), and redefining a variable in the same scope updates its existing slot, so defining the same variable with `!` in a loop never grows the environment table.

Reference numbers on the development machine (Windows, MinGW-W64 i686 GCC 16.1.0, `-O2`; only a rough order of magnitude — machines vary):

| Workload | Interpreter `run` | Native `compile` output |
| --- | --- | --- |
| 1,000,000-iteration accumulation (`s ! 0; i ! 0; loop (i < 1e6) { s += i; i += 1 }`) | ≈ 0.38–0.41 s | ≈ 0.36–0.40 s |
| 5,000,000-iteration accumulation | ≈ 2.4–2.7 s | ≈ 2.5–3.3 s |
| MineTrack 14 MB CSV parse + two-server stats (397k rows) | ≈ 3.8 s | ≈ 3.9 s |
| Built-in `sort` on large numeric arrays | C `qsort`; same order of magnitude in both modes | same |

Notes:

- The interpreter and compiled mode are close in speed today: both resolve variables by name through the environment (`env_load`/`env_define`/`env_store`, which hit fast via pointer comparison inside one scope), and every value operation is a shared C function call.
- The main benefit of compiled mode is producing a **standalone executable** (no dependency on `storderp.exe` or `src/`), plus whatever gcc can optimize at the C level and skipping source parsing at startup — not an order-of-magnitude speedup.
- A pure C baseline (`double s=0; for(...) s+=i;` with gcc `-O2`) takes about 0.16 s for 1M iterations in the same environment, so the dynamic value model (boxed `Value *`, environment lookups, calls) dominates the cost. Ideas for further speedups: promote C-backend locals to real C variables, constant folding, and a shared constant pool (see Section 17).
- Heavy lifting in the standard library (`sort`, `median`, `percentile`, `sum`, ...) is all C loops/`qsort`, so hundreds of thousands of elements remain quick (`qsort`'s comparator dispatches on value type and uses `strcmp` for string arrays).
- Memory: all `Value`s, array buffers, and strings are allocated and never freed individually (no GC); the OS reclaims everything at exit. Creating new strings/arrays on every iteration (e.g. `"x" &+ str(%i%)`) grows memory steadily. Building the 397,054 × 3 CSV matrix takes memory proportional to the file and runs fine here; for huge files, process in chunks.

---

## 15. Project layout

```text
StorDerp-Language/
├── README.md                 English README (default; overview and quick start)
├── README.zh-CN.md           Chinese README
├── docs/
│   ├── USAGE.zh-CN.md        Full usage manual (Chinese)
│   └── USAGE.en.md           This file: full usage manual (English)
├── build.bat                 One-command Windows build (MinGW gcc)
├── build.sh                  MSYS2 / Linux / macOS build
├── storderp.exe              Build output: compiler / interpreter CLI
├── src/
│   ├── common.h              Shared types and declarations: Buf, Value, Env, value ops
│   ├── value.c               Value model, display format, truthiness, equality/ordering,
│   │                         arithmetic, indexing, environments
│   ├── lexer.h / lexer.c     Lexer (tokens, numbers/strings/comments/vars/operators)
│   ├── parser.h / parser.c   Recursive-descent + precedence-climbing parser -> AST
│   ├── bytecode.h / bytecode.c
│   │                         Instruction set, AST->bytecode compiler, stack VM,
│   │                         .sdbc serializer/deserializer
│   ├── sdb_stdlib.h / stdlib.c   All built-ins (export, stats, strings, arrays, files, CSV, ...),
│   │                         plus Interp init and builtin registration (shared by both modes)
│   ├── cgen.h / cgen.c       AST -> C source translator (the "transpile" half of compiled mode)
│   ├── crt_runtime.h / crt_runtime.c
│   │                         Helpers linked into generated programs: rt_call, rt_arr,
│   │                         rt_eq, rt_ne, RT_AND, RT_OR
│   └── main.c                CLI entry point, subcommands, temp-dir build pipeline
├── examples/
│   ├── hello.sd              Getting-started example
│   ├── fib.sd                Recursive and iterative Fibonacci
│   ├── sort.sd               Bubble sort vs built-in sorting
│   ├── analyze.sd            Descriptive statistics and normalization
│   ├── csv_report.sd         Score-sheet CSV report
│   ├── data/scores.csv       Input for csv_report.sd
│   └── minetrack_report.sd   MineTrack CSV (2b2t.org vs Hypixel) analysis script
└── tests/
    ├── run_tests.py          Automated test runner
    ├── cases/*.sd, *.out     Output cases and expected output
    ├── errors/*.sd, *.err    Error cases and expected stderr substrings
    └── fixtures/             Input data for cases (minetrack_sample.csv)
```

Additional notes:

- `value.c` and `stdlib.c` are the semantic core shared by both modes; `lexer.c` / `parser.c` are used only by `storderp.exe` (compiled programs don't need the source front end).
- The runtime files copied into the temp build directory are listed in `runtime_files[]` in `src/main.c`: `common.h`, `lexer.h`, `parser.h`, `bytecode.h`, `sdb_stdlib.h`, `crt_runtime.h`, `value.c`, `stdlib.c`, `crt_runtime.c`. (`bytecode.h` is included by `sdb_stdlib.h` for `Interp`; `crt_runtime.c` pulls in the headers transitively via `crt_runtime.h`/`sdb_stdlib.h`.)

---

## 16. Known limitations

1. **No closures, no first-class functions**: calls are by name; functions cannot see caller locals; nested `func` definitions are hoisted to globals.
2. **No dictionaries/objects**: only arrays; key-value data is modeled with parallel arrays or 2-D arrays.
3. **No exceptions**: runtime errors, unopenable files, and division by zero print an error and exit with code 1; no `try`/`catch`.
4. **Numbers are doubles only**: no integer type; integers beyond 2^53 lose precision; no bitwise operations.
5. **Strings are bytes**: `len` is byte length, `upper`/`lower` are ASCII-only, `slice`/indexing cut bytes, multibyte UTF-8 characters get split.
6. **`%` details**: undefined `%var%` yields `nil` instead of an error; interpolation happens only in `export`/`print` and recognizes only `%[A-Za-z0-9_]+%`; a literal `%defined_name%` inside an `export` string is replaced, so build such text via concatenation when needed.
7. **`parse_csv` is a literal splitter**: no quoted fields, escaped quotes, embedded newlines, or BOM stripping; the separator is a literal string, not a regex.
8. **Unterminated strings** do not error; they swallow the rest of the file.
9. **`.sdbc` lacks instruction-level validation**: do not `runbc` untrusted bytecode files.
10. **Memory is never reclaimed** (no GC); long-running scripts that keep creating values grow steadily.
11. **`input()` reads at most 4095 bytes per line**; `read_file`/`read_lines` have no size limit beyond memory, and NUL bytes in binary files truncate string operations at the first NUL.
12. **Compiled mode needs `src/` and gcc**; `storderp.exe` is not fully self-contained. Only the generated executable is standalone.
13. **No script arguments**: scripts cannot see `argv`, and there is no `argc` built-in; use `input()` or hard-code values (no environment-variable built-in either).
14. **`export` separates arguments with a single space** and prints array/string elements unquoted; output is designed for scripts and readability, not as a reversible serialization format.
15. **Runtime error messages usually lack line numbers** (lexer/parser errors have them); use `export` for tracing.
16. **`clock()` uses C `clock()`**, millisecond-resolution process time on Windows and including startup cost; suitable only for rough timing.

---

## 17. Extending StorDerp

### 17.1 Adding a built-in function

1. In `src/stdlib.c`, write `static Value *bi_example(Interp *in, Value **a, int n)` modeled on the existing `bi_*` functions:
   - check `n` for missing arguments and `a[i]->type` for types;
   - return values via `val_num`/`val_bool`/`val_str`/`val_arr`/`val_nil`; string results must be heap strings (`xstrdup`) since `val_str` takes ownership and strings are never freed;
   - for errors, print `StorDerp: ...` and `exit(1)`, or return a default following existing conventions.
2. Add `interp_add_builtin(in, "example", arity_or_minus_one, bi_example);` in `register_builtins`.
3. Rebuild `storderp.exe`.

Both modes share `stdlib.c`, so the new built-in works in the interpreter and in compiled programs automatically (compiled programs call it through `rt_call`, which resolves by name). If the built-in relies on `Interp` fields, check how `rt_call` in `crt_runtime.c` sets `crt_interp.env`.

If you add new runtime source or header files (e.g. split a module out), add them to `runtime_files[]` in `src/main.c`, or compiled programs will miss symbols.

### 17.2 Adding an operator

Change these together:

1. `src/lexer.h` / `lexer.c`: new token type and `&x` lexing;
2. `src/parser.h` / `parser.c`: AST `Op` enum (`A_*`), `tok_to_op`, `prec_of`;
3. `src/value.c` / `common.h`: implement the shared operation (e.g. `value_xor`) so both modes agree;
4. `src/bytecode.h` / `bytecode.c`: new `OP_*` opcode, emit in `compile_expr`, execute in `vm_run`;
5. `src/cgen.c`: map the binary op to the shared function in `gen_expr`; for short-circuit operators, implement a statement-expression macro in `crt_runtime.h` like `RT_AND`/`RT_OR`;
6. add cases under `tests/cases/` and `tests/errors/`, and update the docs under `docs/`.

### 17.3 Performance optimization ideas

- Variable access currently looks names up linearly in environment tables with string comparison (redefinition in the same scope hits the nearest slot, and equal name pointers compare in one instruction). Resolving function locals to slot indexes at compile time would let the C backend use real C locals and the VM index arrays.
- Shared constant pool: currently each literal inside a C expression constructs a fresh `Value` at runtime (strings also `xstrdup`); hoisting constants into static `Value`s or building them once would help.
- More specialized runtime helpers in the C backend (array literals, `each` iteration) to cut temporary allocations.
- For library functions like `sort`, a fast path for all-numeric arrays (currently `cmp_num` checks types on every comparison) would speed up large `qsort`s.

Every optimization must keep all `python tests/run_tests.py` cases identical across the three modes.
