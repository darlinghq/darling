// Copyright (C) 2026 Lubos Dolezel
//
// Navigation Services: NavServicesAvailable and NavServicesCanRun are true, and NavLibraryVersion is a NumVersion word of a final
// release (the version 3.1.0 that Mac OS X 10.14.4 answers). Contract: the Navigation Services Reference.
// Build: guest-cc.sh -a i386 -o t nav_library_version.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>

#ifdef __LP64__
int main(void) { printf("PASS nav_library_version (no 64-bit API)\n"); return 0; }
#else
int main(void)
{
	int failures = 0;
	UInt32 version = NavLibraryVersion();

	if (!NavServicesAvailable() || !NavServicesCanRun()) {
		printf("FAIL: Navigation Services are not available\n");
		failures++;
	}
	if ((version >> 24) != 3 || ((version >> 8) & 0xFF) != 0x80) {
		printf("FAIL: NavLibraryVersion is %#x\n", (unsigned) version);
		failures++;
	}
	if (failures)
		return 1;
	printf("PASS nav_library_version\n");
	return 0;
}

#endif
