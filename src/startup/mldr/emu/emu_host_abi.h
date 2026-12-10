#ifndef _MLDR_EMU_HOST_ABI_H_
#define _MLDR_EMU_HOST_ABI_H_

#include <stdint.h>

// The host kernel's struct stat (what newfstatat and fstat write), shared by the x86_64 and i386 syscall
// translation. The fields have the same names on every host; their sizes and the padding differ.
#if defined(__aarch64__)
// asm-generic/stat.h
struct emu_host_kernel_stat {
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

_Static_assert(sizeof(struct emu_host_kernel_stat) == 128, "arm64 kernel_stat must be 128 bytes");
#elif defined(__x86_64__)
// arch/x86/include/uapi/asm/stat.h
struct emu_host_kernel_stat {
	uint64_t st_dev;
	uint64_t st_ino;
	uint64_t st_nlink;
	uint32_t st_mode;
	uint32_t st_uid;
	uint32_t st_gid;
	uint32_t __pad0;
	uint64_t st_rdev;
	int64_t  st_size;
	int64_t  st_blksize;
	int64_t  st_blocks;
	int64_t  st_atime_sec;
	uint64_t st_atime_nsec;
	int64_t  st_mtime_sec;
	uint64_t st_mtime_nsec;
	int64_t  st_ctime_sec;
	uint64_t st_ctime_nsec;
	int64_t  __unused[3];
};

_Static_assert(sizeof(struct emu_host_kernel_stat) == 144, "x86_64 kernel stat must be 144 bytes");
#else
#error "the kernel's struct stat of this host is missing"
#endif

#endif // _MLDR_EMU_HOST_ABI_H_
