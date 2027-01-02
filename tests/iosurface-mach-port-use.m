/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// A surface exported as a Mach port is in use until the last send right of the port is gone, and an imported surface
// keeps the backing alive on its own. Built for Darling and run in the guest; prints PASS or FAIL lines.

#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#include <mach/mach.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	@autoreleasepool {
		NSDictionary* properties = @{
			(id)kIOSurfaceWidth: @16,
			(id)kIOSurfaceHeight: @16,
			(id)kIOSurfaceBytesPerElement: @4,
		};
		IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)properties);
		expect(surface != NULL, "surface created");
		if (!surface)
			return 1;
		IOSurfaceID identifier = IOSurfaceGetID(surface);
		expect(!IOSurfaceIsInUse(surface), "a new surface is not in use");

		mach_port_t port = IOSurfaceCreateMachPort(surface);
		expect(MACH_PORT_VALID(port), "export gives a port");
		expect(IOSurfaceIsInUse(surface), "a live export port counts as a use");

		mach_port_t second = IOSurfaceCreateMachPort(surface);
		expect(MACH_PORT_VALID(second) && second != port, "a second export gives its own port");
		mach_port_deallocate(mach_task_self(), second);
		expect(IOSurfaceIsInUse(surface), "the first port still counts after the second is released");

		// Only the port holds the backing now.
		CFRelease(surface);
		IOSurfaceRef imported = IOSurfaceLookupFromMachPort(port);
		expect(imported != NULL && IOSurfaceGetID(imported) == identifier, "the port still names the same surface");
		expect(imported && IOSurfaceIsInUse(imported), "the imported surface reports the live port as a use");

		mach_port_deallocate(mach_task_self(), port);
		expect(imported && IOSurfaceGetID(imported) == identifier && IOSurfaceGetBaseAddress(imported) != NULL,
			"an imported surface keeps its own reference after the port is released");
		expect(imported && !IOSurfaceIsInUse(imported), "the surface is not in use after the last send right is gone");
		if (imported)
			CFRelease(imported);

	}
	if (failures) {
		printf("FAIL: iosurface-mach-port-use (%d)\n", failures);
		return 1;
	}
	printf("PASS: iosurface-mach-port-use\n");
	return 0;
}
