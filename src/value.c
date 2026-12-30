// SPDX-License-Identifier: Apache-2.0
/* shakti/src/value.c — V constructors, copy/free, print, serialize */
#include "shakti_internal.h"
#include "mat_simd.h"
#ifdef SHAKTI_HAVE_IEFS
#include "iefs_format.h"
#include "iefs_io.h"
#include "iefs_map.h"
#endif
#include <sys/stat.h>
#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
/* The master must stay open until a short-lived child finishes its last write.
 * Closing it first makes that write return EIO, which the shell prints on the
 * inherited stderr. A child still running after the bound is closed as before. */
static void subprocess_reap(int fd, int64_t pid) {
    if (pid > 1 && fd >= 0) {
        int flags = fcntl(fd, F_GETFL, 0);
        if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        unsigned char buf[4096];
        struct timespec t0, now;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        for (;;) {
            int wstatus;
            pid_t wr;
            while ((wr = waitpid((pid_t)pid, &wstatus, WNOHANG)) < 0 && errno == EINTR) {}
            if (wr > 0 || wr < 0) { pid = 0; break; }
            clock_gettime(CLOCK_MONOTONIC, &now);
            long ms = (now.tv_sec - t0.tv_sec) * 1000L + (now.tv_nsec - t0.tv_nsec) / 1000000L;
            if (ms >= 500) break;
            ssize_t n = read(fd, buf, sizeof buf);
            if (n > 0) continue;
            if (n < 0 && errno == EINTR) continue;
            struct pollfd pfd;
            pfd.fd = fd;
            pfd.events = POLLIN | POLLHUP;
            pfd.revents = 0;
            poll(&pfd, 1, 20);
        }
    }
    if (fd >= 0) close(fd);
    if (pid > 1) {
        int wstatus;
        while (waitpid((pid_t)pid, &wstatus, 0) < 0 && errno == EINTR) {}
    }
}
#endif

V *v_alloc(int t) {
    V *v = x_calloc(1, sizeof(V), "v_alloc");
    v->t = t; v->rc = 1;
    return v;
}
#define ISL_INT_CACHE_MAX 1048576
static V **isl_int_cache;

V *v_nil(void)           { return v_alloc(T_NIL); }
V *v_bool(int b) {
    V *v = v_alloc(T_BOOL);
    v->bits = 1;
    v->j = b ? 1 : 0;
    return v;
}
V *v_int(int64_t j) {
    if (j >= 0 && j < ISL_INT_CACHE_MAX) {
        if (!isl_int_cache)
            isl_int_cache = calloc((size_t)ISL_INT_CACHE_MAX, sizeof(V*));
        if (isl_int_cache) {
            V *c = isl_int_cache[j];
            if (c) return v_ref(c);
            c = v_alloc(T_INT);
            c->bits = 64;
            c->j = j;
            isl_int_cache[j] = c;
            return v_ref(c);
        }
    }
    V *v = v_alloc(T_INT);
    v->bits = 64;
    v->j = j;
    return v;
}
V *v_float(double f) {
    V *v = v_alloc(T_FLOAT);
    v->bits = 64;
    v->f = f;
    return v;
}
V *v_str(const char *s)  { V *v=v_alloc(T_STR);  v->s=x_strdup(s, "v_str"); return v; }
V *v_str_take(char *s)   { V *v=v_alloc(T_STR);  v->s=s; return v; }
V *v_date(int64_t utc_midnight_ms) {
    V *v = v_alloc(T_DATE);
    v->j = utc_midnight_ms;
    return v;
}
V *v_time(int64_t ms_since_midnight) {
    V *v = v_alloc(T_TIME);
    v->j = ms_since_midnight;
    return v;
}
V *v_err(const char *s)  { V *v=v_alloc(T_ERR);  v->s=x_strdup(s, "v_err"); return v; }
V *v_errf(const char *fmt, ...) {
    char buf[2048];
    va_list ap; va_start(ap,fmt);
    vsnprintf(buf,sizeof(buf),fmt,ap);
    va_end(ap);
    return v_err(buf);
}
V *v_ivec(int64_t n) {
    V *v=v_alloc(T_IVEC); v->n=n; v->bits = 64;
    if (n > (int64_t)UINT32_MAX) { v_free(v); return v_err("v_ivec: too large"); }
    v->_ht_cap = n > 0 ? (uint32_t)n : 0;
    {
        size_t bytes;
        if (__builtin_mul_overflow((size_t)(n > 0 ? n : 1), sizeof(int64_t), &bytes)) { v_free(v); return v_err("v_ivec: out of memory"); }
        v->J = try_malloc(bytes);
        if (!v->J) { v_free(v); return v_err("v_ivec: out of memory"); }
    }
    return v;
}
static int64_t vec_n_bounded(int64_t n, const char *where) {
    if (n < 0) n = 0;
    if (n > (int64_t)UINT32_MAX) shakti_oom(where);
    return n;
}
V *v_fvec(int64_t n) {
    n = vec_n_bounded(n, "v_fvec");
    V *v=v_alloc(T_FVEC); v->n=n; v->bits = 64;
    v->_ht_cap = n > 0 ? (uint32_t)n : 0;
    v->F = try_calloc(n?n:1, sizeof(double));
    if (!v->F) { v_free(v); return v_err("v_fvec: out of memory"); }
    return v;
}
V *v_bvec(int64_t n) {
    n = vec_n_bounded(n, "v_bvec");
    V *v=v_alloc(T_BVEC); v->n=n; v->bits = 1;
    v->_ht_cap = n > 0 ? (uint32_t)n : 0;
    v->B = try_calloc(n?n:1, 1);
    if (!v->B) { v_free(v); return v_err("v_bvec: out of memory"); }
    return v;
}
V *v_cvec(int64_t n) {
    n = vec_n_bounded(n, "v_cvec");
    V *v=v_alloc(T_CVEC); v->n=n; v->bits = 8;
    v->_ht_cap = n > 0 ? (uint32_t)n : 0;
    v->B = try_calloc(n?n:1, 1);
    if (!v->B) { v_free(v); return v_err("v_cvec: out of memory"); }
    return v;
}
V *v_char(unsigned char b) {
    V *v=v_alloc(T_CHAR); v->bits = 8; v->j=b; return v;
}
V *v_subprocess(int fd, int64_t pid) {
    V *v = v_alloc(T_SUBPROCESS);
    v->j = fd;
    v->n = pid;
    v->bits = 0;
    return v;
}
V *v_imat(int64_t rows, int64_t cols) {
    V *v = v_alloc(T_IMAT);
    v->n = rows;
    v->bits = 64;
    v->_ht_cap = (uint32_t)(cols > 0 ? cols : 0);
    int64_t sz;
    if (__builtin_mul_overflow(rows, (cols > 0 ? cols : 1), &sz) || sz < 0)
        { v_free(v); return v_err("v_imat: too large"); }
    v->J = try_calloc((size_t)sz, sizeof(int64_t));
    if (!v->J) { v_free(v); return v_err("v_imat: out of memory"); }
    return v;
}
V *v_fmat(int64_t rows, int64_t cols) {
    V *v = v_alloc(T_FMAT);
    v->n = rows;
    v->bits = 64;
    v->_ht_cap = (uint32_t)(cols > 0 ? cols : 0);
    int64_t sz;
    if (__builtin_mul_overflow(rows, (cols > 0 ? cols : 1), &sz) || sz < 0)
        { v_free(v); return v_err("v_fmat: too large"); }
    v->F = try_calloc((size_t)sz, sizeof(double));
    if (!v->F) { v_free(v); return v_err("v_fmat: out of memory"); }
    return v;
}
V *v_bmat(int64_t rows, int64_t cols) {
    V *v = v_alloc(T_BMAT);
    v->n = rows;
    v->bits = 1;
    v->_ht_cap = (uint32_t)(cols > 0 ? cols : 0);
    int64_t sz;
    if (__builtin_mul_overflow(rows, (cols > 0 ? cols : 1), &sz) || sz < 0)
        { v_free(v); return v_err("v_bmat: too large"); }
    v->B = try_calloc((size_t)sz, 1);
    if (!v->B) { v_free(v); return v_err("v_bmat: out of memory"); }
    return v;
}
V *v_cmat(int64_t rows, int64_t cols) {
    V *v = v_bmat(rows, cols);
    v->t = T_CMAT;
    v->bits = 8;
    return v;
}
static void mat_cell_format(V *v, int64_t r, int64_t c, char *buf, size_t cap) {
    if (v->t == T_IMAT)
        snprintf(buf, cap, "%lld", (long long)v->J[mat_idx(v, r, c)]);
    else if (v->t == T_CMAT)
        snprintf(buf, cap, "0x%02x", v->B[mat_idx(v, r, c)]);
    else if (v->t == T_FMAT) {
        double d = v->F[mat_idx(v, r, c)];
        if (d < 1e15 && d > -1e15 && d == (int64_t)d)
            snprintf(buf, cap, "%.1f", d);
        else
            snprintf(buf, cap, "%g", nan_unsigned(d));
    } else
        snprintf(buf, cap, "%s", v->B[mat_idx(v, r, c)] ? "True" : "False");
}
static void print_mat_compact(V *v, FILE *fp) {
    int64_t cols = mat_cols(v);
    fprintf(fp, "[");
    for (int64_t r = 0; r < v->n; r++) {
        if (r) fprintf(fp, ", ");
        fprintf(fp, "[");
        for (int64_t c = 0; c < cols; c++) {
            if (c) fprintf(fp, ", ");
            char buf[64];
            mat_cell_format(v, r, c, buf, sizeof buf);
            fputs(buf, fp);
        }
        fprintf(fp, "]");
    }
    fprintf(fp, "]");
}
static void print_mat_pretty(V *v, FILE *fp) {
    int64_t rows = v->n, cols = mat_cols(v);
    if (rows == 0) {
        fprintf(fp, "[]");
        return;
    }
    if (cols == 0) {
        fprintf(fp, "[");
        for (int64_t r = 0; r < rows; r++) {
            if (r) fprintf(fp, ", ");
            fprintf(fp, "[]");
        }
        fprintf(fp, "]");
        return;
    }
    int *widths = calloc((size_t)cols, sizeof(int));
    if (!widths) { fprintf(fp, "[...]"); return; }
    if (!widths) {
        print_mat_compact(v, fp);
        return;
    }
    char buf[64];
    for (int64_t c = 0; c < cols; c++) {
        int w = 1;
        for (int64_t r = 0; r < rows; r++) {
            mat_cell_format(v, r, c, buf, sizeof buf);
            int l = (int)strlen(buf);
            if (l > w) w = l;
        }
        widths[c] = w;
    }
    fputc('[', fp);
    for (int64_t r = 0; r < rows; r++) {
        if (r) fputs(",\n ", fp);
        fputc('[', fp);
        for (int64_t c = 0; c < cols; c++) {
            if (c) fputs(", ", fp);
            mat_cell_format(v, r, c, buf, sizeof buf);
            fprintf(fp, "%*s", widths[c], buf);
        }
        fputc(']', fp);
    }
    fputc(']', fp);
    free(widths);
}
static void print_mat_val(V *v, FILE *fp, int repr_mode) {
    if (repr_mode) print_mat_compact(v, fp);
    else print_mat_pretty(v, fp);
}
V *v_mat_row(V *m, int64_t r) {
    int64_t cols = mat_cols(m);
    if (r < 0) r += m->n;
    P(r < 0 || r >= m->n, v_err("index out of range"))
    if (m->t == T_IMAT) {
        V *rv = v_ivec(cols);
        memcpy(rv->J, m->J + mat_idx(m, r, 0), (size_t)cols * sizeof(int64_t));
        return rv;
    }
    if (m->t == T_FMAT) {
        V *rv = v_fvec(cols);
        memcpy(rv->F, m->F + mat_idx(m, r, 0), (size_t)cols * sizeof(double));
        return rv;
    }
    V *rv = m->t == T_CMAT ? v_cvec(cols) : v_bvec(cols);
    memcpy(rv->B, m->B + mat_idx(m, r, 0), (size_t)cols);
    return rv;
}
V *try_promote_matrix(V **elems, int nch) {
    if (nch <= 0) return NULL;
    int64_t cols = -1;
    int all_int = 1, all_u8 = 1, all_num = 1, all_bool = 1, typed = 0;
    for (int i = 0; i < nch; i++) {
        V *row = elems[i];
        if (!row) return NULL;
        int64_t row_len = 0;
        if (row->t == T_IVEC) {
            row_len = row->n; all_u8 = 0; all_bool = 0; typed = 1;
        } else if (row->t == T_CVEC) {
            row_len = row->n; all_bool = 0; typed = 1;
        } else if (row->t == T_FVEC) {
            row_len = row->n; all_int = 0; all_u8 = 0; all_bool = 0; typed = 1;
        } else if (row->t == T_BVEC) {
            row_len = row->n; all_int = 0; all_u8 = 0; all_num = 0; typed = 1;
        } else if (row->t == T_LIST) {
            row_len = row->n;
            if (row->n == 0) all_u8 = 0;
            else typed = 1;
            for (int64_t j = 0; j < row->n; j++) {
                if (!elems[i]->L[j]) return NULL;
                if (elems[i]->L[j]->t != T_CHAR) all_u8 = 0;
                if (elems[i]->L[j]->t != T_INT && elems[i]->L[j]->t != T_CHAR) all_int = 0;
                if (elems[i]->L[j]->t != T_CHAR && elems[i]->L[j]->t != T_INT && elems[i]->L[j]->t != T_FLOAT) all_num = 0;
                if (elems[i]->L[j]->t != T_BOOL) all_bool = 0;
            }
        } else return NULL;
        if (cols < 0) cols = row_len;
        else if (cols != row_len) return NULL;
        if (!all_num && !all_bool) return NULL;   /* all_int and all_u8 are 0 too */
    }
    /* An empty list is not a row of chars. With no typed row, [[]] stays a list. */
    if (!typed) return NULL;
    if (all_u8) {
        V *r = v_cmat(nch, cols);
        for (int i = 0; i < nch; i++) {
            V *row = elems[i];
            if (row->t == T_CVEC) memcpy(r->B + mat_idx(r, i, 0), row->B, (size_t)cols);
            else for (int64_t j = 0; j < cols; j++) r->B[mat_idx(r, i, j)] = (unsigned char)row->L[j]->j;
        }
        return r;
    }
    if (all_int) {
        V *r = v_imat(nch, cols);
        for (int i = 0; i < nch; i++) {
            V *row = elems[i];
            if (row->t == T_IVEC) memcpy(r->J + mat_idx(r, i, 0), row->J, (size_t)cols * 8);
            else if (row->t == T_CVEC) for (int64_t j = 0; j < cols; j++) r->J[mat_idx(r, i, j)] = row->B[j];
            else for (int64_t j = 0; j < cols; j++) r->J[mat_idx(r, i, j)] = row->L[j]->j;
        }
        return r;
    }
    if (all_num) {
        V *r = v_fmat(nch, cols);
        for (int i = 0; i < nch; i++) {
            V *row = elems[i];
            if (row->t == T_IVEC) for (int64_t j = 0; j < cols; j++) r->F[mat_idx(r, i, j)] = (double)row->J[j];
            else if (row->t == T_CVEC) for (int64_t j = 0; j < cols; j++) r->F[mat_idx(r, i, j)] = (double)row->B[j];
            else if (row->t == T_FVEC) memcpy(r->F + mat_idx(r, i, 0), row->F, (size_t)cols * 8);
            else for (int64_t j = 0; j < cols; j++) {
                V *e = row->L[j];
                r->F[mat_idx(r, i, j)] = e->t == T_INT || e->t == T_CHAR ? (double)e->j : e->f;
            }
        }
        return r;
    }
    if (all_bool) {
        V *r = v_bmat(nch, cols);
        for (int i = 0; i < nch; i++) {
            V *row = elems[i];
            if (row->t == T_BVEC) memcpy(r->B + mat_idx(r, i, 0), row->B, (size_t)cols);
            else for (int64_t j = 0; j < cols; j++) r->B[mat_idx(r, i, j)] = row->L[j]->j ? 1 : 0;
        }
        return r;
    }
    return NULL;
}
/* A list whose items are one kind becomes that vector, and rows of one width
 * become a matrix. The object stays the same pointer. Shared lists are left. */
