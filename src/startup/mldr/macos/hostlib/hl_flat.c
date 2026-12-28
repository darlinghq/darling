/* SPDX-License-Identifier: GPL-3.0-only */
/* See hl_flat.h. No allocation anywhere: the call path uses the stack only. */
#include "hl_flat.h"
#include <stdio.h>
#include <string.h>

static const struct emu_hl_type *ty(const struct emu_hl_library *l, unsigned i) { return &l->types[i]; }

static int refuse(char *err, size_t n, const struct emu_hl_library *l, size_t fi, const char *why)
{
	snprintf(err, n, "%s: %s", emu_hl_name(l, l->funcs[fi].name), why);
	return -1;
}

/* A 32-bit integer in the guest column and in the host's, so that widening it to uintptr_t is the whole conversion. */
static int int4(const struct emu_hl_type *t, int abi)
{
	return (t->kind == EMU_HL_SINT || t->kind == EMU_HL_UINT) && t->size[abi] == 4 && t->size[EMU_HL_ABI_X86_64] == 4;
}

static int is_char(const struct emu_hl_type *t)
{
	return (t->flags & EMU_HL_F_CHAR) && t->size[EMU_HL_ABI_I386] == 1;
}

/* What a byte buffer points to: char-sized data, or void (the length argument says how many bytes). */
static int is_bytes(const struct emu_hl_type *t) { return is_char(t) || t->kind == EMU_HL_VOID; }

static unsigned ann_count(const struct emu_hl_library *l, const struct emu_hl_func *f, unsigned arg, unsigned kind)
{
	unsigned n = 0;
	for (unsigned i = 0; i < f->ann_count; i++)
		n += l->anns[f->ann_first + i].arg == arg && l->anns[f->ann_first + i].kind == kind;
	return n;
}

static const struct emu_hl_ann *ann_of(const struct emu_hl_library *l, const struct emu_hl_func *f, unsigned arg,
	unsigned kind)
{
	for (unsigned i = 0; i < f->ann_count; i++)
		if (l->anns[f->ann_first + i].arg == arg && l->anns[f->ann_first + i].kind == kind) return &l->anns[f->ann_first + i];
	return NULL;
}

/* Why a struct is not flat, or NULL: only 1-, 2- and 4-byte integers (and arrays of bytes or of 32-bit integers), the same size and the same
 * offsets for the guest and for the host, so a byte copy of the guest's struct is the host's struct. */
static const char *rec_why(const struct emu_hl_library *l, const struct emu_hl_type *t, int abi)
{
	if (t->size[abi] != t->size[EMU_HL_ABI_X86_64]) return "struct size differs between guest and host";
	if (t->size[abi] > 0xffff) return "struct too large";
	for (uint32_t i = 0; i < t->count; i++) {
		const struct emu_hl_field *f = &l->fields[t->first + i];
		const struct emu_hl_type *ft = ty(l, f->type);
		if (f->bits || f->ann) return "bitfield or annotated field";
		if (f->offset_bits[abi] != f->offset_bits[EMU_HL_ABI_X86_64]) return "field offset differs between guest and host";
		if (ft->kind == EMU_HL_ARRAY) {
			if (!ft->count) return "array of unknown length";
			if (is_char(ty(l, ft->ref)) || int4(ty(l, ft->ref), abi)) continue;
			return "array element is not a byte or a 32-bit integer";
		}
		if (ft->kind != EMU_HL_SINT && ft->kind != EMU_HL_UINT) return "field is not an integer";
		if (ft->size[abi] == 8 || ft->size[EMU_HL_ABI_X86_64] == 8) return "8-byte field";
		if (ft->size[abi] != ft->size[EMU_HL_ABI_X86_64] || (ft->size[abi] != 1 && ft->size[abi] != 2 && ft->size[abi] != 4))
			return "field size is not 1, 2 or 4";
	}
	return NULL;
}

/* The uint32 argument that says how many elements or bytes an argument has: argument cnt->value (counted from 1). */
static int count_ok(const struct emu_hl_library *l, const struct emu_hl_type *ft, const struct emu_hl_ann *cnt, int abi)
{
	if (!cnt || cnt->value < 1 || cnt->value > ft->count) return 0;
	const struct emu_hl_type *c = ty(l, l->params[ft->first + cnt->value - 1]);
	return c->kind == EMU_HL_UINT && int4(c, abi);
}

