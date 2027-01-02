/* SPDX-License-Identifier: GPL-3.0-only */
/* CFM-68K imports by name (task C4): end-to-end PEF resolution, dual-architecture hosts, bridge dispatch,
   supplemental descriptors, G1b Pascal & C-convention marshalling, fail-loud errors and boundary guards.
   The guest's memory is at its own addresses or, where the host has none of them to give (macOS) or with CLASSIC_TEST_WINDOW=1 in the
   environment, in a window of cfm_host_posix.h. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "cfm_bridge.h"
#include "cfm_host_posix.h"
#include "cfm_launch.h"
#include "cfm_low_probe.h"
#include "cfm_m68k.h"
#include "cfm_qd.h"
#include "cfm_resolve.h"
#include "cfm_run.h"
#include "cfm_test.h"

#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#define STACK_SZ 0x10000u
#define WIN_HINT 0x00100000u

static const uintptr_t hints[] = { 0x10000000u, 0x30000000u, 0x50000000u, 0x70000000u };
static struct cfm_posix posix_state;
static struct cfm_host host;
static struct cfm_m68k eng;
static int windowed;

static uint32_t read32(uint32_t a)
{
	const uint8_t *p = cfm_posix_guest_to_host(&posix_state, a);
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint16_t read16(uint32_t a)
{
	const uint8_t *p = cfm_posix_guest_to_host(&posix_state, a);
	return (uint16_t)((uint16_t)p[0] << 8 | p[1]);
}

static void w16(uint8_t *p, uint16_t v) { put16(p, v); }
static void w32(uint8_t *p, uint32_t v) { put32(p, v); }

/* Fake Darwin library/symbol lookup for host tests */
struct fake_sym { const char *lib, *sym; uint32_t addr; };
static const struct fake_sym *fake_syms;
static size_t n_fake_syms;

static int fake_open_lib(void *ctx, const char *path) { (void)ctx; (void)path; return 1; }
static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *addr)
{
	size_t i;
	(void)ctx;
	(void)path;
	for (i = 0; i < n_fake_syms; i++)
		if (strcmp(fake_syms[i].sym, name) == 0) {
			*addr = fake_syms[i].addr;
			return 1;
		}
	return 0;
}

/* Mock bridge env for InitGraf + InitCursor + SetPortWindowPort through real cfm_bridge_call + cfm_qd_init */
static struct { int cursor_calls, port_change_calls; uint32_t the_port_at, last_port; } br_state;
static uint8_t *br_guest(void *c, uint32_t addr, uint32_t len)
{
	(void)c;
	if (addr < M68K_LOWMEM_SIZE || (len > 0 && addr > UINT32_MAX - (len - 1u)))
		return NULL;
	if (windowed && (addr >= posix_state.window_size || len > posix_state.window_size - addr))
		return NULL;
	return cfm_posix_guest_to_host(&posix_state, addr);
}
static uint32_t br_the_port(void *c) { (void)c; return 0x44332211u; }
static void br_pattern(void *c, enum cfm_qd_pattern w, uint8_t out[CFM_QD_PATTERN_SIZE])
{
	(void)c; memset(out, (int)(0x10 + w), CFM_QD_PATTERN_SIZE);
}
static void br_arrow(void *c, uint8_t out[CFM_QD_CURSOR_SIZE]) { (void)c; memset(out, 0xA5, CFM_QD_CURSOR_SIZE); }
static void br_screen(void *c, uint8_t out[CFM_QD_BITMAP_SIZE]) { (void)c; memset(out, 0x5A, CFM_QD_BITMAP_SIZE); }
static const struct cfm_qd_source br_qd = { NULL, br_the_port, br_pattern, br_arrow, br_screen };
static void br_init_cursor(void *c) { (void)c; br_state.cursor_calls++; }
static void br_change_port(void *c, enum cfm_port_change how, uint32_t a, uint32_t b)
{
	(void)c; (void)how; (void)b;
	br_state.port_change_calls++;
	br_state.last_port = a;
}
static struct cfm_bridge_env br_env = {
	NULL, br_guest, &br_qd, br_init_cursor, NULL, NULL, br_change_port, &br_state.the_port_at, &host
};

/* Host-side mock dispatcher substituting for non-PPC native Mach-O callees during host unit testing. */
static struct {
	int calls, fail_next, c_mix_ok, c_var_ok, disposed;
	uint8_t c_mix_b0;
	uint16_t c_mix_b1;
	uint32_t c_mix_b2, c_mix_flt;
	uint64_t c_mix_dbl;
	uint8_t c_mix_agg[8];
	uint32_t var_fixed, var_extra_i, disp_thread;
	uint32_t nested_tvect, top_arg;
	unsigned nested_depth;
	int nested_sp_below_top;
	uint64_t var_extra_d;
} disp;

static enum cfm_m68k_status test_dispatch(void *ctx, const char *lib, const char *sym, uint32_t target,
	const struct cfm_m68k_arg *args, unsigned nargs, uint32_t sp_after_args, uint32_t hidden_ptr,
	struct cfm_m68k_result *out, struct cfm_m68k_error *err)
{
	(void)ctx; (void)target;
	disp.calls++;
	if (disp.fail_next) {
		disp.fail_next = 0;
		snprintf(err->detail, sizeof err->detail, "injected failure");
		return CFM_M68K_ERR_DISPATCH;
	}
	if (strcmp(lib, "InterfaceLib") == 0 && strcmp(sym, "TickCount") == 0 && nargs == 0) {
		out->scalar = 0x12345678u;
		if (disp.nested_tvect != 0) {
			uint32_t inner = 0;

			disp.nested_depth = eng.depth;
			disp.nested_sp_below_top = cfm_m68k_stack(&eng) < eng.stack_top;
			if (cfm_m68k_call(&eng, disp.nested_tvect, NULL, 0, 0, &inner, err) != CFM_M68K_OK)
				return err->status;
			out->scalar = 0x5000u + inner;
		}
		return CFM_M68K_OK;
	}
	if (strcmp(lib, "ThreadsLib") == 0 && strcmp(sym, "GetCurrentThread") == 0 && nargs == 1) {
		uint8_t tid[4];
		w32(tid, 0x00007777u);
		if (cfm_m68k_write_guest(&eng, args[0].scalar, tid, 4, err) != CFM_M68K_OK)
			return err->status;
		out->scalar = 0;
		return CFM_M68K_OK;
	}
	if (strcmp(lib, "ThreadsLib") == 0 && strcmp(sym, "DisposeThread") == 0 && nargs == 3) {
		disp.disposed = (int)args[2].scalar;
		disp.disp_thread = args[0].scalar;
		out->scalar = 0;
		return CFM_M68K_OK;
	}
	if (strcmp(sym, "top_p") == 0 && nargs == 1) {
		disp.top_arg = args[0].scalar;
		return CFM_M68K_OK;
	}
	if (strcmp(sym, "p_byptr") == 0 && nargs == 2) {
		uint8_t abuf[8];
		uint32_t sum_lo;
		if (cfm_m68k_read_guest(&eng, args[1].scalar, abuf, 8, err) != CFM_M68K_OK)
			return err->status;
		sum_lo = (uint32_t)(((uint32_t)abuf[4] << 24 | (uint32_t)abuf[5] << 16
			| (uint32_t)abuf[6] << 8 | abuf[7]) + args[0].scalar);
		w32(out->bytes, (uint32_t)abuf[0] << 24 | (uint32_t)abuf[1] << 16 | (uint32_t)abuf[2] << 8 | abuf[3]);
		w32(out->bytes + 4, sum_lo);
		out->size = 8;
		return CFM_M68K_OK;
	}
	if (strcmp(sym, "c_mix") == 0 && nargs == 6) {
		disp.c_mix_b0 = (uint8_t)args[0].scalar;
		disp.c_mix_b1 = (uint16_t)args[1].scalar;
		disp.c_mix_b2 = args[2].scalar;
		disp.c_mix_flt = args[3].scalar;
		disp.c_mix_dbl = args[4].f64;
		memcpy(disp.c_mix_agg, args[5].bytes, 8);
		disp.c_mix_ok = 1;
		out->scalar = 0xCAFEu;
		return CFM_M68K_OK;
	}
	if (strcmp(sym, "c_d0_bytes") == 0 && nargs == 0) {
		out->bytes[0] = 0xABu;
		out->bytes[1] = 0xCDu;
		out->size = 2;
		return CFM_M68K_OK;
	}
	if (strcmp(sym, "c_hidden_struct") == 0 && nargs == 1) {
		uint32_t v = args[0].scalar;
		(void)hidden_ptr;
		w32(out->bytes, v);
		w32(out->bytes + 4, v + 7u);
		out->size = 8;
		return CFM_M68K_OK;
	}
	if (strcmp(sym, "c_hidden_dbl") == 0 && nargs == 1) {
		out->f64 = 0x400921FB54442D18ULL;
		return CFM_M68K_OK;
	}
	if (strcmp(sym, "c_var") == 0 && nargs == 1) {
		uint8_t tail[12];
		if (cfm_m68k_read_guest(&eng, sp_after_args, tail, 12, err) != CFM_M68K_OK)
			return err->status;
		disp.var_fixed = args[0].scalar;
		disp.var_extra_i = (uint32_t)tail[0] << 24 | (uint32_t)tail[1] << 16 | (uint32_t)tail[2] << 8 | tail[3];
		disp.var_extra_d = ((uint64_t)tail[4] << 56 | (uint64_t)tail[5] << 48 | (uint64_t)tail[6] << 40
			| (uint64_t)tail[7] << 32 | (uint64_t)tail[8] << 24 | (uint64_t)tail[9] << 16
			| (uint64_t)tail[10] << 8 | tail[11]);
		disp.c_var_ok = 1;
		out->scalar = disp.var_fixed + disp.var_extra_i;
		return CFM_M68K_OK;
	}
	return CFM_M68K_ERR_DISPATCH;
}

