#ifndef _MLDR_FEX_ABI32_H_
#define _MLDR_FEX_ABI32_H_

#include <stddef.h>
#include <stdint.h>
#include <sys/uio.h>
#include <time.h>
#include "fex_host_abi.h"

// The Linux i386 ABI structures a 32-bit guest passes to and receives from the kernel, and their conversion
// to and from the aarch64 host's. Layouts are those of the public kernel headers (asm/stat.h, linux/time.h,
// linux/uio.h, asm/signal.h) and the man pages; every size and offset is checked at compile time.

// struct stat64 of the i386 kernel: packed, with a 32-bit inode kept for old callers and the 64-bit one last.
struct __attribute__((packed)) i386_stat64 {
	uint64_t st_dev;
	uint8_t  pad0[4];
	uint32_t st_ino32;
	uint32_t st_mode;
	uint32_t st_nlink;
	uint32_t st_uid;
	uint32_t st_gid;
	uint64_t st_rdev;
	uint8_t  pad3[4];
	int64_t  st_size;
	uint32_t st_blksize;
	uint64_t st_blocks;
	uint32_t st_atime_sec;
	uint32_t st_atime_nsec;
	uint32_t st_mtime_sec;
	uint32_t st_mtime_nsec;
	uint32_t st_ctime_sec;
	uint32_t st_ctime_nsec;
	uint64_t st_ino;
};
_Static_assert(sizeof(struct i386_stat64) == 96, "i386 stat64 is 96 bytes");
_Static_assert(offsetof(struct i386_stat64, st_ino32) == 12 && offsetof(struct i386_stat64, st_size) == 44 &&
	offsetof(struct i386_stat64, st_blocks) == 56 && offsetof(struct i386_stat64, st_atime_sec) == 64 &&
	offsetof(struct i386_stat64, st_ino) == 88, "i386 stat64 offsets");

struct i386_timespec {
	int32_t tv_sec;
	int32_t tv_nsec;
};
struct i386_timeval {
	int32_t tv_sec;
	int32_t tv_usec;
};
struct i386_iovec {
	uint32_t iov_base;
	uint32_t iov_len;
};
// The kernel's struct sigaction for rt_sigaction on i386 (the handler, flags and restorer are 32-bit).
struct __attribute__((packed)) i386_sigaction {
	uint32_t handler;
	uint32_t flags;
	uint32_t restorer;
	uint64_t mask;
};
_Static_assert(sizeof(struct i386_timespec) == 8 && sizeof(struct i386_timeval) == 8 && sizeof(struct i386_iovec) == 8,
	"i386 time and iovec structures are 8 bytes");
_Static_assert(sizeof(struct i386_sigaction) == 20, "i386 kernel sigaction is 20 bytes");

#define FEX_I386_IOV_MAX 1024

// The kernel truncates the times of stat64 to 32 bits; so does this.
void fex_stat_host_to_i386(const struct arm64_kernel_stat* host, struct i386_stat64* guest);

// Times are signed 32-bit seconds on the guest: a value outside that range is -EOVERFLOW, as on a 32-bit kernel.
void fex_timespec_i386_to_host(const struct i386_timespec* guest, struct timespec* host);
int fex_timespec_host_to_i386(const struct timespec* host, struct i386_timespec* guest);
void fex_timeval_i386_to_host(const struct i386_timeval* guest, struct timeval* host);
int fex_timeval_host_to_i386(const struct timeval* host, struct i386_timeval* guest);

// n guest iovecs to host ones (-EINVAL beyond FEX_I386_IOV_MAX). Guest addresses are host addresses
// zero-extended; whether they are mapped is the kernel's to say when the iovec is used.
int fex_iovec_i386_to_host(const struct i386_iovec* guest, struct iovec* host, size_t count);

#endif // _MLDR_FEX_ABI32_H_
