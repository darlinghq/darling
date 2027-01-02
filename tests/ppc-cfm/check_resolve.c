/* SPDX-License-Identifier: GPL-3.0-only */
/* The import resolution of LaunchCFMApp (cfm_resolve.c) against a fake host: the library table, the five
   symbol classes of Table 8-3 and what a failed import records for the message. */
#include "cfm_adapt.h"
#include "cfm_bridge.h"
#include "cfm_resolve.h"
#include "cfm_test.h"

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define FRAMEWORKS "/System/Library/Frameworks/"
#define HITOOLBOX FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/HIToolbox.framework/Versions/A/HIToolbox"
#define NAVIGATIONSERVICES \
	FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/NavigationServices.framework/Versions/A/NavigationServices"
#define QD FRAMEWORKS "ApplicationServices.framework/Versions/A/Frameworks/QD.framework/Versions/A/QD"
#define AE FRAMEWORKS "CoreServices.framework/Versions/A/Frameworks/AE.framework/Versions/A/AE"
#define CARBONCORE FRAMEWORKS "CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore"
#define OSSERVICES FRAMEWORKS "CoreServices.framework/Versions/A/Frameworks/OSServices.framework/Versions/A/OSServices"
#define CARBONSOUND FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/CarbonSound.framework/Versions/A/CarbonSound"
#define COREFOUNDATION FRAMEWORKS "CoreFoundation.framework/Versions/A/CoreFoundation"
#define NAVIGATIONSERVICES \
	FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/NavigationServices.framework/Versions/A/NavigationServices"
#define SPEECHSYNTHESIS FRAMEWORKS "ApplicationServices.framework/Versions/A/Frameworks/SpeechSynthesis.framework/Versions/A/SpeechSynthesis"
#define COMMONPANELS FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/CommonPanels.framework/Versions/A/CommonPanels"
#define TVECT_BASE 0x30000000u
#define BRIDGE_ENTRY 0x40001000u

/* The symbols each image has. dup is in two images with different addresses, to show which one a walk takes. */
static const struct { const char *path, *name; uint32_t address; } symbols[] = {
	{ LIBSYSTEM, "write", 0x12345678u },
	{ LIBSYSTEM, "puts", 0x0A0B0C0Du },
	{ QD, "dup", 0x22220001u },
	{ AE, "dup", 0x22220002u },
	{ CARBONCORE, "GetDiskFragment", 0x11110002u },
	{ CARBONCORE, "Gestalt", 0x11110001u },
	{ CARBONCORE, "InitGraf", 0x33330001u },  /* a name that the bridge answers first */
	{ COREFOUNDATION, "CFRetain", 0x44440001u },
	{ LIBSYSTEM, "qsort", 0x50000010u },          /* takes a procedure pointer, and has an adapter */
	{ LIBSYSTEM, "pthread_create", 0x50000020u },  /* takes one, and has none */
	{ CARBONCORE, "MPCreateTask", 0x50000030u },
	{ CARBONCORE, "NewThread", 0x50000040u },
	{ HITOOLBOX, "NewModalFilterUPP", 0x50000050u },
	{ HITOOLBOX, "InitCursor", 0x50000060u },
	{ NAVIGATIONSERVICES, "NavGetDefaultDialogOptions", 0x60000010u },
};

#define OPENSCRIPTING FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/OpenScripting.framework/Versions/A/OpenScripting"

static const char *const osa_names[] = {
#include "cfm_osa_names.inc"
};

/* a host that has the images and symbols above and counts and records every call */
struct fake {
	const char *fail_path;  /* the one image that open_library refuses, or NULL */
	const char *absent;     /* the one library that has_library refuses, or NULL */
	unsigned has_calls;
	int fail_tvect, bridge_refuses, m68k_unknown, m68k_oom, m68k_cb, m68k_hooked;
	uint32_t m68k_cb_param;
	unsigned open_calls, lookup_calls, tvect_calls, bridge_calls, m68k_stub_calls;
	const char *open_path, *lookup_path, *lookup_name;
	const char *m68k_lib, *m68k_sym;
	uint32_t m68k_target;
	const struct cfm_bridge_routine *m68k_routine;
	const char *opened[16];  /* every open_library call, in order */
	const struct cfm_bridge_routine *bridged;
	uint8_t tvect[4][8];
};

static int fake_open(void *ctx, const char *path)
{
	struct fake *f = ctx;

	if (f->open_calls < 16)
		f->opened[f->open_calls] = path;
	f->open_calls++;
	f->open_path = path;
	return f->fail_path == NULL || strcmp(path, f->fail_path) != 0;
}

static int fake_has_library(void *ctx, const char *name)
{
	struct fake *f = ctx;

	f->has_calls++;
	return f->absent == NULL || strcmp(name, f->absent) != 0;
}

