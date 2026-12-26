// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of mldr's universal-binary slice selection: 32-bit and
// 64-bit fat headers in both byte orders, architecture preferences, forced
// architecture, native/fallback selection, and malformed headers (too many
// architectures, a table or slice that does not fit the file, empty slices,
// slices inside the table, offsets that wrap).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "fat_slice.h"

#define X86 7u
#define ARM 12u
#define PPC 18u
#define X86_64 0x01000007u
#define ARM64 0x0100000cu
#define ARM 12u

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

struct arch { uint32_t cpu, sub; uint64_t off, size; };

static void put32(uint8_t* p, uint32_t v, int big)
{
	for (int i = 0; i < 4; i++)
		p[big ? 3 - i : i] = (uint8_t) (v >> (8 * i));
}
static void put64(uint8_t* p, uint64_t v, int big)
{
	put32(p + (big ? 0 : 4), (uint32_t) (v >> 32), big);
	put32(p + (big ? 4 : 0), (uint32_t) v, big);
}

// builds a fat header; returns its length
static size_t build(uint8_t* buf, int big, int wide, uint32_t count_field, const struct arch* a, unsigned n)
{
	memset(buf, 0, MLDR_FAT_MAX_HEADER + 64);
	if (big)
	{
		buf[0] = 0xca; buf[1] = 0xfe; buf[2] = 0xba; buf[3] = wide ? 0xbf : 0xbe;
	}
	else
	{
		buf[0] = wide ? 0xbf : 0xbe; buf[1] = 0xba; buf[2] = 0xfe; buf[3] = 0xca;
	}
	put32(buf + 4, count_field, big);
	unsigned w = wide ? 32 : 20;
	for (unsigned i = 0; i < n; i++)
	{
		uint8_t* r = buf + 8 + i * w;
		put32(r, a[i].cpu, big);
		put32(r + 4, a[i].sub, big);
		if (wide) { put64(r + 8, a[i].off, big); put64(r + 16, a[i].size, big); put32(r + 24, 12, big); }
		else { put32(r + 8, (uint32_t) a[i].off, big); put32(r + 12, (uint32_t) a[i].size, big); put32(r + 16, 12, big); }
	}
	return 8 + n * w;
}

static enum mldr_fat_result sel(const uint8_t* b, size_t len, uint64_t fsize, const uint32_t* prefs,
		uint32_t forced, struct mldr_fat_slice* out)
{
	return mldr_fat_select(b, len, fsize, prefs, forced, X86_64, X86, out);
}

