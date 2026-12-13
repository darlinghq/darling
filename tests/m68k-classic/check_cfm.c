/* SPDX-License-Identifier: GPL-3.0-only */
/* The Code Fragment Manager's API for 68k code (Classic/classic_cfm.c): the Pascal frame of _CodeFragmentDispatch, the
   ConnectionIDs and GetSharedLibrary, on flat fake guest memory and a fake cfm_host. No engine. */
#include "classic_test.h"

#include "classic_cfm.h"
#include "fixture_m68k.h"
/* the generated table is a build product, which the pre-commit syntax check does not have: the build defines this */
#ifdef CLASSIC_CFM_DRIFT
#include "classic_traps.h"
#endif

#define MEM_SIZE 0x20000u
#define SP 0x18000u
#define NAME_AT 0x10100u
#define ERR_AT 0x10400u
#define CID_AT 0x10800u
#define MAIN_AT 0x10804u
#define M68K 0x6D36386Bu
#define PWPC 0x70777063u
#define ANY 0x3F3F3F3Fu
#define UNTOUCHED 0xDEADBEEFu
#define RESULT_MARK 0x7777u

static uint8_t mem[MEM_SIZE];
static struct classic_glue_env env;

static int fake_open(void *ctx, const char *path)
{
	(void)ctx; (void)path;
	return 1;
}

#define REGIONS 16
#define REGION_AT 0x10000000u

/* the regions of the host's map: real memory at fake guest addresses, so a symbol's address can be read back */
static struct { uint8_t *host; uint32_t at, length; } regions[REGIONS];
static unsigned region_count;

static int region_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (region_count == REGIONS)
		return 0;
	regions[region_count].host = *host = calloc(length, 1);
	regions[region_count].length = length;
	*address = regions[region_count].at = REGION_AT + region_count * 0x100000u;
	region_count++;
	return *host != NULL;
}

static int region_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	(void)ctx; (void)host; (void)length; (void)prot;
	return 1;
}

static void region_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
}

static uint32_t read_guest32(uint32_t address)
{
	unsigned i;

	for (i = 0; i < region_count; i++)
		if (address >= regions[i].at && address + 4 <= regions[i].at + regions[i].length)
			return classic_get32(regions[i].host + (address - regions[i].at));
	return 0;
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	(void)ctx; (void)path; (void)name; (void)address;
	return 0;
}

static struct cfm_host fake_host(void)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.runs_m68k = 1;
	h.open_library = fake_open;
	h.lookup = fake_lookup;
	h.map = region_map;
	h.protect = region_protect;
	h.flush = region_flush;
	return h;
}

static void put_pstring(uint32_t at, const char *s)
{
	mem[at] = (uint8_t)strlen(s);
	memcpy(mem + at + 1, s, strlen(s));
}

/* A frame at SP for selector sel with the parameters a (first to last) and the result slot marked; serves it and returns the
   OSErr, or 0x10000 when the call was not served */
static int serve(struct classic_cfm *c, unsigned sel, const uint32_t *a, unsigned n, uint32_t *pop, char *why)
{
	unsigned i;

	classic_put32(mem + SP, 0xAAAA0000u);
	classic_put16(mem + SP + 4, (uint16_t)sel);
	for (i = 0; i < n; i++)
		classic_put32(mem + SP + 6 + 4 * (n - 1 - i), a[i]);
	classic_put16(mem + SP + 6 + 4 * n, RESULT_MARK);
	why[0] = 0;
	if (!classic_cfm_serve(c, &env, SP, pop, why, 128))
		return 0x10000;
	return (int16_t)classic_get16(mem + SP + 6 + 4 * n);
}

static int get_shared(struct classic_cfm *c, uint32_t library, uint32_t arch, uint32_t flags, uint32_t cidp, uint32_t mainp, uint32_t errp)
{
	const uint32_t a[6] = { library, arch, flags, cidp, mainp, errp };
	uint32_t pop;
	char why[128];
	int r = serve(c, 1, a, 6, &pop, why);

	CHECK("GetSharedLibrary pops the selector and six parameters", r == 0x10000 || pop == 2 + 6 * 4);
	return r;
}

