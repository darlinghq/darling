/* SPDX-License-Identifier: GPL-3.0-only */
/* The Appearance Manager 1.0.1 imports of a CFM-68K program (plan m68k-a1b section 3.1): the table holds exactly the 30 routines the book
   prints for 1.0.1, each under AppearanceLib with the procInfo its declaration gives, and none of the ten that came with 1.1.
   The declarations are written here from Inside Macintosh: Appearance Manager and not taken from tools/classic-gen/appearance-101.yaml, so
   that a slip in the YAML (a name, a type, a library) fails here. The resolver is the one cfm_prepare uses, over the adapter. */
#include "classic_test.h"

#include "classic_cfm68k_load.h"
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
	const char *result;                 /* NULL for no result */
	const char *params[MAX_PARAMS];     /* NULL after the last */
};

/* Parameter types are those of the book: ThemeBrush, ThemeTextColor and the Theme*State and Theme*Type of the menus are 16-bit, a Boolean is one byte */
static const struct decl DECLS[] = {
	{ "RegisterAppearanceClient", "OSStatus", { NULL } },
	{ "UnregisterAppearanceClient", "OSStatus", { NULL } },
	{ "SetThemeWindowBackground", "OSStatus", { "WindowRef", "ThemeBrush", "Boolean" } },
	{ "SetThemeBackground", "OSStatus", { "ThemeBrush", "SInt16", "Boolean" } },
	{ "SetThemePen", "OSStatus", { "ThemeBrush", "SInt16", "Boolean" } },
	{ "SetThemeTextColor", "OSStatus", { "ThemeTextColor", "SInt16", "Boolean" } },
	{ "IsThemeInColor", "Boolean", { "SInt16", "Boolean" } },
	{ "GetThemeAccentColors", "OSStatus", { "CTabHandle *" } },
	{ "DrawThemeEditTextFrame", "OSStatus", { "const Rect *", "ThemeDrawState" } },
	{ "DrawThemeListBoxFrame", "OSStatus", { "const Rect *", "ThemeDrawState" } },
	{ "DrawThemeFocusRect", "OSStatus", { "const Rect *", "Boolean" } },
	{ "DrawThemeFocusRegion", "OSStatus", { "RgnHandle", "Boolean" } },
	{ "DrawThemePrimaryGroup", "OSStatus", { "const Rect *", "ThemeDrawState" } },
	{ "DrawThemeSecondaryGroup", "OSStatus", { "const Rect *", "ThemeDrawState" } },
	{ "DrawThemeSeparator", "OSStatus", { "const Rect *", "ThemeDrawState" } },
	{ "DrawThemeWindowHeader", "OSStatus", { "const Rect *", "ThemeDrawState" } },
	{ "DrawThemeWindowListViewHeader", "OSStatus", { "const Rect *", "ThemeDrawState" } },
	{ "DrawThemePlacard", "OSStatus", { "const Rect *", "ThemeDrawState" } },
	{ "DrawThemeModelessDialogFrame", "OSStatus", { "const Rect *", "ThemeDrawState" } },
	{ "DrawThemeGenericWell", "OSStatus", { "const Rect *", "ThemeDrawState", "Boolean" } },
	{ "GetThemeMenuBarHeight", "OSStatus", { "SInt16 *" } },
	{ "GetThemeMenuSeparatorHeight", "OSStatus", { "SInt16 *" } },
	{ "GetThemeMenuItemExtra", "OSStatus", { "ThemeMenuItemType", "SInt16 *", "SInt16 *" } },
	{ "GetThemeMenuTitleExtra", "OSStatus", { "SInt16 *", "Boolean" } },
	{ "DrawThemeMenuBarBackground", "OSStatus", { "const Rect *", "ThemeMenuBarState", "UInt32" } },
	{ "DrawThemeMenuTitle", "OSStatus", { "const Rect *", "const Rect *", "ThemeMenuState", "UInt32", "MenuTitleDrawingUPP", "UInt32" } },
	{ "DrawThemeMenuBackground", "OSStatus", { "const Rect *", "ThemeMenuType" } },
	{ "DrawThemeMenuItem", "OSStatus", { "const Rect *", "const Rect *", "SInt16", "SInt16", "ThemeMenuState", "ThemeMenuItemType", "MenuItemDrawingUPP", "UInt32" } },
	{ "DrawThemeMenuSeparator", "OSStatus", { "const Rect *" } },
	{ "GetThemeMenuBackgroundRegion", "OSStatus", { "const Rect *", "ThemeMenuType", "RgnHandle" } },
};
#define N_DECLS (sizeof DECLS / sizeof DECLS[0])

