// SPDX-License-Identifier: Apache-2.0
/* shakti/src/eval.c — tree-walk evaluator */
#include "shakti_internal.h"
#include "input.h"
#ifdef SHAKTI_HAVE_IEFS
#include "iefs_format.h"
#include "iefs_io.h"
#include "iefs_map.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#if defined(__APPLE__) || defined(__linux__)
#include <pthread.h>
#endif
#if defined(__linux__)
#include <sys/auxv.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
extern char **environ;
#endif

void shakti_clear_flow(void) {
    g_breaking = 0;
    g_continuing = 0;
    g_returning = 0;
    if (g_retval) { v_free(g_retval); g_retval = NULL; }
}
static int g_call_depth;
static int g_call_depth_limit = -1;
/* Item-by-item comparison while SQL where / select / update / delete is evaluating. */
static int g_sql_zip;
/* `not` of a per-row bool is only flipped while a where expression runs. */
static int g_sql_where;
static uintptr_t g_stack_floor;   /* eval_fn refuses a call whose frame is below this address; 0: none */
static uintptr_t g_stack_limit;   /* eval raises an error once its frame is below this address; 0: none */

#ifdef SHAKTI_HAVE_IEFS
/* Map a .iefs path. A compressed file cannot be mapped; load it instead. */
static V *sql_open_iefs(const char *path) {
    V *t = iefs_store_map(path, IEFS_MAP_PAGES_THP);
    if (t && t->t == T_ERR && t->s && strstr(t->s, "requires iefs.load")) {
        v_free(t);
        t = iefs_store_read(path);
    }
    return t;
}
#endif

/* Raise g_error and free assign temps when materializing a mapped column fails. */
static V *assign_map_oom(V *a, V *b, V *c, V *d) {
    g_error = 1;
    if (g_error_val) { v_free(g_error_val); g_error_val = NULL; }
    g_error_val = v_err("iefs: out of memory materializing mapped column");
    if (a) v_free(a);
    if (b) v_free(b);
    if (c) v_free(c);
    if (d) v_free(d);
    return v_nil();
}
/* t.name: val — NULL when val can be a column of t: a vector, list or matrix with
 * t's height (any height when t has no columns yet); otherwise the error. */
static V *table_col_check(V *t, V *val) {
    if (val->t == T_ERR) return v_ref(val);
    if (!is_vec_t(val->t) && val->t != T_LIST && !is_mat_t(val->t))
        return v_errf("table column must be a vector, list or matrix, not %s", type_name(val->t));
    if (t->keys->n > 0 && val->n != t->n) return v_err("table column length mismatch");
    return NULL;
}
#define FSTR_FMT_MAX_FIELD 100
static int fstr_fmt_field(const char **pp) {
    const char *p = *pp;
    int v = 0;
    while (*p >= '0' && *p <= '9') {
        if (v <= FSTR_FMT_MAX_FIELD) v = v * 10 + (*p - '0');
        p++;
    }
    *pp = p;
    return v <= FSTR_FMT_MAX_FIELD;
}
/* 1 = valid, 0 = malformed, -1 = width or precision above FSTR_FMT_MAX_FIELD. */
static int fstr_fmt_valid(const char *spec) {
    const char *p = spec;
    int ok = 1;
    if (!p || !*p || strlen(spec) > 32) return 0;
    while (*p == '-' || *p == '+' || *p == ' ' || *p == '0' || *p == '#') p++;
    if (!fstr_fmt_field(&p)) ok = -1;
    if (*p == '.') {
        p++;
        if (!fstr_fmt_field(&p)) ok = -1;
    }
    switch (*p) {
    case 'e': case 'E': case 'f': case 'F':
    case 'g': case 'G': case 'a': case 'A':
        p++;
        break;
    default:
        return 0;
    }
    return *p == '\0' ? ok : 0;
}
static int slice_span_count(int64_t start, int64_t stop, int64_t step, int64_t *count) {
    int64_t span, sm1, q, nstep;
    if (step > 0) {
        if (start >= stop) { *count = 0; return 0; }
        if (__builtin_sub_overflow(stop, start, &span)) return -1;
        if (__builtin_sub_overflow(span, 1, &sm1)) return -1;
        q = sm1 / step;
        if (__builtin_add_overflow(q, 1, count)) return -1;
        return 0;
    }
    if (start <= stop) { *count = 0; return 0; }
    if (step == INT64_MIN) return -1;
    nstep = -step;
    if (__builtin_sub_overflow(start, stop, &span)) return -1;
    if (__builtin_sub_overflow(span, 1, &sm1)) return -1;
    q = sm1 / nstep;
    if (__builtin_add_overflow(q, 1, count)) return -1;
    return 0;
}
static int slice_at(int64_t start, int64_t k, int64_t step, int64_t len, int64_t *idx) {
    int64_t prod, i;
    if (__builtin_mul_overflow(k, step, &prod)) return -1;
    if (__builtin_add_overflow(start, prod, &i)) return -1;
    if (i < 0 || i >= len) return -1;
    *idx = i;
    return 0;
}
static V *eval_slice(V *obj, V *start_v, V *stop_v, V *step_v) {
    int64_t len = 0;
    if(obj->t==T_ERR) return v_ref(obj);
    if(obj->t==T_STR) len = strlen(obj->s);
    else if(obj->t==T_IVEC||obj->t==T_FVEC||obj->t==T_BVEC||obj->t==T_CVEC||obj->t==T_LIST) len = obj->n;
    else if(is_mat_t(obj->t)) len = obj->n;
    else return v_err("object is not sliceable");
    /* bounds and step are ints (a char counts, as in an index) or None; an error passes through */
    V *bv[3] = {start_v, stop_v, step_v};
    for (int k = 0; k < 3; k++) {
        if (bv[k]->t == T_ERR) return v_ref(bv[k]);
        if (bv[k]->t != T_NIL && bv[k]->t != T_INT && bv[k]->t != T_CHAR)
            return v_err(k < 2 ? "slice bound must be an int" : "slice step must be an int");
    }
    int64_t step  = step_v->t==T_NIL  ? 1 : step_v->j;
    P(step == 0,v_err("slice step cannot be zero"))
    int64_t start = start_v->t==T_NIL ? (step>0 ? 0 : len-1) : start_v->j;
    int64_t stop  = stop_v->t==T_NIL  ? (step>0 ? len : -len-1) : stop_v->j;
    if (start < 0) start += len;
    if (start < 0) start = step > 0 ? 0 : -1;
    if (stop < 0) stop += len;
    if (stop < 0) stop = step > 0 ? 0 : -1;
    if(start >= len) start = step>0 ? len : len-1;
    if(stop > len) stop = len;
    int64_t count = 0;
    if (slice_span_count(start, stop, step, &count)) return v_err("slice step overflow");
    if(obj->t==T_STR) {
        char *r = malloc((size_t)count+1);
        if (!r) return v_err("slice: oom");
        int64_t j=0;
        for (int64_t k = 0; k < count; k++) {
            int64_t i;
            if (slice_at(start, k, step, len, &i)) { free(r); return v_err("slice step overflow"); }
            r[j++] = obj->s[i];
        }
        r[j]=0;
        V *v = v_str(r); free(r); return v;
    }
    if(obj->t==T_IVEC) {
        V *r=v_ivec(count);
        for (int64_t k = 0; k < count; k++) {
            int64_t i;
            if (slice_at(start, k, step, len, &i)) { v_free(r); return v_err("slice step overflow"); }
            r->J[k] = obj->J[i];
        }
        return r;
    }
    if(obj->t==T_FVEC) {
        V *r=v_fvec(count);
        for (int64_t k = 0; k < count; k++) {
            int64_t i;
            if (slice_at(start, k, step, len, &i)) { v_free(r); return v_err("slice step overflow"); }
            r->F[k] = obj->F[i];
        }
        return r;
    }
    if(obj->t==T_BVEC) {
        V *r=v_bvec(count);
        for (int64_t k = 0; k < count; k++) {
            int64_t i;
            if (slice_at(start, k, step, len, &i)) { v_free(r); return v_err("slice step overflow"); }
            r->B[k] = obj->B[i];
        }
        return r;
    }
    if(obj->t==T_CVEC) {
        V *r=v_cvec(count);
        for (int64_t k = 0; k < count; k++) {
            int64_t i;
            if (slice_at(start, k, step, len, &i)) { v_free(r); return v_err("slice step overflow"); }
            r->B[k] = obj->B[i];
        }
        return r;
    }
    if(obj->t==T_LIST) {
        V *r=v_list(count);
        for (int64_t k = 0; k < count; k++) {
            int64_t i;
            if (slice_at(start, k, step, len, &i)) { v_free(r); return v_err("slice step overflow"); }
            r->L[k] = v_ref(obj->L[i]);
        }
        v_specialize(r);
        return r;
    }
    if(is_mat_t(obj->t)) {
        int64_t cols = mat_cols(obj);
        V *r = obj->t == T_IMAT ? (V *)v_imat(count, cols)
            : obj->t == T_CMAT ? (V *)v_cmat(count, cols)
            : (obj->t == T_FMAT ? (V *)v_fmat(count, cols) : (V *)v_bmat(count, cols));
        for (int64_t k = 0; k < count; k++) {
            int64_t i;
            if (slice_at(start, k, step, len, &i)) { v_free(r); return v_err("slice step overflow"); }
            if (obj->t == T_IMAT)
                memcpy(r->J + mat_idx(r, k, 0), obj->J + mat_idx(obj, i, 0), (size_t)cols * 8);
            else if (obj->t == T_FMAT)
                memcpy(r->F + mat_idx(r, k, 0), obj->F + mat_idx(obj, i, 0), (size_t)cols * 8);
            else
                memcpy(r->B + mat_idx(r, k, 0), obj->B + mat_idx(obj, i, 0), (size_t)cols);
        }
        return r;
    }
    return v_nil();
}
static void for_set_vars(Node *vars, V *item, Env *e) {
    if(vars->type == N_LIST) {
        /* for a, b in xs unpacks each item that is a list or a vector (a matrix's row) into the
           names in order, as a, b : v does (which also refuses a different number of items) */
        if(item->t == T_LIST) {
            for(int j=0; j<vars->nch && j<item->n; j++)
                env_set(e, vars->ch[j]->sval, item->L[j]);
        } else if(item->t==T_IVEC||item->t==T_FVEC||item->t==T_CVEC||item->t==T_BVEC) {
            for(int j=0; j<vars->nch && j<item->n; j++) {
                V *elem;
                if(item->t==T_IVEC) elem=v_int(item->J[j]);
                else if(item->t==T_FVEC) elem=v_float(item->F[j]);
                else if(item->t==T_CVEC) elem=v_char(item->B[j]);
                else elem=v_bool(item->B[j] != 0);
                env_set(e, vars->ch[j]->sval, elem);
                v_free(elem);
            }
        }
    } else {
        env_set(e, vars->sval, item);
    }
}
static V *eval_select_name(Node *n, Env *e) {
    P(!n,v_nil())
    P(n->type == N_NAME,v_str(n->sval))
    if(n->type == N_LIST) {
        V *r = v_list(n->nch);
        i(n->nch,r->L[i] = eval_select_name(n->ch[i], e))
        return r;
    }
    return eval(n, e);
}
static V *eval_select_cols(Node *n, Env *e) {
    P(!n,v_nil())
    P(n->type != N_LIST,eval_select_name(n, e))
    V *r = v_list(n->nch);
    i(n->nch,r->L[i] = eval_select_name(n->ch[i], e))
    return r;
}
static V *eval_with_table_columns(V *tbl, Node *expr, Env *e);
static int select_agg_name(const char *s) {
    static const char *k[] = {"count", "sum", "avg", "min", "max", "first", "last", NULL};
    if (!s) return 0;
    for (int i = 0; k[i]; i++) if (!strcmp(s, k[i])) return 1;
    return 0;
}
static int node_is_agg_call(Node *n) {
    return n && n->type == N_CALL && n->nch >= 2 && n->ch[0] && n->ch[0]->type == N_NAME
        && select_agg_name(n->ch[0]->sval);
}
static int node_is_agg_assign(Node *n) {
    return n && n->type == N_ASSIGN && n->nch >= 2 && node_is_agg_call(n->ch[1]);
}
static int select_node_computed(Node *n) {
    if (!n || n->type == N_NONE) return 0;
    if (n->type == N_ASSIGN) return !node_is_agg_assign(n);
    if (n->type != N_LIST) return 0;
    for (int i = 0; i < n->nch; i++)
        if (n->ch[i] && n->ch[i]->type == N_ASSIGN && !node_is_agg_assign(n->ch[i])) return 1;
    return 0;
}
static int select_has_agg(Node *n) {
    if (!n) return 0;
    if (node_is_agg_call(n) || node_is_agg_assign(n)) return 1;
    if (n->type != N_LIST) return 0;
    for (int i = 0; i < n->nch; i++) if (select_has_agg(n->ch[i])) return 1;
    return 0;
}
static V *table_with_col(V *t, const char *name, V *col) {
    int64_t nc = t->keys->n;
    V *keys = v_list(nc + 1);
    V *data = v_list(nc + 1);
    for (int64_t i = 0; i < nc; i++) {
        keys->L[i] = v_ref(t->keys->L[i]);
        data->L[i] = v_ref(t->vals->L[i]);
    }
    keys->L[nc] = v_str(name);
    data->L[nc] = v_ref(col);
    V *r = v_table(keys, data);
    v_free(keys);
    v_free(data);
    return r;
}
/* Aggregate calls become the string list table_sql_select already understands.
 * An expression argument is stored on the table under a hidden name. */
static V *select_lower_aggs(V *from, Node *cols_n, Env *e, V **out_cols) {
    *out_cols = v_list(0);
    Node *one = cols_n;
    Node **items = cols_n && cols_n->type == N_LIST ? cols_n->ch : &one;
    int nitems = cols_n && cols_n->type == N_LIST ? cols_n->nch : (cols_n ? 1 : 0);
    V *tbl = v_ref(from);
    int seq = 0;
    for (int i = 0; i < nitems; i++) {
        Node *item = items[i];
        Node *call = NULL;
        const char *alias = NULL;
        if (node_is_agg_assign(item)) {
            alias = item->ch[0]->sval;
            call = item->ch[1];
        } else if (node_is_agg_call(item)) {
            call = item;
        } else if (item && item->type == N_NAME) {
            v_list_append_own(*out_cols, v_str(item->sval));
            continue;
        } else if (item && item->type == N_ASSIGN) {
            v_free(tbl);
            v_free(*out_cols);
            *out_cols = NULL;
            return v_err("select: computed column with aggregate");
        } else {
            v_free(tbl);
            v_free(*out_cols);
            *out_cols = NULL;
            return v_err("select: bad column list");
        }
        const char *kw = call->ch[0]->sval;
        Node *arg = call->ch[1];
        char hidden[32];
        const char *src;
        hidden[0] = 0;
        if (arg && arg->type == N_NAME) {
            src = arg->sval;
        } else {
            snprintf(hidden, sizeof hidden, "__agg%d", seq++);
            V *val = eval_with_table_columns(tbl, arg, e);
            if (g_error || !val || val->t == T_ERR) {
                v_free(tbl);
                v_free(*out_cols);
                *out_cols = NULL;
                if (val && val->t == T_ERR) return val;
                v_free(val);
                return v_err("select: bad aggregate");
            }
            V *col = sql_column_value(val, tbl->n, "select");
            v_free(val);
            if (!col || col->t == T_ERR) {
                v_free(tbl);
                v_free(*out_cols);
                *out_cols = NULL;
                return col ? col : v_err("select: bad aggregate");
            }
            V *next = table_with_col(tbl, hidden, col);
            v_free(col);
            v_free(tbl);
            if (!next || next->t == T_ERR) {
                v_free(*out_cols);
                *out_cols = NULL;
                return next ? next : v_err("select: bad aggregate");
            }
            tbl = next;
            src = hidden;
        }
        v_list_append_own(*out_cols, v_str(kw));
        v_list_append_own(*out_cols, v_str(src));
        /* first/last always carry "=name", so `select first, name` stays two
         * columns and `select first name` stays the aggregate. */
        if (alias || (arg && arg->type != N_NAME) || !strcmp(kw, "first") || !strcmp(kw, "last")) {
            const char *out = alias ? alias : (arg && arg->type != N_NAME ? kw : src);
            char buf[160];
            snprintf(buf, sizeof buf, "=%s", out ? out : kw);
            v_list_append_own(*out_cols, v_str(buf));
        }
    }
    return tbl;
}
static V *select_finish(V *r, Node *n) {
    if (!r || r->t != T_TABLE || !n) return r;
    Node *ord = n->nch > 4 ? n->ch[4] : NULL;
    Node *lim = n->nch > 5 ? n->ch[5] : NULL;
    int has_ord = ord && ord->type == N_NAME && ord->sval;
    int has_lim = lim && lim->type == N_INT;
    if (!has_ord && !has_lim) return r;
    V *s = table_order_limit(r, has_ord ? ord->sval : NULL, has_ord ? (int)ord->ival : 0,
                             has_lim, has_lim ? lim->ival : 0);
    v_free(r);
    return s;
}
static int lambda_binds_name(Node *n, const char *s) {
    Node *params = n->nch > 0 ? n->ch[0] : NULL;
    if (!params) return 0;
    for (int i = 0; i < params->nch; i++) {
        Node *p = params->ch[i];
        if (p && p->type == N_NAME && p->sval && !strcmp(p->sval, s)) return 1;
    }
    return 0;
}
/* A lambda parameter is a binding. Defaults are still outer references. */
static int node_has_name(Node *n, const char *s) {
    if (!n || !s) return 0;
    if (n->type == N_LAMBDA) {
        if (n->nch > 2 && node_has_name(n->ch[2], s)) return 1;
        if (lambda_binds_name(n, s)) return 0;
        return n->nch > 1 && node_has_name(n->ch[1], s);
    }
    if (n->type == N_NAME && n->sval && !strcmp(n->sval, s)) return 1;
    for (int i = 0; i < n->nch; i++)
        if (node_has_name(n->ch[i], s)) return 1;
    return 0;
}
/* 1 when where names this computed column, so it has to be evaluated on every source row. */
static int assign_needed_by_where(Node *item, Node *where) {
    if (!where || where->type == N_NONE) return 0;
    if (!item || item->type != N_ASSIGN || item->nch < 1 || !item->ch[0] || item->ch[0]->type != N_NAME)
        return 0;
    return node_has_name(where, item->ch[0]->sval);
}
/* phase 1: only columns where names (nil placeholder otherwise). phase 2: the rest.
 * An error value is kept in *errv (the first one) and the rest of this phase still run. */
