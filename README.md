# StorDerp

**Language version 1.0.0** · [中文 README](README.zh-CN.md) · [English Usage Manual](docs/USAGE.en.md) · [完整中文使用手册](docs/USAGE.zh-CN.md)

StorDerp is a small, fast, dynamically typed language written in C, built for **sorting, data analysis, and quick scripts**. It has two execution engines:

- **Interpreted mode** — source is compiled to bytecode and run by a stack VM; bytecode can be saved to `.sdbc` files (similar to `.pyc`).
- **Compiled mode** — the same AST is translated to C and automatically built with `gcc -O2` into a standalone native executable.

Both modes share one C implementation of the value model and standard library, so their output is byte-for-byte identical. The repository ships detailed documentation, six examples, a real MineTrack data-analysis script, and an automated test suite that runs every case in all three execution paths.

> Chinese readers: see [README.zh-CN.md](README.zh-CN.md). Full usage (syntax, standard library, CLI, troubleshooting, tests, performance): [English Usage Manual](docs/USAGE.en.md) and [中文使用手册](docs/USAGE.zh-CN.md).

---

## Table of contents

- [Features](#features)
- [Quick start](#quick-start)
- [Syntax overview](#syntax-overview)
- [Standard library overview](#standard-library-overview)
- [Execution modes](#execution-modes)
- [CLI overview](#cli-overview)
- [Examples](#examples)
- [Real data analysis: MineTrack](#real-data-analysis-minetrack)
- [Tests](#tests)
- [Performance](#performance)
- [Project layout](#project-layout)
- [Documentation index](#documentation-index)
- [Known limitations](#known-limitations)

---

## Features

- **Custom syntax**: `a ! 8` defines a variable, `%a%` references it, `%a% &* 2 = b` computes and assigns, `export("a = %a%")` prints with `%var%` interpolation, and operators are `&+ &- &* &/ &% &== &!= &< &> &<= &>= &and &or &not`.
- **Complete control flow**: `when / else when / else`, `loop (cond)`, `each %v% in ...`, `func / give`, `stop / skip`, short-circuit `&and` / `&or` (returning an operand), and top-level `give` for early exit.
- **Dynamic values**: `nil`, booleans, double-precision numbers, strings, and arrays (nestable, mutable, negative indexing, out-of-range reads yield `nil`).
- **Data-analysis standard library**: `sum`, `avg`/`mean`, `min`, `max`, `median`, `mode`, `variance`, `stddev`, `percentile` (linear interpolation, matching NumPy's `linear` method), `range_stats`, `unique`, `count`, `sort`/`rsort` (C `qsort`), `range`, `to_numbers`; string helpers `upper/lower/trim/split/join/contains/index_of/slice/replace`; files and CSV: `read_file/write_file/read_lines/parse_csv`; plus `input`, `exit`, `clock`.
- **Interpreter + bytecode files**: `run` executes directly; `bc` writes a `.sdbc` binary with magic `SDRPBC01`; `runbc` loads and runs it; bad magic, corrupt, and truncated files are rejected.
- **Compiled mode**: `compile` → AST to C → build with gcc in an ASCII temp directory → standalone exe; `--emit-c` / `c` export the generated C; supports recursion, mutual recursion, forward calls, `else when`, short-circuit operators, `stop`/`skip`, and `each`.
- **Semantic parity**: the interpreter and compiled binaries share `src/value.c` and `src/stdlib.c`; the tests compare stdout across all three paths for every case.
- **Unicode-path friendly**: compiled mode copies the runtime into an ASCII temp directory before calling gcc, so input and output paths may contain Chinese characters and spaces.
- **Multi-file C implementation**: lexer, parser, bytecode, VM, standard library, C code generator, and CLI each have their own files (see [Project layout](#project-layout)). Building needs only `gcc`; Python 3 is optional (for tests).
- **Thorough tests**: `tests/run_tests.py` covers output cases (three modes), error cases (three modes), `.sdbc` integrity, CLI behavior, Unicode paths, `STORDERP_HOME`, and standalone compilation of emitted C.

---

## Quick start

### 1. Build

Requires GCC (MinGW-w64 / MSYS2 / Linux / macOS) with `-std=gnu11`.

Windows:

```bat
cd D:\桌面\StorDerp-Language
build.bat
```

MSYS2 / Linux / macOS:

```sh
sh build.sh
```

Or manually:

```sh
gcc -O2 -std=gnu11 -Wall -Wextra -Wno-format-truncation -o storderp.exe \
    src/main.c src/value.c src/lexer.c src/parser.c src/bytecode.c src/stdlib.c src/cgen.c -lm
```

### 2. Write a script

`hello.sd`:

```storderp
// Define with !, reference with %name%
a ! 8
%a% &* 2 = b
export("Hello from StorDerp!")
export("a = %a%, b = %b%")
export("a + b = ", %a% &+ %b%)
```

### 3. Run it

```sh
./storderp.exe run hello.sd         # interpret (bytecode + VM)
./storderp.exe hello.sd             # same, implicit "run"
./storderp.exe bc hello.sd          # write hello.sdbc
./storderp.exe runbc hello.sdbc     # execute saved bytecode
./storderp.exe compile hello.sd     # transpile to C and build hello.exe
./hello.exe                         # run the standalone native program
```

Output (identical in all three modes):

```text
Hello from StorDerp!
a = 8, b = 16
a + b =  24
```

> `export` separates arguments with a single space and adds a newline. The last line's string argument ends with a space, hence two spaces between `=` and `24`.

### 4. Run the tests

```sh
python tests/run_tests.py              # everything (interp + bytecode + compile + errors + CLI)
python tests/run_tests.py --no-compile # interpreter + bytecode only (no gcc needed, fast)
```

### Using `storderp.exe` elsewhere

Interpreted mode works from any directory. Compiled mode needs the runtime sources under `src/`: lookup order is `STORDERP_HOME/src` → `src/` next to the exe → `src/` in the exe's parent directory → `src/` in the current directory. If you copy `storderp.exe` somewhere else, set:

```sh
set STORDERP_HOME=D:\桌面\StorDerp-Language
```

Executables produced by `compile` are fully standalone: no `storderp.exe`, `src/`, or `STORDERP_HOME` needed. The `CC` environment variable overrides the default `gcc`.

---

## Syntax overview

Full rules, edge cases, and examples are in the [English Usage Manual](docs/USAGE.en.md) (or [中文使用手册](docs/USAGE.zh-CN.md)). Below are the essentials.

### Variables: definition and assignment

| Form | Meaning |
| --- | --- |
| `a ! 8` | Define/update `a` in the current scope (inside a function this is a local) |
| `%a% &* 2 = b` | Compute the expression and assign to `b`: updates the nearest existing `b` along the scope chain, otherwise creates it in the current scope |
| `%a%` | Read a variable; undefined yields `nil` |
| `export("a = %a%")` | Print; `%name%` inside string arguments is replaced with the variable's value (unknown names stay literal) |

To mutate a global from inside a function, use `=` (e.g. `%counter% &+ 1 = counter`); using `!` creates a local that shadows the global.

### Literals and types

| Type | Examples | Notes |
| --- | --- | --- |
| `nil` | `nil` | falsy; prints as `nil` |
| bool | `true`, `false` | falsy/truthy; `true &== 1` and `false &== 0` are true |
| number | `42`, `3.14`, `.5`, `1e6` | all doubles; **no negative literal**, write `&-5` |
| string | `"hi"`, `'hi'` | single and double quotes are equivalent; escapes `\n \t \r \\ \" \'`; byte-oriented |
| array | `[1, "two", [3]]` | nestable, mutable, heterogeneous; no trailing comma |

Truthiness: `nil`, `false`, `0`, `""`, and `[]` are falsy; everything else is truthy (including `"0"` and non-empty arrays).

Display format: integral numbers print without a decimal point, other numbers use `%g` (6 significant digits), strings print unquoted, arrays print as `[a, b, c]`. `type(x)` returns `"nil"`, `"bool"`, `"number"`, `"string"`, or `"array"`.

### Operators

| Operator | Meaning |
| --- | --- |
| `&+` | addition; if either side is a string, string concatenation (`"x" &+ 1` → `"x1"`); if both sides are arrays, a new concatenated array |
| `&-` `&*` `&/` `&%` | subtract, multiply, divide, modulo (`fmod`; the sign follows the dividend); divide/modulo by zero raises a runtime error and exits |
| `&==` `&!=` | equality/inequality: deep array comparison, and numbers and booleans compare across types (`true &== 1`) |
| `&<` `&<=` `&>` `&>=` | two strings compare lexicographically; otherwise numeric comparison |
| `&and` `&or` | short-circuit and return the deciding operand itself (`1 &and 2` → `2`, `"" &or "fallback"` → `"fallback"`) |
| `&not` | prefix logical not, returns a bool |
| unary `&-` | negation, e.g. `&-x`, `&-5` |
| `%arr%[i]` | indexing; negative indexes count from the end; out of range → `nil`; string indexes return a one-byte string |

Precedence, low to high: `&or` → `&and` → `&== &!=` → `&< &<= &> &>=` → `&+ &-` → `&* &/ &%` → unary `&not`, `&-` → calls and indexing. Unary operators bind tighter, so `&not %a% &== %b%` means `(&not %a%) &== %b%`; add parentheses when needed.

### Statements

```storderp
// Conditionals (parentheses and braces are required)
when (%score% &>= 90) {
    export("A")
} else when (%score% &>= 80) {
    export("B")
} else {
    export("C")
}

// while-style loop
i ! 0
loop (%i% &< 10) {
    %i% &+ 1 = i
    when (%i% &== 3) { skip }    // skip the rest of this iteration
    when (%i% &== 8) { stop }    // break the innermost loop
}

// each: iterate an array or string (length snapshotted at loop start)
each %v% in [1, 2, 3] {
    when (%v% &== 2) { skip }
    export("v=%v%")
}

// Functions: parameters may be written n or %n%; calls may precede definitions;
// recursion and mutual recursion work.
func fib(n) {
    when (%n% &<= 1) { give %n% }
    give fib(%n% &- 1) &+ fib(%n% &- 2)
}
export("fib(10) = ", fib(10))
```

- Blocks `{ ... }` do not create variable scopes; a variable defined with `!` inside a `when` branch or loop body remains visible after the block (if the block ran).
- Every function call gets a fresh local environment whose parent is the global environment: functions cannot see the caller's locals (no closures); nested `func` definitions are hoisted to globals.
- Redefining a function name: the last definition wins; user functions shadow same-named built-ins.
- Missing arguments become `nil`; extra arguments are ignored; falling off a function or bare `give` returns `nil`.
- Top-level `give` ends the whole program immediately (exit code 0); use `exit(code)` for a custom code.
- `stop` / `skip` outside a loop is a compile error.
- Comments are `//` to end of line; semicolons are optional; bare identifiers are only allowed in calls `f(...)`, definitions `x ! ...`, assignment targets `... = x`, and `func`/parameter declarations.

### Common traps

| Wrong | Right |
| --- | --- |
| `-5` | `&-5` |
| `export(s)` / `a &+ b` | `export(%s%)` / `%a% &+ %b%` |
| `%arr[0]%` | `%arr%[0]` |
| `%arr%[0] = 5` | `set(%arr%, 0, 5)` |
| `%a% + %b%` | `%a% &+ %b%` |
| `a % b` | `a &% b` (`%` is only for `%var%`) |
| `[1, 2,]` | `[1, 2]` (no trailing comma) |
| `write_file("f", "x=%x%")` expecting interpolation | `write_file("f", "x=" &+ str(%x%))` (interpolation only in `export`/`print`) |

---

## Standard library overview

Over 50 built-ins; full signatures, edge behavior, and examples are in [Section 10 of the Usage Manual](docs/USAGE.en.md#10-standard-library-reference).

| Category | Functions |
| --- | --- |
| Output | `export`, `print` (synonyms; space-separated arguments; `%var%` interpolation in string arguments) |
| Arrays and general | `len`, `push`, `pop`, `sort`, `rsort`, `reverse`, `unique`, `count`, `range`, `get`, `set`, `insert`, `remove`, `to_numbers`, `join`, `contains`, `range_stats` |
| Statistics | `sum`, `avg` / `mean` (synonyms), `min`, `max`, `median`, `mode`, `variance`, `stddev`, `percentile` |
| Math | `abs`, `floor`, `ceil`, `round`, `sqrt`, `pow` |
| Strings | `upper`, `lower`, `trim`, `split`, `join`, `contains`, `index_of`, `slice`, `replace`, `str` |
| Conversions | `str`, `num`, `type` |
| Files / CSV / input | `read_file`, `write_file`, `read_lines`, `parse_csv`, `input` |
| System | `exit`, `clock` |

Highlights:

- `sort` / `rsort` / `reverse` **sort/mutate in place** and return the same array; `sort` compares two strings lexicographically and uses numeric comparison otherwise.
- `median`, `mode`, and `percentile` do not modify the input array.
- `percentile(arr, p)` uses linear interpolation: `pos = p/100 * (n-1)`, interpolating between `floor(pos)` and `ceil(pos)` (same as NumPy's default `linear` and Excel's `PERCENTILE.INC`).
- `variance` / `stddev` are **population** statistics (divide by n).
- Non-numeric elements count as 0 in statistics functions (`true`→1, `false`/`nil`/strings/arrays→0), so skip empty CSV cells before calling them.
- `parse_csv` is a simple literal splitter: supports a custom separator and keeps empty cells; it does **not** handle quoted fields, escaped quotes, embedded newlines, or UTF-8 BOM.
- `split(s, sep)` keeps empty fields; `slice` works on strings only; `index_of` returns a byte offset or `-1`.
- `get(obj, idx[, default])` follows the same rules as `%obj%[idx]` with an optional default; `set`/`insert`/`remove` edit arrays by index and return the array.
- Unopenable files, division by zero, type mismatches (e.g. `1 &+ [1]`), and unknown functions print `StorDerp: runtime error: ...` and exit with code 1.

---

## Execution modes

### Interpreted mode (`run` / implicit / `--interpret`)

```text
source → lexer → parser (AST) → bytecode compiler → stack VM
```

- Great for development, debugging, and everyday scripts: instant startup, no gcc needed.
- `bc` saves compiled code as `.sdbc` (magic `SDRPBC01`, little-endian ints / IEEE-754 doubles, function table, constant pools, and instructions); `runbc` loads and runs it. Empty files and wrong magic report `bad magic`; truncation/corruption reports `corrupted bytecode file`.
- `.sdbc` is validated at the structure level only (no per-instruction or jump-target checks); do not run untrusted `.sdbc` files.

### Compiled mode (`compile` / `--compile`)

```text
source → lexer/parser → cgen emits a self-contained C file → copy runtime into an ASCII temp dir
       → gcc -O2 -std=gnu11 → copy the exe out → clean up the temp dir
```

- The output is a standalone native executable that needs neither `storderp.exe`, `src/`, nor gcc.
- User functions become `static Value *sd_fn_<n>(Env *g, Value **args, int nargs)`; calls are resolved at generation time (last definition wins), and unknown names go through the runtime built-in dispatcher `rt_call`.
- `&and` / `&or` use GNU statement-expression macros `RT_AND` / `RT_OR` to short-circuit and return an operand.
- Building happens in an ASCII temp directory (`%TEMP%\storderp_build_<pid>`), sidestepping MinGW gcc's issues with non-ASCII paths; input and output paths may freely contain Unicode and spaces.
- `--emit-c <path>` or `storderp c <file.sd> [-o out.c]` gives you the generated C; compile it by hand with `-I src` plus `src/value.c`, `src/stdlib.c`, and `src/crt_runtime.c`.
- Both modes share `src/value.c` and `src/stdlib.c`, so operators, display format, built-ins, and error messages match exactly (the test suite compares `run`, `bc+runbc`, and `compile` outputs for every case).

---

## CLI overview

```text
storderp <file.sd>                      compile to bytecode and run (interpreter)
storderp run <file.sd>                  same as above
storderp compile <file.sd> [-o out]     transpile to C, compile with gcc, run natively
storderp bc <file.sd> [-o out.sdbc]     compile and save bytecode (default <name>.sdbc)
storderp runbc <file.sdbc>              execute a saved bytecode file
storderp c <file.sd> [-o out.c]         write the generated C source (default <name>.c)
storderp --interpret <file.sd>          alias for run
storderp --compile <file.sd> [-o out]   alias for compile
storderp --emit-bc <file.sd> [-o out]   alias for bc
storderp --version | --help
```

- `compile` defaults to `<input base>.exe` on Windows; `-o` chooses any path; `--emit-c <path>` also saves the generated C.
- Other aliases: `--interp`, `--build`, `--bytecode`, `--run-bc`.
- Errors go to stderr with exit code 1; normal messages and script output go to stdout. Relative paths inside scripts resolve against the **process working directory**, not the script's directory.
- Environment variables: `CC` (default `gcc`) and `STORDERP_HOME` (locates `src/`).

See [Section 4 of the Usage Manual](docs/USAGE.en.md#4-execution-modes-and-cli) for the complete CLI reference, default naming rules, and exit codes.

---

## Examples

Every example runs in all three modes. The last two (`csv_report.sd`, `minetrack_report.sd`) use relative paths and must be run from the repository root.

| File | What it shows |
| --- | --- |
| `examples/hello.sd` | Basics: definition, arithmetic, assignment, `export` interpolation |
| `examples/fib.sd` | Recursive `fib(0..11)` and iterative `fib_fast(40) = 102334155` |
| `examples/sort.sd` | Hand-written bubble sort vs built-in `sort`/`rsort`, plus string sorting |
| `examples/analyze.sd` | Mean/median/mode/percentiles/stddev over sales data, above-mean filtering, 0..100 normalization |
| `examples/csv_report.sd` + `examples/data/scores.csv` | Reads a score-sheet CSV, prints each student's total/average, computes subject means and the top student |
| `examples/minetrack_report.sd` | Analyzes MineTrack CSV from `data.minetrack.me`, comparing 2b2t.org and Hypixel player counts for a full day |

Sample output:

```text
# examples/sort.sd
original    : [42, 7, 19, 3, 25, 11, 2, 31, 7, 16]
bubble sort : [2, 3, 7, 7, 11, 16, 19, 25, 31, 42]
built-in asc: [2, 3, 7, 7, 11, 16, 19, 25, 31, 42]
built-in dsc: [42, 31, 25, 19, 16, 11, 7, 7, 3, 2]
words       : [apple, banana, orange, pear]

# examples/analyze.sd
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

```storderp
// Core loop of examples/minetrack_report.sd (see the file for the full script)
path ! input()
rows ! parse_csv(read_file(%path%), ",")
two_vals ! []
hyp_vals ! []
...
value ! num(%raw%)
when (%ip% &== "2b2t.org") { push(%two_vals%, %value%) }
when (%ip% &== "mc.hypixel.net") { push(%hyp_vals%, %value%) }
...
two_avg ! round(mean(%two_vals%) &* 100) &/ 100
two_p90 ! percentile(%two_vals%, 90)
two_p95 ! percentile(%two_vals%, 95)
```

---

## Real data analysis: MineTrack

`examples/minetrack_report.sd` reads MineTrack CSV from `data.minetrack.me` (columns `timestamp,ip,playerCount`; 13,686,525 bytes, 397,054 data rows, 28,361 distinct timestamps from 2024-12-31T23:59:59Z to 2025-01-01T23:59:55Z, i.e. one full UTC day). Empty `playerCount` cells are skipped and counted separately.

Run it (from the repository root):

```sh
./storderp.exe run examples/minetrack_report.sd < "D:/Downloads/complex data.csv"
# or build a native executable
./storderp.exe compile examples/minetrack_report.sd -o minetrack_report.exe
./minetrack_report.exe < "D:/Downloads/complex data.csv"
```

Actual output on `D:\Downloads\complex data.csv`:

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

The two servers' valid-sample sums add up to **965,820,875**. The numbers match an independent Python 3 + NumPy calculation (`np.percentile(..., method="linear")`); interpreted and compiled modes produce identical output, and processing the 14 MB CSV takes about 3.8 s per run.

`tests/cases/minetrack.sd` reproduces the same logic on `tests/fixtures/minetrack_sample.csv` (with empty values, P90/P95, and sums) as an automated regression test.

---

## Tests

```sh
python tests/run_tests.py              # everything
python tests/run_tests.py --no-compile # interpreter + bytecode only (no gcc needed)
python tests/run_tests.py -k functions # filter by name
python tests/run_tests.py --cli-only   # CLI checks only
python tests/run_tests.py -v           # print commands and details
```

Coverage:

- **`tests/cases/*.sd` + `.out`**: each case runs three ways in an isolated temp directory (`run`; `bc` + `runbc`; `compile` + run the exe) and stdout is compared byte for byte:
  - `basics.sd`: literals, arithmetic/comparison/logic, precedence, escapes, interpolation, arrays/indexing/negative indexes/out of range, `nil`, semicolons
  - `control_flow.sd`: `when`/`else when`/`else`, `loop`, `each` (arrays, strings, nesting, length snapshot, lingering loop variable), `skip`/`stop`, short-circuit evaluation and operand returns
  - `functions.sd`: recursion, mutual recursion, forward calls, both parameter styles, missing arguments, bare `give`, `give` inside loops, global assignment, local shadowing, interpolation inside functions, nested function hoisting, user function shadowing a built-in
  - `arrays.sd`: sorting, all statistics functions (including empty-array edges), array editing, `get`/`set`/`insert`/`remove`, `range`, `to_numbers`, `join`, array concatenation
  - `strings_math.sd`: case conversion, `trim`, `split`/`join`, `contains`/`index_of`, `slice`, `replace`, conversions and types, string comparison, math functions, `&not` precedence
  - `io_csv.sd`: file I/O, `read_lines`, `parse_csv` (default and custom separators, missing trailing newline), whitespace handling
  - `early_exit.sd` / `early_exit_if.sd`: top-level `give` ends the program at top level and inside nested blocks
  - `minetrack.sd`: small-sample regression of the MineTrack logic
- **`tests/errors/*.sd` + `.err`**: 12 error cases (`stop`/`skip` outside loops, `stop` in a function, division by zero, modulo by zero, parse error, illegal character, unknown operator, unknown function, missing file, `1 &+ [1]`, `"x" &* 2`). The interpreter, bytecode path, and compile path must all fail with a non-zero exit code and the expected stderr substring.
- **`.sdbc` integrity**: magic `SDRPBC01`; bad magic, truncated file, header-only file, empty file, and missing file each produce the right error.
- **CLI**: `--version`/`--help`/no args/unknown option/missing file/`-o` without argument/extra argument, implicit `run` and aliases, default output names, `compile --emit-c` producing C that builds standalone, Unicode/space directories and filenames, compiling from another working directory, and compiling after copying the exe elsewhere with `STORDERP_HOME`.

The runner uses only the Python standard library; all scratch files are created in the system temp directory and cleaned up afterwards. How to add cases is described in [Section 13 of the Usage Manual](docs/USAGE.en.md#13-tests).

---

## Performance

Design highlights: value operations are implemented in C, the interpreter is a compact `switch`-based bytecode loop, compiled output is optimized by gcc `-O2`; values come from a chunked bump allocator (4096 per chunk, no per-value `malloc`); redefining a variable in the same scope updates its slot, so `!` in a loop never grows the environment; heavy library work (`sort`, `median`, `percentile`, ...) is all C loops / `qsort`.

Reference numbers on the development machine (Windows, MinGW-W64 i686 GCC 16.1.0, `-O2`; order-of-magnitude only):

| Workload | Interpreter `run` | Native `compile` output |
| --- | --- | --- |
| 1M-iteration accumulation | ≈ 0.38–0.41 s | ≈ 0.36–0.40 s |
| 5M-iteration accumulation | ≈ 2.4–2.7 s | ≈ 2.5–3.3 s |
| MineTrack 14 MB CSV parse + two-server stats (397k rows) | ≈ 3.8 s | ≈ 3.9 s |
| Built-in `sort` on large arrays | C `qsort`; same order of magnitude in both modes | same |

Notes:

- The two modes are close in speed today: both look variables up by name in environment tables (fast pointer comparison within one scope) and call shared C operation functions. The main benefits of compiled mode are a **standalone executable**, C-level optimization by gcc, and skipping source parsing at startup — not an order-of-magnitude speedup.
- A pure C baseline (`double s = 0; for (...) s += i;` with gcc `-O2`) takes about 0.16 s for 1M iterations here, so the dynamic value model (boxed `Value *`, environment lookups, calls) dominates. Further speedups (local-variable slots in the C backend, constant pools, constant folding) are outlined in [Sections 14 and 17 of the Usage Manual](docs/USAGE.en.md#14-performance).
- All `Value`s, array buffers, and strings are allocated and never freed individually (no GC); the OS reclaims at exit. Creating new strings/arrays on every iteration grows memory steadily; chunk very large inputs.

---

## Project layout

```text
StorDerp-Language/
├── README.md                 English README (this file, the default README)
├── README.zh-CN.md           Chinese README
├── docs/
│   ├── USAGE.en.md           Full English usage manual (syntax, stdlib, CLI, errors, tests, perf, extending)
│   └── USAGE.zh-CN.md        Full Chinese usage manual
├── build.bat                 One-command Windows build (MinGW gcc)
├── build.sh                  MSYS2 / Linux / macOS build
├── storderp.exe              Build output: compiler / interpreter CLI
├── src/
│   ├── common.h              Shared types and declarations (Buf, Value, Env, value ops)
│   ├── value.c               Value model, display format, truthiness, equality/ordering, arithmetic, indexing, environments
│   ├── lexer.h / lexer.c     Lexer
│   ├── parser.h / parser.c   Recursive-descent + precedence-climbing parser -> AST
│   ├── bytecode.h / bytecode.c
│   │                         Instruction set, AST->bytecode compiler, stack VM, .sdbc serializer/deserializer
│   ├── sdb_stdlib.h / stdlib.c   All built-ins plus Interp init and builtin registration (shared by both modes)
│   ├── cgen.h / cgen.c       AST -> C source translator (the transpile half of compiled mode)
│   ├── crt_runtime.h / crt_runtime.c
│   │                         Helpers linked into generated programs (rt_call, rt_arr, rt_eq, rt_ne, RT_AND/RT_OR)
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

Compiled mode copies the 9 runtime files listed in `runtime_files[]` in `src/main.c` (`common.h`, `lexer.h`, `parser.h`, `bytecode.h`, `sdb_stdlib.h`, `crt_runtime.h`, `value.c`, `stdlib.c`, `crt_runtime.c`) plus the generated `main.c` into the temp directory; if you add new runtime sources/headers, update that list.

---

## Documentation index

| Document | Language | Contents |
| --- | --- | --- |
| [README.md](README.md) | English | This file (default): overview, quick start, syntax and stdlib overview, examples, real data analysis, tests, performance, layout |
| [README.zh-CN.md](README.zh-CN.md) | 中文 | Chinese README mirroring this overview (cross-linked) |
| [docs/USAGE.en.md](docs/USAGE.en.md) | English | Full manual: lexical rules, types, expressions, statements, functions and scoping, every built-in, CLI, `.sdbc` format, troubleshooting, writing tests, performance, limitations, extending |
| [docs/USAGE.zh-CN.md](docs/USAGE.zh-CN.md) | 中文 | Full Chinese manual mirroring the English one (cross-linked) |

Every document links to the others at the top: default English README ↔ Chinese README, English manual ↔ Chinese manual, READMEs ↔ manuals.

---

## Known limitations

- No closures, first-class functions, dictionaries/objects, or exceptions; calls are by name; nested `func` definitions are hoisted to globals.
- Numbers are doubles only; no bitwise operators and no negative literals (write `&-5`).
- Strings are byte sequences: `len` is byte length, `upper`/`lower` are ASCII-only, `slice`/indexing cut bytes.
- Undefined `%var%` yields `nil` (no error); string interpolation happens only in `export`/`print` string arguments and recognizes only `%[A-Za-z0-9_]+%`.
- `parse_csv` is a literal splitter: no quoted fields, escaped quotes, embedded newlines, or UTF-8 BOM stripping.
- Unterminated strings do not error; they swallow the rest of the file.
- `.sdbc` is not validated at the instruction level; do not run bytecode from untrusted sources.
- Values are never freed (no GC); `input()` reads at most 4095 bytes per line.
- Compiled mode needs gcc and `src/` (or `STORDERP_HOME`); only the generated executables are standalone.
- No script-level `argv` built-in.
- Runtime error messages generally lack line numbers (lexer/parser errors include them).

See [Section 16 of the Usage Manual](docs/USAGE.en.md#16-known-limitations) for the full list and workarounds.
