#include "ast.h"
#include "ast_print.h"
#include "backend_x64.h"
#include "codegen.h"
#include "common.h"
#include "ir.h"
#include "lexer.h"
#include "opt1.h"
#include "opt2.h"
#include "parser.h"
#include "semantic.h"
#include "symtab.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define mk_dir(path) _mkdir(path)
#else
#include <sys/stat.h>
#define mk_dir(path) mkdir((path), 0755)
#endif

static void usage(const char *argv0) {
    fprintf(stderr,
            "Usage: %s <file.citu> [--emit-tokens] [--emit-ast] "
            "[--emit-sym] [--emit-typed-ast] [--emit-tac] [--emit-opt1] "
            "[--emit-opt2] [--emit-report] [--emit-asm] [--build] "
            "[-o <exe>] [-O1] [-O2] [--keep-temps] [--out-dir <dir>]\n",
            argv0);
}

static char *read_file(const char *path, int *err) {
    FILE *f = fopen(path, "rb");
    long sz;
    char *buf;
    size_t nread;
    *err = 0;
    if (!f) { *err = 1; return NULL; }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); *err = 1; return NULL; }
    sz = ftell(f);
    if (sz < 0) { fclose(f); *err = 1; return NULL; }
    rewind(f);
    buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); *err = 1; return NULL; }
    nread = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[nread] = '\0';
    return buf;
}

static void basename_no_ext(const char *path, char *out, size_t out_sz) {
    const char *base = path;
    const char *p;
    const char *dot;
    for (p = path; *p; p++) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }
    dot = strrchr(base, '.');
    if (dot && dot > base) {
        size_t n = (size_t)(dot - base);
        if (n >= out_sz) n = out_sz - 1;
        memcpy(out, base, n);
        out[n] = '\0';
    } else {
        strncpy(out, base, out_sz - 1);
        out[out_sz - 1] = '\0';
    }
}

static int ensure_dir(const char *dir) {
    (void)mk_dir(dir);
    return 0;
}

static int diag_warning_count(const DiagList *list) {
    size_t i;
    int n = 0;
    for (i = 0; i < list->count; i++) {
        if (list->items[i].severity == DIAG_WARNING) n++;
    }
    return n;
}

static int count_instrs(const TacProgram *prog) {
    int i, n = 0;
    for (i = 0; i < prog->func_count; i++)
        n += prog->funcs[i].instr_count;
    return n;
}

static int run_cmd(const char *cmd) {
    int rc;
    printf("%s\n", cmd);
    fflush(stdout);
    rc = system(cmd);
    return rc;
}

static int assemble_and_link(const char *asm_path, const char *obj_path,
                             const char *exe_path, int keep_temps) {
    char cmd[1024];
    int rc;

    snprintf(cmd, sizeof(cmd), "nasm -f win64 \"%s\" -o \"%s\"",
             asm_path, obj_path);
    rc = run_cmd(cmd);
    if (rc != 0) {
        fprintf(stderr,
                "error: nasm failed (exit %d). "
                "If nasm is missing, install it and add it to PATH.\n", rc);
        return 1;
    }

    snprintf(cmd, sizeof(cmd), "gcc \"%s\" -o \"%s\"", obj_path, exe_path);
    rc = run_cmd(cmd);
    if (rc != 0) {
        fprintf(stderr,
                "error: gcc link failed (exit %d). "
                "If gcc is missing, install MinGW-w64 and add it to PATH.\n",
                rc);
        return 1;
    }

    if (!keep_temps)
        remove(obj_path);

    printf("OK: built %s\n", exe_path);
    return 0;
}

