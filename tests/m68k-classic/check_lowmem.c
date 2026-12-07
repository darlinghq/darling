/* SPDX-License-Identifier: GPL-3.0-only */
/* The low-memory block and the host seam: where the block is mapped, and what the builder does when the host misbehaves. */
#include "classic_internal.h"
#include "classic_test.h"

static const struct classic_options OPT = { CLASSIC_MODEL_68030, "Fixture App", -3 };

int main(void)
{
	struct fake_host f = { 0 };
	struct classic_host h = fake_host_seam(&f);
	struct classic_image img;
	struct classic_error err;
	struct classic_options opt = OPT;
	uint8_t *lm;

	CHECK("build", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	CHECK("block is 64 KiB", img.lowmem.length == CLASSIC_LOWMEM_SIZE && img.lowmem.address == 0x20000000u);
	lm = classic_image_at(&img, 0, CLASSIC_LOWMEM_SIZE);
	CHECK("address 0 is the block", lm == img.lowmem.host);
	CHECK("the end of the block is the block", classic_image_at(&img, 0xFFFC, 4) == img.lowmem.host + 0xFFFC);
	CHECK("past the block is nothing", classic_image_at(&img, 0xFFFD, 4) == NULL);
	opt = OPT; opt.model = (enum classic_model)68025;
	CHECK("an unknown model is refused", classic_build_image(&h, &opt, &img, &err) == CLASSIC_ERR_ARG);
	opt = OPT; f.maps = 0; f.fail_map = 1;
	CHECK("a host that cannot map is reported", classic_build_image(&h, &opt, &img, &err) == CLASSIC_ERR_HOST);
	f.fail_map = 0; f.skew = 4;
	CHECK("a host that maps unaligned is reported", classic_build_image(&h, &opt, &img, &err) == CLASSIC_ERR_HOST && strstr(err.message, "unaligned"));
	f.skew = 0; f.next = 0xFFFF8000u;
	CHECK("a host that maps above 4 GiB is reported", classic_build_image(&h, &opt, &img, &err) == CLASSIC_ERR_HOST);
	f.next = 0x1000;
	CHECK("a host that maps inside the low-memory block is reported", classic_build_image(&h, &opt, &img, &err) == CLASSIC_ERR_HOST && strstr(err.message, "low-memory"));
	opt.model = CLASSIC_MODEL_68000;
	f.next = 0x20000000u;
	CHECK("a 68000 refuses a region above 16 MiB", classic_build_image(&h, &opt, &img, &err) == CLASSIC_ERR_HOST && strstr(err.message, "cannot reach"));
	f.next = 0x100000u;
	CHECK("a 68000 takes regions below 16 MiB", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	f.next = 0xFF0000u;
	CHECK("a 68000 takes a region that ends exactly at 16 MiB", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);
	opt.model = CLASSIC_MODEL_68020;
	f.next = 0x20000000u;
	CHECK("a 68020 takes regions above 16 MiB", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