/* The names Appearance 1.1 added to the manager (Inside Macintosh: Appearance Manager 1.1 additions): not in the table, whichever library asks */
static const char *const ONLY_IN_1_1[] = {
	"IsAppearanceClient", "GetTheme", "GetThemeFont", "IsValidAppearanceFileType", "IterateThemes",
	"GetThemeBrushAsColor", "GetThemeDrawingState", "GetThemeTextColor", "NormalizeThemeDrawingState", "SetThemeDrawingState",
};
#define N_1_1 (sizeof ONLY_IN_1_1 / sizeof ONLY_IN_1_1[0])

/* The size of a parameter or result in the stack frame, by its type's spelling: 1 for a Boolean, 2 for the 16-bit types, else 4 (a pointer, a handle,
   a UPP, a 32-bit integer). A spelling that is none of these is a bug of this test. */
static unsigned type_size(const char *type)
{
	static const char *const bytes[] = { "Boolean" };
	static const char *const words[] = { "SInt16", "ThemeBrush", "ThemeTextColor", "ThemeMenuBarState", "ThemeMenuState", "ThemeMenuType", "ThemeMenuItemType" };
	static const char *const longs[] = { "OSStatus", "WindowRef", "CTabHandle *", "const Rect *", "ThemeDrawState", "RgnHandle", "SInt16 *", "UInt32",
		"MenuTitleDrawingUPP", "MenuItemDrawingUPP" };
	unsigned i;

	for (i = 0; i < sizeof bytes / sizeof bytes[0]; i++)
		if (strcmp(type, bytes[i]) == 0)
			return 1;
	for (i = 0; i < sizeof words / sizeof words[0]; i++)
		if (strcmp(type, words[i]) == 0)
			return 2;
	for (i = 0; i < sizeof longs / sizeof longs[0]; i++)
		if (strcmp(type, longs[i]) == 0)
			return 4;
	printf("FAIL: test bug, the type '%s' has no size\n", type);
	exit(2);
}

/* The procInfo of a Pascal routine (Inside Macintosh: PowerPC System Software, Mixed Mode Manager): the convention 0 in the low 4 bits, the result
   size's code (1 byte, 2 word, 3 long) from bit 4, then a 2-bit code for each parameter from bit 6; the bytes the callee pops, and the parameter count */
