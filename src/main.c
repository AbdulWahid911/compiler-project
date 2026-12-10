#include "ast.h"
#include "ast_print.h"
#include "common.h"
#include "lexer.h"
#include "parser.h"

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
            "Usage: %s <file.citu> [--emit-tokens] [--emit-ast] [--out-dir <dir>]\n",
            argv0);
}

static char *read_file(const char *path, int *err) {
    FILE *f = fopen(path, "rb");
    long sz;
    char *buf;
    size_t nread;
    *err = 0;
    if (!f) {
        *err = 1;
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        *err = 1;
        return NULL;
    }
    sz = ftell(f);
    if (sz < 0) {
        fclose(f);
        *err = 1;
        return NULL;
    }
    rewind(f);
    buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        *err = 1;
        return NULL;
    }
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
    /* Best-effort create; ignore failure if it already exists. */
    if (mk_dir(dir) != 0) {
        /* may already exist */
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *input = NULL;
    const char *out_dir = "out";
    int emit_tokens = 0;
    int emit_ast = 0;
    int i;
    int read_err = 0;
    char *source;
    Arena arena;
    DiagList diags;
    TokenList tokens;
    Node *ast;
    char base[256];
    char path_buf[512];
    int errors;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--emit-tokens") == 0) {
            emit_tokens = 1;
        } else if (strcmp(argv[i], "--emit-ast") == 0) {
            emit_ast = 1;
        } else if (strcmp(argv[i], "--out-dir") == 0) {
            if (i + 1 >= argc) {
                usage(argv[0]);
                return 2;
            }
            out_dir = argv[++i];
        } else if (strcmp(argv[i], "--emit-tac") == 0 ||
                   strcmp(argv[i], "-O1") == 0 ||
                   strcmp(argv[i], "-O2") == 0 ||
                   strcmp(argv[i], "-o") == 0) {
            fprintf(stderr, "error: flag '%s' is not implemented yet (Phase 2)\n",
                    argv[i]);
            return 2;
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

    if (!input) {
        usage(argv[0]);
        return 2;
    }

    source = read_file(input, &read_err);
    if (!source) {
        fprintf(stderr, "error: cannot read file '%s'\n", input);
        return 2;
    }

    arena_init(&arena, 256 * 1024);
    diag_list_init(&diags);
    token_list_init(&tokens);

    lexer_tokenize(source, input, &arena, &tokens, &diags);

    if (diag_error_count(&diags) == 0) {
        ast = parser_parse(&tokens, &arena, &diags);
    } else {
        ast = NULL;
    }

    errors = diag_error_count(&diags);
    diag_print(&diags, stderr);

    ensure_dir(out_dir);
    basename_no_ext(input, base, sizeof(base));

    if (emit_tokens) {
        FILE *f;
        snprintf(path_buf, sizeof(path_buf), "%s/%s.tokens", out_dir, base);
        f = fopen(path_buf, "w");
        if (!f) {
            fprintf(stderr, "error: cannot write '%s'\n", path_buf);
            free(source);
            token_list_free(&tokens);
            diag_list_free(&diags);
            arena_free_all(&arena);
            return 2;
        }
        lexer_write_tokens(&tokens, f);
        fclose(f);
    }

    if (emit_ast) {
        if (errors > 0 || !ast) {
            /* Spec: if any error diagnostics exist, AST is not written. */
        } else {
            FILE *f;
            snprintf(path_buf, sizeof(path_buf), "%s/%s.ast.txt", out_dir, base);
            f = fopen(path_buf, "w");
            if (!f) {
                fprintf(stderr, "error: cannot write '%s'\n", path_buf);
                free(source);
                token_list_free(&tokens);
                diag_list_free(&diags);
                arena_free_all(&arena);
                return 2;
            }
            ast_write_text(ast, f);
            fclose(f);
        }
    }

    if (errors > 0) {
        fprintf(stderr, "%d error(s)\n", errors);
        free(source);
        token_list_free(&tokens);
        diag_list_free(&diags);
        arena_free_all(&arena);
        return 1;
    }

    if (!emit_tokens && !emit_ast) {
        printf("OK: parsed %s\n", input);
    }

    free(source);
    token_list_free(&tokens);
    diag_list_free(&diags);
    arena_free_all(&arena);
    return 0;
}
