/* SPDX-License-Identifier: GPL-3.0-only */
/* The low-memory block: the documented initial values, at the addresses of the generated list. */
#include "classic_be.h"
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
	CHECK("CurApName is a Pascal string", lm[0x910] == 11 && !memcmp(lm + 0x911, "Fixture App", 11));
	CHECK("CurApRefNum", classic_get16(lm + 0x900) == 0xFFFD);
	CHECK("ROM85", classic_get16(lm + 0x28E) == 0x7FFF);
	CHECK("Ticks starts at 0", classic_get32(lm + 0x16A) == 0);
	CHECK("MemErr is noErr", classic_get16(lm + 0x220) == 0);
	CHECK("WindowList is empty", classic_get32(lm + 0x9D6) == 0);
	CHECK("an unlisted address stays 0", classic_get32(lm + 0x1FFC) == 0);

	img.a5 = 0x30001000u; img.stack_base = 0x30100000u; img.appl_limit = 0x30000000u;
	img.jt_offset = 32; img.identity = 0x31000400u;
	CHECK("init", classic_lowmem_init(&img, &opt, &err) == CLASSIC_OK);
	CHECK("CurrentA5", classic_get32(lm + 0x904) == 0x30001000u);
	CHECK("CurStackBase", classic_get32(lm + 0x908) == 0x30100000u);
	CHECK("ApplLimit", classic_get32(lm + 0x130) == 0x30000000u);
	CHECK("CurJTOffset", classic_get16(lm + 0x934) == 32);
	CHECK("ROMBase", classic_get32(lm + 0x2AE) == 0x31000400u);

	opt.app_name = "0123456789012345678901234567890";  /* 31 characters: the longest Mac file name */
	CHECK("a 31-character name is kept", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK && img.lowmem.host[0x910] == 31);
	opt.app_name = "01234567890123456789012345678901";
	CHECK("a 32-character name is refused", classic_build_image(&h, &opt, &img, &err) == CLASSIC_ERR_ARG && strstr(err.message, "31"));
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
	f.next = 0xFF0000u;  /* the block ends exactly at 16 MiB, so the stub page after it does not fit */
	CHECK("a 68000 takes a region that ends exactly at 16 MiB, not the next", classic_build_image(&h, &opt, &img, &err) == CLASSIC_ERR_HOST && strstr(err.message, "0x01000000"));
	opt.model = CLASSIC_MODEL_68020;
	f.next = 0x20000000u;
	CHECK("a 68020 takes regions above 16 MiB", classic_build_image(&h, &opt, &img, &err) == CLASSIC_OK);

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
