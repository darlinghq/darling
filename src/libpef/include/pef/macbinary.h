/* SPDX-License-Identifier: GPL-3.0-only */
/* The MacBinary unwrap shared by the host tools (pefcheck, pefimports) and LaunchCFMApp. */
#ifndef PEF_TOOLS_MACBINARY_H
#define PEF_TOOLS_MACBINARY_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* A MacBinary file wraps the data fork after a 128-byte header; anything starting with the PEF tag is
   taken as it is. Returns 0 if buf is neither; otherwise narrows buf and len to the PEF container. */
static inline int macbinary_unwrap(const uint8_t **buf, size_t *len)
{
	const uint8_t *b = *buf;
	size_t data;

	if (*len >= 8 && memcmp(b, "Joy!peff", 8) == 0)
		return 1;
	if (*len < 128 || b[0] != 0 || b[74] != 0 || b[82] != 0 || b[1] == 0 || b[1] > 63)
		return 0;
	data = ((size_t)b[83] << 24) | ((size_t)b[84] << 16) | ((size_t)b[85] << 8) | b[86];
	if (data > *len - 128)
		return 0;
	*buf = b + 128;
	*len = data;
	return 1;
}

#endif
