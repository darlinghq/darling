/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX/Darwin sys/stat.h for the private libSystem, written clean-room from POSIX and Darwin 64-bit inode ABI. */
#ifndef LS_SYS_STAT_H
#define LS_SYS_STAT_H

#include <sys/types.h>
#include <time.h>

#define S_IFMT   0170000
#define S_IFIFO  0010000
#define S_IFCHR  0020000
#define S_IFDIR  0040000
#define S_IFBLK  0060000
#define S_IFREG  0100000
#define S_IFLNK  0120000
#define S_IFSOCK 0140000

#define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#define S_ISCHR(m)  (((m) & S_IFMT) == S_IFCHR)
#define S_ISDIR(m)  (((m) & S_IFMT) == S_IFDIR)
#define S_ISBLK(m)  (((m) & S_IFMT) == S_IFBLK)
#define S_ISREG(m)  (((m) & S_IFMT) == S_IFREG)
#define S_ISLNK(m)  (((m) & S_IFMT) == S_IFLNK)
#define S_ISSOCK(m) (((m) & S_IFMT) == S_IFSOCK)

#define S_IRWXU 0000700
#define S_IRUSR 0000400
#define S_IWUSR 0000200
#define S_IXUSR 0000100
#define S_IRWXG 0000070
#define S_IRGRP 0000040
#define S_IWGRP 0000020
#define S_IXGRP 0000010
#define S_IRWXO 0000007
#define S_IROTH 0000004
#define S_IWOTH 0000002
#define S_IXOTH 0000001
#define S_ISUID 0004000
#define S_ISGID 0002000
#define S_ISVTX 0001000

#if defined(__ppc__) || defined(__powerpc__)
struct ls_timespec {
	int tv_sec;
	int tv_nsec;
};
struct stat {
	int st_dev;
	unsigned int st_ino;
	unsigned short st_mode;
	unsigned short st_nlink;
	unsigned int st_uid;
	unsigned int st_gid;
	int st_rdev;
	struct ls_timespec st_atimespec;
	struct ls_timespec st_mtimespec;
	struct ls_timespec st_ctimespec;
	long long st_size;
	long long st_blocks;
	int st_blksize;
	unsigned int st_flags;
	unsigned int st_gen;
	int st_lspare;
	long long st_qspare[2];
};
_Static_assert(sizeof(struct stat) == 96, "ppc32 struct stat must be 96 bytes");
#elif defined(__i386__)
#include <stddef.h>
struct ls_timespec {
	int tv_sec;
	int tv_nsec;
};
/* Mirrors the 108-byte i386 Darwin 64-bit-inode struct stat in fex_host.cpp. */
struct stat {
	int st_dev;
	unsigned short st_mode;
	unsigned short st_nlink;
	unsigned long long st_ino;
	unsigned int st_uid;
	unsigned int st_gid;
	int st_rdev;
	struct ls_timespec st_atimespec;
	struct ls_timespec st_mtimespec;
	struct ls_timespec st_ctimespec;
	struct ls_timespec st_birthtimespec;
	long long st_size;
	long long st_blocks;
	int st_blksize;
	unsigned int st_flags;
	unsigned int st_gen;
	int st_lspare;
	long long st_qspare[2];
};
_Static_assert(sizeof(struct stat) == 108, "i386 struct stat must be 108 bytes");
_Static_assert(offsetof(struct stat, st_ino) == 8, "st_ino offset");
_Static_assert(offsetof(struct stat, st_size) == 60, "st_size offset");
_Static_assert(offsetof(struct stat, st_qspare) == 92, "st_qspare offset");
#elif defined(__x86_64__)
#include <stddef.h>
struct ls_timespec {
	long tv_sec;
	long tv_nsec;
};
/* Mirrors the 144-byte LP64 x86_64 Darwin 64-bit-inode struct stat in fex_host.cpp. */
struct stat {
	int st_dev;
	unsigned short st_mode;
	unsigned short st_nlink;
	unsigned long long st_ino;
	unsigned int st_uid;
	unsigned int st_gid;
	int st_rdev;
	struct ls_timespec st_atimespec;
	struct ls_timespec st_mtimespec;
	struct ls_timespec st_ctimespec;
	struct ls_timespec st_birthtimespec;
	long long st_size;
	long long st_blocks;
	int st_blksize;
	unsigned int st_flags;
	unsigned int st_gen;
	int st_lspare;
	long long st_qspare[2];
};
_Static_assert(sizeof(struct stat) == 144, "x86_64 struct stat must be 144 bytes");
_Static_assert(offsetof(struct stat, st_ino) == 8, "st_ino offset");
_Static_assert(offsetof(struct stat, st_atimespec) == 32, "st_atimespec offset");
_Static_assert(offsetof(struct stat, st_birthtimespec) == 80, "st_birthtimespec offset");
_Static_assert(offsetof(struct stat, st_size) == 96, "st_size offset");
_Static_assert(offsetof(struct stat, st_blksize) == 112, "st_blksize offset");
_Static_assert(offsetof(struct stat, st_qspare) == 128, "st_qspare offset");
#else
struct stat {
	dev_t st_dev;
	mode_t st_mode;
	nlink_t st_nlink;
	ino_t st_ino;
	uid_t st_uid;
	gid_t st_gid;
	dev_t st_rdev;
	struct timespec st_atimespec;
	struct timespec st_mtimespec;
	struct timespec st_ctimespec;
	struct timespec st_birthtimespec;
	off_t st_size;
	blkcnt_t st_blocks;
	blksize_t st_blksize;
	uint32_t st_flags;
	uint32_t st_gen;
	int32_t st_lspare;
	int64_t st_qspare[2];
};
#endif

#define st_atime st_atimespec.tv_sec
#define st_mtime st_mtimespec.tv_sec
#define st_ctime st_ctimespec.tv_sec

__BEGIN_DECLS
int stat(const char *, struct stat *);
int fstat(int, struct stat *);
int lstat(const char *, struct stat *);
int mkdir(const char *, mode_t);
int chmod(const char *, mode_t);
int fchmod(int, mode_t);
mode_t umask(mode_t);
__END_DECLS

#endif
