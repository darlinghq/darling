/* Copyright (C) 2026 Lubos Dolezel */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "enrolled_bootstrap.h"
#include "loader.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

static int image(uint32_t magic, cpu_type_t cpu, uint32_t filetype, int seals)
{
	struct mach_header_64 header = {0};
	header.magic = magic;
	header.cputype = cpu;
	header.filetype = filetype;
	int fd = memfd_create("owned-bootstrap-fixture", MFD_CLOEXEC | MFD_ALLOW_SEALING);
	assert(fd >= 0);
	assert(write(fd, &header, sizeof(header)) == sizeof(header));
	if (seals)
		assert(fcntl(fd, F_ADD_SEALS, seals) == 0);
	return fd;
}

int main(void)
{
	assert(mldr_enrolled_path(MLDR_ENROLLED_APP_PREFIX "Owned App"));
	assert(mldr_enrolled_path(MLDR_ENROLLED_APP_PREFIX "Nested/Owned"));
	assert(!mldr_enrolled_path(MLDR_ENROLLED_APP_PREFIX));
	assert(!mldr_enrolled_path(MLDR_ENROLLED_APP_PREFIX "../Outside"));
	assert(!mldr_enrolled_path(MLDR_ENROLLED_APP_PREFIX "nested//Owned"));
	assert(!mldr_enrolled_path(MLDR_ENROLLED_APP_PREFIX "Owned\n"));
	assert(!mldr_enrolled_path("/Volumes/SystemRoot/bin/tool"));
	puts("PASS approved bundle label without host root or traversal");

#if defined(__x86_64__) || defined(__aarch64__)
	int full = F_SEAL_SEAL | F_SEAL_WRITE | F_SEAL_GROW | F_SEAL_SHRINK;
	int files[] = {
		image(MH_MAGIC_64, MLDR_NATIVE_CPU_TYPE64, MH_EXECUTE, full),
		image(MH_MAGIC_64, MLDR_NATIVE_CPU_TYPE64, MH_EXECUTE, 0),
		image(MH_MAGIC_64, MLDR_NATIVE_CPU_TYPE64, MH_EXECUTE, F_SEAL_WRITE),
		image(MH_CIGAM_64, MLDR_NATIVE_CPU_TYPE64, MH_EXECUTE, full),
		image(MH_MAGIC_64, CPU_TYPE_X86, MH_EXECUTE, full),
		image(MH_MAGIC_64, MLDR_NATIVE_CPU_TYPE64, MH_DYLINKER, full),
	};
	assert(lseek(files[0], 7, SEEK_SET) == 7);
	assert(mldr_enrolled_image(files[0]));
	assert(lseek(files[0], 0, SEEK_CUR) == 7);
	assert(!mldr_enrolled_image(-1));
	for (size_t i = 1; i < sizeof(files) / sizeof(files[0]); ++i)
		assert(!mldr_enrolled_image(files[i]));
	for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); ++i)
		close(files[i]);
	puts("PASS only a fully sealed native thin executable descriptor is accepted, without changing its offset");

	int sealed = image(MH_MAGIC_64, MLDR_NATIVE_CPU_TYPE64, MH_EXECUTE, full);
	assert(dup2(sealed, MLDR_ENROLLED_IMAGE_FD) == MLDR_ENROLLED_IMAGE_FD);
	assert(fcntl(MLDR_ENROLLED_IMAGE_FD, F_SETFD, 0) == 0);
	int low = fcntl(MLDR_ENROLLED_IMAGE_FD, F_DUPFD, MLDR_ENROLLED_IMAGE_FD + 1);
	int high = fcntl(MLDR_ENROLLED_IMAGE_FD, F_DUPFD, 256);
	assert(low > MLDR_ENROLLED_IMAGE_FD && high >= 256);
	assert(mldr_enrolled_isolate_descriptors());
	assert(fcntl(low, F_GETFD) == -1 && errno == EBADF);
	assert(fcntl(high, F_GETFD) == -1 && errno == EBADF);
	assert(fcntl(MLDR_ENROLLED_IMAGE_FD, F_GETFD) == FD_CLOEXEC);
	assert(mldr_enrolled_image(MLDR_ENROLLED_IMAGE_FD));
	close(MLDR_ENROLLED_IMAGE_FD);
	puts("PASS descriptor isolation closes inherited low and high descriptors and retains sealed fd 3 with FD_CLOEXEC");
#endif
	return 0;
}
