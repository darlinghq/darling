/* SPDX-License-Identifier: GPL-3.0-only */
/* The StdCLib runtime names (cfm_stdclib.c) through the resolver, on a fake host that maps from the heap:
   which names, which classes, what is mapped and protected, and the bytes written. What the code does when it
   runs is checked on the PowerPC interpreter (run_fixture.c, scenario setjmp). `check_stdclib --dump` prints the
   words of the code page for check_stdclib_asm.sh. */
#include <stdlib.h>

#include "cfm_resolve.h"
#include "cfm_test.h"

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define MAP_BASE 0x40000000u
#define TVECT_BASE 0x30000000u

struct fake {
	int fail_map_at, fail_protect;  /* the number of the map call (1-based) that fails, 0 for none */
	unsigned maps, protects, flushes, lookups;
	uint32_t flushed_at, flushed_length;
	int flushed_after_stores;  /* the words in the flushed range were already the code's when flush was called */
	int protected_after_flush;  /* the code was flushed before it was made executable */
	uint8_t *region[4];
	uint32_t length[4], address[4];
	uint8_t *protected_host;
	uint32_t protected_length;
	unsigned protected_prot;
	uint8_t tvect[8][8];
	unsigned tvects;
};

static int fake_open(void *ctx, const char *path)
{
	(void)ctx;
	return strcmp(path, LIBSYSTEM) == 0;
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	struct fake *f = ctx;

	(void)path; (void)name; (void)address;
	f->lookups++;
	return 0;
}

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned n = f->maps++;

	if (f->fail_map_at == (int)n + 1 || n >= 4)
		return 0;
	f->region[n] = calloc(1, length);
	f->length[n] = length;
	f->address[n] = MAP_BASE + 0x100000u * n;
	*host = f->region[n];
	*address = f->address[n];
	return f->region[n] != NULL;
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	struct fake *f = ctx;
	unsigned i;

	f->flushes++;
	f->flushed_at = address; f->flushed_length = length;
	f->flushed_after_stores = f->region[0] != NULL && address == f->address[0] && length == 4 * cfm_stdclib_code_words;
	for (i = 0; f->flushed_after_stores && i < cfm_stdclib_code_words; i++)  /* the last word is the table's address */
		if (be32(f->region[0] + 4 * i) != (i + 1 < cfm_stdclib_code_words ? cfm_stdclib_code[i] : f->address[1] + 4096))
			f->flushed_after_stores = 0;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	struct fake *f = ctx;

	f->protects++;
	f->protected_after_flush = f->flushes == 1;
	f->protected_host = host; f->protected_length = length; f->protected_prot = prot;
	return !f->fail_protect;
}

static int fake_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;

	*host = f->tvect[f->tvects];
	*address = TVECT_BASE + 8 * f->tvects++;
	return 1;
}

struct rig {
	struct fake f;
	struct cfm_host host;
	struct cfm_resolve r;
	struct pef_resolver res;
};

static void rig_init(struct rig *g)
{
	memset(g, 0, sizeof *g);
	g->host.ctx = &g->f;
	g->host.map = fake_map;
	g->host.protect = fake_protect;
	g->host.flush = fake_flush;
	g->host.open_library = fake_open;
	g->host.lookup = fake_lookup;
	g->host.alloc_tvect = fake_tvect;
	g->r.host = &g->host;
	cfm_resolver(&g->r, &g->res);
}

static int find_sym(struct rig *g, const char *lib, const char *sym, unsigned symbol_class, int weak, uint32_t *a)
{
	struct pef_import_library l;
	struct pef_import_symbol s;

	memset(&l, 0, sizeof l);
	l.name = lib; l.symbol_count = 1;
	s.name = sym; s.symbol_class = (uint8_t)symbol_class; s.weak = weak;
	return g->res.find_symbol(g->res.ctx, &l, &s, a);
}

static void test_names(void)
{
	CHECK("__setjmp and longjmp are code", cfm_stdclib_kind("__setjmp") == CFM_STDCLIB_CODE
		&& cfm_stdclib_kind("longjmp") == CFM_STDCLIB_CODE);
	CHECK("__C_phase and __target_for_exit are data", cfm_stdclib_kind("__C_phase") == CFM_STDCLIB_DATA
		&& cfm_stdclib_kind("__target_for_exit") == CFM_STDCLIB_DATA);
	CHECK("the other setjmp family names are libSystem's, whose jmp_buf is not ours", cfm_stdclib_kind("setjmp")
		== CFM_STDCLIB_NONE && cfm_stdclib_kind("_setjmp") == CFM_STDCLIB_NONE
		&& cfm_stdclib_kind("_longjmp") == CFM_STDCLIB_NONE && cfm_stdclib_kind("siglongjmp") == CFM_STDCLIB_NONE);
	CHECK("exact match only", cfm_stdclib_kind("Longjmp") == CFM_STDCLIB_NONE && cfm_stdclib_kind("__setjmp ")
		== CFM_STDCLIB_NONE && cfm_stdclib_kind("__C_phas") == CFM_STDCLIB_NONE && cfm_stdclib_kind("") == CFM_STDCLIB_NONE);
}

