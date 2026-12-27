/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX time.h for the private libSystem, written from POSIX. */
#ifndef LS_TIME_H
#define LS_TIME_H
#include <stddef.h>
#include <stdint.h>
#ifndef _LS_TIME_T_DEFINED
#define _LS_TIME_T_DEFINED
typedef long time_t;
#endif
#ifndef _LS_CLOCK_T_DEFINED
#define _LS_CLOCK_T_DEFINED
typedef unsigned long clock_t;
#endif
#ifndef _LS_CLOCKID_T_DEFINED
#define _LS_CLOCKID_T_DEFINED
typedef int clockid_t;
#endif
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
time_t time(time_t *);
int nanosleep(const struct timespec *, struct timespec *);
int clock_gettime(clockid_t, struct timespec *);
uint64_t clock_gettime_nsec_np(clockid_t);
#ifdef __cplusplus
}
#endif
#endif
