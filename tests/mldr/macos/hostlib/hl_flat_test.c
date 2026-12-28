/* SPDX-License-Identifier: GPL-3.0-only */
/* Host-only unit driver of hl_flat.c calls: a mmap'd region stands in for guest memory, libtrivial.dylib
 * is the provider.
 * Build (arm64, and x86_64 to run under `arch -x86_64`), in a scratch directory D;
 * SRC is ../../../../src/startup/mldr/macos/hostlib:
 *   cc -arch A -O2 -Wall -Wextra -Werror -dynamiclib -o D/libtrivial.dylib trivial.c
 *   cc -arch A -O2 -Wall -Wextra -Werror -Wno-missing-field-initializers -c -o D/g.o gen/trivial.c
 *   cc -arch A -O2 -Wall -Wextra -Werror -o D/t hl_flat_test.c D/g.o $SRC/hl_flat.c ; D/t D/libtrivial.dylib
 * The gen table leaves darwin_arm64 implicit, as upstream's tables do, so -Wextra needs the -Wno flag for it.
 * hl_flat_bind_test.c builds the same way (no provider) and has its own main. */
#include "../../../../src/startup/mldr/macos/hostlib/hl_flat.h"
#include "../../../../src/startup/mldr/macos/host/ha_cpu.h"
#include "../../../../src/startup/mldr/macos/host/ha_page.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

extern const struct emu_hl_library emu_hl_lib_trivial;

#define WIN 0x100000u
#define RO_LO 0x20000u /* read-only range */
#define HOLE_LO 0x30000u /* range gmem_check refuses altogether */
#define ESP 0x8000u
static void on_fault(int sig) { (void)sig; _exit(77); }

static int checks, bad;
#define CHECK(c) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

uint8_t *win_base;

static uint32_t poke_on, poke_at; /* when the check of the range at poke_on runs, the guest clears the byte poke_at */

static int fake_check(const void *host, uint64_t len, int acc)
{
	uint64_t lo = (uint64_t)((const uint8_t *)host - win_base);
	if (poke_on && lo == poke_on) win_base[poke_at] = 0;
	if (len && lo < HOLE_LO + 0x1000 && lo + len > HOLE_LO) return 0;
	if (len && (acc & HL_ACC_W) && lo < RO_LO + 0x1000 && lo + len > RO_LO) return 0;
	return 1;
}

static struct hl_win win;
static void *prov;

static int32_t th(const char *name, unsigned n, ...)
{
	int fi = hl_find(&emu_hl_lib_trivial, name);
	struct hl_bound b;
	char err[160];
	void *fn = dlsym(prov, name);
	if (fi < 0 || !fn || hl_bind(&emu_hl_lib_trivial, (size_t)fi, EMU_HL_ABI_I386, &b, err, sizeof err)) {
		printf("cannot bind %s: %s\n", name, err);
		bad++;
		return 1;
	}
	uint32_t *f = (uint32_t *)(win.base + ESP);
	__builtin_va_list ap;
	__builtin_va_start(ap, n);
	f[0] = 0;
	for (unsigned i = 0; i < n; i++) f[1 + i] = __builtin_va_arg(ap, uint32_t);
	__builtin_va_end(ap);
	return hl_i386_call(&b, fn, ESP);
}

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

static uint32_t *U(uint32_t g) { return (uint32_t *)(win.base + g); }

/* The 8-argument call: a host function of this driver, bound through a one-function table. */
static int32_t sum8(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f, int32_t g, int32_t h)
{
	return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h;
}