static V *eval_select_computed(Node *n, V *tbl, Env *e, V **errv, int phase, Node *where_expr) {
    *errv = NULL;
    P(!n || n->type == N_NONE,v_nil())
    Node *one = n;
    Node **items = n->type == N_LIST ? n->ch : &one;
    int nitems = n->type == N_LIST ? n->nch : 1;
    Env *inner = env_new(e);
    if (tbl && tbl->t == T_TABLE) {
        V *cn = tbl->keys, *dv = tbl->vals;
        for (int64_t i = 0; i < cn->n; i++)
            env_set(inner, cn->L[i]->s, dv->L[i]);
    }
    V *r = v_list(0);
    for (int i = 0; i < nitems; i++) {
        Node *item = items[i];
        int is_as = item->type == N_ASSIGN && item->nch >= 2 && item->ch[0]->type == N_NAME;
        int need = is_as && assign_needed_by_where(item, where_expr);
        if ((phase == 1 && !need) || (phase == 2 && need)) {
            v_list_append_own(r, v_nil());
            continue;
        }
        if (is_as) {
            g_sql_zip++;
            V *val = eval(item->ch[1], inner);
            g_sql_zip--;
            if (g_error) {
                env_leave(inner);
                v_free(r);
                v_free(*errv); *errv = NULL;
                return val ? val : v_err("select: value error");
            }
            if (!val || val->t == T_ERR) {
                if (!*errv) *errv = val ? val : v_err("select: value error");
                else v_free(val);
                continue;
            }
            V *col = sql_column_value(val, tbl->n, "select");
            v_free(val);
            if (!col || col->t == T_ERR) {
                if (!*errv) *errv = col ? col : v_err("select: value error");
                else v_free(col);
                continue;
            }
            V *dk = v_list(1);
            dk->L[0] = v_str(item->ch[0]->sval);
            V *dv = v_list(1);
            dv->L[0] = col;
            v_list_append_own(r, v_dict_own(dk, dv));
        } else {
            v_list_append_own(r, eval_select_name(item, e));
        }
    }
    env_leave(inner);
    return r;
}
static V *filter_computed_cols(V *cols, V *mask) {
    if (!cols || cols->t != T_LIST) return NULL;
    for (int64_t i = 0; i < cols->n; i++) {
        V *item = cols->L[i];
        if (!item || item->t != T_DICT || item->n != 1 || !item->vals) continue;
        V *f = vec_filter(item->vals->L[0], mask);
        if (!f || f->t == T_ERR) return f ? f : v_err("select: bad filter");
        v_free(item->vals->L[0]);
        item->vals->L[0] = f;
    }
    return NULL;
}
static V *merge_select_cols(V *a, V *b) {
    int a_ok = a && a->t == T_LIST;
    int b_ok = b && b->t == T_LIST;
    int64_t n = a_ok ? a->n : (b_ok ? b->n : 0);
    V *r = v_list(n);
    for (int64_t i = 0; i < n; i++) {
        V *x = a_ok && i < a->n ? a->L[i] : NULL;
        V *y = b_ok && i < b->n ? b->L[i] : NULL;
        V *take = (x && x->t != T_NIL) ? x : y;
        r->L[i] = v_ref(take);
    }
    return r;
}
static V *eval_with_table_columns(V *tbl, Node *expr, Env *e) {
    P(!expr || expr->type == N_NONE,v_nil())
    Env *inner = env_new(e);
    if(tbl && tbl->t == T_TABLE) {
        V *cn = tbl->keys, *dv = tbl->vals;
        for(int64_t i = 0; i < cn->n; i++)
            env_set(inner, cn->L[i]->s, dv->L[i]);
    }
    g_sql_zip++;
    V *r = eval(expr, inner);
    g_sql_zip--;
    env_leave(inner);
    return r;
}
/* where of a computed select also sees those projected columns, at full height. */
static V *eval_select_where(V *tbl, V *cols, Node *expr, Env *e) {
    P(!expr || expr->type == N_NONE,v_nil())
    Env *inner = env_new(e);
    if(tbl && tbl->t == T_TABLE) {
        V *cn = tbl->keys, *dv = tbl->vals;
        for(int64_t i = 0; i < cn->n; i++)
            env_set(inner, cn->L[i]->s, dv->L[i]);
    }
    if (cols && cols->t == T_LIST) {
        for (int64_t i = 0; i < cols->n; i++) {
            V *item = cols->L[i];
            if (!item || item->t != T_DICT || item->n != 1) continue;
            V *k = item->keys->L[0], *val = item->vals->L[0];
            if (k && k->t == T_STR && val) env_set(inner, k->s, val);
        }
    }
    g_sql_zip++;
    g_sql_where++;
    V *r = eval(expr, inner);
    g_sql_where--;
    g_sql_zip--;
    env_leave(inner);
    return r;
}
static V *eval_name_list(Node *n) {
    P(!n || n->type == N_NONE,v_nil())
    P(n->type == N_NAME,v_str(n->sval))
    P(n->type != N_LIST,v_err("expected column name list"))
    V *r = v_list(n->nch);
    for(int i = 0; i < n->nch; i++) {
        if(n->ch[i]->type != N_NAME)
            { v_free(r); return v_err("expected column name"); }
        r->L[i] = v_str(n->ch[i]->sval);
    }
    return r;
}
/* INSERT VALUES must stay a heterogeneous T_LIST. Generic N_LIST eval promotes
 * all-int / all-num literals to ivec/fvec; table_sql_insert then reads vals->L[i]
 * and segfaults (union alias with J/F). */
static V *eval_insert_values(Node *n, Env *e) {
    P(!n || n->type != N_LIST,v_err("insert: need values list"))
    V *r = v_list(n->nch);
    for (int i = 0; i < n->nch; i++) {
        V *el = eval(n->ch[i], e);
        if (g_error || !el || el->t == T_ERR) {
            r->n = i;
            v_free(r);
            return el ? el : v_err("insert: value error");
        }
        r->L[i] = el;
    }
    return r;
}
/* The assignments of an update, as a dict. A raise in one stops there and is returned. An error
 * value in one is kept in *errv (the first one) and the rest are still evaluated, so a raise after
 * it still stops the update; the caller makes the error value the update's result. mask is the
 * where mask already evaluated; a later assignment sees the column as it will be stored. */
static V *eval_update_cols(Node *n, V *tbl, Env *e, V **errv, V *mask) {
    *errv = NULL;
    P(!n || n->type == N_NONE,v_dict_empty())
    Env *inner = env_new(e);
    V *wk = v_list(0), *wv = v_list(0);
    if(tbl && tbl->t == T_TABLE) {
        V *cn = tbl->keys, *dv = tbl->vals;
        for(int64_t i = 0; i < cn->n; i++) {
            env_set(inner, cn->L[i]->s, dv->L[i]);
            v_list_append_own(wk, v_str(cn->L[i]->s));
            v_list_append(wv, dv->L[i]);
        }
    }
    V *keys = v_list(0), *vals = v_list(0);
    Node **items = n->type == N_LIST ? n->ch : &n;
    int nitems = n->type == N_LIST ? n->nch : 1;
    i(nitems,{
        Node *item = items[i];
        if(item->type == N_ASSIGN && item->nch >= 2 && item->ch[0]->type == N_NAME) {
            g_sql_zip++;
            V *val = eval(item->ch[1], inner);
            g_sql_zip--;
            if (g_error) {   /* a raise on the right: the update stops and changes nothing */
                env_leave(inner);
                v_free(keys); v_free(vals); v_free(wk); v_free(wv);
                v_free(*errv); *errv = NULL;
                return val ? val : v_err("update: value error");
            }
            if (!val || val->t == T_ERR) {   /* an error value: the update's result, after where */
                if (!*errv) *errv = val ? val : v_err("update: value error");
                else v_free(val);
                continue;
            }
            /* Bind the column as stored, so a later expression sees rows where did not write. */
            if (tbl && tbl->t == T_TABLE) {
                V *current = NULL;
                for (int64_t k = 0; k < wk->n; k++)
                    if (wk->L[k] && wk->L[k]->t == T_STR && !strcmp(wk->L[k]->s, item->ch[0]->sval)) {
                        current = wv->L[k];
                        break;
                    }
                V *col = sql_assign_stored(current, val, mask, item->ch[0]->sval, tbl->n);
                if (!col || col->t == T_ERR) {
                    v_free(val);
                    if (!*errv) *errv = col ? col : v_err("update: value error");
                    else v_free(col);
                    continue;
                }
                env_set(inner, item->ch[0]->sval, col);
                int replaced = 0;
                for (int64_t k = 0; k < wk->n; k++)
                    if (wk->L[k] && wk->L[k]->t == T_STR && !strcmp(wk->L[k]->s, item->ch[0]->sval)) {
                        v_free(wv->L[k]);
                        wv->L[k] = v_ref(col);
                        replaced = 1;
                        break;
                    }
                if (!replaced) {
                    v_list_append_own(wk, v_str(item->ch[0]->sval));
                    v_list_append(wv, col);
                }
                v_free(col);
            }
            v_list_append_own(keys, v_str(item->ch[0]->sval));
            v_list_append_own(vals, val);
        } else {
            env_leave(inner);
            v_free(keys); v_free(vals); v_free(wk); v_free(wv);
            v_free(*errv); *errv = NULL;
            return v_err("update: expected col: expr");
        }
    })
    env_leave(inner);
    v_free(wk); v_free(wv);
    return v_dict_own(keys, vals);
}
/* update and delete give a new table r that may still hold some of the old table's
 * columns (those not assigned; all of them for a delete that kept every row). Once the
 * variable is rebound to r, a reference still held on the old table (or its column list)
 * is an alias: give r its own copy of those columns so a cell write through either one
 * doesn't reach the other. r->vals is r's own list. */
static void own_shared_cols(V *r, V *from) {
    if (!r || r->t != T_TABLE || !from || from->t != T_TABLE) return;
    if (shakti_count(from) <= 1 && shakti_count(from->vals) <= 1) return;
    for (int64_t c = 0; c < r->vals->n && c < from->vals->n; c++) {
        if (r->vals->L[c] == from->vals->L[c]) {
            V *own = col_copy(r->vals->L[c]);
            v_free(r->vals->L[c]);
            r->vals->L[c] = own;
        }
    }
}
static V *eval_create_schema(Node *n, Env *e) {
    P(!n || n->type != N_LIST,v_err("create table: bad schema"))
    V *keys = v_list(0), *vals = v_list(0);
    i(n->nch,{
        Node *col = n->ch[i];
        if(col->type != N_KWARG) {
            v_free(keys); v_free(vals);
            return v_err("create table: bad column");
        }
        v_list_append_own(keys, v_str(col->sval));
        if(col->nch > 0 && col->ch[0]->type != N_NONE)
            v_list_append_own(vals, eval(col->ch[0], e));
        else
            v_list_append_own(vals, v_nil());
    })
    return v_dict_own(keys, vals);
}

V *eval_each(Node *n, Env *e);


/* True if node is an INT expression using only INT literals and `iname`. */
static int int_expr_uses_only(Node *n, const char *iname) {
    if(!n) return 0;
    if(n->type == N_INT) return 1;
    if(n->type == N_NAME) return iname && strcmp(n->sval, iname) == 0;
    if(n->type == N_BINOP && n->nch >= 2 &&
       (n->op == OP_ADD || n->op == OP_SUB || n->op == OP_MUL))
        return int_expr_uses_only(n->ch[0], iname) && int_expr_uses_only(n->ch[1], iname);
    return 0;
}
/* 0 on overflow, where the operators give a float. */
static int eval_int_expr_i(Node *n, int64_t i, int64_t *out) {
    if(n->type == N_INT) { *out = n->ival; return 1; }
    if(n->type == N_NAME) { *out = i; return 1; }
    if(n->type == N_BINOP && n->nch >= 2) {
        int64_t a, b;
        if(!eval_int_expr_i(n->ch[0], i, &a) || !eval_int_expr_i(n->ch[1], i, &b)) return 0;
        switch(n->op) {
        case OP_ADD: return !__builtin_add_overflow(a, b, out);
        case OP_SUB: return !__builtin_sub_overflow(a, b, out);
        case OP_MUL: return !__builtin_mul_overflow(a, b, out);
        default: return 0;
        }
    }
    return 0;
}
/* Specialize C-lowered counting loops:
 *   while (i < N):
 *       total += <int expr in i>
 *       i += 1
 * Returns a result V* if handled, or NULL to fall back to generic while, which carries on from the
 * iteration the variables are at. Every name must hold an int in e itself: += on a name of an
 * enclosing scope makes a local one, and a `global` name's value is in the root.
 */
static int int_in_scope(Env *e, const char *name, int64_t *out) {
    int slot = env_index_here(e, name);
    if(slot < 0 || (e->kinds && e->kinds[slot] == ENV_BIND_GLOBAL)) return 0;
    return env_get_int(e, name, out);
}
static V *try_fast_counting_while(Node *n, Env *e) {
    if(!n || n->nch < 2) return NULL;
    Node *cond = n->ch[0], *body = n->ch[1];
    if((cond->type != N_CMP && cond->type != N_BINOP) || cond->op != OP_LT || cond->nch < 2) return NULL;
    if(cond->ch[0]->type != N_NAME || cond->ch[1]->type != N_INT) return NULL;
    if(body->type != N_BLOCK || body->nch < 1) return NULL;
    const char *iname = cond->ch[0]->sval;
    int64_t limit = cond->ch[1]->ival;
    Node *last = body->ch[body->nch - 1];
    if(last->type != N_AUGASSIGN || last->op != OP_ADD) return NULL;
    if(last->ch[0]->type != N_NAME || strcmp(last->ch[0]->sval, iname) != 0) return NULL;
    if(last->ch[1]->type != N_INT || last->ch[1]->ival != 1) return NULL;
    for(int s = 0; s < body->nch - 1; s++) {
        Node *stmt = body->ch[s];
        if(stmt->type != N_AUGASSIGN || stmt->op != OP_ADD || stmt->ch[0]->type != N_NAME)
            return NULL;
        if(!int_expr_uses_only(stmt->ch[1], iname)) return NULL;
        int64_t cur;
        if(strcmp(stmt->ch[0]->sval, iname) == 0) return NULL;
        if(!int_in_scope(e, stmt->ch[0]->sval, &cur)) return NULL;
    }
    int64_t i;
    if(!int_in_scope(e, iname, &i)) return NULL;
    int ran = i < limit;
    while(i < limit) {
        for(int s = 0; s < body->nch - 1; s++) {
            Node *stmt = body->ch[s];
            int64_t delta, cur, sum;
            if(!env_get_int(e, stmt->ch[0]->sval, &cur)) return NULL;
            if(!eval_int_expr_i(stmt->ch[1], i, &delta) || __builtin_add_overflow(cur, delta, &sum)) {
                /* Undo this iteration's updates; the generic loop runs it again. */
                while(s-- > 0) {
                    stmt = body->ch[s];
                    if(eval_int_expr_i(stmt->ch[1], i, &delta) && env_get_int(e, stmt->ch[0]->sval, &cur))
                        env_set_int_inplace(e, stmt->ch[0]->sval, cur - delta);
                }
                env_set_int_inplace(e, iname, i);
                return NULL;
            }
            if(!env_set_int_inplace(e, stmt->ch[0]->sval, sum)) return NULL;
        }
        i += 1;
    }
    if(!env_set_int_inplace(e, iname, i)) return NULL;
    return ran ? v_int(i) : v_nil();   /* the last statement's value, as the generic loop gives */
}

/* Lists passed into a call stay one object so append/pop inside the callee
 * updates the caller's list. Top-level aliases still copy on write. */
static V **g_list_arg_stack;
static int g_list_arg_n;
static int g_list_arg_cap;
static int push_list_vals(V **vals, int n) {
    int pushed = 0;
    int i;
    for (i = 0; i < n; i++) {
        V **tmp;
        int cap;
        if (!vals[i] || (vals[i]->t != T_LIST && vals[i]->t != T_IVEC)) continue;
        if (g_list_arg_n >= g_list_arg_cap) {
            cap = g_list_arg_cap ? g_list_arg_cap * 2 : 64;
            tmp = realloc(g_list_arg_stack, (size_t)cap * sizeof(V *));
            if (!tmp) break;
            g_list_arg_stack = tmp;
            g_list_arg_cap = cap;
        }
        g_list_arg_stack[g_list_arg_n++] = vals[i];
        pushed++;
    }
    return pushed;
}
static void pop_list_vals(int pushed) {
    if (pushed > g_list_arg_n) pushed = g_list_arg_n;
    g_list_arg_n -= pushed;
}
static V *store_at(V *obj, V *idx, V *val, int *stored, int *in_range);
static V *index_fail(V *obj, V *idx, V *val, int in_range);
/* Set around the eval of an append/pop receiver or first argument that is an index.
 * N_INDEX records the container and index it actually used, so the copy-on-write
 * store does not evaluate that index again. */
static int g_cap_on;
static V *g_cap_base;
static V *g_cap_idx;
static V *g_cow_err;
static void cap_clear(void) {
    v_free(g_cap_base); g_cap_base = NULL;
    v_free(g_cap_idx); g_cap_idx = NULL;
    g_cap_on = 0;
}
/* Append and pop change the list in place. A list that also lives under another
 * name is copied first, unless this call received that list as an argument. */
static int cow_list_arg(Env *e, Node *slot, V **objp) {
    V *obj = objp ? *objp : NULL;
    int i, on_stack = 0;
    V *c;
    if (!obj || obj->t != T_LIST || shakti_count(obj) <= 1) return 0;
    for (i = 0; i < g_list_arg_n; i++)
        if (g_list_arg_stack[i] == obj) { on_stack = 1; break; }
    if (on_stack) return 0;
    c = v_list(obj->n);
    if (!c || c->t == T_ERR) return -1;
    for (i = 0; i < obj->n; i++) c->L[i] = obj->L[i] ? v_ref(obj->L[i]) : NULL;
    if (slot && slot->type == N_NAME) {
        /* The name may live in an enclosing env. env_set would shadow it. */
        if (!env_update(e, slot->sval, c))
            env_set(e, slot->sval, c);
    } else if (slot && slot->type == N_INDEX && slot->nch >= 2) {
        V *base = g_cap_base ? v_ref(g_cap_base) : eval(slot->ch[0], e);
        V *idx = g_cap_idx ? v_ref(g_cap_idx) : eval(slot->ch[1], e);
        int stored = 0, in_range = 0;
        V *oom;
        if (!base || base->t == T_ERR || !idx || idx->t == T_ERR) {
            v_free(base); v_free(idx); v_free(c);
            return -1;
        }
        oom = store_at(base, idx, c, &stored, &in_range);
        if (oom || !stored) {
            if (oom) g_cow_err = oom;
            else g_cow_err = index_fail(base, idx, c, in_range);
            v_free(base);
            v_free(idx);
            v_free(c);
            return -2;
        }
        v_free(base);
        v_free(idx);
    } else {
        v_free(c);
        return 0;
    }
    v_free(*objp);
    *objp = c;
    return 0;
}
static int shakti_call_depth_limit(void) {
    if (g_call_depth_limit < 0) {
        const char *e = getenv("SHAKTI_CALL_MAX_DEPTH");
        int v = e && e[0] ? atoi(e) : 0;
        g_call_depth_limit = v > 0 ? v : SHAKTI_CALL_MAX_DEPTH;
    }
    return g_call_depth_limit;
}

