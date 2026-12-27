// SPDX-License-Identifier: GPL-3.0-only
// The parts of the private libc that are ours: the pieces musl expects from its platform layer, the Darwin names for
// stdio, environ and the program variables, and the process-level calls. Locks come from libsystem_lock.c.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <sys/ioctl.h>
#include "libc.h"
#include "stdio_impl.h"
#include "syscall.h"

extern int *__error(void);
extern int kill(int, int);
extern ssize_t write(int, const void *, size_t);
extern void _exit(int);

struct __libc __libc;

int *___errno_location(void) { return __error(); }

extern void libsystem_lock(volatile unsigned *);
extern void libsystem_unlock(volatile unsigned *);
extern void libsystem_wait_word(volatile unsigned *, unsigned);
extern void libsystem_wake_word(volatile unsigned *, int);
extern int libsystem_thread_id(void);

void __lock(volatile int *l) { libsystem_lock((volatile unsigned *)l); }
void __unlock(volatile int *l) { libsystem_unlock((volatile unsigned *)l); }

// A FILE lock word holds the owner's thread number, with MAYBE_WAITERS (musl's stdio_impl.h) set while someone sleeps on it; 1 means this call took it.
int __lockfile(FILE *f)
{
	volatile unsigned *w = (volatile unsigned *)&f->lock;
	unsigned tid = (unsigned)libsystem_thread_id(), mine = tid, cur;
	if ((*w & ~(unsigned)MAYBE_WAITERS) == tid) return 0;
	for (;;) {
		cur = 0;
		if (__atomic_compare_exchange_n(w, &cur, mine, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return 1;
		if (!(cur & MAYBE_WAITERS) && !__atomic_compare_exchange_n(w, &cur, cur | MAYBE_WAITERS, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) continue;
		mine = tid | MAYBE_WAITERS; // once it has slept it keeps the flag, so the next waiter is woken in turn
		libsystem_wait_word(w, cur | MAYBE_WAITERS);
	}
}
void __unlockfile(FILE *f)
{
	if (__atomic_exchange_n((volatile unsigned *)&f->lock, 0, __ATOMIC_RELEASE) & MAYBE_WAITERS) libsystem_wake_word((volatile unsigned *)&f->lock, 0);
}

// The list of open FILEs, walked by fflush(0) and at exit. musl's ofl.c holds a const pointer to its lock, which needs a rebase.
static FILE *ofl_head;
static volatile unsigned ofl_lock_word;
FILE **__ofl_lock(void) { libsystem_lock(&ofl_lock_word); return &ofl_head; }
void __ofl_unlock(void) { libsystem_unlock(&ofl_lock_word); }

#if defined(__ppc__) || defined(__powerpc__) || defined(__i386__)
/* 32-bit lseek returns 64-bit off_t across a register pair; __syscall returns only one register. */
extern off_t lseek(int, off_t, int);
off_t __lseek(int fd, off_t off, int whence) { return lseek(fd, off, whence); }
#else
off_t __lseek(int fd, off_t off, int whence) { return syscall(SYS_lseek, fd, off, whence); }
#endif

// ---- the three standard streams. Set up at run time: static initialisers holding pointers would need rebase opcodes,
// which the in-launcher mapper refuses. The Darwin names are the pointer variables the platform's <stdio.h> macros name.
static unsigned char in_buf[BUFSIZ + UNGET], out_buf[BUFSIZ + UNGET], err_buf[UNGET];
hidden FILE __stdin_FILE, __stdout_FILE, __stderr_FILE;
FILE *volatile __stdin_used, *volatile __stdout_used, *volatile __stderr_used;
FILE *__stdinp, *__stdoutp, *__stderrp;

// stdout is line buffered on a terminal only, like the platform's libc; musl would flush the first line of any stdout.
static void stdio_init(void)
{
	__stdin_FILE = (FILE){ .buf = in_buf + UNGET, .buf_size = sizeof in_buf - UNGET, .fd = 0, .flags = F_PERM | F_NOWR,
		.read = __stdio_read, .seek = __stdio_seek, .close = __stdio_close };
	__stdout_FILE = (FILE){ .buf = out_buf + UNGET, .buf_size = sizeof out_buf - UNGET, .fd = 1, .flags = F_PERM | F_NORD, .lbf = isatty(1) ? '\n' : -1,
		.write = __stdout_write, .seek = __stdio_seek, .close = __stdio_close };
	__stderr_FILE = (FILE){ .buf = err_buf + UNGET, .buf_size = 0, .fd = 2, .flags = F_PERM | F_NORD, .lbf = -1,
		.write = __stdio_write, .seek = __stdio_seek, .close = __stdio_close };
	__stdinp = __stdin_used = &__stdin_FILE;
	__stdoutp = __stdout_used = &__stdout_FILE;
	__stderrp = __stderr_used = &__stderr_FILE;
}

// ---- program variables, filled by libc_init from what dyld passes to the initialiser
char **environ;
int NXArgc;
char **NXArgv;
char *__progname;
static const char *exec_path;
uintptr_t __stack_chk_guard;

char ***_NSGetEnviron(void) { return &environ; }
char ***_NSGetArgv(void) { return &NXArgv; }
int *_NSGetArgc(void) { return &NXArgc; }
char **_NSGetProgname(void) { return &__progname; }

extern int vchroot_active(void);
extern int vchroot_unexpand(const char *host, char *out, unsigned long cap);

// dyld puts "executable_path=..." in the apple vector; the caller's buffer gets it, *size the length with its NUL
int _NSGetExecutablePath(char *buf, unsigned *size)
{
	char mapped[1024];
	const char *p = exec_path;
	if (p && vchroot_active() && vchroot_unexpand(p, mapped, sizeof mapped) == 0) p = mapped;
	unsigned n = p ? (unsigned)strlen(p) + 1 : 0;
	if (!p || n > *size) { *size = n; return -1; }
	memcpy(buf, p, n);
	return 0;
}

static void die(const char *msg)
{
	write(2, msg, strlen(msg));
	_exit(70);
}

static long getentropy_(void *buf, size_t n) { return syscall(SYS_getentropy, buf, n) == -1 ? -1 : 0; }

void libc_init(int argc, char **argv, char **envp, char **apple)
{
	NXArgc = argc; NXArgv = argv; environ = envp;
	char *name = argc > 0 && argv[0] ? argv[0] : "";
	__progname = name;
	for (char *p = name; *p; p++) if (*p == '/') __progname = p + 1;
	for (char **a = apple; a && *a; a++)
		if (!strncmp(*a, "executable_path=", 16)) exec_path = *a + 16;
#if defined(__ppc__) || defined(__powerpc__) || defined(__i386__) || defined(__x86_64__)
	__libc.page_size = 4096;
#else
	__libc.page_size = 16384;
#endif
	__libc.threaded = 1; // every FILE made from here on takes its lock
	int saved_errno = *__error(); // isatty in stdio_init leaves ENOTTY behind; main starts with errno 0
	stdio_init();
	*__error() = saved_errno;
	if (getentropy_(&__stack_chk_guard, sizeof __stack_chk_guard)) die("libSystem: no entropy for the stack guard\n");
}

void __stack_chk_fail(void)
{
	static const char m[] = "stack smashing detected\n";
	write(2, m, sizeof m - 1);
	abort();
}

void abort(void)
{
	kill(getpid(), SIGABRT);
	_exit(134); // SIGABRT blocked or ignored: still never return
}

int isatty(int fd)
{
	char termios[128]; // the kernel's termios is 72 bytes
	return ioctl(fd, TIOCGETA, termios) == 0;
}

size_t __ctype_get_mb_cur_max(void) { return 4; } // UTF-8 only, no locales
const char *__lctrans_cur(const char *msg) { return msg; }

#ifdef __aarch64__ /* the clock, sleep and rand glue below reads arm64 system registers and needs 64-bit division */
unsigned int arc4random(void)
{
	unsigned int v = 0;
	if (getentropy_(&v, sizeof v) != 0) die("libSystem: getentropy failed\n");
	return v;
}

void arc4random_buf(void *buf, size_t n)
{
	for (unsigned char *p = buf; n;) {
		size_t k = n < 256 ? n : 256; // getentropy takes at most 256 bytes
		if (getentropy_(p, k) != 0) die("libSystem: getentropy failed\n");
		p += k;
		n -= k;
	}
}

// Rejection sampling: the lowest (2^32 mod upper) values are skipped so every residue is equally likely.
unsigned int arc4random_uniform(unsigned int upper)
{
	if (upper < 2) return 0;
	unsigned int min = -upper % upper, r;
	do r = arc4random(); while (r < min);
	return r % upper;
}

int fls(int v) { return v ? (int)(sizeof v * 8) - __builtin_clz((unsigned)v) : 0; }

// Explicit Darwin clock IDs because glue.c compiles against musl headers (Linux CLOCK_MONOTONIC is 1).
enum { LS_CLOCK_REALTIME = 0, LS_CLOCK_MONOTONIC_RAW = 4, LS_CLOCK_MONOTONIC = 6 };
struct ls_timeval { long tv_sec; int tv_usec; int pad; };
extern int gettimeofday(struct ls_timeval *, void *);

int clock_gettime(int clk_id, struct timespec *tp)
{
	if (!tp) {
		*__error() = EFAULT;
		return -1;
	}
	if (clk_id == LS_CLOCK_REALTIME) {
		struct ls_timeval tv;
		if (gettimeofday(&tv, 0) != 0) return -1;
		tp->tv_sec = tv.tv_sec;
		tp->tv_nsec = (long)tv.tv_usec * 1000L;
		return 0;
	}
	if (clk_id == LS_CLOCK_MONOTONIC || clk_id == LS_CLOCK_MONOTONIC_RAW) {
		uint64_t freq = 0, ticks = 0;
		__asm__ volatile("mrs %0, cntfrq_el0" : "=r"(freq));
		__asm__ volatile("isb\n\tmrs %0, cntvct_el0" : "=r"(ticks));
		if (freq == 0) {
			*__error() = ENOSYS;
			return -1;
		}
		tp->tv_sec = (time_t)(ticks / freq);
		tp->tv_nsec = (long)(((ticks % freq) * 1000000000ULL) / freq);
		return 0;
	}
	*__error() = EINVAL;
	return -1;
}

uint64_t clock_gettime_nsec_np(clockid_t clk_id)
{
	struct timespec ts;
	if (clock_gettime(clk_id, &ts) != 0) return 0;
	return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

unsigned int sleep(unsigned int seconds)
{
	if (seconds == 0) return 0;
	uint64_t start = clock_gettime_nsec_np(LS_CLOCK_MONOTONIC);
	struct timespec req = { (time_t)seconds, 0 };
	if (nanosleep(&req, 0) == 0) return 0;
	int err = *__error();
	if (err != EINTR) return seconds;
	uint64_t now = clock_gettime_nsec_np(LS_CLOCK_MONOTONIC);
	if (!start || now <= start) return seconds;
	uint64_t elapsed = (now - start) / 1000000000ULL;
	return elapsed >= seconds ? 0 : (unsigned int)(seconds - elapsed);
}

static uint64_t rand_state; // stored xor 1 so .bss (0) seeds as 1 with zero fixups

int rand(void)
{
	uint64_t cur = __atomic_load_n(&rand_state, __ATOMIC_RELAXED);
	uint64_t next;
	do {
		uint64_t s = (cur ^ 1ULL) * 6364136223846793005ULL + 1442695040888963407ULL;
		next = s ^ 1ULL;
	} while (!__atomic_compare_exchange_n(&rand_state, &cur, next, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
	return (int)(((next ^ 1ULL) >> 33) & 0x7fffffffULL);
}

int rand_r(unsigned int *ctx)
{
	unsigned int val = *ctx;
	if (val == 0) val = 123459876u;
	uint64_t x = ((uint64_t)val * 16807ULL) % 0x7fffffffULL;
	*ctx = (unsigned int)x;
	return (int)x;
}
#endif
#if defined(__ppc__) || defined(__powerpc__) || defined(__i386__) || defined(__x86_64__)
/* Mirrors libsystem_dyld.c:53-116 because the ppc, i386 and x86_64 libSystems do not link libsystem_dyld.c. */
struct exit_handler { void (*fn)(void *); void *arg; void *dso; struct exit_handler *next; };
static struct exit_handler *exit_handlers;
extern void __stdio_exit(void);

int __cxa_atexit(void (*fn)(void *), void *arg, void *dso)
{
	struct exit_handler *h = malloc(sizeof *h);
	if (!h) return -1;
	h->fn = fn; h->arg = arg; h->dso = dso; h->next = exit_handlers;
	exit_handlers = h;
	return 0;
}

int atexit(void (*fn)(void)) { return __cxa_atexit((void (*)(void *))fn, 0, 0); }

void __cxa_finalize(const void *dso)
{
	struct exit_handler **pp = &exit_handlers;
	while (*pp) {
		struct exit_handler *h = *pp;
		if (dso && h->dso != dso) { pp = &h->next; continue; }
		*pp = h->next;
		h->fn(h->arg);
		free(h);
		pp = &exit_handlers;
	}
}

void exit(int status)
{
	__cxa_finalize(0);
	__stdio_exit();
	_exit(status);
}
#endif

#if defined(__i386__) || defined(__x86_64__)
__attribute__((used, constructor)) static void libsystem_libc_init(int argc, char **argv, char **envp, char **apple)
{
	libc_init(argc, argv, envp, apple);
}
#endif

