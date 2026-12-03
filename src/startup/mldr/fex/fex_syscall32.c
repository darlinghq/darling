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
	DIRECT(252, "exit_group", SYS_exit_group),
	CUSTOM(295, "openat", sys_openat),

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
