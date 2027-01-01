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

#include "emu_ppc.h"
#include "emu_ppc_backend.h"
#include "../emu_guest_alloc32.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

// The commpage of a 32-bit PowerPC process: the address, the length and the fields of <ppc/cpu_capabilities.h>
// (big-endian, as the guest reads them). Only the data is provided. The routines that the libraries of Mac OS X jumped
// to are not: the libraries of the ppc slice do not use them, and a program never called them itself.
#define PPC_COMMPAGE_ADDRESS 0xffff8000U
#define PPC_COMMPAGE_LENGTH (7 * 4096)
#define PPC_COMMPAGE_SIGNATURE 0x000
#define PPC_COMMPAGE_VERSION 0x01e
#define PPC_COMMPAGE_CPU_CAPABILITIES 0x020
#define PPC_COMMPAGE_ALTIVEC 0x024
#define PPC_COMMPAGE_64_BIT 0x025
#define PPC_COMMPAGE_CACHE_LINESIZE 0x026
// KERNEL_PAGE_SHIFT is Darling's: Apple's header leaves 0x028-0x03f unused. Mirrors _COMM_PAGE_KERNEL_PAGE_SHIFT and
// _COMM_PAGE_THIS_VERSION in darling-xnu osfmk/ppc/cpu_capabilities.h; nothing enforces that they agree.
#define PPC_COMMPAGE_KERNEL_PAGE_SHIFT 0x028
// TIMEBASE_NS is Darling's too: the nanoseconds of one tick of the time base (a 32-bit word, version 4 and later).
// Mirrors _COMM_PAGE_TIMEBASE_NS in darling-xnu osfmk/ppc/cpu_capabilities.h.
#define PPC_COMMPAGE_TIMEBASE_NS 0x02c
// NATIVE_COPY_MIN is Darling's too: the shortest copy for which the guest's block moves use the native copy call
// (EMU_PPC_NATIVE_COPY_LEV), or 0 for never (a 32-bit word, version 5 and later). Mirrored by
// _COMM_PAGE_NATIVE_COPY_MIN in CarbonCore's LeafMove.h.
#define PPC_COMMPAGE_NATIVE_COPY_MIN 0x030
// NATIVE_COMPARE_MIN likewise for the native compare call (EMU_PPC_NATIVE_COMPARE_LEV), version 6 and later. Mirrored
// by _COMM_PAGE_NATIVE_COMPARE_MIN in CarbonCore's LeafCompare.h.
#define PPC_COMMPAGE_NATIVE_COMPARE_MIN 0x034
#define PPC_COMMPAGE_2_TO_52 0x040
#define PPC_COMMPAGE_10_TO_6 0x048
#define PPC_COMMPAGE_MAGIC_FE 0x050
#define PPC_COMMPAGE_MAGIC_80 0x058
// 3 to 6 are Darling values (Apple's ppc commpage is version 2): version 3 and later carry KERNEL_PAGE_SHIFT, version
// 4 and later TIMEBASE_NS, version 5 and later NATIVE_COPY_MIN, version 6 and later NATIVE_COMPARE_MIN
#define PPC_COMMPAGE_THIS_VERSION 6
// the capability bits
#define PPC_CAP_ALTIVEC 0x00000001U
#define PPC_CAP_CACHE32 0x00000004U
// there, but nothing is gained from them
#define PPC_CAP_DCBA_AVAILABLE 0x00000040U
#define PPC_CAP_DATA_STREAMS_AVAILABLE 0x00000100U
#define PPC_CAP_FAST_TLS 0x00000800U
#define PPC_CAP_UP 0x00008000U
#define PPC_CAP_NUM_CPUS_SHIFT 16
#define PPC_CAP_GRAPHICS_OPS 0x08000000U
#define PPC_CAP_STFIWX 0x10000000U
#define PPC_CAP_FSQRT 0x20000000U

static void put_be16(uint8_t* p, uint16_t v)
{
	v = __builtin_bswap16(v);
	memcpy(p, &v, sizeof(v));
}

static void put_be32(uint8_t* p, uint32_t v)
{
	v = __builtin_bswap32(v);
	memcpy(p, &v, sizeof(v));
}

static void put_be64(uint8_t* p, uint64_t v)
{
	v = __builtin_bswap64(v);
	memcpy(p, &v, sizeof(v));
}

int emu_ppc_host_page_size_ok(long host_page_size)
{
	return host_page_size >= 4096 && host_page_size <= 16384 && (host_page_size & (host_page_size - 1)) == 0;
}

// The variable's number of bytes (0: the guest does everything itself), or the default
static uint32_t native_min(const char* name, uint32_t otherwise)
{
	const char* value = getenv(name);
	if (value == NULL)
		return otherwise;
	char* end = NULL;
	const unsigned long min = strtoul(value, &end, 10);
	if (*value < '0' || *value > '9' || *end != '\0' || min > UINT32_MAX) {
		fprintf(stderr, "mldr: %s=\"%s\" is not a number of bytes\n", name, value);
		exit(1);
	}
	return (uint32_t)min;
}

