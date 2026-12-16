/* SPDX-License-Identifier: GPL-3.0-only */
/* The loader of a CFM-68K application on a classic image (classic_cfm68k_load.h). Two parts:
   - the host adapter: cfm_prepare maps its sections through the image's host seam, below 16 MiB for a 24-bit image, and a
     PowerPC container is refused. The container is the byte-built one of tests/ppc-cfm/fixture_m68k.h (no imports, which the
     adapter does not resolve);
   - classic_cfm68k_load on the application fixture of tests/m68k-classic/cfm68k (its committed prebuilt bytes and the resources
     gen_container.py writes from them): the data section lands in the image's A5 world with the vectors as RT Figure 9-3 draws them
     before any segment loads. The vector code word is the MODEL %_segLoader's address (our own code, not Apple's). The container is
     the fixture's no-import variant (cfm68k/check_noimports.py): the production resolver refuses the original's CallUniversalProc. */
#include "classic_cfm68k.h"
#include "classic_cfm68k_load.h"
#include "classic_mm.h"
#include "classic_test.h"
#include "cfm68k_fixture_test.h"
#include "cfm_launch.h"
#include "cfm_resolve.h"

#include "fixture_m68k.h"

/* classic_mm.c's generated Appearance wrappers find Darling's functions here; this test serves none of them */
void (*classic_glue_import(const char *name))(void)
{
	(void)name;
	return NULL;
}

/* the Appearance imports are generated rows, found by name */
static enum classic_mm_import app_import(const char *name)
{
	const int which = classic_mm_import_find("AppearanceLib", name);
	char what[120];

	snprintf(what, sizeof what, "AppearanceLib has an import %s", name);
	CHECK(what, which >= 0);
	return (enum classic_mm_import)(which < 0 ? 0 : which);  /* a missing one fails the check above; no stub before the table is indexed */
}
#define APP_IMPORT(name) app_import(name)
#define APP_REG APP_IMPORT("RegisterAppearanceClient")
#define APP_STWB APP_IMPORT("SetThemeWindowBackground")
#define APP_MBH APP_IMPORT("GetThemeMenuBarHeight")
#define APP_ITIC APP_IMPORT("IsThemeInColor")
#define APP_FRECT APP_IMPORT("DrawThemeFocusRect")

/* and the NavigationLib ones likewise */
static enum classic_mm_import nav_import(const char *name)
{
	const int which = classic_mm_import_find("NavigationLib", name);
	char what[120];

	snprintf(what, sizeof what, "NavigationLib has an import %s", name);
	CHECK(what, which >= 0);
	return (enum classic_mm_import)(which < 0 ? 0 : which);
}
#define NAV_VER nav_import("NavLibraryVersion")
#define NAV_OPT nav_import("NavGetDefaultDialogOptions")
#define NAV_DISP nav_import("NavDisposeReply")

/* The fixture's layout, copied from tests/m68k-classic/cfm68k/cfm68k.inc (a drift makes the checks below fail: they read the
   prepared bytes at these places). */
#define BELOW_A5 88u
#define JT_ENTRY 8u
#define JT_CLASSIC 32u
#define JT_FLAG (JT_CLASSIC + JT_ENTRY)
#define VEC_MAIN 72u
#define VEC_CB (VEC_MAIN + 12u)
#define VEC_GN (VEC_CB + 12u)
#define VEC_TRIPLE (VEC_GN + 12u)
#define VEC_INIT (VEC_TRIPLE + 12u)
#define G_IMPORT_CUP (VEC_INIT + 12u)  /* VEC_END */
#define G_IMPORT_NG (G_IMPORT_CUP + 4u)
#define G_IMPORT_REG (G_IMPORT_NG + 4u + 64u)  /* after the two routine descriptors */
#define G_IMPORT_STWB (G_IMPORT_REG + 4u)
#define G_IMPORT_MBH (G_IMPORT_STWB + 4u)
#define G_IMPORT_ITIC (G_IMPORT_MBH + 4u)
#define G_IMPORT_FRECT (G_IMPORT_ITIC + 4u)
#define G_IMPORT_NVER (G_IMPORT_FRECT + 4u)
#define G_IMPORT_NOPT (G_IMPORT_NVER + 4u)
#define G_IMPORT_NDISP (G_IMPORT_NOPT + 4u)
#define SEGLOADER_OFF 0u
#define INSTALL_OFF 0xC0u
#define SEGNO_UNIT 0x200000u
#define SEG1_MAIN_W 0x14u
#define SEG1_CB_W 0x1A8u
#define SEG1_GN_W 0x1B8u
#define SEG2_TRIPLE_W 0x30u

