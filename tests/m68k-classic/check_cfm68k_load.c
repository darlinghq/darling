/* SPDX-License-Identifier: GPL-3.0-only */
/* The host adapter that prepares a CFM-68K container over a classic image (classic_cfm68k_load.h): cfm_prepare maps its
   sections through the image's host seam, below 16 MiB for a 24-bit image, and a PowerPC container is refused. The container is
   the byte-built one of tests/ppc-cfm/fixture_m68k.h (it has no imports, which the adapter does not resolve). */
#include "classic_cfm68k_load.h"
#include "classic_test.h"
#include "cfm_launch.h"

#include "fixture_m68k.h"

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

int main(void)
{
	prepare_on(CLASSIC_MODEL_68030, SIZE_32BIT, "68030, 32-bit");
	prepare_on(CLASSIC_MODEL_68020, 0, "68020, 24-bit");
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
