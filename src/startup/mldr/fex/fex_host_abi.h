#ifndef _MLDR_FEX_HOST_ABI_H_
#define _MLDR_FEX_HOST_ABI_H_

#include <stdint.h>

// The aarch64 Linux kernel's struct stat (what newfstatat and fstat write), shared by the x86_64 and i386
// syscall translation.
struct arm64_kernel_stat {
	uint64_t st_dev;
	uint64_t st_ino;
	uint32_t st_mode;
	uint32_t st_nlink;
	uint32_t st_uid;
	uint32_t st_gid;
	uint64_t st_rdev;
	uint64_t __pad1;
	int64_t  st_size;
	int32_t  st_blksize;
	int32_t  __pad2;
	int64_t  st_blocks;
	int64_t  st_atime_sec;
	uint64_t st_atime_nsec;
	int64_t  st_mtime_sec;
	uint64_t st_mtime_nsec;
	int64_t  st_ctime_sec;
	uint64_t st_ctime_nsec;
	uint32_t __unused4;
	uint32_t __unused5;
};

_Static_assert(sizeof(struct arm64_kernel_stat) == 128, "arm64 kernel_stat must be 128 bytes");

#endif // _MLDR_FEX_HOST_ABI_H_
