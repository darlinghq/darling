/* Copyright (C) 2026 Lubos Dolezel */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "enrolled_bootstrap.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "loader.h"

bool mldr_enrolled_path(const char* path)
{
	const size_t prefix = sizeof(MLDR_ENROLLED_APP_PREFIX) - 1;
	if (strncmp(path, MLDR_ENROLLED_APP_PREFIX, prefix) != 0 || strlen(path) >= PATH_MAX)
		return false;

	// The authenticated record supplies the path for argv and diagnostics.
	// The loader opens the executable only through the dedicated descriptor.
	const char* component = path + prefix;
	for (const unsigned char* p = (const unsigned char*) component; ; ++p) {
		if (*p == '/' || *p == '\0') {
			size_t length = (const char*) p - component;
			if (length == 0 || (length == 1 && component[0] == '.')
					|| (length == 2 && component[0] == '.' && component[1] == '.'))
				return false;
			if (*p == '\0')
				return true;
			component = (const char*) p + 1;
		} else if (*p < 32 || *p == 127) {
			return false;
		}
	}
}

bool mldr_enrolled_image(int fd)
{
#if defined(__x86_64__) || defined(__aarch64__)
	struct stat file;
	struct mach_header_64 header;
	const int required = F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE;
	int seals = fcntl(fd, F_GET_SEALS);
	return seals >= 0 && (seals & required) == required
		&& fstat(fd, &file) == 0 && S_ISREG(file.st_mode) && file.st_size >= (off_t) sizeof(header)
		&& pread(fd, &header, sizeof(header), 0) == sizeof(header)
		&& header.magic == MH_MAGIC_64 && header.cputype == MLDR_NATIVE_CPU_TYPE64 && header.filetype == MH_EXECUTE;
#else
	(void) fd;
	return false;
#endif
}

bool mldr_enrolled_isolate_descriptors(void)
{
#ifdef SYS_close_range
	return syscall(SYS_close_range, MLDR_ENROLLED_IMAGE_FD + 1U, UINT_MAX, 0U) == 0
		&& fcntl(MLDR_ENROLLED_IMAGE_FD, F_SETFD, FD_CLOEXEC) == 0;
#else
	errno = ENOSYS;
	return false;
#endif
}