struct pef_imp_spec { const char *lib, *sym; uint8_t cls, weak; };
static size_t build_pef(uint8_t *b, size_t cap, const char *arch4, const uint16_t *code, size_t nwords,
	uint32_t data_len, uint32_t a5_off, const uint32_t *exp_code_offs, unsigned nexp,
	const struct pef_imp_spec *imps, unsigned nimp, const uint16_t *relocs, unsigned nreloc, uint32_t has_main)
{
	uint32_t code_len = (uint32_t)(nwords * 2u), code_at = 128u, data_at = code_at + code_len;
	uint32_t loader_at = data_at + data_len, nlib = nimp, sym_at = 56u + 24u * nlib;
	uint32_t rh_at = sym_at + 4u * nimp, reloc_at = rh_at + 12u;
	uint32_t strings_at = reloc_at + 2u * nreloc, str_len = 0, i;
	uint32_t lib_off[16], sym_off[16], exp_off[8];
	char exp_name[16];
	uint8_t *l, *d;

	for (i = 0; i < nimp; i++) {
		lib_off[i] = str_len; str_len += (uint32_t)strlen(imps[i].lib) + 1u;
		sym_off[i] = str_len; str_len += (uint32_t)strlen(imps[i].sym) + 1u;
	}
	for (i = 0; i < nexp; i++) {
		snprintf(exp_name, sizeof exp_name, "e%u", i);
		exp_off[i] = str_len; str_len += (uint32_t)strlen(exp_name) + 1u;
	}
	str_len = (str_len + 3u) & ~3u;
	uint32_t hash_at = strings_at + str_len, keys_at = hash_at + 4u, exports_at = keys_at + 4u * nexp;
	uint32_t loader_len = exports_at + 10u * nexp;
	if (loader_at + loader_len > cap) return 0;
	memset(b, 0, loader_at + loader_len);
	memcpy(b, "Joy!peff", 8); memcpy(b + 8, arch4, 4);
	w32(b + 12, 1); w16(b + 32, 3); w16(b + 34, 2);
	w32(b + 40, 0xFFFFFFFFu); w32(b + 48, code_len); w32(b + 52, code_len); w32(b + 56, code_len);
	w32(b + 60, code_at); b[64] = 0; b[65] = 1; b[66] = 2;
	w32(b + 68, 0xFFFFFFFFu); w32(b + 76, data_len); w32(b + 80, data_len); w32(b + 84, data_len);
	w32(b + 88, data_at); b[92] = 1; b[93] = 1; b[94] = 2;
	w32(b + 96, 0xFFFFFFFFu); w32(b + 112, loader_len); w32(b + 116, loader_at);
	b[120] = 4; b[121] = 1; b[122] = 2;
	for (i = 0; i < nwords; i++) w16(b + code_at + 2u * i, code[i]);
	d = b + data_at;
	for (i = 0; i < nexp; i++) {
		w32(d + 0x20u + 8u * i, exp_code_offs[i]);
		w32(d + 0x20u + 8u * i + 4u, a5_off);
	}
	l = b + loader_at;
	if (has_main) { w32(l, 1u); w32(l + 4, 0x20u); } else { w32(l, 0xFFFFFFFFu); }
	w32(l + 8, 0xFFFFFFFFu); w32(l + 16, 0xFFFFFFFFu);
	w32(l + 24, nlib); w32(l + 28, nimp);
	w32(l + 32, nreloc ? 1u : 0u); w32(l + 36, reloc_at); w32(l + 40, strings_at);
	w32(l + 44, hash_at); w32(l + 48, 0); w32(l + 52, nexp);
	for (i = 0; i < nimp; i++) {
		uint8_t *lib = l + 56u + 24u * i;
		w32(lib, lib_off[i]);
		if (imps[i].weak) lib[20] = 0x40u;
		w32(lib + 12, 1u); w32(lib + 16, i);
		w32(l + sym_at + 4u * i, ((uint32_t)imps[i].cls << 24) | ((uint32_t)imps[i].weak << 31) | sym_off[i]);
		strcpy((char *)(l + strings_at + lib_off[i]), imps[i].lib);
		strcpy((char *)(l + strings_at + sym_off[i]), imps[i].sym);
	}
	if (nreloc) {
		w16(l + rh_at, 1); w32(l + rh_at + 4, nreloc);
		for (i = 0; i < nreloc; i++) w16(l + reloc_at + 2u * i, relocs[i]);
	}
	w32(l + hash_at, nexp << 18);
	for (i = 0; i < nexp; i++) {
		snprintf(exp_name, sizeof exp_name, "e%u", i);
		strcpy((char *)(l + strings_at + exp_off[i]), exp_name);
		w32(l + keys_at + 4u * i, pef_hash_word(exp_name, (uint16_t)strlen(exp_name)));
		w32(l + exports_at + 10u * i, ((uint32_t)PEF_SYMBOL_TVECT << 24) | exp_off[i]);
		w32(l + exports_at + 10u * i + 4u, 0x20u + 8u * i);
		w16(l + exports_at + 10u * i + 8u, 1);
	}
	return loader_at + loader_len;
}

static uint32_t make_hole(void)
{
	size_t pg = (size_t)sysconf(_SC_PAGESIZE);

	if (windowed) {
		uint8_t *base = NULL;
		uint32_t addr = 0;

		if (!host.map(host.ctx, (uint32_t)(2 * pg), &base, &addr))
			return 0;
		if (mprotect(base + pg, pg, PROT_NONE) == 0)
			return addr + (uint32_t)pg;
		host.unmap(host.ctx, base, (uint32_t)(2 * pg));
		return 0;
	}
#ifdef MAP_FIXED_NOREPLACE
	{
		static const uintptr_t where[] = { 0xA0000000u, 0xB0000000u, 0xC0000000u };
		unsigned i;

		for (i = 0; i < sizeof where / sizeof where[0]; i++)
			if (mmap((void *)(where[i] - pg), 2 * pg, PROT_READ | PROT_WRITE,
				MAP_PRIVATE | MAP_ANON | MAP_FIXED_NOREPLACE, -1, 0) == (void *)(where[i] - pg)) {
				if (mprotect((void *)where[i], pg, PROT_NONE) == 0)
					return (uint32_t)where[i];
				munmap((void *)(where[i] - pg), 2 * pg);
			}
	}
#endif
	return 0;
}

static void emit(uint16_t *c, size_t *n, uint16_t w) { c[(*n)++] = w; }
static void store_code_be(uint8_t *dst, const uint16_t *words, size_t n)
{
	size_t i;
	for (i = 0; i < n; i++) w16(dst + 2u * i, words[i]);
}
static void emit_tvect_call(uint16_t *c, size_t *n, uint16_t a5_off)
{
	emit(c, n, 0x226Du); emit(c, n, a5_off);
	emit(c, n, 0x2059u);
	emit(c, n, 0x4E90u);
}

