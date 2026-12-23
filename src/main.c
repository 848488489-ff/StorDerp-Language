#define _CRT_SECURE_NO_WARNINGS
#include "common.h"
#include "lexer.h"
#include "parser.h"
#include "bytecode.h"
#include "sdb_stdlib.h"
#include "cgen.h"

#include <sys/stat.h>
#include <errno.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <process.h>
#else
#include <unistd.h>
#define _mkdir(p) mkdir((p), 0700)
#define _rmdir(p) rmdir((p))
#endif

#define STORDERP_VERSION "1.0.0"

static char *read_text_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "StorDerp: cannot open file '%s'\n", path);
        exit(1);
    }
    Buf b;
    buf_init(&b);
    char chunk[8192];
    size_t got;
    while ((got = fread(chunk, 1, sizeof(chunk), f)) > 0)
        for (size_t i = 0; i < got; i++) buf_putc(&b, chunk[i]);
    if (ferror(f)) {
        fclose(f);
        fprintf(stderr, "StorDerp: failed to read file '%s'\n", path);
        exit(1);
    }
    fclose(f);
    if (out_len) *out_len = b.len;
    char *s = buf_take(&b);
    /* make sure the lexer sees a trailing newline for clean line numbers */
    return s;
}

static int write_text_file(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    size_t len = strlen(text);
    int ok = (len == 0 || fwrite(text, 1, len, f) == len) ? 0 : -1;
    if (fclose(f) != 0) ok = -1;
    return ok;
}

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) { fclose(f); return 1; }
    return 0;
}

static int copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return -1;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return -1; }
    char buf[65536];
    size_t n;
    int ok = 0;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { ok = -1; break; }
    }
    if (ferror(in)) ok = -1;
    fclose(in);
    if (fclose(out) != 0) ok = -1;
    return ok;
}

/* ---------- front end ---------- */

static Stmt **parse_file(const char *path, int *count) {
    char *src = read_text_file(path, NULL);
    Lexer lx;
    memset(&lx, 0, sizeof(lx));
    lex(&lx, src); /* lexer exits on lexical errors */
    Parser p;
    p.toks = lx.toks;
    p.n = lx.n;
    p.pos = 0;
    return parse_program(&p, count);
}

static void interp_init_full(Interp *in) {
    interp_init(in);
    register_builtins(in);
}

/* ---------- commands ---------- */

static int cmd_run(const char *path) {
    int n;
    Stmt **prog = parse_file(path, &n);
    Code main;
    compile_program(prog, n, &main);
    Interp in;
    interp_init_full(&in);
    vm_run(&in, &main);
    return 0;
}

static int cmd_bc(const char *path, const char *out) {
    int n;
    Stmt **prog = parse_file(path, &n);
    Code main;
    compile_program(prog, n, &main);
    if (code_serialize(&main, out) < 0) return 1;
    printf("StorDerp: wrote bytecode to %s (%d instructions, %d constants, %d functions)\n",
           out, main.n, main.nconst, main.nfuncs);
    return 0;
}

static int cmd_runbc(const char *path) {
    Code *root = code_deserialize(path);
    if (!root) return 1;
    Interp in;
    interp_init_full(&in);
    vm_run(&in, root);
    return 0;
}

static int cmd_emit_c(const char *path, const char *out) {
    int n;
    Stmt **prog = parse_file(path, &n);
    char *code = cgen_program(prog, n);
    if (write_text_file(out, code) < 0) {
        fprintf(stderr, "StorDerp: cannot write C file '%s'\n", out);
        return 1;
    }
    printf("StorDerp: wrote C source to %s\n", out);
    return 0;
}

/* ---------- C backend build ---------- */

static int try_src_dir(const char *dir, char *out, size_t outsz) {
    char probe[1024];
    snprintf(probe, sizeof(probe), "%s/crt_runtime.c", dir);
    if (file_exists(probe)) {
        snprintf(out, outsz, "%s", dir);
        return 1;
    }
    return 0;
}