static int sections_below(const struct cfm_fragment *f, uint64_t limit)
{
	uint32_t i;
	int any = 0;

	for (i = 0; i < f->section_count; i++) {
		if (f->section_address[i] == 0)
			continue;
		any = 1;
		if ((uint64_t)f->section_address[i] + f->section_size[i] > limit)
			return 0;
	}
	return any;
}

static void prepare_on(enum classic_model model, uint16_t size_flags, const char *what)
{
	static struct fx x;
	static uint8_t file[FX68_MAX];
	struct classic_image img;
	struct classic_error err;
	struct classic_host h;
	struct classic_cfm68k_adapter a;
	struct cfm_fragment frag;
	struct cfm_error cerr;
	size_t len = fx68_build(file, sizeof file, FX68_APP);
	char name[120], msg[400];

	fx_init(&x);
	x.opt.model = model;
	build_size(x.size, size_flags, 384 * KB, 256 * KB);
	x.host.start = 0x00400000u;
	CHECK("a classic image to prepare over", build(&x, &img, &err) == CLASSIC_OK);
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	classic_cfm68k_host_init(&a, &img, &h);

	snprintf(name, sizeof name, "%s: the container prepares", what);
	CHECK(name, len != 0 && cfm_prepare(file, len, &a.host, &frag, &cerr) == CFM_OK);
	snprintf(name, sizeof name, "%s: every section lies below the image's address limit", what);
	CHECK(name, sections_below(&frag, img.address_limit));
	snprintf(name, sizeof name, "%s: the address limit is %s", what, size_flags ? "4 GiB" : "16 MiB");
	CHECK(name, img.address_limit == (size_flags ? 1ull << 32 : 1ull << 24));
	cfm_fragment_free(&frag);

	if (!size_flags) {  /* the first region ends at 16 MiB, the second would end above it */
		x.host.next = 0x00FFF000u;
		snprintf(name, sizeof name, "%s: a region that would end above 16 MiB is refused", what);
		CHECK(name, cfm_prepare(file, len, &a.host, &frag, &cerr) == CFM_ERR_MAP);
		cfm_error_message(&cerr, msg, sizeof msg);
		snprintf(name, sizeof name, "%s: and the message carries the classic layer's reason", what);
		CHECK(name, strstr(msg, "cannot map") && strstr(msg, "cannot reach"));
	}

	memcpy(file + 8, "pwpc", 4);
	snprintf(name, sizeof name, "%s: a PowerPC container is refused", what);
	CHECK(name, cfm_prepare(file, len, &a.host, &frag, &cerr) == CFM_ERR_NOT_M68K);
	classic_image_free(&img);
}

static uint32_t at32(const struct classic_image *img, uint32_t address)
{
	const uint8_t *p = classic_image_at(img, address, 4);

	return p ? classic_get32(p) : 0xDEADBEEFu;
}

/* What Mixed Mode makes of a descriptor (C6-2c): a RoutineDescriptor of one 68k record whose procDescriptor is `proc`, built in a buffer
   that is read at DESC_AT while the rest of the guest memory is read from the image. Our own bytes, laid out as MixedMode.yaml says. */
