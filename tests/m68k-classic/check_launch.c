/* SPDX-License-Identifier: GPL-3.0-only */
/* End-to-end host check of LaunchCFMApp's classic 68k hand-off (plan task L5, first half): cfm_main linked with the real
   classic_launch, over cfm_host_posix (mmap below 4 GiB) and a stand-in CarbonCore that parses real Macintosh resource files
   (Inside Macintosh: More Macintosh Toolbox, "Format of a Resource File") into guest-address handles. Driven on the M1 fixture
   (tests/m68k-classic/m1) and on tests/ppc-cfm's PEF fixtures. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../../src/frameworks/Carbon/LaunchCFMApp/cfm_host_posix.h"
#include "../../src/frameworks/Carbon/LaunchCFMApp/cfm_initblock.h"
#include "../../src/frameworks/Carbon/LaunchCFMApp/cfm_main.h"
#include "../ppc-cfm/cfm_low_probe.h"
#include "../ppc-cfm/cfm_tmp.h"
#include "classic_files.h"
#include "classic_gestalt.h"
#include "classic_launch.h"
#include "classic_test.h"
#include "../ppc-cfm/fixture.h"
#ifdef CFM68K_GEN_DIR
#include "cfm68k_fixture_test.h"
#include "classic_cfm68k_load.h"
#include "classic_mm.h"
#endif

/* classic_mm.c (linked through classic_launch) has generated Appearance wrappers that find Darling's functions here; this test serves none of
   them. Outside the #ifdef: the Classic directory's own build links classic_mm.c without the fixture too. */
void (*classic_glue_import(const char *name))(void)
{
	(void)name;
	return NULL;
}

enum { HIGH_HINT = 0x40000000u, LOW_HINT = 0x00200000u, HINT_STEP = 0x01000000u, ARENA_BYTES = 0x40000u, MAX_BLOCKS = 64,
	MAX_MAP_RES = 16, MAX_RES_FILES = 8 };

static struct cfm_posix posix_state;
static int windowed;  /* each host has a window of its own, which stays: a launch may be freed after the next host is made */
static unsigned pef_calls;
static const uint8_t *init_block;  /* the initializer's block: the host's address, which in a window is not the guest address it was given */
static uint32_t init_guest;
static uint32_t fake_pef_call(uint32_t tvect, uint32_t arg)
{
	(void)tvect;
	if (pef_calls++ == 0)
		init_block = cfm_posix_guest_to_host(&posix_state, init_guest = arg);
	return 0;
}
static int fake_open_lib(void *ctx, const char *p) { (void)ctx; return !strcmp(p, "/usr/lib/libSystem.B.dylib"); }
static int fake_lookup(void *ctx, const char *p, const char *n, uint32_t *a) { (void)ctx; (void)p; *a = 0x5000; return !strcmp(n, "write"); }

struct cc_block { void *key; int32_t size; int locked; };
struct cc_res { uint32_t type; int16_t id; void **handle; };
struct cc_rfile { int open; int16_t ref; unsigned nres; struct cc_res res[MAX_MAP_RES]; };

/* Stand-in CarbonCore in guest memory: at host addresses below 4 GiB, or in a window of cfm_host_posix (classic_glue_env.base) */
static struct {
	uint8_t *arena, res_load;
	uint32_t used;
	int16_t mem_err, res_err, cur_res, next_ref;
	struct cc_block blocks[MAX_BLOCKS];
	struct cc_rfile files[MAX_RES_FILES];
	unsigned nblocks, open_files;
	char xattr_path[TMP_PATH];
	const uint8_t *xattr_data;
	size_t xattr_len;
	const char *hide_routine;
	void *force_ptr, *last_freed;
	unsigned ptrs_freed;
} cc;

static void *arena_take(uint32_t n)
{
	uint32_t aligned = (n + 7u) & ~7u;
	void *p = cc.arena && aligned <= ARENA_BYTES - cc.used ? cc.arena + cc.used : NULL;
	if (p) cc.used += aligned;
	return p;
}
static struct cc_block *find_block(void *key)
{
	for (unsigned i = 0; i < cc.nblocks; i++) if (cc.blocks[i].key == key) return &cc.blocks[i];
	return NULL;
}
static struct cc_rfile *find_rfile(int16_t ref)
{
	for (unsigned i = 0; i < MAX_RES_FILES; i++) if (cc.files[i].open && cc.files[i].ref == ref) return &cc.files[i];
	return NULL;
}
static int16_t cc_MemError(void) { return cc.mem_err; }
static void cc_LMSetMemErr(int16_t e) { cc.mem_err = e; }
static int16_t cc_ResError(void) { return cc.res_err; }
static void cc_LMSetResErr(int16_t e) { cc.res_err = e; }
static int16_t cc_CurResFile(void) { return cc.cur_res; }
static void cc_UseResFile(int16_t r)
{
	if (r == -1 || find_rfile(r)) { cc.cur_res = r; cc.res_err = 0; }
	else cc.res_err = -193;
}
static void cc_CloseResFile(int16_t r)
{
	struct cc_rfile *rf = find_rfile(r);
	if (cc.cur_res == r) cc.cur_res = -1;
	if (rf) { rf->open = 0; cc.open_files--; cc.res_err = 0; }
	else cc.res_err = -193;
}
static void cc_SetResLoad(uint8_t l) { cc.res_load = l != 0; }
static uint8_t cc_LMGetResLoad(void) { return cc.res_load; }
static void cc_Dispose(void *p) { (void)p; cc.mem_err = 0; }
static void cc_DisposePtr(void *p) { cc.last_freed = p; cc.ptrs_freed++; cc_Dispose(p); }
static void cc_ReleaseResource(void *h) { (void)h; }
static int32_t cc_GetHandleSize(void *h) { struct cc_block *b = find_block(h); return b ? b->size : -1; }
static void cc_SetHandleSize(void *h, int32_t n) { struct cc_block *b = find_block(h); if (b) { b->size = n; cc.mem_err = 0; } else cc.mem_err = -108; }
static void cc_HLock(void *h) { struct cc_block *b = find_block(h); if (b) b->locked = 1; }
static void cc_HUnlock(void *h) { struct cc_block *b = find_block(h); if (b) b->locked = 0; }
static void *cc_alloc(int32_t n, int clear, int handle)
{
	if (cc.force_ptr) { void *p = cc.force_ptr; cc.force_ptr = NULL; cc.mem_err = 0; return p; }
	uint32_t bytes = (uint32_t)(n > 0 ? n : 1);
	void **mp = n >= 0 && cc.nblocks < MAX_BLOCKS && handle ? arena_take((uint32_t)sizeof(void *)) : NULL;
	void *d = n >= 0 && cc.nblocks < MAX_BLOCKS && (!handle || mp) ? arena_take(bytes) : NULL;
	if (!d) { cc.mem_err = -108; return NULL; }
	if (clear) memset(d, 0, bytes);
	if (handle) *mp = d;
	cc.blocks[cc.nblocks++] = (struct cc_block){ handle ? (void *)mp : d, n, 0 };
	cc.mem_err = 0;
	return handle ? (void *)mp : d;
}
static void *cc_NewPtr(int32_t n) { return cc_alloc(n, 0, 0); }
static void *cc_NewPtrClear(int32_t n) { return cc_alloc(n, 1, 0); }
static void *cc_NewHandle(int32_t n) { return cc_alloc(n, 0, 1); }
static void *cc_NewHandleClear(int32_t n) { return cc_alloc(n, 1, 1); }
/* Mirrors Darling's Resources.cpp Get1Resource: sets resNotFound (-192) on miss, leaves g_lastError untouched on hit. */
static void **cc_Get1Resource(uint32_t type, int16_t id)
{
	struct cc_rfile *rf = find_rfile(cc.cur_res);
	if (!rf) { cc.res_err = -193; return NULL; }
	for (unsigned i = 0; i < rf->nres; i++)
		if (rf->res[i].type == type && rf->res[i].id == id) return rf->res[i].handle;
	cc.res_err = -192;
	return NULL;
}