/* the loader's reason for the last refusal, for the hosts that have one */
static const char *fake_library_error(void *ctx)
{
	(void)ctx;
	return "no matching architecture in the universal file";
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	struct fake *f = ctx;
	size_t i;

	f->lookup_calls++;
	f->lookup_path = path;
	f->lookup_name = name;
	if (strcmp(path, OPENSCRIPTING) == 0) {
		for (i = 0; i < sizeof osa_names / sizeof osa_names[0]; i++)
			if (strcmp(name, osa_names[i]) == 0) {
				*address = 0x50000070u;
				return 1;
			}
	}
	for (i = 0; i < sizeof symbols / sizeof symbols[0]; i++)
		if (strcmp(path, symbols[i].path) == 0 && strcmp(name, symbols[i].name) == 0) {
			*address = symbols[i].address;
			return 1;
		}
	return 0;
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

/* the library names that have a group are found, the others are not, whatever the host says */
static void test_table(void)
{
	static const char *const known[] = { "StdCLib", "MathLib", "CarbonLib", "InterfaceLib", "AppearanceLib",
		"ControlsLib", "WindowsLib", "DragLib", "ContextualMenu", "UnicodeConverter", "TextCommon",
		"UnicodeUtilitiesLib", "ThreadsLib", "IconServicesLib", "ATSUnicodeLib", "OTClientLib", "NavigationLib",
		"QuickTimeLib", "Apple;Carbon;Networking", "Apple;Carbon;Multimedia" };
	static const char *const unknown[] = { "Vdmc;NoSuchLib", "stdclib", "STDCLIB", "StdCLi", "StdCLibX", "StdCLib ", "" };
	struct rig g;
	unsigned i;

	for (i = 0; i < sizeof known / sizeof known[0]; i++) {
		rig_init(&g);
		CHECK(known[i], find_lib(&g, known[i], 0) == 1 && g.r.miss.reason == CFM_MISS_NONE && g.f.open_calls >= 1);
	}
	for (i = 0; i < sizeof unknown / sizeof unknown[0]; i++) {
		rig_init(&g);
		CHECK(unknown[i], find_lib(&g, unknown[i], 0) == 0 && g.f.open_calls == 0
			&& g.r.miss.reason == CFM_MISS_LIBRARY && g.r.miss.library != NULL
			&& strcmp(g.r.miss.library, unknown[i]) == 0);
	}
}

static void test_find_library(void)
{
	struct rig g;
	char msg[200];

	rig_init(&g);
	CHECK("StdCLib is found by opening libSystem", find_lib(&g, "StdCLib", 0) == 1 && g.f.open_calls == 1
		&& streq(g.f.open_path, LIBSYSTEM));
	CHECK("a found library records no miss", g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g);
	CHECK("a library is found by opening every image of its group, in walk order", find_lib(&g, "CarbonLib", 0) == 1
		&& g.f.open_calls == 12 && streq(g.f.opened[0], HITOOLBOX) && streq(g.f.opened[3], CARBONCORE)
		&& streq(g.f.opened[6], OSSERVICES) && streq(g.f.opened[7], CARBONSOUND)
		&& streq(g.f.opened[8], COREFOUNDATION) && streq(g.f.opened[9], NAVIGATIONSERVICES)
		&& streq(g.f.opened[10], COMMONPANELS)
		&& streq(g.f.opened[11], SPEECHSYNTHESIS) && g.r.miss.reason == CFM_MISS_NONE);
	CHECK("two records of CarbonLib (strong, weak) are both found", find_lib(&g, "CarbonLib", 1) == 1
		&& g.f.open_calls == 24 && g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g); g.f.fail_path = LIBSYSTEM;
	CHECK("a library whose image cannot be opened is not found", find_lib(&g, "StdCLib", 0) == 0 && g.f.open_calls == 1);
	CHECK("and is recorded as a load failure, by its CFM name and the image", g.r.miss.reason == CFM_MISS_LOAD
		&& streq(g.r.miss.library, "StdCLib") && streq(g.r.miss.image, LIBSYSTEM) && g.r.miss.symbol == NULL);
	CHECK("the message names both", (cfm_miss_message(&g.r.miss, msg, sizeof msg), strcmp(msg,
		"image \"" LIBSYSTEM "\" of library \"StdCLib\" could not be loaded") == 0));

	rig_init(&g); g.f.fail_path = LIBSYSTEM; g.host.library_error = fake_library_error;
	find_lib(&g, "StdCLib", 0);
	CHECK("a host that knows why the image did not load has its reason in the message",
		(cfm_miss_message(&g.r.miss, msg, sizeof msg), strcmp(msg, "image \"" LIBSYSTEM "\" of library \"StdCLib\" could not be "
		"loaded: no matching architecture in the universal file") == 0));
	find_sym(&g, "StdCLib", "nosuch", PEF_SYMBOL_TVECT, 0, &(uint32_t){ 0 });
	CHECK("and a later miss of another kind does not keep it", g.r.miss.why == NULL);

	rig_init(&g); g.f.fail_path = CARBONCORE;
	CHECK("one image of several that fails makes the library a miss naming that image", find_lib(&g, "CarbonLib", 0) == 0
		&& g.r.miss.reason == CFM_MISS_LOAD && streq(g.r.miss.library, "CarbonLib")
		&& streq(g.r.miss.image, CARBONCORE));
	CHECK("the images after it are not opened", g.f.open_calls == 4);
	rig_init(&g); g.f.fail_path = CARBONCORE;
	CHECK("MathLib's second image is the same one", find_lib(&g, "MathLib", 0) == 0 && g.f.open_calls == 2
		&& streq(g.r.miss.image, CARBONCORE));
	rig_init(&g); g.f.fail_path = CARBONCORE;
	CHECK("a weak library whose images fail is not found and is not recorded", find_lib(&g, "CarbonLib", 1) == 0
		&& g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g); g.f.fail_path = CARBONCORE;
	find_lib(&g, "CarbonLib", 0);
	CHECK("a later miss of another kind does not keep the image of the load failure", find_sym(&g, "CarbonLib", "nosuch",
		PEF_SYMBOL_TVECT, 0, &(uint32_t){ 0 }) == 0 && g.r.miss.reason == CFM_MISS_SYMBOL && g.r.miss.image == NULL);

	rig_init(&g);
	CHECK("a library with no group is not found without asking the host", find_lib(&g, "NoSuchRegistryLib", 0) == 0
		&& g.f.open_calls == 0);
	CHECK("and is recorded", g.r.miss.reason == CFM_MISS_LIBRARY && streq(g.r.miss.library, "NoSuchRegistryLib"));
	rig_init(&g);
	CHECK("a name with punctuation is recorded exactly", find_lib(&g, "Vdmc;NoSuchLib", 0) == 0
		&& streq(g.r.miss.library, "Vdmc;NoSuchLib"));

	rig_init(&g);
	CHECK("a weak library with no group is not found", find_lib(&g, "NoSuchLib", 1) == 0);
	CHECK("and is not recorded: a weak miss is not an error", g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g);
	CHECK("a weak library that exists is found", find_lib(&g, "MathLib", 1) == 1 && g.r.miss.reason == CFM_MISS_NONE);

	/* a host that says which libraries it has (cfm_host.h has_library): the classic image, which opens no image */
	rig_init(&g); g.host.has_library = fake_has_library; g.f.absent = "MathLib";
	CHECK("a library the host has nothing of is not found, and none of its images is opened", find_lib(&g, "MathLib", 0) == 0
		&& g.f.has_calls == 1 && g.f.open_calls == 0);
	CHECK("and is recorded as absent, by its name", g.r.miss.reason == CFM_MISS_ABSENT && streq(g.r.miss.library, "MathLib")
		&& g.r.miss.symbol == NULL && g.r.miss.image == NULL && g.r.miss.why == NULL);
	rig_init(&g); g.host.has_library = fake_has_library; g.f.absent = "MathLib";
	CHECK("a weak one is not found and is not recorded", find_lib(&g, "MathLib", 1) == 0 && g.r.miss.reason == CFM_MISS_NONE);
	rig_init(&g); g.host.has_library = fake_has_library; g.f.absent = "MathLib";
	CHECK("a library the host has is found by its images as in any host", find_lib(&g, "StdCLib", 0) == 1 && g.f.has_calls == 1
		&& g.f.open_calls == 1);
	rig_init(&g); g.host.has_library = fake_has_library; g.f.absent = "MathLib"; g.f.fail_path = LIBSYSTEM;
	CHECK("and an image of it that does not open is still the load failure", find_lib(&g, "StdCLib", 0) == 0
		&& g.r.miss.reason == CFM_MISS_LOAD);
	rig_init(&g); g.host.has_library = fake_has_library;
	CHECK("a name with no group stays a library with no mapping: the host is not asked", find_lib(&g, "NoSuchRegistryLib", 0) == 0
		&& g.r.miss.reason == CFM_MISS_LIBRARY && g.f.has_calls == 0);
}

static void test_scripting(void)
{
	static const char *const libraries[] = { "AppleScriptLib", "CarbonLib" };
	struct rig g;
	uint32_t address;
	char message[200];

	for (size_t i = 0; i < sizeof libraries / sizeof libraries[0]; i++) {
		for (size_t j = 0; j < sizeof osa_names / sizeof osa_names[0]; j++) {
			rig_init(&g);
			CHECK(osa_names[j], find_sym(&g, libraries[i], osa_names[j], PEF_SYMBOL_TVECT, 0, &address)
				&& g.f.lookup_calls == 1 && streq(g.f.lookup_path, OPENSCRIPTING));
		}
	}

	for (int weak = 0; weak <= 1; weak++) {
		rig_init(&g);
		CHECK("AppleScriptLib opens only OpenScripting", find_lib(&g, "AppleScriptLib", weak)
			&& g.f.open_calls == 1 && streq(g.f.open_path, OPENSCRIPTING));
		rig_init(&g);
		g.f.fail_path = OPENSCRIPTING;
		CHECK("unavailable OpenScripting follows the library's weak flag", !find_lib(&g, "AppleScriptLib", weak)
			&& g.r.miss.reason == (weak ? CFM_MISS_NONE : CFM_MISS_LOAD));
	}
	rig_init(&g);
	CHECK("a non-OSA Carbon lookup does not touch OpenScripting",
		find_sym(&g, "CarbonLib", "InitCursor", PEF_SYMBOL_TVECT, 0, &address)
		&& g.f.lookup_calls == 1 && streq(g.f.lookup_path, HITOOLBOX));
	CHECK("a missing strong OSA import reports its name", !find_sym(&g, "AppleScriptLib", "OSAMissingFunction",
		PEF_SYMBOL_TVECT, 0, &address) && g.r.miss.reason == CFM_MISS_SYMBOL
		&& (cfm_miss_message(&g.r.miss, message, sizeof message), strstr(message, "OSAMissingFunction") != NULL));
	rig_init(&g);
	CHECK("a missing weak OSA import records no error", !find_sym(&g, "AppleScriptLib", "OSAMissingFunction",
		PEF_SYMBOL_TVECT, 1, &address) && g.r.miss.reason == CFM_MISS_NONE);
	CHECK("a missing strong URL Access import reports its name", !find_sym(&g, "URLAccessLib", "URLGetPropertySize",
		PEF_SYMBOL_TVECT, 0, &address) && g.r.miss.reason == CFM_MISS_SYMBOL
		&& (cfm_miss_message(&g.r.miss, message, sizeof message), strstr(message, "URLGetPropertySize") != NULL));
}

/* find_symbol asks the images of the group in order and takes the first that has the name */
static void test_walk(void)
{
	struct rig g;
	uint32_t a = 0xFFFFFFFFu;

	rig_init(&g);
	CHECK("a symbol that only MathLib's second image has resolves", find_sym(&g, "MathLib", "Gestalt",
		PEF_SYMBOL_CODE, 0, &a) == 1 && a == 0x11110001u);
	CHECK("after libSystem was asked and missed", g.f.lookup_calls == 2 && streq(g.f.lookup_path, CARBONCORE));

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("a weak CodeFragmentMgr import resolves through CarbonCore",
		find_lib(&g, "CodeFragmentMgr", 1) && find_sym(&g, "CodeFragmentMgr", "GetDiskFragment",
			PEF_SYMBOL_TVECT, 1, &a) && a == TVECT_BASE && be32(g.f.tvect[0]) == 0x11110002u
		&& streq(g.f.lookup_path, CARBONCORE));
	CHECK("an unrelated weak import stays unresolved without a hard miss",
		!find_sym(&g, "CodeFragmentMgr", "Gestalt", PEF_SYMBOL_TVECT, 1, &a) && g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("a symbol of CarbonLib's fourth image resolves", find_sym(&g, "CarbonLib", "Gestalt", PEF_SYMBOL_TVECT, 0, &a)
		== 1 && g.f.lookup_calls == 4 && streq(g.f.lookup_path, CARBONCORE) && a == TVECT_BASE
		&& be32(g.f.tvect[0]) == 0x11110001u);
	CHECK("the last image is reached", find_sym(&g, "CarbonLib", "CFRetain", PEF_SYMBOL_CODE, 0, &a) == 1
		&& a == 0x44440001u && streq(g.f.lookup_path, COREFOUNDATION));

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("a symbol in two images comes from the first", find_sym(&g, "InterfaceLib", "dup", PEF_SYMBOL_CODE, 0, &a) == 1
		&& a == 0x22220001u);
	CHECK("and the walk stops there", g.f.lookup_calls == 2 && streq(g.f.lookup_path, QD));

	rig_init(&g);
	CHECK("a symbol in no image is a miss", find_sym(&g, "CarbonLib", "nosuch", PEF_SYMBOL_TVECT, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_SYMBOL && streq(g.r.miss.library, "CarbonLib")
		&& streq(g.r.miss.symbol, "nosuch"));
	CHECK("after every image was asked", g.f.lookup_calls == 12 && streq(g.f.lookup_path, SPEECHSYNTHESIS)
		&& g.f.tvect_calls == 0);
	rig_init(&g);
	CHECK("a weak symbol in no image is 0, unrecorded", find_sym(&g, "CarbonLib", "nosuch", PEF_SYMBOL_TVECT, 1, &a) == 0
		&& g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("StdCLib has one image: a symbol of CarbonCore is not found there", find_sym(&g, "StdCLib", "Gestalt",
		PEF_SYMBOL_CODE, 0, &a) == 0 && g.f.lookup_calls == 1 && g.r.miss.reason == CFM_MISS_SYMBOL);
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

static int fake_program_routine(void *ctx, const char *name, uint32_t *address)
{
	(void)ctx;
	if (strcmp(name, "NewPtr") != 0 && strcmp(name, "InitGraf") != 0 && strcmp(name, "write") != 0)
		return 0;
	*address = 0x22220000u;
	return 1;
}

/* A routine of the program's own (the Memory Manager of a classic 68k program's zone) comes before the bridge routines and the images, for
   the routines of InterfaceLib only */
static void test_program_routine(void)
{
	struct rig g;
	uint32_t a = 0;

	rig_init(&g);
	g.host.program_routine = fake_program_routine;
	CHECK("the program's own routine serves the import", find_sym(&g, "InterfaceLib", "NewPtr", PEF_SYMBOL_TVECT, 0, &a) == 1
		&& g.f.lookup_calls == 0 && g.f.bridge_calls == 0 && a == TVECT_BASE && be32(g.f.tvect[0]) == 0x22220000u);
	CHECK("also where there is a bridge routine", find_sym(&g, "InterfaceLib", "InitGraf", PEF_SYMBOL_TVECT, 0, &a) == 1
		&& g.f.bridge_calls == 0 && be32(g.f.tvect[1]) == 0x22220000u);
	rig_init(&g);
	g.host.program_routine = fake_program_routine;
	CHECK("a name it does not have goes on to the images", find_sym(&g, "InterfaceLib", "Gestalt", PEF_SYMBOL_CODE, 0, &a) == 1
		&& a == 0x11110001u);
	CHECK("a name of another library too", find_sym(&g, "StdCLib", "write", PEF_SYMBOL_TVECT, 0, &a) == 1
		&& be32(g.f.tvect[0]) != 0x22220000u);
}

/* InterfaceLib has bridge routines and images: a bridged name comes from the host's bridge, ahead of the images, which
   are asked for any other name */
static void test_bridge(void)
{
	struct rig g;
	uint32_t a = 0xFFFFFFFFu;

	rig_init(&g);
	CHECK("a bridged name resolves", find_sym(&g, "InterfaceLib", "InitGraf", PEF_SYMBOL_TVECT, 0, &a) == 1);
	CHECK("through the host's bridge, with the core's routine for that name", g.f.bridge_calls == 1
		&& g.f.bridged == cfm_bridge_find("InterfaceLib", "InitGraf") && g.f.bridged != NULL);
	CHECK("not through lookup, though CarbonCore has a name of its own", g.f.lookup_calls == 0);
	CHECK("its vector is {the bridge entry, 0}", a == TVECT_BASE && be32(g.f.tvect[0]) == BRIDGE_ENTRY
		&& be32(g.f.tvect[0] + 4) == 0);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("the same name in CarbonLib is not bridged: the images answer", find_sym(&g, "CarbonLib", "InitGraf",
		PEF_SYMBOL_CODE, 0, &a) == 1 && g.f.bridge_calls == 0 && a == 0x33330001u);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("an InterfaceLib name with no routine is looked up in the images", find_sym(&g, "InterfaceLib", "Gestalt",
		PEF_SYMBOL_CODE, 0, &a) == 1 && g.f.bridge_calls == 0 && g.f.lookup_calls == 4 && a == 0x11110001u);
	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("and one that no image has is a miss", find_sym(&g, "InterfaceLib", "NewPtr", PEF_SYMBOL_TVECT, 0, &a)
		== 0 && g.r.miss.reason == CFM_MISS_SYMBOL && streq(g.r.miss.library, "InterfaceLib")
		&& streq(g.r.miss.symbol, "NewPtr") && g.f.lookup_calls == 12);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("SetPortWindowPort in CarbonLib is bridged, ahead of the images", find_sym(&g, "CarbonLib", "SetPortWindowPort",
		PEF_SYMBOL_TVECT, 0, &a) == 1 && g.f.bridge_calls == 1 && g.f.lookup_calls == 0
		&& g.f.bridged == cfm_bridge_find("CarbonLib", "SetPortWindowPort") && g.f.bridged != NULL);
	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("but not in InterfaceLib, which has no such call: the images answer", find_sym(&g, "InterfaceLib",
		"SetPortWindowPort", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.f.bridge_calls == 0 && g.f.lookup_calls == 12);

	rig_init(&g); a = 0xFFFFFFFFu;
	CHECK("the same name in another library is not bridged", find_sym(&g, "StdCLib", "InitGraf", PEF_SYMBOL_TVECT, 0, &a)
		== 0 && g.f.bridge_calls == 0 && g.f.lookup_calls == 1);
	rig_init(&g);
	CHECK("the match is exact: no other case, no prefix", cfm_bridge_find("InterfaceLib", "initgraf") == NULL
		&& cfm_bridge_find("InterfaceLib", "InitGra") == NULL && cfm_bridge_find("interfacelib", "InitGraf") == NULL);

	rig_init(&g); g.f.bridge_refuses = 1;
	CHECK("a host that refuses the routine does not have the name", find_sym(&g, "InterfaceLib", "InitGraf",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_SYMBOL && g.f.tvect_calls == 0
		&& g.f.lookup_calls == 0);
	rig_init(&g);
	CHECK("a bridged routine imported as data is a class miss", find_sym(&g, "InterfaceLib", "InitGraf",
		PEF_SYMBOL_DATA, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CLASS);
	rig_init(&g); g.host.bridge = NULL;
	CHECK("a host without bridge routines does not have the name", find_sym(&g, "InterfaceLib", "InitGraf",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_SYMBOL && streq(g.r.miss.symbol, "InitGraf"));

	rig_init(&g); g.f.fail_tvect = 1;
	CHECK("no memory for the vector of a bridged name is a miss", find_sym(&g, "InterfaceLib", "InitGraf",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_MEMORY);

	rig_init(&g); g.f.fail_path = QD;
	CHECK("InterfaceLib is not found when one of its images does not load, bridged names or not",
		find_lib(&g, "InterfaceLib", 0) == 0 && streq(g.r.miss.image, QD));
}

/* A function that takes a procedure pointer resolves to its adapter, or the import is refused naming the parameter */
static void test_adapters(void)
{
	struct rig g;
	uint32_t a = 0xFFFFFFFFu;
	char msg[200];

	rig_init(&g);
	CHECK("an adapted function resolves", find_sym(&g, "StdCLib", "qsort", PEF_SYMBOL_TVECT, 0, &a) == 1);
	CHECK("through the host's bridge, with the adapter's routine, after the images were asked", g.f.bridge_calls == 1
		&& g.f.bridged == &cfm_adapter_find("StdCLib", "qsort")->routine && g.f.lookup_calls == 1);
	CHECK("its vector is {the bridge entry, 0}", a == TVECT_BASE && be32(g.f.tvect[0]) == BRIDGE_ENTRY
		&& be32(g.f.tvect[0] + 4) == 0);
	CHECK("and nothing is recorded", g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g);
	CHECK("an adapter is for its CFM library: MPCreateTask from CarbonLib has one", find_sym(&g, "CarbonLib", "MPCreateTask",
		PEF_SYMBOL_TVECT, 0, &a) == 1 && g.f.bridged == &cfm_adapter_find("CarbonLib", "MPCreateTask")->routine);
	rig_init(&g);
	CHECK("and from InterfaceLib, the same images without a row, is refused with its parameter", find_sym(&g, "InterfaceLib",
		"MPCreateTask", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CALLBACK && g.r.miss.param == 0
		&& streq(g.r.miss.symbol, "MPCreateTask") && g.f.bridge_calls == 0);
	CHECK("the message names the parameter, the symbol and the library", (cfm_miss_message(&g.r.miss, msg, sizeof msg),
		strstr(msg, "parameter 0 of \"MPCreateTask\" in \"InterfaceLib\"") != NULL));

	rig_init(&g);
	CHECK("a function with no adapter at all is refused, with the index of its procedure pointer", find_sym(&g, "StdCLib",
		"pthread_create", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CALLBACK && g.r.miss.param == 2
		&& streq(g.r.miss.symbol, "pthread_create") && streq(g.r.miss.library, "StdCLib") && g.f.bridge_calls == 0);
	rig_init(&g);
	CHECK("a weak one is left 0 and records nothing, like any weak miss", find_sym(&g, "StdCLib", "pthread_create",
		PEF_SYMBOL_TVECT, 1, &a) == 0 && g.r.miss.reason == CFM_MISS_NONE && g.f.bridge_calls == 0);

	rig_init(&g); g.host.bridge = NULL;
	CHECK("a host with no bridge cannot place the adapter: the import is refused with the parameter, and the reason says so",
		find_sym(&g, "StdCLib", "qsort", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_ADAPTER
		&& g.r.miss.param == 3);
	rig_init(&g); g.f.bridge_refuses = 1;
	CHECK("so does one that refuses to", find_sym(&g, "StdCLib", "qsort", PEF_SYMBOL_TVECT, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_ADAPTER && g.r.miss.param == 3);
	rig_init(&g); g.host.bridge = NULL;
	CHECK("a weak adapted import is left 0 quietly in such a host", find_sym(&g, "StdCLib", "qsort", PEF_SYMBOL_TVECT, 1, &a) == 0
		&& g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g);
	CHECK("a name that the images do not have is a missing symbol, whatever its parameters", find_sym(&g, "StdCLib", "bsearch",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_SYMBOL);
	rig_init(&g);
	CHECK("an adapted function imported as a routine address (class 0) is a class miss, as any bridged routine", find_sym(&g,
		"StdCLib", "qsort", PEF_SYMBOL_CODE, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CLASS);
	rig_init(&g);
	CHECK("an import as data (class 1) is left alone: the address of the Mach-O function, no adapter, no miss", find_sym(&g,
		"StdCLib", "qsort", PEF_SYMBOL_DATA, 0, &a) == 1 && a == 0x50000010u && g.f.bridge_calls == 0
		&& g.r.miss.reason == CFM_MISS_NONE);
	rig_init(&g);
	CHECK("a name with no procedure pointer is not touched", find_sym(&g, "StdCLib", "write", PEF_SYMBOL_TVECT, 0, &a) == 1
		&& g.f.bridge_calls == 0 && be32(g.f.tvect[0]) == 0x12345678u);
}

static void test_messages(void)
{
	char buf[200];
	struct cfm_miss m;

	memset(&m, 0, sizeof m);
	m.reason = CFM_MISS_LIBRARY; m.library = "NoSuchLib";
	CHECK("a missing library is named", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"library \"NoSuchLib\" has no Mach-O mapping") == 0));
	m.reason = CFM_MISS_LOAD; m.library = "StdCLib"; m.image = "/usr/lib/libSystem.B.dylib";
	CHECK("an image that cannot be loaded is named with its library", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"image \"/usr/lib/libSystem.B.dylib\" of library \"StdCLib\" could not be loaded") == 0));
	m.reason = CFM_MISS_SYMBOL; m.library = "StdCLib"; m.symbol = "nosuch"; m.symbol_class = 2;
	CHECK("a missing symbol is named with its library and class", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"symbol \"nosuch\" not found in \"StdCLib\" (class 2)") == 0));
	m.reason = CFM_MISS_CLASS; m.symbol_class = 3;
	CHECK("an unsupported class is named", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"unsupported import class 3 for symbol \"nosuch\" in \"StdCLib\"") == 0));
	m.reason = CFM_MISS_MEMORY;
	CHECK("a vector that could not be allocated is named", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"no memory for the transition vector of symbol \"nosuch\" in \"StdCLib\"") == 0));
	m.reason = CFM_MISS_CALLBACK; m.param = 3; m.symbol = "qsort";
	CHECK("a procedure pointer with no adapter is named with its parameter", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"parameter 3 of \"qsort\" in \"StdCLib\" is a procedure pointer, and nothing converts a PEF transition vector for the "
		"Mach-O function") == 0));
	m.reason = CFM_MISS_ADAPTER;
	CHECK("an adapter that the host cannot place is named with its parameter", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"parameter 3 of \"qsort\" in \"StdCLib\" is a procedure pointer, and the host cannot place the adapter that converts it")
		== 0));
	m.reason = CFM_MISS_MARSHAL; m.symbol = "write"; m.library = "StdCLib";
	CHECK("a missing CFM-68K marshaller is named with its library and symbol", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"no CFM-68K marshaller for symbol \"write\" in \"StdCLib\"") == 0));
	m.reason = CFM_MISS_ENGINE;
	CHECK("an engine that serves a hook is named with the import", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"the 68k engine serves its native stubs through a hook, so \"write\" in \"StdCLib\" cannot be bound to one") == 0));
	m.reason = CFM_MISS_NONE;
	CHECK("no miss is an empty message", cfm_miss_message(&m, buf, sizeof buf) == 0 && buf[0] == 0);
	m.reason = CFM_MISS_LIBRARY;
	CHECK("a short buffer is cut, not overrun", (cfm_miss_message(&m, buf, 6), strlen(buf) == 5));
}