#define DESC_AT 0x00300000u
struct mm_view {
	const struct classic_image *img;
	uint8_t desc[32];
};

static int mm_read(void *ctx, uint32_t addr, unsigned size, uint32_t *value)
{
	const struct mm_view *v = ctx;
	const uint8_t *p = addr >= DESC_AT && addr - DESC_AT + size <= sizeof v->desc ? v->desc + (addr - DESC_AT) : classic_image_at(v->img, addr, size);
	uint32_t r = 0, i;

	if (!p)
		return 0;
	for (i = 0; i < size; i++)
		r = r << 8 | p[i];
	*value = r;
	return 1;
}

static enum classic_mm_status mm_resolve(const struct classic_image *img, uint32_t proc, struct classic_mm_target *t)
{
	struct mm_view v = { .img = img };

	classic_put16(v.desc, 0xAAFE);
	v.desc[2] = 7;
	classic_put32(v.desc + 12 + 8, proc);   /* the one record: procInfo 0, ISA 68k (0), flags 0 */
	return classic_mm_resolve(mm_read, &v, 0, DESC_AT, t);
}

static int loads(const struct classic_image *img, struct app_fixture *x, struct classic_cfm68k_adapter *a, struct classic_cfm68k_app *app,
	struct classic_error *err)
{
	if (classic_cfm68k_load(img, &x->seam, &a->host, app, err) == CLASSIC_OK)
		return 1;
	printf("load: %s\n", err->message);
	return 0;
}

/* The adapter's host with a flush that, after relocation, overwrites the code word of one application vector: the way to put a
   relocated vector's code address where the loader must refuse it. The adapter is the ctx of every seam entry, so the patch is
   file-static. */
static struct {
	const struct classic_image *img;
	uint32_t vector;
	uint32_t code;
} patch;

static void patch_flush(void *ctx, uint32_t address, uint32_t length)
{
	uint8_t *v = classic_image_at(patch.img, patch.img->a5 + patch.vector, 12);

	(void)ctx; (void)address; (void)length;
	if (v)
		classic_put32(v, patch.code);
}

/* Loads the fixture with `vector`'s code word forced to a data-section address (A5 minus 8) after relocation. */
static enum classic_status load_with_data_vector(const char *gen, const char *prebuilt, uint32_t vector, struct classic_error *err)
{
	static struct app_fixture x;
	struct classic_image img;
	struct classic_host h;
	struct classic_cfm68k_adapter a;
	struct classic_cfm68k_app app;
	struct classic_options opt;
	enum classic_status st;

	app_fixture(&x, gen, prebuilt, BELOW_A5, BELOW_A5, 0, "rseg1_noimports.bin");
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	x.host.next = 0x00400000u;
	opt = (struct classic_options){ .model = CLASSIC_MODEL_68030, .app_name = "CFM68K", .refnum = 2, .res = &x.seam };
	CHECK("an image for a patched vector builds", classic_build_image(&h, &opt, &img, err) == CLASSIC_OK);
	classic_cfm68k_host_init(&a, &img, &h);
	a.host.flush = patch_flush;
	patch.img = &img;
	patch.vector = vector;
	patch.code = img.a5 - 8;
	memset(&app, 0xAA, sizeof app);
	st = classic_cfm68k_load(&img, &x.seam, &a.host, &app, err);
	classic_cfm68k_free(&app);
	classic_image_free(&img);
	return st;
}

/* One import resolved the way cfm_prepare does it, through the resolver over the adapter: the library of the import, the symbol, and what the
   resolver recorded. Returns 1 when the import resolved, and the stub it got in *stub. */
static int resolve_import(struct classic_cfm68k_adapter *a, const char *library, const char *symbol, uint32_t *stub, struct cfm_miss *miss)
{
	struct cfm_resolve r;
	struct pef_resolver res;
	struct pef_import_library lib = { .name = library };
	struct pef_import_symbol sym = { .name = symbol, .symbol_class = PEF_SYMBOL_TVECT };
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
	(void)vector;
	*stub = classic_get32(a->tvect_host - 8);  /* the vector the resolver just carved: its first long is the stub */
	return 1;
}

