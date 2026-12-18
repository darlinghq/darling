/*
 * bybylang.c - BybyLang to C compiler (the C backend, spike).
 *
 * Lowers a .bybylang source directly to C, so building the Darling tree needs
 * no Nim: this program is built with the ordinary C toolchain, like the other
 * generators under tools/.
 *
 * Usage: bybylang [-o out.c] input.bybylang
 *
 * Covered (the construct set the tree's three sources use): FFI declarations
 * with Nim pragmas (importc/exportc/header/cdecl), object types and proc
 * types, {.emit:...} (a Nim runtime initializer is dropped), var/let,
 * if/elif/else, while, for a..<b, return/discard, assignments, and the
 * expression set (addr, cast[], sizeof, ord, $, &, set membership, mod/div,
 * and/or/not, field and index access).
 *
 * Strings are fixed buffers of BB_STR_MAX bytes; string expressions are
 * materialised into statement-local temps, so the generated code performs no
 * allocation of its own. Inputs longer than BB_STR_MAX-1 are truncated, which
 * the generated header comment records.
 */
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BB_STR_MAX 2048

/* ------------------------------ diagnostics ------------------------------ */
static const char *g_file = "<input>";
static int g_line = 0;
static int g_prescan = 0;

#if defined(__GNUC__)
__attribute__((noreturn))
#endif
static void die(const char *fmt, ...) {
    va_list ap;
    fprintf(stderr, "%s:%d: error: ", g_file, g_line);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(2);
}

/* ------------------------------ source lines ------------------------------ */
typedef struct { char *s; int indent; int no; } Ln;
static Ln *g_L = NULL;
static int g_nl = 0, g_cap = 0, g_ci = 0;
static const char *g_p = "";

static void pushln(char *s, int indent, int no) {
    if (g_nl == g_cap) { g_cap = g_cap ? g_cap * 2 : 64; g_L = realloc(g_L, (size_t)g_cap * sizeof *g_L); }
    g_L[g_nl].s = s; g_L[g_nl].indent = indent; g_L[g_nl].no = no; g_nl++;
}

static void load(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "bybylang: cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (n > 0 && fread(buf, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "bybylang: short read\n"); exit(2); }
    buf[n] = 0;
    fclose(f);
    g_file = path;

    int no = 0;
    char *s = buf;
    while (*s) {
        char *e = strchr(s, '\n');
        int orig = e ? (int)(e - s) : (int)strlen(s);
        char *ln = malloc((size_t)orig + 1);
        memcpy(ln, s, (size_t)orig);
        ln[orig] = 0;
        int len = orig;
        if (len && ln[len - 1] == '\r') len--;
        ln[len] = 0;
        no++;
        int i = 0;
        while (i < len && (ln[i] == ' ' || ln[i] == '\t')) i++;
        int inq = 0; char q = 0;
        for (int j = i; j < len; j++) {
            char c = ln[j];
            if (inq) { if (c == '\\') { j++; continue; } if (c == q) inq = 0; continue; }
            if (c == '"' || c == '\'') { inq = 1; q = c; continue; }
            if (c == '#') { len = j; break; }
        }
        while (len > 0 && isspace((unsigned char)ln[len - 1])) len--;
        ln[len] = 0;
        if (len <= i) pushln(NULL, -1, no);
        else pushln(ln + i, i, no);
        if (!e) break;
        s = e + 1;
    }
}

static int next_idx(void) {
    int i = g_ci;
    while (i < g_nl && g_L[i].indent < 0) i++;
    return i;
}

/* ------------------------------ string builder ------------------------------ */
typedef struct { char *p; size_t n, cap; } SB;
static void sb_init(SB *b) { b->cap = 1024; b->n = 0; b->p = malloc(b->cap); b->p[0] = 0; }
static void sb_reserve(SB *b, size_t extra) {
    if (b->n + extra + 1 > b->cap) { while (b->n + extra + 1 > b->cap) b->cap *= 2; b->p = realloc(b->p, b->cap); }
}
static void sb_putn(SB *b, const char *s, size_t l) { sb_reserve(b, l); memcpy(b->p + b->n, s, l); b->n += l; b->p[b->n] = 0; }
static void sb_puts(SB *b, const char *s) { sb_putn(b, s, strlen(s)); }
static void sb_putc(SB *b, char c) { sb_putn(b, &c, 1); }
static void sb_fmt(SB *b, const char *fmt, ...) {
    char t[8192]; va_list ap; va_start(ap, fmt); vsnprintf(t, sizeof t, fmt, ap); va_end(ap); sb_puts(b, t);
}
static void sb_reset(SB *b) { b->n = 0; b->p[0] = 0; }

/* ------------------------------ types ------------------------------ */
enum { F_INT = 1, F_FLT = 2, F_PTR = 4, F_STR = 8, F_BOOL = 16, F_VOID = 32, F_ARR = 64 };
typedef struct { char c[128]; unsigned f; int arr; } Ty;

static Ty ty(const char *c, unsigned f) {
    Ty t; memset(&t, 0, sizeof t); snprintf(t.c, sizeof t.c, "%s", c); t.f = f; return t;
}

static const struct { const char *n, *c; unsigned f; } g_bi[] = {
    { "void", "void", F_VOID }, { "bool", "bool", F_BOOL }, { "char", "char", F_INT },
    { "int", "int", F_INT }, { "long", "long", F_INT },
    { "float", "double", F_FLT }, { "double", "double", F_FLT },
    { "cint", "int", F_INT }, { "clong", "long", F_INT }, { "csize_t", "size_t", F_INT },
    { "cstring", "char *", F_PTR | F_STR }, { "string", "char", F_STR | F_ARR },
    { "pointer", "void *", F_PTR }, { "uint", "uintptr_t", F_INT },
    { "uint8", "uint8_t", F_INT }, { "uint16", "uint16_t", F_INT },
    { "uint32", "uint32_t", F_INT }, { "uint64", "uint64_t", F_INT },
    { "int8", "int8_t", F_INT }, { "int16", "int16_t", F_INT },
    { "int32", "int32_t", F_INT }, { "int64", "int64_t", F_INT },
    { "size_t", "size_t", F_INT }, { "uintptr_t", "uintptr_t", F_INT },
};
#define NBI ((int)(sizeof g_bi / sizeof g_bi[0]))

typedef struct { char n[64]; int is_obj; int is_proc; Ty t; Ty pret; } DT;
static DT g_dt[64]; static int g_ndt = 0;

