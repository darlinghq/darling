/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/


#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// The parts of the emulation layer that every CPU backend uses: copying guest memory, and the deferred end of a guest
// thread (emu_bridge.h).

#include "emu_bridge.h"
#include <errno.h>
#include <stdbool.h>
#include <string.h>
#include <sys/uio.h>
#include <unistd.h>

// An emulator's own copy of guest memory, which needs no system call (the PowerPC backend's darling_ppc_copy), and the
// end of the guest's memory; without one, process_vm_readv and process_vm_writev make the copy
static int (*g_guest_copy)(void* dst, const void* src, size_t len);
static uint64_t g_guest_limit;

void emu_set_guest_copy(int (*copy)(void* dst, const void* src, size_t len), uint64_t limit)
{
	g_guest_limit = limit;
	g_guest_copy = copy;
}

static int copy_guest_memory(void* local, void* guest, size_t len, bool to_guest)
{
	if (len == 0)
		return 0;
	if (!local || !guest)
		return -EFAULT;
	if (g_guest_copy != NULL) {
		// past the guest's memory is the host's, which a guest pointer never reaches
		if ((uint64_t)(uintptr_t)guest > g_guest_limit || len > g_guest_limit - (uint64_t)(uintptr_t)guest)
			return -EFAULT;
		return to_guest ? g_guest_copy(guest, local, len) : g_guest_copy(local, guest, len);
	}

	// the arguments of a bridged call (emu_guest_call_begin)
	if (!to_guest && (uintptr_t)guest >> 12 == emu_guest_call_page && len <= 4096 - ((uintptr_t)guest & 4095)) {
		memcpy(local, guest, len);
		return 0;
	}

	struct iovec local_iov = {
		.iov_base = local,
		.iov_len = len,
	};
	struct iovec remote_iov = {
		.iov_base = guest,
		.iov_len = len,
	};

	ssize_t n = to_guest
		? process_vm_writev(getpid(), &local_iov, 1, &remote_iov, 1, 0)
		: process_vm_readv(getpid(), &local_iov, 1, &remote_iov, 1, 0);

	if (n < 0 || (size_t)n != len) {
		return (n >= 0 || errno == EFAULT) ? -EFAULT : -errno;
	}
	return 0;
}

int emu_copy_to_guest(void* guest, const void* src, size_t len)
{
	return copy_guest_memory((void*)src, guest, len, true);
}

int emu_copy_from_guest(void* dst, const void* guest, size_t len)
{
	return copy_guest_memory(dst, (void*)guest, len, false);
}

// A guest thread that ends (darling_thread_terminate) cannot free its own stack while it runs on it: the call is
// recorded here, the backend leaves the guest code, and emu_elfcalls_flush_deferred_terminate() makes it.
struct emu_deferred_terminate {
	bool pending;
	emu_thread_terminate_fn_t fn;
	void* stackaddr;
	unsigned long freesize;
	unsigned long pthobj_size;
};
static __thread struct emu_deferred_terminate t_deferred_terminate = { false, NULL, NULL, 0, 0 };

bool emu_elfcalls_has_pending_terminate(void)
{
	return t_deferred_terminate.pending;
}

void emu_elfcalls_defer_terminate_fn(emu_thread_terminate_fn_t fn, void* stackaddr,
	unsigned long freesize, unsigned long pthobj_size)
{
	t_deferred_terminate.pending = true;
	t_deferred_terminate.fn = fn;
	t_deferred_terminate.stackaddr = stackaddr;
	t_deferred_terminate.freesize = freesize;
	t_deferred_terminate.pthobj_size = pthobj_size;
}

int emu_elfcalls_flush_deferred_terminate(void)
{
	if (!t_deferred_terminate.pending)
		return 0;

	emu_thread_terminate_fn_t fn = t_deferred_terminate.fn;
	void* stackaddr = t_deferred_terminate.stackaddr;
	unsigned long freesize = t_deferred_terminate.freesize;
	unsigned long pthobj_size = t_deferred_terminate.pthobj_size;
	t_deferred_terminate.pending = false;
	t_deferred_terminate.fn = NULL;

	if (fn) {
		return fn(stackaddr, freesize, pthobj_size);
	}
	return 0;
}