void v_specialize(V *v) {
    int all_int, all_u8, all_num, all_bool;
    int64_t i;
    if (!v || v->t != T_LIST || v->n <= 0) return;
    all_int = all_u8 = all_num = all_bool = 1;
    for (i = 0; i < v->n; i++) {
        V *e = v->L[i];
        if (!e) return;
        if (e->t != T_INT && e->t != T_CHAR) all_int = 0;
        if (e->t != T_CHAR) all_u8 = 0;
        if (e->t != T_INT && e->t != T_FLOAT && e->t != T_CHAR) all_num = 0;
        if (e->t != T_BOOL) all_bool = 0;
        if (!all_num && !all_bool) break;   /* no kind for all: pop comes here for every item */
    }
    if (all_u8 || all_int || all_num || all_bool) {
        void *buf;
        int t;
        if (all_u8) { buf = malloc((size_t)v->n); t = T_CVEC; }
        else if (all_int) { buf = malloc((size_t)v->n * sizeof(int64_t)); t = T_IVEC; }
        else if (all_num) { buf = malloc((size_t)v->n * sizeof(double)); t = T_FVEC; }
        else { buf = malloc((size_t)v->n); t = T_BVEC; }
        if (!buf) return;
        for (i = 0; i < v->n; i++) {
            V *e = v->L[i];
            if (t == T_CVEC) ((unsigned char *)buf)[i] = (unsigned char)e->j;
            else if (t == T_IVEC) ((int64_t *)buf)[i] = e->j;
            else if (t == T_BVEC) ((unsigned char *)buf)[i] = e->j ? 1 : 0;
            else ((double *)buf)[i] = e->t == T_FLOAT ? e->f : (double)e->j;
        }
        for (i = 0; i < v->n; i++) v_free(v->L[i]);
        free(v->L);
        v->L = NULL;
        v->t = t;
        if (t == T_IVEC) v->J = buf;
        else if (t == T_FVEC) v->F = buf;
        else v->B = buf;
        v->_ht_cap = v->n > 0 ? (uint32_t)v->n : 0;
        if (v->owner_kind != V_OWNER_TABLE) v->owner_kind = V_OWNER_MALLOC;
        return;
    }
    if (v->n > 2147483647) return;
    {
        V *m = try_promote_matrix(v->L, (int)v->n);
        if (!m) return;
        for (i = 0; i < v->n; i++) v_free(v->L[i]);
        free(v->L);
        v->L = NULL;
        v->t = m->t;
        v->n = m->n;
        v->_ht_cap = m->_ht_cap;
        /* J, F and B are separate fields; the one m uses depends on its kind */
        v->J = m->J;
        v->F = m->F;
        v->B = m->B;
        v->owner_kind = V_OWNER_MALLOC;
        m->J = NULL;
        m->F = NULL;
        m->B = NULL;
        m->t = T_NIL;
        m->n = 0;
        v_free(m);
    }
}
V *mat_matmul(V *a, V *b) {
    P(!is_mat_t(a->t) || !is_mat_t(b->t), v_err("mmul requires numeric matrices"))
    P(a->t == T_BMAT || b->t == T_BMAT, v_err("mmul not supported for matrix[bool]"))
    P(a->t == T_CMAT || b->t == T_CMAT, v_err("mmul not supported for matrix[char]"))
    P(mat_cols(a) != b->n, v_err("mmul shape mismatch"))
    int64_t m = a->n, k = mat_cols(a), n = mat_cols(b);
    int out_t = (a->t == T_FMAT || b->t == T_FMAT) ? T_FMAT : T_IMAT;
    V *r = out_t == T_FMAT ? v_fmat(m, n) : (V *)v_imat(m, n);
    if (out_t == T_FMAT && a->t == T_FMAT && b->t == T_FMAT) {
        mat_fmat_mul(r->F, a->F, b->F, m, k, n);
    } else if (out_t == T_IMAT && a->t == T_IMAT && b->t == T_IMAT) {
        if (mat_imat_mul(r->J, a->J, b->J, m, k, n) != 0) {
            v_free(r);
            r = v_fmat(m, n);
            mat_mul_mixed(r->F, NULL, a->J, NULL, b->J, NULL, m, k, n, 1, 1, 1);
        }
    } else {
        mat_mul_mixed(r->F, r->J, a->J, a->F, b->J, b->F, m, k, n,
                      a->t == T_IMAT, b->t == T_IMAT, out_t == T_FMAT);
    }
    return r;
}
V *v_list_try(int64_t n) {
    V *v;
    if (n < 0 || n > (int64_t)UINT32_MAX) return NULL;
    v = try_calloc(1, sizeof(V));
    if (!v) return NULL;
    v->t = T_LIST;
    v->rc = 1;
    v->n = n;
    v->_ht_cap = n > 0 ? (uint32_t)n : 0;
    v->L = try_calloc(n > 0 ? (size_t)n : 1, sizeof(V *));
    if (!v->L) {
        free(v);
        return NULL;
    }
    return v;
}
V *v_list(int64_t n) {
    V *v = v_list_try(n);
    if (!v) shakti_oom("v_list");
    return v;
}
void v_list_unshare(V **p) {
    V *v;
    V *c;
    int64_t i;
    if (!p || !*p || (*p)->t != T_LIST || shakti_count(*p) <= 1) return;
    v = *p;
    c = v_list(v->n);
    for (i = 0; i < v->n; i++) c->L[i] = v_ref(v->L[i]);
    *p = c;
    v_free(v);
}
void v_list_append(V *v, V *item) {
    Pv(v->t != T_LIST)
    if (v->n >= v->_ht_cap) {
        /* _ht_cap is a signed int; guard the doubling so it can't overflow to a
         * negative/undefined value that would corrupt the realloc size. */
        if (v->_ht_cap > (1 << 30)) shakti_oom("v_list_append");
        int cap = v->_ht_cap ? v->_ht_cap * 2 : 8;
        v->L = x_realloc(v->L, (size_t)cap * sizeof(V*), "v_list_append");
        v->_ht_cap = cap;
    }
    v->L[v->n++] = v_ref(item);
}
static int lists_paired(V *keys, V *vals) {
    return keys && vals && keys->t == T_LIST && vals->t == T_LIST && keys->n == vals->n;
}
V *v_dict(V *keys, V *vals) {
    if (!lists_paired(keys, vals)) return v_err("dict: bad shape");
    V *v=v_alloc(T_DICT); v->n=keys->n;
    v->keys=v_ref(keys); v->vals=v_ref(vals);
    return v;
}
/* Build an empty dict with balanced refs on the temporary key/val lists. */
V *v_dict_empty(void) {
    V *k = v_list(0), *vl = v_list(0);
    V *d = v_dict(k, vl);
    v_free(k); v_free(vl);
    return d;
}
/* Like v_dict, but drops the caller's refs on keys/vals (for fresh construction). */
V *v_dict_own(V *keys, V *vals) {
    V *d = v_dict(keys, vals);
    v_free(keys); v_free(vals);
    return d;
}
V *v_table(V *cols, V *data) {
    int64_t n = 0;
    if (!lists_paired(cols, data)) return v_err("table: bad columns");
    for (int64_t i = 0; i < cols->n; i++) {
        if (!cols->L[i] || cols->L[i]->t != T_STR)
            return v_err("table: column names must be strings");
    }
    if (data->n > 0) {
        if (!data->L || !data->L[0]) return v_err("table: ragged columns");
        int seq = 0;
        for (int64_t i = 0; i < data->n; i++) {
            V *c = data->L[i];
            if (!c) return v_err("table: ragged columns");
            int is_seq = c->t == T_LIST || c->t == T_IVEC || c->t == T_FVEC || c->t == T_BVEC ||
                         c->t == T_CVEC || c->t == T_IMAT || c->t == T_FMAT || c->t == T_BMAT ||
                         c->t == T_CMAT;
            if (!is_seq) continue;
            if (!seq) { n = c->n; seq = 1; }
            else if (c->n != n) return v_err("table: ragged columns");
        }
        if (!seq) n = 1;
    }
    V *v = v_alloc(T_TABLE);
    v->n = n;
    v->keys = v_ref(cols);
    v->vals = v_ref(data);
    if (v->vals) {
        for (int64_t i = 0; i < v->vals->n; i++)
            v_mark_table_col(v->vals->L[i]);
    }
    return v;
}
void v_mark_table_col(V *c) {
    if (c && c->owner_kind == V_OWNER_MALLOC)
        c->owner_kind = V_OWNER_TABLE;
    else if (c && c->owner_kind == V_OWNER_MAP_ALIAS)
        c->mapped_col = 1;
}
int v_is_table_col(const V *c) {
    return c && (c->owner_kind == V_OWNER_TABLE || c->mapped_col);
}
/* Like v_table, but drops the caller's refs on cols/data (for fresh construction). */
V *v_table_own(V *cols, V *data) {
    V *t = v_table(cols, data);
    v_free(cols); v_free(data);
    return t;
}
void v_list_append_own(V *v, V *item) {
    v_list_append(v, item);
    v_free(item);
}
void v_dict_put(V *d, const char *key, V *val) {
    v_dict_set(d, key, val);
    v_free(val);
}
/* Row `row` of table t as a dict of column name to cell, for list(t) and for r in t. A column
 * that isn't a vector, list or matrix (or is too short) gives None. */