static void test_end_to_end(void)
{
	static const struct pef_imp_spec imps[] = {
		{ "InterfaceLib", "InitGraf", PEF_SYMBOL_TVECT, 0 },
		{ "InterfaceLib", "InitCursor", PEF_SYMBOL_CODE, 0 },
		{ "InterfaceLib", "TickCount", PEF_SYMBOL_TVECT, 0 },
		{ "ThreadsLib", "GetCurrentThread", PEF_SYMBOL_TVECT, 0 },
		{ "ThreadsLib", "DisposeThread", PEF_SYMBOL_TVECT, 0 },
		{ "CarbonLib", "SetPortWindowPort", PEF_SYMBOL_TVECT, 0 },
	};
	static const struct fake_sym syms[] = {
		{ "HIToolbox", "TickCount", 0x22220002u },
		{ "CarbonCore", "GetCurrentThread", 0x22220003u },
		{ "CarbonCore", "DisposeThread", 0x22220004u },
	};
	static const uint16_t relocs[] = {
		0xA000u, 0x0100u,
		0x6000u, 0x6001u, 0x6002u, 0x6003u, 0x6004u, 0x6005u,
		0xA000u, 0x0020u,
		0x4604u /* RelocTVector8 x 5 */
	};
	uint16_t code[256];
	size_t n = 0;
	uint32_t offs[4];

	/* e0: InitGraf(&qd.thePort) + InitCursor() + SetPortWindowPort(0x11223344) -> randSeed */
	offs[0] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x41EDu); emit(code, &n, 0x0020u + CFM_QD_AT_THEPORT);
	emit(code, &n, 0x2F08u); emit_tvect_call(code, &n, 0x0000u);
	emit(code, &n, 0x206Du); emit(code, &n, 0x0004u); emit(code, &n, 0x4E90u);
	emit(code, &n, 0x2F3Cu); emit(code, &n, 0x1122u); emit(code, &n, 0x3344u);
	emit_tvect_call(code, &n, 0x0014u);
	emit(code, &n, 0x202Du); emit(code, &n, 0x0020u + CFM_QD_AT_RANDSEED);
	emit(code, &n, 0x4E75u);

	/* e1: InterfaceLib:TickCount() (genuine 4B Pascal return) */
	offs[1] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x594Fu); /* SUBQ #4,A7 */
	emit_tvect_call(code, &n, 0x0008u);
	emit(code, &n, 0x201Fu); emit(code, &n, 0x4E75u); /* MOVE.L (A7)+,D0; RTS */

	/* e2: ThreadsLib:GetCurrentThread(&tid at A5+0xE0) */
	offs[2] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x554Fu);
	emit(code, &n, 0x41EDu); emit(code, &n, 0x00E0u); emit(code, &n, 0x2F08u);
	emit_tvect_call(code, &n, 0x000Cu);
	emit(code, &n, 0x301Fu); emit(code, &n, 0x48C0u); emit(code, &n, 0x4E75u);

	/* e3: ThreadsLib:DisposeThread(tid=0x7777, NULL, recycle=1 in high byte of word) */
	offs[3] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x554Fu);
	emit(code, &n, 0x2F3Cu); emit(code, &n, 0x0000u); emit(code, &n, 0x7777u);
	emit(code, &n, 0x42A7u);
	emit(code, &n, 0x3F3Cu); emit(code, &n, 0x0100u); /* Boolean true in high byte */
	emit_tvect_call(code, &n, 0x0010u);
	emit(code, &n, 0x301Fu); emit(code, &n, 0x48C0u); emit(code, &n, 0x4E75u);

	uint8_t file[4096];
	size_t flen = build_pef(file, sizeof file, "m68k", code, n, 0x200u, 0x100u, offs, 4, imps, 6, relocs,
		(unsigned)(sizeof relocs / sizeof relocs[0]), 0);
	fake_syms = syms; n_fake_syms = sizeof syms / sizeof syms[0];
	struct cfm_fragment frag; struct cfm_error err; struct cfm_m68k_error merr;
	uint32_t tv[4] = { 0 }, d0 = 0, data_base;
	int (*saved_bridge)(void *, const struct cfm_bridge_routine *, uint32_t *) = host.bridge;

	/* Verify host.bridge == NULL still prepares & runs CFM-68K bridged routines cleanly (Finding 6) */
	host.bridge = NULL;
	CHECK("pef builds", flen != 0);
	if (cfm_prepare(file, flen, &host, &frag, &err) != CFM_OK) {
		failures++;
		host.bridge = saved_bridge;
		return;
	}
	host.bridge = saved_bridge;
	CHECK("cfm_prepare succeeds with host.bridge == NULL", frag.arch == PEF_ARCH_M68K);
	data_base = frag.section_address[1];
	CHECK("TVect import puts {stub, 0}", read32(read32(data_base + 0x100u) + 4u) == 0);
	CHECK("CODE import puts raw stub address", (read32(data_base + 0x104u) >= eng.stubs
		&& read32(data_base + 0x104u) < eng.stubs + 0x10000u));
	CHECK("exports resolve", cfm_find_export(&frag, "e0", &tv[0]) && cfm_find_export(&frag, "e1", &tv[1])
		&& cfm_find_export(&frag, "e2", &tv[2]) && cfm_find_export(&frag, "e3", &tv[3]));
	CHECK("InitGraf + InitCursor + SetPortWindowPort returns randSeed=1",
		cfm_m68k_call(&eng, tv[0], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK
		&& d0 == 1u && br_state.cursor_calls == 1 && br_state.port_change_calls == 1
		&& br_state.last_port == 0x11223344u && br_state.the_port_at == data_base + 0x120u + CFM_QD_AT_THEPORT);
	CHECK("TickCount() returns 4B Pascal result",
		cfm_m68k_call(&eng, tv[1], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0x12345678u);
	disp.nested_tvect = tv[2];
	CHECK("an import's dispatcher can call 68k code on the stack below the import's frame",
		cfm_m68k_call(&eng, tv[1], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0x5000u
		&& disp.nested_depth == 1u && disp.nested_sp_below_top && eng.depth == 0u
		&& read32(data_base + 0x1E0u) == 0x00007777u);
	disp.nested_tvect = 0;
	CHECK("ThreadsLib GetCurrentThread writes ThreadID",
		cfm_m68k_call(&eng, tv[2], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0u
		&& read32(data_base + 0x1E0u) == 0x00007777u);
	CHECK("ThreadsLib DisposeThread unmarshals Boolean true and ThreadID",
		cfm_m68k_call(&eng, tv[3], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0u
		&& disp.disp_thread == 0x00007777u && disp.disposed == 1);
	cfm_fragment_free(&frag);
}

static uint32_t dual_ppc_calls, dual_ppc_last_tvect;
static uint32_t mock_ppc_call(uint32_t tvect, uint32_t arg)
{
	(void)arg;
	dual_ppc_calls++;
	dual_ppc_last_tvect = tvect;
	return 0x55551234u;
}

static uint32_t dual_ppc_host_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	(void)ctx;
	return mock_ppc_call(tvect, arg);
}

static void test_dual_arch(void)
{
	static const uint16_t ret_code[] = { 0x2A51u, 0x702Au, 0x4E75u }; /* D0 = 42; RTS */
	static const uint16_t mrelocs[] = { 0xA000u, 0x0020u, 0x4600u }; /* RelocSetPos 0x20, RelocTVector8 x 1 */
	uint32_t off0 = 0, ppc_res = 0, m68k_res = 0;
	uint8_t ppc_file[2048], m68k_file[2048];
	struct cfm_posix dpos = { 0 }; struct cfm_host dhost;
	struct cfm_fragment pfrag, mfrag; struct cfm_error err;
	size_t plen = build_pef(ppc_file, sizeof ppc_file, "pwpc", ret_code, 3, 0x80u, 0x20u, &off0, 1, NULL, 0, NULL, 0, 1);
	size_t mlen = build_pef(m68k_file, sizeof m68k_file, "m68k", ret_code, 3, 0x80u, 0x20u, &off0, 1, NULL, 0, mrelocs, 3, 1);

	if (windowed) {
		/* reuse posix_state's window so eng and dhost share one guest address space */
		dhost = host;
		dhost.call = dual_ppc_host_call;
	} else {
		cfm_posix_init(&dpos, hints[1], mock_ppc_call, &dhost);
	}
	cfm_m68k_attach_dual(&dhost, &eng);
	CHECK("dual-arch attaches with runs_m68k==0", dhost.runs_m68k == 0 && dhost.m68k_ctx == &eng
		&& dhost.m68k_call != NULL);
	CHECK("dual-arch prepares pwpc fragment", cfm_prepare(ppc_file, plen, &dhost, &pfrag, &err) == CFM_OK
		&& pfrag.arch == PEF_ARCH_PPC);
	CHECK("dual-arch prepares m68k fragment", cfm_prepare(m68k_file, mlen, &dhost, &mfrag, &err) == CFM_OK
		&& mfrag.arch == PEF_ARCH_M68K);
	CHECK("dual-arch cfm_run runs pwpc via host.call",
		cfm_run(&pfrag, &dhost, 0, &ppc_res, &err) == CFM_OK && ppc_res == 0x55551234u && dual_ppc_calls == 1);
	CHECK("dual-arch cfm_run runs m68k via host.m68k_call",
		cfm_run(&mfrag, &dhost, 0, &m68k_res, &err) == CFM_OK && m68k_res == 42u && dual_ppc_calls == 1);
	cfm_fragment_free(&pfrag);
	cfm_fragment_free(&mfrag);
}

static void test_c_conventions_and_guards(void)
{
	static const struct cfm_m68k_slot_desc cslots[] = {
		{ "a", "int8_t", CFM_M68K_KIND_INT, 0, 4, 3, 1, 0 },
		{ "b", "int16_t", CFM_M68K_KIND_INT, 4, 4, 2, 2, 0 },
		{ "c", "int32_t", CFM_M68K_KIND_INT, 8, 4, 0, 4, 0 },
		{ "f", "float", CFM_M68K_KIND_FLOAT, 12, 4, 0, 4, 0 },
		{ "d", "double", CFM_M68K_KIND_DOUBLE, 16, 8, 0, 8, 0 },
		{ "s", "agg8", CFM_M68K_KIND_AGGREGATE, 24, 8, 0, 8, 0 },
		{ "v", "uint32_t", CFM_M68K_KIND_INT, 4, 4, 0, 4, 0 },
		{ "p", "uint32_t", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 },
		{ "dur", "uint32_t", CFM_M68K_KIND_INT, 4, 4, 0, 4, 0 },
		{ "abs", "uint64_t", CFM_M68K_KIND_AGGREGATE, 0, 4, 0, 8, 1 },
	};
	static const struct cfm_m68k_import_desc cimps[] = {
		{ "c_mix", 0, 6, 32, 32, 0, CFM_M68K_CONV_C, CFM_M68K_RES_D0, 4, 0, 0, 0, 0, 0 },
		{ "c_hidden_struct", 6, 1, 8, 8, 0, CFM_M68K_CONV_C, CFM_M68K_RES_HIDDEN, 8, 0, 0, 0, 0, 0 },
		{ "c_hidden_dbl", 6, 1, 8, 8, 0, CFM_M68K_CONV_C, CFM_M68K_RES_HIDDEN, 8, 0, 0, 0, 0, 0 },
		{ "c_var", 7, 1, 4, 0, 1, CFM_M68K_CONV_C, CFM_M68K_RES_D0, 4, 0, 0, 0, 0, 0 },
		{ "c_d0_bytes", 0, 0, 0, 0, 0, CFM_M68K_CONV_C, CFM_M68K_RES_D0, 2, 0, 0, 0, 0, 0 },
		{ "p_byptr", 8, 2, 12, 8, 0, CFM_M68K_CONV_PASCAL, CFM_M68K_RES_STACK, 8, 8, 4, 0, 1, 0 },
	};
	static const struct cfm_m68k_import_table ctab = { cslots, 10, cimps, 6 };
	uint32_t s_mix = 0, s_hs = 0, s_hd = 0, s_var = 0, s_d0b = 0, s_pby = 0, s_dup = 0, s_bad = 0;

	cfm_m68k_set_imports(&eng, &ctab);
	CHECK("c_mix alloc", cfm_m68k_alloc_stub(&eng, "C", "c_mix", 1, NULL, &s_mix) == CFM_M68K_STUB_OK);
	CHECK("dedup returns identical stub", cfm_m68k_alloc_stub(&eng, "C", "c_mix", 1, NULL, &s_dup) == CFM_M68K_STUB_OK
		&& s_dup == s_mix);
	CHECK("c_hidden_struct alloc", cfm_m68k_alloc_stub(&eng, "C", "c_hidden_struct", 2, NULL, &s_hs) == CFM_M68K_STUB_OK);
	CHECK("c_hidden_dbl alloc", cfm_m68k_alloc_stub(&eng, "C", "c_hidden_dbl", 3, NULL, &s_hd) == CFM_M68K_STUB_OK);
	CHECK("c_var alloc", cfm_m68k_alloc_stub(&eng, "C", "c_var", 4, NULL, &s_var) == CFM_M68K_STUB_OK);
	CHECK("c_d0_bytes alloc", cfm_m68k_alloc_stub(&eng, "C", "c_d0_bytes", 5, NULL, &s_d0b) == CFM_M68K_STUB_OK);
	CHECK("p_byptr alloc", cfm_m68k_alloc_stub(&eng, "P", "p_byptr", 6, NULL, &s_pby) == CFM_M68K_STUB_OK);

	uint8_t *pg = NULL; uint32_t pga = 0, d0 = 0;
	CHECK("map guest page", host.map(host.ctx, CFM_PAGE_SIZE, &pg, &pga));
	uint16_t cbuf[64];
	size_t n = 0;
	emit(cbuf, &n, 0x2A51u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0xAABBu); emit(cbuf, &n, 0xCCDDu);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x1122u); emit(cbuf, &n, 0x3344u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x0000u); emit(cbuf, &n, 0x0000u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x4000u); emit(cbuf, &n, 0x0000u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x3F80u); emit(cbuf, &n, 0x0000u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0xDEADu); emit(cbuf, &n, 0xBEEFu);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x0000u); emit(cbuf, &n, 0x1234u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x0000u); emit(cbuf, &n, 0x005Au);
	emit(cbuf, &n, 0x207Cu); emit(cbuf, &n, (uint16_t)(s_mix >> 16)); emit(cbuf, &n, (uint16_t)s_mix);
	emit(cbuf, &n, 0x4E90u); emit(cbuf, &n, 0x4E75u);
	store_code_be(pg + 0x300u, cbuf, n);
	w32(pg + 0x40u, pga + 0x300u); w32(pg + 0x44u, pga);
	struct cfm_m68k_error merr;
	CHECK("c_mix executes & pops 32B cleanly",
		cfm_m68k_call(&eng, pga + 0x40u, NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0xCAFEu
		&& disp.c_mix_ok && disp.c_mix_b0 == 0x5Au && disp.c_mix_b1 == 0x1234u
		&& disp.c_mix_b2 == 0xDEADBEEFu && disp.c_mix_flt == 0x3F800000u
		&& disp.c_mix_dbl == 0x4000000000000000ULL && disp.c_mix_agg[0] == 0x11u && disp.c_mix_agg[7] == 0xDDu);

	/* RES_D0 packs res->bytes when res->size in 1..4 */
	n = 0; emit(cbuf, &n, 0x2A51u);
	emit(cbuf, &n, 0x207Cu); emit(cbuf, &n, (uint16_t)(s_d0b >> 16)); emit(cbuf, &n, (uint16_t)s_d0b);
	emit(cbuf, &n, 0x4E90u); emit(cbuf, &n, 0x4E75u);
	store_code_be(pg + 0x350u, cbuf, n);
	w32(pg + 0x58u, pga + 0x350u); w32(pg + 0x5Cu, pga);
	CHECK("RES_D0 packs big-endian res->bytes when res->size==2",
		cfm_m68k_call(&eng, pga + 0x58u, NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0xABCDu);

	/* Pascal by_pointer + result_by_pointer */
	w32(pg + 0x214u, 100u);
	n = 0; emit(cbuf, &n, 0x2A51u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, (uint16_t)((pga + 0x220u) >> 16)); emit(cbuf, &n, (uint16_t)(pga + 0x220u));
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x0000u); emit(cbuf, &n, 0x0005u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, (uint16_t)((pga + 0x210u) >> 16)); emit(cbuf, &n, (uint16_t)(pga + 0x210u));
	emit(cbuf, &n, 0x207Cu); emit(cbuf, &n, (uint16_t)(s_pby >> 16)); emit(cbuf, &n, (uint16_t)s_pby);
	emit(cbuf, &n, 0x4E90u); emit(cbuf, &n, 0x584Fu);
	emit(cbuf, &n, 0x2039u); emit(cbuf, &n, (uint16_t)((pga + 0x224u) >> 16)); emit(cbuf, &n, (uint16_t)(pga + 0x224u));
	emit(cbuf, &n, 0x4E75u);
	store_code_be(pg + 0x480u, cbuf, n);
	w32(pg + 0x60u, pga + 0x480u); w32(pg + 0x64u, pga);
	CHECK("Pascal by_pointer + result_by_pointer writes 105",
		cfm_m68k_call(&eng, pga + 0x60u, NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 105u
		&& read32(pga + 0x224u) == 105u);

	/* c_hidden_struct & c_hidden_dbl */
	n = 0; emit(cbuf, &n, 0x2A51u);
	emit(cbuf, &n, 0x2F2Fu); emit(cbuf, &n, 0x0008u);
	emit(cbuf, &n, 0x2F2Fu); emit(cbuf, &n, 0x0008u);
	emit(cbuf, &n, 0x207Cu); emit(cbuf, &n, (uint16_t)(s_hs >> 16)); emit(cbuf, &n, (uint16_t)s_hs);
	emit(cbuf, &n, 0x4E90u); emit(cbuf, &n, 0x4E74u); emit(cbuf, &n, 0x0008u);
	store_code_be(pg + 0x380u, cbuf, n);
	w32(pg + 0x48u, pga + 0x380u); w32(pg + 0x4Cu, pga);
	uint32_t hs_args[2] = { pga + 0x200u, 42u };
	CHECK("c_hidden_struct writes 8B & returns hidden_ptr in D0",
		cfm_m68k_call(&eng, pga + 0x48u, hs_args, 2, 0, &d0, &merr) == CFM_M68K_OK
		&& d0 == pga + 0x200u && read32(pga + 0x200u) == 42u && read32(pga + 0x204u) == 49u);

	w16(pg + 0x380u + 12u, (uint16_t)(s_hd >> 16));
	w16(pg + 0x380u + 14u, (uint16_t)s_hd);
	CHECK("c_hidden_dbl writes IEEE double & returns hidden_ptr in D0",
		cfm_m68k_call(&eng, pga + 0x48u, hs_args, 2, 0, &d0, &merr) == CFM_M68K_OK
		&& d0 == pga + 0x200u && read32(pga + 0x200u) == 0x400921FBu && read32(pga + 0x204u) == 0x54442D18u);

	/* Bad hidden_ptr cases incl. nonzero lowmem 0x0100u (kills mut5_oob_lowmem) */
	uint32_t bad_ptrs[6] = { 0u, 0x0100u, 0xFFFFFFFCu, eng.stubs, eng.region_address, make_hole() };
	if (bad_ptrs[5] != 0) bad_ptrs[5] -= 4u;
	unsigned k;
	for (k = 0; k < 6; k++) {
		if (k == 5 && bad_ptrs[5] == 0) continue;
		if (k == 5) w32(cfm_posix_guest_to_host(&posix_state, bad_ptrs[5]), 0x11223344u);
		int prev_calls = disp.calls;
		hs_args[0] = bad_ptrs[k];
		CHECK("bad hidden_ptr faults before dispatch",
			cfm_m68k_call(&eng, pga + 0x48u, hs_args, 2, 0, &d0, &merr) == CFM_M68K_ERR_FAULT
			&& disp.calls == prev_calls);
		if (k == 5)
			CHECK("straddling RW->PROT_NONE leaves first 4 bytes untouched",
				read32(bad_ptrs[5]) == 0x11223344u);
	}
	uint8_t lbuf[4] = { 1, 2, 3, 4 };
	CHECK("read_guest rejects lowmem address 0x0100",
		cfm_m68k_read_guest(&eng, 0x0100u, lbuf, 4, &merr) == CFM_M68K_ERR_FAULT);
	CHECK("write_guest rejects lowmem address 0x0100",
		cfm_m68k_write_guest(&eng, 0x0100u, lbuf, 4, &merr) == CFM_M68K_ERR_FAULT);
	CHECK("call rejects lowmem tvect 0x0100",
		cfm_m68k_call(&eng, 0x0100u, NULL, 0, 0, &d0, &merr) == CFM_M68K_ERR_FAULT
		&& merr.pc == 0 && merr.address == 0x0100u);
	CHECK("read_guest rejects non-stack engine lowmem region",
		cfm_m68k_read_guest(&eng, eng.stack_top, lbuf, 4, &merr) == CFM_M68K_ERR_FAULT);
	CHECK("write_guest rejects non-stack engine lowmem region",
		cfm_m68k_write_guest(&eng, eng.stack_top, lbuf, 4, &merr) == CFM_M68K_ERR_FAULT);

	/* variadic C call */
	n = 0; emit(cbuf, &n, 0x2A51u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x0000u); emit(cbuf, &n, 0x0000u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x4008u); emit(cbuf, &n, 0x0000u);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x0000u); emit(cbuf, &n, 0x000Au);
	emit(cbuf, &n, 0x2F3Cu); emit(cbuf, &n, 0x0000u); emit(cbuf, &n, 0x0014u);
	emit(cbuf, &n, 0x207Cu); emit(cbuf, &n, (uint16_t)(s_var >> 16)); emit(cbuf, &n, (uint16_t)s_var);
	emit(cbuf, &n, 0x4E90u); emit(cbuf, &n, 0x4FEFu); emit(cbuf, &n, 0x0010u); emit(cbuf, &n, 0x4E75u);
	store_code_be(pg + 0x400u, cbuf, n);
	w32(pg + 0x50u, pga + 0x400u); w32(pg + 0x54u, pga);
	CHECK("c_var reads variadic tail & caller pops stack",
		cfm_m68k_call(&eng, pga + 0x50u, NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 30u
		&& disp.c_var_ok && disp.var_fixed == 20u && disp.var_extra_i == 10u
		&& disp.var_extra_d == 0x4008000000000000ULL);

	char msg[256];
	disp.fail_next = 1;
	CHECK("dispatch failure preserves detail and names library & symbol",
		cfm_m68k_call(&eng, pga + 0x50u, NULL, 0, 0, &d0, &merr) == CFM_M68K_ERR_DISPATCH
		&& strstr(merr.detail, "injected failure") != NULL
		&& (cfm_m68k_error_message(&merr, msg, sizeof msg),
			strstr(msg, "\"c_var\"") != NULL && strstr(msg, "\"C\"") != NULL
			&& strstr(msg, "injected failure") != NULL));

	static const struct cfm_m68k_slot_desc bad_slots[] = {
		{ "x", "bad", CFM_M68K_KIND_INT, 0, 4, 0, 4, 2 },
		{ "y", "oob", CFM_M68K_KIND_INT, 4, 4, 0, 4, 0 },
		{ "h", "bad_off", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 },
	};
	static const struct cfm_m68k_import_desc bad_imps[] = {
		{ "bad_byptr", 0, 1, 4, 4, 0, CFM_M68K_CONV_PASCAL, CFM_M68K_RES_NONE, 0, 0, 0, 0, 0, 0 },
		{ "bad_oob", 1, 1, 4, 4, 0, CFM_M68K_CONV_C, CFM_M68K_RES_NONE, 0, 0, 0, 0, 0, 0 },
		{ "bad_hid_off", 2, 1, 8, 8, 0, CFM_M68K_CONV_C, CFM_M68K_RES_HIDDEN, 8, 0, 0, 0, 0, 0 },
	};
	static const struct cfm_m68k_import_table bad_tab = { bad_slots, 3, bad_imps, 3 };
	cfm_m68k_set_imports(&eng, &bad_tab);
	CHECK("by_pointer==2 rejected", cfm_m68k_alloc_stub(&eng, "X", "bad_byptr", 0, NULL, &s_bad) == CFM_M68K_STUB_UNKNOWN);
	CHECK("OOB slot rejected", cfm_m68k_alloc_stub(&eng, "X", "bad_oob", 0, NULL, &s_bad) == CFM_M68K_STUB_UNKNOWN);
	CHECK("RES_HIDDEN slot offset < 4 rejected",
		cfm_m68k_alloc_stub(&eng, "X", "bad_hid_off", 0, NULL, &s_bad) == CFM_M68K_STUB_UNKNOWN);
	cfm_m68k_set_imports(&eng, NULL);
}

static void test_failures_and_oob_pef(void)
{
	static const uint16_t ret[] = { 0x2A51u, 0x4E75u };
	uint32_t off0 = 0;
	uint8_t file[2048];
	struct cfm_fragment frag; struct cfm_error err;
	char msg[256];

	struct pef_imp_spec unk_lib = { "BogusLib", "Foo", PEF_SYMBOL_TVECT, 0 };
	size_t n = build_pef(file, sizeof file, "m68k", ret, 2, 0x80u, 0x20u, &off0, 1, &unk_lib, 1, NULL, 0, 0);
	CHECK("unknown library fails loudly naming library",
		cfm_prepare(file, n, &host, &frag, &err) == CFM_ERR_PEF
		&& err.miss.reason == CFM_MISS_LIBRARY
		&& (cfm_miss_message(&err.miss, msg, sizeof msg), strstr(msg, "BogusLib") != NULL));

	static const struct fake_sym all_syms[] = {
		{ "libSystem", "write", 0x22220009u },
		{ "CarbonCore", "MPCreateTask", 0x2222000Au },
		{ "CarbonCore", "NewThread", 0x2222000Bu },
		{ "NavigationServices", "NavGetFile", 0x2222000Cu },
		{ "HIToolbox", "ModalDialog", 0x2222000Du },
		{ "HIToolbox", "TrackControl", 0x2222000Eu },
		{ "NavigationServices", "NavGetDefaultDialogOptions", 0x2222000Fu },
		{ "NavigationServices", "NavDisposeReply", 0x22220010u },
		{ "NavigationServices", "NavLoad", 0x22220011u },
		{ "NavigationServices", "NavUnload", 0x22220012u },
	};
	fake_syms = all_syms; n_fake_syms = sizeof all_syms / sizeof all_syms[0];

	struct pef_imp_spec stdc_wr = { "StdCLib", "write", PEF_SYMBOL_TVECT, 0 };
	n = build_pef(file, sizeof file, "m68k", ret, 2, 0x80u, 0x20u, &off0, 1, &stdc_wr, 1, NULL, 0, 0);
	CHECK("unmarshalled StdCLib write fails with CFM_MISS_MARSHAL",
		cfm_prepare(file, n, &host, &frag, &err) == CFM_ERR_PEF
		&& err.miss.reason == CFM_MISS_MARSHAL
		&& (cfm_miss_message(&err.miss, msg, sizeof msg),
			strstr(msg, "write") != NULL && strstr(msg, "StdCLib") != NULL));

	/* the same import, weak: write is still not served, so its pointer stays 0 and the load is not refused (RT "Weak Libraries and
	   Symbols"). build_pef marks the library weak too; StdCLib is found here, so it is the symbol's own flag that decides */
	{
		static const uint16_t import_at_40[] = { 0xA000u, 0x0040u, 0x6000u };  /* RelocSetPosition 0x40, RelocSmByImport 0 */
		struct pef_imp_spec weak_wr = { "StdCLib", "write", PEF_SYMBOL_TVECT, 1 };
		int prepared;

		n = build_pef(file, sizeof file, "m68k", ret, 2, 0x80u, 0x20u, &off0, 1, &weak_wr, 1, import_at_40, 3, 0);
		prepared = cfm_prepare(file, n, &host, &frag, &err) == CFM_OK;
		CHECK("a weak import of the unmarshalled StdCLib write does not refuse the load", prepared);
		CHECK("and its pointer is 0", prepared && read32(frag.section_address[1] + 0x40u) == 0);
		if (prepared)
			cfm_fragment_free(&frag);
	}

	/* Darling's Navigation functions take records of Darling's layout, which the dispatch does not convert: the bridge serves no
	   NavigationLib import, including the ones with a row in the generated table (NavLoad)
	   and NavGetFile, which would otherwise be refused for its callbacks */
	static const char *const nav_syms[] = { "NavGetDefaultDialogOptions", "NavDisposeReply", "NavLoad", "NavUnload", "NavGetFile" };
	unsigned ni;
	for (ni = 0; ni < sizeof nav_syms / sizeof nav_syms[0]; ni++) {
		struct pef_imp_spec nav = { "NavigationLib", nav_syms[ni], PEF_SYMBOL_TVECT, 0 };
		n = build_pef(file, sizeof file, "m68k", ret, 2, 0x80u, 0x20u, &off0, 1, &nav, 1, NULL, 0, 0);
		CHECK("a NavigationLib import is refused with CFM_MISS_MARSHAL naming symbol and library",
			cfm_prepare(file, n, &host, &frag, &err) == CFM_ERR_PEF
			&& err.miss.reason == CFM_MISS_MARSHAL
			&& (cfm_miss_message(&err.miss, msg, sizeof msg),
				strstr(msg, nav_syms[ni]) != NULL && strstr(msg, "NavigationLib") != NULL));
	}

	/* A host that names the symbol in its own extra_imports table still gets a stub: that table is the one way to serve NavigationLib */
	{
		static const struct cfm_m68k_slot_desc no_slot = { "x", "int", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 };
		static const struct cfm_m68k_import_desc nav_load = { "NavLoad", 0, 0, 2, 0, 0, CFM_M68K_CONV_PASCAL,
			CFM_M68K_RES_STACK, 2, 0, 2, 0, 0, 0 };
		static const struct cfm_m68k_import_table nav_tab = { &no_slot, 1, &nav_load, 1 };
		struct pef_imp_spec nav = { "NavigationLib", "NavLoad", PEF_SYMBOL_TVECT, 0 };

		cfm_m68k_set_imports(&eng, &nav_tab);
		n = build_pef(file, sizeof file, "m68k", ret, 2, 0x80u, 0x20u, &off0, 1, &nav, 1, NULL, 0, 0);
		int prepared = cfm_prepare(file, n, &host, &frag, &err) == CFM_OK;

		CHECK("an extra_imports table naming a NavigationLib symbol gets a stub", prepared);
		if (prepared)
			cfm_fragment_free(&frag);
		cfm_m68k_set_imports(&eng, NULL);
	}

	/* A NavigationLib row of the generated table is refused under any library name. The host finds each symbol below, so only
	   the marshal lookup can refuse the import. */
	{
		static const struct fake_sym lib_syms[] = {
			{ "NavigationServices", "NavLoad", 0x22220011u },
			{ "HIToolbox", "TickCount", 0x22220013u },
		};
		static const struct { const char *lib, *sym; } wrong[] = {
			{ "InterfaceLib", "NavLoad" },
			{ "AppearanceLib", "NavLoad" },
		};
		struct pef_imp_spec right = { "InterfaceLib", "TickCount", PEF_SYMBOL_TVECT, 0 };
		uint32_t stub = 0;
		unsigned wi;
		int prepared;

		fake_syms = lib_syms; n_fake_syms = sizeof lib_syms / sizeof lib_syms[0];
		for (wi = 0; wi < sizeof wrong / sizeof wrong[0]; wi++) {
			struct pef_imp_spec imp = { wrong[wi].lib, wrong[wi].sym, PEF_SYMBOL_TVECT, 0 };

			n = build_pef(file, sizeof file, "m68k", ret, 2, 0x80u, 0x20u, &off0, 1, &imp, 1, NULL, 0, 0);
			prepared = cfm_prepare(file, n, &host, &frag, &err) == CFM_OK;
			CHECK("a NavigationLib symbol imported under another library name is refused with CFM_MISS_MARSHAL",
				!prepared && err.miss.reason == CFM_MISS_MARSHAL
				&& (cfm_miss_message(&err.miss, msg, sizeof msg),
					strstr(msg, wrong[wi].sym) != NULL && strstr(msg, wrong[wi].lib) != NULL));
			if (prepared)
				cfm_fragment_free(&frag);
			CHECK("and gets no stub", cfm_m68k_alloc_stub(&eng, wrong[wi].lib, wrong[wi].sym, 0, NULL, &stub)
				== CFM_M68K_STUB_UNKNOWN);
		}
		CHECK("nor under its own name in another case",
			cfm_m68k_alloc_stub(&eng, "navigationlib", "NavLoad", 0, NULL, &stub) == CFM_M68K_STUB_UNKNOWN);
		n = build_pef(file, sizeof file, "m68k", ret, 2, 0x80u, 0x20u, &off0, 1, &right, 1, NULL, 0, 0);
		prepared = cfm_prepare(file, n, &host, &frag, &err) == CFM_OK;
		CHECK("a row of another library is served", prepared);
		if (prepared)
			cfm_fragment_free(&frag);
		fake_syms = all_syms; n_fake_syms = sizeof all_syms / sizeof all_syms[0];
	}

	/* All required callback & Mixed Mode refusals on CFM-68K (Finding 2) */
	static const struct { const char *lib, *sym; } cb_cases[] = {
		{ "InterfaceLib", "ModalDialog" },
		{ "InterfaceLib", "TrackControl" },
		{ "InterfaceLib", "NewRoutineDescriptor" },
		{ "InterfaceLib", "CallUniversalProc" },
		{ "CarbonLib", "MPCreateTask" },
		{ "ThreadsLib", "NewThread" },
	};
	unsigned ci;
	for (ci = 0; ci < sizeof cb_cases / sizeof cb_cases[0]; ci++) {
		struct pef_imp_spec imp = { cb_cases[ci].lib, cb_cases[ci].sym, PEF_SYMBOL_TVECT, 0 };
		n = build_pef(file, sizeof file, "m68k", ret, 2, 0x80u, 0x20u, &off0, 1, &imp, 1, NULL, 0, 0);
		CHECK("CFM-68K callback/Mixed Mode import refused with CFM_MISS_CALLBACK",
			cfm_prepare(file, n, &host, &frag, &err) == CFM_ERR_PEF
			&& err.miss.reason == CFM_MISS_CALLBACK);
	}

	struct pef_imp_spec yield_imp = { "ThreadsLib", "YieldToAnyThread", PEF_SYMBOL_TVECT, 0 };
	n = build_pef(file, sizeof file, "m68k", ret, 2, 0x80u, 0x20u, &off0, 1, &yield_imp, 1, NULL, 0, 0);
	w32(file + 128u + 4u + 0x80u + 56u + 12u, 99u);
	CHECK("OOB PEF import count rejected before prepare",
		cfm_prepare(file, n, &host, &frag, &err) == CFM_ERR_PEF);
}

static void test_stub_capacity(void)
{
	struct cfm_m68k cap_eng;
	struct cfm_m68k_error merr;
	static const struct cfm_m68k_slot_desc sl = { "x", "int", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 };
	static const struct cfm_m68k_import_desc im = { "YieldToAnyThread", 0, 0, 2, 0, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_STACK, 2, 0, 2, 0, 0, 0 };
	static const struct cfm_m68k_import_table tb = { &sl, 1, &im, 1 };
	uint32_t stub = 0, limit = 0x10000u / 2u - CFM_M68K_FIRST_NATIVE, k;

	CHECK("open capacity engine", cfm_m68k_open(&cap_eng, &host, M68K_MODEL_68020, STACK_SZ, &merr) == CFM_M68K_OK);
	cfm_m68k_set_imports(&cap_eng, &tb);
	for (k = 0; k < limit; k++) {
		if (cfm_m68k_alloc_stub(&cap_eng, "ThreadsLib", "YieldToAnyThread", k + 1u, NULL, &stub) != CFM_M68K_STUB_OK)
			break;
	}
	CHECK("allocates full native stub page capacity (32512)", k == limit);
	CHECK("next distinct stub returns CFM_M68K_STUB_MEMORY",
		cfm_m68k_alloc_stub(&cap_eng, "ThreadsLib", "YieldToAnyThread", limit + 9u, NULL, &stub) == CFM_M68K_STUB_MEMORY);
	cfm_m68k_close(&cap_eng);
}

static int hook_calls;

static int hook_serve(void *ctx, struct cfm_m68k *m, uint32_t stub, struct cfm_m68k_cpu *cpu, const char **why)
{
	(void)ctx; (void)m; (void)stub; (void)cpu; (void)why;
	hook_calls++;
	return CFM_M68K_SERVE_RESUME;
}

/* Import stubs and a serve hook number native stubs from the same place: an engine has one or the other */
static void test_hook_exclusion(void)
{
	struct cfm_m68k other;
	struct cfm_m68k_cpu cpu;
	struct cfm_m68k_error merr;
	uint32_t stub = 0, d0;

	CHECK("a fresh engine opens", cfm_m68k_open(&other, &host, M68K_MODEL_68020, STACK_SZ, &merr) == CFM_M68K_OK);
	other.hooks.serve = hook_serve;
	CHECK("an engine with a serve hook refuses import stubs, with a status of its own",
		cfm_m68k_alloc_stub(&other, "InterfaceLib", "TickCount", 0, NULL, &stub) == CFM_M68K_STUB_HOOKED
		&& cfm_m68k_host_stub(&other, "InterfaceLib", "TickCount", 0, NULL, &stub) == CFM_M68K_STUB_HOOKED
		&& other.nimport_stubs == 0);
	other.hooks.serve = NULL;
	CHECK("and takes them again without it", cfm_m68k_alloc_stub(&other, "InterfaceLib", "TickCount", 0, NULL, &stub)
		== CFM_M68K_STUB_OK);
	cfm_m68k_close(&other);

	/* eng has import stubs by now: a hook installed after them is refused when a run starts */
	CHECK("the engine under test has import stubs", eng.nimport_stubs != 0);
	eng.hooks.serve = hook_serve;
	memset(&cpu, 0, sizeof cpu);
	cpu.sr = 0x2000u;
	cpu.a[7] = cfm_m68k_stack(&eng);
	cpu.pc = cfm_m68k_return_address(&eng);
	CHECK("cfm_m68k_call refuses an engine that has both",
		cfm_m68k_call(&eng, 0x08000000u, NULL, 0, 0, &d0, &merr) == CFM_M68K_ERR_DISPATCH
		&& strstr(merr.detail, "serve hook") != NULL);
	CHECK("cfm_m68k_exec refuses it too", cfm_m68k_exec(&eng, &cpu, &merr) == CFM_M68K_ERR_DISPATCH
		&& strstr(merr.detail, "serve hook") != NULL && hook_calls == 0 && eng.depth == 0);
	eng.hooks.serve = NULL;
}

/* Serves the routine at the first native stub as a trap is: the 68k code goes on at the return address. An FPU exception goes back to the
   instruction that took it, as RTE does, and an A-line word to the one after it. */
static struct { int calls, dz, lines, stopped; uint32_t dz_pc; } served;
static int fpu_serve(void *ctx, struct cfm_m68k *m, uint32_t stub, struct cfm_m68k_cpu *cpu, const char **why)
{
	struct cfm_m68k_error e;
	uint8_t w[8];

	(void)ctx;
	if ((stub != CFM_M68K_FIRST_NATIVE && stub != 50u && stub != 10u)
		|| cfm_m68k_read_guest(m, cpu->a[7], w, stub < CFM_M68K_FIRST_NATIVE ? 8 : 4, &e) != CFM_M68K_OK) {
		served.stopped++;
		*why = "an unexpected stop";
		return CFM_M68K_SERVE_STOP;
	}
	if (stub < CFM_M68K_FIRST_NATIVE) {
		cpu->sr = (uint16_t)((uint16_t)w[0] << 8 | w[1]);
		cpu->pc = (uint32_t)w[2] << 24 | (uint32_t)w[3] << 16 | (uint32_t)w[4] << 8 | w[5];
		cpu->a[7] += 8;
		if (stub == 50u) {
			served.dz++;
			served.dz_pc = cpu->pc;
		} else {
			served.lines++;
			cpu->pc += 2;
		}
		return CFM_M68K_SERVE_RESUME;
	}
	served.calls++;
	cpu->d[0] = 0x77u;
	cpu->pc = (uint32_t)w[0] << 24 | (uint32_t)w[1] << 16 | (uint32_t)w[2] << 8 | w[3];
	cpu->a[7] += 4;
	return CFM_M68K_SERVE_RESUME;
}

/* What the hook does not see of a run stays with it while a call is served: the FPU's registers, and an exception that waits for the next FPU
   instruction */
static void test_served_fpu(void)
{
	static const uint16_t code[] = {
		0xF23C, 0x9000, 0x0000, 0x0410,  /* FMOVE.L #$410,FPCR: DZ enabled, round to zero */
		0xF23C, 0x4200, 0x0000, 0x0004,  /* FMOVE.L #4,FP4, and so on to FP7 */
		0xF23C, 0x4280, 0x0000, 0x0005,
		0xF23C, 0x4300, 0x0000, 0x0006,
		0xF23C, 0x4380, 0x0000, 0x0007,
		0x4EB9, 0x0000, 0x0000,          /* JSR the native routine */
		0xF204, 0x6200, 0xF205, 0x6280,  /* FMOVE.L FP4,D4, and so on to FP7,D7 */
		0xF206, 0x6300, 0xF207, 0x6380,
		0xF203, 0xB000,                  /* FMOVE.L FPCR,D3 */
		0xF23C, 0x4000, 0x0000, 0x0001,  /* FMOVE.L #1,FP0 */
		0xF23C, 0x4020, 0x0000, 0x0000,  /* FDIV.L #0,FP0 */
		0x4EB9, 0x0000, 0x0000,
		0xF280, 0x0000,                  /* FNOP */
		0x4E75,                          /* RTS */
	};
	enum { JSR1 = 20, JSR2 = 41, FNOP_AT = 44 };
	struct cfm_m68k other;
	struct cfm_m68k_cpu cpu;
	struct cfm_m68k_error merr;
	uint8_t *page = NULL, w[4];
	uint32_t at = 0;
	size_t i;

	CHECK("an engine for a served call opens", cfm_m68k_open(&other, &host, M68K_MODEL_68030, STACK_SZ, &merr) == CFM_M68K_OK);
	CHECK("a page for its code", host.map(host.ctx, CFM_PAGE_SIZE, &page, &at));
	if (page == NULL) {
		cfm_m68k_close(&other);
		return;
	}
	for (i = 0; i < sizeof code / sizeof code[0]; i++)
		w16(page + 2 * i, code[i]);
	w32(page + 2 * (JSR1 + 1), cfm_m68k_native_address(&other, CFM_M68K_FIRST_NATIVE));
	w32(page + 2 * (JSR2 + 1), cfm_m68k_native_address(&other, CFM_M68K_FIRST_NATIVE));
	memset(&served, 0, sizeof served);
	other.hooks.serve = fpu_serve;
	memset(&cpu, 0, sizeof cpu);
	cpu.sr = 0x2000u;
	cpu.pc = at;
	cpu.a[7] = cfm_m68k_stack(&other) - 4u;
	w32(w, cfm_m68k_return_address(&other));
	CHECK("its return address is written", cfm_m68k_write_guest(&other, cpu.a[7], w, 4, &merr) == CFM_M68K_OK);
	CHECK("68k code that calls a served routine twice returns", cfm_m68k_exec(&other, &cpu, &merr) == CFM_M68K_OK
		&& served.calls == 2 && served.stopped == 0 && cpu.d[0] == 0x77u && cpu.a[7] == cfm_m68k_stack(&other));
	CHECK("FP4 to FP7 survive the call", cpu.d[4] == 4u && cpu.d[5] == 5u && cpu.d[6] == 6u && cpu.d[7] == 7u);
	CHECK("and so does FPCR", cpu.d[3] == 0x410u);
	CHECK("a division by zero before the call is taken by the FPU instruction after it, once", served.dz == 1
		&& served.dz_pc == at + 2 * FNOP_AT);
	cfm_m68k_close(&other);
}

/* A routine called back from a served call halts the CPU (the MMU of a 68030 on), and the hook goes on as if nothing had happened: the nested call and
   any other call then end at once with CFM_M68K_ERR_CPU_HALTED, and so does the outer run, which must not go on with the MMU the halted routine left.
   What must not run after the halt is STOP #$2000: the outer code ends with it, and so does the routine that the second nested call starts. The
   halted routine leaves TT0 on for program space, so the engine still fetches code, and only a data access fails: a run that starts anyway
   would not end with CPU_HALTED but with CFM_M68K_ERR_HALT (the STOP), which is how a missing refusal shows. The CPU_HALTED of the refusals
   names the pc of the halt. Last case of its engine. */
static struct { int calls; enum cfm_m68k_status nested, again; uint32_t halt_at, stop_at, nested_pc, again_pc; char again_text[160]; } halted_serve;
static int halt_hook(void *ctx, struct cfm_m68k *m, uint32_t stub, struct cfm_m68k_cpu *cpu, const char **why)
{
	struct cfm_m68k_error e;
	struct cfm_m68k_cpu inner;
	uint8_t w[4];

	(void)ctx;
	if (stub != CFM_M68K_FIRST_NATIVE || cfm_m68k_read_guest(m, cpu->a[7], w, 4, &e) != CFM_M68K_OK) {
		*why = "an unexpected stop";
		return CFM_M68K_SERVE_STOP;
	}
	halted_serve.calls++;
	cpu->pc = (uint32_t)w[0] << 24 | (uint32_t)w[1] << 16 | (uint32_t)w[2] << 8 | w[3];
	cpu->a[7] += 4;
	memset(&inner, 0, sizeof inner);
	inner.sr = 0x2000u;
	inner.pc = halted_serve.halt_at;
	inner.a[7] = cfm_m68k_stack(m) - 4u;
	w32(w, cfm_m68k_return_address(m));
	cfm_m68k_write_guest(m, inner.a[7], w, 4, &e);
	halted_serve.nested = cfm_m68k_exec(m, &inner, &e);
	halted_serve.nested_pc = e.address;
	inner.pc = halted_serve.stop_at;
	inner.a[7] = cfm_m68k_stack(m) - 4u;
	halted_serve.again = cfm_m68k_exec(m, &inner, &e);
	halted_serve.again_pc = e.address;
	cfm_m68k_error_message(&e, halted_serve.again_text, sizeof halted_serve.again_text);
	return CFM_M68K_SERVE_RESUME;
}

static void test_served_halt(void)
{
	static const uint16_t code[] = {
		0x4EB9, 0x0000, 0x0000,          /* JSR the native routine */
		0x4E72, 0x2000,                  /* STOP #$2000: the outer run must not get here */
	};
	static const uint16_t halt[] = {
		0x41FA, 0x0012, 0x43FA, 0x0012,  /* LEA data(PC),A0; LEA data+4(PC),A1 */
		0xF010, 0x0800, 0xF011, 0x4000,  /* PMOVE (A0),TT0; PMOVE (A1),TC */
		0x2010, 0x4E75,                  /* MOVE.L (A0),D0: no translation table, the second fault halts the CPU; RTS */
		0x00FF, 0x8160, 0x80C0, 0xAA00,  /* TT0: FC 6, all of memory; TC: on, 4 KiB pages */
	};
	struct cfm_m68k other;
	struct cfm_m68k_cpu cpu;
	struct cfm_m68k_error merr;
	uint8_t *page = NULL, w[4];
	uint32_t at = 0;
	size_t i;
	enum cfm_m68k_status st;
	char text[160];

	CHECK("an engine for the halt opens", cfm_m68k_open(&other, &host, M68K_MODEL_68030, STACK_SZ, &merr) == CFM_M68K_OK);
	CHECK("a page for its code", host.map(host.ctx, CFM_PAGE_SIZE, &page, &at));
	if (page == NULL) {
		cfm_m68k_close(&other);
		return;
	}
	for (i = 0; i < sizeof code / sizeof code[0]; i++)
		w16(page + 2 * i, code[i]);
	for (i = 0; i < sizeof halt / sizeof halt[0]; i++)
		w16(page + 0x100 + 2 * i, halt[i]);
	w32(page + 2, cfm_m68k_native_address(&other, CFM_M68K_FIRST_NATIVE));
	w16(page + 0x200, 0x4E72);  /* STOP #$2000, for the second nested call */
	w16(page + 0x202, 0x2000);
	memset(&halted_serve, 0, sizeof halted_serve);
	halted_serve.halt_at = at + 0x100;
	halted_serve.stop_at = at + 0x200;
	other.hooks.serve = halt_hook;
	memset(&cpu, 0, sizeof cpu);
	cpu.sr = 0x2000u;
	cpu.pc = at;
	cpu.a[7] = cfm_m68k_stack(&other) - 4u;
	w32(w, cfm_m68k_return_address(&other));
	CHECK("its return address is written", cfm_m68k_write_guest(&other, cpu.a[7], w, 4, &merr) == CFM_M68K_OK);
	alarm(10);
	st = cfm_m68k_exec(&other, &cpu, &merr);
	alarm(0);
	cfm_m68k_error_message(&merr, text, sizeof text);
	CHECK("the outer run ends with CPU_HALTED when a nested routine halted the CPU, and does not run its STOP", st == CFM_M68K_ERR_CPU_HALTED
		&& halted_serve.calls == 1);
	if (st != CFM_M68K_ERR_CPU_HALTED)
		printf("  the outer run said: %s\n", text);
	CHECK("the nested call ended with CPU_HALTED, at a pc of the halted routine", halted_serve.nested == CFM_M68K_ERR_CPU_HALTED
		&& halted_serve.nested_pc >= halted_serve.halt_at && halted_serve.nested_pc < halted_serve.halt_at + 0x40);
	CHECK("a call after the halt ends at once with it, without running its STOP", halted_serve.again == CFM_M68K_ERR_CPU_HALTED);
	if (halted_serve.again != CFM_M68K_ERR_CPU_HALTED)
		printf("  the second nested call said: %s\n", halted_serve.again_text);
	CHECK("and the outer run and that call name the pc of the halt, not 0", merr.address == halted_serve.nested_pc
		&& halted_serve.again_pc == halted_serve.nested_pc);
	cfm_m68k_close(&other);
}

/* The registers of the block that the hook does not see at all: VBR and the stack pointer that is not in use. In user mode an exception is on
   the supervisor's stack, and the program goes on with its own. */
static void test_served_stacks(void)
{
	static const uint16_t code[] = {
		0x4E7B, 0x1801,                  /* MOVEC D1,VBR */
		0x207C, 0x1234, 0x5678, 0x4E60,  /* MOVEA.L #$12345678,A0; MOVE A0,USP */
		0x4EB9, 0x0000, 0x0000,          /* JSR the native routine */
		0x4E69, 0x4E7A, 0x2801,          /* MOVE USP,A1; MOVEC VBR,D2 */
		0x4E67, 0x46FC, 0x0000,          /* MOVE A7,USP; MOVE #0,SR: user mode, with A7 and SSP the same */
		0xA000, 0x280F, 0xA000, 0x2A0F,  /* an A-line word; MOVE.L A7,D4; another one; MOVE.L A7,D5 */
		0x4FEF, 0xFFC0, 0xA000, 0x2C0F,  /* LEA -64(A7),A7; an A-line word; MOVE.L A7,D6 */
		0x4EB9, 0x0000, 0x0000, 0x2E0F,  /* JSR the native routine; MOVE.L A7,D7 */
		0x4FEF, 0x0040, 0x4E75,          /* LEA 64(A7),A7; RTS */
	};
	enum { JSR1 = 6, JSR2 = 23, TABLE = 0x400 };
	struct cfm_m68k other;
	struct cfm_m68k_cpu cpu;
	struct cfm_m68k_error merr;
	uint8_t *page = NULL, w[4];
	uint32_t at = 0, sp;
	size_t i;

	CHECK("an engine for the stacks opens", cfm_m68k_open(&other, &host, M68K_MODEL_68030, STACK_SZ, &merr) == CFM_M68K_OK);
	CHECK("a page for its code", host.map(host.ctx, CFM_PAGE_SIZE, &page, &at));
	if (page == NULL) {
		cfm_m68k_close(&other);
		return;
	}
	for (i = 0; i < sizeof code / sizeof code[0]; i++)
		w16(page + 2 * i, code[i]);
	w32(page + 2 * (JSR1 + 1), cfm_m68k_native_address(&other, CFM_M68K_FIRST_NATIVE));
	w32(page + 2 * (JSR2 + 1), cfm_m68k_native_address(&other, CFM_M68K_FIRST_NATIVE));
	for (i = 0; i < 256; i++)
		w32(page + TABLE + 4 * i, cfm_m68k_native_address(&other, (uint32_t)i));
	memset(&served, 0, sizeof served);
	other.hooks.serve = fpu_serve;
	memset(&cpu, 0, sizeof cpu);
	sp = cfm_m68k_stack(&other) - 4u;
	cpu.sr = 0x2000u;
	cpu.pc = at;
	cpu.a[7] = sp;
	cpu.d[1] = at + TABLE;
	w32(w, cfm_m68k_return_address(&other));
	CHECK("its return address is written", cfm_m68k_write_guest(&other, sp, w, 4, &merr) == CFM_M68K_OK);
	CHECK("68k code that goes to user mode returns", cfm_m68k_exec(&other, &cpu, &merr) == CFM_M68K_OK
		&& served.calls == 2 && served.lines == 3 && served.stopped == 0 && (cpu.sr & 0x2000u) == 0);
	CHECK("USP and VBR survive a served call", cpu.a[1] == 0x12345678u && cpu.d[2] == at + TABLE);
	CHECK("A7 is the same after each of two exceptions in user mode", cpu.d[4] == sp && cpu.d[5] == sp);
	CHECK("also when the user's stack is not the supervisor's", cpu.d[6] == sp - 64u && cpu.d[7] == sp - 64u && cpu.a[7] == sp + 4u);
	CHECK("and SSP is where it was", read32(other.regs + (uint32_t)offsetof(struct m68k_regs, ssp)) == sp);
	cfm_m68k_close(&other);
}

/* A call at the very top of the stack, and the checks that keep the arguments of an import and the guest accessors inside it */
static void test_frame_bounds(void)
{
	static const struct cfm_m68k_slot_desc slots[] = { { "a", "uint32_t", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 } };
	static const struct cfm_m68k_import_desc imps[] = {
		{ "top_p", 0, 1, 4, 4, 0, CFM_M68K_CONV_PASCAL, CFM_M68K_RES_NONE, 0, 0, 0, 0, 0, 0 },
		{ "pops_p", 0, 1, 4, 8, 0, CFM_M68K_CONV_PASCAL, CFM_M68K_RES_NONE, 0, 0, 0, 0, 0, 0 },
	};
	static const struct cfm_m68k_import_table tab = { slots, 1, imps, 2 };
	struct cfm_m68k_cpu cpu;
	struct cfm_m68k_error merr;
	uint8_t w[8];
	uint32_t top_stub = 0, pops_stub = 0, top = eng.stack_top;
	int calls;

	cfm_m68k_set_imports(&eng, &tab);
	CHECK("an import with a stack arg alloc", cfm_m68k_alloc_stub(&eng, "T", "top_p", 0, NULL, &top_stub) == CFM_M68K_STUB_OK);
	CHECK("an import that pops more than its arguments is refused",
		cfm_m68k_alloc_stub(&eng, "T", "pops_p", 0, NULL, &pops_stub) == CFM_M68K_STUB_UNKNOWN);

	/* [return address][arg] ends exactly at the top of the stack */
	w32(w, cfm_m68k_return_address(&eng)); w32(w + 4, 0xA1B2C3D4u);
	memset(&cpu, 0, sizeof cpu);
	cpu.sr = 0x2000u; cpu.pc = top_stub; cpu.a[7] = top - 8u;
	CHECK("the frame is written", cfm_m68k_write_guest(&eng, top - 8u, w, 8, &merr) == CFM_M68K_OK);
	CHECK("an import called with its arguments at the top of the stack is served and pops them",
		cfm_m68k_exec(&eng, &cpu, &merr) == CFM_M68K_OK && disp.top_arg == 0xA1B2C3D4u && cpu.a[7] == top);

	/* the argument would lie above the top of the stack */
	calls = disp.calls;
	memset(&cpu, 0, sizeof cpu);
	cpu.sr = 0x2000u; cpu.pc = top_stub; cpu.a[7] = top - 4u;
	CHECK("an import whose arguments are above the top of the stack is a fault, not a call",
		cfm_m68k_exec(&eng, &cpu, &merr) == CFM_M68K_ERR_FAULT && disp.calls == calls);

	CHECK("a read that ends at the last byte of the stack is served",
		cfm_m68k_read_guest(&eng, top - 4u, w, 4, &merr) == CFM_M68K_OK);
	CHECK("a read that has one byte above the stack is refused",
		cfm_m68k_read_guest(&eng, top - 3u, w, 4, &merr) == CFM_M68K_ERR_FAULT);
	CHECK("and so is a write", cfm_m68k_write_guest(&eng, top - 3u, w, 4, &merr) == CFM_M68K_ERR_FAULT);
	cfm_m68k_set_imports(&eng, NULL);
}

int main(void)
{
	struct cfm_m68k_error merr;
	unsigned h;
	int opened = 0, low = 0;

	for (h = 0; h < sizeof hints / sizeof hints[0] && !opened && !cfm_test_window_asked(); h++) {
		if (!cfm_test_probe_low_space(hints[h]))
			continue;
		low = 1;
		cfm_posix_init(&posix_state, hints[h], NULL, &host);
		host.open_library = fake_open_lib;
		host.lookup = fake_lookup;
		if (cfm_m68k_open(&eng, &host, M68K_MODEL_68020, STACK_SZ, &merr) == CFM_M68K_OK)
			opened = 1;
	}
	if (!low) {
		if (!cfm_test_engine_window(&posix_state, WIN_HINT, &host))
			return cfm_test_window_refused();
		windowed = 1;
		host.open_library = fake_open_lib;
		host.lookup = fake_lookup;
		if (cfm_m68k_open(&eng, &host, M68K_MODEL_68020, STACK_SZ, &merr) == CFM_M68K_OK)
			opened = 1;
	}
	if (!opened) {
		cfm_posix_destroy_window(&posix_state);
		printf("FAIL: the engine could not be created at any of the addresses tried\n");
		return 1;
	}
	cfm_m68k_attach(&eng, &host);
	cfm_m68k_set_bridge_env(&eng, &br_env);
	cfm_m68k_set_dispatch(&eng, test_dispatch, NULL);

	test_end_to_end();
	test_dual_arch();
	test_c_conventions_and_guards();
	test_failures_and_oob_pef();
	test_stub_capacity();
	test_served_fpu();
	test_served_stacks();
	test_served_halt();
	test_frame_bounds();
	test_hook_exclusion();

	cfm_m68k_close(&eng);
	cfm_posix_destroy_window(&posix_state);
	printf("%d/%d checks passed\n", checks - failures, checks);
	return failures ? 1 : 0;
}
