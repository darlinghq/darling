#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "fex/fex_guest_alloc32.h"
#include "fex/fex_syscall32.h"

// The i386 dispatcher called with guest registers, on guest memory below 4 GiB, against the real host kernel.

static int failures = 0;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// x86 open flags from the public headers, not from the code under test.
#define O_CREAT_X86     0100
#define O_TRUNC_X86     01000
#define O_DIRECTORY_X86 0200000
#define O_NOFOLLOW_X86  0400000
#define O_LARGEFILE_X86 0100000
#define AT_FDCWD_I386   ((uint32_t)-100)

static uint8_t* g_mem; // 64 KiB of guest memory below 4 GiB
static size_t g_used;

static uint32_t guest(const void* p)
{
	return (uint32_t)(uintptr_t)p;
}

// A buffer in guest memory.
static uint8_t* gbuf(size_t len)
{
	uint8_t* p = g_mem + g_used;
	g_used += (len + 15) & ~(size_t)15;
	memset(p, 0, len);
	return p;
}

static uint32_t gstr(const char* s)
{
	uint8_t* p = gbuf(strlen(s) + 1);
	memcpy(p, s, strlen(s) + 1);
	return guest(p);
}

// One syscall as the guest makes it: the result is what the guest finds in eax, as a signed 32-bit value.
static long sys6(uint32_t nr, const uint32_t a[6])
{
	struct fex_i386_state st;
	memset(&st, 0, sizeof(st));
	st.eax = nr;
	st.ebx = a[0];
	st.ecx = a[1];
	st.edx = a[2];
	st.esi = a[3];
	st.edi = a[4];
	st.ebp = a[5];
	long ret = fex_linux_syscall32_dispatch(&st);
	return ret == (int32_t)st.eax ? (int32_t)st.eax : -9999;
}
#define SYS(nr, ...) sys6((nr), (uint32_t[6]) { __VA_ARGS__ })

static uint64_t field(const uint8_t* buf, size_t offset, size_t size)
{
	uint64_t v = 0;
	memcpy(&v, buf + offset, size);
	return v;
}

// The i386 numbers the table translates (asm/unistd_32.h).
static const uint32_t g_translated[] = {
	1, 3, 4, 6, 252,
	5, 295,
	19, 140, 183,
	20, 64, 158, 199, 200, 201, 202, 224, 355,
	10, 12, 33, 38, 39, 40, 85, 195, 196, 197, 300,
	13, 78, 162, 265, 266, 267,
};

static void test_table(void)
{
	int bad = 0, translated = 0, unsupported = 0;
	for (size_t i = 0; i < sizeof(g_translated) / sizeof(g_translated[0]); i++)
		bad += !fex_syscall32_is_translated(g_translated[i]) || !fex_syscall32_name(g_translated[i]);
	for (uint32_t nr = 0; nr < FEX_SYSCALL32_MAX; nr++) {
		translated += fex_syscall32_is_translated(nr);
		unsupported += !fex_syscall32_is_translated(nr) && fex_syscall32_name(nr) != NULL;
	}
	check(bad == 0 && translated == (int)(sizeof(g_translated) / sizeof(g_translated[0])), "the table translates exactly the numbers it names");
	check(unsupported >= 20, "and names the calls it does not translate yet");

	// Every number that is not translated, named or not, fails with ENOSYS (in a child: it reports on stderr).
	int wrong = 0;
	for (uint32_t nr = 0; nr < FEX_SYSCALL32_MAX + 3; nr++) {
		if (fex_syscall32_is_translated(nr))
			continue;
		pid_t pid = fork();
		if (pid == 0) {
			dup2(open("/dev/null", O_WRONLY), 2);
			_exit(SYS(nr, 0, 0, 0, 0, 0, 0) == -ENOSYS ? 0 : 1);
		}
		int status;
		waitpid(pid, &status, 0);
		wrong += !(WIFEXITED(status) && WEXITSTATUS(status) == 0);
	}
	check(wrong == 0, "every call that is not translated returns -ENOSYS");
}

static void test_diagnostic(void)
{
	int pipefd[2];
	pipe(pipefd);
	pid_t pid = fork();
	if (pid == 0) {
		dup2(pipefd[1], 2);
		SYS(11, 0, 0, 0, 0, 0, 0);
		SYS(11, 0, 0, 0, 0, 0, 0);
		SYS(399, 0, 0, 0, 0, 0, 0);
		_exit(0);
	}
	close(pipefd[1]);
	char text[1024] = "";
	for (size_t len = 0, n; len < sizeof(text) - 1 && (n = (size_t)read(pipefd[0], text + len, sizeof(text) - 1 - len)) > 0;)
		len += n;
	close(pipefd[0]);
	waitpid(pid, NULL, 0);
	const char* first = strstr(text, "syscall 11 (execve)");
	check(first != NULL, "an untranslated call is reported on stderr by number and name");
	check(first && !strstr(first + 1, "syscall 11 (execve)"), "once per number");
	check(strstr(text, "syscall 399 (not in the table)") != NULL, "a number the table does not know is reported too");
}

