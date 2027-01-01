// SPDX-License-Identifier: GPL-3.0-only
// What time zones need besides stdtime/FreeBSD/localtime.c (Darling's Libc, built by build_libc.sh) and musl.
#if defined(__aarch64__) || defined(__ppc__) // the x86 libSystems have no time zones
#include <string.h>
#ifdef __aarch64__
#include "syscall.h"
#endif

extern char *getenv(const char *);

// the name musl's gmtime_r and timegm put in tm_zone
const char __utc[] = "UTC";

// the UNIX2003 variable; localtime.c sets it through this function, which Darwin keeps in an APSL file we do not use
long timezone;
void _st_set_timezone(long v) { timezone = v; }

// localtime.c's tzname has no static initialiser here, so it is set at start.
// QUIRK: tzname is three spaces before the first tzset. Not documented. Evidence: black-box on macOS 26.1 (tier 2). Test: tz_probe -initial, mutation tz_tzname_not_set_at_start.
extern char *tzname[2];
void __tz_init(void)
{
	static char unset[] = "   ";
	tzname[0] = tzname[1] = unset;
}

#ifdef __aarch64__
int issetugid(void) { return __syscall(SYS_issetugid) != 0; }
#else // ppc has the stub in libsystem_ppc.s; localtime.c's mktime is renamed for strftime, so export it here
struct tm;
extern long __ls_tz_mktime(struct tm *);
long mktime(struct tm *t) { return __ls_tz_mktime(t); }

// localtime.c's own localtime and gmtime keep their struct tm under thread keys, which ppc lacks (tzshim stubs them, so both
// return NULL). So: a static struct tm for each, two as on macOS, because programs hold both pointers at once, over the re-entrant ones. Not musl's files, whose time_t is 64-bit here.
struct tm { int fields[9]; long gmtoff; const char *zone; };
extern struct tm *localtime_r(const long *, struct tm *), *__ls_tz_gmtime_r(const long *, struct tm *);
static struct tm local_tm, utc_tm;
struct tm *localtime(const long *t) { return localtime_r(t, &local_tm); }
struct tm *gmtime_r(const long *t, struct tm *out) { return __ls_tz_gmtime_r(t, out); }
struct tm *gmtime(const long *t) { return __ls_tz_gmtime_r(t, &utc_tm); }
double difftime(long t1, long t0) { return (double)t1 - (double)t0; }
#endif

// Lock order: localtime.c's lock, then this one (setenv and its kin take only this one), then the allocator's.
extern volatile unsigned __env_lock_word;
extern void libsystem_lock(volatile unsigned *), libsystem_unlock(volatile unsigned *);
char *getenv_copy_np(const char *name)
{
	libsystem_lock(&__env_lock_word);
	const char *v = getenv(name);
	char *copy = v ? strdup(v) : 0;
	libsystem_unlock(&__env_lock_word);
	return copy;
}
#endif
