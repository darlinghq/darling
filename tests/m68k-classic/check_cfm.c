/* SPDX-License-Identifier: GPL-3.0-only */
/* The Code Fragment Manager's API for 68k code (Classic/classic_cfm.c): the Pascal frame of _CodeFragmentDispatch, the
   ConnectionIDs and GetSharedLibrary, on flat fake guest memory and a fake cfm_host. No engine. */
#include "classic_test.h"

#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "classic_cfm.h"
#include "classic_mm.h"
#include "fixture_m68k.h"
#include <pef/pef.h>
/* the generated table is a build product, which the pre-commit syntax check does not have: the build defines this */
#ifdef CLASSIC_CFM_DRIFT
#include "classic_traps.h"

/* classic_mm.c's generated Appearance wrappers find Darling's functions here; this test serves none of them */
void (*classic_glue_import(const char *name))(void)
{
	(void)name;
	return NULL;
}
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

/* as the classic image's adapter answers (classic_cfm68k_load.c): the libraries the import table has a name of */
static int fake_has_library(void *ctx, const char *name)
{
	(void)ctx;
	return classic_mm_import_has_library(name);
}

#define REGIONS 512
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

/* guest memory as the 68k sees it: the sections the fake host mapped, else the flat memory */
static int guest_read(void *ctx, uint32_t addr, unsigned size, uint32_t *value)
{
	unsigned i;
	uint32_t v = 0, k;

	(void)ctx;
	for (i = 0; i < region_count; i++)
		if (addr >= regions[i].at && addr - regions[i].at + size <= regions[i].length) {
			for (k = 0; k < size; k++)
				v = v << 8 | regions[i].host[addr - regions[i].at + k];
			*value = v;
			return 1;
		}
	if (addr + size > MEM_SIZE)
		return 0;
	for (k = 0; k < size; k++)
		v = v << 8 | mem[addr + k];
	*value = v;
	return 1;
}

static void write_guest32(uint32_t address, uint32_t value)
{
	unsigned i;

	for (i = 0; i < region_count; i++)
		if (address >= regions[i].at && address + 4 <= regions[i].at + regions[i].length) {
			classic_put32(regions[i].host + (address - regions[i].at), value);
			return;
		}
}

#define DESC_AT 0x11000u

/* a RoutineDescriptor of one 68k record whose procDescriptor is proc (the layout of check_mm.c), and what the resolver makes of it */
static enum classic_mm_status resolve_over(uint32_t proc, struct classic_mm_target *t)
{
	memset(mem + DESC_AT, 0, 32);
	classic_put16(mem + DESC_AT, 0xAAFE);
	mem[DESC_AT + 2] = 7;
	classic_put32(mem + DESC_AT + 12, 1);        /* procInfo: C convention, no parameters */
	classic_put32(mem + DESC_AT + 12 + 8, proc);
	return classic_mm_resolve(guest_read, NULL, 0, DESC_AT, t);
}

static int resolves_as_vector(uint32_t vector)
{
	struct classic_mm_target t;

	return resolve_over(vector, &t) == CLASSIC_MM_OK && t.cframe == 1 && t.a1 == vector + 4;
}

static int resolves_as_code(uint32_t address)
{
	struct classic_mm_target t;

	return resolve_over(address, &t) == CLASSIC_MM_OK && t.cframe == 0 && t.pc == address;
}

/* what the fake host's call of an initialization or termination routine saw: the routine's own vector resolved as a vector or not */
static struct {
	unsigned n;
	struct { uint32_t tvect, arg; int as_vector; } c[8];
} calls;
static uint32_t init_result;
static int corrupt_vectors;   /* a routine overwrites the vector it was called through, as a program may */
static struct classic_cfm *the_cfm;
static uint32_t term_probe_id;   /* when set, a term routine's call also calls the API at a frame of its own: all of it must be refused */
static int init_probe;           /* an initialization routine calls the API at a frame of its own: all of it must be served */
static int term_probe_result, probe_refused[3];
static unsigned probe_runs;
/* what the initialization routine's calls gave: the OSErr of each, 0x10000 for one that was not served */
static struct { int self, find, count, ind, close, load; uint32_t id, id_after_close, address, symbols; } init_saw;

#define PROBE_SP 0x19000u
#define PROBE_NAME 0x19100u
#define PROBE_LIB 0x19140u
#define PROBE_CID 0x19180u
#define PROBE_ADDR 0x19184u
#define PROBE_COUNT 0x19188u
#define PROBE_IND 0x19200u

/* a call of the API from inside a routine of a fragment, at a frame of its own: its OSErr, 0x10000 when it was refused as not reentrant (the
   run would end) and 0x20000 when it was not served for another reason */
static int nested_call(unsigned selector, const uint32_t *a, unsigned n)
{
	uint32_t pop;
	char why[200];
	unsigned i;

	classic_put32(mem + PROBE_SP, 0);
	classic_put16(mem + PROBE_SP + 4, (uint16_t)selector);
	for (i = 0; i < n; i++)
		classic_put32(mem + PROBE_SP + 6 + 4 * (n - 1 - i), a[i]);
	if (!classic_cfm_serve(the_cfm, &env, PROBE_SP, &pop, why, sizeof why))
		return strstr(why, "not reentrant") != NULL ? 0x10000 : 0x20000;
	return (int16_t)classic_get16(mem + PROBE_SP + 6 + 4 * n);
}

static int nested_refused(unsigned selector, const uint32_t *a, unsigned n)
{
	return nested_call(selector, a, n) == 0x10000;
}

/* what an initialization routine may do (GUESS C99): find its own connection by the name the load gave it, look its symbols up, fail to end the
   load's own use (LaunchCFMApp GUESS G7) and load something else, here junk that is refused as a container */
static void init_calls_api(void)
{
	const uint32_t self[6] = { PROBE_LIB, M68K, CFM_LOAD_FIND, PROBE_CID, 0, 0 };
	const uint32_t load[7] = { 0x19300u, 64, 0, CFM_LOAD_REFERENCE, 0, 0, 0 };
	uint32_t find[4] = { 0, PROBE_NAME, PROBE_ADDR, 0 }, count[2] = { 0, PROBE_COUNT }, ind[5] = { 0, 0, PROBE_IND, 0, 0 };
	const uint32_t close_[1] = { PROBE_CID };

	memset(&init_saw, 0, sizeof init_saw);
	memset(mem + PROBE_CID, 0, 12);
	mem[PROBE_LIB] = 8;
	memcpy(mem + PROBE_LIB + 1, "ProbeLib", 8);
	init_saw.self = nested_call(1, self, 6);
	init_saw.id = find[0] = count[0] = ind[0] = classic_get32(mem + PROBE_CID);
	init_saw.find = nested_call(5, find, 4);
	init_saw.count = nested_call(6, count, 2);
	init_saw.ind = nested_call(7, ind, 5);
	init_saw.close = nested_call(4, close_, 1);
	init_saw.load = nested_call(3, load, 7);
	init_saw.id_after_close = classic_get32(mem + PROBE_CID);
	init_saw.address = classic_get32(mem + PROBE_ADDR);
	init_saw.symbols = classic_get32(mem + PROBE_COUNT);
}

static uint32_t host_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	(void)ctx;
	if (calls.n < 8) {
		calls.c[calls.n].tvect = tvect;
		calls.c[calls.n].arg = arg;
		calls.c[calls.n].as_vector = resolves_as_vector(tvect);
	}
	calls.n++;
	if (corrupt_vectors) {
		write_guest32(tvect, 0x20);        /* the vector now names code that is in no section ... */
		write_guest32(tvect + 4, 0x30);    /* ... and another A5 */
	}
	if (arg != 0 && init_probe) {
		mem[PROBE_NAME] = 4;
		memcpy(mem + PROBE_NAME + 1, "sub3", 4);
		init_calls_api();
		probe_runs++;
	}
	if (arg == 0 && term_probe_id != 0) {
		const uint32_t get_shared_args[6] = { NAME_AT, M68K, CFM_LOAD_REFERENCE, CID_AT, 0, 0 };
		const uint32_t find_args[4] = { term_probe_id, PROBE_NAME, 0, 0 };
		const uint32_t get_mem_args[7] = { 0x12000u, 64, 0, CFM_LOAD_REFERENCE, 0, 0, 0 };

		mem[PROBE_NAME] = 4;
		memcpy(mem + PROBE_NAME + 1, "sub3", 4);
		probe_refused[0] = nested_refused(1, get_shared_args, 6);
		probe_refused[1] = nested_refused(5, find_args, 4);
		probe_refused[2] = nested_refused(3, get_mem_args, 7);
		term_probe_result = probe_refused[0] && probe_refused[1] && probe_refused[2];
		probe_runs++;
	}
	return arg != 0 ? init_result : 0;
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
	h.has_library = fake_has_library;
	h.lookup = fake_lookup;
	h.map = region_map;
	h.protect = region_protect;
	h.flush = region_flush;
	h.call = host_call;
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
		classic_put32(mem + ADDR_AT, UNTOUCHED);
		CHECK("FindSymbol of a table library is cfragNoSymbolErr, writes nothing and does not end the run (GUESS C94)", serve(c, 5, b, 4, &pop, why)
			== CFM_FRAG_NO_SYMBOL && classic_get32(mem + ADDR_AT) == UNTOUCHED);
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

