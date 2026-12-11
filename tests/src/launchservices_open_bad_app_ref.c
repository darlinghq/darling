// CFLAGS: -framework CoreFoundation -framework CoreServices
// Copyright (C) 2026 Lubos Dolezel
//
// LSOpenURLsWithRole must fail with the status of the failed FSRef conversion when the
// application's FSRef cannot be converted to a path, as LSOpenFromRefSpec and
// LSOpenItemsWithRole do, and not open the items with another application.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
	FSRef bad;
	memset(&bad, 0xff, sizeof(bad));

	char dummy[4096];
	OSStatus expected = FSRefMakePath(&bad, (UInt8*) dummy, sizeof(dummy) - 1);
	if (expected == noErr)
	{
		printf("FAIL: the bogus FSRef converts to a path\n");
		return 1;
	}

	CFURLRef doc = CFURLCreateWithFileSystemPath(NULL, CFSTR("/etc/hostname"), kCFURLPOSIXPathStyle, FALSE);
	CFArrayRef urls = CFArrayCreate(NULL, (const void**) &doc, 1, &kCFTypeArrayCallBacks);

	LSApplicationParameters params;
	memset(&params, 0, sizeof(params));
	params.version = 0;
	params.flags = kLSLaunchDefaults;
	params.application = &bad;

	OSStatus status = LSOpenURLsWithRole(urls, kLSRolesAll, NULL, &params, NULL, 0);
	CFRelease(urls);
	CFRelease(doc);

	if (status != expected)
	{
		printf("FAIL: LSOpenURLsWithRole returned %d, expected the FSRef conversion status %d\n",
			(int) status, (int) expected);
		return 1;
	}
	printf("OK status=%d\n", (int) status);
	return 0;
}
