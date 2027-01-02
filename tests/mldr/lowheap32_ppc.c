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

// A ppc guest on an aarch64 host: the host heap below 4 GiB is wanted for it, and not for an i386 guest under FEX, and
// the free_host_block elf call frees a block of that heap. A ppc guest that reaches a host library through the bridge
// holds what the library returns (emu_hostlib32.h), and Darwin's free() of a block such as jpeg_mem_dest's buffer
// reaches the host heap through that elf call.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// the guest configuration of a build that runs ppc and not i386: the elf call's gate is DARLING_EMU_GUEST32
#undef DARLING_EMU_GUEST_I386
#define DARLING_EMU_GUEST_I386 0
#undef DARLING_EMU_GUEST_PPC
#define DARLING_EMU_GUEST_PPC 1

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/un.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_lowheap32.h"
#include "loader.h"

#include "elfcalls/elfcalls.c"

// what elfcalls.c links to in mldr
void* __darling_thread_create(unsigned long stack_size, unsigned long pthobj_size, void* entry_point, uintptr_t arg3,
	uintptr_t arg4, uintptr_t arg5, uintptr_t arg6, darling_thread_create_callbacks_t callbacks, void* dthread)
{
	(void)stack_size; (void)pthobj_size; (void)entry_point; (void)arg3; (void)arg4; (void)arg5; (void)arg6;
	(void)callbacks; (void)dthread;
	return NULL;
}
int __darling_thread_terminate(void* stackaddr, unsigned long freesize, unsigned long pthobj_size)
{
	(void)stackaddr; (void)freesize; (void)pthobj_size;
	return 0;
}
void* __darling_thread_get_stack(void) { return NULL; }
int __darling_thread_rpc_socket(void) { return -1; }
void __darling_thread_rpc_socket_refresh(void) {}
struct sockaddr_un __dserver_socket_address_data[1];
int __dserver_process_lifetime_pipe_fd = -1;
void __mldr_close_rpc_socket(int socket) { (void)socket; }
int __mldr_create_process_lifetime_pipe(int* fds) { (void)fds; return -1; }
void __mldr_close_process_lifetime_pipe(int fd) { (void)fd; }
int __mldr_inherited_nofile_limit(unsigned int limits[2]) { (void)limits; return -1; }
int __mldr_native_fork(void) { return -1; }
void __mldr_socket_bitmap_postfork_child(void) {}
int __mldr_memory_written(const void* address, size_t length) { (void)address; (void)length; return -1; }

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static void* g_freed;
static void on_free(void* p, size_t size)
{
	(void)size;
	g_freed = p;
}

int main(void)
{
	void* libc_block = malloc(100);

	// an i386 guest under FEX: no host heap below 4 GiB
	struct load_results i386_guest, ppc_guest;
	memset(&i386_guest, 0, sizeof(i386_guest));
	memset(&ppc_guest, 0, sizeof(ppc_guest));
	i386_guest.emulated_i386 = true;
	ppc_guest.emulated_ppc = true;
	check(!mldr_lowheap32_wanted(&i386_guest), "an i386 guest under FEX does not want the host heap below 4 GiB");
	check(mldr_lowheap32_wanted(&ppc_guest), "a ppc guest wants it");
	check(!emu_lowheap32_enabled(), "which is off until mldr enables it");

	struct elf_calls calls;
	memset(&calls, 0, sizeof(calls));
	elfcalls_make(&calls);
	check(calls.free_host_block != NULL, "a ppc build offers the free_host_block elf call");
	if (!calls.free_host_block)
		return 1;
	check(calls.free_host_block(libc_block) == 0, "which leaves a block it does not own alone");

	if (mldr_lowheap32_wanted(&ppc_guest))
		emu_lowheap32_enable();
	check(emu_lowheap32_enabled(), "enabled for the ppc guest");

	// what a host library allocates for the guest to hold, such as jpeg_mem_dest's buffer
	void* host_block = malloc(5000);
	check(host_block != NULL && (uintptr_t)host_block < EMU_GUEST32_TOP && emu_lowheap32_owns(host_block),
		"a host library's allocation lies below 4 GiB");
	check(calls.free_host_block(libc_block) == 0, "free_host_block leaves a block from before it alone");
	emu_lowheap32_set_free_hook(on_free);
	g_freed = NULL;
	check(calls.free_host_block(host_block) == 1 && g_freed == host_block, "and frees a block of that heap");
	emu_lowheap32_set_free_hook(NULL);

	free(libc_block);
	printf("%d failure(s)\n", failures);
	return failures ? 1 : 0;
}