static void test_ids(void)
{
	check(SYS(20, 0, 0, 0, 0, 0, 0) == getpid() && SYS(64, 0, 0, 0, 0, 0, 0) == getppid(), "getpid and getppid");
	check(SYS(224, 0, 0, 0, 0, 0, 0) == getpid() && SYS(199, 0, 0, 0, 0, 0, 0) == (long)getuid() &&
		SYS(200, 0, 0, 0, 0, 0, 0) == (long)getgid(), "gettid, getuid32, getgid32");
	check(SYS(201, 0, 0, 0, 0, 0, 0) == (long)geteuid() && SYS(202, 0, 0, 0, 0, 0, 0) == (long)getegid(), "geteuid32, getegid32");
	uint8_t* rnd = gbuf(16);
	check(SYS(355, guest(rnd), 16, 0, 0, 0, 0) == 16 && SYS(158, 0, 0, 0, 0, 0, 0) == 0, "getrandom and sched_yield");
}

static void test_exit(void)
{
	pid_t pid = fork();
	if (pid == 0) {
		SYS(252, 37, 0, 0, 0, 0, 0);
		_exit(1);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 37, "exit_group ends the process with the guest's status");
}

static void test_core(void)
{
	char name[64];
	snprintf(name, sizeof(name), "t32core.%d", getpid());
	long fd = SYS(5, gstr(name), O_CREAT_X86 | 1 /* O_WRONLY */ | O_TRUNC_X86, 0644, 0, 0, 0);
	check(fd >= 0, "open with the x86 flag values creates a file");
	check(SYS(4, fd, gstr("hello, i386"), 11, 0, 0, 0) == 11, "write");
	check(SYS(6, fd, 0, 0, 0, 0, 0) == 0 && SYS(6, fd, 0, 0, 0, 0, 0) == -EBADF, "close, and a second close is EBADF");

	fd = SYS(295, AT_FDCWD_I386, gstr(name), O_LARGEFILE_X86, 0, 0, 0);
	check(fd >= 0, "openat(AT_FDCWD) with O_LARGEFILE succeeds");
	uint8_t* in = gbuf(32);
	check(SYS(3, fd, guest(in), 32, 0, 0, 0) == 11 && !memcmp(in, "hello, i386", 11), "read gets what was written");
	check(SYS(5, gstr(name), O_DIRECTORY_X86, 0, 0, 0, 0) == -ENOTDIR && SYS(295, AT_FDCWD_I386, gstr(name), O_DIRECTORY_X86, 0, 0, 0) == -ENOTDIR, "an x86 open flag that differs on the host is translated by open and openat");
	SYS(6, fd, 0, 0, 0, 0, 0);
	unlink(name);

	check(SYS(5, gstr("t32nonexistent"), 0, 0, 0, 0, 0) == -ENOENT, "open of a missing file is ENOENT");
	check(SYS(3, 9999, guest(in), 1, 0, 0, 0) == -EBADF, "an error keeps its negative errno");
	int zero = open("/dev/zero", O_RDONLY);
	check(SYS(3, zero, 0xfffffff0u, 1, 0, 0, 0) == -EFAULT, "a buffer outside the mapped memory is EFAULT");
	close(zero);
}

