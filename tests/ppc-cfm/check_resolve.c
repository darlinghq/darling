/* SPDX-License-Identifier: GPL-3.0-only */
/* The import resolution of LaunchCFMApp (cfm_resolve.c) against a fake host: the library table, the five
   symbol classes of Table 8-3 and what a failed import records for the message. */
#include "cfm_bridge.h"
#include "cfm_resolve.h"
#include "cfm_test.h"

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define TVECT_BASE 0x30000000u
#define BRIDGE_ENTRY 0x40001000u

/* a host that knows the symbols write (0x12345678u), puts (0x0A0B0C0Du) and counts and records every call */
struct fake {
	int library_ok;  /* what open_library answers */
	int fail_tvect, bridge_refuses;
	unsigned open_calls, lookup_calls, tvect_calls, bridge_calls;
	const char *open_path, *lookup_path, *lookup_name;
	const struct cfm_bridge_routine *bridged;
	uint8_t tvect[4][8];
};

static int fake_open(void *ctx, const char *path)
{
	struct fake *f = ctx;

	f->open_calls++;
	f->open_path = path;
	return f->library_ok;
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	struct fake *f = ctx;

	f->lookup_calls++;
	f->lookup_path = path;
	f->lookup_name = name;
	if (strcmp(name, "write") == 0)
		*address = 0x12345678u;
	else if (strcmp(name, "puts") == 0)
		*address = 0x0A0B0C0Du;
	else
		return 0;
	return 1;
}

static int fake_bridge(void *ctx, const struct cfm_bridge_routine *routine, uint32_t *address)
{
	struct fake *f = ctx;

	f->bridge_calls++;
	f->bridged = routine;
	*address = BRIDGE_ENTRY;
	return !f->bridge_refuses;
}

static int fake_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned n = f->tvect_calls++;

	if (f->fail_tvect || n >= 4)
		return 0;
	memset(f->tvect[n], 0xAA, 8);
	*host = f->tvect[n];
	*address = TVECT_BASE + 8 * n;
	return 1;
}

/* strcmp that a stub's NULL cannot crash */
static int streq(const char *a, const char *b)
{
	return a != NULL && strcmp(a, b) == 0;
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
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
	g->f.library_ok = 1;
	g->host.ctx = &g->f;
	g->host.open_library = fake_open;
	g->host.lookup = fake_lookup;
	g->host.alloc_tvect = fake_tvect;
	g->host.bridge = fake_bridge;
	g->r.host = &g->host;
	cfm_resolver(&g->r, &g->res);
}

static struct pef_import_library lib_of(const char *name, int weak)
{
	struct pef_import_library l;

	memset(&l, 0, sizeof l);
	l.name = name; l.weak = weak; l.symbol_count = 1;
	return l;
}

static struct pef_import_symbol sym_of(const char *name, unsigned symbol_class, int weak)
{
	struct pef_import_symbol s;

	s.name = name; s.symbol_class = (uint8_t)symbol_class; s.weak = weak;
	return s;
}

static int find_sym(struct rig *g, const char *lib, const char *sym, unsigned symbol_class, int weak, uint32_t *a)
{
	struct pef_import_library l = lib_of(lib, 0);
	struct pef_import_symbol s = sym_of(sym, symbol_class, weak);

	return g->res.find_symbol(g->res.ctx, &l, &s, a);
}

static int find_lib(struct rig *g, const char *lib, int weak)
{
	struct pef_import_library l = lib_of(lib, weak);

	return g->res.find_library(g->res.ctx, &l);
}

static void test_table(void)
{
	CHECK("StdCLib is libSystem", streq(cfm_library_path("StdCLib"), LIBSYSTEM));
	CHECK("MathLib is libSystem", streq(cfm_library_path("MathLib"), LIBSYSTEM));
	CHECK("InterfaceLib has no Mach-O mapping", cfm_library_path("InterfaceLib") == NULL);
	CHECK("CarbonLib has none either", cfm_library_path("CarbonLib") == NULL);
	CHECK("the match is case sensitive", cfm_library_path("stdclib") == NULL && cfm_library_path("STDCLIB") == NULL);
	CHECK("and exact: no prefix, no suffix", cfm_library_path("StdCLi") == NULL && cfm_library_path("StdCLibX") == NULL
		&& cfm_library_path("StdCLib ") == NULL && cfm_library_path("") == NULL);
}

