/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX time.h for the private libSystem, written from POSIX. */
#ifndef LS_TIME_H
#define LS_TIME_H
#include <stddef.h>
typedef long time_t;
typedef long clock_t;
typedef int clockid_t;
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC_RAW 4
#define CLOCK_MONOTONIC 6
struct timespec {
	time_t tv_sec;
	long tv_nsec;
};
#ifdef __cplusplus
extern "C" {
#endif
int nanosleep(const struct timespec *, struct timespec *);
int clock_gettime(clockid_t, struct timespec *);
#ifdef __cplusplus
}
#endif
#endif