static void test_load(const char *gen, const char *prebuilt)
{
	static struct app_fixture x;
	struct classic_image img;
	struct classic_error err;
	struct classic_host h;
	struct classic_cfm68k_adapter a;
	struct classic_cfm68k_app app, again;
	struct classic_options opt;
	uint8_t jt_before[JT_ENTRY];
	struct classic_mm_target mm;
	uint32_t code, vec, imp;
	const uint8_t *vec8;
	static const uint32_t vectors[] = { VEC_MAIN, VEC_CB, VEC_GN, VEC_TRIPLE, VEC_INIT };
	/* the third word is the segment number and word offset (CF4), which preparation leaves alone; init names no segment */
	static const uint32_t third[] = { 1 * SEGNO_UNIT + SEG1_MAIN_W, 1 * SEGNO_UNIT + SEG1_CB_W, 1 * SEGNO_UNIT + SEG1_GN_W,
		2 * SEGNO_UNIT + SEG2_TRIPLE_W, 0 };
	unsigned i;

	app_fixture(&x, gen, prebuilt, BELOW_A5, BELOW_A5, 0, "rseg1_noimports.bin");
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	x.host.next = 0x00400000u;
	opt = (struct classic_options){ .model = CLASSIC_MODEL_68030, .app_name = "CFM68K", .refnum = 2, .res = &x.seam };
	CHECK("the CFM-68K application's image builds", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	classic_cfm68k_host_init(&a, &img, &h);
	memcpy(jt_before, classic_image_at(&img, img.a5 + JT_CLASSIC, JT_ENTRY), JT_ENTRY);

	CHECK("the application loads", loads(&img, &x, &a, &app, &err));
	CHECK("main and init are the fixture's vectors", app.fragment.entries.main.address == img.a5 + VEC_MAIN
		&& app.fragment.entries.init.address == img.a5 + VEC_INIT);
	CHECK("the last CODE is rseg 0's", app.last_code == 2);
	CHECK("the data section is registered for Mixed Mode: the main vector resolves as a CFM-68K routine with A1 = vector + 4",
		mm_resolve(&img, img.a5 + VEC_MAIN, &mm) == CLASSIC_MM_OK && mm.cframe == 1 && mm.a1 == img.a5 + VEC_MAIN + 4
		&& mm.pc == app.fragment.section_address[0] + SEGLOADER_OFF);
	code = app.fragment.section_address[0];
	for (i = 0; i < sizeof vectors / sizeof *vectors; i++) {
		vec = img.a5 + vectors[i];
		CHECK("a vector's code word is the model's address (the init vector's, the install routine)",
			at32(&img, vec) == code + (vectors[i] == VEC_INIT ? INSTALL_OFF : SEGLOADER_OFF));
		CHECK("a vector's A5 word is the image's A5", at32(&img, vec + 4) == img.a5);
		CHECK("a vector's third word is untouched", at32(&img, vec + 8) == third[i]);
	}
	CHECK("the jump table's first entry is the same as CODE 0 copied", !memcmp(jt_before, classic_image_at(&img, img.a5 + JT_CLASSIC,
		JT_ENTRY), JT_ENTRY));
	CHECK("the section's own jump table has the $FFFD flag entry", classic_get16(classic_image_at(&img, img.a5 + JT_FLAG, JT_ENTRY) + 2)
		== 0xFFFDu);
	CHECK("loading again at the same address while it is open is refused: the world is registered", classic_cfm68k_load(&img, &x.seam, &a.host,
		&again, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "overlaps"));
	classic_cfm68k_free(&again);
	classic_cfm68k_free(&app);
	CHECK("closing it unregistered the world, and its vector is plain code to Mixed Mode again", app.world_start == 0
		&& mm_resolve(&img, img.a5 + VEC_MAIN, &mm) == CLASSIC_MM_OK && mm.cframe == 0);
	CHECK("and it loads again at the same address once closed", loads(&img, &x, &a, &app, &err) && app.world_start == img.a5 - BELOW_A5);
	classic_cfm68k_free(&app);
	classic_image_free(&img);

	/* CODE 0 asks for 8 bytes more below A5 than rseg 0: A5 is still where the image says, and the data section's A5 is there too */
	app_fixture(&x, gen, prebuilt, BELOW_A5 + 8, BELOW_A5, 0, "rseg1_noimports.bin");
	x.host.next = 0x00400000u;
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	opt.res = &x.seam;
	CHECK("an image with 8 bytes more below A5 builds", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	classic_cfm68k_host_init(&a, &img, &h);
	CHECK("it loads", loads(&img, &x, &a, &app, &err));
	CHECK("the vectors hold the image's A5, not the world's start plus the A5 offset", at32(&img, img.a5 + VEC_MAIN + 4) == img.a5
		&& img.a5 - img.world.address == BELOW_A5 + 8);
	classic_cfm68k_free(&app);
	classic_image_free(&img);

	/* the container's A5 offset (88) and rseg 0's below-A5 size (80) disagree: the vectors would hold an A5 8 bytes above the image's */
	app_fixture(&x, gen, prebuilt, BELOW_A5, BELOW_A5 - 8, 64, "rseg1_noimports.bin");
	x.host.next = 0x00400000u;
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	opt.res = &x.seam;
	CHECK("the image builds", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	classic_cfm68k_host_init(&a, &img, &h);
	memset(&app, 0xAA, sizeof app);  /* a failed load must still leave the fragment safe to free */
	CHECK("disagreeing A5 offsets are refused", classic_cfm68k_load(&img, &x.seam, &a.host, &app, &err) == CLASSIC_ERR_RESOURCE);
	CHECK("naming both A5 values", strstr(err.message, "holds A5") && strstr(err.message, "has A5 at"));
	CHECK("and the failed load left the fragment zeroed", app.fragment.section_address == NULL && app.fragment.section_count == 0);
	CHECK("and registered nothing for Mixed Mode: the vector it prepared is plain code to it",
		mm_resolve(&img, img.a5 + VEC_MAIN, &mm) == CLASSIC_MM_OK && mm.cframe == 0 && mm.pc == img.a5 + VEC_MAIN);
	classic_cfm68k_free(&app);
	classic_image_free(&img);

	/* the original container imports CallUniversalProc and NewGestalt, which the adapter answers with the image's import stubs (C6-6, C5-1): it
	   loads, and CallUniversalProc's pointer holds a vector whose code is the image's stub */
	app_fixture(&x, gen, prebuilt, BELOW_A5, BELOW_A5, 0, "rseg1.bin");
	x.host.next = 0x00400000u;
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	opt.res = &x.seam;
	CHECK("the image builds for the original container", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	classic_cfm68k_host_init(&a, &img, &h);
	CHECK("the adapter finds and stubs the names of the table and no other InterfaceLib name", a.host.lookup(&a, "InterfaceLib", "NewGestalt", &imp) == 1
		&& a.host.lookup(&a, "InterfaceLib", "Gestalt", &imp) == 0 && a.host.m68k_stub(&a, "InterfaceLib", "Gestalt", 0, NULL, &imp) == CFM_M68K_STUB_UNKNOWN);
	CHECK("the container loads with no stand-in for NewGestalt", loads(&img, &x, &a, &app, &err));
	/* the adapter carves the vectors out of one page, in the order of the imports: CallUniversalProc's, NewGestalt's, then the five of AppearanceLib and the three of NavigationLib */
	imp = classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_CUP, 4));
	vec8 = a.tvect_host - 80;
	CHECK("its CallUniversalProc pointer holds the first vector, whose code is the image's import stub and which has no A5 of its own",
		imp == a.tvect_address - 80 && classic_get32(vec8) == classic_stub_address(&img, img.import_first + CLASSIC_MM_CALL_UNIVERSAL_PROC)
		&& classic_get32(vec8 + 4) == 0);
	CHECK("its NewGestalt pointer holds the second vector, whose code is NewGestalt's import stub",
		classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_NG, 4)) == a.tvect_address - 72
		&& classic_get32(vec8 + 8) == classic_stub_address(&img, img.import_first + CLASSIC_MM_NEW_GESTALT));
	CHECK("its AppearanceLib pointers hold the third to seventh vectors, whose code is the five Appearance import stubs",
		classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_REG, 4)) == a.tvect_address - 64
		&& classic_get32(vec8 + 16) == classic_stub_address(&img, img.import_first + APP_REG)
		&& classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_STWB, 4)) == a.tvect_address - 56
		&& classic_get32(vec8 + 24) == classic_stub_address(&img, img.import_first + APP_STWB)
		&& classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_MBH, 4)) == a.tvect_address - 48
		&& classic_get32(vec8 + 32) == classic_stub_address(&img, img.import_first + APP_MBH)
		&& classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_ITIC, 4)) == a.tvect_address - 40
		&& classic_get32(vec8 + 40) == classic_stub_address(&img, img.import_first + APP_ITIC)
		&& classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_FRECT, 4)) == a.tvect_address - 32
		&& classic_get32(vec8 + 48) == classic_stub_address(&img, img.import_first + APP_FRECT));
	CHECK("its NavigationLib pointers hold the eighth to tenth vectors, whose code is the three Navigation import stubs",
		classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_NVER, 4)) == a.tvect_address - 24
		&& classic_get32(vec8 + 56) == classic_stub_address(&img, img.import_first + NAV_VER)
		&& classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_NOPT, 4)) == a.tvect_address - 16
		&& classic_get32(vec8 + 64) == classic_stub_address(&img, img.import_first + NAV_OPT)
		&& classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_NDISP, 4)) == a.tvect_address - 8
		&& classic_get32(vec8 + 72) == classic_stub_address(&img, img.import_first + NAV_DISP));
	{
		struct cfm_miss miss;
		uint32_t stub = 0;

		CHECK("an AppearanceLib import of RegisterAppearanceClient resolves to the image's import stub",
			resolve_import(&a, "AppearanceLib", "RegisterAppearanceClient", &stub, &miss)
			&& stub == classic_stub_address(&img, img.import_first + APP_REG));
		CHECK("and one of SetThemeWindowBackground to its own",
			resolve_import(&a, "AppearanceLib", "SetThemeWindowBackground", &stub, &miss)
			&& stub == classic_stub_address(&img, img.import_first + APP_STWB));
		CHECK("the same symbol under InterfaceLib is refused, naming it",
			!resolve_import(&a, "InterfaceLib", "RegisterAppearanceClient", &stub, &miss) && miss.reason == CFM_MISS_MARSHAL
			&& strcmp(miss.library, "InterfaceLib") == 0 && strcmp(miss.symbol, "RegisterAppearanceClient") == 0);
		CHECK("NewGestalt under AppearanceLib is refused",
			!resolve_import(&a, "AppearanceLib", "NewGestalt", &stub, &miss) && miss.reason == CFM_MISS_MARSHAL
			&& strcmp(miss.library, "AppearanceLib") == 0);
		CHECK("an AppearanceLib name that is not in the table is refused",
			!resolve_import(&a, "AppearanceLib", "GetThemeMetric", &stub, &miss) && miss.reason != CFM_MISS_NONE);
		CHECK("InterfaceLib's NewGestalt, CallUniversalProc, NewRoutineDescriptor and DisposeRoutineDescriptor resolve as before",
			resolve_import(&a, "InterfaceLib", "NewGestalt", &stub, &miss)
			&& stub == classic_stub_address(&img, img.import_first + CLASSIC_MM_NEW_GESTALT)
			&& resolve_import(&a, "InterfaceLib", "CallUniversalProc", &stub, &miss)
			&& stub == classic_stub_address(&img, img.import_first + CLASSIC_MM_CALL_UNIVERSAL_PROC)
			&& resolve_import(&a, "InterfaceLib", "NewRoutineDescriptor", &stub, &miss)
			&& stub == classic_stub_address(&img, img.import_first + CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR)
			&& resolve_import(&a, "InterfaceLib", "DisposeRoutineDescriptor", &stub, &miss)
			&& stub == classic_stub_address(&img, img.import_first + CLASSIC_MM_DISPOSE_ROUTINE_DESCRIPTOR));
	}
	classic_cfm68k_free(&app);
	classic_image_free(&img);
}