int hl_find(const struct emu_hl_library *lib, const char *name)
{
	size_t lo = 0, hi = lib->nfuncs;
	while (lo < hi) {
		size_t m = (lo + hi) / 2;
		int c = strcmp(name, emu_hl_name(lib, lib->funcs[m].name));
		if (c == 0) return (int)m;
		if (c < 0) hi = m; else lo = m + 1;
	}
	return -1;
}

int hl_bind(const struct emu_hl_library *l, size_t fi, int abi, struct hl_bound *out, char *err, size_t en)
{
	const struct emu_hl_func *f = &l->funcs[fi];
	const struct emu_hl_type *ft = ty(l, f->type);
	memset(out, 0, sizeof *out);
	if (abi != EMU_HL_ABI_I386 && abi != EMU_HL_ABI_X86_64 && abi != EMU_HL_ABI_PPC32)
		return refuse(err, en, l, fi, "guest ABI not supported");
	unsigned nstr = 0, nbuf = 0;
	out->abi = (uint8_t)abi;
	out->lib = l;
	if (ft->kind != EMU_HL_FUNCTION) return refuse(err, en, l, fi, "not a function");
	if (ft->flags & EMU_HL_F_VARIADIC) return refuse(err, en, l, fi, "variadic");
	if (!int4(ty(l, ft->ref), abi)) return refuse(err, en, l, fi, "result is not a 32-bit integer");
	if (ft->count > HL_MAX_ARGS) return refuse(err, en, l, fi, "more than 8 arguments");
	/* i386 and x86_64 read arguments 7 and 8 from the guest stack. ppc has r3-r10 and a parameter area beyond them,
	 * which no function needs: refused above 8, as that path would be untested. */
	for (unsigned i = 0; i < f->ann_count; i++) {
		unsigned k = l->anns[f->ann_first + i].kind;
		if (k != EMU_HL_A_IN && k != EMU_HL_A_OUT && k != EMU_HL_A_INOUT && k != EMU_HL_A_STRING && k != EMU_HL_A_COUNT_ARG)
			return refuse(err, en, l, fi, "annotation the bridge cannot carry");
	}
	out->nargs = ft->count;
	for (unsigned i = 0; i < ft->count; i++) {
		const struct emu_hl_type *t = ty(l, l->params[ft->first + i]);
		struct hl_param *p = &out->p[i];
		if (t->kind != EMU_HL_POINTER) {
			if (!int4(t, abi))
				return refuse(err, en, l, fi, t->kind == EMU_HL_FLOAT ? "float argument" : "argument is not a 32-bit integer");
			p->kind = t->kind == EMU_HL_SINT ? HL_P_INT_S : HL_P_INT_U;
			continue;
		}
		const struct emu_hl_type *pt = ty(l, t->ref);
		if (pt->kind == EMU_HL_FUNCTION) return refuse(err, en, l, fi, "function pointer argument");
		if (ann_of(l, f, i + 1, EMU_HL_A_IN)) p->acc = HL_ACC_R;
		else if (ann_of(l, f, i + 1, EMU_HL_A_OUT)) p->acc = HL_ACC_W;
		else p->acc = (t->flags & EMU_HL_F_CONST) ? HL_ACC_R : HL_ACC_R | HL_ACC_W;
		const struct emu_hl_ann *cnt = ann_of(l, f, i + 1, EMU_HL_A_COUNT_ARG);
		if (ann_count(l, f, i + 1, EMU_HL_A_COUNT_ARG) > 1) return refuse(err, en, l, fi, "product of counts");
		if (ann_of(l, f, i + 1, EMU_HL_A_STRING)) {
			if (!is_char(pt) || !(t->flags & EMU_HL_F_CONST) || p->acc != HL_ACC_R)
				return refuse(err, en, l, fi, "string must be a const char pointer that is only read");
			if (++nstr > 1) return refuse(err, en, l, fi, "more than one string argument");
			p->kind = HL_P_STR;
		} else if (is_bytes(pt)) {
			if (!count_ok(l, ft, cnt, abi))
				return refuse(err, en, l, fi, "byte buffer without a uint32 length argument");
			p->kind = HL_P_BUF;
			p->len_arg = (uint8_t)(cnt->value - 1);
		} else if (int4(pt, abi)) {
			if (cnt) return refuse(err, en, l, fi, "pointer to an integer array");
			if (++nbuf > HL_COPY_BUFS) return refuse(err, en, l, fi, "more than 4 copied buffers");
			p->kind = HL_P_ONE;
			p->size = 4;
		} else if (pt->kind == EMU_HL_STRUCT) {
			const char *why = rec_why(l, pt, abi);
			if (!why && cnt) {
				if (p->acc != HL_ACC_R) why = "array of structs is input only";
				else if (!pt->size[abi]) why = "array of empty structs";
				else if (!count_ok(l, ft, cnt, abi)) why = "array of structs without a uint32 count argument";
			}
			if (why) return refuse(err, en, l, fi, why);
			if (++nbuf > HL_COPY_BUFS || pt->size[abi] > HL_COPY_MAX)
				return refuse(err, en, l, fi, nbuf > HL_COPY_BUFS ? "more than 4 copied buffers" : "struct over 256 bytes");
			out->type[i] = t->ref;
			p->kind = cnt ? HL_P_RECS : HL_P_REC;
			if (cnt) p->len_arg = (uint8_t)(cnt->value - 1);
			p->size = (uint16_t)pt->size[abi];
		} else
			return refuse(err, en, l, fi, "pointer to something that is not flat");
	}
	return 0;
}

