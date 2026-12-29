// SPDX-License-Identifier: Apache-2.0
/* shakti/src/shakti.h — language/runtime public header (generated) */
#ifndef SHAKTI_H
#define SHAKTI_H
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <limits.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#if defined(_WIN32) && !defined(_USE_MATH_DEFINES)
#define _USE_MATH_DEFINES 1
#endif
#include <math.h>
#include <ctype.h>
#include "a.h"

/* 1 when a float truncates to a C int: not NaN, not an infinity, and inside int's range */
static inline int float_fits_int(double d) { return d > INT_MIN - 1.0 && d < INT_MAX + 1.0; }
/* Defined conversion: 0 when d is NaN, infinite, or outside int. */
static inline int float_as_int(double d, int *out) {
    if (!out || !float_fits_int(d)) return 0;
    *out = (int)d;
    return 1;
}
/* d with a NaN's sign bit cleared, for writing as text: glibc writes "-nan" for a NaN with it set
 * (as 0 * inf makes on x86-64, or -float("nan")), other C libraries "nan" */
static inline double nan_unsigned(double d) { return isnan(d) ? fabs(d) : d; }

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MAX_FN
#define MAX_FN 4096
#endif
#define SHAKTI_INDENT_STACK 256
#define SHAKTI_TOKEN_TEXT 8192

typedef struct Node Node;
typedef struct Env Env;
typedef struct V V;
typedef struct LexChunk LexChunk;

typedef struct {
    int type;
    int line;
    int64_t ival;
    double fval;
    const char *sval;
} Token;

typedef struct Lexer {
    const char *src;
    size_t len, pos;
    int line;
    int at_line_start;
    int indent_stack[SHAKTI_INDENT_STACK];
    int indent_top;
    int paren_depth;
    int parse_depth;
    int emit_newline;
    int pending_dedents;
    int has_peek;
    int failed;
    char error[128];
    Token peek;
    /* 1 after a noun/literal/closer: next '-' before a digit is subtract, not sign. */
    int noun_pos;
    LexChunk *chunk;
    char *text;
} Lexer;

typedef struct {
    LexChunk *chunk;
    size_t used;
} LexMark;

struct Node {
    int type;
    char *sval;
    int64_t ival;
    int64_t j;
    double fval;
    int op;
    Node **ch;
    int nch;
    int ch_cap;
    int fn_ast_i;
    int fn_detached; /* tree has abandoned this node to the function slot */
};

enum {
    ENV_BIND_USER = 0,
    ENV_BIND_IMPORT = 1,
    ENV_BIND_INTERNAL = 2,
    ENV_BIND_GLOBAL = 3 /* this frame's slot is a `global` mark; the value lives in the root */
};

struct Env {
    int rc;
    int cap, len;
    int cand;  /* 1 + its index in the collector's list of candidates, 0, or -1: never freed (env.c) */
    char **names;
    V **vals;
    uint32_t *hashes;
    uint8_t *kinds;
    Env *parent;
};

/* Buffer ownership for vector/matrix payloads (J/F/B). */
enum {
    V_OWNER_MALLOC = 0,   /* free() buffers in v_free (default) */
    V_OWNER_MAP_ALIAS,    /* buffers alias an IefsMapRegion; munmap via map_reg */
    V_OWNER_TABLE,        /* malloc-owned table column; append, pop and del refuse */
    V_OWNER_MODULE        /* dict whose map_reg is the Env* its functions close over */
};

/* Tagged-union value: common fields on every V; payload exclusive by ->t.
 *
 * Coexistence (must NOT share storage):
 *   - j vs _ht_cap: scalars/fn/input use j; vec/mat/list/dict/table use _ht_cap.
 *   - T_INPUT uses j (mode) and s (prompt) together.
 *   - T_SUBPROCESS uses j (PTY fd), n (pid, then 0/-1 after wait), bits (exit/signal).
 *   - T_FN uses j (body AST index) and params/defaults/closure together.
 *     Builtin wrappers (n == -1) store the name in s instead of params.
 *   - bits, owner_kind, map_reg apply across numeric/buffer types.
 *   - J/F/B stay distinct so a vec may hold a wide pointer and a packed B.
 */
