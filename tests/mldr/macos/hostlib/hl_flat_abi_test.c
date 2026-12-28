/* SPDX-License-Identifier: GPL-3.0-only */
/* Host-only unit driver of the x86_64 and ppc paths of hl_flat.c and hl_abi.c: fake register frames over a 6 GiB
 * window (guest pointers above 4 GiB), big-endian guest memory for ppc, and the bind limits of both. Builds like
 * hl_flat_test.c, with hl_abi.c added to the sources. */
#define HL_TEST 1 /* hl_win_reset and hl_engines_reset: two windows in one process */
#include "../../../../src/startup/mldr/macos/hostlib/hl_flat.h"
#include "../../../../src/startup/mldr/macos/host/ha_cpu.h"
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

extern const struct emu_hl_library emu_hl_lib_trivial;
extern void (*malloc_logger)(uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);

#define HI 0x100000000ull
#define LOW_WIN 0x100000u /* the ppc window: the first 1 MiB of the same memory */
static int checks, bad;
#define CHECK(c) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static uint8_t *m;
static struct hl_win win64, winppc;
static void *prov;

/* The engine and the window are global state of the host: install the window of the case, then dispatch. */
#define DISP(b, fn, w, f) (hl_win_reset(), hl_win_set(&(w)), hl_host_seal(), hl_dispatch(b, fn, f))

static void reg_engines(void);

static int bind(const char *name, int abi, struct hl_bound *b)
{
	char err[160];
	return hl_bind(&emu_hl_lib_trivial, (size_t)hl_find(&emu_hl_lib_trivial, name), abi, b, err, sizeof err);
}

/* An x86_64 call with the arguments in rdi, rsi, rdx, r10, r8, r9; rcx holds a value the reader must not use. */
static int32_t x64(const char *name, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3)
{
	struct hl_bound b;
	struct hl_x64_frame f = { a0, a1, a2, 0xdeadbeefdeadbeefull, 0, 0, a3, 0, 0 };
	if (bind(name, EMU_HL_ABI_X86_64, &b) || !dlsym(prov, name)) { bad++; return 1; }
	int32_t rc = DISP(&b, dlsym(prov, name), win64, &f);
	CHECK((uint32_t)rc == (uint32_t)f.rax);
	return rc;
}

static int32_t ppc(const char *name, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
	struct hl_bound b;
	struct hl_ppc_frame f = { { 0, 0, 0, a0, a1, a2, a3, 0x11111111, 0x22222222, 0x33333333, 0x44444444 } };
	if (bind(name, EMU_HL_ABI_PPC32, &b) || !dlsym(prov, name)) { bad++; return 1; }
	int32_t rc = DISP(&b, dlsym(prov, name), winppc, &f);
	CHECK((uint32_t)rc == f.r[3]);
	return rc;
}

static void wr32(uint64_t g, uint32_t v) { *(uint32_t *)(m + g) = v; }
/* What th_rects computes, from host-order points (x, y, w, h) per element. */
static uint32_t refsum(const int32_t *v, unsigned n)
{
	uint32_t s = 0;
	for (unsigned i = 0; i < 4 * n; i++) s = s * 31u + (uint32_t)v[i];
	return s;
}
static void pts(int32_t *v, unsigned n) /* distinct, with negative and large values */
{
	for (unsigned i = 0; i < n; i++) {
		v[4 * i] = (int32_t)(i * 3 + 1); v[4 * i + 1] = -(int32_t)(i + 2);
		v[4 * i + 2] = (int32_t)(i * i * 1000 + 7); v[4 * i + 3] = (int32_t)(0x7ffffe00u + i);
	}
}

static uint32_t rd32(uint64_t g) { return *(uint32_t *)(m + g); }
static uint32_t rbe32(uint64_t g)
{
	return (uint32_t)m[g] << 24 | (uint32_t)m[g + 1] << 16 | (uint32_t)m[g + 2] << 8 | m[g + 3];
}

