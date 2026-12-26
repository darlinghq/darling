/* SPDX-License-Identifier: GPL-3.0-only */
/* Included by libsystem_bsd.c after its declarations (-DIMPORT_PTRS): every import is called through a bound data pointer,
 * as in sys_ppc.h, with the pointer's type taken from the declaration. */
#define IMP(name) static __typeof__(name) *volatile name##_imp = name
IMP(read); IMP(write); IMP(pread); IMP(pwrite); IMP(open); IMP(openat); IMP(close); IMP(lseek);
IMP(fstat); IMP(stat); IMP(lstat); IMP(mmap); IMP(munmap); IMP(mprotect);
IMP(getppid); IMP(getpid); IMP(getuid); IMP(geteuid); IMP(getgid); IMP(getegid);
IMP(dup); IMP(dup2); IMP(pipe); IMP(fcntl); IMP(ioctl); IMP(unlink); IMP(access); IMP(chdir); IMP(getcwd);
IMP(gettimeofday); IMP(sched_yield); IMP(kill); IMP(nanosleep); IMP(__error); IMP(exit);
#define read read_imp
#define write write_imp
#define pread pread_imp
#define pwrite pwrite_imp
#define open open_imp
#define openat openat_imp
#define close close_imp
#define lseek lseek_imp
#define fstat fstat_imp
#define stat stat_imp
#define lstat lstat_imp
#define mmap mmap_imp
#define munmap munmap_imp
#define mprotect mprotect_imp
#define getppid getppid_imp
#define getpid getpid_imp
#define getuid getuid_imp
#define geteuid geteuid_imp
#define getgid getgid_imp
#define getegid getegid_imp
#define dup dup_imp
#define dup2 dup2_imp
#define pipe pipe_imp
#define fcntl fcntl_imp
#define ioctl ioctl_imp
#define unlink unlink_imp
#define access access_imp
#define chdir chdir_imp
#define getcwd getcwd_imp
#define gettimeofday gettimeofday_imp
#define sched_yield sched_yield_imp
#define kill kill_imp
#define nanosleep nanosleep_imp
#define __error __error_imp
#define exit exit_imp