#define CONT_AT 0x12000u
#define MNAME_AT 0x11800u
#define MCID_AT 0x11900u
#define MMAIN_AT 0x11904u
#define MERR_AT 0x11A00u

static int get_mem(struct classic_cfm *c, uint32_t addr, uint32_t length, uint32_t name, uint32_t flags, uint32_t cidp, uint32_t mainp,
	uint32_t errp)
{
	const uint32_t a[7] = { addr, length, name, flags, cidp, mainp, errp };
	uint32_t pop;
	char why[128];
	int r = serve(c, 3, a, 7, &pop, why);

	CHECK("GetMemFragment pops the selector and seven parameters", r == 0x10000 || pop == 2 + 7 * 4);
	return r;
}

/* GetMemFragment, the way a program calls it: a container in its own memory */
static void check_get_mem(struct classic_cfm *c)
{
	uint8_t file[FX68_MAX];
	uint32_t id, main_at;
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY), app_len;
	struct cfm_connection *conn;
	unsigned i;

	memcpy(mem + CONT_AT, file, len);
	put_pstring(MNAME_AT, "MemLib");
	classic_put32(mem + MCID_AT, UNTOUCHED);
	classic_put32(mem + MMAIN_AT, UNTOUCHED);
	mem[MERR_AT] = 0xEE;
	CHECK("GetMemFragment of a library: an ID, no main, errName empty", get_mem(c, CONT_AT, (uint32_t)len, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT,
		MMAIN_AT, MERR_AT) == 0 && classic_get32(mem + MCID_AT) != 0 && classic_get32(mem + MCID_AT) != UNTOUCHED
		&& classic_get32(mem + MMAIN_AT) == 0 && mem[MERR_AT] == 0);
	id = classic_get32(mem + MCID_AT);
	conn = classic_cfm_connection(c, id);
	CHECK("the ID is a fragment's connection", conn != NULL && conn->fragment != NULL && conn->uses == 1);
	put_pstring(SYM_AT, "sub3");
	CHECK("and FindSymbol through it finds a vector", find_symbol(c, id, SYM_AT, ADDR_AT, CLASS_AT) == 0 && mem[CLASS_AT] == 2);
	CHECK("the same name again is the same connection, one more use", get_mem(c, CONT_AT, (uint32_t)len, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT, 0, 0)
		== 0 && classic_get32(mem + MCID_AT) == id && conn->uses == 2);
	CHECK("kFindCFrag finds it and takes no use", get_mem(c, CONT_AT, (uint32_t)len, MNAME_AT, CFM_LOAD_FIND, MCID_AT, 0, 0) == 0
		&& classic_get32(mem + MCID_AT) == id && conn->uses == 2);
	CHECK("a name with no connection is fragLibNotFound, and the outputs are zeroed", (classic_put32(mem + MCID_AT, UNTOUCHED),
		get_mem(c, CONT_AT, (uint32_t)len, NAME_AT + 0x40, CFM_LOAD_FIND, MCID_AT, MMAIN_AT, MERR_AT)) == CFM_FRAG_NO_LIBRARY
		&& classic_get32(mem + MCID_AT) == 0 && mem[MERR_AT] == 9);
	for (i = 0; i < 2; i++) {
		classic_put32(mem + MCID_AT, id);
		CHECK("closing it twice frees it", close_conn(c, MCID_AT) == 0);
	}
	CHECK("so the ID is gone", classic_cfm_connection(c, id) == NULL);

	app_len = fx68_build(file, sizeof file, FX68_APP);
	memcpy(mem + CONT_AT, file, app_len);
	CHECK("a container with a main gives its vector", get_mem(c, CONT_AT, (uint32_t)app_len, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT, MMAIN_AT, 0) == 0
		&& (main_at = classic_get32(mem + MMAIN_AT)) != 0
		&& main_at == classic_cfm_connection(c, classic_get32(mem + MCID_AT))->fragment->entries.main.address);
	classic_put32(mem + MCID_AT, classic_get32(mem + MCID_AT));
	/* below 64 KiB cg_ptr moves an address to the low-memory block, where the core would copy from and the probe does not read */
	const uint32_t kept_id = classic_get32(mem + MCID_AT);

	memcpy(mem + 0x5000, file, len);
	env.lowmem = 0x8000;
	CHECK("a container that cg_ptr moves to the low-memory block is paramErr", get_mem(c, 0x5000, (uint32_t)len, MNAME_AT, CFM_LOAD_REFERENCE,
		MCID_AT, 0, 0) == CFM_FRAG_PARAM);
	env.lowmem = 0;
	CHECK("and one below 64 KiB that it does not move loads", get_mem(c, 0x5000, (uint32_t)len, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT, 0, 0) == 0
		&& close_conn(c, MCID_AT) == 0);
	{
		const uint32_t saved = c->last_id;
		const size_t table = c->fragments.count;

		c->last_id = UINT32_MAX;
		CHECK("with no ID left GetMemFragment is fragNoMem and the fragment it loaded is closed again", get_mem(c, 0x5000, (uint32_t)len, 0,
			CFM_LOAD_REFERENCE, MCID_AT, 0, 0) == CFM_FRAG_NO_MEMORY && c->fragments.count == table);
		c->last_id = saved;
	}
	classic_put32(mem + MCID_AT, kept_id);
	/* a 24-bit program: -1 is a value to cg_ptr and reaches the core as a host pointer unless refused here */
	id = classic_get32(mem + MCID_AT);
	env.addr_mask = 0x00FFFFFFu;
	CHECK("address -1 of a 24-bit program is paramErr", get_mem(c, 0xFFFFFFFFu, 16, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT, 0, 0) == CFM_FRAG_PARAM);
	CHECK("so is -1 for the name and for each output", get_mem(c, CONT_AT, (uint32_t)app_len, 0xFFFFFFFFu, CFM_LOAD_REFERENCE, 0, 0, 0) == CFM_FRAG_PARAM
		&& get_mem(c, CONT_AT, (uint32_t)app_len, 0, CFM_LOAD_REFERENCE, 0xFFFFFFFFu, 0, 0) == CFM_FRAG_PARAM
		&& get_mem(c, CONT_AT, (uint32_t)app_len, 0, CFM_LOAD_REFERENCE, 0, 0xFFFFFFFFu, 0) == CFM_FRAG_PARAM
		&& get_mem(c, CONT_AT, (uint32_t)app_len, 0, CFM_LOAD_REFERENCE, 0, 0, 0xFFFFFFFFu) == CFM_FRAG_PARAM);
	CHECK("a length that wraps past the top is paramErr", get_mem(c, CONT_AT, 0xFFFFFFF0u, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT, 0, 0) == CFM_FRAG_PARAM);
	env.addr_mask = 0;
	classic_put32(mem + MCID_AT, id);
	CHECK("an unnamed fragment with NIL outputs is accepted", get_mem(c, CONT_AT, (uint32_t)app_len, 0, CFM_LOAD_REFERENCE, 0, 0, 0) == 0);
	CHECK("and is not shared by name: closing the first leaves the unnamed one", close_conn(c, MCID_AT) == 0 && c->fragments.count > 0
		&& cfm_close_connection(&c->fragments, c->fragments.connections[c->fragments.count - 1]) == CFM_FRAG_OK);

	CHECK("NIL container is paramErr", get_mem(c, 0, 64, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT, 0, 0) == CFM_FRAG_PARAM);
	CHECK("length 0 is paramErr", get_mem(c, CONT_AT, 0, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT, 0, 0) == CFM_FRAG_PARAM);
	CHECK("a container whose last byte is outside memory is paramErr, not a host fault", get_mem(c, MEM_SIZE - 16, 64, MNAME_AT, CFM_LOAD_REFERENCE,
		MCID_AT, 0, 0) == CFM_FRAG_PARAM);
	CHECK("so is one whose first byte is", get_mem(c, MEM_SIZE + 0x1000u, 64, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT, 0, 0) == CFM_FRAG_PARAM);
	CHECK("a flag that is not one of the three is paramErr", get_mem(c, CONT_AT, (uint32_t)app_len, MNAME_AT, 3, MCID_AT, 0, 0) == CFM_FRAG_PARAM);
	mem[MNAME_AT + 7] = 0;
	memset(mem + CONT_AT, 0x41, 64);
	put_pstring(MNAME_AT, "Junk");
	CHECK("bytes that are not a container are the format error, errName holds the name", get_mem(c, CONT_AT, 64, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT,
		MMAIN_AT, MERR_AT) == -2806 && classic_get32(mem + MCID_AT) == 0 && mem[MERR_AT] == 4 && memcmp(mem + MERR_AT + 1, "Junk", 4) == 0);

	len = fx68_build(file, sizeof file, FX68_LIBRARY | FX68_IMPORT);
	memcpy(mem + CONT_AT, file, len);
	put_pstring(MNAME_AT, "NeedsNav");
	CHECK("a library that imports a symbol fails, naming the import and its library: no import stubs yet", get_mem(c, CONT_AT, (uint32_t)len, MNAME_AT,
		CFM_LOAD_REFERENCE, MCID_AT, 0, MERR_AT) != 0 && classic_get32(mem + MCID_AT) == 0 && c->load_error[0] != 0
		&& strstr(c->load_error, "other_routine") != NULL && strstr(c->load_error, "OtherLib") != NULL);
}

