# StorDerp

**语言版本 1.0.0** · [English README](README.md) · [完整中文使用手册](docs/USAGE.zh-CN.md) · [English Usage Manual](docs/USAGE.en.md)

StorDerp 是一门用 C 编写的小型、快速、动态类型语言，面向**排序、数据分析和快速脚本**。它有两个执行引擎：

- **解释模式**：源码编译为字节码，由栈式虚拟机执行；可以把字节码保存成 `.sdbc` 文件（类似 `.pyc`）。
- **编译模式**：把同一份 AST 转译为 C，自动调用 `gcc -O2` 编译成独立运行的原生可执行文件。

两种模式共享同一个 C 实现的值模型与标准库，因此输出逐字节一致。仓库自带详细文档、六个示例、真实 MineTrack 数据分析脚本和覆盖三种执行模式的自动化测试套件。

> 英文读者请见 [README.md](README.md)；完整用法（语法、标准库、CLI、错误排查、测试、性能）请见 [中文使用手册](docs/USAGE.zh-CN.md) 和 [English Usage Manual](docs/USAGE.en.md)。

---

## 目录

- [特性](#特性)
- [快速开始](#快速开始)
- [语法速览](#语法速览)
- [标准库速览](#标准库速览)
- [两种执行模式](#两种执行模式)
- [命令行速览](#命令行速览)
- [示例](#示例)
- [真实数据分析：MineTrack](#真实数据分析minetrack)
- [测试](#测试)
- [性能](#性能)
- [项目结构](#项目结构)
- [文档索引](#文档索引)
- [已知限制](#已知限制)

---

## 特性

- **自研语法**：`a ! 8` 定义变量，`%a%` 引用变量，`%a% &* 2 = b` 计算并赋值，`export("a = %a%")` 输出并做 `%var%` 插值，`&+ &- &* &/ &% &== &!= &< &> &<= &>= &and &or &not` 运算。
- **完整的控制流**：`when / else when / else`、`loop (cond)`、`each %v% in ...`、`func / give`、`stop / skip`、短路 `&and` / `&or`（返回操作数）、顶层 `give` 提前退出。
- **动态值类型**：`nil`、布尔、双精度数字、字符串、数组（可嵌套、就地修改、负索引、越界返回 `nil`）。
- **面向数据分析的标准库**：`sum`、`avg`/`mean`、`min`、`max`、`median`、`mode`、`variance`、`stddev`、`percentile`（线性插值，与 NumPy `linear` 一致）、`range_stats`、`unique`、`count`、`sort`/`rsort`（C `qsort`）、`range`、`to_numbers`；字符串处理 `upper/lower/trim/split/join/contains/index_of/slice/replace`；文件与 CSV：`read_file/write_file/read_lines/parse_csv`；`input`、`exit`、`clock`。
- **解释模式 + 字节码文件**：`run` 直接执行；`bc` 生成带魔数 `SDRPBC01` 的 `.sdbc` 二进制字节码；`runbc` 加载执行；损坏/错误魔数/截断文件会被拒绝。
- **编译模式**：`compile` → AST 转 C → 在 ASCII 临时目录用 gcc 编译 → 输出独立 exe；`--emit-c` / `c` 可导出生成的 C 源码；支持递归、互递归、前向调用、`else when`、短路、`stop`/`skip`、`each`。
- **语义一致性**：解释器与编译产物共用 `src/value.c` 和 `src/stdlib.c`，测试对每个用例比较三种方式的输出。
- **中文路径友好**：编译时把运行时复制到 ASCII 临时目录再调用 gcc，输入输出路径可以含中文和空格。
- **多文件 C 实现**：词法、语法、字节码、虚拟机、标准库、C 代码生成、CLI 各司其职（见[项目结构](#项目结构)），核心运行只需 `gcc` 和可选的 Python 3（跑测试）。
- **测试完善**：`tests/run_tests.py` 覆盖输出用例（三种模式）、错误用例（三种模式）、`.sdbc` 完整性、命令行行为、中文路径、`STORDERP_HOME`、生成 C 独立编译等。

---

## 快速开始

### 1. 构建

需要 GCC（MinGW-w64 / MSYS2 / Linux / macOS，支持 `-std=gnu11`）。

Windows：

```bat
cd D:\桌面\StorDerp-Language
build.bat
```

MSYS2 / Linux / macOS：

```sh
sh build.sh
```

或手动执行：

```sh
gcc -O2 -std=gnu11 -Wall -Wextra -Wno-format-truncation -o storderp.exe \
    src/main.c src/value.c src/lexer.c src/parser.c src/bytecode.c src/stdlib.c src/cgen.c -lm
```

### 2. 写一个脚本

`hello.sd`：

```storderp
// 用 ! 定义，用 %name% 引用
a ! 8
%a% &* 2 = b
export("Hello from StorDerp!")
export("a = %a%, b = %b%")
export("a + b = ", %a% &+ %b%)
```

### 3. 运行

```sh
./storderp.exe run hello.sd         # 解释执行（字节码 + 虚拟机）
./storderp.exe hello.sd             # 同上，省略 run
./storderp.exe bc hello.sd          # 生成 hello.sdbc
./storderp.exe runbc hello.sdbc     # 执行保存的字节码
./storderp.exe compile hello.sd     # 转 C 并编译为 hello.exe
./hello.exe                         # 运行独立原生程序
```

输出（三种方式一致）：

```text
Hello from StorDerp!
a = 8, b = 16
a + b =  24
```

> `export` 用单个空格分隔多个参数并换行；最后一行字符串参数以空格结尾，所以 `=` 和 `24` 之间有两个空格。

### 4. 跑测试

```sh
python tests/run_tests.py              # 全部测试（解释 + 字节码 + 编译 + 错误 + CLI）
python tests/run_tests.py --no-compile # 只跑解释与字节码模式（不需要 gcc，很快）
```

### 把 `storderp.exe` 放到别处

解释模式可在任意目录运行。编译模式需要 `src/` 下的运行时代码，查找顺序为：`STORDERP_HOME/src` → exe 同级 `src/` → exe 上级 `src/` → 当前目录 `src/`。把 `storderp.exe` 单独拷走时，请设置：

```sh
set STORDERP_HOME=D:\桌面\StorDerp-Language
```

编译产生的原生 exe 是完全独立的，不需要 `storderp.exe`、`src/` 或 `STORDERP_HOME`。`CC` 环境变量可覆盖默认的 `gcc`。

---

## 语法速览

完整规则、边界情况与示例见[中文使用手册](docs/USAGE.zh-CN.md)。下面是最常用的部分。

### 变量：定义与赋值

| 写法 | 含义 |
| --- | --- |
| `a ! 8` | 在当前作用域定义/更新 `a`（函数内即局部变量） |
| `%a% &* 2 = b` | 计算表达式并赋给 `b`：沿作用域链找到已有 `b` 就更新它，否则在当前作用域创建 |
| `%a%` | 读取变量；未定义得到 `nil` |
| `export("a = %a%")` | 输出，字符串参数里的 `%name%` 会被替换为变量值（未定义的保持字面量） |

在函数里修改全局变量要用 `=`（如 `%counter% &+ 1 = counter`），用 `!` 会创建同名局部变量遮蔽全局。

### 字面量与类型

| 类型 | 示例 | 备注 |
| --- | --- | --- |
| `nil` | `nil` | 真值为假；显示为 `nil` |
| 布尔 | `true`、`false` | 真值为假；`true &== 1`、`false &== 0` 为真 |
| 数字 | `42`、`3.14`、`.5`、`1e6` | 全部是双精度浮点；**没有负字面量**，写 `&-5` |
| 字符串 | `"hi"`、`'hi'` | 单双引号等价；转义 `\n \t \r \\ \" \'`；按字节处理 |
| 数组 | `[1, "two", [3]]` | 可嵌套、可修改；元素类型不限；没有尾随逗号 |

真值规则：`nil`、`false`、`0`、`""`、`[]` 为假，其余为真（包括 `"0"` 和非空数组）。

显示格式：整数无小数点，其他数字用 `%g`（6 位有效数字），字符串不加引号，数组显示为 `[a, b, c]`。`type(x)` 返回 `"nil"` / `"bool"` / `"number"` / `"string"` / `"array"`。

### 运算符

| 运算符 | 说明 |
| --- | --- |
| `&+` | 加法；任一侧是字符串则为字符串拼接（`"x" &+ 1` → `"x1"`）；两侧都是数组则连接为新数组 |
| `&-` `&*` `&/` `&%` | 减、乘、除、取模（`fmod`，结果符号随被除数）；除数/模数为 0 报运行时错误并退出 |
| `&==` `&!=` | 相等/不等：数组深度比较，数字与布尔可跨类型比较（`true &== 1`） |
| `&<` `&<=` `&>` `&>=` | 两个字符串按字典序比较，否则按数字比较 |
| `&and` `&or` | 短路，并返回决定结果的操作数本身（`1 &and 2` → `2`，`"" &or "fallback"` → `"fallback"`） |
| `&not` | 前缀逻辑非，返回布尔 |
| 一元 `&-` | 取负，如 `&-x`、`&-5` |
| `%arr%[i]` | 索引；负索引从末尾计；越界返回 `nil`；字符串索引返回单字节字符串 |

优先级从低到高：`&or` → `&and` → `&== &!=` → `&< &<= &> &>=` → `&+ &-` → `&* &/ &%` → 一元 `&not`、`&-` → 调用与索引。一元运算符结合更紧，所以 `&not %a% &== %b%` 是 `(&not %a%) &== %b%`，需要时请加括号。

### 语句

```storderp
// 条件（不支持裸条件，必须加括号和花括号）
when (%score% &>= 90) {
    export("A")
} else when (%score% &>= 80) {
    export("B")
} else {
    export("C")
}

// while 风格循环
i ! 0
loop (%i% &< 10) {
    %i% &+ 1 = i
    when (%i% &== 3) { skip }    // 跳过本次迭代
    when (%i% &== 8) { stop }    // 跳出最内层循环
}

// each：遍历数组或字符串（长度在循环开始时快照）
each %v% in [1, 2, 3] {
    when (%v% &== 2) { skip }
    export("v=%v%")
}

// 函数：参数可写 n 或 %n%；函数可先调用后定义，支持递归/互递归
func fib(n) {
    when (%n% &<= 1) { give %n% }
    give fib(%n% &- 1) &+ fib(%n% &- 2)
}
export("fib(10) = ", fib(10))
```

- 块 `{ ... }` 不创建新作用域；在 `when`/循环内用 `!` 定义的变量在块外仍可见（如果块执行过）。
- 函数每次调用有独立局部环境，父环境是全局环境：函数看不到调用者的局部变量（没有闭包）；嵌套 `func` 会提升为全局函数。
- 同名函数重复定义时最后一个生效；用户函数会覆盖同名内建函数。
- 实参少于形参时缺少的参数为 `nil`，多余实参忽略；函数没有 `give` 或执行到末尾返回 `nil`。
- 顶层 `give` 立即结束整个程序（退出码 0）；需要自定义退出码用 `exit(code)`。
- `stop` / `skip` 在循环外使用是编译错误。
- 注释为 `//` 到行尾；分号可选；裸标识符只能出现在调用 `f(...)`、定义 `x ! ...`、赋值目标 `... = x` 和 `func`/参数声明中。

### 容易踩的坑

| 错误写法 | 正确写法 |
| --- | --- |
| `-5` | `&-5` |
| `export(s)` / `a &+ b` | `export(%s%)` / `%a% &+ %b%` |
| `%arr[0]%` | `%arr%[0]` |
| `%arr%[0] = 5` | `set(%arr%, 0, 5)` |
| `%a% + %b%` | `%a% &+ %b%` |
| `a % b` | `a &% b`（`%` 只用于 `%var%`） |
| `[1, 2,]` | `[1, 2]`（不支持尾随逗号） |
| `write_file("f", "x=%x%")` 期望插值 | `write_file("f", "x=" &+ str(%x%))`（插值只在 `export`/`print` 发生） |

---

## 标准库速览

共 50+ 个内建函数；完整签名、边界行为和示例见[使用手册第 10 节](docs/USAGE.zh-CN.md#10-标准库参考)。

| 分类 | 函数 |
| --- | --- |
| 输出 | `export`、`print`（同义；多参数空格分隔；字符串参数做 `%var%` 插值） |
| 数组与通用 | `len`、`push`、`pop`、`sort`、`rsort`、`reverse`、`unique`、`count`、`range`、`get`、`set`、`insert`、`remove`、`to_numbers`、`join`、`contains`、`range_stats` |
| 统计 | `sum`、`avg` / `mean`（同义）、`min`、`max`、`median`、`mode`、`variance`、`stddev`、`percentile` |
| 数学 | `abs`、`floor`、`ceil`、`round`、`sqrt`、`pow` |
| 字符串 | `upper`、`lower`、`trim`、`split`、`join`、`contains`、`index_of`、`slice`、`replace`、`str` |
| 类型转换 | `str`、`num`、`type` |
| 文件 / CSV / 输入 | `read_file`、`write_file`、`read_lines`、`parse_csv`、`input` |
| 系统 | `exit`、`clock` |

要点：

- `sort` / `rsort` / `reverse` **原地**修改数组并返回同一个数组；`sort` 对两个字符串按字典序、其余按数字比较。
- `median`、`mode`、`percentile` 不修改原数组。
- `percentile(arr, p)` 采用线性插值：`pos = p/100 * (n-1)`，在 `floor(pos)` 与 `ceil(pos)` 之间线性插值（与 NumPy 默认 `linear`、Excel `PERCENTILE.INC` 一致）。
- `variance` / `stddev` 是**总体**方差/标准差（除以 n）。
- 统计函数里非数字元素按 0 处理（`true`→1、`false`/`nil`/字符串/数组→0），所以从 CSV 读数前要先跳过空单元格。
- `parse_csv` 是简单的字面切分：支持自定义分隔符，保留空单元格；**不**支持引号转义/字段内换行/BOM 剥离。
- `split(s, sep)` 保留空段；`slice` 只支持字符串；`index_of` 返回字节偏移，找不到返回 `-1`。
- `get(obj, idx[, default])` 与 `%obj%[idx]` 规则相同并支持默认值；`set`/`insert`/`remove` 按索引操作数组并返回数组。
- 文件打不开、除零、类型不匹配（如 `1 &+ [1]`）、未知函数都会打印 `StorDerp: runtime error: ...` 并以退出码 1 结束。

---

## 两种执行模式

### 解释模式（`run` / 隐式 / `--interpret`）

```text
源码 → 词法分析 → 语法分析（AST）→ 字节码编译 → 栈式虚拟机执行
```

- 适合开发调试与日常脚本，启动快，不需要 gcc。
- `bc` 把编译结果保存为 `.sdbc`（魔数 `SDRPBC01`，小端整数/IEEE-754 double，包含函数表、常量池与指令）；`runbc` 加载执行。空文件/错误魔数报 `bad magic`，截断/损坏报 `corrupted bytecode file`。
- `.sdbc` 只做结构级校验（不校验每条指令与跳转范围），不要执行来源不明的 `.sdbc`。

### 编译模式（`compile` / `--compile`）

```text
源码 → 词法/语法分析 → cgen 生成自包含 C 源码 → 复制运行时到 ASCII 临时目录
     → gcc -O2 -std=gnu11 编译 → 复制出 exe → 清理临时目录
```

- 产物是独立原生可执行文件，不依赖 `storderp.exe`、`src/` 或 gcc。
- 用户函数生成 `static Value *sd_fn_<n>(Env *g, Value **args, int nargs)`；调用在生成期解析（最后定义胜出），未知名字走运行时内建分发 `rt_call`。
- `&and` / `&or` 用 GNU 语句表达式宏 `RT_AND` / `RT_OR` 短路并返回操作数。
- 在 ASCII 临时目录（`%TEMP%\storderp_build_<pid>`）中编译，绕开 MinGW gcc 对中文路径的兼容问题；输入和输出路径可任意含中文与空格。
- `--emit-c <path>` 或 `storderp c <file.sd> [-o out.c]` 可以拿到生成的 C 源码；用 `-I src` 配合 `src/value.c`、`src/stdlib.c`、`src/crt_runtime.c` 可手动 gcc 编译。
- 两种模式共用 `src/value.c` 与 `src/stdlib.c`，所以运算、显示格式、内建函数、错误信息完全一致（测试套件对每个用例比较 `run`、`bc+runbc`、`compile` 三种方式的输出）。

---

## 命令行速览

```text
storderp <file.sd>                      编译为字节码并立即执行（解释模式）
storderp run <file.sd>                  同上
storderp compile <file.sd> [-o out]     转译为 C，用 gcc 编译为原生可执行文件
storderp bc <file.sd> [-o out.sdbc]     编译并保存字节码（默认 <输入名>.sdbc）
storderp runbc <file.sdbc>              执行已保存的字节码
storderp c <file.sd> [-o out.c]         生成 C 源码（默认 <输入名>.c）
storderp --interpret <file.sd>          run 的别名
storderp --compile <file.sd> [-o out]   compile 的别名
storderp --emit-bc <file.sd> [-o out]   bc 的别名
storderp --version | --help
```

- `compile` 默认输出 `<输入名>.exe`（Windows），`-o` 可指定任意路径；`--emit-c <path>` 同时保存生成的 C。
- 其他别名：`--interp`、`--build`、`--bytecode`、`--run-bc`。
- 错误写入 stderr 并返回退出码 1；正常提示与脚本输出写入 stdout。脚本中的相对路径相对于**运行时工作目录**，不是脚本所在目录。
- 环境变量：`CC`（默认 `gcc`）、`STORDERP_HOME`（定位 `src/`）。

完整命令行说明、默认命名规则和退出码见[使用手册第 4 节](docs/USAGE.zh-CN.md#4-三种执行方式与命令行)。

---

## 示例

所有示例都能用 `run` / `bc+runbc` / `compile` 三种方式运行；后两个（`csv_report.sd`、`minetrack_report.sd`）需要从仓库根目录运行。

| 文件 | 内容 |
| --- | --- |
| `examples/hello.sd` | 入门：定义、运算、赋值、`export` 插值 |
| `examples/fib.sd` | 递归 `fib(0..11)` 与迭代 `fib_fast(40) = 102334155` |
| `examples/sort.sd` | 手写冒泡排序 vs 内建 `sort`/`rsort`，含字符串排序 |
| `examples/analyze.sd` | 销售数据的均值/中位数/众数/分位数/标准差，高于均值筛选，0..100 归一化 |
| `examples/csv_report.sd` + `examples/data/scores.csv` | 读取成绩表 CSV，逐人输出总分/平均分，算各科班级均分与最高总分 |
| `examples/minetrack_report.sd` | 分析 `data.minetrack.me` 的 MineTrack CSV，对比 2b2t.org 与 Hypixel 全天在线人数 |

示例输出：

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
// examples/minetrack_report.sd 的核心循环（完整脚本见文件）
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

## 真实数据分析：MineTrack

`examples/minetrack_report.sd` 读取 `data.minetrack.me` 的 MineTrack CSV（列：`timestamp,ip,playerCount`，共 13,686,525 字节、397,054 行、28,361 个时间点，时间从 2024-12-31T23:59:59Z 到 2025-01-01T23:59:55Z，即 2025-01-01 UTC 一整天）。空 `playerCount` 被跳过并单独计数。

运行（从仓库根目录）：

```sh
./storderp.exe run examples/minetrack_report.sd < "D:/Downloads/complex data.csv"
# 或编译为原生程序
./storderp.exe compile examples/minetrack_report.sd -o minetrack_report.exe
./minetrack_report.exe < "D:/Downloads/complex data.csv"
```

在 `D:\Downloads\complex data.csv` 上的实际输出：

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

| 指标 | 2b2t.org | mc.hypixel.net（Hypixel） |
| --- | ---: | ---: |
| 有效样本数 | 19,969 | 28,183 |
| 空值（跳过） | 8,392 | 178 |
| 最低在线人数 | 708 | 22,891 |
| 最高在线人数 | 1,037 | 48,160 |
| 平均在线人数 | 873.37 | 33,650.8 |
| P90（线性插值） | 1,009 | 46,283.8 |
| P95（线性插值） | 1,019 | 47,335 |
| 全天有效数据总和 | 17,440,243 | 948,380,632 |

两台服务器有效数据总和相加为 **965,820,875**。该结果与 Python 3 + NumPy 独立计算完全一致（`np.percentile(..., method="linear")`），解释模式与编译模式输出相同，处理 14 MB CSV 约 3.8 秒/次。

`tests/cases/minetrack.sd` 在 `tests/fixtures/minetrack_sample.csv` 上以同一逻辑做自动化回归（含空值跳过、P90/P95、总和）。

---

## 测试

```sh
python tests/run_tests.py              # 全部
python tests/run_tests.py --no-compile # 只测解释 + 字节码（不需要 gcc）
python tests/run_tests.py -k functions # 按名字过滤
python tests/run_tests.py --cli-only   # 只测命令行
python tests/run_tests.py -v           # 打印命令与细节
```

覆盖范围：

- **`tests/cases/*.sd` + `.out`**：每个用例在隔离临时目录中用三种方式执行（`run`、`bc`+`runbc`、`compile`+运行 exe），逐字节比较 stdout：
  - `basics.sd`：字面量、算术/比较/逻辑、优先级、转义、插值、数组/索引/负索引/越界、`nil`、分号
  - `control_flow.sd`：`when`/`else when`/`else`、`loop`、`each`（数组、字符串、嵌套、长度快照、循环变量残留）、`skip`/`stop`、短路求值与返回操作数
  - `functions.sd`：递归、互递归、前置调用、参数两种写法、缺参、裸 `give`、循环内 `give`、全局赋值、局部遮蔽、函数内插值、嵌套函数提升、用户函数覆盖内建
  - `arrays.sd`：排序、统计函数（含空数组边界）、数组编辑、`get`/`set`/`insert`/`remove`、`range`、`to_numbers`、`join`、数组拼接
  - `strings_math.sd`：大小写、`trim`、`split`/`join`、`contains`/`index_of`、`slice`、`replace`、转换与类型、字符串比较、数学函数、`&not` 优先级
  - `io_csv.sd`：文件读写、`read_lines`、`parse_csv`（默认/自定义分隔符、无末尾换行）、空白处理
  - `early_exit.sd` / `early_exit_if.sd`：顶层 `give` 立即结束程序（顶层与嵌套块）
  - `minetrack.sd`：MineTrack 分析逻辑的小样本回归
- **`tests/errors/*.sd` + `.err`**：12 个错误用例（`stop`/`skip` 在循环外、函数内 `stop`、除零、模零、语法错误、非法字符、未知运算符、未知函数、文件不存在、`1 &+ [1]`、`"x" &* 2`），三种路径都必须以非零退出码失败且 stderr 包含期望子串。
- **`.sdbc` 完整性**：魔数 `SDRPBC01`；错误魔数、截断、只有文件头、空文件、缺失文件各自报对应错误。
- **CLI**：`--version`/`--help`/无参数/未知选项/缺文件/`-o` 缺参数/多余参数、隐式 `run` 与各别名、默认输出名、`compile --emit-c` 生成可独立编译的 C、含中文和空格的目录与文件名、跨工作目录编译、复制 exe 后通过 `STORDERP_HOME` 编译。

测试运行器只用 Python 标准库，所有临时文件在系统临时目录创建并在结束时清理。新增用例的方法见[使用手册第 13 节](docs/USAGE.zh-CN.md#13-测试)。

---

## 性能

设计要点：值操作全部用 C 实现，解释器是紧凑的 `switch` 字节码循环，编译模式经 gcc `-O2` 优化；值使用 4096 个一块的分块分配器（无需逐值 `malloc`），同一作用域内重复 `!` 定义直接更新槽位，循环中不会让环境表膨胀；标准库的重计算（`sort`、`median`、`percentile` 等）全部是 C 循环/`qsort`。

开发机（Windows，MinGW-W64 i686 GCC 16.1.0，`-O2`）参考数据（仅量级参考）：

| 负载 | 解释模式 `run` | 编译模式产物 |
| --- | --- | --- |
| 100 万次循环累加 | ≈ 0.38–0.41 s | ≈ 0.36–0.40 s |
| 500 万次循环累加 | ≈ 2.4–2.7 s | ≈ 2.5–3.3 s |
| MineTrack 14 MB CSV 解析 + 两服务器统计（39.7 万行） | ≈ 3.8 s | ≈ 3.9 s |
| 内建 `sort` 大数组 | C `qsort`，两模式同一量级 | 同左 |

说明：

- 当前两种模式速度接近：二者都通过名字在环境表中查变量（同一作用域内靠指针比较命中）并调用共享的 C 运算函数。编译模式的主要收益是**独立可执行文件**、gcc 的 C 级优化以及启动时无需解析源码，而不是数量级加速。
- 纯 C 基线（`double s = 0; for (...) s += i;`，gcc `-O2`）在本机 100 万次约 0.16 s，动态值模型（装箱 `Value *`、环境查找、函数调用）是主要开销。进一步加速方向（C 后端局部变量槽位化、常量池、常量折叠等）见[使用手册第 14、17 节](docs/USAGE.zh-CN.md#14-性能)。
- 所有 `Value`、数组缓冲、字符串只分配不逐个释放（无 GC），进程结束时由操作系统回收；循环中持续创建新字符串/数组会持续增长内存，超大文件建议分块处理。

---

## 项目结构

```text
StorDerp-Language/
├── README.md                 English README（默认 README）
├── README.zh-CN.md           中文 README（本文件）
├── docs/
│   ├── USAGE.zh-CN.md        中文完整使用手册（语法、标准库、CLI、错误、测试、性能、扩展）
│   └── USAGE.en.md           English usage manual
├── build.bat                 Windows 一键构建（MinGW gcc）
├── build.sh                  MSYS2 / Linux / macOS 一键构建
├── storderp.exe              构建产物：编译器 / 解释器 CLI
├── src/
│   ├── common.h              公共类型与声明（Buf、Value、Env、共享值操作）
│   ├── value.c               值模型、显示格式、真值、相等/排序、算术、索引、环境
│   ├── lexer.h / lexer.c     词法分析器
│   ├── parser.h / parser.c   递归下降 + 优先级爬升语法分析，生成 AST
│   ├── bytecode.h / bytecode.c
│   │                         字节码指令集、AST→字节码编译器、栈式 VM、.sdbc 序列化/反序列化
│   ├── sdb_stdlib.h / stdlib.c   全部内建函数、Interp 初始化与内建注册（两模式共用）
│   ├── cgen.h / cgen.c       AST → C 源码翻译器（编译模式的转译部分）
│   ├── crt_runtime.h / crt_runtime.c
│   │                         生成代码的运行时支撑（rt_call、rt_arr、rt_eq、rt_ne、RT_AND/RT_OR）
│   └── main.c                CLI 入口、子命令、编译模式临时目录构建流水线
├── examples/
│   ├── hello.sd              入门示例
│   ├── fib.sd                递归与迭代斐波那契
│   ├── sort.sd               冒泡排序与内建排序
│   ├── analyze.sd            描述统计与归一化
│   ├── csv_report.sd         成绩表 CSV 报告
│   ├── data/scores.csv       csv_report.sd 的输入数据
│   └── minetrack_report.sd   MineTrack CSV（2b2t.org vs Hypixel）分析脚本
└── tests/
    ├── run_tests.py          自动化测试运行器
    ├── cases/*.sd, *.out     输出用例与期望输出
    ├── errors/*.sd, *.err    错误用例与期望错误子串
    └── fixtures/             用例输入数据（minetrack_sample.csv）
```

编译模式会把 `src/main.c` 中 `runtime_files[]` 列出的 9 个运行时文件（`common.h`、`lexer.h`、`parser.h`、`bytecode.h`、`sdb_stdlib.h`、`crt_runtime.h`、`value.c`、`stdlib.c`、`crt_runtime.c`）连同生成的 `main.c` 复制到临时目录编译；如果新增运行期源文件/头文件，需要同步更新该列表。

---

## 文档索引

| 文档 | 语言 | 内容 |
| --- | --- | --- |
| [README.md](README.md) | English | 默认英文 README：项目总览、快速开始、语法与标准库速览、示例、真实数据分析、测试、性能、结构（与本文对应，互相链接） |
| [README.zh-CN.md](README.zh-CN.md) | 中文 | 本文件：中文项目总览 |
| [docs/USAGE.zh-CN.md](docs/USAGE.zh-CN.md) | 中文 | 完整使用手册：词法、类型、表达式、语句、函数与作用域、全部内建函数、CLI、`.sdbc` 格式、错误排查、测试编写、性能、限制、扩展指南 |
| [docs/USAGE.en.md](docs/USAGE.en.md) | English | 英文完整使用手册（与中文手册对应，互相链接） |

所有文档在顶部都互相指向：默认英文 [README.md](README.md) ↔ 中文 [README.zh-CN.md](README.zh-CN.md)，中文手册 ↔ 英文手册，README ↔ 手册。

---

## 已知限制

- 没有闭包、一等函数、字典/对象、异常处理；函数只能按名字调用，嵌套 `func` 提升为全局函数。
- 数字只有双精度浮点；没有位运算和负数字面量（写 `&-5`）。
- 字符串按字节处理：`len` 是字节数，`upper`/`lower` 只处理 ASCII，`slice`/索引按字节切分。
- `%var%` 未定义时得到 `nil`（不报错）；字符串插值只在 `export`/`print` 的字符串参数中发生，且只识别 `%[A-Za-z0-9_]+%`。
- `parse_csv` 只做字面切分：不支持引号字段、转义引号、字段内换行，也不剥离 UTF-8 BOM。
- 未闭合字符串不报错，会一直读到文件末尾。
- `.sdbc` 不校验指令级合法性，不要运行不可信来源的 `.sdbc`。
- 值只分配不释放（无 GC）；`input()` 单行最多读取 4095 字节。
- 编译模式需要 gcc 与 `src/`（或 `STORDERP_HOME`）；只有编译产物是完全独立的。
- 没有脚本级命令行参数（`argv`）内建。
- 运行时错误一般不带行号；词法/语法错误带行号。

完整限制与规避方法见[使用手册第 16 节](docs/USAGE.zh-CN.md#16-已知限制)。
