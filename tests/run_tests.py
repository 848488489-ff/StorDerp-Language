#!/usr/bin/env python3
"""StorDerp test runner.

Runs every test case in tests/cases through all three execution modes and
compares the output with the matching .out file, checks every error case in
tests/errors, and exercises the CLI and the .sdbc bytecode format.

Usage:
    python tests/run_tests.py                # everything
    python tests/run_tests.py --no-compile   # interpreter + bytecode only
    python tests/run_tests.py -k arrays      # only cases matching "arrays"
    python tests/run_tests.py -v             # show commands and diffs
"""

import argparse
import difflib
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
IS_WIN = os.name == "nt"
EXE = ROOT / ("storderp.exe" if IS_WIN else "storderp")
CASES = ROOT / "tests" / "cases"
ERRORS = ROOT / "tests" / "errors"
FIXTURES = ROOT / "tests" / "fixtures"
EXE_SUFFIX = ".exe" if IS_WIN else ""

VERBOSE = False
passed = 0
failed = 0
skipped = 0
failures = []


def log(msg=""):
    print(msg, flush=True)


def vlog(msg):
    if VERBOSE:
        print("    " + msg, flush=True)


def norm(data):
    if isinstance(data, bytes):
        data = data.decode("utf-8", "replace")
    return data.replace("\r\n", "\n").replace("\r", "\n")


def run_cmd(cmd, cwd=None, timeout=120, env=None, stdin=None):
    vlog("$ " + " ".join(str(c) for c in cmd) + (f"   (cwd={cwd})" if cwd else ""))
    return subprocess.run(
        [str(c) for c in cmd],
        cwd=str(cwd) if cwd else None,
        capture_output=True,
        timeout=timeout,
        env=env,
        input=stdin,
    )


def record(name, ok, detail="", skip=False):
    global passed, failed, skipped
    if skip:
        skipped += 1
        log(f"SKIP  {name} ({detail})")
    elif ok:
        passed += 1
        log(f"PASS  {name}")
    else:
        failed += 1
        failures.append((name, detail))
        log(f"FAIL  {name}")
        for line in detail.splitlines()[:40]:
            log("      " + line)


def check_output(name, actual, expected, mode):
    a = norm(actual)
    e = norm(expected)
    if a == e:
        return True, ""
    diff = "".join(
        difflib.unified_diff(
            e.splitlines(keepends=True),
            a.splitlines(keepends=True),
            fromfile=f"expected ({mode})",
            tofile=f"actual ({mode})",
        )
    )
    return False, f"[{mode}] output mismatch:\n{diff}"


def run_ok(cmd, cwd, timeout=120, env=None):
    try:
        return run_cmd(cmd, cwd=cwd, timeout=timeout, env=env)
    except subprocess.TimeoutExpired:
        class R:
            returncode = -1
            stdout = b""
            stderr = b"timed out"
        return R()


# --------------------------------------------------------------------------
# output cases
# --------------------------------------------------------------------------

