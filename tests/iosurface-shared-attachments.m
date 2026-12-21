/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#include <mach/mach.h>
#include <stdio.h>

extern const CFStringRef kIOSurfaceColorSpace;

static BOOL valueMatches(IOSurfaceRef surface, CFStringRef key, CFTypeRef expected)
{
	CFTypeRef value = IOSurfaceCopyValue(surface, key);
	BOOL matches = value ? expected && CFEqual(value, expected) : expected == NULL;
	if (value)
		CFRelease(value);
	return matches;
}

int main(void)
{
	@autoreleasepool {
		CFStringRef creationKey = CFSTR("CreationProperties");
		NSMutableDictionary* properties = [@{
			(id)kIOSurfaceWidth: @32,
			(id)kIOSurfaceHeight: @32,
			(id)kIOSurfaceBytesPerElement: @4,
		} mutableCopy];
		IOSurfaceRef surface = IOSurfaceCreate((CFDictionaryRef)properties);
		properties[(id)kIOSurfaceWidth] = @48;
		[properties release];
		if (!surface)
			return 1;
		CFTypeRef creation = IOSurfaceCopyValue(surface, creationKey);
		if (!creation || CFGetTypeID(creation) != CFDictionaryGetTypeID() ||
			![[(NSDictionary*)creation objectForKey:(id)kIOSurfaceWidth] isEqual:@32])
			return 1;
		IOSurfaceID identifier = IOSurfaceGetID(surface);
		size_t allocSize = IOSurfaceGetAllocSize(surface);
		*(unsigned char*)IOSurfaceGetBaseAddress(surface) = 0x37;

		NSMutableData* large = [NSMutableData dataWithLength: 1024 * 1024];
		*(unsigned char*)large.mutableBytes = 0x6f;
		IOSurfaceSetValues(surface, (CFDictionaryRef)@{
			(id)kIOSurfaceColorSpace: @"kCGColorSpaceSRGB",
			@"LargeAttachment": large,
		});
		mach_port_t port = IOSurfaceCreateMachPort(surface);
		if (!MACH_PORT_VALID(port))
			return 1;

		// Leave only the Mach port holding the backing object.
		CFRelease(surface);
		IOSurfaceRef first = IOSurfaceLookupFromMachPort(port);
		IOSurfaceRef second = IOSurfaceLookupFromMachPort(port);
		mach_port_deallocate(mach_task_self(), port);
		if (!first || !second)
			return 1;

		BOOL passed = IOSurfaceGetID(first) == identifier &&
			valueMatches(first, creationKey, creation) &&
			valueMatches(first, kIOSurfaceColorSpace, CFSTR("kCGColorSpaceSRGB")) &&
			valueMatches(second, CFSTR("LargeAttachment"), (CFTypeRef)large);
		IOSurfaceSetValue(second, creationKey, CFSTR("replacement"));
		IOSurfaceSetValues(second, (CFDictionaryRef)@{ (id)creationKey: @"replacement" });
		IOSurfaceRemoveValue(second, creationKey);
		IOSurfaceSetValue(second, kIOSurfaceColorSpace, CFSTR("kCGColorSpaceDisplayP3"));
		IOSurfaceRemoveValue(second, CFSTR("LargeAttachment"));
		passed = passed && valueMatches(first, kIOSurfaceColorSpace, CFSTR("kCGColorSpaceDisplayP3")) &&
			valueMatches(first, CFSTR("LargeAttachment"), NULL);
		IOSurfaceRemoveAllValues(first);
		passed = passed && valueMatches(second, kIOSurfaceColorSpace, NULL) &&
			valueMatches(second, creationKey, creation) &&
			IOSurfaceGetAllocSize(second) == allocSize &&
			*(const unsigned char*)IOSurfaceGetBaseAddress(second) == 0x37;
		CFRelease(creation);
		CFRelease(second);
		CFRelease(first);

		puts(passed ? "PASS: IOSurface attachments follow the shared surface" :
			"FAIL: IOSurface attachments or pixel allocation changed on import");
		return passed ? 0 : 1;
	}
}
