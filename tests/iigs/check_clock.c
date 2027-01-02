// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The tick count that a program sees, against a host whose clock goes on by any number of ticks between two looks

#include "iigs_clock.h"
#include "iigs_test.h"

int main(void)
{
	struct iigs_clock clock;
	iigs_clock_start(&clock, 1000);
	CHECK(clock.ticks == 1000);
	CHECK(!iigs_clock_blank(&clock, 1000) && clock.ticks == 1000); /* two blanks in a tick of the host */
	CHECK(!iigs_clock_blank(&clock, 1001) && clock.ticks == 1001);

	/* Three at once: one with each blank, and then it is level again. */
	CHECK(iigs_clock_blank(&clock, 1004) && clock.ticks == 1002);
	CHECK(iigs_clock_blank(&clock, 1004) && clock.ticks == 1003);
	CHECK(!iigs_clock_blank(&clock, 1004) && clock.ticks == 1004);
	CHECK(!iigs_clock_blank(&clock, 1004) && clock.ticks == 1004);

	/* A long pause of the host: no number is left out, and only some of the time is made up for. */
	unsigned blanks = 1;
	while (iigs_clock_blank(&clock, 100000)) {
		CHECK(clock.ticks == 1004 + blanks);
		++blanks;
	}
	CHECK(blanks == IIGS_CLOCK_BEHIND + 1 && clock.ticks == 1004 + blanks);
	uint64_t level = clock.ticks;
	CHECK(!iigs_clock_blank(&clock, 100000) && clock.ticks == level);
	CHECK(!iigs_clock_blank(&clock, 100001) && clock.ticks == level + 1);

	/* A call that took long */
	iigs_clock_follow(&clock, 100001);
	CHECK(clock.ticks == level + 1);
	iigs_clock_follow(&clock, 100501);
	CHECK(clock.ticks == level + 501);
	CHECK(!iigs_clock_blank(&clock, 100501) && clock.ticks == level + 501);

	/* The count never goes back or past a number, and never ahead of the host. */
	uint64_t host = 200000;
	uint32_t random = 1;
	iigs_clock_start(&clock, host);
	for (unsigned i = 0; i < 100000; ++i) {
		random = random * 1664525 + 1013904223;
		host += random >> 24 < 200 ? random >> 20 & 1 : random >> 20 & 7;
		uint64_t before = clock.ticks;
		bool behind = iigs_clock_blank(&clock, host);
		CHECK(clock.ticks == before || clock.ticks == before + 1);
		CHECK(clock.ticks + clock.lost <= host && host - clock.lost - clock.ticks <= IIGS_CLOCK_BEHIND);
		CHECK(behind == (clock.ticks + clock.lost < host));
	}
	puts("passed");
	return 0;
}