def test_case(sd, do_compile):
    name = sd.stem
    expected = sd.with_suffix(".out").read_text(encoding="utf-8")
    work = TMP / "cases" / name
    work.mkdir(parents=True, exist_ok=True)
    if FIXTURES.is_dir():
        for f in FIXTURES.iterdir():
            if f.is_file():
                shutil.copy2(f, work / f.name)

    problems = []

    # 1. interpreter (parse -> bytecode -> VM)
    r = run_ok([EXE, "run", sd], cwd=work)
    vlog(f"interp rc={r.returncode} stderr={norm(r.stderr).strip()!r}")
    if r.returncode != 0:
        problems.append(f"[interp] exit code {r.returncode}: {norm(r.stderr).strip()}")
    else:
        ok, d = check_output(name, r.stdout, expected, "interp")
        if not ok:
            problems.append(d)

    # 2. saved bytecode: .sdbc -> runbc
    sdbc = work / (name + ".sdbc")
    r = run_ok([EXE, "bc", sd, "-o", sdbc], cwd=work)
    if r.returncode != 0 or not sdbc.exists():
        problems.append(f"[bytecode] 'bc' failed (rc={r.returncode}): {norm(r.stderr).strip()}")
    else:
        vlog("bc: " + norm(r.stdout).strip())
        r2 = run_ok([EXE, "runbc", sdbc], cwd=work)
        if r2.returncode != 0:
            problems.append(f"[bytecode] exit code {r2.returncode}: {norm(r2.stderr).strip()}")
        else:
            ok, d = check_output(name, r2.stdout, expected, "bytecode")
            if not ok:
                problems.append(d)

    # 3. C backend: transpile + gcc -> native executable
    if do_compile:
        out_exe = work / (name + EXE_SUFFIX)
        r = run_ok([EXE, "compile", sd, "-o", out_exe], cwd=work)
        if r.returncode != 0 or not out_exe.exists():
            problems.append(f"[compiled] 'compile' failed (rc={r.returncode}): {norm(r.stderr).strip()}")
        else:
            vlog("compile: " + norm(r.stdout).strip())
            r2 = run_ok([out_exe], cwd=work)
            if r2.returncode != 0:
                problems.append(f"[compiled] exit code {r2.returncode}: {norm(r2.stderr).strip()}")
            else:
                ok, d = check_output(name, r2.stdout, expected, "compiled")
                if not ok:
                    problems.append(d)

    modes = "interp, bytecode" + (", compiled" if do_compile else "")
    if problems:
        record(f"case {name} ({modes})", False, "\n".join(problems))
    else:
        record(f"case {name} ({modes})", True)


# --------------------------------------------------------------------------
# error cases
# --------------------------------------------------------------------------

def expect_failure(r, needle):
    err = norm(r.stderr)
    if r.returncode == 0:
        return f"expected a non-zero exit code, got 0 (stdout={norm(r.stdout).strip()!r})"
    if needle not in err:
        return f"stderr does not contain {needle!r}: {err.strip()!r}"
    return None


def test_error(sd, do_compile):
    name = sd.stem
    needle = sd.with_suffix(".err").read_text(encoding="utf-8").strip()
    work = TMP / "errors" / name
    work.mkdir(parents=True, exist_ok=True)
    problems = []

    r = run_ok([EXE, "run", sd], cwd=work)
    p = expect_failure(r, needle)
    if p:
        problems.append(f"[interp] {p}")

    sdbc = work / (name + ".sdbc")
    r = run_ok([EXE, "bc", sd, "-o", sdbc], cwd=work)
    if r.returncode == 0 and sdbc.exists():
        r = run_ok([EXE, "runbc", sdbc], cwd=work)
    p = expect_failure(r, needle)
    if p:
        problems.append(f"[bytecode] {p}")

    if do_compile:
        out_exe = work / (name + EXE_SUFFIX)
        r = run_ok([EXE, "compile", sd, "-o", out_exe], cwd=work)
        if r.returncode == 0 and out_exe.exists():
            r = run_ok([out_exe], cwd=work)
        p = expect_failure(r, needle)
        if p:
            problems.append(f"[compiled] {p}")

    modes = "interp, bytecode" + (", compiled" if do_compile else "")
    if problems:
        record(f"error {name} ({modes})", False, "\n".join(problems))
    else:
        record(f"error {name} ({modes})", True)


# --------------------------------------------------------------------------
# bytecode format integrity
# --------------------------------------------------------------------------