struct V {
    int t;
    int rc;
    int64_t n;
    int bits;         /* lane width: bool=1; char=8; int/float 64 */
    unsigned owner_kind : 7; /* V_OWNER_* */
    unsigned mapped_col : 1; /* a table column whose buffers are mapped; V_OWNER_TABLE once copied */
    unsigned held : 24;      /* holds among rc (shakti_hold) */
    union {
        int64_t j;        /* bool/int/char scalar; date/time; T_INPUT mode; T_FN body idx; T_SUBPROCESS fd */
        uint32_t _ht_cap; /* vec capacity / matrix cols / list cap / dict hashtable cap */
    };
    void *map_reg;    /* IefsMapRegion* when V_OWNER_MAP_ALIAS */
    union {
        double f;                                         /* T_FLOAT */
        char *s;                                          /* T_STR / T_ERR / T_INPUT prompt; T_FN builtin name */
        struct { int64_t *J; double *F; unsigned char *B; }; /* vec/mat */
        V **L;                                            /* T_LIST */
        struct { V *keys, *vals; uint32_t *_ht; };        /* T_DICT / T_TABLE */
        struct { V *params, *defaults; Env *closure; };   /* T_FN */
    };
};
#if UINTPTR_MAX == UINT64_MAX
_Static_assert(sizeof(struct V) == 64, "struct V must stay 64 bytes");
#endif

enum {
    T_FSTR_ = 0,
    T_DEDENT_ = 1,
    T_NEWLINE_ = 2,
    T_INDENT_ = 3,
    T_EOF_ = 4,
    T_STR_ = 5,
    T_DATETIME_ = 6,
    T_INT_ = 7,
    T_FLOAT_ = 8,
    T_NAME_ = 9,
    T_DEF_ = 10,
    T_RETURN_ = 11,
    T_IF_ = 12,
    T_ELIF_ = 13,
    T_ELSE_ = 14,
    T_WHILE_ = 15,
    T_FOR_ = 16,
    T_IN_ = 17,
    T_BREAK_ = 18,
    T_CONTINUE_ = 19,
    T_AND_ = 20,
    T_OR_ = 21,
    T_NOT_ = 22,
    T_TRUE_ = 23,
    T_FALSE_ = 24,
    T_NONE_ = 25,
    T_IMPORT_ = 26,
    T_TRY_ = 27,
    T_EXCEPT_ = 28,
    T_FINALLY_ = 29,
    T_AS_ = 30,
    T_LAMBDA_ = 31,
    T_PASS_ = 32,
    T_CLASS_ = 33,
    T_GLOBAL_ = 34,
    T_DEL_ = 35,
    T_RAISE_ = 36,
    T_WITH_ = 37,
    T_YIELD_ = 38,
    T_SELECT_ = 39,
    T_UPDATE_ = 40,
    T_DELETE_ = 41,
    T_BY_ = 42,
    T_FROM_ = 43,
    T_WHERE_ = 44,
    T_CREATE_ = 45,
    T_INSERT_ = 46,
    T_INTO_ = 47,
    T_VALUES_ = 48,
    T_JOIN_ = 49,
    T_ON_ = 50,
    T_PLUSEQ_ = 51,
    T_PLUS_ = 52,
    T_MINUSEQ_ = 53,
    T_MINUS_ = 54,
    T_DSTAR_ = 55,
    T_STAREQ_ = 56,
    T_STAR_ = 57,
    T_DSLASH_ = 58,
    T_SLASHEQ_ = 59,
    T_SLASH_ = 60,
    T_PERCENT_ = 61,
    T_EQ_ = 62,
    T_NE_ = 63,
    T_LE_ = 64,
    T_LT_ = 65,
    T_GE_ = 66,
    T_GT_ = 67,
    T_LPAREN_ = 68,
    T_RPAREN_ = 69,
    T_LBRACKET_ = 70,
    T_RBRACKET_ = 71,
    T_LBRACE_ = 72,
    T_RBRACE_ = 73,
    T_COMMA_ = 74,
    T_COLON_ = 75,
    T_DOT_ = 76,
    T_SEMI_ = 77,
    T_AT_ = 78,
    T_UNION_ = 79,
    T_OUTER_ = 80,
    T_CHARZ_ = 81,
    T_CVECZ_ = 82,  /* 0x / 0c even hex → list[char] blob */
    T_DSLASHEQ_ = 83, /* //= or //: */
    T_PERCENTEQ_ = 84, /* %= or %: */
    T_DSTAREQ_ = 85, /* **= or **: */
    T_LEFT_ = 86,
    T_ASOF_ = 87,
    T_ORDER_ = 88,
    T_LIMIT_ = 89,
    T_ASC_ = 90,
    T_DESC_ = 91,
};