static int count_symbols(struct classic_cfm *c, uint32_t id, uint32_t countp)
{
	const uint32_t a[2] = { id, countp };
	uint32_t pop;
	char why[160];
	int r = serve(c, 6, a, 2, &pop, why);

	CHECK("CountSymbols pops the selector and two parameters", r == 0x10000 || pop == 2 + 2 * 4);
	return r;
}

static int get_ind(struct classic_cfm *c, uint32_t id, uint32_t index, uint32_t namep, uint32_t addrp, uint32_t classp)
{
	const uint32_t a[5] = { id, index, namep, addrp, classp };
	uint32_t pop;
	char why[160];
	int r = serve(c, 7, a, 5, &pop, why);

	CHECK("GetIndSymbol pops the selector and five parameters", r == 0x10000 || pop == 2 + 5 * 4);
	return r;
}

#define COUNT_AT 0x10B00u
#define IND_NAME_AT 0x10C00u

/* A 24-bit program's -1 is a value to cg_ptr, which would hand the core the host pointer 0xFFFFFFFF: every pointer parameter of every selector
   refuses it with paramErr before anything is written */
static void check_wild_pointers(struct classic_cfm *c, uint32_t id)
{
	const uint32_t W = 0xFFFFFFFFu;
	int ok;

	env.addr_mask = 0x00FFFFFFu;
	put_pstring(SYM_AT, "sub3");
	classic_put32(mem + ADDR_AT, UNTOUCHED);
	classic_put32(mem + CID_AT, id);
	ok = get_shared(c, W, M68K, CFM_LOAD_FIND, CID_AT, 0, 0) == CFM_FRAG_PARAM && get_shared(c, NAME_AT, M68K, CFM_LOAD_FIND, W, 0, 0) == CFM_FRAG_PARAM
		&& get_shared(c, NAME_AT, M68K, CFM_LOAD_FIND, CID_AT, W, 0) == CFM_FRAG_PARAM && get_shared(c, NAME_AT, M68K, CFM_LOAD_FIND, CID_AT, 0, W)
		== CFM_FRAG_PARAM;
	CHECK("GetSharedLibrary refuses -1 for its name and each output", ok);
	CHECK("CloseConnection refuses -1", close_conn(c, W) == CFM_FRAG_PARAM && cid() == id);
	CHECK("FindSymbol refuses -1 for its name and each output, and writes nothing", find_symbol(c, id, W, ADDR_AT, CLASS_AT) == CFM_FRAG_PARAM
		&& find_symbol(c, id, SYM_AT, W, 0) == CFM_FRAG_PARAM && find_symbol(c, id, SYM_AT, ADDR_AT, W) == CFM_FRAG_PARAM
		&& classic_get32(mem + ADDR_AT) == UNTOUCHED);
	CHECK("CountSymbols refuses -1", count_symbols(c, id, W) == CFM_FRAG_PARAM);
	CHECK("GetIndSymbol refuses -1 for the name, the address and the class", get_ind(c, id, 0, W, ADDR_AT, CLASS_AT) == CFM_FRAG_PARAM
		&& get_ind(c, id, 0, IND_NAME_AT, W, CLASS_AT) == CFM_FRAG_PARAM && get_ind(c, id, 0, IND_NAME_AT, ADDR_AT, W) == CFM_FRAG_PARAM
		&& classic_get32(mem + ADDR_AT) == UNTOUCHED);
	env.addr_mask = 0;
}

/* CountSymbols and GetIndSymbol of a library of the byte-built fixture, and what they say for a library of the table */
static void check_symbol_lists(struct classic_cfm *c, uint32_t table_id)
{
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);
	struct cfm_connection *made = NULL;
	uint32_t main_at, id, count, i, uniq = 0, data = 0, vectors = 0, pop;
	char names[FX68_COUNT + 1][256], why[160];
	int agree = 1;

	CHECK("a library is made", cfm_get_mem_fragment(&c->fragments, file, (uint32_t)len, "ListLib", CFM_LOAD_REFERENCE, &made, &main_at) == CFM_FRAG_OK);
	put_pstring(NAME_AT + 0x180, "ListLib");
	CHECK("and has an ID", get_shared(c, NAME_AT + 0x180, M68K, CFM_LOAD_FIND, CID_AT, 0, 0) == 0);
	id = cid();
	classic_put32(mem + COUNT_AT, UNTOUCHED);
	CHECK("CountSymbols counts the vectors and the data export", count_symbols(c, id, COUNT_AT) == 0 && classic_get32(mem + COUNT_AT) == FX68_COUNT + 1);
	count = classic_get32(mem + COUNT_AT);
	for (i = 0; i < count && i < FX68_COUNT + 1; i++) {
		uint32_t j, address;
		uint8_t cls;

		classic_put32(mem + ADDR_AT, UNTOUCHED);
		mem[CLASS_AT] = 0xEE;
		agree = agree && get_ind(c, id, i, IND_NAME_AT, ADDR_AT, CLASS_AT) == 0 && mem[IND_NAME_AT] > 0
			&& classic_get32(mem + ADDR_AT) != UNTOUCHED;
		memcpy(names[i], mem + IND_NAME_AT + 1, mem[IND_NAME_AT]);
		names[i][mem[IND_NAME_AT]] = 0;
		address = classic_get32(mem + ADDR_AT);
		cls = mem[CLASS_AT];
		put_pstring(SYM_AT, names[i]);
		agree = agree && find_symbol(c, id, SYM_AT, ADDR_AT, CLASS_AT) == 0 && classic_get32(mem + ADDR_AT) == address && mem[CLASS_AT] == cls;
		data += cls == 1;
		vectors += cls == 2;
		for (j = 0; j < i; j++)
			uniq += strcmp(names[j], names[i]) == 0;
	}
	CHECK("every index from 0 names a symbol that FindSymbol finds at the same address and class", agree && uniq == 0);
	CHECK("one is data and the others vectors", data == 1 && vectors == FX68_COUNT);
	classic_put32(mem + ADDR_AT, UNTOUCHED);
	mem[IND_NAME_AT] = 0x77;
	CHECK("the index count is past the end: fragSymbolNotFound, the outputs stay", get_ind(c, id, count, IND_NAME_AT, ADDR_AT, CLASS_AT)
		== CFM_FRAG_NO_SYMBOL && classic_get32(mem + ADDR_AT) == UNTOUCHED && mem[IND_NAME_AT] == 0x77);
	CHECK("NIL outputs are accepted", get_ind(c, id, 0, 0, 0, 0) == 0);
	CHECK("a NIL count pointer is paramErr", count_symbols(c, id, 0) == CFM_FRAG_PARAM);
	CHECK("an ID that was never given is fragConnectionIDNotFound, for both", count_symbols(c, id + 1000, COUNT_AT) == CFM_FRAG_CONNECTION
		&& get_ind(c, id + 1000, 0, IND_NAME_AT, ADDR_AT, CLASS_AT) == CFM_FRAG_CONNECTION);
	{
		const uint32_t a[2] = { table_id, COUNT_AT }, b[5] = { table_id, 0, IND_NAME_AT, ADDR_AT, CLASS_AT };

		classic_put16(mem + SP + 6 + 8, RESULT_MARK);
		classic_put32(mem + COUNT_AT, UNTOUCHED);
		CHECK("CountSymbols of a table library is noErr with 0, and does not end the run (GUESS C94)", serve(c, 6, a, 2, &pop, why)
			== 0 && classic_get32(mem + COUNT_AT) == 0);
		CHECK("GetIndSymbol of a table library is cfragNoSymbolErr", serve(c, 7, b, 5, &pop, why) == CFM_FRAG_NO_SYMBOL);
	}
	classic_put32(mem + CID_AT, id);
	CHECK("the library is closed", close_conn(c, CID_AT) == 0);
	CHECK("and its ID lists nothing", count_symbols(c, id, COUNT_AT) == CFM_FRAG_CONNECTION);
}

