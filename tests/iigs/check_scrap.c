// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Scrap Manager: text goes to Darling's clipboard and comes from it, and the other types keep their data
#include "classic_desk.h"

#define BYTES (DATA + 0x100)

static uint16_t put_text(uint16_t type, const char *text)
{
	memcpy(m.memory->ram + BYTES, text, strlen(text));
	TOOL(0x0c16, (uint32_t)strlen(text), type, BYTES);
	return tool_error;
}

static bool block_is(uint32_t handle, const char *text)
{
	uint32_t address, size;
	return iigs_guest_block(&qd, handle, &address, &size) && size == strlen(text) && !memcmp(m.memory->ram + address, text, size);
}

static bool scrap_is(uint16_t type, const char *text)
{
	uint32_t handle;
	CHECK(!iigs_mm_allocate(m.mm, 3, m.id, 0, 0, &handle));
	TOOL(0x0d16, handle, type);
	const bool good = !tool_error && block_is(handle, text) && TOOL(0x0f16, type) == strlen(text) && !tool_error;
	CHECK(!iigs_mm_dispose(m.mm, handle));
	return good;
}

/* What another program would do */
static void put_from_outside(const char *text)
{
	ScrapRef scrap;
	CHECK(ClearCurrentScrap() == noErr && GetCurrentScrap(&scrap) == noErr &&
		PutScrapFlavor(scrap, kScrapFlavorTypeText, kScrapFlavorMaskNone, (Size)strlen(text), text) == noErr);
}

int main(int count, char **names)
{
	open_desk(count > 1 && atoi(names[1]) == 640);
	check_rows(0x16, 17);
	CHECK(TOOL(0x0616) == 0 && TOOL(0x0416) == 0x0300);
	TOOL(0x0216);
	CHECK(TOOL(0x0616) == 0xffff);

	TOOL(0x0b16);
	CHECK(TOOL(0x0f16, 0) == 0 && tool_error == 0x1610);
	TOOL(0x0d16, 0, 1);
	CHECK(tool_error == 0x1610 && TOOL(0x0e16, 7) == 0 && tool_error == 0x1610);

	/* Data of one type is added up, and each type is by itself. */
	CHECK(!put_text(0, "one") && !put_text(0, " two") && !put_text(1, "picture") && !put_text(0x8abc, "own"));
	CHECK(scrap_is(0, "one two") && scrap_is(1, "picture") && scrap_is(0x8abc, "own"));
	ScrapRef scrap;
	char text[16];
	Size size = sizeof(text);
	CHECK(GetCurrentScrap(&scrap) == noErr && GetScrapFlavorData(scrap, kScrapFlavorTypeText, &size, text) == noErr && size == 7 &&
		!memcmp(text, "one two", 7));
	/* Other programs may ask for the text as Unicode. */
	size = sizeof(text);
	CHECK(GetScrapFlavorData(scrap, 'utf8', &size, text) == noErr && size == 7 && !memcmp(text, "one two", 7));
	TOOL(0x0c16, 0, 2, 0);
	CHECK(!tool_error);

	/* One handle for a type, with what there is now */
	const uint32_t handle = TOOL(0x0e16, 0), other = TOOL(0x0e16, 1);
	CHECK(handle && other && handle != other && block_is(handle, "one two") && block_is(other, "picture"));
	CHECK(!put_text(0, "!") && TOOL(0x0e16, 0) == handle && block_is(handle, "one two!"));
	/* The program has disposed of it. */
	CHECK(!iigs_mm_dispose(m.mm, handle) && block_is(TOOL(0x0e16, 0), "one two!"));

	/* The count changes with each change, of whomever, and only then. */
	const uint32_t changes = TOOL(0x1216);
	CHECK(TOOL(0x1216) == changes && scrap_is(0, "one two!") && TOOL(0x1216) == changes);
	TOOL(0x0b16);
	CHECK(TOOL(0x1216) == changes + 1 && TOOL(0x1216) == changes + 1);
	put_text(0, "new");
	CHECK(TOOL(0x1216) == changes + 2 && TOOL(0x1216) == changes + 2);
	put_from_outside("outside");
	CHECK(TOOL(0x1216) == changes + 3 && TOOL(0x1216) == changes + 3 && scrap_is(0, "outside"));
	CHECK(TOOL(0x0f16, 1) == 0 && tool_error == 0x1610);
	CHECK(!put_text(0, " more") && !put_text(1, "picture") && scrap_is(0, "outside more") && scrap_is(1, "picture"));
	size = sizeof(text);
	CHECK(GetCurrentScrap(&scrap) == noErr && GetScrapFlavorData(scrap, 'utf8', &size, text) == noErr && size == 12 &&
		!memcmp(text, "outside more", 12));
	/* Text that is there as Unicode only */
	CHECK(ClearCurrentScrap() == noErr && GetCurrentScrap(&scrap) == noErr &&
		PutScrapFlavor(scrap, 'utf8', kScrapFlavorMaskNone, 7, "unicode") == noErr && scrap_is(0, "unicode"));
	CHECK(!put_text(1, "picture") && scrap_is(0, "unicode") && !put_text(0, " more") && scrap_is(0, "unicode more") && scrap_is(1, "picture"));
	size = sizeof(text);
	CHECK(GetCurrentScrap(&scrap) == noErr && GetScrapFlavorData(scrap, 'utf8', &size, text) == noErr && size == 12 &&
		!memcmp(text, "unicode more", 12));
	put_from_outside("outside");

	/* On the disk, as far as the program can tell, until it uses the scrap */
	CHECK(TOOL(0x1316));
	for (unsigned i = 0; i < 3; ++i) {
		TOOL(0x0916);
		CHECK(!tool_error && !TOOL(0x1316));
		if (i == 0)
			TOOL(0x0a16);
		else if (i == 1)
			CHECK(scrap_is(0, "outside"));
		else
			put_text(0, "!");
		CHECK(TOOL(0x1316));
	}
	CHECK(scrap_is(0, "outside!"));

	/* The path is only kept. */
	const uint32_t path = TOOL(0x1016);
	CHECK(path && m.memory->ram[path] && TOOL(0x1016) == path);
	TOOL(0x1116, DATA);
	CHECK(TOOL(0x1016) == DATA);

	/* The scrap outlives the tool set. */
	TOOL(0x0316);
	CHECK(TOOL(0x0616) == 0 && !managers.scrap.copies);
	TOOL(0x0216);
	CHECK(scrap_is(0, "outside!"));
	TOOL(0x0316);
	close_desk();
	return 0;
}
