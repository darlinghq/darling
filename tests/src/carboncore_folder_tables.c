// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static OSStatus notice(OSType message, void* arg, void* context)
{
	if (message == 0x74657374 && arg == context)
		++*(unsigned*) context;
	return noErr;
}

int main(void)
{
	const FolderType type = 0x66746573;
	const OSType fileType = 0x74657374;
	const UInt8 name[] = {7, 'F', 'i', 'x', 't', 'u', 'r', 'e'};
	UInt32 total = 0;
	FolderDesc desc;
	CHECK(GetFolderTypes(0, &total, NULL) == noErr && total != 0);
	// The documented behaviour. Mac OS X 10.14 does not pass this part: it no longer adds or describes folders
	CHECK(AddFolderDescriptor(type, 0, kRelativeFolder, kTemporaryFolderType, 0, 0, name, false) == noErr);
	CHECK(GetFolderDescriptor(type, sizeof(desc), &desc) == noErr && desc.foldType == type && desc.name[0] == name[0]);
	CHECK(GetFolderDescriptor(type, 1, &desc) != noErr);
	CHECK(RemoveFolderDescriptor(type) == noErr);

	CHECK(AddFolderRouting(fileType, kTemporaryFolderType, kDesktopFolderType, 0, false) == noErr);
	FolderType target = 0;
	RoutingFlags flags = 0;
	CHECK(FindFolderRouting(fileType, kTemporaryFolderType, &target, &flags) == noErr && target == kDesktopFolderType);
	CHECK(GetFolderRoutings(0, &total, sizeof(FolderRouting), NULL) == noErr && total != 0);
	CHECK(RemoveFolderRouting(fileType, kTemporaryFolderType) == noErr);
	CHECK(FindFolderRouting(fileType, kTemporaryFolderType, &target, &flags) != noErr);

	FSRef ref;
	short volume;
	long directory;
	CHECK(FSFindFolderExtended(kOnAppropriateDisk, kTemporaryFolderType, false, 0, NULL, &ref) == noErr);
	CHECK(FindFolderExtended(kOnAppropriateDisk, kTemporaryFolderType, false, 0, NULL, &volume, &directory) == noErr);
	CHECK(IdentifyFolder(volume, directory, &target) == noErr);
	CHECK(InvalidateFolderDescriptorCache(volume, directory) == noErr);
	CHECK(ReleaseFolder(kOnAppropriateDisk, kTemporaryFolderType) == noErr);

	// a lookup is not remembered: it follows TMPDIR, also after the folder was looked up before
	char first[] = "/tmp/carbon-tmpdir.XXXXXX", second[] = "/tmp/carbon-tmpdir.XXXXXX";
	CHECK(mkdtemp(first) && mkdtemp(second));
	const char* previous = getenv("TMPDIR");
	char* saved = previous ? strdup(previous) : NULL;
	FSRef one, two, expected;
	CHECK(setenv("TMPDIR", first, 1) == 0);
	CHECK(FSFindFolder(kOnAppropriateDisk, kTemporaryFolderType, false, &one) == noErr);
	CHECK(setenv("TMPDIR", second, 1) == 0);
	CHECK(FSFindFolder(kOnAppropriateDisk, kTemporaryFolderType, false, &two) == noErr);
	CHECK(FSPathMakeRef((const UInt8*) second, &expected, NULL) == noErr);
	CHECK(FSCompareFSRefs(&two, &expected) == noErr && FSCompareFSRefs(&two, &one) != noErr);
	CHECK((saved ? setenv("TMPDIR", saved, 1) : unsetenv("TMPDIR")) == 0);
	free(saved);
	CHECK(rmdir(first) == 0 && rmdir(second) == 0);

	unsigned calls = 0;
	FolderManagerNotificationUPP upp = NewFolderManagerNotificationUPP(notice);
	CHECK(FolderManagerRegisterNotificationProc(upp, &calls, 0) == noErr);
	CHECK(FolderManagerRegisterCallNotificationProcs(fileType, &calls, 0) == noErr && calls == 1);
	CHECK(FolderManagerUnregisterNotificationProc(upp, &calls) == noErr);
	CHECK(FolderManagerRegisterCallNotificationProcs(fileType, &calls, 0) == noErr && calls == 1);
	DisposeFolderManagerNotificationUPP(upp);
	return 0;
}