static DT *find_dt(const char *n) { for (int i = 0; i < g_ndt; i++) if (!strcmp(g_dt[i].n, n)) return &g_dt[i]; return NULL; }
static void add_obj_type(const char *n) {
    DT *d;
    if (g_ndt >= 64) die("too many types");
    if (find_dt(n)) return;
    d = &g_dt[g_ndt++];
    memset(d, 0, sizeof *d); snprintf(d->n, sizeof d->n, "%s", n);
    d->is_obj = 1;
    snprintf(d->t.c, sizeof d->t.c, "struct %s", n);
}
static void add_proc_type(const char *n, Ty pret) {
    DT *d;
    if (g_ndt >= 64) die("too many types");
    if (find_dt(n)) return;
    d = &g_dt[g_ndt++];
    memset(d, 0, sizeof *d); snprintf(d->n, sizeof d->n, "%s", n);
    d->is_proc = 1; d->t = ty(n, 0); d->pret = pret;
}
static Ty lookup_type(const char *n) {
    for (int i = 0; i < NBI; i++) if (!strcmp(g_bi[i].n, n)) { Ty t = ty(g_bi[i].c, g_bi[i].f); if (t.f & F_ARR) t.arr = -1; return t; }
    { DT *d = find_dt(n); if (d) return d->t; }
    if (g_prescan) return ty(n, 0);
    die("unknown type '%s'", n);
}
static int is_type_name(const char *n) {
    for (int i = 0; i < NBI; i++) if (!strcmp(g_bi[i].n, n)) return 1;
    return find_dt(n) != NULL;
}

typedef struct { char st[64], fn[64]; Ty t; } Fld;
static Fld g_fld[160]; static int g_nfld = 0;
static void add_field(const char *st, const char *fn, Ty t) {
    Fld *f;
    if (g_nfld >= 160) die("too many fields");
    for (int i = 0; i < g_nfld; i++) if (!strcmp(g_fld[i].st, st) && !strcmp(g_fld[i].fn, fn)) return;
    f = &g_fld[g_nfld++];
    snprintf(f->st, sizeof f->st, "%s", st); snprintf(f->fn, sizeof f->fn, "%s", fn); f->t = t;
}
static Ty *find_field(const char *st, const char *fn) {
    for (int i = 0; i < g_nfld; i++) if (!strcmp(g_fld[i].st, st) && !strcmp(g_fld[i].fn, fn)) return &g_fld[i].t;
    return NULL;
}

/* ------------------------------ symbols ------------------------------ */
typedef struct { char n[64]; Ty t; } Sym;
static Sym g_sym[256]; static int g_nsym = 0;
static void reset_syms(void) { g_nsym = 0; }
static Sym *find_sym(const char *n) { for (int i = 0; i < g_nsym; i++) if (!strcmp(g_sym[i].n, n)) return &g_sym[i]; return NULL; }
static void add_sym(const char *n, Ty t) {
    Sym *s = find_sym(n);
    if (s) { s->t = t; return; }
    if (g_nsym >= 256) die("too many symbols");
    snprintf(g_sym[g_nsym].n, sizeof g_sym[0].n, "%s", n); g_sym[g_nsym].t = t; g_nsym++;
}

/* ------------------------------ functions ------------------------------ */
#define MAXP 16
typedef struct {
    char name[64], cname[96], header[160];
    Ty ret;
    int np; char pn[MAXP][64]; Ty pt[MAXP];
    int importc, exportc, cdecl_, dynlib;
    int is_static;
} Fn;
static Fn g_fn[128]; static int g_nfn = 0;
static Fn *find_fn(const char *n) { for (int i = 0; i < g_nfn; i++) if (!strcmp(g_fn[i].name, n)) return &g_fn[i]; return NULL; }

static char g_hdr[48][192]; static int g_nhdr = 0;
static void add_hdr(const char *h) {
    for (int i = 0; i < g_nhdr; i++) if (!strcmp(g_hdr[i], h)) return;
    if (g_nhdr >= 48) die("too many header pragmas");
    snprintf(g_hdr[g_nhdr], sizeof g_hdr[0], "%s", h); g_nhdr++;
}

static void params_text(const Fn *f, int named, char *out, size_t n) {
    out[0] = 0;
    if (f->np == 0) { snprintf(out, n, "void"); return; }
    for (int i = 0; i < f->np; i++) {
        char one[320];
        if (named && f->pn[i][0]) snprintf(one, sizeof one, "%s %s", f->pt[i].c, f->pn[i]);
        else snprintf(one, sizeof one, "%s", f->pt[i].c);
        if (i) strncat(out, ", ", n - strlen(out) - 1);
        strncat(out, one, n - strlen(out) - 1);
    }
}

/* ------------------------------ output buffers ------------------------------ */
static SB g_head, g_proto, g_defs, g_body;
static int g_tmp = 0;

static void flush_body(int indent) {
    const char *p = g_body.p;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t n = nl ? (size_t)(nl - p) : strlen(p);
        for (int i = 0; i < indent; i++) sb_putc(&g_defs, ' ');
        sb_putn(&g_defs, p, n);
        sb_putc(&g_defs, '\n');
        if (!nl) break;
        p = nl + 1;
    }
    sb_reset(&g_body);
}
static void emit_line(const char *fmt, ...) {
    char t[8192]; va_list ap; va_start(ap, fmt); vsnprintf(t, sizeof t, fmt, ap); va_end(ap);
    sb_puts(&g_body, t); sb_putc(&g_body, '\n');
}
static int newtmp(void) { return g_tmp++; }

/* ------------------------------ cursor helpers ------------------------------ */
static void ws(void) { while (*g_p && isspace((unsigned char)*g_p)) g_p++; }
static int op(const char *o) { ws(); size_t l = strlen(o); if (strncmp(g_p, o, l) == 0) { g_p += l; return 1; } return 0; }
static int op2(const char *o) {
    ws(); size_t l = strlen(o);
    if (strncmp(g_p, o, l) == 0) { if ((o[0] == '+' || o[0] == '-') && g_p[l] == '=') return 0; g_p += l; return 1; }
    return 0;
}
static int kw(const char *w) {
    ws(); size_t l = strlen(w);
    if (strncmp(g_p, w, l) == 0 && !isalnum((unsigned char)g_p[l]) && g_p[l] != '_') { g_p += l; return 1; }
    return 0;
}
static void need(char c) { ws(); if (*g_p != c) die("expected '%c', found '%s'", c, *g_p ? g_p : "end of line"); g_p++; }
static void needcolon(void) { ws(); if (*g_p != ':') die("expected ':'"); g_p++; ws(); if (*g_p) die("trailing text after ':': %s", g_p); }
static void endcheck(void) { ws(); if (*g_p) die("trailing text: %s", g_p); }
static void ident(char *out, size_t n) {
    ws();
    if (!(isalpha((unsigned char)*g_p) || *g_p == '_')) die("expected identifier, found '%s'", *g_p ? g_p : "end of line");
    size_t i = 0;
    while (isalnum((unsigned char)*g_p) || *g_p == '_') { if (i + 1 < n) out[i++] = *g_p; g_p++; }
    out[i] = 0;
}

