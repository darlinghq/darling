/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Says whether memory was written since the last look, without comparing it: the kernel's asynchronous userfaultfd
// write protection (Linux 6.7) lets the first write to a page through by itself and records it, and PAGEMAP_SCAN reads
// that record and protects the written pages again in one step. It works whatever made the write (guest code, host
// libraries, the kernel) and raises no signal.

#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <linux/fs.h>
#include <linux/userfaultfd.h>

#include "write_watch.h"

#if defined(SYS_userfaultfd) && defined(PM_SCAN_WP_MATCHING) && defined(UFFD_FEATURE_WP_ASYNC)

#ifndef UFFD_USER_MODE_ONLY
#define UFFD_USER_MODE_ONLY 1
#endif

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_uffd = -1, g_pagemap = -1;
static pid_t g_owner;
static int g_unsupported;

// Whether the descriptor is still the file it was opened as: the program may have closed the number and opened its own
static int still_is(int fd, const char* prefix)
{
	char link[64], target[64];

	snprintf(link, sizeof(link), "/proc/self/fd/%d", fd);
	ssize_t length = readlink(link, target, sizeof(target) - 1);
	if (length < 0)
		return 0;
	target[length] = 0;
	return strncmp(target, prefix, strlen(prefix)) == 0;
}

// Both descriptors name the address space they were opened in: a fork's child opens its own
static void forget(void)
{
	if (g_uffd >= 0 && still_is(g_uffd, "anon_inode:[userfaultfd]"))
		close(g_uffd);
	if (g_pagemap >= 0 && still_is(g_pagemap, "/proc/"))
		close(g_pagemap);
	g_uffd = g_pagemap = -1;
}

static int start(void)
{
	struct uffdio_api api = { .api = UFFD_API, .features = UFFD_FEATURE_WP_ASYNC | UFFD_FEATURE_WP_UNPOPULATED };
	int fd = (int) syscall(SYS_userfaultfd, O_CLOEXEC | UFFD_USER_MODE_ONLY);

	if (fd < 0)
		return 0;
	if (ioctl(fd, UFFDIO_API, &api) != 0)
	{
		close(fd);
		return 0;
	}
	g_uffd = __mldr_hide_fd(fd);
	fd = open("/proc/self/pagemap", O_RDONLY | O_CLOEXEC);
	if (fd >= 0)
		g_pagemap = __mldr_hide_fd(fd);
	return g_uffd >= 0 && g_pagemap >= 0;
}

// 1 if any page of [from, to) was written since the last scan, 0 if none, -1 if the range is not all watched
static int scan(uintptr_t from, uintptr_t to)
{
	int written = 0;

	while (from < to)
	{
		struct page_region regions[16];
		struct pm_scan_arg arg = {
			.size = sizeof(arg),
			.flags = PM_SCAN_WP_MATCHING | PM_SCAN_CHECK_WPASYNC,
			.start = from,
			.end = to,
			.vec = (uintptr_t) regions,
			.vec_len = sizeof(regions) / sizeof(regions[0]),
			.category_mask = PAGE_IS_WRITTEN,
			.return_mask = PAGE_IS_WRITTEN,
		};
		int count = ioctl(g_pagemap, PAGEMAP_SCAN, &arg);

		if (count < 0)
			return -1;
		if (count > 0)
			written = 1;
		if (arg.walk_end <= from)
			return -1;
		from = arg.walk_end;
	}
	return written;
}

static int written_locked(uintptr_t from, uintptr_t to)
{
	if (g_owner != getpid())
	{
		forget();
		g_owner = getpid();
	}
	if (g_uffd < 0 && !start())
	{
		forget();
		g_unsupported = 1;
		return -1;
	}

	int written = scan(from, to);
	if (written >= 0)
		return written;

	// not watched yet: a new range, or new memory mapped where a watched one was
	struct uffdio_register watch = { .range = { .start = from, .len = to - from }, .mode = UFFDIO_REGISTER_MODE_WP };
	if (ioctl(g_uffd, UFFDIO_REGISTER, &watch) != 0 || scan(from, to) < 0)
	{
		forget(); // the next call starts afresh
		return -1;
	}
	return 1;
}

int __mldr_memory_written(const void* address, size_t length)
{
	const uintptr_t page = (uintptr_t) sysconf(_SC_PAGESIZE);
	const uintptr_t from = (uintptr_t) address & ~(page - 1);
	const uintptr_t to = ((uintptr_t) address + length + page - 1) & ~(page - 1);
	int written;

	if (length == 0 || to <= from || g_unsupported)
		return -1;
	// a fork's child may have the lock of a thread it does not have
	if (pthread_mutex_trylock(&g_lock) != 0)
		return -1;
	written = written_locked(from, to);
	pthread_mutex_unlock(&g_lock);
	return written;
}

#else

int __mldr_memory_written(const void* address, size_t length)
{
	(void) address;
	(void) length;
	return -1;
}

#endif
