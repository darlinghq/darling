// SPDX-License-Identifier: GPL-3.0-only
#include "dmac_pick.h"
#include "fat_slice.h"
#include <stdio.h>
#include <string.h>

static int bad;
static void w32(uint8_t *p, uint32_t v, int big)
{
	for (int i = 0; i < 4; i++) p[big ? 3 - i : i] = v >> (8 * i);
}

/* A thin Mach-O header of the given cputype, byte order and magic width. */
static void thin(uint8_t *b, uint32_t ct, int big, int wide)
{
	memset(b, 0, 32);
	w32(b, wide ? 0xfeedfacfu : 0xfeedfaceu, big);
	w32(b + 4, ct, big);
}

struct fatrow { uint32_t ct, off, size; };

/* A fat file in `f` (size n): rows in order, each slice header thin(row ct) unless hdrct overrides it. */
static size_t mkfat(uint8_t *f, size_t n, const struct fatrow *r, int cnt, int big, int wide, const uint32_t *hdrct)
{
	memset(f, 0, n);
	w32(f, wide ? 0xcafebabfu : 0xcafebabeu, 1);
	w32(f + 4, cnt, 1);
	if (!big) { w32(f, wide ? 0xbfbafecau : 0xbebafecau, 1); w32(f + 4, cnt, 0); }
	for (int i = 0; i < cnt; i++) {
		uint8_t *p = f + 8 + i * (wide ? 32 : 20);
		w32(p, r[i].ct, big); w32(p + (wide ? 12 : 8), r[i].off, big);
		w32(p + (wide ? 20 : 12), r[i].size, big);
		if (r[i].off >= 0x100 && r[i].off + 32 <= n && r[i].size) {
			uint32_t ct = hdrct ? hdrct[i] : r[i].ct;
			int pb = ct == 18, pw = (ct & 0x01000000u) != 0;
			thin(f + r[i].off, ct, pb, pw);
		}
	}
	return n;
}

/* The driver's two calls, the first bytes then the chosen slice's own bytes. */
static int run_on(enum dmac_arch native, const uint8_t *f, size_t n, enum dmac_arch forced, struct dmac_choice *c)
{
	int rc = dmac_pick(f, n < MLDR_FAT_MAX_HEADER ? n : MLDR_FAT_MAX_HEADER, n, native, forced, c);
	if (rc == 0 && c->offset) rc = dmac_check_slice(c, f + c->offset, n - c->offset);
	return rc;
}

static int run(const uint8_t *f, size_t n, enum dmac_arch forced, struct dmac_choice *c) { return run_on(DMAC_ARM64, f, n, forced, c); }

static void expect(const char *name, int rc, int want, const struct dmac_choice *c, enum dmac_arch arch, const char *msg)
{
	int ok = rc == want && (rc || c->arch == arch) && (!msg || strstr(c->msg, msg));
	printf("%s %s (rc=%d arch=%s msg=%s)\n", ok ? "ok:" : "FAIL:", name, rc, dmac_arch_name(c->arch), c->msg);
	if (!ok) bad++;
}

/* The engine for guest on a host that runs `native` in-process: its path and --mode, or none. */
static void engine(enum dmac_arch native, enum dmac_arch guest, const char *path, const char *mode, int launcher)
{
	const struct dmac_engine *e = dmac_engine_for(native, guest);
	int ok = path ? e && !strcmp(e->path, path) && !strcmp(e->mode ? e->mode : "", mode) && (e->dyld != NULL) == launcher : !e;
	printf("%s %s guest on %s host: %s\n", ok ? "ok:" : "FAIL:", dmac_arch_name(guest), dmac_arch_name(native), e ? e->path : "no engine");
	if (!ok) bad++;
}

#define THIN(name, ct, big, wide, forced, want, arch, msg) do { uint8_t b[32]; struct dmac_choice c; \
	thin(b, ct, big, wide); expect(name, run(b, 32, forced, &c), want, &c, arch, msg); } while (0)
#define A DMAC_ARM64
#define X DMAC_X86_64
#define I DMAC_I386
#define P DMAC_PPC