def test_bytecode_format(do_compile):
    work = TMP / "format"
    work.mkdir(parents=True, exist_ok=True)

    # valid file roundtrip
    src = ROOT / "examples" / "hello.sd"
    sdbc = work / "hello.sdbc"
    r = run_ok([EXE, "bc", src, "-o", sdbc], cwd=work)
    if r.returncode != 0:
        record("bytecode: compile .sdbc", False, norm(r.stderr))
        return
    raw = sdbc.read_bytes()
    ok = raw.startswith(b"SDRPBC01") and len(raw) > 16
    record("bytecode: magic header SDRPBC01", ok, "" if ok else f"first bytes: {raw[:16]!r}")

    # bad magic
    bad = work / "bad_magic.sdbc"
    bad.write_bytes(b"NOTABYTE" + raw[8:])
    r = run_ok([EXE, "runbc", bad], cwd=work)
    p = expect_failure(r, "bad magic")
    record("bytecode: rejects bad magic", p is None, p or "")

    # truncated in the middle of the function table / constants
    trunc = work / "truncated.sdbc"
    trunc.write_bytes(raw[: max(12, len(raw) // 2)])
    r = run_ok([EXE, "runbc", trunc], cwd=work)
    p = expect_failure(r, "corrupted bytecode")
    record("bytecode: rejects truncated file", p is None, p or "")

    # header only
    hdr = work / "header_only.sdbc"
    hdr.write_bytes(raw[:8])
    r = run_ok([EXE, "runbc", hdr], cwd=work)
    p = expect_failure(r, "corrupted bytecode")
    record("bytecode: rejects header-only file", p is None, p or "")

    # missing file
    r = run_ok([EXE, "runbc", work / "does_not_exist.sdbc"], cwd=work)
    p = expect_failure(r, "cannot open")
    record("bytecode: missing .sdbc file", p is None, p or "")

    # empty file
    empty = work / "empty.sdbc"
    empty.write_bytes(b"")
    r = run_ok([EXE, "runbc", empty], cwd=work)
    p = expect_failure(r, "bad magic")
    record("bytecode: rejects empty file", p is None, p or "")


# --------------------------------------------------------------------------
# CLI behaviour
# --------------------------------------------------------------------------

def test_cli(do_compile, have_gcc):
    work = TMP / "cli"
    work.mkdir(parents=True, exist_ok=True)
    hello = ROOT / "examples" / "hello.sd"
    expected = norm(run_ok([EXE, "run", hello], cwd=work).stdout)

    r = run_ok([EXE, "--version"], cwd=work)
    ok = r.returncode == 0 and norm(r.stdout).startswith("StorDerp 1.")
    record("cli: --version", ok, norm(r.stdout + r.stderr).strip())

    r = run_ok([EXE, "--help"], cwd=work)
    ok = r.returncode == 0 and "Usage:" in norm(r.stdout) and "compile" in norm(r.stdout)
    record("cli: --help", ok, norm(r.stdout + r.stderr).strip())

    r = run_ok([EXE], cwd=work)
    ok = r.returncode != 0 and "Usage:" in norm(r.stderr)
    record("cli: no arguments prints usage", ok, norm(r.stderr).strip())

    r = run_ok([EXE, "--bogus-option"], cwd=work)
    ok = r.returncode != 0 and "unknown option" in norm(r.stderr)
    record("cli: unknown option rejected", ok, norm(r.stderr).strip())

    r = run_ok([EXE, "run", work / "missing.sd"], cwd=work)
    ok = r.returncode != 0 and "cannot open file" in norm(r.stderr)
    record("cli: missing source file", ok, norm(r.stderr).strip())

    r = run_ok([EXE, "bc", hello, "-o"], cwd=work)
    ok = r.returncode != 0 and "needs an argument" in norm(r.stderr)
    record("cli: -o without argument rejected", ok, norm(r.stderr).strip())

    r = run_ok([EXE, "bc", hello, "-o", work / "a.sdbc", "extra"], cwd=work)
    ok = r.returncode != 0 and "unexpected extra argument" in norm(r.stderr)
    record("cli: extra positional argument rejected", ok, norm(r.stderr).strip())

    # implicit "run": storderp file.sd, plus legacy aliases
    r = run_ok([EXE, hello], cwd=work)
    ok = r.returncode == 0 and norm(r.stdout) == expected
    record("cli: implicit run (storderp file.sd)", ok, norm(r.stderr).strip())

    r = run_ok([EXE, "--interpret", hello], cwd=work)
    ok = r.returncode == 0 and norm(r.stdout) == expected
    record("cli: --interpret alias", ok, norm(r.stderr).strip())

    r = run_ok([EXE, "--emit-bc", hello, "-o", work / "alias.sdbc"], cwd=work)
    ok = r.returncode == 0 and (work / "alias.sdbc").exists()
    record("cli: --emit-bc alias", ok, norm(r.stderr).strip())

    # default output names are derived from the input file name
    local_hello = work / "hello.sd"
    shutil.copy2(hello, local_hello)
    for f in ("hello.sdbc", "hello.c", "hello.exe"):
        try:
            (work / f).unlink()
        except FileNotFoundError:
            pass
    r = run_ok([EXE, "bc", "hello.sd"], cwd=work)
    ok = r.returncode == 0 and (work / "hello.sdbc").exists()
    record("cli: 'bc hello.sd' defaults to hello.sdbc", ok, norm(r.stderr).strip())

    r = run_ok([EXE, "c", "hello.sd"], cwd=work)
    ok = r.returncode == 0 and (work / "hello.c").exists()
    record("cli: 'c hello.sd' defaults to hello.c", ok, norm(r.stderr).strip())

    if do_compile:
        r = run_ok([EXE, "compile", "hello.sd"], cwd=work)
        produced = work / ("hello" + EXE_SUFFIX)
        ok = r.returncode == 0 and produced.exists()
        record("cli: 'compile hello.sd' defaults to hello" + EXE_SUFFIX, ok, norm(r.stderr).strip())
        if ok:
            r2 = run_ok([produced], cwd=work)
            ok2 = r2.returncode == 0 and norm(r2.stdout) == expected
            record("cli: default-named executable runs", ok2, norm(r2.stderr + r2.stdout).strip())

        r = run_ok([EXE, "--compile", hello, "-o", work / ("alias_cli" + EXE_SUFFIX)], cwd=work)
        ok = r.returncode == 0 and (work / ("alias_cli" + EXE_SUFFIX)).exists()
        record("cli: --compile alias", ok, norm(r.stderr).strip())

        # --emit-c side output from compile
        emit = work / "hello_emit.c"
        r = run_ok([EXE, "compile", hello, "-o", work / ("hello_emit" + EXE_SUFFIX), "--emit-c", emit], cwd=work)
        ok = r.returncode == 0 and emit.exists() and "Generated by the StorDerp compiler" in emit.read_text(encoding="utf-8", errors="replace")
        record("cli: compile --emit-c writes C source", ok, norm(r.stderr).strip())

        # generated C can be compiled directly against src/ without storderp
        if have_gcc and ok:
            cc = os.environ.get("CC") or "gcc"
            from_c = work / ("from_c" + EXE_SUFFIX)
            cmd = [cc, "-O2", "-std=gnu11", "-I", ROOT / "src", emit,
                   ROOT / "src" / "value.c", ROOT / "src" / "stdlib.c", ROOT / "src" / "crt_runtime.c",
                   "-lm", "-o", from_c]
            r = run_ok(cmd, cwd=work)
            if r.returncode != 0 or not from_c.exists():
                record("cli: generated C compiles standalone", False, norm(r.stderr))
            else:
                r2 = run_ok([from_c], cwd=work)
                ok2 = r2.returncode == 0 and norm(r2.stdout) == expected
                record("cli: generated C compiles standalone", ok2, norm(r2.stderr + r2.stdout).strip())

        # Unicode + spaces in directory and file names
        uni_dir = work / "测试 目录"
        uni_dir.mkdir(exist_ok=True)
        uni_src = uni_dir / "你好 世界.sd"
        shutil.copy2(hello, uni_src)
        uni_out = uni_dir / ("输出 程序" + EXE_SUFFIX)
        r = run_ok([EXE, "compile", uni_src, "-o", uni_out], cwd=work)
        if r.returncode != 0 or not uni_out.exists():
            record("cli: unicode/space paths (compile + run)", False, norm(r.stderr + r.stdout).strip())
        else:
            r2 = run_ok([uni_out], cwd=work)
            ok = r2.returncode == 0 and norm(r2.stdout) == expected
            record("cli: unicode/space paths (compile + run)", ok, norm(r2.stderr + r2.stdout).strip())

        # compile with a relative path from another working directory
        rel_dir = work / "elsewhere"
        rel_dir.mkdir(exist_ok=True)
        rel_out = rel_dir / ("rel_hello" + EXE_SUFFIX)
        r = run_ok([EXE, "compile", "hello.sd", "-o", rel_out], cwd=work)
        if r.returncode != 0 or not rel_out.exists():
            record("cli: compile from another cwd", False, norm(r.stderr).strip())
        else:
            r2 = run_ok([rel_out], cwd=rel_dir)
            ok = r2.returncode == 0 and norm(r2.stdout) == expected
            record("cli: compile from another cwd", ok, norm(r2.stderr + r2.stdout).strip())

        # STORDERP_HOME: exe copied away from the repository still finds src/
        iso = work / "isolated"
        iso.mkdir(exist_ok=True)
        iso_exe = iso / ("storderp" + EXE_SUFFIX)
        shutil.copy2(EXE, iso_exe)
        env = dict(os.environ)
        env["STORDERP_HOME"] = str(ROOT)
        iso_out = iso / ("home_hello" + EXE_SUFFIX)
        r = run_ok([iso_exe, "compile", hello, "-o", iso_out], cwd=iso, env=env)
        if r.returncode != 0 or not iso_out.exists():
            record("cli: STORDERP_HOME locates runtime sources", False, norm(r.stderr + r.stdout).strip())
        else:
            r2 = run_ok([iso_out], cwd=iso)
            ok = r2.returncode == 0 and norm(r2.stdout) == expected
            record("cli: STORDERP_HOME locates runtime sources", ok, norm(r2.stderr + r2.stdout).strip())


# --------------------------------------------------------------------------

def main():
    global TMP, VERBOSE
    ap = argparse.ArgumentParser(description="StorDerp test runner")
    ap.add_argument("-k", "--filter", help="only run cases whose name contains this text")
    ap.add_argument("--no-compile", action="store_true", help="skip tests that need the C backend / gcc")
    ap.add_argument("--cli-only", action="store_true", help="only run the CLI checks")
    ap.add_argument("-v", "--verbose", action="store_true", help="print commands and extra details")
    args = ap.parse_args()
    VERBOSE = args.verbose

    if not EXE.exists():
        log(f"error: {EXE} not found. Build it first (build.bat / build.sh).")
        return 2

    cc = os.environ.get("CC") or "gcc"
    have_gcc = shutil.which(cc) is not None
    do_compile = not args.no_compile and have_gcc
    if not args.no_compile and not have_gcc:
        log(f"note: C compiler '{cc}' not found on PATH; compiled-mode tests will be skipped.")

    tmp_root = tempfile.mkdtemp(prefix="storderp_tests_")
    TMP = Path(tmp_root)

    def guarded(label, fn, *a):
        try:
            fn(*a)
        except Exception as e:  # keep going so one broken check never hides the rest
            record(label, False, f"runner exception: {type(e).__name__}: {e}")

    try:
        if not args.cli_only:
            cases = sorted(CASES.glob("*.sd"))
            if args.filter:
                cases = [c for c in cases if args.filter in c.stem]
            for sd in cases:
                guarded(f"case {sd.stem}", test_case, sd, do_compile)

            errors = sorted(ERRORS.glob("*.sd"))
            if args.filter:
                errors = [c for c in errors if args.filter in c.stem]
            for sd in errors:
                guarded(f"error {sd.stem}", test_error, sd, do_compile)

            if not args.filter:
                guarded("bytecode format checks", test_bytecode_format, do_compile)

        if not args.filter or "cli" in args.filter:
            guarded("cli checks", test_cli, do_compile, have_gcc)
    finally:
        shutil.rmtree(tmp_root, ignore_errors=True)

    log("")
    total = passed + failed
    log(f"{passed}/{total} passed, {failed} failed, {skipped} skipped")
    if failures:
        log("failed checks:")
        for name, _ in failures:
            log(f"  - {name}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