static int16_t cc_Count1Resources(uint32_t type)
{
	struct cc_rfile *rf = find_rfile(cc.cur_res);
	int16_t count = 0;

	if (rf)
		for (unsigned i = 0; i < rf->nres; i++)
			count += rf->res[i].type == type;
	return count;
}

/* A synthetic data fork with a classic file specification. Both APIs receive host pointers. */
static const char *disk_path;
static const uint8_t disk_spec[70] = { 0xff, 0x9c, 0, 0, 0, 2, 8, 'e', 'm', 'b', 'e', 'd', 'd', 'e', 'd' };

static int32_t make_ref(const uint8_t *path, void *ref, uint8_t *directory)
{
	(void)directory;
	if (!disk_path || strcmp(disk_path, (const char *)path))
		return -43;
	memset(ref, 0x5a, 80);
	return 0;
}

static int32_t catalog(const void *ref, uint32_t which, void *info, void *name, void *spec, void *parent)
{
	if (((const uint8_t *)ref)[79] != 0x5a || which || info || name || !spec || parent)
		return -50;
	memcpy(spec, disk_spec, sizeof disk_spec);
	return 0;
}

static cfm_routine fake_find_routine(void *ctx, const char *name)
{
	static const struct { const char *n; cfm_routine fn; } tab[] = {
		{ "FSPathMakeRef", (cfm_routine)make_ref }, { "FSGetCatalogInfo", (cfm_routine)catalog },
		{ "MemError", (cfm_routine)cc_MemError }, { "LMSetMemErr", (cfm_routine)cc_LMSetMemErr }, { "ResError", (cfm_routine)cc_ResError },
		{ "LMSetResErr", (cfm_routine)cc_LMSetResErr }, { "CurResFile", (cfm_routine)cc_CurResFile }, { "UseResFile", (cfm_routine)cc_UseResFile },
		{ "CloseResFile", (cfm_routine)cc_CloseResFile }, { "SetResLoad", (cfm_routine)cc_SetResLoad }, { "LMGetResLoad", (cfm_routine)cc_LMGetResLoad },
		{ "NewHandle", (cfm_routine)cc_NewHandle }, { "NewHandleClear", (cfm_routine)cc_NewHandleClear }, { "NewPtr", (cfm_routine)cc_NewPtr },
		{ "NewPtrClear", (cfm_routine)cc_NewPtrClear }, { "DisposeHandle", (cfm_routine)cc_Dispose }, { "DisposePtr", (cfm_routine)cc_DisposePtr },
		{ "SetHandleSize", (cfm_routine)cc_SetHandleSize }, { "GetHandleSize", (cfm_routine)cc_GetHandleSize },
		{ "ReleaseResource", (cfm_routine)cc_ReleaseResource }, { "Get1Resource", (cfm_routine)cc_Get1Resource },
		{ "Count1Resources", (cfm_routine)cc_Count1Resources },
		{ "HLock", (cfm_routine)cc_HLock }, { "HUnlock", (cfm_routine)cc_HUnlock },
	};
	(void)ctx;
	if (cc.hide_routine && !strcmp(name, cc.hide_routine)) return NULL;
	for (size_t i = 0; i < sizeof tab / sizeof tab[0]; i++) if (!strcmp(name, tab[i].n)) return tab[i].fn;
	return NULL;
}

static int parse_rsrc_bytes(const uint8_t *m, size_t len)
{
	struct cc_rfile *slot = NULL;
	for (unsigned i = 0; i < MAX_RES_FILES; i++) if (!cc.files[i].open) { slot = &cc.files[i]; break; }
	if (!slot || len < 16) return 0;
	uint32_t doff = classic_get32(m), moff = classic_get32(m + 4), dlen = classic_get32(m + 8), mlen = classic_get32(m + 12);
	if (doff > len || dlen > len - doff || moff > len || mlen > len - moff || mlen < 30) return 0;
	uint32_t toff = classic_get16(m + moff + 24), noff = classic_get16(m + moff + 26);
	if (toff + 2 > mlen || noff > mlen) return 0;
	uint32_t ntypes = classic_get16(m + moff + toff);
	ntypes = ntypes == 0xFFFFu ? 0 : ntypes + 1;
	if (ntypes > (mlen - toff - 2) / 8) return 0;
	slot->nres = 0;
	for (uint32_t t = 0; t < ntypes; t++) {
		const uint8_t *tp = m + moff + toff + 2 + 8 * t;
		uint32_t type = classic_get32(tp), cnt = (uint32_t)classic_get16(tp + 4) + 1, roff = classic_get16(tp + 6);
		if (roff > mlen - toff || cnt > (mlen - toff - roff) / 12) return 0;
		for (uint32_t j = 0; j < cnt; j++) {
			const uint8_t *rp = m + moff + toff + roff + 12 * j;
			uint32_t rdoff = ((uint32_t)rp[5] << 16) | ((uint32_t)rp[6] << 8) | rp[7], rlen;
			void **h;
			if (rdoff + 4 > dlen) return 0;
			rlen = classic_get32(m + doff + rdoff);
			if (rlen > dlen - rdoff - 4 || slot->nres == MAX_MAP_RES || !(h = cc_NewHandle((int32_t)rlen))) return 0;
			memcpy(*h, m + doff + rdoff + 4, rlen);
			slot->res[slot->nres++] = (struct cc_res){ type, (int16_t)classic_get16(rp), h };
		}
	}
	slot->open = 1; slot->ref = cc.next_ref++; cc.open_files++;
	cc.cur_res = slot->ref; cc.res_err = 0;
	return 1;
}

static enum cfm_resfork_status fake_open_rsrc(void *ctx, const char *path, int data_fork, char *err, size_t cap)
{
	uint8_t buf[16384];
	(void)ctx; (void)err; (void)cap;
	if (!data_fork) {
		if (cc.xattr_data && !strcmp(path, cc.xattr_path) && parse_rsrc_bytes(cc.xattr_data, cc.xattr_len))
			return CFM_RESFORK_OPENED;
		cc.res_err = -39;
		return CFM_RESFORK_NONE;
	}
	FILE *f = fopen(path, "rb");
	if (!f) { cc.res_err = -39; return CFM_RESFORK_NONE; }
	size_t n = fread(buf, 1, sizeof buf, f);
	fclose(f);
	if (parse_rsrc_bytes(buf, n)) return CFM_RESFORK_OPENED;
	cc.res_err = -39;
	return CFM_RESFORK_NONE;
}

