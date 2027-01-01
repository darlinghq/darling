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

static inline int32_t cqn_long(const uint8_t *at)
{
	int32_t v;

	memcpy(&v, at, sizeof v);
	return v;
}

/* Darling's PixMap as the classic 50-byte one (CLASSIC_PIXMAP_SIZE, classic_grafport.h), big-endian, with guest addresses where Darling has pointers
   (0 for a pointer that has none): baseAddr at 0, rowBytes 4, bounds 6, pmVersion 14, packType 16, packSize 18, hRes 22, vRes 26, pixelType 30, pixelSize
   32, cmpCount 34, cmpSize 36, planeBytes (Darling's pixelFormat) 38, pmTable 42, pmReserved (pmExt) 46. The native record is CQN_PTR + 38 bytes, then two
   pointers */
static inline void cqn_pixmap_to_classic(const struct classic_glue_env *env, const uint8_t *n, uint8_t out[50])
{
	static const uint8_t shorts[] = { 0, 2, 4, 6, 8, 10, 12, 26, 28, 30, 32 };  /* native offsets past the base address: rowBytes, bounds, version ... cmpSize */
	static const uint8_t longs[] = { 14, 18, 22, 34 };                        /* packSize, hRes, vRes, pixelFormat */
	static const uint8_t short_at[] = { 4, 6, 8, 10, 12, 14, 16, 30, 32, 34, 36 }, long_at[] = { 18, 22, 26, 38 };
	unsigned i;

	memset(out, 0, 50);
	classic_put32(out, cqn_guest(env, cqn_pointer(n)));
	for (i = 0; i < sizeof shorts; i++)
		classic_put16(out + short_at[i], (uint16_t)cqn_short(n + CQN_PTR + shorts[i]));
	for (i = 0; i < sizeof longs; i++)
		classic_put32(out + long_at[i], (uint32_t)cqn_long(n + CQN_PTR + longs[i]));
	classic_put32(out + 42, cqn_guest(env, cqn_pointer(n + CQN_PTR + 38)));
	classic_put32(out + 46, cqn_guest(env, cqn_pointer(n + CQN_PTR + 38 + CQN_PTR)));
}

#endif
