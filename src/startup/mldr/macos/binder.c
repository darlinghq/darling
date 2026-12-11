/* SPDX-License-Identifier: GPL-3.0-only */
/* In-launcher binder: pointer rebases and classic binds from untrusted input, raw syscalls only.
 * Rejects chained fixups, lazy, weak and threaded binds, flat and main-executable lookups. */
#include <stddef.h>
#include "binder.h"
#include "gmem.h"
#include "sys_host.h"

#define N_EXT 0x01
#define N_TYPE 0x0e
#define N_SECT 0x0e

static void die_kind(const char *kind, const char *msg) __attribute__((noreturn));
static void die_kind(const char *kind, const char *msg)
{
	macho_say("launcher: "); macho_say(kind); macho_say(" "); macho_say(msg); macho_say("\n");
	sys_exit(macho_die_status);
	__builtin_unreachable();
}

static uint64_t uleb(const uint8_t **pp, const uint8_t *end, const char *kind)
{
	uint64_t v = 0;
	for (int shift = 0;; shift += 7) {
		if (*pp >= end) die_kind(kind, "opcode stream truncated in uleb128");
		uint8_t b = *(*pp)++;
		if (shift > 63 || (shift == 63 && (b & 0x7e))) die_kind(kind, "uleb128 overflow");
		v |= (uint64_t)(b & 0x7f) << shift;
		if (!(b & 0x80)) return v;
	}
}

static int64_t sleb(const uint8_t **pp, const uint8_t *end)
{
	uint64_t v = 0; int shift = 0; uint8_t b;
	do {
		if (*pp >= end) die_kind("bind", "opcode stream truncated in sleb128");
		b = *(*pp)++;
		if (shift > 63) die_kind("bind", "sleb128 overflow");
		v |= (uint64_t)(b & 0x7f) << shift;
		shift += 7;
	} while (b & 0x80);
	if (shift < 64 && (b & 0x40)) v |= ~0ull << shift;
	return (int64_t)v;
}

static const uint8_t *stream(const struct macho_image *img, uint32_t off, uint32_t size, const char *kind)
{
	const uint8_t *p = macho_file_ptr(img, off, size);
	if (!p) die_kind(kind, "info outside the mapped file");
	return p;
}

/* The 8-byte slot at seg:off: aligned, inside a mapped, writable segment. */
static uint64_t *slot(const struct macho_image *img, uint64_t seg, uint64_t off, const char *kind)
{
	if (seg >= (uint64_t)img->nsegs) die_kind(kind, "bad segment index");
	const struct macho_seg *s = &img->segs[seg];
	if (!s->mapped) die_kind(kind, "target segment is not mapped");
	if (off > s->vmsize || s->vmsize - off < 8) die_kind(kind, "target outside segment");
	if (off & 7) die_kind(kind, "target not 8-byte aligned");
	if (!(s->prot & PROT_WRITE)) die_kind(kind, "target segment not writable");
	return (uint64_t *)(img->host_base + s->vmaddr + off);
}

/* Checks a run of n slots, `step` bytes apart, by its last slot before touching any, so a hostile
 * count or stride fails at once. Returns the step. */
static uint64_t check_run(const struct macho_image *img, uint64_t seg, uint64_t off, uint64_t n,
		uint64_t skip, const char *kind)
{
	uint64_t step;
	if (__builtin_add_overflow(skip, 8, &step)) die_kind(kind, "stride overflows");
	if (n > 1 && n - 1 > (~0ull - off) / step) die_kind(kind, "run overflows");
	if (n) slot(img, seg, off + (n - 1) * step, kind);
	return step;
}

static void rebase(const struct macho_image *img)
{
	const uint8_t *p = stream(img, img->rebase_off, img->rebase_size, "rebase"), *end = p + img->rebase_size;
	uint64_t seg = 0, off = 0; int type = 0;
	for (;;) {
		if (p >= end) die_kind("rebase", "opcode stream ends without DONE");
		uint8_t op = *p++, imm = op & 0x0f;
		uint64_t n = 1, skip = 0;
		switch (op & 0xf0) {
		case 0x00: return;
		case 0x10: type = imm; continue;
		case 0x20: seg = imm; off = uleb(&p, end, "rebase"); continue;
		case 0x30: off += uleb(&p, end, "rebase"); continue;
		case 0x40: off += (uint64_t)imm * 8; continue;
		case 0x50: n = imm; break;
		case 0x60: n = uleb(&p, end, "rebase"); break;
		case 0x70: skip = uleb(&p, end, "rebase"); break;
		case 0x80: n = uleb(&p, end, "rebase"); skip = uleb(&p, end, "rebase"); break;
		default: die_kind("rebase", "bad opcode");
		}
		if (type != 1) die_kind("rebase", "type is not pointer");
		uint64_t step = check_run(img, seg, off, n, skip, "rebase");
		for (; n; n--, off += step) *slot(img, seg, off, "rebase") += img->slide;
	}
}

