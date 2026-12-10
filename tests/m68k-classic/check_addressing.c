/* SPDX-License-Identifier: GPL-3.0-only */
/* The addressing mode of a 68K application (classic_addressing.h): the rule (GUESS A1) on the model, the SIZE resource and
   DARLING_M68K_ADDRESSING, and what it does to the image: a 24-bit application's regions all end below 16 MiB. */
#include "classic_addressing.h"
#include "classic_internal.h"
#include "classic_test.h"

static int mode(enum classic_model model, int has_size, uint16_t flags, const char *override, int *addr24)
{
	struct classic_error err;

	return classic_addressing_choose(model, has_size, flags, override, addr24, &err) == CLASSIC_OK;
}

#define SIZE_NOT_32BIT 0x0000

int main(void)
{
	int a;
	struct classic_error err;
	static struct fx x;
	struct classic_image img;

	/* the rule */
	CHECK("a 68030 application with is32BitCompatible is 32-bit", mode(CLASSIC_MODEL_68030, 1, SIZE_32BIT, NULL, &a) && !a);
	CHECK("a 68030 application without the flag is 24-bit", mode(CLASSIC_MODEL_68030, 1, SIZE_NOT_32BIT, NULL, &a) && a);
	CHECK("other SIZE flags do not make it 32-bit clean", mode(CLASSIC_MODEL_68040, 1, 0x7F7F, NULL, &a) && a);
	CHECK("a 68030 application with no SIZE resource is 24-bit", mode(CLASSIC_MODEL_68030, 0, 0, NULL, &a) && a);
	CHECK("a 68040 application with the flag is 32-bit", mode(CLASSIC_MODEL_68040, 1, SIZE_32BIT, NULL, &a) && !a);
	CHECK("a 68000 is 24-bit whatever the SIZE says", mode(CLASSIC_MODEL_68000, 1, SIZE_32BIT, NULL, &a) && a);
	CHECK("a 68010 is 24-bit whatever the SIZE says", mode(CLASSIC_MODEL_68010, 1, SIZE_32BIT, NULL, &a) && a);
	/* the override, in both directions */
	CHECK("24 overrides the flag", mode(CLASSIC_MODEL_68030, 1, SIZE_32BIT, "24", &a) && a);
	CHECK("32 overrides the missing flag", mode(CLASSIC_MODEL_68030, 1, SIZE_NOT_32BIT, "32", &a) && !a);
	CHECK("32 overrides a missing SIZE resource", mode(CLASSIC_MODEL_68030, 0, 0, "32", &a) && !a);
	CHECK("24 on a 68000 is what it is", mode(CLASSIC_MODEL_68000, 1, SIZE_32BIT, "24", &a) && a);
	CHECK("32 on a 68000 is refused (24 address lines)", !mode(CLASSIC_MODEL_68000, 1, SIZE_32BIT, "32", &a)
		&& classic_addressing_choose(CLASSIC_MODEL_68010, 1, SIZE_32BIT, "32", &a, &err) == CLASSIC_ERR_ARG
		&& strstr(err.message, "24 address lines"));
	CHECK("anything but 24 and 32 is refused", classic_addressing_choose(CLASSIC_MODEL_68030, 1, SIZE_32BIT, "16", &a, &err) == CLASSIC_ERR_ARG
		&& strstr(err.message, CLASSIC_ADDRESSING_ENV));
	CHECK("an empty value is refused", classic_addressing_choose(CLASSIC_MODEL_68030, 1, SIZE_32BIT, "", &a, &err) == CLASSIC_ERR_ARG);
	CHECK("so is 024", classic_addressing_choose(CLASSIC_MODEL_68030, 1, SIZE_32BIT, "024", &a, &err) == CLASSIC_ERR_ARG);

	/* the image: a 24-bit application's regions are below 16 MiB (the fake host maps at 0x00400000 on) */
	fx_init(&x);
	x.host.start = 0x00400000u;
	build_size(x.size, SIZE_NOT_32BIT, 384 * KB, 256 * KB);
	CHECK("a 24-bit 68030 application builds", build(&x, &img, &err) == CLASSIC_OK && img.addr24 && img.address_limit == 0x01000000ull);
	CHECK("its regions end below 16 MiB", (uint64_t)img.world.address + img.world.length <= 0x01000000ull
		&& (uint64_t)img.stack.address + img.stack.length <= 0x01000000ull);
	classic_image_free(&img);
	fx_init(&x);
	build_size(x.size, SIZE_NOT_32BIT, 384 * KB, 256 * KB);
	CHECK("a 24-bit application whose regions the host puts above 16 MiB is refused", build(&x, &img, &err) == CLASSIC_ERR_HOST
		&& strstr(err.message, "cannot reach"));
	classic_image_free(&img);
	fx_init(&x);
	CHECK("a 32-bit application's regions may be above 16 MiB", build(&x, &img, &err) == CLASSIC_OK && !img.addr24
		&& img.address_limit == 0x100000000ull);
	classic_image_free(&img);
	fx_init(&x);
	x.opt.addressing = "24";
	x.host.start = 0x00400000u;
	CHECK("the override puts a 32-bit clean application in 24-bit mode", build(&x, &img, &err) == CLASSIC_OK && img.addr24);
	classic_image_free(&img);
	fx_init(&x);
	x.opt.addressing = "bogus";
	CHECK("a bad override stops the build", build(&x, &img, &err) == CLASSIC_ERR_ARG);
	classic_image_free(&img);
	fx_init(&x);
	x.opt.model = CLASSIC_MODEL_68000;
	x.host.start = 0x00400000u;
	CHECK("a 68000 application is 24-bit", build(&x, &img, &err) == CLASSIC_OK && img.addr24);
	classic_image_free(&img);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
