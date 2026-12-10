#ifndef CITU_COMMON_H
#define CITU_COMMON_H

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

/* ---- Source location (1-based line/col) ---- */
typedef struct SourceLoc {
    const char *file;
    int line;
    int col;
} SourceLoc;

/* ---- Simple arena allocator (Phase 1: declarations only) ---- */
typedef struct Arena {
    char *buf;
    size_t size;
    size_t used;
} Arena;

void arena_init(Arena *a, size_t capacity);
void *arena_alloc(Arena *a, size_t nbytes);
void arena_free_all(Arena *a);

/* ---- Diagnostics ---- */
typedef enum DiagSeverity {
    DIAG_ERROR,
    DIAG_WARNING
} DiagSeverity;

typedef struct Diagnostic {
    DiagSeverity severity;
    SourceLoc loc;
    char *message;
} Diagnostic;

typedef struct DiagList {
    Diagnostic *items;
    size_t count;
    size_t capacity;
} DiagList;

#define DIAG_MAX_ERRORS 20

void diag_list_init(DiagList *list);
void diag_list_push(DiagList *list, DiagSeverity sev, SourceLoc loc, const char *msg);
void diag_add(DiagList *list, DiagSeverity sev, SourceLoc loc, const char *fmt, ...);
void diag_print(const DiagList *list, FILE *out);
void diag_list_free(DiagList *list);
int  diag_error_count(const DiagList *list);

char *xstrdup(Arena *a, const char *s);
char *xstrndup(Arena *a, const char *s, size_t n);

/* ---- Dynamic-array helpers (used by TokenList, DiagList, etc.) ---- */
#define DA_INIT_CAP 16

#define da_grow(list, elem_size)                                               \
    do {                                                                       \
        if ((list)->count >= (list)->capacity) {                               \
            size_t _nc = (list)->capacity ? (list)->capacity * 2 : DA_INIT_CAP; \
            void *_ni = realloc((list)->items, _nc * (elem_size));             \
            if (_ni) {                                                         \
                (list)->items = _ni;                                           \
                (list)->capacity = _nc;                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

#define da_push(list, item)                                                    \
    do {                                                                       \
        da_grow((list), sizeof(*(list)->items));                               \
        (list)->items[(list)->count++] = (item);                               \
    } while (0)

#endif /* CITU_COMMON_H */
