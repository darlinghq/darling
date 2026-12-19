// SPDX-License-Identifier: GPL-3.0-only
#include "dmac_pick.h"
#include "fat_slice.h"
#include <stdio.h>
#include <string.h>

enum { E_UNRUNNABLE = 65, E_MALFORMED = 66 };

struct row { enum dmac_arch arch; const char *name; uint32_t cputype; uint64_t page; int big, wide; };
// Native first; one byte order and one magic width per arch, as the engines accept.
static const struct row rows[] = {
	{ DMAC_ARM64, "arm64", 0x0100000cu, 0x4000, 0, 1 },
	{ DMAC_X86_64, "x86_64", 0x01000007u, 0x1000, 0, 1 },
	{ DMAC_I386, "i386", 7u, 0x1000, 0, 0 },
	{ DMAC_PPC, "ppc", 18u, 0x1000, 1, 0 },
};

const char *dmac_arch_name(enum dmac_arch a)
{
	for (size_t i = 0; i < sizeof rows / sizeof *rows; i++)
		if (rows[i].arch == a) return rows[i].name;
	return "auto";
}

enum dmac_arch dmac_arch_from_name(const char *s)
{
	for (size_t i = 0; i < sizeof rows / sizeof *rows; i++)
		if (strcmp(rows[i].name, s) == 0) return rows[i].arch;
	return DMAC_AUTO;
}

static uint32_t rd(const uint8_t *p, int big)
{
	return big ? (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3] : (uint32_t)p[3] << 24 | p[2] << 16 | p[1] << 8 | p[0];
}

static int fail(struct dmac_choice *c, int code, const char *fmt, unsigned a)
{
	snprintf(c->msg, sizeof c->msg, fmt, a);
	return code;
}

/* Decodes a thin Mach-O header into its arch row, or refuses it. */
static int header_arch(struct dmac_choice *c, const uint8_t *h, size_t n, const struct row **r)
{
	int big, wide;
	if (n < 4) return fail(c, E_MALFORMED, "truncated: %u bytes, no magic", (unsigned)n);
	if (memcmp(h, "Joy!", 4) == 0) return fail(c, E_UNRUNNABLE, "PEF (68k or classic ppc code) is not supported", 0);
	if (!memcmp(h, "\x7f" "ELF", 4)) return fail(c, E_UNRUNNABLE, "ELF is not a Mach-O file", 0);
	if (!memcmp(h, "#!", 2)) return fail(c, E_UNRUNNABLE, "scripts are not supported, name the Mach-O file", 0);
	switch (rd(h, 0)) {
	case 0xfeedfaceu: big = 0; wide = 0; break;
	case 0xfeedfacfu: big = 0; wide = 1; break;
	case 0xcefaedfeu: big = 1; wide = 0; break;
	case 0xcffaedfeu: big = 1; wide = 1; break;
	default: return fail(c, E_UNRUNNABLE, "not a Mach-O file (magic %08x)", rd(h, 1));
	}
	if (n < (wide ? 32u : 28u)) return fail(c, E_MALFORMED, "truncated Mach-O header: %u bytes", (unsigned)n);
	uint32_t ct = rd(h + 4, big);
	if (ct == 6) return fail(c, E_UNRUNNABLE, "68k (cputype %u) is not supported", ct);
	if (ct == 0x01000012u) return fail(c, E_UNRUNNABLE, "ppc64 (cputype 0x%x) is not supported", ct);
	for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
		if (rows[i].cputype != ct) continue;
		if (rows[i].big != big || rows[i].wide != wide)
			return fail(c, E_MALFORMED, "cputype 0x%x header has the wrong byte order or magic width", ct);
		*r = &rows[i];
		return 0;
	}
	return fail(c, E_UNRUNNABLE, "unsupported cputype 0x%x", ct);
}

int dmac_pick(const uint8_t *hdr, size_t len, uint64_t file_size, enum dmac_arch forced, struct dmac_choice *out)
{
	const struct row *r = NULL;
	memset(out, 0, sizeof *out);
	if (len >= 4 && mldr_fat_is_magic(hdr)) {
		for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
			struct mldr_fat_slice s;
			if (forced != DMAC_AUTO && forced != rows[i].arch) continue;
			static const char *const why[] = {
				[MLDR_FAT_STRICT_BAD_HEADER] = "bad fat header", [MLDR_FAT_STRICT_EMPTY] = "fat slice empty",
				[MLDR_FAT_STRICT_IN_TABLE] = "fat slice offset inside the table",
				[MLDR_FAT_STRICT_PAST_EOF] = "fat slice offset beyond end of file",
				[MLDR_FAT_STRICT_SIZE_PAST_EOF] = "fat slice size beyond end of file",
				[MLDR_FAT_STRICT_UNALIGNED] = "unaligned fat slice" };
			enum mldr_fat_strict e = mldr_fat_find_strict(hdr, len, file_size, rows[i].cputype, rows[i].page, &s);
			if (e == MLDR_FAT_STRICT_NO_MATCH) continue;
			if (e != MLDR_FAT_STRICT_OK) {
				if (e == MLDR_FAT_STRICT_BAD_HEADER) snprintf(out->msg, sizeof out->msg, "%s", why[e]);
				else snprintf(out->msg, sizeof out->msg, "%s row: %s", rows[i].name, why[e]);
				return E_MALFORMED;
			}
			out->arch = rows[i].arch; out->offset = s.offset; out->size = s.size;
			return 0;
		}
		snprintf(out->msg, sizeof out->msg, "no runnable slice%s%s", forced ? " for --arch " : " (arm64, x86_64, i386, ppc)",
			forced ? dmac_arch_name(forced) : "");
		return E_UNRUNNABLE;
	}
	int rc = header_arch(out, hdr, len, &r);
	if (rc) return rc;
	if (forced != DMAC_AUTO && forced != r->arch) {
		snprintf(out->msg, sizeof out->msg, "file is %s, --arch asked for %s", r->name, dmac_arch_name(forced));
		return E_UNRUNNABLE;
	}
	out->arch = r->arch; out->size = file_size;
	return 0;
}

int dmac_check_slice(struct dmac_choice *c, const uint8_t *slice_hdr, size_t len)
{
	const struct row *r = NULL;
	struct dmac_choice t;
	int rc = header_arch(&t, slice_hdr, len, &r);
	if (rc == 0 && r->arch == c->arch) return 0;
	snprintf(c->msg, sizeof c->msg, "%s fat row points at a slice that is not a valid %s header: %s", dmac_arch_name(c->arch),
		dmac_arch_name(c->arch), rc ? t.msg : r->name);
	return E_MALFORMED;
}