struct ritem { uint32_t type; int16_t id; const uint8_t *data; uint32_t len; };
static size_t make_rsrc(uint8_t *out, const struct ritem *it, unsigned n)
{
	uint32_t types[16], offsets[16], ntypes = 0, dlen = 0, moff, mlen, roff, listed = 0;
	for (unsigned i = 0; i < n; i++) {
		offsets[i] = dlen; dlen += 4 + it[i].len;
		if (!ntypes || types[ntypes - 1] != it[i].type) types[ntypes++] = it[i].type;
	}
	mlen = 30 + 8 * ntypes + 12 * n; moff = 256 + dlen;
	memset(out, 0, moff + mlen);
	classic_put32(out, 256); classic_put32(out + 4, moff); classic_put32(out + 8, dlen); classic_put32(out + 12, mlen);
	for (unsigned i = 0; i < n; i++) { classic_put32(out + 256 + offsets[i], it[i].len); memcpy(out + 260 + offsets[i], it[i].data, it[i].len); }
	memcpy(out + moff, out, 16);
	classic_put16(out + moff + 24, 28); classic_put16(out + moff + 26, (uint16_t)mlen); classic_put16(out + moff + 28, (uint16_t)(ntypes - 1));
	roff = 2 + 8 * ntypes;
	for (uint32_t t = 0; t < ntypes; t++) {
		uint32_t cnt = 0;
		for (unsigned i = 0; i < n; i++) cnt += it[i].type == types[t];
		classic_put32(out + moff + 30 + 8 * t, types[t]);
		classic_put16(out + moff + 30 + 8 * t + 4, (uint16_t)(cnt - 1));
		classic_put16(out + moff + 30 + 8 * t + 6, (uint16_t)(roff + 12 * listed));
		for (uint32_t i = 0; i < cnt; i++, listed++) {
			uint8_t *rp = out + moff + 28 + roff + 12 * listed;
			classic_put16(rp, (uint16_t)it[listed].id); classic_put16(rp + 2, 0xFFFF);
			rp[5] = (uint8_t)(offsets[listed] >> 16); rp[6] = (uint8_t)(offsets[listed] >> 8); rp[7] = (uint8_t)offsets[listed];
		}
	}
	return moff + mlen;
}

static size_t build_m1_rsrc(uint8_t *out)
{
	uint8_t code0[40], code1[8] = { 0, 0, 0, 1, 0x41, 0xED, 0xFF, 0xD8 }, code2[8] = { 0, 8, 0, 1, 0x4E, 0xAD, 0, 50 },
		code3[8] = { 0, 16, 0, 1, 0x30, 0x3C, 0x12, 0x34 }, str128[15] = "\x0D" "Darling M1 ok", size_m1[10];
	classic_put32(code0, 56); classic_put32(code0 + 4, 168); classic_put32(code0 + 8, 24); classic_put32(code0 + 12, 32);
	for (unsigned i = 0; i < 3; i++) {
		classic_put16(code0 + 16 + 8 * i, 0); classic_put16(code0 + 18 + 8 * i, 0x3F3C);
		classic_put16(code0 + 20 + 8 * i, (uint16_t)(i + 1)); classic_put16(code0 + 22 + 8 * i, 0xA9F0);
	}
	build_size(size_m1, 0x0080, 0x00020000u, 0x00018000u);
	return make_rsrc(out, (const struct ritem[]){
		{ CLASSIC_RES_CODE, 0, code0, sizeof code0 }, { CLASSIC_RES_CODE, 1, code1, sizeof code1 },
		{ CLASSIC_RES_CODE, 2, code2, sizeof code2 }, { CLASSIC_RES_CODE, 3, code3, sizeof code3 },
		{ CLASSIC_FOURCC('S', 'T', 'R', ' '), 128, str128, 14 }, { CLASSIC_RES_SIZE, -1, size_m1, sizeof size_m1 },
	}, 6);
}

static void check_m1_sources(const char *dir)
{
	char p[512], b[8192];
	FILE *f;
	size_t n;
	snprintf(p, sizeof p, "%s/m1.inc", dir); f = fopen(p, "rb"); n = f ? fread(b, 1, sizeof b - 1, f) : 0; if (f) fclose(f); b[n] = 0;
	CHECK("m1.inc matches M1 CODE 0 constants", strstr(b, ".set BELOW_A5, 168") && strstr(b, ".set JT_OFFSET, 32") && strstr(b, ".set JT_ENTRIES, 3"));
	snprintf(p, sizeof p, "%s/m1.r", dir); f = fopen(p, "rb"); n = f ? fread(b, 1, sizeof b - 1, f) : 0; if (f) fclose(f); b[n] = 0;
	CHECK("m1.r matches M1 SIZE -1 and STR 128", strstr(b, "$\"0080\"") && strstr(b, "$\"00020000\"") && strstr(b, "$\"00018000\"") && strstr(b, "Darling M1 ok"));
}

static void new_host_at(struct cfm_host *h, uintptr_t hint)
{
	uint32_t addr;
	memset(&cc, 0, sizeof cc); cc.res_load = 1; cc.cur_res = -1; cc.next_ref = 2; pef_calls = 0; init_block = NULL;
	if (!windowed)
		cfm_posix_init(&posix_state, hint, fake_pef_call, h);
	else if (!cfm_test_engine_window_calling(&posix_state, (uint32_t)hint, fake_pef_call, h))
		exit(cfm_test_window_refused());
	h->open_library = fake_open_lib; h->lookup = fake_lookup;
	h->open_resource_file = fake_open_rsrc; h->open_system_resources = NULL;  /* these tests run the launcher without System resources */ h->find_routine = fake_find_routine;
	CHECK("arena maps in 32-bit guest memory", h->map(h->ctx, ARENA_BYTES, &cc.arena, &addr));
}
/* a host whose memory cannot give a big block: the zone of a large partition has no place */
static int (*big_map_real)(void *ctx, uint32_t length, uint8_t **host, uint32_t *address);
static int no_big_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	return length > 0x10000000u ? 0 : big_map_real(ctx, length, host, address);
}
static void new_host(struct cfm_host *h) { static uintptr_t next = HIGH_HINT; new_host_at(h, next); next += HINT_STEP; }

/* The window's maps by number, from the one after the arena; map number map_high goes to 16 MiB, where a 68000 cannot reach it */
static uint32_t mapped_at[64];
static unsigned maps, map_high;
static int (*window_map)(void *ctx, uint32_t length, uint8_t **host, uint32_t *address);
static int numbered_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	int ok;

	if (++maps == map_high)
		posix_state.next = 0x01000000u;
	ok = window_map(ctx, length, host, address);
	if (ok && maps < 64)
		mapped_at[maps] = *address;
	return ok;
}
static void new_numbered_host(struct cfm_host *h, unsigned high)
{
	new_host_at(h, LOW_HINT);
	window_map = h->map;
	h->map = numbered_map;
	maps = 0;
	map_high = high;
}

static void overwrite_file(const char *path, const void *data, size_t n)
{
	FILE *f = fopen(path, "wb");
	if (!f || (n && fwrite(data, 1, n, f) != n) || fclose(f) != 0) { printf("cannot write %s\n", path); exit(2); }
}

static char output[2048];
static int run_main(const char *path, const struct cfm_host *h)
{
	char *argv[3] = { "LaunchCFMApp", (char *)(uintptr_t)path, NULL };
	FILE *f = tmpfile();
	int s = cfm_main(2, argv, h, f);
	rewind(f); output[fread(output, 1, sizeof output - 1, f)] = 0; fclose(f);
	return s;
}
static int said(const char *s) { return strstr(output, s) != NULL; }