/* the guard (GUESS C99): an initialization routine's own calls of the API are served, on its thread */
static void check_guard(struct classic_cfm *c)
{
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_APP);
	const size_t ids = c->count, connections = c->fragments.count;

	CHECK("not busy outside a routine, and no init of the caller's runs", !cfm_fragments_busy(&c->fragments)
		&& !cfm_fragments_own_init(&c->fragments));
	memcpy(mem + CONT_AT, file, len);
	put_pstring(MNAME_AT, "ProbeLib");
	init_probe = 1;
	probe_runs = 0;
	CHECK("a library whose init calls the API loads", get_mem(c, CONT_AT, (uint32_t)len, MNAME_AT, CFM_LOAD_REFERENCE, MCID_AT, MMAIN_AT, 0) == 0
		&& probe_runs == 1);
	CHECK("its init found its own connection by name with kFindCFrag: the ID the load then gives", init_saw.self == 0 && init_saw.id != 0
		&& init_saw.id == classic_get32(mem + MCID_AT));
	CHECK("and a symbol of its own, the count of them and the first by index", init_saw.find == 0 && init_saw.address != 0
		&& init_saw.count == 0 && init_saw.symbols == FX68_COUNT + 1 && init_saw.ind == 0);
	CHECK("it could not end the load's own use: fragConnectionIDNotFound, the ID not zeroed", init_saw.close == CFM_FRAG_CONNECTION
		&& init_saw.id_after_close == init_saw.id);
	CHECK("its GetMemFragment of junk was served too: a format error", init_saw.load == CFM_FRAG_FORMAT);
	init_probe = 0;
	CHECK("and the guard is down again", !cfm_fragments_busy(&c->fragments) && close_conn(c, MCID_AT) == 0 && c->count == ids);

	/* the routine asked for an ID of its connection and then failed: the connection is gone, and so is the ID */
	init_probe = 1;
	init_result = 1;
	CHECK("an init that took an ID of itself and fails: the load gives its error", get_mem(c, CONT_AT, (uint32_t)len, MNAME_AT, CFM_LOAD_REFERENCE,
		MCID_AT, MMAIN_AT, 0) == 1 && probe_runs == 2 && init_saw.self == 0 && init_saw.id != 0);
	CHECK("and its ID stands for nothing any more", classic_cfm_connection(c, init_saw.id) == NULL && c->count == ids
		&& c->fragments.count == connections);
	CHECK("the reason of the junk its init tried to load is not given as this load's", init_saw.load == CFM_FRAG_FORMAT && c->load_error[0] == 0
		&& c->fragments.last_error[0] == 0);
	init_probe = 0;
	init_result = 0;
	CHECK("the API works again", get_shared(c, NAME_AT, M68K, CFM_LOAD_REFERENCE, CID_AT, 0, 0) == 0);
}

/* a world is registered iff a second one cannot be registered over its first byte */
static int world_registered(uint32_t start)
{
	int r = classic_mm_register_world(start, 1, 0);

	if (r)
		classic_mm_unregister_world(start);
	return !r;
}

#define DUMMY_AT 0xA0000000u

/* every slot of the registry is free: fills it and empties it again */
static int registry_empty(void)
{
	unsigned i, ok = 0;

	for (i = 0; i < CLASSIC_MM_MAX_WORLDS; i++)
		ok += classic_mm_register_world(DUMMY_AT + i * 0x1000u, 0x100, 0);
	for (i = 0; i < CLASSIC_MM_MAX_WORLDS; i++)
		classic_mm_unregister_world(DUMMY_AT + i * 0x1000u);
	return ok == CLASSIC_MM_MAX_WORLDS;
}

static uint32_t data_of(const struct cfm_connection *c)
{
	return c->fragment->section_address[1];
}

static uint32_t vector_of(const struct cfm_connection *c, const char *name)
{
	uint32_t v = 0;

	return cfm_find_export(c->fragment, name, &v) ? v : 0;
}

#define F_CODE 0x13000u
#define F_DATA1 0x13100u
#define F_DATA2 0x13200u

/* a fragment of our own making, with no exports: sections of 0x100 bytes at F_CODE, F_DATA1 and F_DATA2 in the flat memory; main and term
   vectors in the first data section (A5 0x13120), init in the second (A5 0x13220). The hooks are called as the table calls them. */
static void check_hooks_direct(struct classic_cfm *c)
{
	uint32_t address[3] = { F_CODE, F_DATA1, F_DATA2 }, size[3] = { 0x100, 0x100, 0x100 };
	struct cfm_fragment f;
	unsigned dummies;

	memset(&f, 0, sizeof f);
	f.section_count = 3;
	f.section_address = address;
	f.section_size = size;
	f.entries.main.present = f.entries.init.present = f.entries.term.present = 1;
	f.entries.main.address = F_DATA1 + 0x10;
	f.entries.term.address = F_DATA1 + 0x18;
	f.entries.init.address = F_DATA2 + 0x10;
	classic_put32(mem + F_DATA1 + 0x10, F_CODE + 0x10); classic_put32(mem + F_DATA1 + 0x14, F_DATA1 + 0x20);
	classic_put32(mem + F_DATA1 + 0x18, F_CODE + 0x30); classic_put32(mem + F_DATA1 + 0x1C, F_DATA1 + 0x20);
	classic_put32(mem + F_DATA2 + 0x10, F_CODE + 0x20); classic_put32(mem + F_DATA2 + 0x14, F_DATA2 + 0x20);

	CHECK("a fragment with no exports registers the sections of its main, init and term", c->fragments.loaded(c->fragments.hook_ctx, &f)
		&& world_registered(F_DATA1) && world_registered(F_DATA2) && resolves_as_vector(F_DATA1 + 0x10) && resolves_as_vector(F_DATA2 + 0x10)
		&& !world_registered(F_CODE));
	classic_put32(mem + F_DATA1 + 0x14, 0);
	classic_put32(mem + F_DATA2 + 0x10, 0);
	c->fragments.released(c->fragments.hook_ctx, &f);
	CHECK("released unregisters what loaded registered, though the vectors were overwritten since", registry_empty());

	for (dummies = 0; dummies < CLASSIC_MM_MAX_WORLDS - 1; dummies++)
		classic_mm_register_world(DUMMY_AT + dummies * 0x1000u, 0x100, 0);
	classic_put32(mem + F_DATA1 + 0x14, F_DATA1 + 0x20);
	classic_put32(mem + F_DATA2 + 0x10, F_CODE + 0x20);
	c->load_error[0] = 0;
	CHECK("when the second world does not fit the first is taken back", !c->fragments.loaded(c->fragments.hook_ctx, &f)
		&& !world_registered(F_DATA1) && !world_registered(F_DATA2) && strstr(c->load_error, "cannot be registered") != NULL);
	for (dummies = 0; dummies < CLASSIC_MM_MAX_WORLDS - 1; dummies++)
		classic_mm_unregister_world(DUMMY_AT + dummies * 0x1000u);
	CHECK("and nothing stays", registry_empty());

	f.entries.main.address = F_DATA1 + 0xFC;
	classic_put32(mem + F_DATA1 + 0xFC, F_CODE + 0x10);
	classic_put32(mem + F_DATA2, F_DATA1 + 0x20);
	CHECK("a vector that starts inside a section but ends outside it is refused", !c->fragments.loaded(c->fragments.hook_ctx, &f)
		&& strstr(c->load_error, "in no section") != NULL && registry_empty());
}

