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

// The commpage of a 32-bit PowerPC process (emu/ppc/emu_ppc_commpage.c): its address, and the fields of
// <ppc/cpu_capabilities.h> in big-endian byte order.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <signal.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/ppc/emu_ppc.h"

static int failures = 0;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static uint16_t be16(const uint8_t* p)
{
	return (uint16_t)(p[0] << 8 | p[1]);
}

static uint32_t be32(const uint8_t* p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint64_t be64(const uint8_t* p)
{
	return (uint64_t)be32(p) << 32 | be32(p + 4);
}

int main(void)
{
	const int g4 = emu_ppc_model() == EMU_PPC_MODEL_G4;
	uint32_t address = emu_ppc_commpage_setup();
	check(address == 0xffff8000U, "the commpage is at 0xffff8000");
	const uint8_t* page = (const uint8_t*)(uintptr_t)address;

	check(memcmp(page, "commpage 32-bit", 16) == 0, "signature");
	check(be16(page + 0x1e) == 6, "version 6");
	const char* native_min = getenv("DARLING_PPC_NATIVE_COPY_MIN");
	check(be32(page + 0x30) == (native_min != NULL ? (uint32_t)strtoul(native_min, NULL, 10) : 64),
		"the shortest copy for the native copy call");
	const char* compare_min = getenv("DARLING_PPC_NATIVE_COMPARE_MIN");
	check(be32(page + 0x34) == (compare_min != NULL ? (uint32_t)strtoul(compare_min, NULL, 10) : 128),
		"the shortest comparison for the native compare call");
	long host_page_size = sysconf(_SC_PAGESIZE);
	// Only exercises the fix where the host page size is not 4096 (the CI arm runner's is): a hardcoded 12 passes there.
	check(page[0x28] < 32 && (1L << page[0x28]) == host_page_size, "the kernel page shift is the host's");

	uint32_t caps = be32(page + 0x20);
	check(((caps & 0x00000001U) != 0) == g4, "AltiVec capability follows the selected CPU");
	check((caps & 0x00000004U) != 0, "32-byte cache lines in the capabilities");
	check((caps & 0x00000800U) != 0, "the TSD base in a register (SPR 259)");
	long ncpus = sysconf(_SC_NPROCESSORS_ONLN);
	if (ncpus > 255)
		ncpus = 255;
	check(page[0x21] == (uint8_t)ncpus && ((caps >> 16) & 0xff) == (uint32_t)ncpus, "the number of processors");
	check(((caps & 0x00008000U) != 0) == (ncpus == 1), "uniprocessor flag");
	check(caps == (0x00000004U | 0x00000800U | 0x08000000U | 0x10000000U | 0x20000000U |
		(g4 ? 0x00000001U | 0x00000040U | 0x00000100U : 0) | ((uint32_t)ncpus << 16) | (ncpus == 1 ? 0x00008000U : 0)),
		"the capabilities word is exactly as built");
	check(page[0x24] == (g4 ? 0xff : 0) && page[0x25] == 0, "AltiVec byte and 64-bit byte");
	check(be16(page + 0x26) == 32, "cache line size");
	check(be32(page + 0x2c) == 40, "a time base tick is 40 ns");
	int unused_zero = 1;
	for (int i = 0x29; i < 0x40; i++)
		unused_zero &= (i >= 0x2c && i < 0x38) || page[i] == 0;
	check(unused_zero, "0x029-0x02b and 0x038-0x03f are unused");

	double d;
	uint64_t bits = be64(page + 0x40);
	memcpy(&d, &bits, sizeof(d));
	check(d == 4503599627370496.0, "2**52");
	bits = be64(page + 0x48);
	memcpy(&d, &bits, sizeof(d));
	check(d == 1000000.0, "10**6");
	check(be64(page + 0x50) == 0xfefefefefefefeffULL && be64(page + 0x58) == 0x8080808080808080ULL, "the zero-byte masks");

	// the guest cannot change it
	pid_t child = fork();
	if (child == 0) {
		*(volatile uint8_t*)(uintptr_t)address = 1;
		_exit(0);
	}
	int status = 0;
	waitpid(child, &status, 0);
	check(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV, "read-only");

	// the host page sizes a guest can run on: a power of two from 4096 to 16384
	const long accepted[] = {4096, 8192, 16384}, refused[] = {32768, 65536, 12288, 0, -1};
	for (size_t i = 0; i < sizeof(accepted) / sizeof(accepted[0]); i++)
		check(emu_ppc_host_page_size_ok(accepted[i]), "an accepted host page size");
	for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++)
		check(!emu_ppc_host_page_size_ok(refused[i]), "a refused host page size");

	// the main stack leaves [0xfffe0000, 0xffff8000) clear below the commpage so libobjc can map 0xfffec000..0xffff0000
	check(PPC_MAIN_STACK_TOP == 0xfffe0000U, "PPC_MAIN_STACK_TOP is 0xfffe0000");
	check((PPC_MAIN_STACK_TOP & 16383U) == 0, "PPC_MAIN_STACK_TOP is 16 KiB aligned");
	check(0xfffec000U >= PPC_MAIN_STACK_TOP && 0xfffec000U + 16384U <= address,
		"direct-dispatch page lies between PPC_MAIN_STACK_TOP and the commpage");
	check(0xfffeff00U >= 0xfffec000U && 0xfffeff00U + 16U <= 0xffff0000U,
		"0xfffeff00 trampoline fits inside the 16 KiB direct-dispatch page");

	const size_t stack_probe_size = 65536U;
	void* stack_probe = emu_guest32_host_mmap((void*)(uintptr_t)(PPC_MAIN_STACK_TOP - stack_probe_size),
		stack_probe_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	check(stack_probe == (void*)(uintptr_t)(PPC_MAIN_STACK_TOP - stack_probe_size),
		"stack probe maps just below PPC_MAIN_STACK_TOP");
	long rtp_page = emu_guest32_mmap(emu_guest32_default(), 0xfffec000U, 16384U,
		PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	check(rtp_page == 0xfffec000L, "hinted mmap succeeds at exact address 0xfffec000");
	if (rtp_page >= 0)
		check(emu_guest32_munmap(emu_guest32_default(), (uint32_t)rtp_page, 16384U) == 0, "unmap direct-dispatch page");
	if (stack_probe != MAP_FAILED)
		check(emu_guest32_host_munmap(stack_probe, stack_probe_size) == 0, "unmap stack probe");

	printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
