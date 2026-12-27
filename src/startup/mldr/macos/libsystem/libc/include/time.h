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
#define CLOCKS_PER_SEC ((clock_t)1000000)
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC_RAW 4
#define CLOCK_MONOTONIC 6
struct timespec {
	time_t tv_sec;
	long tv_nsec;
};
struct tm {
	int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
	long tm_gmtoff; char *tm_zone;
};
#ifdef __cplusplus
extern "C" {
#endif
time_t time(time_t *);
clock_t clock(void);
double difftime(time_t, time_t);
struct tm *gmtime(const time_t *);
struct tm *gmtime_r(const time_t *__restrict, struct tm *__restrict);
time_t timegm(struct tm *);
struct tm *localtime_r(const time_t *__restrict, struct tm *__restrict);
void tzset(void);
extern long timezone; /* arm64 Darwin has only the UNIX2003 variable, no legacy timezone() function */
extern char *tzname[2];
size_t strftime(char *__restrict, size_t, const char *__restrict, const struct tm *__restrict);
int nanosleep(const struct timespec *, struct timespec *);
int clock_gettime(clockid_t, struct timespec *);
uint64_t clock_gettime_nsec_np(clockid_t);
#ifdef __cplusplus
}
#endif
#endif
