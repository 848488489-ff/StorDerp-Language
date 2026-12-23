#!/usr/bin/env sh
# Build the StorDerp compiler/interpreter with gcc (MSYS2 / Linux / macOS).
set -e
cd "$(dirname "$0")"
CC="${CC:-gcc}"
"$CC" -O2 -std=gnu11 -Wall -Wextra -Wno-format-truncation -o storderp.exe \
    src/main.c src/value.c src/lexer.c src/parser.c src/bytecode.c src/stdlib.c src/cgen.c -lm
echo "Built $(pwd)/storderp.exe"
echo 'Run "./storderp.exe --help" to get started.'