V *table_row(V *t, int64_t row) {
    V *d = v_dict_empty();
    for (int64_t c = 0; c < t->keys->n; c++) {
        if (t->keys->L[c]->t != T_STR) continue;
        V *col = t->vals->L[c], *cell;
        if (row >= col->n) cell = v_nil();
        else if (col->t == T_IVEC) cell = v_int(col->J[row]);
        else if (col->t == T_FVEC) cell = v_float(col->F[row]);
        else if (col->t == T_BVEC) cell = v_bool(col->B[row] != 0);
        else if (col->t == T_CVEC) cell = v_char(col->B[row]);
        else if (col->t == T_LIST) cell = col->L[row] ? v_ref(col->L[row]) : v_nil();
        else if (is_mat_t(col->t)) cell = v_mat_row(col, row);
        else cell = v_nil();
        v_dict_put(d, t->keys->L[c]->s, cell);
    }
    return d;
}
V *col_get(V *col, int64_t row) {
    if (!col || row < 0) return v_nil();
    switch (col->t) {
    case T_IVEC: return row < col->n ? v_int(col->J[row]) : v_nil();
    case T_FVEC: return row < col->n ? v_float(col->F[row]) : v_nil();
    case T_BVEC: return row < col->n ? v_bool(col->B[row] ? 1 : 0) : v_nil();
    case T_CVEC: return row < col->n ? v_char(col->B[row]) : v_nil();
    case T_LIST: return (row < col->n && col->L && col->L[row]) ? v_ref(col->L[row]) : v_nil();
    case T_IMAT: case T_FMAT: case T_BMAT: case T_CMAT:
        return row < col->n ? v_mat_row(col, row) : v_nil();
    case T_STR: return v_str(col->s ? col->s : "");
    case T_INT: return v_int(col->j);
    case T_FLOAT: return v_float(col->f);
    case T_BOOL: return v_bool(col->j ? 1 : 0);
    case T_CHAR: return v_char((unsigned char)col->j);
    default: return v_nil();
    }
}
/* A column's own copy, for a table that must not share it: a vector's or matrix's
 * data, a list's slots (the items are shared, as a filtered column shares them). */