static int close_conn(struct classic_cfm *c, uint32_t cidp)
{
	const uint32_t a[1] = { cidp };
	uint32_t pop;
	char why[128];
	int r = serve(c, 4, a, 1, &pop, why);

	CHECK("CloseConnection pops the selector and one parameter", r == 0x10000 || pop == 2 + 4);
	return r;
}

static int find_symbol(struct classic_cfm *c, uint32_t id, uint32_t name, uint32_t addrp, uint32_t classp)
{
	const uint32_t a[4] = { id, name, addrp, classp };
	uint32_t pop;
	char why[128];
	int r = serve(c, 5, a, 4, &pop, why);

	CHECK("FindSymbol pops the selector and four parameters", r == 0x10000 || pop == 2 + 4 * 4);
	return r;
}

static uint32_t cid(void)
{
	return classic_get32(mem + CID_AT);
}

static void check_drift(void)
{
#ifdef CLASSIC_CFM_DRIFT
	size_t i;
	unsigned rows = 0;

	for (i = 0; i < sizeof classic_traps / sizeof classic_traps[0]; i++) {
		const struct classic_trap *t = &classic_traps[i];

		if (t->dispatcher == NULL || strcmp(t->dispatcher, "CodeFragmentDispatch") != 0)
			continue;
		rows++;
		CHECK("the selector table agrees with the generated row", t->has_selector && classic_cfm_name(t->selector) != NULL
			&& strcmp(classic_cfm_name(t->selector), t->name) == 0 && classic_cfm_nargs(t->selector) == t->nargs);
	}
	CHECK("seven selectors, as many as generated", rows == CLASSIC_CFM_MAX_SELECTOR);
#endif
	CHECK("selector 0 and 8 are not routines", classic_cfm_name(0) == NULL && classic_cfm_name(8) == NULL && classic_cfm_nargs(8) == 0);
}

#define SYM_AT 0x10900u
#define ADDR_AT 0x10A00u
#define CLASS_AT 0x10A08u