static int find_src_dir(const char *argv0, char *out, size_t outsz) {
    const char *env = getenv("STORDERP_HOME");
    if (env && *env) {
        char cand[1024];
        snprintf(cand, sizeof(cand), "%s/src", env);
        if (try_src_dir(cand, out, outsz)) return 1;
    }
    char exe[1024];
    exe[0] = 0;
#ifdef _WIN32
    DWORD len = GetModuleFileNameA(NULL, exe, (DWORD)sizeof(exe));
    if (len == 0 || len >= sizeof(exe)) exe[0] = 0;
#else
    ssize_t len = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (len > 0) exe[len] = 0;
    else exe[0] = 0;
#endif
    if (!exe[0] && argv0) snprintf(exe, sizeof(exe), "%s", argv0);

    char dir[1024];
    snprintf(dir, sizeof(dir), "%s", exe);
    char *slash = strrchr(dir, '/');
#ifdef _WIN32
    char *bslash = strrchr(dir, '\\');
    if (bslash && (!slash || bslash > slash)) slash = bslash;
#endif
    if (slash) {
        *slash = 0;
        char cand[1024];
        snprintf(cand, sizeof(cand), "%s/src", dir);
        if (try_src_dir(cand, out, outsz)) return 1;
        snprintf(cand, sizeof(cand), "%s/../src", dir);
        if (try_src_dir(cand, out, outsz)) return 1;
    }
    if (try_src_dir("src", out, outsz)) return 1;
    return 0;
}