/* The C stack guard. Below g_stack_floor a call is refused, as at the call-depth limit, so deep
 * recursion is "recursion limit exceeded" rather than a crash however much stack a level takes
 * (that depends on the compiler and on what the recursion goes through). Below the floor, a
 * sixteenth of the stack (at most 1 MB) is left for what the last call evaluates; an expression too
 * deep for that (a long chain of operators, calls or nested blocks) reaches g_stack_limit, where
 * eval raises the same error. The 128 KB below the limit (512 KB under AddressSanitizer, whose
 * frames are larger) is for C code that does not go through eval: a builtin, printing a value as
 * deep as the printer's depth limit (SHAKTI_PRINT_MAX_DEPTH) allows, or parsing source, which
 * checks the stack itself (parse.c). Stacks under twice that, and other systems, have only the
 * call-depth limit. */
#ifdef SHAKTI_ASAN
#define SHAKTI_STACK_SPARE ((size_t)512 << 10)
#else
#define SHAKTI_STACK_SPARE ((size_t)128 << 10)
#endif
void shakti_stack_start(void) {
    uintptr_t top = 0;
    size_t size = 0;
#if defined(__APPLE__)
    top = (uintptr_t)pthread_get_stackaddr_np(pthread_self());
    size = pthread_get_stacksize_np(pthread_self());
#elif defined(__linux__)
    pthread_attr_t a;
    void *low;
    if (pthread_getattr_np(pthread_self(), &a) == 0) {
        if (pthread_attr_getstack(&a, &low, &size) == 0) top = (uintptr_t)low + size;
        pthread_attr_destroy(&a);
    }
    /* The main thread's stack grows on demand up to RLIMIT_STACK, measured from the top of its
     * mapping; with no limit, only the call-depth limit applies. glibc and musl both report a top
     * below the argument and environment strings at the top of the stack (and musl only the part
     * mapped so far), so large arguments or environment would put the bottom too low. The topmost
     * string is the program's path (AT_EXECFN); the mapping ends on the page boundary above it. */
    if (top && (long)getpid() == (long)syscall(SYS_gettid)) {
        struct rlimit rl;
        if (getrlimit(RLIMIT_STACK, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY) {
            uintptr_t fn = (uintptr_t)getauxval(AT_EXECFN), page = (uintptr_t)getauxval(AT_PAGESZ);
            size = rl.rlim_cur;
            if (fn) {
                uintptr_t end = fn + strlen((const char *)fn) + 1;
                if (page && !(page & (page - 1))) end = (end + page - 1) & ~(page - 1);
                if (end > top && end - top < size) top = end;
            } else {
                for (char **p = environ; p && *p; p++) {
                    uintptr_t end = (uintptr_t)*p + strlen(*p) + 1;
                    if (end > top && end - top < size) top = end;
                }
            }
        } else top = 0;
    }
#endif
    size_t spare = SHAKTI_STACK_SPARE;
    size_t room = size / 16 < ((size_t)1 << 20) ? size / 16 : ((size_t)1 << 20);
    /* the parser's check needs only the bottom, so it holds on small stacks too */
    g_parse_stack_bottom = top && size < top && size >= 2 * SHAKTI_PARSE_STACK_RESERVE ? top - size : 0;
    if (!top || size >= top || size < 2 * spare) {
        g_stack_limit = g_stack_floor = 0;
        return;
    }
    g_stack_limit = top - size + spare;
    g_stack_floor = g_stack_limit + room;
}

__attribute__((noinline, cold)) static V *eval_stack_exhausted(void) {
    g_error = 1;
    if (g_error_val) v_free(g_error_val);
    g_error_val = v_err("recursion limit exceeded");
    return v_nil();
}
/* At the top of every case of eval whose node has children (only those nest), so the leaves, the
 * commonest nodes, cost nothing; the others a load, a compare and a branch. */
#define EVAL_STACK_GUARD() \
    do { if ((uintptr_t)__builtin_frame_address(0) < g_stack_limit) return eval_stack_exhausted(); } while (0)

V *eval_fn(Node *body, Env *e) {
    if (g_call_depth >= shakti_call_depth_limit() || (uintptr_t)__builtin_frame_address(0) < g_stack_floor)
        return v_err("recursion limit exceeded");
    g_call_depth++;
    V *r = eval(body, e);
    g_call_depth--;
    return r;
}

static V *seq_item(V *v, int64_t i) {
    switch (v->t) {
    case T_LIST: return v->L[i] ? v_ref(v->L[i]) : v_nil();
    case T_IVEC: return v_int(v->J[i]);
    case T_FVEC: return v_float(v->F[i]);
    case T_BVEC: return v_bool(v->B[i] != 0);
    case T_CVEC: return v_char(v->B[i]);
    default: return v_nil();
    }
}
/* Evaluate one positional call argument, expanding `*seq`. reserve keeps room for the remaining arguments. */
/* 0 ok, -1 not a sequence, -2 an argument raised (g_error is set; do not run the call). */
static inline int call_arg_eval(Node *a, Env *e, V ***args, int *nargs, int *cap, int reserve) {
    if (a->type != N_UNOP || a->op != OP_SPLAT || a->nch < 1) {
        V *v = eval(a, e);
        if (g_error) {
            if (v) (*args)[(*nargs)++] = v;
            return -2;
        }
        (*args)[(*nargs)++] = v ? v : v_nil();
        return 0;
    }
    V *v = eval(a->ch[0], e);
    if (g_error) {
        if (v) (*args)[(*nargs)++] = v;
        return -2;
    }
    if (!v || (v->t != T_LIST && v->t != T_IVEC && v->t != T_FVEC && v->t != T_BVEC && v->t != T_CVEC && !is_mat_t(v->t))) {
        v_free(v);
        return -1;
    }
    if (v->n > (int64_t)(INT_MAX / 2) - *nargs - reserve) { v_free(v); return -1; }
    int need = *nargs + (int)v->n + reserve + 1;
    if (need > *cap) {
        V **t = realloc(*args, (size_t)need * sizeof(V *));
        if (!t) { v_free(v); return -1; }
        *args = t;
        *cap = need;
    }
    for (int64_t i = 0; i < v->n; i++) (*args)[(*nargs)++] = is_mat_t(v->t) ? v_mat_row(v, i) : seq_item(v, i);
    v_free(v);
    return 0;
}
/* NULL when the arguments fit. An error value when there are too many, too few,
 * a repeated argument, or a keyword that names no parameter (#76). */
static V *bind_params(Env *ce, V *fn, V **args, int nargs, V **kwn, V **kwv, int nkw) {
    V *params = fn->params;
    int positional = 1, npos = 0, saw_star = 0, saw_dstar = 0, i, j;
    unsigned char *used;
    if (!params || params->t != T_LIST) return NULL;
    for (i = 0; i < params->n; i++) {
        V *p = params->L[i];
        if (!p || p->t != T_STR || !p->s) continue;
        if (p->s[0] == '*' && p->s[1] == '*') saw_dstar = 1;
        else if (p->s[0] == '*') saw_star = 1;
        else npos++;
    }
    if (!saw_star && nargs > npos)
        return v_err("too many arguments");
    used = nkw > 0 ? calloc((size_t)nkw, 1) : NULL;
    int ai = 0;
    for (i = 0; i < params->n; i++) {
        V *p = params->L[i];
        const char *s;
        int kw = -1;
        if (!p || p->t != T_STR || !p->s) continue;
        s = p->s;
        if (s[0] == '*' && s[1] == '*') {
            int nk = 0;
            V *k, *vl, *d;
            for (j = 0; j < nkw; j++) if (!used || !used[j]) nk++;
            k = v_list(nk); vl = v_list(nk); nk = 0;
            for (j = 0; j < nkw; j++) {
                if (used && used[j]) continue;
                k->L[nk] = v_ref(kwn[j]);
                vl->L[nk] = v_ref(kwv[j]);
                nk++;
                if (used) used[j] = 1;
            }
            d = v_dict(k, vl);
            v_free(k); v_free(vl);
            env_set(ce, s + 2, d);
            v_free(d);
        } else if (s[0] == '*') {
            int nrest = nargs > ai ? nargs - ai : 0;
            V *rest = v_list(nrest);
            for (j = 0; j < nrest; j++) rest->L[j] = v_ref(args[ai + j]);
            env_set(ce, s + 1, rest);
            v_free(rest);
            positional = 0;
            ai = nargs;
        } else if (!strcmp(s, "self") && env_get_here(ce, "self")) {
            /* a method call already bound the receiver */
        } else {
            for (j = 0; j < nkw; j++) {
                if (used && used[j]) continue;
                if (kwn[j] && kwn[j]->t == T_STR && !strcmp(kwn[j]->s, s)) { kw = j; break; }
            }
            if (kw >= 0 && positional && i < nargs) {
                free(used);
                return v_errf("multiple values for argument '%s'", s);
            }
            if (kw >= 0) {
                env_set(ce, s, kwv[kw]);
                if (used) used[kw] = 1;
            } else if (positional && ai < nargs) {
                env_set(ce, s, args[ai++]);
            } else if (fn->defaults && i < fn->defaults->n && fn->defaults->L[i]) {
                env_set(ce, s, fn->defaults->L[i]);
            } else {
                free(used);
                return v_errf("missing argument '%s'", s);
            }
        }
    }
    if (!saw_star && ai < nargs) { free(used); return v_err("too many arguments"); }
    for (j = 0; j < nkw; j++) {
        if (used && used[j]) continue;
        if (!saw_dstar) {
            const char *nm = (kwn[j] && kwn[j]->t == T_STR) ? kwn[j]->s : "?";
            free(used);
            return v_errf("unexpected keyword argument '%s'", nm);
        }
    }
    free(used);
    return NULL;
}
V *shakti_bind_params(Env *ce, V *fn, V **args, int nargs, V **kwn, V **kwv, int nkw) {
    return bind_params(ce, fn, args, nargs, kwn, kwv, nkw);
}
static int bind_one_arg(Env *ce, V *fn, V *arg) {
    V *ps = fn->params;
    V *p;
    if (!ps || ps->t != T_LIST || ps->n != 1) return 0;
    if (fn->defaults && fn->defaults->n > 0 && fn->defaults->L && fn->defaults->L[0]) return 0;
    p = ps->L[0];
    if (!p || p->t != T_STR || !p->s || p->s[0] == '*') return 0;
    if (!strcmp(p->s, "self") && env_get_here(ce, "self")) return 1;
    env_set(ce, p->s, arg);
    return 1;
}
static inline V *call_fn(V *fn, V *self, V **args, int nargs, V **kwn, V **kwv, int nkw, Env *e) {
    if (!fn || fn->t != T_FN) return v_err("call: not a function");
    if (fn->n == -1) return builtin_call(fn->s, args, nargs, kwn, kwv, nkw, e);
    if (fn->j < 0 || fn->j >= fn_ast_n || !fn_ast[(int)fn->j]) return v_err("call: bad function");
    Env *ce = env_new(fn->closure);
    if (self) env_set(ce, "self", self);
    if (!(nkw == 0 && nargs == 1 && bind_one_arg(ce, fn, args[0]))) {
        V *err = bind_params(ce, fn, args, nargs, kwn, kwv, nkw);
        if (err) { env_leave(ce); return err; }
    }
    int npush = push_list_vals(args, nargs) + push_list_vals(kwv, nkw);
    V *r = eval_fn(fn_ast[(int)fn->j], ce);
    pop_list_vals(npush);
    if (g_returning) {
        g_returning = 0;
        v_free(r);
        r = g_retval ? g_retval : v_nil();
        g_retval = NULL;
    }
    env_leave(ce);
    return r;
}
V *shakti_call_fn(V *fn, V *self, V **args, int nargs, V **kwn, V **kwv, int nkw, Env *e) {
    return call_fn(fn, self, args, nargs, kwn, kwv, nkw, e);
}
/* Classes are dicts whose first key is "__bases__"; instances lead with "__class__". */
static V *dict_lead(V *v, const char *key) {
    V *k;
    if (!v || v->t != T_DICT || !v->keys || !v->vals || v->keys->n < 1 || v->vals->n < 1) return NULL;
    k = v->keys->L[0];
    if (!k || k->t != T_STR || k->s[0] != '_' || strcmp(k->s, key)) return NULL;
    return v->vals->L[0];
}
int shakti_is_class(V *v) {
    V *b = dict_lead(v, "__bases__");
    return b && b->t == T_LIST;
}
int shakti_is_instance(V *v) {
    return shakti_is_class(dict_lead(v, "__class__"));
}
static int class_derives(V *cls, V *want, int depth) {
    if (cls == want) return 1;
    if (depth > 64 || !shakti_is_class(cls)) return 0;
    V *bases = dict_lead(cls, "__bases__");
    for (int64_t i = 0; i < bases->n; i++)
        if (class_derives(bases->L[i], want, depth + 1)) return 1;
    return 0;
}
int shakti_isinstance(V *obj, V *cls) {
    if (!shakti_is_instance(obj) || !shakti_is_class(cls)) return 0;
    return class_derives(dict_lead(obj, "__class__"), cls, 0);
}
static V *class_new(V *cls, V **args, int nargs, V **kwn, V **kwv, int nkw, Env *e) {
    V *keys = v_list(0), *vals = v_list(0);
    V *ck = v_str("__class__");
    v_list_append(keys, ck);
    v_list_append(vals, cls);
    v_free(ck);
    for (int64_t i = 1; i < cls->keys->n; i++) {
        v_list_append(keys, cls->keys->L[i]);
        v_list_append(vals, cls->vals->L[i]);
    }
    V *self = v_dict(keys, vals);
    v_free(keys); v_free(vals);
    V *init = v_dict_get(self, "__init__");
    if (init && init->t == T_FN) {
        init = v_ref(init);
        V *r = call_fn(init, self, args, nargs, kwn, kwv, nkw, e);
        v_free(init);
        if (r && r->t == T_ERR) { v_free(self); return r; }
        v_free(r);
        if (g_error) { v_free(self); return v_nil(); }
    }
    return self;
}

/* x += e on a name, kept out of eval: inlined there, it made every call about 8% slower */
static __attribute__((noinline)) V *eval_augassign_name(Node *n, Env *e) {
    Node *target = n->ch[0];
    int slot = env_index_here(e, target->sval);
    if (slot >= 0 && e->kinds && e->kinds[slot] == ENV_BIND_GLOBAL) slot = -1;
    V *local = slot < 0 ? NULL : e->vals[slot];
    V *cur = local ? local : env_get(e, target->sval);
    P(!cur,v_errf("name '%s' is not defined", target->sval))
    if (cur->t == T_ERR) return v_ref(cur);
    /* Fast path: uniquely-owned local INT += INT. Outer bindings use vec_binop. */
    if(local && cur->t == T_INT && shakti_count(cur) == 1 && n->ch[1]->type == N_INT && n->op == OP_ADD) {
        int64_t z;
        if (!__builtin_add_overflow(cur->j, n->ch[1]->ival, &z)) {
            cur->j = z;
            return v_ref(cur);
        }
    }
    if(local && cur->t == T_INT && shakti_count(cur) == 1 && n->ch[1]->type == N_NAME && n->op == OP_ADD) {
        V *rhs = env_get(e, n->ch[1]->sval);
        if(rhs && rhs->t == T_INT) {
            int64_t z;
            if (!__builtin_add_overflow(cur->j, rhs->j, &z)) {
                cur->j = z;
                return v_ref(cur);
            }
        }
    }
    shakti_hold(cur); /* the right side may rebind the name */
    V *delta = eval(n->ch[1], e);
    if (cur->t == T_ERR) {
        shakti_unhold(cur);
        v_free(delta);
        return v_ref(cur);
    }
    if (!delta || delta->t == T_ERR || g_error) {
        shakti_unhold(cur);
        return delta ? delta : v_err("bad augmented assignment value");
    }
    /* in place only while x still names cur: where the right side rebound x, cur + e is
       bound to x below, and cur (a cached int, say) is left as it is */
    if(local && cur->t == T_INT && shakti_count(cur) == 1 && delta->t == T_INT &&
       (n->op == OP_ADD || n->op == OP_SUB || n->op == OP_MUL) &&
       slot < e->len && e->vals[slot] == cur) {
        int64_t z;
        int ov = n->op == OP_ADD ? __builtin_add_overflow(cur->j, delta->j, &z)
               : n->op == OP_SUB ? __builtin_sub_overflow(cur->j, delta->j, &z)
               : __builtin_mul_overflow(cur->j, delta->j, &z);
        if (!ov) {
            shakti_unhold(cur);
            cur->j = z;
            v_free(delta);
            return cur;
        }
    }
    shakti_unhold(cur);
    V *newval = vec_binop(cur, delta, n->op);
    env_set(e, target->sval, newval);
    v_free(delta); v_free(cur);
    V *r = v_ref(newval); v_free(newval); return r;
}
/* Current value at obj[idx], for an in-place update. A missing dict key is None, matching a read. */
static V *index_current(V *obj, V *idx) {
    if (obj->t == T_DICT) {
        V *found = v_dict_find(obj, idx);
        return found ? v_ref(found) : v_nil();
    }
    if (obj->t == T_TABLE) {
        if (idx->t != T_STR)
            return v_errf("cannot index type table with type %s", type_name(idx->t));
        for (int i = 0; i < obj->keys->n; i++) {
            V *k = obj->keys->L[i];
            if (k && k->t == T_STR && !strcmp(k->s, idx->s))
                return obj->vals->L[i] ? v_ref(obj->vals->L[i]) : v_nil();
        }
        return v_errf("table: no column '%s'", idx->s);
    }
    if (idx->t != T_INT && idx->t != T_CHAR)
        return v_errf("cannot index type %s with type %s", type_name(obj->t), type_name(idx->t));
    int64_t i = idx->j;
    if (i < 0) i += obj->n;
    if (i < 0 || i >= obj->n) return v_err("index out of range");
    if (obj->t == T_LIST) return obj->L[i] ? v_ref(obj->L[i]) : v_nil();
    if (obj->t == T_IVEC) return v_int(obj->J[i]);
    if (obj->t == T_FVEC) return v_float(obj->F[i]);
    if (obj->t == T_BVEC) return v_bool(obj->B[i] != 0);
    if (obj->t == T_CVEC) return v_char(obj->B[i]);
    if (is_mat_t(obj->t)) return v_mat_row(obj, i);
    return v_errf("cannot index type %s with type %s", type_name(obj->t), type_name(idx->t));
}
/* Write val into obj[idx]. Returns an out-of-memory result (temps freed, g_error set), or NULL.
 * *stored is 1 when the container changed. *in_range is 1 when idx names an existing slot. */
static V *store_at(V *obj, V *idx, V *val, int *stored, int *in_range) {
    *stored = 0;
    *in_range = 0;
    if (obj->t == T_DICT) {
        v_dict_set_key(obj, idx, val);
        *stored = 1;
        return NULL;
    }
    if (obj->t == T_TABLE && idx->t == T_STR) {
        V *bad = table_col_check(obj, val);
        if (bad) return bad;
        v_list_unshare(&obj->keys);
        v_list_unshare(&obj->vals);
        for (int i = 0; i < obj->keys->n; i++) {
            V *k = obj->keys->L[i];
            if (k && k->t == T_STR && !strcmp(k->s, idx->s)) {
                v_free(obj->vals->L[i]);
                obj->vals->L[i] = v_ref(val);
                *stored = 1;
                return NULL;
            }
        }
        if (obj->keys->n == 0) obj->n = val->n;
        V *k = v_str(idx->s);
        v_list_append(obj->keys, k);
        v_list_append(obj->vals, val);
        v_free(k);
        *stored = 1;
        return NULL;
    }
    if (idx->t == T_INT || idx->t == T_CHAR) {
        int64_t i = idx->j;
        if (i < 0) i += obj->n;
        if (i >= 0 && i < obj->n) {
            *in_range = 1;
            if (obj->t == T_LIST) { v_free(obj->L[i]); obj->L[i] = v_ref(val); *stored = 1; v_specialize(obj); }
            else if (obj->t == T_IVEC && (val->t == T_INT || val->t == T_CHAR)) {
                if (v_ensure_writable(obj) != 0) return assign_map_oom(obj, idx, val, NULL);
                obj->J[i] = val->j;
                *stored = 1;
            } else if (obj->t == T_FVEC && (val->t == T_FLOAT || val->t == T_INT || val->t == T_CHAR)) {
                if (v_ensure_writable(obj) != 0) return assign_map_oom(obj, idx, val, NULL);
                obj->F[i] = val->t == T_FLOAT ? val->f : (double)val->j;
                *stored = 1;
            } else if (obj->t == T_BVEC && val->t == T_BOOL) {
                if (v_ensure_writable(obj) != 0) return assign_map_oom(obj, idx, val, NULL);
                obj->B[i] = val->j ? 1 : 0;
                *stored = 1;
            } else if (obj->t == T_CVEC && (val->t == T_CHAR || val->t == T_INT)) {
                if (v_ensure_writable(obj) != 0) return assign_map_oom(obj, idx, val, NULL);
                obj->B[i] = (unsigned char)val->j;
                *stored = 1;
            } else if (is_mat_t(obj->t)) {
                if (v_ensure_writable(obj) != 0) return assign_map_oom(obj, idx, val, NULL);
                int64_t cols = mat_cols(obj);
                if (obj->t == T_IMAT && val->t == T_IVEC && val->n == cols) {
                    memcpy(obj->J + mat_idx(obj, i, 0), val->J, (size_t)cols * 8);
                    *stored = 1;
                } else if (obj->t == T_FMAT && val->t == T_FVEC && val->n == cols) {
                    memcpy(obj->F + mat_idx(obj, i, 0), val->F, (size_t)cols * 8);
                    *stored = 1;
                } else if (obj->t == T_BMAT && val->t == T_BVEC && val->n == cols) {
                    memcpy(obj->B + mat_idx(obj, i, 0), val->B, (size_t)cols);
                    *stored = 1;
                } else if (obj->t == T_CMAT && val->t == T_CVEC && val->n == cols) {
                    memcpy(obj->B + mat_idx(obj, i, 0), val->B, (size_t)cols);
                    *stored = 1;
                }
            }
        }
    }
    return NULL;
}
static V *index_fail(V *obj, V *idx, V *val, int in_range) {
    int slot = obj->t == T_LIST || obj->t == T_IVEC || obj->t == T_FVEC || obj->t == T_BVEC
            || obj->t == T_CVEC || is_mat_t(obj->t);
    if (!slot || (idx->t != T_INT && idx->t != T_CHAR))
        return v_errf("cannot index type %s with type %s", type_name(obj->t), type_name(idx->t));
    if (!in_range) return v_err("index out of range");
    return v_errf("cannot store type %s in type %s", type_name(val->t), type_name(obj->t));
}
V *eval(Node *n, Env *e) {
    P(!n,v_nil())
    P(g_returning || g_breaking || g_continuing || g_error,v_nil())
    switch(n->type) {
    case N_INT:  return v_int(n->ival);
    case N_CHARS: return v_char((unsigned char)n->ival);
    case N_CVECS: {
        const char *h = n->sval ? n->sval : "";
        size_t nd = strlen(h);
        if (nd == 0) return v_cvec(0);
        if ((nd % 2) != 0) return v_err("hex list[char]: need even digits");
        int64_t nb = (int64_t)(nd / 2);
        V *r = v_cvec(nb);
        for (int64_t i = 0; i < nb; i++) {
            unsigned char hi = (unsigned char)h[i * 2], lo = (unsigned char)h[i * 2 + 1];
            int hn = isdigit(hi) ? hi - '0' : (hi >= 'a' ? hi - 'a' + 10 : hi - 'A' + 10);
            int ln = isdigit(lo) ? lo - '0' : (lo >= 'a' ? lo - 'a' + 10 : lo - 'A' + 10);
            r->B[i] = (unsigned char)((hn << 4) | ln);
        }
        return r;
    }
    case N_FLOAT:return v_float(n->fval);
    case N_STR:  return v_str(n->sval);
    case N_BOOL: return v_bool(n->ival);
    case N_NONE: return v_nil();
    case N_PASS: return v_nil();
    case N_DATETIME: return v_datetime(n->ival);
    case N_SELECT: {
        EVAL_STACK_GUARD();
        V *sql_err = require_sql(e);
        P(sql_err,sql_err)
        V *from0 = eval(n->ch[0], e);
        V *from;
        if (from0->t == T_STR) {
            size_t plen = strlen(from0->s);
            (void)plen;
#ifdef SHAKTI_HAVE_IEFS
            if (plen >= 5 && !strcmp(from0->s + plen - 5, ".iefs")) {
                from = sql_open_iefs(from0->s);
            } else
#endif
            {
                from = table_load(from0->s, NULL, NULL);
            }
            v_free(from0);
            P(from->t == T_ERR,from)
        } else {
            from = from0;
        }
        int has_agg = select_has_agg(n->ch[1]);
        int computed = !has_agg && select_node_computed(n->ch[1]);
        int has_by = n->ch[2] && n->ch[2]->type != N_NONE;
        if (has_agg) {
            if (from->t == T_ERR) return from;
            if (from->t != T_TABLE) {
                v_free(from);
                return v_err("select: need table");
            }
            V *spec = NULL;
            V *wide = select_lower_aggs(from, n->ch[1], e, &spec);
            if (!wide || wide->t == T_ERR) {
                v_free(from);
                return wide ? wide : v_err("select: bad aggregate");
            }
            V *by = eval_select_name(n->ch[2], e);
            V *where = eval_select_where(wide, spec, n->ch[3], e);
            if (g_error) {
                v_free(wide);
                v_free(from);
                v_free(spec);
                v_free(by);
                return where;
            }
            V *r = select_finish(table_sql_select(wide, spec, by, where), n);
            v_free(spec);
            v_free(by);
            v_free(where);
            v_free(wide);
            v_free(from);
            return r;
        }
        if (computed && from->t == T_ERR) return from;
        if (computed && from->t != T_TABLE) {
            v_free(from);
            return v_err("select: need table");
        }
        if (computed && has_by) {
            v_free(from);
            return v_err("select: computed column with by");
        }
        V *rerr = NULL;
        V *cols = computed ? NULL : eval_select_cols(n->ch[1], e);
        if (g_error) {
            v_free(from); v_free(rerr);
            return cols ? cols : v_err("select: value error");
        }
        V *by = eval_select_name(n->ch[2], e);
        V *where = computed ? NULL : eval_select_where(from, cols, n->ch[3], e);
        if (g_error) {   /* a raise (in from or where): the select stops */
            v_free(from); v_free(cols); v_free(by); v_free(rerr);
            return where;
        }
        if (!computed) {
            V *r = select_finish(table_sql_select(from, cols, by, where), n);
            v_free(from);
            v_free(cols);
            v_free(by);
            v_free(where);
            return r;
        }
        /* where names some computed columns: those run on every source row. The others run
           only on the rows where keeps, after the mask is known. */
        Node *wn = n->ch[3];
        int has_where = wn && wn->type != N_NONE;
        V *needed = has_where ? eval_select_computed(n->ch[1], from, e, &rerr, 1, wn) : NULL;
        if (g_error) {
            v_free(from); v_free(by); v_free(where); v_free(rerr); v_free(needed);
            return needed ? needed : v_err("select: value error");
        }
        v_free(where);
        where = eval_select_where(from, needed, wn, e);
        if (g_error) {
            v_free(from); v_free(by); v_free(rerr); v_free(needed);
            return where;
        }
        if (where && where->t == T_ERR) {
            v_free(from); v_free(by); v_free(needed);
            if (rerr) { v_free(where); return rerr; }
            return where;
        }
        V *src = from;
        V *mask = NULL;
        int prefiltered = 0;
        if (has_where) {
            mask = sql_where_mask(from, where);
            if (!mask || mask->t == T_ERR) {
                v_free(from); v_free(by); v_free(needed); v_free(where);
                if (rerr) { v_free(mask); return rerr; }
                return mask ? mask : v_err("where: need boolean mask");
            }
            int all = 1;
            for (int64_t i = 0; i < mask->n; i++) if (!mask->B[i]) { all = 0; break; }
            if (!all) {
                V *ferr = NULL;
                src = table_filter(from, mask);
                if (!src || src->t == T_ERR) {
                    v_free(from); v_free(by); v_free(needed); v_free(where); v_free(mask); v_free(rerr);
                    return src ? src : v_err("select: bad filter");
                }
                ferr = filter_computed_cols(needed, mask);
                if (ferr) {
                    v_free(from); v_free(src); v_free(by); v_free(needed); v_free(where); v_free(mask); v_free(rerr);
                    return ferr;
                }
                prefiltered = 1;
            }
        }
        V *rerr2 = NULL;
        if (rerr) {
            v_free(from); if (src != from) v_free(src);
            v_free(by); v_free(where); v_free(mask); v_free(needed);
            return rerr;
        }
        V *rest = eval_select_computed(n->ch[1], src, e, &rerr2, 2, has_where ? wn : NULL);
        if (g_error) {
            v_free(from); if (src != from) v_free(src);
            v_free(by); v_free(where); v_free(mask); v_free(needed); v_free(rerr); v_free(rerr2);
            return rest ? rest : v_err("select: value error");
        }
        if (!rerr) rerr = rerr2;
        else v_free(rerr2);
        if (rerr) {
            v_free(from); if (src != from) v_free(src);
            v_free(by); v_free(where); v_free(mask); v_free(needed); v_free(rest);
            return rerr;
        }
        cols = merge_select_cols(needed, rest);
        v_free(needed);
        v_free(rest);
        if (prefiltered) v_ref(src);
        V *r = select_finish(table_sql_select(src, cols, by, prefiltered ? NULL : where), n);
        v_free(cols);
        v_free(by);
        v_free(where);
        v_free(mask);
        if (src != from) {
            v_free(src);
            if (prefiltered) v_free(src);
        }
        v_free(from);
        return r;
    }
    case N_UPDATE: {
        EVAL_STACK_GUARD();
        V *sql_err = require_sql(e);
        P(sql_err,sql_err)
        V *from0 = eval(n->ch[0], e);
        P(from0->t == T_ERR,from0)
        char *iefs_path = NULL;
        V *from = from0;
#ifdef SHAKTI_HAVE_IEFS
        if (from0->t == T_STR) {
            size_t plen = strlen(from0->s);
            if (plen >= 5 && !strcmp(from0->s + plen - 5, ".iefs")) {
                iefs_path = strdup(from0->s);
                from = sql_open_iefs(from0->s);
                v_free(from0);
                if (from->t == T_ERR) {
                    free(iefs_path);
                    return from;
                }
            }
        }
#endif
        g_sql_where++;
        V *where = eval_with_table_columns(from, n->ch[3], e);
        g_sql_where--;
        if (g_error) {   /* a raise in where: the update stops, and nothing changes */
            free(iefs_path);
            v_free(from);
            return where;
        }
        V *mask = NULL;
        if (from->t == T_TABLE && where && where->t != T_ERR) {
            mask = sql_where_mask(from, where);
            if (!mask || mask->t == T_ERR) {
                v_free(where);
                where = mask ? mask : v_err("where: need boolean mask");
                mask = NULL;
            }
        }
        V *rerr;   /* an error value on the right */
        if (where && where->t == T_ERR && from && from->t == T_TABLE) {
            free(iefs_path);
            v_free(from);
            v_free(mask);
            return where;
        }
        V *assignments = eval_update_cols(n->ch[1], from, e, &rerr, mask);
        v_free(mask);
        if (g_error || assignments->t == T_ERR) {
            free(iefs_path);
            v_free(from);
            v_free(where);
            return assignments;
        }
        if (rerr) {   /* the update's result, before the table and its columns are looked at */
            free(iefs_path);
            v_free(from); v_free(assignments); v_free(where);
            return rerr;
        }
        V *r = table_sql_update(from, assignments, where);
#ifdef SHAKTI_HAVE_IEFS
        if (r && r->t != T_ERR && iefs_path) {
            char err[256];
            err[0] = 0;
            if (iefs_store_replace(r, iefs_path, err, sizeof err) != 0) {
                const char *e_msg = iefs_last_error();
                v_free(r);
                r = v_err(e_msg && e_msg[0] ? e_msg : (err[0] ? err : "iefs save failed"));
            }
        }
#endif
        if(r && r->t != T_ERR && !iefs_path && n->ch[0] && n->ch[0]->type == N_NAME)
            env_update(e, n->ch[0]->sval, r);
        own_shared_cols(r, from);   /* after env_update: see own_shared_cols */
        free(iefs_path);
        v_free(from); v_free(assignments); v_free(where);
        return r;
    }
    case N_DELETE: {
        EVAL_STACK_GUARD();
        V *sql_err = require_sql(e);
        P(sql_err,sql_err)
        V *from0 = eval(n->ch[0], e);
        P(from0->t == T_ERR,from0)
        char *iefs_path = NULL;
        V *from = from0;
#ifdef SHAKTI_HAVE_IEFS
        if (from0->t == T_STR) {
            size_t plen = strlen(from0->s);
            if (plen >= 5 && !strcmp(from0->s + plen - 5, ".iefs")) {
                iefs_path = strdup(from0->s);
                from = sql_open_iefs(from0->s);
                v_free(from0);
                if (from->t == T_ERR) {
                    free(iefs_path);
                    return from;
                }
            }
        }
#endif
        V *cols = eval_select_cols(n->ch[1], e);
        g_sql_where++;
        V *where = eval_with_table_columns(from, n->ch[3], e);
        g_sql_where--;
        if (g_error) {   /* a raise (in from or where): the delete stops, and nothing changes */
            free(iefs_path);
            v_free(from); v_free(cols);
            return where;
        }
        V *r = table_sql_delete(from, cols, where);
#ifdef SHAKTI_HAVE_IEFS
        if (r && r->t != T_ERR && iefs_path) {
            char err[256];
            err[0] = 0;
            if (iefs_store_replace(r, iefs_path, err, sizeof err) != 0) {
                const char *e_msg = iefs_last_error();
                v_free(r);
                r = v_err(e_msg && e_msg[0] ? e_msg : (err[0] ? err : "iefs save failed"));
            }
        }
#endif
        if(r && r->t != T_ERR && !iefs_path && n->ch[0] && n->ch[0]->type == N_NAME)
            env_update(e, n->ch[0]->sval, r);
        own_shared_cols(r, from);   /* after env_update: see own_shared_cols */
        free(iefs_path);
        v_free(from); v_free(cols); v_free(where);
        return r;
    }
    case N_CREATE_TABLE: {
        EVAL_STACK_GUARD();
        V *sql_err = require_sql(e);
        P(sql_err,sql_err)
        V *schema = eval_create_schema(n->ch[0], e);
        P(schema->t == T_ERR,schema)
        V *name_v = v_str(n->sval);
        V *r = table_sql_create_table(name_v, schema);
        env_set(e, n->sval, r);
        v_free(schema); v_free(name_v);
        return r;
    }
    case N_INSERT: {
        EVAL_STACK_GUARD();
        V *sql_err = require_sql(e);
        P(sql_err,sql_err)
        V *existing = env_get(e, n->sval);
        P(!existing,v_errf("insert: table '%s' not found", n->sval))
        V *cols = eval_name_list(n->ch[0]);
        P(cols->t == T_ERR,(cols))
        shakti_hold(existing); /* the values may rebind the name */
        V *vals = eval_insert_values(n->ch[1], e);
        if (vals->t == T_ERR) { shakti_unhold(existing); v_free(existing); v_free(cols); return vals; }
        V *r = table_sql_insert(existing, cols, vals);
        shakti_unhold(existing);
        if (r && r->t == T_ERR) {
            g_error = 1;
            if (g_error_val) v_free(g_error_val);
            g_error_val = v_ref(r);
        } else if (r && r != existing) {
            env_update(e, n->sval, r);
        }
        v_free(cols); v_free(vals); v_free(existing);
        return r;
    }
    case N_JOIN: {
        EVAL_STACK_GUARD();
        V *sql_err = require_sql(e);
        P(sql_err,sql_err)
        V *left = eval(n->ch[0], e);
        V *right = eval(n->ch[1], e);
        P(left->t==T_ERR,(v_free(right),left))
        P(right->t==T_ERR,(v_free(left),right))
        const char *lk = n->sval ? n->sval : "";
        const char *rk = (n->nch >= 3 && n->ch[2] && n->ch[2]->sval) ? n->ch[2]->sval : lk;
        V *r = table_join_on(left, right, lk, rk, n->ival ? 4 : 2);
        v_free(left); v_free(right);
        return r;
    }
    case N_ASOF_JOIN: {
        EVAL_STACK_GUARD();
        V *left = eval(n->ch[0], e);
        V *right = eval(n->ch[1], e);
        P(left->t==T_ERR,(v_free(right),left))
        P(right->t==T_ERR,(v_free(left),right))
        V *r = table_asof_comma_join(left, right);
        v_free(left); v_free(right);
        return r;
    }
    case N_UNION_JOIN: {
        EVAL_STACK_GUARD();
        V *left = eval(n->ch[0], e);
        V *right = eval(n->ch[1], e);
        P(left->t==T_ERR,(v_free(right),left))
        P(right->t==T_ERR,(v_free(left),right))
        V *r;
        if(left->t==T_TABLE&&right->t==T_TABLE) r=table_union_join(left,right);
        else if((left->t==T_LIST||left->t==T_IVEC||left->t==T_FVEC)&&
                (right->t==T_LIST||right->t==T_IVEC||right->t==T_FVEC)) r=list_union(left,right);
        else r=v_err("union: requires two tables or two lists/vectors");
        v_free(left); v_free(right);
        return r;
    }
    case N_OUTER_JOIN: {
        EVAL_STACK_GUARD();
        V *left = eval(n->ch[0], e);
        V *right = eval(n->ch[1], e);
        P(left->t==T_ERR,(v_free(right),left))
        P(right->t==T_ERR,(v_free(left),right))
        V *r=table_outer_join(left,right);
        v_free(left); v_free(right);
        return r;
    }
    case N_NAME: {
        V *v = env_get(e, n->sval);
        P(v,v_ref(v))
        if(is_builtin(n->sval)) {
            V *f = v_alloc(T_FN);
            f->s = strdup(n->sval);
            f->n = -1;
            return f;
        }
        return v_errf("name '%s' is not defined", n->sval);
    }
    case N_FSTRING: {
        EVAL_STACK_GUARD();
        const char *s = n->sval;
        char *result = malloc(8192);
        if (!result) return v_err("out of memory");
        int rlen = 0;
        result[0] = 0;
        int i = 0, slen = (int)strlen(s);
        while (i < slen) {
            if ((s[i] == '{' && i + 1 < slen && s[i + 1] == '{') ||
                (s[i] == '}' && i + 1 < slen && s[i + 1] == '}')) {
                char *tmp = realloc(result, (size_t)rlen + 2);
                if (!tmp) goto fstr_oom;
                result = tmp;
                result[rlen++] = s[i];
                i += 2;
                continue;
            }
            if (s[i] == '{' && i + 1 < slen && s[i + 1] != '{') {
                char *raw = NULL, *expr = NULL, *vs = NULL;
                i++;
                int start = i, depth = 1;
                while (i < slen && depth > 0) {
                    if (s[i] == '{') depth++;
                    else if (s[i] == '}') {
                        depth--;
                        if (depth == 0) break;
                    }
                    i++;
                }
                int elen = i - start;
                raw = malloc((size_t)elen + 1);
                if (!raw) goto fstr_oom;
                memcpy(raw, s + start, (size_t)elen);
                raw[elen] = 0;
                char *fmt_spec = NULL;
                int bd = 0;
                for (int k = elen - 1; k >= 0; k--) {
                    if (raw[k] == ']' || raw[k] == ')' || raw[k] == '}') bd++;
                    else if (raw[k] == '[' || raw[k] == '(' || raw[k] == '{') bd--;
                    else if (raw[k] == ':' && bd == 0) {
                        fmt_spec = raw + k + 1;
                        raw[k] = 0;
                        break;
                    }
                }
                size_t rawlen = strlen(raw);
                expr = malloc(rawlen + 2);
                if (!expr) {
                    free(raw);
                    goto fstr_oom;
                }
                memcpy(expr, raw, rawlen);
                expr[rawlen] = '\n';
                expr[rawlen + 1] = 0;
                Node *ast = parse(expr);
                V *val = eval(ast, e);
                node_free(ast);
                if (g_error) {
                    if (val && val->t != T_ERR) v_free(val);
                    else v_free(val);
                    free(expr);
                    free(raw);
                    free(result);
                    return v_nil();
                }
                if (!val) {
                    free(expr);
                    free(raw);
                    free(result);
                    return v_err("f-string: bad interpolation");
                }
                if (fmt_spec && *fmt_spec) {
                    if (val->t == T_FLOAT || val->t == T_INT) {
                        int fv = fstr_fmt_valid(fmt_spec);
                        if (fv != 1) {
                            char spec_copy[40];
                            snprintf(spec_copy, sizeof spec_copy, "%s", fmt_spec);
                            v_free(val);
                            free(expr);
                            free(raw);
                            free(result);
                            if (fv < 0)
                                return v_errf("f-string: format width/precision above %d in ':%s'",
                                              FSTR_FMT_MAX_FIELD, spec_copy);
                            return v_errf("f-string: invalid format specifier ':%s'", spec_copy);
                        }
                        char fmt[64];
                        snprintf(fmt, sizeof fmt, "%%%s", fmt_spec);
                        /* static: on the stack it would be in every eval frame, so in every call */
                        static char buf[512];
                        double dv = val->t == T_FLOAT ? val->f : (double)val->j;
                        snprintf(buf, sizeof buf, fmt, nan_unsigned(dv));
                        vs = strdup(buf);
                    } else {
                        vs = v_to_str(val);
                    }
                } else {
                    V *is = shakti_instance_str(val, e);
                    if (is) { vs = strdup(is->s); v_free(is); }
                    else vs = v_to_str(val);
                }
                if (!vs) {
                    v_free(val);
                    free(expr);
                    free(raw);
                    goto fstr_oom;
                }
                int vslen = (int)strlen(vs);
                {
                    char *tmp = realloc(result, (size_t)rlen + (size_t)vslen + 256);
                    if (!tmp) {
                        free(vs);
                        v_free(val);
                        free(expr);
                        free(raw);
                        goto fstr_oom;
                    }
                    result = tmp;
                }
                memcpy(result + rlen, vs, (size_t)vslen);
                rlen += vslen;
                free(vs);
                v_free(val);
                free(expr);
                free(raw);
                if (i < slen) i++;
            } else {
                char *tmp = realloc(result, (size_t)rlen + 2);
                if (!tmp) goto fstr_oom;
                result = tmp;
                result[rlen++] = s[i++];
            }
        }
        result[rlen] = 0;
        V *r = v_str(result);
        free(result);
        return r;
    fstr_oom:
        free(result);
        return v_err("out of memory");
    }
    case N_LIST: {
        EVAL_STACK_GUARD();
        int nch = n->nch;
        V **elems = calloc(nch?nch:1, sizeof(V*));
        int all_int=1, all_u8=1, all_num=1, all_bool=1;
        for(int i=0;i<nch;i++) {
            elems[i] = eval(n->ch[i], e);
            if(g_error) { for(int j=0;j<=i;j++) v_free(elems[j]); free(elems); return v_nil(); }
            if(elems[i]->t == T_ERR) { V *err = elems[i]; for(int j=0;j<i;j++) v_free(elems[j]); free(elems); return err; }
            if(elems[i]->t != T_INT && elems[i]->t != T_CHAR) all_int = 0;
            if(elems[i]->t != T_CHAR) all_u8 = 0;
            if(elems[i]->t != T_INT && elems[i]->t != T_FLOAT && elems[i]->t != T_CHAR) all_num = 0;
            if(elems[i]->t != T_BOOL) all_bool = 0;
        }
        if(nch > 0 && all_u8) {
            V *r = v_cvec(nch);
            i(nch,{r->B[i]=(unsigned char)elems[i]->j; v_free(elems[i]);})
            free(elems); return r;
        }
        if(nch > 0 && all_int) {
            V *r = v_ivec(nch);
            i(nch,{r->J[i]=elems[i]->j; v_free(elems[i]);})
            free(elems); return r;
        }
        if(nch > 0 && all_num) {
            V *r = v_fvec(nch);
            i(nch,{r->F[i]=to_float(elems[i]); v_free(elems[i]);})
            free(elems); return r;
        }
        if(nch > 0 && all_bool) {
            V *r = v_bvec(nch);
            i(nch,{r->B[i]=elems[i]->j?1:0; v_free(elems[i]);})
            free(elems); return r;
        }
        {
            V *mat = try_promote_matrix(elems, nch);
            if (mat) {
                for (int i = 0; i < nch; i++) v_free(elems[i]);
                free(elems);
                return mat;
            }
        }
        V *r = v_list(nch);
        i(nch,r->L[i] = elems[i])
        free(elems);
        return r;
    }
    case N_DICT: {
        EVAL_STACK_GUARD();
        int np = n->nch / 2;
        V *r = v_dict_empty();
        for (int i = 0; i < np; i++) {
            V *k = eval(n->ch[i*2], e);
            V *val = eval(n->ch[i*2+1], e);
            int64_t at;
            if (!k || k->t == T_ERR) { v_free(val); v_free(r); return k ? k : v_err("dict"); }
            if (!val || val->t == T_ERR) { v_free(k); v_free(r); return val ? val : v_err("dict"); }
            if (k->t == T_STR) v_dict_set(r, k->s, val);
            else if ((at = v_dict_hashed_index(r, k)) >= 0) {
                v_free(r->vals->L[at]);
                r->vals->L[at] = v_ref(val);
            } else v_dict_push(r, k, val);
            v_free(k); v_free(val);
        }
        return r;
    }
    case N_BINOP: {
        EVAL_STACK_GUARD();
        if(n->op == OP_ASOF_COMMA) {
            V *a=eval(n->ch[0],e);
            V *b=eval(n->ch[1],e);
            P(a->t==T_ERR,(v_free(b),a))
            P(b->t==T_ERR,(v_free(a),b))
            V *r=table_comma_join(a,b);
            v_free(a);v_free(b);
            return r;
        }
        if(n->op == OP_AND) {
            V *a = eval(n->ch[0], e);
            P(a->t==T_ERR,a)
            if(a->t==T_BVEC||a->t==T_IVEC||a->t==T_FVEC||a->t==T_CVEC){
                V *b = eval(n->ch[1], e);
                if(b->t==T_ERR){ v_free(a); return b; }
                V *r = vec_logic(a, b, 1);
                v_free(a); v_free(b);
                return r;
            }
            P(!is_truthy(a),a)
            v_free(a);
            return eval(n->ch[1], e);
        }
        if(n->op == OP_OR) {
            V *a = eval(n->ch[0], e);
            P(a->t==T_ERR,a)
            if(a->t==T_BVEC||a->t==T_IVEC||a->t==T_FVEC||a->t==T_CVEC){
                V *b = eval(n->ch[1], e);
                if(b->t==T_ERR){ v_free(a); return b; }
                V *r = vec_logic(a, b, 0);
                v_free(a); v_free(b);
                return r;
            }
            P(is_truthy(a),a)
            v_free(a);
            return eval(n->ch[1], e);
        }
        V *a = eval(n->ch[0], e);
        V *b = eval(n->ch[1], e);
        P(a->t==T_ERR,(v_free(b),a))
        P(b->t==T_ERR,(v_free(a),b))
        V *r = vec_binop(a, b, n->op);
        v_free(a); v_free(b);
        return r;
    }
    case N_CMP: {
        EVAL_STACK_GUARD();
        V *a = eval(n->ch[0], e);
        V *b = eval(n->ch[1], e);
        P(a->t==T_ERR,(v_free(b),a))
        P(b->t==T_ERR,(v_free(a),b))
        if(n->op == OP_IN || n->op == OP_NOT_IN) {
            /* Vector membership: ivec in ivec|list[int] → bvec (dense bitset). */
            if (a->t == T_IVEC && (b->t == T_IVEC || b->t == T_LIST)) {
                int all_int = b->t == T_IVEC;
                if (b->t == T_LIST) {
                    all_int = 1;
                    for (int64_t i = 0; i < b->n; i++)
                        if (!b->L[i] || b->L[i]->t != T_INT) { all_int = 0; break; }
                }
                if (all_int) {
                int64_t bn = b->n;
                int64_t *needles = NULL;
                int64_t nneed = 0;
                if (b->t == T_IVEC) {
                    needles = b->J;
                    nneed = bn;
                } else {
                    needles = malloc((size_t)bn * sizeof(int64_t));
                    if (!needles) {
                        v_free(a); v_free(b);
                        return v_err("out of memory");
                    }
                    for (int64_t i = 0; i < bn; i++) {
                        if (!b->L[i] || b->L[i]->t != T_INT) {
                            free(needles);
                            v_free(a); v_free(b);
                            return v_err("in: list members must be int");
                        }
                        needles[i] = b->L[i]->j;
                    }
                    nneed = bn;
                }
                int64_t bmin = INT64_MAX, bmax = INT64_MIN;
                for (int64_t i = 0; i < nneed; i++) {
                    if (needles[i] < bmin) bmin = needles[i];
                    if (needles[i] > bmax) bmax = needles[i];
                }
                V *r = v_bvec(a->n);
                int invert = (n->op == OP_NOT_IN);
                if (nneed == 0) {
                    for (int64_t i = 0; i < a->n; i++) r->B[i] = invert ? 1 : 0;
                } else if (bmin >= 0 && bmax < 1000000 && bmax >= bmin) {
                    unsigned char *pres = calloc((size_t)bmax + 1, 1);
                    if (!pres) {
                        if (b->t == T_LIST) free(needles);
                        v_free(r); v_free(a); v_free(b);
                        return v_err("out of memory");
                    }
                    for (int64_t i = 0; i < nneed; i++) pres[needles[i]] = 1;
                    for (int64_t i = 0; i < a->n; i++) {
                        int64_t v = a->J[i];
                        int hit = (v >= 0 && v <= bmax && pres[v]);
                        r->B[i] = invert ? !hit : hit;
                    }
                    free(pres);
                } else {
                    /* Fallback: linear scan per element (small needle sets). */
                    for (int64_t i = 0; i < a->n; i++) {
                        int hit = 0;
                        int64_t v = a->J[i];
                        for (int64_t j = 0; j < nneed; j++) {
                            if (needles[j] == v) { hit = 1; break; }
                        }
                        r->B[i] = invert ? !hit : hit;
                    }
                }
                if (b->t == T_LIST) free(needles);
                v_free(a); v_free(b);
                return r;
                }
            }
            int found = 0;
            if(b->t==T_LIST) {
                for(int64_t i=0;i<b->n;i++) {
                    V *c = vec_cmp(a, b->L[i], OP_EQ);
                    if(c->t==T_BOOL && c->j) { found=1; v_free(c); break; }
                    v_free(c);
                }
            } else if(b->t==T_IVEC && a->t==T_INT) {
                for(int64_t i=0;i<b->n;i++) if(b->J[i]==a->j) { found=1; break; }
            } else if(is_vec_t(b->t) && (a->t==T_INT||a->t==T_FLOAT||a->t==T_BOOL||a->t==T_CHAR)) {
                /* a number, bool or char in any other vector: found as `=` finds it, by exact value */
                found = nums_have_num(b, a);
            } else if(is_mat_t(b->t) && b->t!=T_BMAT && (a->t==T_IVEC||a->t==T_FVEC||a->t==T_CVEC||a->t==T_LIST)
                      && a->n==mat_cols(b)) {
                /* a list as long as a row, in a matrix: some row `=` to it, item by item, by exact
                   value. `=` compares no list[bool], so a list[bool] or a row of a matrix[bool] is
                   never found, and an item that isn't a number, bool or char never equals a number. */
                int64_t m = a->n;
                int ok = 1;
                if(a->t==T_LIST) for(int64_t k=0;k<m && ok;k++) {
                    V *y = a->L[k];
                    ok = y && (y->t==T_INT||y->t==T_FLOAT||y->t==T_BOOL||y->t==T_CHAR);
                }
                found = ok && nums_have_row(b, a);
            } else if(b->t==T_STR && a->t==T_STR) {
                found = strstr(b->s, a->s) != NULL;
            } else if(b->t==T_STR && a->t==T_CHAR) {
                found = memchr(b->s, (int)a->j, strlen(b->s)) != NULL;
            } else if(b->t==T_DICT) {
                found = v_dict_index(b, a) >= 0;
            }
            v_free(a); v_free(b);
            return v_bool(n->op == OP_IN ? found : !found);
        }
        /* Item-by-item only while SQL where, select, update or delete is evaluating.
           Everywhere else, two values compare as one bool. */
        if (g_sql_zip) {
            V *z = vec_zip_cmp(a, b, n->op);
            if (z) { v_free(a); v_free(b); return z; }
        }
        V *r = vec_cmp(a, b, n->op);
        v_free(a); v_free(b);
        return r;
    }
    case N_UNOP: {
        EVAL_STACK_GUARD();
        V *a = eval(n->ch[0], e);
        if(n->op == OP_NEG) {
            if(a->t==T_INT || a->t==T_CHAR)  {
                /* -INT64_MIN overflows int64; promote to float. */
                V *r = (a->j==INT64_MIN) ? v_float(-(double)INT64_MIN) : v_int(-a->j);
                v_free(a); return r;
            }
            if(a->t==T_FLOAT){ V *r=v_float(-a->f); v_free(a); return r; }
            if(a->t==T_IVEC || a->t==T_IMAT) {
                int64_t ne = a->t==T_IVEC ? a->n : a->n*mat_cols(a);
                int64_t lo = 0;
                for(int64_t i=0;i<ne;i++) lo |= a->J[i]==INT64_MIN;
                V *r;
                if(lo) {
                    r = a->t==T_IVEC ? v_fvec(a->n) : v_fmat(a->n,mat_cols(a));
                    for(int64_t i=0;i<ne;i++) r->F[i]=-(double)a->J[i];
                } else {
                    r = a->t==T_IVEC ? v_ivec(a->n) : v_imat(a->n,mat_cols(a));
                    for(int64_t i=0;i<ne;i++) r->J[i]=-a->J[i];
                }
                v_free(a); return r;
            }
            if(a->t==T_FVEC) { V *r=v_fvec(a->n); for(int64_t i=0;i<a->n;i++) r->F[i]=-a->F[i]; v_free(a); return r; }
            if(a->t==T_FMAT) { int64_t ne=a->n*mat_cols(a); V *r=v_fmat(a->n,mat_cols(a)); for(int64_t i=0;i<ne;i++) r->F[i]=-a->F[i]; v_free(a); return r; }
        }
        if(n->op == OP_NEG && a && a->t == T_CVEC) {
            V *r = v_ivec(a->n);
            for (int64_t i = 0; i < a->n; i++) r->J[i] = -(int64_t)(unsigned char)a->B[i];
            v_free(a);
            return r;
        }
        if(n->op == OP_NOT) {
            if (a && a->t == T_ERR) return a;
            if (a && a->t == T_BVEC) {
                if (!g_sql_where) { v_free(a); return v_err("not: condition is list[bool]"); }
                V *r = v_bvec(a->n);
                for (int64_t i = 0; i < a->n; i++) r->B[i] = a->B[i] ? 0 : 1;
                v_free(a);
                return r;
            }
            int r = !is_truthy(a); v_free(a); return v_bool(r);
        }
        v_free(a);
        return v_err("bad unop");
    }
    case N_ASSIGN: {
        EVAL_STACK_GUARD();
        Node *target = n->ch[0];
        V *val = eval(n->ch[1], e);
        if(g_error) { v_free(val); return v_nil(); }
        if(target->type == N_LIST) {
            if(val->t!=T_LIST && val->t!=T_IVEC && val->t!=T_FVEC && val->t!=T_CVEC && val->t!=T_BVEC) {
                v_free(val);
                return v_err("cannot unpack non-sequence");
            }
            if(target->nch != val->n) {
                int want = target->nch;
                int64_t got = val->n;
                v_free(val);
                return v_errf("expected %d values, got %lld", want, (long long)got);
            }
            for(int i=0; i<target->nch && i<val->n; i++) {
                if(target->ch[i]->type == N_NAME) {
                    V *elem;
                    if(val->t==T_LIST) elem=val->L[i];
                    else if(val->t==T_IVEC) elem=v_int(val->J[i]);
                    else if(val->t==T_CVEC) elem=v_char(val->B[i]);
                    else if(val->t==T_BVEC) elem=v_bool(val->B[i]!=0);
                    else elem=v_float(val->F[i]);
                    env_set(e, target->ch[i]->sval, elem);
                    if(val->t!=T_LIST) v_free(elem);
                }
            }
            v_free(val);
            return v_nil();
        }
        if(target->type == N_NAME) {
            env_set(e, target->sval, val);
            v_free(val);
            return v_nil();
        }
        if(target->type == N_INDEX) {
            /* m[r][c] : v writes the cell. m[r] is a row copy, so storing into it would be lost. */
            if (target->ch[0]->type == N_INDEX && target->nch >= 2 && target->ch[0]->nch >= 2) {
                V *base = eval(target->ch[0]->ch[0], e);
                if (base && is_mat_t(base->t)) {
                    V *ridx = eval(target->ch[0]->ch[1], e);
                    V *cidx = eval(target->ch[1], e);
                    if (!ridx || ridx->t == T_ERR || !cidx || cidx->t == T_ERR) {
                        v_free(base); v_free(val); v_free(ridx); v_free(cidx);
                        return v_err("bad assignment index");
                    }
                    int ok = (ridx->t == T_INT || ridx->t == T_CHAR) && (cidx->t == T_INT || cidx->t == T_CHAR);
                    int64_t r = ok ? ridx->j : 0, c = ok ? cidx->j : 0;
                    if (ok && r < 0) r += base->n;
                    if (ok && c < 0) c += mat_cols(base);
                    int stored = ok && r >= 0 && r < base->n && c >= 0 && c < mat_cols(base);
                    if (stored && v_ensure_writable(base) != 0) return assign_map_oom(base, ridx, cidx, val);
                    if (stored && base->t == T_IMAT && (val->t == T_INT || val->t == T_CHAR)) base->J[mat_idx(base, r, c)] = val->j;
                    else if (stored && base->t == T_FMAT && (val->t == T_FLOAT || val->t == T_INT || val->t == T_CHAR)) base->F[mat_idx(base, r, c)] = to_float(val);
                    else if (stored && base->t == T_BMAT && val->t == T_BOOL) base->B[mat_idx(base, r, c)] = val->j ? 1 : 0;
                    else if (stored && base->t == T_CMAT && (val->t == T_CHAR || val->t == T_INT)) base->B[mat_idx(base, r, c)] = (unsigned char)val->j;
                    else stored = 0;
                    v_free(base); v_free(ridx); v_free(cidx); v_free(val);
                    return stored ? v_nil() : v_err("cannot store into matrix");
                }
                v_free(base);
            }
            V *obj = eval(target->ch[0], e);
            if (!obj || obj->t == T_ERR) { v_free(val); return obj ? obj : v_err("bad assignment target"); }
            if (target->nch > 3 || (target->nch > 2 && !is_mat_t(obj->t))) {
                v_free(obj); v_free(val);
                return v_err("too many indices");
            }
            if (is_mat_t(obj->t) && target->nch >= 3) {
                V *idx0 = eval(target->ch[1], e);
                if (!idx0 || idx0->t == T_ERR) {
                    v_free(obj); v_free(val);
                    return idx0 ? idx0 : v_err("bad assignment index");
                }
                V *idx1 = eval(target->ch[2], e);
                if (!idx1 || idx1->t == T_ERR) {
                    v_free(obj); v_free(idx0); v_free(val);
                    return idx1 ? idx1 : v_err("bad assignment index");
                }
                int stored = 0, in_range = 0;
                int ints = (idx0->t == T_INT || idx0->t == T_CHAR) && (idx1->t == T_INT || idx1->t == T_CHAR);
                if (ints) {
                    int64_t r = idx0->j, c = idx1->j;
                    if (r < 0) r += obj->n;
                    if (c < 0) c += mat_cols(obj);
                    if (r >= 0 && r < obj->n && c >= 0 && c < mat_cols(obj)) {
                        in_range = 1;
                        if (v_ensure_writable(obj) != 0)
                            return assign_map_oom(obj, idx0, idx1, val);
                        if (obj->t == T_IMAT && (val->t == T_INT || val->t == T_CHAR)) {
                            obj->J[mat_idx(obj, r, c)] = val->j;
                            stored = 1;
                        } else if (obj->t == T_FMAT && (val->t == T_FLOAT || val->t == T_INT || val->t == T_CHAR)) {
                            obj->F[mat_idx(obj, r, c)] = to_float(val);
                            stored = 1;
                        } else if (obj->t == T_BMAT && val->t == T_BOOL) {
                            obj->B[mat_idx(obj, r, c)] = val->j ? 1 : 0;
                            stored = 1;
                        } else if (obj->t == T_CMAT && (val->t == T_CHAR || val->t == T_INT)) {
                            obj->B[mat_idx(obj, r, c)] = (unsigned char)val->j;
                            stored = 1;
                        }
                    }
                }
                if (!stored) {
                    V *err = !ints
                        ? v_errf("cannot index type %s with type %s", type_name(obj->t), type_name(idx0->t))
                        : !in_range ? v_err("index out of range")
                        : v_errf("cannot store type %s in type %s", type_name(val->t), type_name(obj->t));
                    v_free(obj); v_free(idx0); v_free(idx1); v_free(val);
                    return err;
                }
                v_free(obj); v_free(idx0); v_free(idx1); v_free(val);
                return v_nil();
            }
            V *idx = eval(target->ch[1], e);
            if (!idx || idx->t == T_ERR) { v_free(obj); v_free(val); return idx ? idx : v_err("bad assignment index"); }
            if (obj->t == T_TABLE && idx->t == T_STR) {
                V *bad = table_col_check(obj, val);
                if (bad) { v_free(obj); v_free(idx); v_free(val); return bad; }
                int found = -1;
                v_list_unshare(&obj->keys);
                v_list_unshare(&obj->vals);
                for (int i = 0; i < obj->keys->n; i++) {
                    if (obj->keys->L[i] && obj->keys->L[i]->t == T_STR && !strcmp(obj->keys->L[i]->s, idx->s)) { found = i; break; }
                }
                if (found >= 0) {
                    v_free(obj->vals->L[found]);
                    obj->vals->L[found] = v_ref(val);
                    v_mark_table_col(obj->vals->L[found]);
                } else {
                    if (obj->keys->n == 0) obj->n = val->n;
                    V *k = v_str(idx->s);
                    v_mark_table_col(val);
                    v_list_append(obj->keys, k);
                    v_list_append(obj->vals, val);
                    v_free(k);
                }
                v_free(obj); v_free(idx); v_free(val);
                return v_nil();
            }
            int stored = 0, in_range = 0;
            V *oom = store_at(obj, idx, val, &stored, &in_range);
            if (oom) {
                if (!g_error) { v_free(obj); v_free(idx); v_free(val); }
                return oom;
            }
            if (!stored) {
                V *err = index_fail(obj, idx, val, in_range);
                v_free(obj); v_free(idx); v_free(val);
                return err;
            }
            v_free(obj); v_free(idx); v_free(val);
            return v_nil();
        }
        if(target->type == N_DOT) {
            V *obj = eval(target->ch[0], e);
            if (!obj || obj->t == T_ERR) { v_free(val); return obj ? obj : v_err("bad assignment target"); }
            if(obj->t == T_DICT) {
                v_dict_set(obj, target->sval, val);
            } else if(obj->t == T_TABLE) {
                V *bad = table_col_check(obj, val);
                if (bad) { v_free(obj); v_free(val); return bad; }
                int found = -1;
                v_list_unshare(&obj->keys);
                v_list_unshare(&obj->vals);
                for(int i=0; i<obj->keys->n; i++) {
                    if(obj->keys->L[i] && obj->keys->L[i]->t == T_STR &&
                       !strcmp(obj->keys->L[i]->s, target->sval)) { found=i; break; }
                }
                if(found >= 0) {
                    v_free(obj->vals->L[found]);
                    obj->vals->L[found] = v_ref(val);
                    v_mark_table_col(obj->vals->L[found]);
                } else {
                    if (obj->keys->n == 0) obj->n = val->n;
                    V *k = v_str(target->sval);
                    v_mark_table_col(val);
                    v_list_append(obj->keys, k);
                    v_list_append(obj->vals, val);
                    v_free(k);
                }
            }
            v_free(obj); v_free(val);
            return v_nil();
        }
        v_free(val);
        return v_err("bad assignment target");
    }
    case N_AUGASSIGN: {
        EVAL_STACK_GUARD();
        Node *target = n->ch[0];
        if(target->type == N_NAME) return eval_augassign_name(n, e);
        if(target->type == N_DOT) {
            V *obj = eval(target->ch[0], e);
            if (!obj || obj->t == T_ERR) return obj ? obj : v_err("bad augmented assignment target");
            V *key = v_str(target->sval ? target->sval : "");
            V *cur = index_current(obj, key);
            V *delta = eval(n->ch[1], e);
            if (!cur || cur->t == T_ERR) {
                v_free(obj); v_free(key); v_free(delta);
                return cur ? cur : v_err("bad augmented assignment target");
            }
            if (g_error || !delta || delta->t == T_ERR) {
                v_free(obj); v_free(key); v_free(cur);
                return delta ? delta : v_nil();
            }
            V *newval = vec_binop(cur, delta, n->op);
            v_free(cur);
            if (!newval || newval->t == T_ERR) {
                v_free(obj); v_free(key); v_free(delta);
                return newval ? newval : v_err("bad augmented assignment");
            }
            int stored = 0, in_range = 0;
            V *oom = store_at(obj, key, newval, &stored, &in_range);
            v_free(delta);
            if (oom) {
                if (!g_error) { v_free(obj); v_free(key); v_free(newval); }
                return oom;
            }
            v_free(obj); v_free(key); v_free(newval);
            return v_nil();
        }
        if(target->type == N_INDEX) {
            V *obj = eval(target->ch[0], e);
            if (!obj || obj->t == T_ERR) return obj ? obj : v_err("bad augmented assignment target");
            if (target->nch > 3 || (target->nch > 2 && !is_mat_t(obj->t))) {
                v_free(obj);
                return v_err("too many indices");
            }
            if (is_mat_t(obj->t) && target->nch == 3) {
                V *idx0 = eval(target->ch[1], e);
                V *idx1 = eval(target->ch[2], e);
                V *delta = eval(n->ch[1], e);
                if (g_error || !idx0 || idx0->t == T_ERR || !idx1 || idx1->t == T_ERR || !delta || delta->t == T_ERR) {
                    v_free(obj); v_free(idx0); v_free(idx1);
                    return g_error ? (delta && delta->t != T_ERR ? (v_free(delta), v_nil()) : (delta ? delta : v_nil()))
                                   : (idx0 && idx0->t == T_ERR ? (v_free(idx1), v_free(delta), idx0)
                                      : (idx1 && idx1->t == T_ERR ? (v_free(delta), idx1) : (delta ? delta : v_nil())));
                }
                int ints = (idx0->t == T_INT || idx0->t == T_CHAR) && (idx1->t == T_INT || idx1->t == T_CHAR);
                int64_t r = 0, c = 0;
                V *cur = NULL;
                if (ints) {
                    r = idx0->j; c = idx1->j;
                    if (r < 0) r += obj->n;
                    if (c < 0) c += mat_cols(obj);
                    if (r >= 0 && r < obj->n && c >= 0 && c < mat_cols(obj)) {
                        if (obj->t == T_IMAT) cur = v_int(obj->J[mat_idx(obj, r, c)]);
                        else if (obj->t == T_FMAT) cur = v_float(obj->F[mat_idx(obj, r, c)]);
                        else if (obj->t == T_BMAT) cur = v_bool(obj->B[mat_idx(obj, r, c)] != 0);
                        else cur = v_char(obj->B[mat_idx(obj, r, c)]);
                    }
                }
                if (!cur) {
                    v_free(obj); v_free(idx0); v_free(idx1); v_free(delta);
                    return v_err(ints ? "index out of range" : "bad augmented assignment index");
                }
                V *newval = vec_binop(cur, delta, n->op);
                v_free(cur);
                if (!newval || newval->t == T_ERR) {
                    v_free(obj); v_free(idx0); v_free(idx1); v_free(delta);
                    return newval ? newval : v_err("bad augmented assignment");
                }
                int stored = 0;
                if (v_ensure_writable(obj) != 0) {
                    v_free(delta); v_free(newval);
                    return assign_map_oom(obj, idx0, idx1, NULL);
                }
                if (obj->t == T_IMAT && (newval->t == T_INT || newval->t == T_CHAR)) {
                    obj->J[mat_idx(obj, r, c)] = newval->j; stored = 1;
                } else if (obj->t == T_FMAT && (newval->t == T_FLOAT || newval->t == T_INT || newval->t == T_CHAR)) {
                    obj->F[mat_idx(obj, r, c)] = newval->t == T_FLOAT ? newval->f : (double)newval->j; stored = 1;
                } else if (obj->t == T_BMAT && newval->t == T_BOOL) {
                    obj->B[mat_idx(obj, r, c)] = newval->j ? 1 : 0; stored = 1;
                } else if (obj->t == T_CMAT && (newval->t == T_CHAR || newval->t == T_INT)) {
                    obj->B[mat_idx(obj, r, c)] = (unsigned char)newval->j; stored = 1;
                }
                v_free(obj); v_free(idx0); v_free(idx1); v_free(delta); v_free(newval);
                return stored ? v_nil() : v_err("bad augmented assignment");
            }
            V *idx = eval(target->ch[1], e);
            V *delta = eval(n->ch[1], e);
            if (!obj || obj->t == T_ERR) { v_free(idx); v_free(delta); return obj ? obj : v_err("bad augmented assignment target"); }
            if (!idx || idx->t == T_ERR) { v_free(obj); v_free(delta); return idx ? idx : v_err("bad augmented assignment index"); }
            if (!delta || delta->t == T_ERR) { v_free(obj); v_free(idx); return delta ? delta : v_err("bad augmented assignment value"); }
            V *cur = index_current(obj, idx);
            if (!cur || cur->t == T_ERR) {
                v_free(obj); v_free(idx); v_free(delta);
                return cur ? cur : v_err("bad augmented assignment index");
            }
            V *newval = vec_binop(cur, delta, n->op);
            v_free(cur);
            if (!newval || newval->t == T_ERR) {
                v_free(obj); v_free(idx); v_free(delta);
                return newval ? newval : v_err("bad augmented assignment");
            }
            int stored = 0, in_range = 0;
            V *oom = store_at(obj, idx, newval, &stored, &in_range);
            if (oom) {
                v_free(delta);
                if (!g_error) { v_free(obj); v_free(idx); v_free(newval); }
                return oom;
            }
            if (!stored) {
                V *err = index_fail(obj, idx, newval, in_range);
                v_free(obj); v_free(idx); v_free(delta); v_free(newval);
                return err;
            }
            v_free(obj); v_free(idx); v_free(delta); v_free(newval);
            return v_nil();
        }
        if(target->type == N_DOT) {
            V *obj = eval(target->ch[0], e);
            V *delta = eval(n->ch[1], e);
            if (!obj || obj->t == T_ERR) { v_free(delta); return obj ? obj : v_err("bad augmented assignment target"); }
            if (!delta || delta->t == T_ERR) { v_free(obj); return delta ? delta : v_err("bad augmented assignment value"); }
            V *cur = NULL;
            if (obj->t == T_DICT) cur = v_dict_get(obj, target->sval);
            else if (obj->t == T_TABLE && obj->keys) {
                for (int i = 0; i < obj->keys->n; i++)
                    if (obj->keys->L[i] && obj->keys->L[i]->t == T_STR && !strcmp(obj->keys->L[i]->s, target->sval))
                        cur = obj->vals->L[i];
            }
            if (!cur) { v_free(obj); v_free(delta); return v_errf("name '%s' is not defined", target->sval); }
            cur = v_ref(cur);
            V *newval = vec_binop(cur, delta, n->op);
            v_free(cur);
            if (!newval || newval->t == T_ERR) { v_free(obj); v_free(delta); return newval ? newval : v_err("bad augmented assignment"); }
            if (obj->t == T_DICT) v_dict_set(obj, target->sval, newval);
            else if (obj->t == T_TABLE) {
                v_list_unshare(&obj->vals);
                for (int i = 0; i < obj->keys->n; i++)
                    if (obj->keys->L[i] && obj->keys->L[i]->t == T_STR && !strcmp(obj->keys->L[i]->s, target->sval)) {
                        v_free(obj->vals->L[i]);
                        obj->vals->L[i] = v_ref(newval);
                        v_mark_table_col(obj->vals->L[i]);
                    }
            }
            v_free(obj); v_free(delta); v_free(newval);
            return v_nil();
        }
        return v_err("bad augmented assignment target");
    }
    case N_INDEX: {
        EVAL_STACK_GUARD();
        int capture = (g_cap_on == 1);
        if (capture) g_cap_on = 2;
        V *obj = eval(n->ch[0], e);
        P(n->nch < 2, obj)
        if (obj->t == T_ERR) return obj;
        if(obj->t == T_FN) {
            V *al = v_list(n->nch - 1);
            for(int i=1; i<n->nch; i++) al->L[i-1] = eval(n->ch[i], e);
            V *r = builtin_call("__invoke__", (V*[]){obj, al}, 2, NULL, NULL, 0, e);
            v_free(obj); v_free(al); return r;
        }
        for(int i=1; i<n->nch; i++) {
            if (obj->t == T_ERR) break;
            V *idx = eval(n->ch[i], e);
            if (!idx || idx->t == T_ERR) {
                v_free(obj);
                return idx ? idx : v_err("bad index");
            }
            V *next = NULL;
            if(obj->t == T_TABLE && idx->t == T_BVEC) {
                next = table_filter(obj, idx);
            } else if(obj->t == T_TABLE && idx->t == T_STR) {
                V *cols = obj->keys;
                for(int64_t j=0;j<cols->n;j++) {
                    if(strcmp(cols->L[j]->s, idx->s)==0) {
                        next = v_ref(obj->vals->L[j]); break;
                    }
                }
                if(!next) next = v_errf("table has no column '%s'", idx->s);
            } else if(is_mat_t(obj->t) && (idx->t==T_INT || idx->t==T_CHAR)) {
                int64_t j = idx->j;
                if(j < 0) j += obj->n;
                if(j >= 0 && j < obj->n) next = v_mat_row(obj, j);
                else next = v_err("index out of range");
            } else if((obj->t==T_IVEC||obj->t==T_FVEC||obj->t==T_BVEC||obj->t==T_CVEC||obj->t==T_LIST) && idx->t==T_BVEC) {
                next = vec_filter(obj, idx);
            } else if((obj->t==T_IVEC||obj->t==T_FVEC||obj->t==T_BVEC||obj->t==T_CVEC||obj->t==T_LIST) && (idx->t==T_INT||idx->t==T_CHAR)) {
                int64_t j = idx->j;
                if(j < 0) j += obj->n;
                if(j >= 0 && j < obj->n) {
                    if(obj->t==T_IVEC) next = v_int(obj->J[j]);
                    else if(obj->t==T_FVEC) next = v_float(obj->F[j]);
                    else if(obj->t==T_BVEC) next = v_bool(obj->B[j] != 0);
                    else if(obj->t==T_CVEC) next = v_char(obj->B[j]);
                    else next = v_ref(obj->L[j]);
                } else next = v_err("index out of range");
            } else if(obj->t==T_DICT) {
                V *found = v_dict_find(obj, idx);
                next = found ? v_ref(found) : v_nil();
            } else if(obj->t==T_STR && (idx->t==T_INT||idx->t==T_CHAR)) {
                int64_t j = idx->j;
                int64_t slen = strlen(obj->s);
                if(j < 0) j += slen;
                if(j >= 0 && j < slen) {
                    char buf[2] = {obj->s[j], 0};
                    next = v_str(buf);
                } else next = v_err("string index out of range");
            } else {
                next = v_errf("cannot index type %s with type %s", type_name(obj->t), type_name(idx->t));
            }
            if (capture && next && next->t == T_LIST) {
                v_free(g_cap_base); v_free(g_cap_idx);
                g_cap_base = v_ref(obj);
                g_cap_idx = v_ref(idx);
            }
            v_free(obj); v_free(idx);
            obj = next ? next : v_nil();
            if(obj->t == T_ERR) break;
        }
        return obj;
    }
    case N_SLICE: {
        EVAL_STACK_GUARD();
        V *obj = eval(n->ch[0], e);
        V *start_v = eval(n->ch[1], e);
        V *stop_v = eval(n->ch[2], e);
        V *step_v = n->nch > 3 ? eval(n->ch[3], e) : v_int(1);
        V *r = eval_slice(obj, start_v, stop_v, step_v);
        v_free(obj); v_free(start_v); v_free(stop_v); v_free(step_v);
        return r;
    }
    case N_DOT: {
        EVAL_STACK_GUARD();
        V *obj = eval(n->ch[0], e);
        if(obj->t == T_TABLE) {
            V *cols = obj->keys;
            for(int64_t i=0;i<cols->n;i++) {
                if(strcmp(cols->L[i]->s, n->sval)==0) {
                    V *r = v_ref(obj->vals->L[i]); v_free(obj); return r;
                }
            }
            v_free(obj);
            return v_errf("table has no column '%s'", n->sval);
        }
        if(obj->t == T_DICT) {
            V *found = v_dict_get(obj, n->sval);
            if(found) { V *r = v_ref(found); v_free(obj); return r; }
        }
        if(obj->t == T_SUBPROCESS) {
            if(strcmp(n->sval, "pid") == 0) { V *r = v_int(obj->n); v_free(obj); return r; }
            if(strcmp(n->sval, "status") == 0) { V *r = subprocess_status(obj); v_free(obj); return r; }
        }
        v_free(obj);
        return v_errf("attribute '%s' not found", n->sval);
    }
    case N_EACH:
        return eval_each(n, e);
    case N_CALL: {
        EVAL_STACK_GUARD();
        Node *fn_node = n->ch[0];
        if (fn_node->type == N_NAME && !shakti_builtin_fn_shadow && is_builtin(fn_node->sval)
            && strcmp(fn_node->sval, "dict") && strcmp(fn_node->sval, "ktable")
            && strcmp(fn_node->sval, "pop") && strcmp(fn_node->sval, "append")) {
            int bn = n->nch - 1, simple = bn <= 8;
            for (int i = 1; simple && i < n->nch; i++) {
                if (n->ch[i]->type == N_KWARG) simple = 0;
                else if (n->ch[i]->type == N_UNOP && n->ch[i]->op == OP_SPLAT) simple = 0;
            }
            if (simple) {
                V *bargs[8];
                for (int i = 0; i < bn; i++) bargs[i] = eval(n->ch[i + 1], e);
                if (g_error) {
                    for (int i = 0; i < bn; i++) v_free(bargs[i]);
                    return v_nil();
                }
                V *r = builtin_call(fn_node->sval, bargs, bn, NULL, NULL, 0, e);
                for (int i = 0; i < bn; i++) v_free(bargs[i]);
                return r;
            }
        }
        if(fn_node->type == N_LIST && fn_node->ival > 0) {
            if(n->nch==1) {
                switch(fn_node->ival) {
                case T_BVEC: return v_bvec(0);
                case T_CVEC: return v_cvec(0);
                case T_FVEC: return v_fvec(0);
                case T_IVEC: return v_ivec(0);
                case T_BMAT: return v_bmat(0,0);
                case T_CMAT: return v_cmat(0,0);
                case T_FMAT: return v_fmat(0,0);
                case T_IMAT: return v_imat(0,0);
                case T_LIST: return v_list(0);
                default: return v_err("bad typed constructor");
                }
            }
            if(n->nch==2) {
                V *obj = eval(n->ch[1], e);
                if(obj->t == T_LIST && obj->n == 0) {
                    int tag = fn_node->ival;
                    v_free(obj);
                    switch(tag) {
                    case T_BVEC: return v_bvec(0);
                    case T_CVEC: return v_cvec(0);
                    case T_FVEC: return v_fvec(0);
                    case T_IVEC: return v_ivec(0);
                    case T_LIST: return v_list(0);
                    default: return v_err("bad typed constructor");
                    }
                }
                if(obj->t != T_CHAR && obj->t != T_INT) {
                    V *r = builtin_call("list",&obj,1,NULL,NULL,0,e);
                    v_free(obj);
                    return r;
                }
                long long x = obj->j;
                v_free(obj);
                if(x < 0) x = 0;
                switch(fn_node->ival) {
                case T_BVEC: return v_bvec(x);
                case T_CVEC: return v_cvec(x);
                case T_FVEC: return v_fvec(x);
                case T_IVEC: { V *r = v_ivec(x); if (x > 0) memset(r->J, 0, (size_t)x * sizeof(int64_t)); return r; }
                case T_BMAT: return v_bmat(x,0);
                case T_CMAT: return v_cmat(x,0);
                case T_FMAT: return v_fmat(x,0);
                case T_IMAT: return v_imat(x,0);
                case T_LIST: { V *r = v_list(x); for (long long k = 0; k < x; k++) r->L[k] = v_nil(); return r; }
                default: return v_err("bad typed constructor");
                }
            }
            if(n->nch==3) {
                V *o1 = eval(n->ch[1], e);
                V *o2 = eval(n->ch[2], e);
                if((o1->t != T_CHAR && o1->t != T_INT)||(o2->t != T_CHAR && o2->t != T_INT)) {
                    v_free(o1); v_free(o2);
                    return v_err("types");
                }
                long long x = o1->j;
                long long y = o2->j;
                v_free(o1); v_free(o2);
                if(x < 0) x = 0;
                if(y < 0) y = 0;
                switch(fn_node->ival) {
                case T_BVEC:
                case T_CVEC:
                case T_FVEC:
                case T_IVEC:
                case T_LIST: return v_err("too many dimensions");
                case T_BMAT: return v_bmat(x,y);
                case T_CMAT: return v_cmat(x,y);
                case T_FMAT: return v_fmat(x,y);
                case T_IMAT: return v_imat(x,y);
                default: return v_err("bad typed constructor");
                }
            }
            return v_err("too many dimensions");
        }
        if(fn_node->type == N_DOT) {
            const char *method = fn_node->sval;
            int want_cap = method && (!strcmp(method, "pop") || !strcmp(method, "append"))
                && fn_node->ch[0] && fn_node->ch[0]->type == N_INDEX;
            if (want_cap) { cap_clear(); g_cap_on = 1; }
            V *obj = eval(fn_node->ch[0], e);
            g_cap_on = 0;
            if (!obj || obj->t == T_ERR) { cap_clear(); return obj ? obj : v_err("bad call"); }
            int nargs_total = n->nch - 1;
            int args_cap = nargs_total + 1;
            V **args = calloc(args_cap, sizeof(V*));
            int nargs = 0;
            for(int i=1; i<n->nch; i++) {
                if(n->ch[i]->type == N_KWARG) continue;
                int arc = call_arg_eval(n->ch[i], e, &args, &nargs, &args_cap, n->nch - 1 - i);
                if(arc < 0) {
                    cap_clear();
                    v_free(obj);
                    for(int j=0;j<nargs;j++) v_free(args[j]);
                    free(args);
                    return arc == -2 ? v_nil() : v_err("cannot unpack non-sequence");
                }
            }
            V *attr = NULL;
            if(obj->t == T_DICT) {
                attr = v_dict_get(obj, method);
            }
            if(attr && (attr->t == T_FN || shakti_is_class(attr))) {
                attr = v_ref(attr); /* the keyword arguments below may replace it in obj */
                int nkw = 0;
                for(int i=1; i<n->nch; i++) nkw += n->ch[i]->type == N_KWARG;
                V **kwnames = nkw ? calloc(nkw, sizeof(V*)) : NULL;
                V **kwvals = nkw ? calloc(nkw, sizeof(V*)) : NULL;
                nkw = 0;
                for(int i=1; i<n->nch; i++) {
                    if(n->ch[i]->type == N_KWARG) {
                        kwnames[nkw] = v_str(n->ch[i]->sval);
                        kwvals[nkw] = eval(n->ch[i]->ch[0], e);
                        nkw++;
                    }
                }
                if (g_error) {
                    cap_clear();
                    v_free(attr); v_free(obj);
                    for(int j=0;j<nargs;j++) v_free(args[j]);
                    for(int j=0;j<nkw;j++) { v_free(kwnames[j]); v_free(kwvals[j]); }
                    free(args); free(kwnames); free(kwvals);
                    return v_nil();
                }
                V *self = NULL;
                V *lead = obj->keys && obj->keys->n > 0 ? obj->keys->L[0] : NULL;
                if(lead && lead->t == T_STR && lead->s[0] == '_' && lead->s[1] == '_') {
                    if(shakti_is_class(obj)) {
                        V *cur = env_get(e, "self");
                        if(cur && shakti_isinstance(cur, obj)) self = cur;
                    } else if(shakti_is_instance(obj)) {
                        self = obj;
                    }
                }
                V *result = attr->t == T_FN ? call_fn(attr, self, args, nargs, kwnames, kwvals, nkw, e)
                                            : class_new(attr, args, nargs, kwnames, kwvals, nkw, e);
                v_free(attr);
                v_free(obj);
                for(int i=0;i<nargs;i++) v_free(args[i]);
                for(int i=0;i<nkw;i++) { v_free(kwnames[i]); v_free(kwvals[i]); }
                free(args); free(kwnames); free(kwvals);
                cap_clear();
                return result;
            }
            if(obj->t == T_SUBPROCESS) {
                V *r;
                if(!nargs) r = subprocess_next(obj, -1);
                else if(nargs == 1 && args[0]->t == T_FLOAT) r = subprocess_next(obj, args[0]->f);
                else if(nargs == 1 && args[0]->t == T_INT) r = subprocess_next(obj, (double)args[0]->j);
                else if(nargs == 1 && args[0]->t == T_NIL) r = subprocess_next(obj, -1.0);
                else r = v_int(subprocess_send(obj, args, nargs));
                v_free(obj);
                for(int i=0;i<nargs;i++) v_free(args[i]);
                free(args);
                cap_clear();
                return r;
            }
            if ((!strcmp(method, "pop") || !strcmp(method, "append")) &&
                cow_list_arg(e, fn_node->ch[0], &obj) < 0) {
                V *err = g_cow_err ? g_cow_err : v_err("shared list");
                g_cow_err = NULL;
                cap_clear();
                v_free(obj);
                for(int i=0;i<nargs;i++) v_free(args[i]);
                free(args);
                return err;
            }
            cap_clear();
            V *r = method_call(obj, method, args, nargs, e);
            v_free(obj);
            for(int i=0;i<nargs;i++) v_free(args[i]);
            free(args);
            return r;
        }
        int nargs_total = n->nch - 1;
        int args_cap = nargs_total + 1;
        V **args = calloc(args_cap, sizeof(V*));
        V **kwnames = calloc(nargs_total+1, sizeof(V*));
        V **kwvals = calloc(nargs_total+1, sizeof(V*));
        int nargs = 0, nkw = 0;
        int positional_names = 0;
        if (fn_node->type == N_NAME &&
            (!strcmp(fn_node->sval, "dict") || !strcmp(fn_node->sval, "ktable")) &&
            n->nch > 2) {
            positional_names = 1;
            for (int i = 1; i < n->nch; i++) {
                if (n->ch[i]->type != N_NAME) { positional_names = 0; break; }
            }
        }
        for(int i=1; i<n->nch; i++) {
            if(n->ch[i]->type == N_KWARG) {
                kwnames[nkw] = v_str(n->ch[i]->sval);
                kwvals[nkw] = eval(n->ch[i]->ch[0], e);
                nkw++;
            } else if (positional_names) {
                kwnames[nkw] = v_str(n->ch[i]->sval);
                kwvals[nkw] = eval(n->ch[i], e);
                nkw++;
            } else {
                int capture_arg = i == 1 && n->ch[i]->type == N_INDEX && fn_node->type == N_NAME
                    && fn_node->sval && (!strcmp(fn_node->sval, "pop") || !strcmp(fn_node->sval, "append"));
                if (capture_arg) { cap_clear(); g_cap_on = 1; }
                int arc = call_arg_eval(n->ch[i], e, &args, &nargs, &args_cap, n->nch - 1 - i);
                g_cap_on = 0;
                if(arc < 0) {
                    cap_clear();
                    for(int j=0;j<nargs;j++) v_free(args[j]);
                    for(int j=0;j<nkw;j++) { v_free(kwnames[j]); v_free(kwvals[j]); }
                    free(args); free(kwnames); free(kwvals);
                    return arc == -2 ? v_nil() : v_err("cannot unpack non-sequence");
                }
            }
            if (g_error) {
                cap_clear();
                for(int j=0;j<nargs;j++) v_free(args[j]);
                for(int j=0;j<nkw;j++) { v_free(kwnames[j]); v_free(kwvals[j]); }
                free(args); free(kwnames); free(kwvals);
                return v_nil();
            }
        }
        if (g_error) {
            cap_clear();
            for(int j=0;j<nargs;j++) v_free(args[j]);
            for(int j=0;j<nkw;j++) { v_free(kwnames[j]); v_free(kwvals[j]); }
            free(args); free(kwnames); free(kwvals);
            return v_nil();
        }
        if(fn_node->type == N_NAME && is_builtin(fn_node->sval)) {
            V *shadow = env_get(e, fn_node->sval);
            if (shadow && shadow->t == T_FN) {
                /* a user def with a builtin's name is called; the builtin is the fallback */
            } else {
            if ((!strcmp(fn_node->sval, "pop") || !strcmp(fn_node->sval, "append")) &&
                nargs >= 1 && n->nch > 1 && n->ch[1]->type != N_KWARG &&
                cow_list_arg(e, n->ch[1], &args[0]) < 0) {
                V *err = g_cow_err ? g_cow_err : v_err("shared list");
                g_cow_err = NULL;
                cap_clear();
                for(int i=0;i<nargs;i++) v_free(args[i]);
                for(int i=0;i<nkw;i++) { v_free(kwnames[i]); v_free(kwvals[i]); }
                free(args); free(kwnames); free(kwvals);
                return err;
            }
            cap_clear();
            V *r = builtin_call(fn_node->sval, args, nargs, kwnames, kwvals, nkw, e);
            for(int i=0;i<nargs;i++) v_free(args[i]);
            for(int i=0;i<nkw;i++) { v_free(kwnames[i]); v_free(kwvals[i]); }
            free(args); free(kwnames); free(kwvals);
            return r;
            }
        }
        V *fn = NULL;
        if(fn_node->type == N_NAME) {
            fn = env_get(e, fn_node->sval);
            if(fn) fn = v_ref(fn);
        } else {
            fn = eval(fn_node, e);
        }
        if (fn && fn->t == T_SUBPROCESS) {
            V *result;
            if (nargs && args[0]->t == T_FLOAT)
                result = subprocess_next(fn, args[0]->f);
            else if (nargs && args[0]->t == T_INT)
                result = subprocess_next(fn, (double)args[0]->j);
            else if (!nargs || args[0]->t == T_NIL)
                result = subprocess_next(fn, -1.0);
            else
                result = v_int(subprocess_send(fn, args, nargs));
            v_free(fn);
            for(int i=0;i<nargs;i++) v_free(args[i]);
            for(int i=0;i<nkw;i++) { v_free(kwnames[i]); v_free(kwvals[i]); }
            free(args); free(kwnames); free(kwvals);
            return result;
        }
        if(fn && fn->t == T_FN && fn->n == -1 && fn->s) {
            V *r = builtin_call(fn->s, args, nargs, kwnames, kwvals, nkw, e);
            v_free(fn);
            for(int i=0;i<nargs;i++) v_free(args[i]);
            for(int i=0;i<nkw;i++) { v_free(kwnames[i]); v_free(kwvals[i]); }
            free(args); free(kwnames); free(kwvals);
            return r;
        }
        if(fn && shakti_is_class(fn)) {
            V *result = class_new(fn, args, nargs, kwnames, kwvals, nkw, e);
            v_free(fn);
            for(int i=0;i<nargs;i++) v_free(args[i]);
            for(int i=0;i<nkw;i++) { v_free(kwnames[i]); v_free(kwvals[i]); }
            free(args); free(kwnames); free(kwvals);
            return result;
        }
        if(!fn || fn->t != T_FN) {
            if(fn) v_free(fn);
            for(int i=0;i<nargs;i++) v_free(args[i]);
            for(int i=0;i<nkw;i++) { v_free(kwnames[i]); v_free(kwvals[i]); }
            free(args); free(kwnames); free(kwvals);
            return v_errf("'%s' is not callable", fn_node->sval ? fn_node->sval : "?");
        }
        Env *call_env = env_acquire(fn->closure);
        if (!(nkw == 0 && nargs == 1 && bind_one_arg(call_env, fn, args[0]))) {
            V *err = bind_params(call_env, fn, args, nargs, kwnames, kwvals, nkw);
            if (err) {
                env_leave(call_env);
                v_free(fn);
                for(int i=0;i<nargs;i++) v_free(args[i]);
                for(int i=0;i<nkw;i++) { v_free(kwnames[i]); v_free(kwvals[i]); }
                free(args); free(kwnames); free(kwvals);
                return err;
            }
        }
        Node *body = fn_ast[(int)fn->j];
        int npush = push_list_vals(args, nargs) + push_list_vals(kwvals, nkw);
        V *result = eval_fn(body, call_env);
        pop_list_vals(npush);
        if(g_returning) {
            g_returning = 0;
            v_free(result);
            result = g_retval ? g_retval : v_nil();
            g_retval = NULL;
        }
        env_leave(call_env);
        v_free(fn);
        for(int i=0;i<nargs;i++) v_free(args[i]);
        for(int i=0;i<nkw;i++) { v_free(kwnames[i]); v_free(kwvals[i]); }
        free(args); free(kwnames); free(kwvals);
        return result;
    }
    case N_IF: {
        EVAL_STACK_GUARD();
        for(int i=0; i<n->nch; i+=2) {
            V *cond = eval(n->ch[i], e);
            if (cond && (cond->t == T_ERR || cond->t == T_BVEC)) {
                g_error = 1;
                if (g_error_val) v_free(g_error_val);
                g_error_val = cond->t == T_BVEC ? v_err("if: condition is list[bool]") : v_ref(cond);
                v_free(cond);
                return v_nil();
            }
            int t = is_truthy(cond);
            v_free(cond);
            P(t,eval(n->ch[i+1], e))
        }
        return v_nil();
    }
    case N_WHILE: {
        EVAL_STACK_GUARD();
        V *fast = try_fast_counting_while(n, e);
        if(fast) return fast;
        V *r = v_nil();
        for(;;) {
            if (r && r->t == T_ERR) {
                g_error = 1;
                if (g_error_val) v_free(g_error_val);
                g_error_val = r;
                return v_nil();
            }
            V *cond = eval(n->ch[0], e);
            if (cond && (cond->t == T_ERR || cond->t == T_BVEC)) {
                g_error = 1;
                if (g_error_val) v_free(g_error_val);
                g_error_val = cond->t == T_BVEC ? v_err("while: condition is list[bool]") : v_ref(cond);
                v_free(cond); v_free(r);
                return v_nil();
            }
            int t = is_truthy(cond); v_free(cond);
            if(!t) break;
            v_free(r);
            r = eval(n->ch[1], e);
            P(g_returning || g_error,r)
            if(g_breaking) { g_breaking=0; break; }
            if(g_continuing) { g_continuing=0; continue; }
        }
        return r;
    }
    case N_FOR: {
        EVAL_STACK_GUARD();
        Node *vars = n->ch[0];
        V *iter = eval(n->ch[1], e);
        if (!iter) return v_err("for: no iterable");
        if (iter->t == T_ERR) return iter;
        V *r = v_nil();
        if(iter->t == T_IVEC) {
            for(int64_t i=0;i<iter->n;i++) {
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(iter);
                    return v_nil();
                }
                V *item = iter->t == T_IVEC ? v_int(iter->J[i]) : iter->L[i] ? v_ref(iter->L[i]) : v_nil();
                for_set_vars(vars, item, e);
                v_free(item);
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(iter->t == T_FVEC) {
            for(int64_t i=0;i<iter->n;i++) {
                V *item = v_float(iter->F[i]);
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(item);
                    v_free(iter);
                    return v_nil();
                }
                for_set_vars(vars, item, e);
                v_free(item);
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(iter->t == T_CVEC) {
            for(int64_t i=0;i<iter->n;i++) {
                V *item = v_char(iter->B[i]);
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(item);
                    v_free(iter);
                    return v_nil();
                }
                for_set_vars(vars, item, e);
                v_free(item);
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(iter->t == T_BVEC) {
            for(int64_t i=0;i<iter->n;i++) {
                V *item = v_bool(iter->B[i] != 0);
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(item);
                    v_free(iter);
                    return v_nil();
                }
                for_set_vars(vars, item, e);
                v_free(item);
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(iter->t == T_LIST) {
            for(int64_t i=0;i<iter->n;i++) {
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(iter);
                    return v_nil();
                }
                for_set_vars(vars, iter->L[i], e);
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(is_mat_t(iter->t)) {
            for(int64_t i=0;i<iter->n;i++) {
                V *item = v_mat_row(iter, i);
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(item);
                    v_free(iter);
                    return v_nil();
                }
                for_set_vars(vars, item, e);
                v_free(item);
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(iter->t == T_STR) {
            int64_t slen = strlen(iter->s);
            for(int64_t i=0;i<slen;i++) {
                char buf[2] = {iter->s[i], 0};
                V *ch = v_str(buf);
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(ch);
                    v_free(iter);
                    return v_nil();
                }
                for_set_vars(vars, ch, e);
                v_free(ch); v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(iter->t == T_SUBPROCESS) {
            for(;;) {
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(iter);
                    return v_nil();
                }
                V *item = subprocess_next(iter, 0.0);
                if(g_error) { v_free(iter); return item; }
                if(!item || item->t == T_NIL) { v_free(item); break; }
                for_set_vars(vars, item, e);
                v_free(item);
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(iter->t == T_INPUT) {
            for(;;) {
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(iter);
                    return v_nil();
                }
                V *item = input_stream_next(iter);
                if(g_error) { v_free(iter); return item; }
                if(!item || item->t == T_NIL) { v_free(item); break; }
                for_set_vars(vars, item, e);
                v_free(item);
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(iter->t == T_TABLE) {
            for(int64_t i=0;i<iter->n;i++) {
                V *item = table_row(iter, i);
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(item);
                    v_free(iter);
                    return v_nil();
                }
                for_set_vars(vars, item, e);
                v_free(item);
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        } else if(iter->t == T_DICT) {
            for(int64_t i=0;i<iter->n;i++) {
                if (r && r->t == T_ERR) {
                    g_error = 1;
                    if (g_error_val) v_free(g_error_val);
                    g_error_val = r;
                    v_free(iter);
                    return v_nil();
                }
                if(vars->type == N_LIST && vars->nch >= 2) {
                    env_set(e, vars->ch[0]->sval, iter->keys->L[i]);
                    env_set(e, vars->ch[1]->sval, iter->vals->L[i]);
                } else {
                    for_set_vars(vars, iter->keys->L[i], e);
                }
                v_free(r);
                r = eval(n->ch[2], e);
                if(g_returning||g_error) { v_free(iter); return r; }
                if(g_breaking) { g_breaking=0; break; }
                if(g_continuing) { g_continuing=0; }
            }
        }
        v_free(iter);
        return r;
    }
    case N_DEF: {
        EVAL_STACK_GUARD();
        V *params = v_list(n->ch[0]->nch);
        V *defaults = v_list(n->ch[0]->nch);
        for(int i=0; i<n->ch[0]->nch; i++) {
            params->L[i] = v_str(n->ch[0]->ch[i]->sval);
            if(n->nch > 2 && i < n->ch[2]->nch && n->ch[2]->ch[i]->type != N_PASS) {
                defaults->L[i] = eval(n->ch[2]->ch[i], e);
            } else {
                defaults->L[i] = NULL;
            }
        }
        Node *body = n->ch[1];
        V *fn = v_fn(params, defaults, body, e);
        if(fn->t == T_ERR) {
            g_error = 1;
            if(g_error_val) { v_free(g_error_val); g_error_val = NULL; }
            g_error_val = v_ref(fn);
            v_free(params); v_free(defaults); v_free(fn);
            return v_nil();
        }
        env_set(e, n->sval, fn);
        v_free(params); v_free(defaults); v_free(fn);
        return v_nil();
    }
    case N_LAMBDA: {
        EVAL_STACK_GUARD();
        V *params = v_list(n->ch[0]->nch);
        V *defaults = v_list(n->ch[0]->nch);
        for(int i=0; i<n->ch[0]->nch; i++) {
            params->L[i] = v_str(n->ch[0]->ch[i]->sval);
            if(n->nch > 2 && i < n->ch[2]->nch && n->ch[2]->ch[i]->type != N_PASS) {
                defaults->L[i] = eval(n->ch[2]->ch[i], e);
            } else {
                defaults->L[i] = NULL;
            }
        }
        Node *body = n->ch[1];
        V *fn = v_fn(params, defaults, body, e);
        v_free(params); v_free(defaults);
        if(fn->t == T_ERR) {
            g_error = 1;
            if(g_error_val) { v_free(g_error_val); g_error_val = NULL; }
            g_error_val = v_ref(fn);
            v_free(fn);
            return v_nil();
        }
        return fn;
    }
    case N_RETURN: {
        EVAL_STACK_GUARD();
        V *rv;
        if(n->nch > 0) rv = eval(n->ch[0], e);
        else rv = v_nil();
        if (g_retval) v_free(g_retval);
        g_retval = rv;
        g_returning = 1;
        return v_nil();
    }
    case N_BREAK:    { g_breaking = 1; return v_nil(); }
    case N_CONTINUE: { g_continuing = 1; return v_nil(); }
    case N_RAISE: {
        EVAL_STACK_GUARD();
        V *val = n->nch > 0 ? eval(n->ch[0], e) : v_err("Exception");
        g_error = 1;
        if (val->t == T_ERR) {
            g_error_val = v_ref(val);
        } else {
            char *s = v_to_str(val);
            g_error_val = v_errf("%s", s ? s : "");
            free(s);
        }
        v_free(val);
        return v_nil();
    }
    case N_TRY: {
        EVAL_STACK_GUARD();
        /* Slots: 0 try, 1 except, 2 else, 3 finally. Missing clauses are N_PASS. */
        int prev_error = g_error;
        int has_except = n->nch > 1 && n->ch[1]->type != N_PASS;
        int pending_error = 0;
        V *pending_err = NULL;
        g_error = 0;
        V *r = n->nch > 0 ? eval(n->ch[0], e) : v_nil();
        int flow = g_returning || g_breaking || g_continuing;
        int failed = g_error || (r && r->t == T_ERR);
        if (failed && !flow && has_except) {
            g_error = 0;
            if (n->sval && g_error_val) env_set(e, n->sval, g_error_val);
            else if (n->sval && r && r->t == T_ERR) env_set(e, n->sval, r);
            if (g_error_val) { v_free(g_error_val); g_error_val = NULL; }
            v_free(r);
            r = eval(n->ch[1], e);
        } else if (failed && !flow) {
            pending_error = 1;
            if (g_error_val) {
                pending_err = g_error_val;
                g_error_val = NULL;
            } else if (r && r->t == T_ERR) {
                pending_err = v_ref(r);
            } else {
                pending_err = v_err("Exception");
            }
            g_error = 0;
            v_free(r);
            r = v_nil();
        } else if (!failed && !flow && n->nch > 2 && n->ch[2]->type != N_PASS) {
            v_free(r);
            r = eval(n->ch[2], e);
        }
        int handler_error = g_error;
        V *handler_val = g_error_val;
        int sb = g_breaking, sc = g_continuing, sr = g_returning;
        V *try_ret = g_retval;
        g_error = 0;
        g_error_val = NULL;
        g_retval = NULL;
        g_breaking = g_continuing = g_returning = 0;
        if (n->nch > 3 && n->ch[3]->type != N_PASS) {
            V *f = eval(n->ch[3], e);
            v_free(f);
        }
        if (g_error) {
            if (try_ret) v_free(try_ret);
            if (pending_err) v_free(pending_err);
            if (handler_val) v_free(handler_val);
            v_free(r);
            return v_nil();
        }
        if (g_returning || g_breaking || g_continuing) {
            if (try_ret && try_ret != g_retval) v_free(try_ret);
            if (pending_err) v_free(pending_err);
            if (handler_val) v_free(handler_val);
            v_free(r);
            return v_nil();
        }
        g_breaking = sb;
        g_continuing = sc;
        g_returning = sr;
        if (sr) g_retval = try_ret;
        else if (try_ret) v_free(try_ret);
        if (pending_error) {
            g_error = 1;
            g_error_val = pending_err;
            if (handler_val) v_free(handler_val);
        } else if (handler_error) {
            g_error = 1;
            g_error_val = handler_val;
        } else {
            if (handler_val) v_free(handler_val);
            g_error = prev_error;
        }
        return r;
    }
    case N_WITH: {
        EVAL_STACK_GUARD();
        V *ctx = eval(n->ch[0], e);
        if(n->sval) env_set(e, n->sval, ctx);
        V *r = eval(n->ch[1], e);
        v_free(ctx);
        return r;
    }
    case N_DEL: {
        Node *tgt = n->nch > 0 ? n->ch[0] : NULL;
        if(!tgt) return v_err("bad del target");
        if(tgt->type == N_NAME) {
            if(!env_del(e, tgt->sval)) return v_errf("name '%s' is not defined", tgt->sval);
            return v_nil();
        }
        if(tgt->type == N_INDEX && tgt->nch >= 2) {
            V *obj = eval(tgt->ch[0], e);
            V *idx = eval(tgt->ch[1], e);
            int64_t j;
            if(!obj || obj->t == T_ERR) { v_free(idx); return obj ? obj : v_err("bad del target"); }
            if(!idx || idx->t == T_ERR) { v_free(obj); return idx ? idx : v_err("bad del target"); }
            if(obj->t == T_DICT) {
                int64_t at = v_dict_hashed_index(obj, idx);
                if(at < 0) { v_free(obj); v_free(idx); return v_err("key"); }
                v_dict_delete_at(obj, at);
                v_free(obj); v_free(idx);
                return v_nil();
            }
            if((idx->t == T_INT || idx->t == T_CHAR) &&
               (obj->t == T_LIST || obj->t == T_IVEC || obj->t == T_FVEC || obj->t == T_BVEC || obj->t == T_CVEC)) {
                j = idx->j;
                if(j < 0) j += obj->n;
                if(j < 0 || j >= obj->n) { v_free(obj); v_free(idx); return v_err("index out of range"); }
                if (v_ensure_writable(obj) != 0) return assign_map_oom(obj, idx, NULL, NULL);
                if(obj->t == T_LIST) {
                    v_free(obj->L[j]);
                    if(j + 1 < obj->n) memmove(obj->L + j, obj->L + j + 1, (size_t)(obj->n - j - 1) * sizeof(V *));
                } else if(obj->t == T_IVEC) {
                    if(j + 1 < obj->n) memmove(obj->J + j, obj->J + j + 1, (size_t)(obj->n - j - 1) * sizeof(int64_t));
                } else if(obj->t == T_FVEC) {
                    if(j + 1 < obj->n) memmove(obj->F + j, obj->F + j + 1, (size_t)(obj->n - j - 1) * sizeof(double));
                } else {
                    if(j + 1 < obj->n) memmove(obj->B + j, obj->B + j + 1, (size_t)(obj->n - j - 1));
                }
                obj->n--;
                v_free(obj); v_free(idx);
                return v_nil();
            }
            v_free(obj); v_free(idx);
            return v_err("bad del target");
        }
        return v_err("bad del target");
    }
    case N_GLOBAL: {
        if (n->sval && n->sval[0]) {
            V *mark = v_nil();
            env_set_kind(e, n->sval, mark, ENV_BIND_GLOBAL);
            v_free(mark);
        }
        return v_nil();
    }
    case N_CLASS: {
        EVAL_STACK_GUARD();
        Env *cls_env = env_new(e);
        V *r = eval(n->ch[0], cls_env);
        v_free(r);
        V *bases = v_list(0);
        V *keys = v_list(cls_env->len + 1);
        V *vals = v_list(cls_env->len + 1);
        keys->L[0] = v_str("__bases__");
        vals->L[0] = v_ref(bases);
        i(cls_env->len,{
            keys->L[i + 1] = v_str(cls_env->names[i]);
            vals->L[i + 1] = v_ref(cls_env->vals[i]);
        })
        if(n->nch > 1 && n->ch[1]->type == N_LIST) {
            for(int b=0; b<n->ch[1]->nch; b++) {
                V *base = eval(n->ch[1]->ch[b], e);
                if(!shakti_is_class(base)) {
                    v_free(base); v_free(bases); v_free(keys); v_free(vals);
                    env_leave(cls_env);
                    return v_errf("class %s: base is not a class", n->sval);
                }
                for(int64_t j=0; j<base->keys->n; j++) {
                    V *k = base->keys->L[j];
                    if(j == 0 || !k || k->t != T_STR) continue;
                    int dup = 0;
                    for(int64_t m=0; m<keys->n && !dup; m++)
                        dup = keys->L[m]->t == T_STR && !strcmp(keys->L[m]->s, k->s);
                    if(dup) continue;
                    v_list_append(keys, k);
                    v_list_append(vals, base->vals->L[j]);
                }
                v_list_append(bases, base);
                v_free(base);
            }
        }
        v_free(bases);
        V *cls = v_dict(keys, vals);
        env_set(e, n->sval, cls);
        v_free(keys); v_free(vals); v_free(cls);
        env_leave(cls_env);
        return v_nil();
    }
    case N_BLOCK: {
        EVAL_STACK_GUARD();
        V *r = v_nil();
        i(n->nch,{
            if (r && r->t == T_ERR) {
                g_error = 1;
                if (g_error_val) v_free(g_error_val);
                g_error_val = r;
                return v_nil();
            }
            v_free(r);
            r = eval(n->ch[i], e);
            P(g_returning || g_breaking || g_continuing || g_error,r)
        })
        return r;
    }
    case N_IMPORT: return do_import(n->sval, e);
    default:
        return v_errf("unknown node type %d", n->type);
    }
}
