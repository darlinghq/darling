#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/capability.h>
#include <linux/sem.h>
#include <linux/shm.h>
#include <math.h>
#include <net/if.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_dlsym32.h"
#include "emu/emu_elfcalls32.h"
#include "emu/emu_hostobj32.h"
#include "emu/emu_x11_thunks.h"
#include "emu/emu_syscall32.h"
#include "emu/emu_bridge.h"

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

// One syscall as the guest makes it: the result is a negative errno or what the guest finds in eax (an address
// above 2 GiB is positive here).
static long sys6(uint32_t nr, const uint32_t a[6])
{
	struct emu_i386_state st;
	memset(&st, 0, sizeof(st));
	st.eax = nr;
	st.ebx = a[0];
	st.ecx = a[1];
	st.edx = a[2];
	st.esi = a[3];
	st.edi = a[4];
	st.ebp = a[5];
	long ret = emu_linux_syscall32_dispatch(&st);
	return (uint32_t)ret == st.eax ? ret : -9999;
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
	19, 140, 180, 181, 183, 184, 185, 193, 194, 324, 333, 334, 347, 348,
	20, 64, 158, 199, 200, 201, 202, 220, 224, 240, 318, 355,
	9, 10, 12, 15, 33, 36, 38, 39, 40, 60, 61, 83, 85, 94, 118, 133, 148,
	195, 196, 197, 198, 207, 212, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237,
	271, 296, 297, 298, 300, 301, 302, 303, 304, 305, 306, 307, 320, 344, 353, 437, 439,
	13, 78, 104, 105, 162, 265, 266, 267,
	41, 42, 63, 142, 145, 146, 168, 254, 255, 256, 291, 292, 293, 308, 309, 319, 322, 323, 325, 326, 327, 328, 329, 330, 331, 332, 356, 434,
	45, 75, 77, 91, 116, 125, 144, 150, 151, 163, 191, 192, 218, 219, 268, 269, 340,
	54, 74, 102, 121, 122,
	55, 143, 221,
	243, 244,
	2, 7, 11, 37, 57, 65, 66, 96, 97, 114, 132, 136, 147, 172, 173, 174, 175, 176, 177, 178, 179, 186, 270, 284,
	187, 239, 383,
	117, 393, 394, 395, 396, 397, 398, 420,
};