enum {
    T_NIL = 0,
    T_BOOL = 1,
    T_INT = 2,
    T_FLOAT = 3,
    T_CHAR = 4,
    T_STR = 5,
    T_DATE = 6,
    T_ERR = 7,
    /* vecs together: IVEC first, LIST last so T_IVEC..T_LIST includes cvec */
    T_IVEC = 8,
    T_FVEC = 9,
    T_CVEC = 10,
    T_BVEC = 11,
    T_LIST = 12,
    T_DICT = 13,
    T_TABLE = 14,
    T_FN = 15,
    T_DATETIME = 16,
    T_TIME = 17,
    T_INPUT = 18,
    T_SUBPROCESS = 19,
    /* mats together: IMAT first, BMAT last so T_IMAT..T_BMAT includes cmat */
    T_IMAT = 20,
    T_FMAT = 21,
    T_CMAT = 22,
    T_BMAT = 23,
};

enum {
    N_ASSIGN = 0,
    N_AUGASSIGN = 1,
    N_BINOP = 2,
    N_BLOCK = 3,
    N_BOOL = 4,
    N_BREAK = 5,
    N_CALL = 6,
    N_CLASS = 7,
    N_CMP = 8,
    N_CONTINUE = 9,
    N_CREATE_TABLE = 10,
    N_DATETIME = 11,
    N_DEF = 12,
    N_DEL = 13,
    N_DELETE = 14,
    N_DICT = 15,
    N_DOT = 16,
    N_FLOAT = 17,
    N_FOR = 18,
    N_FSTRING = 19,
    N_GLOBAL = 20,
    N_IF = 21,
    N_IMPORT = 22,
    N_INDEX = 23,
    N_INSERT = 24,
    N_INT = 25,
    N_JOIN = 26,
    N_KWARG = 27,
    N_LAMBDA = 28,
    N_LIST = 29,
    N_NAME = 30,
    N_NONE = 31,
    N_PASS = 32,
    N_RAISE = 33,
    N_RETURN = 34,
    N_SELECT = 35,
    N_SLICE = 36,
    N_STR = 37,
    N_TRY = 38,
    N_UNOP = 39,
    N_UPDATE = 40,
    N_WHILE = 41,
    N_WITH = 42,
    N_EACH = 43,
    N_UNION_JOIN = 44,
    N_OUTER_JOIN = 45,
    N_CHARS = 46,
    N_CVECS = 47,  /* 0xHHHH… / 0cHHHH… even-length hex → list[char] */
    N_ASOF_JOIN = 48,
};

enum {
    OP_ADD = 0,
    OP_AND = 1,
    OP_DIV = 2,
    OP_EQ = 3,
    OP_FLOORDIV = 4,
    OP_GE = 5,
    OP_GT = 6,
    OP_IN = 7,
    OP_LE = 8,
    OP_LT = 9,
    OP_MOD = 10,
    OP_MUL = 11,
    OP_NE = 12,
    OP_NEG = 13,
    OP_NOT = 14,
    OP_NOT_IN = 15,
    OP_OR = 16,
    OP_POW = 17,
    OP_SUB = 18,
    OP_MATMUL = 19,  /* reserved; '@' parses as N_EACH */
    OP_ASOF_COMMA = 20,
};

void lex_init(Lexer *l, const char *src);
void lex_free(Lexer *l);
LexMark lex_mark(const Lexer *l);
void lex_release(Lexer *l, LexMark m);
Token lex_next(Lexer *l);
Token lex_peek(Lexer *l);
Node *node_new(int type);
void node_add(Node *n, Node *child);
void node_free(Node *n);
V *v_nil(void);
V *v_bool(int b);
V *v_int(int64_t j);
V *v_float(double f);
V *v_str(const char *s);
V *v_str_take(char *s);
V *v_date(int64_t utc_midnight_ms);
V *v_time(int64_t ms_since_midnight);
V *v_err(const char *s);
V *v_errf(const char *fmt, ...);
V *v_ivec(int64_t n);
V *v_fvec(int64_t n);
V *v_bvec(int64_t n);
V *v_cvec(int64_t n);
V *v_char(unsigned char b);
V *v_subprocess(int fd, int64_t pid);
V *v_imat(int64_t rows, int64_t cols);
V *v_fmat(int64_t rows, int64_t cols);
V *v_bmat(int64_t rows, int64_t cols);
V *v_cmat(int64_t rows, int64_t cols);
static inline int64_t mat_cols(V *m) { return (int64_t)m->_ht_cap; }
static inline int64_t mat_idx(V *m, int64_t r, int64_t c) { return r * mat_cols(m) + c; }
static inline int is_vec_t(int t) {
    return t == T_IVEC || t == T_FVEC || t == T_BVEC || t == T_CVEC;
}
static inline int is_mat_t(int t) {
    return t == T_IMAT || t == T_FMAT || t == T_BMAT || t == T_CMAT;
}
/* A timeout in ms from an int or a float into *ms: NaN, or a timeout no int holds, is -1 and waits
   without limit, as a negative one does. 0, or -1 when v is not a number. */
