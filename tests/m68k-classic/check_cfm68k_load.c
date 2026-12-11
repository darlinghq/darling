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
#include "classic_test.h"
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

static uint8_t *slurp(const char *dir, const char *name, size_t *len)
{
	char path[512];
	FILE *f;
	uint8_t *b;
	long n;

	snprintf(path, sizeof path, "%s/%s", dir, name);
	f = fopen(path, "rb");
	if (!f || fseek(f, 0, SEEK_END) || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET)) {
		fprintf(stderr, "check_cfm68k_load: cannot read %s\n", path);
		exit(2);
	}
	b = malloc((size_t)n + 1);
	if (!b || fread(b, 1, (size_t)n, f) != (size_t)n)
		exit(2);
	fclose(f);
	*len = (size_t)n;
	return b;
}

struct app_fixture {
	struct fake_host host;
	struct fake_res res;
	struct classic_res seam;
	uint8_t code0[24], size[10], rseg0[0x38];
	uint8_t *cfrg, *rseg1, *seg1, *seg2;
	size_t cfrg_len, rseg0_len, rseg1_len, seg1_len, seg2_len, code0_len;
};

static void app_fixture(struct app_fixture *x, const char *gen, const char *prebuilt, uint32_t below_code0, uint32_t below_rseg0,
	uint32_t above_extra, const char *rseg1_file)
{
	size_t n;
	uint8_t *b;

	memset(x, 0, sizeof *x);
	b = slurp(prebuilt, "code0.bin", &n);
	memcpy(x->code0, b, sizeof x->code0);
	classic_put32(x->code0 + 4, below_code0);
	classic_put32(x->code0, classic_get32(x->code0) + above_extra);
	x->seg1 = slurp(prebuilt, "seg1.bin", &x->seg1_len);
	x->seg2 = slurp(prebuilt, "seg2.bin", &x->seg2_len);
	x->cfrg = slurp(gen, "cfrg.bin", &x->cfrg_len);
	b = slurp(gen, "rseg0.bin", &n);
	memcpy(x->rseg0, b, sizeof x->rseg0);
	classic_put32(x->rseg0 + 0x34, below_rseg0);
	x->rseg1 = slurp(gen, rseg1_file, &x->rseg1_len);
	build_size(x->size, SIZE_32BIT, 128 * KB, 128 * KB);
	res_add(&x->res, CLASSIC_RES_CODE, 0, x->code0, sizeof x->code0);
	res_add(&x->res, CLASSIC_RES_CODE, 1, x->seg1, (uint32_t)x->seg1_len);
	res_add(&x->res, CLASSIC_RES_CODE, 2, x->seg2, (uint32_t)x->seg2_len);
	res_add(&x->res, CLASSIC_RES_CFRG, 0, x->cfrg, (uint32_t)x->cfrg_len);
	res_add(&x->res, CLASSIC_RES_RSEG, 0, x->rseg0, sizeof x->rseg0);
	res_add(&x->res, CLASSIC_RES_RSEG, 1, x->rseg1, (uint32_t)x->rseg1_len);
	res_add(&x->res, CLASSIC_RES_SIZE, -1, x->size, 10);
	x->seam = fake_res_seam(&x->res);
}

static uint32_t at32(const struct classic_image *img, uint32_t address)
{
	const uint8_t *p = classic_image_at(img, address, 4);

	return p ? classic_get32(p) : 0xDEADBEEFu;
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
	cfm_fragment_free(&app.fragment);
	classic_image_free(&img);
	return st;
}

static void test_load(const char *gen, const char *prebuilt)
{
	static struct app_fixture x;
	struct classic_image img;
	struct classic_error err;
	struct classic_host h;
	struct classic_cfm68k_adapter a;
	struct classic_cfm68k_app app;
	struct classic_options opt;
	uint8_t jt_before[JT_ENTRY];
	uint32_t code, vec;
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
	cfm_fragment_free(&app.fragment);  /* a no-op for a fragment that never loaded: free(NULL) */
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
	cfm_fragment_free(&app.fragment);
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
	cfm_fragment_free(&app.fragment);
	classic_image_free(&img);

	/* the original container imports, which the adapter does not resolve (C5): refused naming that, nothing left to free */
	app_fixture(&x, gen, prebuilt, BELOW_A5, BELOW_A5, 0, "rseg1.bin");
	x.host.next = 0x00400000u;
	h = (struct classic_host){ &x.host, fake_map, fake_warn };
	opt.res = &x.seam;
	CHECK("the image builds for the original container", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	classic_cfm68k_host_init(&a, &img, &h);
	memset(&app, 0xAA, sizeof app);
	CHECK("the container with imports is refused", classic_cfm68k_load(&img, &x.seam, &a.host, &app, &err) == CLASSIC_ERR_RESOURCE
		&& strstr(err.message, "import"));
	cfm_fragment_free(&app.fragment);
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
