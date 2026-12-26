/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LS_SYS_STAT_H
#define LS_SYS_STAT_H
typedef unsigned short mode_t;
#define S_IFMT   0170000
#define S_IFIFO  0010000
#define S_IFCHR  0020000
#define S_IFDIR  0040000
#define S_IFBLK  0060000
#define S_IFREG  0100000
#define S_IFLNK  0120000
#define S_IFSOCK 0140000
#define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#define S_ISLNK(m) (((m) & S_IFMT) == S_IFLNK)
#if defined(__i386__)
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
int stat(const char *, struct stat *);
int fstat(int, struct stat *);
int lstat(const char *, struct stat *);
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
int stat(const char *, struct stat *);
int fstat(int, struct stat *);
int lstat(const char *, struct stat *);
#endif
int mkdir(const char *, mode_t);
#endif
