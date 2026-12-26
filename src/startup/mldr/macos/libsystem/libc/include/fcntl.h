/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LS_FCNTL_H
#define LS_FCNTL_H
#include <sys/types.h>
#define O_RDONLY 0x0
#define O_WRONLY 0x1
#define O_RDWR 0x2
#define O_NONBLOCK 0x4
#define O_APPEND 0x8
#define O_NOFOLLOW 0x100
#define O_CREAT 0x200
#define O_TRUNC 0x400
#define O_EXCL 0x800
#define O_SYMLINK 0x200000
#define O_DIRECTORY 0x100000
#define O_CLOEXEC 0x1000000
#define F_GETFL 3
#define F_SETFL 4
#define F_RDADVISE 44
struct radvisory {
	off_t ra_offset;
	int ra_count;
};
#ifdef __cplusplus
extern "C" {
#endif
int open(const char *, int, ...);
int fcntl(int, int, ...);
#ifdef __cplusplus
}
#endif
#endif
