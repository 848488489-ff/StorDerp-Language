#include "sdb_stdlib.h"
#include <ctype.h>
#include <time.h>

static char *interp_string(Interp *in, const char *s) {
    Buf b; buf_init(&b);
    const char *p = s;
    while (*p) {
        if (*p == '%') {
            const char *q = p + 1;
            while (isalnum((unsigned char)*q) || *q == '_') q++;
            if (q > p + 1 && *q == '%') {
                char *name = xstrndup(p + 1, (size_t)(q - p - 1));
                Value *v = env_get(in->env, name);
                if (v) { char *t = value_to_string(v); buf_puts(&b, t); }
                else { buf_putc(&b, '%'); buf_puts(&b, name); buf_putc(&b, '%'); }
                p = q + 1;
                continue;
            }
        }
        buf_putc(&b, *p);
        p++;
    }
    return buf_take(&b);
}

/* ---- output ---- */
static Value *bi_export(Interp *in, Value **a, int n) {
    for (int i = 0; i < n; i++) {
        if (i) printf(" ");
        if (a[i]->type == VAL_STR) { char *s = interp_string(in, a[i]->as.str); printf("%s", s); }
        else { char *s = value_to_string(a[i]); printf("%s", s); }
    }
    printf("\n");
    return val_nil();
}

/* ---- numeric helpers ---- */
static double as_num(Value *v) {
    if (v->type == VAL_NUM) return v->as.num;
    if (v->type == VAL_BOOL) return v->as.b;
    return 0;
}
static Value *num_arr_arg(Value **a, int n) {
    if (n < 1 || a[0]->type != VAL_ARR) {
        fprintf(stderr, "StorDerp: expected an array argument\n");
        exit(1);
    }
    return a[0];
}
static int cmp_num(const void *pa, const void *pb) {
    Value *a = *(Value **)pa, *b = *(Value **)pb;
    if (a->type == VAL_STR && b->type == VAL_STR) return strcmp(a->as.str, b->as.str);
    double x = as_num(a), y = as_num(b);
    return x < y ? -1 : x > y ? 1 : 0;
}

