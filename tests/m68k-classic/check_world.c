/* SPDX-License-Identifier: GPL-3.0-only */
/* The A5 world, the stack, SIZE and the kind check, on a fixture resource map. */
#include "classic_be.h"
#include "classic_internal.h"
#include "classic_test.h"

int main(void)
{
	static struct fx x;
	struct classic_image img;
	struct classic_error err;
	const uint8_t *p;
	uint32_t a5_at;

	fx_init(&x);
	CHECK("build", build(&x, &img, &err) == CLASSIC_OK && x.host.warnings == 0);
	a5_at = (FBELOW + 3) & ~3u;
	CHECK("the world holds below, above and the alignment", img.world.length >= a5_at + 32 + FJT_LENGTH);
	CHECK("A5 is above the below-A5 globals, long aligned", img.a5 == img.world.address + a5_at && img.a5 % 4 == 0 && a5_at >= FBELOW);
	CHECK("the globals below A5 are writable and zero", (p = classic_image_at(&img, img.a5 - FBELOW, FBELOW)) && !memcmp(p, (uint8_t[FBELOW]){ 0 }, FBELOW));
	CHECK("the jump table is copied to 32(A5)", (p = classic_image_at(&img, img.a5 + 32, FJT_LENGTH)) && !memcmp(p, x.code0 + 16, FJT_LENGTH));
	CHECK("the application parameters are zero", (p = classic_image_at(&img, img.a5, 32)) && classic_get32(p) == 0 && classic_get32(p + 28) == 0);
	CHECK("the world ends where CODE 0 says", classic_image_at(&img, img.a5, 32 + FJT_LENGTH) != NULL);
	CHECK("execution starts in the first entry, past its offset word", img.pc == img.a5 + 32 + 2);
	CHECK("CurrentA5", classic_get32(classic_image_at(&img, 0x904, 4)) == img.a5);
	CHECK("CurJTOffset", classic_get16(classic_image_at(&img, 0x934, 2)) == 32);
	CHECK("a stack of 1 MiB", img.stack.length == 1024 * KB && img.a7 == img.stack.address + img.stack.length);
	CHECK("the heap's room is directly under the stack: the partition, then the headroom", img.heap.host != NULL
		&& img.heap.length == 384 * KB + CLASSIC_ZONE_HEADROOM && img.heap.address + img.heap.length == img.stack.address
		&& img.heap.host + img.heap.length == img.stack.host);
	CHECK("ApplLimit is the end of the partition part, under the stack", classic_get32(classic_image_at(&img, 0x130, 4)) == img.heap.address + 384 * KB
		&& img.heap.address + 384 * KB < img.stack.address);
	CHECK("the stack is mapped, and the A5 world follows it directly", classic_image_at(&img, img.a7 - 4, 4) != NULL
		&& img.world.address == img.a7 && classic_image_at(&img, img.a7, 1) == img.world.host);
	CHECK("CurStackBase is where the globals below A5 begin", classic_get32(classic_image_at(&img, 0x908, 4)) == img.a5 - FBELOW);
	CHECK("SIZE gives the partition", img.partition_size == 384 * KB && img.partition_min == 256 * KB && img.size_flags == SIZE_32BIT);
	CHECK("the supervisor starts with the mask clear", img.sr == 0x2000);
	classic_image_free(&img);

	fx_init(&x);
	x.host.fail_map = 4;  /* lowmem, stub page, spare block, then the heap's room with the stack and the world */
	CHECK("where the heap's room cannot be mapped, the stack and the world are mapped alone", build(&x, &img, &err) == CLASSIC_OK
		&& img.heap.length == 0 && img.heap.host == NULL);
	CHECK("and ApplLimit is the bottom of the stack", classic_get32(classic_image_at(&img, 0x130, 4)) == img.stack.address);
	classic_image_free(&img);

	fx_init(&x);
	x.opt.stack_size = 64 * KB;
	CHECK("a smaller stack", build(&x, &img, &err) == CLASSIC_OK && img.stack.length == 64 * KB);
	classic_image_free(&img);
	x.opt.stack_size = 0x1000;
	CHECK("a stack under a Mac Plus's is refused", build(&x, &img, &err) == CLASSIC_ERR_ARG);
	classic_image_free(&img);

	fx_init(&x);
	build_size(x.size, 0, 100 * KB, 50 * KB);
	x.host.start = 0x00400000u;  /* the regions of a 24-bit application are below 16 MiB */
	CHECK("a SIZE without is32BitCompatible builds, as a 24-bit application", build(&x, &img, &err) == CLASSIC_OK && img.addr24);
	CHECK("and warns, naming the flag", x.host.warnings == 1 && strstr(x.host.last_warning, "is32BitCompatible"));
	classic_image_free(&img);

	fx_init(&x);
	build_size(x.size0, SIZE_32BIT, 900 * KB, 700 * KB);
	res_add(&x.res, CLASSIC_RES_SIZE, 0, x.size0, 10);
	CHECK("SIZE 0 beats SIZE -1 for the preferred size; the minimum falls back to SIZE -1", build(&x, &img, &err) == CLASSIC_OK
		&& img.partition_size == 900 * KB && img.partition_min == 256 * KB);
	classic_image_free(&img);
	build_size(x.size1, SIZE_32BIT, 0, 111 * KB);
	res_add(&x.res, CLASSIC_RES_SIZE, 1, x.size1, 10);
	CHECK("SIZE 1 gives the minimum", build(&x, &img, &err) == CLASSIC_OK && img.partition_size == 900 * KB && img.partition_min == 111 * KB);
	classic_image_free(&img);

	fx_init(&x);
	res_remove(&x.res, CLASSIC_RES_SIZE, -1);
	x.host.start = 0x00400000u;
	CHECK("no SIZE builds, as a 24-bit application", build(&x, &img, &err) == CLASSIC_OK && img.addr24);
	CHECK("no SIZE gets the default partition of GUESS.tsv", img.partition_size == CLASSIC_DEFAULT_PARTITION && CLASSIC_DEFAULT_PARTITION == 512 * KB);
	CHECK("and a warning that says so", x.host.warnings == 1 && strstr(x.host.last_warning, "no SIZE"));
	classic_image_free(&img);

	fx_init(&x);
	res_set(&x.res, CLASSIC_RES_SIZE, -1, x.size, 6);
	CHECK("a short SIZE is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "SIZE"));
	classic_image_free(&img);

	/* a CFM-68K application: CODE 0 has the A5 world sizes and a one-entry jump table (RT Figure 9-4) */
	{
		const char *m68k[] = { "m68k" };
		uint32_t a5_at = (FBELOW + 3) & ~3u;

		fx_init(&x);
		classic_put32(x.code0 + 8, 8);
		res_add(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, m68k, 1));
		CHECK("a CFM-68K application builds from its CODE 0", build(&x, &img, &err) == CLASSIC_OK);
		CHECK("its world is the below-A5 globals and the above-A5 bytes", img.world.length >= a5_at + 32 + FJT_LENGTH && img.a5 == img.world.address + a5_at);
		CHECK("its jump table length reaches the end of the A5 world, not CODE 0's one entry", img.jt_offset == 32 && img.jt_length == FJT_LENGTH);
		classic_image_free(&img);
		res_remove(&x.res, CLASSIC_RES_CFRG, 0);
		CHECK("a CODE application keeps CODE 0's own jump table length", build(&x, &img, &err) == CLASSIC_OK && img.jt_length == 8);
		classic_image_free(&img);
		fx_init(&x);
		res_add(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, m68k, 1));
		x.opt.model = CLASSIC_MODEL_68010;
		CHECK("a CFM-68K application on a 68010 is refused, naming RT p. 3-10", build(&x, &img, &err) == CLASSIC_ERR_MODEL && strstr(err.message, "p. 3-10"));
		CHECK("and nothing was mapped", x.host.maps == 0);
		classic_image_free(&img);
		fx_init(&x);
		res_add(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, m68k, 1));
		res_remove(&x.res, CLASSIC_RES_CODE, 0);
		CHECK("a CFM-68K application without CODE 0 is refused, naming it", build(&x, &img, &err) == CLASSIC_ERR_NO_CODE && strstr(err.message, "CODE 0") && strstr(err.message, "CFM-68K"));
		classic_image_free(&img);
	}

	fx_init(&x);
	res_remove(&x.res, CLASSIC_RES_CODE, 0);
	CHECK("no CODE 0 is refused", build(&x, &img, &err) == CLASSIC_ERR_NO_CODE && strstr(err.message, "CODE 0"));
	CHECK("nothing was mapped", x.host.maps == 0);
	classic_image_free(&img);
	fx_init(&x);
	res_set(&x.res, CLASSIC_RES_CODE, 0, x.code0, 12);
	CHECK("a CODE 0 under its header is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE);
	classic_image_free(&img);
	fx_init(&x);
	classic_put32(x.code0, 32 + FJT_LENGTH + 8);
	classic_put32(x.code0 + 8, FJT_LENGTH + 8);
	CHECK("a jump table longer than the resource is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "fit"));
	classic_image_free(&img);
	fx_init(&x);
	classic_put32(x.code0 + 12, 30);
	CHECK("a jump table inside the application parameters is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE);
	classic_image_free(&img);
	fx_init(&x);
	classic_put32(x.code0, 32 + FJT_LENGTH - 8);
	CHECK("a jump table past the end of above-A5 is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE);
	classic_image_free(&img);
	fx_init(&x);
	classic_put32(x.code0 + 8, 0);
	CHECK("an empty jump table is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE);
	classic_image_free(&img);

	fx_init(&x);
	classic_put32(x.code0, 0x4000001u);
	CHECK("a 64 MiB A5 world is refused as corrupt", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && x.host.maps == 0);
	classic_image_free(&img);

	fx_init(&x);
	classic_put32(x.code0 + 4, 0x4000001u);
	CHECK("a 64 MiB below-A5 size is refused as corrupt", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && x.host.maps == 0);
	classic_image_free(&img);
	fx_init(&x);
	classic_put32(x.code0 + 8, 20);
	CHECK("a jump table that is not whole 8-byte entries is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "8-byte"));
	classic_image_free(&img);
	fx_init(&x);
	classic_put32(x.code0, 40);
	classic_put32(x.code0 + 12, 48);
	CHECK("a jump table offset past the end of above-A5 is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && x.host.maps == 0);
	classic_image_free(&img);
	fx_init(&x);
	classic_put32(x.code0, 33 + FJT_LENGTH);
	classic_put32(x.code0 + 12, 33);
	CHECK("an odd jump table offset is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "CurJTOffset"));
	classic_image_free(&img);
	fx_init(&x);
	classic_put32(x.code0, 0x8000 + FJT_LENGTH);
	classic_put32(x.code0 + 12, 0x8000);
	CHECK("an offset CurJTOffset cannot hold is refused", build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "CurJTOffset"));
	classic_image_free(&img);
	fx_init(&x);
	classic_put32(x.code0, 0x7FFE + FJT_LENGTH);
	classic_put32(x.code0 + 12, 0x7FFE);
	CHECK("the largest even offset a word holds is kept", build(&x, &img, &err) == CLASSIC_OK && classic_get16(classic_image_at(&img, 0x934, 2)) == 0x7FFE);
	classic_image_free(&img);

	fx_init(&x);
	x.host.fail_map = 4;  /* lowmem, stub page, spare block, the heap's room with the stack (refused), then the stack with the A5 world above it */
	x.host.at_top = 5;
	CHECK("a world that ends at the top of the guest is refused", build(&x, &img, &err) == CLASSIC_ERR_HOST && strstr(err.message, "very top"));
	classic_image_free(&img);

	fx_init(&x);
	build_size(x.size, SIZE_32BIT, 100 * KB, 200 * KB);
	CHECK("a preferred size under the minimum builds", build(&x, &img, &err) == CLASSIC_OK);
	CHECK("and warns", x.host.warnings == 1 && strstr(x.host.last_warning, "preferred"));
	classic_image_free(&img);
	fx_init(&x);
	build_size(x.size, SIZE_32BIT, 0, 0);
	CHECK("a preferred size of 0 warns", build(&x, &img, &err) == CLASSIC_OK && x.host.warnings == 1);
	classic_image_free(&img);
	fx_init(&x);
	build_size(x.size, SIZE_32BIT, 0xFFFFFFFFu, 100 * KB);
	CHECK("a SIZE preferred size over signed 32-bit Size is refused",
		build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "SIZE"));
	classic_image_free(&img);
	fx_init(&x);
	build_size(x.size, SIZE_32BIT, 100 * KB, 0x80000000u);
	CHECK("a SIZE minimum size over signed 32-bit Size is refused",
		build(&x, &img, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "SIZE"));
	classic_image_free(&img);

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
