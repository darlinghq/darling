/* SPDX-License-Identifier: GPL-3.0-only */
/* The MacBinary unwrap shared by the host tools (pefcheck, pefimports) and LaunchCFMApp. */
#ifndef PEF_TOOLS_MACBINARY_H
#define PEF_TOOLS_MACBINARY_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* A MacBinary file wraps the data fork after a 128-byte header and, when bytes 120-121 (big-endian) are nonzero,
   a secondary header of that length rounded up to a multiple of 128 (MacBinary II Standard, offset 120). Anything
   starting with the PEF tag is taken as it is. Returns 0 if buf is neither; otherwise narrows buf and len to the
   PEF container. MacBinary III (offset 102 "mBIN") lays out the data fork the same way. */
static inline int macbinary_unwrap(const uint8_t **buf, size_t *len)
{
	const uint8_t *b = *buf;
	size_t data, skip;

	if (*len >= 8 && memcmp(b, "Joy!peff", 8) == 0)
		return 1;
	if (*len < 128 || b[0] != 0 || b[74] != 0 || b[82] != 0 || b[1] == 0 || b[1] > 63)
		return 0;
	data = ((size_t)b[83] << 24) | ((size_t)b[84] << 16) | ((size_t)b[85] << 8) | b[86];
	skip = (((size_t)b[120] << 8 | b[121]) + 127) & ~(size_t)127;
	if (skip > *len - 128 || data > *len - 128 - skip)
		return 0;
	*buf = b + 128 + skip;
	*len = data;
	return 1;
}

/* The resource fork of a MacBinary file: it follows the data fork, which is padded to a multiple of 128 bytes, and its length is
   the four bytes at offset 87 (MacBinary II Standard). The start of the data fork is the one macbinary_unwrap found, so the
   offset follows whatever that skips. Returns 1 with *fork and *fork_len set; 0 if there is no fork (a bare container, a file
   that is not MacBinary, or a fork of length 0); -1 if the file ends inside the fork or its padding. */
static inline int macbinary_resource_fork(const uint8_t *buf, size_t len, const uint8_t **fork, size_t *fork_len)
{
	const uint8_t *data = buf;
	size_t data_len = len, size, padded, at;

	if (len >= 8 && memcmp(buf, "Joy!peff", 8) == 0)
		return 0;
	if (!macbinary_unwrap(&data, &data_len))
		return 0;
	size = ((size_t)buf[87] << 24) | ((size_t)buf[88] << 16) | ((size_t)buf[89] << 8) | buf[90];
	if (size == 0)
		return 0;
	padded = (data_len + 127) & ~(size_t)127;
	if (padded > len - (size_t)(data - buf))
		return -1;
	at = (size_t)(data - buf) + padded;
	if (size > len - at)
		return -1;
	*fork = buf + at;
	*fork_len = size;
	return 1;
}

#endif