uint32_t emu_ppc_commpage_setup(void)
{
	const int g4 = emu_ppc_model() == EMU_PPC_MODEL_G4;
	uint8_t* page = emu_guest32_host_mmap((void*)(uintptr_t)PPC_COMMPAGE_ADDRESS, PPC_COMMPAGE_LENGTH,
		PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (page == MAP_FAILED || (uintptr_t)page != PPC_COMMPAGE_ADDRESS) {
		fprintf(stderr, "mldr: cannot map the PowerPC commpage at 0x%08x\n", PPC_COMMPAGE_ADDRESS);
		exit(1);
	}

	memcpy(page + PPC_COMMPAGE_SIGNATURE, "commpage 32-bit", sizeof("commpage 32-bit"));
	put_be16(page + PPC_COMMPAGE_VERSION, PPC_COMMPAGE_THIS_VERSION);

	// A G3 as the backend runs it: 32-byte cache lines, fres/frsqrte/fsel, stfiwx and fsqrt, no AltiVec, the TSD base
	// in SPR 259, and as many processors as the host has (lwarx and stwcx. are atomic between host threads)
	long ncpus = sysconf(_SC_NPROCESSORS_ONLN);
	if (ncpus < 1)
		ncpus = 1;
	if (ncpus > 255)
		ncpus = 255;
	uint32_t caps = PPC_CAP_CACHE32 | PPC_CAP_FAST_TLS | PPC_CAP_GRAPHICS_OPS | PPC_CAP_STFIWX | PPC_CAP_FSQRT
		| ((uint32_t)ncpus << PPC_CAP_NUM_CPUS_SHIFT);
	if (g4)
		caps |= PPC_CAP_ALTIVEC | PPC_CAP_DCBA_AVAILABLE | PPC_CAP_DATA_STREAMS_AVAILABLE;
	if (ncpus == 1)
		caps |= PPC_CAP_UP;
	put_be32(page + PPC_COMMPAGE_CPU_CAPABILITIES, caps);
	page[PPC_COMMPAGE_ALTIVEC] = g4 ? 0xff : 0;
	page[PPC_COMMPAGE_64_BIT] = 0;
	put_be16(page + PPC_COMMPAGE_CACHE_LINESIZE, 32);

	// the host's page size: the guest sizes its memory in these pages (version 3 and later)
	long host_page_size = sysconf(_SC_PAGESIZE);
	if (host_page_size < 1) {
		fprintf(stderr, "mldr: cannot get the host page size\n");
		exit(1);
	}
	// emu_guest_alloc32.c rounds to max(host page, 4096); libsyscall traps above PAGE_MAX_SHIFT (14, libmalloc's pad is
	// sized by it), so refuse here what it would reject
	if (!emu_ppc_host_page_size_ok(host_page_size)) {
		fprintf(stderr, "mldr: unsupported host page size %ld (a PowerPC guest needs a power of two from 4096 to 16384)\n", host_page_size);
		exit(1);
	}
	page[PPC_COMMPAGE_KERNEL_PAGE_SHIFT] = __builtin_ctzl((unsigned long)host_page_size);

	// the length of a time base tick: the guest reads the time base with mftb instead of asking for the time
	put_be32(page + PPC_COMMPAGE_TIMEBASE_NS, TIME_BASE_NS_PER_TICK);
	put_be32(page + PPC_COMMPAGE_NATIVE_COPY_MIN,
		native_min("DARLING_PPC_NATIVE_COPY_MIN", EMU_PPC_NATIVE_COPY_MIN_DEFAULT));
	put_be32(page + PPC_COMMPAGE_NATIVE_COMPARE_MIN,
		native_min("DARLING_PPC_NATIVE_COMPARE_MIN", EMU_PPC_NATIVE_COMPARE_MIN_DEFAULT));

	// the constants: 2**52 and 10**6 as doubles, and the masks that find a zero byte in a word
	const double two_to_52 = 4503599627370496.0, ten_to_6 = 1000000.0;
	uint64_t bits;
	memcpy(&bits, &two_to_52, sizeof(bits));
	put_be64(page + PPC_COMMPAGE_2_TO_52, bits);
	memcpy(&bits, &ten_to_6, sizeof(bits));
	put_be64(page + PPC_COMMPAGE_10_TO_6, bits);
	put_be64(page + PPC_COMMPAGE_MAGIC_FE, 0xfefefefefefefeffULL);
	put_be64(page + PPC_COMMPAGE_MAGIC_80, 0x8080808080808080ULL);

	// read-only to the guest, as the kernel's
	if (mprotect(page, PPC_COMMPAGE_LENGTH, PROT_READ) != 0) {
		fprintf(stderr, "mldr: cannot protect the PowerPC commpage\n");
		exit(1);
	}
	return PPC_COMMPAGE_ADDRESS;
}
