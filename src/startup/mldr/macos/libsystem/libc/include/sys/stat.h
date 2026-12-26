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
int stat(const char *, struct stat *);
int fstat(int, struct stat *);
int lstat(const char *, struct stat *);
#endif
int mkdir(const char *, mode_t);
#endif
