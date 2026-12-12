/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "header.h"
#include "xat.h"
#include <errno.h>
#include <string.h>
#include <sys/xattr.h>

#ifndef XATTR_MAXNAMELEN
#define XATTR_MAXNAMELEN 127
#endif

static int set_xattr(int fd, const char *name, const uint8_t *value, size_t size)
{
#ifdef __APPLE__
	return fsetxattr(fd, name, value, size, 0, 0);
#else
	return fsetxattr(fd, name, value, size, 0);
#endif
}

/* The public AAEntryXATBlob layout uses a total record size followed by a
 * NUL-terminated key and opaque bytes. AA01 stores that size little-endian. */
static int visit_xat(int fd, const uint8_t *bytes, size_t size, AAFlagSet flags)
{
	while (size) {
		if (size < 6)
			goto malformed;

		size_t length = (size_t)aa_read_le(bytes, 4);
		if (length < 6 || length > size)
			goto malformed;

		const uint8_t *name = bytes + 4;
		const uint8_t *end = memchr(name, 0, length - 4);
		if (!end || end == name || (size_t)(end - name) > XATTR_MAXNAMELEN)
			goto malformed;

		if (fd >= 0 && set_xattr(fd, (const char *)name, end + 1,
		    (size_t)(bytes + length - (end + 1))) < 0
		    && !(errno == EPERM && (flags & AA_FLAG_IGNORE_EPERM)))
			return -1;

		bytes += length;
		size -= length;
	}
	return 0;

malformed:
	errno = EBADMSG;
	return -1;
}

int aa_apply_xat(int fd, const uint8_t *bytes, size_t size, AAFlagSet flags)
{
	/* A malformed later record must not leave earlier attributes installed. */
	int result = visit_xat(-1, bytes, size, 0);
	if (result < 0 || fd < 0)
		return result;
	return visit_xat(fd, bytes, size, flags);
}