static void test_install(void)
{
	struct rig g;
	uint32_t sj = 0, lj = 0, ph = 0, tg = 0, vec, ie = 0, es = 0, nb = 0;
	unsigned i;
	int zero = 1;

	rig_init(&g);
	CHECK("__setjmp (class 2) is found", find_sym(&g, "StdCLib", "__setjmp", PEF_SYMBOL_TVECT, 0, &sj) == 1);
	CHECK("libSystem was not asked", g.f.lookups == 0);
	CHECK("the code page and the data region were mapped, once", g.f.maps == 2 && g.f.length[0] == 4096
		&& g.f.length[1] == 4096 + 4 * 4096 + 4096);
	CHECK("the code, and only the code, was flushed once", g.f.flushes == 1 && g.f.flushed_at == g.f.address[0]
		&& g.f.flushed_length == 4 * cfm_stdclib_code_words);
	CHECK("the flush came after the words were stored: a guest told to run them must see them", g.f.flushed_after_stores);
	CHECK("the code was flushed before it was made executable", g.f.protected_after_flush);
	CHECK("only the code page is protected, read and execute", g.f.protects == 1 && g.f.protected_host == g.f.region[0]
		&& g.f.protected_length == 4096 && g.f.protected_prot == (CFM_PROT_READ | CFM_PROT_EXEC));
	vec = sj;
	CHECK("the import is a vector {entry, 0} at the start of the code", vec == TVECT_BASE
		&& be32(g.f.tvect[0]) == g.f.address[0] && be32(g.f.tvect[0] + 4) == 0);
	CHECK("longjmp (class 2) is found, in the same code page", find_sym(&g, "StdCLib", "longjmp", PEF_SYMBOL_TVECT, 0, &lj) == 1
		&& be32(g.f.tvect[1]) > g.f.address[0] && be32(g.f.tvect[1]) < g.f.address[0] + 4096);
	CHECK("class 0 gets the entry itself", find_sym(&g, "StdCLib", "__setjmp", PEF_SYMBOL_CODE, 0, &sj) == 1
		&& sj == g.f.address[0]);
	CHECK("__C_phase (class 1) is at the start of the data region", find_sym(&g, "StdCLib", "__C_phase", PEF_SYMBOL_DATA, 0, &ph) == 1
		&& ph == g.f.address[1]);
	CHECK("__target_for_exit (class 1) follows it", find_sym(&g, "StdCLib", "__target_for_exit", PEF_SYMBOL_DATA, 0, &tg) == 1
		&& tg == ph + 256);
	CHECK("_IntEnv, _exit_status and __NubAt3 (class 1) are data in the data region after the slots, apart from each other",
		cfm_stdclib_kind("_IntEnv") == CFM_STDCLIB_DATA && cfm_stdclib_kind("_exit_status") == CFM_STDCLIB_DATA
		&& cfm_stdclib_kind("__NubAt3") == CFM_STDCLIB_DATA
		&& find_sym(&g, "StdCLib", "_IntEnv", PEF_SYMBOL_DATA, 0, &ie) == 1
		&& find_sym(&g, "StdCLib", "_exit_status", PEF_SYMBOL_DATA, 0, &es) == 1
		&& find_sym(&g, "StdCLib", "__NubAt3", PEF_SYMBOL_DATA, 0, &nb) == 1
		&& ie >= tg + 3840 && es >= ie + 4 && nb >= es + 4 && nb + 1024 <= g.f.address[1] + g.f.length[1]);
	CHECK("a name asked for twice is at the same place", find_sym(&g, "StdCLib", "__C_phase", PEF_SYMBOL_DATA, 0, &vec) == 1 && vec == ph);
	CHECK("all four were served by one install", g.f.maps == 2 && g.f.protects == 1 && g.r.miss.reason == CFM_MISS_NONE);
	for (i = 0; i < g.f.length[1]; i++)
		zero &= g.f.region[1][i] == 0;
	CHECK("the data starts as zeros", zero);
	CHECK("the code is the words of cfm_setjmp.s but for the table address, which is the data region's second page",
		be32(g.f.region[0]) == cfm_stdclib_code[0] && be32(g.f.region[0] + 4 * 54) == cfm_stdclib_code[54]
		&& be32(g.f.region[0] + 4 * 95) == g.f.address[1] + 4096 && be32(g.f.region[0] + 4 * 94) == cfm_stdclib_code[94]);
	CHECK("the code is 96 words, the page after it is zero", cfm_stdclib_code_words == 96 && be32(g.f.region[0] + 4 * 96) == 0);
}