static void check_m1_launch(const char *app_path)
{
	const char *base = strrchr(app_path, '/');
	size_t blen = strlen(base ? base + 1 : app_path);
	struct cfm_host h;
	struct classic_launch l;
	int32_t resp = 0;
	uint8_t *host_code = NULL;
	uint32_t code_addr = 0, code_len = 0;
	unsetenv(CLASSIC_MODEL_ENV);
	new_host(&h);
	CHECK("cfm_main routes M1 to classic_launch and returns the pending run-loop status",
		run_main(app_path, &h) == CLASSIC_EXIT_RUN_LOOP_PENDING && pef_calls == 0);
	CHECK("cfm_main prints the prepared summary and the L5b message without warnings",
		said("classic 68k application, CPU model 68030") && said("168 bytes of globals below it, jump table of 24 bytes at 32(A5)")
		&& said("partition 131072 bytes (minimum 98304), SIZE flags 0x0080") && said("68k run loop not built yet (task L5b)") && !said("warning:"));
	new_host(&h);
	FILE *f = tmpfile();
	CHECK("classic_launch_prepare prepares M1", classic_launch_prepare(&l, app_path, NULL, &h, f) == 0);
	fclose(f);
	if (!l.img.lowmem.host) return;
	CHECK("default model is 68030", l.model == CLASSIC_MODEL_68030);
	CHECK("A5 world has 168 bytes below A5, jump table at 32(A5) of 24 bytes, start at 34(A5)",
		l.img.a5 - l.img.world.address == 168 && l.img.jt_offset == 32 && l.img.jt_length == 24 && l.img.pc == l.img.a5 + 34
		&& classic_get16(classic_image_at(&l.img, l.img.a5 + 34, 6)) == 0x3F3C && classic_get16(classic_image_at(&l.img, l.img.a5 + 38, 2)) == 0xA9F0);
	CHECK("stack is 1 MiB with CurStackBase at top and ApplLimit at bottom",
		l.img.stack.length == CLASSIC_DEFAULT_STACK && l.img.stack_base == l.img.stack.address + l.img.stack.length
		&& l.img.a7 == l.img.stack_base && l.img.sr == 0x2000);
	CHECK("the heap is under the stack: ApplLimit ends M1's 128 KB partition, which begins at ApplZone, and the stack is above it",
		l.img.heap.length != 0 && l.img.appl_limit == l.img.heap.address + 0x20000 && l.img.appl_limit < l.img.stack.address
		&& classic_LMGetApplLimit(&l.lm) == l.img.appl_limit && classic_LMGetApplZone(&l.lm) >= l.img.heap.address
		&& classic_LMGetApplZone(&l.lm) < l.img.appl_limit && l.img.appl_limit - classic_LMGetApplZone(&l.lm) > 0x20000 - 0x100
		&& classic_LMGetHeapEnd(&l.lm) <= l.img.appl_limit && l.mem.zone != NULL && l.mem.zone->base == l.img.heap.address);
	CHECK("over a guest base the names of the File Manager calls have a block outside the heap, and there is none without a base",
		windowed ? l.file_names.length >= CLASSIC_FILES_NAMES_SIZE && l.file_names.host == cg_host(&l.env, l.file_names.address)
			&& !classic_mem_in_zone(&l.mem, l.file_names.address) : l.file_names.host == NULL);
	CHECK("SIZE -1 partition is 128 KB preferred, 96 KB minimum, flags 0x0080",
		l.img.partition_size == 0x20000u && l.img.partition_min == 0x18000u && l.img.size_flags == 0x0080);
	CHECK("low memory holds CurrentA5, CurJTOffset, AppParmHandle, CurApName, ResLoad=1, CurMap, TheZone=ApplZone and ResErr=MemErr=0",
		classic_get32(l.img.lowmem.host + 0x904) == l.img.a5 && classic_get16(l.img.lowmem.host + 0x934) == 32
		&& classic_get32(l.img.lowmem.host + 0xAEC) == l.img.app_files.address
		&& l.img.lowmem.host[0x910] == blen && !memcmp(l.img.lowmem.host + 0x911, base ? base + 1 : app_path, blen)
		&& classic_LMGetResLoad(&l.lm) == 1 && classic_LMGetCurMap(&l.lm) == 2
		&& classic_LMGetTheZone(&l.lm) == classic_LMGetApplZone(&l.lm) && classic_LMGetApplZone(&l.lm) != 0
		&& classic_LMGetResErr(&l.lm) == 0 && classic_LMGetMemErr(&l.lm) == 0);
	CHECK("classic_mem caps allocations at M1's 128 KB SIZE partition",
		classic_FreeMem() <= 0x20000 && classic_FreeMem() > 0x18000 && classic_NewHandle(0x20001) == NULL && cc_MemError() == -108);
	CHECK("SetApplLimit can put ApplLimit a little under CurStackBase, giving the heap the stack's room above the headroom",
		(classic_SetApplLimit(cg_host(&l.env, l.img.stack_base - 0x10000)), cc_MemError() == 0)
		&& l.mem.zone->size == l.img.stack_base - 0x10000 - l.mem.zone->base);
	CHECK("but not into the last bytes of the stack", (classic_SetApplLimit(cg_host(&l.env, l.img.stack_base - 0x1000)), cc_MemError() == -108));
	classic_SetApplLimit(cg_host(&l.env, l.img.appl_limit));
	CHECK("M1's heap, a 32-bit application's, is the zone below 2 GiB", l.mem.zone != NULL && classic_mem_in_zone(&l.mem, cg_guest(&l.env, classic_NewPtr(16)))
		&& (uintptr_t)l.mem.zone->base + l.mem.zone->size <= CLASSIC_RAM_LIMIT);
	CHECK("segment loader locks and releases CODE 1 in guest memory",
		l.seg.io.load(l.seg.io.ctx, 1, &host_code, &code_addr, &code_len) && code_len >= 8 && code_addr == cg_guest(&l.env, host_code)
		&& (l.seg.io.release(l.seg.io.ctx, 1), 1));
	CHECK("Gestalt reports System 7.6.1 and 68030", ClassicGestalt(CLASSIC_FOURCC('s', 'y', 's', 'v'), &resp) == 0 && resp == 0x0761
		&& ClassicGestalt(CLASSIC_FOURCC('c', 'p', 'u', 't'), &resp) == 0 && resp == 3);
	classic_launch_free(&l);
}

#ifdef CFM68K_GEN_DIR
/* The CFM-68K fixture (tests/m68k-classic/cfm68k) as a file with a resource fork: CODE 0 to 2, cfrg 0, the two rseg and a SIZE. */
static size_t cfm68k_fork(uint8_t *out, const char *rseg1_file)
{
	static struct app_fixture x;

	app_fixture(&x, CFM68K_GEN_DIR, CFM68K_PREBUILT_DIR, 88, 88, 0, rseg1_file);
	return make_rsrc(out, (const struct ritem[]){
		{ CLASSIC_RES_CODE, 0, x.code0, sizeof x.code0 }, { CLASSIC_RES_CODE, 1, x.seg1, (uint32_t)x.seg1_len },
		{ CLASSIC_RES_CODE, 2, x.seg2, (uint32_t)x.seg2_len }, { CLASSIC_RES_CFRG, 0, x.cfrg, (uint32_t)x.cfrg_len },
		{ CLASSIC_RES_RSEG, 0, x.rseg0, sizeof x.rseg0 }, { CLASSIC_RES_RSEG, 1, x.rseg1, (uint32_t)x.rseg1_len },
		{ CLASSIC_RES_SIZE, -1, x.size, sizeof x.size },
	}, 7);
}

static const char *fake_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	(void)ctx; (void)proc; (void)proc_info; (void)args; (void)bufs; (void)nbufs; (void)result;
	return "not an engine";
}

