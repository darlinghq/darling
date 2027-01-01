// CFLAGS: -DDARLING=1 -framework IOKit -framework CoreFoundation
/*
 This file is part of Darling.

 Copyright (C) 2026 Darling contributors

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

// IOHIDCheckAccess and IOHIDRequestAccess: Darling keeps no permissions of its own, so both say yes, and a request returns at once.
// The answer is no promise: IOHIDPostEvent without a connection to IOHIDSystem returns an error.
//
// On macOS the answers depend on the user's settings, and a request or a posted event can show a prompt. There (built without
// -DDARLING=1) the test only checks that the answers are valid and repeat.
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hidsystem/IOHIDLib.h>
#include <IOKit/hidsystem/IOLLEvent.h>
#include <stdio.h>
#include <unistd.h>

static int failures;

static void check(const char *what, int cond)
{
	printf("%s: %s\n", cond ? "PASS" : "FAIL", what);
	if (!cond)
		failures++;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	IOHIDAccessType post = IOHIDCheckAccess(kIOHIDRequestTypePostEvent);
	IOHIDAccessType listen = IOHIDCheckAccess(kIOHIDRequestTypeListenEvent);
	printf("post %d, listen %d (0 granted, 1 denied, 2 unknown)\n", post, listen);
	check("the answers are valid", post <= kIOHIDAccessTypeUnknown && listen <= kIOHIDAccessTypeUnknown);
	check("the answers repeat", IOHIDCheckAccess(kIOHIDRequestTypePostEvent) == post &&
		IOHIDCheckAccess(kIOHIDRequestTypeListenEvent) == listen);
	check("an unknown request type is not granted", IOHIDCheckAccess((IOHIDRequestType) 7) == kIOHIDAccessTypeUnknown);

#ifdef DARLING
	check("posting is granted", post == kIOHIDAccessTypeGranted);
	check("listening is granted", listen == kIOHIDAccessTypeGranted);

	// a request that does not return ends the test with SIGALRM
	alarm(10);
	check("a request to listen returns, granted", IOHIDRequestAccess(kIOHIDRequestTypeListenEvent));
	check("a request to post returns, granted", IOHIDRequestAccess(kIOHIDRequestTypePostEvent));

	NXEventData data = { 0 };
	IOGPoint where = { 0, 0 };
	kern_return_t kr = IOHIDPostEvent(MACH_PORT_NULL, NX_KEYDOWN, where, &data, kNXEventDataVersion, 0, 0);
	printf("IOHIDPostEvent: 0x%x\n", kr);
	check("IOHIDPostEvent without a connection returns an error", kr != KERN_SUCCESS);
#endif

	printf("%d failure(s)\n", failures);
	return failures != 0;
}
