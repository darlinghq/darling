#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "fex_abi32.h"
#include <errno.h>
#include <string.h>
#include <sys/time.h>

void fex_stat_host_to_i386(const struct arm64_kernel_stat* host, struct i386_stat64* guest)
{
	memset(guest, 0, sizeof(*guest));
	guest->st_dev = host->st_dev;
	guest->st_ino32 = (uint32_t)host->st_ino;
	guest->st_ino = host->st_ino;
	guest->st_mode = host->st_mode;
	guest->st_nlink = host->st_nlink;
	guest->st_uid = host->st_uid;
	guest->st_gid = host->st_gid;
	guest->st_rdev = host->st_rdev;
	guest->st_size = host->st_size;
	guest->st_blksize = (uint32_t)host->st_blksize;
	guest->st_blocks = (uint64_t)host->st_blocks;
	guest->st_atime_sec = (uint32_t)host->st_atime_sec;
	guest->st_atime_nsec = (uint32_t)host->st_atime_nsec;
	guest->st_mtime_sec = (uint32_t)host->st_mtime_sec;
	guest->st_mtime_nsec = (uint32_t)host->st_mtime_nsec;
	guest->st_ctime_sec = (uint32_t)host->st_ctime_sec;
	guest->st_ctime_nsec = (uint32_t)host->st_ctime_nsec;
}

static int fits_i32(int64_t v)
{
	return v >= INT32_MIN && v <= INT32_MAX;
}

void fex_timespec_i386_to_host(const struct i386_timespec* guest, struct timespec* host)
{
	host->tv_sec = guest->tv_sec;
	host->tv_nsec = guest->tv_nsec;
}

int fex_timespec_host_to_i386(const struct timespec* host, struct i386_timespec* guest)
{
	if (!fits_i32(host->tv_sec))
		return -EOVERFLOW;
	guest->tv_sec = (int32_t)host->tv_sec;
	guest->tv_nsec = (int32_t)host->tv_nsec;
	return 0;
}

void fex_timeval_i386_to_host(const struct i386_timeval* guest, struct timeval* host)
{
	host->tv_sec = guest->tv_sec;
	host->tv_usec = guest->tv_usec;
}

int fex_timeval_host_to_i386(const struct timeval* host, struct i386_timeval* guest)
{
	if (!fits_i32(host->tv_sec))
		return -EOVERFLOW;
	guest->tv_sec = (int32_t)host->tv_sec;
	guest->tv_usec = (int32_t)host->tv_usec;
	return 0;
}

int fex_iovec_i386_to_host(const struct i386_iovec* guest, struct iovec* host, size_t count)
{
	if (count > FEX_I386_IOV_MAX)
		return -EINVAL;
	for (size_t i = 0; i < count; i++) {
		host[i].iov_base = (void*)(uintptr_t)guest[i].iov_base;
		host[i].iov_len = guest[i].iov_len;
	}
	return 0;
}