static void test_refusals(void)
{
	struct rig g;
	uint32_t a = 0x1234u;

	rig_init(&g);
	CHECK("__setjmp as data is refused", find_sym(&g, "StdCLib", "__setjmp", PEF_SYMBOL_DATA, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_CLASS && g.r.miss.symbol_class == PEF_SYMBOL_DATA);
	CHECK("without installing anything", g.f.maps == 0);
	rig_init(&g);
	CHECK("__target_for_exit as a vector is refused", find_sym(&g, "StdCLib", "__target_for_exit", PEF_SYMBOL_TVECT, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_CLASS && g.f.maps == 0 && g.f.tvects == 0);
	rig_init(&g);
	CHECK("__C_phase as code is refused", find_sym(&g, "StdCLib", "__C_phase", PEF_SYMBOL_CODE, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_CLASS);
	rig_init(&g);
	CHECK("a weak one is 0 and not recorded", find_sym(&g, "StdCLib", "__C_phase", PEF_SYMBOL_TVECT, 1, &a) == 0
		&& g.r.miss.reason == CFM_MISS_NONE);
	rig_init(&g);
	CHECK("class 3 for code is unsupported, as for any symbol", find_sym(&g, "StdCLib", "longjmp", 3, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_CLASS && g.r.miss.symbol_class == 3);

	rig_init(&g);
	CHECK("MathLib's __setjmp is not ours: its two images are asked, and miss", find_sym(&g, "MathLib", "__setjmp",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.f.lookups == 2 && g.r.miss.reason == CFM_MISS_SYMBOL && g.f.maps == 0);
	rig_init(&g);
	CHECK("so is any other name of StdCLib", find_sym(&g, "StdCLib", "setjmp", PEF_SYMBOL_TVECT, 0, &a) == 0
		&& g.f.lookups == 1 && g.f.maps == 0);
}

static void test_failures(void)
{
	struct rig g;
	uint32_t a = 0x1234u;
	char msg[200];

	rig_init(&g); g.f.fail_map_at = 1;
	CHECK("no memory for the code page is a runtime miss", find_sym(&g, "StdCLib", "__setjmp", PEF_SYMBOL_TVECT, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_RUNTIME && strcmp(g.r.miss.symbol, "__setjmp") == 0);
	cfm_miss_message(&g.r.miss, msg, sizeof msg);
	CHECK("with its message", strcmp(msg, "could not set up the runtime for symbol \"__setjmp\" in \"StdCLib\"") == 0);
	rig_init(&g); g.f.fail_map_at = 2;
	CHECK("none for the data region too, even for a weak symbol (cfm_prepare makes it fatal)",
		find_sym(&g, "StdCLib", "__C_phase", PEF_SYMBOL_DATA, 1, &a) == 0 && g.r.miss.reason == CFM_MISS_RUNTIME);
	rig_init(&g); g.host.flush = NULL;
	CHECK("a host with no flush cannot take code written at run time: a runtime miss, nothing mapped",
		find_sym(&g, "StdCLib", "__setjmp", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_RUNTIME
		&& g.f.maps == 0);
	rig_init(&g); g.f.fail_protect = 1;
	CHECK("a code page that cannot be protected is a runtime miss, and nothing is installed", find_sym(&g, "StdCLib", "longjmp",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_RUNTIME && !g.r.stdclib.installed);
	CHECK("a second import tries again", (find_sym(&g, "StdCLib", "longjmp", PEF_SYMBOL_TVECT, 0, &a), g.f.protects == 2));
	rig_init(&g);
	CHECK("a symbol that is not one of ours installs nothing", (find_sym(&g, "StdCLib", "write", PEF_SYMBOL_TVECT, 0, &a),
		g.f.maps == 0));
}

int main(int argc, char **argv)
{
	unsigned i;

	if (argc == 2 && strcmp(argv[1], "--constants") == 0) {
		printf("SLOTS=%d SLOT=%d\n", CFM_STDCLIB_SLOTS, CFM_STDCLIB_SLOT);
		return 0;
	}
	if (argc == 2 && strcmp(argv[1], "--dump") == 0) {
		for (i = 0; i < cfm_stdclib_code_words; i++)
			printf("%08x\n", cfm_stdclib_code[i]);
		return 0;
	}
	test_names();
	test_install();
	test_refusals();
	test_failures();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