static void eight_args(void)
{
	static const struct emu_hl_type types[] = {
		{ EMU_HL_SINT, 0, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 0 },
		{ EMU_HL_FUNCTION, 0, 0, 0, 8, { 0, 0, 0 }, { 0, 0, 0 }, 0 },
	};
	static const uint16_t params[8] = { 0 };
	static const struct emu_hl_ann anns[1];
	static const struct emu_hl_func funcs[] = { { 0, 1, 0, 0 } };
	const struct emu_hl_library lib = { .name = "e", .soname = "e", .strings = "sum8", .types = types, .ntypes = 2,
		.fields = NULL, .params = params, .anns = anns, .funcs = funcs, .nfuncs = 1 };
	struct hl_bound b;
	char err[160];
	CHECK(hl_bind(&lib, 0, EMU_HL_ABI_I386, &b, err, sizeof err) == 0 && b.nargs == 8);
	uint32_t *f = (uint32_t *)(win.base + ESP);
	uint32_t in[8] = { 1, (uint32_t)-2, 3, 4, (uint32_t)-5, 6, 7, 0x80000000u };
	f[0] = 0;
	memcpy(f + 1, in, sizeof in);
	CHECK(hl_i386_call(&b, (void *)sum8, ESP) == sum8(1, -2, 3, 4, -5, 6, 7, INT32_MIN));
}

static unsigned long allocs;
static void count_alloc(uint32_t t, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t r, uint32_t s)
{
	(void)a; (void)b; (void)c; (void)r; (void)s;
	if (t & 2) allocs++;
}

