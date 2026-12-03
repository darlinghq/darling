#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "fex_syscall32.h"
#include "fex_abi32.h"
#include "fex_syscall_shared.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

// Guest addresses are host addresses zero-extended: the guest's memory lies below 4 GiB of this process
// (fex_guest_alloc32.c), so a guest pointer is passed to the host kernel as it is.
#define GPTR(a) ((void*)(uintptr_t)(a))
#define HPTR(p) ((long)(uintptr_t)(p))

typedef long (*sys32_fn)(struct fex_i386_state* state, const uint32_t a[6]);

struct sys32_entry {
	const char* name;
	sys32_fn fn;      // a call that converts structures or needs more than one host call
	int16_t host_nr;  // else the aarch64 syscall that takes the same arguments (0 or -1: none; an unset entry is 0)
};

static long copy_in(void* dst, uint32_t guest, size_t len)
{
	return fex_copy_from_guest(dst, GPTR(guest), len);
}

static long copy_out(uint32_t guest, const void* src, size_t len)
{
	return fex_copy_to_guest(GPTR(guest), src, len);
}

static long sys_open(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return fex_guest_host_syscall(SYS_openat, AT_FDCWD, a[0], fex_open_flags_x86_to_host(a[1]), a[2], 0, 0);
}

static long sys_openat(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return fex_guest_host_syscall(SYS_openat, (int32_t)a[0], a[1], fex_open_flags_x86_to_host(a[2]), a[3], 0, 0);
}

// lseek returns an off_t, a 32-bit long here: a position beyond 2 GiB is EOVERFLOW (_llseek is the call for those).
static long sys_lseek(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	long r = fex_host_syscall(SYS_lseek, (int32_t)a[0], (int32_t)a[1], (int32_t)a[2], 0, 0, 0);
	return r > INT32_MAX ? -EOVERFLOW : r;
}

static long sys_llseek(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	int64_t offset = (int64_t)(((uint64_t)a[1] << 32) | a[2]);
	long r = fex_host_syscall(SYS_lseek, (int32_t)a[0], offset, (int32_t)a[4], 0, 0, 0);
	if (r < 0)
		return r;
	int64_t position = r;
	return copy_out(a[3], &position, sizeof(position));
}

static long stat_to_guest(long rc, const struct arm64_kernel_stat* host, uint32_t buf)
{
	if (rc != 0)
		return rc;
	struct i386_stat64 guest;
	fex_stat_host_to_i386(host, &guest);
	return copy_out(buf, &guest, sizeof(guest));
}

static long sys_stat64(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct arm64_kernel_stat host;
	return stat_to_guest(fex_host_syscall(SYS_newfstatat, AT_FDCWD, a[0], HPTR(&host), 0, 0, 0), &host, a[1]);
}

static long sys_lstat64(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct arm64_kernel_stat host;
	return stat_to_guest(fex_host_syscall(SYS_newfstatat, AT_FDCWD, a[0], HPTR(&host), AT_SYMLINK_NOFOLLOW, 0, 0),
		&host, a[1]);
}

static long sys_fstat64(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct arm64_kernel_stat host;
	return stat_to_guest(fex_host_syscall(SYS_fstat, (int32_t)a[0], HPTR(&host), 0, 0, 0, 0), &host, a[1]);
}

static long sys_fstatat64(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct arm64_kernel_stat host;
	return stat_to_guest(fex_host_syscall(SYS_newfstatat, (int32_t)a[0], a[1], HPTR(&host), (int32_t)a[3], 0, 0),
		&host, a[2]);
}

// The i386 calls that name a path relative to the working directory are the *at calls of the host.
static long sys_readlink(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return fex_host_syscall(SYS_readlinkat, AT_FDCWD, a[0], a[1], a[2], 0, 0);
}

static long sys_access(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return fex_host_syscall(SYS_faccessat, AT_FDCWD, a[0], (int32_t)a[1], 0, 0, 0);
}

static long sys_unlink(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return fex_host_syscall(SYS_unlinkat, AT_FDCWD, a[0], 0, 0, 0, 0);
}

static long sys_rmdir(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return fex_host_syscall(SYS_unlinkat, AT_FDCWD, a[0], AT_REMOVEDIR, 0, 0, 0);
}

static long sys_mkdir(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return fex_host_syscall(SYS_mkdirat, AT_FDCWD, a[0], a[1], 0, 0, 0);
}

