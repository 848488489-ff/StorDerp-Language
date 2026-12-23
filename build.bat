@echo off
rem Build the StorDerp compiler/interpreter (storderp.exe) with MinGW-w64 gcc.
setlocal
cd /d "%~dp0"

where gcc >nul 2>nul
if errorlevel 1 (
    echo StorDerp build failed: gcc was not found on PATH.
    echo Install MinGW-w64 / MSYS2 gcc, or run build.sh from an MSYS2 shell.
    exit /b 1
)

gcc -O2 -std=gnu11 -Wall -Wextra -Wno-format-truncation -o storderp.exe ^
    src\main.c src\value.c src\lexer.c src\parser.c src\bytecode.c src\stdlib.c src\cgen.c -lm
if errorlevel 1 (
    echo StorDerp build failed.
    exit /b 1
)

echo Built %~dp0storderp.exe
echo Run "storderp.exe --help" to get started.
endlocal