int hl_read_i386(uint32_t esp, unsigned n, uint64_t *args)
{
	const uint8_t *s = hl_g2h((uint64_t)esp + 4, 4u * n, HL_ACC_R);
	if (!s) return -1;
	for (unsigned i = 0; i < n; i++)
		args[i] = (uint32_t)s[4 * i] | (uint32_t)s[4 * i + 1] << 8 | (uint32_t)s[4 * i + 2] << 16
			| (uint32_t)s[4 * i + 3] << 24;
	return 0;
}

/* Copies a NUL-terminated string into buf (cap bytes with the NUL) a 4 KiB chunk at a time, so the provider cannot
 * see it change after the check and no page is read that the check has not passed. */
static int g2h_str(uint64_t g, char *buf, size_t cap)
{
	const uint64_t wsize = hl_win_size(); /* once per call: the window is fixed after the seal */
	for (size_t got = 0; got < cap;) {
		uint64_t p = g + got;
		if (p < g || p >= wsize) return HL_E_FAULT;
		uint64_t n = 4096 - (p & 4095);
		/* Windows are page-aligned today, but hl_win does not promise it. */
		if (n > wsize - p) n = wsize - p;
		const char *h = hl_g2h(p, n, HL_ACC_R);
		if (!h) return HL_E_FAULT;
		if (n > cap - got) n = cap - got;
		const char *z = memchr(h, 0, n);
		if (z) n = (size_t)(z - h) + 1;
		memcpy(buf + got, h, n);
		got += n;
		if (z) return 0;
	}
	return HL_E_TOO_BIG;
}

static void bswap(uint8_t *p, unsigned w)
{
	for (unsigned i = 0; i < w / 2; i++) { uint8_t t = p[i]; p[i] = p[w - 1 - i]; p[w - 1 - i] = t; }
}

/* Swaps a big-endian guest value or struct in place (an involution: it also undoes itself), each integer field by
 * its width in the PPC32 column, an array of 32-bit integers element by element; byte arrays and padding stay. */
static void swap_param(const struct hl_bound *b, unsigned i, uint8_t *buf)
{
	if (b->p[i].kind == HL_P_ONE) { bswap(buf, 4); return; }
	const struct emu_hl_type *t = ty(b->lib, b->type[i]);
	for (uint32_t k = 0; k < t->count; k++) {
		const struct emu_hl_field *f = &b->lib->fields[t->first + k];
		const struct emu_hl_type *ft = ty(b->lib, f->type);
		const int arr = ft->kind == EMU_HL_ARRAY;
		const unsigned w = (arr ? ty(b->lib, ft->ref) : ft)->size[EMU_HL_ABI_PPC32];
		if (w > 1)
			for (uint32_t e = 0; e < (arr ? ft->count : 1); e++)
				bswap(buf + f->offset_bits[EMU_HL_ABI_PPC32] / 8 + e * w, w);
	}
}

typedef int32_t (*hl_fn8)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);