/* A CFM-68K application is prepared on a classic image; classic_run starts it, which the host test does not link */
static void check_cfm68k_launch(void)
{
	static uint8_t fork[16384];
	char path[TMP_PATH], side[TMP_PATH];
	struct cfm_host h;
	struct classic_launch l;
	const uint8_t *vec;
	uint32_t world;
	unsigned calls = pef_calls;
	struct classic_glue_env genv = { .call68k = fake_call68k };
	int32_t sel_response = 7;
	FILE *f;

	tmp_write("cfm68k_app", NULL, 0, path);
	tmp_write("cfm68k_app.rsrc", fork, cfm68k_fork(fork, "rseg1_noimports.bin"), side);
	new_host(&h);
	CHECK("a CFM-68K application is prepared and stops where a classic 68k one does in the host test, which has no run loop (classic_run starts it)",
		run_main(path, &h) == CLASSIC_EXIT_RUN_LOOP_PENDING && said("68k run loop not built yet") && !said("start glue") && pef_calls == calls);
	new_host(&h);
	f = tmpfile();
	CHECK("classic_launch_prepare prepares it as kind CFM68K", classic_launch_prepare(&l, path, NULL, &h, f) == 0
		&& l.kind == CLASSIC_KIND_CFM68K && l.cfm68k && l.cfm68k->fragment.entries.main.present);
	fclose(f);
	vec = l.img.lowmem.host && l.cfm68k ? classic_image_at(&l.img, l.cfm68k->fragment.entries.main.address, 8) : NULL;
	CHECK("its main vector is in the A5 world and holds the image's A5", vec != NULL && classic_get32(vec + 4) == l.img.a5);
	{
		const uint8_t *b = l.init_block.host;
		const uint8_t *name = b ? b + (classic_get32(b + 28) - l.init_block.address) : NULL;

		CHECK("its fragment initialization block is in the guest's memory: the ids 1, kInMem, a container of the rseg's length, and the base name",
			b != NULL && classic_get32(b) == 1 && classic_get32(b + 4) == 1 && classic_get32(b + 8) == 1 && classic_get32(b + 12) == 0
			&& classic_get32(b + 20) > 12 && name[0] == strlen("cfm68k_app") && memcmp(name + 1, "cfm68k_app", name[0]) == 0);
		CHECK("and its locator names a copy of the PEF container in the same region",
			b != NULL && classic_get32(b + 16) > l.init_block.address && classic_get32(b + 16) + classic_get32(b + 20) <= l.init_block.address + l.init_block.length
			&& memcmp(b + (classic_get32(b + 16) - l.init_block.address), "Joy!peff", 8) == 0);
		CHECK("and main_result starts at 0", l.main_result == 0);
	}
	world = l.cfm68k ? l.cfm68k->world_start : 0;
	CHECK("its data section is registered for Mixed Mode while the launch is open", world != 0 && classic_mm_register_world(world, 1, l.img.a5) == 0);
	CHECK("a selector function is registered during the launch", classic_gestalt_new(&genv, CLASSIC_FOURCC('t', 'e', 's', 't'), 0x5000, 0x3E0) == 0
		&& classic_gestalt_new(&genv, CLASSIC_FOURCC('t', 'e', 's', 't'), 0x5000, 0x3E0) == -5552);
	classic_launch_free(&l);
	CHECK("classic_launch_free forgot it: the engine it would run on is gone", ClassicGestalt((int32_t)CLASSIC_FOURCC('t', 'e', 's', 't'), &sel_response) == -5551
		&& sel_response == 0);
	CHECK("classic_launch_free unregistered the world", world != 0 && classic_mm_unregister_world(world) == 0);
	new_host(&h);
	f = tmpfile();
	CHECK("and the application prepares again in the same process", classic_launch_prepare(&l, path, NULL, &h, f) == 0 && l.cfm68k
		&& l.cfm68k->world_start != 0);
	fclose(f);
	classic_launch_free(&l);
	tmp_write("cfm68k_app.rsrc", fork, cfm68k_fork(fork, "rseg1.bin"), side);
	new_host(&h);
	CHECK("a CFM-68K application whose ten imports (CallUniversalProc, NewGestalt, the five of AppearanceLib and the three of NavigationLib) prepares: each has an import stub",
		run_main(path, &h) == CLASSIC_EXIT_RUN_LOOP_PENDING && !said("NewGestalt") && !said("CallUniversalProc") && !said("RegisterAppearanceClient")
		&& !said("SetThemeWindowBackground")
		&& !said("GetThemeMenuBarHeight") && !said("IsThemeInColor") && !said("DrawThemeFocusRect")
		&& !said("NavLibraryVersion") && !said("NavGetDefaultDialogOptions") && !said("NavDisposeReply"));
	setenv(CLASSIC_MODEL_ENV, "68000", 1);
	tmp_write("cfm68k_app.rsrc", fork, cfm68k_fork(fork, "rseg1_noimports.bin"), side);
	new_host(&h);
	CHECK("on a 68000 it is refused: CFM-68K needs a 68020 or later", run_main(path, &h) == 1 && said("needs a 68020 or later"));
	unsetenv(CLASSIC_MODEL_ENV);
}
#endif

