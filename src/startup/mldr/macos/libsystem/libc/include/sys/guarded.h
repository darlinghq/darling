/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin sys/guarded.h for the private libSystem, written clean-room from public guarded-fd ABI constants. */
#ifndef LS_SYS_GUARDED_H
#define LS_SYS_GUARDED_H

#include <sys/cdefs.h>
#include <sys/types.h>

typedef uint64_t guardid_t;

#define GUARD_CLOSE      (1u << 0)
#define GUARD_DUP        (1u << 1)
#define GUARD_SOCKET_IPC (1u << 2)
#define GUARD_FILEPORT   (1u << 3)

__BEGIN_DECLS
int guarded_open_np(const char *path, const guardid_t *guard,
	unsigned int guardflags, int flags, ...);
int guarded_kqueue_np(const guardid_t *guard, unsigned int guardflags);
int guarded_close_np(int fd, const guardid_t *guard);
__END_DECLS

#endif