int main(void)
{
	uint8_t buf[MLDR_FAT_MAX_HEADER + 64];
	struct mldr_fat_slice s;
	const uint32_t nopref[4] = {0};
	const struct arch two[] = { { X86, 3, 0x1000, 0x100 }, { X86_64, 3, 0x2000, 0x200 } };

	for (int big = 0; big <= 1; big++)
		for (int wide = 0; wide <= 1; wide++)
		{
			char name[96];
			size_t n = build(buf, big, wide, 2, two, 2);
			snprintf(name, sizeof name, "big=%d wide=%d: native x86_64 beats x86", big, wide);
			check(sel(buf, n, 0x3000, nopref, 0, &s) == MLDR_FAT_OK && s.cputype == X86_64 &&
					s.offset == 0x2000 && s.size == 0x200 && s.cpusubtype == 3, name);
			snprintf(name, sizeof name, "big=%d wide=%d: magic recognised", big, wide);
			check(mldr_fat_is_magic(buf), name);
		}

	// a 64-bit header can place a slice beyond 4 GiB
	{
		struct arch far[] = { { X86_64, 3, 0x100000000ull, 0x1000 } };
		size_t n = build(buf, 1, 1, 1, far, 1);
		check(sel(buf, n, 0x100001000ull, nopref, 0, &s) == MLDR_FAT_OK && s.offset == 0x100000000ull,
				"fat64 slice above 4 GiB");
		check(sel(buf, n, 0xfffff000ull, nopref, 0, &s) == MLDR_FAT_NO_MATCH,
				"fat64 slice beyond the end of the file is never selected");
	}

	// fallback: only x86 present on an x86_64 host; two x86 slices pick the first
	{
		struct arch x86only[] = { { X86, 3, 0x1000, 0x10 }, { X86, 4, 0x2000, 0x10 } };
		size_t n = build(buf, 1, 0, 2, x86only, 2);
		check(sel(buf, n, 0x3000, nopref, 0, &s) == MLDR_FAT_OK && s.offset == 0x1000, "x86 fallback, first slice");
		struct arch arm[] = { { ARM64, 0, 0x1000, 0x10 } };
		n = build(buf, 1, 0, 1, arm, 1);
		check(sel(buf, n, 0x2000, nopref, 0, &s) == MLDR_FAT_NO_MATCH, "no runnable architecture");
	}

	// an aarch64 host (native arm64, fallback arm) finds nothing to run in an i386-only file; mldr then asks
	// for each guest architecture's slice alone (native = that architecture, no fallback) to find one an
	// external emulator is configured for
	{
		struct arch i386only[] = { { X86, 3, 0x1000, 0x10 } };
		struct arch ppc_i386[] = { { 18, 0, 0x1000, 0x10 }, { X86, 3, 0x2000, 0x10 } };
		struct arch ppc[] = { { 18, 0, 0x1000, 0x10 } };
		size_t n = build(buf, 1, 0, 1, i386only, 1);
		check(mldr_fat_select(buf, n, 0x2000, nopref, 0, ARM64, ARM, &s) == MLDR_FAT_NO_MATCH,
				"aarch64 host: i386-only file has no runnable slice");
		check(mldr_fat_select(buf, n, 0x2000, nopref, 0, X86, 0, &s) == MLDR_FAT_OK && s.cputype == X86 && s.offset == 0x1000,
				"i386 probe finds the i386 slice");
		n = build(buf, 1, 0, 2, ppc_i386, 2);
		check(mldr_fat_select(buf, n, 0x3000, nopref, 0, ARM64, ARM, &s) == MLDR_FAT_NO_MATCH &&
				mldr_fat_select(buf, n, 0x3000, nopref, 0, X86, 0, &s) == MLDR_FAT_OK && s.offset == 0x2000,
				"ppc+i386 file: i386 probe picks the i386 slice");
		n = build(buf, 1, 0, 1, ppc, 1);
		check(mldr_fat_select(buf, n, 0x2000, nopref, 0, X86, 0, &s) == MLDR_FAT_NO_MATCH,
				"i386 probe finds nothing in a ppc-only file");
	}

	// preferences: earliest preference wins, first among equals; forced wins over everything
	{
		struct arch three[] = { { X86_64, 3, 0x1000, 0x10 }, { X86, 3, 0x2000, 0x10 }, { X86, 4, 0x3000, 0x10 } };
		size_t n = build(buf, 1, 0, 3, three, 3);
		const uint32_t prefs[4] = { 0, X86, X86_64, 0 };
		check(sel(buf, n, 0x4000, prefs, 0, &s) == MLDR_FAT_OK && s.cputype == X86 && s.offset == 0x2000, "preference order");
		check(sel(buf, n, 0x4000, prefs, X86_64, &s) == MLDR_FAT_OK && s.cputype == X86_64, "forced architecture");
		check(sel(buf, n, 0x4000, prefs, ARM64, &s) == MLDR_FAT_NO_MATCH, "forced architecture absent");
	}

	// malformed headers
	{
		struct arch ok[] = { { X86_64, 3, 0x1000, 0x10 } };
		size_t n = build(buf, 1, 0, 0xffffffffu, ok, 1);
		check(sel(buf, n, 0x2000, nopref, 0, &s) == MLDR_FAT_MALFORMED, "huge architecture count");
		n = build(buf, 1, 0, MLDR_FAT_MAX_ARCHES + 1, ok, 1);
		check(sel(buf, n, 1u << 20, nopref, 0, &s) == MLDR_FAT_MALFORMED, "count above the cap");
		build(buf, 1, 0, 5, ok, 1);
		check(sel(buf, 8 + 20, 8 + 20, nopref, 0, &s) == MLDR_FAT_MALFORMED, "table longer than the file");
		check(sel(buf, 6, 6, nopref, 0, &s) == MLDR_FAT_MALFORMED, "file shorter than the header");
		check(sel(buf, 3, 3, nopref, 0, &s) == MLDR_FAT_NOT_FAT, "fewer than four bytes");
		uint8_t notfat[16] = { 0xcf, 0xfa, 0xed, 0xfe };
		check(sel(notfat, 16, 16, nopref, 0, &s) == MLDR_FAT_NOT_FAT, "thin Mach-O is not fat");

		struct arch bad[] = { { X86_64, 3, 0x1000, 0 } };
		n = build(buf, 1, 0, 1, bad, 1);
		check(sel(buf, n, 0x2000, nopref, 0, &s) == MLDR_FAT_NO_MATCH, "empty slice");
		struct arch intable[] = { { X86_64, 3, 4, 0x10 } };
		n = build(buf, 1, 0, 1, intable, 1);
		check(sel(buf, n, 0x2000, nopref, 0, &s) == MLDR_FAT_NO_MATCH, "slice inside the header");
		struct arch past[] = { { X86_64, 3, 0x1000, 0x2000 } };
		n = build(buf, 1, 0, 1, past, 1);
		check(sel(buf, n, 0x2000, nopref, 0, &s) == MLDR_FAT_NO_MATCH, "slice running past the end");
		struct arch wrap[] = { { X86_64, 3, 0xfffffffffffff000ull, 0x2000 } };
		n = build(buf, 1, 1, 1, wrap, 1);
		check(sel(buf, n, 0x2000, nopref, 0, &s) == MLDR_FAT_NO_MATCH, "offset plus size wraps");

		// a bad record does not hide a good one
		struct arch mixed[] = { { X86_64, 3, 0x1000, 0x2000 }, { X86, 3, 0x1000, 0x100 } };
		n = build(buf, 1, 0, 2, mixed, 2);
		check(sel(buf, n, 0x2000, nopref, 0, &s) == MLDR_FAT_OK && s.cputype == X86, "invalid record skipped, valid one used");

		// output untouched on failure
		s.offset = 0x1234; s.size = 0x5678;
		n = build(buf, 1, 0, 0xffffffffu, ok, 1);
		sel(buf, n, 0x2000, nopref, 0, &s);
		check(s.offset == 0x1234 && s.size == 0x5678, "output untouched on error");
	}

	{
		const uint32_t arm64_fb[2] = { X86_64, X86 };
		struct arch ppc_i386[] = { { PPC, 0, 0x1000, 0x10 }, { X86, 3, 0x2000, 0x10 }, { X86, 4, 0x3000, 0x10 } };
		size_t n = build(buf, 1, 0, 3, ppc_i386, 3);
		check(mldr_fat_select_chain(buf, n, 0x4000, nopref, 0, ARM64, arm64_fb, 2, &s) == MLDR_FAT_OK &&
			s.cputype == X86 && s.offset == 0x2000, "aarch64 fallback chain picks first x86 in [ppc, i386, i386]");

		struct arch i386_x86_64[] = { { X86, 3, 0x1000, 0x10 }, { X86_64, 3, 0x2000, 0x10 }, { X86_64, 8, 0x3000, 0x10 } };
		n = build(buf, 1, 0, 3, i386_x86_64, 3);
		check(mldr_fat_select_chain(buf, n, 0x4000, nopref, 0, ARM64, arm64_fb, 2, &s) == MLDR_FAT_OK &&
			s.cputype == X86_64 && s.offset == 0x2000, "aarch64 fallback chain prefers first x86_64 over earlier i386");

		const uint32_t pref_i386[4] = { X86, 0, 0, 0 };
		check(mldr_fat_select_chain(buf, n, 0x4000, pref_i386, 0, ARM64, arm64_fb, 2, &s) == MLDR_FAT_OK &&
			s.cputype == X86 && s.offset == 0x1000, "bprefs overrides fallback chain order");

		struct arch arm32_i386[] = { { ARM, 9, 0x1000, 0x10 }, { X86, 3, 0x2000, 0x10 } };
		n = build(buf, 1, 0, 2, arm32_i386, 2);
		check(mldr_fat_select_chain(buf, n, 0x3000, nopref, 0, ARM64, arm64_fb, 2, &s) == MLDR_FAT_OK &&
			s.cputype == X86 && s.offset == 0x2000, "aarch64 fallback chain skips arm32 and selects i386");

		struct arch all_three[] = { { X86, 3, 0x1000, 0x10 }, { X86_64, 3, 0x2000, 0x10 }, { ARM64, 0, 0x3000, 0x10 } };
		n = build(buf, 1, 0, 3, all_three, 3);
		check(mldr_fat_select_chain(buf, n, 0x4000, nopref, 0, ARM64, arm64_fb, 2, &s) == MLDR_FAT_OK &&
			s.cputype == ARM64 && s.offset == 0x3000, "native arm64 beats both fallbacks");
	}

	// the strict (macOS launcher) policy: first row of the cputype, every defect is an error
	{
		const uint64_t pg = 0x4000;
		const struct arch good[] = { { X86, 3, 0x4000, 0x100 }, { ARM64, 0, 0x8000, 0x200 }, { ARM64, 1, 0xc000, 0x10 } };
		for (int big = 0; big <= 1; big++)
			for (int wide = 0; wide <= 1; wide++)
			{
				char name[96];
				size_t n = build(buf, big, wide, 3, good, 3);
				snprintf(name, sizeof name, "strict big=%d wide=%d: first row of the cputype", big, wide);
				check(mldr_fat_find_strict(buf, n, 0x10000, ARM64, pg, &s) == MLDR_FAT_STRICT_OK &&
						s.offset == 0x8000 && s.size == 0x200 && s.cputype == ARM64 && s.cpusubtype == 0, name);
			}

		size_t n = build(buf, 1, 0, 3, good, 3);
		check(mldr_fat_find_strict(buf, n, 0x10000, PPC, pg, &s) == MLDR_FAT_STRICT_NO_MATCH, "strict: no row for the cputype");
		check(mldr_fat_find_strict(buf, n, 0x10000, ARM64, pg, NULL) == MLDR_FAT_STRICT_OK, "strict: out may be NULL");
		check(mldr_fat_find_strict(buf, 3, 0x10000, ARM64, pg, &s) == MLDR_FAT_STRICT_THIN, "strict: fewer than 4 bytes is thin");
		check(mldr_fat_find_strict(buf, 7, 0x10000, ARM64, pg, &s) == MLDR_FAT_STRICT_BAD_HEADER, "strict: magic without a count");
		check(mldr_fat_find_strict(buf, n - 1, 0x10000, ARM64, pg, &s) == MLDR_FAT_STRICT_BAD_HEADER,
				"strict: table longer than the bytes given");
		check(mldr_fat_find_strict(buf, n, 8 + 3 * 20 - 1, ARM64, pg, &s) == MLDR_FAT_STRICT_BAD_HEADER,
				"strict: table longer than the file");
		uint8_t macho[8] = { 0xcf, 0xfa, 0xed, 0xfe, 0, 0, 0, 0 };
		check(mldr_fat_find_strict(macho, 8, 8, ARM64, pg, &s) == MLDR_FAT_STRICT_THIN, "strict: thin Mach-O");

		n = build(buf, 1, 0, 0, good, 0);
		check(mldr_fat_find_strict(buf, n, 0x10000, ARM64, pg, &s) == MLDR_FAT_STRICT_BAD_HEADER, "strict: zero architectures");
		n = build(buf, 1, 0, MLDR_FAT_MAX_ARCHES + 1, good, 0);
		check(mldr_fat_find_strict(buf, sizeof buf, 0x10000, ARM64, pg, &s) == MLDR_FAT_STRICT_BAD_HEADER,
				"strict: more than 64 architectures");
		{
			struct arch rows[MLDR_FAT_MAX_ARCHES];
			for (unsigned i = 0; i < MLDR_FAT_MAX_ARCHES; i++)
			{
				rows[i].cpu = i + 1 == MLDR_FAT_MAX_ARCHES ? ARM64 : X86;
				rows[i].sub = 0; rows[i].off = 0x10000; rows[i].size = 0x10;
			}
			n = build(buf, 1, 1, MLDR_FAT_MAX_ARCHES, rows, MLDR_FAT_MAX_ARCHES);
			check(mldr_fat_find_strict(buf, n, 0x20000, ARM64, pg, &s) == MLDR_FAT_STRICT_OK && s.offset == 0x10000,
					"strict: exactly 64 wide rows");
		}

		// a defective first row is fatal even when a later row of the same cputype is fine
		struct arch bad[][2] = {
			{ { ARM64, 0, 0x4000, 0 },          { ARM64, 0, 0x8000, 0x10 } },
			{ { ARM64, 0, 0x20, 0x10 },         { ARM64, 0, 0x8000, 0x10 } },
			{ { ARM64, 0, 0x11000, 0x10 },      { ARM64, 0, 0x8000, 0x10 } },
			{ { ARM64, 0, 0x8000, 0x9000 },     { ARM64, 0, 0x8000, 0x10 } },
			{ { ARM64, 0, 0x4001, 0x10 },       { ARM64, 0, 0x8000, 0x10 } },
			{ { ARM64, 0, 0xfffffffffffff000ull, 0x2000 }, { ARM64, 0, 0x8000, 0x10 } },
		};
		const enum mldr_fat_strict want[] = { MLDR_FAT_STRICT_EMPTY, MLDR_FAT_STRICT_IN_TABLE, MLDR_FAT_STRICT_PAST_EOF,
			MLDR_FAT_STRICT_SIZE_PAST_EOF, MLDR_FAT_STRICT_UNALIGNED, MLDR_FAT_STRICT_PAST_EOF };
		const char* const names[] = { "empty slice", "offset inside the table", "offset past EOF", "size past EOF",
			"unaligned offset", "offset near 2^64" };
		for (unsigned i = 0; i < 6; i++)
		{
			char name[96];
			s.offset = 0x1234;
			n = build(buf, 1, 1, 2, bad[i], 2);
			snprintf(name, sizeof name, "strict: %s is fatal, later row not used, out untouched", names[i]);
			check(mldr_fat_find_strict(buf, n, 0x10000, ARM64, pg, &s) == want[i] && s.offset == 0x1234, name);
		}
		// the matched row's subtype is reported, and 64-bit rows are 32 bytes wide in the table-size checks
		{
			struct arch sub[] = { { ARM64, 5, 0x4000, 0x10 } };
			n = build(buf, 1, 0, 1, sub, 1);
			check(mldr_fat_find_strict(buf, n, 0x8000, ARM64, pg, &s) == MLDR_FAT_STRICT_OK && s.cpusubtype == 5,
					"strict: cpusubtype of the matched row");
			struct arch w2[] = { { X86, 0, 0x4000, 0x10 }, { ARM64, 0, 0x4000, 0x10 } };
			n = build(buf, 1, 1, 2, w2, 2); // table ends at 72
			check(mldr_fat_find_strict(buf, n, 60, ARM64, pg, &s) == MLDR_FAT_STRICT_BAD_HEADER,
					"strict: 64-bit table longer than the file (but 20-byte rows would fit)");
			check(mldr_fat_find_strict(buf, 60, 0x8000, ARM64, pg, &s) == MLDR_FAT_STRICT_BAD_HEADER,
					"strict: 64-bit table longer than the bytes given (but 20-byte rows would fit)");
		}
		// exact-size heap buffers so a sanitizer sees any read past `len`
		for (size_t len = 4; len < 8; len++)
		{
			uint8_t* h = malloc(len);
			memcpy(h, "\xca\xfe\xba\xbe\0\0\0\1", len);
			char name[64];
			snprintf(name, sizeof name, "strict: %zu-byte header is bad, not read past", len);
			check(mldr_fat_find_strict(h, len, 0x10000, ARM64, pg, &s) == (len < 8 ? MLDR_FAT_STRICT_BAD_HEADER : MLDR_FAT_STRICT_OK), name);
			free(h);
		}
		// exact boundaries (page 1: no alignment)
		{
			struct arch b1[] = { { ARM64, 0, 28, 0x10 } };      // starts right after the table, 20+8
			n = build(buf, 1, 0, 1, b1, 1);
			check(mldr_fat_find_strict(buf, n, 28 + 0x10, ARM64, 1, &s) == MLDR_FAT_STRICT_OK && s.offset == 28,
					"strict: slice from the end of the table to the end of the file");
			check(mldr_fat_find_strict(buf, n, 28 + 0x10 - 1, ARM64, 1, &s) == MLDR_FAT_STRICT_SIZE_PAST_EOF,
					"strict: slice one byte past the end of the file");
			check(mldr_fat_find_strict(buf, n, 28, ARM64, 1, &s) == MLDR_FAT_STRICT_SIZE_PAST_EOF,
					"strict: nonempty slice at the end of the file");
			check(mldr_fat_find_strict(buf, n, 28 - 1, ARM64, 1, &s) == MLDR_FAT_STRICT_BAD_HEADER,
					"strict: table one byte longer than the file");
			struct arch b2[] = { { ARM64, 0, 27, 0x10 } };
			n = build(buf, 1, 0, 1, b2, 1);
			check(mldr_fat_find_strict(buf, n, 100, ARM64, 1, &s) == MLDR_FAT_STRICT_IN_TABLE, "strict: offset one byte inside the table");
			struct arch b3[] = { { ARM64, 0, 101, 0x10 } };
			n = build(buf, 1, 0, 1, b3, 1);
			check(mldr_fat_find_strict(buf, n, 100, ARM64, 1, &s) == MLDR_FAT_STRICT_PAST_EOF, "strict: offset one byte past the file");
		}

		// a bad row of another cputype is ignored
		struct arch other_bad[] = { { X86, 0, 0x20, 0 }, { ARM64, 0, 0x8000, 0x10 } };
		n = build(buf, 1, 0, 2, other_bad, 2);
		check(mldr_fat_find_strict(buf, n, 0x10000, ARM64, pg, &s) == MLDR_FAT_STRICT_OK && s.offset == 0x8000,
				"strict: a defective row of another cputype is ignored");
		// the lenient selector still skips what the strict one refuses
		struct arch skip[] = { { ARM64, 0, 0x20, 0x10 }, { ARM64, 0, 0x8000, 0x10 } };
		n = build(buf, 1, 0, 2, skip, 2);
		check(mldr_fat_select(buf, n, 0x10000, nopref, 0, ARM64, 0, &s) == MLDR_FAT_OK && s.offset == 0x8000 &&
				mldr_fat_find_strict(buf, n, 0x10000, ARM64, pg, &s) == MLDR_FAT_STRICT_IN_TABLE,
				"mldr_fat_select skips a bad row, strict refuses it");
	}

	return failures ? 1 : 0;
}
