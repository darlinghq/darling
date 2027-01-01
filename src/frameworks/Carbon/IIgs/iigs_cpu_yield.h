// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#ifndef IIGS_CPU_YIELD_H
#define IIGS_CPU_YIELD_H

/* A successful native trap can end a slice without charging guest cycles.
   The high bits of fault_address are private CPU state. */
#define IIGS_CPU_TRAP_YIELD 0x8000000u

#endif
