/* SPDX-License-Identifier: GPL-3.0-only */
/* CFM-68K imports by name (task C4): end-to-end PEF resolution, dual-architecture hosts, bridge dispatch,
   supplemental descriptors, G1b Pascal & C-convention marshalling, fail-loud errors and boundary guards.
   Exits 77 if no low-4 GiB addresses can be mapped. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "cfm_bridge.h"
#include "cfm_host_posix.h"
#include "cfm_launch.h"
#include "cfm_m68k.h"
#include "cfm_qd.h"
#include "cfm_resolve.h"
#include "cfm_run.h"
#include "cfm_test.h"

#include <stdlib.h>

#define STACK_SZ 0x10000u

static const uintptr_t hints[] = { 0x10000000u, 0x30000000u, 0x50000000u, 0x70000000u };
static struct cfm_posix posix_state;
static struct cfm_host host;
static struct cfm_m68k eng;

static uint32_t read32(uint32_t a)
{
	const uint8_t *p = (const uint8_t *)(uintptr_t)a;
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint16_t read16(uint32_t a)
{
	const uint8_t *p = (const uint8_t *)(uintptr_t)a;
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
	return (uint8_t *)(uintptr_t)addr;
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
static struct { int calls, fail_next, disposed; uint32_t disp_thread; } disp;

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
	if (strcmp(lib, "NavigationLib") == 0 && strcmp(sym, "NavGetDefaultDialogOptions") == 0 && nargs == 1) {
		uint32_t p = args[0].scalar;
		uint8_t buf[16];
		if (p == 0) { out->scalar = (uint32_t)(uint16_t)(int16_t)-50; return CFM_M68K_OK; }
		memset(buf, 0, sizeof buf);
		w32(buf + 2, 0x000093E4u);
		w16(buf + 6, 0xFFFFu);
		w16(buf + 8, 0xFFFFu);
		if (cfm_m68k_write_guest(&eng, p, buf, sizeof buf, err) != CFM_M68K_OK)
			return err->status;
		out->scalar = 0;
		return CFM_M68K_OK;
	}
	if (strcmp(lib, "NavigationLib") == 0 && (strcmp(sym, "NavLoad") == 0 || strcmp(sym, "NavDisposeReply") == 0)) {
		out->scalar = 0;
		return CFM_M68K_OK;
	}
	if (strcmp(lib, "InterfaceLib") == 0 && strcmp(sym, "TickCount") == 0 && nargs == 0) {
		out->scalar = 0x12345678u;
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
	if (strcmp(sym, "p_byptr") == 0 && nargs == 2) {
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
		w32(l + sym_at + 4u * i, ((uint32_t)imps[i].cls << 24) | ((uint32_t)imps[i].weak << 27) | sym_off[i]);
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
		{ "NavigationLib", "NavGetDefaultDialogOptions", PEF_SYMBOL_TVECT, 0 },
		{ "InterfaceLib", "TickCount", PEF_SYMBOL_TVECT, 0 },
		{ "ThreadsLib", "GetCurrentThread", PEF_SYMBOL_TVECT, 0 },
		{ "ThreadsLib", "DisposeThread", PEF_SYMBOL_TVECT, 0 },
		{ "CarbonLib", "SetPortWindowPort", PEF_SYMBOL_TVECT, 0 },
	};
	static const struct fake_sym syms[] = {
		{ "NavigationServices", "NavGetDefaultDialogOptions", 0x22220001u },
		{ "HIToolbox", "TickCount", 0x22220002u },
		{ "CarbonCore", "GetCurrentThread", 0x22220003u },
		{ "CarbonCore", "DisposeThread", 0x22220004u },
	};
	static const uint16_t relocs[] = {
		0xA000u, 0x0100u,
		0x6000u, 0x6001u, 0x6002u, 0x6003u, 0x6004u, 0x6005u, 0x6006u,
		0xA000u, 0x0020u,
		0x4605u /* RelocTVector8 x 6 */
	};
	uint16_t code[256];
	size_t n = 0;
	uint32_t offs[6];

	/* e0: InitGraf(&qd.thePort) + InitCursor() + SetPortWindowPort(0x11223344) -> randSeed */
	offs[0] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x41EDu); emit(code, &n, 0x0020u + CFM_QD_AT_THEPORT);
	emit(code, &n, 0x2F08u); emit_tvect_call(code, &n, 0x0000u);
	emit(code, &n, 0x206Du); emit(code, &n, 0x0004u); emit(code, &n, 0x4E90u);
	emit(code, &n, 0x2F3Cu); emit(code, &n, 0x1122u); emit(code, &n, 0x3344u);
	emit_tvect_call(code, &n, 0x0018u);
	emit(code, &n, 0x202Du); emit(code, &n, 0x0020u + CFM_QD_AT_RANDSEED);
	emit(code, &n, 0x4E75u);

	/* e1: NavGetDefaultDialogOptions(&opts at A5+0xC0) -> OSErr */
	offs[1] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x554Fu);
	emit(code, &n, 0x41EDu); emit(code, &n, 0x00C0u); emit(code, &n, 0x2F08u);
	emit_tvect_call(code, &n, 0x0008u);
	emit(code, &n, 0x301Fu); emit(code, &n, 0x48C0u); emit(code, &n, 0x4E75u);

	/* e2: NavGetDefaultDialogOptions(NULL) -> paramErr (-50) */
	offs[2] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x554Fu); emit(code, &n, 0x42A7u);
	emit_tvect_call(code, &n, 0x0008u);
	emit(code, &n, 0x301Fu); emit(code, &n, 0x48C0u); emit(code, &n, 0x4E75u);

	/* e3: InterfaceLib:TickCount() (genuine 4B Pascal return) */
	offs[3] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x594Fu); /* SUBQ #4,A7 */
	emit_tvect_call(code, &n, 0x000Cu);
	emit(code, &n, 0x201Fu); emit(code, &n, 0x4E75u); /* MOVE.L (A7)+,D0; RTS */

	/* e4: ThreadsLib:GetCurrentThread(&tid at A5+0xE0) */
	offs[4] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x554Fu);
	emit(code, &n, 0x41EDu); emit(code, &n, 0x00E0u); emit(code, &n, 0x2F08u);
	emit_tvect_call(code, &n, 0x0010u);
	emit(code, &n, 0x301Fu); emit(code, &n, 0x48C0u); emit(code, &n, 0x4E75u);

	/* e5: ThreadsLib:DisposeThread(tid=0x7777, NULL, recycle=1 in high byte of word) */
	offs[5] = (uint32_t)(n * 2u);
	emit(code, &n, 0x2A51u); emit(code, &n, 0x554Fu);
	emit(code, &n, 0x2F3Cu); emit(code, &n, 0x0000u); emit(code, &n, 0x7777u);
	emit(code, &n, 0x42A7u);
	emit(code, &n, 0x3F3Cu); emit(code, &n, 0x0100u); /* Boolean true in high byte */
	emit_tvect_call(code, &n, 0x0014u);
	emit(code, &n, 0x301Fu); emit(code, &n, 0x48C0u); emit(code, &n, 0x4E75u);

	uint8_t file[4096];
	size_t flen = build_pef(file, sizeof file, "m68k", code, n, 0x200u, 0x100u, offs, 6, imps, 7, relocs,
		(unsigned)(sizeof relocs / sizeof relocs[0]), 0);
	fake_syms = syms; n_fake_syms = sizeof syms / sizeof syms[0];
	struct cfm_fragment frag; struct cfm_error err; struct cfm_m68k_error merr;
	uint32_t tv[6] = { 0 }, d0 = 0, data_base;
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
		&& cfm_find_export(&frag, "e2", &tv[2]) && cfm_find_export(&frag, "e3", &tv[3])
		&& cfm_find_export(&frag, "e4", &tv[4]) && cfm_find_export(&frag, "e5", &tv[5]));
	CHECK("InitGraf + InitCursor + SetPortWindowPort returns randSeed=1",
		cfm_m68k_call(&eng, tv[0], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK
		&& d0 == 1u && br_state.cursor_calls == 1 && br_state.port_change_calls == 1
		&& br_state.last_port == 0x11223344u && br_state.the_port_at == data_base + 0x120u + CFM_QD_AT_THEPORT);
	CHECK("NavGetDefaultDialogOptions(&opts) writes defaults",
		cfm_m68k_call(&eng, tv[1], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0u
		&& read16(data_base + 0x1C0u) == 0u && read32(data_base + 0x1C2u) == 0x000093E4u
		&& read32(data_base + 0x1C6u) == 0xFFFFFFFFu);
	CHECK("NavGetDefaultDialogOptions(NULL) returns paramErr (-50)",
		cfm_m68k_call(&eng, tv[2], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && (int32_t)d0 == -50);
	CHECK("TickCount() returns 4B Pascal result",
		cfm_m68k_call(&eng, tv[3], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0x12345678u);
	CHECK("ThreadsLib GetCurrentThread writes ThreadID",
		cfm_m68k_call(&eng, tv[4], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0u
		&& read32(data_base + 0x1E0u) == 0x00007777u);
	CHECK("ThreadsLib DisposeThread unmarshals Boolean true and ThreadID",
		cfm_m68k_call(&eng, tv[5], NULL, 0, 0, &d0, &merr) == CFM_M68K_OK && d0 == 0u
		&& disp.disp_thread == 0x00007777u && disp.disposed == 1);
	cfm_fragment_free(&frag);
}

int main(void)
{
	struct cfm_m68k_error merr;
	unsigned h;
	int opened = 0;

	for (h = 0; h < sizeof hints / sizeof hints[0] && !opened; h++) {
		cfm_posix_init(&posix_state, hints[h], NULL, &host);
		host.open_library = fake_open_lib;
		host.lookup = fake_lookup;
		if (cfm_m68k_open(&eng, &host, M68K_MODEL_68020, STACK_SZ, &merr) == CFM_M68K_OK)
			opened = 1;
	}
	if (!opened)
		return 77;
	cfm_m68k_attach(&eng, &host);
	cfm_m68k_set_bridge_env(&eng, &br_env);
	cfm_m68k_set_dispatch(&eng, test_dispatch, NULL);

	test_end_to_end();
	test_dual_arch();
	cfm_m68k_close(&eng);
	printf("%d/%d checks passed\n", checks - failures, checks);
	return failures ? 1 : 0;
}
