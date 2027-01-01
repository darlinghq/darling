// Copyright (C) 2027 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later
#include <sys/types.h>
#include <unistd.h>

static pid_t replacement(void)
{
	return 4242;
}

// the original, for the program: a library's own references are not replaced. Through a pointer, because the stub of a direct call
// needs the start file of Mac OS X 10.5 for libraries.
static pid_t (*volatile original)(void) = getppid;

pid_t interpose_classic_original(void)
{
	return original();
}

__attribute__((used)) static const struct { const void *replacement, *replacee; } interpose[]
	__attribute__((section("__DATA,__interpose"))) = { { (const void *)replacement, (const void *)getppid } };
