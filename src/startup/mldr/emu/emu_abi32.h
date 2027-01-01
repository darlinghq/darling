#ifndef _MLDR_EMU_ABI32_H_
#define _MLDR_EMU_ABI32_H_

#include <fcntl.h>
#include <linux/sem.h>
#include <linux/shm.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/epoll.h>
#include <sys/resource.h>
#include <sys/statfs.h>
#include <sys/sysinfo.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <time.h>
#include "emu_host_abi.h"

// The Linux i386 ABI structures a 32-bit guest passes to and receives from the kernel, and their conversion
// to and from the host's. Layouts are those of the public kernel headers (asm/stat.h, linux/time.h,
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
struct i386_itimerspec {
	struct i386_timespec it_interval;
	struct i386_timespec it_value;
};
struct i386_timeval {
	int32_t tv_sec;
	int32_t tv_usec;
};
struct i386_itimerval {
	struct i386_timeval it_interval, it_value;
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
struct i386_stack_t {
	uint32_t ss_sp;
	int32_t ss_flags;
	uint32_t ss_size;
};
struct i386_rusage {
	struct i386_timeval ru_utime;
	struct i386_timeval ru_stime;
	int32_t ru_maxrss;
	int32_t ru_ixrss;
	int32_t ru_idrss;
	int32_t ru_isrss;
	int32_t ru_minflt;
	int32_t ru_majflt;
	int32_t ru_nswap;
	int32_t ru_inblock;
	int32_t ru_oublock;
	int32_t ru_msgsnd;
	int32_t ru_msgrcv;
	int32_t ru_nsignals;
	int32_t ru_nvcsw;
	int32_t ru_nivcsw;
};
struct i386_siginfo {
	int32_t si_signo, si_errno, si_code;
	int32_t sifields[29];
};
_Static_assert(sizeof(struct i386_timespec) == 8 && sizeof(struct i386_timeval) == 8 && sizeof(struct i386_iovec) == 8,
	"i386 time and iovec structures are 8 bytes");
_Static_assert(sizeof(struct i386_itimerspec) == 16 && sizeof(struct i386_itimerval) == 16, "i386 timer sizes");
_Static_assert(sizeof(struct i386_siginfo) == 128, "i386 siginfo_t is 128 bytes");
_Static_assert(sizeof(struct i386_sigaction) == 20, "i386 kernel sigaction is 20 bytes");
_Static_assert(sizeof(struct i386_stack_t) == 12, "i386 stack_t is 12 bytes");
_Static_assert(sizeof(struct i386_rusage) == 72, "i386 rusage is 72 bytes");

// The guest's struct msghdr (sendmsg, recvmsg): all fields 32 bits.
struct i386_msghdr {
	uint32_t msg_name;
	uint32_t msg_namelen;
	uint32_t msg_iov;
	uint32_t msg_iovlen;
	uint32_t msg_control;
	uint32_t msg_controllen;
	uint32_t msg_flags;
};
// The guest's control message header: the length counts it and the data, the data starts 12 bytes in and the
// next message at the next multiple of 4 (the host's header is 16 bytes and its alignment 8).
struct i386_cmsghdr {
	uint32_t cmsg_len;
	int32_t cmsg_level;
	int32_t cmsg_type;
};
_Static_assert(sizeof(struct i386_msghdr) == 28 && sizeof(struct i386_cmsghdr) == 12, "i386 msghdr and cmsghdr sizes");

struct __attribute__((packed)) i386_epoll_event {
	uint32_t events;
	uint64_t data;
};
_Static_assert(sizeof(struct i386_epoll_event) == 12 && offsetof(struct i386_epoll_event, data) == 4,
	"i386 epoll_event is 12 bytes");

struct i386_flock {
	int16_t l_type, l_whence;
	int32_t l_start, l_len, l_pid;
};
struct __attribute__((packed)) i386_flock64 {
	int16_t l_type, l_whence;
	int64_t l_start, l_len;
	int32_t l_pid;
};
struct i386_rlimit {
	uint32_t rlim_cur, rlim_max;
};
struct __attribute__((packed, aligned(4))) i386_statfs64 {
	uint32_t f_type, f_bsize;
	uint64_t f_blocks, f_bfree, f_bavail, f_files, f_ffree;
	int32_t  f_fsid[2];
	uint32_t f_namelen, f_frsize, f_flags, f_spare[4];
};
struct i386_sysinfo {
	int32_t  uptime;
	uint32_t loads[3];
	uint32_t totalram, freeram, sharedram, bufferram, totalswap, freeswap;
	uint16_t procs, pad;
	uint32_t totalhigh, freehigh, mem_unit;
	char     _f[8];
};
struct i386_ipc64_perm {
	int32_t  key;
	uint32_t uid;
	uint32_t gid;
	uint32_t cuid;
	uint32_t cgid;
	uint16_t mode;
	uint16_t pad1;
	uint16_t seq;
	uint16_t pad2;
	uint32_t unused1;
	uint32_t unused2;
};
struct i386_semid64_ds {
	struct i386_ipc64_perm sem_perm;
	uint32_t sem_otime;
	uint32_t sem_otime_high;
	uint32_t sem_ctime;
	uint32_t sem_ctime_high;
	uint32_t sem_nsems;
	uint32_t unused3;
	uint32_t unused4;
};
struct i386_shmid64_ds {
	struct i386_ipc64_perm shm_perm;
	uint32_t shm_segsz;
	uint32_t shm_atime;
	uint32_t shm_atime_high;
	uint32_t shm_dtime;
	uint32_t shm_dtime_high;
	uint32_t shm_ctime;
	uint32_t shm_ctime_high;
	int32_t  shm_cpid;
	int32_t  shm_lpid;
	uint32_t shm_nattch;
	uint32_t unused4;
	uint32_t unused5;
};
_Static_assert(sizeof(struct i386_flock) == 16 && sizeof(struct i386_flock64) == 24, "i386 flock sizes");
_Static_assert(sizeof(struct i386_rlimit) == 8, "i386 rlimit is 8 bytes");
_Static_assert(sizeof(struct i386_statfs64) == 84, "i386 statfs64 is 84 bytes");
_Static_assert(sizeof(struct i386_sysinfo) == 64 && offsetof(struct i386_sysinfo, totalhigh) == 44,
	"i386 sysinfo is 64 bytes");
_Static_assert(sizeof(struct i386_ipc64_perm) == 36, "i386 ipc64_perm is 36 bytes");
_Static_assert(sizeof(struct i386_semid64_ds) == 64 && offsetof(struct i386_semid64_ds, sem_otime) == 36,
	"i386 semid64_ds is 64 bytes");
_Static_assert(sizeof(struct i386_shmid64_ds) == 84 && offsetof(struct i386_shmid64_ds, shm_nattch) == 72,
	"i386 shmid64_ds is 84 bytes");

#define EMU_I386_IOV_MAX 1024

// The kernel truncates the times of stat64 to 32 bits; so does this.
void emu_stat_host_to_i386(const struct emu_host_kernel_stat* host, struct i386_stat64* guest);
void emu_rusage_host_to_i386(const struct rusage* host, struct i386_rusage* guest);
void emu_epoll_event_i386_to_host(const struct i386_epoll_event* guest, struct epoll_event* host);
void emu_epoll_event_host_to_i386(const struct epoll_event* host, struct i386_epoll_event* guest);
void emu_flock_i386_to_host(const struct i386_flock* guest, struct flock* host);
int emu_flock_host_to_i386(const struct flock* host, struct i386_flock* guest);
void emu_flock64_i386_to_host(const struct i386_flock64* guest, struct flock* host);
void emu_flock64_host_to_i386(const struct flock* host, struct i386_flock64* guest);
void emu_rlimit_i386_to_host(const struct i386_rlimit* guest, struct rlimit* host);
void emu_rlimit_host_to_i386(const struct rlimit* host, struct i386_rlimit* guest);
void emu_statfs_host_to_i386(const struct statfs* host, struct i386_statfs64* guest);
void emu_sysinfo_host_to_i386(const struct sysinfo* host, struct i386_sysinfo* guest);
void emu_siginfo_host_to_i386(const siginfo_t* host, struct i386_siginfo* guest);
void emu_semid64_i386_to_host(const struct i386_semid64_ds* guest, struct semid64_ds* host);
void emu_semid64_host_to_i386(const struct semid64_ds* host, struct i386_semid64_ds* guest);
// Only what IPC_SET takes: the owner and the mode.
void emu_shmid64_i386_to_host(const struct i386_shmid64_ds* guest, struct shmid64_ds* host);
void emu_shmid64_host_to_i386(const struct shmid64_ds* host, struct i386_shmid64_ds* guest);

// Times are signed 32-bit seconds on the guest: a value outside that range is -EOVERFLOW, as on a 32-bit kernel.
void emu_timespec_i386_to_host(const struct i386_timespec* guest, struct timespec* host);
int emu_timespec_host_to_i386(const struct timespec* host, struct i386_timespec* guest);
void emu_itimerspec_i386_to_host(const struct i386_itimerspec* guest, struct itimerspec* host);
int emu_itimerspec_host_to_i386(const struct itimerspec* host, struct i386_itimerspec* guest);
void emu_timeval_i386_to_host(const struct i386_timeval* guest, struct timeval* host);
int emu_timeval_host_to_i386(const struct timeval* host, struct i386_timeval* guest);
void emu_itimerval_i386_to_host(const struct i386_itimerval* guest, struct itimerval* host);
int emu_itimerval_host_to_i386(const struct itimerval* host, struct i386_itimerval* guest);

// n guest iovecs to host ones (-EINVAL beyond EMU_I386_IOV_MAX, -EFAULT for a buffer that crosses 4 GiB). Guest
// addresses are host addresses zero-extended; whether they are mapped is the kernel's to say when the iovec is used.
int emu_iovec_i386_to_host(const struct i386_iovec* guest, struct iovec* host, size_t count);

// Control messages (ancillary data of sendmsg and recvmsg) in the guest's layout to the host's and back. The
// data is copied as it is, which is right for everything but the timestamp messages (SO_TIMESTAMP, SO_TIMESTAMPNS,
// SO_TIMESTAMPING at SOL_SOCKET), whose data holds time_t: those are -EOPNOTSUPP in both directions. Both return
// the number of bytes written, or -errno (-EINVAL for a malformed message, -ENOMEM when the output is too small).
long emu_cmsg_i386_to_host(const void* guest, size_t guest_len, void* host, size_t host_cap);
// A message that does not fit in the guest's buffer, and every one after it, is dropped and *truncated is set (the
// caller reports MSG_CTRUNC); of an SCM_RIGHTS message as many whole descriptors as fit are kept, and the descriptors
// not delivered are closed, as the kernel does.
long emu_cmsg_host_to_i386(const void* host, size_t host_len, void* guest, size_t guest_cap, int* truncated);

#endif // _MLDR_EMU_ABI32_H_
