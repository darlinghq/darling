/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Darling's QuickDraw records as the host lays them out (QD.h packs them to 2 bytes, as the 68k did): pointers of the host's size and the host's byte
   order. In the 32-bit big-endian process that is the layout of the 68k and the PowerPC programs (a 14-byte BitMap, gdPMap at offset 22); in a 64-bit
   host the pointers are 8 bytes (an 18-byte BitMap, gdPMap at 34, gdRect at 54, the pixel map's rowBytes at 8) and the numbers are in the host's
   order. What a program sees of them is the classic layout, big-endian, with a guest address where there is a pointer. */
#ifndef CLASSIC_QD_NATIVE_H
#define CLASSIC_QD_NATIVE_H

#include <stdint.h>
#include <string.h>

#include "classic_be.h"
#include "classic_glue.h"

enum {
	CQN_PTR = sizeof(void *),
	CQN_BITMAP_SIZE = CQN_PTR + 10,  /* baseAddr, rowBytes, bounds */
	CQN_ROWBYTES = CQN_PTR,          /* in a BitMap and in a PixMap */
	CQN_GD_PMAP = 10 + 3 * CQN_PTR,  /* three shorts, the handles gdITable, a short, the handles gdSearchProc and gdCompProc, gdFlags */
	CQN_GD_RECT = 14 + 5 * CQN_PTR   /* after gdPMap, gdRefCon (4 bytes) and gdNextGD */
};

static inline void *cqn_pointer(const uint8_t *at)
{
	void *p;

	memcpy(&p, at, sizeof p);
	return p;
}

static inline int16_t cqn_short(const uint8_t *at)
{
	int16_t v;

	memcpy(&v, at, sizeof v);
	return v;
}

/* The guest address of a host pointer, 0 for one that has none (NULL, or outside what the guest reaches) */
static inline uint32_t cqn_guest(const struct classic_glue_env *env, const void *host)
{
	return host != NULL && cg_reaches(env, host, 1) ? cg_guest(env, host) : 0;
}

/* Darling's BitMap (CQN_BITMAP_SIZE bytes) as the classic one: 14 bytes, big-endian, the base address a guest address */
static inline void cqn_bitmap_to_classic(const struct classic_glue_env *env, const uint8_t *native, uint8_t out[14])
{
	unsigned i;

	classic_put32(out, cqn_guest(env, cqn_pointer(native)));
	classic_put16(out + 4, (uint16_t)cqn_short(native + CQN_ROWBYTES));
	for (i = 0; i < 4; i++)
		classic_put16(out + 6 + 2 * i, (uint16_t)cqn_short(native + CQN_ROWBYTES + 2 + 2 * i));
}

#endif