/* the worlds of a fragment (GUESS C98): registered by the table's loaded hook, before init; unregistered by released, after term */
static void check_worlds(struct classic_cfm *c)
{
	uint8_t lib[FX68_MAX], app[FX68_MAX], bad[FX68_MAX];
	size_t lib_len = fx68_build(lib, sizeof lib, FX68_LIBRARY), app_len = fx68_build(app, sizeof app, FX68_APP | FX68_TERM);
	size_t bad_len = fx68_build(bad, sizeof bad, FX68_LIBRARY);
	struct cfm_connection *a = NULL, *b = NULL, *again = NULL, *copy = NULL;
	struct pef_container pc;
	struct pef_section sec;
	uint32_t main_at, sub3, copy_sub3, data, copy_data, i, other_data = 0;
	unsigned dummies;
	const size_t table_connections = c->fragments.count;   /* the libraries of the table, which have no fragment */

	calls.n = 0;
	probe_runs = 0;
	CHECK("the registry starts empty", registry_empty());
	CHECK("a library is made", cfm_get_mem_fragment(&c->fragments, lib, (uint32_t)lib_len, "WorldLib", CFM_LOAD_REFERENCE, &a, &main_at)
		== CFM_FRAG_OK && calls.n == 0);
	sub3 = vector_of(a, "sub3");
	data = data_of(a);
	CHECK("its data section is a world and a descriptor over its vector is a CFM-68K routine", world_registered(data) && resolves_as_vector(sub3));
	CHECK("a second request shares the connection and the world", cfm_get_mem_fragment(&c->fragments, lib, (uint32_t)lib_len, "WorldLib",
		CFM_LOAD_REFERENCE, &again, &main_at) == CFM_FRAG_OK && again == a && world_registered(data));
	CHECK("the first close keeps the world", cfm_close_connection(&c->fragments, a) == CFM_FRAG_OK && world_registered(data) && resolves_as_vector(sub3));
	CHECK("a private copy registers a second world at other addresses", cfm_get_mem_fragment(&c->fragments, lib, (uint32_t)lib_len,
		"WorldLib", CFM_LOAD_PRIVATE, &copy, &main_at) == CFM_FRAG_OK && copy != a && data_of(copy) != data && world_registered(data_of(copy))
		&& world_registered(data));
	copy_sub3 = vector_of(copy, "sub3");
	copy_data = data_of(copy);
	CHECK("the copy's vector is a routine too", resolves_as_vector(copy_sub3));
	CHECK("closing the copy unregisters its world only", cfm_close_connection(&c->fragments, copy) == CFM_FRAG_OK && !world_registered(copy_data)
		&& !resolves_as_vector(copy_sub3) && world_registered(data));
	CHECK("the last close unregisters the world: the same descriptor is plain code again", cfm_close_connection(&c->fragments, a) == CFM_FRAG_OK
		&& !world_registered(data) && resolves_as_code(sub3) && registry_empty());

	calls.n = 0;
	put_pstring(NAME_AT + 0x140, "AppLib");
	CHECK("a library with init, term and main is made", cfm_get_mem_fragment(&c->fragments, app, (uint32_t)app_len, "AppLib", CFM_LOAD_REFERENCE, &b,
		&main_at) == CFM_FRAG_OK);
	CHECK("its init ran once, with its own vector already a routine", calls.n == 1 && calls.c[0].arg != 0 && calls.c[0].as_vector
		&& calls.c[0].tvect == b->fragment->entries.init.address);
	CHECK("its main vector is a routine", resolves_as_vector(main_at) && main_at == b->fragment->entries.main.address);
	data = data_of(b);
	CHECK("closing it runs term while the world is still there, and then drops it", cfm_close_connection(&c->fragments, b) == CFM_FRAG_OK
		&& calls.n == 2 && calls.c[1].arg == 0 && calls.c[1].as_vector && !world_registered(data) && registry_empty());

	/* a term routine that asks for a symbol of its own connection: its ID maps but the connection is already out of the table */
	b = NULL;
	CHECK("the library is made again", cfm_get_mem_fragment(&c->fragments, app, (uint32_t)app_len, "AppLib", CFM_LOAD_REFERENCE, &b, &main_at)
		== CFM_FRAG_OK && get_shared(c, NAME_AT + 0x140, M68K, CFM_LOAD_REFERENCE, CID_AT, 0, 0) == 0);
	term_probe_id = cid();
	calls.n = 0;
	CHECK("the first close of two keeps it", close_conn(c, CID_AT) == 0 && calls.n == 0);
	classic_put32(mem + CID_AT, term_probe_id);
	CHECK("the last runs term, which cannot call the API (it would be refused with a message), though its own vector is still a routine", close_conn(c, CID_AT) == 0
		&& calls.n == 1 && calls.c[0].as_vector && probe_runs == 1 && term_probe_result && registry_empty());
	term_probe_id = 0;

	calls.n = 0;
	init_result = 1;
	b = NULL;
	CHECK("an init that fails leaves no world, though it ran with one", cfm_get_mem_fragment(&c->fragments, app, (uint32_t)app_len, "AppLib",
		CFM_LOAD_REFERENCE, &b, &main_at) == 1 && b == NULL && calls.n == 1 && calls.c[0].as_vector && registry_empty());
	init_result = 0;

	CHECK("the broken fixture opens", pef_open(bad, bad_len, &pc) == PEF_OK);
	for (i = 0; i < pc.section_count; i++)
		if (pef_section(&pc, i, &sec) == PEF_OK && sec.kind == PEF_SECTION_UNPACKED_DATA)
			other_data = sec.container_offset;
	classic_put32(bad + other_data + FX68_V(FX68_SUB3) + 4, FX68_A5_OFF + 0x10);
	c->load_error[0] = 0;
	b = NULL;
	CHECK("two vectors of one section with different A5 fail the load and register nothing", other_data != 0 && cfm_get_mem_fragment(&c->fragments,
		bad, (uint32_t)bad_len, "BadLib", CFM_LOAD_REFERENCE, &b, &main_at) == CFM_FRAG_NO_MEMORY && b == NULL && c->fragments.count == table_connections
		&& strstr(c->load_error, "hold A5") != NULL && registry_empty());

	corrupt_vectors = 1;
	b = NULL;
	CHECK("a fragment whose init and term overwrite their vectors", cfm_get_mem_fragment(&c->fragments, app, (uint32_t)app_len, "AppLib",
		CFM_LOAD_REFERENCE, &b, &main_at) == CFM_FRAG_OK);
	CHECK("is still unregistered at the last close: the worlds are those of the load, not of what memory holds now",
		cfm_close_connection(&c->fragments, b) == CFM_FRAG_OK && registry_empty());
	init_result = 1;
	CHECK("and when its init overwrites them and fails", cfm_get_mem_fragment(&c->fragments, app, (uint32_t)app_len, "AppLib",
		CFM_LOAD_REFERENCE, &b, &main_at) == 1 && registry_empty());
	init_result = 0;
	corrupt_vectors = 0;

	for (dummies = 0; dummies < CLASSIC_MM_MAX_WORLDS; dummies++)
		classic_mm_register_world(DUMMY_AT + dummies * 0x1000u, 0x100, 0);
	c->load_error[0] = 0;
	CHECK("a full registry fails the load with fragNoMem and a message, and leaves no connection", cfm_get_mem_fragment(&c->fragments, lib,
		(uint32_t)lib_len, "WorldLib", CFM_LOAD_REFERENCE, &b, &main_at) == CFM_FRAG_NO_MEMORY && c->fragments.count == table_connections
		&& strstr(c->load_error, "cannot be registered") != NULL);
	for (dummies = 0; dummies < CLASSIC_MM_MAX_WORLDS; dummies++)
		classic_mm_unregister_world(DUMMY_AT + dummies * 0x1000u);
	CHECK("and nothing of its own stays registered", registry_empty());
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

/* GetDiskFragment over a fake fork: 0x40 bytes of junk, then a library image that runs to the end of the fork */
#define DSPEC_AT 0x11B00u
#define DNAME_AT 0x11C00u
#define DCID_AT 0x11D00u
#define DMAIN_AT 0x11D04u
#define DERR_AT 0x11E00u
#define FORK_JUNK 0x40u

static struct { uint8_t data[FX68_MAX + FORK_JUNK]; uint32_t size; int calls; int16_t error; uint32_t offset, length; uint8_t spec[70]; } fork_fake;

/* what classic_fork_read answers: the range checks of GUESS C153 on the fake bytes, the buffer malloc'd */
static int16_t fake_read_fork(const void *spec, uint32_t offset, uint32_t length, uint8_t **buf, uint32_t *got)
{
	uint64_t end = length == 0 ? fork_fake.size : (uint64_t)offset + length;

	fork_fake.calls++;
	fork_fake.offset = offset;
	fork_fake.length = length;
	memcpy(fork_fake.spec, spec, 70);
	*buf = NULL;
	*got = 0;
	if (fork_fake.error != 0)
		return fork_fake.error;
	if (offset > fork_fake.size || end > fork_fake.size)
		return -39;
	if ((*buf = malloc((size_t)(end - offset))) == NULL)
		return CFM_FRAG_NO_MEMORY;
	memcpy(*buf, fork_fake.data + offset, (size_t)(end - offset));
	*got = (uint32_t)(end - offset);
	return 0;
}

static int get_disk(struct classic_cfm *c, uint32_t spec, uint32_t offset, uint32_t length, uint32_t name, uint32_t flags, uint32_t cidp, uint32_t mainp,
	uint32_t errp)
{
	const uint32_t a[8] = { spec, offset, length, name, flags, cidp, mainp, errp };
	uint32_t pop;
	char why[128];
	int r = serve(c, 2, a, 8, &pop, why);

	CHECK("GetDiskFragment is served and pops the selector and eight parameters", r != 0x10000 && pop == 2 + 8 * 4);
	return r;
}

static void disk_marks(void)
{
	classic_put32(mem + DCID_AT, UNTOUCHED);
	classic_put32(mem + DMAIN_AT, UNTOUCHED);
	mem[DERR_AT] = 0xEE;
}

static int disk_zeroed(void)
{
	return classic_get32(mem + DCID_AT) == 0 && classic_get32(mem + DMAIN_AT) == 0 && mem[DERR_AT] == 0;
}

static void check_get_disk(struct classic_cfm *c)
{
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);
	uint32_t id, id2, calls;
	unsigned i;

	memset(fork_fake.data, 0xA5, FORK_JUNK);
	memcpy(fork_fake.data + FORK_JUNK, file, len);
	fork_fake.size = (uint32_t)(FORK_JUNK + len);
	for (i = 0; i < 70; i++)
		mem[DSPEC_AT + i] = (uint8_t)(i * 3 + 1);
	put_pstring(DNAME_AT, "DiskLib");
	disk_marks();
	CHECK("GetDiskFragment with an exact length loads: an ID, no main, errName empty", get_disk(c, DSPEC_AT, FORK_JUNK, (uint32_t)len, DNAME_AT,
		CFM_LOAD_REFERENCE, DCID_AT, DMAIN_AT, DERR_AT) == 0 && classic_get32(mem + DCID_AT) != 0 && classic_get32(mem + DCID_AT) != UNTOUCHED
		&& classic_get32(mem + DMAIN_AT) == 0 && mem[DERR_AT] == 0);
	CHECK("the hook got the offset, the length and the 70 bytes of the specification", fork_fake.calls == 1 && fork_fake.offset == FORK_JUNK
		&& fork_fake.length == len && memcmp(fork_fake.spec, mem + DSPEC_AT, 70) == 0);
	id = classic_get32(mem + DCID_AT);
	put_pstring(SYM_AT, "sub3");
	CHECK("and FindSymbol through the ID finds a vector", find_symbol(c, id, SYM_AT, ADDR_AT, CLASS_AT) == 0 && mem[CLASS_AT] == 2);
	put_pstring(DNAME_AT, "DiskLib2");
	disk_marks();
	CHECK("length 0 reads to the end of the fork and loads", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, DMAIN_AT, DERR_AT) == 0
		&& (id2 = classic_get32(mem + DCID_AT)) != 0 && id2 != id && fork_fake.length == 0 && classic_cfm_connection(c, id2) != NULL
		&& classic_cfm_connection(c, id2)->fragment != NULL);
	for (i = 0; i < 2; i++) {
		classic_put32(mem + DCID_AT, i == 0 ? id : id2);
		CHECK("closing them", close_conn(c, DCID_AT) == 0);
	}

	disk_marks();
	CHECK("an offset past the end is eofErr with the three outputs zeroed", get_disk(c, DSPEC_AT, fork_fake.size + 1, 0, DNAME_AT, CFM_LOAD_REFERENCE,
		DCID_AT, DMAIN_AT, DERR_AT) == -39 && disk_zeroed());
	disk_marks();
	calls = (uint32_t)fork_fake.calls;
	CHECK("a NIL specification is paramErr, the hook is not called and the outputs are zeroed", get_disk(c, 0, 0, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT,
		DMAIN_AT, DERR_AT) == CFM_FRAG_PARAM && (uint32_t)fork_fake.calls == calls && disk_zeroed());
	disk_marks();
	fork_fake.error = -43;
	CHECK("a hook error passes through with the outputs zeroed and errName empty", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT,
		DMAIN_AT, DERR_AT) == -43 && disk_zeroed());
	fork_fake.error = 0;

	put_pstring(DNAME_AT, "Bad");
	mem[DNAME_AT + 2] = 0;
	calls = (uint32_t)fork_fake.calls;
	CHECK("a NUL inside fragName is paramErr and the hook is not called", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, 0, 0)
		== CFM_FRAG_PARAM && (uint32_t)fork_fake.calls == calls);

	env.addr_mask = 0x00FFFFFFu;
	CHECK("address -1 of a 24-bit program is paramErr for the specification, fragName and each output, and the hook is not called",
		get_disk(c, 0xFFFFFFFFu, 0, 0, 0, CFM_LOAD_REFERENCE, 0, 0, 0) == CFM_FRAG_PARAM
		&& get_disk(c, DSPEC_AT, 0, 0, 0xFFFFFFFFu, CFM_LOAD_REFERENCE, 0, 0, 0) == CFM_FRAG_PARAM
		&& get_disk(c, DSPEC_AT, 0, 0, 0, CFM_LOAD_REFERENCE, 0xFFFFFFFFu, 0, 0) == CFM_FRAG_PARAM
		&& get_disk(c, DSPEC_AT, 0, 0, 0, CFM_LOAD_REFERENCE, 0, 0xFFFFFFFFu, 0) == CFM_FRAG_PARAM
		&& get_disk(c, DSPEC_AT, 0, 0, 0, CFM_LOAD_REFERENCE, 0, 0, 0xFFFFFFFFu) == CFM_FRAG_PARAM && (uint32_t)fork_fake.calls == calls);
	env.addr_mask = 0;
}

