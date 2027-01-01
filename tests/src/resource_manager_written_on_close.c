// Copyright (C) 2026 Lubos Dolezel
// CloseResFile writes what was added or changed, a resource fork ends where its header says after it got shorter, and FSCreateResourceFile puts an empty map into an existing file whose named
// fork is empty. The result codes are those of macOS 10.14.4.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failed = 1; } } while (0)

static int failed;

static Handle bytes(const char* s)
{
	Handle h;
	PtrToHand(s, &h, strlen(s));
	return h;
}

static Boolean holds(Handle h, const char* s)
{
	return h && GetHandleSize(h) == (Size) strlen(s) && memcmp(*h, s, strlen(s)) == 0;
}

int main(void)
{
	char dir[] = "/tmp/resclose.XXXXXX", path[256];
	FSRef dirRef, ref;
	HFSUniStr255 forkName;
	ResFileRefNum refNum = -1;
	const UniChar name[] = { 't' };
	struct stat st;

	CHECK(mkdtemp(dir) != NULL);
	snprintf(path, sizeof(path), "%s/t", dir);
	CHECK(FSPathMakeRef((const UInt8*) dir, &dirRef, NULL) == noErr);
	FSGetResourceForkName(&forkName);

	// an existing empty file gets the map in its data fork
	fclose(fopen(path, "w"));
	CHECK(FSCreateResourceFile(&dirRef, 1, name, kFSCatInfoNone, NULL, 0, NULL, &ref, NULL) == noErr);
	CHECK(stat(path, &st) == 0 && st.st_size > 0);
	// and a fork with something in it is left alone
	CHECK(FSCreateResourceFile(&dirRef, 1, name, kFSCatInfoNone, NULL, 0, NULL, NULL, NULL) == dupFNErr);

	// added resources are in the file after CloseResFile, without UpdateResFile or WriteResource
	CHECK(FSOpenResourceFile(&ref, 0, NULL, fsRdWrPerm, &refNum) == noErr);
	Handle first = bytes("first"), second = bytes("second");
	// GetResFileAttrs says whether there is something to write
	CHECK((GetResFileAttrs(refNum) & mapChanged) == 0);
	AddResource(first, 'blob', 129, "\p");
	CHECK(GetResFileAttrs(refNum) & mapChanged);
	AddResource(second, 'blab', 130, "\p");
	CHECK(ResError() == noErr);
	CHECK(GetResAttrs(first) == resChanged);
	CloseResFile(refNum);
	CHECK(ResError() == noErr);

	CHECK(FSOpenResourceFile(&ref, 0, NULL, fsRdWrPerm, &refNum) == noErr);
	Handle read = Get1Resource('blob', 129);
	CHECK(holds(read, "first"));
	CHECK(holds(Get1Resource('blab', 130), "second"));
	CHECK(read && GetResAttrs(read) == 0);
	CHECK((GetResFileAttrs(refNum) & mapChanged) == 0);
	Handle third = bytes("third");
	AddResource(third, 'blub', 131, "\p");
	CHECK(GetResFileAttrs(refNum) & mapChanged);
	UpdateResFile(refNum);
	CHECK((GetResFileAttrs(refNum) & mapChanged) == 0);
	SetResInfo(third, 132, "\pthird");
	CHECK(GetResFileAttrs(refNum) & mapChanged);
	UpdateResFile(refNum);
	CHECK((GetResFileAttrs(refNum) & mapChanged) == 0);
	RemoveResource(third);
	CHECK(GetResFileAttrs(refNum) & mapChanged);
	DisposeHandle(third);
	UpdateResFile(refNum);
	// a change marked with ChangedResource survives ReleaseResource and is written on close
	if (read)
	{
		SetHandleSize(read, 3);
		memcpy(*read, "new", 3);
		ChangedResource(read);
		CHECK(GetResFileAttrs(refNum) & mapChanged);
		ReleaseResource(read);
	}
	CloseResFile(refNum);
	CHECK(ResError() == noErr);

	CHECK(FSOpenResourceFile(&ref, 0, NULL, fsRdPerm, &refNum) == noErr);
	CHECK(holds(Get1Resource('blob', 129), "new"));
	CloseResFile(refNum);

	// an empty fork cannot be opened, and ResError() says so too
	fclose(fopen(path, "w"));
	CHECK(FSOpenResourceFile(&ref, 0, NULL, fsRdPerm, &refNum) == eofErr);
	CHECK(ResError() == eofErr);

	// a resource fork that gets shorter ends where its header says
	{
		char forked[256];
		const UniChar other[] = { 'r' };
		FSRef forkedRef;
		unsigned char fork[4096];

		snprintf(forked, sizeof(forked), "%s/r", dir);
		fclose(fopen(forked, "w"));
		CHECK(FSCreateResourceFile(&dirRef, 1, other, kFSCatInfoNone, NULL, forkName.length, forkName.unicode, &forkedRef, NULL) == noErr);
		CHECK(FSOpenResourceFile(&forkedRef, forkName.length, forkName.unicode, fsRdWrPerm, &refNum) == noErr);
		Handle large = NewHandleClear(1000);
		AddResource(large, 'blob', 128, "\p");
		CloseResFile(refNum);
		CHECK(FSOpenResourceFile(&forkedRef, forkName.length, forkName.unicode, fsRdWrPerm, &refNum) == noErr);
		large = Get1Resource('blob', 128);
		CHECK(large != NULL);
		if (large)
		{
			SetHandleSize(large, 10);
			ChangedResource(large);
		}
		CloseResFile(refNum);
		ssize_t length = getxattr(forked, "com.apple.ResourceFork", fork, sizeof(fork), 0, 0);
		CHECK(length >= 16);
		if (length >= 16)
		{
			unsigned long mapOffset = (unsigned long) fork[4] << 24 | fork[5] << 16 | fork[6] << 8 | fork[7];
			unsigned long mapLength = (unsigned long) fork[12] << 24 | fork[13] << 16 | fork[14] << 8 | fork[15];
			CHECK((unsigned long) length == mapOffset + mapLength);
		}
		unlink(forked);
	}

	unlink(path);
	rmdir(dir);
	if (!failed)
		printf("OK\n");
	return failed;
}