/* The limits of bind, exactly: 4 copied buffers and 256 bytes are fine on every arch, 5 and 257 are not. */
static void limits(void)
{
	static const char strings[] = "\0rec257\0rec256\0bufs5\0bufs4\0args7\0bufs4o\0ones5";
	static const struct emu_hl_type types[] = {
		{ EMU_HL_SINT, 0, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 0 },
		{ EMU_HL_STRUCT, 0, 0, 0, 1, { 257, 257, 257 }, { 1, 1, 1 }, 0 },
		{ EMU_HL_POINTER, 0, 1, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 0 },
		{ EMU_HL_POINTER, 0, 0, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 0 },
		{ EMU_HL_STRUCT, 0, 0, 0, 1, { 256, 256, 256 }, { 1, 1, 1 }, 0 },
		{ EMU_HL_POINTER, 0, 4, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 0, 1, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 1, 1, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 2, 5, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 7, 4, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 15, 7, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 11, 4, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 22, 5, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
	};
	static const struct emu_hl_field fields[] = { { 0, 0, 0, 0, { 0, 0, 0 }, 0 } };
	static const uint16_t params[] = { 2, 5, 3, 3, 3, 3, 5, 3, 3, 3, 5, 5, 5, 5, 3, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 3, 3 };
	static const struct emu_hl_ann anns[] = { { 0, 0, 0 } };
	static const struct emu_hl_func funcs[] = { { 1, 6, 0, 0 }, { 8, 7, 0, 0 }, { 15, 8, 0, 0 }, { 21, 9, 0, 0 },
		{ 27, 10, 0, 0 }, { 33, 11, 0, 0 }, { 40, 12, 0, 0 } };
	static const char *why[7][3] = { { "256 bytes", "256 bytes", "256 bytes" }, { 0 }, { "4 copied", "4 copied", "4 copied" }, { 0 }, { 0 }, { 0 },
		{ "4 copied", "4 copied", "4 copied" } };
	const struct emu_hl_library lib = { .name = "l", .soname = "l", .strings = strings, .types = types, .ntypes = 13,
		.fields = fields, .params = params, .anns = anns, .funcs = funcs, .nfuncs = 7 };
	for (size_t i = 0; i < 7; i++)
		for (int abi = 0; abi < 3; abi++) {
			struct hl_bound b;
			char err[160] = "";
			int rc = hl_bind(&lib, i, abi, &b, err, sizeof err);
			CHECK(why[i][abi] ? rc == -1 && strstr(err, why[i][abi]) : rc == 0);
		}
}

/* Host functions of this driver, for what the provider cannot show: a status with an out value, a partial write,
 * and arguments 7 and 8. */
static int32_t setout(int32_t *out, int32_t v) { *out = 0x01020304; return v; }
static int deny_writes;
static int32_t partial(int32_t *r) { r[0] = 9; deny_writes = 1; return 0; }
static int ck(const void *host, uint64_t len, int acc)
{
	uint64_t lo = (uint64_t)((const uint8_t *)host - m);
	(void)len;
	if (lo >= 0x1400 && lo < 0x1500) return !(acc & HL_ACC_R); /* write-only memory */
	return !(deny_writes && (acc & HL_ACC_W));
}
/* Writes into its argument, which the bridge declared const: only a copy may change. */
static int32_t scribble(int32_t *r) { r[0] = 0x77; return r[1]; }
static int32_t sum7(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f, int32_t g)
{
	return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g;
}
static int32_t sum8(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f, int32_t g, int32_t h)
{
	return sum7(a, b, c, d, e, f, g) + 8 * h;
}

static void host_fns(void)
{
	static const char strings[] = "\0partial\0setout\0sum7\0sum8\0scribble";
	static const struct emu_hl_type types[] = {
		{ EMU_HL_SINT, 0, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 0 },
		{ EMU_HL_STRUCT, 0, 0, 0, 2, { 8, 8, 8 }, { 4, 4, 4 }, 0 },
		{ EMU_HL_POINTER, 0, 0, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 0 },
		{ EMU_HL_POINTER, 0, 1, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 0, 2, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 2, 1, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 3, 7, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 10, 8, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
		{ EMU_HL_POINTER, EMU_HL_F_CONST, 1, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 18, 1, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
	};
	static const struct emu_hl_field fields[] = { { 0, 0, 0, 0, { 0, 0, 0 }, 0 }, { 0, 0, 0, 0, { 32, 32, 32 }, 0 } };
	static const uint16_t params[] = { 2, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8 };
	static const struct emu_hl_ann anns[] = { { 1, EMU_HL_A_OUT, 0 }, { 1, EMU_HL_A_OUT, 0 } };
	static const struct emu_hl_func funcs[] = { { 1, 5, 0, 1 }, { 9, 4, 1, 1 }, { 16, 6, 2, 0 }, { 21, 7, 2, 0 }, { 26, 9, 2, 0 } };
	const struct emu_hl_library lib = { .name = "h", .soname = "h", .strings = strings, .types = types, .ntypes = 10,
		.fields = fields, .params = params, .anns = anns, .funcs = funcs, .nfuncs = 5 };
	struct hl_bound pt, so, s7, s8;
	char err[160];
	CHECK(!hl_bind(&lib, 0, EMU_HL_ABI_PPC32, &pt, err, sizeof err));
	CHECK(!hl_bind(&lib, 1, EMU_HL_ABI_PPC32, &so, err, sizeof err));
	/* a provider that sets an out value and fails: the guest sees the value, the same on i386 and ppc */
	struct hl_i386_frame fi = { 0x8000, 0 };
	uint32_t *st = (uint32_t *)(m + 0x8000);
	st[0] = 0; st[1] = 0x1000; st[2] = (uint32_t)-7;
	struct hl_bound so386;
	CHECK(!hl_bind(&lib, 1, EMU_HL_ABI_I386, &so386, err, sizeof err));
	CHECK(DISP(&so386, (void *)setout, winppc, &fi) == -7 && rd32(0x1000) == 0x01020304);
	struct hl_ppc_frame fp = { { 0, 0, 0, 0x1100, (uint32_t)-7 } };
	CHECK(DISP(&so, (void *)setout, winppc, &fp) == -7 && rbe32(0x1100) == 0x01020304);
	/* an out-only struct the provider writes in part: the rest keeps the guest's bytes */
	m[0x1200] = 0x11; m[0x1201] = 0x22; m[0x1202] = 0x33; m[0x1203] = 0x44;
	memset(m + 0x1204, 0x5a, 4);
	fp = (struct hl_ppc_frame){ { 0, 0, 0, 0x1200 } };
	CHECK(DISP(&pt, (void *)partial, winppc, &fp) == 0 && rbe32(0x1200) == 9 && m[0x1204] == 0x5a);
	/* the guest took the memory away during the call: nothing is written back, the status stays */
	struct hl_win winck = { m, LOW_WIN, ck };
	deny_writes = 0;
	memset(m + 0x1300, 0xaa, 8);
	fp = (struct hl_ppc_frame){ { 0, 0, 0, 0x1300 } };
	CHECK(DISP(&pt, (void *)partial, winck, &fp) == 0 && m[0x1300] == 0xaa);
	deny_writes = 0;
	/* an out-only buffer in memory that cannot be read starts zeroed, and is written back whole */
	deny_writes = 0;
	memset(m + 0x1400, 0x5a, 8);
	fp = (struct hl_ppc_frame){ { 0, 0, 0, 0x1400 } };
	CHECK(DISP(&pt, (void *)partial, winck, &fp) == 0 && rbe32(0x1400) == 9 && m[0x1404] == 0);
	deny_writes = 0;
	/* a const struct is read-only for the provider: it can scribble on its copy, the guest keeps its bytes */
	struct hl_bound sc;
	CHECK(!hl_bind(&lib, 4, EMU_HL_ABI_I386, &sc, err, sizeof err));
	st[0] = 0; st[1] = 0x1500;
	*(uint32_t *)(m + 0x1500) = 0x11; *(uint32_t *)(m + 0x1504) = 0x22;
	CHECK(DISP(&sc, (void *)scribble, winppc, &fi) == 0x22 && rd32(0x1500) == 0x11);
	/* x86_64 arguments 7 and 8 come from the stack, at rsp + 8 and rsp + 16 */
	CHECK(!hl_bind(&lib, 2, EMU_HL_ABI_X86_64, &s7, err, sizeof err));
	CHECK(!hl_bind(&lib, 3, EMU_HL_ABI_X86_64, &s8, err, sizeof err));
	uint64_t sp = HI + 0x6000;
	uint64_t *stk = (uint64_t *)(m + sp);
	stk[0] = 0; stk[1] = (uint32_t)-7; stk[2] = 0xffffffff00000005ull;
	struct hl_x64_frame fx = { 1, (uint32_t)-2, 3, 0xdeadbeefull, 5, 6, 4, 0, sp };
	CHECK(DISP(&s7, (void *)sum7, win64, &fx) == sum7(1, -2, 3, 4, 5, 6, -7));
	CHECK(DISP(&s8, (void *)sum8, win64, &fx) == sum8(1, -2, 3, 4, 5, 6, -7, 5));
	fx.rsp = 6ull * 1024 * 1024 * 1024 - 16; /* the return address and argument 7 fit, argument 8 is past the end */
	CHECK(DISP(&s7, (void *)sum7, win64, &fx) == sum7(1, -2, 3, 4, 5, 6, 0));
	CHECK(DISP(&s8, (void *)sum8, win64, &fx) == HL_E_FAULT);
	fx.rsp = 0xfffffffffffffff8ull;
	CHECK(DISP(&s7, (void *)sum7, win64, &fx) == HL_E_FAULT);
	/* a binding whose guest arch has no engine registered: refused */
	hl_engines_reset();
	CHECK(DISP(&s7, (void *)sum7, win64, &fx) == HL_E_FAULT);
	hl_engines_reset(); /* DISP sealed */
	reg_engines();
	/* a host that forgot the seal gets faults, not a working window */
	struct hl_bound ta;
	struct hl_x64_frame fu = { 1, 2, 0x1000, 0, 0, 0, 0, 0, 0 };
	CHECK(!bind("th_add", EMU_HL_ABI_X86_64, &ta));
	hl_win_reset();
	hl_win_set(&win64);
	CHECK(hl_dispatch(&ta, (void *)sum7, &fu) == HL_E_FAULT);
	hl_host_seal();
	CHECK(hl_dispatch(&ta, dlsym(prov, "th_add"), &fu) == 0 && rd32(0x1000) == 3);
}

static void reg_engines(void)
{
	CHECK(!hl_register_engine(EMU_HL_ABI_I386, &hl_abi_i386));
	CHECK(!hl_register_engine(EMU_HL_ABI_X86_64, &hl_abi_x86_64));
	CHECK(!hl_register_engine(EMU_HL_ABI_PPC32, &hl_abi_ppc32));
}

static unsigned long allocs;
static void count_alloc(uint32_t t, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t r, uint32_t s)
{
	(void)a; (void)b; (void)c; (void)r; (void)s;
	if (t & 2) allocs++;
}

int main(int argc, char **argv)
{
	if (argc < 2 || !(prov = dlopen(argv[1], RTLD_NOW))) {
		printf("usage: hl_flat_abi_test libtrivial.dylib\n");
		return 2;
	}
	uint64_t size = 6ull << 30;
	m = mmap(0, size, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_NORESERVE, -1, 0);
	if (m == MAP_FAILED) return 2;
	win64 = (struct hl_win){ m, size, 0 };
	winppc = (struct hl_win){ m, LOW_WIN, 0 };
	reg_engines();
	limits();
	host_fns();

	/* x86_64: pointers above 4 GiB, with a different value at the address their low 32 bits name */
	memset(m + 0x2000, 0xff, 100);
	for (int i = 0; i < 100; i++) m[HI + 0x2000 + (unsigned)i] = (uint8_t)(i + 1);
	*(uint32_t *)(m + 0x1000) = 0xabababab;
	CHECK(x64("th_sum", HI + 0x2000, 100, HI + 0x1000, 0) == 0 && rd32(HI + 0x1000) == 5050 && rd32(0x1000) == 0xabababab);
	memset(m + 0x5000, 0x77, 16);
	CHECK(x64("th_fill", HI + 0x5000, 0, 0, 0) == 0 && *(int32_t *)(m + HI + 0x5000) == -2 && m[0x5000] == 0x77);
	{ const void *const *last = dlsym(prov, "th_last"); /* the provider sees a stack copy, never the guest address */
	  CHECK(last && *last && ((uintptr_t)*last & 15) == 0 && ((const uint8_t *)*last < m || (const uint8_t *)*last >= m + size)); }
	CHECK(m[HI + 0x500c] == 0xa0 && *(int16_t *)(m + HI + 0x5008) == -3);
	CHECK(x64("th_add", 2, (uint32_t)-5, HI + 0x1000, 0) == 0 && (int32_t)rd32(HI + 0x1000) == -3);
	CHECK(x64("th_add", 1, 1, 6ull << 30, 0) == HL_E_FAULT && x64("th_add", 1, 1, size - 2, 0) == HL_E_FAULT);
	{ static const uint32_t in[7] = { 7, 0x100, 0x200, 0x300, 1000, 2000, 3000 }; /* arrays of 32-bit integers, above 4 GiB */
	  memcpy(m + HI + 0x6100, in, sizeof in);
	  CHECK(x64("th_planes", HI + 0x6100, 0, 0, 0) == 0 && rd32(HI + 0x6100) == 7 && rd32(HI + 0x6108) == 0x201
		&& rd32(HI + 0x610c) == 0x302 && rd32(HI + 0x6114) == 2001 && rd32(HI + 0x6118) == 3002); }
	{ /* th_rects on x86_64: above 4 GiB, the count register with garbage in its high half */
	  int32_t v[4 * 16];
	  const void *volatile *last = dlsym(prov, "th_last");
	  pts(v, 16);
	  memcpy(m + HI + 0x6400, v, sizeof v);
	  memset(m + 0x6400, 0xee, sizeof v); /* what the low 32 bits of the address name */
	  *last = NULL; wr32(HI + 0x1200, 0xdead);
	  CHECK(x64("th_rects", HI + 0x6400, 0xdeadbeef00000010ull, HI + 0x1200, 0) == 0 && rd32(HI + 0x1200) == refsum(v, 16));
	  CHECK(*last && ((uintptr_t)*last & 15) == 0 && ((const uint8_t *)*last < m || (const uint8_t *)*last >= m + size));
	  CHECK(x64("th_rects", HI + 0x6400, 0xdeadbeef00000011ull, HI + 0x1200, 0) == HL_E_LIMIT);
	  CHECK(x64("th_rects", 0, 17, HI + 0x1200, 0) == -1 && x64("th_rects", size - 256, 16, HI + 0x1200, 0) == 0);
	  CHECK(x64("th_rects", size - 255, 16, HI + 0x1200, 0) == HL_E_FAULT);
	  CHECK(x64("th_rects", 0xffffffffffffff00ull, 16, HI + 0x1200, 0) == HL_E_FAULT); }
	CHECK(x64("th_open", 3, HI + 0x1100, 0, 0) == 0);
	uint32_t h = rd32(HI + 0x1100);
	CHECK(x64("th_wait", h, 1000000, 0, 0) == 0);
	CHECK(x64("th_ring_read", h, HI + 0x3000, 16, HI + 0x1004) == 0 && rd32(HI + 0x1004) == 3 && m[HI + 0x3002] == 2);
	CHECK(x64("th_close", h, 0, 0, 0) == 0);

	/* ppc: big-endian guest memory, values swapped by field width, byte buffers left alone */
	CHECK(ppc("th_add", 2, (uint32_t)-5, 0x1000, 0) == 0 && rbe32(0x1000) == 0xfffffffdu);
	CHECK(ppc("th_add", 0x7fffffff, 1, 0x1000, 0) == 0 && rbe32(0x1000) == 0x80000000u);
	CHECK(ppc("th_fill", 0x5000, 0, 0, 0) == 0);
	{ static const uint8_t want[16] = { 0xff, 0xff, 0xff, 0xfe, 0x80, 0, 0, 1, 0xff, 0xfd, 0x12, 0x34, 0xa0, 0xa1,
		0xa2, 0xa3 };
	  CHECK(memcmp(m + 0x5000, want, 16) == 0); }
	{ static const uint8_t in[16] = { 0, 0, 0, 5, 0, 0, 0, 7, 0xff, 0xfe, 0, 3, 1, 2, 3, 4 };
	  static const uint8_t want[16] = { 0, 0, 0, 15, 0, 0, 0, 21, 0xff, 0xfa, 0, 9, 3, 6, 9, 12 };
	  memcpy(m + 0x4100, in, 16);
	  CHECK(ppc("th_scale", 0x4100, 3, 0, 0) == 0 && memcmp(m + 0x4100, want, 16) == 0); }
	{ /* big-endian arrays: every element swapped on its own, in order (distinct values show a wrong swap) */
	  static const uint8_t in[28] = { 0, 0, 0, 7, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0, 0x03, 0xe8, 0, 0, 0x07, 0xd0, 0, 0, 0x0b, 0xb8 };
	  static const uint8_t want[28] = { 0, 0, 0, 7, 0, 0, 1, 0, 0, 0, 2, 1, 0, 0, 3, 2, 0, 0, 0x03, 0xe8, 0, 0, 0x07, 0xd1, 0, 0, 0x0b, 0xba };
	  memcpy(m + 0x4200, in, 28);
	  CHECK(ppc("th_planes", 0x4200, 0, 0, 0) == 0 && memcmp(m + 0x4200, want, 28) == 0); }
	{ /* th_rects on ppc: every field of every element swapped, in order */
	  int32_t v[4 * 16];
	  pts(v, 16);
	  for (unsigned i = 0; i < 64; i++) for (int k = 0; k < 4; k++) m[0x4400 + 4 * i + (unsigned)k] = (uint8_t)((uint32_t)v[i] >> (24 - 8 * k));
	  CHECK(ppc("th_rects", 0x4400, 16, 0x1200, 0) == 0 && rbe32(0x1200) == refsum(v, 16));
	  CHECK(ppc("th_rects", 0x4400, 1, 0x1200, 0) == 0 && rbe32(0x1200) == refsum(v, 1));
	  CHECK(ppc("th_rects", 0x4400, 17, 0x1200, 0) == HL_E_LIMIT && ppc("th_rects", 0, 1, 0x1200, 0) == -1);
	  memcpy(m + LOW_WIN - 256, m + 0x4400, 256);
	  CHECK(ppc("th_rects", LOW_WIN - 256, 16, 0x1200, 0) == 0 && rbe32(0x1200) == refsum(v, 16));
	  CHECK(ppc("th_rects", LOW_WIN - 255, 16, 0x1200, 0) == HL_E_FAULT); }
	memcpy(m + 0x2200, "\x01\x02\x03\x04\x05\x06\x07\x08\x09", 9);
	CHECK(ppc("th_sum", 0x2200, 9, 0x1000, 0) == 0 && rbe32(0x1000) == 45);
	memcpy(m + 0x2300, "hello", 6);
	CHECK(ppc("th_strlen", 0x2300, 0x1000, 0, 0) == 0 && rbe32(0x1000) == 5);
	CHECK(ppc("th_add", 1, 1, LOW_WIN - 2, 0) == HL_E_FAULT && ppc("th_add", 1, 1, 0, 0) == -1);
	CHECK(ppc("th_fill", LOW_WIN - 15, 0, 0, 0) == HL_E_FAULT);
	CHECK(ppc("th_open", 5, 0x1100, 0, 0) == 0);
	h = rbe32(0x1100);
	CHECK(ppc("th_wait", h, 1000000, 0, 0) == 0);
	memset(m + 0x3000, 0x99, 16);
	CHECK(ppc("th_ring_read", h, 0x3000, 16, 0x1104) == 0 && rbe32(0x1104) == 5);
	CHECK(m[0x3000] == 0 && m[0x3001] == 1 && m[0x3002] == 2 && m[0x3004] == 4 && m[0x3005] == 0x99);
	memcpy(m + 0x3100, "\x09\x08\x07\x06\x05", 5);
	CHECK(ppc("th_ring_write", h, 0x3100, 5, 0x1104) == 0 && rbe32(0x1104) == 5);
	CHECK(ppc("th_ring_read", h, 0x3200, 16, 0x1104) == 0 && rbe32(0x1104) == 5 && memcmp(m + 0x3200, m + 0x3100, 5) == 0);
	CHECK(ppc("th_close", h, 0, 0, 0) == 0);

	/* R4: no allocation on the x86_64 and ppc paths */
	malloc_logger = count_alloc;
	for (int i = 0; i < 1000; i++) {
		x64("th_add", 1, 2, HI + 0x1000, 0); x64("th_sum", HI + 0x2000, 100, HI + 0x1000, 0);
		x64("th_fill", HI + 0x5000, 0, 0, 0); x64("th_strlen", HI + 0x2300, HI + 0x1000, 0, 0);
		ppc("th_add", 1, 2, 0x1000, 0); ppc("th_sum", 0x2200, 9, 0x1000, 0);
		ppc("th_fill", 0x5000, 0, 0, 0); ppc("th_scale", 0x4100, 1, 0, 0); ppc("th_strlen", 0x2300, 0x1000, 0, 0);
		x64("th_rects", HI + 0x6400, 16, HI + 0x1200, 0); ppc("th_rects", 0x4400, 16, 0x1200, 0);
	}
	malloc_logger = 0;
	CHECK(allocs == 0);
	printf("hl_flat_abi_test %s: %d checks, %d failed\n",
		HA_CPU_NAME,
		checks, bad);
	return bad != 0;
}