static void test_io(void)
{
	char name[64];
	snprintf(name, sizeof(name), "t32io.%d", getpid());
	int hf = open(name, O_CREAT | O_RDWR, 0644);
	write(hf, "hello, i386", 11);
	uint8_t* in = gbuf(32);
	check(SYS(19, hf, 7, 0, 0, 0, 0) == 7 && SYS(3, hf, guest(in), 32, 0, 0, 0) == 4 && !memcmp(in, "i386", 4), "lseek(SEEK_SET)");
	check(SYS(19, hf, (uint32_t)-4, 2, 0, 0, 0) == 7, "lseek(SEEK_END) with a negative offset");
	uint8_t* pos = gbuf(8);
	check(SYS(140, hf, 0, 3, guest(pos), 0, 0) == 0 && field(pos, 0, 8) == 3, "_llseek stores the 64-bit position");
	check(SYS(140, hf, 1, 0, guest(pos), 0, 0) == 0 && field(pos, 0, 8) == 0x100000000ULL, "_llseek beyond 4 GiB");
	check(SYS(140, hf, 0, 0, 0xfffffff0u, 0, 0) == -EFAULT, "_llseek with a bad result pointer is EFAULT");
	ftruncate(hf, 3LL << 30);
	check(SYS(19, hf, 0, 2, 0, 0, 0) == -EOVERFLOW, "lseek to a position beyond 2 GiB is EOVERFLOW (_llseek is the call for those)");
	check(SYS(140, hf, 0, 0, guest(pos), 2, 0) == 0 && field(pos, 0, 8) == 3ULL << 30, "_llseek takes its whence from the fifth argument");
	close(hf);
	unlink(name);
	uint8_t* cwd = gbuf(256);
	long n = SYS(183, guest(cwd), 256, 0, 0, 0, 0);
	check(n > 1 && n < 256 && (size_t)n == strlen((char*)cwd) + 1, "getcwd returns the length with its NUL");
}

static void test_paths(void)
{
	char dir[64];
	snprintf(dir, sizeof(dir), "t32dir.%d", getpid());
	check(SYS(39, gstr(dir), 0755, 0, 0, 0, 0) == 0, "mkdir");
	check(SYS(39, gstr(dir), 0755, 0, 0, 0, 0) == -EEXIST, "mkdir of an existing directory is EEXIST");
	check(SYS(33, gstr(dir), 0, 0, 0, 0, 0) == 0 && SYS(33, gstr("t32nonexistent"), 0, 0, 0, 0, 0) == -ENOENT, "access");
	check(SYS(33, gstr(dir), 0 /* F_OK */, 0, 0, 0, 0) == 0 && SYS(33, gstr("/proc/version"), 1 /* X_OK */, 0, 0, 0, 0) == -EACCES, "access checks its mode");
	check(SYS(12, gstr(dir), 0, 0, 0, 0, 0) == 0, "chdir into it");

	int fd = open("data", O_CREAT | O_WRONLY, 0644);
	write(fd, "hello, i386", 11);
	close(fd);
	uint8_t* st = gbuf(96);
	long gfd = open("data", O_RDONLY);
	check(SYS(197, gfd, guest(st), 0, 0, 0, 0) == 0, "fstat64");
	check(field(st, 44, 8) == 11 && (field(st, 16, 4) & 0170000) == 0100000 && field(st, 20, 4) == 1, "its size, type and link count");
	check(field(st, 88, 8) != 0 && (field(st, 88, 8) & 0xffffffff) == field(st, 12, 4), "its inode in both places");
	close(gfd);
	check(SYS(195, gstr("data"), guest(st), 0, 0, 0, 0) == 0 && field(st, 44, 8) == 11, "stat64");
	check(SYS(195, gstr("nonexistent"), guest(st), 0, 0, 0, 0) == -ENOENT, "stat64 of a missing file is ENOENT");
	check(SYS(300, AT_FDCWD_I386, gstr("data"), guest(st), 0, 0, 0) == 0 && field(st, 44, 8) == 11, "fstatat64");

	check(symlink("data", "link") == 0, "a symlink is made on the host");
	check(SYS(300, AT_FDCWD_I386, gstr("link"), guest(st), 0x100, 0, 0) == 0 && field(st, 44, 8) == 4, "fstatat64 passes AT_SYMLINK_NOFOLLOW");
	check(SYS(196, gstr("link"), guest(st), 0, 0, 0, 0) == 0 && (field(st, 16, 4) & 0170000) == 0120000 && field(st, 44, 8) == 4,
		"lstat64 describes the link itself");
	uint8_t* target = gbuf(16);
	check(SYS(85, gstr("link"), guest(target), 16, 0, 0, 0) == 4 && !memcmp(target, "data", 4), "readlink");
	check(SYS(5, gstr("link"), O_NOFOLLOW_X86, 0, 0, 0, 0) == -ELOOP, "O_NOFOLLOW has the x86 value and is honoured");
	check(SYS(5, gstr("."), O_DIRECTORY_X86, 0, 0, 0, 0) >= 0 && SYS(5, gstr("data"), O_DIRECTORY_X86, 0, 0, 0, 0) == -ENOTDIR,
		"O_DIRECTORY has the x86 value and is honoured");

	check(SYS(38, gstr("data"), gstr("moved"), 0, 0, 0, 0) == 0 && SYS(33, gstr("moved"), 0, 0, 0, 0) == 0, "rename");
	check(SYS(10, gstr("moved"), 0, 0, 0, 0, 0) == 0 && SYS(10, gstr("link"), 0, 0, 0, 0, 0) == 0, "unlink");
	check(SYS(12, gstr(".."), 0, 0, 0, 0, 0) == 0 && SYS(40, gstr(dir), 0, 0, 0, 0, 0) == 0, "rmdir");
}