static void check_edges(const char *app, const uint8_t *m1_rsrc, size_t m1_len)
{
	char p1[TMP_PATH], p2[TMP_PATH];
	uint8_t aux[512], code0[FCODE0_LENGTH], bad_size[10];
	struct cfm_host h;
	struct classic_launch l;
	FILE *f;
	int r;

	build_code0(code0);
	/* Finding 2: CLASSIC_LAUNCH_NOT_CLASSIC must close the opened fork and restore prior CurResFile and ResErr. */
	tmp_write("doc", NULL, 0, p1);
	tmp_write("doc.rsrc", aux, make_rsrc(aux, (const struct ritem[]){{ CLASSIC_FOURCC('S', 'T', 'R', ' '), 128, (const uint8_t *)"\x02hi", 3 }}, 1), p2);
	new_host(&h);
	cc.files[0] = (struct cc_rfile){ .open = 1, .ref = 7 }; cc.open_files = 1; cc.cur_res = 7; cc.res_err = -50;
	f = tmpfile();
	CHECK("CLASSIC_LAUNCH_NOT_CLASSIC closes the opened fork and preserves CurResFile and ResErr",
		classic_launch_prepare(&l, p1, NULL, &h, f) == CLASSIC_LAUNCH_NOT_CLASSIC
		&& cc_CurResFile() == 7 && cc_ResError() == -50 && cc.open_files == 1 && cc.files[0].open);
	fclose(f);

	{
		uint8_t driver[42] = { 0 };

		classic_put16(driver + 8, 32); classic_put16(driver + 10, 34); classic_put16(driver + 12, 36);
		classic_put16(driver + 14, 38); classic_put16(driver + 16, 40);
		driver[18] = 4; memcpy(driver + 19, "Desk", 4);
		tmp_write("desk", NULL, 0, p1);
		tmp_write("desk.rsrc", aux, make_rsrc(aux, (const struct ritem[]){
			{ CLASSIC_FOURCC('D', 'R', 'V', 'R'), 20, driver, sizeof driver },
		}, 1), p2);
		new_host_at(&h, LOW_HINT + 0x00400000u); f = tmpfile();
		int desk_status = classic_launch_prepare(&l, p1, NULL, &h, f);
		CHECK("a DRVR-only resource file prepares the built-in desk-accessory host image", desk_status == 0);
		CHECK("the DRVR-only launch uses the desk host and its inert jump table", desk_status != 0
			|| (l.kind == CLASSIC_KIND_DESK && l.img.jt_length == 8 && l.img.a5 - l.img.world.address == 0x400));
		fclose(f);
		classic_launch_free(&l);
	}

	/* Finding 3: CurApName >31-byte truncation and non-ASCII '?' replacement (GUESS C51). */
	tmp_write("abcdefghijklmnopqrstuvwxyz0123456789", NULL, 0, p1);
	tmp_write("abcdefghijklmnopqrstuvwxyz0123456789.rsrc", m1_rsrc, m1_len, p2);
	new_host(&h); f = tmpfile();
	CHECK("a >31-byte filename truncates CurApName to 31 bytes and warns",
		classic_launch_prepare(&l, p1, NULL, &h, f) == 0 && l.img.lowmem.host[0x910] == 31
		&& !memcmp(l.img.lowmem.host + 0x911, "abcdefghijklmnopqrstuvwxyz01234", 31));
	rewind(f); output[fread(output, 1, sizeof output - 1, f)] = 0; fclose(f);
	CHECK("the >31-byte filename emits the truncation warning", said("warning: the file name is over 31 bytes"));
	classic_launch_free(&l);

	tmp_write("caf\xC3\xA9 \xE2\x80\x99s", NULL, 0, p1);
	tmp_write("caf\xC3\xA9 \xE2\x80\x99s.rsrc", m1_rsrc, m1_len, p2);
	new_host(&h); f = tmpfile();
	CHECK("a UTF-8 file name is converted to Mac OS Roman in CurApName (e acute is $8E, the right single quote $D5)",
		classic_launch_prepare(&l, p1, NULL, &h, f) == 0 && l.img.lowmem.host[0x910] == 7
		&& !memcmp(l.img.lowmem.host + 0x911, "caf\x8E \xD5s", 7));
	rewind(f); output[fread(output, 1, sizeof output - 1, f)] = 0; fclose(f);
	CHECK("a convertible file name emits no replacement warning", !said("does not have"));
	classic_launch_free(&l);

	tmp_write("a\xE4\xB8\x80z", NULL, 0, p1);
	tmp_write("a\xE4\xB8\x80z.rsrc", m1_rsrc, m1_len, p2);
	new_host(&h); f = tmpfile();
	CHECK("a character that Mac OS Roman does not have becomes '?' in CurApName and warns",
		classic_launch_prepare(&l, p1, NULL, &h, f) == 0 && l.img.lowmem.host[0x910] == 3
		&& !memcmp(l.img.lowmem.host + 0x911, "a?z", 3));
	rewind(f); output[fread(output, 1, sizeof output - 1, f)] = 0; fclose(f);
	CHECK("the unconvertible file name emits the replacement warning", said("warning: the file name has characters that Mac OS Roman does not have"));
	classic_launch_free(&l);

	/* Finding 5: classic_carbon_host_load_code bounds (size == 0, below 64 KiB, past limit, 64-bit wrap). */
	tmp_write("bounds", NULL, 0, p1);
	tmp_write("bounds.rsrc", aux, make_rsrc(aux, (const struct ritem[]){
		{ CLASSIC_RES_CODE, 0, code0, sizeof code0 }, { CLASSIC_RES_CODE, 1, (const uint8_t *)"\0\0\0\1\x4E\x75", 6 },
		{ CLASSIC_RES_CODE, 2, NULL, 0 },
	}, 3), p2);
	/* no SIZE: 24-bit addressing. Without a window the maps stay, so this is not at LOW_HINT, where the 68000 is */
	new_host_at(&h, LOW_HINT + 0x00400000u); f = tmpfile();
	r = classic_launch_prepare(&l, p1, NULL, &h, f);
	CHECK("the application with the CODE resources of odd sizes and places is prepared", r == 0);
	if (r == 0) {
		uint8_t *hc = NULL; uint32_t ca = 0, cl = 0;
		void **h1 = cc_Get1Resource(CLASSIC_RES_CODE, 1), *orig = *h1;
		struct cc_block *b1 = find_block(h1);
		CHECK("CODE that fits is locked and has its guest address", classic_carbon_host_load_code(&l.carbon, 1, l.img.address_limit, &hc, &ca, &cl)
			&& hc == orig && ca == cg_guest(&l.env, orig) && cl == 6 && b1->locked);
		cc_HUnlock(h1);
		CHECK("empty CODE resource (size 0) is rejected by load_code", !classic_carbon_host_load_code(&l.carbon, 2, l.img.address_limit, &hc, &ca, &cl));
		CHECK("CODE past address limit is rejected and unlocked", !classic_carbon_host_load_code(&l.carbon, 1, (uint64_t)cg_guest(&l.env, orig) + 3, &hc, &ca, &cl) && !b1->locked);
		*h1 = cg_host(&l.env, 0x8000u);
		CHECK("CODE below 64 KiB is rejected and unlocked", !classic_carbon_host_load_code(&l.carbon, 1, l.img.address_limit, &hc, &ca, &cl) && !b1->locked);
		*h1 = (void *)~(uintptr_t)2u;
		CHECK("CODE wrapping 64-bit pointer addition is rejected and unlocked",
			!classic_carbon_host_load_code(&l.carbon, 1, l.img.address_limit, &hc, &ca, &cl) && !b1->locked);
		*h1 = orig;
		l.carbon.address_limit = 0x01000000u;
		cc.force_ptr = cg_host(&l.env, 0x02000000u);
		cc.ptrs_freed = 0;
		CHECK("CarbonCore's NewPtr past address_limit is freed and refused with memFullErr",
			l.carbon.carbon.new_ptr(l.carbon.carbon.ctx, 16, 0) == NULL && cc_MemError() == -108
			&& cc.ptrs_freed == 1 && cc.last_freed == cg_host(&l.env, 0x02000000u));
		classic_launch_free(&l);
	}
	fclose(f);

	/* Finding 6: malformed SIZE preferred size wrapping 32-bit guest / signed Size is refused. */
	build_size(bad_size, 0x0080, 0xFFFFFFFFu, 0x1000u);
	overwrite_file(p2, aux, make_rsrc(aux, (const struct ritem[]){
		{ CLASSIC_RES_CODE, 0, code0, sizeof code0 }, { CLASSIC_RES_SIZE, -1, bad_size, sizeof bad_size },
	}, 2));
	new_host(&h);
	CHECK("a SIZE preferred size of 0xFFFFFFFF fails loudly instead of wrapping HeapEnd",
		run_main(p1, &h) == 1 && said("SIZE"));
	build_size(bad_size, 0x0080, 0x70000000u, 0x1000u);
	overwrite_file(p2, aux, make_rsrc(aux, (const struct ritem[]){
		{ CLASSIC_RES_CODE, 0, code0, sizeof code0 }, { CLASSIC_RES_SIZE, -1, bad_size, sizeof bad_size },
	}, 2));
	new_host_at(&h, 0xA0000000u);
	CHECK("a SIZE preferred size that wraps ApplZone + partition past 4 GiB fails loudly",
		run_main(p1, &h) == 1 && said(windowed ? "the host could not map" : "wraps the 32-bit guest"));
	/* no room for the zone of a program in a window: Carbon's heap would hold handles the program cannot read, so the launch is refused */
	build_size(bad_size, 0x0080, 0x30000000u, 0x1000u);
	overwrite_file(p2, aux, make_rsrc(aux, (const struct ritem[]){
		{ CLASSIC_RES_CODE, 0, code0, sizeof code0 }, { CLASSIC_RES_SIZE, -1, bad_size, sizeof bad_size },
	}, 2));
	new_host(&h);
	if (windowed) {
		big_map_real = h.map;
		h.map = no_big_map;
		CHECK("over a base a zone that cannot be placed fails the launch, with no fall back to Carbon's heap",
			run_main(p1, &h) == 1 && said("; a program in a window needs a zone"));
	}
	(void)app;
}

/* A PowerPC PEF inside a longer data fork. Synthetic resource and PEF,
   using Mac OS Runtime Architectures, chapter 1, Listings 1-2 and 1-3,
   and Carbon Code Fragment Manager Reference, pp. 12-13, 18, 23. */