static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* Address of the external defined symbol `name` in `lib`, or 0. */
static uint64_t lookup(const struct macho_image *lib, const char *name)
{
	if ((uint64_t)lib->iextdefsym + lib->nextdefsym > lib->nsyms) die_kind("bind", "dylib symbol table bad extdef range");
	const uint8_t *syms = macho_file_ptr(lib, lib->symoff, (uint64_t)lib->nsyms * 16);
	const char *str = (const char *)macho_file_ptr(lib, lib->stroff, lib->strsize);
	if (lib->nsyms && (!syms || !str)) die_kind("bind", "dylib symbol table outside the mapped file");
	for (uint32_t i = lib->iextdefsym; i < lib->iextdefsym + lib->nextdefsym; i++) {
		const uint8_t *nl = syms + (uint64_t)i * 16; /* nlist_64: strx u32, type u8, sect u8, desc u16, value u64 */
		uint32_t strx = (uint32_t)nl[0] | (uint32_t)nl[1] << 8 | (uint32_t)nl[2] << 16 | (uint32_t)nl[3] << 24;
		if ((nl[4] & (N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		if (strx >= lib->strsize) die_kind("bind", "dylib symbol name outside string table");
		uint64_t len = 0;
		while (strx + len < lib->strsize && str[strx + len]) len++;
		if (strx + len == lib->strsize) die_kind("bind", "dylib symbol name unterminated");
		if (!streq(str + strx, name)) continue;
		uint64_t v = 0;
		for (int k = 7; k >= 0; k--) v = v << 8 | nl[8 + k];
		return v + lib->slide;
	}
	return 0;
}

static void do_bind(const struct macho_image *img, const struct macho_image *const *libs, int nlibs,
		int64_t ord, const char *sym, int type, int64_t addend, uint64_t seg, uint64_t off)
{
	if (!sym) die_kind("bind", "no symbol set");
	if (type != 1) die_kind("bind", "type is not pointer");
	const struct macho_image *lib = img;
	if (ord != 0) {
		if (ord < 0 || ord > img->ndeps) die_kind("bind", "dylib ordinal out of range");
		lib = 0;
		for (int i = 0; i < nlibs; i++) if (libs[i]->id[0] && streq(libs[i]->id, img->deps[ord - 1])) lib = libs[i];
		if (!lib) die_kind("bind", "ordinal names a dylib that is not loaded");
	}
	uint64_t *where = slot(img, seg, off, "bind");
	uint64_t v = lookup(lib, sym);
	if (!v) die_kind("bind", "symbol not found");
	*where = v + (uint64_t)addend;
}

static void bind_all(const struct macho_image *img, const struct macho_image *const *libs, int nlibs)
{
	if (img->weak_bind_size) die_kind("bind", "weak binds unsupported");
	if (img->lazy_bind_size) die_kind("bind", "lazy binds unsupported (link with -bind_at_load)");
	const uint8_t *p = stream(img, img->bind_off, img->bind_size, "bind"), *end = p + img->bind_size;
	const char *sym = 0; int64_t ord = 0, addend = 0; int type = 0; uint64_t seg = 0, off = 0;
	for (;;) {
		if (p >= end) die_kind("bind", "opcode stream ends without DONE");
		uint8_t op = *p++, imm = op & 0x0f;
		uint64_t n = 1, skip = 0;
		switch (op & 0xf0) {
		case 0x00: return;
		case 0x10: ord = imm; continue;
		case 0x20: ord = (int64_t)uleb(&p, end, "bind"); continue;
		case 0x30: if (imm) die_kind("bind", "special dylib ordinal unsupported"); ord = 0; continue;
		case 0x40:
			sym = (const char *)p;
			while (p < end && *p) p++;
			if (p >= end) die_kind("bind", "opcode stream truncated in symbol name");
			p++;
			continue;
		case 0x50: type = imm; continue;
		case 0x60: addend = sleb(&p, end); continue;
		case 0x70: seg = imm; off = uleb(&p, end, "bind"); continue;
		case 0x80: off += uleb(&p, end, "bind"); continue;
		case 0x90: break;
		case 0xa0: skip = uleb(&p, end, "bind"); break;
		case 0xb0: skip = (uint64_t)imm * 8; break;
		case 0xc0: n = uleb(&p, end, "bind"); skip = uleb(&p, end, "bind"); break;
		case 0xd0: die_kind("bind", "threaded binds unsupported");
		default: die_kind("bind", "bad opcode");
		}
		uint64_t step = check_run(img, seg, off, n, skip, "bind");
		for (; n; n--, off += step) do_bind(img, libs, nlibs, ord, sym, type, addend, seg, off);
	}
}

void binder_link(const struct macho_image *img, const struct macho_image *const *libs, int nlibs)
{
	if (img->chained_fixups) die_kind("fixups", "chained fixups unsupported (link with -no_fixup_chains)");
	if (img->rebase_size) rebase(img);
	if (img->bind_size) bind_all(img, libs, nlibs);
	const uint64_t page = img->arch->page;
	for (int i = 0; i < img->nsegs; i++) { /* only now that all writes are done */
		const struct macho_seg *s = &img->segs[i];
		if (!s->mapped || !(s->flags & SG_READ_ONLY) || !(s->prot & PROT_WRITE)) continue;
		uint64_t len = (s->vmsize + page - 1) & ~(page - 1);
		/* guest rows: 4K guest pages through gmem; X never reaches the host, so it becomes R */
		long r = img->arch->guest_mem
			? gmem_protect(img->host_base + s->vmaddr, len, (s->prot & ~PROT_WRITE & ~PROT_EXEC) | (s->prot & PROT_EXEC ? GMEM_PROT_READ : 0))
			: sys_mprotect((void *)s->vmaddr, (long)len, s->prot & ~PROT_WRITE);
		if (r < 0) die_kind("bind", "mprotect of read-only segment failed");
	}
}
