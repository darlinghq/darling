// Copyright (C) 2026 Lubos Dolezel

#include <CoreFoundation/CoreFoundation.h>
#include <DiskArbitration/DiskArbitration.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int answers, refused;

// (the 64-bit slice answers on the run loop the session is scheduled on, the PowerPC one before the call returns)
static void done(DADiskRef disk, DADissenterRef dissenter, void* context)
{
	(void) disk;
	(void) context;
	answers++;
	if (dissenter != NULL)
		refused++;
	CFRunLoopStop(CFRunLoopGetCurrent());
}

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

	// the daemon is asked: the startup volume is a disk, which is neither unmounted nor ejected
	CFURLRef root = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8*) "/", 1, true);
	disk = DADiskCreateFromVolumePath(kCFAllocatorDefault, session, root);
	CFRelease(root);
	if (!disk) {
		puts("FAIL: no disk for the startup volume");
		return 1;
	}
	CFDictionaryRef description = DADiskCopyDescription(disk);
	DADiskRef whole = DADiskCopyWholeDisk(disk);
	DASessionScheduleWithRunLoop(session, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
	DADiskUnmount(disk, kDADiskUnmountOptionForce, done, NULL);
	DADiskUnmount(whole, kDADiskUnmountOptionWhole | kDADiskUnmountOptionForce, done, NULL);
	DADiskEject(whole, kDADiskEjectOptionDefault, done, NULL);
	for (int i = 0; i < 40 && answers < 3; i++)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.5, false);
	if (!description || !whole || answers != 3 || refused != 3) {
		printf("FAIL: description %d, whole disk %d, %d answers, %d refused\n", description != NULL, whole != NULL, answers,
			refused);
		return 1;
	}
	CFRelease(description);
	CFRelease(whole);
	CFRelease(disk);

	// the host's file system, mounted in the guest, is not a disk to take away either: no disk for it, or a refusal
	CFURLRef host = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8*) "/Volumes/SystemRoot", 19, true);
	disk = DADiskCreateFromVolumePath(kCFAllocatorDefault, session, host);
	CFRelease(host);
	if (disk) {
		answers = refused = 0;
		DADiskUnmount(disk, kDADiskUnmountOptionForce, done, NULL);
		DADiskEject(disk, kDADiskEjectOptionDefault, done, NULL);
		for (int i = 0; i < 40 && answers < 2; i++)
			CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.5, false);
		if (answers != 2 || refused != 2) {
			printf("FAIL: /Volumes/SystemRoot: %d answers, %d refused\n", answers, refused);
			return 1;
		}
		CFRelease(disk);
	}
	struct stat st;
	if (stat("/Volumes/SystemRoot/proc/self", &st) != 0) {
		puts("FAIL: /Volumes/SystemRoot is gone");
		return 1;
	}
	CFRelease(session);
	puts("PASS");
	return 0;
}