static long sys_rename(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return fex_host_syscall(SYS_renameat2, AT_FDCWD, a[0], AT_FDCWD, a[1], 0, 0);
}

static long sys_gettimeofday(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct timeval host;
	long r = fex_host_syscall(SYS_gettimeofday, HPTR(&host), 0, 0, 0, 0, 0);
	if (r != 0)
		return r;
	if (a[0]) {
		struct i386_timeval guest;
		r = fex_timeval_host_to_i386(&host, &guest);
		if (r == 0)
			r = copy_out(a[0], &guest, sizeof(guest));
	}
	// The kernel's timezone is zero: the structure is two ints.
	if (r == 0 && a[1]) {
		static const uint32_t zone[2];
		r = copy_out(a[1], zone, sizeof(zone));
	}
	return r;
}

static long sys_time(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	struct timespec host;
	long r = fex_host_syscall(SYS_clock_gettime, CLOCK_REALTIME, HPTR(&host), 0, 0, 0, 0);
	if (r != 0)
		return r;
	if (host.tv_sec > INT32_MAX)
		return -EOVERFLOW;
	int32_t seconds = (int32_t)host.tv_sec;
	return a[0] && copy_out(a[0], &seconds, sizeof(seconds)) != 0 ? -EFAULT : seconds;
}

static long clock_call(long host_nr, const uint32_t a[6])
{
	struct timespec host;
	long r = fex_host_syscall(host_nr, (int32_t)a[0], HPTR(&host), 0, 0, 0, 0);
	if (r != 0 || !a[1])
		return r;
	struct i386_timespec guest;
	r = fex_timespec_host_to_i386(&host, &guest);
	return r != 0 ? r : copy_out(a[1], &guest, sizeof(guest));
}

static long sys_clock_gettime(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return clock_call(SYS_clock_gettime, a);
}

static long sys_clock_getres(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return clock_call(SYS_clock_getres, a);
}

// The guest's request is a 32-bit timespec; what is left of it after an interruption goes back the same way.
static long sleep_call(long host_nr, uint32_t clock, uint32_t flags, uint32_t req, uint32_t rem)
{
	struct i386_timespec guest;
	struct timespec request, left;
	long r = copy_in(&guest, req, sizeof(guest));
	if (r != 0)
		return r;
	fex_timespec_i386_to_host(&guest, &request);
	r = host_nr == SYS_nanosleep
		? fex_guest_host_syscall(SYS_nanosleep, HPTR(&request), rem ? HPTR(&left) : 0, 0, 0, 0, 0)
		: fex_guest_host_syscall(host_nr, (int32_t)clock, (int32_t)flags, HPTR(&request), rem ? HPTR(&left) : 0, 0, 0);
	if (r == -EINTR && rem && fex_timespec_host_to_i386(&left, &guest) == 0)
		copy_out(rem, &guest, sizeof(guest));
	return r;
}

static long sys_nanosleep(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return sleep_call(SYS_nanosleep, 0, 0, a[0], a[1]);
}

static long sys_clock_nanosleep(struct fex_i386_state* st, const uint32_t a[6])
{
	(void)st;
	return sleep_call(SYS_clock_nanosleep, a[0], a[1], a[2], a[3]);
}

#define CUSTOM(nr, name, fn) [nr] = { name, fn, -1 }
#define DIRECT(nr, name, host) [nr] = { name, NULL, host }
// Known to the table so that the diagnostic can name it, not translated yet.
#define UNSUPPORTED(nr, name) [nr] = { name, NULL, -1 }