/* ------------------------------ type expressions ------------------------------ */
static Ty ptype(void) {
    ws();
    if (kw("ptr")) {
        Ty b = ptype(); Ty t = b; size_t l;
        t.f = F_PTR; t.arr = 0;
        l = strlen(t.c);
        if (l + 3 >= sizeof t.c) die("type too long");
        if (l && t.c[l - 1] == '*') { t.c[l] = '*'; t.c[l + 1] = 0; }
        else { t.c[l] = ' '; t.c[l + 1] = '*'; t.c[l + 2] = 0; }
        return t;
    }
    if (kw("array")) {
        int n = 0;
        Ty b;
        need('['); ws();
        if (!isdigit((unsigned char)*g_p)) die("expected an array size");
        while (isdigit((unsigned char)*g_p)) { n = n * 10 + (*g_p - '0'); g_p++; }
        need(','); b = ptype(); need(']');
        b.f |= F_ARR; b.arr = n; return b;
    }
    if (kw("UncheckedArray")) { need('['); { Ty b = ptype(); need(']'); return b; } }
    { char n[64]; ident(n, sizeof n); return lookup_type(n); }
}

static void pparams(Fn *fn) {
    need('('); ws();
    if (*g_p == ')') { g_p++; return; }
    for (;;) {
        char n[64] = "";
        Ty t;
        ws();
        if (isalpha((unsigned char)*g_p) || *g_p == '_') ident(n, sizeof n);
        need(':');
        t = ptype();
        if (fn->np < MAXP) { snprintf(fn->pn[fn->np], sizeof fn->pn[0], "%s", n); fn->pt[fn->np] = t; fn->np++; }
        ws();
        if (*g_p == ',' || *g_p == ';') { g_p++; continue; }
        if (*g_p == ')') { g_p++; break; }
        die("bad parameter list at '%s'", g_p);
    }
}

static void pragma_quoted(const char *item, const char *key, char *out, size_t n) {
    const char *p = item + strlen(key);
    size_t i = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (*p != ':') { out[0] = 0; return; }
    p++;
    while (*p == ' ' || *p == '\t') p++;
    if (*p != '"') { out[0] = 0; return; }
    p++;
    while (*p && *p != '"') { if (i + 1 < n) out[i++] = *p; p++; }
    out[i] = 0;
}

static void ppragmas(Fn *fn) {
    const char *end;
    char buf[600];
    size_t l;
    char *s;
    ws();
    if (strncmp(g_p, "{.", 2) != 0) return;
    end = strstr(g_p, ".}");
    if (!end) die("unterminated pragma list");
    l = (size_t)(end - g_p - 2);
    if (l >= sizeof buf) die("pragma list too long");
    memcpy(buf, g_p + 2, l); buf[l] = 0;
    g_p = end + 2;

    s = buf;
    while (*s) {
        char *st, *a, item[300];
        size_t il, al;
        int inq = 0; char q = 0;
        while (*s == ' ' || *s == '\t' || *s == '\n') s++;
        if (!*s) break;
        st = s;
        while (*s) {
            if (inq) { if (*s == '\\') { s += 2; continue; } if (*s == q) inq = 0; s++; continue; }
            if (*s == '"' || *s == '\'') { inq = 1; q = *s; s++; continue; }
            if (*s == ',') break;
            s++;
        }
        il = (size_t)(s - st);
        if (il >= sizeof item) die("pragma too long");
        memcpy(item, st, il); item[il] = 0;
        if (*s == ',') s++;
        a = item;
        while (*a == ' ' || *a == '\t') a++;
        al = strlen(a);
        while (al && (a[al - 1] == ' ' || a[al - 1] == '\t' || a[al - 1] == '\n')) a[--al] = 0;

        if (!strcmp(a, "cdecl")) fn->cdecl_ = 1;
        else if (!strcmp(a, "dynlib")) fn->dynlib = 1;
        else if (!strcmp(a, "importc")) fn->importc = 1;
        else if (!strcmp(a, "exportc")) fn->exportc = 1;
        else if (!strncmp(a, "importc:", 8)) { fn->importc = 1; pragma_quoted(a, "importc", fn->cname, sizeof fn->cname); }
        else if (!strncmp(a, "exportc:", 8)) { fn->exportc = 1; pragma_quoted(a, "exportc", fn->cname, sizeof fn->cname); }
        else if (!strncmp(a, "header:", 7)) pragma_quoted(a, "header", fn->header, sizeof fn->header);
        else if (!*a) ;
        else die("unknown pragma '%s'", a);
    }
}

/* ------------------------------ expressions ------------------------------ */
typedef struct { char t[4096]; Ty ty; } Ex;
static Ex ex_str(const char *text, Ty t) { Ex e; snprintf(e.t, sizeof e.t, "%s", text); e.ty = t; return e; }

static Ex e_or(void), e_and(void), e_cmp(void), e_add(void), e_mul(void), e_un(void), e_post(void), e_prim(void);

static Ex mkcmp(Ex a, const char *o, Ex b) {
    int eq = !strcmp(o, "==") || !strcmp(o, "!=");
    char buf[8192];
    if (eq && strcmp(a.t, "NULL") && strcmp(b.t, "NULL") && ((a.ty.f & F_STR) || (b.ty.f & F_STR))) {
        snprintf(buf, sizeof buf, !strcmp(o, "==") ? "bb_streq(%s, %s)" : "!bb_streq(%s, %s)", a.t, b.t);
        return ex_str(buf, ty("bool", F_BOOL));
    }
    snprintf(buf, sizeof buf, "(%s %s %s)", a.t, o, b.t);
    return ex_str(buf, ty("bool", F_BOOL));
}

/* x in {a, b, ...} / x notin {a, b, ...}: an equality chain, which works for
   integer and character sets alike. The operands are pure in the sources, so a
   repeated test costs nothing. */
static Ex mkin(Ex a, int negated) {
    char set[400], chain[4600], final[4700];
    const char *st, *en;
    size_t l, k = 0;
    char *p;
    int first = 1;
    ws();
    if (*g_p != '{') die("expected a set literal after 'in'");
    st = g_p + 1;
    en = strchr(st, '}');
    if (!en) die("unterminated set literal");
    l = (size_t)(en - st);
    if (l >= sizeof set) die("set literal too long");
    memcpy(set, st, l); set[l] = 0;
    g_p = en + 1;

    chain[0] = 0;
    p = set;
    while (*p) {
        char elem[128];
        size_t el;
        char *comma;
        int w;
        while (*p == ' ' || *p == '\t') p++;
        comma = strchr(p, ',');
        el = comma ? (size_t)(comma - p) : strlen(p);
        if (el >= sizeof elem) die("set element too long");
        memcpy(elem, p, el); elem[el] = 0;
        while (el && (elem[el - 1] == ' ' || elem[el - 1] == '\t')) elem[--el] = 0;
        if (elem[0]) {
            w = snprintf(chain + k, sizeof chain - k, "%s((%s) == (%s))", first ? "" : " || ", a.t, elem);
            if (w > 0) k += (size_t)w;
            if (k >= sizeof chain) k = sizeof chain - 1;
            first = 0;
        }
        if (!comma) break;
        p = comma + 1;
    }
    if (first) die("empty set literal");
    if (negated) snprintf(final, sizeof final, "!(%s)", chain);
    else snprintf(final, sizeof final, "(%s)", chain);
    return ex_str(final, ty("bool", F_BOOL));
}

