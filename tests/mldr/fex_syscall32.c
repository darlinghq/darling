#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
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

// The i386 numbers the table translates (asm/unistd_32.h).
static const uint32_t g_translated[] = {
	1, 3, 4, 6, 252,
	5, 295,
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
	test_exit();
	test_core();
	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
