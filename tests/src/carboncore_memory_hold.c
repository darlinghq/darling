// Copyright (C) 2026 Lubos Dolezel
//
// The virtual memory manager calls of the 32-bit Memory Manager (HoldMemory, UnholdMemory, MakeMemoryResident,
// ReleaseMemoryData, MakeMemoryNonResident, FlushMemory): Mac OS X never supported them and they report noErr
// for any address and count. Observed on macOS 10.14.4 (i386) with a page aligned block, an odd address, a zero count, NULL
// and an address outside the process.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP carboncore_memory_hold (32-bit only)\n");
	return 0;
}
#else
typedef OSErr (*MemCall)(void*, unsigned long);

int main(void)
{
	MemCall calls[] = { HoldMemory, UnholdMemory, MakeMemoryResident, ReleaseMemoryData, MakeMemoryNonResident, FlushMemory };
	long page = sysconf(_SC_PAGESIZE);
	char* buf = NULL;
	CHECK(posix_memalign((void**) &buf, page, page * 4) == 0);
	for (unsigned i = 0; i < sizeof calls / sizeof *calls; i++) {
		CHECK(calls[i](buf, page) == noErr);
		CHECK(calls[i](buf, page * 4) == noErr);
		CHECK(calls[i](buf + 17, 100) == noErr);
		CHECK(calls[i](buf, 0) == noErr);
		CHECK(calls[i](NULL, 0) == noErr);
		CHECK(calls[i](NULL, page) == noErr);
		CHECK(calls[i]((void*) 0x10, page) == noErr);
		CHECK(calls[i](buf, page) == noErr);	// again
	}
	free(buf);
	if (g_failures) {
		printf("%d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS carboncore_memory_hold\n");
	return 0;
}
#endif