int main(int argc, char **argv) {
    const char *input = NULL;
    const char *out_dir = "out";
    const char *exe_out = NULL;
    int emit_tokens = 0, emit_ast = 0, emit_sym = 0, emit_typed = 0;
    int emit_tac = 0, emit_opt1 = 0, emit_opt2 = 0, emit_report = 0;
    int emit_asm = 0, do_build = 0, keep_temps = 0;
    int do_opt1 = 0, do_opt2 = 0, flag_o1 = 0, flag_o2 = 0;
    int i, read_err = 0, errors, warnings;
    char *source;
    Arena arena;
    DiagList diags;
    TokenList tokens;
    SymbolTable symtab;
    TacProgram tac;
    OptStats stats1;
    OptReport report;
    Node *ast = NULL;
    char base[256], path_buf[512], asm_path[512], obj_path[512], exe_path[512];
    int any_emit;
    int instr_orig = 0;
    int build_rc = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--emit-tokens") == 0) emit_tokens = 1;
        else if (strcmp(argv[i], "--emit-ast") == 0) emit_ast = 1;
        else if (strcmp(argv[i], "--emit-sym") == 0) emit_sym = 1;
        else if (strcmp(argv[i], "--emit-typed-ast") == 0) emit_typed = 1;
        else if (strcmp(argv[i], "--emit-tac") == 0) emit_tac = 1;
        else if (strcmp(argv[i], "--emit-opt1") == 0) {
            emit_opt1 = 1;
            do_opt1 = 1;
        } else if (strcmp(argv[i], "--emit-opt2") == 0) {
            emit_opt2 = 1;
            do_opt2 = 1;
            do_opt1 = 1;
        } else if (strcmp(argv[i], "--emit-report") == 0) {
            emit_report = 1;
            do_opt2 = 1;
            do_opt1 = 1;
        } else if (strcmp(argv[i], "--emit-asm") == 0) {
            emit_asm = 1;
        } else if (strcmp(argv[i], "--build") == 0) {
            do_build = 1;
            emit_asm = 1;
        } else if (strcmp(argv[i], "--keep-temps") == 0) {
            keep_temps = 1;
        } else if (strcmp(argv[i], "-o") == 0) {
            if (i + 1 >= argc) { usage(argv[0]); return 2; }
            exe_out = argv[++i];
            do_build = 1;
            emit_asm = 1;
        } else if (strcmp(argv[i], "-O1") == 0) {
            do_opt1 = 1;
            flag_o1 = 1;
        } else if (strcmp(argv[i], "-O2") == 0) {
            do_opt1 = 1;
            do_opt2 = 1;
            flag_o2 = 1;
        } else if (strcmp(argv[i], "--out-dir") == 0) {
            if (i + 1 >= argc) { usage(argv[0]); return 2; }
            out_dir = argv[++i];
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "error: unknown flag '%s'\n", argv[i]);
            usage(argv[0]);
            return 2;
        } else if (!input) {
            input = argv[i];
        } else {
            fprintf(stderr, "error: unexpected argument '%s'\n", argv[i]);
            usage(argv[0]);
            return 2;
        }
    }

    if (!input) { usage(argv[0]); return 2; }

    source = read_file(input, &read_err);
    if (!source) {
        fprintf(stderr, "error: cannot read file '%s'\n", input);
        return 2;
    }

    arena_init(&arena, 512 * 1024);
    diag_list_init(&diags);
    token_list_init(&tokens);
    symtab_init(&symtab, &arena);
    tac_program_init(&tac);
    opt_report_init(&report);

    lexer_tokenize(source, input, &arena, &tokens, &diags);

    if (diag_error_count(&diags) == 0)
        ast = parser_parse(&tokens, &arena, &diags);

    if (diag_error_count(&diags) == 0 && ast)
        (void)semantic_analyze(ast, &arena, &symtab, &diags);

    if (diag_error_count(&diags) == 0 && ast)
        codegen_generate(ast, &arena, &tac);

    errors = diag_error_count(&diags);
    warnings = diag_warning_count(&diags);
    diag_print(&diags, stderr);

    ensure_dir(out_dir);
    basename_no_ext(input, base, sizeof(base));
    {
        const char *slash = strrchr(input, '/');
        const char *bslash = strrchr(input, '\\');
        const char *bn = input;
        if (slash && slash + 1 > bn) bn = slash + 1;
        if (bslash && bslash + 1 > bn) bn = bslash + 1;
        snprintf(report.file, sizeof(report.file), "%s", bn);
    }

    if (emit_tokens) {
        FILE *f;
        snprintf(path_buf, sizeof(path_buf), "%s/%s.tokens", out_dir, base);
        f = fopen(path_buf, "w");
        if (!f) { fprintf(stderr, "error: cannot write '%s'\n", path_buf); return 2; }
        lexer_write_tokens(&tokens, f);
        fclose(f);
    }

    if (errors == 0 && ast) {
        if (emit_ast) {
            FILE *f;
            snprintf(path_buf, sizeof(path_buf), "%s/%s.ast.txt", out_dir, base);
            f = fopen(path_buf, "w");
            if (!f) { fprintf(stderr, "error: cannot write '%s'\n", path_buf); return 2; }
            ast_write_text(ast, f);
            fclose(f);
        }
        if (emit_sym) {
            FILE *f;
            snprintf(path_buf, sizeof(path_buf), "%s/%s.sym.txt", out_dir, base);
            f = fopen(path_buf, "w");
            if (!f) { fprintf(stderr, "error: cannot write '%s'\n", path_buf); return 2; }
            symtab_dump(&symtab, f);
            fclose(f);
        }
        if (emit_typed) {
            FILE *f;
            snprintf(path_buf, sizeof(path_buf), "%s/%s.ast.typed.txt", out_dir, base);
            f = fopen(path_buf, "w");
            if (!f) { fprintf(stderr, "error: cannot write '%s'\n", path_buf); return 2; }
            ast_write_typed_text(ast, f);
            fclose(f);
        }

        instr_orig = count_instrs(&tac);
        report.instr_orig = instr_orig;

        if (emit_tac) {
            FILE *f;
            snprintf(path_buf, sizeof(path_buf), "%s/%s.tac", out_dir, base);
            f = fopen(path_buf, "w");
            if (!f) { fprintf(stderr, "error: cannot write '%s'\n", path_buf); return 2; }
            tac_write_text(&tac, f);
            fclose(f);
        }

        if (do_opt1) {
            opt1_run(&tac, &stats1);
            report.instr_after_opt1 = count_instrs(&tac);
            report.folded += stats1.folded;
            report.algebra += stats1.algebra;
            report.merged += stats1.merged;
            report.jumps_removed += stats1.jumps_removed;
            if (flag_o1 && !flag_o2) {
                printf("opt1: folded %d, algebra %d, merged temps %d, "
                       "jumps removed %d, unreachable %d, labels removed %d\n",
                       stats1.folded, stats1.algebra, stats1.merged,
                       stats1.jumps_removed, stats1.unreachable,
                       stats1.labels_removed);
            }
        }

        if (emit_opt1) {
            FILE *f;
            snprintf(path_buf, sizeof(path_buf), "%s/%s.opt1.tac", out_dir, base);
            f = fopen(path_buf, "w");
            if (!f) { fprintf(stderr, "error: cannot write '%s'\n", path_buf); return 2; }
            tac_write_opt1_text(&tac, f);
            fclose(f);
        }

        if (do_opt2) {
            opt2_run(&tac, &report);
            if (flag_o2)
                printf("opt2: %d -> %d instructions\n",
                       report.instr_orig, report.instr_final);
        }

        if (emit_opt2) {
            FILE *f;
            snprintf(path_buf, sizeof(path_buf), "%s/%s.opt2.tac", out_dir, base);
            f = fopen(path_buf, "w");
            if (!f) { fprintf(stderr, "error: cannot write '%s'\n", path_buf); return 2; }
            tac_write_opt2_text(&tac, f);
            fclose(f);
        }

        if (emit_report) {
            FILE *f;
            snprintf(path_buf, sizeof(path_buf), "%s/%s.opt.report.txt",
                     out_dir, base);
            f = fopen(path_buf, "w");
            if (!f) { fprintf(stderr, "error: cannot write '%s'\n", path_buf); return 2; }
            opt_report_write(&report, f);
            fclose(f);
        }

        if (emit_asm || do_build) {
            FILE *f;
            snprintf(asm_path, sizeof(asm_path), "%s/%s.asm", out_dir, base);
            f = fopen(asm_path, "w");
            if (!f) {
                fprintf(stderr, "error: cannot write '%s'\n", asm_path);
                return 2;
            }
            backend_generate(&tac, f);
            fclose(f);
        }

        if (do_build) {
            snprintf(obj_path, sizeof(obj_path), "%s/%s.obj", out_dir, base);
            if (exe_out)
                snprintf(exe_path, sizeof(exe_path), "%s", exe_out);
            else
                snprintf(exe_path, sizeof(exe_path), "%s/%s.exe", out_dir, base);
            build_rc = assemble_and_link(asm_path, obj_path, exe_path,
                                         keep_temps);
        }
    }

    if (errors > 0) {
        fprintf(stderr, "%d error(s)\n", errors);
        free(source); token_list_free(&tokens); diag_list_free(&diags);
        tac_program_free(&tac); opt_report_free(&report);
        arena_free_all(&arena);
        return 1;
    }

    any_emit = emit_tokens || emit_ast || emit_sym || emit_typed ||
               emit_tac || emit_opt1 || emit_opt2 || emit_report ||
               emit_asm || do_build;
    if (!any_emit) {
        if (warnings > 0)
            printf("OK: %s compiled to TAC (%d warning(s))\n", input, warnings);
        else
            printf("OK: %s compiled to TAC\n", input);
    }

    free(source);
    token_list_free(&tokens);
    diag_list_free(&diags);
    tac_program_free(&tac);
    opt_report_free(&report);
    arena_free_all(&arena);
    return build_rc ? 1 : 0;
}