static void default_base_name(const char *input, char *out, size_t outsz) {
    const char *name = input;
    for (const char *p = input; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    snprintf(out, outsz, "%s", name);
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = 0;
}

#ifdef _WIN32
static void to_win_path(char *p) {
    for (; *p; p++) if (*p == '/') *p = '\\';
}
#endif

static int build_executable(const char *c_source, const char *src_dir,
                            const char *out_exe, const char *emit_c_path) {
    char tmp[1024];
#ifdef _WIN32
    char tbase[1024];
    DWORD tl = GetTempPathA((DWORD)sizeof(tbase), tbase);
    if (tl == 0 || tl >= sizeof(tbase)) snprintf(tbase, sizeof(tbase), ".");
    snprintf(tmp, sizeof(tmp), "%sstorderp_build_%d", tbase, (int)_getpid());
#else
    snprintf(tmp, sizeof(tmp), "/tmp/storderp_build_%d", (int)getpid());
#endif
    if (_mkdir(tmp) != 0) {
        fprintf(stderr, "StorDerp: cannot create temporary build directory '%s': %s\n",
                tmp, strerror(errno));
        return 1;
    }

    static const char *runtime_files[] = {
        "common.h", "lexer.h", "parser.h", "bytecode.h", "sdb_stdlib.h",
        "crt_runtime.h", "value.c", "stdlib.c", "crt_runtime.c"
    };
    int nruntime = (int)(sizeof(runtime_files) / sizeof(runtime_files[0]));
    int ok = 0;
    char srcp[1024], dstp[1024];
    for (int i = 0; i < nruntime && ok == 0; i++) {
        snprintf(srcp, sizeof(srcp), "%s/%s", src_dir, runtime_files[i]);
        snprintf(dstp, sizeof(dstp), "%s/%s", tmp, runtime_files[i]);
        if (copy_file(srcp, dstp) < 0) {
            fprintf(stderr, "StorDerp: cannot copy runtime file '%s'\n", srcp);
            ok = 1;
        }
    }
    char gen_path[1024], exe_path[1024];
    snprintf(gen_path, sizeof(gen_path), "%s/main.c", tmp);
    if (ok == 0) {
        if (write_text_file(gen_path, c_source) < 0) {
            fprintf(stderr, "StorDerp: cannot write generated C source\n");
            ok = 1;
        }
    }
#ifdef _WIN32
    snprintf(exe_path, sizeof(exe_path), "%s/prog.exe", tmp);
#else
    snprintf(exe_path, sizeof(exe_path), "%s/prog", tmp);
#endif
    if (ok == 0 && emit_c_path) {
        if (write_text_file(emit_c_path, c_source) < 0) {
            fprintf(stderr, "StorDerp: cannot write C file '%s'\n", emit_c_path);
            ok = 1;
        }
    }
    if (ok == 0) {
        const char *cc = getenv("CC");
        if (!cc || !*cc) cc = "gcc";
        char cmd[4096];
#ifdef _WIN32
        char wtmp[1024];
        snprintf(wtmp, sizeof(wtmp), "%s", tmp);
        to_win_path(wtmp);
        snprintf(cmd, sizeof(cmd),
                 "cd /d \"%s\" && \"%s\" -O2 -std=gnu11 -o prog.exe main.c crt_runtime.c stdlib.c value.c -lm",
                 wtmp, cc);
#else
        snprintf(cmd, sizeof(cmd),
                 "cd \"%s\" && \"%s\" -O2 -std=gnu11 -o prog main.c crt_runtime.c stdlib.c value.c -lm",
                 tmp, cc);
#endif
        int rc = system(cmd);
        if (rc != 0) {
            fprintf(stderr, "StorDerp: C compilation failed (command: %s)\n", cmd);
            fprintf(stderr, "StorDerp: make sure gcc (or %%CC%%) is installed and on PATH\n");
            ok = 1;
        }
    }
    if (ok == 0) {
        if (copy_file(exe_path, out_exe) < 0) {
            fprintf(stderr, "StorDerp: cannot write executable '%s'\n", out_exe);
            ok = 1;
        }
    }

    /* cleanup temporary build directory */
    for (int i = 0; i < nruntime; i++) {
        snprintf(dstp, sizeof(dstp), "%s/%s", tmp, runtime_files[i]);
        remove(dstp);
    }
    remove(gen_path);
    remove(exe_path);
    _rmdir(tmp);

    if (ok) return 1;
    printf("StorDerp: built %s\n", out_exe);
    return 0;
}

static int cmd_compile(const char *path, const char *out_opt,
                       const char *emit_c_path, const char *argv0) {
    int n;
    Stmt **prog = parse_file(path, &n);
    char *c_source = cgen_program(prog, n);

    char src_dir[1024];
    if (!find_src_dir(argv0, src_dir, sizeof(src_dir))) {
        fprintf(stderr, "StorDerp: cannot locate the runtime sources (src directory).\n");
        fprintf(stderr, "StorDerp: set STORDERP_HOME to the StorDerp installation directory.\n");
        return 1;
    }
    char out_exe[1024];
    if (out_opt) {
        snprintf(out_exe, sizeof(out_exe), "%s", out_opt);
    } else {
        char base[512];
        default_base_name(path, base, sizeof(base));
#ifdef _WIN32
        snprintf(out_exe, sizeof(out_exe), "%s.exe", base);
#else
        snprintf(out_exe, sizeof(out_exe), "%s", base);
#endif
    }
    return build_executable(c_source, src_dir, out_exe, emit_c_path);
}

/* ---------- CLI ---------- */

static void print_usage(FILE *f) {
    fprintf(f,
        "StorDerp %s - a small, fast language for sorting and data analysis\n"
        "\n"
        "Usage:\n"
        "  storderp <file.sd>                      compile to bytecode and run (interpreter)\n"
        "  storderp run <file.sd>                  same as above\n"
        "  storderp compile <file.sd> [-o out]     transpile to C, compile with gcc, run natively\n"
        "  storderp bc <file.sd> [-o out.sdbc]     compile and save bytecode (.sdbc, like .pyc)\n"
        "  storderp runbc <file.sdbc>              execute a saved bytecode file\n"
        "  storderp c <file.sd> [-o out.c]         print / save the generated C source\n"
        "  storderp --interpret <file.sd>          alias for 'run'\n"
        "  storderp --compile <file.sd> [-o out]   alias for 'compile'\n"
        "  storderp --emit-bc <file.sd> [-o out]   alias for 'bc'\n"
        "  storderp --version | --help\n"
        "\n"
        "compile options:\n"
        "  -o <path>          output executable path (default: <input name>.exe)\n"
        "  --emit-c <path>    also write the generated C translation unit\n"
        "\n"
        "Environment:\n"
        "  CC                 C compiler used by 'compile' (default: gcc)\n"
        "  STORDERP_HOME      StorDerp installation directory (if src/ is not found)\n",
        STORDERP_VERSION);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage(stderr);
        return 1;
    }
    const char *cmd = argv[1];
    if (strcmp(cmd, "--help") == 0 || strcmp(cmd, "-h") == 0 || strcmp(cmd, "help") == 0) {
        print_usage(stdout);
        return 0;
    }
    if (strcmp(cmd, "--version") == 0 || strcmp(cmd, "-v") == 0) {
        printf("StorDerp %s\n", STORDERP_VERSION);
        return 0;
    }

    const char *mode = NULL;
    int argi = 2;
    if (strcmp(cmd, "run") == 0 || strcmp(cmd, "--interpret") == 0 || strcmp(cmd, "--interp") == 0) mode = "run";
    else if (strcmp(cmd, "compile") == 0 || strcmp(cmd, "--compile") == 0 || strcmp(cmd, "--build") == 0) mode = "compile";
    else if (strcmp(cmd, "bc") == 0 || strcmp(cmd, "--emit-bc") == 0 || strcmp(cmd, "--bytecode") == 0) mode = "bc";
    else if (strcmp(cmd, "runbc") == 0 || strcmp(cmd, "--run-bc") == 0) mode = "runbc";
    else if (strcmp(cmd, "c") == 0 || strcmp(cmd, "--emit-c") == 0) mode = "emitc";
    else if (cmd[0] == '-') {
        fprintf(stderr, "StorDerp: unknown option '%s'\n", cmd);
        print_usage(stderr);
        return 1;
    } else {
        mode = "run";
        argi = 1;
    }

    const char *input = NULL;
    const char *output = NULL;
    const char *emit_c_path = NULL;
    for (int i = argi; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--output") == 0) {
            if (i + 1 >= argc) { fprintf(stderr, "StorDerp: option '%s' needs an argument\n", argv[i]); return 1; }
            output = argv[++i];
        } else if (strcmp(argv[i], "--emit-c") == 0) {
            if (i + 1 >= argc) { fprintf(stderr, "StorDerp: option '--emit-c' needs an argument\n"); return 1; }
            emit_c_path = argv[++i];
        } else if (argv[i][0] == '-' && argv[i][1] != 0) {
            fprintf(stderr, "StorDerp: unknown option '%s'\n", argv[i]);
            return 1;
        } else if (!input) {
            input = argv[i];
        } else {
            fprintf(stderr, "StorDerp: unexpected extra argument '%s'\n", argv[i]);
            return 1;
        }
    }
    if (!input) {
        fprintf(stderr, "StorDerp: no input file given\n");
        return 1;
    }

    if (strcmp(mode, "run") == 0) return cmd_run(input);
    if (strcmp(mode, "runbc") == 0) return cmd_runbc(input);

    char default_out[1024];
    if (strcmp(mode, "bc") == 0) {
        if (!output) {
            char base[512];
            default_base_name(input, base, sizeof(base));
            snprintf(default_out, sizeof(default_out), "%s.sdbc", base);
            output = default_out;
        }
        return cmd_bc(input, output);
    }
    if (strcmp(mode, "emitc") == 0) {
        if (!output) {
            char base[512];
            default_base_name(input, base, sizeof(base));
            snprintf(default_out, sizeof(default_out), "%s.c", base);
            output = default_out;
        }
        return cmd_emit_c(input, output);
    }
    /* compile */
    if (output && emit_c_path == NULL) {
        /* allow: compile file.sd -o out.exe --emit-c out.c, already parsed above */
    }
    return cmd_compile(input, output, emit_c_path, argv[0]);
}