static void test_find_library(void)
{
	struct rig g;

	rig_init(&g);
	CHECK("StdCLib is found by opening libSystem", find_lib(&g, "StdCLib", 0) == 1 && g.f.open_calls == 1
		&& streq(g.f.open_path, LIBSYSTEM));
	CHECK("a found library records no miss", g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g); g.f.library_ok = 0;
	CHECK("a library that cannot be opened is not found", find_lib(&g, "StdCLib", 0) == 0 && g.f.open_calls == 1);
	CHECK("and is recorded as a load failure, by its CFM name", g.r.miss.reason == CFM_MISS_LOAD
		&& streq(g.r.miss.library, "StdCLib")
		&& g.r.miss.symbol == NULL);

	rig_init(&g);
	CHECK("a library with no mapping is not found without asking the host", find_lib(&g, "NameRegistryLib", 0) == 0
		&& g.f.open_calls == 0);
	CHECK("and is recorded", g.r.miss.reason == CFM_MISS_LIBRARY && streq(g.r.miss.library, "NameRegistryLib"));

	rig_init(&g);
	CHECK("a weak library with no mapping is not found", find_lib(&g, "NoSuchLib", 1) == 0);
	CHECK("and is not recorded: a weak miss is not an error", g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g);
	CHECK("a weak library that exists is found", find_lib(&g, "MathLib", 1) == 1 && g.r.miss.reason == CFM_MISS_NONE);
}