// Indexed by the Linux i386 syscall number (asm/unistd_32.h).
static const struct sys32_entry g_table[FEX_SYSCALL32_MAX] = {
	DIRECT(1, "exit", SYS_exit),
	DIRECT(3, "read", SYS_read),
	DIRECT(4, "write", SYS_write),
	CUSTOM(5, "open", sys_open),
	DIRECT(6, "close", SYS_close),
	CUSTOM(10, "unlink", sys_unlink),
	DIRECT(12, "chdir", SYS_chdir),
	CUSTOM(13, "time", sys_time),
	CUSTOM(19, "lseek", sys_lseek),
	DIRECT(20, "getpid", SYS_getpid),
	CUSTOM(33, "access", sys_access),
	CUSTOM(38, "rename", sys_rename),
	CUSTOM(39, "mkdir", sys_mkdir),
	CUSTOM(40, "rmdir", sys_rmdir),
	DIRECT(64, "getppid", SYS_getppid),
	CUSTOM(78, "gettimeofday", sys_gettimeofday),
	CUSTOM(85, "readlink", sys_readlink),
	CUSTOM(140, "_llseek", sys_llseek),
	DIRECT(158, "sched_yield", SYS_sched_yield),
	CUSTOM(162, "nanosleep", sys_nanosleep),
	DIRECT(183, "getcwd", SYS_getcwd),
	CUSTOM(195, "stat64", sys_stat64),
	CUSTOM(196, "lstat64", sys_lstat64),
	CUSTOM(197, "fstat64", sys_fstat64),
	DIRECT(199, "getuid32", SYS_getuid),
	DIRECT(200, "getgid32", SYS_getgid),
	DIRECT(201, "geteuid32", SYS_geteuid),
	DIRECT(202, "getegid32", SYS_getegid),
	DIRECT(224, "gettid", SYS_gettid),
	DIRECT(252, "exit_group", SYS_exit_group),
	CUSTOM(265, "clock_gettime", sys_clock_gettime),
	CUSTOM(266, "clock_getres", sys_clock_getres),
	CUSTOM(267, "clock_nanosleep", sys_clock_nanosleep),
	CUSTOM(295, "openat", sys_openat),
	CUSTOM(300, "fstatat64", sys_fstatat64),
	DIRECT(355, "getrandom", SYS_getrandom),

	UNSUPPORTED(2, "fork"),
	UNSUPPORTED(7, "waitpid"),
	UNSUPPORTED(11, "execve"),
	UNSUPPORTED(37, "kill"),
	UNSUPPORTED(82, "select"),
	UNSUPPORTED(90, "mmap"),
	UNSUPPORTED(102, "socketcall"),
	UNSUPPORTED(114, "wait4"),
	UNSUPPORTED(119, "sigreturn"),
	UNSUPPORTED(120, "clone"),
	UNSUPPORTED(141, "getdents"),
	UNSUPPORTED(142, "_newselect"),
	UNSUPPORTED(168, "poll"),
	UNSUPPORTED(173, "rt_sigreturn"),
	UNSUPPORTED(179, "rt_sigsuspend"),
	UNSUPPORTED(186, "sigaltstack"),
	UNSUPPORTED(187, "sendfile"),
	UNSUPPORTED(190, "vfork"),
	UNSUPPORTED(191, "ugetrlimit"),
	UNSUPPORTED(220, "getdents64"),
	UNSUPPORTED(240, "futex"),
	UNSUPPORTED(270, "tgkill"),
	UNSUPPORTED(308, "pselect6"),
	UNSUPPORTED(309, "ppoll"),
	UNSUPPORTED(383, "statx"),
};

const char* fex_syscall32_name(uint32_t nr)
{
	return nr < FEX_SYSCALL32_MAX ? g_table[nr].name : NULL;
}

int fex_syscall32_is_translated(uint32_t nr)
{
	return nr < FEX_SYSCALL32_MAX && (g_table[nr].fn || g_table[nr].host_nr > 0);
}

// One line per number, so that a loop of a failing call does not flood stderr.
static void report_unsupported(uint32_t nr)
{
	static uint32_t reported[(FEX_SYSCALL32_MAX + 31) / 32];
	if (nr < FEX_SYSCALL32_MAX) {
		const uint32_t bit = 1u << (nr % 32);
		if (__atomic_fetch_or(&reported[nr / 32], bit, __ATOMIC_RELAXED) & bit)
			return;
	}
	const char* name = fex_syscall32_name(nr);
	dprintf(2, "[mldr/fex32] i386 syscall %u (%s) is not translated: returning ENOSYS\n", nr,
		name ? name : "not in the table");
}

long fex_linux_syscall32_dispatch(struct fex_i386_state* state)
{
	const uint32_t nr = state->eax;
	const uint32_t a[6] = { state->ebx, state->ecx, state->edx, state->esi, state->edi, state->ebp };
	const struct sys32_entry* entry = nr < FEX_SYSCALL32_MAX ? &g_table[nr] : NULL;
	long ret;

	if (entry && entry->fn) {
		ret = entry->fn(state, a);
	} else if (entry && entry->host_nr > 0) {
		ret = fex_guest_host_syscall(entry->host_nr, a[0], a[1], a[2], a[3], a[4], a[5]);
	} else {
		report_unsupported(nr);
		ret = -ENOSYS;
	}
	state->eax = (uint32_t)ret;
	return ret;
}