static Ex mkconcat(Ex a, Ex b) {
    int n;
    char name[32], buf[4600];
    if (!(a.ty.f & F_STR) || !(b.ty.f & F_STR))
        die("'&' needs string operands, got '%s' and '%s'", a.ty.c, b.ty.c);
    n = newtmp();
    snprintf(name, sizeof name, "_bb_t%d", n);
    emit_line("char %s[BB_STR_MAX];", name);
    emit_line("bb_concat(%s, sizeof %s, %s, %s);", name, name, a.t, b.t);
    snprintf(buf, sizeof buf, "%s", name);
    return ex_str(buf, ty("char", F_STR | F_ARR));
}

static Ex mkdollar(Ex a) {
    int n;
    char name[32], buf[4600];
    if (a.ty.f & F_ARR) return a;
    if (a.ty.f & F_FLT || a.ty.f & F_BOOL) {
        n = newtmp();
        snprintf(name, sizeof name, "_bb_t%d", n);
        emit_line("char %s[BB_STR_MAX];", name);
        if (a.ty.f & F_FLT) emit_line("bb_ftoa(%s, sizeof %s, %s);", name, name, a.t);
        else emit_line("bb_boolstr(%s, sizeof %s, %s);", name, name, a.t);
        snprintf(buf, sizeof buf, "%s", name);
        return ex_str(buf, ty("char", F_STR | F_ARR));
    }
    if ((a.ty.f & F_STR) && (a.ty.f & F_PTR)) {
        snprintf(buf, sizeof buf, "bb_nz(%s)", a.t);
        return ex_str(buf, ty("char *", F_PTR | F_STR));
    }
    if (a.ty.f & F_INT) {
        n = newtmp();
        snprintf(name, sizeof name, "_bb_t%d", n);
        emit_line("char %s[BB_STR_MAX];", name);
        emit_line("bb_itoa(%s, sizeof %s, (long long)(%s));", name, name, a.t);
        snprintf(buf, sizeof buf, "%s", name);
        return ex_str(buf, ty("char", F_STR | F_ARR));
    }
    die("cannot convert '%s' to a string", a.ty.c);
}

/* the C type of an integer result: keep the wider operand's type instead of
   always saying 'int', which would truncate pointer-width arithmetic */
static const char *int_join(const char *x, const char *y) {
    if (!strcmp(x, "int")) return y;
    if (!strcmp(y, "int")) return x;
    return x;
}

static Ex e_or(void) {
    Ex a = e_and();
    while (kw("or")) {
        Ex b = e_and();
        char buf[8192];
        snprintf(buf, sizeof buf, "(%s || %s)", a.t, b.t);
        a = ex_str(buf, ty("bool", F_BOOL));
    }
    return a;
}

static Ex e_and(void) {
    Ex a = e_cmp();
    while (kw("and")) {
        Ex b = e_cmp();
        char buf[8192];
        snprintf(buf, sizeof buf, "(%s && %s)", a.t, b.t);
        a = ex_str(buf, ty("bool", F_BOOL));
    }
    return a;
}

static Ex e_cmp(void) {
    Ex a = e_add();
    for (;;) {
        const char *o = NULL;
        ws();
        if (op("==")) o = "==";
        else if (op("!=")) o = "!=";
        else if (op("<=")) o = "<=";
        else if (op(">=")) o = ">=";
        else if (op2("<")) o = "<";
        else if (op2(">")) o = ">";
        else if (kw("notin")) { a = mkin(a, 1); continue; }
        else if (kw("in")) { a = mkin(a, 0); continue; }
        else break;
        { Ex b = e_add(); a = mkcmp(a, o, b); }
    }
    return a;
}

static Ex e_add(void) {
    Ex a = e_mul();
    for (;;) {
        ws();
        if (op2("+")) {
            Ex b = e_mul(); char buf[8192];
            int fl = (a.ty.f & F_FLT) || (b.ty.f & F_FLT);
            snprintf(buf, sizeof buf, "(%s + %s)", a.t, b.t);
            a = ex_str(buf, fl ? ty("double", F_FLT) : ty(int_join(a.ty.c, b.ty.c), F_INT));
        } else if (op2("-")) {
            Ex b = e_mul(); char buf[8192];
            int fl = (a.ty.f & F_FLT) || (b.ty.f & F_FLT);
            snprintf(buf, sizeof buf, "(%s - %s)", a.t, b.t);
            a = ex_str(buf, fl ? ty("double", F_FLT) : ty(int_join(a.ty.c, b.ty.c), F_INT));
        } else if (op("&")) {
            Ex b = e_mul();
            a = mkconcat(a, b);
        } else break;
    }
    return a;
}

static Ex e_mul(void) {
    Ex a = e_un();
    for (;;) {
        const char *o = NULL;
        ws();
        if (op("*")) o = "*";
        else if (op("/")) o = "/";
        else if (op("%")) o = "%";
        else if (kw("div")) o = "/";
        else if (kw("mod")) o = "%";
        else break;
        { Ex b = e_un(); char buf[8192];
          int fl = (a.ty.f & F_FLT) || (b.ty.f & F_FLT);
          snprintf(buf, sizeof buf, "(%s %s %s)", a.t, o, b.t);
          a = ex_str(buf, fl ? ty("double", F_FLT) : ty(int_join(a.ty.c, b.ty.c), F_INT)); }
    }
    return a;
}

static Ex e_un(void) {
    ws();
    if (op2("-")) { Ex a = e_un(); char buf[8192]; snprintf(buf, sizeof buf, "(-%s)", a.t); return ex_str(buf, a.ty); }
    if (op("+")) return e_un();
    if (kw("not")) { Ex a = e_un(); char buf[8192]; snprintf(buf, sizeof buf, "(!%s)", a.t); return ex_str(buf, ty("bool", F_BOOL)); }
    if (kw("addr")) { Ex a = e_un(); char buf[8192]; snprintf(buf, sizeof buf, "&(%s)", a.t); return ex_str(buf, ty("void *", F_PTR)); }
    return e_post();
}

