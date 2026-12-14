/* SPDX-License-Identifier: GPL-3.0-only */
/* The Navigation Services 1.0 imports of a CFM-68K program (plan m68k-a4, task N7): the table holds exactly the eleven routines served, each under
   NavigationLib with the C frame its declaration gives (the callee pops the longs, the result is in D0), and none of the eight routines that are
   printed but not served, nor NavCreatePreview, under any library. The declarations are written here from Programming With Navigation Services 1.1 (the
   prototypes print no `pascal`, GUESS N8) and not taken from tools/classic-gen/navigation-10.yaml, so that a slip in the YAML fails here. 'navg' is not a
   Gestalt selector of either process kind (plan section 3.6), and the selectors that are there are unchanged. */
#include "classic_test.h"

#include "classic_be.h"
#include "classic_cfm68k_load.h"
#include "classic_gestalt.h"
#include "classic_mm.h"
#include "cfm_resolve.h"

/* The generated wrappers find Darling's functions by name; none runs here */
void (*classic_glue_import(const char *name))(void)
{
	(void)name;
	return NULL;
}

enum { MAX_PARAMS = 8 };

struct decl {
	const char *name;
	const char *result;
	const char *params[MAX_PARAMS];     /* NULL after the last */
};

#define FOURCC(s) CLASSIC_FOURCC((s)[0], (s)[1], (s)[2], (s)[3])
#define UNDEF_SELECTOR (-5551)

/* The result and the parameters of a C frame: a Boolean result is a byte, an OSErr a word, a UInt32 a long. Every parameter is a pointer, a UPP,
   an OSType, a handle or an enum (NavTranslationOptions): one long in the frame. */
static const struct decl DECLS[] = {
	{ "NavLibraryVersion", "UInt32", { NULL } },
	{ "NavLoad", "OSErr", { NULL } },
	{ "NavUnload", "OSErr", { NULL } },
	{ "NavServicesCanRun", "Boolean", { NULL } },
	{ "NavGetDefaultDialogOptions", "OSErr", { "NavDialogOptions *" } },
	{ "NavDisposeReply", "OSErr", { "NavReplyRecord *" } },
	{ "NavPutFile", "OSErr", { "AEDesc *", "NavReplyRecord *", "NavDialogOptions *", "NavEventUPP", "OSType", "OSType", "void *" } },
	{ "NavGetFile", "OSErr", { "AEDesc *", "NavReplyRecord *", "NavDialogOptions *", "NavEventUPP", "NavPreviewUPP", "NavObjectFilterUPP", "NavTypeListHandle", "void *" } },
	{ "NavChooseFile", "OSErr", { "AEDesc *", "NavReplyRecord *", "NavDialogOptions *", "NavEventUPP", "NavPreviewUPP", "NavObjectFilterUPP", "NavTypeListHandle", "void *" } },
	{ "NavChooseFolder", "OSErr", { "AEDesc *", "NavReplyRecord *", "NavDialogOptions *", "NavEventUPP", "NavObjectFilterUPP", "void *" } },
	{ "NavCompleteSave", "OSErr", { "NavReplyRecord *", "NavTranslationOptions" } },
};
#define N_DECLS (sizeof DECLS / sizeof DECLS[0])

/* Printed in the book's list of routines but not served by A4 (plan section 3.1), and NavCreatePreview (on no page read): absent under every library */
static const char *const UNSERVED[] = {
	"NavChooseVolume", "NavChooseObject", "NavNewFolder", "NavTranslateFile", "NavAskSaveChanges", "NavCustomAskSaveChanges", "NavAskDiscardChanges",
	"NavCustomControl", "NavCreatePreview",
};
#define N_UNSERVED (sizeof UNSERVED / sizeof UNSERVED[0])

static const char *const LIBRARIES[] = { "NavigationLib", "InterfaceLib", "AppearanceLib" };

/* The C procInfo (Inside Macintosh: PowerPC System Software, Mixed Mode Manager): the convention 1 in the low 4 bits, the result size's code (1 byte 1,
   2 word 2, 4 long 3) from bit 4, then 3 (a long) in 2 bits for each parameter from bit 6; the bytes the callee pops, and the parameter count */
