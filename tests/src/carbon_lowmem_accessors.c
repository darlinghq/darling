// Copyright (C) 2026 Lubos Dolezel
//
// The low-memory accessors of Carbon's LowMem.h that stand for a Carbon function of the same value: LMGetResErr (ResError), LMGetTheGDevice (GetGDevice),
// LMGetGrayRgn (GetGrayRgn), LMGetDoubleTime (GetDblTime) and LMGetTime (GetDateTime), and the GhostWindow global that a program stores and reads
// back. The classic Window and Device Managers are 32-bit only.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the classic managers are 32-bit only)\n");
	return 0;
}
#else
int main(void)
{
	unsigned long before = 0, after = 0;
	UInt32 now;

	LMSetResErr(resNotFound);
	CHECK(LMGetResErr() == resNotFound);
	CHECK(LMGetResErr() == ResError());
	LMSetResErr(noErr);
	CHECK(LMGetResErr() == noErr);

	CHECK(LMGetTheGDevice() != NULL);
	CHECK(LMGetTheGDevice() == GetGDevice());

	CHECK(LMGetGrayRgn() == GetGrayRgn());
	LMSetGrayRgn((RgnHandle) 0x2000);
	CHECK(LMGetGrayRgn() == (RgnHandle) 0x2000);
	LMSetGrayRgn(NULL);
	CHECK(LMGetGrayRgn() == GetGrayRgn());

	CHECK(LMGetDoubleTime() == GetDblTime());
	CHECK(LMGetDoubleTime() > 0);

	GetDateTime(&before);
	now = LMGetTime();
	GetDateTime(&after);
	CHECK(now >= before && now <= after);

	CHECK(LMGetGhostWindow() == NULL);
	LMSetGhostWindow((WindowRef) 0x1000);
	CHECK(LMGetGhostWindow() == (WindowRef) 0x1000);
	LMSetGhostWindow(NULL);
	CHECK(LMGetGhostWindow() == NULL);

	if (g_failures)
		return 1;
	printf("PASSED\n");
	return 0;
}
#endif