static Ex e_post(void) {
    Ex a = e_prim();
    for (;;) {
        ws();
        if (*g_p == '[') {
            Ex i; Ty e; char buf[8192];
            g_p++;
            i = e_or();
            need(']');
            if (a.ty.f & F_ARR) {
                e = a.ty; e.f &= ~(F_ARR | F_STR); e.arr = 0;
                if (!(e.f & (F_INT | F_FLT))) e.f |= F_INT;
            } else if (a.ty.f & F_PTR) {
                char tmp[128]; size_t l;
                snprintf(tmp, sizeof tmp, "%s", a.ty.c);
                l = strlen(tmp);
                while (l && tmp[l - 1] == ' ') tmp[--l] = 0;
                if (l && tmp[l - 1] == '*') { tmp[--l] = 0; while (l && tmp[l - 1] == ' ') tmp[--l] = 0; }
                e = ty(tmp, F_INT);
            } else die("cannot index a value of type '%s'", a.ty.c);
            snprintf(buf, sizeof buf, "%s[%s]", a.t, i.t);
            a = ex_str(buf, e);
            continue;
        }
        if (*g_p == '.' && g_p[1] != '.') {
            char n[64], sname[64], buf[8192];
            Ty *ft;
            size_t l;
            int is_ptr;
            g_p++;
            ident(n, sizeof n);
            if (!strcmp(n, "toLowerAscii")) {
                if (!(a.ty.f & F_INT)) die("toLowerAscii needs a character");
                snprintf(buf, sizeof buf, "tolower((unsigned char)(%s))", a.t);
                a = ex_str(buf, ty("int", F_INT));
                continue;
            }
            if (!strcmp(n, "cstring")) {
                if (!(a.ty.f & F_ARR)) die(".cstring needs a string value");
                a = ex_str(a.t, ty("char *", F_PTR | F_STR));
                continue;
            }
            if (!strcmp(n, "len")) {
                /* a fixed array's length is its size in elements (all char-sized here);
                   a string buffer and a cstring carry their running length. */
                if ((a.ty.f & F_ARR) && a.ty.arr > 0) {
                    snprintf(buf, sizeof buf, "sizeof(%s)", a.t);
                    a = ex_str(buf, ty("size_t", F_INT));
                    continue;
                }
                if ((a.ty.f & F_ARR) || (a.ty.f & F_PTR)) {
                    snprintf(buf, sizeof buf, "strlen(%s)", a.t);
                    a = ex_str(buf, ty("size_t", F_INT));
                    continue;
                }
                die(".len needs an array or a string, got '%s'", a.ty.c);
            }
            if (strncmp(a.ty.c, "struct ", 7) != 0) die("'%s' is not a struct", a.ty.c);
            snprintf(sname, sizeof sname, "%s", a.ty.c + 7);
            l = strlen(sname);
            while (l && sname[l - 1] == ' ') sname[--l] = 0;
            if (l && sname[l - 1] == '*') { sname[--l] = 0; while (l && sname[l - 1] == ' ') sname[--l] = 0; }
            ft = find_field(sname, n);
            if (!ft) die("unknown field %s.%s", sname, n);
            is_ptr = (a.ty.f & F_PTR) != 0;
            snprintf(buf, sizeof buf, "%s%s%s", a.t, is_ptr ? "->" : ".", n);
            a = ex_str(buf, *ft);
            continue;
        }
        break;
    }
    return a;
}

static void call_text(char *out, size_t n, const char *name, Ex *args, int na) {
    size_t k = 0;
    int w = snprintf(out + k, n - k, "%s(", name);
    if (w > 0) k += (size_t)w;
    if (k >= n) k = n - 1;
    for (int i = 0; i < na; i++) {
        w = snprintf(out + k, n - k, "%s%s", i ? ", " : "", args[i].t);
        if (w > 0) k += (size_t)w;
        if (k >= n) k = n - 1;
    }
    snprintf(out + k, n - k, ")");
}

static Ex e_prim(void) {
    char c;
    ws();
    c = *g_p;
    if (!c) die("unexpected end of expression");
    if (isdigit((unsigned char)c)) {
        char b[64]; size_t i = 0;
        while (isdigit((unsigned char)*g_p)) { if (i < 63) b[i++] = *g_p; g_p++; }
        if (*g_p == '.' && isdigit((unsigned char)g_p[1])) {
            b[i++] = *g_p; g_p++;
            while (isdigit((unsigned char)*g_p)) { if (i < 63) b[i++] = *g_p; g_p++; }
        }
        b[i] = 0;
        return ex_str(b, strchr(b, '.') ? ty("double", F_FLT) : ty("int", F_INT));
    }
    if (c == '"') {
        char b[4096]; size_t i = 0;
        g_p++;
        b[i++] = '"';
        while (*g_p && *g_p != '"') {
            if (*g_p == '\\') { if (i + 2 >= sizeof b) die("string too long"); b[i++] = *g_p++; if (*g_p) b[i++] = *g_p++; }
            else { if (i + 1 >= sizeof b) die("string too long"); b[i++] = *g_p++; }
        }
        if (*g_p != '"') die("unterminated string literal");
        b[i++] = '"'; b[i] = 0; g_p++;
        return ex_str(b, ty("char *", F_PTR | F_STR));
    }
    if (c == '\'') {
        char b[16]; size_t i = 0;
        g_p++;
        b[i++] = '\'';
        while (*g_p && *g_p != '\'') {
            if (*g_p == '\\') { b[i++] = *g_p++; if (*g_p) b[i++] = *g_p++; }
            else b[i++] = *g_p++;
            if (i > 12) die("character literal too long");
        }
        if (*g_p != '\'') die("unterminated character literal");
        b[i++] = '\''; b[i] = 0; g_p++;
        return ex_str(b, ty("int", F_INT));
    }
    if (c == '(') { Ex a; g_p++; a = e_or(); need(')'); return a; }
    if (c == '$') { Ex a; g_p++; a = e_un(); return mkdollar(a); }
    if (isalpha((unsigned char)c) || c == '_') {
        char n[64];
        ident(n, sizeof n);
        if (!strcmp(n, "true") || !strcmp(n, "false")) return ex_str(n, ty("bool", F_BOOL));
        if (!strcmp(n, "nil")) return ex_str("NULL", ty("void *", F_PTR));
        ws();
        if (!strcmp(n, "cast") && *g_p == '[') {
            Ty t; Ex a; char buf[8192];
            g_p++; t = ptype(); need(']'); need('('); a = e_or(); need(')');
            snprintf(buf, sizeof buf, "((%s)(%s))", t.c, a.t);
            return ex_str(buf, t);
        }
        if (!strcmp(n, "sizeof") && *g_p == '(') {
            char buf[512], first[64];
            const char *save;
            size_t k = 0;
            g_p++; ws();
            save = g_p;
            if (isalpha((unsigned char)*g_p) || *g_p == '_')
                while (isalnum((unsigned char)*g_p) || *g_p == '_') { if (k + 1 < sizeof first) first[k++] = *g_p; g_p++; }
            first[k] = 0;
            g_p = save;
            if (first[0] && is_type_name(first)) {
                Ty t = ptype(); need(')');
                snprintf(buf, sizeof buf, "sizeof(%s)", t.c);
                return ex_str(buf, ty("size_t", F_INT));
            }
            { Ex a = e_or(); need(')');
              snprintf(buf, sizeof buf, "sizeof(%s)", a.t);
              return ex_str(buf, ty("size_t", F_INT)); }
        }
        if (*g_p == '(') {
            Ex args[8]; int na = 0;
            char buf[8192];
            g_p++;
            ws();
            if (*g_p == ')') g_p++;
            else for (;;) {
                if (na >= 8) die("too many arguments");
                args[na++] = e_or(); ws();
                if (*g_p == ',') { g_p++; continue; }
                need(')'); break;
            }
            if (is_type_name(n)) {
                Ty t;
                if (na != 1) die("conversion '%s' takes one argument", n);
                t = lookup_type(n);
                snprintf(buf, sizeof buf, "((%s)(%s))", t.c, args[0].t);
                return ex_str(buf, t);
            }
            if (!strcmp(n, "ord")) {
                if (na != 1) die("ord takes one argument");
                snprintf(buf, sizeof buf, "(int)(%s)", args[0].t);
                return ex_str(buf, ty("int", F_INT));
            }
            if (!strcmp(n, "min") || !strcmp(n, "max")) {
                if (na != 2) die("%s takes two arguments", n);
                snprintf(buf, sizeof buf, "bb_%s((long long)(%s), (long long)(%s))", n, args[0].t, args[1].t);
                return ex_str(buf, ty("long long", F_INT));
            }
            if (!strcmp(n, "copyMem")) {
                if (na != 3) die("copyMem takes three arguments");
                snprintf(buf, sizeof buf, "memcpy(%s, %s, %s)", args[0].t, args[1].t, args[2].t);
                return ex_str(buf, ty("void", F_VOID));
            }
            if (!strcmp(n, "newString")) die("newString is only allowed as a var/let initializer");
            { Sym *sy = find_sym(n);
              if (sy) {
                  DT *d = find_dt(sy->t.c);
                  Ty ret = (d && d->is_proc) ? d->pret : ty("void", F_VOID);
                  call_text(buf, sizeof buf, n, args, na);
                  return ex_str(buf, ret);
              } }
            { Fn *f = find_fn(n);
              if (!f) die("unknown function '%s'", n);
              call_text(buf, sizeof buf, f->cname, args, na);
              if (f->ret.f & F_PTR) {
                  char wrapped[8192];
                  snprintf(wrapped, sizeof wrapped, "((%s)(%s))", f->ret.c, buf);
                  return ex_str(wrapped, f->ret);
              }
              return ex_str(buf, f->ret); }
        }
        { Sym *sy = find_sym(n);
          if (!sy) die("unknown identifier '%s'", n);
          return ex_str(n, sy->t); }
    }
    die("unexpected character '%c' in expression", c);
}