static inline int timeout_ms_arg(const V *v, int *ms) {
    if (v->t == T_INT) *ms = v->j >= INT_MIN && v->j <= INT_MAX ? (int)v->j : -1;
    else if (v->t == T_FLOAT) *ms = float_fits_int(v->f) ? (int)v->f : -1;
    else return -1;
    return 0;
}
V *mat_matmul(V *a, V *b);
V *v_mat_row(V *m, int64_t row);
V *v_list(int64_t n);
/* NULL when n is out of range or the pointer array cannot be allocated. */
V *v_list_try(int64_t n);
void v_specialize(V *v);
void v_list_append(V *v, V *item);
/* If *p is a shared list, replace it with a shallow clone and drop our ref. */
void v_list_unshare(V **p);
void v_list_append_own(V *v, V *item);
V *v_dict(V *keys, V *vals);
V *v_dict_empty(void);
V *v_dict_own(V *keys, V *vals);
V *v_table(V *cols, V *data);
V *v_table_own(V *cols, V *data);
void v_dict_put(V *d, const char *key, V *val);
V *v_fn(V *params, V *defaults, Node *body_ast, Env *closure);
V *v_datetime(int64_t ms_utc);
V *v_ref(V *v);
void v_free(V *v);
/* A hold: a reference kept while user code runs (an insert's table while its values run, x while
 * e runs in x += e, a table's column while each walks it), which no choice made by a count (copy
 * or change in place, "shared list") counts: those use shakti_count. shakti_unhold ends the hold;
 * the caller still has its reference to let go of. */
static inline V *shakti_hold(V *v) { v->rc++; v->held++; return v; }
static inline void shakti_unhold(V *v) { v->held--; }
static inline int shakti_count(const V *v) { return v->rc - (int)v->held; }
V *v_copy(V *v);
void v_print(V *v, int nl);
char *v_repr(V *v);
char *v_to_str(V *v);
Env *env_new(Env *parent);
void env_set(Env *e, const char *name, V *val);
int env_del(Env *e, const char *name);
void env_set_kind(Env *e, const char *name, V *val, unsigned kind);
int env_slot_listed(const Env *e, int i);
void env_set_local(Env *e, const char *name, V *val);
V *env_get(Env *e, const char *name);
V *env_get_here(Env *e, const char *name);
/* where name is in e->names (not in a parent), or -1 */
int env_index_here(Env *e, const char *name);
void shakti_clear_flow(void);
void env_ref(Env *e);
void env_free(Env *e);
extern Node *fn_ast[MAX_FN];
extern int fn_ast_n;
extern int g_returning;
extern int g_breaking;
extern int g_continuing;
extern int g_error;
extern V *g_retval;
extern V *g_error_val;
int fn_ast_store(Node *n);
void fn_ast_release(int idx);
V *col_get(V *col, int64_t row);
/* A value installed as a table column, malloc-owned or mapped. append, pop and del then refuse. */
void v_mark_table_col(V *c);
int v_is_table_col(const V *c);
V *col_copy(V *col);
V *table_copy_cols(V *t);
V *table_row(V *t, int64_t row);
void v_dict_set(V *d, const char *key, V *val);
V *v_dict_get(V *d, const char *key);
int v_dict_delete_at(V *d, int64_t idx);
/* Position of key k in d, or -1: a string key matches by text, any other by `=`. */
int64_t v_dict_index(V *d, V *k);
/* The value under key k (borrowed), or NULL: a string key matches by text, any other by `=`. */
V *v_dict_find(V *d, V *k);
/* Set key k to val, matching k as v_dict_find does; a new key is added at the end. */
void v_dict_set_key(V *d, V *k, V *val);
int env_save(Env *e, const char *path);
int env_load(Env *e, const char *path);
int shakti_parse_datetime_ms(const char *s, int64_t *out_ms);
void shakti_format_datetime_ms(int64_t ms, char *buf, size_t cap);
int shakti_parse_date_ymd(const char *s, int64_t *out_ms);
void shakti_format_date_ms(int64_t utc_midnight_ms, char *buf, size_t cap);
void shakti_format_time_ms(int64_t ms_in_day, char *buf, size_t cap);
const char *type_name(int t);
V *vec_cmp(V *a, V *b, int op);
/* Per-item compare of two equal-length lists or vectors, or NULL when that does not apply.
   vec_cmp stays a single bool, for dict keys, joins, `in`, and min/max. */
