// SPDX-License-Identifier: GPL-3.0-only
// The parts of the private libc that are ours: the pieces musl expects from its platform layer, the Darwin names for
// stdio, environ and the program variables, and the process-level calls. Single-threaded: no locks, no TLS.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>
#include "libc.h"
#include "stdio_impl.h"
#include "syscall.h"

extern int *__error(void);
extern int kill(int, int);
extern void _exit(int);

struct __libc __libc;

int *___errno_location(void) { return __error(); }

void __lock(volatile int *l) { (void)l; }
void __unlock(volatile int *l) { (void)l; }

// A FILE only takes the lock path when its lock field is >= 0, which nothing sets without threads.
int __lockfile(FILE *f) { (void)f; __builtin_trap(); }
void __unlockfile(FILE *f) { (void)f; __builtin_trap(); }

// The list of open FILEs, walked by fflush(0) and at exit. musl's ofl.c holds a const pointer to its lock, which needs a rebase.
static FILE *ofl_head;
FILE **__ofl_lock(void) { return &ofl_head; }
void __ofl_unlock(void) {}

#ifdef __i386__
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
		.read = __stdio_read, .seek = __stdio_seek, .close = __stdio_close, .lock = -1 };
	__stdout_FILE = (FILE){ .buf = out_buf + UNGET, .buf_size = sizeof out_buf - UNGET, .fd = 1, .flags = F_PERM | F_NORD, .lbf = isatty(1) ? '\n' : -1,
		.write = __stdout_write, .seek = __stdio_seek, .close = __stdio_close, .lock = -1 };
	__stderr_FILE = (FILE){ .buf = err_buf + UNGET, .buf_size = 0, .fd = 2, .flags = F_PERM | F_NORD, .lbf = -1,
		.write = __stdio_write, .seek = __stdio_seek, .close = __stdio_close, .lock = -1 };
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

// dyld puts "executable_path=..." in the apple vector; the caller's buffer gets it, *size the length with its NUL
int _NSGetExecutablePath(char *buf, unsigned *size)
{
	unsigned n = exec_path ? (unsigned)strlen(exec_path) + 1 : 0;
	if (!exec_path || n > *size) { *size = n; return -1; }
	memcpy(buf, exec_path, n);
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
#if defined(__i386__) || defined(__x86_64__)
	__libc.page_size = 4096;
#else
	__libc.page_size = 16384;
#endif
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

#if defined(__i386__) || defined(__x86_64__)
// Single-threaded LIFO exit handlers for i386/x86_64 (arm64 carries these in libsystem_dyld.c).
struct exit_handler { void (*fn)(void *); void *arg; void *dso; struct exit_handler *next; };
static struct exit_handler *exit_handlers;

int __cxa_atexit(void (*fn)(void *), void *arg, void *dso)
{
	struct exit_handler *h = malloc(sizeof *h);
	if (!h) return -1;
	h->fn = fn; h->arg = arg; h->dso = dso; h->next = exit_handlers;
	exit_handlers = h;
	return 0;
}

int atexit(void (*fn)(void)) { return __cxa_atexit((void (*)(void *))fn, 0, 0); }

static void run_exit_handlers(const void *dso)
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

void __cxa_finalize(const void *dso) { run_exit_handlers(dso); }

extern void __stdio_exit(void);
void exit(int status)
{
	run_exit_handlers(0);
	__stdio_exit();
	_exit(status);
}

__attribute__((used, constructor)) static void libsystem_libc_init(int argc, char **argv, char **envp, char **apple)
{
	libc_init(argc, argv, envp, apple);
}
#endif