/* Renames the import library `from` of a container to `to`, no longer a name, and makes it weak or strong: the name is in the loader string
   table and the weak bit is 0x40 of the option byte at 20 of the library's entry (pef_loader.c reads both there) */
static int reimport(uint8_t *pef, size_t len, const char *from, const char *to, int weak)
{
	struct pef_container c;
	struct pef_loader l;
	struct pef_import_library lib;
	uint32_t i;

	if (strlen(to) > strlen(from) || pef_open(pef, len, &c) != PEF_OK || pef_loader_open(&c, &l) != PEF_OK)
		return 0;
	for (i = 0; pef_loader_library(&l, i, &lib) == PEF_OK; i++)
		if (strcmp(lib.name, from) == 0) {
			strcpy((char *)pef + (lib.name - (const char *)pef), to);
			pef[(size_t)(l.buf - pef) + PEF_LOADER_HEADER_SIZE + i * PEF_IMPORTED_LIBRARY_SIZE + 20] = weak ? 0x40 : 0;
			return 1;
		}
	return 0;
}

/* Loads the fixture with its NavigationLib imports (three symbols, none of them weak) moved to `library`, weak or strong. Returns the status;
   on success nav[] holds the three pointers the program would test and *cup CallUniversalProc's, and a the adapter that carved the vectors. */
