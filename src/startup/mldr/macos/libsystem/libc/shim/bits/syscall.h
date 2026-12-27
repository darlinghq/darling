/* SPDX-License-Identifier: GPL-3.0-only */
/* BSD syscall numbers for arm64 Darwin that the libc sources use (the public syscall interface). */
#define __NR_exit 1
#define __NR_read 3
#define __NR_write 4
#define __NR_open 5
#define __NR_close 6
#define __NR_getpid 20
#define __NR_ioctl 54
#define __NR_fcntl 92
#define __NR_readv 120
#define __NR_writev 121
#define __NR_lseek 199
#define SYS_exit __NR_exit
#define SYS_read __NR_read
#define SYS_write __NR_write
#define SYS_open __NR_open
#define SYS_close __NR_close
#define SYS_getpid __NR_getpid
#define SYS_ioctl __NR_ioctl
#define SYS_fcntl __NR_fcntl
#define SYS_readv __NR_readv
#define SYS_writev __NR_writev
#define SYS_lseek __NR_lseek
/* Referenced by musl's thread helpers only; no thread ever runs here, and a huge number fails with ENOSYS if one does. */
#define SYS_futex 0x7fff0000
#define SYS_futex_time64 0x7fff0000
#define __NR_getdirentries64 344
#define __NR_getentropy 500
#define SYS_getdirentries64 __NR_getdirentries64
#define SYS_getentropy __NR_getentropy
#define __NR_getrusage 117
#define SYS_getrusage __NR_getrusage
#define __NR_issetugid 327
#define SYS_issetugid __NR_issetugid