/* a fragment in the table (what GetMemFragment will make), reached the way a program reaches it: by name, with IDs */
static void check_fragment(struct classic_cfm *c, uint32_t table_id)
{
	uint8_t file[FX68_MAX];
	struct cfm_connection *made = NULL;
	uint32_t main_at, id, first_id, closed_id, pop;
	char why[128];
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);

	CHECK("a library is made", cfm_get_mem_fragment(&c->fragments, file, (uint32_t)len, "FixLib", CFM_LOAD_REFERENCE, &made, &main_at)
		== CFM_FRAG_OK);
	put_pstring(NAME_AT + 0x100, "FixLib");
	CHECK("GetSharedLibrary finds it by name and gives it an ID", get_shared(c, NAME_AT + 0x100, M68K, CFM_LOAD_REFERENCE, CID_AT, 0, 0) == 0
		&& cid() != 0 && classic_cfm_connection(c, cid()) == made);
	id = first_id = cid();

	put_pstring(SYM_AT, "sub3");
	classic_put32(mem + ADDR_AT, UNTOUCHED);
	mem[CLASS_AT] = 0xEE;
	CHECK("FindSymbol: a vector is class 2 at an address", find_symbol(c, id, SYM_AT, ADDR_AT, CLASS_AT) == 0
		&& classic_get32(mem + ADDR_AT) != UNTOUCHED && classic_get32(mem + ADDR_AT) != 0 && mem[CLASS_AT] == 2);
	put_pstring(SYM_AT, "magic_data");
	CHECK("a data export is class 1, at the data", find_symbol(c, id, SYM_AT, ADDR_AT, CLASS_AT) == 0 && mem[CLASS_AT] == 1
		&& read_guest32(classic_get32(mem + ADDR_AT)) == FX68_MAGIC);
	CHECK("NIL address and class pointers are accepted", find_symbol(c, id, SYM_AT, 0, 0) == 0);
	put_pstring(SYM_AT, "nothing");
	classic_put32(mem + ADDR_AT, UNTOUCHED);
	mem[CLASS_AT] = 0xEE;
	CHECK("a symbol that is not there is fragSymbolNotFound and the outputs stay", find_symbol(c, id, SYM_AT, ADDR_AT, CLASS_AT)
		== CFM_FRAG_NO_SYMBOL && classic_get32(mem + ADDR_AT) == UNTOUCHED && mem[CLASS_AT] == 0xEE);
	memset(mem + SYM_AT + 1, 'x', 255);
	mem[SYM_AT] = 255;
	CHECK("a Str255 name of 255 bytes is read", find_symbol(c, id, SYM_AT, ADDR_AT, CLASS_AT) == CFM_FRAG_NO_SYMBOL);
	put_pstring(SYM_AT, "sub3");
	mem[SYM_AT + 3] = 0;
	CHECK("a NUL inside a symbol name is paramErr", find_symbol(c, id, SYM_AT, ADDR_AT, CLASS_AT) == CFM_FRAG_PARAM);
	CHECK("no name is paramErr", find_symbol(c, id, 0, ADDR_AT, CLASS_AT) == CFM_FRAG_PARAM);
	put_pstring(SYM_AT, "sub3");
	CHECK("an ID that was never given, and 0, are fragConnectionIDNotFound", find_symbol(c, id + 1000, SYM_AT, ADDR_AT, CLASS_AT)
		== CFM_FRAG_CONNECTION && find_symbol(c, 0, SYM_AT, ADDR_AT, CLASS_AT) == CFM_FRAG_CONNECTION);

	{
		const uint32_t b[4] = { table_id, SYM_AT, ADDR_AT, CLASS_AT };

		why[0] = 0;
		CHECK("FindSymbol of a table library ends the run naming it (no import stubs yet), and leaves the slot", serve(c, 5, b, 4, &pop, why)
			== 0x10000 && strstr(why, "StdCLib") != NULL && classic_get16(mem + SP + 6 + 16) == RESULT_MARK);
	}

	/* closing */
	CHECK("CloseConnection with no ID pointer is paramErr", close_conn(c, 0) == CFM_FRAG_PARAM);
	classic_put32(mem + CID_AT, id + 1000);
	CHECK("an ID that was never given is fragConnectionIDNotFound and the variable stays", close_conn(c, CID_AT) == CFM_FRAG_CONNECTION
		&& cid() == id + 1000);
	classic_put32(mem + CID_AT, id);
	CHECK("a second reference was taken by GetSharedLibrary: the first close keeps the library, and zeroes the variable", close_conn(c, CID_AT) == 0
		&& cid() == 0 && classic_cfm_connection(c, id) == made && c->fragments.count >= 1);
	CHECK("the ID still works for the other reference", find_symbol(c, id, SYM_AT, ADDR_AT, CLASS_AT) == 0);
	classic_put32(mem + CID_AT, id);
	CHECK("the last close removes it and zeroes the variable", close_conn(c, CID_AT) == 0 && cid() == 0
		&& classic_cfm_connection(c, id) == NULL);
	closed_id = id;
	classic_put32(mem + CID_AT, closed_id);
	CHECK("a closed ID is not found by close or FindSymbol, and the variable stays", close_conn(c, CID_AT) == CFM_FRAG_CONNECTION
		&& cid() == closed_id && find_symbol(c, closed_id, SYM_AT, ADDR_AT, CLASS_AT) == CFM_FRAG_CONNECTION);
	CHECK("the library is made again", cfm_get_mem_fragment(&c->fragments, file, (uint32_t)len, "FixLib", CFM_LOAD_REFERENCE, &made, &main_at)
		== CFM_FRAG_OK && get_shared(c, NAME_AT + 0x100, M68K, CFM_LOAD_FIND, CID_AT, 0, 0) == 0);
	CHECK("it has a new ID: an ID is never reused, though the memory may be", cid() != closed_id && cid() != first_id
		&& classic_cfm_connection(c, closed_id) == NULL);
	id = cid();
	classic_put32(mem + CID_AT, id);
	CHECK("close once more, and the table is as it was", close_conn(c, CID_AT) == 0 && classic_cfm_connection(c, id) == NULL);

	classic_put32(mem + CID_AT, table_id);
	CHECK("a library of the table closes with no change: the variable is zeroed, the ID stays", close_conn(c, CID_AT) == 0 && cid() == 0
		&& classic_cfm_connection(c, table_id) != NULL);
}