/* ------------------------------ statements ------------------------------ */
static void parse_block(int indent);
static void pstmt(Ln *l);

static void pend_assign(int indent, Ex lhs, const char *o, Ex rhs) {
    if (lhs.ty.f & F_ARR) {
        if (strcmp(o, "=")) die("cannot compound-assign a string buffer");
        emit_line("bb_copy(%s, sizeof %s, %s);", lhs.t, lhs.t, rhs.t);
    } else emit_line("%s %s %s;", lhs.t, o, rhs.t);
    flush_body(indent);
}

static void pret(void) {
    Ex a;
    ws();
    if (!*g_p) { emit_line("return;"); return; }
    a = e_or(); endcheck();
    emit_line("return %s;", a.t);
}

static void pif(int indent) {
    Ex c = e_or();
    needcolon();
    emit_line("if (%s) {", c.t);
    flush_body(indent);
    parse_block(indent);
    for (;;) {
        int i = next_idx();
        Ln *l;
        const char *q;
        int is_elif, is_else;
        if (i >= g_nl) break;
        l = &g_L[i];
        if (l->indent != indent) break;
        q = l->s;
        is_elif = strncmp(q, "elif", 4) == 0 && (q[4] == 0 || q[4] == ':' || isspace((unsigned char)q[4]));
        is_else = strncmp(q, "else", 4) == 0 && (q[4] == 0 || q[4] == ':' || isspace((unsigned char)q[4]));
        if (!is_elif && !is_else) break;
        g_ci = i + 1;
        g_p = l->s; g_line = l->no; sb_reset(&g_body);
        g_p += 4;
        if (is_elif) { Ex c2 = e_or(); needcolon(); emit_line("} else if (%s) {", c2.t); }
        else { needcolon(); emit_line("} else {"); }
        flush_body(indent);
        parse_block(indent);
    }
    sb_reset(&g_body);
    emit_line("}");
    flush_body(indent);
}

static void pwhile(int indent) {
    Ex c = e_or();
    needcolon();
    emit_line("while (%s) {", c.t);
    flush_body(indent);
    parse_block(indent);
    sb_reset(&g_body);
    emit_line("}");
    flush_body(indent);
}

static void pfor(int indent) {
    char v[64];
    Ex a, b;
    ident(v, sizeof v);
    if (!kw("in")) die("expected 'in' after the loop variable");
    a = e_or(); ws();
    if (strncmp(g_p, "..<", 3) == 0) g_p += 3;
    else die("only 'A..<B' ranges are supported, found '%s'", g_p);
    b = e_or();
    needcolon();
    add_sym(v, ty("long", F_INT));
    emit_line("for (long %s = %s; %s < (long)(%s); %s++) {", v, a.t, v, b.t, v);
    flush_body(indent);
    parse_block(indent);
    sb_reset(&g_body);
    emit_line("}");
    flush_body(indent);
}