static void expect(const struct decl *d, uint32_t *proc_info, unsigned *pop, unsigned *count, unsigned *result_size)
{
	unsigned i;

	*proc_info = 1, *pop = 0, *count = 0;
	*result_size = !strcmp(d->result, "Boolean") ? 1 : !strcmp(d->result, "OSErr") ? 2 : 4;
	*proc_info |= (*result_size == 4 ? 3u : *result_size) << 4;
	for (i = 0; i < MAX_PARAMS && d->params[i]; i++) {
		*proc_info |= 3u << (6 + 2 * i);
		*pop += 4;
		(*count)++;
	}
}

static int read_zero(void *ctx, uint32_t addr, unsigned size, uint32_t *value)
{
	(void)ctx; (void)addr; (void)size;
	*value = 0;
	return 1;
}

/* One import resolved the way cfm_prepare does it, through the resolver over the adapter (as check_cfm68k_load.c does). Returns 1 when it resolved,
   with the import table's index of the stub it got in *which; else 0 and what the resolver recorded in *miss. */
static int resolve(struct classic_cfm68k_adapter *a, const struct classic_image *img, const char *library, const char *symbol, int weak, int *which,
	struct cfm_miss *miss)
{
	struct cfm_resolve r;
	struct pef_resolver res;
	struct pef_import_library lib = { .name = library };
	struct pef_import_symbol sym = { .name = symbol, .symbol_class = PEF_SYMBOL_TVECT, .weak = (uint8_t)weak };
	uint32_t vector;

	memset(&r, 0, sizeof r);
	r.host = &a->host;
	r.arch = PEF_ARCH_M68K;
	cfm_resolver(&r, &res);
	*miss = (struct cfm_miss){ 0 };
	if (!res.find_library(res.ctx, &lib) || !res.find_symbol(res.ctx, &lib, &sym, &vector)) {
		*miss = r.miss;
		return 0;
	}
	*which = (int)((classic_get32(a->tvect_host - 8) - classic_stub_address(img, 0)) / 2) - (int)img->import_first;
	return 1;
}

static int16_t gestalt(const char *sel, int32_t *v)
{
	*v = 0x5A5A5A5A;
	return ClassicGestalt((int32_t)FOURCC(sel), v);
}

static int undefined(const char *sel)
{
	int32_t v;

	return gestalt(sel, &v) == UNDEF_SELECTOR && v == 0;
}

static int is(const char *sel, int32_t want)
{
	int32_t v;

	return gestalt(sel, &v) == 0 && v == want;
}

