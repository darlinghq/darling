/* SPDX-License-Identifier: GPL-3.0-only */
/* Big-endian reads and writes of guest memory through a host pointer. The guest is a 68k, so every word,
   long and address in its memory is big-endian whatever the host is; nothing here relies on the host's
   byte order or alignment. */
#ifndef CLASSIC_BE_H
#define CLASSIC_BE_H

#include <stdint.h>

static inline uint16_t classic_get16(const uint8_t *p)
{
	return (uint16_t)((p[0] << 8) | p[1]);
}

static inline uint32_t classic_get32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static inline void classic_put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8);
	p[1] = (uint8_t)v;
}

static inline void classic_put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24);
	p[1] = (uint8_t)(v >> 16);
	p[2] = (uint8_t)(v >> 8);
	p[3] = (uint8_t)v;
}

#endif