static void test_symbol_classes(void)
{
	struct rig g;
	uint32_t a = 0xFFFFFFFFu, b = 0xFFFFFFFFu;

	rig_init(&g);
	CHECK("class 2 (transition vector) is found", find_sym(&g, "StdCLib", "write", PEF_SYMBOL_TVECT, 0, &a) == 1);
	CHECK("the host was asked in libSystem for the bare name", streq(g.f.lookup_path, LIBSYSTEM)
		&& streq(g.f.lookup_name, "write") && g.f.lookup_calls == 1);
	CHECK("its address is the new vector, not the symbol", g.f.tvect_calls == 1 && a == TVECT_BASE);
	CHECK("the vector is {symbol, 0}, big endian", be32(g.f.tvect[0]) == 0x12345678u && be32(g.f.tvect[0] + 4) == 0);
	CHECK("a second import gets its own vector", find_sym(&g, "StdCLib", "puts", PEF_SYMBOL_TVECT, 0, &b) == 1
		&& b == TVECT_BASE + 8 && be32(g.f.tvect[1]) == 0x0A0B0C0Du && be32(g.f.tvect[1] + 4) == 0
		&& be32(g.f.tvect[0]) == 0x12345678u);
	CHECK("a successful resolution records no miss", g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("class 0 (code) gets the raw address", find_sym(&g, "StdCLib", "write", PEF_SYMBOL_CODE, 0, &a) == 1
		&& a == 0x12345678u);
	CHECK("and no vector (GUESS L5)", g.f.tvect_calls == 0);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("class 1 (data) gets the raw address", find_sym(&g, "StdCLib", "puts", PEF_SYMBOL_DATA, 0, &a) == 1
		&& a == 0x0A0B0C0Du && g.f.tvect_calls == 0);
}

static void test_symbol_failures(void)
{
	struct rig g;
	uint32_t a = 0x1234u;
	unsigned c;

	rig_init(&g);
	CHECK("a symbol the host does not have is not found", find_sym(&g, "StdCLib", "nosuch", PEF_SYMBOL_TVECT, 0, &a) == 0
		&& g.f.tvect_calls == 0);
	CHECK("and is recorded with its library and class", g.r.miss.reason == CFM_MISS_SYMBOL
		&& streq(g.r.miss.library, "StdCLib") && streq(g.r.miss.symbol, "nosuch")
		&& g.r.miss.symbol_class == PEF_SYMBOL_TVECT);

	rig_init(&g);
	CHECK("a weak symbol the host does not have is not found",
		find_sym(&g, "StdCLib", "nosuch", PEF_SYMBOL_TVECT, 1, &a) == 0);
	CHECK("and is not recorded", g.r.miss.reason == CFM_MISS_NONE);

	for (c = 3; c <= 5; c++) {
		rig_init(&g);
		CHECK("a class above 2 is unsupported (GUESS L9)", find_sym(&g, "StdCLib", "write", c, 0, &a) == 0);
		CHECK("and recorded as such, with its class", g.r.miss.reason == CFM_MISS_CLASS
			&& g.r.miss.symbol_class == c && streq(g.r.miss.symbol, "write") && g.f.tvect_calls == 0);
	}
	rig_init(&g);
	CHECK("class 255 too", find_sym(&g, "StdCLib", "write", 255, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CLASS
		&& g.r.miss.symbol_class == 255);
	rig_init(&g);
	CHECK("a weak symbol of an unsupported class is 0 and not recorded", find_sym(&g, "StdCLib", "write", 3, 1, &a) == 0
		&& g.r.miss.reason == CFM_MISS_NONE);
	rig_init(&g);
	CHECK("an unsupported class that the host lacks is a missing symbol (the lookup comes first)",
		find_sym(&g, "StdCLib", "nosuch", 3, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_SYMBOL);

	rig_init(&g); g.f.fail_tvect = 1;
	CHECK("no memory for a vector is a miss, even for a weak symbol (cfm_prepare turns it into a failure)",
		find_sym(&g, "StdCLib", "write", PEF_SYMBOL_TVECT, 1, &a) == 0 && g.r.miss.reason == CFM_MISS_MEMORY);
}

/* InterfaceLib has bridge routines and no Mach-O image: it is found without the host, its bridged names come from
   the host's bridge, and any other name is a miss that does not reach the host's lookup */
static void test_bridge(void)
{
	struct rig g;
	uint32_t a = 0xFFFFFFFFu;

	rig_init(&g);
	CHECK("a library that only has bridge routines is found", find_lib(&g, "InterfaceLib", 0) == 1
		&& g.r.miss.reason == CFM_MISS_NONE);
	CHECK("without loading anything", g.f.open_calls == 0);
	CHECK("a bridged name resolves", find_sym(&g, "InterfaceLib", "InitGraf", PEF_SYMBOL_TVECT, 0, &a) == 1);
	CHECK("through the host's bridge, with the core's routine for that name", g.f.bridge_calls == 1
		&& g.f.bridged == cfm_bridge_find("InterfaceLib", "InitGraf") && g.f.bridged != NULL);
	CHECK("not through lookup", g.f.lookup_calls == 0);
	CHECK("its vector is {the bridge entry, 0}", a == TVECT_BASE && be32(g.f.tvect[0]) == BRIDGE_ENTRY
		&& be32(g.f.tvect[0] + 4) == 0);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("an InterfaceLib name with no routine is a miss", find_sym(&g, "InterfaceLib", "NewPtr", PEF_SYMBOL_TVECT, 0, &a)
		== 0 && g.r.miss.reason == CFM_MISS_SYMBOL && streq(g.r.miss.library, "InterfaceLib")
		&& streq(g.r.miss.symbol, "NewPtr"));
	CHECK("that never asks the host: there is no image to look in", g.f.lookup_calls == 0 && g.f.bridge_calls == 0);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("the same name in another library is not bridged", find_sym(&g, "StdCLib", "InitGraf", PEF_SYMBOL_TVECT, 0, &a)
		== 0 && g.f.bridge_calls == 0 && g.f.lookup_calls == 1);
	rig_init(&g);
	CHECK("the match is exact: no other case, no prefix", cfm_bridge_find("InterfaceLib", "initgraf") == NULL
		&& cfm_bridge_find("InterfaceLib", "InitGra") == NULL && cfm_bridge_find("interfacelib", "InitGraf") == NULL
		&& !cfm_bridge_has_library("CarbonLib") && !cfm_bridge_has_library("StdCLib"));

	rig_init(&g); g.f.bridge_refuses = 1;
	CHECK("a host that refuses the routine does not have the name", find_sym(&g, "InterfaceLib", "InitGraf",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_SYMBOL && g.f.tvect_calls == 0);
	rig_init(&g);
	CHECK("a bridged routine imported as data is a class miss", find_sym(&g, "InterfaceLib", "InitGraf",
		PEF_SYMBOL_DATA, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CLASS);
	rig_init(&g); g.host.bridge = NULL;
	CHECK("a host without bridge routines does not have the name", find_sym(&g, "InterfaceLib", "InitGraf",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_SYMBOL && streq(g.r.miss.symbol, "InitGraf"));

	rig_init(&g); g.f.fail_tvect = 1;
	CHECK("no memory for the vector of a bridged name is a miss", find_sym(&g, "InterfaceLib", "InitGraf",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_MEMORY);
}

static void test_messages(void)
{
	char buf[200];
	struct cfm_miss m;

	memset(&m, 0, sizeof m);
	m.reason = CFM_MISS_LIBRARY; m.library = "NoSuchLib";
	CHECK("a missing library is named", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"library \"NoSuchLib\" has no Mach-O mapping") == 0));
	m.reason = CFM_MISS_LOAD; m.library = "StdCLib";
	CHECK("a library that cannot be loaded is named", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"library \"StdCLib\" could not be loaded") == 0));
	m.reason = CFM_MISS_SYMBOL; m.library = "StdCLib"; m.symbol = "nosuch"; m.symbol_class = 2;
	CHECK("a missing symbol is named with its library and class", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"symbol \"nosuch\" not found in \"StdCLib\" (class 2)") == 0));
	m.reason = CFM_MISS_CLASS; m.symbol_class = 3;
	CHECK("an unsupported class is named", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"unsupported import class 3 for symbol \"nosuch\" in \"StdCLib\"") == 0));
	m.reason = CFM_MISS_MEMORY;
	CHECK("a vector that could not be allocated is named", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"no memory for the transition vector of symbol \"nosuch\" in \"StdCLib\"") == 0));
	m.reason = CFM_MISS_NONE;
	CHECK("no miss is an empty message", cfm_miss_message(&m, buf, sizeof buf) == 0 && buf[0] == 0);
	m.reason = CFM_MISS_LIBRARY;
	CHECK("a short buffer is cut, not overrun", (cfm_miss_message(&m, buf, 6), strlen(buf) == 5));
}

int main(void)
{
	test_table();
	test_find_library();
	test_symbol_classes();
	test_symbol_failures();
	test_bridge();
	test_messages();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
