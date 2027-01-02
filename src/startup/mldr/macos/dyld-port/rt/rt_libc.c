/* SPDX-License-Identifier: APSL-2.0 */
/* The libc subset dyld links, plus the single-threaded stand-ins for pthread and OSAtomic. Freestanding: no libSystem. */
#include <errno.h>
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "rt.h"

typedef unsigned char uc;
void *memmove(void *d, const void *s, size_t n)
{
	uc *dp = d; const uc *sp = s;
	if (dp == sp || n == 0) return d;
	if (dp < sp || dp >= sp + n) { while (n--) *dp++ = *sp++; }
	else { dp += n; sp += n; while (n--) *--dp = *--sp; }
	return d;
}
void *memcpy(void *d, const void *s, size_t n) { return memmove(d, s, n); }
void *memset(void *, int, size_t); /* glue.c has it */
void bzero(void *d, size_t n) { memset(d, 0, n); }
int memcmp(const void *a, const void *b, size_t n)
{
	const uc *x = a, *y = b;
	for (; n; n--, x++, y++) if (*x != *y) return *x - *y;
	return 0;
}
void *memchr(const void *s, int c, size_t n)
{
	const uc *p = s;
	for (; n; n--, p++) if (*p == (uc)c) return (void *)p;
	return 0;
}
size_t strlen(const char *s) { const char *p = s; while (*p) p++; return (size_t)(p - s); }
size_t strnlen(const char *s, size_t n) { size_t i = 0; while (i < n && s[i]) i++; return i; }
int strcmp(const char *a, const char *b)
{
	while (*a && *a == *b) { a++; b++; }
	return (uc)*a - (uc)*b;
}
int strncmp(const char *a, const char *b, size_t n)
{
	for (; n; n--, a++, b++) { if (*a != *b || !*a) return (uc)*a - (uc)*b; }
	return 0;
}
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
char *strncpy(char *d, const char *s, size_t n)
{
	size_t i = 0;
	for (; i < n && s[i]; i++) d[i] = s[i];
	for (; i < n; i++) d[i] = 0;
	return d;
}
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
size_t strlcpy(char *d, const char *s, size_t n)
{
	size_t l = strlen(s);
	if (n) { size_t c = l < n - 1 ? l : n - 1; memcpy(d, s, c); d[c] = 0; }
	return l;
}
size_t strlcat(char *d, const char *s, size_t n)
{
	size_t dl = strnlen(d, n);
	return dl == n ? n + strlen(s) : dl + strlcpy(d + dl, s, n - dl);
}
char *strchr(const char *s, int c)
{
	for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return 0; }
}
char *strrchr(const char *s, int c)
{
	const char *r = 0;
	for (;; s++) { if (*s == (char)c) r = s; if (!*s) return (char *)r; }
}
char *strstr(const char *h, const char *n)
{
	size_t nl = strlen(n);
	if (!nl) return (char *)h;
	for (; *h; h++) if (*h == *n && !strncmp(h, n, nl)) return (char *)h;
	return 0;
}
void *malloc(size_t);
char *strdup(const char *s)
{
	size_t n = strlen(s) + 1;
	char *p = malloc(n);
	return p ? memcpy(p, s, n) : 0;
}

/* shell sort: no recursion, no allocation */
void qsort(void *base, size_t n, size_t sz, int (*cmp)(const void *, const void *))
{
	uc *b = base;
	for (size_t gap = n / 2; gap; gap /= 2)
		for (size_t i = gap; i < n; i++)
			for (size_t j = i; j >= gap && cmp(b + (j - gap) * sz, b + j * sz) > 0; j -= gap)
				for (size_t k = 0; k < sz; k++) { uc t = b[j * sz + k]; b[j * sz + k] = b[(j - gap) * sz + k]; b[(j - gap) * sz + k] = t; }
}

#if defined(__x86_64__)
void __bzero(void *p, size_t n) { memset(p, 0, n); } /* the compiler calls it there */
#endif
int getpagesize(void) { return RT_PAGE; }
static void rt_die(const char *msg)
{
	write(2, "dyld rt: ", 9);
	write(2, msg, strlen(msg));
	write(2, "\n", 1);
	_exit(70);
}
unsigned arc4random(void)
{
	unsigned v = 0;
	if (sys_call6(SYS_getentropy, (long)&v, sizeof v, 0, 0, 0, 0) < 0) rt_die("getentropy failed");
	return v;
}

