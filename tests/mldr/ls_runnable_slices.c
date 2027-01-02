/* SPDX-License-Identifier: GPL-3.0-or-later */
// Which executables Launch Services refuses on a system that cannot run Intel programs (LSRunnableSlices.h), on
// made-up headers.
#include <stdio.h>
#include <string.h>
#include "LSRunnableSlices.h"

#define X86 7u
#define PPC 18u
#define X86_64 0x01000007u
#define ARM64 0x0100000cu

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static void put32(unsigned char* p, uint32_t v, int big)
{
	for (int i = 0; i < 4; i++)
		p[big ? 3 - i : i] = (unsigned char) (v >> (8 * i));
}

static bool thin(uint32_t magic, uint32_t cputype, int big, bool no_x86_64, bool no_i386)
{
	unsigned char header[32] = { 0 };
	put32(header, magic, big);
	put32(header + 4, cputype, big);
	return ls_no_runnable_slice(header, sizeof(header), no_x86_64, no_i386);
}

static bool fat(const uint32_t* cpus, uint32_t n, size_t length, bool no_x86_64, bool no_i386)
{
	unsigned char header[256] = { 0 };
	put32(header, 0xcafebabeu, 1);
	put32(header + 4, n, 1);
	for (uint32_t i = 0; i < n; i++)
		put32(header + 8 + 20 * i, cpus[i], 1);
	return ls_no_runnable_slice(header, length, no_x86_64, no_i386);
}

int main(void)
{
	check(thin(0xfeedfacfu, X86_64, 0, true, false), "a thin x86_64 program without x86_64");
	check(!thin(0xfeedfacfu, X86_64, 0, false, true), "the same where x86_64 runs");
	check(thin(0xfeedfaceu, X86, 0, false, true) && !thin(0xfeedfaceu, X86, 0, true, false), "a thin i386 program");
	check(!thin(0xfeedfacfu, ARM64, 0, true, true), "a thin arm64 program");
	check(!thin(0xfeedfaceu, PPC, 1, true, true), "a thin PowerPC program is not judged here");
	check(fat((const uint32_t[]) { X86_64 }, 1, 256, true, false), "universal with x86_64 only");
	check(!fat((const uint32_t[]) { X86_64, ARM64 }, 2, 256, true, true), "x86_64 and arm64");
	check(!fat((const uint32_t[]) { X86_64, X86 }, 2, 256, true, false), "x86_64 and i386, i386 runs");
	check(fat((const uint32_t[]) { X86_64, X86 }, 2, 256, true, true), "x86_64 and i386, neither runs");
	check(!fat((const uint32_t[]) { X86_64, PPC }, 2, 256, true, true), "x86_64 and PowerPC");
	check(!fat((const uint32_t[]) { X86_64, X86_64 }, 2, 30, true, true), "a table not read to its end is not judged");
	check(!fat(NULL, 0, 256, true, true), "no architectures");
	check(!ls_no_runnable_slice((const unsigned char*) "#!/bin/sh\n", 10, true, true), "a script");
	return failures != 0;
}