int main(int argc, char **argv)
{
	if (argc < 2 || !(prov = dlopen(argv[1], RTLD_NOW))) { printf("usage: hl_flat_test libtrivial.dylib\n"); return 2; }
	uint8_t *m = mmap(0, WIN + HA_PAGE_SIZE, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (m == MAP_FAILED || mprotect(m + WIN, HA_PAGE_SIZE, PROT_NONE)) return 2; /* a guard past the end: a bad pointer faults */
	/* The guard is real: a child that touches the first byte past the window faults (its handler exits 77). Without it the
	 * "a bad pointer faults" comments above would be wishes (a mutant that drops the mprotect fails here). */
	fflush(stdout);
	pid_t kid = fork();
	if (kid == 0) {
		/* a handler, so the crash is not reported to the system (no .ips file per run) */
		struct sigaction sa;
		memset(&sa, 0, sizeof sa);
		sa.sa_handler = on_fault;
		sigaction(SIGSEGV, &sa, NULL);
		sigaction(SIGBUS, &sa, NULL);
		*(volatile uint8_t *)(m + WIN) = 1;
		_exit(0);
	}
	int st = 0;
	CHECK(kid > 0 && waitpid(kid, &st, 0) == kid && WIFEXITED(st) && WEXITSTATUS(st) == 77);
	win_base = m;
	win = (struct hl_win){ m, WIN, fake_check };
	hl_win_set(&win);
	hl_host_seal();

	/* g2h: the edges and the overflow, directly */
	CHECK(hl_g2h(0x1000, 16, HL_ACC_R) == m + 0x1000);
	CHECK(hl_g2h(WIN - 16, 16, HL_ACC_R) == m + WIN - 16);
	CHECK(hl_g2h(WIN - 16, 17, HL_ACC_R) == NULL);
	CHECK(hl_g2h(WIN, 1, HL_ACC_R) == NULL);
	CHECK(hl_g2h(0xfffffffffffffff0ull, 0x20, HL_ACC_R) == NULL);
	CHECK(hl_g2h(0x100000000ull, 4, HL_ACC_R) == NULL);
	CHECK(hl_g2h(RO_LO, 4, HL_ACC_W) == NULL && hl_g2h(RO_LO, 4, HL_ACC_R) != NULL);
	CHECK(hl_g2h(HOLE_LO, 4, HL_ACC_R) == NULL);

	/* th_add: values, a wrap, and bad out pointers (the out value is untouched on a fault) */
	*U(0x1000) = 0x55555555;
	CHECK(th("th_add", 3, 2u, (uint32_t)-5, 0x1000u) == 0 && *(int32_t *)U(0x1000) == -3);
	CHECK(th("th_add", 3, 0x7fffffffu, 1u, 0x1000u) == 0 && *(int32_t *)U(0x1000) == INT32_MIN);
	*U(0x1000) = 0x55555555;
	CHECK(th("th_add", 3, 1u, 1u, 0u) == -1); /* NULL goes to the provider, which says TH_E_INVAL */
	CHECK(*U(0x1000) == 0x55555555); /* a fault leaves the out value alone */
	CHECK(th("th_add", 3, 1u, 1u, RO_LO) == HL_E_FAULT && th("th_add", 3, 1u, 1u, HOLE_LO) == HL_E_FAULT);
	CHECK(th("th_add", 3, 1u, 1u, WIN) == HL_E_FAULT && th("th_add", 3, 1u, 1u, WIN - 3) == HL_E_FAULT);
	CHECK(th("th_add", 3, 1u, 1u, 0xfffffffcu) == HL_E_FAULT);
	CHECK(th("th_add", 3, 4u, 5u, WIN - 4) == 0 && *U(WIN - 4) == 9);
	{ /* a 64-bit guest pointer above 4 GiB is just outside the window */
		struct hl_bound b; char err[160]; uint64_t a[3] = { 1, 1, 0x100001000ull };
		size_t add = (size_t)hl_find(&emu_hl_lib_trivial, "th_add");
		CHECK(hl_bind(&emu_hl_lib_trivial, add, EMU_HL_ABI_X86_64, &b, err, sizeof err) == 0);
		CHECK(hl_call(&b, dlsym(prov, "th_add"), a) == HL_E_FAULT);
	}
	{ /* the arguments run past the window */
		struct hl_bound b; char err[160];
		hl_bind(&emu_hl_lib_trivial, (size_t)hl_find(&emu_hl_lib_trivial, "th_add"), 0, &b, err, sizeof err);
		CHECK(hl_i386_call(&b, dlsym(prov, "th_add"), WIN - 8) == HL_E_FAULT);
	}

	/* th_sum: a buffer and its length */
	for (int i = 0; i < 100; i++) m[0x2000 + i] = (uint8_t)(i + 1);
	CHECK(th("th_sum", 3, 0x2000u, 100u, 0x1000u) == 0 && *U(0x1000) == 5050);
	CHECK(th("th_sum", 3, 0u, 0u, 0x1000u) == 0 && *U(0x1000) == 0);
	CHECK(th("th_sum", 3, 0u, 5u, 0x1000u) == -1);
	CHECK(th("th_sum", 3, 0x2000u, 0xffffffffu, 0x1000u) == HL_E_FAULT);
	CHECK(th("th_sum", 3, WIN - 8, 8u, 0x1000u) == 0 && th("th_sum", 3, WIN - 8, 9u, 0x1000u) == HL_E_FAULT);
	CHECK(th("th_sum", 3, HOLE_LO - 4, 8u, 0x1000u) == HL_E_FAULT);
	CHECK(th("th_sum", 3, 0xfffffff0u, 0x20u, 0x1000u) == HL_E_FAULT);

	/* th_strlen: a string, one that crosses a chunk, and ones that never end inside the window */
	strcpy((char *)m + 0x3000, "hello");
	CHECK(th("th_strlen", 2, 0x3000u, 0x1000u) == 0 && *U(0x1000) == 5);
	memset(m + 0x5ff0, 'x', 0x20); m[0x6010] = 0;
	CHECK(th("th_strlen", 2, 0x5ff0u, 0x1000u) == 0 && *U(0x1000) == 0x20);
	poke_on = 0x6000; poke_at = 0x5ff0; /* the guest changes the string once it is copied: the provider's copy is stable */
	CHECK(th("th_strlen", 2, 0x5ff0u, 0x1000u) == 0 && *U(0x1000) == 0x20);
	poke_on = 0;
	memset(m + WIN - 16, 'y', 16);
	CHECK(th("th_strlen", 2, WIN - 16, 0x1000u) == HL_E_FAULT && th("th_strlen", 2, 0u, 0x1000u) == -1);
	memset(m + HOLE_LO - 8, 'z', 8);
	CHECK(th("th_strlen", 2, HOLE_LO - 8, 0x1000u) == HL_E_FAULT);

	memset(m + 0x9000, 'q', 4096); m[0x9000 + 4096] = 0; /* 4096 chars then a NUL: one too long */
	CHECK(th("th_strlen", 2, 0x9000u, 0x1000u) == HL_E_TOO_BIG);
	m[0x9000 + 4095] = 0;
	CHECK(th("th_strlen", 2, 0x9000u, 0x1000u) == 0 && *U(0x1000) == 4095);
	memset(m + 0x9001, 'q', 4096); m[0x9001 + 4096] = 0; /* the same from an unaligned start */
	CHECK(th("th_strlen", 2, 0x9001u, 0x1000u) == HL_E_TOO_BIG);
	m[0x9001 + 4095] = 0;
	CHECK(th("th_strlen", 2, 0x9001u, 0x1000u) == 0 && *U(0x1000) == 4095);

	/* th_fill and th_scale: a struct out, in-out, at the edge and over it */
	CHECK(th("th_fill", 1, 0x5000u) == 0);
	{ const int32_t *a = (int32_t *)(m + 0x5000); const int16_t *c = (int16_t *)(m + 0x5008);
	  CHECK(a[0] == -2 && *U(0x5004) == 0x80000001u && c[0] == -3 && c[1] == 0x1234);
	  CHECK(m[0x500c] == 0xa0 && m[0x500f] == 0xa3); }
	{ const void *const *last = dlsym(prov, "th_last"); /* the provider sees a stack copy, never the guest address */
	  CHECK(last && *last && *last != m + 0x5000 && ((uintptr_t)*last & 15) == 0 && ((const uint8_t *)*last < m || (const uint8_t *)*last >= m + WIN)); }
	CHECK(th("th_scale", 2, 0x5000u, 3u) == 0 && *(int32_t *)U(0x5000) == -6 && *U(0x5004) == 0x80000003u);
	CHECK(th("th_scale", 2, RO_LO, 3u) == HL_E_FAULT && th("th_fill", 1, WIN - 15) == HL_E_FAULT);
	CHECK(th("th_fill", 1, WIN - 16) == 0 && th("th_fill", 1, 0u) == -1);

	/* th_planes: two arrays of 32-bit integers, every element changed by its own index, the count untouched */
	{ static const uint32_t in[7] = { 7, 0x100, 0x200, 0x300, 1000, 2000, 3000 };
	  memcpy(m + 0x6000, in, sizeof in);
	  CHECK(th("th_planes", 1, 0x6000u) == 0 && *U(0x6000) == 7 && *U(0x6004) == 0x100 && *U(0x6008) == 0x201
		&& *U(0x600c) == 0x302 && *U(0x6010) == 1000 && *U(0x6014) == 2001 && *U(0x6018) == 3002);
	  CHECK(th("th_planes", 1, WIN - 28) == 0 && th("th_planes", 1, WIN - 27) == HL_E_FAULT); }

	/* th_rects: a counted array of structs, IN only, copied (16 elements of 16 bytes fill the copy buffer) */
	{ int32_t v[4 * 17];
	  const void *volatile *last = dlsym(prov, "th_last"); /* the provider's last pointer: NULL, a copy, or untouched */
	  pts(v, 17);
	  memcpy(m + 0x7000, v, sizeof v);
	  for (unsigned n = 0; n <= 16; n += (n < 2 ? 1 : 14)) {
		*U(0x1000) = 0xdead; *last = (void *)1;
		CHECK(th("th_rects", 3, 0x7000u, n, 0x1000u) == 0 && *U(0x1000) == refsum(v, n));
		CHECK(n ? (*last != m + 0x7000 && ((uintptr_t)*last & 15) == 0 && (const uint8_t *)*last >= m + WIN) : *last == NULL);
	  }
	  /* over the buffer: refused before the provider runs, nothing written, nothing truncated */
	  for (uint32_t n = 17; n != 0; n = n == 17 ? 0xffffffffu : 0) {
		*U(0x1000) = 0xdead; *last = (void *)1;
		CHECK(th("th_rects", 3, 0x7000u, n, 0x1000u) == HL_E_LIMIT && *U(0x1000) == 0xdead && *last == (void *)1);
	  }
	  /* NULL reaches the provider whatever the count: it says INVAL, not LIMIT */
	  CHECK(th("th_rects", 3, 0u, 1u, 0x1000u) == -1 && th("th_rects", 3, 0u, 17u, 0x1000u) == -1);
	  /* count 0 reads no guest memory, whatever the pointer; the provider runs */
	  *U(0x1000) = 0xdead;
	  CHECK(th("th_rects", 3, WIN + 0x1000, 0u, 0x1000u) == 0 && *U(0x1000) == 0);
	  *U(0x1000) = 0xdead;
	  CHECK(th("th_rects", 3, HOLE_LO, 0u, 0x1000u) == 0 && *U(0x1000) == 0);
	  /* the array must lie in the window and in mapped memory: at the edge, over it, across a refused page */
	  memcpy(m + WIN - 256, v, 256);
	  CHECK(th("th_rects", 3, WIN - 256, 16u, 0x1000u) == 0 && *U(0x1000) == refsum(v, 16));
	  CHECK(th("th_rects", 3, WIN - 255, 16u, 0x1000u) == HL_E_FAULT && th("th_rects", 3, HOLE_LO - 128, 16u, 0x1000u) == HL_E_FAULT);
	  CHECK(th("th_rects", 3, 0xfffffff0u, 16u, 0x1000u) == HL_E_FAULT);
	  /* n * size is not computed in 32 bits: 0x10000001 * 16 would wrap to 16 */
	  CHECK(th("th_rects", 3, 0x7000u, 0x10000001u, 0x1000u) == HL_E_LIMIT);
	  /* an input array is only read: a read-only range is fine */
	  CHECK(th("th_rects", 3, RO_LO, 16u, 0x1000u) == 0); }

	/* a provider thread and a ring: four arguments, a blocking call, a status the provider returns */
	CHECK(th("th_open", 2, 5u, 0x1000u) == 0);
	uint32_t h = *U(0x1000);
	CHECK(th("th_wait", 2, h, 1000000u) == 0);
	CHECK(th("th_ring_read", 4, h, 0x2000u, 16u, 0x1004u) == 0 && *U(0x1004) == 5 && m[0x2004] == 4);
	CHECK(th("th_ring_read", 4, h, 0x2000u, 16u, WIN) == HL_E_FAULT);
	CHECK(th("th_ring_read", 4, h, RO_LO, 16u, 0x1004u) == HL_E_FAULT);
	CHECK(th("th_close", 1, h) == 0 && th("th_close", 1, 0xdeadu) == -2);

	eight_args();

	/* R4: no allocation on any path (malloc_logger sees every malloc, calloc and realloc, whoever calls it) */
	uint32_t hh = 0;
	extern void (*malloc_logger)(uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
	malloc_logger = count_alloc;
	for (int i = 0; i < 1000; i++) {
		th("th_add", 3, 1u, 2u, 0x1000u); th("th_sum", 3, 0x2000u, 100u, 0x1000u);
		th("th_strlen", 2, 0x3000u, 0x1000u); th("th_strlen", 2, 0x9000u, 0x1000u);
		th("th_fill", 1, 0x5000u); th("th_scale", 2, 0x5000u, 1u); th("th_allocs", 1, 0x1000u);
		th("th_rects", 3, 0x7000u, 16u, 0x1000u);
		th("th_add", 3, 1u, 2u, 0u); th("th_sum", 3, 0x2000u, 0xffffffffu, 0x1000u);
	}
	for (int i = 0; i < 20; i++) { /* the provider's thread makes each of these slow */
		th("th_open", 2, 3u, 0x1100u); hh = *U(0x1100);
		th("th_wait", 2, hh, 1000000u); th("th_ring_read", 4, hh, 0x2000u, 3u, 0x1004u);
		th("th_ring_write", 4, hh, 0x2000u, 3u, 0x1004u); th("th_close", 1, hh);
	}
	malloc_logger = 0;
	CHECK(allocs == 0);
	printf("hl_flat_test %s: %d checks, %d failed\n",
		HA_CPU_NAME,
		checks, bad);
	return bad != 0;
}