static void check_embedded_pef(void)
{
	enum { OFFSET = 64, MEMBER_SIZE = 48 };
	uint8_t data[OFFSET + FX_MAX + 16] = { 0 }, table[32 + 3 * MEMBER_SIZE] = { 0 }, fork[512];
	uint8_t wrapped[MACBINARY_HEADER + sizeof data + 128 + sizeof fork + MACBINARY_TRAILER];
	uint8_t *member = table + 32 + MEMBER_SIZE;
	uint32_t length = (uint32_t)fixture_build("hello", data + OFFSET, FX_MAX);
	struct ritem item = { CLASSIC_RES_CFRG, 0, table, sizeof table };
	char path[TMP_PATH], side[TMP_PATH], bin[TMP_PATH];
	struct cfm_host h;

	tmp_write("embedded", data, OFFSET + length + 16, path);
	classic_put16(table + 10, 1);
	classic_put16(table + 30, 3);
	for (unsigned i = 0; i < 3; i++) {
		uint8_t *m = table + 32 + MEMBER_SIZE * i;
		memcpy(m, "pwpc", 4);
		m[22] = i == 0 ? 0 : 1;  /* library first, then two applications */
		m[23] = 1;
		classic_put16(m + 42, MEMBER_SIZE);
	}
	classic_put32(member + 24, OFFSET);
	classic_put32(member + 28, length);
	tmp_write("embedded.rsrc", fork, make_rsrc(fork, &item, 1), side);
	new_host(&h);
	CHECK("first data-fork application wins, with its resource file current",
		run_main(path, &h) == 0 && pef_calls == 1 && cc.open_files == 1 && cc.cur_res != -1);
	classic_put32(member + 28, 0);
	overwrite_file(side, fork, make_rsrc(fork, &item, 1));
	new_host(&h);
	CHECK("zero length means through EOF", run_main(path, &h) == 0 && pef_calls == 1);
	classic_put32(member + 28, 12);
	overwrite_file(side, fork, make_rsrc(fork, &item, 1));
	new_host(&h);
	CHECK("the PEF parser cannot read beyond the declared member", run_main(path, &h) == 1 && !pef_calls);
	classic_put32(member + 28, UINT32_MAX);
	overwrite_file(side, fork, make_rsrc(fork, &item, 1));
	new_host(&h);
	CHECK("length cannot wrap past the end of the data fork", run_main(path, &h) == 1 && !pef_calls && said("data fork"));
	classic_put32(member + 24, UINT32_MAX);
	classic_put32(member + 28, 0);
	overwrite_file(side, fork, make_rsrc(fork, &item, 1));
	new_host(&h);
	CHECK("offset must precede EOF", run_main(path, &h) == 1 && !pef_calls && said("data fork"));
	classic_put32(member + 24, 0);
	overwrite_file(side, fork, make_rsrc(fork, &item, 1));
	new_host(&h);
	CHECK("a non-PEF range is rejected", run_main(path, &h) == 1 && !pef_calls && said("PowerPC PEF"));

	/* cfrg 0 decides also when the data fork starts with a container: here that one is not the application */
	{
		enum { SECOND = 2048 };
		uint8_t fat[SECOND + FX_MAX] = { 0 };
		uint32_t second = (uint32_t)fixture_build("hello", fat + SECOND, FX_MAX);
		char fat_path[TMP_PATH], fat_side[TMP_PATH];

		fixture_build("init-fails", fat, SECOND);

		tmp_write("fat", fat, SECOND + second, fat_path);
		classic_put32(member + 24, SECOND);
		classic_put32(member + 28, second);
		tmp_write("fat.rsrc", fork, make_rsrc(fork, &item, 1), fat_side);
		new_host(&h);
		CHECK("a leading PEF gives way to the fragment cfrg 0 names", run_main(fat_path, &h) == 0 && pef_calls == 1);
		member[7] = 1;  /* an update is no application: the next member is taken, which names the second container */
		classic_put32(member + 24, 0);
		classic_put32(member + 28, 0);
		classic_put32(member + MEMBER_SIZE + 24, SECOND);
		overwrite_file(fat_side, fork, make_rsrc(fork, &item, 1));
		new_host(&h);
		CHECK("an update member is passed over", run_main(fat_path, &h) == 0 && pef_calls == 1);
		member[7] = 0;
		classic_put32(member + MEMBER_SIZE + 24, 0);
	}

	length = (uint32_t)fixture_build("lifecycle", data + OFFSET, FX_MAX);
	classic_put32(member + 24, OFFSET);
	classic_put32(member + 28, length);
	overwrite_file(path, data, OFFSET + length + 16);
	overwrite_file(side, fork, make_rsrc(fork, &item, 1));
	disk_path = path;
	new_host(&h);
	CHECK("the embedded application's initializer runs", run_main(path, &h) == 0 && pef_calls == 2);
	CHECK("the disk locator gives the original file, offset and length", init_block && classic_get32(init_block + 12) == 1
		&& classic_get32(init_block + 20) == OFFSET && classic_get32(init_block + 24) == length
		&& classic_get32(init_block + 16) == init_guest + CFM_INIT_BLOCK_AREA
		&& !memcmp(init_block + CFM_INIT_BLOCK_AREA, disk_spec, sizeof disk_spec));
	cfm_posix_run_term();
	/* a file that is one container, with no cfrg 0, is a disk fragment too */
	{
		char bare[TMP_PATH];
		uint32_t n = (uint32_t)fixture_build("lifecycle", data, FX_MAX);

		tmp_write("bare", data, n, bare);
		disk_path = bare;
		new_host(&h);
		CHECK("the whole data fork has a disk locator from offset 0", run_main(bare, &h) == 0 && init_block
			&& classic_get32(init_block + 12) == 1 && classic_get32(init_block + 20) == 0 && classic_get32(init_block + 24) == n);
		cfm_posix_run_term();
		memcpy(data, "SVCT", 4);
		memset(data + 4, 0, OFFSET - 4);
		fixture_build("lifecycle", data + OFFSET, FX_MAX);
	}
	disk_path = NULL;
	new_host(&h);
	CHECK("a file without an FSSpec keeps its memory locator", run_main(path, &h) == 0 && init_block
		&& classic_get32(init_block + 12) == 0 && classic_get32(init_block + 20) == length);
	cfm_posix_run_term();

	size_t fork_length = make_rsrc(fork, &item, 1);
	tmp_write("embedded.bin", wrapped, tmp_macbinary_forked(wrapped, data, OFFSET + length + 16, fork, fork_length), bin);
	new_host(&h);
	CHECK("MacBinary offsets are relative to the unwrapped data fork",
		run_main(bin, &h) == 0 && pef_calls == 2 && cc.open_files == 1 && cc.cur_res != -1);
	CHECK("the init block describes only the selected PEF", init_block && classic_get32(init_block + 20) == length &&
		!memcmp(cfm_posix_guest_to_host(&posix_state, classic_get32(init_block + 16)), data + OFFSET, length));
	cfm_posix_run_term();
}