/* GetDiskFragment: the load flags, the names, the use counts, the close and what the read buffer leaves behind (GUESS C155 to C157) */
/* The PowerPC side (C157, C160): the same container with the architecture 'pwpc' (its code is never run here: the fake host's call only notes the
   init routine), first in a program that runs with 24-bit addressing, then in one with 32-bit addressing, which loads it into a second table on the
   PowerPC host. The fork holds the container at FORK_JUNK. */
static struct { unsigned n; uint32_t backing, length; } lowmem_calls;

static int fake_register_lowmem(void *ctx, uint32_t backing, uint32_t length)
{
	(void)ctx;
	lowmem_calls.n++;
	lowmem_calls.backing = backing;
	lowmem_calls.length = length;
	return 1;
}

static void check_powerpc(struct classic_cfm *c)
{
	struct cfm_host ppc_host = fake_host();
	struct cfm_connection *conn;
	const size_t m68k_count = c->fragments.count;
	uint32_t id = 0, vector = 0, address = 0;

	ppc_host.runs_m68k = 0;
	ppc_host.register_lowmem = fake_register_lowmem;
	classic_cfm_set_lowmem(c, 0x00123000u);
	classic_cfm_set_powerpc(c, &ppc_host, 1);
	disk_marks();
	CHECK("with 24-bit addressing a 'pwpc' container is cfragArchitectureErr, outputs zeroed, errName the fragment's name", get_disk(c, DSPEC_AT, FORK_JUNK,
		0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, DMAIN_AT, DERR_AT) == CFM_FRAG_ARCHITECTURE && classic_get32(mem + DCID_AT) == 0
		&& classic_get32(mem + DMAIN_AT) == 0 && mem[DERR_AT] == mem[DNAME_AT]);
	CHECK("the refusal is counted and has a reason, and no PowerPC table was made", c->ppc_refusals == 1 && strstr(c->load_error, "24-bit") != NULL
		&& !c->ppc_ready);
	CHECK("nor was the PowerPC side given a low-memory window (GUESS C162)", lowmem_calls.n == 0);
	put_pstring(NAME_AT + 0x40, "InterfaceLib");
	CHECK("GetSharedLibrary('pwpc') finds nothing there either", get_shared(c, NAME_AT + 0x40, PWPC, CFM_LOAD_REFERENCE, CID_AT, 0, 0)
		== CFM_FRAG_NO_LIBRARY);

	classic_cfm_set_powerpc(c, &ppc_host, 0);
	calls.n = 0;
	disk_marks();
	CHECK("with 32-bit addressing it is loaded: noErr and an ID", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, DMAIN_AT,
		DERR_AT) == 0 && (id = classic_get32(mem + DCID_AT)) != 0 && id != UNTOUCHED);
	conn = classic_cfm_connection(c, id);
	CHECK("into the PowerPC table, not the 68k one", c->ppc_ready && c->ppc.count == 1 && c->fragments.count == m68k_count && conn != NULL
		&& conn == c->ppc.connections[0] && conn->fragment != NULL);
	CHECK("the PowerPC side's low-memory window is the program's low-memory block, set once with the table (GUESS C162)", lowmem_calls.n == 1
		&& lowmem_calls.backing == 0x00123000u && lowmem_calls.length == CLASSIC_LOWMEM_SIZE);
	CHECK("its init routine ran through the PowerPC host's call, and mainAddr is its main vector", calls.n == 1 && calls.c[0].arg != 0
		&& classic_get32(mem + DMAIN_AT) == conn->fragment->entries.main.address);
	CHECK("the ID is above every ID of the 68k table (one counter for both)", id == c->last_id);
	put_pstring(PROBE_NAME, "sub3");
	classic_put32(mem + PROBE_ADDR, 0);
	CHECK("FindSymbol of it gives a transition vector, class kTVectorCFragSymbol", find_symbol(c, id, PROBE_NAME, PROBE_ADDR, PROBE_ADDR + 4) == 0
		&& (vector = classic_get32(mem + PROBE_ADDR)) != 0 && mem[PROBE_ADDR + 4] == CFM_SYMBOL_TVECT
		&& cfm_find_symbol(&c->ppc, conn, "sub3", &address, &mem[PROBE_ADDR + 5]) == CFM_FRAG_OK && address == vector);
	CHECK("its section is no CFM-68K world: a descriptor over it is not a CFM-68K vector", !resolves_as_vector(vector));
	CHECK("closing it ends the connection in the PowerPC table", close_conn(c, DCID_AT) == 0 && c->ppc.count == 0 && classic_cfm_connection(c, id) == NULL
		&& classic_get32(mem + DCID_AT) == 0);
	CHECK("loading it again does not set the window again", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, DMAIN_AT, DERR_AT)
		== 0 && lowmem_calls.n == 1 && close_conn(c, DCID_AT) == 0);
	classic_cfm_set_lowmem(c, 0);
	classic_cfm_set_powerpc(c, NULL, 0);
	disk_marks();
	CHECK("without a PowerPC host again, a 'pwpc' container fails as before", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE,
		DCID_AT, DMAIN_AT, DERR_AT) == CFM_FRAG_LIB_CONN);
}

