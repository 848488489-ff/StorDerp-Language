# StorDerp 使用手册（中文）

> 语言版本：StorDerp 1.0.0
>
> 其他文档：[English README](../README.md)（默认）· [中文 README](../README.zh-CN.md) · [English Usage Manual](USAGE.en.md)

本文是 StorDerp 的完整使用手册，覆盖语法、类型系统、标准库、命令行、两种执行模式、`.sdbc` 字节码文件、错误排查、测试与性能。所有说明均与仓库中的 1.0.0 实现一致。

---

## 目录

1. [简介](#1-简介)
2. [构建与安装](#2-构建与安装)
3. [五分钟上手](#3-五分钟上手)
4. [三种执行方式与命令行](#4-三种执行方式与命令行)
5. [词法规则](#5-词法规则)
6. [值与类型系统](#6-值与类型系统)
7. [表达式与运算符](#7-表达式与运算符)
8. [语句](#8-语句)
9. [函数与作用域](#9-函数与作用域)
10. [标准库参考](#10-标准库参考)
11. [示例与数据分析实战](#11-示例与数据分析实战)
12. [错误与排查](#12-错误与排查)
13. [测试](#13-测试)
14. [性能](#14-性能)
15. [项目结构](#15-项目结构)
16. [已知限制](#16-已知限制)
17. [扩展开发指南](#17-扩展开发指南)

---

## 1. 简介

StorDerp 是一门用 C 编写的小型动态类型语言，面向三类任务：

- **排序**：内置 C 速度的 `sort` / `rsort`，也支持手写冒泡、插入、快速排序等算法做对比或教学。
- **数据分析**：内置 `sum`、`mean`、`median`、`mode`、`variance`、`stddev`、`percentile`、`range_stats`、`unique`、`count` 等统计函数，配合 `parse_csv` / `read_file` / `read_lines` 直接处理 CSV 数据。
- **快速脚本**：无需项目脚手架，一个 `.sd` 文件即可解释执行，也可以一键转译为 C 并编译为独立的原生可执行文件。

核心设计：

| 特性 | 说明 |
| --- | --- |
| 实现语言 | C（C11 + GNU 扩展，GCC 编译） |
| 值模型 | 动态类型：`nil`、布尔、数字（双精度浮点）、字符串、数组 |
| 执行方式 | **解释模式**（字节码 + 栈式虚拟机）和 **编译模式**（AST 转 C → gcc 编译 → 原生 exe） |
| 字节码文件 | `.sdbc`，带魔数 `SDRPBC01`，用法类似 Python 的 `.pyc` |
| 语义一致性 | 两种模式共用 `value.c`（运算/比较/索引/环境）与 `stdlib.c`（全部内建函数） |
| 语法风格 | `a ! 8` 定义、`%a%` 引用、`&+ &- &* &/ ...` 运算、`%a% &* 2 = b` 计算并赋值、`export(...)` 输出 |

源码全部位于 `src/`，按职责拆分为多个文件（详见[项目结构](#15-项目结构)），没有堆在单个 `main.c` 里。

---

## 2. 构建与安装

### 2.1 依赖

- **GCC**（MinGW-w64 / MSYS2 / Linux / macOS 均可），需要支持 `-std=gnu11`。仓库在 Windows 上用 MinGW-W64 i686 GCC 16.1.0 验证。
- **Python 3**（可选）：仅用于运行测试脚本 `tests/run_tests.py`。
- 不需要 `make`、CMake 或任何第三方库。

### 2.2 一键构建

Windows（`cmd` 或 PowerShell）：

```bat
cd D:\桌面\StorDerp-Language
build.bat
```

MSYS2 / Linux / macOS：

```sh
cd /path/to/StorDerp-Language
sh build.sh
```

`build.bat` 与 `build.sh` 执行的核心命令都是：

```sh
gcc -O2 -std=gnu11 -Wall -Wextra -Wno-format-truncation -o storderp.exe \
    src/main.c src/value.c src/lexer.c src/parser.c src/bytecode.c src/stdlib.c src/cgen.c -lm
```

在 Linux/macOS 上产物名同样是 `storderp.exe`（脚本为了路径统一保留了 `.exe` 后缀，直接 `./storderp.exe` 运行即可）。

### 2.3 安装位置与 `STORDERP_HOME`

`storderp.exe` 可以放在任意目录运行解释模式。**编译模式**（`compile` / `--compile`）需要读取 `src/` 下的运行时源码（`crt_runtime.c` 等）来生成并编译 C 程序，查找顺序为：

1. 环境变量 `STORDERP_HOME` 指向目录下的 `src/`；
2. `storderp.exe` 所在目录的 `src/`；
3. `storderp.exe` 所在目录上级的 `src/`（例如 exe 在 `bin/`，源码在 `src/`）；
4. 当前工作目录的 `src/`。

如果要把 `storderp.exe` 单独拷走使用，请设置 `STORDERP_HOME` 指向仓库根目录，或把 `src/` 一并带上。编译出来的原生可执行文件则完全独立，不再需要 `storderp.exe` 或 `src/`。

### 2.4 环境变量

| 变量 | 作用 | 默认值 |
| --- | --- | --- |
| `CC` | `compile` 命令调用的 C 编译器 | `gcc` |
| `STORDERP_HOME` | StorDerp 安装目录（用于定位 `src/`） | 未设置 |

---

## 3. 五分钟上手

新建 `hello.sd`：

```storderp
// 用 ! 定义变量，用 %name% 引用变量
a ! 8
%a% &* 2 = b
export("Hello from StorDerp!")
export("a = %a%, b = %b%")
export("a + b = ", %a% &+ %b%)
```

三种方式运行：

```sh
./storderp.exe run hello.sd        # 解释执行（解析 → 字节码 → VM）
./storderp.exe hello.sd            # 同上，省略 run
./storderp.exe bc hello.sd         # 生成 hello.sdbc
./storderp.exe runbc hello.sdbc    # 执行保存的字节码
./storderp.exe compile hello.sd    # 生成 hello.exe（转 C + gcc 编译）
./hello.exe                        # 独立运行原生程序
```

输出：

```text
Hello from StorDerp!
a = 8, b = 16
a + b =  24
```

> 注意最后一行 `a + b =  24` 中 `= ` 和 `24` 之间有两个空格：字符串末尾有一个空格，`export` 又用空格分隔多个参数。`export` 的多个参数之间固定输出一个空格，末尾输出换行。

---

## 4. 三种执行方式与命令行

### 4.1 命令总览

```text
storderp <file.sd>                      编译为字节码并立即执行（解释模式）
storderp run <file.sd>                  同上
storderp compile <file.sd> [-o out]     转译为 C，用 gcc 编译为原生可执行文件
storderp bc <file.sd> [-o out.sdbc]     编译并保存字节码（.sdbc，类似 .pyc）
storderp runbc <file.sdbc>              执行已保存的字节码文件
storderp c <file.sd> [-o out.c]         生成 C 源码（默认 <输入名>.c）
storderp --interpret <file.sd>          run 的别名
storderp --compile <file.sd> [-o out]   compile 的别名
storderp --emit-bc <file.sd> [-o out]   bc 的别名
storderp --version | --help
```

其他接受的别名：`--interp`（run）、`--build`（compile）、`--bytecode`（bc）、`--run-bc`（runbc）、`--emit-c`（作为命令时等价于 `c`）。

选项：

| 选项 | 适用命令 | 说明 |
| --- | --- | --- |
| `-o <path>` / `--output <path>` | `compile`、`bc`、`c`、`runbc` 之外的所有生成命令 | 指定输出路径 |
| `--emit-c <path>` | `compile` | 在编译原生程序的同时，把生成的 C 翻译单元另存为文件 |

默认输出名规则：取输入文件的文件名（去掉目录和最后一个扩展名）。

- `bc foo.sd` → 当前目录 `foo.sdbc`
- `c foo.sd` → 当前目录 `foo.c`
- `compile foo.sd` → 当前目录 `foo.exe`（Windows）或 `foo`（非 Windows）

命令行约定：

- 错误信息写入 **stderr**，以 `StorDerp: ` 开头；正常输出写入 **stdout**（`bc` / `c` 的提示信息也写入 stdout）。
- 任何错误（词法、语法、编译、运行时、C 编译失败、找不到 `src/`）都返回退出码 `1`；成功返回 `0`；显式调用 `exit(code)` 时返回 `code`；顶层 `give` 正常结束程序并返回 `0`。
- 路径可以包含空格、中文等非 ASCII 字符（详见 4.5）。

### 4.2 解释模式（`run` / 隐式运行 / `--interpret`）

执行流程：

1. `src/lexer.c` 把源码切成 Token（遇到非法字符、非法 `%var%` 引用、未知 `&` 运算符直接报错）。
2. `src/parser.c` 构造 AST。
3. `src/bytecode.c` 把 AST 编译成栈式字节码（包括把函数编译进函数表、把 `each` 展开为计数循环、把 `stop`/`skip` 转为跳转并校验是否位于循环内、把 `&and`/`&or` 编译为短路跳转）。
4. 同一文件中的虚拟机 `vm_run` 执行字节码。

解释模式启动快、无需 gcc，适合日常脚本与开发调试。

### 4.3 字节码文件 `.sdbc`（`bc` / `runbc`）

`bc` 命令把编译结果序列化为二进制文件，扩展名 `.sdbc`，用法类似 Python 的 `.pyc`：

```sh
./storderp.exe bc examples/fib.sd -o fib.sdbc
# StorDerp: wrote bytecode to fib.sdbc (123 instructions, 30 constants, 3 functions)
./storderp.exe runbc fib.sdbc
```

文件格式（全部整数为小端 32 位，浮点为 IEEE-754 双精度小端 64 位）：

```text
偏移  内容
0     8 字节魔数 "SDRPBC01"
8     int32  nfuncs                 函数个数
12    Code  main                     主程序代码块
...   函数表，每个函数依次为：
        string name                  长度 + 字节（int32 长度，无结尾 NUL）
        int32  nparams
        string params[nparams]
        Code   code
```

`Code` 的编码：

```text
int32 nconst
nconst 个常量 Value（int32 类型标签 + 负载：
    VAL_NIL(0) 无负载
    VAL_NUM(1) float64
    VAL_BOOL(2) int32
    VAL_STR(3)  string
    VAL_ARR(4)  int32 长度 + 逐项递归编码）
int32 n
n 条指令：每条为 1 字节操作码 + int32 参数
```

加载时的健壮性检查：

- 文件不存在 → `cannot open bytecode file`
- 前 8 字节不是 `SDRPBC01`（包括空文件）→ `is not a StorDerp bytecode file (bad magic)`
- 读到一半截断、函数个数/长度字段异常、常量标签非法 → `corrupted bytecode file`

注意：加载器只校验结构与魔数，**不会**验证每条指令的操作码是否合法、跳转目标是否在代码范围内（因为 `.sdbc` 被设计为可信的本机编译产物）。不要执行来源不明的 `.sdbc` 文件。

`.sdbc` 与平台无关（只要求小端与 IEEE-754 双精度，即 x86/x64/ARM 等常见平台均满足），不记录生成时间或源文件路径，同样的源码生成的 `.sdbc` 字节内容相同。

### 4.4 编译模式（`compile` / `--compile`）

执行流程：

1. 词法、语法分析得到 AST。
2. `src/cgen.c` 把 AST 翻译为一份自包含的 C 源文件 `main.c`：
   - 用户函数生成 `static Value *sd_fn_<序号>(Env *g, Value **args, int nargs)`；
   - 调用在生成期按“最后定义同名函数胜出”解析到 `sd_fn_<序号>`，找不到用户函数则调用运行时内建分发 `rt_call(env, "name", ...)`；
   - `&and` / `&or` 用 GNU 语句表达式宏 `RT_AND` / `RT_OR` 实现短路并返回操作数；
   - 顶层 `give` 生成 `return 0;`。
3. StorDerp 在系统临时目录创建 ASCII 路径 `storderp_build_<pid>`，把运行时文件 `common.h`、`lexer.h`、`parser.h`、`bytecode.h`、`sdb_stdlib.h`、`crt_runtime.h`、`value.c`、`stdlib.c`、`crt_runtime.c` 和生成的 `main.c` 复制进去，执行：

   ```sh
   gcc -O2 -std=gnu11 -o prog.exe main.c crt_runtime.c stdlib.c value.c -lm
   ```

   （Linux/macOS 上输出名为 `prog`，不带 `.exe`。）
4. 把 `prog.exe` 复制到 `-o` 指定的路径（默认 `<输入名>.exe`），随后清理临时目录。

为什么使用临时目录：Windows 下 MinGW 的 gcc 对中文路径/带空格路径的某些环节不稳定，复制到纯 ASCII 临时目录后再编译可以彻底避免这一类问题，同时输出路径仍然可以任意包含中文和空格。

生成的原生程序把 StorDerp 的值模型、内建函数库、运行时全部静态链接进 exe，运行时不需要 `storderp.exe` 或 `src/`。

常用选项：

```sh
./storderp.exe compile examples/hello.sd -o hello.exe
./storderp.exe compile examples/hello.sd -o hello.exe --emit-c hello_gen.c
./storderp.exe c examples/hello.sd -o hello.c
```

`--emit-c` 与 `c` 命令生成的 C 源码可以直接手动编译（`-I` 指向 `src`）：

```sh
gcc -O2 -std=gnu11 -I src hello.c src/value.c src/stdlib.c src/crt_runtime.c -lm -o hello_from_c.exe
```

如果 gcc 不在 PATH 中，`compile` 会报 `C compilation failed` 并提示安装 gcc 或设置 `CC`。

### 4.5 跨目录、中文路径与独立运行

- 输入 `.sd` 路径与 `-o` 输出路径都可以是相对路径、绝对路径、含空格或中文的路径；`compile` 内部始终在 ASCII 临时目录编译。
- 在任意工作目录都可以调用 `storderp.exe run/compile`；程序本身（脚本）中的相对路径（如 `read_file("data.csv")`）相对于**运行时的工作目录**，不是脚本所在目录。例如 `examples/csv_report.sd` 读取 `examples/data/scores.csv`，需要从仓库根目录运行。
- 把 `storderp.exe` 拷到其它目录后，设置 `STORDERP_HOME` 即可继续使用 `compile`：

  ```sh
  set STORDERP_HOME=D:\桌面\StorDerp-Language
  C:\tools\storderp.exe compile hello.sd -o hello.exe
  ```

### 4.6 两种模式的语义一致性

解释模式与编译模式在以下部分完全共享同一份 C 实现：

- 运行时库 `src/value.c`：`value_add/sub/mul/div/mod/lt/le/gt/ge/neg/not/equal/index/len/as_num/truthy`、值的字符串化格式、环境（变量表）操作。
- 标准库 `src/stdlib.c`：全部内建函数，包括 `export` 的 `%var%` 插值。

因此同一个程序在 `run`、`runbc`、`compile` 三种方式下的 stdout 输出逐字节一致，错误信息也一致（除了 C 编译阶段本身的错误）。测试套件会对每个用例自动比较三种方式的输出。

已知的细微差别：编译模式由 C 编译器生成代码，C 编译器可能对浮点常量做折叠，而解释模式按字节码逐条计算；对正常的双精度运算结果没有可观察差异。

---

## 5. 词法规则

### 5.1 空白与注释

- 空格、制表符、`\r`、`\n` 都是空白，用于分隔 Token，通常不敏感。
- 注释为 `//` 到行尾，没有块注释 `/* */`。
- 语句之间可以用换行或分号 `;` 分隔，分号可选；空语句（单独的分号）会被忽略。

### 5.2 标识符

- 标识符以字母或下划线开头，后续字符为字母、数字、下划线：`[A-Za-z_][A-Za-z0-9_]*`。
- 关键字（不能作为**裸**标识符使用）：

  `when` `else` `loop` `each` `in` `func` `give` `stop` `skip` `true` `false` `nil`

- 作为**变量名**时统一写成 `%name%`。`%when%` 在词法上也是合法变量引用（因为 `%...%` 内部只按标识符字符扫描），但不建议这样做。
- 函数名、参数名、赋值目标、`name ! expr` 中的 `name` 都是裸标识符；函数**调用**写成 `name(...)`。除了调用和定义/赋值位置外，单独出现的裸标识符会报语法错误：

  ```text
  StorDerp: parse error: bare identifier must be written as %name% or name(...) (line N)
  ```

### 5.3 变量引用 `%name%`

- 变量引用写作 `%name%`。
- `%` 后面必须紧跟合法标识符字符并以 `%` 结尾，否则报词法错误：

  ```text
  StorDerp: malformed variable reference near '%' on line N
  ```

  例如 `% a%`、`%1a%`、`%%`、单独的 `%`、`a % b` 都会触发该错误（注意 `%` 也不是取模运算符，取模写作 `&%`）。
- 引用一个从未定义的变量得到 `nil`，不会报错（见 9.2 的作用域规则）。

### 5.4 数字字面量

- 以数字开头，或 `.` 后面紧跟数字（`.5` 合法），按 C 的 `strtod` 规则解析为 `double`。
- 支持小数与科学计数法：`3.14`、`1e6`、`2.5E-3`、`.5`。
- 所有数字都是双精度浮点数，没有单独的整数类型。
- **没有负数字面量**：`-5` 里的 `-` 是非法字符；负数写作一元运算符 `&-5` 或 `&-(2 &+ 3)`。

### 5.5 字符串字面量

- 单引号 `'...'` 与双引号 `"..."` 等价，字符串内容按字节保存（UTF-8 文本按其字节原样保留）。
- 支持的转义：`\n`（换行）、`\t`（制表符）、`\r`（回车）、`\\`（反斜杠）、`\"`、`\'`。其他 `\x` 会丢弃反斜杠、保留字符 `x`（例如 `"\q"` 得到 `q`）。
- 字符串内允许直接换行，换行计入行号统计。
- 未闭合的字符串会一直读到文件末尾（不报错）；这是已知限制，建议保持编辑器语法检查。

### 5.6 运算符与标点

| Token | 含义 |
| --- | --- |
| `&+` | 加法 / 字符串拼接 / 数组连接 |
| `&-` | 减法；一元负号（前缀） |
| `&*` | 乘法 |
| `&/` | 除法 |
| `&%` | 取模（`fmod`） |
| `&==` | 等于（也接受 `&=`） |
| `&!=` | 不等于（也接受 `&!`） |
| `&<` `&<=` | 小于、小于等于 |
| `&>` `&>=` | 大于、大于等于 |
| `&and` | 逻辑与（短路，返回操作数） |
| `&or` | 逻辑或（短路，返回操作数） |
| `&not` | 逻辑非（前缀，返回布尔值） |
| `!` | 定义变量：`name ! expr` |
| `=` | 赋值：`expr = name` |
| `( )` `[ ]` `{ }` `,` `;` | 括号、数组/索引、代码块、逗号、可选分号 |

注意：

- `&and` / `&or` / `&not` 后面不能紧跟标识符字符，所以 `&not%x%` 中 `&not` 后是 `%`，合法；`&and(` 合法。
- 未知的 `&x` 组合会报 `unknown operator '&x' on line N`，例如 `&^`。
- 其他未识别字符报 `unexpected character 'c' on line N`。

---

## 6. 值与类型系统

StorDerp 是动态类型语言，值有五种类型，`type(x)` 返回的类型名字符串为：

| 类型 | 类型名 | 字面量示例 | 说明 |
| --- | --- | --- | --- |
| 空值 | `nil` | `nil` | 未定义变量、越界索引、无返回值函数的结果 |
| 布尔 | `bool` | `true` `false` | |
| 数字 | `number` | `42`、`3.14`、`.5`、`1e9` | 双精度浮点 |
| 字符串 | `string` | `"hi"`、`'hi'` | 以 NUL 结尾的字节序列 |
| 数组 | `array` | `[1, "a", true, [2]]` | 可变、可嵌套、元素类型不限 |

没有字典/对象、没有元组、没有结构体、没有一等函数。`type()` 在缺少参数时返回 `"nil"`。

### 6.1 值的打印格式

`export`、`str()`、字符串拼接、`%var%` 插值都使用同一套显示格式：

| 值 | 显示 |
| --- | --- |
| `nil` | `nil` |
| `true` / `false` | `true` / `false` |
| 整数（`|n| < 1e15` 且等于自身取整） | 无小数点的十进制，如 `42`、`-5`、`1000000` |
| 其他数字 | C 的 `%g` 格式（6 位有效数字），如 `2.66667`、`1.5e+20` |
| 字符串 | 原样输出，**不加引号** |
| 数组 | `[元素1, 元素2, ...]`，元素递归使用本格式；字符串元素在数组中也不加引号 |

因此 `export([1, "two", [3]])` 输出 `[1, two, [3]]`。因为数字用 `%g` 格式化，对浮点数做展示时通常配合 `round(x &* 100) &/ 100` 保留两位小数（见示例 `minetrack_report.sd`）。

### 6.2 真值（truthy）

用于 `when` 条件、`loop` 条件、`&and` / `&or` / `&not`：

| 值 | 真值 |
| --- | --- |
| `nil` | 假 |
| `false` / `true` | 假 / 真 |
| `0`（含 `-0`） | 假；其他数字为真 |
| `""`（空字符串） | 假；非空字符串为真 |
| `[]`（空数组） | 假；非空数组为真 |

### 6.3 相等（`&==` `&!=`）

- 先比较类型；**数字与布尔之间特殊处理**：`true &== 1`、`false &== 0` 为真，`nil &== false` 为假。
- 两个数字按数值比较：`1 &== 1.0` 为真。
- 两个字符串按内容逐字节比较。
- 两个数组长度相同且对应元素递归相等时相等。
- 两个 `nil` 相等。
- 其他不同类型一律不等（`1 &== "1"` 为假）。

`&!=` 是 `&==` 的结果取反。

### 6.4 大小比较（`&<` `&<=` `&>` `&>=`）

- 两个操作数都是字符串时，按 `strcmp` 逐字节做字典序比较（`"apple" &< "banana"` 为真）。
- 其他情况转成数字比较：数字原值，`true` 为 1，`false` 为 0，`nil` 为 0；字符串/数组在非“双字符串”比较中会报错 `expected a number, got string/array`。

### 6.5 算术运算

- `&+`：
  - 任一侧是字符串 → 把两侧都转成显示字符串再拼接（`"x" &+ 1` → `"x1"`，`1 &+ "x"` → `"1x"`）；
  - 两侧都是数组 → 返回一个包含两侧元素的新数组（浅拷贝拼接，不修改原数组）；
  - 否则按数字相加。
- `&-`、`&*`：按数字运算。
- `&/`：按数字相除；除数为 0 报 `runtime error: division by zero` 并以退出码 1 结束。
- `&%`：按 `fmod` 取余，结果符号跟随被除数（`7 &% 3 == 1`，`&-7 &% 3 == -1`，`7.5 &% 2 == 1.5`）；除数为 0 报 `modulo by zero`。
- 数字运算的操作数转换：数字原值，`true`/`false` 为 1/0，`nil` 为 0；字符串和数组报错 `expected a number, got string/array`。
- 一元 `&-` 取负（操作数按数字转换）；`&not` 返回布尔的逻辑非。

### 6.6 索引

- 语法：`obj[index]`，可以链式：`%arr%[4][1]`。
- 适用于数组与字符串；其他类型返回 `nil`（不报错）。
- 索引按数字转换后向零取整（`%a%[1.9]` 等同 `%a%[1]`）。
- 负索引从末尾计：`%arr%[&-1]` 是最后一个元素，`%str%[&-1]` 是最后一个字符。
- 越界返回 `nil`，不报错。
- 对字符串取索引返回长度为 1 的字符串（按字节）。
- 索引本身不是数字且不能转成数字（例如字符串 `"1"`）会报 `expected a number, got string`。
- 要**修改**数组元素不能写 `%arr%[i] = x`（赋值左侧必须是整个表达式，右侧是变量名），应使用 `set(%arr%, %i%, %x%)`。

### 6.7 长度

`len(x)` 与循环内建的长度计算：数组返回元素个数，字符串返回字节数（`strlen`），其他类型返回 0。

---

## 7. 表达式与运算符

### 7.1 表达式种类

| 形式 | 示例 | 说明 |
| --- | --- | --- |
| 数字、字符串、布尔、`nil` 字面量 | `42` `"s"` `true` `nil` | |
| 数组字面量 | `[1, 2, "x"]`、`[]` | 元素在运行时依次求值，可以换行、可以尾随逗号之外的分隔写法（见下） |
| 变量引用 | `%a%` | 未定义得到 `nil` |
| 函数调用 | `fib(10)`、`foo()` | 参数从左到右求值 |
| 索引 | `%arr%[0]`、`f()[1]`、`%m%[i][j]` | 可跟在任意前缀表达式后 |
| 括号 | `(2 &+ 3) &* 4` | 改变优先级 |
| 一元运算 | `&-x`、`&not x` | 前缀，右结合，可叠加（`&not &not x`） |
| 二元运算 | `%a% &+ %b%` | 见优先级表 |

数组字面量元素之间用逗号分隔；解析器也接受省略逗号的空格分隔形式（`[1 2 3]` 也能解析为三个元素），但推荐始终写逗号。数组字面量末尾不允许多余的逗号（`[1, 2,]` 会报 `expected expression`）——所以请写成 `[1, 2]`。

### 7.2 运算符优先级与结合性

从低到高：

| 级别 | 运算符 | 结合性 | 说明 |
| --- | --- | --- | --- |
| 1 | `&or` | 左结合 | 短路逻辑或 |
| 2 | `&and` | 左结合 | 短路逻辑与 |
| 3 | `&==` `&!=` | 左结合 | 相等/不等 |
| 4 | `&<` `&<=` `&>` `&>=` | 左结合 | 大小比较 |
| 5 | `&+` `&-` | 左结合 | 加/拼接、减 |
| 6 | `&*` `&/` `&%` | 左结合 | 乘、除、取模 |
| 7 | `&not`、一元 `&-` | 右结合（前缀） | 逻辑非、取负 |
| 8 | `expr[index]`、`name(args)` | 左结合（后缀） | 索引、调用 |

注意：

- 一元运算符比所有二元运算符结合得更紧，所以 `&not %a% &== %b%` 等价于 `(&not %a%) &== %b%`，而不是 `&not (%a% &== %b%)`。要表达后者请加括号：`&not (%a% &== %b%)`。
- 相等/比较级别低于算术：`1 &+ 2 &== 3` 解析为 `(1 &+ 2) &== 3`。
- 可以用括号强制任意顺序：`(2 &+ 3) &* 4 == 20`。

### 7.3 短路求值与返回值

`&and` 与 `&or` **短路**并且**返回决定结果的那个操作数本身**（不是强制布尔值），类似 Python / JavaScript：

| 表达式 | 结果 |
| --- | --- |
| `false &and f()` | `false`，`f()` 不会被调用 |
| `0 &and f()` | `0`，`f()` 不会被调用 |
| `1 &and 2` | `2` |
| `true &and f()` | `f()` 的返回值 |
| `true &or f()` | `true`，`f()` 不会被调用 |
| `"" &or "fallback"` | `"fallback"` |
| `"ok" &or f()` | `"ok"` |

`&and` 在左操作数为假时直接返回左操作数，否则返回右操作数；`&or` 在左操作数为真时直接返回左操作数，否则返回右操作数。测试用例 `tests/cases/control_flow.sd` 覆盖了这些情形（包括用 `0 &and (1 &/ 0)` 验证右操作数不会被求值）。

### 7.4 求值顺序

- 函数参数从左到右求值（`p(1)` 完全结束后才求 `p(2)`）。
- 二元运算先左后右（短路运算按短路规则跳过右侧）。
- 数组字面量元素按书写顺序从左到右求值。

---

## 8. 语句

语句之间以换行或分号分隔，分号可省略。块 `{ ... }` 是语句序列，**块不创建新作用域**：在 `when` 分支或循环体内用 `!` 定义的变量，在顶层脚本中就是全局变量，在函数中就是该函数的局部变量，离开块后仍然可见（如果该块确实执行过）。

### 8.1 定义变量：`name ! expr`

```storderp
a ! 8
s ! "hello"
arr ! [1, 2, 3]
x ! fib(10)
```

- 在当前作用域定义 `name` 并赋值为 `expr`；若当前作用域已有同名变量，则更新它的值（不会向外层查找）。
- 在函数内部 `name ! ...` 总是在当前函数的局部作用域创建/更新变量，即使全局有同名变量（遮蔽全局，见 9.2）。
- 左侧必须是裸标识符，不能是 `%name%` 或其它表达式。

### 8.2 计算并赋值：`expr = name`

```storderp
%a% &* 2 = b            // 计算 a*2 并赋给 b
%a% &+ %b% = sum        // 计算 a+b 并赋给 sum
%counter% &+ 1 = counter
```

- 左侧是任意表达式，右侧必须是单个裸标识符。
- 语义（`env_store`）：
  1. 沿作用域链（当前作用域 → 外层函数/全局，逐层向上）查找最近的同名变量，找到则更新它；
  2. 如果整个作用域链里都没有这个变量，则在**当前作用域**创建它。

### 8.3 `!` 与 `=` 的区别

| 写法 | 行为 |
| --- | --- |
| `x ! expr` | 只在当前作用域定义/更新 `x`。在函数中会创建局部变量，不改变同名全局变量。 |
| `expr = x` | 先沿作用域链查找最近的 `x` 并更新它；只有完全找不到时才在当前作用域创建。 |

在函数里修改全局变量请使用 `= name`：

```storderp
counter ! 0
func bump(step) {
    %counter% &+ %step% = counter   // 更新全局 counter
    give %counter%
}
```

函数里用 `counter ! ...` 会创建局部变量遮蔽全局：

```storderp
g ! 10
func shadow() {
    g ! 5          // 局部 g，全局 g 仍为 10
    give %g%
}
```

内建函数 `set`/`push` 等就地修改数组不需要重新赋值。

### 8.4 `when` 条件语句

```storderp
when (cond) {
    ...
} else when (cond2) {
    ...
} else {
    ...
}
```

- 条件必须放在圆括号里，分支必须用花括号包起来。
- `else when`（写成 `else when (...) { ... }`，同一行或换行均可）用于多分支；最后一个 `else` 可选。
- 条件按[真值规则](#62-真值truthy)判断。

### 8.5 `loop` 循环

```storderp
loop (cond) {
    ...
}
```

- 等价于 while 循环：每轮开始前求值 `cond`，为真则执行循环体；为假或循环体 `stop` 时结束。
- 条件为假时循环体一次也不执行。
- 没有 C 风格的 `for (init; cond; step)`；用计数器变量配合 `loop`，或者用 `each`。

```storderp
i ! 0
s ! 0
loop (%i% &< 100) {
    %s% &+ %i% = s
    %i% &+ 1 = i
}
```

### 8.6 `each` 遍历

```storderp
each %v% in expr {
    ...
}
```

- 循环变量必须写成 `%var%` 形式，`in` 后面是任意表达式。
- `expr` 求值一次并保存；在循环开始时**快照长度**，循环期间对原数组 `push` 不会增加迭代次数。
- 支持数组和字符串：数组逐个元素迭代；字符串逐个**字节**迭代，每个元素是长度为 1 的字符串。其他类型（如 `nil`、数字）长度为 0，循环体不执行。
- 循环变量通过“赋值到已有变量，否则在当前作用域定义”的方式更新（与 `=` 相同），因此循环结束后仍保留最后一个值；如果循环一次都没执行则保持原值或未定义。
- 循环变量不是独立作用域：它会被写进当前函数/全局作用域。

```storderp
each %ch% in "abc" {
    export("char: %ch%")
}
```

### 8.7 `stop` 与 `skip`

- `stop`：跳出**最内层**的 `loop` 或 `each` 循环。
- `skip`：跳过本次迭代剩余的循环体，进入下一次条件判断/下一次迭代。
- 可以写在循环体内的 `when` 分支里；只作用于最内层循环。
- 在循环外（包括函数体顶层但不是循环内）使用会报编译错误：

  ```text
  StorDerp: compile error: 'stop' used outside of a loop
  StorDerp: compile error: 'skip' used outside of a loop
  ```

  该检查对 `run`、`bc`、`compile` 三种方式都生效。
- 在函数中可以使用循环内的 `stop`/`skip`；函数体的循环深度与调用它的位置无关。

### 8.8 `give` 返回

- 在函数中：`give expr` 立即结束当前函数调用并返回 `expr`；`give`（不带表达式）返回 `nil`。
- 在函数体中如果控制流走到末尾而没有执行 `give`，函数返回 `nil`。
- 在 `loop` / `each` / `when` 中执行 `give` 会直接返回整个函数（不仅是跳出循环）。
- 在**顶层**（函数外）：`give` 会立即结束整个程序，退出码为 0（无论是否带值）。例如顶层 `when` 分支里的 `give` 也会终止程序。需要指定退出码请使用 `exit(code)`。

### 8.9 表达式语句与空语句

- 单独的表达式可以作为语句，结果被丢弃：例如 `push(%arr%, 1)`、`write_file("a.txt", "x")`、`set(...)`。
- 单独的分号是空语句。

---

## 9. 函数与作用域

### 9.1 定义函数

```storderp
func fib(n) {
    when (%n% &<= 1) { give %n% }
    give fib(%n% &- 1) &+ fib(%n% &- 2)
}
```

- 函数名是裸标识符，调用写作 `fib(10)`。
- 参数可以写成裸标识符 `n` 或 `%n%` 形式，二者等价：

  ```storderp
  func add(%x%, %y%) {
      give %x% &+ %y%
  }
  ```

- 参数按位置绑定；调用时**实参少于形参**，缺少的形参值为 `nil`；**实参多于形参**，多余实参被忽略。
- 函数没有一等值：不能把函数赋给变量、不能作为参数传递、不能返回函数。调用在运行/生成时按名字解析。
- 函数可以定义在脚本任何位置（包括在被调用之后定义），因为函数定义在编译期被收集到函数表：

  ```storderp
  export(is_even(10))     // 可以在定义之前调用
  func is_even(n) {
      when (%n% &== 0) { give true }
      give is_odd(%n% &- 1)
  }
  func is_odd(n) {
      when (%n% &== 0) { give false }
      give is_even(%n% &- 1)
  }
  ```

- 函数定义是“声明式”的：函数表在程序开始执行前就收集完毕（按源码出现顺序，包括嵌套在 `when`/`loop`/`each`/其它函数体中的 `func`）。函数定义本身不作为运行期语句执行。
- 同名函数多次定义时，**最后出现的一个生效**（解释模式和编译模式一致）。用户在解析时优先于内建函数：如果定义了 `func min(a, b)`，调用 `min(...)` 会进入用户函数而不是内建 `min`；但这会影响该名字的所有调用，包括标准库内部不会用到你的函数（标准库全部用 C 实现）。

### 9.2 作用域规则

- 顶层作用域（全局）保存顶层变量。
- 每次函数调用都会创建一个新的局部环境，其父环境是**全局环境**。因此函数可以看到：自己的参数、自己的局部变量、全局变量。**看不到调用者的局部变量**（StorDerp 没有闭包/动态作用域）。

  ```storderp
  func outer() {
      t ! 7
      give inner()
  }
  func inner() {
      give %t%        // nil：看不到 outer 的局部变量 t
  }
  ```

- 嵌套定义的函数被提升为全局函数，同样看不到外层函数的局部变量：

  ```storderp
  func outer(x) {
      func inner(y) { give %y% &* 2 }
      give inner(%x%) &+ 1
  }
  // inner 是全局函数，可以直接 inner(5)
  ```

- 变量查找顺序：当前函数的局部变量（同名取最近定义/赋值的一个）→ 全局变量；都没有得到 `nil`。
- 块 `{ ... }` 不创建新的变量作用域。
- 函数参数与局部变量在每次调用时都是全新的；递归调用互不干扰（每次调用独立的局部环境），因此递归、互递归都能正常工作。

### 9.3 递归

解释模式与编译模式都支持任意深度递归（受 C 栈大小限制；解释器每个 StorDerp 调用会递归调用 `vm_run`）：

```storderp
func fact(n) {
    when (%n% &<= 1) { give 1 }
    give %n% &* fact(%n% &- 1)
}
```

---

## 10. 标准库参考

所有内建函数在 `src/stdlib.c` 中实现并注册。它们在解释模式和编译模式中完全相同。调用内建函数时参数个数不符通常不会报错：缺少的参数按下文规则当作缺失处理（多数数值函数视为 0 或返回空值），多余参数被忽略。少数函数在参数类型错误时返回默认值，而要求数组参数的统计函数在第一个参数不是数组时会报 `StorDerp: expected an array argument` 并退出。

下文用 `arr` 表示数组参数，`s` 表示字符串参数，`i` 表示整数索引（数字向零取整）。

### 10.1 输出

| 函数 | 说明 |
| --- | --- |
| `export(v1, v2, ...)` | 把参数按顺序打印到 stdout，参数间用一个空格分隔，末尾换行。字符串参数会做 `%var%` 插值（见下）；非字符串参数按显示格式输出。返回 `nil`。无参数时只输出一个换行。 |
| `print(...)` | `export` 的完全同义别名。 |

**`%var%` 插值规则**（仅作用于 `export`/`print` 的**字符串参数**，且只扫描原始字符串字面量/运行期字符串一次）：

- 找到形如 `%name%` 的片段（`name` 由字母、数字、下划线组成，至少一个字符），在**当前环境**（函数内为当前函数的局部环境 + 全局）查找变量：
  - 找到：用其显示格式替换（字符串值原样插入，数组按 `[a, b]` 插入，数字按显示格式插入）；
  - 没找到：保留原样 `%name%`（**不会报错**）。
- 不配对的 `%` 或包含非标识符字符的片段原样输出（`100%`、`%a b%`、`%zzz%` 未定义时保持字面量）。
- 插值结果不会再次扫描（如果变量值本身含有 `%x%`，不会继续展开）。
- 其他函数（`str`、`write_file`、字符串拼接等）**不做**插值。

```storderp
name ! "world"
export("hello %name%!")
n ! 123
export("quotes: \"hi\" slash: \\", "n+1=", %n% &+ 1)
```

### 10.2 数组与通用

| 函数 | 参数 | 返回值与行为 |
| --- | --- | --- |
| `len(x)` | 任意值 | 数组元素个数；字符串字节数；其他类型 `0`。 |
| `push(arr, v)` | 数组、任意值 | 向 `arr` 末尾追加 `v`（原地修改），返回 `arr` 本身。参数不足或首参非数组返回 `nil`。 |
| `pop(arr)` | 数组 | 移除并返回最后一个元素；空数组或非数组返回 `nil`。 |
| `sort(arr)` | 数组 | **原地**升序排序并返回同一个数组。两个元素都是字符串时按字典序，否则按数字比较（`as_num`：数字原值、布尔 0/1、`nil` 0，字符串/数组在混合比较中当 0）。基于 C `qsort`，不稳定。首参不是数组时报错退出。 |
| `rsort(arr)` | 数组 | 原地降序排序并返回同一个数组，规则同 `sort`。 |
| `reverse(arr)` | 数组 | 原地反转并返回同一个数组（元素顺序反转，不排序）。 |
| `unique(arr)` | 数组 | 返回新数组，按首次出现顺序保留不重复元素；相等判断用 `&==` 的深度相等规则。 |
| `count(arr, v)` | 数组、任意值 | 统计 `arr` 中与 `v` 深度相等的元素个数；参数不足或首参非数组返回 `0`。 |
| `range(...)` | `()` / `(end)` / `(start, end)` | 返回从 `start`（默认 0）到 `end`（默认 0）步长为 1、不含 `end` 的数组；`start >= end` 返回 `[]`。元素是数字。 |
| `get(obj, idx[, default])` | 数组或字符串、数字索引、可选默认值 | 与 `%obj%[idx]` 相同的读取规则（负索引从末尾、越界返回 default 或 `nil`）；`default` 缺省为 `nil`。`idx` 非数字按 0 处理。 |
| `set(arr, idx, v)` | 数组、数字、任意值 | 原地写 `arr[idx] = v`（负索引从末尾计；越界忽略）。返回 `arr`。 |
| `insert(arr, idx, v)` | 数组、数字、任意值 | 在 `idx` 处插入 `v`（原 `idx` 及之后的元素右移）；`idx < 0` 当作 0，`idx > len` 当作 `len`。返回 `arr`。 |
| `remove(arr, idx)` | 数组、数字 | 删除下标 `idx` 的元素（负索引从末尾计；越界忽略），返回 `arr`。注意它是按下标删除，不是按值。 |
| `to_numbers(arr)` | 数组 | 返回新数组，把每个元素转成数字：数字不变、布尔 0/1、字符串用 `atof`（无法解析为 0，如 `"x"` → 0、`""` → 0）、`nil` 和数组为 0。首参非数组报错退出。 |
| `join(arr, sep)` | 数组、字符串 | 把 `arr` 每个元素转成显示字符串，用 `sep` 连接成一个字符串返回。参数类型不符返回 `""`。 |
| `contains(x, y)` | 字符串+字符串 或 数组+任意值 | 字符串：判断 `y` 是否为 `x` 的子串（区分大小写）；数组：判断是否存在与 `y` 深度相等的元素。返回布尔。 |
| `range_stats(arr)` | 数组 | 返回 `[最小值, 最大值, 最大值-最小值]`；空数组返回 `[]`。首参非数组报错退出。 |

### 10.3 统计分析

以下函数（除 `percentile` 外）要求第一个参数是数组，否则报错退出。数组中非数字元素按 `as_num` 转成数字参与计算（布尔 0/1、`nil` 0、字符串/数组 0），因此**不要**把含空字符串的列直接传给统计函数——先过滤/跳过空值（见 `examples/minetrack_report.sd`）。

| 函数 | 说明 |
| --- | --- |
| `sum(arr)` | 所有元素之和；空数组返回 `0`。 |
| `avg(arr)` / `mean(arr)` | 算术平均（`avg` 与 `mean` 是同一函数的两个名字）；空数组返回 `0`。 |
| `min(arr)` | 最小值；空数组返回 `nil`。 |
| `max(arr)` | 最大值；空数组返回 `nil`。 |
| `median(arr)` | 中位数：排序后取中间元素，偶数个元素取中间两个的平均；空数组返回 `nil`。不修改原数组。 |
| `mode(arr)` | 众数：排序后统计连续相同值（按数值），出现次数最多者；并列时取数值较小者；空数组返回 `nil`。 |
| `variance(arr)` | **总体方差**（除以 n），不是样本方差（n-1）；空数组返回 `0`。 |
| `stddev(arr)` | 总体标准差（`sqrt(variance)`）。 |
| `percentile(arr, p)` | 第 p 百分位数，`p` 取 0..100（超出范围截断到边界，缺省 50）。采用**线性插值**法：排序后位置 `pos = p/100 * (n-1)`，结果 `sorted[lo] + (sorted[hi]-sorted[lo]) * (pos-lo)`，`lo=floor(pos)`、`hi=ceil(pos)`。与 NumPy 默认的 `linear` 方法、Excel 的 `PERCENTILE.INC` 一致。空数组返回 `nil`。不修改原数组。 |

### 10.4 数学

| 函数 | 说明 |
| --- | --- |
| `abs(x)` | 绝对值（`fabs`）。 |
| `floor(x)` | 向下取整。 |
| `ceil(x)` | 向上取整。 |
| `round(x)` | 四舍五入到整数，C 的 `round` 语义：恰好 .5 时远离 0（`round(2.5) == 3`，`round(-2.5) == -3`）。 |
| `sqrt(x)` | 平方根（负数得到 `nan`/`-nan`，打印为 `-nan` 或 `nan`）。 |
| `pow(x, y)` | `x` 的 `y` 次幂。缺参数时返回 0。 |

### 10.5 字符串

字符串按**字节**处理（ASCII 大小写、按字节切片），UTF-8 中文等多字节字符不会被按字符拆分（`len("中")` 为 3）。参数类型不符时这些函数返回空字符串/空数组/0/false/`-1`，不报错。

| 函数 | 说明 |
| --- | --- |
| `upper(s)` | ASCII 字母转大写；非字符串返回 `""`。 |
| `lower(s)` | ASCII 字母转小写；非字符串返回 `""`。 |
| `trim(s)` | 去掉首尾空白（`isspace`：空格、`\t`、`\n`、`\r` 等）。 |
| `split(s, sep)` | 按分隔符 `sep` 把 `s` 切成字符串数组；保留空段（`split("a,b,,c", ",")` → `["a","b","","c"]`）；`sep` 为 `""` 时返回包含整个字符串的单元素数组 `[s]`。 |
| `join(arr, sep)` | 见 10.2。 |
| `contains(s, sub)` | 子串判断，见 10.2。 |
| `index_of(s, sub)` | 返回 `sub` 首次出现的位置（字节偏移，数字）；找不到或参数不符返回 `-1`。 |
| `slice(s, start[, end])` | 返回 `s` 从字节下标 `start`（缺省 0）到 `end`（缺省 `len`）的子串，不含 `end`；`start<0` 截为 0，`end>len` 截为 `len`，`end<start` 时返回 `""`。只对字符串有效（数组传入返回 `""`）。 |
| `replace(s, from, to)` | 把 `s` 中所有不重叠的 `from` 替换为 `to`；`from` 为空字符串时原样返回 `s`；替换结果不会被再次替换。 |
| `str(x)` | 转成显示字符串（规则见 6.1）；无参数返回 `""`。 |

### 10.6 类型转换

| 函数 | 说明 |
| --- | --- |
| `str(x)` | 见上。 |
| `num(x)` | 转数字：数字原样；布尔 0/1；字符串用 `atof`（前导可解析部分，`"42.5"` → 42.5，`"abc"` → 0，`"12abc"` → 12）；`nil` 和数组 → 0；无参数 → 0。 |
| `type(x)` | 返回 `"nil"`、`"bool"`、`"number"`、`"string"`、`"array"` 之一；无参数返回 `"nil"`。 |

### 10.7 文件、CSV 与输入

| 函数 | 说明 |
| --- | --- |
| `read_file(path)` | 以二进制方式读取整个文件内容，返回字符串。文件无法打开时报 `runtime error: cannot open file 'path'` 并退出。参数不是字符串返回 `""`。 |
| `write_file(path, data)` | 把 `data` 的显示字符串写入文件（覆盖/创建，二进制模式，`value_to_string`，不追加换行）。成功返回 `true`；无法打开返回 `false`。路径不是字符串或参数不足返回 `false`。 |
| `read_lines(path)` | 读取文件并拆成行数组：按 `\n` 分割，去掉每行末尾的 `\r`；不产生末尾空行（`"a\nb\n"` → `["a","b"]`，`"a\nb"` → `["a","b"]`）；空文件 → `[]`。无法打开文件时报错退出（与 `read_file` 相同）。 |
| `parse_csv(text[, sep])` | 把 CSV 文本解析为二维数组（行 → 单元格字符串）。`sep` 缺省为 `","`，可传任意非空字符串作为分隔符（空字符串回退为 `","`）。按 `\n` 分行（去掉行尾 `\r`），每行按字面分隔符切分，保留空单元格（`"a,,b"` → `["a","","b"]`）；空行变成 `[""]`；末尾换行不会产生额外空行。**不支持**带引号字段、转义引号或单元格内换行，也不剥离 UTF-8 BOM。 |
| `input([prompt])` | 如果给出字符串 `prompt`，先原样输出它（**不**做 `%var%` 插值，不换行），再刷新 stdout；从 stdin 读取一行，去掉末尾的 `\n` / `\r` 后返回字符串；遇到 EOF 返回 `""`。每次最多读取 4095 字节（超长行的剩余部分留在输入缓冲中，下一次调用继续读取）。 |

`parse_csv` + 统计函数是 StorDerp 处理表格数据的主要方式。因为空玩家数会变成空字符串 `""`，而字符串在统计函数中按 0 处理，所以分析前要先判断 `trim(cell) &== ""` 并跳过。

### 10.8 系统

| 函数 | 说明 |
| --- | --- |
| `exit([code])` | 立即结束进程，退出码为 `code`（数字，向零取整；缺省 0）。 |
| `clock()` | 当前进程累计的 CPU 时间（秒，`clock()/CLOCKS_PER_SEC`），可用于粗测当前脚本的计算耗时。 |

---

## 11. 示例与数据分析实战

`examples/` 下的所有示例都可以用三种方式运行：

```sh
./storderp.exe run examples/<name>.sd
./storderp.exe compile examples/<name>.sd -o examples/<name>.exe && ./examples/<name>.exe
```

注意：`examples/csv_report.sd` 和 `examples/minetrack_report.sd` 使用相对路径，需要从仓库根目录运行（先 `cd` 到 StorDerp-Language 根目录）。

### 11.1 `examples/hello.sd`

```storderp
a ! 8
%a% &* 2 = b
export("Hello from StorDerp!")
export("a = %a%, b = %b%")
export("a + b = ", %a% &+ %b%)
```

输出：

```text
Hello from StorDerp!
a = 8, b = 16
a + b =  24
```

### 11.2 `examples/fib.sd`

递归版 `fib(n)` 输出 `fib(0)` 到 `fib(11)`，迭代版 `fib_fast(40)` 输出 `102334155`。演示函数定义、递归、`when` 早返回、`give`、`loop`。

### 11.3 `examples/sort.sd`

手写冒泡排序与内建 `sort`/`rsort` 对比，并演示字符串排序。输出：

```text
original    : [42, 7, 19, 3, 25, 11, 2, 31, 7, 16]
bubble sort : [2, 3, 7, 7, 11, 16, 19, 25, 31, 42]
built-in asc: [2, 3, 7, 7, 11, 16, 19, 25, 31, 42]
built-in dsc: [42, 31, 25, 19, 16, 11, 7, 7, 3, 2]
words       : [apple, banana, orange, pear]
```

### 11.4 `examples/analyze.sd`

对一组销售数据做描述统计（`sum`/`mean`/`median`/`mode`/`min`/`max`/`stddev`/`percentile`/`range_stats`），再用循环筛选高于均值的值、做 0..100 归一化：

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

### 11.5 `examples/csv_report.sd`（成绩表 CSV）

读取 `examples/data/scores.csv`：

```csv
name,math,english,science
ann,92,85,88
bob,75,80,70
cid,88,94,91
dee,60,72,68
eve,100,96,98
```

输出：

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

### 11.6 `examples/minetrack_report.sd`（MineTrack 真实数据分析）

这个示例分析来自 `data.minetrack.me` 的 MineTrack CSV 数据，对比 **2b2t.org** 与 **Hypixel（mc.hypixel.net）** 全天玩家在线人数。CSV 列为 `timestamp,ip,playerCount`，其中 `playerCount` 可能为空。

脚本从标准输入读取 CSV 文件路径（不打印提示语），逐行处理：

- 跳过列数不足 3 的行；
- 对 `2b2t.org` 和 `mc.hypixel.net`：
  - `playerCount` 为空（`trim` 后为 `""`）的行计入对应 `empty` 计数并跳过；
  - 其余用 `num()` 转成数字收集到数组；
- 对两个服务器的有效样本分别计算：样本数、空值数、最小值、最大值、均值（`round(mean*100)/100` 保留两位）、P90、P95（`percentile`，线性插值）和总和（`sum`）。

运行方式：

```sh
./storderp.exe run examples/minetrack_report.sd < "D:/Downloads/complex data.csv"
# 或
./storderp.exe compile examples/minetrack_report.sd -o minetrack_report.exe
./minetrack_report.exe < "D:/Downloads/complex data.csv"
```

Windows 下也可以交互输入路径：

```text
./storderp.exe run examples/minetrack_report.sd
D:\Downloads\complex data.csv
```

在 13,686,525 字节、397,054 行数据（时间覆盖 2024-12-31T23:59:59Z 到 2025-01-01T23:59:55Z 的完整一天，共 28,361 个时间点）上的实际输出：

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

整理成表格：

| 指标 | 2b2t.org | mc.hypixel.net（Hypixel） |
| --- | ---: | ---: |
| 有效样本数 | 19,969 | 28,183 |
| 空值（已跳过） | 8,392 | 178 |
| 最低在线人数 | 708 | 22,891 |
| 最高在线人数 | 1,037 | 48,160 |
| 平均在线人数 | 873.37 | 33,650.8 |
| P90（线性插值） | 1,009 | 46,283.8 |
| P95（线性插值） | 1,019 | 47,335 |
| 全天有效数据总和 | 17,440,243 | 948,380,632 |

两台服务器有效数据总和相加为 `17,440,243 + 948,380,632 = 965,820,875`。

该结果与 Python 3 + NumPy 独立计算一致（`np.percentile(..., method="linear")`，2b2t 的 P90=1009.0、P95=1019.0，Hypixel 的 P90=46283.8、P95=47335.0）。解释模式与编译模式运行该脚本的结果完全相同；在本机对 14 MB 的 CSV 处理耗时约 3.8 秒（两种模式接近，主要耗时在逐字符读取与构建 397,054 × 3 的二维字符串数组）。

`tests/cases/minetrack.sd` 用 `tests/fixtures/minetrack_sample.csv`（少量样本，含空值）在测试套件中覆盖了同样的逻辑，期望输出在 `tests/cases/minetrack.out`。

---

## 12. 错误与排查

### 12.1 错误类别与消息前缀

| 阶段 | 消息前缀 | 示例 |
| --- | --- | --- |
| 词法 | `StorDerp: ` | `unexpected character '@' on line 1`、`unknown operator '&^' on line 1`、`malformed variable reference near '%' on line 2` |
| 语法 | `StorDerp: parse error: ` | `bare identifier must be written as %name% or name(...) (line 18)`、`expected ')' (line 2)`、`expected expression (line 5)` |
| 字节码编译 / C 生成 | `StorDerp: compile error: ` | `'stop' used outside of a loop`、`'skip' used outside of a loop` |
| 运行时 | `StorDerp: runtime error: ` | `division by zero`、`modulo by zero`、`unknown function 'foo'`、`cannot open file 'nope.txt'`、`expected a number, got array` |
| 标准库参数 | `StorDerp: ` | `expected an array argument` |
| 文件/字节码 | `StorDerp: ` | `cannot open file 'x.sd'`、`cannot open bytecode file 'x.sdbc'`、`'x.sdbc' is not a StorDerp bytecode file (bad magic)`、`corrupted bytecode file 'x.sdbc'` |
| 编译模式构建 | `StorDerp: ` | `C compilation failed (command: ...)`、`cannot locate the runtime sources (src directory).` |

所有错误都会以退出码 1 结束（`exit(code)` 除外）。错误信息输出到 stderr，不会混入 stdout。

### 12.2 常见语法坑

| 错误写法 | 现象 | 正确写法 |
| --- | --- | --- |
| `-5` | `unexpected character '-'` | `&-5` 或 `&-(2 &+ 3)` |
| `x = 5`（想定义变量） | 解析 `x` 时 `bare identifier...` | `x ! 5`；或 `5 = x`（赋值/定义） |
| `%a% ! 5` | `expected expression`（`!` 左侧必须是裸名） | `a ! 5` |
| `%arr[0]%` | `malformed variable reference` | `%arr%[0]` |
| `%arr%[0] = 5` | 语法错误：`=` 右侧必须是裸变量名 | `set(%arr%, 0, 5)`，或 `5 = %tmp%` 后再 `set` |
| `%a% &+ %b% = %c%` | `expected variable name after '='` | 右侧写裸名：`%a% &+ %b% = c` |
| `a &+ b`（裸变量名） | `bare identifier...` | `%a% &+ %b%` |
| `export(s)`（裸变量名） | `bare identifier...` | `export(%s%)` |
| `%x%[%i%] = v` / 函数调用作为赋值目标 | 语法要求右侧裸名 | 用 `set()` 或临时变量 |
| `%a% + %b%` | `unexpected character '+'` | `%a% &+ %b%` |
| `&a%` | `unknown operator '&a'` | `%a%` |
| `else when` 写成 `elsewhen` / `else { when ... }` | 前者是标识符错误，后者也可运行但建议用 `else when (...) { ... }` | `} else when (cond) {` |
| `[1, 2,]` | `expected expression`（不支持尾随逗号） | `[1, 2]` |
| `&not %a% &== %b%` | 实际是 `(&not %a%) &== %b%`，结果不符预期 | `&not (%a% &== %b%)` |
| 在函数里用 `!` 修改全局变量 | 全局不变（创建了局部变量） | 用 `expr = name` |

### 12.3 常见运行时问题

- **未定义变量**不会报错：`%nope%` 得到 `nil`，`export("x=%nope%")` 输出字面量 `x=%nope%`，`%nope% &+ 1` 得到 `1`（`nil` 当 0）。变量名拼写错误往往表现为静默的 `nil`，请开启测试用例核对输出。
- **`num("")` / `num("abc")` 返回 0**：从 CSV 读取数字前要先判空，否则空值会以 0 参与 `sum`/`mean`/`percentile`。
- **`sort` 混合类型**：`"x"` 和数字混合排序时字符串按 0 比较；数组里请保持元素类型一致。
- **字符串插值只在 `export`/`print`**：`write_file("out.txt", "value=%x%")` 会写出字面量 `value=%x%`，需要手动拼接 `"value=" &+ str(%x%)` 或先 `s ! "value=%x%"` 再 `write_file(..., %s%)`（注意：`s ! "value=%x%"` 本身也不插值，插值发生在 `export` 输出字符串字面量时；拼接请用 `&+ str(...)`）。
- **`&%` 不是取模 `%`**：`%` 只用于 `%var%`；单独 `%` 会报 `malformed variable reference`。
- **顶层 `give`**：在顶层写 `give` 会立即结束脚本且退出码为 0；在脚本末尾之外的 `when` 分支里的顶层 `give` 同样会终止整个程序。
- **文件路径**：脚本中的相对路径相对于**当前工作目录**。`examples/csv_report.sd` 需在仓库根目录运行，或者把工作目录切到有 `examples/data/scores.csv` 的位置。
- **`parse_csv` 的 BOM 与引号**：带 UTF-8 BOM 的文件首列会包含 BOM 字节（`\xEF\xBB\xBF`），导致 `%row%[0] &== "name"` 不成立；请用无 BOM 的 UTF-8 保存。字段内包含逗号、引号、换行的情况 `parse_csv` 不能正确处理，需要先在外部工具中处理成简单 CSV。
- **编译模式找不到 src**：把 `storderp.exe` 拷到仓库外时设置 `STORDERP_HOME`。
- **编译模式 gcc 失败**：检查 `gcc` 是否在 PATH，或设置 `CC` 为 gcc 全路径（路径含空格时命令行会加引号调用）。用 `--emit-c out.c` 保留生成的 C 源码后手动编译可看到完整 gcc 诊断信息。
- **`runbc` 报 bad magic**：文件不是 `.sdbc`（或已损坏/被截断）；重新用 `bc` 生成。

---

## 13. 测试

仓库自带一套自动化测试，位于 `tests/`，用 Python 标准库编写，无第三方依赖：

```sh
cd D:\桌面\StorDerp-Language
python tests/run_tests.py              # 全部测试（解释 + 字节码 + 编译 + 错误 + CLI）
python tests/run_tests.py --no-compile # 只测解释与字节码模式（不需要 gcc，速度快）
python tests/run_tests.py -k arrays    # 只跑名字包含 arrays 的用例
python tests/run_tests.py --cli-only   # 只跑命令行行为测试
python tests/run_tests.py -v           # 打印执行的命令和详细信息
```

测试内容：

1. **输出用例** `tests/cases/*.sd`：每个 `.sd` 对应一个 `.out` 期望输出。运行器为每个用例建立独立临时工作目录并复制 `tests/fixtures/` 中的文件进去，分别以三种方式执行并逐字节比较 stdout（统一换行符）：
   - 解释模式：`storderp run <case.sd>`
   - 字节码模式：`storderp bc <case.sd> -o <name>.sdbc` 后 `storderp runbc <name>.sdbc`
   - 编译模式：`storderp compile <case.sd> -o <name>.exe` 后运行 `<name>.exe`

   现有用例：

   | 用例 | 覆盖内容 |
   | --- | --- |
   | `basics.sd` | 字面量、算术/比较/逻辑运算、优先级、字符串转义、`%var%` 插值、数组与索引（含负索引、越界、嵌套）、`nil`、分号 |
   | `control_flow.sd` | `when`/`else when`/`else`、`loop`、`each`（数组、字符串、嵌套、长度快照、循环变量残留）、`skip`/`stop`、短路求值与返回操作数 |
   | `functions.sd` | 递归、互递归、前置调用、参数两种写法、缺参、`give` 无值、循环内 `give`、全局赋值、局部遮蔽、函数内 `export` 插值、嵌套函数提升、用户函数覆盖内建函数 |
   | `arrays.sd` | `sort`/`rsort`/`reverse`/`unique`/`count`/`range`、全部统计函数（含空数组边界）、`push`/`pop`/`set`/`insert`/`remove`/`get`、`to_numbers`、`join`、数组 `&+` |
   | `strings_math.sd` | `upper`/`lower`/`trim`/`split`/`join`/`contains`/`index_of`/`slice`/`replace`/`len`、`num`/`str`/`type`、字符串比较、`abs`/`floor`/`ceil`/`round`/`sqrt`/`pow`、`&not` 优先级 |
   | `io_csv.sd` | `write_file`/`read_file`/`read_lines`/`parse_csv`（默认逗号、自定义分号分隔符、无末尾换行）、空白处理 |
   | `early_exit.sd` / `early_exit_if.sd` | 顶层 `give` 在顶层和嵌套块中立即结束程序 |
   | `minetrack.sd` | 在 `tests/fixtures/minetrack_sample.csv` 上复现 MineTrack 分析逻辑（含空值跳过、P90/P95/求和） |

   注意：`io_csv.sd` 会在临时工作目录里写 `sample.txt`、`data.csv`、`no_nl.txt`，不会污染仓库；`minetrack.sd` 从工作目录读取复制的 `minetrack_sample.csv`。

2. **错误用例** `tests/errors/*.sd` + `.err`：`.err` 文件写期望出现在 stderr 中的子串。运行器验证解释、字节码（`bc` 失败或 `runbc` 失败）、编译（`compile` 失败或生成程序运行失败）三条路径都以非零退出码失败且 stderr 包含该子串。现有用例：`stop_outside`、`skip_outside`、`func_stop_outside`、`div_zero`、`mod_zero`、`parse_error`、`bad_lex`、`bad_operator`、`unknown_func`、`missing_file`、`type_add`、`type_mul`。

3. **`.sdbc` 格式完整性**：魔数 `SDRPBC01` 存在；错误魔数、截断文件、只有 8 字节头的文件、空文件都报对应错误；缺失文件报 `cannot open`。

4. **CLI 行为**：`--version`、`--help`、无参数、未知选项、缺失源文件、`-o` 缺参数、多余参数、隐式 `run`、`--interpret`/`--emit-bc`/`--compile` 别名、默认输出名（`bc`/`c`/`compile`）、`compile --emit-c` 生成可独立用 gcc 编译的 C 源、含中文和空格的目录与文件名、从其它工作目录编译、把 `storderp.exe` 复制到隔离目录后用 `STORDERP_HOME` 编译。

运行器在结束时打印 `N/N passed, F failed, S skipped`，有失败时列出失败项并以退出码 1 结束；所有临时文件在系统临时目录中创建并在结束时清理。

新增用例的方法：

- 输出用例：在 `tests/cases/` 放 `name.sd`（需要输入文件就放 `tests/fixtures/`）和 `name.out`（注意使用 UTF-8、LF 换行、末尾换行），然后运行 `python tests/run_tests.py -k name`。
- 错误用例：在 `tests/errors/` 放 `name.sd` 和 `name.err`（期望的 stderr 子串，一行即可）。

> 手工运行 `tests/cases/io_csv.sd` 时请在临时目录里跑，否则它会在当前工作目录创建 `sample.txt`、`data.csv`、`no_nl.txt`。测试运行器已经自动隔离。

---

## 14. 性能

StorDerp 的两条执行路径都直接使用 C 实现的值操作：解释模式的 VM 主循环是一个紧凑的 `switch` 分发字节码指令；编译模式生成 C 代码后经 gcc `-O2` 优化。值分配使用分块分配器（每块 4096 个 `Value`，顺序分配，无需逐值 `malloc`），变量环境在同一作用域内重定义变量时直接更新槽位，循环中反复 `!` 定义同名变量不会让环境表膨胀。

以下是在开发机（Windows，MinGW-W64 i686 GCC 16.1.0，`-O2`）上的参考数据，仅用于量级参考，不同机器差异很大：

| 测试 | 解释模式 `run` | 编译模式 `compile` 产物 |
| --- | --- | --- |
| 100 万次循环累加（`s ! 0; i ! 0; loop (i < 1e6) { s += i; i += 1 }`） | 约 0.38–0.41 秒 | 约 0.36–0.40 秒 |
| 500 万次循环累加 | 约 2.4–2.7 秒 | 约 2.5–3.3 秒 |
| MineTrack 14 MB CSV 解析 + 两服务器统计（39.7 万行） | 约 3.8 秒 | 约 3.9 秒 |
| 内置 `sort` 200 万元素级别数组 | 由 C `qsort` 完成，两者处于同一量级 | 同左 |

说明与注意：

- 解释模式与编译模式在当前实现中速度接近：两者都通过名字查环境（`env_load`/`env_define`/`env_store`，同一作用域内靠指针比较快速命中），且每个值运算都是共享的 C 函数调用。
- 编译模式的主要收益是**生成独立可执行文件**（不依赖 `storderp.exe` 和 `src/`）、由 gcc 做部分常量与 C 级优化，以及启动时不再解析源码；并不是数量级的加速。
- 纯 C 参照（`double s=0; for(...) s+=i;` 经 gcc `-O2` 编译）在同一个环境 100 万次约 0.16 秒，说明动态值模型（装箱 `Value *`、环境查找、函数调用）的开销是主要来源。若需要进一步加速，方向包括：在 C 后端把局部变量提升为 C 局部变量、常量折叠、共享常量池（提示见第 17 节）。
- 标准库中的重计算（`sort`、`median`、`percentile`、`sum` 等）全部是 C 循环/`qsort`，元素数量在数十万级时仍然很快（`qsort` 比较函数按值类型分派，字符串数组走 `strcmp`）。
- 内存：所有 `Value`、数组缓冲、字符串都只分配不逐个释放（无 GC），进程退出时由操作系统回收。循环中每次迭代创建新字符串/数组（如 `"x" &+ str(%i%)`）会持续增长内存；对 397,054 行 CSV 构建二维字符串数组约占用相应规模的内存（本机运行正常）。处理超大文件时应流式处理或分块。

---

## 15. 项目结构

```text
StorDerp-Language/
├── README.md                 English README（默认 README）
├── README.zh-CN.md           中文 README（项目总览、快速上手）
├── docs/
│   ├── USAGE.zh-CN.md        本文件：中文完整使用手册
│   └── USAGE.en.md           English usage manual
├── build.bat                 Windows 一键构建（MinGW gcc）
├── build.sh                  MSYS2 / Linux / macOS 一键构建
├── storderp.exe              构建产物：编译器 / 解释器 CLI
├── src/
│   ├── common.h              公共类型与声明：Buf、Value、Env、共享值操作
│   ├── value.c               值模型、显示格式、真值、相等/比较、算术、索引、环境
│   ├── lexer.h / lexer.c     词法分析器（Token、数字/字符串/注释/变量/运算符）
│   ├── parser.h / parser.c   递归下降 + 优先级爬升语法分析，生成 AST
│   ├── bytecode.h / bytecode.c
│   │                         字节码指令集、AST→字节码编译器、栈式 VM、.sdbc 序列化/反序列化
│   ├── sdb_stdlib.h / stdlib.c   全部内建函数（export、统计、字符串、数组、文件、CSV 等），
│   │                         以及 Interp 初始化与内建注册（解释模式与编译模式共用）
│   ├── cgen.h / cgen.c       AST → C 源码翻译器（编译模式的“转译”部分）
│   ├── crt_runtime.h / crt_runtime.c
│   │                         生成代码的运行时支撑：rt_call、rt_arr、rt_eq、rt_ne、RT_AND/RT_OR
│   └── main.c                命令行入口、各子命令、编译模式的临时目录构建流水线
├── examples/
│   ├── hello.sd              入门示例
│   ├── fib.sd                递归与迭代斐波那契
│   ├── sort.sd               冒泡排序与内建排序
│   ├── analyze.sd            描述统计与数据归一化
│   ├── csv_report.sd         成绩表 CSV 报告
│   ├── data/scores.csv       csv_report.sd 的输入数据
│   └── minetrack_report.sd   MineTrack CSV（2b2t.org vs Hypixel）分析脚本
└── tests/
    ├── run_tests.py          自动化测试运行器
    ├── cases/*.sd, *.out     输出用例与期望输出
    ├── errors/*.sd, *.err    错误用例与期望错误子串
    └── fixtures/             用例输入数据（minetrack_sample.csv）
```

文件职责补充：

- `value.c` 与 `stdlib.c` 是两种执行模式共享的语义核心；`lexer.c`/`parser.c` 只在 `storderp.exe` 中使用（编译产物不需要源码前端）。
- 编译模式下被复制进临时构建目录的运行时文件列表在 `src/main.c` 的 `runtime_files[]` 中维护：`common.h`、`lexer.h`、`parser.h`、`bytecode.h`、`sdb_stdlib.h`、`crt_runtime.h`、`value.c`、`stdlib.c`、`crt_runtime.c`。其中 `bytecode.h` 被 `sdb_stdlib.h` 引用（`Interp` 定义），`lexer.h`/`parser.h` 通过 `common.h` 链被 `crt_runtime.c` 间接包含。

---

## 16. 已知限制

1. **无闭包、无一等函数**：函数只能按名字调用；函数看不到调用者的局部变量；嵌套 `func` 会提升为全局函数。
2. **无字典/对象类型**：只有数组；键值结构需要用平行数组或二维数组模拟。
3. **无异常处理**：运行时错误、文件打不开、除零直接打印错误并以退出码 1 结束；没有 `try/catch`。
4. **数字只有双精度浮点**：没有整数类型；大整数超过 2^53 会丢精度；位运算不支持。
5. **字符串按字节**：`len` 返回字节数，`upper`/`lower` 只处理 ASCII，`slice`/索引按字节切分；UTF-8 多字节字符会被拆开。
6. **`%` 相关**：`%var%` 引用未定义变量得到 `nil` 而不是报错；字符串插值只在 `export`/`print` 发生且只识别 `%[A-Za-z0-9_]+%`；字符串字面量里想表达 `%` 后跟名字再跟 `%` 的文本，如果恰好是已定义变量名会被 `export` 替换，可以通过变量拼接或 `&+` 规避。
7. **`parse_csv` 只做简单切分**：不支持引号包裹、转义引号、字段内换行、BOM 剥离；分隔符为任意字面字符串（非正则）。
8. **未闭合字符串**不报错，会吞掉后续源码直到文件末尾。
9. **`.sdbc` 不做指令级校验**：不可信来源的 `.sdbc` 不要用 `runbc` 执行。
10. **内存不回收**：值只分配不释放（无 GC），长时间运行且持续创建大量值的脚本内存会持续增长。
11. **`input()` 单行上限 4095 字节**，`read_file`/`read_lines` 没有大小限制（受可用内存约束）。含 NUL 字节的二进制文件内容会被 `strlen` 截断用于字符串操作。
12. **编译模式需要 `src/` 和 gcc**：`storderp.exe` 不是完全自包含的；`STORDERP_HOME` 或就近的 `src/` 必须存在。生成的 exe 才是独立的。
13. **没有脚本命令行参数**：`argv` 对脚本不可见，也没有 `argc` 内建函数；需要参数时可用 `input()` 或写死/环境变量（目前无环境变量内建）。
14. **`export` 的多个参数用单个空格分隔**，且数组/字符串元素打印不带引号；输出格式是为快速脚本和可读性设计的，不是机器可逆的序列化格式。
15. **运行时错误信息包含文件路径但通常不包含行号**（词法/语法错误包含行号），调试时可以借助把 `export` 作为跟踪输出。
16. **`clock()` 依赖 C 运行库的 `clock()`**，在 Windows 上按毫秒级进程时间计时，且包括启动阶段开销；只适合粗测。

---

## 17. 扩展开发指南

### 17.1 增加一个内建函数

1. 在 `src/stdlib.c` 中仿照现有 `bi_*` 写一个 `static Value *bi_example(Interp *in, Value **a, int n)`：
   - 参数不足时检查 `n`；参数类型用 `a[i]->type` 判断；
   - 返回新值用 `val_num`/`val_bool`/`val_str`/`val_arr`/`val_nil`；字符串返回值需用 `xstrdup` 分配（因为 `val_str` 接管 `char *` 并且字符串永不释放）；
   - 需要报错时打印 `StorDerp: ...` 并 `exit(1)`，或按现有约定返回默认值。
2. 在 `register_builtins` 中 `interp_add_builtin(in, "example", 参数个数或 -1, bi_example);`。
3. 重新构建 `storderp.exe`。

解释模式和编译模式共用 `stdlib.c`，所以新内建函数在两种模式下自动可用（编译模式下通过 `rt_call` 按名字查找）。如果新内建函数使用了 `Interp` 中的字段，请查清 `crt_runtime.c` 中 `rt_call` 对 `crt_interp.env` 的设置。

若新增了运行期源文件或头文件（例如把某个模块拆到新文件），需要把它加入 `src/main.c` 中 `runtime_files[]` 列表，否则编译模式产物会缺少符号。

### 17.2 增加运算符

需要同步修改：

1. `src/lexer.h` / `lexer.c`：新增 Token 类型与 `&x` 词法；
2. `src/parser.h` / `parser.c`：AST 的 `Op` 枚举（`A_*`）、`tok_to_op`、`prec_of`；
3. `src/value.c` / `common.h`：实现共享运算函数（如 `value_xor`），保证两模式一致；
4. `src/bytecode.h` / `bytecode.c`：新增 `OP_*` 操作码、在 `compile_expr` 生成、在 `vm_run` 执行；
5. `src/cgen.c`：在 `gen_expr` 的二元运算分支映射到共享函数；若是短路类运算，仿照 `&and`/`&or` 在 `crt_runtime.h` 用语句表达式宏实现（如 `RT_AND`/`RT_OR`）；
6. 在 `tests/cases/` 与 `tests/errors/` 增加覆盖用例，在 `docs/` 更新文档。

### 17.3 性能优化提示

- 变量访问目前通过名字在环境表里线性查找并做字符串比较（同作用域重定义会命中最近的槽，且名字指针相同时只比较指针）。可以把函数局部变量在编译期解析为槽位下标，从而在 C 后端直接映射为 C 局部变量、在 VM 中用数组下标访问。
- 共享常量池：目前每个 C 表达式里的字面量都会在运行时构造新 `Value`（字符串还会 `xstrdup`）；可把常量提升为静态 `Value` 或只构造一次。
- 在 C 后端把数组字面量、`each` 迭代等改为直接调用更特化的运行时函数，减少临时分配。
- 对 `sort` 等标准库函数，较大数组的 `qsort` 回调比较可按“纯数字数组”进行快速路径（当前 `cmp_num` 每次比较都检查类型）。

任何优化都应保持 `python tests/run_tests.py` 的全部用例在三种模式下输出一致。
