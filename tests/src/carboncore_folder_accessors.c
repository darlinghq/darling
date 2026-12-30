// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static OSStatus notified(OSType message, void* arg, void* context)
{
	return message == 0x74657374 && arg == context ? noErr : paramErr;
}

int main(void)
{
	FolderManagerNotificationUPP upp = NewFolderManagerNotificationUPP(notified);
	CHECK(InvokeFolderManagerNotificationUPP(0x74657374, NULL, NULL, upp) == noErr);
	DisposeFolderManagerNotificationUPP(upp);

	FSRef folder, file;
	CHECK(FSFindFolder(kOnAppropriateDisk, kTemporaryFolderType, false, &folder) == noErr);
	FSSpec spec;
	short volume;
	StrFileName name;
	CHECK(GetFolderName(kOnAppropriateDisk, kTemporaryFolderType, &volume, name) == noErr && name[0] > 0);
	Boolean enclosed = false;
	UInt8 path[1024];
	CHECK(FSRefMakePath(&folder, path, sizeof(path)) == noErr);
	char filename[1100];
	snprintf(filename, sizeof(filename), "%s/carbon-folder.XXXXXX", (char*) path);
	int fd = mkstemp(filename);
	CHECK(fd >= 0);
	close(fd);
	CHECK(FSPathMakeRef((const UInt8*) filename, &file, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&file, 0, NULL, NULL, &spec, NULL) == noErr);
	CHECK(FSDetermineIfRefIsEnclosedByFolder(kOnAppropriateDisk, kTemporaryFolderType, &file, &enclosed) == noErr && enclosed);
	enclosed = false;
	CHECK(FSpDetermineIfSpecIsEnclosedByFolder(kOnAppropriateDisk, kTemporaryFolderType, &spec, &enclosed) == noErr && enclosed);
	CHECK(unlink(filename) == 0);
	return 0;
}
