/* SPDX-License-Identifier: GPL-3.0-only */
/* The Code Fragment Manager's API for 68k code (Classic/classic_cfm.c): the Pascal frame of _CodeFragmentDispatch, the
   ConnectionIDs and GetSharedLibrary, on flat fake guest memory and a fake cfm_host. No engine. */
#include "classic_test.h"

#include "classic_cfm.h"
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

static struct cfm_host fake_host(void)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.runs_m68k = 1;
	h.open_library = fake_open;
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

	a[0] = a[1] = 0;
	CHECK("selector 0 ends the run with a sentence", serve(&c, 0, a, 0, &pop, why) == 0x10000 && strstr(why, "selector 0") != NULL
		&& classic_get16(mem + SP + 6) == RESULT_MARK);
	CHECK("selector 8 the same", serve(&c, 8, a, 0, &pop, why) == 0x10000 && strstr(why, "selector 8") != NULL);
	CHECK("GetDiskFragment is named and not served", serve(&c, 2, a, 8, &pop, why) == 0x10000 && strstr(why, "GetDiskFragment") != NULL
		&& classic_get16(mem + SP + 6 + 4 * 8) == RESULT_MARK);
	CHECK("a selector not yet served is named too", serve(&c, 5, a, 4, &pop, why) == 0x10000 && strstr(why, "FindSymbol") != NULL);

	classic_cfm_destroy(&c);
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
