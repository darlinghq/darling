// SPDX-License-Identifier: GPL-3.0-only
// Directory iteration over Darwin getdirentries64 (64-bit inode ABI; LE directly on i386/arm64, BE translated in ppcg_host.c).
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "syscall.h"

/* Mirrors struct dirent in libc/include/dirent.h; checked by _Static_assert below. */
struct darwin_dirent {
	unsigned long long d_ino;
	unsigned long long d_seekoff;
	unsigned short d_reclen;
	unsigned short d_namlen;
	unsigned char d_type;
	char d_name[1024];
};

_Static_assert(sizeof(struct darwin_dirent) == 1048, "darwin dirent size");
_Static_assert(offsetof(struct darwin_dirent, d_ino) == 0, "d_ino");
_Static_assert(offsetof(struct darwin_dirent, d_seekoff) == 8, "d_seekoff");
_Static_assert(offsetof(struct darwin_dirent, d_reclen) == 16, "d_reclen");
_Static_assert(offsetof(struct darwin_dirent, d_namlen) == 18, "d_namlen");
_Static_assert(offsetof(struct darwin_dirent, d_type) == 20, "d_type");
_Static_assert(offsetof(struct darwin_dirent, d_name) == 21, "d_name");

struct __ls_DIR {
	int fd;
	off_t pos;
	size_t off;
	size_t len;
	struct darwin_dirent cur;
	char buf[8192];
};

struct __ls_DIR *opendir(const char *path)
{
	int fd = (int)syscall(SYS_open, path, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
	if (fd < 0) return 0;
	struct __ls_DIR *d = malloc(sizeof *d);
	if (!d) {
		int e = errno;
		close(fd);
		errno = e;
		return 0;
	}
	d->fd = fd;
	d->pos = 0;
	d->off = 0;
	d->len = 0;
	return d;
}

struct darwin_dirent *readdir(struct __ls_DIR *d)
{
	if (!d) {
		errno = EBADF;
		return 0;
	}
	for (;;) {
		while (d->off >= d->len) {
			long n = __syscall4(SYS_getdirentries64, d->fd, (long)d->buf, (long)sizeof d->buf, (long)&d->pos);
			if (n < 0) {
				errno = (int)-n;
				return 0;
			}
			if (n == 0) return 0;
			d->off = 0;
			d->len = (size_t)n;
		}
		size_t rem = d->len - d->off;
		if (rem < 21) {
			errno = EIO;
			d->off = d->len;
			return 0;
		}
		const char *p = d->buf + d->off;
		memcpy(&d->cur.d_ino, p, 8);
		memcpy(&d->cur.d_seekoff, p + 8, 8);
		memcpy(&d->cur.d_reclen, p + 16, 2);
		memcpy(&d->cur.d_namlen, p + 18, 2);
		memcpy(&d->cur.d_type, p + 20, 1);
		if (d->cur.d_reclen < 21 || d->cur.d_reclen > rem ||
		    d->cur.d_namlen >= sizeof d->cur.d_name ||
		    (size_t)21 + d->cur.d_namlen >= d->cur.d_reclen) {
			errno = EIO;
			d->off = d->len;
			return 0;
		}
		d->off += d->cur.d_reclen;
		if (d->cur.d_ino == 0) continue;
		memcpy(d->cur.d_name, p + 21, d->cur.d_namlen);
		d->cur.d_name[d->cur.d_namlen] = '\0';
		return &d->cur;
	}
}

void rewinddir(struct __ls_DIR *d)
{
	if (!d) return;
	/* Call lseek directly so 64-bit off_t is passed across two words/registers on 32-bit targets. */
	lseek(d->fd, 0, SEEK_SET);
	d->pos = 0;
	d->off = 0;
	d->len = 0;
}

int closedir(struct __ls_DIR *d)
{
	if (!d) {
		errno = EBADF;
		return -1;
	}
	int fd = d->fd;
	free(d);
	return close(fd);
}

int dirfd(struct __ls_DIR *d)
{
	if (!d) {
		errno = EINVAL;
		return -1;
	}
	return d->fd;
}