V *vec_zip_cmp(V *a, V *b, int op);
int nums_have_num(V *a, V *b);
int nums_have_row(V *m, V *a);
Node *parse(const char *src);
int shakti_parse_check(const char *src, char *err, size_t errcap);
int shakti_parse_errors(void);
V *eval(Node *n, Env *e);
/* Evaluate a user-function body with interpreter call-depth accounting. */
V *eval_fn(Node *body, Env *e);
/* Note the calling thread's C stack for eval_fn's guard; shakti_lang_main calls it first. */
void shakti_stack_start(void);
int shakti_lang_main(int argc, char **argv);
V *table_load(const char *path, V *columns_opt, V *schema_opt);
int table_save(V *table, const char *path);
/* Materialize MAP_ALIAS payloads before in-place mutation. 0 ok, -1 OOM. */
int v_ensure_writable(V *v);
V *method_call(V *obj, const char *method, V **args, int nargs, Env *e);
V *builtin_call(const char *name, V **args, int nargs, V **kwn, V **kwv, int nkw, Env *e);
/* A full-height column from a select or update expression. A vector, list or matrix must have
 * nrows items (op: column length mismatch otherwise). Anything else is one value repeated
 * nrows times, each row its own copy. */
V *sql_column_value(V *val, int64_t nrows, const char *op);
/* where as a bool mask of tbl's height, or an error value. */
V *sql_where_mask(V *tbl, V *where);
/* Sort tbl by col (NULL keeps the current order) and keep the first limit rows when has_limit. */
V *table_order_limit(V *tbl, const char *col, int desc, int has_limit, int64_t limit);
/* The column an update stores for this assignment: current is the previous column, or NULL when
 * the name is new. mask is a list[bool] of that height. */
V *sql_assign_stored(V *current, V *rhs, V *mask, const char *name, int64_t nrows);
V *table_sql_select(V *from, V *cols, V *by, V *where);
V *table_sql_update(V *from, V *cols, V *where);
V *table_sql_delete(V *from, V *cols, V *where);
V *table_sql_create_table(V *name, V *cols);
V *table_sql_insert(V *table, V *cols, V *vals);
V *table_sql_join(V *left, V *right, V *on_col);
/* mode 2: inner equi, mode 4: left equi (keep misses, expand matches). */
V *table_join_on(V *left, V *right, const char *lkey, const char *rkey, int mode);
V *table_comma_join(V *left, V *right);
V *table_outer_join(V *left, V *right);
V *table_union_join(V *left, V *right);
V *list_union(V *left, V *right);
V *table_asof_comma_join(V *left, V *right);
int is_builtin(const char *name);
void builtin_register(Env *e);
V *subprocess(V **a, int n);
int64_t subprocess_send(V *p, V **args, int n);
V *subprocess_status(V *p);
V *subprocess_next(V *p, double timeout);

#ifdef _WIN32
FILE *win_open_memstream(char **ptr, size_t *sizeloc);
void win_close_memstream(FILE *fp, char **ptr, size_t *sizeloc);
#define OPEN_MEMSTREAM(ptr,sz) win_open_memstream((ptr),(sz))
#define CLOSE_MEMSTREAM(fp,ptr,sz) win_close_memstream((fp),(ptr),(sz))
#else
#define OPEN_MEMSTREAM(ptr,sz) open_memstream((ptr),(sz))
#define CLOSE_MEMSTREAM(fp,ptr,sz) do { fclose(fp); } while (0)
#endif

#ifdef __cplusplus
}
#endif

#endif /* SHAKTI_H */
