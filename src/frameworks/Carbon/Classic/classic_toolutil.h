/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Toolbox Utilities that only the classic Toolbox has: _LongMul (0xA867), Pascal procedure LongMul(a, b: LongInt; VAR result: Int64Bit)
   (Inside Macintosh: More Macintosh Toolbox, Toolbox Utilities, "Fixed-Point Arithmetic": the product of two signed long integers as a signed 64-bit
   number). The arguments are on the stack, a pushed first, then b, then the address of the 8-byte result, which is on top above the return
   address; the trap pops the 12 bytes. Int64Bit is two longs, the high one first (big-endian, as everything in guest memory). The other utilities
   of the manager (DeltaPoint, SlopeFromAngle, AngleFromSlope) are QuickDraw's own and are served from there (trap-status.tsv). */
#ifndef CLASSIC_TOOLUTIL_H
#define CLASSIC_TOOLUTIL_H

#include <stdint.h>

#include "classic_glue.h"

/* Serves word 0xA867 on the registers and the stack and returns 1 (the stub has returned from the trap); returns 0 for any other word, leaving
   the registers alone. A NIL result address stores nothing. */
int classic_toolutil(const struct classic_glue_env *env, struct classic_regs *regs, uint16_t word);

#endif
