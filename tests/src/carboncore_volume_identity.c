// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

int main(void)
{
	FSVolumeRefNum volume, actual;
	CHECK(FSGetVolumeInfo(0, 1, &volume, 0, NULL, NULL, NULL) == noErr);
	CFURLRef url;
	CHECK(FSCopyURLForVolume(volume, &url) == noErr && url);
	CFRelease(url);

	DADiskRef disk = NULL;
	CFStringRef diskID = NULL;
	OSStatus diskResult = FSCopyDADiskForVolume(volume, &disk);
	OSStatus idResult = FSCopyDiskIDForVolume(volume, &diskID);
	if (diskResult == noErr)
	{
		CHECK(disk && FSGetVolumeForDADisk(disk, &actual) == noErr && actual == volume);
		CFRelease(disk);
	}
	else
		CHECK(!disk && (diskResult == nsvErr || diskResult == errFSOperationNotSupported));
	if (idResult == noErr)
	{
		CHECK(diskID && FSGetVolumeForDiskID(diskID, &actual) == noErr && actual == volume);
		CFRelease(diskID);
	}
	else
		CHECK(!diskID && (idResult == nsvErr || idResult == errFSOperationNotSupported));

	CHECK(FSGetVolumeForDiskID(NULL, &actual) == paramErr);
	CHECK(FSGetVolumeForDADisk(NULL, &actual) == paramErr);
	return 0;
}
