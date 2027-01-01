// Copyright (C) 2026 Lubos Dolezel

#include <CoreFoundation/CoreFoundation.h>
#include <DiskArbitration/DiskArbitration.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
	DASessionRef session = DASessionCreate(kCFAllocatorDefault);
	if (!session)
		return 1;

	DADiskRef disk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, "disk7s2");
	if (!disk || !DADiskGetBSDName(disk) || strcmp(DADiskGetBSDName(disk), "disk7s2") != 0) {
		if (disk)
			CFRelease(disk);
		CFRelease(session);
		return 1;
	}

	CFRelease(disk);
	CFRelease(session);
	puts("PASS");
	return 0;
}