/* The one call through a cast prototype (ISO C leaves it undefined; both host ABIs ignore the extra registers and
 * the caller pops stack slots), kept out of line so the compiler cannot reason about it. */
__attribute__((noinline)) static int32_t call8(void *fn, const uintptr_t *v)
{
	return ((hl_fn8)fn)(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
}

int32_t hl_call(const struct hl_bound *b, void *fn, const uint64_t *a)
{
	uintptr_t v[HL_MAX_ARGS] = { 0 };
	char str[HL_STR_MAX]; /* the one string argument, copied */
	/* The provider never sees a guest address for a ONE or REC, so it holds none while it blocks (R1b). */
	_Alignas(16) uint8_t sb[HL_COPY_BUFS][HL_COPY_MAX];
	uint8_t si[HL_COPY_BUFS];
	unsigned ns = 0;
	for (unsigned i = 0; i < b->nargs; i++) {
		const struct hl_param *p = &b->p[i];
		const void *h;
		switch (p->kind) {
		case HL_P_INT_S: v[i] = (uintptr_t)(intptr_t)(int32_t)(uint32_t)a[i]; continue;
		case HL_P_INT_U: v[i] = (uint32_t)a[i]; continue;
		case HL_P_BUF: h = a[i] ? hl_g2h(a[i], (uint32_t)a[p->len_arg], p->acc) : NULL; break;
		case HL_P_STR: {
			int rc = a[i] ? g2h_str(a[i], str, sizeof str) : 0;
			if (rc) return rc;
			h = a[i] ? str : NULL;
			break;
		}
		case HL_P_RECS: { /* n elements, IN only; the limit is the copy buffer, not a number of the header's */
			const uint32_t n = (uint32_t)a[p->len_arg];
			if (!a[i]) { v[i] = 0; continue; } /* NULL goes to the provider whatever the count: it answers first */
			if (n > HL_COPY_MAX / p->size) return HL_E_LIMIT;
			if (!n) { v[i] = 0; continue; } /* no guest memory is read for nothing */
			h = hl_g2h(a[i], (uint64_t)n * p->size, HL_ACC_R);
			if (!h) return HL_E_FAULT;
			memcpy(sb[ns], h, (size_t)n * p->size);
			if (b->abi == EMU_HL_ABI_PPC32)
				for (uint32_t e = 0; e < n; e++) swap_param(b, i, sb[ns] + e * p->size);
			si[ns] = (uint8_t)i; /* read-only: the write-back skips it */
			v[i] = (uintptr_t)sb[ns++];
			continue;
		}
		default:
			h = a[i] ? hl_g2h(a[i], p->size, p->acc) : NULL;
			if (h) {
				/* An out-only value keeps its guest bytes where the provider writes none. */
				const void *rd = (p->acc & HL_ACC_R) ? h : hl_g2h(a[i], p->size, HL_ACC_R);
				if (rd) memcpy(sb[ns], rd, p->size); else memset(sb[ns], 0, p->size);
				if (b->abi == EMU_HL_ABI_PPC32) swap_param(b, i, sb[ns]);
				si[ns] = (uint8_t)i;
				h = sb[ns++];
			}
			break;
		}
		if (!h && a[i]) return HL_E_FAULT;
		v[i] = (uintptr_t)h;
	}
	int32_t rc = call8(fn, v);
	/* Whatever the status, what the provider wrote goes back (as on i386, where it wrote the guest directly); the
	 * guest may have unmapped or reprotected the memory during a blocking call, so it is checked again. */
	for (unsigned k = 0; k < ns; k++) {
		if (!(b->p[si[k]].acc & HL_ACC_W)) continue;
		void *g = hl_g2h(a[si[k]], b->p[si[k]].size, HL_ACC_W);
		if (!g) continue; /* the guest took the memory away during the call: no write-back, the status stays */
		if (b->abi == EMU_HL_ABI_PPC32) swap_param(b, si[k], sb[k]);
		memcpy(g, sb[k], b->p[si[k]].size);
	}
	return rc;
}

int32_t hl_i386_call(const struct hl_bound *b, void *fn, uint32_t esp)
{
	uint64_t a[HL_MAX_ARGS];
	if (hl_read_i386(esp, b->nargs, a)) return HL_E_FAULT;
	return hl_call(b, fn, a);
}