static void expect(const struct decl *d, uint32_t *proc_info, unsigned *pop, unsigned *count, unsigned *result_size)
{
	unsigned i, size;

	*proc_info = 0, *pop = 0, *count = 0;
	*result_size = d->result ? type_size(d->result) : 0;
	*proc_info |= (*result_size == 4 ? 3u : *result_size) << 4;
	for (i = 0; i < MAX_PARAMS && d->params[i]; i++) {
		size = type_size(d->params[i]);
		*proc_info |= (size == 4 ? 3u : size) << (6 + 2 * i);
		*pop += size == 1 ? 2 : size;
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

int main(void)
{
	static struct fake_host fh;
	static struct classic_image img;
	static struct classic_cfm68k_adapter a;
	struct classic_host h = { &fh, fake_map, fake_warn };
	struct cfm_miss miss;
	char what[200];
	unsigned i, j, table_names = 0;
	int which;

	fh.next = 0x00400000u;
	img.address_limit = 1ull << 32;
	img.native_base = 0x00001000u;
	classic_cfm68k_host_init(&a, &img, &h);

	CHECK("there are 30 declarations, each name once", N_DECLS == 30 && CLASSIC_MM_APPEARANCE_COUNT == 30);
	for (i = 0; i < N_DECLS; i++)
		for (j = 0; j < i; j++)
			CHECK("no routine is declared twice", strcmp(DECLS[i].name, DECLS[j].name) != 0);

	for (i = 0; i < N_DECLS; i++) {
		const struct decl *d = &DECLS[i];
		struct classic_mm_import_call c;
		uint32_t proc_info;
		unsigned pop, count, result_size;
		int found = resolve(&a, &img, "AppearanceLib", d->name, 0, &which, &miss);

		expect(d, &proc_info, &pop, &count, &result_size);
		snprintf(what, sizeof what, "%s resolves under AppearanceLib to its own import", d->name);
		CHECK(what, found && which == classic_mm_import_find("AppearanceLib", d->name) && which >= CLASSIC_MM_APPEARANCE_FIRST
			&& which < CLASSIC_MM_IMPORT_COUNT);
		snprintf(what, sizeof what, "%s takes the Pascal frame its declaration gives (procInfo, parameters, bytes the callee pops, result)", d->name);
		CHECK(what, found && classic_mm_import_args(read_zero, NULL, (enum classic_mm_import)which, 0x1000, &c) == CLASSIC_MM_OK
			&& c.proc_info == proc_info && c.a.pascal && c.a.count == count && c.a.pop == pop && c.a.result_size == result_size);
		snprintf(what, sizeof what, "%s under InterfaceLib is refused, naming it", d->name);
		CHECK(what, !resolve(&a, &img, "InterfaceLib", d->name, 0, &which, &miss) && miss.reason == CFM_MISS_MARSHAL
			&& strcmp(miss.library, "InterfaceLib") == 0 && strcmp(miss.symbol, d->name) == 0);
	}

	/* the table's AppearanceLib names are the 30 and no others (the Navigation ones of the end of the table are checked as not Appearance): each name of the table is declared above, and there are as many as declarations */
	for (which = 0; which < CLASSIC_MM_IMPORT_COUNT; which++) {
		const char *name = classic_mm_import_name((enum classic_mm_import)which);
		size_t k;
		int declared = 0;

		for (k = 0; k < N_DECLS; k++)
			declared |= strcmp(DECLS[k].name, name) == 0;
		if (classic_mm_import_find("AppearanceLib", name) == which)
			table_names++;
		if (which >= CLASSIC_MM_NAVIGATION_FIRST) {  /* served by classic_nav.c: none of them is an Appearance routine, under any other library */
			snprintf(what, sizeof what, "the table's import '%s' is a NavigationLib one, not declared here", name);
			CHECK(what, !declared && classic_mm_import_find("NavigationLib", name) == which && classic_mm_import_find("AppearanceLib", name) == -1);
			continue;
		}
		snprintf(what, sizeof what, "the table's import '%s' is %s", name, which < CLASSIC_MM_APPEARANCE_FIRST ? "an InterfaceLib one, not declared here" : "one of the 30");
		CHECK(what, which < CLASSIC_MM_APPEARANCE_FIRST ? !declared && classic_mm_import_find("InterfaceLib", name) == which
			: declared && classic_mm_import_find("AppearanceLib", name) == which);
	}
	CHECK("the table holds 30 AppearanceLib names", table_names == 30);

	for (i = 0; i < N_1_1; i++) {
		snprintf(what, sizeof what, "%s (Appearance 1.1) is absent under AppearanceLib: a strong import is refused as a missing symbol", ONLY_IN_1_1[i]);
		CHECK(what, !resolve(&a, &img, "AppearanceLib", ONLY_IN_1_1[i], 0, &which, &miss) && miss.reason == CFM_MISS_SYMBOL
			&& strcmp(miss.symbol, ONLY_IN_1_1[i]) == 0);
		snprintf(what, sizeof what, "%s (Appearance 1.1) is absent under InterfaceLib as well", ONLY_IN_1_1[i]);
		CHECK(what, !resolve(&a, &img, "InterfaceLib", ONLY_IN_1_1[i], 0, &which, &miss) && miss.reason == CFM_MISS_SYMBOL);
		snprintf(what, sizeof what, "%s (Appearance 1.1) as a weak import stays unresolved without a miss", ONLY_IN_1_1[i]);
		CHECK(what, !resolve(&a, &img, "AppearanceLib", ONLY_IN_1_1[i], 1, &which, &miss) && miss.reason == CFM_MISS_NONE);
		snprintf(what, sizeof what, "%s (Appearance 1.1) is not among the table's names", ONLY_IN_1_1[i]);
		CHECK(what, classic_mm_import_find_symbol(ONLY_IN_1_1[i]) < 0);
	}

	/* SetControlFontStyle is in the table of bridged routines (cfm_bridge.c) for PowerPC, under AppearanceLib; a CFM-68K program has no marshaller for it.
	   Pinned at what the resolver gives today; A1b adds no routine beyond the 30, so a change here is a decision to take, not a drift to let by. */
	CHECK("AppearanceLib's SetControlFontStyle stays without a CFM-68K marshaller: refused as CFM_MISS_MARSHAL, naming it",
		!resolve(&a, &img, "AppearanceLib", "SetControlFontStyle", 0, &which, &miss) && miss.reason == CFM_MISS_MARSHAL
		&& strcmp(miss.library, "AppearanceLib") == 0 && strcmp(miss.symbol, "SetControlFontStyle") == 0);
	CHECK("and it is not one of the table's names", classic_mm_import_find_symbol("SetControlFontStyle") < 0);

	if (failures)
		printf("%d of %d checks FAILED\n", failures, checks);
	else
		printf("PASS: %d checks, 0 failures\n", checks);
	return failures != 0;
}