V *col_copy(V *col) {
    if (col->t == T_LIST) {
        V *r = v_ref(col);
        v_list_unshare(&r);   /* shared now, so this gives new slots */
        return r;
    }
    if (is_vec_t(col->t) || is_mat_t(col->t)) return v_copy(col);
    return v_ref(col);
}
/* t with every column copied (col_copy); the column names are shared. */
V *table_copy_cols(V *t) {
    V *data = v_list(t->vals->n);
    for (int64_t i = 0; i < t->vals->n; i++) data->L[i] = col_copy(t->vals->L[i]);
    return v_table_own(v_ref(t->keys), data);
}
V *v_fn(V *params, V *defaults, Node *body_ast, Env *closure) {
    int idx = fn_ast_store(body_ast);
    if(idx < 0) return v_err("too many functions");
    V *v=v_alloc(T_FN);
    v->params = v_ref(params);
    v->defaults = defaults ? v_ref(defaults) : NULL;
    v->j = idx;
    v->closure = closure;
    if(closure) env_ref(closure);
    return v;
}
V *v_datetime(int64_t ms_utc) {
    V *v = v_alloc(T_DATETIME);
    v->j = ms_utc;
    return v;
}
/* Days from 1970-01-01 to a date of the proleptic Gregorian calendar, or 0 for a date that is not
 * in it (February 31). timegm would carry the excess into the next month, and macOS's gives -1
 * before 1900. */
