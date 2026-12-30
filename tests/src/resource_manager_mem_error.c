// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK: a lookup that gives a resource's handle leaves MemError() at noErr, whether it made the handle or the resource had
// one already, and with SetResLoad(true) and SetResLoad(false) alike (black-box observation on Mac OS X 10.14.4). A program
// that reads MemError() after GetResource would otherwise find what an earlier call of the Memory Manager left.
// 32-bit only, for the FSSpec calls that make the resource file.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures = 0;

static void check(const char* what, int load, int round, Handle h)
{
	OSErr mem = MemError();
	if (h == NULL || mem != noErr) {
		printf("FAIL: %s, load %d, round %d: handle %p, MemError %d\n", what, load, round, (void*) h, mem);
		failures++;
	}
}

// leaves nilHandleErr in MemError
static void failMemoryCall(void)
{
	Handle empty = NewEmptyHandle();
	GetHandleSize(empty);
	if (MemError() != nilHandleErr) {
		printf("FAIL: GetHandleSize of an empty handle: MemError %d\n", MemError());
		failures++;
	}
	DisposeHandle(empty);
}

int main(void)
{
	char path[] = "/tmp/resource_mem_error.XXXXXX";
	FSRef ref;
	FSSpec spec;
	int fd = mkstemp(path);
	if (fd == -1 || close(fd) != 0 || FSPathMakeRef((const UInt8*) path, &ref, NULL) != noErr
			|| FSGetCatalogInfo(&ref, 0, NULL, NULL, &spec, NULL) != noErr) {
		printf("FAIL: no file for the resources\n");
		return 1;
	}
	FSpCreateResFile(&spec, 'TEST', 'rsrc', 0);
	short file = FSpOpenResFile(&spec, fsRdWrPerm);
	for (int i = 1; i <= 2; i++) {
		Handle h = NewHandle(16);
		// the names are Pascal strings, a length byte and the characters
		AddResource(h, 'oaME', i, i == 1 ? "\003one" : "\003two");
	}
	CloseResFile(file);
	file = FSpOpenResFile(&spec, fsRdPerm);
	if (file == -1) {
		printf("FAIL: the resource file does not open\n");
		return 1;
	}

	// with SetResLoad(false) first, so that the second load setting fills handles that are there already
	for (int load = 0; load < 2; load++) {
		for (int round = 0; round < 2; round++) {
			SetResLoad(load);
			failMemoryCall();
			check("GetResource", load, round, GetResource('oaME', 1));
			failMemoryCall();
			check("Get1Resource", load, round, Get1Resource('oaME', 2));
			failMemoryCall();
			check("Get1IndResource", load, round, Get1IndResource('oaME', 1));
			failMemoryCall();
			check("Get1NamedResource", load, round, Get1NamedResource('oaME', "\003two"));
		}
	}
	SetResLoad(true);
	CloseResFile(file);
	unlink(path);

	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