static Value *bi_len(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 1) return val_num(0);
    if (a[0]->type == VAL_ARR) return val_num(a[0]->as.arr.len);
    if (a[0]->type == VAL_STR) return val_num((double)strlen(a[0]->as.str));
    return val_num(0);
}
static Value *bi_push(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 2 || a[0]->type != VAL_ARR) return val_nil();
    arr_push(a[0], a[1]);
    return a[0];
}
static Value *bi_pop(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 1 || a[0]->type != VAL_ARR || a[0]->as.arr.len == 0) return val_nil();
    Value *v = a[0]->as.arr.v[--a[0]->as.arr.len];
    return v;
}
static Value *bi_sort(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    qsort(arr->as.arr.v, arr->as.arr.len, sizeof(Value *), cmp_num);
    return arr;
}
static Value *bi_rsort(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    qsort(arr->as.arr.v, arr->as.arr.len, sizeof(Value *), cmp_num);
    for (int i = 0, j = arr->as.arr.len - 1; i < j; i++, j--) {
        Value *t = arr->as.arr.v[i]; arr->as.arr.v[i] = arr->as.arr.v[j]; arr->as.arr.v[j] = t;
    }
    return arr;
}
static Value *bi_reverse(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    for (int i = 0, j = arr->as.arr.len - 1; i < j; i++, j--) {
        Value *t = arr->as.arr.v[i]; arr->as.arr.v[i] = arr->as.arr.v[j]; arr->as.arr.v[j] = t;
    }
    return arr;
}
static Value *bi_sum(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    double s = 0;
    for (int i = 0; i < arr->as.arr.len; i++) s += as_num(arr->as.arr.v[i]);
    return val_num(s);
}
static Value *bi_avg(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    double s = 0;
    for (int i = 0; i < arr->as.arr.len; i++) s += as_num(arr->as.arr.v[i]);
    return val_num(arr->as.arr.len ? s / arr->as.arr.len : 0);
}
static Value *bi_min(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    if (arr->as.arr.len == 0) return val_nil();
    double m = as_num(arr->as.arr.v[0]);
    for (int i = 1; i < arr->as.arr.len; i++) { double x = as_num(arr->as.arr.v[i]); if (x < m) m = x; }
    return val_num(m);
}
static Value *bi_max(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    if (arr->as.arr.len == 0) return val_nil();
    double m = as_num(arr->as.arr.v[0]);
    for (int i = 1; i < arr->as.arr.len; i++) { double x = as_num(arr->as.arr.v[i]); if (x > m) m = x; }
    return val_num(m);
}
static Value *bi_median(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    int len = arr->as.arr.len;
    if (len == 0) return val_nil();
    Value **copy = xmalloc(len * sizeof(Value *));
    memcpy(copy, arr->as.arr.v, len * sizeof(Value *));
    qsort(copy, len, sizeof(Value *), cmp_num);
    double med;
    if (len % 2) med = as_num(copy[len / 2]);
    else med = (as_num(copy[len / 2 - 1]) + as_num(copy[len / 2])) / 2.0;
    free(copy);
    return val_num(med);
}
static Value *bi_mode(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    int len = arr->as.arr.len;
    if (len == 0) return val_nil();
    Value **copy = xmalloc(len * sizeof(Value *));
    memcpy(copy, arr->as.arr.v, len * sizeof(Value *));
    qsort(copy, len, sizeof(Value *), cmp_num);
    double best = as_num(copy[0]); int bestc = 0;
    for (int i = 0; i < len; ) {
        int j = i; while (j < len && as_num(copy[j]) == as_num(copy[i])) j++;
        if (j - i > bestc) { bestc = j - i; best = as_num(copy[i]); }
        i = j;
    }
    free(copy);
    return val_num(best);
}
static Value *bi_variance(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    int len = arr->as.arr.len;
    if (len == 0) return val_num(0);
    double s = 0;
    for (int i = 0; i < len; i++) s += as_num(arr->as.arr.v[i]);
    double mean = s / len, acc = 0;
    for (int i = 0; i < len; i++) { double d = as_num(arr->as.arr.v[i]) - mean; acc += d * d; }
    return val_num(acc / len);
}
static Value *bi_stddev(Interp *in, Value **a, int n) {
    Value *v = bi_variance(in, a, n);
    return val_num(sqrt(v->as.num));
}

/* ---- array utils ---- */
static Value *bi_range(Interp *in, Value **a, int n) {
    (void)in;
    double start = 0, end;
    if (n >= 2) { start = as_num(a[0]); end = as_num(a[1]); }
    else if (n >= 1) end = as_num(a[0]);
    else end = 0;
    Value *r = val_arr();
    for (double x = start; x < end; x += 1) arr_push(r, val_num(x));
    return r;
}
static Value *bi_unique(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    Value *r = val_arr();
    for (int i = 0; i < arr->as.arr.len; i++) {
        int seen = 0;
        for (int j = 0; j < r->as.arr.len; j++) if (value_equal(r->as.arr.v[j], arr->as.arr.v[i])) { seen = 1; break; }
        if (!seen) arr_push(r, arr->as.arr.v[i]);
    }
    return r;
}
static Value *bi_count(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 2 || a[0]->type != VAL_ARR) return val_num(0);
    int c = 0;
    for (int i = 0; i < a[0]->as.arr.len; i++) if (value_equal(a[0]->as.arr.v[i], a[1])) c++;
    return val_num(c);
}

/* ---- math ---- */
static Value *bi_abs(Interp *in, Value **a, int n) { (void)in; return val_num(n ? fabs(as_num(a[0])) : 0); }
static Value *bi_floor(Interp *in, Value **a, int n) { (void)in; return val_num(n ? floor(as_num(a[0])) : 0); }
static Value *bi_ceil(Interp *in, Value **a, int n) { (void)in; return val_num(n ? ceil(as_num(a[0])) : 0); }
static Value *bi_round(Interp *in, Value **a, int n) { (void)in; return val_num(n ? round(as_num(a[0])) : 0); }
static Value *bi_sqrt(Interp *in, Value **a, int n) { (void)in; return val_num(n ? sqrt(as_num(a[0])) : 0); }
static Value *bi_pow(Interp *in, Value **a, int n) { (void)in; return val_num(n >= 2 ? pow(as_num(a[0]), as_num(a[1])) : 0); }