static int civil_days(int y, int M, int d, int64_t *days) {
    static const int before[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
    int leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    P(y < 1 || M < 1 || M > 12 || d < 1,0)
    P(d > before[M] - before[M - 1] + (M == 2 && leap),0)
    int64_t p = y - 1;
    *days = p * 365 + p / 4 - p / 100 + p / 400 + before[M - 1] + (M > 2 && leap) + d - 1 - 719162;
    return 1;
}
static int only_space(const char *s) {
    while (isspace((unsigned char)*s)) s++;
    return !*s;
}
int shakti_parse_datetime_ms(const char *s, int64_t *out_ms) {
    static const char form[] = "0000.00.00T00:00:00.000";
    int y, M, d, H, m, S, ms;
    P(!s || !out_ms,0)
    while (isspace((unsigned char)*s)) s++;
    for (int i = 0; form[i]; i++) P(form[i] == '0' ? !isdigit((unsigned char)s[i]) : s[i] != form[i],0)
    P(!only_space(s + 23),0)
    P(sscanf(s, "%4d.%2d.%2dT%2d:%2d:%2d.%3d", &y, &M, &d, &H, &m, &S, &ms) != 7,0)
    int64_t days;
    P(!civil_days(y, M, d, &days),0)
    P(H > 23 || m > 59 || S > 59,0)
    *out_ms = (((days * 24 + H) * 60 + m) * 60 + S) * 1000 + ms;
    return 1;
}
void shakti_format_datetime_ms(int64_t ms, char *buf, size_t cap) {
    if(!buf || cap < 24) { if(buf && cap) buf[0] = 0; return; }
    int64_t sec = ms / 1000;
    int msec = (int)(ms % 1000);
    if(msec < 0) { msec += 1000; sec--; }
    time_t t = (time_t)sec;
    struct tm *u = gmtime(&t);
    if(!u) { buf[0] = 0; return; }
    snprintf(buf, cap, "%04d.%02d.%02dT%02d:%02d:%02d.%03d",
        u->tm_year + 1900, u->tm_mon + 1, u->tm_mday,
        u->tm_hour, u->tm_min, u->tm_sec, msec);
}
int shakti_parse_date_ymd(const char *s, int64_t *out_ms) {
    int y, M, d, nd = 0, end = 0;
    int64_t days;
    P(!s || !out_ms,0)
    while (isspace((unsigned char)*s)) s++;
    while (isdigit((unsigned char)s[nd])) nd++;
    P(nd != 4 && nd != 2,0)
    P(sscanf(s, "%4d-%2d-%2d%n", &y, &M, &d, &end) != 3 || !only_space(s + end),0)
    for (int i = nd; i < end; i++) P(s[i] != '-' && !isdigit((unsigned char)s[i]),0)   /* %d takes " +1" */
    if (nd == 2) y += 2000;   /* 24-01-02 is in 2024 */
    P(!civil_days(y, M, d, &days),0)
    *out_ms = days * 86400000LL;
    return 1;
}
void shakti_format_date_ms(int64_t utc_midnight_ms, char *buf, size_t cap) {
    if(!buf || cap < 12) { if(buf && cap) buf[0] = 0; return; }
    int64_t sec = utc_midnight_ms / 1000;
    time_t t = (time_t)sec;
    struct tm *u = gmtime(&t);
    if(!u) { buf[0] = 0; return; }
    snprintf(buf, cap, "%04d-%02d-%02d",
        u->tm_year + 1900, u->tm_mon + 1, u->tm_mday);
}
void shakti_format_time_ms(int64_t ms_in_day, char *buf, size_t cap) {
    if(!buf || cap < 16) { if(buf && cap) buf[0] = 0; return; }
    int64_t x = ms_in_day % 86400000LL;
    if(x < 0) x += 86400000LL;
    int64_t H = x / 3600000LL;
    int64_t M = (x % 3600000LL) / 60000LL;
    int64_t S = (x % 60000LL) / 1000LL;
    int msec = (int)(x % 1000LL);
    snprintf(buf, cap, "%02lld:%02lld:%02lld.%03d",
        (long long)H, (long long)M, (long long)S, msec);
}
V *v_ref(V *v) { if(v) v->rc++; return v; }

/* Children of a value that is about to be released. A nested list is freed
 * from this work list so a few hundred thousand levels do not overflow the
 * C stack. */
static void v_free_push(V ***stk, size_t *n, size_t *cap, V *child, int *heaped) {
    if (!child) return;
    if (*n == *cap) {
        size_t nc = *cap ? *cap * 2 : 64;
        V **p;
        if (!*heaped) {
            p = malloc(nc * sizeof(V *));
            if (!p) return;
            if (*n) memcpy(p, *stk, *n * sizeof(V *));
            *heaped = 1;
        } else {
            p = realloc(*stk, nc * sizeof(V *));
            if (!p) return;
        }
        *stk = p;
        *cap = nc;
    }
    (*stk)[(*n)++] = child;
}

/* A value with no child values. The heap stack exists so a nested list cannot
 * recurse; a scalar or a vector does not need it. */
static int v_free_leaf(V *v) {
    if (v->t == T_LIST || v->t == T_DICT || v->t == T_TABLE || v->t == T_FN) return 0;
    if (--v->rc > 0) return 1;
    if (v->t == T_INT && isl_int_cache && v->j >= 0 && v->j < ISL_INT_CACHE_MAX &&
        isl_int_cache[v->j] == v) {
        v->rc = 1;
        return 1;
    }
    int owned = (v->owner_kind == V_OWNER_MALLOC || v->owner_kind == V_OWNER_TABLE);
#ifdef SHAKTI_HAVE_IEFS
    int mapped = (v->owner_kind == V_OWNER_MAP_ALIAS);
#endif
    switch (v->t) {
    case T_STR: case T_ERR: case T_INPUT: free(v->s); break;
    case T_IVEC: case T_IMAT: if (owned) free(v->J); break;
    case T_FVEC: case T_FMAT: if (owned) free(v->F); break;
    case T_BVEC: case T_CVEC: case T_BMAT: case T_CMAT: if (owned) free(v->B); break;
    case T_SUBPROCESS:
#ifndef _WIN32
        subprocess_reap((int)v->j, v->n);
#endif
        break;
    default: break;
    }
#ifdef SHAKTI_HAVE_IEFS
    if (mapped && v->map_reg)
        iefs_map_region_release((IefsMapRegion *)v->map_reg);
#endif
    free(v);
    return 1;
}

void v_free(V *v) {
    Pv(!v)
    if (v_free_leaf(v)) return;
    V *local[64];
    V **stk = local;
    size_t n = 0, cap = 64;
    int heaped = 0;
    v_free_push(&stk, &n, &cap, v, &heaped);
    while (n) {
        V *cur = stk[--n];
        if (!cur) continue;
        if (--cur->rc > 0) continue;
        if (cur->t == T_INT && isl_int_cache && cur->j >= 0 && cur->j < ISL_INT_CACHE_MAX &&
            isl_int_cache[cur->j] == cur) {
            cur->rc = 1;
            continue;
        }
#ifdef SHAKTI_HAVE_IEFS
        int mapped = (cur->owner_kind == V_OWNER_MAP_ALIAS);
#endif
        int owned = (cur->owner_kind == V_OWNER_MALLOC || cur->owner_kind == V_OWNER_TABLE);
        switch (cur->t) {
        case T_STR: case T_ERR: free(cur->s); break;
        case T_IVEC: if (owned) free(cur->J); break;
        case T_FVEC: if (owned) free(cur->F); break;
        case T_BVEC: case T_CVEC: if (owned) free(cur->B); break;
        case T_IMAT: if (owned) free(cur->J); break;
        case T_FMAT: if (owned) free(cur->F); break;
        case T_BMAT: case T_CMAT: if (owned) free(cur->B); break;
        case T_LIST:
            for (int64_t i = cur->n - 1; i >= 0; i--)
                v_free_push(&stk, &n, &cap, cur->L[i], &heaped);
            free(cur->L);
            break;
        case T_DICT: case T_TABLE:
            if (cur->t == T_DICT && cur->owner_kind == V_OWNER_MODULE && cur->map_reg) {
                Env *menv = (Env *)cur->map_reg;
                cur->map_reg = NULL;
                env_free(menv);
            }
            free(cur->_ht);
            v_free_push(&stk, &n, &cap, cur->keys, &heaped);
            v_free_push(&stk, &n, &cap, cur->vals, &heaped);
            break;
        case T_FN:
            if (cur->n == -1) free(cur->s);
            else {
                v_free_push(&stk, &n, &cap, cur->params, &heaped);
                v_free_push(&stk, &n, &cap, cur->defaults, &heaped);
                if (cur->closure) env_free(cur->closure);
                fn_ast_release((int)cur->j);
            }
            break;
        case T_INPUT:
            free(cur->s);
            break;
        case T_SUBPROCESS:
#ifndef _WIN32
            subprocess_reap((int)cur->j, cur->n);
#endif
            break;
        default: break;
        }
#ifdef SHAKTI_HAVE_IEFS
        if (mapped && cur->map_reg)
            iefs_map_region_release((IefsMapRegion *)cur->map_reg);
#endif
        free(cur);
    }
    if (heaped) free(stk);
}

int v_ensure_writable(V *v) {
    if (!v)
        return 0;
    if (v->owner_kind != V_OWNER_MAP_ALIAS)
        return 0;
#ifdef SHAKTI_HAVE_IEFS
    if (iefs_v_materialize(v) != 0)
        return -1;
    return (v->owner_kind == V_OWNER_MALLOC || v->owner_kind == V_OWNER_TABLE) ? 0 : -1;
#else
    return -1;
#endif
}

const char *type_name(int t) {
    const char *names[] = {
        "NoneType", "bool", "int", "float", "char",
        "str",
        "date",
        "error",
        "list[int]", "list[float]", "list[char]", "list[bool]",
        "list", "dict", "table", "function",
        "datetime",
        "time",
        "input_stream",
        "subprocess",
        "matrix[int]", "matrix[float]", "matrix[char]", "matrix[bool]"
    };
    P(t >= 0 && t <= T_BMAT, names[t])
    return "unknown";
}
/* Lists, dicts and tables are copied all the way down. One met inside itself is not copied again: the
 * copy holds the value itself there. A dict or table is inside itself when its keys
 * or vals are. */
V *v_copy(V *v) {
    P(!v,v_nil())
    switch(v->t) {
    case T_NIL:   return v_nil();
    case T_BOOL:  return v_bool(v->j);
    case T_INT:   return v_int(v->j);
    case T_CHAR:  return v_char((unsigned char)v->j);
    case T_FLOAT: return v_float(v->f);
    case T_STR:   return v_str(v->s);
    case T_ERR:   return v_err(v->s);
    case T_DATE:  return v_date(v->j);
    case T_TIME:  return v_time(v->j);
    case T_IVEC:  { V *r=v_ivec(v->n); memcpy(r->J,v->J,v->n*8); return r; }
    case T_FVEC:  { V *r=v_fvec(v->n); memcpy(r->F,v->F,v->n*8); return r; }
    case T_BVEC:  { V *r=v_bvec(v->n); memcpy(r->B,v->B,v->n); return r; }
    case T_CVEC:  { V *r=v_cvec(v->n); memcpy(r->B,v->B,v->n); return r; }
    case T_IMAT:  { V *r=v_imat(v->n, mat_cols(v)); memcpy(r->J,v->J,(size_t)v->n*mat_cols(v)*8); return r; }
    case T_FMAT:  { V *r=v_fmat(v->n, mat_cols(v)); memcpy(r->F,v->F,(size_t)v->n*mat_cols(v)*8); return r; }
    case T_BMAT:  { V *r=v_bmat(v->n, mat_cols(v)); memcpy(r->B,v->B,(size_t)v->n*mat_cols(v)); return r; }
    case T_CMAT:  { V *r=v_cmat(v->n, mat_cols(v)); memcpy(r->B,v->B,(size_t)v->n*mat_cols(v)); return r; }
    case T_LIST:  {
        if(!walk_in(v)) return v_ref(v);
        V *r=v_list(v->n);
        for(int64_t i=0;i<v->n;i++) r->L[i]=v->L[i] ? v_copy(v->L[i]) : NULL;
        walk_out(v);
        return r;
    }
    case T_DICT: {
        if((v->keys->bits | v->vals->bits) & V_WALKED) return v_ref(v);
        V *k=v_copy(v->keys), *vl=v_copy(v->vals);
        V *r=v_dict(k,vl); v_free(k); v_free(vl); return r;
    }
    case T_DATETIME: return v_datetime(v->j);
    case T_SUBPROCESS: return v_ref(v);
    case T_TABLE: {
        if ((v->keys->bits | v->vals->bits) & V_WALKED) return v_ref(v);
        V *kc = v_copy(v->keys);
        V *vl = v_copy(v->vals);
        return v_table_own(kc, vl);
    }
    default: return v_ref(v);
    }
}
#define DICT_HT_EMPTY 0xFFFFFFFFu
#define DICT_HT_MIN   8
/* A dict's hash table maps slots to key positions, by linear probing. It holds the string keys
   and the number keys (int, float, bool, char) but a NaN, which equals no key; other keys are
   found by a scan. Equal number keys hash alike: numbers that `=` finds equal (by exact value)
   have the same double, so the hash is of that double, with -0.0 as 0.0. Keys are added in
   position order, so the first of equal keys is found first. The table is built once a dict has
   more than DICT_HT_MIN keys (on a lookup or an insertion) and kept in step by v_dict_set and
   v_dict_push, the only ways a dict's keys change; a new dict (literal, copy, dict(),
   json_loads...) starts without one. */
/* A number key (int, float, bool, char) and its value as a double, which numbers that `=` finds
   equal share. */
static inline int dict_num_key(V *v) { return v->t==T_INT||v->t==T_FLOAT||v->t==T_BOOL||v->t==T_CHAR; }
static inline double dict_num_val(V *v) { return v->t==T_FLOAT ? v->f : (double)v->j; }
static uint32_t dict_num_hash(double x) {
    uint64_t b;
    if (x == 0) x = 0;
    memcpy(&b, &x, sizeof b);
    return hash_u64(b);
}
/* Whether the number keys a and b, whose doubles are equal, are `=`: by exact value, as vec_cmp
   compares numbers (an int, bool or char as int64; an int with a float without rounding the int). */
static int dict_num_eq(V *a, V *b) {
    if (a->t == T_FLOAT && b->t == T_FLOAT) return 1;
    if (a->t != T_FLOAT && b->t != T_FLOAT) return a->j == b->j;
    double f = a->t == T_FLOAT ? a->f : b->f;
    int64_t j = a->t == T_FLOAT ? b->j : a->j;
    return f < 9223372036854775808.0 && (int64_t)f == j;   /* 2^63 is no int64 */
}
static void dict_ht_put(V *d, uint32_t h, int64_t i) {
    uint32_t mask = d->_ht_cap - 1, slot = h & mask;
    W(d->_ht[slot] != DICT_HT_EMPTY,slot = (slot + 1) & mask)
    d->_ht[slot] = (uint32_t)i;
}
/* Whether key k goes in the hash table, and its hash. */
static int dict_ht_hash(V *k, uint32_t *h) {
    if (k->t == T_STR) { *h = fnv1a(k->s); return 1; }
    if (!dict_num_key(k)) return 0;
    double x = dict_num_val(k);
    if (x != x) return 0;
    *h = dict_num_hash(x);
    return 1;
}
static void dict_ht_rebuild(V *d) {
    uint32_t cap = 16, h;
    W(cap < (uint32_t)d->n * 2,cap <<= 1)
    d->_ht = x_realloc(d->_ht, cap * sizeof(uint32_t), "dict_ht_rebuild");
    d->_ht_cap = cap;
    memset(d->_ht, 0xFF, cap * sizeof(uint32_t));
    for (int64_t i = 0; i < d->n; i++)
        if (dict_ht_hash(d->keys->L[i], &h)) dict_ht_put(d, h, i);
}
static void dict_ht_ensure(V *d) {
    if (!d->_ht && d->n > DICT_HT_MIN) dict_ht_rebuild(d);
}
static void dict_side_reserve(V *lst) {
    if (lst->n < (int64_t)lst->_ht_cap) return;
    if (lst->_ht_cap > (1u << 30)) shakti_oom("v_dict_set");
    uint32_t cap = lst->_ht_cap ? lst->_ht_cap * 2u : 8u;
    if ((int64_t)cap <= lst->n) {
        if (lst->n >= (1ll << 30)) shakti_oom("v_dict_set");
        cap = (uint32_t)lst->n + 1u;
    }
    lst->L = x_realloc(lst->L, (size_t)cap * sizeof(V*), "v_dict_set");
    lst->_ht_cap = cap;
}
static void module_env_set(V *d, const char *key, V *val) {
    if (!d || d->owner_kind != V_OWNER_MODULE || !d->map_reg || !key) return;
    env_set((Env *)d->map_reg, key, val);
}
void v_dict_set(V *d, const char *key, V *val) {
    Pv(d->t != T_DICT)
    v_list_unshare(&d->keys);
    v_list_unshare(&d->vals);
    dict_ht_ensure(d);
    uint32_t h = fnv1a(key);
    if (d->_ht) {
        uint32_t mask = d->_ht_cap - 1, slot = h & mask;
        W(d->_ht[slot] != DICT_HT_EMPTY,{
            uint32_t idx = d->_ht[slot];
            if (d->keys->L[idx]->t == T_STR && strcmp(d->keys->L[idx]->s, key) == 0) {
                v_free(d->vals->L[idx]);
                d->vals->L[idx] = v_ref(val);
                module_env_set(d, key, val);
                return;
            }
            slot = (slot + 1) & mask;
        })
        dict_side_reserve(d->keys);
        dict_side_reserve(d->vals);
        d->keys->L[d->n] = v_str(key);
        d->vals->L[d->n] = v_ref(val);
        uint32_t new_idx = (uint32_t)d->n;
        d->n++; d->keys->n++; d->vals->n++;
        if (d->n * 4 > (int64_t)d->_ht_cap * 3) {
            dict_ht_rebuild(d);
        } else {
            d->_ht[slot] = new_idx;
        }
        module_env_set(d, key, val);
        return;
    }
    for (int64_t i = 0; i < d->n; i++) {
        if (d->keys->L[i]->t == T_STR && strcmp(d->keys->L[i]->s, key) == 0) {
            v_free(d->vals->L[i]);
            d->vals->L[i] = v_ref(val);
            module_env_set(d, key, val);
            return;
        }
    }
    dict_side_reserve(d->keys);
    dict_side_reserve(d->vals);
    d->keys->L[d->n] = v_str(key);
    d->vals->L[d->n] = v_ref(val);
    d->n++; d->keys->n++; d->vals->n++;
    if (d->n > DICT_HT_MIN) dict_ht_rebuild(d);
    module_env_set(d, key, val);
}
/* Append the pair k: val to d, adding k to the hash table; the caller has checked that k is not
   in d. The keys and vals are unshared first, as in v_dict_set: a dict can share them with another
   (f@ d's result shares d's keys). */
void v_dict_push(V *d, V *k, V *val) {
    uint32_t h;
    Pv(d->t != T_DICT)
    v_list_unshare(&d->keys);
    v_list_unshare(&d->vals);
    dict_side_reserve(d->keys);
    dict_side_reserve(d->vals);
    d->keys->L[d->n] = v_ref(k);
    d->vals->L[d->n] = v_ref(val);
    d->n++; d->keys->n++; d->vals->n++;
    if (!d->_ht) dict_ht_ensure(d);
    else if (d->n * 4 > (int64_t)d->_ht_cap * 3) dict_ht_rebuild(d);
    else if (dict_ht_hash(k, &h)) dict_ht_put(d, h, d->n - 1);
}
/* Position of the string key `key` in d, or -1. */
static int64_t dict_str_index(V *d, const char *key) {
    P(!d || d->t != T_DICT,-1)
    dict_ht_ensure(d);
    if (d->_ht) {
        uint32_t mask = d->_ht_cap - 1, slot = fnv1a(key) & mask;
        W(d->_ht[slot] != DICT_HT_EMPTY,{
            uint32_t idx = d->_ht[slot];
            if (d->keys->L[idx]->t == T_STR && strcmp(d->keys->L[idx]->s, key) == 0)
                return idx;
            slot = (slot + 1) & mask;
        })
        return -1;
    }
    for (int64_t i = 0; i < d->n; i++)
        if (d->keys->L[i]->t == T_STR && strcmp(d->keys->L[i]->s, key) == 0)
            return i;
    return -1;
}
/* Position of the number key k in d, or -1 (always for NaN, which equals no key). */
static int64_t dict_num_index(V *d, V *k) {
    double x = dict_num_val(k);
    P(x != x,-1)
    dict_ht_ensure(d);
    if (d->_ht) {
        uint32_t mask = d->_ht_cap - 1, slot = dict_num_hash(x) & mask;
        W(d->_ht[slot] != DICT_HT_EMPTY,{
            uint32_t idx = d->_ht[slot];
            V *key = d->keys->L[idx];
            if (dict_num_key(key) && dict_num_val(key) == x && dict_num_eq(key, k)) return idx;
            slot = (slot + 1) & mask;
        })
        return -1;
    }
    for (int64_t i = 0; i < d->n; i++) {
        V *key = d->keys->L[i];
        if (dict_num_key(key) && dict_num_val(key) == x && dict_num_eq(key, k)) return i;
    }
    return -1;
}
int64_t v_dict_hashed_index(V *d, V *k) {
    P(d->t != T_DICT,-1)
    if (k->t == T_STR) return dict_str_index(d, k->s);
    if (dict_num_key(k)) return dict_num_index(d, k);
    return DICT_UNHASHED;
}
V *v_dict_get(V *d, const char *key) {
    int64_t i = dict_str_index(d, key);
    return i < 0 ? NULL : d->vals->L[i];
}
int v_dict_delete_at(V *d, int64_t idx) {
    if(!d || d->t != T_DICT || idx < 0 || idx >= d->n) return 0;
    v_list_unshare(&d->keys);
    v_list_unshare(&d->vals);
    v_free(d->keys->L[idx]);
    v_free(d->vals->L[idx]);
    if(idx + 1 < d->n) {
        memmove(d->keys->L + idx, d->keys->L + idx + 1, (size_t)(d->n - idx - 1) * sizeof(V *));
        memmove(d->vals->L + idx, d->vals->L + idx + 1, (size_t)(d->n - idx - 1) * sizeof(V *));
    }
    d->n--;
    d->keys->n--;
    d->vals->n--;
    dict_ht_rebuild(d);
    return 1;
}
void v_serialize(V *v, FILE *fp) {
    if(!v) { fputc(T_NIL, fp); return; }
    fputc(v->t, fp);
    switch(v->t) {
    case T_BOOL:  fputc(v->j, fp); break;
    case T_INT:   fwrite(&v->j, 8, 1, fp); break;
    case T_CHAR:  fputc((unsigned char)v->j, fp); break;
    case T_FLOAT: fwrite(&v->f, 8, 1, fp); break;
    case T_STR: {
        int64_t len = strlen(v->s);
        fwrite(&len, 8, 1, fp);
        fwrite(v->s, 1, len, fp);
        break;
    }
    case T_DATE:
    case T_TIME:
    case T_DATETIME:
        fwrite(&v->j, 8, 1, fp);
        break;
    case T_IVEC: {
        fwrite(&v->n, 8, 1, fp);
        fwrite(v->J, 8, v->n, fp);
        break;
    }
    case T_FVEC: {
        fwrite(&v->n, 8, 1, fp);
        fwrite(v->F, 8, v->n, fp);
        break;
    }
    case T_BVEC: {
        fwrite(&v->n, 8, 1, fp);
        fwrite(v->B, 1, v->n, fp);
        break;
    }
    case T_CVEC: {
        fwrite(&v->n, 8, 1, fp);
        fwrite(v->B, 1, v->n, fp);
        break;
    }
    case T_IMAT:
    case T_FMAT:
    case T_BMAT:
    case T_CMAT: {
        int64_t cols = mat_cols(v);
        fwrite(&v->n, 8, 1, fp);
        fwrite(&cols, 8, 1, fp);
        if (v->t == T_IMAT) fwrite(v->J, 8, (size_t)(v->n * cols), fp);
        else if (v->t == T_FMAT) fwrite(v->F, 8, (size_t)(v->n * cols), fp);
        else fwrite(v->B, 1, (size_t)(v->n * cols), fp);
        break;
    }
    case T_LIST: {
        fwrite(&v->n, 8, 1, fp);
        for(int64_t i=0; i<v->n; i++) v_serialize(v->L[i], fp);
        break;
    }
    case T_DICT:
        v_serialize(v->keys, fp);
        v_serialize(v->vals, fp);
        break;
    case T_TABLE:
        v_serialize(v->keys, fp);
        v_serialize(v->vals, fp);
        break;
    }
}
/* Counts are checked against the bytes left in the file so a short file
 * cannot request large allocations. */
typedef struct {
    FILE *fp;
    int64_t left;
} Deser;
static int deser_getc(Deser *d) {
    int c = fgetc(d->fp);
    if (c != EOF) d->left--;
    return c;
}
static int deser_read(Deser *d, void *out, size_t size, int64_t n) {
    if (n <= 0) return 1;
    if ((uint64_t)n > (uint64_t)d->left / size) return 0;
    if (fread(out, size, (size_t)n, d->fp) != (size_t)n) return 0;
    d->left -= (int64_t)size * n;
    return 1;
}
static int deser_read_i64(Deser *d, int64_t *out) {
    return deser_read(d, out, 8, 1);
}
static int deser_fits(Deser *d, int64_t n, int64_t elem_size) {
    return n <= d->left / elem_size;
}
static int deser_len_ok(Deser *d, int64_t len) {
    return len >= 0 && len <= SHAKTI_DESER_MAX_LEN && deser_fits(d, len, 1);
}
static int deser_count_ok(Deser *d, int64_t n, int64_t elem_size) {
    return n >= 0 && n <= SHAKTI_DESER_MAX_LEN && deser_fits(d, n, elem_size);
}
static int deser_mat_dims_ok(Deser *d, int64_t rows, int64_t cols, int64_t elem_size, int64_t *cells_out) {
    if (rows < 0 || cols < 0 || rows > SHAKTI_DESER_MAX_LEN || cols > SHAKTI_DESER_MAX_LEN) return 0;
    if (rows == 0 || cols == 0) { *cells_out = 0; return 1; }
    if (rows > INT64_MAX / cols) return 0;
    *cells_out = rows * cols;
    return *cells_out <= SHAKTI_DESER_MAX_LEN && deser_fits(d, *cells_out, elem_size);
}
static V *v_deserialize_depth(Deser *d, int depth);

static V *v_deserialize_depth(Deser *d, int depth) {
    int t = deser_getc(d);
    P(t == EOF || t == T_NIL, v_nil())
    P(depth >= SHAKTI_DESER_MAX_DEPTH, v_err("deserialize: nesting too deep"))
    switch (t) {
    case T_BOOL: {
        int b = deser_getc(d);
        P(b == EOF, v_err("deserialize: truncated bool"))
        return v_bool(b);
    }
    case T_INT: {
        int64_t j;
        P(!deser_read_i64(d, &j), v_err("deserialize: truncated int"))
        return v_int(j);
    }
    case T_CHAR: {
        int b = deser_getc(d);
        P(b == EOF, v_err("deserialize: truncated char"))
        return v_char((unsigned char)b);
    }
    case T_FLOAT: {
        double f;
        P(!deser_read(d, &f, 8, 1), v_err("deserialize: truncated float"))
        return v_float(f);
    }
    case T_STR: {
        int64_t len;
        P(!deser_read_i64(d, &len) || !deser_len_ok(d, len), v_err("deserialize: bad string length"))
        char *s = malloc((size_t)len + 1);
        P(!s, v_err("deserialize: oom"))
        if (!deser_read(d, s, 1, len)) {
            free(s);
            return v_err("deserialize: truncated string");
        }
        s[len] = 0;
        V *r = v_str(s);
        free(s);
        return r;
    }
    case T_DATE: {
        int64_t j;
        P(!deser_read_i64(d, &j), v_err("deserialize: truncated date"))
        return v_date(j);
    }
    case T_TIME: {
        int64_t j;
        P(!deser_read_i64(d, &j), v_err("deserialize: truncated time"))
        return v_time(j);
    }
    case T_DATETIME: {
        int64_t j;
        P(!deser_read_i64(d, &j), v_err("deserialize: truncated datetime"))
        return v_datetime(j);
    }
    case T_IVEC: {
        int64_t n;
        P(!deser_read_i64(d, &n) || !deser_count_ok(d, n, 8), v_err("deserialize: bad ivec length"))
        V *r = v_ivec(n);
        if (!deser_read(d, r->J, 8, n)) { v_free(r); return v_err("deserialize: truncated ivec"); }
        return r;
    }
    case T_FVEC: {
        int64_t n;
        P(!deser_read_i64(d, &n) || !deser_count_ok(d, n, 8), v_err("deserialize: bad fvec length"))
        V *r = v_fvec(n);
        if (!deser_read(d, r->F, 8, n)) { v_free(r); return v_err("deserialize: truncated fvec"); }
        return r;
    }
    case T_BVEC: {
        int64_t n;
        P(!deser_read_i64(d, &n) || !deser_count_ok(d, n, 1), v_err("deserialize: bad bvec length"))
        V *r = v_bvec(n);
        if (!deser_read(d, r->B, 1, n)) { v_free(r); return v_err("deserialize: truncated bvec"); }
        return r;
    }
    case T_CVEC: {
        int64_t n;
        P(!deser_read_i64(d, &n) || !deser_count_ok(d, n, 1), v_err("deserialize: bad cvec length"))
        V *r = v_cvec(n);
        if (!deser_read(d, r->B, 1, n)) { v_free(r); return v_err("deserialize: truncated cvec"); }
        return r;
    }
    case T_IMAT: {
        int64_t rows, cols, cells;
        P(!deser_read_i64(d, &rows) || !deser_read_i64(d, &cols) || !deser_mat_dims_ok(d, rows, cols, 8, &cells),
          v_err("deserialize: bad imat shape"))
        V *r = v_imat(rows, cols);
        if (!deser_read(d, r->J, 8, cells)) { v_free(r); return v_err("deserialize: truncated imat"); }
        return r;
    }
    case T_FMAT: {
        int64_t rows, cols, cells;
        P(!deser_read_i64(d, &rows) || !deser_read_i64(d, &cols) || !deser_mat_dims_ok(d, rows, cols, 8, &cells),
          v_err("deserialize: bad fmat shape"))
        V *r = v_fmat(rows, cols);
        if (!deser_read(d, r->F, 8, cells)) { v_free(r); return v_err("deserialize: truncated fmat"); }
        return r;
    }
    case T_BMAT: {
        int64_t rows, cols, cells;
        P(!deser_read_i64(d, &rows) || !deser_read_i64(d, &cols) || !deser_mat_dims_ok(d, rows, cols, 1, &cells),
          v_err("deserialize: bad bmat shape"))
        V *r = v_bmat(rows, cols);
        if (!deser_read(d, r->B, 1, cells)) { v_free(r); return v_err("deserialize: truncated bmat"); }
        return r;
    }
    case T_CMAT: {
        int64_t rows, cols, cells;
        P(!deser_read_i64(d, &rows) || !deser_read_i64(d, &cols) || !deser_mat_dims_ok(d, rows, cols, 1, &cells),
          v_err("deserialize: bad cmat shape"))
        V *r = v_cmat(rows, cols);
        if (!deser_read(d, r->B, 1, cells)) { v_free(r); return v_err("deserialize: truncated cmat"); }
        return r;
    }
    case T_LIST: {
        int64_t n;
        P(!deser_read_i64(d, &n) || !deser_count_ok(d, n, 1), v_err("deserialize: bad list length"))
        V *r = v_list(n);
        for (int64_t i = 0; i < n; i++) {
            r->L[i] = v_deserialize_depth(d, depth + 1);
            if (r->L[i]->t == T_ERR) {
                V *err = r->L[i];
                r->L[i] = NULL;
                r->n = i;
                v_free(r);
                return err;
            }
        }
        return r;
    }
    case T_DICT: {
        V *k = v_deserialize_depth(d, depth + 1);
        if (k->t == T_ERR) return k;
        V *v = v_deserialize_depth(d, depth + 1);
        if (v->t == T_ERR) { v_free(k); return v; }
        V *r = v_dict(k, v);
        v_free(k);
        v_free(v);
        return r;
    }
    case T_TABLE: {
        V *k = v_deserialize_depth(d, depth + 1);
        if (k->t == T_ERR) return k;
        V *v = v_deserialize_depth(d, depth + 1);
        if (v->t == T_ERR) { v_free(k); return v; }
        V *r = v_table(k, v);
        v_free(k);
        v_free(v);
        return r;
    }
    }
    return v_nil();
}
V *v_deserialize(FILE *fp) {
    Deser d = {fp, (int64_t)SHAKTI_DESER_MAX_LEN * 8};
    struct stat sb;
    long pos = ftell(fp);
    if (fstat(fileno(fp), &sb) == 0 && S_ISREG(sb.st_mode) && pos >= 0)
        d.left = sb.st_size > (off_t)pos ? (int64_t)(sb.st_size - pos) : 0;
    return v_deserialize_depth(&d, 0);
}
static void table_cell_buf(V *col, int64_t r, char *buf, size_t cap) {
    buf[0] = 0;
    if (!col || r < 0) return;
    if (col->t == T_IVEC && r < col->n) snprintf(buf, cap, "%lld", (long long)col->J[r]);
    else if (col->t == T_FVEC && r < col->n) snprintf(buf, cap, "%g", nan_unsigned(col->F[r]));
    else if (col->t == T_CVEC && r < col->n) snprintf(buf, cap, "0x%02x", (int)col->B[r]);
    else if (col->t == T_BVEC && r < col->n) snprintf(buf, cap, "%s", col->B[r] ? "True" : "False");
    else if (col->t == T_LIST && r < col->n) {
        V *el = col->L[r];
        if (el) { char *s = v_to_str(el); snprintf(buf, cap, "%s", s ? s : ""); free(s); }
        else snprintf(buf, cap, "None");
    } else if (is_mat_t(col->t) && r < col->n) {
        V *rw = v_mat_row(col, r);
        char *s = v_to_str(rw);
        snprintf(buf, cap, "%s", s ? s : "");
        free(s);
        v_free(rw);
    }
}
static void print_val_in(V *v, FILE *fp, int repr_mode, int depth);
static void print_val_depth(V *v, FILE *fp, int repr_mode, int depth) {
    if (!v || !walk_marks(v)) { print_val_in(v, fp, repr_mode, depth); return; }
    if (!walk_in(v)) { fprintf(fp, v->t == T_DICT ? "{...}" : "[...]"); return; }
    print_val_in(v, fp, repr_mode, depth);
    walk_out(v);
}
static void print_val_in(V *v, FILE *fp, int repr_mode, int depth) {
    if (depth >= SHAKTI_PRINT_MAX_DEPTH) { fprintf(fp, "..."); return; }
    if(!v) { fprintf(fp, "None"); return; }
    switch(v->t) {
    case T_NIL:  fprintf(fp, "None"); break;
    case T_BOOL: fprintf(fp, "%s", v->j ? "True" : "False"); break;
    case T_INT:  fprintf(fp, "%lld", (long long)v->j); break;
    case T_CHAR: fprintf(fp, "0x%02x", (int)(unsigned char)v->j); break;
    case T_DATETIME: {
        char buf[32];
        shakti_format_datetime_ms(v->j, buf, sizeof buf);
        if(repr_mode) fprintf(fp, "\"%s\"", buf);
        else fprintf(fp, "%s", buf);
        break;
    }
    case T_DATE: {
        char buf[16];
        shakti_format_date_ms(v->j, buf, sizeof buf);
        if(repr_mode) fprintf(fp, "date(\"%s\")", buf);
        else fprintf(fp, "%s", buf);
        break;
    }
    case T_TIME: {
        char buf[20];
        shakti_format_time_ms(v->j, buf, sizeof buf);
        if(repr_mode) fprintf(fp, "time_ms(%lld)", (long long)v->j);
        else fprintf(fp, "%s", buf);
        break;
    }
    case T_FLOAT:{
        double d = nan_unsigned(v->f);
        if (repr_mode) {
            char tmp[64];
            snprintf(tmp, sizeof tmp, "%.17g", d);
            fprintf(fp, "%s", tmp);
            if (!strchr(tmp, '.') && !strchr(tmp, 'e') && !strchr(tmp, 'E') && strcmp(tmp, "nan") && strcmp(tmp, "inf") && strcmp(tmp, "-inf"))
                fprintf(fp, ".0");
        } else if(d < 1e15 && d > -1e15 && d == (int64_t)d)
            fprintf(fp, "%.1f", d);
        else fprintf(fp, "%.17g", d);
        break;
    }
    case T_STR:
        if(repr_mode) {
            fputc('"', fp);
            for (const unsigned char *p = (const unsigned char *)v->s; *p; p++) {
                if (*p == '"' || *p == '\\') fprintf(fp, "\\%c", *p);
                else if (*p == '\n') fputs("\\n", fp);
                else if (*p == '\r') fputs("\\r", fp);
                else if (*p == '\t') fputs("\\t", fp);
                else fputc(*p, fp);
            }
            fputc('"', fp);
        } else fprintf(fp, "%s", v->s);
        break;
    case T_ERR: fprintf(fp, "Error: %s", v->s); break;
    case T_IVEC:
        fprintf(fp, "[");
        for(int64_t i=0;i<v->n;i++) { if(i) fprintf(fp,", "); fprintf(fp,"%lld",(long long)v->J[i]); }
        fprintf(fp, "]"); break;
    case T_FVEC:
        fprintf(fp, "[");
        for(int64_t i=0;i<v->n;i++) {
            if(i) fprintf(fp,", ");
            double d = v->F[i];
            if(d < 1e15 && d > -1e15 && d == (int64_t)d) fprintf(fp,"%.1f",d);
            else fprintf(fp,"%g",nan_unsigned(d));
        }
        fprintf(fp, "]"); break;
    case T_BVEC:
        fprintf(fp, "[");
        for(int64_t i=0;i<v->n;i++) { if(i) fprintf(fp,", "); fprintf(fp,"%s",v->B[i]?"True":"False"); }
        fprintf(fp, "]"); break;
    case T_CVEC:
        if (v->n <= 0) { fprintf(fp, "list[char](0)"); break; }
        if (v->n == 1) { fprintf(fp, "[0x%02x]", (int)v->B[0]); break; }
        /* 3/4-byte blobs would parse as 0x RGB/ARGB ints — print 0c… instead. */
        fprintf(fp, (v->n == 3 || v->n == 4) ? "0c" : "0x");
        for (int64_t i = 0; i < v->n; i++) fprintf(fp, "%02x", (int)v->B[i]);
        break;
    case T_IMAT:
    case T_FMAT:
    case T_BMAT:
    case T_CMAT:
        print_mat_val(v, fp, repr_mode);
        break;
    case T_LIST: {
        /* Fast path: homogeneous int/float lists avoid per-element recursion. */
        int all_int = v->n > 0, all_float = v->n > 0;
        for (int64_t i = 0; i < v->n && (all_int || all_float); i++) {
            if (!v->L[i] || v->L[i]->t != T_INT) all_int = 0;
            if (!v->L[i] || v->L[i]->t != T_FLOAT) all_float = 0;
        }
        fprintf(fp, "[");
        if (all_int) {
            for (int64_t i = 0; i < v->n; i++) {
                if (i) fprintf(fp, ", ");
                fprintf(fp, "%lld", (long long)v->L[i]->j);
            }
        } else if (all_float) {
            for (int64_t i = 0; i < v->n; i++) {
                if (i) fprintf(fp, ", ");
                double d = v->L[i]->f;
                if (d < 1e15 && d > -1e15 && d == (int64_t)d) fprintf(fp, "%.1f", d);
                else fprintf(fp, "%g", nan_unsigned(d));
            }
        } else {
            for (int64_t i = 0; i < v->n; i++) {
                if (i) fprintf(fp, ", ");
                print_val_depth(v->L[i], fp, 1, depth + 1);
            }
        }
        fprintf(fp, "]");
        break;
    }
    case T_DICT:
        fprintf(fp, "{");
        for(int64_t i=0;i<v->n;i++) {
            if(i) fprintf(fp,", ");
            print_val_depth(v->keys->L[i],fp,1,depth+1);
            fprintf(fp,": ");
            print_val_depth(v->vals->L[i],fp,1,depth+1);
        }
        fprintf(fp, "}"); break;
    case T_TABLE: {
        V *cols = v->keys, *data = v->vals;
        int nc = cols->n;
        int64_t nr = v->n;
        int *widths = calloc(nc, sizeof(int));
        if (!widths) { fprintf(fp, "[table]\n"); break; }
        for(int c=0;c<nc;c++) {
            int w = strlen(cols->L[c]->s);
            V *col = data->L[c];
            for(int64_t r=0;r<nr && r<20;r++) {
                char buf[64];
                table_cell_buf(col, r, buf, sizeof buf);
                int l=strlen(buf); if(l>w) w=l;
            }
            widths[c]=w;
        }
        for(int c=0;c<nc;c++) fprintf(fp, "%-*s  ", widths[c], cols->L[c]->s);
        fprintf(fp,"\n");
        for(int c=0;c<nc;c++) { for(int i=0;i<widths[c];i++) fputc('-',fp); fprintf(fp,"  "); }
        fprintf(fp,"\n");
        for(int64_t r=0;r<nr && r<20;r++) {
            for(int c=0;c<nc;c++) {
                V *col=data->L[c]; char buf[64];
                table_cell_buf(col, r, buf, sizeof buf);
                fprintf(fp,"%-*s  ",widths[c],buf);
            }
            fprintf(fp,"\n");
        }
        if(nr>20) fprintf(fp,"... %lld more rows\n",(long long)(nr-20));
        free(widths); break;
    }
    case T_FN: fprintf(fp, "<fn>"); break;
    case T_INPUT: fprintf(fp, "<input>"); break;
    case T_SUBPROCESS: fprintf(fp, "<proc>"); break;
    }
}
void print_val(V *v, FILE *fp, int repr_mode) {
    print_val_depth(v, fp, repr_mode, 0);
}
void v_print(V *v, int nl) { print_val(v, stdout, 0); if(nl) putchar('\n'); }

/* Fast path: format a homogeneous int list / ivec without OPEN_MEMSTREAM. */
static char *v_repr_int_seq(int64_t n, int64_t (*at)(void *, int64_t), void *ctx) {
    /* Worst case: each int is 20 digits + ", " (2) + brackets. */
    size_t cap = (size_t)n * 22 + 3;
    if (n == 0) cap = 3;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    size_t pos = 0;
    buf[pos++] = '[';
    for (int64_t i = 0; i < n; i++) {
        if (i) {
            buf[pos++] = ',';
            buf[pos++] = ' ';
        }
        int w = snprintf(buf + pos, cap - pos, "%lld", (long long)at(ctx, i));
        if (w < 0 || (size_t)w >= cap - pos) {
            free(buf);
            return NULL;
        }
        pos += (size_t)w;
    }
    if (pos + 1 >= cap) {
        free(buf);
        return NULL;
    }
    buf[pos++] = ']';
    buf[pos] = 0;
    return buf;
}
static int64_t repr_ivec_at(void *ctx, int64_t i) { return ((V *)ctx)->J[i]; }
static int64_t repr_list_int_at(void *ctx, int64_t i) { return ((V *)ctx)->L[i]->j; }

char *v_repr(V *v) {
    if (v && v->t == T_IVEC && v->n == 0) return strdup("list[int]()");
    if (v && v->t == T_IVEC) {
        char *r = v_repr_int_seq(v->n, repr_ivec_at, v);
        if (r) return r;
    }
    if (v && v->t == T_LIST && v->n > 0) {
        int all_int = 1;
        for (int64_t i = 0; i < v->n; i++) {
            if (!v->L[i] || v->L[i]->t != T_INT) { all_int = 0; break; }
        }
        if (all_int) {
            char *r = v_repr_int_seq(v->n, repr_list_int_at, v);
            if (r) return r;
        }
    }
    char *buf = NULL; size_t sz = 0;
    FILE *fp = OPEN_MEMSTREAM(&buf, &sz);
    print_val(v, fp, 1);
    CLOSE_MEMSTREAM(fp, &buf, &sz);
    return buf;
}
char *v_to_str(V *v) {
    char *buf = NULL; size_t sz = 0;
    FILE *fp = OPEN_MEMSTREAM(&buf, &sz);
    print_val(v, fp, 0);
    CLOSE_MEMSTREAM(fp, &buf, &sz);
    return buf;
}
