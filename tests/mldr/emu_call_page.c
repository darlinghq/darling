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

// emu_copy_from_guest() reads the arguments of a bridged call, on the page of the guest\x27s stack pointer, without a
// system call, and everything else as checked as before. A seccomp filter that fails process_vm_readv with EPERM tells
// the two apart.

#include <errno.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include "emu/emu_bridge.h"

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	// three pages: two readable, the third not
	unsigned char* pages = mmap(NULL, 3 * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	if (pages == MAP_FAILED || mprotect(pages + 2 * 4096, 4096, PROT_NONE) != 0) {
		perror("mmap");
		return 1;
	}
	for (int i = 0; i < 2 * 4096; i++)
		pages[i] = (unsigned char)i;
	const uint32_t esp = (uint32_t)(uintptr_t)(pages + 4096 + 64);
	unsigned char got[4096];

	const uintptr_t outer = emu_guest_call_begin(esp);
	check(outer == EMU_NO_CALL_PAGE, "no call before the first");
	check(emu_copy_from_guest(got, pages + 4096 + 68, 32) == 0 && memcmp(got, pages + 4096 + 68, 32) == 0,
		"arguments on the stack page are copied");
	check(emu_copy_from_guest(got, pages + 2 * 4096 - 16, 32) == -EFAULT, "a copy that runs into an unreadable page fails");
	check(emu_copy_from_guest(got, pages + 2 * 4096, 4) == -EFAULT, "a copy from an unreadable page fails");

	struct sock_filter filter[] = {
		BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
		BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_process_vm_readv, 0, 1),
		BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | EPERM),
		BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
	};
	const struct sock_fprog program = { .len = sizeof(filter) / sizeof(filter[0]), .filter = filter };
	if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0 || prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &program) != 0) {
		printf("SKIP: no seccomp filter here\n");
		return failures ? 1 : 77;
	}
	check(emu_copy_from_guest(got, pages + 4096 + 68, 32) == 0, "the stack page is read without a system call");
	check(emu_copy_from_guest(got, pages + 4096, 4096) == 0, "the whole of the stack page");
	check(emu_copy_from_guest(got, pages + 64, 32) == -EPERM, "another page is read with the checked copy");
	check(emu_copy_from_guest(got, pages + 2 * 4096 - 16, 32) == -EPERM, "so is a copy that leaves the stack page");

	// a callback\x27s call nests in the outer one
	const uintptr_t inner = emu_guest_call_begin((uint32_t)(uintptr_t)(pages + 64));
	check(emu_copy_from_guest(got, pages + 64, 32) == 0 && emu_copy_from_guest(got, pages + 4096, 4) == -EPERM,
		"the nested call has its own page");
	emu_guest_call_end(inner);
	check(emu_copy_from_guest(got, pages + 4096, 4) == 0, "the outer page is back after the nested call");
	emu_guest_call_end(outer);
	check(emu_copy_from_guest(got, pages + 4096, 4) == -EPERM, "no page is read directly after the call");
	return failures ? 1 : 0;
}