/* No ID left to give (the counter is spent: an ID is never reused): the call fails with fragNoMem and the use it took is given back */
static void check_no_id(struct classic_cfm *c)
{
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);
	const uint32_t saved = c->last_id;
	struct cfm_connection *made = NULL;
	uint32_t main_at;

	CHECK("a fragment is loaded with no ID given", cfm_get_mem_fragment(&c->fragments, file, (uint32_t)len, "SpentLib", CFM_LOAD_REFERENCE, &made,
		&main_at) == CFM_FRAG_OK && made->uses == 1);
	put_pstring(NAME_AT + 0x1C0, "SpentLib");
	c->last_id = UINT32_MAX;
	CHECK("GetSharedLibrary with no ID left is fragNoMem and gives back the use it took", get_shared(c, NAME_AT + 0x1C0, M68K, CFM_LOAD_REFERENCE,
		CID_AT, 0, 0) == CFM_FRAG_NO_MEMORY && made->uses == 1);
	CHECK("kFindCFrag took none, so it gives none back", get_shared(c, NAME_AT + 0x1C0, M68K, CFM_LOAD_FIND, CID_AT, 0, 0) == CFM_FRAG_NO_MEMORY
		&& made->uses == 1);
	c->last_id = saved;
	CHECK("the fragment closes", cfm_close_connection(&c->fragments, made) == CFM_FRAG_OK);
}

