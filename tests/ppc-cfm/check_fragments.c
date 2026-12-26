/* SPDX-License-Identifier: GPL-3.0-only */
/* GetSharedLibrary and FindSymbol of LaunchCFMApp's core (cfm_fragments.c) against a fake host: the connections of
   the library table, the loading options and what a symbol lookup answers. */
#include "cfm_bridge.h"
#include "cfm_fragments.h"
#include "cfm_test.h"

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define TVECT_BASE 0x30000000u
#define BRIDGE_ENTRY 0x40001000u
#define WRITE_ADDRESS 0x12345678u
#define LONGJMP_ADDRESS 0x22222222u
#define SYM_ADDRESS 0x33333333u

struct fake {
	int library_ok;
	int fail_tvect;
	unsigned open_calls, lookup_calls, tvect_calls, bridge_calls, map_calls;
	const char *open_path;
	const struct cfm_bridge_routine *bridged;
	uint8_t tvect[64][8];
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

	(void)path;
	f->lookup_calls++;
	if (strcmp(name, "longjmp") == 0)
		*address = LONGJMP_ADDRESS;
	else if (strcmp(name, "GetDiskFragment") == 0 || strcmp(name, "Gestalt") == 0)
		*address = SYM_ADDRESS;
	else if (strncmp(name, "sym", 3) == 0)
		*address = SYM_ADDRESS;
	else if (strcmp(name, "write") == 0)
		*address = WRITE_ADDRESS;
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
	return 1;
}

static int fake_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;
	unsigned n = f->tvect_calls;

	if (f->fail_tvect || n >= 64)
		return 0;
	f->tvect_calls++;
	memset(f->tvect[n], 0xAA, 8);
	*host = f->tvect[n];
	*address = TVECT_BASE + 8 * n;
	return 1;
}

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;

	(void)length; (void)host; (void)address;
	f->map_calls++;
	return 0;
}

/* cfm_stdclib_install asks for a flush before it maps anything: without one it would fail early and the check of the
   runtime names below could not tell a refusal from that failure */
static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint32_t fake_m68k_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	(void)ctx; (void)tvect; (void)arg;
	return 0;
}

static struct cfm_host host_of(struct fake *f)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.ctx = f;
	h.map = fake_map;
	h.flush = fake_flush;
	h.open_library = fake_open;
	h.lookup = fake_lookup;
	h.alloc_tvect = fake_tvect;
	h.bridge = fake_bridge;
	return h;
}

