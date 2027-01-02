// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The tick count of the machine. The interrupt of the vertical blank adds one to it (Toolbox Reference 1, page 7-48), and that interrupt comes
// between two instructions of the program. So a program that looks often enough sees every number, and there are programs that wait for one
// of them, though the same page advises against it. The clock of the host goes on while the program does not run.
#ifndef IIGS_CLOCK_H
#define IIGS_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

struct iigs_clock {
	uint64_t ticks; /* what the program sees */
	uint64_t lost;  /* the ticks of the host less those of the machine that it will never have */
};

/* As many ticks are made up for when the program could not run. After a longer pause the count goes on from where it was. */
enum { IIGS_CLOCK_BEHIND = 60 };

/* The functions take the ticks of the host. */
void iigs_clock_start(struct iigs_clock *clock, uint64_t host);
/* For every blank: the count goes on by one, if the host's has. True while it is behind, and then the next blank is to come sooner. */
bool iigs_clock_blank(struct iigs_clock *clock, uint64_t host);
/* After a call in which the machine would have had many blanks, such as one that waits for the user: the count has gone on meanwhile. */
void iigs_clock_follow(struct iigs_clock *clock, uint64_t host);

#endif
