/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * HISearchWindowShow() is part of the 64-bit HIToolbox as well. Darling has no system search window, so the
 * call reports unimpErr.
 */
#include <Carbon/Carbon.h>
#include <stdio.h>

int main(void)
{
	int ok = HISearchWindowShow(CFSTR("text"), 0) == unimpErr && HISearchWindowShow(NULL, 0) == unimpErr;

	printf(ok ? "ALL PASSED\n" : "FAILED 1\n");
	return !ok;
}