static enum cfm_m68k_stub_status fake_m68k_stub(void *ctx, const char *library, const char *symbol,
	uint32_t target, const struct cfm_bridge_routine *routine, uint32_t *stub_out)
{
	struct fake *f = ctx;

	f->m68k_stub_calls++;
	f->m68k_lib = library;
	f->m68k_sym = symbol;
	f->m68k_target = target;
	f->m68k_routine = routine;
	if (f->m68k_oom)
		return CFM_M68K_STUB_MEMORY;
	if (f->m68k_cb) {
		*stub_out = f->m68k_cb_param;
		return CFM_M68K_STUB_CALLBACK;
	}
	if (f->m68k_hooked)
		return CFM_M68K_STUB_HOOKED;
	if (f->m68k_unknown)
		return CFM_M68K_STUB_UNKNOWN;
	*stub_out = 0x50001000u;
	return CFM_M68K_STUB_OK;
}

static void test_m68k(void)
{
	struct rig g;
	uint32_t a = 0xFFFFFFFFu;

	rig_init(&g);
	g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K;
	g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: NavigationLib resolves through NavigationServices", find_sym(&g, "NavigationLib",
		"NavGetDefaultDialogOptions", PEF_SYMBOL_TVECT, 0, &a) == 1 && g.f.m68k_stub_calls == 1
		&& g.f.m68k_target == 0x60000010u && g.f.m68k_routine == NULL && a == TVECT_BASE
		&& be32(g.f.tvect[0]) == 0x50001000u && be32(g.f.tvect[0] + 4) == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub; a = 0;
	CHECK("CFM-68K: code symbol gets stub address directly", find_sym(&g, "NavigationLib",
		"NavGetDefaultDialogOptions", PEF_SYMBOL_CODE, 0, &a) == 1 && g.f.tvect_calls == 0 && a == 0x50001000u);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub; a = 0;
	CHECK("CFM-68K: bridged routine routes through m68k_stub without PPC gate", find_sym(&g, "InterfaceLib",
		"InitGraf", PEF_SYMBOL_TVECT, 0, &a) == 1 && g.f.bridge_calls == 0 && g.f.m68k_stub_calls == 1
		&& g.f.m68k_routine == cfm_bridge_find("InterfaceLib", "InitGraf") && g.f.m68k_target == 0
		&& be32(g.f.tvect[0]) == 0x50001000u);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub; g.host.bridge = NULL;
	CHECK("CFM-68K: bridged InitGraf succeeds even when host->bridge is NULL", find_sym(&g, "InterfaceLib", "InitGraf",
		PEF_SYMBOL_TVECT, 0, &a) == 1 && g.f.m68k_stub_calls == 1 && be32(g.f.tvect[0]) == 0x50001000u);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: bridged routine imported as data is a class miss", find_sym(&g, "InterfaceLib",
		"InitGraf", PEF_SYMBOL_DATA, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CLASS && g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: data symbol resolves to raw address without stub", find_sym(&g, "StdCLib",
		"puts", PEF_SYMBOL_DATA, 0, &a) == 1 && a == 0x0A0B0C0Du && g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: StdCLib PPC setjmp runtime is not installed", find_sym(&g, "StdCLib",
		"longjmp", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_SYMBOL && g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub; g.f.m68k_unknown = 1;
	CHECK("CFM-68K: missing marshaller is recorded", find_sym(&g, "StdCLib", "write", PEF_SYMBOL_TVECT, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_MARSHAL && streq(g.r.miss.library, "StdCLib") && streq(g.r.miss.symbol, "write"));

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub; g.f.m68k_hooked = 1;
	CHECK("CFM-68K: an engine with a serve hook is recorded as such, not as a missing marshaller", find_sym(&g, "StdCLib",
		"write", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_ENGINE && streq(g.r.miss.symbol, "write"));

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub; g.f.m68k_unknown = 1;
	CHECK("CFM-68K: weak import with missing marshaller records nothing", find_sym(&g, "StdCLib",
		"write", PEF_SYMBOL_TVECT, 1, &a) == 0 && g.r.miss.reason == CFM_MISS_NONE);

	rig_init(&g); g.host.runs_m68k = 1; g.host.m68k_stub = fake_m68k_stub;
	CHECK("a PowerPC fragment on a host that runs 68k code does not go through m68k_stub", find_sym(&g, "NavigationLib",
		"NavGetDefaultDialogOptions", PEF_SYMBOL_TVECT, 0, &a) == 1 && g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub; g.f.m68k_oom = 1;
	CHECK("CFM-68K: stub OOM is fatal even when weak", find_sym(&g, "StdCLib", "write", PEF_SYMBOL_TVECT, 1, &a) == 0
		&& g.r.miss.reason == CFM_MISS_MEMORY);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: adapted PPC callback symbol is refused until C6", find_sym(&g, "StdCLib",
		"qsort", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CALLBACK && g.r.miss.param == 3);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: unsupported class fails before stub allocation", find_sym(&g, "StdCLib",
		"write", 3, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CLASS && g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: bridged routine as class 0 resolves directly to stub", find_sym(&g, "InterfaceLib",
		"InitCursor", PEF_SYMBOL_CODE, 0, &a) == 1 && a == 0x50001000u && g.f.m68k_stub_calls == 1);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: CarbonLib MPCreateTask callback refused", find_sym(&g, "CarbonLib", "MPCreateTask",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CALLBACK && g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: ThreadsLib NewThread adapter callback refused", find_sym(&g, "ThreadsLib", "NewThread",
		PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CALLBACK && g.r.miss.param == 1
		&& g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: NewRoutineDescriptor refused with CFM_MISS_CALLBACK", find_sym(&g, "InterfaceLib",
		"NewRoutineDescriptor", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CALLBACK
		&& g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: DisposeRoutineDescriptor refused with CFM_MISS_CALLBACK", find_sym(&g, "InterfaceLib",
		"DisposeRoutineDescriptor", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CALLBACK);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: CallUniversalProc refused with CFM_MISS_CALLBACK", find_sym(&g, "InterfaceLib",
		"CallUniversalProc", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CALLBACK);

	{
		static const char *const mm[] = { "NewRoutineDescriptor", "DisposeRoutineDescriptor", "CallUniversalProc" };
		unsigned i, ok = 1;

		for (i = 0; i < 3; i++) {
			rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub; g.host.m68k_mixedmode = 1;
			ok = ok && find_sym(&g, "InterfaceLib", mm[i], PEF_SYMBOL_TVECT, 0, &a) == 1 && g.f.m68k_stub_calls == 1
				&& g.f.m68k_routine == cfm_bridge_find("InterfaceLib", mm[i]) && be32(g.f.tvect[0]) == 0x50001000u;
		}
		CHECK("CFM-68K: with m68k_mixedmode the three Mixed Mode routines go to m68k_stub instead of being refused", ok);
	}

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub; g.host.m68k_mixedmode = 1;
	CHECK("CFM-68K: m68k_mixedmode does not let a UPP constructor through", find_sym(&g, "InterfaceLib", "NewModalFilterUPP", PEF_SYMBOL_TVECT, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_CALLBACK && g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	CHECK("CFM-68K: NewModalFilterUPP refused with CFM_MISS_CALLBACK", find_sym(&g, "InterfaceLib",
		"NewModalFilterUPP", PEF_SYMBOL_TVECT, 0, &a) == 0 && g.r.miss.reason == CFM_MISS_CALLBACK
		&& g.f.m68k_stub_calls == 0);

	rig_init(&g); g.host.runs_m68k = 1; g.r.arch = PEF_ARCH_M68K; g.host.m68k_stub = fake_m68k_stub;
	g.f.m68k_cb = 1; g.f.m68k_cb_param = 2;
	CHECK("CFM-68K: CFM_M68K_STUB_CALLBACK maps to CFM_MISS_CALLBACK with param",
		find_sym(&g, "NavigationLib", "NavGetDefaultDialogOptions", PEF_SYMBOL_TVECT, 0, &a) == 0
		&& g.r.miss.reason == CFM_MISS_CALLBACK && g.r.miss.param == 2);

	rig_init(&g); g.host.runs_m68k = 0; g.host.m68k_stub = fake_m68k_stub;
	g.r.arch = PEF_ARCH_M68K;
	CHECK("CFM-68K: per-fragment arch=PEF_ARCH_M68K routes via m68k_stub even when runs_m68k==0",
		find_sym(&g, "NavigationLib", "NavGetDefaultDialogOptions", PEF_SYMBOL_TVECT, 0, &a) == 1
		&& g.f.m68k_stub_calls == 1 && be32(g.f.tvect[0]) == 0x50001000u);

	rig_init(&g); g.host.runs_m68k = 0; g.host.m68k_stub = fake_m68k_stub;
	g.r.arch = PEF_ARCH_PPC;
	CHECK("Dual-arch: arch=PEF_ARCH_PPC still uses PPC tvectors",
		find_sym(&g, "NavigationLib", "NavGetDefaultDialogOptions", PEF_SYMBOL_TVECT, 0, &a) == 1
		&& g.f.m68k_stub_calls == 0 && be32(g.f.tvect[0]) == 0x60000010u);
}

int main(void)
{
	test_table();
	test_find_library();
	test_scripting();
	test_walk();
	test_symbol_classes();
	test_symbol_failures();
	test_bridge();
	test_program_routine();
	test_adapters();
	test_messages();
	test_m68k();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
