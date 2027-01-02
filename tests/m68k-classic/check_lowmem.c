/* SPDX-License-Identifier: GPL-3.0-only */
/* The low-memory block: the documented initial values, at the addresses of the generated list. */
#include "classic_internal.h"
#include "classic_test.h"

int main(void)
{
	static struct fx x;
	struct classic_image img;
	struct classic_error err;
	uint8_t *lm;

	fx_init(&x);
	CHECK("build", build(&x, &img, &err) == CLASSIC_OK);
	CHECK("block is 64 KiB at the host's address", img.lowmem.length == CLASSIC_LOWMEM_SIZE && img.lowmem.address == 0x20000000u);
	lm = classic_image_at(&img, 0, CLASSIC_LOWMEM_SIZE);
	CHECK("address 0 is the block", lm == img.lowmem.host);
	CHECK("the end of the block is the block", classic_image_at(&img, 0xFFFC, 4) == img.lowmem.host + 0xFFFC);
	CHECK("past the block is nothing", classic_image_at(&img, 0xFFFD, 4) == NULL);
	CHECK("CurApName is a Pascal string", lm[0x910] == 11 && !memcmp(lm + 0x911, "Fixture App", 11));
	CHECK("CurApRefNum", classic_get16(lm + 0x900) == 2);
	CHECK("CurrentA5", classic_get32(lm + 0x904) == img.a5);
	CHECK("CurStackBase", classic_get32(lm + 0x908) == img.stack_base);
	CHECK("ApplLimit", classic_get32(lm + 0x130) == img.appl_limit);
	CHECK("CurJTOffset", classic_get16(lm + 0x934) == img.jt_offset);
	CHECK("ROM85", classic_get16(lm + 0x28E) == 0x7FFF);
	/* Technical Note OV04: apps test only the high bit; set means the 64K ROM, clear means the 128K ROM or later. */
	CHECK("ROM85 high bit is clear: a 128K ROM or later", (classic_get16(lm + 0x28E) & 0x8000u) == 0);
	CHECK("ROM85 as a signed word is not negative", (int16_t)classic_get16(lm + 0x28E) >= 0);
	CHECK("Lo3Bytes is the 24-bit address mask", classic_get32(lm + 0x31A) == 0x00FFFFFFu);
	CHECK("ROMBase", classic_get32(lm + 0x2AE) == img.identity);
	CHECK("Ticks starts at 0", classic_get32(lm + 0x16A) == 0);
	CHECK("MemErr is noErr", classic_get16(lm + 0x220) == 0);
	CHECK("WindowList is empty", classic_get32(lm + 0x9D6) == 0);
	CHECK("SysEvtMask enables every event but key up", classic_get16(lm + 0x144) == 0xFFEF);
	CHECK("DoubleTime and CaretTime start at 32 ticks (GUESS C42, C43)", classic_get32(lm + 0x2F0) == 32 && classic_get32(lm + 0x2F4) == 32);
	CHECK("AppParmHandle is 0 until the segment loader sets it (check_segload.c)", classic_get32(lm + 0xAEC) == 0);
	CHECK("MMU32Bit says 32-bit addressing (GUESS C83)", lm[0xCB2] == 1);
	CHECK("PaintWhite starts TRUE (GUESS C44)", classic_get16(lm + 0x9DC) == 0xFFFF);
	CHECK("MonkeyLives starts as all ones, non-negative meaning no Monkey run (396146cc6)", classic_get16(lm + 0x100) == 0xFFFF);
	CHECK("MouseMask is all ones and MouseOffset 0, an identity (GUESS C44)", classic_get32(lm + 0x8D6) == 0xFFFFFFFFu && classic_get32(lm + 0x8DA) == 0);
	CHECK("the global timing variables are set (GUESS C176)", classic_get16(lm + 0xD00) == 4166 && classic_get16(lm + 0xD02) == 1000
		&& classic_get16(lm + 0xDA6) == 1000);
	CHECK("ScrVRes and ScrHRes are 72 dots per inch", classic_get16(lm + 0x102) == 72 && classic_get16(lm + 0x104) == 72);
	CHECK("an unlisted address stays 0", classic_get32(lm + 0x1FFC) == 0);
	CHECK("MinusOne is the Memory Manager's long constant -1", classic_get32(lm + 0xA06) == 0xFFFFFFFFu);
	CHECK("OneOne is the long constant $00010001", classic_get32(lm + 0xA02) == 0x00010001u);
	CHECK("SoundGlue starts as the unavailable sentinel (QUIRK C158)", classic_get32(lm + 0xAE8) == 0xFFFFFFFFu);
	/* SoundBase is the main sound buffer, in guest memory above low memory, silent; the alternate buffer is 0x5C00 below it (GUESS SD1) */
	{
		uint32_t base = classic_get32(lm + 0x266);
		uint8_t *b = classic_image_at(&img, base, 740), *alt = classic_image_at(&img, base - 0x5C00, 740);

		CHECK("SoundBase points to a main sound buffer of 370 words outside low memory", base >= CLASSIC_LOWMEM_SIZE && b != NULL);
		CHECK("the alternate sound buffer is 0x5C00 bytes below it", alt != NULL);
		CHECK("both buffers are silent: 0x80 in every sample byte", b && alt && b[0] == 0x80 && b[738] == 0x80 && alt[0] == 0x80);
		CHECK("a store through SoundBase leaves low memory alone", b && (b[0] = 0x12, classic_get16(lm + 0x28E) == 0x7FFF && classic_get16(lm + 0x106) == 0));
	}
	classic_image_free(&img);

	/* the globals of a PowerPC (PEF) process, in a block of its own */
	{
		static uint8_t block[CLASSIC_LOWMEM_SIZE];

		CHECK("a PEF process block is filled", classic_lowmem_fill_process(block, "Some App", 0x0123, &err) == CLASSIC_OK);
		CHECK("its CurApName is a Pascal string", block[0x910] == 8 && !memcmp(block + 0x911, "Some App", 8));
		CHECK("its CurApRefNum is the application's resource file reference number", classic_get16(block + 0x900) == 0x0123);
		CHECK("its ROM85 and SysEvtMask are those of an image", classic_get16(block + 0x28E) == 0x7FFF
			&& classic_get16(block + 0x144) == 0xFFEF);
		CHECK("its Lo3Bytes is the 24-bit address mask", classic_get32(block + 0x31A) == 0x00FFFFFFu);
		CHECK("its SdVolume is the full volume 7, not the 0 that 68k programs that mix sound by themselves take for a muted speaker (GUESS C65)",
			block[0x260] == 7);
		CHECK("its MMU32Bit says 32-bit addressing (GUESS C83)", block[0xCB2] == 1);
		CHECK("its PaintWhite and MouseMask are those of an image", classic_get16(block + 0x9DC) == 0xFFFF && classic_get32(block + 0x8D6) == 0xFFFFFFFFu
			&& classic_get32(block + 0x8DA) == 0);
		CHECK("its global timing variables are those of an image (GUESS C176)", classic_get16(block + 0xD00) == 4166
			&& classic_get16(block + 0xD02) == 1000 && classic_get16(block + 0xDA6) == 1000);
		CHECK("its ScrVRes and ScrHRes are 72 dots per inch", classic_get16(block + 0x102) == 72 && classic_get16(block + 0x104) == 72);
		CHECK("an unlisted address of it stays 0", classic_get32(block + 0x1FFC) == 0);
		CHECK("its MinusOne is the Memory Manager's long constant -1", classic_get32(block + 0xA06) == 0xFFFFFFFFu);
		CHECK("its OneOne is the long constant $00010001", classic_get32(block + 0xA02) == 0x00010001u);
		CHECK("its SoundGlue is the unavailable sentinel (QUIRK C158)", classic_get32(block + 0xAE8) == 0xFFFFFFFFu);
		CHECK("SoundBase of a PEF process is set to the main sound buffer", classic_lowmem_set_sound_base(block, 0x00A00000u, &err) == CLASSIC_OK
			&& classic_get32(block + 0x266) == 0x00A00000u);
		CHECK("a 32-character name of a PEF process is refused", classic_lowmem_fill_process(block,
			"01234567890123456789012345678901", 0, &err) == CLASSIC_ERR_ARG);
	}
	fx_init(&x);
	x.opt.app_name = "0123456789012345678901234567890";  /* 31 characters: the longest Mac file name */
	CHECK("a 31-character name is kept", build(&x, &img, &err) == CLASSIC_OK && img.lowmem.host[0x910] == 31);
	classic_image_free(&img);
	fx_init(&x);
	x.opt.app_name = "01234567890123456789012345678901";
	CHECK("a 32-character name is refused", build(&x, &img, &err) == CLASSIC_ERR_ARG && strstr(err.message, "31"));
	classic_image_free(&img);
	fx_init(&x);
	x.opt.app_name = "an application name that is longer than thirty-one";
	CHECK("a long name is refused", build(&x, &img, &err) == CLASSIC_ERR_ARG && strstr(err.message, "31"));
	classic_image_free(&img);
	fx_init(&x);
	x.opt.model = (enum classic_model)68025;
	CHECK("an unknown model is refused", build(&x, &img, &err) == CLASSIC_ERR_ARG);
	classic_image_free(&img);
	fx_init(&x);
	x.host.fail_map = 1;
	CHECK("a host that cannot map is reported", build(&x, &img, &err) == CLASSIC_ERR_HOST);
	classic_image_free(&img);
	fx_init(&x);
	x.host.skew = 4;
	CHECK("a host that maps unaligned is reported", build(&x, &img, &err) == CLASSIC_ERR_HOST && strstr(err.message, "unaligned"));
	classic_image_free(&img);
	fx_init(&x);
	x.host.start = 0xFFFF8000u;
	CHECK("a host that maps above 4 GiB is reported", build(&x, &img, &err) == CLASSIC_ERR_HOST);
	classic_image_free(&img);
	fx_init(&x);
	x.host.start = 0x1000;
	CHECK("a host that maps inside the low-memory block is reported", build(&x, &img, &err) == CLASSIC_ERR_HOST && strstr(err.message, "low-memory"));
	classic_image_free(&img);
	fx_init(&x);
	x.opt.model = CLASSIC_MODEL_68000;
	CHECK("a 68000 refuses a region above 16 MiB", build(&x, &img, &err) == CLASSIC_ERR_HOST && strstr(err.message, "cannot reach"));
	classic_image_free(&img);
	fx_init(&x);
	x.opt.model = CLASSIC_MODEL_68000;
	x.host.start = 0x100000u;
	CHECK("a 68000 takes regions below 16 MiB", build(&x, &img, &err) == CLASSIC_OK);
	classic_image_free(&img);
	fx_init(&x);
	x.opt.model = CLASSIC_MODEL_68000;
	x.host.start = 0xFF0000u;  /* the block ends exactly at 16 MiB, so the stub page after it does not fit */
	CHECK("a 68000 takes a region that ends exactly at 16 MiB, not the next", build(&x, &img, &err) == CLASSIC_ERR_HOST && strstr(err.message, "0x01000000"));
	classic_image_free(&img);

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