int main(int argc, char **argv)
{
	uint8_t m1_rsrc[2048], pef[FX_MAX], wrapped[MACBINARY_HEADER + 2048 + 128 + MACBINARY_TRAILER], aux[512];
	char app[TMP_PATH], sidecar[TMP_PATH], pef_path[TMP_PATH], bin_path[TMP_PATH], other[TMP_PATH];
	size_t m1_len = build_m1_rsrc(m1_rsrc), pef_len = fixture_build("hello", pef, sizeof pef);
	struct cfm_host h;
	struct classic_launch l68030, l68000;
	int32_t resp = 0;

	windowed = cfm_test_window_asked() || !cfm_test_probe_low_space(HIGH_HINT);
#ifdef CLASSIC_M1_DIR
	check_m1_sources(CLASSIC_M1_DIR);
#endif
	if (argc == 2) {
		check_m1_launch(argv[1]);
		printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
		return failures != 0;
	}
	tmp_init("classic_launch");
	check_embedded_pef();
	setenv("TMPDIR", tmp_dir, 1);
	tmp_write("m1", NULL, 0, app); tmp_write("m1.rsrc", m1_rsrc, m1_len, sidecar);
	check_m1_launch(app);
	tmp_write("m1x", NULL, 0, other); new_host(&h);
	snprintf(cc.xattr_path, sizeof cc.xattr_path, "%s", other); cc.xattr_data = m1_rsrc; cc.xattr_len = m1_len;
	CHECK("M1 with its fork in com.apple.ResourceFork xattr prepares and returns pending status",
		run_main(other, &h) == CLASSIC_EXIT_RUN_LOOP_PENDING && said("68k run loop not built yet (task L5b)"));
	tmp_write("m1.bin", wrapped, tmp_macbinary_forked(wrapped, NULL, 0, m1_rsrc, m1_len), bin_path); new_host(&h);
	CHECK("M1 wrapped in MacBinary prepares from its carried fork",
		run_main(bin_path, &h) == CLASSIC_EXIT_RUN_LOOP_PENDING && said("168 bytes of globals below it"));
	tmp_write("hello.pef", pef, pef_len, pef_path); new_host(&h);
	CHECK("a PEF container runs on the CFM path and never enters classic_launch",
		run_main(pef_path, &h) == 0 && pef_calls == 1 && output[0] == 0);
	tmp_write("hello.pef.rsrc", m1_rsrc, m1_len, other); new_host(&h);
	CHECK("a fat PEF+CODE application runs its PowerPC PEF data fork, not CODE 0",
		run_main(pef_path, &h) == 0 && pef_calls == 1 && output[0] == 0);
	unlink(other);
	memcpy(pef + 8, "m68k", 4); tmp_write("m68k.pef", pef, pef_len, pef_path); new_host(&h);
	CHECK("a CFM-68K PEF container stays on the CFM path", run_main(pef_path, &h) == 1 && said("CFM-68K") && pef_calls == 0);

	{
		const char *ppc_arch[] = { "pwpc" }, *m68k_arch[] = { "m68k" };
		uint8_t cfrg[128], code0[FCODE0_LENGTH];
		uint32_t clen = build_cfrg(cfrg, ppc_arch, 1);
		build_code0(code0);
		tmp_write("cfrg_app", NULL, 0, other);
		tmp_write("cfrg_app.rsrc", aux, make_rsrc(aux, (const struct ritem[]){{ CLASSIC_RES_CFRG, 0, cfrg, clen },
			{ CLASSIC_RES_CODE, 0, code0, sizeof code0 }}, 2), pef_path);
		new_host(&h);
		CHECK("a cfrg 0 with pwpc and CODE 0 is not taken by classic_launch", run_main(other, &h) == 1 && said("empty file"));
		clen = build_cfrg(cfrg, m68k_arch, 1);
		overwrite_file(pef_path, aux, make_rsrc(aux, (const struct ritem[]){{ CLASSIC_RES_CFRG, 0, cfrg, clen },
			{ CLASSIC_RES_CODE, 0, code0, sizeof code0 }}, 2));
		new_host_at(&h, LOW_HINT + 0x00800000u);  /* no SIZE: 24-bit addressing */
		CHECK("a cfrg 0 with m68k and CODE 0 is a CFM-68K application: prepared here, and refused without its rseg",
			run_main(other, &h) == 1 && said("no m68k application member") && !said("empty file"));
		if (!said("no m68k application member"))
			printf("  output: %s", output);
		overwrite_file(pef_path, aux, make_rsrc(aux, (const struct ritem[]){{ CLASSIC_FOURCC('S', 'T', 'R', ' '), 128, (const uint8_t *)"\x02hi", 3 }}, 1));
		new_host(&h);
		CHECK("a resource file without CODE 0 is not an application and emits no SIZE warning",
			run_main(other, &h) == 1 && said("empty file") && !said("warning:"));
		overwrite_file(pef_path, "bad", 3);
		new_host(&h);
		CHECK("a corrupt .rsrc sidecar fails loudly", run_main(other, &h) == 1 && said("the .rsrc sidecar file is not a resource file"));
	}
#ifdef CFM68K_GEN_DIR
	check_cfm68k_launch();
#endif
	snprintf(pef_path, sizeof pef_path, "%s/no_such_app", tmp_dir);
	new_host(&h);
	CHECK("a missing file fails loudly", run_main(pef_path, &h) == 1 && said("cannot open"));
	new_host(&h); cc.hide_routine = "NewHandle";
	CHECK("a missing CarbonCore routine fails loudly naming it", run_main(app, &h) == 1 && said("NewHandle is not in CarbonCore"));

	setenv(CLASSIC_MODEL_ENV, "68040", 1);
	new_host(&h);
	CHECK("DARLING_M68K_MODEL=68040 sets CPU model 68040 and Gestalt 'cput' 4",
		run_main(app, &h) == CLASSIC_EXIT_RUN_LOOP_PENDING && said("CPU model 68040")
		&& ClassicGestalt(CLASSIC_FOURCC('c', 'p', 'u', 't'), &resp) == 0 && resp == 4);
	unsetenv(CLASSIC_MODEL_ENV);
	FILE *f = tmpfile();
	new_host(&h);
	CHECK("the 68030 launch to compare with is prepared", classic_launch_prepare(&l68030, app, NULL, &h, f) == 0);
	fclose(f);
	setenv(CLASSIC_MODEL_ENV, "68000", 1);
	new_host(&h);
	CHECK("DARLING_M68K_MODEL=68000 refuses regions mapped above 16 MiB", run_main(app, &h) == 1 && said("0x1000000"));
	new_host_at(&h, LOW_HINT); f = tmpfile();
	CHECK("DARLING_M68K_MODEL=68000 prepares below 16 MiB with the 6-byte frame dispatcher and Gestalt 'cput' 0",
		classic_launch_prepare(&l68000, app, NULL, &h, f) == 0 && l68000.model == CLASSIC_MODEL_68000
		&& (l68000.img.dispatcher - l68000.img.support.address) != (l68030.img.dispatcher - l68030.img.support.address)
		&& ClassicGestalt(CLASSIC_FOURCC('c', 'p', 'u', 't'), &resp) == 0 && resp == 0);
	fclose(f);
	CHECK("each launch has a names block of its own, a 68000's below 16 MiB", windowed ? l68000.file_names.host != l68030.file_names.host
		&& l68000.file_names.host != NULL && l68000.file_names.address < 1u << 24 : l68000.file_names.host == NULL);
	classic_launch_free(&l68000);
	classic_launch_free(&l68030);
	if (windowed) {
		unsigned names = 1;

		new_numbered_host(&h, 0); f = tmpfile();
		CHECK("the map of a 68000's names block", classic_launch_prepare(&l68000, app, NULL, &h, f) == 0);
		while (names < maps && mapped_at[names] != l68000.file_names.address)
			names++;
		fclose(f);
		classic_launch_free(&l68000);
		new_numbered_host(&h, names);
		CHECK("a 68000's names block above 16 MiB is refused", run_main(app, &h) == 1 && said("0x1000000") && maps == names);
	}
	CHECK("a launch that is over has none", l68000.file_names.host == NULL && l68030.file_names.host == NULL);

	for (size_t i = 0; i < 4; i++) {
		static const char *const bad[] = { "", "68060", "68030x", "ppc" };
		setenv(CLASSIC_MODEL_ENV, bad[i], 1);
		new_host(&h);
		CHECK("an invalid DARLING_M68K_MODEL is refused loudly with exit status 1",
			run_main(app, &h) == 1 && said("DARLING_M68K_MODEL=") && said("is not a CPU model"));
	}
	unsetenv(CLASSIC_MODEL_ENV);
	check_edges(app, m1_rsrc, m1_len);
	tmp_cleanup();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