/* ---- conversion / type ---- */
static Value *bi_str(Interp *in, Value **a, int n) { (void)in; return val_str(n ? value_to_string(a[0]) : xstrdup("")); }
static Value *bi_num(Interp *in, Value **a, int n) {
    (void)in;
    if (n == 0) return val_num(0);
    if (a[0]->type == VAL_NUM) return a[0];
    if (a[0]->type == VAL_BOOL) return val_num(a[0]->as.b);
    if (a[0]->type == VAL_STR) return val_num(atof(a[0]->as.str));
    return val_num(0);
}
static Value *bi_type(Interp *in, Value **a, int n) {
    (void)in;
    const char *t = "nil";
    if (n >= 1) {
        switch (a[0]->type) {
            case VAL_NUM: t = "number"; break;
            case VAL_BOOL: t = "bool"; break;
            case VAL_STR: t = "string"; break;
            case VAL_ARR: t = "array"; break;
            default: t = "nil"; break;
        }
    }
    return val_str(xstrdup(t));
}

/* ---- strings ---- */
static Value *bi_upper(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 1 || a[0]->type != VAL_STR) return val_str(xstrdup(""));
    char *s = xstrdup(a[0]->as.str);
    for (char *p = s; *p; p++) *p = (char)toupper((unsigned char)*p);
    return val_str(s);
}
static Value *bi_lower(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 1 || a[0]->type != VAL_STR) return val_str(xstrdup(""));
    char *s = xstrdup(a[0]->as.str);
    for (char *p = s; *p; p++) *p = (char)tolower((unsigned char)*p);
    return val_str(s);
}
static Value *bi_trim(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 1 || a[0]->type != VAL_STR) return val_str(xstrdup(""));
    char *s = a[0]->as.str;
    while (*s && isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) e--;
    return val_str(xstrndup(s, (size_t)(e - s)));
}
static Value *bi_split(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 2 || a[0]->type != VAL_STR || a[1]->type != VAL_STR) return val_arr();
    const char *s = a[0]->as.str;
    const char *sep = a[1]->as.str;
    size_t seplen = strlen(sep);
    Value *r = val_arr();
    if (seplen == 0) { arr_push(r, val_str(xstrdup(s))); return r; }
    const char *p = s;
    while (1) {
        const char *q = strstr(p, sep);
        if (!q) { arr_push(r, val_str(xstrdup(p))); break; }
        arr_push(r, val_str(xstrndup(p, (size_t)(q - p))));
        p = q + seplen;
    }
    return r;
}
static Value *bi_join(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 2 || a[0]->type != VAL_ARR || a[1]->type != VAL_STR) return val_str(xstrdup(""));
    Buf b; buf_init(&b);
    for (int i = 0; i < a[0]->as.arr.len; i++) {
        if (i) buf_puts(&b, a[1]->as.str);
        char *t = value_to_string(a[0]->as.arr.v[i]);
        buf_puts(&b, t);
    }
    return val_str(buf_take(&b));
}
static Value *bi_contains(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 2) return val_bool(0);
    if (a[0]->type == VAL_STR && a[1]->type == VAL_STR) return val_bool(strstr(a[0]->as.str, a[1]->as.str) != NULL);
    if (a[0]->type == VAL_ARR) {
        for (int i = 0; i < a[0]->as.arr.len; i++) if (value_equal(a[0]->as.arr.v[i], a[1])) return val_bool(1);
    }
    return val_bool(0);
}
static Value *bi_index_of(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 2 || a[0]->type != VAL_STR || a[1]->type != VAL_STR) return val_num(-1);
    const char *q = strstr(a[0]->as.str, a[1]->as.str);
    return val_num(q ? (double)(q - a[0]->as.str) : -1);
}
static Value *bi_slice(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 1) return val_str(xstrdup(""));
    if (a[0]->type == VAL_STR) {
        int len = (int)strlen(a[0]->as.str);
        int s = n >= 2 ? (int)as_num(a[1]) : 0;
        int e = n >= 3 ? (int)as_num(a[2]) : len;
        if (s < 0) s = 0;
        if (e > len) e = len;
        if (e < s) e = s;
        return val_str(xstrndup(a[0]->as.str + s, (size_t)(e - s)));
    }
    return val_str(xstrdup(""));
}
static Value *bi_replace(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 3 || a[0]->type != VAL_STR || a[1]->type != VAL_STR || a[2]->type != VAL_STR) return val_str(xstrdup(""));
    const char *s = a[0]->as.str, *from = a[1]->as.str, *to = a[2]->as.str;
    Buf b; buf_init(&b);
    size_t fl = strlen(from);
    if (fl == 0) { buf_puts(&b, s); return val_str(buf_take(&b)); }
    const char *p = s;
    while (*p) {
        const char *q = strstr(p, from);
        if (!q) { buf_puts(&b, p); break; }
        buf_puts(&b, xstrndup(p, (size_t)(q - p)));
        buf_puts(&b, to);
        p = q + fl;
    }
    return val_str(buf_take(&b));
}

