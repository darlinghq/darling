// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_clock.h"

void iigs_clock_start(struct iigs_clock *clock, uint64_t host)
{
	*clock = (struct iigs_clock){.ticks = host};
}

bool iigs_clock_blank(struct iigs_clock *clock, uint64_t host)
{
	if (host <= clock->ticks + clock->lost)
		return false;
	++clock->ticks;
	uint64_t behind = host - clock->lost - clock->ticks;
	if (behind > IIGS_CLOCK_BEHIND)
		clock->lost += behind - IIGS_CLOCK_BEHIND;
	return behind;
}

void iigs_clock_follow(struct iigs_clock *clock, uint64_t host)
{
	if (host > clock->ticks + clock->lost)
		clock->ticks = host - clock->lost;
}
