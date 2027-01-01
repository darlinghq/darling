// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The processor together with the beam of the screen, for programs that ask for an interrupt at a line of the super high-resolution screen
#ifndef IIGS_SCAN_H
#define IIGS_SCAN_H

#include "iigs_dispatch.h"
#include "iigs_hardware.h"

/* iigs_cpu_run, and between two instructions the program's routine for the interrupt of a line (vector $0A of SetVector), when the beam has
 * come to a line whose control byte asks for it. A routine that cannot be entered stops the processor as a trap does; the dispatcher's
 * result says why. Interrupts that the program turns on while it runs begin with the next call. */
enum iigs_stop iigs_scan_run(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, struct iigs_hardware *hardware, uint64_t cycles);

#endif
