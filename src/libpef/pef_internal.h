/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEF_INTERNAL_H
#define PEF_INTERNAL_H

#include <stdint.h>

/* PEF fields are big-endian whatever the host is; read them a byte at a time. */
static inline uint16_t pef_be16(const uint8_t *p)
{
	return (uint16_t)((p[0] << 8) | p[1]);
}

static inline uint32_t pef_be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

#endif