static void on_alarm(int sig)
{
	(void)sig;
}

static void test_time(void)
{
	uint8_t* ts = gbuf(8);
	long r = SYS(265, 0 /* CLOCK_REALTIME */, guest(ts), 0, 0, 0, 0);
	struct timespec host;
	clock_gettime(CLOCK_REALTIME, &host);
	int32_t sec;
	memcpy(&sec, ts, 4);
	check(r == 0 && sec > 1700000000 && sec <= host.tv_sec, "clock_gettime(CLOCK_REALTIME) writes 32-bit seconds");
	check(SYS(265, 1, guest(ts), 0, 0, 0, 0) == 0 && SYS(266, 1, guest(ts), 0, 0, 0, 0) == 0, "monotonic clock and clock_getres");
	check(SYS(265, 999, guest(ts), 0, 0, 0, 0) == -EINVAL, "a bad clock id is EINVAL");
	uint8_t* tv = gbuf(8);
	uint8_t* tz = gbuf(8);
	memset(tz, 0xff, 8);
	check(SYS(78, guest(tv), guest(tz), 0, 0, 0, 0) == 0 && field(tz, 0, 8) == 0, "gettimeofday, with a zeroed timezone");
	int32_t usec;
	memcpy(&sec, tv, 4);
	memcpy(&usec, tv + 4, 4);
	check(sec > 1700000000 && usec >= 0 && usec < 1000000, "with seconds and microseconds");
	long t = SYS(13, 0, 0, 0, 0, 0, 0);
	check(t >= sec && t <= sec + 5, "time");

	int32_t req[2] = { 0, 20 * 1000 * 1000 };
	uint8_t* rq = gbuf(8);
	memcpy(rq, req, 8);
	struct timespec before, after;
	clock_gettime(CLOCK_MONOTONIC, &before);
	check(SYS(162, guest(rq), 0, 0, 0, 0, 0) == 0, "nanosleep");
	clock_gettime(CLOCK_MONOTONIC, &after);
	long ms = (after.tv_sec - before.tv_sec) * 1000 + (after.tv_nsec - before.tv_nsec) / 1000000;
	check(ms >= 19 && ms < 1000, "for the requested 20 ms");
	check(SYS(267, 1, 0, guest(rq), 0, 0, 0) == 0, "clock_nanosleep");
	int32_t past[2] = { (int32_t)before.tv_sec - 1, 0 };
	memcpy(rq, past, 8);
	check(SYS(267, 1, 1 /* TIMER_ABSTIME */, guest(rq), 0, 0, 0) == 0, "clock_nanosleep with an absolute time in the past returns at once");
	// A signal ends a long sleep early: the time left comes back as a 32-bit timespec.
	struct sigaction sa = { .sa_handler = on_alarm };
	sigaction(SIGALRM, &sa, NULL);
	int32_t longreq[2] = { 0, 500 * 1000 * 1000 };
	memcpy(rq, longreq, 8);
	uint8_t* left = gbuf(8);
	setitimer(ITIMER_REAL, &(struct itimerval) { .it_value = { 0, 20000 } }, NULL);
	int32_t left_sec, left_nsec;
	long er = SYS(162, guest(rq), guest(left), 0, 0, 0, 0);
	memcpy(&left_sec, left, 4);
	memcpy(&left_nsec, left + 4, 4);
	check(er == -EINTR && left_sec == 0 && left_nsec > 300 * 1000 * 1000 && left_nsec < 500 * 1000 * 1000, "an interrupted nanosleep reports the time left");
	int32_t bad[2] = { 0, 2000000000 };
	memcpy(rq, bad, 8);
	check(SYS(162, guest(rq), 0, 0, 0, 0, 0) == -EINVAL, "a bad timespec is EINVAL");
}

int main(void)
{
	struct fex_guest_space32* space = fex_guest32_default();
	long mem = fex_guest32_mmap(space, 0, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (mem < 0 || mem >= (1L << 32)) {
		printf("FAIL: no guest memory (%ld)\n", mem);
		return 1;
	}
	g_mem = (uint8_t*)(uintptr_t)mem;
	setvbuf(stdout, NULL, _IOLBF, 0); // a forked child must not carry unwritten output

	test_table();
	test_diagnostic();
	test_ids();
	test_exit();
	test_core();
	test_io();
	test_paths();
	test_time();
	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