/* ---- array editing / data analysis helpers ---- */
static Value *bi_get(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 2) return val_nil();
    Value *idx = a[1];
    if (a[0]->type == VAL_ARR) {
        int i = (int)as_num(idx);
        if (i < 0) i += a[0]->as.arr.len;
        if (i >= 0 && i < a[0]->as.arr.len) return a[0]->as.arr.v[i];
        return n >= 3 ? a[2] : val_nil();
    }
    if (a[0]->type == VAL_STR) {
        int i = (int)as_num(idx), len = (int)strlen(a[0]->as.str);
        if (i < 0) i += len;
        if (i >= 0 && i < len) { char s[2] = { a[0]->as.str[i], 0 }; return val_str(xstrdup(s)); }
        return n >= 3 ? a[2] : val_nil();
    }
    return n >= 3 ? a[2] : val_nil();
}
static Value *bi_set(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 3 || a[0]->type != VAL_ARR) return a[0];
    int i = (int)as_num(a[1]);
    if (i < 0) i += a[0]->as.arr.len;
    if (i >= 0 && i < a[0]->as.arr.len) a[0]->as.arr.v[i] = a[2];
    return a[0];
}
static Value *bi_insert(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 3 || a[0]->type != VAL_ARR) return a[0];
    Value *arr = a[0];
    int len = arr->as.arr.len;
    int i = (int)as_num(a[1]);
    if (i < 0) i = 0;
    if (i > len) i = len;
    arr_push(arr, val_nil());
    for (int j = len; j > i; j--) arr->as.arr.v[j] = arr->as.arr.v[j - 1];
    arr->as.arr.v[i] = a[2];
    return arr;
}
static Value *bi_remove(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 2 || a[0]->type != VAL_ARR) return a[0];
    Value *arr = a[0];
    int i = (int)as_num(a[1]);
    if (i < 0) i += arr->as.arr.len;
    if (i >= 0 && i < arr->as.arr.len) {
        for (int j = i; j + 1 < arr->as.arr.len; j++) arr->as.arr.v[j] = arr->as.arr.v[j + 1];
        arr->as.arr.len--;
    }
    return arr;
}
static Value *bi_to_numbers(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    Value *r = val_arr();
    for (int i = 0; i < arr->as.arr.len; i++) {
        Value *it = arr->as.arr.v[i];
        if (it->type == VAL_NUM) arr_push(r, it);
        else if (it->type == VAL_BOOL) arr_push(r, val_num(it->as.b));
        else if (it->type == VAL_STR) arr_push(r, val_num(atof(it->as.str)));
        else arr_push(r, val_num(0));
    }
    return r;
}
static Value *bi_range_stats(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    if (arr->as.arr.len == 0) return val_arr();
    double mn = as_num(arr->as.arr.v[0]), mx = mn;
    for (int i = 1; i < arr->as.arr.len; i++) {
        double x = as_num(arr->as.arr.v[i]);
        if (x < mn) mn = x;
        if (x > mx) mx = x;
    }
    Value *r = val_arr();
    arr_push(r, val_num(mn));
    arr_push(r, val_num(mx));
    arr_push(r, val_num(mx - mn));
    return r;
}
static Value *bi_percentile(Interp *in, Value **a, int n) {
    (void)in;
    Value *arr = num_arr_arg(a, n);
    int len = arr->as.arr.len;
    if (len == 0) return val_nil();
    double p = n >= 2 ? as_num(a[1]) : 50;
    if (p < 0) p = 0;
    if (p > 100) p = 100;
    Value **copy = xmalloc((size_t)len * sizeof(Value *));
    memcpy(copy, arr->as.arr.v, (size_t)len * sizeof(Value *));
    qsort(copy, (size_t)len, sizeof(Value *), cmp_num);
    double pos = (p / 100.0) * (len - 1);
    int lo = (int)floor(pos), hi = (int)ceil(pos);
    double res = as_num(copy[lo]) + (as_num(copy[hi]) - as_num(copy[lo])) * (pos - lo);
    free(copy);
    return val_num(res);
}

