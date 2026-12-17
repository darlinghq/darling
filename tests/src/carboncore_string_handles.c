// Copyright (C) 2026 Lubos Dolezel
//
// String handles of CarbonCore (NewString, SetString): a string handle is a Memory Manager handle that holds the Pascal string,
// length byte included, as Inside Macintosh: Text describes it. A program resizes it with SetHandleSize, edits it with Munger
// (the replacement of a ^0 marker in a template) and frees it with DisposeHandle, so all of that must work on it.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	setbuf(stdout, NULL);

	StringHandle h = NewString((ConstStr255Param) "\3abc");
	CHECK(h != NULL && *h != NULL);
	if (h) {
		CHECK(GetHandleSize((Handle) h) == 4);
		CHECK(memcmp(*h, "\3abc", 4) == 0);
		CHECK(MemError() == noErr);
	}

	// the empty string is one byte, the length
	StringHandle e = NewString((ConstStr255Param) "\0");
	CHECK(e != NULL && GetHandleSize((Handle) e) == 1 && (*e)[0] == 0);

	// SetString replaces the contents and resizes the handle, longer and shorter
	if (h) {
		SetString(h, (ConstStr255Param) "\13hello world");
		CHECK(GetHandleSize((Handle) h) == 12);
		CHECK(memcmp(*h, "\13hello world", 12) == 0);
		SetString(h, (ConstStr255Param) "\2xy");
		CHECK(GetHandleSize((Handle) h) == 3);
		CHECK(memcmp(*h, "\2xy", 3) == 0);
	}

	// the usual use of a template: Munger finds the marker and the handle grows by the difference, the program then fixes the length
	StringHandle t = NewString((ConstStr255Param) "\13Select \xd2^0\xd3");
	CHECK(t != NULL);
	if (t) {
		long end = Munger((Handle) t, 1, "^0", 2, "Macintosh HD", 12);
		CHECK(end == 8 + 1 + 12);
		CHECK(GetHandleSize((Handle) t) == 1 + 7 + 1 + 12 + 1);
		CHECK(memcmp(*t + 1, "Select \xd2" "Macintosh HD\xd3", 21) == 0);
		(*t)[0] = (unsigned char) (GetHandleSize((Handle) t) - 1);
		CHECK(memcmp(*t, "\25Select \xd2" "Macintosh HD\xd3", 22) == 0);
		DisposeHandle((Handle) t);
		CHECK(MemError() == noErr);
	}

	// a handle of the Memory Manager in every other respect
	if (h) {
		SignedByte state = HGetState((Handle) h);
		CHECK(MemError() == noErr);
		HLock((Handle) h);
		CHECK((HGetState((Handle) h) & 0x80) != 0);
		HSetState((Handle) h, state);
		CHECK(GetHandleSize((Handle) h) == 3);
		DisposeHandle((Handle) h);
		CHECK(MemError() == noErr);
	}
	if (e)
		DisposeHandle((Handle) e);

	if (g_failures) {
		printf("FAILED: %d checks\n", g_failures);
		return 1;
	}
	printf("PASS: carboncore_string_handles\n");
	return 0;
}
