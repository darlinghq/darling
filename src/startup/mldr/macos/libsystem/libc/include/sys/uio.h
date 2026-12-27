/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX sys/uio.h for the private libSystem, written clean-room from POSIX. */
#ifndef LS_SYS_UIO_H
#define LS_SYS_UIO_H

#include <sys/types.h>

struct iovec {
	void *iov_base;
	size_t iov_len;
};

__BEGIN_DECLS
ssize_t readv(int, const struct iovec *, int);
ssize_t writev(int, const struct iovec *, int);
__END_DECLS

#endif