static void pvardecl(int indent, int is_let) {
    char n[64];
    Ty t; int has_ty = 0, has_init = 0, is_ns = 0;
    Ex rhs; Ex nsarg;
    (void)is_let;
    memset(&rhs, 0, sizeof rhs); memset(&nsarg, 0, sizeof nsarg);
    ident(n, sizeof n);
    if (op(":")) { t = ptype(); has_ty = 1; }
    ws();
    if (*g_p == '=') {
        const char *q;
        g_p++; has_init = 1; ws();
        q = g_p;
        while (*q == ' ' || *q == '\t') q++;
        if (strncmp(q, "newString", 9) == 0) {
            const char *r = q + 9;
            while (*r == ' ' || *r == '\t') r++;
            if (*r == '(') is_ns = 1;
        }
        if (is_ns) { g_p = q + 9; need('('); nsarg = e_or(); need(')'); }
        else rhs = e_or();
    }
    endcheck();
    if (!has_ty && !has_init) die("'%s' needs a type or an initializer", n);
    if (is_ns) {
        if (!has_ty) t = ty("char", F_STR | F_ARR);
        if (!(t.f & F_ARR)) die("newString needs a string variable");
    } else if (has_init && !has_ty) {
        t = rhs.ty;
        if ((t.f & F_ARR) && t.arr == 0) t.arr = -1;
        /* a string literal initialises a Nim string: a mutable buffer, so a later
           assignment copies into it instead of aliasing the literal. */
        if ((t.f & F_PTR) && (t.f & F_STR) && rhs.t[0] == '"') t = ty("char", F_STR | F_ARR);
    }
    if (t.f & F_ARR) {
        int nn = t.arr > 0 ? t.arr : BB_STR_MAX;
        if (has_init) emit_line("%s %s[%d];", t.c, n, nn);
        else emit_line("%s %s[%d] = {0};", t.c, n, nn);
        if (has_init) {
            if (is_ns) {
                int bare = 1;
                if (!(isalpha((unsigned char)nsarg.t[0]) || nsarg.t[0] == '_')) bare = 0;
                for (const char *p = nsarg.t; *p; p++)
                    if (!(isalnum((unsigned char)*p) || *p == '_')) { bare = 0; break; }
                if (bare)
                    emit_line("if ((long)(%s) > (long)(sizeof %s - 1)) %s = (long)(sizeof %s - 1);",
                              nsarg.t, n, nsarg.t, n);
                emit_line("bb_newstring(%s, sizeof %s, (long)(%s));", n, n, nsarg.t);
            } else emit_line("bb_copy(%s, sizeof %s, %s);", n, n, rhs.t);
        }
    } else {
        if (has_init) emit_line("%s %s = %s;", t.c, n, rhs.t);
        else emit_line("%s %s;", t.c, n);
    }
    add_sym(n, t);
    flush_body(indent);
}

static void pstmt(Ln *l) {
    Ex a;
    g_p = l->s; g_line = l->no;
    sb_reset(&g_body);
    if (kw("if")) { pif(l->indent); return; }
    if (kw("while")) { pwhile(l->indent); return; }
    if (kw("for")) { pfor(l->indent); return; }
    if (kw("return")) { pret(); flush_body(l->indent); return; }
    if (kw("discard")) { a = e_or(); endcheck(); emit_line("(void)(%s);", a.t); flush_body(l->indent); return; }
    if (kw("var")) { pvardecl(l->indent, 0); return; }
    if (kw("let")) { pvardecl(l->indent, 1); return; }

    a = e_or(); ws();
    if (*g_p == '=' && g_p[1] != '=') {
        Ex b;
        g_p++; b = e_or(); endcheck();
        pend_assign(l->indent, a, "=", b);
        return;
    }
    if ((g_p[0] == '+' || g_p[0] == '-') && g_p[1] == '=') {
        char o = g_p[0]; Ex b;
        g_p += 2; b = e_or(); endcheck();
        if (a.ty.f & F_ARR) die("cannot compound-assign a string buffer");
        emit_line("%s %c= %s;", a.t, o, b.t);
        flush_body(l->indent);
        return;
    }
    endcheck();
    emit_line("%s;", a.t);
    flush_body(l->indent);
}

static void parse_block(int indent) {
    for (;;) {
        int i = next_idx();
        if (i >= g_nl) break;
        if (g_L[i].indent <= indent) break;
        g_ci = i + 1;
        pstmt(&g_L[i]);
    }
}

/* ------------------------------ top-level sections ------------------------------ */
static void ptype_section(Ln *l, int emit) {
    ws();
    if (*g_p) {
        char n[64];
        Fn tmp;
        char ps[1024];
        ident(n, sizeof n);
        if (!op("=")) die("expected '=' in the type declaration");
        if (!kw("proc")) die("only 'proc' single-line type declarations are supported");
        memset(&tmp, 0, sizeof tmp);
        tmp.ret = ty("void", F_VOID);
        pparams(&tmp);
        ppragmas(&tmp);
        endcheck();
        add_proc_type(n, tmp.ret);
        if (emit) { params_text(&tmp, 0, ps, sizeof ps); sb_fmt(&g_head, "typedef %s (*%s)(%s);\n", tmp.ret.c, n, ps); }
        return;
    }
    for (;;) {
        int i = next_idx();
        Ln *o;
        char name[64];
        if (i >= g_nl) break;
        o = &g_L[i];
        if (o->indent != l->indent + 2) break;
        g_ci = i + 1;
        g_p = o->s; g_line = o->no;
        ident(name, sizeof name);
        if (!op("=")) die("expected '=' after the type name");
        if (!kw("object")) die("expected 'object'");
        endcheck();
        add_obj_type(name);
        if (emit) sb_fmt(&g_head, "struct %s {\n", name);
        for (;;) {
            int j = next_idx();
            Ln *f;
            char fn[64];
            Ty t;
            if (j >= g_nl) break;
            f = &g_L[j];
            if (f->indent <= o->indent) break;
            g_ci = j + 1;
            g_p = f->s; g_line = f->no;
            ident(fn, sizeof fn);
            need(':');
            t = ptype();
            endcheck();
            add_field(name, fn, t);
            if (emit) {
                if (t.f & F_ARR) sb_fmt(&g_head, "  %s %s[%d];\n", t.c, fn, t.arr > 0 ? t.arr : BB_STR_MAX);
                else sb_fmt(&g_head, "  %s %s;\n", t.c, fn);
            }
        }
        if (emit) sb_puts(&g_head, "};\n\n");
    }
}

static void pemmit(Ln *l) {
    const char *s = strstr(l->s, "emit:");
    const char *e;
    char buf[1024];
    size_t n;
    if (!s) die("expected an emit pragma");
    s += 5;
    while (*s == ' ' || *s == '\t') s++;
    if (*s != '"') die("expected a quoted emit payload");
    s++;
    e = strrchr(s, '"');
    if (!e) die("unterminated emit payload");
    n = (size_t)(e - s);
    if (n >= sizeof buf) die("emit payload too long");
    memcpy(buf, s, n); buf[n] = 0;
    if (strstr(buf, "NimMain")) {
        sb_puts(&g_head, "/* bybylang: the Nim runtime initializer was dropped; this build has no Nim runtime. */\n");
        return;
    }
    sb_fmt(&g_head, "%s\n", buf);
}

static void pfnheader(Fn *fn) {
    memset(fn, 0, sizeof *fn);
    if (!kw("function") && !kw("proc")) die("expected 'function' or 'proc'");
    ident(fn->name, sizeof fn->name);
    snprintf(fn->cname, sizeof fn->cname, "%s", fn->name);
    pparams(fn);
    fn->ret = ty("void", F_VOID);
    ws();
    if (*g_p == ':') { g_p++; fn->ret = ptype(); }
    ppragmas(fn);
    endcheck();
    if (fn->header[0]) add_hdr(fn->header);
    fn->is_static = !fn->importc && !fn->exportc;
}