static void test_table(void)
{
	int bad = 0, translated = 0, unsupported = 0;
	for (size_t i = 0; i < sizeof(g_translated) / sizeof(g_translated[0]); i++)
		bad += !emu_syscall32_is_translated(g_translated[i]) || !emu_syscall32_name(g_translated[i]);
	for (uint32_t nr = 0; nr < EMU_SYSCALL32_MAX; nr++) {
		translated += emu_syscall32_is_translated(nr);
		unsupported += !emu_syscall32_is_translated(nr) && emu_syscall32_name(nr) != NULL;
	}
	check(bad == 0 && translated == (int)(sizeof(g_translated) / sizeof(g_translated[0])), "the table translates exactly the numbers it names");
	check(unsupported >= 15, "and names the calls it does not translate yet");

	// Every number that is not translated, named or not, fails with ENOSYS (in a child: it reports on stderr).
	int wrong = 0;
	for (uint32_t nr = 0; nr < EMU_SYSCALL32_MAX + 3; nr++) {
		if (emu_syscall32_is_translated(nr))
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
		SYS(190, 0, 0, 0, 0, 0, 0);
		SYS(190, 0, 0, 0, 0, 0, 0);
		SYS(399, 0, 0, 0, 0, 0, 0);
		_exit(0);
	}
	close(pipefd[1]);
	char text[1024] = "";
	for (size_t len = 0, n; len < sizeof(text) - 1 && (n = (size_t)read(pipefd[0], text + len, sizeof(text) - 1 - len)) > 0;)
		len += n;
	close(pipefd[0]);
	waitpid(pid, NULL, 0);
	const char* first = strstr(text, "syscall 190 (vfork)");
	check(first != NULL, "an untranslated call is reported on stderr by number and name");
	check(first && !strstr(first + 1, "syscall 190 (vfork)"), "once per number");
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

// capget is 184 and capset 185 on i386. Their structs hold only 32-bit fields: the guest's layout is the host's.
static void test_caps(void)
{
	struct __user_cap_header_struct* hdr = (void*)gbuf(sizeof(*hdr));
	struct __user_cap_data_struct* data = (void*)gbuf(2 * sizeof(*data));
	struct __user_cap_data_struct host[2], now[2];
	hdr->version = 0x20080522;
	check(syscall(SYS_capget, hdr, host) == 0 && SYS(184, guest(hdr), guest(data), 0, 0, 0, 0) == 0 &&
		!memcmp(data, host, sizeof(host)), "capget gives the host's three capability sets");
	check(SYS(184, 0xfffffff0u, guest(data), 0, 0, 0, 0) == -EFAULT &&
		SYS(184, guest(hdr), 0xfffffff0u, 0, 0, 0, 0) == -EFAULT &&
		SYS(185, guest(hdr), 0xfffffff0u, 0, 0, 0, 0) == -EFAULT, "capget and capset reject bad pointers");
	hdr->version = 1;
	check(SYS(184, guest(hdr), guest(data), 0, 0, 0, 0) == -EINVAL, "capget rejects an invalid version");
	hdr->version = 1;
	check(SYS(185, guest(hdr), guest(data), 0, 0, 0, 0) == -EINVAL, "capset rejects an invalid version");

	struct __user_cap_header_struct query = { 1, 0 };
	hdr->version = 1;
	check(syscall(SYS_capget, &query, NULL) == 0 && SYS(184, guest(hdr), 0, 0, 0, 0, 0) == 0 &&
		hdr->version == query.version, "capget without data reports the host's version");
	hdr->version = _LINUX_CAPABILITY_VERSION_1;
	memset(data, 0xee, 2 * sizeof(*data));
	check(SYS(184, guest(hdr), guest(data), 0, 0, 0, 0) == 0 && !memcmp(data, host, sizeof(*data)) &&
		data[1].effective == 0xeeeeeeeeu, "a version 1 capget writes one element");

	fflush(stdout);
	pid_t pid = fork();
	if (pid == 0) {
		int before = failures;
		// a user namespace of its own gives the child every capability in it, whoever runs the test
		if (unshare(CLONE_NEWUSER) != 0)
			_exit(77);
		const uint32_t dac = 1u << CAP_DAC_OVERRIDE | 1u << CAP_DAC_READ_SEARCH;
		hdr->version = 0x20080522;
		if (syscall(SYS_capget, hdr, host) != 0 || (host[0].effective & dac) != dac)
			_exit(77);
		memcpy(data, host, sizeof(host));
		data[0].effective &= ~dac;
		check(SYS(185, guest(hdr), guest(data), 0, 0, 0, 0) == 0 && syscall(SYS_capget, hdr, now) == 0 &&
			!(now[0].effective & dac) && now[0].permitted == host[0].permitted, "capset clears the DAC capabilities");
		data[0].effective |= dac;
		check(SYS(185, guest(hdr), guest(data), 0, 0, 0, 0) == 0 && syscall(SYS_capget, hdr, now) == 0 &&
			!memcmp(now, host, sizeof(host)), "capset sets them again");
		fflush(stdout);
		_exit(failures != before);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	if (WIFEXITED(status) && WEXITSTATUS(status) == 77)
		printf("SKIP: capset (no capabilities in an unprivileged user namespace)\n");
	else
		check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the capset child passes");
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
	check(SYS(181, hf, gstr("high64"), 6, 5, 1, 0) == 6, "pwrite64 writes beyond 4 GiB using (lo, hi)");
	memset(in, 0, 16);
	check(SYS(180, hf, guest(in), 6, 5, 1, 0) == 6 && !memcmp(in, "high64", 6), "pread64 reads back at 64-bit offset");
	check(SYS(180, hf, 0xfffffff8u, 16, 0, 0, 0) == -EFAULT && SYS(181, hf, 0xfffffff8u, 16, 0, 0, 0) == -EFAULT, "pread64/pwrite64 reject buffers crossing 4 GiB");
	struct { uint32_t base, len; }* pv = (void*)gbuf(16);
	pv[0].base = gstr("vec");
	pv[0].len = 3;
	pv[1].base = gstr("64!");
	pv[1].len = 3;
	check(SYS(334, hf, guest(pv), 2, 16, 1, 0) == 6, "pwritev writes at 64-bit (lo, hi) offset");
	memset(in, 0, 16);
	pv[0].base = guest(in);
	pv[0].len = 3;
	pv[1].base = guest(in + 3);
	pv[1].len = 3;
	check(SYS(333, hf, guest(pv), 2, 16, 1, 0) == 6 && !memcmp(in, "vec64!", 6), "preadv reads at 64-bit (lo, hi) offset");
	check(SYS(333, hf, guest(pv), 2, 0, 0xffffffffu, 0) == -EINVAL, "preadv with negative 64-bit offset returns EINVAL");
	{
		// process_vm_readv/writev take 32-bit iovec arrays for both the local and the remote side
		uint8_t* src = gbuf(8);
		uint8_t* dst = gbuf(8);
		memcpy(src, "pvmrw!", 6);
		memset(dst, 0, 8);
		struct { uint32_t base, len; }* li = (void*)gbuf(16);
		struct { uint32_t base, len; }* ri = (void*)gbuf(16);
		li[0].base = guest(dst);
		li[0].len = 2;
		li[1].base = guest(dst + 2);
		li[1].len = 4;
		ri[0].base = guest(src);
		ri[0].len = 6;
		check(SYS(347, getpid(), guest(li), 2, guest(ri), 1, 0) == 6 && !memcmp(dst, "pvmrw!", 6), "process_vm_readv copies through 32-bit iovecs");
		memset(src, 0, 8);
		li[0].base = guest(dst);
		li[0].len = 3;
		li[1].base = guest(dst + 3);
		li[1].len = 3;
		ri[0].base = guest(src);
		ri[0].len = 6;
		check(SYS(348, getpid(), guest(li), 2, guest(ri), 1, 0) == 6 && !memcmp(src, "pvmrw!", 6), "process_vm_writev copies through 32-bit iovecs");
		check(SYS(347, getpid(), guest(li), 2000, guest(ri), 1, 0) == -EINVAL, "process_vm_readv with more than 1024 local iovecs returns EINVAL");
		check(SYS(348, getpid(), guest(li), 2, guest(ri), 2000, 0) == -EINVAL, "process_vm_writev with more than 1024 remote iovecs returns EINVAL");
		check(SYS(347, getpid(), guest(li), 2, guest(ri), 1, 1) == -EINVAL, "process_vm_readv with nonzero flags returns EINVAL");
		check(SYS(347, getpid(), 0xfffffff0u, 2, guest(ri), 1, 1) == -EINVAL, "process_vm_readv checks flags before reading the iovecs");
		li[0].len = 0;
		li[1].len = 0;
		check(SYS(347, getpid(), guest(li), 2, 0xfffffff0u, 1, 0) == 0, "process_vm_readv with zero local bytes returns 0 without reading the remote iovecs");
		memset(dst, 0, 8);
		li[0].base = guest(dst);
		li[0].len = 0;
		li[1].base = guest(dst);
		li[1].len = 6;
		ri[0].len = 6;
		check(SYS(347, getpid(), guest(li), 2, guest(ri), 1, 0) == 6 && !memcmp(dst, "pvmrw!", 6), "process_vm_readv sums every local iovec, not only the first");
		check(SYS(347, getpid(), 0xfffffff0u, 2, guest(ri), 1, 0) == -EFAULT, "process_vm_readv with an unreadable local iovec array returns EFAULT");
	}
	check(SYS(194, hf, 12, 1, 0, 0, 0) == 0 && SYS(140, hf, 0, 0, guest(pos), 2, 0) == 0 && field(pos, 0, 8) == 0x10000000cULL, "ftruncate64 sets 64-bit file size");
	// fallocate passes its offset and length as two registers each
	check(SYS(324, hf, 0, 0, 1, 16, 0) == 0 && SYS(140, hf, 0, 0, guest(pos), 2, 0) == 0 && field(pos, 0, 8) == 0x100000010ULL,
		"fallocate extends the file to offset + length");
	close(hf);
	check(SYS(193, gstr(name), 9, 0, 0, 0, 0) == 0, "truncate64 shrinks file by path");
	check(SYS(193, 0xfffffff8u, 0, 0, 0, 0, 0) == -EFAULT, "truncate64 rejects bad path pointer");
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

static void test_misc(void)
{
	uint8_t* u = gbuf(390);
	check(SYS(122, guest(u), 0, 0, 0, 0, 0) == 0 && !strcmp((char*)u, "Linux"), "uname");
	check(!strcmp((char*)u + 4 * 65, "i686"), "reports the machine of an i386 guest, not the host's");
	long ch = SYS(61, 0, 0, 0, 0, 0, 0);
	check(ch == -EFAULT || ch == -EPERM, "chroot reaches the kernel");
	long sh = SYS(74, 0, (uint32_t)-1, 0, 0, 0, 0);
	check(sh == -EPERM || sh == -EINVAL, "sethostname reaches the kernel");
	long sd = SYS(121, 0, (uint32_t)-1, 0, 0, 0, 0);
	check(sd == -EPERM || sd == -EINVAL, "setdomainname reaches the kernel");
	long mfd = SYS(356, gstr("emu32-test"), 0, 0, 0, 0, 0);
	check(mfd >= 0, "memfd_create returns a descriptor");
	if (mfd >= 0)
		close((int)mfd);
	long pfd = SYS(434, (uint32_t)getpid(), 0, 0, 0, 0, 0);
	check(pfd >= 0, "pidfd_open returns a descriptor for self");
	if (pfd >= 0)
		close((int)pfd);

	int p[2];
	pipe(p);
	write(p[1], "abc", 3);
	uint8_t* n = gbuf(4);
	check(SYS(54, p[0], 0x541b /* FIONREAD */, guest(n), 0, 0, 0) == 0 && field(n, 0, 4) == 3, "ioctl FIONREAD");
	check(SYS(54, p[0], 0x5413 /* TIOCGWINSZ */, guest(gbuf(8)), 0, 0, 0) == -ENOTTY, "an ioctl on the wrong kind of file reaches the kernel (ENOTTY)");
	int null = open("/dev/null", O_WRONLY);
	dup2(null, 2);
	int err[2];
	pipe(err);
	pid_t pid = fork();
	if (pid == 0) {
		dup2(err[1], 2);
		_exit(SYS(54, 1, 0x4b50 /* KDGKBTYPE */, 0, 0, 0, 0) == -ENOSYS ? 0 : 1);
	}
	close(err[1]);
	char text[256] = "";
	read(err[0], text, sizeof(text) - 1);
	int status;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0 && strstr(text, "ioctl 0x4b50 on fd 1") != NULL, "an ioctl that is not translated is ENOSYS and named");
	close(p[0]);
	close(p[1]);
}

static void test_fcntl(void)
{
	int fd = open("/dev/null", O_RDONLY);
	check(SYS(221, fd, 1 /* F_GETFD */, 0, 0, 0, 0) == 0 && SYS(55, fd, 2 /* F_SETFD */, 1, 0, 0, 0) == 0 && SYS(221, fd, 1, 0, 0, 0, 0) == 1, "fcntl descriptor flags");
	long dup = SYS(221, fd, 1030 /* F_DUPFD_CLOEXEC */, 50, 0, 0, 0);
	check(dup >= 50 && SYS(55, dup, 1, 0, 0, 0, 0) == 1, "F_DUPFD_CLOEXEC");
	long fl = SYS(221, fd, 3 /* F_GETFL */, 0, 0, 0, 0);
	check(fl >= 0 && (fl & O_LARGEFILE_X86) && !(fl & 0400000), "F_GETFL reports the host's O_LARGEFILE with the x86 value");
	check(SYS(221, fd, 4 /* F_SETFL */, 04000 /* O_NONBLOCK */, 0, 0, 0) == 0 && (SYS(221, fd, 3, 0, 0, 0, 0) & 04000), "F_SETFL");
	check(SYS(221, 9999, 1, 0, 0, 0, 0) == -EBADF, "an error is the kernel's");
	char lfn[64];
	snprintf(lfn, sizeof(lfn), "t32lk.%d", getpid());
	int lfd = open(lfn, O_CREAT | O_RDWR | O_TRUNC, 0600);
	int other = open(lfn, O_RDWR);
	unlink(lfn);
	uint8_t* lk = gbuf(24);
	int16_t wr = F_WRLCK, un = F_UNLCK;
	memcpy(lk, &wr, 2);
	check(SYS(55, lfd, 6 /* F_SETLK */, guest(lk), 0, 0, 0) == 0 && SYS(55, lfd, 5 /* F_GETLK */, guest(lk), 0, 0, 0) == 0 &&
		field(lk, 0, 2) == F_UNLCK, "fcntl 16-byte F_SETLK and F_GETLK");
	memset(lk, 0, 24);
	int64_t off64 = 1LL << 33;
	memcpy(lk, &wr, 2);
	memcpy(lk + 4, &off64, 8);
	check(SYS(221, lfd, 14 /* F_SETLKW64 */, guest(lk), 0, 0, 0) == 0 &&
		SYS(221, lfd, 12 /* F_GETLK64 */, guest(lk), 0, 0, 0) == 0 && field(lk, 0, 2) == F_UNLCK, "fcntl64 24-byte F_SETLKW64 and F_GETLK64");
	memcpy(lk, &un, 2);
	SYS(221, lfd, 13 /* F_SETLK64 */, guest(lk), 0, 0, 0);
	// A separate open in this process conflicts. The returned lock has a 64-bit offset and no owning PID.
	memset(lk, 0, 24);
	memcpy(lk, &wr, 2);
	memcpy(lk + 4, &off64, 8);
	check(SYS(221, lfd, 37 /* F_OFD_SETLK */, guest(lk), 0, 0, 0) == 0 &&
		SYS(221, other, 37, guest(lk), 0, 0, 0) == -EAGAIN, "fcntl64 OFD locks belong to the open description");
	check(SYS(221, lfd, 36 /* F_OFD_GETLK */, guest(lk), 0, 0, 0) == 0 && field(lk, 0, 2) == F_UNLCK,
		"fcntl64 ignores the open description's own OFD lock");
	memcpy(lk, &wr, 2);
	check(SYS(221, other, 36, guest(lk), 0, 0, 0) == 0 &&
		field(lk, 0, 2) == F_WRLCK && field(lk, 4, 8) == (uint64_t)off64 && field(lk, 20, 4) == UINT32_MAX,
		"fcntl64 reports the conflicting OFD lock");
	memcpy(lk, &un, 2);
	memset(lk + 20, 0, 4);
	check(SYS(221, lfd, 38 /* F_OFD_SETLKW */, guest(lk), 0, 0, 0) == 0, "fcntl64 releases the OFD lock");
	memcpy(lk, &wr, 2);
	check(SYS(221, other, 37 /* F_OFD_SETLK */, guest(lk), 0, 0, 0) == 0, "fcntl64 lets a separate open lock the released range");
	close(other);
	check(SYS(143, lfd, 2 | 4 /* LOCK_EX | LOCK_NB */, 0, 0, 0, 0) == 0 && SYS(143, lfd, 8 /* LOCK_UN */, 0, 0, 0, 0) == 0, "flock");
	close(lfd);
	int null = open("/dev/null", O_WRONLY);
	pid_t pid = fork();
	if (pid == 0) {
		dup2(null, 2);
		_exit(SYS(221, fd, 999, 0, 0, 0, 0) == -ENOSYS ? 0 : 1);
	}
	int status;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "an unknown fcntl command is ENOSYS (and reported)");
	close(null);
	close(dup);
	close(fd);
}

// set_thread_area with the shim's thread state in view: which descriptor the dispatcher asks it to write.
static long set_thread_area(uint8_t present, uint32_t entry, uint32_t base, struct emu_i386_state* out, uint32_t* desc)
{
	desc[0] = entry;
	desc[1] = base;
	desc[2] = 0xfffff;
	desc[3] = 0x51;
	memset(out, 0, sizeof(*out));
	out->eax = 243;
	out->ebx = guest(desc);
	out->tls_present = present;
	return emu_linux_syscall32_dispatch(out);
}

// socketcall with its arguments in guest memory, as the guest passes them.
static long sc(uint32_t call, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
{
	uint32_t* args = (uint32_t*)gbuf(24);
	uint32_t v[6] = { a0, a1, a2, a3, a4, a5 };
	memcpy(args, v, sizeof(v));
	return SYS(102, call, guest(args), 0, 0, 0, 0);
}

static void test_socket(void)
{
	uint32_t* sv = (uint32_t*)gbuf(8);
	check(sc(8, 1 /* AF_UNIX */, 1 /* SOCK_STREAM */, 0, guest(sv), 0, 0) == 0, "socketcall socketpair");
	const int a = (int)sv[0], b = (int)sv[1];
	// A failing check must end the test, not block it: every socket the test reads from gives up after 2 s.
	const struct timeval limit = { 2, 0 };
	setsockopt(a, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
	setsockopt(b, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
	check(sc(9, a, gstr("ping"), 4, 0, 0, 0) == 4, "send");
	uint8_t* in = gbuf(16);
	check(sc(10, b, guest(in), 16, 0, 0, 0) == 4 && !memcmp(in, "ping", 4), "recv");
	check(sc(11, b, gstr("pong"), 4, 0, 0, 0) == 4 && sc(12, a, guest(in), 16, 0, 0, 0) == 4 && !memcmp(in, "pong", 4), "sendto and recvfrom on a connected socket");
	uint32_t* val = (uint32_t*)gbuf(8);
	val[1] = 4;
	check(sc(15, a, 1 /* SOL_SOCKET */, 3 /* SO_TYPE */, guest(val), guest(val + 1), 0) == 0 && val[0] == 1, "getsockopt(SO_TYPE)");
	check(sc(13, a, 1 /* SHUT_WR */, 0, 0, 0, 0) == 0, "shutdown");

	// sendmsg of a descriptor and two buffers, received into two buffers with room for the descriptor.
	int pipefd[2];
	pipe(pipefd);
	write(pipefd[1], "through the pipe", 16);
	int b2[2];
	socketpair(AF_UNIX, SOCK_STREAM, 0, b2);
	setsockopt(b2[1], SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
	uint32_t* iov = (uint32_t*)gbuf(16);
	iov[0] = gstr("ab");
	iov[1] = 2;
	iov[2] = gstr("cdefg");
	iov[3] = 5;
	uint32_t* ctl = (uint32_t*)gbuf(16);
	ctl[0] = 12 + 4;
	ctl[1] = 1; // SOL_SOCKET
	ctl[2] = 1; // SCM_RIGHTS
	ctl[3] = (uint32_t)pipefd[0];
	uint32_t* msg = (uint32_t*)gbuf(28);
	msg[2] = guest(iov);
	msg[3] = 2;
	msg[4] = guest(ctl);
	msg[5] = 16;
	check(sc(16, b2[0], guest(msg), 0, 0, 0, 0) == 7, "sendmsg with two buffers and a descriptor");
	msg[3] = 2000;
	check(sc(16, b2[0], guest(msg), 0, 0, 0, 0) == -EMSGSIZE, "more than 1024 iovecs is EMSGSIZE");
	msg[3] = 2;

	uint8_t *r1 = gbuf(3), *r2 = gbuf(8);
	uint32_t* riov = (uint32_t*)gbuf(16);
	riov[0] = guest(r1);
	riov[1] = 3;
	riov[2] = guest(r2);
	riov[3] = 8;
	uint32_t* rctl = (uint32_t*)gbuf(16);
	uint32_t* rmsg = (uint32_t*)gbuf(28);
	rmsg[2] = guest(riov);
	rmsg[3] = 2;
	rmsg[4] = guest(rctl);
	rmsg[5] = 16;
	check(sc(17, b2[1], guest(rmsg), 0, 0, 0, 0) == 7 && !memcmp(r1, "abc", 3) && !memcmp(r2, "defg", 4), "recvmsg scatters the data");
	check(rmsg[5] == 16 && rctl[0] == 16 && rctl[1] == 1 && rctl[2] == 1 && !(rmsg[6] & 8 /* MSG_CTRUNC */), "and returns the control message in the guest's layout");
	uint8_t* got = gbuf(32);
	check(SYS(3, rctl[3], guest(got), 32, 0, 0, 0) == 16 && !memcmp(got, "through the pipe", 16), "the received descriptor is a working copy of the sent one");
	close(rctl[3]);

	// A control buffer too small for the descriptor: MSG_CTRUNC, no control data, nothing leaked.
	check(sc(16, b2[0], guest(msg), 0, 0, 0, 0) == 7, "the same message again");
	rmsg[5] = 12;
	memset(rctl, 0, 16);
	check(sc(17, b2[1], guest(rmsg), 0, 0, 0, 0) == 7 && rmsg[5] == 0 && (rmsg[6] & 8) && rctl[3] == 0, "a control buffer that is too small gives MSG_CTRUNC and no message");

	// A control buffer of more than 4 KiB is used up to 4 KiB (not refused), and a datagram socket with an address.
	check(sc(16, b2[0], guest(msg), 0, 0, 0, 0) == 7, "the message once more");
	uint32_t* bigctl = (uint32_t*)gbuf(5000);
	rmsg[4] = guest(bigctl);
	rmsg[5] = 5000;
	rmsg[6] = 0;
	check(sc(17, b2[1], guest(rmsg), 0, 0, 0, 0) == 7 && rmsg[5] == 16 && bigctl[3] != 0, "recvmsg with a 5000 byte control buffer delivers the descriptor");
	close((int)bigctl[3]);
	long rx = sc(1, 2 /* AF_INET */, 2 /* SOCK_DGRAM */, 0, 0, 0, 0), tx = sc(1, 2, 2, 0, 0, 0, 0);
	if (rx >= 0 && tx >= 0) {
		setsockopt((int)rx, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
		uint8_t* sin = gbuf(16);
		uint16_t inet = 2;
		memcpy(sin, &inet, 2);
		sin[4] = 127;
		sin[7] = 1;
		check(sc(2, rx, guest(sin), 16, 0, 0, 0) == 0, "bind to 127.0.0.1");
		uint32_t* slen = (uint32_t*)gbuf(8);
		slen[0] = 16;
		check(sc(6, rx, guest(sin), guest(slen), 0, 0, 0) == 0 && slen[0] == 16, "getsockname gives the port");
		check(sc(11, tx, gstr("udp!"), 4, 0, guest(sin), 16) == 4, "sendto with an address (six arguments)");
		uint8_t* from = gbuf(16);
		slen[0] = 16;
		long got = sc(12, rx, guest(in), 16, 0, guest(from), guest(slen));
		uint16_t family;
		memcpy(&family, from, 2);
		check(got == 4 && !memcmp(in, "udp!", 4) && family == 2 && slen[0] == 16 && from[4] == 127, "recvfrom gives the data and the sender's address");
	} else {
		check(0, "datagram sockets are available");
	}
	close((int)rx);
	close((int)tx);

	// A listening socket in the abstract namespace: bind, listen, connect, accept, getsockname and getpeername.
	long l = sc(1, 1, 1, 0, 0, 0, 0), c = sc(1, 1, 1, 0, 0, 0, 0);
	setsockopt((int)l, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
	uint8_t* addr = gbuf(32);
	uint16_t family = 1;
	memcpy(addr, &family, 2);
	snprintf((char*)addr + 3, 20, "t32sock%d", getpid()); // addr[2] stays NUL: abstract
	uint32_t alen = 2 + 1 + (uint32_t)strlen((char*)addr + 3);
	check(sc(2, l, guest(addr), alen, 0, 0, 0) == 0 && sc(4, l, 1, 0, 0, 0, 0) == 0, "bind and listen");
	check(sc(3, c, guest(addr), alen, 0, 0, 0) == 0, "connect");
	uint32_t* lenp = (uint32_t*)gbuf(8);
	lenp[0] = 32;
	long acc = sc(5, l, guest(gbuf(32)), guest(lenp), 0, 0, 0);
	check(acc >= 0 && lenp[0] == 2, "accept");
	lenp[0] = 32;
	check(sc(6, l, guest(gbuf(32)), guest(lenp), 0, 0, 0) == 0 && lenp[0] == alen, "getsockname gives the bound address length");
	check(sc(7, c, guest(gbuf(32)), guest(lenp), 0, 0, 0) == 0 && lenp[0] == alen, "getpeername");
	long c2 = sc(1, 1, 1, 0, 0, 0, 0);
	long acc4 = sc(3, c2, guest(addr), alen, 0, 0, 0) == 0 ? sc(18, l, 0, 0, 0x80000 /* SOCK_CLOEXEC */, 0, 0) : -1;
	check(acc4 >= 0 && (fcntl((int)acc4, F_GETFD) & FD_CLOEXEC), "accept4 passes its flags");

	check(SYS(102, 0, 0, 0, 0, 0, 0) == -EINVAL && SYS(102, 21, 0, 0, 0, 0, 0) == -EINVAL, "an unknown socketcall number is EINVAL");
	check(SYS(102, 1, 0xfffffff0u, 0, 0, 0, 0) == -EFAULT, "a bad argument array is EFAULT");
	val[0] = 1;
	check(sc(14, a, 1, 2 /* SO_REUSEADDR */, guest(val), 4, 0) == 0, "an option with the same layout on both ABIs is passed on (setsockopt SO_REUSEADDR)");
	// TCP_INFO of a socket that never connected: the state is TCP_CLOSE and no segment went either way (the probe
	// of select() on macOS's never-connected sockets), and it neither gets ENOSYS nor the message.
	int tcp = socket(AF_INET, SOCK_STREAM, 0);
	uint8_t* info = gbuf(256);
	uint32_t* infolen = (uint32_t*)gbuf(4);
	memset(info, 0xff, 256);
	infolen[0] = 256;
	long info_rc = sc(15, tcp, 6 /* IPPROTO_TCP */, 11 /* TCP_INFO */, guest(info), guest(infolen), 0);
	check(info_rc == 0 && infolen[0] >= 104 && info[0] == 7 /* TCP_CLOSE */, "getsockopt(TCP_INFO) is passed on");
	uint32_t segs[2];
	memcpy(segs, info + 136, sizeof(segs));
	check(info_rc == 0 && segs[0] == 0 && segs[1] == 0, "getsockopt(TCP_INFO) of a never-connected socket reports no segments");
	infolen[0] = 4;
	check(sc(15, tcp, 6, 11, guest(info), guest(infolen), 0) == 0 && infolen[0] == 4, "getsockopt(TCP_INFO) with a short buffer is cut short");
	check(sc(14, tcp, 6, 11, guest(info), 8, 0) != -ENOSYS, "setsockopt(TCP_INFO) reaches the kernel, which refuses it");
	close(tcp);
	int null = open("/dev/null", O_WRONLY);
	pid_t pid = fork();
	if (pid == 0) {
		dup2(null, 2);
		_exit(sc(19, 0, 0, 0, 0, 0, 0) == -ENOSYS && sc(14, a, 1, 20 /* SO_RCVTIMEO */, guest(val), 8, 0) == -ENOSYS &&
			sc(14, a, 1, 26 /* SO_ATTACH_FILTER */, guest(val), 8, 0) == -ENOSYS &&
			sc(14, a, 0 /* IPPROTO_IP */, 42 /* MCAST_JOIN_GROUP */, guest(val), 8, 0) == -ENOSYS ? 0 : 1);
	}
	int status;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "recvmmsg, a timeval option, a filter and a group join are ENOSYS (and reported)");
	close(null);
}

// The guest's memory ends at 4 GiB; the host's own memory begins there. A buffer that crosses it must be EFAULT
// before the kernel writes into the host's memory: a host page sits right above 4 GiB with a pattern in it.
static void test_bounds(void)
{
	const uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE);
	const uint32_t top = (uint32_t)(0x100000000ULL - page);
	long top_page = SYS(192, top, page, 3, 0x22 | 0x100000, (uint32_t)-1, 0);
	uint8_t* above = mmap((void*)0x100000000ULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (top_page != (long)top || above == MAP_FAILED) {
		check(0, "the top page of the 32-bit space and a host page above it are mapped");
		return;
	}
	memset(above, 0x55, page);
	struct __user_cap_header_struct* cap = (void*)gbuf(sizeof(*cap));
	cap->version = _LINUX_CAPABILITY_VERSION_3;
	*(uint32_t*)(uintptr_t)0xfffffffcu = _LINUX_CAPABILITY_VERSION_3; // a header whose pid is above 4 GiB
	check(SYS(184, guest(cap), 0xfffffff8u, 0, 0, 0, 0) == -EFAULT && SYS(185, guest(cap), 0xfffffff8u, 0, 0, 0, 0) == -EFAULT,
		"capget and capset with data that crosses 4 GiB are EFAULT");
	check(SYS(184, 0xfffffffcu, 0, 0, 0, 0, 0) == -EFAULT && SYS(185, 0xfffffffcu, guest(cap), 0, 0, 0, 0) == -EFAULT,
		"and with a header that crosses");
	size_t kept = 0;
	while (kept < page && above[kept] == 0x55)
		kept++;
	check(kept == page, "capget leaves the host memory above 4 GiB alone");
	uint32_t too_long = 2 * page, near_end = 0xffffffe0u;
	int zero = open("/dev/zero", O_RDONLY), p[2];
	pipe(p);
	check(SYS(3, zero, top, too_long, 0, 0, 0) == -EFAULT, "read into a buffer that crosses 4 GiB is EFAULT");
	check(SYS(355, top, too_long, 0, 0, 0, 0) == -EFAULT, "so is getrandom");
	uint32_t* iov = (uint32_t*)gbuf(8);
	iov[0] = top;
	iov[1] = too_long;
	check(SYS(145, zero, guest(iov), 1, 0, 0, 0) == -EFAULT, "readv with a buffer that crosses");
	check(SYS(85, gstr("/proc/self/exe"), top, too_long, 0, 0, 0) == -EFAULT, "readlink");
	check(SYS(54, 0, 0x5401 /* TCGETS */, near_end, 0, 0, 0) == -EFAULT, "ioctl with a termios that crosses");
	check(SYS(42, 0xfffffffcu, 0, 0, 0, 0, 0) == -EFAULT && SYS(331, 0xfffffffcu, 0, 0, 0, 0, 0) == -EFAULT, "pipe and pipe2 with a descriptor pair that crosses");
	check(SYS(122, near_end, 0, 0, 0, 0, 0) == -EFAULT, "uname");
	check(SYS(195, gstr("."), near_end, 0, 0, 0, 0) == -EFAULT, "stat64 (copied out through the guest-memory helper)");
	check(SYS(175, 0, 0, 0xfffffffcu, 8, 0, 0) == -EFAULT, "rt_sigprocmask");
	uint32_t sv[2];
	long pair = socketpair(AF_UNIX, SOCK_STREAM, 0, (int*)sv);
	write((int)sv[0], "data", 4);
	uint32_t* args = (uint32_t*)gbuf(24);
	uint32_t recv_args[4] = { sv[1], top, too_long, 0 };
	memcpy(args, recv_args, 16);
	check(pair == 0 && SYS(102, 10, guest(args), 0, 0, 0, 0) == -EFAULT, "socketcall recv");
	uint32_t* opt = (uint32_t*)gbuf(8);
	opt[0] = 4;
	uint32_t opt_args[5] = { sv[1], 1, 3 /* SO_TYPE */, 0xfffffffeu, guest(opt) };
	memcpy(args, opt_args, 20);
	check(SYS(102, 15, guest(args), 0, 0, 0, 0) == -EFAULT, "socketcall getsockopt");
	uint32_t pair_args[4] = { 1, 1, 0, 0xfffffffcu };
	memcpy(args, pair_args, 16);
	check(SYS(102, 8, guest(args), 0, 0, 0, 0) == -EFAULT, "socketcall socketpair");
	uint32_t* lenp = (uint32_t*)gbuf(8);
	lenp[0] = 32;
	uint32_t name_args[3] = { sv[1], 0xfffffff0u, guest(lenp) };
	memcpy(args, name_args, 12);
	check(SYS(102, 6, guest(args), 0, 0, 0, 0) == -EFAULT, "socketcall getsockname with an address buffer that crosses");
	uint32_t acc_args[4] = { sv[1], 0xfffffff0u, guest(lenp), 0 };
	memcpy(args, acc_args, 16);
	check(SYS(102, 18, guest(args), 0, 0, 0, 0) == -EFAULT, "accept4");
	uint32_t to_args[6] = { sv[1], guest(opt), 4, 0, 0xfffffff0u, 32 };
	memcpy(args, to_args, 24);
	check(SYS(102, 11, guest(args), 0, 0, 0, 0) == -EFAULT, "sendto with an address that crosses");
	uint32_t* msg = (uint32_t*)gbuf(28);
	msg[0] = 0xfffffff0u;
	msg[1] = 32;
	uint32_t msg_args[3] = { sv[1], guest(msg), 0 };
	memcpy(args, msg_args, 12);
	check(SYS(102, 16, guest(args), 0, 0, 0, 0) == -EFAULT, "sendmsg with a name that crosses");
	uint32_t* desc = (uint32_t*)gbuf(16);
	memcpy(desc, (uint32_t[4]) { (uint32_t)-1, 0x1000, 0xfffff, 0x51 }, 16);
	check(SYS(243, 0xfffffff8u, 0, 0, 0, 0, 0) == -EFAULT, "set_thread_area with a descriptor that crosses (read through the guest-memory helper)");
	int intact = 1;
	for (uint32_t i = 0; i < page; i++)
		intact &= above[i] == 0x55;
	check(intact, "the host's memory above 4 GiB was not written by any of them");
	close(sv[0]);
	close(sv[1]);
	close(zero);
	close(p[0]);
	close(p[1]);
	munmap(above, page);
	SYS(91, top, page, 0, 0, 0, 0);
}

// Every distinct untranslated call is reported once, up to a bound; a loop of one call is one line.
static void test_diagnostic_bound(void)
{
	int pipefd[2];
	pipe(pipefd);
	pid_t pid = fork();
	if (pid == 0) {
		dup2(pipefd[1], 2);
		for (int i = 0; i < 1000; i++)
			SYS(403, 0, 0, 0, 0, 0, 0); // clock_gettime64: beyond the table
		for (uint32_t nr = 1000; nr < 1600; nr++)
			SYS(nr, 0, 0, 0, 0, 0, 0);
		for (uint32_t cmd = 0x9000; cmd < 0x9100; cmd++)
			SYS(54, 1, cmd, 0, 0, 0, 0);
		for (int i = 0; i < 100; i++)
			SYS(221, 1, 7000 + i, 0, 0, 0, 0);
		// After the table is full: new ids and ids already kept, many times (reads past the table would show under ASan).
		for (int i = 0; i < 50; i++) {
			SYS(1600 + i, 0, 0, 0, 0, 0, 0);
			SYS(1000, 0, 0, 0, 0, 0, 0);
		}
		_exit(0);
	}
	close(pipefd[1]);
	static char text[64 * 1024];
	size_t len = 0;
	ssize_t n;
	while (len < sizeof(text) - 1 && (n = read(pipefd[0], text + len, sizeof(text) - 1 - len)) > 0)
		len += (size_t)n;
	close(pipefd[0]);
	waitpid(pid, NULL, 0);
	int lines = 0;
	for (size_t i = 0; i < len; i++)
		lines += text[i] == '\n';
	const char* first = strstr(text, "syscall 403 ");
	check(first && !strstr(first + 1, "syscall 403 "), "a call beyond the table (clock_gettime64) is reported once");
	check(strstr(text, "syscall 1000 ") != NULL && strstr(text, "ioctl") == NULL, "the first occurrence of each distinct call is kept until the bound");
	check(lines == 256 + 1 && strstr(text, "further untranslated calls are not reported") != NULL, "256 distinct reports, then one notice and silence");
}

// get_thread_area with the entries the shim reports as present (bit i: entry 12 + i) and their bases.
static long get_thread_area(uint8_t present, const uint32_t base[3], uint32_t entry, struct emu_i386_state* out, uint32_t* desc)
{
	desc[0] = entry;
	desc[1] = desc[2] = desc[3] = 0xdeadbeef;
	memset(out, 0, sizeof(*out));
	out->eax = 244;
	out->ebx = guest(desc);
	out->tls_present = present;
	memcpy(out->tls_base, base, 3 * sizeof(uint32_t));
	return emu_linux_syscall32_dispatch(out);
}

static void test_get_thread_area(void)
{
	struct emu_i386_state st;
	uint32_t* desc = (uint32_t*)gbuf(16);
	const uint32_t base[3] = { 0x1234000, 0, 0x3000 };
	check(get_thread_area(5, base, 12, &st, desc) == 0 && desc[0] == 12 && desc[1] == 0x1234000 && desc[2] == 0xfffff && desc[3] == 0x51 &&
		st.tls_update == 0, "get_thread_area reports the base of a present entry as a flat 32-bit segment and changes nothing");
	check(get_thread_area(5, base, 14, &st, desc) == 0 && desc[1] == 0x3000 && desc[3] == 0x51, "the last entry too");
	check(get_thread_area(5, base, 13, &st, desc) == 0 && desc[0] == 13 && desc[1] == 0 && desc[2] == 0 && desc[3] == 0x28,
		"an entry that was never set reads back as the kernel's empty descriptor (not present, read only)");
	check(get_thread_area(7, base, 11, &st, desc) == -EINVAL && get_thread_area(7, base, 15, &st, desc) == -EINVAL &&
		get_thread_area(7, base, (uint32_t)-1, &st, desc) == -EINVAL, "an entry outside 12 to 14 is EINVAL, -1 included (the kernel does not choose one here)");
	memset(&st, 0, sizeof(st));
	st.eax = 244;
	st.ebx = 0xfffffff0u;
	check(emu_linux_syscall32_dispatch(&st) == -EFAULT, "a bad pointer is EFAULT");

	// the round trip through the shim's own bookkeeping: what set_thread_area asks the shim to write is what
	// get_thread_area reports once the shim marks the entry present with that base
	uint32_t* entry_desc = (uint32_t*)gbuf(16);
	check(set_thread_area(0, (uint32_t)-1, 0x4567000, &st, entry_desc) == 0 && entry_desc[0] == 12 && st.tls_update == 1, "set_thread_area chose entry 12");
	uint32_t shim_base[3] = { st.tls_base[0], 0, 0 };
	check(get_thread_area(1, shim_base, 12, &st, desc) == 0 && desc[1] == 0x4567000, "and get_thread_area reads that base back");
}

static void test_tls(void)
{
	struct emu_i386_state st;
	uint32_t* desc = (uint32_t*)gbuf(16);
	check(set_thread_area(0, (uint32_t)-1, 0x1234000, &st, desc) == 0 && desc[0] == 12 && st.tls_update == 1 && st.tls_base[0] == 0x1234000,
		"set_thread_area with -1 takes the first free TLS entry (12) and reports it to the guest");
	check(set_thread_area(1, (uint32_t)-1, 0x2000, &st, desc) == 0 && desc[0] == 13 && st.tls_update == 2 && st.tls_base[1] == 0x2000, "the next call takes entry 13");
	check(set_thread_area(7, (uint32_t)-1, 0, &st, desc) == -ESRCH && st.tls_update == 0, "no free entry is ESRCH");
	check(set_thread_area(7, 14, 0x3000, &st, desc) == 0 && st.tls_update == 4 && st.tls_base[2] == 0x3000, "an explicit entry is used, free or not");
	check(set_thread_area(0, 11, 0, &st, desc) == -EINVAL && set_thread_area(0, 15, 0, &st, desc) == -EINVAL && st.tls_update == 0, "an entry outside 12 to 14 is EINVAL");
	memset(&st, 0, sizeof(st));
	st.eax = 243;
	st.ebx = 0xfffffff0u;
	check(emu_linux_syscall32_dispatch(&st) == -EFAULT && st.tls_update == 0, "a bad pointer is EFAULT and changes nothing");
}

// The guest's elf_calls table, against a host that records what it is asked. The guest enters through the stubs of the
// table, so the test makes the same `int $0x80`: eax is the entry's number and the arguments are on the guest stack.
#define EC(field) ((uint32_t)(offsetof(struct elf_calls, field) / sizeof(void*)))

static int g_exit_status = -1, g_closed_socket = -1, g_closed_pipe = -1, g_refreshed, g_postfork_called;

static void fake_exit(int status) { g_exit_status = status; }
static int fake_native_fork(void) { return 4242; }
static void fake_postfork_child(void) { g_postfork_called++; }
static void* g_freed_host_block;
static int fake_free_host_block(void* p) { g_freed_host_block = p; return p == (void*)0x5000; }
static int fake_errno(void) { return errno; }
static long fake_sysconf(int name) { return 2L * name + 1; }
static int fake_socket(void) { return 41; }
static void fake_socket_refresh(void) { g_refreshed++; }
static void fake_close_socket(int fd) { g_closed_socket = fd; }
static int fake_lifetime(void) { return 55; }
static int fake_lifetime_refresh(void) { return 56; }
static void fake_close_lifetime(int fd) { g_closed_pipe = fd; }
static struct sockaddr_un g_fake_sockaddr = { AF_UNIX, "/test/dserver.sock" };
static const void* fake_sockaddr(void) { return &g_fake_sockaddr; }
static void* fake_stack(void) { return (void*)0x12340000; }
static int fake_nofile(unsigned int limits[2]) { limits[0] = 1024; limits[1] = 4096; return 0; }

static void *g_tc_entry, *g_tc_dthread, *g_tc_ret = (void*)0x22334400, *g_term_stack;
static uintptr_t g_tc_args[4];
static unsigned long g_tc_stacksz, g_tc_pthsz, g_term_free, g_term_pthsz;
static darling_thread_create_callbacks_t g_tc_cbs;
static int g_term_called;
static uint32_t g_cb32_fn, g_cb32_args[4];
static size_t g_cb32_nargs;

static int g_fake_dlopen_calls, g_fake_dlclose_calls, g_dlclose_during_dlsym, g_pin_on_dlsym;
static void* g_last_dlsym_handle;
static uint32_t g_pinned_h32;
static __thread char t_fake_dlerr[64];
static __thread int t_fake_has_dlerr;
static long elfcall(uint32_t index, uint32_t a0, uint32_t a1, struct emu_i386_state* out);

static void* fake_dlopen(const char* name)
{
	__atomic_fetch_add(&g_fake_dlopen_calls, 1, __ATOMIC_RELAXED);
	if (!name || strcmp(name, "liba.so") == 0 || strcmp(name, "libb.so") == 0)
		return !name ? (void*)0x7f0000001000ULL : (name[3] == 'a' ? (void*)0x7f0000002000ULL : (void*)0x7f0000003000ULL);
	snprintf(t_fake_dlerr, sizeof(t_fake_dlerr), "missing:%s", name);
	t_fake_has_dlerr = 1;
	return NULL;
}

static int fake_dlclose(void* handle)
{
	__atomic_fetch_add(&g_fake_dlclose_calls, 1, __ATOMIC_RELAXED);
	uintptr_t h = (uintptr_t)handle;
	if (h == 0x7f0000001000ULL || h == 0x7f0000002000ULL || h == 0x7f0000003000ULL)
		return 0;
	snprintf(t_fake_dlerr, sizeof(t_fake_dlerr), "bad-host-handle");
	t_fake_has_dlerr = 1;
	return -1;
}

static char* fake_dlerror(void)
{
	char* r = t_fake_has_dlerr ? t_fake_dlerr : NULL;
	t_fake_has_dlerr = 0;
	return r;
}

static void* fake_dlsym(void* handle, const char* name)
{
	g_last_dlsym_handle = handle;
	if (g_pin_on_dlsym && strcmp(name, "strcmp") == 0) {
		g_pin_on_dlsym = 0;
		int before = g_fake_dlclose_calls;
		(void)elfcall(EC(dlclose), g_pinned_h32, 0, NULL);
		g_dlclose_during_dlsym = (g_fake_dlclose_calls == before);
		return dlsym(RTLD_DEFAULT, "strcmp");
	}
	if (strcmp(name, "strlen") == 0 || strcmp(name, "optind") == 0 || strcmp(name, "printf") == 0)
		return dlsym(RTLD_DEFAULT, name);
	snprintf(t_fake_dlerr, sizeof(t_fake_dlerr), "nosym:%s", name);
	t_fake_has_dlerr = 1;
	return NULL;
}

struct dlerr_thread_ctx { uint32_t sp; int id; int ok; };

static void* dlerr_worker(void* arg)
{
	struct dlerr_thread_ctx* c = arg;
	struct emu_i386_state st = { .eax = DARLING_EMU_ELFCALL_SYSCALL_BASE + EC(dlopen), .esp = c->sp };
	long r0 = emu_linux_syscall32_dispatch(&st);
	st.eax = DARLING_EMU_ELFCALL_SYSCALL_BASE + EC(dlerror);
	long e1 = emu_linux_syscall32_dispatch(&st);
	st.eax = DARLING_EMU_ELFCALL_SYSCALL_BASE + EC(dlerror);
	long e2 = emu_linux_syscall32_dispatch(&st);
	char want[32];
	snprintf(want, sizeof(want), "missing:t%d.so", c->id);
	c->ok = r0 == 0 && e1 > 0 && (uint64_t)(uint32_t)e1 < EMU_GUEST32_TOP &&
		strcmp((const char*)(uintptr_t)(uint32_t)e1, want) == 0 && e2 == 0;
	return NULL;
}

uint32_t emu_invoke_guest_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs)
{
	g_cb32_fn = guest_fn;
	g_cb32_nargs = nargs;
	memset(g_cb32_args, 0, sizeof(g_cb32_args));
	for (size_t i = 0; i < nargs && i < 4; i++)
		g_cb32_args[i] = args[i];
	return guest_fn + 7u;
}

static void* fake_thread_create(unsigned long ssz, unsigned long psz, void* ep, uintptr_t a3,
	uintptr_t a4, uintptr_t a5, uintptr_t a6, darling_thread_create_callbacks_t cbs, void* dth)
{
	g_tc_stacksz = ssz; g_tc_pthsz = psz; g_tc_entry = ep;
	g_tc_args[0] = a3; g_tc_args[1] = a4; g_tc_args[2] = a5; g_tc_args[3] = a6;
	g_tc_cbs = cbs; g_tc_dthread = dth;
	return g_tc_ret;
}

static int fake_thread_terminate(void* stackaddr, unsigned long freesize, unsigned long pthobj_size)
{
	g_term_called++; g_term_stack = stackaddr; g_term_free = freesize; g_term_pthsz = pthobj_size;
	return 77;
}

static int g_host_sem1 = 11, g_host_sem2 = 22;
static int* g_sem_open_ret = &g_host_sem1;
static int g_sem_open_oflag, g_sem_close_count, g_sem_wait_reentered;
static unsigned short g_sem_open_mode, g_shm_mode;
static unsigned int g_sem_open_val;
static int g_shm_oflag;
static char g_last_ipc_name[64];
static uint32_t g_reenter_tok;

static long elfcall(uint32_t index, uint32_t a0, uint32_t a1, struct emu_i386_state* out);
static int* fake_sem_open(const char* name, int oflag, unsigned short mode, unsigned int val)
{
	snprintf(g_last_ipc_name, sizeof(g_last_ipc_name), "%s", name);
	g_sem_open_oflag = oflag; g_sem_open_mode = mode; g_sem_open_val = val;
	if (!g_sem_open_ret || g_sem_open_ret == (int*)SEM_FAILED) errno = ENOENT;
	return g_sem_open_ret;
}
static int fake_sem_wait(int* s)
{
	int was = *s;
	if (g_reenter_tok)
		g_sem_wait_reentered = (elfcall(EC(sem_post), g_reenter_tok, 0, NULL) == 0);
	return was == 11 ? 0 : -1;
}
static int fake_sem_trywait(int* s) { return *s == 11 ? 0 : (errno = EAGAIN, -1); }
static int fake_sem_post(int* s) { (*s)++; return 0; }
static int fake_sem_close(int* s) { (void)s; g_sem_close_count++; return 0; }
static int fake_sem_unlink(const char* name) { snprintf(g_last_ipc_name, sizeof(g_last_ipc_name), "%s", name); return 0; }
static int fake_shm_open(const char* name, int oflag, unsigned short mode)
{
	snprintf(g_last_ipc_name, sizeof(g_last_ipc_name), "%s", name);
	g_shm_oflag = oflag; g_shm_mode = mode;
	return 88;
}
static int fake_shm_unlink(const char* name) { snprintf(g_last_ipc_name, sizeof(g_last_ipc_name), "%s", name); return 0; }

static long elfcall_n(uint32_t index, const uint32_t* args, size_t nargs, struct emu_i386_state* out)
{
	uint32_t* stack = (uint32_t*)gbuf((nargs + 1) * 4 < 16 ? 16 : (nargs + 1) * 4);
	stack[0] = 0xdeadbeef;
	for (size_t i = 0; i < nargs; i++)
		stack[i + 1] = args[i];
	struct emu_i386_state st;
	memset(&st, 0, sizeof(st));
	st.eax = DARLING_EMU_ELFCALL_SYSCALL_BASE + index;
	st.esp = guest(stack);
	long ret = emu_linux_syscall32_dispatch(&st);
	if (out)
		*out = st;
	return ret;
}

static long elfcall(uint32_t index, uint32_t a0, uint32_t a1, struct emu_i386_state* out)
{
	uint32_t a[2] = { a0, a1 };
	return elfcall_n(index, a, 2, out);
}

static void test_elfcalls32(void)
{
	struct elf_calls host;
	memset(&host, 0, sizeof(host));
	host.exit = fake_exit;
	host.get_errno = fake_errno;
	host.sysconf = fake_sysconf;
	host.dserver_per_thread_socket = fake_socket;
	host.dserver_per_thread_socket_refresh = fake_socket_refresh;
	host.dserver_close_socket = fake_close_socket;
	host.dserver_get_process_lifetime_pipe = fake_lifetime;
	host.dserver_process_lifetime_pipe_refresh = fake_lifetime_refresh;
	host.dserver_close_process_lifetime_pipe = fake_close_lifetime;
	host.inherited_nofile_limit = fake_nofile;
	host.dserver_socket_address = fake_sockaddr;
	host.darling_thread_get_stack = fake_stack;
	host.native_fork = fake_native_fork;
	host.postfork_child = fake_postfork_child;
	host.free_host_block = fake_free_host_block;

	const uint32_t table = emu_elfcalls32_table(&host);
	check(table != 0 && emu_elfcalls32_table(&host) == table, "the table is built once, in guest memory");
	const uint32_t* slots = (const uint32_t*)(uintptr_t)table;
	int stubs_ok = 1;
	for (uint32_t i = 0; i < DARLING_EMU_ELFCALL_COUNT; i++) {
		if (i == EC(linux_signal_syscall)) {
			// the guest's signal syscalls stay syscalls under this backend
			stubs_ok &= slots[i] == 0;
			continue;
		}
		const uint8_t* stub = (const uint8_t*)(uintptr_t)slots[i];
		const uint32_t nr = DARLING_EMU_ELFCALL_SYSCALL_BASE + i;
		stubs_ok &= stub[0] == 0xb8 && memcmp(stub + 1, &nr, 4) == 0 && stub[5] == 0xcd && stub[6] == 0x80 && stub[7] == 0xc3;
	}
	check(stubs_ok, "every entry but linux_signal_syscall (NULL) points to `mov $nr, %eax; int $0x80; ret` with the number of its index");
	FILE* maps = fopen("/proc/self/maps", "r");
	char line[256];
	int executable = 0;
	while (maps && fgets(line, sizeof(line), maps)) {
		unsigned long lo, hi;
		char perms[8];
		if (sscanf(line, "%lx-%lx %7s", &lo, &hi, perms) == 3 && table >= lo && table < hi)
			executable = strcmp(perms, "r-xp") == 0;
	}
	if (maps)
		fclose(maps);
	check(executable, "the page of the stubs and the table is read-only and executable");

	struct emu_i386_state st;
	check(elfcall(EC(sysconf), 30, 0, &st) == 61 && st.eax == 61, "sysconf: the argument comes from the guest stack, the result goes to eax");
	errno = 77;
	check(elfcall(EC(get_errno), 0, 0, NULL) == 77, "get_errno");
	check(elfcall(EC(exit), 3, 0, &st) == 0 && g_exit_status == 3 && st.eax == 0, "exit reaches the host with the status (the host's exit does not return here only because this one is a fake)");
	check(elfcall(EC(dserver_per_thread_socket), 0, 0, NULL) == 41, "dserver_per_thread_socket");
	check(elfcall(EC(dserver_per_thread_socket_refresh), 0, 0, NULL) == 0 && g_refreshed == 1, "dserver_per_thread_socket_refresh");
	check(elfcall(EC(dserver_close_socket), 9, 0, NULL) == 0 && g_closed_socket == 9, "dserver_close_socket");
	check(elfcall(EC(dserver_get_process_lifetime_pipe), 0, 0, NULL) == 55, "dserver_get_process_lifetime_pipe");
	check(elfcall(EC(dserver_process_lifetime_pipe_refresh), 0, 0, NULL) == 56, "dserver_process_lifetime_pipe_refresh");
	check(elfcall(EC(dserver_close_process_lifetime_pipe), 12, 0, NULL) == 0 && g_closed_pipe == 12, "dserver_close_process_lifetime_pipe");
	uint32_t* limits = (uint32_t*)gbuf(8);
	check(elfcall(EC(inherited_nofile_limit), guest(limits), 0, NULL) == 0 && limits[0] == 1024 && limits[1] == 4096,
		"inherited_nofile_limit fills a buffer in guest memory");
	check(elfcall(EC(inherited_nofile_limit), 0xfffffffcu, 0, NULL) == -EFAULT, "and refuses one that ends beyond 4 GiB");
	// a pointer into a mapping the guest cannot write (the commpage is one) or into nothing is EFAULT, not a host fault
	const long ro = emu_guest32_mmap(emu_guest32_default(), 0, 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	check(ro > 0 && elfcall(EC(inherited_nofile_limit), (uint32_t)ro, 0, NULL) == -EFAULT, "inherited_nofile_limit into a read-only page is EFAULT");
	const long gone = emu_guest32_mmap(emu_guest32_default(), 0, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	emu_guest32_munmap(emu_guest32_default(), (uint32_t)gone, 4096);
	check(gone > 0 && elfcall(EC(inherited_nofile_limit), (uint32_t)gone, 0, NULL) == -EFAULT, "and into an unmapped address");
	check(elfcall(EC(darling_thread_get_stack), 0, 0, NULL) == 0x12340000, "darling_thread_get_stack returns the host's main stack, which is below 4 GiB");
	check(elfcall(EC(native_fork), 0, 0, NULL) == 4242, "elf_calls native_fork calls the host hook under fork locks");
	check(elfcall(EC(postfork_child), 0, 0, NULL) == 0 && g_postfork_called == 1, "elf_calls postfork_child calls the host hook");
	check(elfcall(EC(free_host_block), 0x5000, 0, NULL) == 1 && g_freed_host_block == (void*)0x5000 &&
		elfcall(EC(free_host_block), 0x6000, 0, NULL) == 0, "free_host_block passes the pointer and returns what the host says");

	// the darlingserver socket address: a copy in guest memory, made once
	const uint32_t sock = (uint32_t)elfcall(EC(dserver_socket_address), 0, 0, NULL);
	check(sock != 0 && (uintptr_t)&g_fake_sockaddr >= EMU_GUEST32_TOP, "the host's socket address is above 4 GiB, as on aarch64 (the point of the copy)");
	check(sock != 0 && memcmp((const void*)(uintptr_t)sock, &g_fake_sockaddr, sizeof(g_fake_sockaddr)) == 0 &&
		(uint32_t)elfcall(EC(dserver_socket_address), 0, 0, NULL) == sock, "dserver_socket_address returns a guest copy of it, the same one each time");

	// malloc, free, realloc: guest memory, 16-byte aligned, owned by the guest allocator
	const uint32_t m1 = (uint32_t)elfcall(EC(malloc), 100, 0, NULL);
	check(m1 != 0 && (m1 & 15) == 0 && emu_guest32_check_range(emu_guest32_default(), m1, 100) == 0, "malloc returns aligned guest memory");
	memset((void*)(uintptr_t)m1, 0x5a, 100);
	const uint32_t m2 = (uint32_t)elfcall(EC(realloc), m1, 5000, NULL);
	check(m2 != 0 && ((const uint8_t*)(uintptr_t)m2)[99] == 0x5a, "realloc to a larger block keeps the contents");
	memset((void*)(uintptr_t)(m2 + 100), 0x33, 4900);
	const uint32_t m3 = (uint32_t)elfcall(EC(realloc), m2, 50, NULL);
	check(m3 != 0 && ((const uint8_t*)(uintptr_t)m3)[49] == 0x5a, "realloc to a smaller block keeps what fits");
	check(elfcall(EC(realloc), m3, 0, NULL) == 0, "realloc to 0 frees and returns NULL");
	const uint32_t m4 = (uint32_t)elfcall(EC(realloc), 0, 64, NULL);
	check(m4 != 0, "realloc of NULL is malloc");
	check(elfcall(EC(free), m4, 0, NULL) == 0 && elfcall(EC(free), 0, 0, NULL) == 0, "free of a block and of NULL");
	check(emu_guest32_mmap(emu_guest32_default(), m4 - 16, 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == (long)(m4 - 16),
		"the freed block is unmapped");
	emu_guest32_munmap(emu_guest32_default(), m4 - 16, 4096);
	check(elfcall(EC(malloc), 0xfffffff0u, 0, NULL) == 0, "malloc of nearly 4 GiB fails with NULL");

	// a block the guest hands back: the pointer must be one malloc returned and its header must be sane
	const uint32_t b1 = (uint32_t)elfcall(EC(malloc), 100, 0, NULL);
	const uint32_t b2 = (uint32_t)elfcall(EC(malloc), 100, 0, NULL);
	// the allocator's own tests of its caller's mistakes run in a child: each is reported on stderr and does nothing
	int pipefd[2];
	pipe(pipefd);
	pid_t pid = fork();
	if (pid == 0) {
		dup2(pipefd[1], 2);
		int ok = 1;
		elfcall(EC(free), b1 + 8, 0, NULL);                                 // not a malloc pointer
		ok &= elfcall(EC(realloc), b1 + 8, 10, NULL) == 0;                  // same
		*(uint32_t*)(uintptr_t)(b1 - 16) = 0xfffffff0u;                     // a forged size
		elfcall(EC(free), b1, 0, NULL);
		ok &= elfcall(EC(realloc), b1, 10, NULL) == 0;
		ok &= *(volatile uint8_t*)(uintptr_t)b1 == 0;                       // still mapped: nothing was unmapped
		elfcall(EC(free), b2, 0, NULL);
		elfcall(EC(free), b2, 0, NULL);                                     // a double free: the header is gone
		ok &= elfcall(EC(realloc), b2, 10, NULL) == 0;
		_exit(ok ? 0 : 1);
	}
	close(pipefd[1]);
	char text[2048] = "";
	for (size_t len = 0, n; len < sizeof(text) - 1 && (n = (size_t)read(pipefd[0], text + len, sizeof(text) - 1 - len)) > 0;)
		len += n;
	close(pipefd[0]);
	int status;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "free and realloc of a pointer malloc did not return, of a forged header and of a freed block do nothing and do not crash");
	check(strstr(text, "was not returned by malloc") && strstr(text, "cannot be") && strstr(text, "unreadable"),
		"and each is reported on stderr");

	// the entries that are not implemented say so once and fail as the host function does: NULL for a pointer, -1 for an int
	pipe(pipefd);
	pid = fork();
	if (pid == 0) {
		dup2(pipefd[1], 2);
		int ok = elfcall(EC(dlopen), 0, 0, NULL) == 0 && elfcall(EC(dlopen), 0, 0, NULL) == 0 && elfcall(EC(dlsym), 0, 0, NULL) == 0 &&
			elfcall(EC(dlerror), 0, 0, NULL) == 0 && elfcall(EC(darling_thread_create), 0, 0, NULL) == 0 &&
			elfcall(EC(sem_open), 0, 0, NULL) == 0 && elfcall(EC(dlclose), 0, 0, NULL) == -1 &&
			elfcall(EC(sem_wait), 0, 0, NULL) == -1 && elfcall(EC(shm_open), 0, 0, NULL) == -1;
		errno = 0;
		ok &= elfcall(EC(sem_post), 0, 0, NULL) == -1 && elfcall(EC(get_errno), 0, 0, NULL) == ENOSYS; // the reason, for the guest
		_exit(ok ? 0 : 1);
	}
	close(pipefd[1]);
	text[0] = 0;
	for (size_t len = 0, n; len < sizeof(text) - 1 && (n = (size_t)read(pipefd[0], text + len, sizeof(text) - 1 - len)) > 0;)
		len += n;
	close(pipefd[0]);
	waitpid(pid, &status, 0);
	const char* first = strstr(text, "elf_calls dlopen is not translated");
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "dlopen, dlsym, dlerror, thread_create and sem_open return NULL; dlclose, sem_wait and shm_open -1");
	check(first && !strstr(first + 1, "elf_calls dlopen is not translated") && strstr(text, "elf_calls darling_thread_create is not"),
		"each is named on stderr, once");
	// the entries that abort when they fail abort here too, so a caller never sees a result it did not ask for
	pid = fork();
	if (pid == 0) {
		freopen("/dev/null", "w", stderr);
		elfcall(EC(dlopen_fatal), 0, 0, NULL);
		_exit(0);
	}
	waitpid(pid, &status, 0);
	check(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT, "dlopen_fatal aborts");
	check(elfcall(DARLING_EMU_ELFCALL_COUNT, 0, 0, NULL) == -ENOSYS, "a number past the table is not an elf_calls entry");

	host.darling_thread_create = fake_thread_create;
	host.darling_thread_terminate = fake_thread_terminate;
	emu_elfcalls32_table(&host);
	uint32_t* cbs32 = (uint32_t*)gbuf(16);
	cbs32[0] = 0x1110u; cbs32[1] = 0x2220u; cbs32[2] = 0x3330u; cbs32[3] = 0x4440u;
	uint32_t tc_a[9] = { 0x80000u, 3248u, 0x401000u, 0x402000u, 0xaa, 0xbb, 0xcc, guest(cbs32), 0x500000u };
	check(elfcall_n(EC(darling_thread_create), tc_a, 9, &st) == 0x22334400 && st.eax == 0x22334400u &&
		g_tc_stacksz == 0x80000u && g_tc_pthsz == 3248u && g_tc_entry == (void*)0x401000 &&
		g_tc_args[0] == 0x402000u && g_tc_args[3] == 0xccu && g_tc_dthread == (void*)0x500000 &&
		g_tc_cbs && g_tc_cbs->thread_self_trap && g_tc_cbs->thread_set_tsd_base && g_tc_cbs->rpc_guard,
		"darling_thread_create forwards 9 cdecl args and wraps guest callbacks");
	uint32_t tt_a[3] = { 0x33440000u, 0x12000u, 3248u };
	check(elfcall_n(EC(darling_thread_terminate), tt_a, 3, &st) == 0 && st.unwind_thread == 1 &&
		g_term_called == 0 && emu_elfcalls_has_pending_terminate(),
		"darling_thread_terminate defers host teardown and marks unwind_thread");
	check(emu_elfcalls_flush_deferred_terminate() == 77 && g_term_called == 1 &&
		g_term_stack == (void*)0x33440000 && g_term_free == 0x12000u && g_term_pthsz == 3248u &&
		!emu_elfcalls_has_pending_terminate(),
		"emu_elfcalls_flush_deferred_terminate invokes the host terminate callback");

	host.sem_open = fake_sem_open;
	host.sem_wait = fake_sem_wait;
	host.sem_trywait = fake_sem_trywait;
	host.sem_post = fake_sem_post;
	host.sem_close = fake_sem_close;
	host.sem_unlink = fake_sem_unlink;
	host.shm_open = fake_shm_open;
	host.shm_unlink = fake_shm_unlink;
	emu_elfcalls32_table(&host);

	char* gname = (char*)gbuf(32);
	strcpy(gname, "/darling_sem");
	uint32_t so_a[4] = { guest(gname), 0100, 0600, 3 };
	g_sem_open_ret = (int*)SEM_FAILED;
	errno = 0;
	check(elfcall_n(EC(sem_open), so_a, 4, NULL) == 0 && errno == ENOENT, "sem_open maps SEM_FAILED to 0 and preserves errno");
	g_sem_open_ret = NULL;
	check(elfcall_n(EC(sem_open), so_a, 4, NULL) == 0, "sem_open maps NULL to 0");
	g_host_sem1 = 11;
	g_sem_open_ret = &g_host_sem1;
	uint32_t tok1 = (uint32_t)elfcall_n(EC(sem_open), so_a, 4, NULL);
	uint32_t tok1_dup = (uint32_t)elfcall_n(EC(sem_open), so_a, 4, NULL);
	check(tok1 > 0 && (int32_t)tok1 > 0 && tok1 == tok1_dup && (uintptr_t)&g_host_sem1 >= EMU_GUEST32_TOP &&
		strcmp(g_last_ipc_name, "/darling_sem") == 0 && g_sem_open_oflag == 0100 && g_sem_open_mode == 0600 && g_sem_open_val == 3,
		"sem_open wraps 64-bit sem_t* into a refcounted <4 GiB positive token");
	check(elfcall(EC(sem_trywait), tok1, 0, NULL) == 0, "sem_trywait resolves handle token");
	g_reenter_tok = tok1;
	check(elfcall(EC(sem_wait), tok1, 0, NULL) == 0 && g_sem_wait_reentered == 1 && g_host_sem1 == 12,
		"sem_wait releases handle mutex before blocking so concurrent sem_post succeeds");
	g_reenter_tok = 0;
	g_host_sem1 = 11;
	check(elfcall(EC(sem_close), tok1, 0, NULL) == 0 && g_sem_close_count == 1 &&
		elfcall(EC(sem_trywait), tok1_dup, 0, NULL) == 0,
		"first sem_close calls host sem_close and keeps sibling ref valid");
	check(elfcall(EC(sem_close), tok1_dup, 0, NULL) == 0 && g_sem_close_count == 2,
		"second sem_close drops refcount to zero");
	errno = 0;
	check(elfcall(EC(sem_wait), tok1, 0, NULL) == -1 && errno == EINVAL &&
		elfcall(EC(sem_close), tok1, 0, NULL) == -1 && errno == EINVAL,
		"closed sem token is rejected with EINVAL");
	g_sem_open_ret = &g_host_sem2;
	uint32_t tok2 = (uint32_t)elfcall_n(EC(sem_open), so_a, 4, NULL);
	errno = 0;
	check(tok2 > 0 && tok2 != tok1 && elfcall(EC(sem_wait), tok1, 0, NULL) == -1 && errno == EINVAL,
		"reused sem slot bumps generation so stale token still fails with EINVAL");
	elfcall(EC(sem_close), tok2, 0, NULL);

	strcpy(gname, "/darling_shm");
	uint32_t shm_a[3] = { guest(gname), 0102, 0644 };
	check(elfcall_n(EC(shm_open), shm_a, 3, NULL) == 88 && strcmp(g_last_ipc_name, "/darling_shm") == 0 &&
		g_shm_oflag == 0102 && g_shm_mode == 0644, "shm_open forwards 3 cdecl args");
	check(elfcall(EC(sem_unlink), guest(gname), 0, NULL) == 0 && elfcall(EC(shm_unlink), guest(gname), 0, NULL) == 0,
		"sem_unlink and shm_unlink validate and forward guest path");
	const long noacc = emu_guest32_mmap(emu_guest32_default(), 0, 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	so_a[0] = 0;
	shm_a[0] = (uint32_t)noacc;
	errno = 0;
	check(noacc > 0 && elfcall_n(EC(sem_open), so_a, 4, NULL) == 0 && errno == EFAULT &&
		elfcall_n(EC(shm_open), shm_a, 3, NULL) == -1 && errno == EFAULT &&
		elfcall(EC(sem_unlink), 0, 0, NULL) == -1 && errno == EFAULT &&
		elfcall(EC(shm_unlink), (uint32_t)noacc, 0, NULL) == -1 && errno == EFAULT,
		"sem_open, sem_unlink, shm_open and shm_unlink reject NULL or unmapped paths with EFAULT");
	emu_guest32_munmap(emu_guest32_default(), (uint32_t)noacc, 4096);
	const long top_pg = emu_guest32_mmap(emu_guest32_default(), 0xfffff000u, 4096, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (top_pg == 0xfffff000L) {
		memset((void*)0xfffffffaUL, 'a', 6);
		so_a[0] = 0xfffffffau;
		shm_a[0] = 0xfffffffau;
		errno = 0;
		check(elfcall_n(EC(sem_open), so_a, 4, NULL) == 0 && errno == EFAULT &&
			elfcall_n(EC(shm_open), shm_a, 3, NULL) == -1 && errno == EFAULT,
			"sem_open and shm_open reject a path crossing the 4 GiB boundary with EFAULT");
		emu_guest32_munmap(emu_guest32_default(), 0xfffff000u, 4096);
	}

	// Distinct 4-pointer guest callback tuples (bsdthread vs workq), wrapper invocation, and slot exhaustion.
	darling_thread_create_callbacks_t w1 = g_tc_cbs;
	uint32_t* cbs32_wq = (uint32_t*)gbuf(16);
	cbs32_wq[0] = 0x1110u; cbs32_wq[1] = 0x2220u; cbs32_wq[2] = 0x5550u; cbs32_wq[3] = 0x6660u;
	tc_a[7] = guest(cbs32_wq);
	check(elfcall_n(EC(darling_thread_create), tc_a, 9, NULL) == 0x22334400 && g_tc_cbs && g_tc_cbs != w1,
		"distinct 4-pointer callback tuple gets its own host wrapper table");
	darling_thread_create_callbacks_t w2 = g_tc_cbs;
	tc_a[7] = guest(cbs32);
	check(elfcall_n(EC(darling_thread_create), tc_a, 9, NULL) == 0x22334400 && g_tc_cbs == w1,
		"identical callback tuple reuses its existing wrapper slot");

	int cb_ok = (w1->thread_self_trap() == 0x1117u && g_cb32_fn == 0x1110u && g_cb32_nargs == 0);
	w1->thread_set_tsd_base((void*)0x12340000, 9);
	cb_ok &= (g_cb32_fn == 0x2220u && g_cb32_nargs == 2 && g_cb32_args[0] == 0x12340000u && g_cb32_args[1] == 9u);
	w1->rpc_guard(41);
	cb_ok &= (g_cb32_fn == 0x3330u && g_cb32_nargs == 1 && g_cb32_args[0] == 41u);
	w1->rpc_unguard(41);
	cb_ok &= (g_cb32_fn == 0x4440u && g_cb32_nargs == 1 && g_cb32_args[0] == 41u);
	w2->rpc_guard(42);
	cb_ok &= (g_cb32_fn == 0x5550u && g_cb32_nargs == 1 && g_cb32_args[0] == 42u);
	w2->rpc_unguard(42);
	cb_ok &= (g_cb32_fn == 0x6660u && g_cb32_nargs == 1 && g_cb32_args[0] == 42u);
	check(cb_ok, "invoking w1 and w2 callbacks dispatches to each tuple without overwriting");

	pid = fork();
	if (pid == 0) {
		freopen("/dev/null", "w", stderr);
		w1->thread_set_tsd_base((void*)0x100000000ULL, 0);
		_exit(0);
	}
	waitpid(pid, &status, 0);
	check(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT,
		"thread_set_tsd_base aborts on tsd_base >= 4 GiB");

	pid = fork();
	if (pid == 0) {
		freopen("/dev/null", "w", stderr);
		int ok = 1;
		for (unsigned i = 2; i < 8; i++) {
			cbs32_wq[3] = 0x7000u + i;
			tc_a[7] = guest(cbs32_wq);
			ok &= (elfcall_n(EC(darling_thread_create), tc_a, 9, NULL) == 0x22334400);
		}
		cbs32_wq[3] = 0x7999u;
		errno = 0;
		ok &= (elfcall_n(EC(darling_thread_create), tc_a, 9, NULL) == 0 && errno == ENOMEM);
		_exit(ok ? 0 : 1);
	}
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0,
		"9th distinct callback tuple fails loud with NULL and ENOMEM");

	tc_a[7] = 0xfffffff8u;
	errno = 0;
	check(elfcall_n(EC(darling_thread_create), tc_a, 9, NULL) == 0 && errno == EFAULT,
		"darling_thread_create rejects unreadable callbacks struct with EFAULT");
	tc_a[7] = 0;
	g_tc_ret = (void*)0x100000000ULL;
	errno = 0;
	check(elfcall_n(EC(darling_thread_create), tc_a, 9, NULL) == 0 && errno == ENOMEM,
		"darling_thread_create rejects a host thread pointer at or above 4 GiB");
	g_tc_ret = (void*)0x22334400;
	struct emu_i386_state bad_sp = { .eax = DARLING_EMU_ELFCALL_SYSCALL_BASE + EC(darling_thread_create), .esp = 0xfffffff0u };
	errno = 0;
	check(emu_linux_syscall32_dispatch(&bad_sp) == 0 && errno == EFAULT, "darling_thread_create rejects truncated stack with EFAULT");
	bad_sp.eax = DARLING_EMU_ELFCALL_SYSCALL_BASE + EC(darling_thread_terminate);
	errno = 0;
	check(emu_linux_syscall32_dispatch(&bad_sp) == -1 && errno == EFAULT, "darling_thread_terminate rejects truncated stack with EFAULT");

	// SEM32_MAX_SLOTS (1024) exhaustion and slot reclaim.
	static int many_sems[1025];
	uint32_t toks[1024];
	strcpy(gname, "/darling_many");
	so_a[0] = guest(gname);
	int many_ok = 1;
	for (unsigned i = 0; i < 1024; i++) {
		g_sem_open_ret = &many_sems[i];
		toks[i] = (uint32_t)elfcall_n(EC(sem_open), so_a, 4, NULL);
		many_ok &= (toks[i] > 0);
	}
	int closes_before = g_sem_close_count;
	g_sem_open_ret = &many_sems[1024];
	errno = 0;
	many_ok &= (elfcall_n(EC(sem_open), so_a, 4, NULL) == 0 && errno == EMFILE && g_sem_close_count == closes_before + 1);
	many_ok &= (elfcall(EC(sem_close), toks[0], 0, NULL) == 0);
	toks[0] = (uint32_t)elfcall_n(EC(sem_open), so_a, 4, NULL);
	many_ok &= (toks[0] > 0);
	for (unsigned i = 0; i < 1024; i++)
		many_ok &= (elfcall(EC(sem_close), toks[i], 0, NULL) == 0);
	check(many_ok, "SEM32_MAX_SLOTS exhaustion closes overflowed handle, sets EMFILE, and reclaims freed slots");

	// Global fork lock DAG: parent unlock and child reset leave all four elfcalls32 mutexes usable.
	tc_a[7] = guest(cbs32);
	emu_elfcalls32_fork_lock();
	emu_guest32_fork_lock();
	emu_elfcalls_fork_lock();
	pid = fork();
	if (pid == 0) {
		emu_elfcalls_fork_unlock(true);
		emu_guest32_fork_unlock(true);
		emu_elfcalls32_fork_reset_child();
		g_sem_open_ret = &g_host_sem1;
		uint32_t ctok = (uint32_t)elfcall_n(EC(sem_open), so_a, 4, NULL);
		const uint32_t cblk = emu_arena32_alloc(8, 0);
		int cok = cblk != 0 && emu_arena32_free(cblk, false) == EMU_ARENA32_FREED && emu_handle32_get(&g_host_sem1) != 0 &&
			emu_elfcalls32_table(&host) == table &&
			elfcall(EC(dserver_socket_address), 0, 0, NULL) == sock &&
			elfcall_n(EC(darling_thread_create), tc_a, 9, NULL) == 0x22334400 &&
			ctok > 0 && elfcall(EC(sem_close), ctok, 0, NULL) == 0;
		_exit(cok ? 0 : 1);
	}
	emu_elfcalls_fork_unlock(false);
	emu_guest32_fork_unlock(false);
	emu_elfcalls32_fork_unlock_parent();
	waitpid(pid, &status, 0);
	g_sem_open_ret = &g_host_sem1;
	uint32_t ptok = (uint32_t)elfcall_n(EC(sem_open), so_a, 4, NULL);
	check(pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0 &&
		ptok > 0 && elfcall(EC(sem_close), ptok, 0, NULL) == 0,
		"emu_elfcalls32 fork lock/unlock_parent/reset_child keeps all mutexes usable across fork");

	// Install host dlopen/dlclose/dlerror callbacks (leaving dlopen_fatal/dlclose_fatal NULL to prove _fatal routes through the 32-bit table).
	host.dlopen = fake_dlopen;
	host.dlclose = fake_dlclose;
	host.dlerror = fake_dlerror;
	check(emu_elfcalls32_table(&host) == table, "updating host callbacks preserves the guest elf_calls table address");
	check(elfcall(EC(dlerror), 0, 0, NULL) == 0, "dlerror starts clear");

	const uint32_t h_main = (uint32_t)elfcall(EC(dlopen), 0, 0, NULL);
	check(h_main != 0 && h_main != 0xffffffffu && g_fake_dlopen_calls == 1, "dlopen(0) opens the main program handle");
	check(elfcall(EC(dlclose), h_main, 0, NULL) == 0 && g_fake_dlclose_calls == 1, "dlclose closes main handle");

	const uint32_t s_liba = gstr("liba.so"), s_libb = gstr("libb.so"), s_miss = gstr("nope.so");
	const uint32_t ha1 = (uint32_t)elfcall(EC(dlopen), s_liba, 0, NULL);
	const uint32_t ha2 = (uint32_t)elfcall(EC(dlopen_fatal), s_liba, 0, NULL);
	check(ha1 != 0 && ha1 != 0xffffffffu && ha1 == ha2 && g_fake_dlopen_calls == 3,
		"dlopen and dlopen_fatal deduplicate and refcount the same host handle");
	check(elfcall(EC(dlclose), ha1, 0, NULL) == 0 && g_fake_dlclose_calls == 2, "first dlclose decrements refcount without retiring handle");
	check(elfcall(EC(dlclose_fatal), ha2, 0, NULL) == 0 && g_fake_dlclose_calls == 3, "second dlclose_fatal releases the handle");

	const int dlcloses_before = g_fake_dlclose_calls;
	check(elfcall(EC(dlclose), ha1, 0, NULL) == -1 && elfcall(EC(dlclose), 0, 0, NULL) == -1 &&
		elfcall(EC(dlclose), 0xffffffffu, 0, NULL) == -1 && elfcall(EC(dlclose), 0xdeadbeefu, 0, NULL) == -1 &&
		g_fake_dlclose_calls == dlcloses_before,
		"dlclose rejects closed, zero, 0xffffffff and forged handles without calling host dlclose");
	const uint32_t err_forged = (uint32_t)elfcall(EC(dlerror), 0, 0, NULL);
	check(err_forged != 0 && elfcall(EC(dlerror), 0, 0, NULL) == 0, "forged dlclose sets one-shot <4 GiB dlerror");

	const uint32_t hb = (uint32_t)elfcall(EC(dlopen), s_libb, 0, NULL);
	check(hb != 0 && hb != ha1 && elfcall(EC(dlclose), ha1, 0, NULL) == -1 && elfcall(EC(dlerror), 0, 0, NULL) != 0,
		"reused handle slot bumps generation so stale handle remains invalid");
	check(elfcall(EC(dlclose), hb, 0, NULL) == 0, "dlclose of reused slot succeeds");

	check(elfcall(EC(dlopen), s_miss, 0, NULL) == 0, "failing dlopen returns NULL");
	const uint32_t err_miss = (uint32_t)elfcall(EC(dlerror), 0, 0, NULL);
	check(err_miss != 0 && strcmp((const char*)(uintptr_t)err_miss, "missing:nope.so") == 0 &&
		elfcall(EC(dlerror), 0, 0, NULL) == 0, "failing dlopen snapshots host dlerror below 4 GiB and clears on read");
	check(elfcall(EC(dlopen), 0xfffffff8u, 0, NULL) == 0 && elfcall(EC(dlerror), 0, 0, NULL) != 0,
		"dlopen rejects path crossing 4 GiB fault-safely");

	struct dlerr_thread_ctx tctx[10];
	pthread_t tids[10];
	for (int i = 0; i < 10; i++) {
		char tname[16];
		snprintf(tname, sizeof(tname), "t%d.so", i);
		uint32_t* tsp = (uint32_t*)gbuf(16);
		tsp[0] = 0xdeadbeef;
		tsp[1] = gstr(tname);
		tctx[i] = (struct dlerr_thread_ctx){ .sp = guest(tsp), .id = i, .ok = 0 };
		pthread_create(&tids[i], NULL, dlerr_worker, &tctx[i]);
	}
	int threads_ok = 1;
	for (int i = 0; i < 10; i++) {
		pthread_join(tids[i], NULL);
		threads_ok &= tctx[i].ok;
	}
	check(threads_ok && elfcall(EC(dlerror), 0, 0, NULL) == 0, "per-thread <4 GiB dlerror is isolated across >8 threads");

	for (int which = 0; which < 2; which++) {
		pid = fork();
		if (pid == 0) {
			freopen("/dev/null", "w", stderr);
			if (which == 0)
				elfcall(EC(dlopen_fatal), s_miss, 0, NULL);
			else
				elfcall(EC(dlclose_fatal), 0xdeadbeefu, 0, NULL);
			_exit(0);
		}
		waitpid(pid, &status, 0);
		check(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT,
			which == 0 ? "dlopen_fatal aborts when host dlopen fails" : "dlclose_fatal aborts on forged handle");
	}

	host.dlsym = fake_dlsym;
	emu_elfcalls32_table(&host);
	const uint32_t s_strlen = gstr("strlen"), s_optind = gstr("optind"), s_nosym = gstr("nope_fn"), s_pin = gstr("strcmp");
	const uint32_t fn1 = (uint32_t)elfcall(EC(dlsym), 0, s_strlen, NULL);
	check(fn1 != 0 && g_last_dlsym_handle == RTLD_DEFAULT, "dlsym(0, ...) maps to RTLD_DEFAULT and returns <4 GiB stub");
	const uint8_t* fstub = (const uint8_t*)(uintptr_t)fn1;
	uint32_t stub_nr = 0;
	memcpy(&stub_nr, fstub + 1, 4);
	check(fstub[0] == 0xb8 && stub_nr >= DARLING_EMU_DLSYM_SYSCALL_BASE &&
		stub_nr < DARLING_EMU_DLSYM_SYSCALL_BASE + DARLING_EMU_DLSYM_MAX_SLOTS &&
		fstub[5] == 0xcd && fstub[6] == 0x80 && fstub[7] == 0xc3, "dlsym stub encodes mov $nr, %eax; int $0x80; ret");
	check((uint32_t)elfcall(EC(dlsym_fatal), (uint32_t)-2, s_strlen, NULL) == fn1 && g_last_dlsym_handle == RTLD_DEFAULT,
		"dlsym_fatal(-2, ...) maps Darwin RTLD_DEFAULT and deduplicates stub");
	check((uint32_t)elfcall(EC(dlsym), 0xffffffffu, s_strlen, NULL) == fn1 && g_last_dlsym_handle == RTLD_NEXT,
		"dlsym(0xffffffff, ...) maps to RTLD_NEXT");
	uint32_t* call_sp = (uint32_t*)gbuf(16);
	call_sp[0] = 0xdeadbeefu;
	call_sp[1] = gstr("hello");
	struct emu_i386_state call_st = { .eax = stub_nr, .esp = guest(call_sp) };
	check(emu_linux_syscall32_dispatch(&call_st) == 5 && call_st.eax == 5u,
		"dlsym32 stub dispatches strlen through AAPCS64 trampoline");
	check(elfcall(EC(dlsym), 0, gstr("printf"), NULL) == 0 &&
		strstr((const char*)(uintptr_t)(uint32_t)elfcall(EC(dlerror), 0, 0, NULL), "ABI signature") != NULL,
		"dlsym rejects unregistered variadic function symbol with dlerror");

	check(elfcall(EC(dlsym), 0xdeadbeefu, s_strlen, NULL) == 0 && elfcall(EC(dlerror), 0, 0, NULL) != 0,
		"dlsym rejects forged library handle with dlerror");
	check(elfcall(EC(dlsym), 0, s_nosym, NULL) == 0 &&
		strcmp((const char*)(uintptr_t)(uint32_t)elfcall(EC(dlerror), 0, 0, NULL), "nosym:nope_fn") == 0,
		"dlsym snapshots host dlerror on missing symbol");
	check(elfcall(EC(dlsym), 0, gstr("XOpenIM"), NULL) != 0,
		"dlsym returns a stub for a thunked name the host cannot resolve");
	check(elfcall(EC(dlsym), 0, gstr("XOpenDisplay"), NULL) == 0 &&
		strstr((const char*)(uintptr_t)(uint32_t)elfcall(EC(dlerror), 0, 0, NULL), "XOpenDisplay not found") != NULL,
		"dlsym of XOpenDisplay on a library with no such host function returns 0 with a dlerror, not a stub");
	check(elfcall(EC(dlsym), 0, s_optind, NULL) == 0 &&
		strstr((const char*)(uintptr_t)(uint32_t)elfcall(EC(dlerror), 0, 0, NULL), "above 4 GiB") != NULL,
		"dlsym rejects >= 4 GiB STT_OBJECT symbol with dlerror");

	const uint32_t s_thunk_only = gstr("XkbLibraryVersion");
	pid = fork();
	if (pid == 0) {
		freopen("/dev/null", "w", stderr);
		for (uint32_t i = 0; i < DARLING_EMU_DLSYM_MAX_SLOTS; i++)
			(void)emu_dlsym32_wrap((void*)(uintptr_t)(0x10000u + i * 16u), "abs", NULL, 0);
		const uint32_t r = (uint32_t)elfcall(EC(dlsym), 0, s_thunk_only, NULL);
		const char* msg = (const char*)(uintptr_t)(uint32_t)elfcall(EC(dlerror), 0, 0, NULL);
		_exit(r == 0 && msg && strstr(msg, "pool exhausted") ? 0 : 1);
	}
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0,
		"dlsym of a thunked name with the stub pool full reports pool exhaustion, not the host's undefined symbol");

	g_pinned_h32 = (uint32_t)elfcall(EC(dlopen), s_liba, 0, NULL);
	g_pin_on_dlsym = 1;
	const int pre_pin_closes = g_fake_dlclose_calls;
	check((uint32_t)elfcall(EC(dlsym), g_pinned_h32, s_pin, NULL) != 0 && g_dlclose_during_dlsym &&
		g_fake_dlclose_calls == pre_pin_closes + 1 && elfcall(EC(dlclose), g_pinned_h32, 0, NULL) == -1,
		"handle pinning defers concurrent dlclose until unlocked dlsym finishes");

	pid = fork();
	if (pid == 0) {
		freopen("/dev/null", "w", stderr);
		elfcall(EC(dlsym_fatal), 0, s_optind, NULL);
		_exit(0);
	}
	waitpid(pid, &status, 0);
	check(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT, "dlsym_fatal aborts on >= 4 GiB STT_OBJECT symbol");
}

static uint64_t host_handler(int sig)
{
	struct sigaction hs;
	sigaction(sig, NULL, &hs);
	return (uint64_t)(uintptr_t)hs.sa_handler;
}

static int fake_preempt(int* sig, void* info, void* uc, uint64_t* mask)
{
	(void)sig; (void)info; (void)uc; (void)mask;
	return EMU_SIGNAL_AT_SYSCALL_RETURN;
}

static int fake_deliver(int sig, const void* info, void* uc, const struct emu_guest_sigaction* act,
	const struct emu_guest_stack* alt, uint64_t old)
{
	(void)sig; (void)info; (void)uc; (void)act; (void)alt; (void)old;
	return EMU_SIGNAL_DELIVERED;
}

static int g_fake_sigreturn_rc = -EFAULT;
static uint64_t g_fake_sigreturn_mask = 0;

static int fake_sigreturn(uint64_t* mask)
{
	*mask = g_fake_sigreturn_mask;
	return g_fake_sigreturn_rc;
}

static void test_sig(void)
{
	uint8_t* act = gbuf(20);
	uint8_t* old = gbuf(20);
	uint32_t ign[5] = { 1, 0, 0, 0x5, 0 }; // SIG_IGN, flags 0, restorer 0, mask bits 0 and 2
	memcpy(act, ign, 20);
	check(SYS(174, SIGUSR1, guest(act), guest(old), 8, 0, 0) == 0 && field(old, 0, 4) == 0, "rt_sigaction SIG_IGN, the old action is SIG_DFL");
	check(host_handler(SIGUSR1) == 1, "and it is applied to the host");
	memset(act, 0, 20);
	check(SYS(174, SIGUSR1, 0, guest(old), 8, 0, 0) == 0 && field(old, 0, 4) == 1 && field(old, 12, 8) == 5, "a query returns what was set, mask included");
	check(SYS(174, SIGUSR1, guest(act), 0, 8, 0, 0) == 0 && host_handler(SIGUSR1) == 0, "SIG_DFL restores the host's disposition");

	memcpy(act, ign, 20);
	check(SYS(174, SIGSEGV, guest(act), 0, 8, 0, 0) == 0 && host_handler(SIGSEGV) == 0, "SIG_IGN for a signal the JIT owns is recorded, not applied to the host");
	memset(act, 0, 20);
	SYS(174, SIGSEGV, guest(act), 0, 8, 0, 0);

	// Without shim signal hooks, a guest handler is refused with -ENOSYS.
	uint32_t handler[5] = { 0x08048000u, 0, 0, 0, 0 };
	memcpy(act, handler, 20);
	check(SYS(174, SIGUSR1, guest(act), 0, 8, 0, 0) == -ENOSYS && host_handler(SIGUSR1) == 0,
		"a signal handler is -ENOSYS when no shim signal hook is installed");
	check(SYS(173, 0, 0, 0, 0, 0, 0) == -ENOSYS, "rt_sigreturn is -ENOSYS without a shim signal hook");
	check(SYS(174, SIGKILL, guest(act), 0, 8, 0, 0) == -EINVAL && SYS(174, 0, guest(act), 0, 8, 0, 0) == -EINVAL && SYS(174, 65, 0, 0, 8, 0, 0) == -EINVAL, "SIGKILL and an invalid number are EINVAL");
	check(SYS(174, SIGUSR1, guest(act), 0, 4, 0, 0) == -EINVAL, "a sigset size other than 8 is EINVAL");

	// With shim signal hooks (run in a child so JIT signal handlers stay isolated):
	pid_t pid = fork();
	if (pid == 0) {
		int ok = 1;
		emu_signals_set_hooks(fake_preempt, fake_deliver, fake_sigreturn);
		// Handler without SA_RESTORER: oldact must not leak the synthetic default restorer.
		ok &= SYS(174, SIGUSR1, guest(act), 0, 8, 0, 0) == 0;
		ok &= SYS(174, SIGUSR1, 0, guest(old), 8, 0, 0) == 0;
		ok &= field(old, 0, 4) == 0x08048000u && field(old, 4, 4) == 0 && field(old, 8, 4) == 0;

		// kill(self, SIGUSR1) is caught by fake_preempt -> held -> returned as signal_request with default restorer.
		struct emu_i386_state st;
		memset(&st, 0, sizeof(st));
		st.eax = 37;
		st.ebx = (uint32_t)getpid();
		st.ecx = SIGUSR1;
		ok &= emu_linux_syscall32_dispatch(&st) == 0;
		ok &= st.signal_request != NULL && st.signal_request->sig == SIGUSR1;
		ok &= st.signal_request && (st.signal_request->action.flags & EMU_GUEST_SA_RESTORER) != 0 &&
			st.signal_request->action.restorer != 0 && st.signal_request->action.restorer < EMU_GUEST32_TOP;

		// rt_sigreturn restores frame_restored and guest mask.
		g_fake_sigreturn_rc = 1;
		g_fake_sigreturn_mask = 0;
		memset(&st, 0, sizeof(st));
		st.eax = 173;
		ok &= emu_linux_syscall32_dispatch(&st) == 0 && st.frame_restored == 1;

		// Negative PID sign-extension in kill/tgkill: -1 with sig 0 checks permission, invalid negative tid is EINVAL.
		ok &= SYS(37, (uint32_t)-999999, 0, 0, 0, 0, 0) == -ESRCH;
		ok &= SYS(270, (uint32_t)-1, (uint32_t)-1, 0, 0, 0, 0) == -EINVAL;

		// rt_sigpending sees a blocked pending signal.
		uint8_t* set = gbuf(8);
		uint64_t usr2 = 1ULL << (SIGUSR2 - 1);
		memcpy(set, &usr2, 8);
		ok &= SYS(175, 0 /* SIG_BLOCK */, guest(set), 0, 8, 0, 0) == 0;
		ok &= SYS(270, (uint32_t)getpid(), (uint32_t)gettid(), SIGUSR2, 0, 0, 0) == 0;
		uint8_t* pend = gbuf(8);
		ok &= SYS(176, guest(pend), 8, 0, 0, 0, 0) == 0 && (field(pend, 0, 8) & usr2) != 0;

		// rt_sigsuspend unblocks SIGUSR2 temporarily, takes it, and returns -EINTR with signal_request.
		ok &= SYS(174, SIGUSR2, guest(act), 0, 8, 0, 0) == 0;
		uint64_t zero = 0;
		memcpy(set, &zero, 8);
		memset(&st, 0, sizeof(st));
		st.eax = 179;
		st.ebx = guest(set);
		st.ecx = 8;
		ok &= emu_linux_syscall32_dispatch(&st) == -EINTR && st.signal_request != NULL && st.signal_request->sig == SIGUSR2;

		// sigaltstack: 12-byte struct, < 4 GiB range check, ENOMEM for small stack, EPERM while on stack.
		uint8_t* ss = gbuf(12);
		uint8_t* oss = gbuf(12);
		uint8_t* altbuf = gbuf(4096);
		uint32_t bad_range[3] = { 0xfffff000u, 0, 0x2000 };
		memcpy(ss, bad_range, 12);
		ok &= SYS(186, guest(ss), 0, 0, 0, 0, 0) == -EFAULT;
		uint32_t tiny[3] = { guest(altbuf), 0, 512 };
		memcpy(ss, tiny, 12);
		ok &= SYS(186, guest(ss), 0, 0, 0, 0, 0) == -ENOMEM;
		uint32_t good[3] = { guest(altbuf), 0, 4096 };
		memcpy(ss, good, 12);
		ok &= SYS(186, guest(ss), guest(oss), 0, 0, 0, 0) == 0 && field(oss, 4, 4) == EMU_GUEST_SS_DISABLE;
		ok &= SYS(186, 0, guest(oss), 0, 0, 0, 0) == 0 && field(oss, 0, 4) == guest(altbuf) &&
			field(oss, 4, 4) == 0 && field(oss, 8, 4) == 4096;
		memset(&st, 0, sizeof(st));
		st.eax = 186;
		st.ebx = guest(ss);
		st.esp = guest(altbuf) + 2048;
		ok &= emu_linux_syscall32_dispatch(&st) == -EPERM;
		_exit(ok ? 0 : 1);
	}
	int status;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0,
		"i386 rt_sigaction, kill/tgkill, rt_sigpending, rt_sigsuspend, rt_sigreturn and sigaltstack work with signal hooks");
}

static void test_sigmask(void)
{
	uint8_t* set = gbuf(8);
	uint8_t* old = gbuf(8);
	uint64_t usr2 = 1ULL << (SIGUSR2 - 1);
	memcpy(set, &usr2, 8);
	sigset_t host;
	check(SYS(175, 0 /* SIG_BLOCK */, guest(set), guest(old), 8, 0, 0) == 0, "rt_sigprocmask(SIG_BLOCK)");
	sigprocmask(SIG_BLOCK, NULL, &host);
	check(sigismember(&host, SIGUSR2) == 1, "blocks the signal on the host");
	check(SYS(175, 1 /* SIG_UNBLOCK */, guest(set), guest(old), 8, 0, 0) == 0 && (field(old, 0, 8) & usr2), "SIG_UNBLOCK gives back the previous set");
	sigprocmask(SIG_BLOCK, NULL, &host);
	check(sigismember(&host, SIGUSR2) == 0, "and unblocks it");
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

#define PROT_RW_I386 3
#define MAP_PRIVATE_ANON 0x22 /* MAP_PRIVATE | MAP_ANONYMOUS, the values of the i386 ABI */
#define MAP_FIXED_NOREPLACE_I386 0x100000

// The protection the hook of a backend that skips the code check of read-only pages is told about
static struct { uint64_t start, length; int prot; int calls; } g_protected;

static void record_protect(uint64_t start, uint64_t length, int prot)
{
	g_protected.start = start;
	g_protected.length = length;
	g_protected.prot = prot;
	g_protected.calls++;
}

// Every change of the guest's memory protection is reported to the backend: a page that is not read-only runs under a
// check of its code, so a missed mprotect would leave stale code running
static void test_protect_hook(void)
{
	const uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE);
	emu_signals_set_protect_hook(record_protect);

	memset(&g_protected, 0, sizeof(g_protected));
	long m = SYS(192, 0, 2 * page, 5 /* PROT_READ | PROT_EXEC */, MAP_PRIVATE_ANON, (uint32_t)-1, 0);
	check(m > 0 && g_protected.calls == 1 && g_protected.start == (uint64_t)m && g_protected.length == 2 * page &&
		g_protected.prot == 5, "mmap2 reports the protection of the new mapping");

	check(SYS(125, (uint32_t)m, page, PROT_RW_I386, 0, 0, 0) == 0 && g_protected.calls == 2 &&
		g_protected.start == (uint64_t)m && g_protected.length == page && g_protected.prot == PROT_RW_I386,
		"mprotect reports the new protection");

	int before = g_protected.calls;
	check(SYS(125, 0xfffff000u, 0x2000, 0, 0, 0, 0) == -ENOMEM && g_protected.calls == before,
		"a failed mprotect reports nothing");

	memset(&g_protected, 0, sizeof(g_protected));
	check(SYS(91, (uint32_t)m, 2 * page, 0, 0, 0, 0) == 0 && g_protected.calls == 1 && g_protected.start == (uint64_t)m &&
		g_protected.length == 2 * page && g_protected.prot == 0, "munmap reports PROT_NONE");

	// mremap: the old range is gone, the new one is taken as writable (its protection is not known)
	long a = SYS(192, 0, page, 5, MAP_PRIVATE_ANON, (uint32_t)-1, 0);
	memset(&g_protected, 0, sizeof(g_protected));
	long moved = SYS(163, (uint32_t)a, page, 2 * page, 1 /* MREMAP_MAYMOVE */, 0, 0);
	check(moved > 0 && g_protected.calls == 2 && g_protected.start == (uint64_t)moved && g_protected.length == 2 * page &&
		(g_protected.prot & 2) != 0, "mremap reports the new range as writable");
	SYS(91, (uint32_t)moved, 2 * page, 0, 0, 0, 0);

	// brk: the pages given back may have been reported read-only and come back as fresh writable ones, so they are
	// reported as unknown (PROT_NONE)
	long cur_brk = SYS(45, 0, 0, 0, 0, 0, 0);
	long big_brk = SYS(45, (uint32_t)(cur_brk + 2 * page), 0, 0, 0, 0, 0);
	memset(&g_protected, 0, sizeof(g_protected));
	long shrunk_brk = SYS(45, (uint32_t)cur_brk, 0, 0, 0, 0, 0);
	check(big_brk > cur_brk && shrunk_brk == cur_brk && g_protected.calls == 1 && g_protected.length >= page &&
		g_protected.start + g_protected.length >= (uint64_t)big_brk && g_protected.prot == 0,
		"a brk that shrinks reports the pages it gave back as PROT_NONE");

	emu_signals_set_protect_hook(NULL);
}

static void test_mem(void)
{
	const uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE); // the host maps in its own pages: 4 KiB on the supported host
	long m = SYS(192, 0, page, PROT_RW_I386, MAP_PRIVATE_ANON, (uint32_t)-1, 0);
	check(m > 0 && m < (1L << 32) && !(m % 4096), "mmap2 returns an address below 4 GiB");
	*(volatile uint8_t*)(uintptr_t)m = 9;
	check(*(volatile uint8_t*)(uintptr_t)m == 9, "and the memory works");
	long top = SYS(192, 0xffff0000u, 4096, 1 /* PROT_READ */, MAP_PRIVATE_ANON | MAP_FIXED_NOREPLACE_I386, (uint32_t)-1, 0);
	check(top == (long)0xffff0000u, "mmap2 maps the page at 0xffff0000 (Darwin's i386 commpage)");
	check(SYS(192, 0xffff0000u, 4096, 1, MAP_PRIVATE_ANON | MAP_FIXED_NOREPLACE_I386, (uint32_t)-1, 0) == -EEXIST, "mapping it again without replacing is EEXIST");
	check(SYS(91, 0xffff0000u, 4096, 0, 0, 0, 0) == 0, "munmap");
	check(SYS(91, (uint32_t)m, 0, 0, 0, 0, 0) == -EINVAL, "munmap with a zero length is EINVAL");

	// mmap2 counts its file offset in 4 KiB pages: one host page in, and 4 GiB in (beyond what 32 bits of bytes reach).
	int fd = open("t32map", O_CREAT | O_RDWR | O_TRUNC, 0644);
	unlink("t32map");
	pwrite(fd, "first", 5, 0);
	pwrite(fd, "second", 6, page);
	pwrite(fd, "far", 3, 1LL << 32);
	long f = SYS(192, 0, page, 1, 0x2 /* MAP_PRIVATE */, fd, page / 4096);
	check(f > 0 && !memcmp((void*)(uintptr_t)f, "second", 6), "mmap2 offsets are in pages of 4 KiB");
	long far = SYS(192, 0, page, 1, 0x2, fd, 0x100000);
	check(far > 0 && !memcmp((void*)(uintptr_t)far, "far", 3), "an offset beyond 4 GiB of bytes is not truncated");
	close(fd);

	// mprotect makes the memory unreadable to the kernel too: a write from it fails with EFAULT.
	int p[2];
	pipe(p);
	check(SYS(125, (uint32_t)m, page, 0 /* PROT_NONE */, 0, 0, 0) == 0 && SYS(4, p[1], (uint32_t)m, 1, 0, 0, 0) == -EFAULT, "mprotect(PROT_NONE) takes the access away");
	check(SYS(125, (uint32_t)m, page, PROT_RW_I386, 0, 0, 0) == 0 && SYS(4, p[1], (uint32_t)m, 1, 0, 0, 0) == 1, "and gives it back");
	check(SYS(125, 0xfffff000u, 0x2000, 0, 0, 0, 0) == -ENOMEM, "mprotect beyond 4 GiB is ENOMEM");
	close(p[0]);
	close(p[1]);

	long moved = SYS(163, (uint32_t)m, page, 2 * page, 1 /* MREMAP_MAYMOVE */, 0, 0);
	check(moved > 0 && moved < (1L << 32) && *(volatile uint8_t*)(uintptr_t)moved == 9, "mremap grows the mapping and keeps its contents below 4 GiB");
	SYS(91, (uint32_t)moved, 2 * page, 0, 0, 0, 0);
	SYS(91, (uint32_t)f, page, 0, 0, 0, 0);
	SYS(91, (uint32_t)far, page, 0, 0, 0, 0);

	// The loader sets the break at the end of the image; the guest grows it in steps.
	emu_guest32_set_brk(emu_guest32_default(), 0x08000000u + 100);
	check(SYS(45, 0, 0, 0, 0, 0, 0) == 0x08000000 + 100, "brk(0) is the initial break");
	check(SYS(45, 0x08000000u + 100 + 2 * page, 0, 0, 0, 0, 0) == (long)(0x08000000u + 100 + 2 * page), "brk grows it");
	*(volatile uint8_t*)(uintptr_t)(0x08000000u + 100 + 2 * page - 1) = 1;
	check(SYS(45, 0x08000000u + 100, 0, 0, 0, 0, 0) == 0x08000000 + 100, "and shrinks it");
}

static void test_fds(void)
{
	uint8_t* fds = gbuf(8);
	check(SYS(42, guest(fds), 0, 0, 0, 0, 0) == 0, "pipe");
	int rd = (int)field(fds, 0, 4), wr = (int)field(fds, 4, 4);
	struct i386_iov { uint32_t base, len; };
	struct i386_iov* out = (struct i386_iov*)gbuf(16);
	out[0].base = gstr("abc");
	out[0].len = 3;
	out[1].base = gstr("defgh");
	out[1].len = 5;
	check(SYS(146, wr, guest(out), 2, 0, 0, 0) == 8, "writev gathers two buffers");
	uint8_t *a = gbuf(4), *b = gbuf(8);
	struct i386_iov* in = (struct i386_iov*)gbuf(16);
	in[0].base = guest(a);
	in[0].len = 4;
	in[1].base = guest(b);
	in[1].len = 8;
	check(SYS(145, rd, guest(in), 2, 0, 0, 0) == 8 && !memcmp(a, "abcd", 4) && !memcmp(b, "efgh", 4), "readv scatters into two buffers");
	check(SYS(146, wr, guest(out), 2000, 0, 0, 0) == -EINVAL, "more than 1024 iovecs is EINVAL");

	long d = SYS(41, wr, 0, 0, 0, 0, 0);
	check(d > wr && SYS(6, d, 0, 0, 0, 0, 0) == 0, "dup");
	check(SYS(63, wr, 100, 0, 0, 0, 0) == 100 && SYS(63, wr, wr, 0, 0, 0, 0) == wr && SYS(63, 9999, 9999, 0, 0, 0, 0) == -EBADF,
		"dup2, including onto itself and an invalid descriptor");
	check(SYS(330, wr, 101, 0, 0, 0, 0) == 101 && SYS(331, guest(fds), 0, 0, 0, 0) == 0, "dup3 and pipe2");
	check(SYS(331, guest(fds), 040000 /* O_DIRECT, the x86 value */, 0, 0, 0) == 0, "pipe2 converts O_DIRECT (040000 is O_DIRECTORY on the host)");
	close(100);
	close(101);
	close(rd);
	close(wr);
}

static void test_process(void)
{
	// fork + waitpid + wait4 (including WNOHANG leaving status untouched, negative pid -1, and i386 rusage).
	uint8_t* wst = gbuf(4);
	uint8_t* ru = gbuf(72);
	long child = SYS(2, 0, 0, 0, 0, 0, 0);
	if (child == 0)
		_exit(23);
	check(child > 0, "i386 fork returns positive child pid in parent");
	memset(wst, 0, 4);
	memset(ru, 0, 72);
	long reaped = SYS(114, (uint32_t)-1, guest(wst), 0, guest(ru), 0, 0);
	int32_t st = (int32_t)field(wst, 0, 4);
	check(reaped == child && WIFEXITED(st) && WEXITSTATUS(st) == 23, "wait4(-1) reaps child and writes exit status");
	check(SYS(7, (uint32_t)-1, guest(wst), WNOHANG, 0, 0, 0) == -ECHILD, "waitpid(-1, WNOHANG) with no children is ECHILD");
	check(SYS(7, (uint32_t)-1, 0xfffffffeu, 0, 0, 0, 0) == -EFAULT, "waitpid status crossing 4 GiB is EFAULT");

	// Active child: waitpid(WNOHANG) returns 0 and leaves the guest status word untouched.
	int hold[2];
	if (pipe(hold) == 0) {
		long active = SYS(2, 0, 0, 0, 0, 0, 0);
		if (active == 0) {
			close(hold[1]);
			char c = 0;
			(void)read(hold[0], &c, 1);
			_exit(0);
		}
		close(hold[0]);
		uint32_t sentinel = 0x55aa55aau;
		memcpy(wst, &sentinel, 4);
		long w0 = SYS(7, (uint32_t)active, guest(wst), WNOHANG, 0, 0, 0);
		check(w0 == 0 && field(wst, 0, 4) == sentinel, "waitpid(WNOHANG) on running child returns 0 and preserves guest status word");
		close(hold[1]);
		check(SYS(7, (uint32_t)active, guest(wst), 0, 0, 0, 0) == active, "reap active child after closing pipe");
	}

	// execve: NULL argv/envp, invalid path, page-boundary path, wrapped pointer array, and real exec of /bin/true.
	check(SYS(11, 0, 0, 0, 0, 0, 0) == -EFAULT, "execve with NULL path is EFAULT");
	check(SYS(11, gstr("/nonexistent/emu32-execve"), 0, 0, 0, 0, 0) == -ENOENT, "execve accepts NULL argv/envp and reports ENOENT");
	check(SYS(11, gstr("/bin/true"), 0xfffffffeu, 0, 0, 0, 0) == -EFAULT, "execve argv crossing 4 GiB is EFAULT");
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	long two = emu_guest32_mmap(emu_guest32_default(), 0, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (two > 0) {
		mprotect((void*)(uintptr_t)(two + (long)page), page, PROT_NONE);
		static const char edge_path[] = "/nonexistent/emu32-edge";
		uint32_t edge_addr = (uint32_t)(two + (long)page - (long)sizeof(edge_path));
		memcpy((void*)(uintptr_t)edge_addr, edge_path, sizeof(edge_path));
		check(SYS(11, edge_addr, 0, 0, 0, 0, 0) == -ENOENT, "execve accepts valid C string ending right at a page boundary before PROT_NONE");
		emu_guest32_munmap(emu_guest32_default(), (uint32_t)two, 2 * page);
	}
	uint32_t* argv32 = (uint32_t*)gbuf(12);
	argv32[0] = gstr("/bin/true");
	argv32[1] = 0;
	uint32_t* envp32 = (uint32_t*)gbuf(12);
	envp32[0] = gstr("EMU32_TEST=1");
	envp32[1] = 0;
	child = SYS(2, 0, 0, 0, 0, 0, 0);
	if (child == 0) {
		SYS(11, gstr("/bin/true"), guest(argv32), guest(envp32), 0, 0, 0);
		SYS(11, gstr("/usr/bin/true"), guest(argv32), guest(envp32), 0, 0, 0);
		_exit(99);
	}
	reaped = SYS(7, (uint32_t)child, guest(wst), 0, 0, 0, 0);
	st = (int32_t)field(wst, 0, 4);
	check(reaped == child && WIFEXITED(st) && WEXITSTATUS(st) == 0, "execve translates 32-bit argv/envp and executes target");
}

static void test_futex_and_dir(void)
{
	int dfd = open(".", O_RDONLY | O_DIRECTORY);
	uint8_t* dents = gbuf(1024);
	long dn = SYS(220, dfd, guest(dents), 1024, 0, 0, 0);
	int saw_dot = 0;
	for (long off = 0; dn > 0 && off + 19 <= dn;) {
		uint64_t ino = field(dents, (size_t)off, 8);
		uint16_t reclen = (uint16_t)field(dents, (size_t)off + 16, 2);
		if (reclen < 19 || off + reclen > dn)
			break;
		if (ino != 0 && strcmp((const char*)(dents + off + 19), ".") == 0)
			saw_dot = 1;
		off += reclen;
	}
	check(dn > 0 && saw_dot, "getdents64 reads linux_dirent64 entries including '.'");
	check(SYS(220, dfd, 0xfffff800u, 4096, 0, 0, 0) == -EFAULT, "getdents64 rejects buffer crossing 4 GiB");
	close(dfd);

	uint32_t* cpu = (uint32_t*)gbuf(8);
	cpu[0] = cpu[1] = 0xffffffffu;
	check(SYS(318, guest(cpu), guest(cpu + 1), 0, 0, 0, 0) == 0 && cpu[0] < 4096, "getcpu writes cpu and node");
	check(SYS(318, 0, 0, 0xffffffffu, 0, 0, 0) == 0, "getcpu accepts NULL pointers and ignores unused cache arg");
	check(SYS(318, 0xfffffffeu, 0, 0, 0, 0, 0) == -EFAULT, "getcpu rejects pointer crossing 4 GiB");

	uint32_t* fword = (uint32_t*)gbuf(16);
	fword[0] = 7;
	fword[1] = 0;
	int32_t* fts = (int32_t*)gbuf(8);
	fts[0] = 0;
	fts[1] = 5 * 1000 * 1000;
	check(SYS(240, guest(fword), 128 /* FUTEX_WAIT_PRIVATE */, 8, 0, 0, 0) == -EAGAIN, "futex WAIT with mismatched val returns EAGAIN");
	check(SYS(240, guest(fword), 128 /* FUTEX_WAIT_PRIVATE */, 7, guest(fts), 0, 0) == -ETIMEDOUT, "futex WAIT converts i386_timespec and times out");
	check(SYS(240, guest(fword), 128, 7, 0xfffffffcu, 0, 0) == -EFAULT, "futex WAIT rejects timeout crossing 4 GiB");
	check(SYS(240, guest(fword), 129 /* FUTEX_WAKE_PRIVATE */, 1, 0, 0, 0) == 0, "futex WAKE with no waiters returns 0");
	// val2 = 1 (unmapped address 0x1 if misread as timespec*) must pass as integer max_requeue for CMP_REQUEUE.
	check(SYS(240, guest(fword), 132 /* FUTEX_CMP_REQUEUE_PRIVATE */, 1, 1, guest(fword + 1), 7) == 0,
		"futex CMP_REQUEUE treats a[3] as integer val2 rather than timespec pointer");
	check(SYS(240, guest(fword), 132, 1, 1, 0xfffffffeu, 7) == -EFAULT, "futex CMP_REQUEUE rejects uaddr2 crossing 4 GiB");
	check(SYS(240, 0xfffffffeu, 129, 1, 0, 0, 0) == -EFAULT, "futex rejects uaddr crossing 4 GiB");
	check(SYS(240, guest(fword), 512 | 1, 1, 0, 0, 0) == -ENOSYS, "futex rejects unsupported flag bits");
}

static void test_mux(void)
{
	int p[2];
	pipe(p);
	check(SYS(254, 0, 0, 0, 0, 0, 0) == -EINVAL, "epoll_create(0) returns EINVAL");
	long ep = SYS(329, 02000000 /* EPOLL_CLOEXEC */, 0, 0, 0, 0, 0);
	check(ep >= 0 && (fcntl((int)ep, F_GETFD) & FD_CLOEXEC), "epoll_create1 sets FD_CLOEXEC");
	uint8_t* ev = gbuf(24);
	uint32_t ev_in = 1; // EPOLLIN
	uint64_t tag = 0xfeedfacecafebabeULL;
	memcpy(ev, &ev_in, 4);
	memcpy(ev + 4, &tag, 8);
	check(SYS(255, ep, 1 /* EPOLL_CTL_ADD */, p[0], guest(ev), 0, 0) == 0, "epoll_ctl ADD");
	check(SYS(256, ep, guest(ev + 12), 1, 0, 0, 0) == 0, "epoll_wait nonblocking empty returns 0");
	write(p[1], "x", 1);
	check(SYS(256, ep, guest(ev + 12), 1, 50, 0, 0) == 1 && field(ev + 12, 0, 4) == 1 &&
		field(ev + 12, 4, 8) == tag, "epoll_wait returns 12-byte packed event with 64-bit data");
	uint64_t* mask = (uint64_t*)gbuf(8);
	*mask = 0;
	check(SYS(319, ep, guest(ev + 12), 1, 0, guest(mask), 4) == -EINVAL, "epoll_pwait rejects bad sigsetsize");
	check(SYS(319, ep, guest(ev + 12), 1, 10, guest(mask), 8) == 1 && field(ev + 12, 4, 8) == tag, "epoll_pwait returns event");
	check(SYS(256, ep, 0xfffffff8u, 1, 0, 0, 0) == -EFAULT, "epoll_wait rejects buffer crossing 4 GiB");
	char ch;
	read(p[0], &ch, 1);
	check(SYS(255, ep, 2 /* EPOLL_CTL_DEL */, p[0], 0, 0, 0) == 0, "epoll_ctl DEL accepts NULL event");
	close((int)ep);

	uint8_t* pfd = gbuf(8);
	int32_t fd0 = p[0];
	int16_t pev = 1; // POLLIN
	memcpy(pfd, &fd0, 4);
	memcpy(pfd + 4, &pev, 2);
	write(p[1], "y", 1);
	check(SYS(168, guest(pfd), 1, 50, 0, 0, 0) == 1 && (field(pfd, 6, 2) & 1) == 1, "poll reports POLLIN");
	int32_t* pts = (int32_t*)gbuf(8);
	pts[0] = 0;
	pts[1] = 10 * 1000 * 1000;
	read(p[0], &ch, 1);
	check(SYS(309, guest(pfd), 1, guest(pts), guest(mask), 8, 0) == 0, "ppoll times out cleanly with guest mask");
	check(SYS(168, 0xfffffffcu, 1, 0, 0, 0, 0) == -EFAULT, "poll rejects pollfd crossing 4 GiB");

	write(p[1], "z", 1);
	if (p[0] < 32) {
		uint32_t* fds4 = (uint32_t*)gbuf(8);
		fds4[0] = 1u << p[0];
		fds4[1] = 0xa5a5a5a5u;
		int32_t* tv = (int32_t*)gbuf(8);
		tv[0] = 1;
		tv[1] = 0;
		check(SYS(142, p[0] + 1, guest(fds4), 0, 0, guest(tv), 0) == 1 && (fds4[0] & (1u << p[0])) != 0 &&
			fds4[1] == 0xa5a5a5a5u, "_newselect copies only 4-byte fd_set words without overrunning neighbour");
	}
	uint32_t* pack = (uint32_t*)gbuf(8);
	pack[0] = guest(mask);
	pack[1] = 8;
	pts[0] = 0;
	pts[1] = 0;
	check(SYS(308, 0, 0, 0, 0, guest(pts), guest(pack)) == 0, "pselect6 with sigmask pack");
	long ro_ts = emu_guest32_mmap(emu_guest32_default(), 0, (uint32_t)sysconf(_SC_PAGESIZE), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	((int32_t*)(uintptr_t)ro_ts)[1] = 1;
	mprotect((void*)(uintptr_t)ro_ts, (size_t)sysconf(_SC_PAGESIZE), PROT_READ);
	check(SYS(309, 0, 0, (uint32_t)ro_ts, 0, 0, 0) == 0 && SYS(308, 0, 0, 0, 0, (uint32_t)ro_ts, 0) == 0 &&
		((const int32_t*)(uintptr_t)ro_ts)[1] == 1, "ppoll and pselect6 leave read-only const timespec untouched");
	emu_guest32_munmap(emu_guest32_default(), (uint32_t)ro_ts, (uint32_t)sysconf(_SC_PAGESIZE));
	check(SYS(142, (uint32_t)-1, 0, 0, 0, 0, 0) == -EINVAL, "_newselect rejects negative nfds");

	pid_t pid = fork();
	if (pid == 0) {
		emu_signals_set_hooks(fake_preempt, fake_deliver, fake_sigreturn);
		uint32_t act[5] = { 0x08048000u, 0, 0, 0, 0 };
		uint64_t usr2 = 1ULL << (SIGUSR2 - 1), zero = 0;
		memcpy(ev, act, 20);
		int ok = SYS(174, SIGUSR2, guest(ev), 0, 8, 0, 0) == 0 &&
			SYS(175, 0, guest(memcpy(mask, &usr2, 8)), 0, 8, 0, 0) == 0 &&
			SYS(270, (uint32_t)getpid(), (uint32_t)gettid(), SIGUSR2, 0, 0, 0) == 0;
		long e2 = SYS(329, 0, 0, 0, 0, 0, 0);
		memcpy(mask, &zero, 8);
		struct emu_i386_state st = { .eax = 319, .ebx = (uint32_t)e2, .ecx = guest(ev), .edx = 1, .esi = 500, .edi = guest(mask), .ebp = 8 };
		ok &= emu_linux_syscall32_dispatch(&st) == -EINTR && st.signal_request && st.signal_request->sig == SIGUSR2;
		_exit(ok ? 0 : 1);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "epoll_pwait unblocks wait mask and delivers pending guest signal");
	close(p[0]);
	close(p[1]);
}

static void test_kqueue_fds(void)
{
	long efd = SYS(323, 3, 0, 0, 0, 0, 0);
	uint64_t* cnt = (uint64_t*)gbuf(8);
	check(efd >= 0 && SYS(3, efd, guest(cnt), 8, 0, 0, 0) == 8 && *cnt == 3, "eventfd initial count reads as uint64");
	close((int)efd);
	long efd2 = SYS(328, 0, 02000000 | 04000 /* EFD_CLOEXEC | EFD_NONBLOCK */, 0, 0, 0, 0);
	check(efd2 >= 0 && (fcntl((int)efd2, F_GETFD) & FD_CLOEXEC) && SYS(3, efd2, guest(cnt), 8, 0, 0, 0) == -EAGAIN,
		"eventfd2 sets CLOEXEC and NONBLOCK");
	close((int)efd2);

	long tfd = SYS(322, 1 /* CLOCK_MONOTONIC */, 02000000 /* TFD_CLOEXEC */, 0, 0, 0, 0);
	int32_t* its = (int32_t*)gbuf(32);
	its[0] = 2;
	its[1] = 0;
	its[2] = 0;
	its[3] = 5 * 1000 * 1000;
	check(tfd >= 0 && SYS(325, tfd, 0, guest(its), guest(its + 4), 0, 0) == 0, "timerfd_create and timerfd_settime");
	check(SYS(326, tfd, guest(its + 4), 0, 0, 0, 0) == 0 && its[4] == 2, "timerfd_gettime returns 16-byte i386_itimerspec");
	check(SYS(3, tfd, guest(cnt), 8, 0, 0, 0) == 8 && *cnt >= 1, "timerfd fires and yields uint64 expiration count");
	check(SYS(325, tfd, 0, 0xfffffff4u, 0, 0, 0) == -EFAULT && SYS(326, tfd, 0xfffffff4u, 0, 0, 0) == -EFAULT,
		"timerfd_settime/gettime reject buffers crossing 4 GiB");
	close((int)tfd);

	long ifd = SYS(291, 0, 0, 0, 0, 0, 0);
	long ifd2 = SYS(332, 02000000 | 04000 /* IN_CLOEXEC | IN_NONBLOCK */, 0, 0, 0, 0, 0);
	check(ifd >= 0 && ifd2 >= 0 && (fcntl((int)ifd2, F_GETFD) & FD_CLOEXEC), "inotify_init and inotify_init1");
	close((int)ifd);
	char fn[64];
	snprintf(fn, sizeof(fn), "t32ino.%d", getpid());
	close(open(fn, O_CREAT | O_WRONLY, 0644));
	long wd = SYS(292, ifd2, gstr(fn), 0x200 /* IN_DELETE_SELF */ | 0x2 /* IN_MODIFY */, 0, 0, 0);
	check(wd >= 0 && SYS(292, ifd2, 0xfffffff8u, 2, 0, 0, 0) == -EFAULT, "inotify_add_watch and 4 GiB path check");
	unlink(fn);
	uint8_t* iev = gbuf(64);
	check(SYS(3, ifd2, guest(iev), 64, 0, 0, 0) >= 16 && (int32_t)field(iev, 0, 4) == wd, "inotify delivers watch event");
	long rmrc = SYS(293, ifd2, wd, 0, 0, 0, 0);
	check(rmrc == 0 || rmrc == -EINVAL, "inotify_rm_watch");
	close((int)ifd2);

	uint64_t* smask = (uint64_t*)gbuf(8);
	*smask = 1ULL << (SIGUSR2 - 1);
	check(SYS(327, (uint32_t)-1, guest(smask), 4, 0, 0, 0) == -EINVAL, "signalfd4 rejects bad sizemask");
	check(SYS(327, (uint32_t)-1, 0xfffffffcu, 8, 0, 0, 0) == -EFAULT, "signalfd4 rejects mask crossing 4 GiB");
	long sfd = SYS(327, (uint32_t)-1, guest(smask), 8, 02000000 | 04000, 0, 0);
	check(sfd >= 0 && (fcntl((int)sfd, F_GETFD) & FD_CLOEXEC), "signalfd4 creates nonblocking cloexec fd");
	close((int)sfd);
}

// faccessat2 (439): the flags reach the kernel, which faccessat (307) cannot take.
static void test_faccessat2(void)
{
	char file[64], link[64];
	snprintf(file, sizeof(file), "t32acc.%d", getpid());
	snprintf(link, sizeof(link), "t32acl.%d", getpid());
	int fd = open(file, O_CREAT | O_RDWR | O_TRUNC, 0400);
	check(fd >= 0 && symlink("t32-no-such-target", link) == 0, "faccessat2 files");

	check(SYS(439, AT_FDCWD_I386, gstr(file), 4 /* R_OK */, 0, 0, 0) == 0, "faccessat2 of a readable file");
	if (geteuid() != 0) {
		check(SYS(439, AT_FDCWD_I386, gstr(file), 1 /* X_OK */, 0, 0, 0) == -EACCES,
			"faccessat2 without the permission gives EACCES");
	} else {
		printf("SKIP: faccessat2 EACCES (root)\n");
	}
	check(SYS(439, AT_FDCWD_I386, gstr(file), 4, 0x200 /* AT_EACCESS */, 0, 0) == 0, "faccessat2 AT_EACCESS");
	check(SYS(439, AT_FDCWD_I386, gstr(link), 0 /* F_OK */, 0, 0, 0) == -ENOENT &&
		SYS(439, AT_FDCWD_I386, gstr(link), 0, 0x100 /* AT_SYMLINK_NOFOLLOW */, 0, 0) == 0,
		"faccessat2 AT_SYMLINK_NOFOLLOW checks a dangling link itself");
	check(SYS(439, fd, gstr(""), 4, 0x1000 /* AT_EMPTY_PATH */, 0, 0) == 0, "faccessat2 AT_EMPTY_PATH on a descriptor");
	check(SYS(439, AT_FDCWD_I386, 0xfffffff8u, 4, 0, 0, 0) == -EFAULT, "faccessat2 bad path pointer gives EFAULT");
	check(SYS(439, AT_FDCWD_I386, gstr(file), 4, 0x1 /* no such flag */, 0, 0) == -EINVAL,
		"faccessat2 unknown flag gives EINVAL");

	close(fd);
	unlink(file);
	unlink(link);
}

static void test_fs_at_and_xattr(void)
{
	char dir[64];
	snprintf(dir, sizeof(dir), "t32at.%d", getpid());
	check(SYS(296, AT_FDCWD_I386, gstr(dir), 0755, 0, 0, 0) == 0, "mkdirat(AT_FDCWD)");
	int dfd = open(dir, O_RDONLY | O_DIRECTORY);
	int cwd = open(".", O_RDONLY | O_DIRECTORY);
	check(SYS(133, dfd, 0, 0, 0, 0, 0) == 0 && SYS(133, cwd, 0, 0, 0, 0, 0) == 0, "fchdir round-trip");
	close(cwd);

	int fd = openat(dfd, "base", O_CREAT | O_RDWR | O_TRUNC, 0600);
	write(fd, "hello", 5);
	check(SYS(118, fd, 0, 0, 0, 0, 0) == 0 && SYS(148, fd, 0, 0, 0, 0, 0) == 0, "fsync and fdatasync");
	check(SYS(94, fd, 0644, 0, 0, 0, 0) == 0 && SYS(207, fd, (uint32_t)-1, (uint32_t)-1, 0, 0, 0) == 0, "fchmod and fchown32");
	check(SYS(297, dfd, gstr("fifo"), S_IFIFO | 0600, 0, 0, 0) == 0, "mknodat FIFO");
	check(SYS(307, dfd, gstr("base"), 4 /* R_OK */, 0, 0, 0) == 0, "faccessat");
	check(SYS(306, dfd, gstr("base"), 0640, 0, 0, 0) == 0, "fchmodat");
	check(SYS(298, dfd, gstr("base"), (uint32_t)-1, (uint32_t)-1, 0, 0) == 0, "fchownat");

	check(SYS(303, dfd, gstr("base"), dfd, gstr("hard"), 0, 0) == 0, "linkat");
	check(SYS(304, gstr("base"), dfd, gstr("sym"), 0, 0, 0) == 0, "symlinkat");
	uint8_t* rbuf = gbuf(16);
	check(SYS(305, dfd, gstr("sym"), guest(rbuf), 16, 0, 0) == 4 && !memcmp(rbuf, "base", 4), "readlinkat");
	check(SYS(305, dfd, gstr("sym"), guest(rbuf), (uint32_t)-5, 0, 0) == -EINVAL &&
		SYS(305, dfd, gstr("sym"), guest(rbuf), 0, 0, 0) == -EINVAL &&
		SYS(305, dfd, 0xfffffff8u, guest(rbuf), (uint32_t)-5, 0, 0) == -EFAULT,
		"readlinkat rejects non-positive bufsiz with EINVAL after validating pathname");
	check(SYS(305, dfd, gstr("sym"), 0xfffffff8u, 16, 0, 0) == -EFAULT, "readlinkat rejects buffer crossing 4 GiB");
	check(SYS(302, dfd, gstr("hard"), dfd, gstr("hard2"), 0, 0) == 0, "renameat");
	check(SYS(353, dfd, gstr("hard2"), dfd, gstr("sym"), 1 /* RENAME_NOREPLACE */, 0) == -EEXIST, "renameat2 honours RENAME_NOREPLACE");

	char p1[80], p2[80], ps[80];
	snprintf(p1, sizeof(p1), "%s/base", dir);
	snprintf(p2, sizeof(p2), "%s/l2", dir);
	snprintf(ps, sizeof(ps), "%s/s2", dir);
	check(SYS(9, gstr(p1), gstr(p2), 0, 0, 0, 0) == 0 && SYS(83, gstr("base"), gstr(ps), 0, 0, 0, 0) == 0, "link and symlink");
	check(SYS(15, gstr(p1), 0644, 0, 0, 0, 0) == 0 && SYS(212, gstr(p1), (uint32_t)-1, (uint32_t)-1, 0, 0, 0) == 0 &&
		SYS(198, gstr(ps), (uint32_t)-1, (uint32_t)-1, 0, 0, 0) == 0, "chmod, chown32 and lchown32");
	long old_mask = SYS(60, 0077, 0, 0, 0, 0, 0);
	check(old_mask >= 0 && SYS(60, (uint32_t)old_mask, 0, 0, 0, 0, 0) == 0077, "umask");

	int32_t* uts = (int32_t*)gbuf(16);
	uts[0] = 1700000100;
	uts[1] = 123456000;
	uts[2] = 0;
	uts[3] = 0x3ffffffe; // UTIME_OMIT
	check(SYS(320, dfd, gstr("base"), guest(uts), 0, 0, 0) == 0 && SYS(320, fd, 0, guest(uts), 0, 0, 0) == 0,
		"utimensat sets atime with UTIME_OMIT and supports NULL path (futimens)");
	uint8_t* st = gbuf(96);
	check(SYS(197, fd, guest(st), 0, 0, 0, 0) == 0 && field(st, 64, 4) == 1700000100, "fstat64 observes updated atime");
	int32_t* utv = (int32_t*)gbuf(16);
	utv[0] = 1700000200;
	utv[1] = 500000;
	utv[2] = 1700000300;
	utv[3] = 250000;
	check(SYS(271, gstr(p1), guest(utv), 0, 0, 0, 0) == 0 && field((SYS(197, fd, guest(st), 0, 0, 0, 0), st), 72, 4) == 1700000300,
		"utimes updates mtime");
	utv[1] = 1000000;
	check(SYS(271, gstr(p1), guest(utv), 0, 0, 0, 0) == -EINVAL, "utimes rejects out-of-range tv_usec");

	uint32_t xname = gstr("user.emu32");
	uint8_t* xbuf = gbuf(64);
	check(SYS(226, gstr(p1), xname, 0xfffffff8u, 16, 0, 0) == -EFAULT &&
		SYS(229, gstr(p1), xname, 0xfffffff8u, 16, 0, 0) == -EFAULT &&
		SYS(232, gstr(p1), 0xfffffff8u, 16, 0, 0, 0) == -EFAULT, "xattr calls reject buffers crossing 4 GiB");
	long xr = SYS(228, fd, xname, gstr("val"), 3, 0, 0);
	if (xr == 0) {
		check(SYS(231, fd, xname, guest(xbuf), 64, 0, 0) == 3 && !memcmp(xbuf, "val", 3), "fsetxattr and fgetxattr round-trip");
		check(SYS(234, fd, guest(xbuf), 64, 0, 0, 0) > 0 && SYS(237, fd, xname, 0, 0, 0, 0) == 0, "flistxattr and fremovexattr");
	} else {
		check(xr == -EOPNOTSUPP, "fsetxattr reaches kernel on filesystem without user xattrs");
	}

	close(fd);
	SYS(301, dfd, gstr("fifo"), 0, 0, 0, 0);
	SYS(301, dfd, gstr("hard2"), 0, 0, 0, 0);
	SYS(301, dfd, gstr("sym"), 0, 0, 0, 0);
	SYS(301, dfd, gstr("l2"), 0, 0, 0, 0);
	SYS(301, dfd, gstr("s2"), 0, 0, 0, 0);
	check(SYS(301, dfd, gstr("base"), 0, 0, 0, 0) == 0, "unlinkat file");
	close(dfd);
	check(SYS(301, AT_FDCWD_I386, gstr(dir), 0x200 /* AT_REMOVEDIR */, 0, 0, 0) == 0, "unlinkat AT_REMOVEDIR");
}

static void test_sys_and_vm(void)
{
	const uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE);
	long pg = SYS(192, 0, page, 3, 0x22, (uint32_t)-1, 0);
	*(volatile uint8_t*)(uintptr_t)pg = 0x42;
	uint8_t* vec = gbuf(8);
	check(SYS(218, (uint32_t)pg, page, guest(vec), 0, 0, 0) == 0 && (vec[0] & 1) == 1, "mincore reports resident page");
	check(SYS(218, (uint32_t)pg, 0, 0, 0, 0, 0) == 0 && SYS(218, (uint32_t)pg + 1, page, guest(vec), 0, 0, 0) == -EINVAL,
		"mincore(page, 0, 0) returns 0 and unaligned address returns EINVAL");
	check(SYS(219, (uint32_t)pg, page, 4 /* MADV_DONTNEED */, 0, 0, 0) == 0 && *(volatile uint8_t*)(uintptr_t)pg == 0, "madvise MADV_DONTNEED");
	check(SYS(219, 0xfffff000u, 0x2000, 4, 0, 0, 0) == -ENOMEM && SYS(218, (uint32_t)pg, page, 0xffffffffu, 0, 0, 0) == -EFAULT,
		"madvise and mincore reject ranges crossing 4 GiB");
	check(SYS(144, (uint32_t)pg, page, 4 /* MS_SYNC */, 0, 0, 0) == 0, "msync");
	long ml = SYS(150, (uint32_t)pg, page, 0, 0, 0, 0);
	check(ml == 0 || ml == -ENOMEM || ml == -EPERM, "mlock");
	if (ml == 0)
		check(SYS(151, (uint32_t)pg, page, 0, 0, 0, 0) == 0, "munlock");
	SYS(91, (uint32_t)pg, page, 0, 0, 0, 0);

	uint32_t* rl = (uint32_t*)gbuf(8);
	uint64_t* rl64 = (uint64_t*)gbuf(16);
	check(SYS(191, 7 /* RLIMIT_NOFILE */, guest(rl), 0, 0, 0, 0) == 0 && rl[0] > 0 && rl[0] <= rl[1], "ugetrlimit");
	check(SYS(75, 7, guest(rl), 0, 0, 0, 0) == 0, "setrlimit");
	check(SYS(340, 0, 7, 0, guest(rl64), 0, 0) == 0 && rl64[0] == rl[0], "prlimit64");
	uint8_t* ru = gbuf(72);
	check(SYS(77, 0 /* RUSAGE_SELF */, guest(ru), 0, 0, 0, 0) == 0, "getrusage");

	uint8_t* sf = gbuf(84);
	check(SYS(268, gstr("."), 80, guest(sf), 0, 0, 0) == -EINVAL, "statfs64 requires sz == 84");
	check(SYS(268, gstr("."), 84, guest(sf), 0, 0, 0) == 0 && field(sf, 4, 4) > 0, "statfs64 writes 84-byte struct");
	int dfd = open(".", O_RDONLY);
	check(SYS(269, dfd, 84, guest(sf), 0, 0, 0) == 0 && SYS(269, dfd, 84, 0xfffffff0u, 0, 0, 0) == -EFAULT, "fstatfs64 and 4 GiB check");
	close(dfd);

	uint8_t* si = gbuf(64);
	check(SYS(116, guest(si), 0, 0, 0, 0, 0) == 0 && field(si, 16, 4) > 0 && field(si, 52, 4) >= 1, "sysinfo writes 64-byte struct");
}

static void test_proc_timers_and_waitid(void)
{
	check(SYS(65, 0, 0, 0, 0, 0, 0) == getpgrp() && SYS(132, 0, 0, 0, 0, 0, 0) == getpgid(0) &&
		SYS(147, 0, 0, 0, 0, 0, 0) == getsid(0), "getpgrp, getpgid and getsid");
	long prio = SYS(96, 0 /* PRIO_PROCESS */, 0, 0, 0, 0, 0);
	check(prio >= 1 && prio <= 40, "getpriority returns kernel 20-nice range");
	check(SYS(136, 0xffffffffu, 0, 0, 0, 0, 0) >= 0 && SYS(136, 8, 0, 0, 0, 0, 0) == -EINVAL,
		"personality allows query only");

	uint8_t* pname = gbuf(16);
	uint8_t* orig = gbuf(16);
	check(SYS(172, 16 /* PR_GET_NAME */, guest(orig), 0, 0, 0, 0) == 0 &&
		SYS(172, 15 /* PR_SET_NAME */, gstr("emu32-t"), 0, 0, 0, 0) == 0 &&
		SYS(172, 16, guest(pname), 0, 0, 0, 0) == 0 && strcmp((char*)pname, "emu32-t") == 0,
		"prctl PR_SET_NAME and PR_GET_NAME");
	SYS(172, 15, guest(orig), 0, 0, 0, 0);
	check(SYS(172, 3 /* PR_GET_DUMPABLE */, 0, 0, 0, 0, 0) >= 0 && SYS(172, 9999, 0, 0, 0, 0, 0) == -EINVAL,
		"prctl PR_GET_DUMPABLE and unknown option EINVAL");

	int32_t* itv = (int32_t*)gbuf(32);
	itv[2] = 10;
	check(SYS(104, 0 /* ITIMER_REAL */, guest(itv), guest(itv + 4), 0, 0, 0) == 0 &&
		SYS(105, 0, guest(itv + 4), 0, 0, 0, 0) == 0 && itv[6] > 0, "setitimer and getitimer");
	itv[2] = 0;
	SYS(104, 0, guest(itv), 0, 0, 0, 0);

	pid_t ch = fork();
	if (ch == 0) {
		int ok = SYS(66, 0, 0, 0, 0, 0, 0) > 0 && SYS(97, 0, 0, 19, 0, 0, 0) == 0;
		pid_t gc = fork();
		if (gc == 0)
			_exit(SYS(57, 0, 0, 0, 0, 0, 0) == 0 ? 0 : 1);
		int gst = 0;
		waitpid(gc, &gst, 0);
		_exit(ok && WIFEXITED(gst) && WEXITSTATUS(gst) == 0 ? 55 : 99);
	}
	uint8_t* winfo = gbuf(128);
	uint8_t* wru = gbuf(72);
	check(SYS(284, 1 /* P_PID */, (uint32_t)ch, guest(winfo), 4 /* WEXITED */, guest(wru), 0) == 0 &&
		field(winfo, 0, 4) == SIGCHLD && (pid_t)field(winfo, 12, 4) == ch && field(winfo, 20, 4) == 55,
		"waitid + setpgid/setsid/setpriority fills 128-byte i386 siginfo");

	pid_t sigch = fork();
	if (sigch == 0) {
		emu_signals_set_hooks(fake_preempt, fake_deliver, fake_sigreturn);
		uint64_t usr2 = 1ULL << (SIGUSR2 - 1);
		uint64_t* set = (uint64_t*)gbuf(8);
		*set = usr2;
		int32_t* zts = (int32_t*)gbuf(8);
		int ok = SYS(175, 0, guest(set), 0, 8, 0, 0) == 0 &&
			SYS(270, (uint32_t)getpid(), (uint32_t)gettid(), SIGUSR2, 0, 0, 0) == 0 &&
			SYS(177, guest(set), guest(winfo), guest(zts), 8, 0, 0) == SIGUSR2 &&
			field(winfo, 0, 4) == SIGUSR2 &&
			SYS(177, guest(set), guest(winfo), guest(zts), 8, 0, 0) == -EAGAIN;
		_exit(ok ? 0 : 1);
	}
	int st = 0;
	waitpid(sigch, &st, 0);
	check(WIFEXITED(st) && WEXITSTATUS(st) == 0, "rt_sigtimedwait consumes pending signal and returns i386 siginfo");

	pid_t queued = fork();
	if (queued == 0) {
		sigset_t block;
		sigemptyset(&block);
		sigaddset(&block, SIGUSR1);
		sigprocmask(SIG_BLOCK, &block, NULL);
		int32_t* info = (int32_t*)gbuf(128);
		memset(info, 0, 128);
		info[0] = SIGUSR1;
		info[2] = -100; // si_code
		info[3] = getpid();
		info[5] = 1234; // si_value
		siginfo_t got;
		struct timespec none = { 0, 0 };
		int ok = SYS(178, (uint32_t)getpid(), SIGUSR1, guest(info), 0, 0, 0) == 0 &&
			sigtimedwait(&block, &got, &none) == SIGUSR1 && got.si_code == -100 && got.si_pid == getpid() &&
			got.si_value.sival_int == 1234;
		_exit(ok ? 0 : 1);
	}
	st = 0;
	waitpid(queued, &st, 0);
	check(WIFEXITED(st) && WEXITSTATUS(st) == 0, "rt_sigqueueinfo queues the guest's siginfo");

	const uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE);
	const uint32_t top = (uint32_t)(0x100000000ULL - page);
	long top_map = SYS(192, top, page, 3, 0x22 | 0x100000, (uint32_t)-1, 0);
	if (top_map == (long)top) {
		memset((void*)(uintptr_t)(0x100000000ULL - 15u), 'n', 15);
		check(SYS(172, 15 /* PR_SET_NAME */, 0xfffffff1u, 0, 0, 0, 0) == 0 &&
			SYS(172, 16 /* PR_GET_NAME */, guest(pname), 0, 0, 0, 0) == 0 &&
			memcmp(pname, "nnnnnnnnnnnnnnn\0", 16) == 0,
			"prctl PR_SET_NAME accepts 15-byte non-NUL name ending at 0xffffffff");
		check(SYS(172, 15, 0xfffffff8u, 0, 0, 0, 0) == -EFAULT, "prctl PR_SET_NAME rejects unterminated name crossing 4 GiB");
		SYS(91, top, page, 0, 0, 0, 0);
	} else {
		check(0, "mapped top page below 4 GiB for PR_SET_NAME boundary check");
	}
	SYS(172, 15, guest(orig), 0, 0, 0, 0);
	check(SYS(172, 15, 0, 0, 0, 0, 0) == -EFAULT && SYS(172, 16, 0, 0, 0, 0, 0) == -EFAULT &&
		SYS(172, 16, 0xfffffff8u, 0, 0, 0, 0) == -EFAULT, "prctl PR_SET_NAME and PR_GET_NAME reject NULL and 4 GiB-crossing buffers");
	check(SYS(104, 0, 0xfffffff8u, 0, 0, 0, 0) == -EFAULT && SYS(104, 0, guest(itv), 0xfffffff8u, 0, 0, 0) == -EFAULT &&
		SYS(105, 0, 0, 0, 0, 0, 0) == -EFAULT && SYS(105, 0, 0xfffffff8u, 0, 0, 0, 0) == -EFAULT,
		"setitimer and getitimer reject NULL and 4 GiB-crossing buffers");
	uint64_t* empty = (uint64_t*)gbuf(8);
	*empty = 0;
	check(SYS(177, 0xfffffffcu, guest(winfo), 0, 8, 0, 0) == -EFAULT &&
		SYS(177, guest(empty), 0xffffff90u, 0, 8, 0, 0) == -EFAULT &&
		SYS(177, guest(empty), guest(winfo), 0xfffffffcu, 8, 0, 0) == -EFAULT,
		"rt_sigtimedwait rejects sigset, siginfo and timespec pointers crossing 4 GiB");
	check(SYS(284, 1 /* P_PID */, 1, 0xffffff90u, 4 /* WEXITED */, 0, 0) == -EFAULT &&
		SYS(284, 1, 1, guest(winfo), 4, 0xffffffd0u, 0) == -EFAULT,
		"waitid rejects siginfo and rusage pointers crossing 4 GiB");
}

static void test_dlsym32_sig_tables(void)
{
	size_t n_base = 0, n_gl = 0;
	const struct emu_dlsym32_sig* base = emu_dlsym32_base_sigs(&n_base);
	const struct emu_dlsym32_sig* gl = emu_dlsym32_gl_sigs(&n_gl);
	check(n_base == 189 && n_gl == 1035, "base and OpenGL/GLU dlsym32 signature tables populated");
	int base_ok = 1, gl_ok = 1;
	for (size_t i = 0; i < n_base; i++) {
		base_ok &= emu_dlsym32_sig_valid(base[i].sig);
		if (i > 0) base_ok &= strcmp(base[i - 1].name, base[i].name) < 0;
		const char* hit = emu_dlsym32_lookup_sig(base[i].name);
		base_ok &= hit != NULL && strcmp(hit, base[i].sig) == 0 && emu_dlsym32_gl_lookup_sig(base[i].name) == NULL;
	}
	for (size_t i = 0; i < n_gl; i++) {
		gl_ok &= emu_dlsym32_sig_valid(gl[i].sig);
		if (i > 0) gl_ok &= strcmp(gl[i - 1].name, gl[i].name) < 0;
		const char* hit = emu_dlsym32_lookup_sig(gl[i].name);
		gl_ok &= hit != NULL && strcmp(hit, gl[i].sig) == 0;
	}
	check(base_ok && gl_ok, "all 1224 base and GL/GLU signatures are valid, strictly sorted, disjoint, and bsearch-reachable");
	// ARB_shader_objects and ARB_vertex_shader: called as the GL 2.0 functions they became (a GLhandleARB is 32 bits)
	static const char* const arb_pairs[][2] = {
		{ "glCreateProgramObjectARB", "glCreateProgram" }, { "glCreateShaderObjectARB", "glCreateShader" },
		{ "glAttachObjectARB", "glAttachShader" }, { "glUseProgramObjectARB", "glUseProgram" },
		{ "glGetObjectParameterivARB", "glGetShaderiv" }, { "glGetInfoLogARB", "glGetShaderInfoLog" },
		{ "glGetUniformLocationARB", "glGetUniformLocation" }, { "glUniform4fARB", "glUniform4f" },
		{ "glUniformMatrix4fvARB", "glUniformMatrix4fv" }, { "glBindAttribLocationARB", "glBindAttribLocation" },
	};
	int arb_ok = 1;
	for (size_t i = 0; i < sizeof(arb_pairs) / sizeof(arb_pairs[0]); i++) {
		const char* arb = emu_dlsym32_lookup_sig(arb_pairs[i][0]);
		const char* core = emu_dlsym32_lookup_sig(arb_pairs[i][1]);
		arb_ok &= arb != NULL && core != NULL && strcmp(arb, core) == 0;
	}
	check(arb_ok, "the ARB shader object functions have the signatures of their GL 2.0 counterparts");
	// ARB and EXT functions that became core functions with the same prototype are called as those
	static const char* const alias_pairs[][2] = {
		{ "glMultiTexCoord2fARB", "glMultiTexCoord2f" }, { "glGenQueriesARB", "glGenQueries" },
		{ "glVertexAttribPointerARB", "glVertexAttribPointer" }, { "glVertexAttrib4fARB", "glVertexAttrib4f" },
		{ "glEnableVertexAttribArrayARB", "glEnableVertexAttribArray" }, { "glIsProgramARB", "glIsProgram" },
		{ "glSecondaryColor3fEXT", "glSecondaryColor3f" }, { "glPointParameterfvARB", "glPointParameterfv" },
		{ "glLoadTransposeMatrixdARB", "glLoadTransposeMatrixd" }, { "glDrawArraysInstancedEXT", "glDrawArraysInstanced" },
	};
	int alias_ok = 1;
	for (size_t i = 0; i < sizeof(alias_pairs) / sizeof(alias_pairs[0]); i++) {
		const char* ext = emu_dlsym32_lookup_sig(alias_pairs[i][0]);
		const char* core = emu_dlsym32_lookup_sig(alias_pairs[i][1]);
		alias_ok &= ext != NULL && core != NULL && strcmp(ext, core) == 0;
	}
	check(alias_ok, "ARB and EXT aliases have the signatures of their core functions");
	// ARB_vertex_program and ARB_fragment_program, which have no core counterparts
	static const char* const program_sigs[][2] = {
		{ "glGenProgramsARB", "v:ip" }, { "glDeleteProgramsARB", "v:ip" }, { "glBindProgramARB", "v:uu" },
		{ "glProgramStringARB", "v:uuip" }, { "glProgramEnvParameter4fARB", "v:uuffff" },
		{ "glProgramLocalParameter4dARB", "v:uudddd" }, { "glProgramLocalParameter4fvARB", "v:uup" },
		{ "glGetProgramivARB", "v:uup" }, { "glGetProgramStringARB", "v:uup" },
	};
	int program_ok = 1;
	for (size_t i = 0; i < sizeof(program_sigs) / sizeof(program_sigs[0]); i++) {
		const char* sig = emu_dlsym32_lookup_sig(program_sigs[i][0]);
		program_ok &= sig != NULL && strcmp(sig, program_sigs[i][1]) == 0;
	}
	check(program_ok, "the ARB_vertex_program functions are bridged");
	static const char* const excluded[] = {
		"glGetPointerv", "glGetBufferPointerv", "glGetVertexAttribPointerv", "glShaderSource",
		"glMultiDrawElements", "glMultiDrawElementsBaseVertex", "glTransformFeedbackVaryings",
		"glGetUniformIndices", "gluQuadricCallback", "gluTessCallback", "gluNurbsCallback",
		"gluNewQuadric", "glFenceSync", "strtol", "strtoul", "strtod", "printf", "fopen", "setjmp",
	};
	int excl_ok = 1;
	for (size_t i = 0; i < sizeof(excluded) / sizeof(excluded[0]); i++)
		excl_ok &= emu_dlsym32_lookup_sig(excluded[i]) == NULL && emu_x11_thunk_lookup(excluded[i]) == NULL;
	check(excl_ok, "void**, pointer-array, callback, variadic and LP64-struct APIs are excluded from dlsym32 tables");
}

static int g_dlsym_void_cnt, g_dlsym_void_sum, g_dlsym_sp_ok;
static const char* g_dlsym_dyn_str;
static void h_void0(void) { g_dlsym_void_cnt++; }
static void h_void2(int32_t a, uint32_t b) { g_dlsym_void_sum = a + (int)b; }
static uint64_t h_bool_hi1(void) { return 0xdeadbeef01ULL; }
static uint64_t h_bool_hi0(void) { return 0xdeadbeef00ULL; }
static uint64_t h_bool_arg(uint64_t x0) { return (x0 == 1ULL) ? 0xfeedface01ULL : 0xfeedface00ULL; }
static int32_t h_i_sx(int64_t x0) { return x0 == -123456789LL ? -987654321 : 0; }
static uint32_t h_u_zx(uint64_t x0) { return x0 == 0x0000000080000001ULL ? 0xfedcba98U : 0U; }
static long h_L_echo(long v) { return v; }
static long h_L_over(void) { return (long)INT32_MAX + 1L; }
static long h_L_under(void) { return (long)INT32_MIN - 1L; }
static unsigned long h_U_echo(unsigned long v) { return v; }
static unsigned long h_U_over(void) { return (unsigned long)UINT32_MAX + 1UL; }
static void* h_p_echo(void* p) { return p; }
static void* h_p_4g(void) { return (void*)(uintptr_t)EMU_GUEST32_TOP; }
static void* h_p_hi(void) { static int obj = 7; return &obj; }
static uint64_t h_q_mix(uint64_t x, int32_t d) { return (x ^ 0x1122334455667788ULL) + (uint64_t)(int64_t)d; }
static const char* h_get_str(uint32_t k) { return k == 0 ? NULL : (k == 1 ? "OpenGL 3.3 Core" : g_dlsym_dyn_str); }
static uint64_t h_fake_is_enabled(uint32_t cap) { return cap == 0x0be2U ? 0xabcd0101ULL : 0xabcd0100ULL; }
static uint32_t g_ss_shader;
static int32_t g_ss_count;
static const char* g_ss_strings[2];
static const int32_t* g_ss_lengths;
static void h_fake_shader_source(uint32_t shader, int32_t count, const char* const* strings, const int32_t* lengths)
{
	g_ss_shader = shader;
	g_ss_count = count;
	for (int32_t i = 0; i < count && i < 2; i++)
		g_ss_strings[i] = strings[i];
	g_ss_lengths = lengths;
}
static void* h_fake_get_proc(const char* name)
{
	if (!name || strcmp(name, "glMissingExt") == 0) return NULL;
	if (strcmp(name, "glIsEnabled") == 0) return (void*)h_fake_is_enabled;
	if (strcmp(name, "glShaderSource") == 0) return (void*)h_fake_shader_source;
	return (void*)h_void0;
}
static void* dlsym_proc_lookup(void* handle, const char* name)
{
	(void)handle;
	if (strcmp(name, "glXGetProcAddress") == 0) return (void*)h_fake_get_proc;
	if (strcmp(name, "lrint") == 0) return (void*)h_L_over;
	if (strcmp(name, "printf") == 0) return dlsym(RTLD_DEFAULT, "printf");
	if (strcmp(name, "free") == 0) return dlsym(RTLD_DEFAULT, "free");
	return NULL;
}

static int64_t h_spill22(
	int32_t g0, int32_t g1, int32_t g2, int32_t g3, int32_t g4, int32_t g5, int32_t g6, int32_t g7, int32_t g8,
	double f0, double f1, double f2, double f3, double f4, double f5, double f6, double f7, double f8,
	int32_t g9, uint64_t q10, float f9, double f10)
{
	uintptr_t fp = (uintptr_t)__builtin_frame_address(0);
	g_dlsym_sp_ok = ((fp & 15u) == 0);
	if (g0 != -10 || g1 != 20 || g2 != -30 || g3 != 40 || g4 != -50 || g5 != 60 || g6 != -70 || g7 != 80) return -1;
	if (g8 != -909 || g9 != -12345 || q10 != 0xfeedfacecafebeefULL) return -2;
	if (f0 != 1.5 || f1 != 2.5 || f2 != 3.5 || f3 != 4.5 || f4 != 5.5 || f5 != 6.5 || f6 != 7.5 || f7 != 8.5) return -3;
	if (f8 != 99.25 || f9 != -6.5f || f10 != 1024.125) return -4;
	return 0x0102030405060708LL;
}

static int32_t h_odd_sp9(int32_t a0, int32_t a1, int32_t a2, int32_t a3, int32_t a4, int32_t a5, int32_t a6, int32_t a7, int32_t a8)
{
	uint64_t spv;
	__asm__ volatile("mov %0, sp" : "=r"(spv));
	return ((spv & 15u) == 0) ? (a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8) : -999;
}

static uint32_t bits_f32(float v) { uint32_t u; memcpy(&u, &v, 4); return u; }
static void put_u64(uint32_t* d, uint64_t v) { d[0] = (uint32_t)v; d[1] = (uint32_t)(v >> 32); }
static void put_f64(uint32_t* d, double v) { uint64_t u; memcpy(&u, &v, 8); put_u64(d, u); }
static double get_fpu64(const struct emu_i386_state* st) { double v; memcpy(&v, &st->fpu_ret_bits, 8); return v; }

static void test_dlsym32_marshaller(void)
{
	check(!emu_dlsym32_sig_valid(NULL) && !emu_dlsym32_sig_valid("") && !emu_dlsym32_sig_valid("v") &&
		!emu_dlsym32_sig_valid("v:v") && !emu_dlsym32_sig_valid("P:u") && !emu_dlsym32_sig_valid("v:S") &&
		!emu_dlsym32_sig_valid("v:iiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiii"),
		"emu_dlsym32_sig_valid rejects malformed, >32-arg and invalid argument descriptors");

	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	long base = emu_guest32_mmap(emu_guest32_default(), 0, 3u * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	check(base > 0 && mprotect((void*)(uintptr_t)(base + 2L * (long)page), page, PROT_NONE) == 0,
		"allocated 3-page guest test arena with trailing PROT_NONE guard");
	uint8_t* arena = (uint8_t*)(uintptr_t)base;
	uint32_t* sp = (uint32_t*)(arena + page);
	sp[0] = 0xdeadbeefU;
	struct emu_i386_state st = { .esp = (uint32_t)(uintptr_t)sp };

	check(emu_dlsym32_marshal_call((const void*)h_void0, "v0", "v:", &st, NULL) == 0 &&
		g_dlsym_void_cnt == 1 && st.eax == 0 && st.ret_flags == 0, "v: void zero-arg call");
	sp[1] = (uint32_t)-10; sp[2] = 25U;
	check(emu_dlsym32_marshal_call((const void*)h_void2, "v2", "v:iu", &st, NULL) == 0 && g_dlsym_void_sum == 15, "v:iu args");

	check(emu_dlsym32_marshal_call((const void*)h_bool_hi1, "b1", "b:", &st, NULL) == 0 && st.eax == 1U &&
		emu_dlsym32_marshal_call((const void*)h_bool_hi0, "b0", "b:", &st, NULL) == 0 && st.eax == 0U,
		"b: masks narrow boolean return to low byte");
	sp[1] = 0xdeadbe01U;
	int b_ok = emu_dlsym32_marshal_call((const void*)h_bool_arg, "ba1", "b:b", &st, NULL) == 0 && st.eax == 1U;
	sp[1] = 0xdeadbe00U;
	b_ok &= emu_dlsym32_marshal_call((const void*)h_bool_arg, "ba0", "b:b", &st, NULL) == 0 && st.eax == 0U;
	check(b_ok, "b:b masks dirty upper bits of cdecl boolean stack argument");

	sp[1] = (uint32_t)-123456789;
	int iu_ok = emu_dlsym32_marshal_call((const void*)h_i_sx, "i", "i:i", &st, NULL) == 0 && (int32_t)st.eax == -987654321;
	sp[1] = 0x80000001U;
	iu_ok &= emu_dlsym32_marshal_call((const void*)h_u_zx, "u", "u:u", &st, NULL) == 0 && st.eax == 0xfedcba98U;
	check(iu_ok, "i sign-extends and u zero-extends 32-bit cdecl args into 64-bit GP registers");

	sp[1] = (uint32_t)INT32_MIN;
	int lu_ok = emu_dlsym32_marshal_call((const void*)h_L_echo, "Lmin", "L:L", &st, NULL) == 0 && (int32_t)st.eax == INT32_MIN;
	sp[1] = (uint32_t)INT32_MAX;
	lu_ok &= emu_dlsym32_marshal_call((const void*)h_L_echo, "Lmax", "L:L", &st, NULL) == 0 && (int32_t)st.eax == INT32_MAX;
	sp[1] = UINT32_MAX;
	lu_ok &= emu_dlsym32_marshal_call((const void*)h_U_echo, "Umax", "U:U", &st, NULL) == 0 && st.eax == UINT32_MAX;
	lu_ok &= emu_dlsym32_marshal_call((const void*)h_L_over, "Lo", "L:", &st, NULL) == -EOVERFLOW;
	lu_ok &= emu_dlsym32_marshal_call((const void*)h_L_under, "Lu", "L:", &st, NULL) == -EOVERFLOW;
	lu_ok &= emu_dlsym32_marshal_call((const void*)h_U_over, "Uo", "U:", &st, NULL) == -EOVERFLOW;
	check(lu_ok, "L and U accept INT32/UINT32 bounds and reject out-of-range LP64 returns with -EOVERFLOW");

	char* g_cstr = (char*)arena;
	strcpy(g_cstr, "hello dlsym32");
	sp[1] = 0U;
	int p_ok = emu_dlsym32_marshal_call((const void*)h_p_echo, "p0", "p:p", &st, NULL) == 0 && st.eax == 0U;
	sp[1] = (uint32_t)(uintptr_t)g_cstr; sp[2] = 'd';
	p_ok &= emu_dlsym32_marshal_call((const void*)strchr, "strchr", "p:pi", &st, NULL) == 0 && st.eax == (uint32_t)(uintptr_t)(g_cstr + 6);
	p_ok &= emu_dlsym32_marshal_call((const void*)h_p_4g, "p4g", "p:", &st, NULL) == -EOVERFLOW;
	p_ok &= emu_dlsym32_marshal_call((const void*)h_p_hi, "phi", "p:", &st, NULL) == -EOVERFLOW;
	check(p_ok, "p passes <4 GiB pointers and rejects >=4 GiB host pointer returns");

	put_u64(&sp[1], 0x0123456789abcdefULL); sp[3] = (uint32_t)-5;
	const uint64_t want_q = (0x0123456789abcdefULL ^ 0x1122334455667788ULL) - 5ULL;
	check(emu_dlsym32_marshal_call((const void*)h_q_mix, "q", "q:qi", &st, NULL) == 0 &&
		st.eax == (uint32_t)want_q && st.edx == (uint32_t)(want_q >> 32) && st.ret_flags == EMU_I386_RET_EDX,
		"q marshals 64-bit cdecl word pair and returns edx:eax with EMU_I386_RET_EDX");

	sp[1] = bits_f32(3.0f); sp[2] = bits_f32(4.0f);
	int fd_ok = emu_dlsym32_marshal_call((const void*)hypotf, "hypotf", "f:ff", &st, NULL) == 0 &&
		st.ret_flags == EMU_I386_RET_X87_F64 && get_fpu64(&st) == 5.0;
	sp[1] = bits_f32(-0.0f); sp[2] = bits_f32(-1.0f);
	fd_ok &= emu_dlsym32_marshal_call((const void*)copysignf, "copysignf", "f:ff", &st, NULL) == 0 &&
		st.fpu_ret_bits == 0x8000000000000000ULL;
	put_f64(&sp[1], 5.0); put_f64(&sp[3], 12.0);
	fd_ok &= emu_dlsym32_marshal_call((const void*)hypot, "hypot", "d:dd", &st, NULL) == 0 &&
		st.ret_flags == EMU_I386_RET_X87_F64 && get_fpu64(&st) == 13.0;
	put_f64(&sp[1], 1.25); sp[3] = 4U;
	fd_ok &= emu_dlsym32_marshal_call((const void*)scalbn, "scalbn", "d:di", &st, NULL) == 0 && get_fpu64(&st) == 20.0;
	check(fd_ok, "f and d marshal IEEE-754 floats/doubles and return widened x87 ST(0) bits");

	sp[1] = 0U;
	int s_ok = emu_dlsym32_marshal_call((const void*)h_get_str, "s0", "S:u", &st, NULL) == 0 && st.eax == 0U;
	sp[1] = 1U;
	s_ok &= emu_dlsym32_marshal_call((const void*)h_get_str, "s1", "S:u", &st, NULL) == 0;
	const uint32_t s_short = st.eax;
	s_ok &= s_short != 0U && strcmp((const char*)(uintptr_t)s_short, "OpenGL 3.3 Core") == 0;
	const size_t ext_len = 48u * 1024u;
	char *big1 = malloc(ext_len + 1u), *big2 = malloc(ext_len + 1u);
	for (size_t i = 0; i < ext_len; i++) big1[i] = (char)('A' + (i % 26u));
	big1[ext_len] = '\0';
	memcpy(big2, big1, ext_len + 1u);
	g_dlsym_dyn_str = big1; sp[1] = 2U;
	s_ok &= (uintptr_t)big1 >= EMU_GUEST32_TOP && emu_dlsym32_marshal_call((const void*)h_get_str, "sbig", "S:u", &st, NULL) == 0;
	const uint32_t s_big = st.eax;
	s_ok &= s_big != 0U && (uint64_t)s_big + ext_len + 1u < EMU_GUEST32_TOP && memcmp((const void*)(uintptr_t)s_big, big1, ext_len + 1u) == 0;
	g_dlsym_dyn_str = big2;
	s_ok &= emu_dlsym32_marshal_call((const void*)h_get_str, "sbig", "S:u", &st, NULL) == 0 && st.eax == s_big;
	free(big1); free(big2);
	check(s_ok, "S interns NULL, short and 48 KiB strings below 4 GiB and deduplicates by content");

	size_t w = 1;
	const int32_t g9[9] = { -10, 20, -30, 40, -50, 60, -70, 80, -909 };
	for (int i = 0; i < 9; i++) sp[w++] = (uint32_t)g9[i];
	for (int i = 0; i < 8; i++, w += 2) put_f64(&sp[w], (double)i + 1.5);
	put_f64(&sp[w], 99.25); w += 2;
	sp[w++] = (uint32_t)-12345;
	put_u64(&sp[w], 0xfeedfacecafebeefULL); w += 2;
	sp[w++] = bits_f32(-6.5f);
	put_f64(&sp[w], 1024.125); w += 2;
	check(emu_dlsym32_marshal_call((const void*)h_spill22, "sp22", "q:iiiiiiiiidddddddddiqfd", &st, NULL) == 0 &&
		g_dlsym_sp_ok == 1 && st.eax == 0x05060708U && st.edx == 0x01020304U && st.ret_flags == EMU_I386_RET_EDX,
		"22-arg interleaved GP+FP spilled stack call matches AAPCS64 layout and 16-byte frame alignment");
	for (int i = 0; i < 9; i++) sp[1 + i] = (uint32_t)(i + 1);
	check(emu_dlsym32_marshal_call((const void*)h_odd_sp9, "odd9", "i:iiiiiiiii", &st, NULL) == 0 && st.eax == 45U,
		"odd n_stack=1 spill preserves 16-byte hardware sp alignment");
	struct emu_i386_state bad_st = { .esp = (uint32_t)(uintptr_t)(arena + 2u * page - 4u) };
	check(emu_dlsym32_marshal_call((const void*)h_u_zx, "badsp", "u:u", &bad_st, NULL) == -EFAULT,
		"unreadable guest stack argument returns -EFAULT");

	struct elf_calls host = { .dlopen = fake_dlopen, .dlclose = fake_dlclose, .dlerror = fake_dlerror, .dlsym = dlsym_proc_lookup };
	emu_elfcalls32_table(&host);
	const uint32_t gpa_stub = (uint32_t)elfcall(EC(dlsym), 0, gstr("glXGetProcAddress"), NULL);
	uint32_t gpa_nr = 0;
	memcpy(&gpa_nr, (const uint8_t*)(uintptr_t)gpa_stub + 1, 4);
	char* edge = (char*)(arena + 2u * page - 12u);
	memcpy(edge, "glIsEnabled", 12u);
	sp[1] = (uint32_t)(uintptr_t)edge;
	st = (struct emu_i386_state){ .eax = gpa_nr, .esp = (uint32_t)(uintptr_t)sp };
	int proc_ok = emu_linux_syscall32_dispatch(&st) > 0 && st.eax != 0U;
	uint32_t gl_nr = 0;
	if (proc_ok) memcpy(&gl_nr, (const uint8_t*)(uintptr_t)st.eax + 1, 4);
	sp[1] = 0x0be2U;
	st = (struct emu_i386_state){ .eax = gl_nr, .esp = (uint32_t)(uintptr_t)sp };
	proc_ok &= emu_linux_syscall32_dispatch(&st) == 1 && st.eax == 1U;
	strcpy(g_cstr, "glDebugMessageCallback"); sp[1] = (uint32_t)(uintptr_t)g_cstr;
	st = (struct emu_i386_state){ .eax = gpa_nr, .esp = (uint32_t)(uintptr_t)sp };
	proc_ok &= emu_linux_syscall32_dispatch(&st) == 0 && st.eax == 0U;
	// a GL function with an array of pointers: its thunk widens the array
	strcpy(g_cstr, "glShaderSource"); sp[1] = (uint32_t)(uintptr_t)g_cstr;
	st = (struct emu_i386_state){ .eax = gpa_nr, .esp = (uint32_t)(uintptr_t)sp };
	int ss_ok = emu_linux_syscall32_dispatch(&st) > 0 && st.eax != 0U;
	uint32_t ss_nr = 0;
	if (ss_ok) memcpy(&ss_nr, (const uint8_t*)(uintptr_t)st.eax + 1, 4);
	const uint32_t s0 = gstr("void main() "), s1 = gstr("{}");
	sp[64] = s0; sp[65] = s1;
	sp[1] = 7U; sp[2] = 2U; sp[3] = (uint32_t)(uintptr_t)&sp[64]; sp[4] = 0U;
	st = (struct emu_i386_state){ .eax = ss_nr, .esp = (uint32_t)(uintptr_t)sp };
	ss_ok &= ss_nr != 0 && emu_linux_syscall32_dispatch(&st) >= 0 && g_ss_shader == 7U && g_ss_count == 2 &&
		g_ss_strings[0] == (const char*)(uintptr_t)s0 && g_ss_strings[1] == (const char*)(uintptr_t)s1 &&
		g_ss_lengths == NULL;
	check(ss_ok, "glXGetProcAddress(glShaderSource) gives its thunk, which passes the string array widened");
	strcpy(g_cstr, "glMissingExt"); sp[1] = (uint32_t)(uintptr_t)g_cstr;
	st = (struct emu_i386_state){ .eax = gpa_nr, .esp = (uint32_t)(uintptr_t)sp };
	proc_ok &= emu_linux_syscall32_dispatch(&st) == 0 && st.eax == 0U;
	sp[1] = 0U;
	st = (struct emu_i386_state){ .eax = gpa_nr, .esp = (uint32_t)(uintptr_t)sp };
	proc_ok &= emu_linux_syscall32_dispatch(&st) == 0 && st.eax == 0U;
	sp[1] = (uint32_t)(uintptr_t)(arena + 2u * page);
	st = (struct emu_i386_state){ .eax = gpa_nr, .esp = (uint32_t)(uintptr_t)sp };
	proc_ok &= emu_linux_syscall32_dispatch(&st) == -EFAULT;
	check(proc_ok, "P:p glXGetProcAddress wraps annotated GL symbol into runnable stub, returns 0 for unannotated/NULL, and -EFAULT on guard page");

	const uint32_t lrint_stub = (uint32_t)elfcall(EC(dlsym), 0, gstr("lrint"), NULL);
	uint32_t lrint_nr = 0;
	memcpy(&lrint_nr, (const uint8_t*)(uintptr_t)lrint_stub + 1, 4);
	// the host allocator is reachable by name: a guest that is handed a block the host allocated (a library output
	// buffer) releases it through dlsym of free
	static const struct { const char* name; const char* sig; } alloc_sigs[] = {
		{ "free", "v:p" }, { "malloc", "p:U" }, { "calloc", "p:UU" }, { "realloc", "p:pU" },
	};
	int alloc_ok = 1;
	for (size_t i = 0; i < sizeof(alloc_sigs) / sizeof(alloc_sigs[0]); i++) {
		const char* sig = emu_dlsym32_lookup_sig(alloc_sigs[i].name);
		alloc_ok &= sig != NULL && strcmp(sig, alloc_sigs[i].sig) == 0;
	}
	const uint32_t free_stub = (uint32_t)elfcall(EC(dlsym), 0, gstr("free"), NULL);
	uint32_t free_nr = 0;
	if (free_stub != 0)
		memcpy(&free_nr, (const uint8_t*)(uintptr_t)free_stub + 1, 4);
	sp[1] = 0U; // free(NULL)
	st = (struct emu_i386_state){ .eax = free_nr, .esp = (uint32_t)(uintptr_t)sp };
	alloc_ok &= free_stub != 0 && emu_linux_syscall32_dispatch(&st) == 0;
	check(alloc_ok, "dlsym of free, malloc, calloc and realloc gives callable stubs (a host buffer is released by the guest)");
	for (int which = 0; which < 2; which++) {
		pid_t pid = fork();
		if (pid == 0) {
			freopen("/dev/null", "w", stderr);
			if (which == 0) {
				elfcall(EC(dlsym_fatal), 0, gstr("printf"), NULL);
			} else {
				put_f64(&sp[1], 1.0);
				struct emu_i386_state ost = { .eax = lrint_nr, .esp = (uint32_t)(uintptr_t)sp };
				(void)emu_linux_syscall32_dispatch(&ost);
			}
			_exit(0);
		}
		int wst = 0;
		waitpid(pid, &wst, 0);
		check(WIFSIGNALED(wst) && WTERMSIG(wst) == SIGABRT,
			which == 0 ? "dlsym_fatal aborts on unregistered function symbol" : "emu_dlsym32_dispatch aborts on LP64 return overflow");
	}
	memset(arena, 'X', 2u * page);
	uint32_t* psp = (uint32_t*)gbuf(16);
	psp[0] = 0xdeadbeefU;
	psp[1] = (uint32_t)(uintptr_t)(arena + 2u * page - 600u);
	st = (struct emu_i386_state){ .eax = gpa_nr, .esp = guest(psp) };
	check(emu_linux_syscall32_dispatch(&st) == 0 && st.eax == 0U,
		"P:p copy_guest_cstr NUL-terminates and rejects >=512-byte non-NUL string before guard page");
	for (int which = 0; which < 2; which++) {
		int pfd[2];
		check(pipe(pfd) == 0, "pipe for fatal non-NUL diagnostic check");
		pid_t pid = fork();
		if (pid == 0) {
			close(pfd[0]);
			dup2(pfd[1], 2);
			if (which == 0)
				elfcall(EC(dlopen_fatal), (uint32_t)(uintptr_t)(arena + 2u * page - PATH_MAX), 0, NULL);
			else
				elfcall(EC(dlsym_fatal), 0, (uint32_t)(uintptr_t)(arena + 2u * page - 1024u), NULL);
			_exit(0);
		}
		close(pfd[1]);
		char ebuf[512] = "";
		for (size_t n = 0, r; n < sizeof(ebuf) - 1u && (r = (size_t)read(pfd[0], ebuf + n, sizeof(ebuf) - 1u - n)) > 0;)
			n += r;
		close(pfd[0]);
		int wst = 0;
		waitpid(pid, &wst, 0);
		const char* want = which == 0
			? "Cannot load (invalid) (ELF): library path too long"
			: "Failed to lookup symbol (invalid) (ELF): symbol name too long";
		check(WIFSIGNALED(wst) && WTERMSIG(wst) == SIGABRT && strstr(ebuf, want) != NULL && strchr(ebuf, 'X') == NULL,
			which == 0 ? "dlopen_fatal NUL-terminates path buffer on ENAMETOOLONG without over-read"
				   : "dlsym_fatal NUL-terminates symbol buffer on ENAMETOOLONG without over-read");
	}
	emu_guest32_munmap(emu_guest32_default(), (uint32_t)base, 3u * page);
}

static void test_sysv_sem(void)
{
	check(SYS(393, IPC_PRIVATE, (uint32_t)-1, IPC_CREAT | 0600, 0, 0, 0) == -EINVAL,
		"semget rejects negative nsems with EINVAL");

	long id = SYS(393, IPC_PRIVATE, 3, IPC_CREAT | IPC_EXCL | 0600, 0, 0, 0);
	check(id >= 0, "semget(IPC_PRIVATE, 3) creates semaphore set");
	if (id >= 0) {
		const uint32_t semid = (uint32_t)id;
		check(SYS(394, semid, 0, SETVAL, 7, 0, 0) == 0, "semctl SETVAL sets sem 0 to 7");
		check(SYS(394, semid, 0, GETVAL, 0, 0, 0) == 7, "semctl GETVAL reads 7");
		check(SYS(394, semid, 0, GETPID, 0, 0, 0) == getpid(), "semctl GETPID returns caller pid");
		check(SYS(394, semid, 0, GETNCNT, 0, 0, 0) == 0, "semctl GETNCNT returns 0");
		check(SYS(394, semid, 0, GETZCNT, 0, 0, 0) == 0, "semctl GETZCNT returns 0");
		check(SYS(394, semid, 0, SETVAL, (uint32_t)-1, 0, 0) == -ERANGE,
			"semctl SETVAL rejects negative value with ERANGE");
		check(SYS(394, semid, 0, SETVAL, (uint32_t)(SEMVMX + 1), 0, 0) == -ERANGE,
			"semctl SETVAL rejects value > SEMVMX with ERANGE");

		uint16_t* vals = (uint16_t*)gbuf(3 * sizeof(uint16_t));
		vals[0] = 2; vals[1] = 5; vals[2] = 9;
		check(SYS(394, semid, 0, SETALL, guest(vals), 0, 0) == 0, "semctl SETALL writes array");
		memset(vals, 0, 3 * sizeof(uint16_t));
		check(SYS(394, semid, 0, GETALL, guest(vals), 0, 0) == 0 &&
			vals[0] == 2 && vals[1] == 5 && vals[2] == 9, "semctl GETALL reads array back");
		check(SYS(394, semid, 0, GETALL, 0, 0, 0) == -EFAULT,
			"semctl GETALL rejects NULL buffer with EFAULT");
		check(SYS(394, semid, 0, GETALL, 0xfffffffeU, 0, 0) == -EFAULT,
			"semctl GETALL rejects buffer crossing 4 GiB with EFAULT");

		struct i386_semid64_ds {
			struct {
				int32_t key;
				uint32_t uid, gid, cuid, cgid;
				uint16_t mode, pad1, seq, pad2;
				uint32_t unused1, unused2;
			} perm;
			uint32_t otime, otime_high, ctime, ctime_high, nsems, unused3, unused4;
		}* gds = (void*)gbuf(64);
		check(SYS(394, semid, 0, IPC_STAT, guest(gds), 0, 0) == 0 && gds->nsems == 3 &&
			(gds->perm.mode & 0777) == 0600, "semctl IPC_STAT returns 3 sems and mode 0600");
		gds->perm.mode = 0640;
		check(SYS(394, semid, 0, IPC_SET, guest(gds), 0, 0) == 0, "semctl IPC_SET updates mode");
		memset(gds, 0, 64);
		check(SYS(394, semid, 0, IPC_STAT, guest(gds), 0, 0) == 0 &&
			(gds->perm.mode & 0777) == 0640, "semctl IPC_STAT observes updated mode 0640");

		check(SYS(394, semid, 0, IPC_STAT, 0xfffffff0U, 0, 0) == -EFAULT,
			"semctl IPC_STAT rejects buffer crossing 4 GiB with EFAULT");
		check(SYS(394, semid, 0, IPC_SET, 0xfffffff0U, 0, 0) == -EFAULT,
			"semctl IPC_SET rejects buffer crossing 4 GiB with EFAULT");
		struct seminfo* info = (void*)gbuf(sizeof(struct seminfo));
		long maxid = SYS(394, 0, 0, IPC_INFO, guest(info), 0, 0);
		check(maxid >= 0 && info->semmsl > 0, "semctl IPC_INFO returns valid seminfo");
		check(SYS(394, 0, 0, IPC_INFO, 0xfffffff0U, 0, 0) == -EFAULT,
			"semctl IPC_INFO rejects buffer crossing 4 GiB with EFAULT");
		memset(info, 0, sizeof(*info));
		check(SYS(394, 0, 0, SEM_INFO, guest(info), 0, 0) >= 0 && info->semopm > 0,
			"semctl SEM_INFO returns valid seminfo");
		memset(gds, 0, 64);
		long stat_any = SYS(394, 0, 0, SEM_STAT_ANY, guest(gds), 0, 0);
		check(stat_any >= 0 || stat_any == -EINVAL || stat_any == -EACCES,
			"semctl SEM_STAT_ANY converts result or returns kernel errno");

		struct sembuf* sops = (void*)gbuf(sizeof(struct sembuf));
		sops[0] = (struct sembuf){ .sem_num = 1, .sem_op = -2, .sem_flg = 0 };
		struct timespec* ts64 = (void*)gbuf(sizeof(struct timespec));
		ts64->tv_sec = 0; ts64->tv_nsec = 10000000L;
		check(SYS(420, semid, guest(sops), 1, guest(ts64), 0, 0) == 0 &&
			SYS(394, semid, 1, GETVAL, 0, 0, 0) == 3, "semtimedop_time64 decrements sem 1 from 5 to 3");
		sops[0] = (struct sembuf){ .sem_num = 1, .sem_op = -10, .sem_flg = 0 };
		check(SYS(420, semid, guest(sops), 1, guest(ts64), 0, 0) == -EAGAIN,
			"semtimedop_time64 times out with EAGAIN");
		check(SYS(420, semid, guest(sops), 0, 0, 0, 0) == -EINVAL,
			"semtimedop_time64 rejects nsops=0 with EINVAL");
		check(SYS(420, (uint32_t)-1, 0xfffffffeU, 1, 0xfffffff8U, 0, 0) == -EINVAL,
			"semtimedop_time64 checks semid < 0 before reading sops or timeout");
		check(SYS(420, semid, 0x10000000U, 0x2aaaaaabU, 0, 0, 0) == -E2BIG,
			"semtimedop_time64 returns E2BIG on nsops overflow above semopm");
		check(SYS(420, semid, 0xfffffffeU, 1, 0, 0, 0) == -EFAULT,
			"semtimedop_time64 rejects sops crossing 4 GiB with EFAULT");
		check(SYS(420, semid, guest(sops), 1, 0xfffffff8U, 0, 0) == -EFAULT,
			"semtimedop_time64 rejects time64 timeout crossing 4 GiB with EFAULT");
		ts64->tv_sec = -1; ts64->tv_nsec = 0;
		check(SYS(420, semid, guest(sops), 1, guest(ts64), 0, 0) == -EINVAL,
			"semtimedop_time64 rejects negative tv_sec with EINVAL");

		uint32_t* argp = (uint32_t*)gbuf(sizeof(uint32_t));
		*argp = guest(gds);
		memset(gds, 0, 64);
		check(SYS(117, SEMCTL, semid, 0, IPC_STAT | IPC_64, guest(argp), 0) == 0 && gds->nsems == 3,
			"ipc(SEMCTL, IPC_STAT|IPC_64) succeeds");
		check(SYS(117, SEMCTL, semid, 0, IPC_STAT, guest(argp), 0) == -ENOSYS,
			"ipc(SEMCTL, IPC_STAT) without IPC_64 returns ENOSYS");
		check(SYS(117, SEMCTL, semid, 0, IPC_SET, guest(argp), 0) == -ENOSYS,
			"ipc(SEMCTL, IPC_SET) without IPC_64 returns ENOSYS");
		gds->perm.mode = 0640;
		check(SYS(117, SEMCTL, semid, 0, IPC_SET | IPC_64, guest(argp), 0) == 0,
			"ipc(SEMCTL, IPC_SET|IPC_64) succeeds");
		check(SYS(117, SEMCTL, semid, 0, GETVAL, 0, 0) == -EINVAL,
			"ipc(SEMCTL) with NULL arg ptr returns EINVAL");
		check(SYS(117, SEMCTL, semid, 0, GETVAL, 0xfffffffeU, 0) == -EFAULT,
			"ipc(SEMCTL) rejects arg ptr crossing 4 GiB with EFAULT");
		sops[0] = (struct sembuf){ .sem_num = 0, .sem_op = 4, .sem_flg = 0 };
		check(SYS(117, SEMOP, semid, 1, 0, guest(sops), 0) == 0 &&
			SYS(394, semid, 0, GETVAL, 0, 0, 0) == 6, "ipc(SEMOP) increments sem 0 from 2 to 6");
		struct { int32_t sec, nsec; }* ts32 = (void*)gbuf(8);
		ts32->sec = 0; ts32->nsec = 10000000;
		sops[0] = (struct sembuf){ .sem_num = 0, .sem_op = -20, .sem_flg = 0 };
		check(SYS(117, SEMTIMEDOP, semid, 1, 0, guest(sops), guest(ts32)) == -EAGAIN,
			"ipc(SEMTIMEDOP) times out with EAGAIN");
		check(SYS(117, SEMTIMEDOP, semid, 1, 0, guest(sops), 0xfffffffcU) == -EFAULT,
			"ipc(SEMTIMEDOP) rejects time32 timeout crossing 4 GiB with EFAULT");
		check(SYS(117, SHMGET, IPC_PRIVATE, 4096, IPC_CREAT | 0600, 0, 0) == -ENOSYS,
			"ipc(SHMGET) returns ENOSYS");

		check(SYS(394, semid, 0, IPC_RMID, 0, 0, 0) == 0, "semctl IPC_RMID cleans up set");
	}

	// Write-only (0200) set: IPC_STAT returns EACCES unless CAP_IPC_OWNER is held, exercising SETALL fallback.
	long wo = SYS(393, IPC_PRIVATE, 1, IPC_CREAT | IPC_EXCL | 0200, 0, 0, 0);
	check(wo >= 0, "semget(IPC_PRIVATE, 1, 0200) creates write-only set");
	if (wo >= 0) {
		const uint32_t woid = (uint32_t)wo;
		uint16_t* wval = (uint16_t*)gbuf(sizeof(uint16_t));
		*wval = 1;
		check(SYS(394, woid, 0, SETALL, guest(wval), 0, 0) == 0,
			"semctl SETALL succeeds on write-only set");
		check(SYS(394, woid, 0, SETALL, 0, 0, 0) == -EFAULT,
			"semctl SETALL rejects NULL buffer on write-only set with EFAULT");
		check(SYS(394, woid, 0, SETALL, 0xfffff000U, 0, 0) == -EFAULT,
			"semctl SETALL rejects buffer near 4 GiB on write-only set with EFAULT");
		check(SYS(394, woid, 0, IPC_RMID, 0, 0, 0) == 0, "write-only set cleaned up");
	}

	long id2 = SYS(117, SEMGET, IPC_PRIVATE, 1, IPC_CREAT | IPC_EXCL | 0600, 0, 0);
	check(id2 >= 0, "ipc(SEMGET) creates semaphore set");
	if (id2 >= 0)
		check(SYS(394, (uint32_t)id2, 0, IPC_RMID, 0, 0, 0) == 0, "ipc(SEMGET) set cleaned up");
}

static void test_sysv_shm(void)
{
	struct i386_shmid64_ds {
		struct {
			int32_t key;
			uint32_t uid, gid, cuid, cgid;
			uint16_t mode, pad1, seq, pad2;
			uint32_t unused1, unused2;
		} perm;
		uint32_t segsz, atime, atime_high, dtime, dtime_high, ctime, ctime_high;
		int32_t cpid, lpid;
		uint32_t nattch, unused4, unused5;
	}* ds = (void*)gbuf(84);
	const uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE);

	long id = SYS(395, IPC_PRIVATE, page + 1, IPC_CREAT | IPC_EXCL | 0600, 0, 0, 0);
	check(id >= 0, "shmget creates a segment");
	if (id < 0)
		return;
	const uint32_t shmid = (uint32_t)id;
	check(SYS(395, 0x44530001, page, 0, 0, 0, 0) == -ENOENT, "shmget of an unknown key is ENOENT");

	long a = SYS(397, shmid, 0, 0, 0, 0, 0);
	check(a > 0 && a < (long)EMU_GUEST32_TOP - 2 * (long)page && a % page == 0, "shmat places the segment below 4 GiB");
	long b = SYS(397, shmid, 0, SHM_RDONLY, 0, 0, 0);
	check(b > 0 && b < (long)EMU_GUEST32_TOP && (b >= a + 2 * (long)page || a >= b + 2 * (long)page), "a second attach is elsewhere");
	if (a > 0 && b > 0) {
		*(uint32_t*)a = 0x12345678;
		check(*(uint32_t*)b == 0x12345678, "both show the same memory");
		check(SYS(397, shmid, (uint32_t)a, 0, 0, 0, 0) == -EINVAL, "an address in use is EINVAL");
		check(SYS(397, shmid, (uint32_t)a + 4, 0, 0, 0, 0) == -EINVAL, "an address inside a page is EINVAL");

		check(SYS(396, shmid, IPC_STAT, guest(ds), 0, 0, 0) == 0 && ds->segsz == page + 1 && ds->nattch == 2 &&
			ds->cpid == getpid() && ds->lpid == getpid() && (ds->perm.mode & 0777) == 0600 && ds->perm.uid == geteuid() &&
			ds->atime != 0 && ds->ctime != 0, "shmctl IPC_STAT converts the structure");
		ds->perm.mode = 0640;
		check(SYS(396, shmid, IPC_SET, guest(ds), 0, 0, 0) == 0 && SYS(396, shmid, IPC_STAT, guest(ds), 0, 0, 0) == 0 &&
			(ds->perm.mode & 0777) == 0640, "shmctl IPC_SET changes the mode");
		check(SYS(396, shmid, IPC_STAT, 0xfffffff0U, 0, 0, 0) == -EFAULT && SYS(396, shmid, IPC_SET, 0, 0, 0, 0) == -EFAULT,
			"shmctl rejects a bad buffer with EFAULT");

		check(SYS(398, (uint32_t)b, 0, 0, 0, 0, 0) == 0, "shmdt detaches");
		check(SYS(398, (uint32_t)b, 0, 0, 0, 0, 0) == -EINVAL, "a second time it is EINVAL");
		long c = SYS(397, shmid, (uint32_t)b + 5, SHM_RND, 0, 0, 0);
		check(c == b, "the place is free again, and SHM_RND rounds the address down");
		check(SYS(398, (uint32_t)c, 0, 0, 0, 0, 0) == 0, "the segment at a fixed address detaches");
		long m = SYS(192, (uint32_t)b, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE,
			(uint32_t)-1, 0);
		check(m == b && *(uint32_t*)m == 0, "mmap can use the place of a detached segment");
		SYS(91, (uint32_t)m, 2 * page, 0, 0, 0, 0);

		// Memory mapped over the end of a segment is not the segment's any more.
		uint32_t end = (uint32_t)a + page;
		check(SYS(192, end, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, (uint32_t)-1, 0) == end,
			"mmap replaces the second page of a segment");
		*(uint32_t*)(uintptr_t)end = 7;
		check(SYS(398, (uint32_t)a, 0, 0, 0, 0, 0) == 0 && *(volatile uint32_t*)(uintptr_t)end == 7, "shmdt leaves that page");
		SYS(91, end, page, 0, 0, 0, 0);
	}
	check(SYS(396, shmid, IPC_RMID, 0, 0, 0, 0) == 0, "shmctl IPC_RMID removes the segment");
	check(SYS(397, shmid, 0, 0, 0, 0, 0) == -EINVAL, "shmat of a removed segment is EINVAL");
}

static void test_net_ioctls(void)
{
	int s = socket(AF_INET, SOCK_DGRAM, 0);
	check(s >= 0, "net ioctl test socket created");
	if (s < 0)
		return;

	int p[2] = { -1, -1 };
	check(pipe(p) == 0, "net ioctl test pipe created");

	// Size query with ifc_buf == NULL matches host entry count scaled to 32 bytes.
	struct ifconf hifc = { .ifc_len = 0, .ifc_buf = NULL };
	int hr = ioctl(s, SIOCGIFCONF, &hifc);
	check(hr == 0 && hifc.ifc_len >= 0, "host SIOCGIFCONF size query succeeds");
	size_t hcount = (hr == 0 && hifc.ifc_len >= 0) ? (size_t)hifc.ifc_len / sizeof(struct ifreq) : 0;

	uint8_t* gifc = gbuf(8);
	memset(gifc, 0, 8);
	check(SYS(54, s, 0x8912 /* SIOCGIFCONF */, guest(gifc), 0, 0, 0) == 0
		&& (int32_t)field(gifc, 0, 4) == (int32_t)(hcount * 32)
		&& field(gifc, 4, 4) == 0,
		"SIOCGIFCONF size query returns host count * 32");

	// Buffer query packs 32-byte entries matching host and leaves trailing sentinel intact.
	size_t buf_entries = hcount > 0 ? hcount : 1;
	uint8_t* gentries = gbuf(buf_entries * 32 + 16);
	memset(gentries, 0xaa, buf_entries * 32 + 16);
	uint32_t len32 = (uint32_t)(buf_entries * 32);
	uint32_t ptr32 = guest(gentries);
	memcpy(gifc, &len32, 4);
	memcpy(gifc + 4, &ptr32, 4);
	check(SYS(54, s, 0x8912, guest(gifc), 0, 0, 0) == 0
		&& (int32_t)field(gifc, 0, 4) == (int32_t)(hcount * 32),
		"SIOCGIFCONF buffer query returns packed byte length");
	int sentinel_ok = 1;
	for (size_t i = hcount * 32; i < buf_entries * 32 + 16; i++)
		if (gentries[i] != 0xaa)
			sentinel_ok = 0;
	check(sentinel_ok, "SIOCGIFCONF does not overwrite past written 32-byte entries");

	char ifname[IFNAMSIZ];
	memset(ifname, 0, sizeof(ifname));
	if (hcount > 0) {
		struct ifreq* hbuf = calloc(hcount, sizeof(struct ifreq));
		hifc.ifc_len = (int)(hcount * sizeof(struct ifreq));
		hifc.ifc_buf = (char*)hbuf;
		check(ioctl(s, SIOCGIFCONF, &hifc) == 0, "host SIOCGIFCONF buffer query");
		int match = 1;
		for (size_t i = 0; i < hcount; i++) {
			if (memcmp(gentries + i * 32, &hbuf[i], 32) != 0)
				match = 0;
		}
		check(match, "SIOCGIFCONF entries match first 32 bytes of host ifreq");
		memcpy(ifname, hbuf[0].ifr_name, IFNAMSIZ);
		free(hbuf);
	}

	// Exact 1-entry buffer, partial buffer (< 32 B), negative length, bad fd, non-socket fd, EFAULT, huge length.
	uint8_t* one = gbuf(48);
	memset(one, 0xbb, 48);
	len32 = 32;
	ptr32 = guest(one);
	memcpy(gifc, &len32, 4);
	memcpy(gifc + 4, &ptr32, 4);
	int32_t expected_one = hcount > 0 ? 32 : 0;
	check(SYS(54, s, 0x8912, guest(gifc), 0, 0, 0) == 0
		&& (int32_t)field(gifc, 0, 4) == expected_one
		&& one[32] == 0xbb && one[39] == 0xbb,
		"SIOCGIFCONF exact 32-byte buffer preserves trailing guard bytes");

	memset(one, 0xcc, 48);
	len32 = 16;
	memcpy(gifc, &len32, 4);
	check(SYS(54, s, 0x8912, guest(gifc), 0, 0, 0) == 0
		&& (int32_t)field(gifc, 0, 4) == 0 && one[0] == 0xcc,
		"SIOCGIFCONF partial buffer (<32 B) returns 0 bytes");

	int32_t neg = -1;
	memcpy(gifc, &neg, 4);
	check(SYS(54, s, 0x8912, guest(gifc), 0, 0, 0) == 0
		&& (int32_t)field(gifc, 0, 4) == 0,
		"SIOCGIFCONF negative length with non-NULL buf matches host (0)");

	len32 = 0;
	ptr32 = 0;
	memcpy(gifc, &len32, 4);
	memcpy(gifc + 4, &ptr32, 4);
	check(SYS(54, -1, 0x8912, guest(gifc), 0, 0, 0) == -EBADF, "SIOCGIFCONF bad fd returns EBADF");
	if (p[0] >= 0) {
		check(SYS(54, p[0], 0x8912, guest(gifc), 0, 0, 0) == -ENOTTY, "SIOCGIFCONF pipe returns ENOTTY");
		len32 = 0;
		ptr32 = guest(one);
		memcpy(gifc, &len32, 4);
		memcpy(gifc + 4, &ptr32, 4);
		check(SYS(54, p[0], 0x8912, guest(gifc), 0, 0, 0) == -ENOTTY, "SIOCGIFCONF 0-len pipe returns ENOTTY");
	}

	len32 = 16;
	ptr32 = 0xfffffffcu;
	memcpy(gifc, &len32, 4);
	memcpy(gifc + 4, &ptr32, 4);
	check(SYS(54, s, 0x8912, guest(gifc), 0, 0, 0) == -EFAULT, "SIOCGIFCONF buf crossing 4 GiB returns EFAULT");
	check(SYS(54, s, 0x8912, 0xfffffffcu, 0, 0, 0) == -EFAULT, "SIOCGIFCONF struct crossing 4 GiB returns EFAULT");

	// Large ifc_len (> 256 entries) with non-NULL buf exercises the size-probe path.
	size_t probe_entries = hcount > 300 ? hcount : 300;
	uint8_t* probe_buf = gbuf(probe_entries * 32 + 16);
	memset(probe_buf, 0xee, probe_entries * 32 + 16);
	len32 = (uint32_t)(probe_entries * 32);
	ptr32 = guest(probe_buf);
	memcpy(gifc, &len32, 4);
	memcpy(gifc + 4, &ptr32, 4);
	check(SYS(54, s, 0x8912, guest(gifc), 0, 0, 0) == 0
		&& (int32_t)field(gifc, 0, 4) == (int32_t)(hcount * 32),
		"SIOCGIFCONF large len (>256 entries) with non-NULL buf probes and succeeds");
	int probe_sentinel_ok = 1;
	for (size_t i = hcount * 32; i < probe_entries * 32 + 16; i++)
		if (probe_buf[i] != 0xee)
			probe_sentinel_ok = 0;
	check(probe_sentinel_ok, "SIOCGIFCONF large len preserves trailing guard bytes");
	if (hcount > 0) {
		check(memcmp(probe_buf, gentries, hcount * 32) == 0,
			"SIOCGIFCONF large len entries match normal query");
	} else {
		printf("NOTE: host reported 0 IPv4 interfaces; skipping entry and SIOCGIF* comparisons\n");
	}

	// Single-interface SIOCGIF* ioctls with guard bytes at offsets 32..47.
	uint8_t* ifr = gbuf(48);
	const uint32_t ifreq_cmds[] = {
		0x8913, 0x8915, 0x8917, 0x8919, 0x891b, 0x8921, 0x8927, 0x8933,
	};
	if (ifname[0] != '\0') {
		int all_match = 1, all_guard = 1;
		for (size_t i = 0; i < sizeof(ifreq_cmds) / sizeof(ifreq_cmds[0]); i++) {
			struct ifreq hreq;
			memset(&hreq, 0, sizeof(hreq));
			memcpy(hreq.ifr_name, ifname, IFNAMSIZ);
			int ok = ioctl(s, ifreq_cmds[i], &hreq);
			int herr = errno;
			memset(ifr, 0xdd, 48);
			memset(ifr, 0, 32);
			memcpy(ifr, ifname, IFNAMSIZ);
			long gr = SYS(54, s, ifreq_cmds[i], guest(ifr), 0, 0, 0);
			if (ok == 0) {
				if (gr != 0 || memcmp(ifr, &hreq, 32) != 0)
					all_match = 0;
			} else if (gr != -herr) {
				all_match = 0;
			}
			for (size_t j = 32; j < 48; j++)
				if (ifr[j] != 0xdd)
					all_guard = 0;
		}
		check(all_match, "SIOCGIF* ioctls match host first 32 bytes");
		check(all_guard, "SIOCGIF* ioctls never write past byte 32");
	}

	memset(ifr, 0, 32);
	strcpy((char*)ifr, "nonexist99");
	check(SYS(54, s, 0x8913 /* SIOCGIFFLAGS */, guest(ifr), 0, 0, 0) == -ENODEV,
		"SIOCGIFFLAGS unknown interface returns ENODEV");
	check(SYS(54, s, 0x8913, 0xfffffff0u, 0, 0, 0) == -EFAULT,
		"SIOCGIFFLAGS crossing 4 GiB returns EFAULT");

	// FIOSETOWN / FIOGETOWN round-trip on socket plus EFAULT boundary check.
	uint8_t* owner = gbuf(4);
	int32_t self = (int32_t)getpid();
	memcpy(owner, &self, 4);
	check(SYS(54, s, 0x8901 /* FIOSETOWN */, guest(owner), 0, 0, 0) == 0, "ioctl FIOSETOWN");
	memset(owner, 0, 4);
	check(SYS(54, s, 0x8903 /* FIOGETOWN */, guest(owner), 0, 0, 0) == 0
		&& (int32_t)field(owner, 0, 4) == self,
		"ioctl FIOGETOWN round-trips pid");
	check(SYS(54, s, 0x8901, 0xfffffffdu, 0, 0, 0) == -EFAULT, "FIOSETOWN crossing 4 GiB returns EFAULT");
	check(SYS(54, s, 0x8903, 0xfffffffdu, 0, 0, 0) == -EFAULT, "FIOGETOWN crossing 4 GiB returns EFAULT");

	if (p[0] >= 0) {
		close(p[0]);
		close(p[1]);
	}
	close(s);
}

int main(void)
{
	struct emu_guest_space32* space = emu_guest32_default();
	long mem = emu_guest32_mmap(space, 0, 262144, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (mem < 0 || mem >= (1L << 32)) {
		printf("FAIL: no guest memory (%ld)\n", mem);
		return 1;
	}
	g_mem = (uint8_t*)(uintptr_t)mem;
	setvbuf(stdout, NULL, _IOLBF, 0); // a forked child must not carry unwritten output

	test_table();
	test_diagnostic();
	test_ids();
	test_caps();
	test_exit();
	test_core();
	test_io();
	test_paths();
	test_time();
	test_fds();
	test_mem();
	test_protect_hook();
	test_misc();
	test_fcntl();
	test_socket();
	test_bounds();
	test_diagnostic_bound();
	test_tls();
	test_get_thread_area();
	test_elfcalls32();
	test_sig();
	test_sigmask();
	test_process();
	test_futex_and_dir();
	test_mux();
	test_kqueue_fds();
	test_faccessat2();
	test_fs_at_and_xattr();
	test_sys_and_vm();
	test_proc_timers_and_waitid();
	test_dlsym32_sig_tables();
	test_dlsym32_marshaller();
	test_sysv_sem();
	test_sysv_shm();
	test_net_ioctls();
	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
