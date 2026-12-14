// SPDX-License-Identifier: GPL-3.0-only
// time over gettimeofday and clock over the getrusage system call. The structs are the kernel's arm64 layouts.
#ifdef __aarch64__ // only the arm64 libSystem exports these
#include "syscall.h"

struct tv { long sec; int usec; };
struct usage { struct tv utime, stime; long rest[14]; };

extern int gettimeofday(struct tv *, void *);

long time(long *out)
{
	struct tv t;
	gettimeofday(&t, 0);
	long s = t.sec;
	if (out) *out = s;
	return s;
}

unsigned long clock(void)
{
	struct usage u;
	if (__syscall(SYS_getrusage, 0, &u) < 0) return (unsigned long)-1;
	return (unsigned long)(u.utime.sec + u.stime.sec) * 1000000 + (unsigned long)(u.utime.usec + u.stime.usec);
}
#endif