static void store_fn(Fn *fn) {
    if (find_fn(fn->name)) die("duplicate function '%s'", fn->name);
    if (g_nfn >= 128) die("too many functions");
    g_fn[g_nfn++] = *fn;
    if (!fn->importc) {
        char ps[1024];
        params_text(fn, 0, ps, sizeof ps);
        sb_fmt(&g_proto, "%s%s %s(%s);\n", fn->is_static ? "static " : "", fn->ret.c, fn->cname, ps);
    }
}

static void pfunction(Ln *l) {
    char n[64];
    Fn *f;
    int i;
    if (!kw("function") && !kw("proc")) die("expected 'function' or 'proc'");
    ident(n, sizeof n);
    f = find_fn(n);
    if (!f) die("function '%s' was not seen in the header pass", n);
    i = next_idx();
    if (i < g_nl && g_L[i].indent > l->indent) {
        char ps[1024];
        if (f->importc) die("importc declaration '%s' has a body", n);
        params_text(f, 1, ps, sizeof ps);
        sb_fmt(&g_defs, "%s%s %s(%s) {\n", f->is_static ? "static " : "", f->ret.c, f->cname, ps);
        reset_syms();
        for (int k = 0; k < f->np; k++) if (f->pn[k][0]) add_sym(f->pn[k], f->pt[k]);
        g_tmp = 0;
        g_ci = i;
        parse_block(l->indent);
        g_tmp = 0; sb_reset(&g_body);
        sb_puts(&g_defs, "}\n");
    } else if (!f->importc) die("function '%s' has no body", n);
}

/* ------------------------------ runtime prelude for the generated C ------------------------------ */
static const char HELPERS[] =
"static inline void bb_copy(char *d, size_t n, const char *s) {\n"
"    size_t m;\n"
"    if (!n) return;\n"
"    if (!s) s = \"\";\n"
"    m = strlen(s);\n"
"    if (m >= n) m = n - 1;\n"
"    memmove(d, s, m);\n"
"    d[m] = '\\0';\n"
"}\n"
"static inline char *bb_itoa(char *d, size_t n, long long v) { snprintf(d, n, \"%lld\", v); return d; }\n"
"static inline char *bb_ftoa(char *d, size_t n, double v) { snprintf(d, n, \"%.17g\", v); return d; }\n"
"static inline char *bb_boolstr(char *d, size_t n, int v) { snprintf(d, n, \"%s\", v ? \"true\" : \"false\"); return d; }\n"
"static inline char *bb_concat(char *d, size_t n, const char *a, const char *b) {\n"
"    snprintf(d, n, \"%s%s\", a ? a : \"\", b ? b : \"\");\n"
"    return d;\n"
"}\n"
"static inline const char *bb_nz(const char *s) { return s ? s : \"\"; }\n"
"static inline int bb_streq(const char *a, const char *b) {\n"
"    if (!a || !b) return a == b;\n"
"    return strcmp(a, b) == 0;\n"
"}\n"
"static inline void bb_newstring(char *d, size_t n, long len) { (void)len; memset(d, 0, n); }\n"
"static inline long long bb_min(long long a, long long b) { return a < b ? a : b; }\n"
"static inline long long bb_max(long long a, long long b) { return a > b ? a : b; }\n";

/* ------------------------------ main ------------------------------ */
int main(int argc, char **argv) {
    const char *in = NULL, *outp = NULL;
    SB out;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) outp = argv[++i];
        else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) { puts("usage: bybylang [-o out.c] input.bybylang"); return 0; }
        else in = argv[i];
    }
    if (!in) { fprintf(stderr, "usage: bybylang [-o out.c] input.bybylang\n"); return 2; }
    load(in);
    sb_init(&g_head); sb_init(&g_proto); sb_init(&g_defs); sb_init(&g_body);

    /* pass 0: register object and proc types */
    g_prescan = 1;
    g_ci = 0;
    for (;;) {
        int i = next_idx();
        Ln *l;
        if (i >= g_nl) break;
        g_ci = i + 1;
        l = &g_L[i];
        if (l->indent == 0 && strncmp(l->s, "type", 4) == 0 && !isalnum((unsigned char)l->s[4]) && l->s[4] != '_') {
            g_p = l->s + 4; g_line = l->no;
            ptype_section(l, 0);
        }
    }

    /* pass 1: function headers, prototypes, header pragmas */
    g_ci = 0;
    for (;;) {
        int i = next_idx();
        Ln *l;
        if (i >= g_nl) break;
        g_ci = i + 1;
        l = &g_L[i];
        if (l->indent == 0 && (strncmp(l->s, "function ", 9) == 0 || strncmp(l->s, "proc ", 5) == 0)) {
            Fn fn;
            g_p = l->s; g_line = l->no;
            pfnheader(&fn);
            store_fn(&fn);
        }
    }

    /* pass 2: emit */
    g_prescan = 0;
    g_ci = 0;
    for (;;) {
        int i = next_idx();
        Ln *l;
        if (i >= g_nl) break;
        g_ci = i + 1;
        l = &g_L[i];
        if (l->indent != 0) die("unexpected indented top-level line: %s", l->s);
        g_p = l->s; g_line = l->no;
        if (strncmp(l->s, "type", 4) == 0 && !isalnum((unsigned char)l->s[4]) && l->s[4] != '_') {
            g_p = l->s + 4;
            ptype_section(l, 1);
        }
        else if (l->s[0] == '{')
            pemmit(l);
        else if (strncmp(l->s, "function ", 9) == 0 || strncmp(l->s, "proc ", 5) == 0)
            pfunction(l);
        else die("unexpected top-level statement: %s", l->s);
    }

    sb_init(&out);
    sb_puts(&out, "/* generated by bybylang (C backend); do not edit. */\n");
    sb_puts(&out, "/* strings are fixed buffers of BB_STR_MAX bytes; longer inputs are truncated. */\n");
    sb_puts(&out, "#include <stdbool.h>\n#include <stdint.h>\n#include <stddef.h>\n");
    sb_puts(&out, "#include <string.h>\n#include <stdlib.h>\n#include <stdio.h>\n#include <ctype.h>\n\n");
    sb_puts(&out, "#define BB_STR_MAX 2048\n\n");
    sb_puts(&out, HELPERS);
    sb_putc(&out, '\n');
    for (int i = 0; i < g_nhdr; i++) sb_fmt(&out, "#include %s\n", g_hdr[i]);
    sb_putc(&out, '\n');
    sb_puts(&out, g_head.p);
    sb_puts(&out, g_proto.p);
    sb_puts(&out, g_defs.p);

    { FILE *o = outp ? fopen(outp, "wb") : stdout;
      if (!o) { fprintf(stderr, "bybylang: cannot write %s\n", outp); return 2; }
      fputs(out.p, o);
      if (outp) fclose(o); }
    return 0;
}