int main(void)
{
	static uint8_t f[0x10000];
	struct dmac_choice c;
	THIN("thin arm64", 0x0100000c, 0, 1, 0, 0, A, 0);
	THIN("thin x86_64", 0x01000007, 0, 1, 0, 0, X, 0);
	THIN("thin i386", 7, 0, 0, 0, 0, I, 0);
	THIN("thin ppc", 18, 1, 0, 0, 0, P, 0);
	THIN("arm64 with a 32-bit magic", 0x0100000c, 0, 0, 0, 66, 0, "wrong byte order");
	THIN("x86_64 with a 32-bit magic", 0x01000007, 0, 0, 0, 66, 0, "wrong byte order");
	THIN("i386 with a 64-bit magic", 7, 0, 1, 0, 66, 0, "wrong byte order");
	THIN("i386 big-endian", 7, 1, 0, 0, 66, 0, "wrong byte order");
	THIN("ppc little-endian", 18, 0, 0, 0, 66, 0, "wrong byte order");
	THIN("ppc with a 64-bit magic", 18, 1, 1, 0, 66, 0, "wrong byte order");
	THIN("arm64 big-endian", 0x0100000c, 1, 1, 0, 66, 0, "wrong byte order");
	THIN("68k", 6, 1, 0, 0, 65, 0, "68k");
	THIN("ppc64", 0x01000012, 1, 1, 0, 65, 0, "ppc64");
	THIN("cputype 99", 99, 0, 0, 0, 65, 0, "unsupported cputype 0x63");
	THIN("forced arch matches", 7, 0, 0, I, 0, I, 0);
	THIN("forced arch differs", 7, 0, 0, P, 65, 0, "--arch asked for ppc");
	{ uint8_t b[32] = "Joy!"; expect("PEF", run(b, 32, 0, &c), 65, &c, 0, "PEF"); }
	{ uint8_t b[32] = "\x7f" "ELF"; expect("ELF", run(b, 32, 0, &c), 65, &c, 0, "ELF"); }
	{ uint8_t b[32] = "#!/bin/sh\n"; expect("script", run(b, 32, 0, &c), 65, &c, 0, "script"); }
	{ uint8_t b[32] = "hello world, not macho"; expect("garbage", run(b, 32, 0, &c), 65, &c, 0, "not a Mach-O"); }
	{ uint8_t b[32]; thin(b, 18, 1, 0);
	  static const size_t cut[] = { 0, 3, 4, 7, 27 };
	  for (size_t i = 0; i < sizeof cut / sizeof *cut; i++) { char n[40]; snprintf(n, sizeof n, "truncated at %zu", cut[i]);
		expect(n, run(b, cut[i], 0, &c), 66, &c, 0, "truncated"); } }
	{ uint8_t b[32]; thin(b, 0x0100000c, 0, 1); expect("64-bit header cut at 31", run(b, 31, 0, &c), 66, &c, 0, "truncated"); }

	struct fatrow ax[] = { { 0x0100000c, 0x8000, 64 }, { 0x01000007, 0x9000, 64 } };
	mkfat(f, 0xa000, ax, 2, 1, 0, 0);
	expect("fat arm64+x86_64 picks arm64", run(f, 0xa000, 0, &c), 0, &c, A, 0);
	expect("forced x86_64 in fat", run(f, 0xa000, X, &c), 0, &c, X, 0);
	expect("forced ppc in fat without ppc", run(f, 0xa000, P, &c), 65, &c, 0, "--arch ppc");
	mkfat(f, 0xa000, ax, 2, 1, 1, 0);
	expect("fat 64-bit rows", run(f, 0xa000, 0, &c), 0, &c, A, 0);
	mkfat(f, 0xa000, ax, 2, 0, 0, 0);
	expect("fat little-endian magic", run(f, 0xa000, 0, &c), 0, &c, A, 0);
	struct fatrow xp[] = { { 18, 0x1000, 64 }, { 0x01000007, 0x2000, 64 } };
	mkfat(f, 0x3000, xp, 2, 1, 0, 0);
	expect("fat x86_64+ppc picks x86_64", run(f, 0x3000, 0, &c), 0, &c, X, 0);
	struct fatrow pp[] = { { 18, 0x1000, 64 } };
	mkfat(f, 0x2000, pp, 1, 1, 0, 0);
	expect("fat ppc only", run(f, 0x2000, 0, &c), 0, &c, P, 0);
	struct fatrow k[] = { { 6, 0x1000, 64 }, { 0x01000012, 0x2000, 64 } };
	mkfat(f, 0x3000, k, 2, 1, 0, 0);
	expect("fat with no runnable slice", run(f, 0x3000, 0, &c), 65, &c, 0, "no runnable slice");

	/* An x86_64 host: its own slice first, then the table order. */
	mkfat(f, 0xa000, ax, 2, 1, 0, 0);
	expect("x86_64 host: fat arm64+x86_64 picks x86_64", run_on(X, f, 0xa000, 0, &c), 0, &c, X, 0);
	expect("x86_64 host: forced arm64", run_on(X, f, 0xa000, A, &c), 0, &c, A, 0);
	struct fatrow ip[] = { { 18, 0x1000, 64 }, { 7, 0x2000, 64 } };
	mkfat(f, 0x3000, ip, 2, 1, 0, 0);
	expect("x86_64 host: no native slice, i386 before ppc", run_on(X, f, 0x3000, 0, &c), 0, &c, I, 0);

	if (dmac_engine_for(X, X)->build || dmac_engine_for(X, P)->build || !dmac_engine_for(A, A)->build || !dmac_engine_for(A, P)->build) {
		printf("FAIL: build command named where no script builds the engine, or missing where one does\n"); bad++;
	}
	engine(A, A, "dyld/out/test/launch", "", 1);
	engine(A, X, "fex/fex_host", "x86_64", 0);
	engine(A, I, "fex/fex_host", "i386", 0);
	engine(A, P, "ppc/build/ppcg_host", "", 0);
	engine(X, X, "dyld/out/test/launch", "", 1);
	engine(X, P, "ppc/build/ppcg_host", "", 0);
	engine(X, A, NULL, NULL, 0);
	engine(X, I, NULL, NULL, 0);

	struct fatrow d[2] = { { 0x0100000c, 0x8000, 0 }, { 0x01000007, 0x9000, 64 } };
	mkfat(f, 0xa000, d, 2, 1, 0, 0);
	expect("defective arm64 row is not skipped for x86_64", run(f, 0xa000, 0, &c), 66, &c, 0, "arm64 row: fat slice empty");
	d[0] = (struct fatrow){ 0x0100000c, 0x10, 64 };
	mkfat(f, 0xa000, d, 2, 1, 0, 0);
	expect("offset inside the table", run(f, 0xa000, 0, &c), 66, &c, 0, "inside the table");
	d[0] = (struct fatrow){ 0x0100000c, 0xc000, 64 };
	mkfat(f, 0xa000, d, 2, 1, 0, 0);
	expect("offset past EOF", run(f, 0xa000, 0, &c), 66, &c, 0, "beyond end of file");
	d[0] = (struct fatrow){ 0x0100000c, 0x8000, 0xb000 };
	mkfat(f, 0xa000, d, 2, 1, 0, 0);
	expect("size past EOF", run(f, 0xa000, 0, &c), 66, &c, 0, "size beyond");
	d[0] = (struct fatrow){ 0x0100000c, 0x8100, 64 };
	mkfat(f, 0xa000, d, 2, 1, 0, 0);
	expect("unaligned offset", run(f, 0xa000, 0, &c), 66, &c, 0, "unaligned");
	d[0] = (struct fatrow){ 0x0100000c, 0xc000, 64 };
	mkfat(f, 0x10000, d, 1, 1, 0, 0);
	expect("arm64 slice on an odd 16 KiB boundary", run(f, 0x10000, 0, &c), 0, &c, A, 0);
	d[0] = (struct fatrow){ 0x0100000c, 0xa000, 64 };
	mkfat(f, 0x10000, d, 1, 1, 0, 0);
	expect("arm64 slice on an 8 KiB boundary only", run(f, 0x10000, 0, &c), 66, &c, 0, "unaligned");
	mkfat(f, 0xa000, ax, 2, 1, 0, 0);
	w32(f + 4, 65, 1);
	expect("65 architectures", run(f, 0xa000, 0, &c), 66, &c, 0, "bad fat header");
	mkfat(f, 0xa000, ax, 2, 1, 0, 0);
	expect("fat cut inside the table", run(f, 12, 0, &c), 66, &c, 0, "bad fat header");

	/* The arm64 row points at a slice whose own header is x86_64: never launch it as arm64. */
	static const uint32_t swapped[] = { 0x01000007, 0x01000007 };
	mkfat(f, 0xa000, ax, 2, 1, 0, swapped);
	expect("arm64 row with an x86_64 slice header", run(f, 0xa000, 0, &c), 66, &c, 0, "not a valid arm64 header");
	return bad ? 1 : 0;
}