int main(void)
{
	struct fake fake = { .library_ok = 1 };
	struct cfm_host host = host_of(&fake);
	struct cfm_fragments f;
	struct cfm_connection *std, *again, *priv, *found, *bridged, *math, *marker = (struct cfm_connection *)&f;
	struct cfm_connection *out = marker;
	unsigned opened;
	uint32_t address = 0xDEADBEEFu, second;
	uint8_t cls = 0xEE;

	if (!cfm_fragments_init(&f, &host)) {
		printf("cfm_fragments_init failed\n");
		return 2;
	}

	/* loading */
	CHECK("StdCLib is found and connected", cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC,
		CFM_LOAD_REFERENCE, &std) == CFM_FRAG_OK && std != NULL);
	CHECK("through the library table: the host was asked about libSystem",
		fake.open_calls == 1 && fake.open_path != NULL && strcmp(fake.open_path, LIBSYSTEM) == 0);
	CHECK("asking again uses the connection (RT p. 1-17, step 1) and does not load again",
		cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &again) == CFM_FRAG_OK
		&& again == std && fake.open_calls == 1);
	CHECK("kFindLib finds that connection", cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_ANY, CFM_LOAD_FIND,
		&found) == CFM_FRAG_OK && found == std);
	CHECK("kLoadNewCopy makes a connection of its own", cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC,
		CFM_LOAD_PRIVATE, &priv) == CFM_FRAG_OK && priv != NULL && priv != std);
	out = marker;
	opened = fake.open_calls;
	CHECK("kFindLib does not load: MathLib has no connection yet", cfm_get_shared_library(&f, "MathLib",
		CFM_ARCH_POWERPC, CFM_LOAD_FIND, &out) == CFM_FRAG_NO_LIBRARY && out == marker && fake.open_calls == opened);
	CHECK("a library that is not in the table is not found", cfm_get_shared_library(&f, "NoSuchLib",
		CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &out) == CFM_FRAG_NO_LIBRARY && out == marker);
	CHECK("names are matched exactly", cfm_get_shared_library(&f, "stdclib", CFM_ARCH_POWERPC,
		CFM_LOAD_REFERENCE, &out) == CFM_FRAG_NO_LIBRARY);
	CHECK("a 68K library is not found by a host that runs PowerPC", cfm_get_shared_library(&f, "StdCLib",
		CFM_ARCH_M68K, CFM_LOAD_REFERENCE, &out) == CFM_FRAG_NO_LIBRARY && out == marker);
	CHECK("an unknown option is a parameter error", cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC,
		3, &out) == CFM_FRAG_PARAM && out == marker);
	fake.library_ok = 0;
	CHECK("a library the host cannot load is a connection error", cfm_get_shared_library(&f, "MathLib",
		CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &out) == CFM_FRAG_LIB_CONN && out == marker);
	fake.library_ok = 1;
	CHECK("InterfaceLib, a library with bridge routines, is found through its group of images", (fake.open_calls = 0,
		cfm_get_shared_library(&f, "InterfaceLib", CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &bridged) == CFM_FRAG_OK)
		&& bridged != NULL && fake.open_calls >= 1);

	{
		struct cfm_connection *many[20];
		unsigned i, j, distinct = 1;

		for (i = 0; i < 20; i++)
			distinct = distinct && cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC, CFM_LOAD_PRIVATE,
				&many[i]) == CFM_FRAG_OK && many[i] != NULL && many[i] != std && many[i] != bridged;
		for (i = 0; distinct && i < 20; i++)
			for (j = 0; j < i; j++)
				distinct = distinct && many[i] != many[j];
		CHECK("twenty private connections are twenty, and the table grows without losing the others", distinct
			&& cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC, CFM_LOAD_FIND, &found) == CFM_FRAG_OK
			&& found == std);
	}

	/* symbols */
	CHECK("write of StdCLib is a transition vector {libSystem's write, 0}", cfm_find_symbol(&f, std, "write",
		&address, &cls) == CFM_FRAG_OK && cls == CFM_SYMBOL_TVECT && address == TVECT_BASE
		&& be32(fake.tvect[0]) == WRITE_ADDRESS && be32(fake.tvect[0] + 4) == 0);
	CHECK("asking again answers with the same vector without a lookup or a new vector", cfm_find_symbol(&f, std,
		"write", &second, &cls) == CFM_FRAG_OK && second == address && fake.lookup_calls == 1
		&& fake.tvect_calls == 1);
	CHECK("a name that only extends a cached one is another symbol", cfm_find_symbol(&f, std, "writex", &address, &cls)
		== CFM_FRAG_NO_SYMBOL);
	address = 0xDEADBEEFu; cls = 0xEE;
	CHECK("a symbol the library does not have is not found, and the outputs stay", cfm_find_symbol(&f, std,
		"nothere", &address, &cls) == CFM_FRAG_NO_SYMBOL && address == 0xDEADBEEFu && cls == 0xEE);
	CHECK("InterfaceLib's InitCursor is a vector of the bridge routine", cfm_find_symbol(&f, bridged,
		"InitCursor", &address, &cls) == CFM_FRAG_OK && cls == CFM_SYMBOL_TVECT && fake.bridge_calls == 1
		&& fake.bridged != NULL && strcmp(fake.bridged->name, "InitCursor") == 0
		&& be32(fake.tvect[1]) == BRIDGE_ENTRY && address == TVECT_BASE + 8);
	CHECK("a name InterfaceLib has no bridge routine for is not found", cfm_find_symbol(&f, bridged, "NewHandle",
		&address, &cls) == CFM_FRAG_NO_SYMBOL);
	CHECK("a connection of the same library finds it too", cfm_find_symbol(&f, priv, "write", &address, &cls)
		== CFM_FRAG_OK && be32(fake.tvect[fake.tvect_calls - 1]) == WRITE_ADDRESS);
	CHECK("the runtime names of StdCLib are not found, and no runtime is installed for them", (
		cfm_find_symbol(&f, std, "__setjmp", &address, &cls) == CFM_FRAG_NO_SYMBOL
		&& cfm_find_symbol(&f, std, "longjmp", &address, &cls) == CFM_FRAG_NO_SYMBOL
		&& cfm_find_symbol(&f, std, "__C_phase", &address, &cls) == CFM_FRAG_NO_SYMBOL
		&& cfm_find_symbol(&f, std, "__target_for_exit", &address, &cls) == CFM_FRAG_NO_SYMBOL)
		&& fake.map_calls == 0);
	CHECK("longjmp of another library is an ordinary symbol, found in its image", cfm_get_shared_library(&f, "MathLib",
		CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &math) == CFM_FRAG_OK && cfm_find_symbol(&f, math, "longjmp",
		&address, &cls) == CFM_FRAG_OK && be32(fake.tvect[fake.tvect_calls - 1]) == LONGJMP_ADDRESS
		&& fake.map_calls == 0);
	{
		char name[8];
		unsigned i, distinct = 1;
		uint32_t seen[12];

		for (i = 0; i < 12; i++) {
			snprintf(name, sizeof name, "sym%u", i);
			distinct = distinct && cfm_find_symbol(&f, priv, name, &seen[i], &cls) == CFM_FRAG_OK;
		}
		for (i = 0; distinct && i < 12; i++)
			distinct = cfm_find_symbol(&f, priv, (snprintf(name, sizeof name, "sym%u", i), name), &address, &cls)
				== CFM_FRAG_OK && address == seen[i] && (i == 0 || seen[i] != seen[i - 1]);
		CHECK("twelve symbols of one connection keep twelve vectors, and asking again returns each", distinct);
	}
	CHECK("NULL is not a connection", cfm_find_symbol(&f, NULL, "write", &address, &cls) == CFM_FRAG_CONNECTION);
	CHECK("neither is an address of the caller's", cfm_find_symbol(&f, (const struct cfm_connection *)&fake,
		"write", &address, &cls) == CFM_FRAG_CONNECTION);
	fake.fail_tvect = 1;
	CHECK("a symbol already given a vector needs no new one", cfm_find_symbol(&f, std, "write", &address, &cls)
		== CFM_FRAG_OK);
	CHECK("no memory for a vector is its own error", cfm_find_symbol(&f, bridged, "InitFonts", &address, &cls)
		== CFM_FRAG_NO_MEMORY);
	fake.fail_tvect = 0;
	CHECK("and the failure is not remembered", cfm_find_symbol(&f, bridged, "InitFonts", &address, &cls)
		== CFM_FRAG_OK && address != 0);

	{
		struct cfm_connection *mgr = NULL;
		CHECK("CodeFragmentMgr connects and exports GetDiskFragment",
			cfm_get_shared_library(&f, "CodeFragmentMgr", CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &mgr) == CFM_FRAG_OK
			&& cfm_find_symbol(&f, mgr, "GetDiskFragment", &address, &cls) == CFM_FRAG_OK && cls == CFM_SYMBOL_TVECT);
		CHECK("the manager does not export other CarbonCore routines",
			mgr && cfm_find_symbol(&f, mgr, "Gestalt", &address, &cls) == CFM_FRAG_NO_SYMBOL);
	}

	cfm_fragments_destroy(&f);

	/* the architecture follows what the host runs: 68k only, or PowerPC with a 68k side attached */
	{
		struct cfm_host m68k = host_of(&fake), dual = host_of(&fake);
		struct cfm_fragments g;
		struct cfm_connection *c = marker;

		m68k.runs_m68k = 1;
		dual.m68k_call = fake_m68k_call;
		cfm_fragments_init(&g, &m68k);
		CHECK("a host that runs 68k finds a library for 'm68k'", cfm_get_shared_library(&g, "StdCLib", CFM_ARCH_M68K,
			CFM_LOAD_REFERENCE, &c) == CFM_FRAG_OK && c != NULL && c != marker);
		c = marker;
		CHECK("and for any architecture", cfm_get_shared_library(&g, "StdCLib", CFM_ARCH_ANY, CFM_LOAD_FIND, &c)
			== CFM_FRAG_OK && c != marker);
		c = marker;
		CHECK("but finds nothing for 'pwpc'", cfm_get_shared_library(&g, "StdCLib", CFM_ARCH_POWERPC,
			CFM_LOAD_REFERENCE, &c) == CFM_FRAG_NO_LIBRARY && c == marker);
		cfm_fragments_destroy(&g);
		cfm_fragments_init(&g, &dual);
		CHECK("a PowerPC host with a 68k side finds both", cfm_get_shared_library(&g, "StdCLib", CFM_ARCH_M68K,
			CFM_LOAD_REFERENCE, &c) == CFM_FRAG_OK && cfm_get_shared_library(&g, "StdCLib", CFM_ARCH_POWERPC,
			CFM_LOAD_REFERENCE, &c) == CFM_FRAG_OK);
		cfm_fragments_destroy(&g);
	}
	{
		struct cfm_fragments g;
		struct cfm_connection *first, *second, *third;

		cfm_fragments_init(&g, &host);
		CHECK("a private connection made first is not found by name afterwards", cfm_get_shared_library(&g, "MathLib",
			CFM_ARCH_POWERPC, CFM_LOAD_PRIVATE, &first) == CFM_FRAG_OK
			&& cfm_get_shared_library(&g, "MathLib", CFM_ARCH_POWERPC, CFM_LOAD_FIND, &second) == CFM_FRAG_NO_LIBRARY
			&& cfm_get_shared_library(&g, "MathLib", CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &second) == CFM_FRAG_OK
			&& second != first
			&& cfm_get_shared_library(&g, "MathLib", CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &third) == CFM_FRAG_OK
			&& third == second);
		cfm_fragments_destroy(&g);
	}
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
