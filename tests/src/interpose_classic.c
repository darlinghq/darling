// Copyright (C) 2027 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A library in the Mach-O format of Mac OS X 10.5 and earlier, with external relocations instead of bind opcodes, replaces a
// function of the system through its __interpose section for the program, but not for itself (the DYLD_INTERPOSE macro of
// mach-o/dyld-interposing.h). dyld takes the replacements of libraries that a program links as it does those of
// DYLD_INSERT_LIBRARIES.
#include <stdio.h>
#include <sys/types.h>
#include <unistd.h>

pid_t interpose_classic_original(void);

int main(void)
{
	int failures = 0;
	const pid_t replaced = getppid(), original = interpose_classic_original();
	pid_t (*volatile pointer)(void) = getppid;
	if (replaced != 4242)
	{
		printf("FAIL: the program's call gives %d\n", (int)replaced);
		failures++;
	}
	if (pointer() != 4242)
	{
		printf("FAIL: the call through a pointer gives %d\n", (int)pointer());
		failures++;
	}
	if (original == 4242)
	{
		printf("FAIL: the library's own call is replaced\n");
		failures++;
	}
	if (!failures)
		printf("PASS\n");
	return failures != 0;
}