/* realpath and getcwd have no syscall: open the name and ask the kernel for its path (F_GETPATH) */
static char *path_of(const char *p, char *out)
{
	int fd = open(p, O_EVTONLY | O_NONBLOCK); /* no read access needed, a FIFO does not block */
	if (fd < 0) return 0;
	int r = fcntl(fd, F_GETPATH, out);
	close(fd);
	return r < 0 ? 0 : out;
}
char *getcwd(char *buf, size_t n)
{
	char tmp[1024];
	if (!path_of(".", tmp)) return 0;
	if (strlen(tmp) >= n) { rt_errno = ERANGE; return 0; }
	return strcpy(buf, tmp);
}
char *realpath_DARWIN_EXTSN(const char *p, char *out) __asm__("_realpath$DARWIN_EXTSN");
char *realpath_DARWIN_EXTSN(const char *p, char *out)
{
	char tmp[1024];
	if (!out || !path_of(p, tmp)) return 0;
	return strcpy(out, tmp);
}

/* KNOWN GAP (needed before a threaded guest runs): these do not lock. They only trap a second thread entering while the lock is held
 * (dyldLock.cpp:49,56 is the global dlopen lock); libSystem's helper table must supply real locks first. */
static void *lock_owner; static int lock_depth;
void *sys_thread_get_tsd_base(void); /* rt_sys.c: one value per thread */
static void *self_tsd(void) { return sys_thread_get_tsd_base(); }
int pthread_mutex_lock(void *m)
{
	(void)m;
	if (lock_depth && lock_owner != self_tsd()) rt_die("second thread entered dyld while the lock was held");
	lock_owner = self_tsd(); lock_depth++;
	return 0;
}
int pthread_mutex_unlock(void *m) { (void)m; if (lock_depth && !--lock_depth) lock_owner = 0; return 0; }
void OSMemoryBarrier(void) { __atomic_thread_fence(__ATOMIC_SEQ_CST); }
void OSSpinLockLock(volatile int *l) { while (__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE)) {} }
void OSSpinLockUnlock(volatile int *l) { __atomic_store_n(l, 0, __ATOMIC_RELEASE); }
_Bool OSAtomicCompareAndSwapPtrBarrier(void *o, void *n, void *volatile *p)
{
	return __atomic_compare_exchange_n(p, &o, n, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

void sys_icache_invalidate(void *start, size_t len)
{
#if defined(__arm64__)
	unsigned long ctr; __asm__("mrs %0, ctr_el0" : "=r"(ctr));
	unsigned long dl = 4ul << ((ctr >> 16) & 15), il = 4ul << (ctr & 15);
	unsigned long a = (unsigned long)start, e = a + len;
	for (unsigned long p = a & ~(dl - 1); p < e; p += dl) __asm__ volatile("dc cvau, %0" :: "r"(p) : "memory");
	__asm__ volatile("dsb ish" ::: "memory");
	for (unsigned long p = a & ~(il - 1); p < e; p += il) __asm__ volatile("ic ivau, %0" :: "r"(p) : "memory");
	__asm__ volatile("dsb ish\n\tisb" ::: "memory");
#else
	(void)start; (void)len; /* x86 keeps code and data caches the same */
#endif
}
void __clear_cache(void *s, void *e) { sys_icache_invalidate(s, (size_t)((char *)e - (char *)s)); }

/* libplatform's string_io.c calls these names; they are the same functions */
void *_platform_memmove(void *d, const void *s, size_t n) { return memmove(d, s, n); }
int _platform_memcmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
char *_platform_strchr(const char *s, int c) { return strchr(s, c); }
size_t _platform_strlen(const char *s) { return strlen(s); }

/* the C++ and unwind runtimes print through stdio on their abort paths; dyld has no stdio, so route to _simple */
int _simple_vdprintf(int fd, const char *fmt, va_list ap);
int fflush(void *f) { (void)f; return 0; }
int vfprintf(void *f, const char *fmt, va_list ap) { (void)f; return _simple_vdprintf(2, fmt, ap); }
/* the terminate handler demangles the exception type for its message; no demangler is linked */
char *__cxa_demangle(const char *name, char *buf, size_t *len, int *status) { (void)name; (void)buf; (void)len; if (status) *status = -2; return 0; }