int main(void)
{
	static struct fake_host fh;
	static struct classic_image img;
	static struct classic_cfm68k_adapter a;
	struct classic_host h = { &fh, fake_map, fake_warn };
	struct cfm_miss miss;
	char what[200];
	unsigned i, j, l, table_names = 0;
	int which;

	fh.next = 0x00400000u;
	img.address_limit = 1ull << 32;
	img.native_base = 0x00001000u;
	classic_cfm68k_host_init(&a, &img, &h);

	CHECK("there are 11 declarations, each name once", N_DECLS == 11 && CLASSIC_MM_NAVIGATION_COUNT == 11);
	for (i = 0; i < N_DECLS; i++)
		for (j = 0; j < i; j++)
			CHECK("no routine is declared twice", strcmp(DECLS[i].name, DECLS[j].name) != 0);

	for (i = 0; i < N_DECLS; i++) {
		const struct decl *d = &DECLS[i];
		struct classic_mm_import_call c;
		uint32_t proc_info;
		unsigned pop, count, result_size;
		int found = resolve(&a, &img, "NavigationLib", d->name, 0, &which, &miss);

		expect(d, &proc_info, &pop, &count, &result_size);
		snprintf(what, sizeof what, "%s resolves under NavigationLib to its own import", d->name);
		CHECK(what, found && which == classic_mm_import_find("NavigationLib", d->name) && which >= CLASSIC_MM_NAVIGATION_FIRST
			&& which < CLASSIC_MM_IMPORT_COUNT);
		snprintf(what, sizeof what, "%s takes the C frame its declaration gives (procInfo, longs, bytes the callee pops, result in D0)", d->name);
		CHECK(what, found && classic_mm_import_args(read_zero, NULL, (enum classic_mm_import)which, 0x1000, &c) == CLASSIC_MM_OK
			&& c.proc_info == proc_info && !c.a.pascal && c.a.count == count && c.a.pop == pop && c.a.result_size == result_size && c.a.result_at == 0);
		snprintf(what, sizeof what, "%s under InterfaceLib or AppearanceLib is refused, naming it", d->name);
		CHECK(what, !resolve(&a, &img, "InterfaceLib", d->name, 0, &which, &miss) && miss.reason == CFM_MISS_MARSHAL
			&& strcmp(miss.library, "InterfaceLib") == 0 && strcmp(miss.symbol, d->name) == 0
			&& !resolve(&a, &img, "AppearanceLib", d->name, 0, &which, &miss) && miss.reason == CFM_MISS_MARSHAL);
	}

	/* the table's NavigationLib names are the 11 and no others */
	for (which = 0; which < CLASSIC_MM_IMPORT_COUNT; which++) {
		const char *name = classic_mm_import_name((enum classic_mm_import)which);
		size_t k;
		int declared = 0;

		for (k = 0; k < N_DECLS; k++)
			declared |= strcmp(DECLS[k].name, name) == 0;
		if (classic_mm_import_find("NavigationLib", name) == which)
			table_names++;
		snprintf(what, sizeof what, "the table's import '%s' is %s", name, which >= CLASSIC_MM_NAVIGATION_FIRST ? "one of the 11" : "not a Navigation routine");
		CHECK(what, (which >= CLASSIC_MM_NAVIGATION_FIRST) == declared && classic_mm_import_find("NavigationLib", name) == (declared ? which : -1));
	}
	CHECK("the table holds 11 NavigationLib names", table_names == 11);
	CHECK("NavServicesAvailable is inline in the header: it is not a name of the table", classic_mm_import_find_symbol("NavServicesAvailable") < 0
		&& classic_mm_import_find("NavigationLib", "NavServicesAvailable") < 0);

	for (i = 0; i < N_UNSERVED; i++) {
		CHECK("an unserved name is not among the table's names", classic_mm_import_find_symbol(UNSERVED[i]) < 0);
		for (l = 0; l < sizeof LIBRARIES / sizeof LIBRARIES[0]; l++) {
			snprintf(what, sizeof what, "%s under %s: a strong import is refused as a missing symbol", UNSERVED[i], LIBRARIES[l]);
			CHECK(what, !resolve(&a, &img, LIBRARIES[l], UNSERVED[i], 0, &which, &miss) && miss.reason == CFM_MISS_SYMBOL
				&& strcmp(miss.symbol, UNSERVED[i]) == 0);
			snprintf(what, sizeof what, "%s under %s: a weak import stays unresolved without a miss", UNSERVED[i], LIBRARIES[l]);
			CHECK(what, !resolve(&a, &img, LIBRARIES[l], UNSERVED[i], 1, &which, &miss) && miss.reason == CFM_MISS_NONE);
		}
	}

	CHECK("CFM-68K: init", classic_gestalt_init(CLASSIC_KIND_CFM68K, CLASSIC_MODEL_68030) == CLASSIC_OK);
	CHECK("CFM-68K: 'navg' is gestaltUndefSelectorErr with response 0", undefined("navg"));
	CHECK("CFM-68K: 'sysv' 0x0810, 'appr' 1 and 'apvr' 0x0101 are as they were", is("sysv", 0x0810) && is("appr", 1) && is("apvr", 0x0101));
	CHECK("classic 68k: init", classic_gestalt_init(CLASSIC_KIND_CODE, CLASSIC_MODEL_68030) == CLASSIC_OK);
	CHECK("classic 68k: 'navg' is gestaltUndefSelectorErr with response 0", undefined("navg"));
	CHECK("classic 68k: 'sysv' 0x0761 is as it was, and Appearance stays absent", is("sysv", 0x0761) && undefined("appr") && undefined("apvr"));

	if (failures)
		printf("%d of %d checks FAILED\n", failures, checks);
	else
		printf("PASS: %d checks, 0 failures\n", checks);
	return failures != 0;
}
