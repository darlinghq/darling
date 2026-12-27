// Copyright (C) 2026 Lubos Dolezel
//
// The Memory Manager's handle calls: the lock and resource flags, MemError, empty handles, the temporary memory calls and
// the heap reports (quirks). The values are those observed on macOS 10.14.4 (i386).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>

static int g_failures;
static volatile int g_line;
static void onAlarm(int sig)
{
	char text[64] = "TIMEOUT after line ";
	int n = (int) strlen(text), v = g_line, digits = 0, t = v;
	do { digits++; t /= 10; } while (t);
	for (int i = digits - 1; i >= 0; i--) { text[n + i] = '0' + v % 10; v /= 10; }
	text[n + digits] = '\n';
	write(1, text, n + digits + 1);
	_exit(2);
}
#define CHECK(cond) do { g_line = __LINE__; if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP memory_manager_handles (32-bit only)\n");
	return 0;
}
#else

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(90);

// ---- Memory Manager handle calls
	Handle h = NewHandle(100);
	CHECK(h && MemError() == noErr && GetHandleSize(h) == 100 && HGetState(h) == 0);
	HLock(h);
	CHECK(HGetState(h) == (SInt8) 0x80);
	HPurge(h);   // memory_manager_quirk_purgeable_bit_not_kept
	CHECK(HGetState(h) == (SInt8) 0x80);
	HUnlock(h);
	HPurge(h);
	CHECK(HGetState(h) == 0);
	HSetRBit(h);
	CHECK(HGetState(h) == 0x20);
	HClrRBit(h);
	HSetState(h, (SInt8) 0xC0);
	CHECK(HGetState(h) == (SInt8) 0x80);
	HSetState(h, 0);
	MoveHHi(h);
	CHECK(MemError() == noErr);
	EmptyHandle(h);
	CHECK(GetHandleSize(h) == 0 && MemError() == nilHandleErr);   // memory_manager_quirk_empty_handle_size
	SetHandleSize(h, 50);   // memory_manager_quirk_set_size_of_empty_handle
	CHECK(MemError() == nilHandleErr && *h == NULL);
	ReallocateHandle(h, 50);
	CHECK(MemError() == noErr && GetHandleSize(h) == 50);
	Handle e = NewEmptyHandle();
	HLock(e);
	CHECK(MemError() == nilHandleErr);
	CHECK(NewHandle(-5) == NULL && MemError() == memSCErr);
	DisposeHandle(NULL);
	CHECK(MemError() == nilHandleErr);
	CHECK(FreeMem() == 20971520 && MaxBlock() == 20971520 && TempFreeMem() == 20971520);   // memory_manager_quirk_fixed_free_memory
	Size grow = -1;
	CHECK(MaxMem(&grow) == 20971520 && grow == 0 && CompactMem(1000) == 1000);
	grow = -1;
	CHECK(MaxMemSys(&grow) == 20971520 && grow == 0 && CompactMemSys(1000) == 1000 && MemError() == noErr);
	OSErr err = 99;
	Handle th = TempNewHandle(1000, &err);
	CHECK(th && err == noErr);
	TempHLock(th, &err);
	CHECK(err == noErr && HGetState(th) == (SInt8) 0x80);
	TempHUnlock(th, &err);
	TempDisposeHandle(th, &err);
	CHECK(err == noErr);
	Ptr p = NewPtr(64);
	CHECK(RecoverHandle(p) == NULL && MemError() == memBCErr);
	DisposePtr(p);
	MoreMasters();
	CHECK(MemError() == noErr);
	SetHandleSize(NULL, 5);
	CHECK(MemError() == nilHandleErr);
	// Inside Macintosh: Memory, BlockMove: the result code is noErr (a classic 68k caller reads it from D0)
	char from[4] = { 1, 2, 3, 4 }, to[4];
	BlockMove(from, to, 4);
	CHECK(MemError() == noErr && !memcmp(from, to, 4));
	SetHandleSize(NULL, 5);
	BlockMoveData(from, to, 4);
	CHECK(MemError() == noErr);
	// DisposeHandle of what is not a handle (the data of one) leaves the heap as it is
	Handle data = NewHandle(16);
	memset(*data, 0x5A, 16);
	DisposeHandle((Handle) *data);
	CHECK(MemError() == memWZErr && GetHandleSize(data) == 16 && (*data)[15] == 0x5A);
	DisposeHandle(data);
	CHECK(MemError() == noErr);

		printf(g_failures ? "FAILED %d checks\n" : "PASS memory_manager_handles\n", g_failures);
	return g_failures != 0;
}
#endif