/* ---- file I/O ---- */
static char *read_whole_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "StorDerp: runtime error: cannot open file '%s'\n", path);
        exit(1);
    }
    Buf b; buf_init(&b);
    char chunk[8192];
    size_t got;
    while ((got = fread(chunk, 1, sizeof(chunk), f)) > 0)
        for (size_t i = 0; i < got; i++) buf_putc(&b, chunk[i]);
    fclose(f);
    if (out_len) *out_len = b.len;
    return buf_take(&b);
}
static Value *bi_read_file(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 1 || a[0]->type != VAL_STR) return val_str(xstrdup(""));
    size_t len;
    char *s = read_whole_file(a[0]->as.str, &len);
    return val_str(s);
}
static Value *bi_write_file(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 2 || a[0]->type != VAL_STR) return val_bool(0);
    char *text = value_to_string(a[1]);
    FILE *f = fopen(a[0]->as.str, "wb");
    if (!f) return val_bool(0);
    size_t len = strlen(text);
    size_t wrote = len ? fwrite(text, 1, len, f) : 0;
    fclose(f);
    return val_bool(wrote == len);
}
static Value *bi_read_lines(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 1 || a[0]->type != VAL_STR) return val_arr();
    size_t len;
    char *s = read_whole_file(a[0]->as.str, &len);
    Value *r = val_arr();
    size_t i = 0;
    while (i < len) {
        size_t start = i;
        while (i < len && s[i] != '\n') i++;
        size_t end = i;
        if (end > start && s[end - 1] == '\r') end--;
        arr_push(r, val_str(xstrndup(s + start, end - start)));
        if (i < len && s[i] == '\n') i++;
        if (i == len) break;
    }
    free(s);
    return r;
}
static Value *bi_parse_csv(Interp *in, Value **a, int n) {
    (void)in;
    if (n < 1 || a[0]->type != VAL_STR) return val_arr();
    const char *sep = (n >= 2 && a[1]->type == VAL_STR) ? a[1]->as.str : ",";
    size_t seplen = strlen(sep);
    if (seplen == 0) sep = ",", seplen = 1;
    const char *s = a[0]->as.str;
    Value *rows = val_arr();
    const char *p = s;
    while (*p) {
        const char *eol = strchr(p, '\n');
        const char *line_end = eol ? eol : p + strlen(p);
        if (line_end > p && line_end[-1] == '\r') line_end--;
        Value *row = val_arr();
        const char *q = p;
        while (1) {
            const char *hit = NULL;
            for (const char *t = q; t + seplen <= line_end; t++) {
                if (memcmp(t, sep, seplen) == 0) { hit = t; break; }
            }
            if (!hit) { arr_push(row, val_str(xstrndup(q, (size_t)(line_end - q)))); break; }
            arr_push(row, val_str(xstrndup(q, (size_t)(hit - q))));
            q = hit + seplen;
        }
        arr_push(rows, row);
        if (!eol) break;
        p = eol + 1;
    }
    return rows;
}

/* ---- misc ---- */
static Value *bi_input(Interp *in, Value **a, int n) {
    (void)in;
    if (n >= 1 && a[0]->type == VAL_STR) { printf("%s", a[0]->as.str); fflush(stdout); }
    char line[4096];
    if (!fgets(line, sizeof(line), stdin)) return val_str(xstrdup(""));
    size_t l = strlen(line);
    while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
    return val_str(xstrdup(line));
}
static Value *bi_exit(Interp *in, Value **a, int n) {
    (void)in;
    exit(n >= 1 ? (int)as_num(a[0]) : 0);
    return val_nil();
}
static Value *bi_clock(Interp *in, Value **a, int n) {
    (void)in; (void)a; (void)n;
    return val_num((double)clock() / CLOCKS_PER_SEC);
}