static void check_get_disk_flags(struct classic_cfm *c)
{
	uint8_t file[FX68_MAX];
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY), app_len;
	uint32_t id = 0, id2, private_id;
	struct cfm_connection *conn, *first;
	int hook_calls;
	unsigned i;

	memset(fork_fake.data, 0xA5, FORK_JUNK);
	memcpy(fork_fake.data + FORK_JUNK, file, len);
	fork_fake.size = (uint32_t)(FORK_JUNK + len);
	put_pstring(DNAME_AT, "FlagLib");
	CHECK("REFERENCE loads the fork", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, 0, 0) == 0
		&& (id = classic_get32(mem + DCID_AT)) != 0);
	first = conn = classic_cfm_connection(c, id);
	hook_calls = fork_fake.calls;
	CHECK("REFERENCE of the same name again: the same ID, a second use, and the fork is read again (C155)", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT,
		CFM_LOAD_REFERENCE, DCID_AT, 0, 0) == 0 && classic_get32(mem + DCID_AT) == id && conn->uses == 2 && fork_fake.calls == hook_calls + 1);
	hook_calls = fork_fake.calls;
	classic_put32(mem + DCID_AT, UNTOUCHED);
	CHECK("FIND of a connected name: the same ID, no use taken and the hook is not called", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_FIND,
		DCID_AT, 0, 0) == 0 && classic_get32(mem + DCID_AT) == id && conn->uses == 2 && fork_fake.calls == hook_calls);
	fork_fake.error = -43;
	disk_marks();
	CHECK("a flag that is not 1, 2 or 5 is paramErr before the file is read, whatever the reader would say", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, 3,
		DCID_AT, DMAIN_AT, DERR_AT) == CFM_FRAG_PARAM && fork_fake.calls == hook_calls && disk_zeroed());
	fork_fake.error = 0;
	put_pstring(DNAME_AT + 0x40, "NoSuchDisk");
	disk_marks();
	CHECK("FIND of an unknown name is fragLibNotFound, the hook is not called, errName holds the name", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT + 0x40,
		CFM_LOAD_FIND, DCID_AT, DMAIN_AT, DERR_AT) == CFM_FRAG_NO_LIBRARY && fork_fake.calls == hook_calls && classic_get32(mem + DCID_AT) == 0
		&& mem[DERR_AT] == 10 && memcmp(mem + DERR_AT + 1, "NoSuchDisk", 10) == 0);
	CHECK("PRIVATE makes another connection with another ID", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, 5, DCID_AT, 0, 0) == 0
		&& (private_id = classic_get32(mem + DCID_AT)) != id && classic_cfm_connection(c, private_id) != first);
	CHECK("and a later FIND of the name finds the first one, not it", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_FIND, DCID_AT, 0, 0) == 0
		&& classic_get32(mem + DCID_AT) == id);
	for (i = 0; i < 2; i++) {
		classic_put32(mem + DCID_AT, id);
		CHECK("closing every use of the first", close_conn(c, DCID_AT) == 0);
	}
	CHECK("frees its ID, and a second close of it is fragConnectionIDNotFound", classic_cfm_connection(c, id) == NULL
		&& (classic_put32(mem + DCID_AT, id), close_conn(c, DCID_AT)) == CFM_FRAG_CONNECTION);
	CHECK("with the first closed, a FIND of the name does not find the private copy (fragLibNotFound)", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT,
		CFM_LOAD_FIND, DCID_AT, 0, 0) == CFM_FRAG_NO_LIBRARY);
	classic_put32(mem + DCID_AT, private_id);
	CHECK("the private copy closes", close_conn(c, DCID_AT) == 0 && classic_cfm_connection(c, private_id) == NULL);

	app_len = fx68_build(file, sizeof file, FX68_APP);
	memcpy(fork_fake.data + FORK_JUNK, file, app_len);
	fork_fake.size = (uint32_t)(FORK_JUNK + app_len);
	put_pstring(DNAME_AT, "FlagApp");
	disk_marks();
	calls.n = 0;
	CHECK("a fragment with an init routine has it run on load", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, DMAIN_AT, 0) == 0
		&& calls.n == 1 && calls.c[0].arg != 0);
	CHECK("and mainAddr is set", classic_get32(mem + DMAIN_AT) != 0);
	CHECK("closing it", close_conn(c, DCID_AT) == 0);
	disk_marks();
	CHECK("a fragment with a main gives its vector in mainAddr", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, DMAIN_AT, 0) == 0
		&& classic_get32(mem + DMAIN_AT) != 0 && classic_get32(mem + DMAIN_AT) == classic_cfm_connection(c, classic_get32(mem + DCID_AT))->fragment->entries.main.address);
	CHECK("closing it", close_conn(c, DCID_AT) == 0);

	memset(fork_fake.data + FORK_JUNK, 0x55, 64);
	fork_fake.size = FORK_JUNK + 64;
	put_pstring(DNAME_AT, "BadDisk");
	disk_marks();
	CHECK("a container with bad bytes is fragFragmentFormatErr, errName is fragName and the outputs are zeroed", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT,
		CFM_LOAD_REFERENCE, DCID_AT, DMAIN_AT, DERR_AT) == CFM_FRAG_FORMAT && classic_get32(mem + DCID_AT) == 0 && classic_get32(mem + DMAIN_AT) == 0
		&& mem[DERR_AT] == 7 && memcmp(mem + DERR_AT + 1, "BadDisk", 7) == 0);
	memcpy(fork_fake.data + FORK_JUNK, file, app_len);
	memcpy(fork_fake.data + FORK_JUNK + 8, "pwpc", 4);
	fork_fake.size = (uint32_t)(FORK_JUNK + app_len);
	disk_marks();
	CHECK("a 'pwpc' container in a 68k host fails as the core says, fragLibConnErr (C157)", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE,
		DCID_AT, DMAIN_AT, DERR_AT) == CFM_FRAG_LIB_CONN && classic_get32(mem + DCID_AT) == 0);
	check_powerpc(c);
	memcpy(fork_fake.data + FORK_JUNK, file, app_len);

	{
		const uint32_t saved = c->last_id;
		const size_t table = c->fragments.count;

		c->last_id = UINT32_MAX;
		put_pstring(DNAME_AT, "NoIdLeft");
		CHECK("with no ID left GetDiskFragment is fragNoMem and the fragment it loaded is closed again", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT,
			CFM_LOAD_REFERENCE, DCID_AT, 0, 0) == CFM_FRAG_NO_MEMORY && c->fragments.count == table);
		c->last_id = saved;
	}

	put_pstring(DNAME_AT, "NilId");
	CHECK("a NIL connID REFERENCE survives until another REFERENCE gets an ID (known issue, as GetMemFragment)", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT,
		CFM_LOAD_REFERENCE, 0, 0, 0) == 0 && get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, 0, 0) == 0
		&& (conn = classic_cfm_connection(c, id = classic_get32(mem + DCID_AT))) != NULL && conn->uses == 2 && close_conn(c, DCID_AT) == 0
		&& conn->uses == 1);

	classic_put32(mem + DCID_AT, id);
	CHECK("the one use left is closed through the same ID", close_conn(c, DCID_AT) == 0 && classic_cfm_connection(c, id) == NULL);