static enum classic_status load_importing(const char *gen, const char *prebuilt, const char *library, int weak, uint32_t nav[3], uint32_t *cup,
	struct classic_cfm68k_adapter *a, struct classic_error *err)
{
	static struct app_fixture x;
	struct classic_image img;
	struct classic_host h;
	struct classic_cfm68k_app app;
	struct classic_options opt;
	enum classic_status st;

	app_fixture(&x, gen, prebuilt, BELOW_A5, BELOW_A5, 0, "rseg1.bin");
	CHECK("the fixture's NavigationLib import is renamed", reimport(x.rseg1, x.rseg1_len, "NavigationLib", library, weak));
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	x.host.next = 0x00400000u;
	opt = (struct classic_options){ .model = CLASSIC_MODEL_68030, .app_name = "CFM68K", .refnum = 2, .res = &x.seam };
	CHECK("an image for the renamed import builds", classic_build_image(&h, &opt, &img, err) == CLASSIC_OK);
	classic_cfm68k_host_init(a, &img, &h);
	st = classic_cfm68k_load(&img, &x.seam, &a->host, &app, err);
	if (st == CLASSIC_OK) {
		nav[0] = at32(&img, img.a5 + G_IMPORT_NVER);
		nav[1] = at32(&img, img.a5 + G_IMPORT_NOPT);
		nav[2] = at32(&img, img.a5 + G_IMPORT_NDISP);
		*cup = at32(&img, img.a5 + G_IMPORT_CUP);
	}
	classic_cfm68k_free(&app);
	classic_image_free(&img);
	return st;
}