void interp_init(Interp *in) {
    memset(in, 0, sizeof(Interp));
    in->global = env_new(NULL);
    in->env = in->global;
}
void interp_add_builtin(Interp *in, const char *name, int nparams,
                        Value *(*fn)(Interp *, Value **, int)) {
    if (in->nbuiltins + 1 > in->bcap) {
        in->bcap = in->bcap ? in->bcap * 2 : 16;
        in->builtins = xrealloc(in->builtins, in->bcap * sizeof(Builtin));
    }
    in->builtins[in->nbuiltins].name = xstrdup(name);
    in->builtins[in->nbuiltins].nparams = nparams;
    in->builtins[in->nbuiltins].fn = fn;
    in->nbuiltins++;
}

void register_builtins(Interp *in) {
    interp_add_builtin(in, "export", -1, bi_export);
    interp_add_builtin(in, "print", -1, bi_export);
    interp_add_builtin(in, "len", 1, bi_len);
    interp_add_builtin(in, "push", 2, bi_push);
    interp_add_builtin(in, "pop", 1, bi_pop);
    interp_add_builtin(in, "sort", 1, bi_sort);
    interp_add_builtin(in, "rsort", 1, bi_rsort);
    interp_add_builtin(in, "reverse", 1, bi_reverse);
    interp_add_builtin(in, "sum", 1, bi_sum);
    interp_add_builtin(in, "avg", 1, bi_avg);
    interp_add_builtin(in, "mean", 1, bi_avg);
    interp_add_builtin(in, "min", 1, bi_min);
    interp_add_builtin(in, "max", 1, bi_max);
    interp_add_builtin(in, "median", 1, bi_median);
    interp_add_builtin(in, "mode", 1, bi_mode);
    interp_add_builtin(in, "variance", 1, bi_variance);
    interp_add_builtin(in, "stddev", 1, bi_stddev);
    interp_add_builtin(in, "range", -1, bi_range);
    interp_add_builtin(in, "unique", 1, bi_unique);
    interp_add_builtin(in, "count", 2, bi_count);
    interp_add_builtin(in, "abs", 1, bi_abs);
    interp_add_builtin(in, "floor", 1, bi_floor);
    interp_add_builtin(in, "ceil", 1, bi_ceil);
    interp_add_builtin(in, "round", 1, bi_round);
    interp_add_builtin(in, "sqrt", 1, bi_sqrt);
    interp_add_builtin(in, "pow", 2, bi_pow);
    interp_add_builtin(in, "str", 1, bi_str);
    interp_add_builtin(in, "num", 1, bi_num);
    interp_add_builtin(in, "type", 1, bi_type);
    interp_add_builtin(in, "upper", 1, bi_upper);
    interp_add_builtin(in, "lower", 1, bi_lower);
    interp_add_builtin(in, "trim", 1, bi_trim);
    interp_add_builtin(in, "split", 2, bi_split);
    interp_add_builtin(in, "join", 2, bi_join);
    interp_add_builtin(in, "contains", 2, bi_contains);
    interp_add_builtin(in, "index_of", 2, bi_index_of);
    interp_add_builtin(in, "slice", -1, bi_slice);
    interp_add_builtin(in, "replace", 3, bi_replace);
    interp_add_builtin(in, "get", -1, bi_get);
    interp_add_builtin(in, "set", 3, bi_set);
    interp_add_builtin(in, "insert", 3, bi_insert);
    interp_add_builtin(in, "remove", 2, bi_remove);
    interp_add_builtin(in, "to_numbers", 1, bi_to_numbers);
    interp_add_builtin(in, "range_stats", 1, bi_range_stats);
    interp_add_builtin(in, "percentile", 2, bi_percentile);
    interp_add_builtin(in, "read_file", 1, bi_read_file);
    interp_add_builtin(in, "write_file", 2, bi_write_file);
    interp_add_builtin(in, "read_lines", 1, bi_read_lines);
    interp_add_builtin(in, "parse_csv", -1, bi_parse_csv);
    interp_add_builtin(in, "input", -1, bi_input);
    interp_add_builtin(in, "exit", -1, bi_exit);
    interp_add_builtin(in, "clock", 0, bi_clock);
}