#ifdef __GLIBC__
	{
		/* the fake host maps (callocs) the container and an init block of its own on every load that gets past the name, and keeps them: what it
		   mapped is taken out of the growth, so that what is left is ours */
		const size_t full = 64 * (size_t)(fork_fake.size - FORK_JUNK) / 2;
		size_t before, mapped, growth;
		unsigned k, first_region;

		memcpy(fork_fake.data + FORK_JUNK, file, app_len);
		fork_fake.size = (uint32_t)(FORK_JUNK + app_len);
		put_pstring(DNAME_AT, "LeakCheck");
		CHECK("the leak check's first load", get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, 0, 0) == 0);
		id = classic_get32(mem + DCID_AT);
		before = mallinfo2().uordblks;
		first_region = region_count;
		for (k = 0; k < 64; k++)
			get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, DCID_AT, 0, 0);
		growth = mallinfo2().uordblks - before;
		CHECK("64 loads of one name leave no read buffer behind (less than half of what 64 buffers would be)", region_count == first_region && growth < full);
		for (k = 0; k < 65; k++) {
			classic_put32(mem + DCID_AT, id);
			close_conn(c, DCID_AT);
		}
		CHECK("and every use closes", classic_cfm_connection(c, id) == NULL);

		memset(fork_fake.data + FORK_JUNK, 0x55, app_len);
		fork_fake.size = (uint32_t)(FORK_JUNK + app_len);
		put_pstring(DNAME_AT, "LeakBad");
		get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, 0, 0, 0);
		before = mallinfo2().uordblks;
		first_region = region_count;
		for (k = 0; k < 64; k++)
			get_disk(c, DSPEC_AT, FORK_JUNK, 0, DNAME_AT, CFM_LOAD_REFERENCE, 0, 0, 0);
		for (mapped = 0, k = first_region; k < region_count; k++)
			mapped += regions[k].length;
		growth = mallinfo2().uordblks - before;
		CHECK("and 64 failed loads of a bad container leave none either", growth >= mapped && growth - mapped < full);
	}
#endif
}

int main(void)
{
	struct cfm_host host = fake_host();
	struct classic_cfm c;
	uint32_t pop = 0, id, id_find, id_private, a[8] = { 0 };
	char why[128];

	env.base = mem;
	check_drift();
	if (!classic_cfm_init(&c, &host, guest_read, NULL)) {
		printf("classic_cfm_init failed\n");
		return 2;
	}
	put_pstring(NAME_AT, "InterfaceLib");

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

	put_pstring(NAME_AT + 0x40, "StdCLib");
	classic_put32(mem + CID_AT, UNTOUCHED);
	memset(mem + ERR_AT, 0xEE, 8);
	{
		CHECK("a library of the table with no name in the import table is fragLibNotFound, errName holds its name, the ID is not written (GUESS C94)",
			get_shared(&c, NAME_AT + 0x40, M68K, CFM_LOAD_REFERENCE, CID_AT, MAIN_AT, ERR_AT) == CFM_FRAG_NO_LIBRARY && mem[ERR_AT] == 7
			&& memcmp(mem + ERR_AT + 1, "StdCLib", 7) == 0 && cid() == UNTOUCHED);
		CHECK("and so does kFindCFrag of it afterwards", get_shared(&c, NAME_AT + 0x40, M68K, CFM_LOAD_FIND, CID_AT, 0, 0) == CFM_FRAG_NO_LIBRARY
			&& cid() == UNTOUCHED);
	}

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
	check_symbol_lists(&c, id);
	check_wild_pointers(&c, id);

	a[0] = a[1] = 0;
	CHECK("selector 0 ends the run with a sentence", serve(&c, 0, a, 0, &pop, why) == 0x10000 && strstr(why, "selector 0") != NULL
		&& classic_get16(mem + SP + 6) == RESULT_MARK);
	CHECK("selector 8 the same", serve(&c, 8, a, 0, &pop, why) == 0x10000 && strstr(why, "selector 8") != NULL);
	CHECK("GetDiskFragment with no read hook is named and not served", serve(&c, 2, a, 8, &pop, why) == 0x10000 && strstr(why, "GetDiskFragment") != NULL
		&& classic_get16(mem + SP + 6 + 4 * 8) == RESULT_MARK);

	the_cfm = &c;
	check_get_mem(&c);
	c.read_fork = fake_read_fork;
	check_get_disk(&c);
	check_get_disk_flags(&c);
	c.read_fork = NULL;
	check_guard(&c);
	check_worlds(&c);
	check_hooks_direct(&c);

	/* a connection still open at the end of a run leaves no world behind for the next run of the process */
	{
		uint8_t file[FX68_MAX];
		size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);
		struct cfm_connection *open_one = NULL;
		uint32_t main_at;

		CHECK("a library is left open", cfm_get_mem_fragment(&c.fragments, file, (uint32_t)len, "LeftOpen", CFM_LOAD_REFERENCE, &open_one, &main_at)
			== CFM_FRAG_OK && !registry_empty());
		classic_cfm_destroy(&c);
		CHECK("destroying the table unregisters its worlds", registry_empty());
	}
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