/* A weak import of a library the classic image has nothing of is absent: the launch goes on and the program finds 0
   (kUnresolvedCFragSymbolAddress) where its symbols' addresses would be; a strong import of the same library is refused (GUESS C149).
   DragLib and StdCLib are libraries of the table (cfm_libmap.c) with no name in the import table, NoSuchLib is in neither. */
static void test_weak_library(const char *gen, const char *prebuilt)
{
	static const char *const absent[] = { "DragLib", "StdCLib", "NoSuchLib" };
	struct classic_cfm68k_adapter a;
	struct classic_error err;
	uint32_t nav[3], cup;
	char what[160];
	unsigned i;

	for (i = 0; i < sizeof absent / sizeof absent[0]; i++) {
		nav[0] = nav[1] = nav[2] = cup = 0xEEEEEEEEu;
		snprintf(what, sizeof what, "a program that weakly imports %s, which nothing serves, loads", absent[i]);
		CHECK(what, load_importing(gen, prebuilt, absent[i], 1, nav, &cup, &a, &err) == CLASSIC_OK);
		snprintf(what, sizeof what, "the three symbols of the absent %s are 0, though none of them is weak itself", absent[i]);
		CHECK(what, nav[0] == 0 && nav[1] == 0 && nav[2] == 0);
		snprintf(what, sizeof what, "beside the absent %s, the seven imports of the libraries that are here still get their vectors", absent[i]);
		CHECK(what, cup == a.tvect_address - 56);
		snprintf(what, sizeof what, "a strong import of %s is refused", absent[i]);
		CHECK(what, load_importing(gen, prebuilt, absent[i], 0, nav, &cup, &a, &err) == CLASSIC_ERR_RESOURCE);
		snprintf(what, sizeof what, "naming %s as the library that is missing, not one of its symbols", absent[i]);
		CHECK(what, strstr(err.message, absent[i]) && strstr(err.message, "imported library not found") && !strstr(err.message, "Nav"));
	}
	CHECK("a table library the image has nothing of is said to be absent on this host", load_importing(gen, prebuilt, "DragLib", 0, nav, &cup, &a,
		&err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "library \"DragLib\" is absent"));
	nav[0] = nav[1] = nav[2] = 0;
	CHECK("a weak import of a library that is here binds as a strong one does: NavigationLib's three get the last three vectors",
		load_importing(gen, prebuilt, "NavigationLib", 1, nav, &cup, &a, &err) == CLASSIC_OK && nav[0] == a.tvect_address - 24
		&& nav[1] == a.tvect_address - 16 && nav[2] == a.tvect_address - 8 && cup == a.tvect_address - 80);
}

static void test_vector_code(const char *gen, const char *prebuilt)
{
	struct classic_error err;

	CHECK("a main vector whose code is in the data section is refused",
		load_with_data_vector(gen, prebuilt, VEC_MAIN, &err) == CLASSIC_ERR_RESOURCE);
	CHECK("naming the main vector and its code address", strstr(err.message, "main vector's code address")
		&& strstr(err.message, "other than its data section"));
	CHECK("an init vector whose code is in the data section is refused (main is fine)",
		load_with_data_vector(gen, prebuilt, VEC_INIT, &err) == CLASSIC_ERR_RESOURCE);
	CHECK("naming the init vector", strstr(err.message, "init vector's code address") && !strstr(err.message, "main"));
}

int main(int argc, char **argv)
{
	if (argc != 3) {
		fprintf(stderr, "usage: check_cfm68k_load GENERATED_DIR PREBUILT_DIR\n");
		return 2;
	}
	prepare_on(CLASSIC_MODEL_68030, SIZE_32BIT, "68030, 32-bit");
	prepare_on(CLASSIC_MODEL_68020, 0, "68020, 24-bit");
	test_load(argv[1], argv[2]);
	test_vector_code(argv[1], argv[2]);
	test_weak_library(argv[1], argv[2]);
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
