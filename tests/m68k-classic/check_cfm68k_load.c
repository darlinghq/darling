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

#include "fixture_m68k.h"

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
#define NG_STUB 0x00DEAD00u
#define SEGLOADER_OFF 0u
#define INSTALL_OFF 0xC0u
#define SEGNO_UNIT 0x200000u
#define SEG1_MAIN_W 0x14u
#define SEG1_CB_W 0x100u
#define SEG1_GN_W 0x110u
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

/* the adapter's host with a stand-in for NewGestalt (found by lookup, answered by m68k_stub), which has no stub before task C5 */
static enum cfm_m68k_stub_status (*real_stub)(void *, const char *, const char *, uint32_t, const struct cfm_bridge_routine *, uint32_t *);

static enum cfm_m68k_stub_status ng_stub(void *ctx, const char *library, const char *symbol, uint32_t target,
	const struct cfm_bridge_routine *routine, uint32_t *stub)
{
	if (strcmp(symbol, "NewGestalt") == 0) {
		*stub = NG_STUB;
		return CFM_M68K_STUB_OK;
	}
	return real_stub(ctx, library, symbol, target, routine, stub);
}

static int ng_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	(void)ctx; (void)path;
	*address = NG_STUB;
	return strcmp(name, "NewGestalt") == 0;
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

	/* the original container imports CallUniversalProc, which the adapter answers with the image's import stub (C6-6), and NewGestalt, which has no
	   stub before C5: refused by its name (not found), with nothing left to free */
	app_fixture(&x, gen, prebuilt, BELOW_A5, BELOW_A5, 0, "rseg1.bin");
	x.host.next = 0x00400000u;
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	opt.res = &x.seam;
	CHECK("the image builds for the original container", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	classic_cfm68k_host_init(&a, &img, &h);
	memset(&app, 0xAA, sizeof app);
	CHECK("the container whose import has no stub is refused naming it", classic_cfm68k_load(&img, &x.seam, &a.host, &app, &err) == CLASSIC_ERR_RESOURCE
		&& strstr(err.message, "NewGestalt") && !strstr(err.message, "CallUniversalProc"));
	classic_cfm68k_free(&app);
	classic_image_free(&img);

	/* with a stand-in stub for NewGestalt the container loads, and CallUniversalProc's pointer holds a vector whose code is the image's stub */
	app_fixture(&x, gen, prebuilt, BELOW_A5, BELOW_A5, 0, "rseg1.bin");
	x.host.next = 0x00400000u;
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	opt.res = &x.seam;
	CHECK("the image builds again", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	classic_cfm68k_host_init(&a, &img, &h);
	real_stub = a.host.m68k_stub;
	a.host.m68k_stub = ng_stub;
	a.host.lookup = ng_lookup;
	CHECK("with a stub for NewGestalt the container loads", loads(&img, &x, &a, &app, &err));
	/* the adapter carves the vectors out of one page, in the order of the imports: CallUniversalProc's, then NewGestalt's */
	imp = classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_CUP, 4));
	vec8 = a.tvect_host - 16;
	CHECK("its CallUniversalProc pointer holds the first vector, whose code is the image's import stub and which has no A5 of its own",
		imp == a.tvect_address - 16 && classic_get32(vec8) == classic_stub_address(&img, img.import_first + CLASSIC_MM_CALL_UNIVERSAL_PROC)
		&& classic_get32(vec8 + 4) == 0);
	CHECK("its NewGestalt pointer holds the second vector, whose code is the stand-in",
		classic_get32(classic_image_at(&img, img.a5 + G_IMPORT_NG, 4)) == a.tvect_address - 8 && classic_get32(vec8 + 8) == NG_STUB);
	classic_cfm68k_free(&app);
	classic_image_free(&img);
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
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
