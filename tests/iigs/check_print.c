// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Lubos Dolezel
//
// The print record of the Print Manager: PrDefault fills it and PrValidate checks it, without Print Manager being started
// (Toolbox Reference 1, chapter 15, and Technical Note 35)
#include "classic_desk.h"

static const uint8_t *record(uint32_t handle)
{
	uint32_t address, size;
	CHECK(iigs_guest_block(&qd, handle, &address, &size));
	return m.memory->ram + address;
}

static unsigned word(const uint8_t *bytes, unsigned at)
{
	return iigs_read(bytes + at, 2);
}

int main(int count, char **names)
{
	open_desk(count > 1 && atoi(names[1]) == 640);

	uint32_t handle, small;
	CHECK(!iigs_mm_allocate(m.mm, 140, m.id, 0, 0, &handle) && !iigs_mm_allocate(m.mm, 100, m.id, 0, 0, &small));
	memset((uint8_t *)record(handle), 0x55, 140);
	TOOL(0x0913, handle);
	CHECK(!tool_error);
	const uint8_t *bytes = record(handle);
	/* An ImageWriter, with the page inside the paper and one copy of all pages */
	CHECK(word(bytes, 2) == 1 && word(bytes, 4) == 36 && word(bytes, 6) == 80);
	CHECK(word(bytes, 8) == 0 && word(bytes, 10) == 0 && word(bytes, 12) == 360 && word(bytes, 14) == 640);
	CHECK((int16_t)word(bytes, 16) == -18 && (int16_t)word(bytes, 18) == -20 && word(bytes, 20) == 378 && word(bytes, 22) == 660);
	CHECK(word(bytes, 36) == 960 && word(bytes, 80) == 1 && word(bytes, 82) == 999 && word(bytes, 84) == 1 && bytes[86] == 128);
	CHECK(!bytes[139]);

	/* A record of this driver stays as it is; one of another is filled anew. */
	memcpy((uint8_t *)bytes + 84, "\003\000", 2);
	CHECK(TOOL(0x0a13, handle) == 0 && !tool_error && word(record(handle), 84) == 3);
	memset((uint8_t *)record(handle) + 2, 0, 2);
	CHECK(TOOL(0x0a13, handle) == 0xffff && word(record(handle), 2) == 1 && word(record(handle), 84) == 1);

	/* A handle that is too small, or none, is left alone. */
	memset((uint8_t *)record(small), 0x55, 100);
	TOOL(0x0913, small);
	CHECK(!tool_error && record(small)[0] == 0x55 && record(small)[99] == 0x55);
	CHECK(TOOL(0x0a13, small) == 0 && record(small)[0] == 0x55);
	TOOL(0x0913, 0);
	CHECK(!tool_error);

	CHECK(!iigs_mm_dispose(m.mm, handle) && !iigs_mm_dispose(m.mm, small));
	close_desk();
	return 0;
}