int main(void)
{
	struct cfm_host host = fake_host();
	struct classic_cfm c;
	uint32_t pop = 0, id, id_find, id_private, a[8] = { 0 };
	char why[128];

	env.base = mem;
	check_drift();
	if (!classic_cfm_init(&c, &host)) {
		printf("classic_cfm_init failed\n");
		return 2;
	}
	put_pstring(NAME_AT, "StdCLib");

	classic_put32(mem + CID_AT, UNTOUCHED);
	classic_put32(mem + MAIN_AT, UNTOUCHED);
	memset(mem + ERR_AT, 0xEE, 8);
	CHECK("GetSharedLibrary of a table library: noErr, an ID, mainAddr 0", get_shared(&c, NAME_AT, M68K, CFM_LOAD_REFERENCE, CID_AT,
		MAIN_AT, ERR_AT) == 0 && cid() != 0 && cid() != UNTOUCHED && classic_get32(mem + MAIN_AT) == 0);
	id = cid();
	CHECK("errName is left alone on success", mem[ERR_AT] == 0xEE);
	CHECK("the ID stands for a connection, and 0 and a stranger's do not", classic_cfm_connection(&c, id) != NULL
		&& classic_cfm_connection(&c, 0) == NULL && classic_cfm_connection(&c, id + 100) == NULL);

	classic_put32(mem + CID_AT, UNTOUCHED);
	CHECK("asking again uses the connection and gives the same ID", get_shared(&c, NAME_AT, ANY, CFM_LOAD_REFERENCE, CID_AT, 0, 0) == 0
		&& cid() == id);
	CHECK("so does kFindCFrag", get_shared(&c, NAME_AT, M68K, CFM_LOAD_FIND, CID_AT, MAIN_AT, 0) == 0 && cid() == id);
	id_find = cid();
	CHECK("a private copy is another connection with another ID, and IDs are not reused", get_shared(&c, NAME_AT, M68K, CFM_LOAD_PRIVATE,
		CID_AT, 0, 0) == 0 && cid() != id && cid() != 0);
	id_private = cid();
	CHECK("the two connections are the two IDs'", classic_cfm_connection(&c, id) != classic_cfm_connection(&c, id_private)
		&& classic_cfm_connection(&c, id_find) == classic_cfm_connection(&c, id));

	put_pstring(NAME_AT + 0x40, "NoSuchLib");
	classic_put32(mem + CID_AT, UNTOUCHED);
	CHECK("a library that is not there is fragLibNotFound, errName holds its name, the ID is not written", get_shared(&c, NAME_AT + 0x40, M68K,
		CFM_LOAD_REFERENCE, CID_AT, MAIN_AT, ERR_AT) == CFM_FRAG_NO_LIBRARY && mem[ERR_AT] == 9 && memcmp(mem + ERR_AT + 1, "NoSuchLib", 9) == 0
		&& cid() == UNTOUCHED);
	CHECK("kFindCFrag of a name with no connection is the same, and errName may be NIL", get_shared(&c, NAME_AT + 0x40, M68K, CFM_LOAD_FIND,
		CID_AT, 0, 0) == CFM_FRAG_NO_LIBRARY);
	CHECK("a PowerPC library finds nothing in a 68k process", get_shared(&c, NAME_AT, PWPC, CFM_LOAD_REFERENCE, CID_AT, 0, 0)
		== CFM_FRAG_NO_LIBRARY && cid() == UNTOUCHED);
	CHECK("a flag that is not one of the three is paramErr", get_shared(&c, NAME_AT, M68K, 3, CID_AT, 0, 0) == CFM_FRAG_PARAM);
	CHECK("a NIL connection ID pointer is paramErr: the ID is the point of the call", get_shared(&c, NAME_AT, M68K, CFM_LOAD_REFERENCE, 0, 0, 0)
		== CFM_FRAG_PARAM);
	CHECK("a NIL library name is paramErr", get_shared(&c, 0, M68K, CFM_LOAD_REFERENCE, CID_AT, 0, 0) == CFM_FRAG_PARAM);
	mem[NAME_AT + 0x80] = 64;
	CHECK("a name longer than a Str63 is paramErr", get_shared(&c, NAME_AT + 0x80, M68K, CFM_LOAD_REFERENCE, CID_AT, 0, 0) == CFM_FRAG_PARAM);

	put_pstring(NAME_AT + 0xC0, "Bad");
	mem[NAME_AT + 0xC2] = 0;
	CHECK("a NUL inside a library name is paramErr: a C string would cut it", get_shared(&c, NAME_AT + 0xC0, M68K, CFM_LOAD_REFERENCE,
		CID_AT, 0, 0) == CFM_FRAG_PARAM);

	check_no_id(&c);
	check_fragment(&c, id);

	a[0] = a[1] = 0;
	CHECK("selector 0 ends the run with a sentence", serve(&c, 0, a, 0, &pop, why) == 0x10000 && strstr(why, "selector 0") != NULL
		&& classic_get16(mem + SP + 6) == RESULT_MARK);
	CHECK("selector 8 the same", serve(&c, 8, a, 0, &pop, why) == 0x10000 && strstr(why, "selector 8") != NULL);
	CHECK("GetDiskFragment is named and not served", serve(&c, 2, a, 8, &pop, why) == 0x10000 && strstr(why, "GetDiskFragment") != NULL
		&& classic_get16(mem + SP + 6 + 4 * 8) == RESULT_MARK);
	CHECK("a selector not yet served is named too", serve(&c, 6, a, 2, &pop, why) == 0x10000 && strstr(why, "CountSymbols") != NULL);

	classic_cfm_destroy(&c);
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
