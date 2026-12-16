/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#include <IOSurface/IOSurface.h>
#include <IOKit/IOReturn.h>
#include <dlfcn.h>
#include <mach/mach.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
		return 1; \
	} \
} while (0)

int main(void)
{
	kern_return_t (*set)(IOSurfaceRef, const void *, size_t, uint64_t) =
		dlsym(RTLD_DEFAULT, "IOSurfaceSetBulkAttachments2");
	kern_return_t (*get)(IOSurfaceRef, void *, size_t *) =
		dlsym(RTLD_DEFAULT, "IOSurfaceGetBulkAttachments");
	CHECK(set && get);

	int size = 4;
	CFNumberRef sizeNumber = CFNumberCreate(NULL, kCFNumberIntType, &size);
	const void *keys[] = {kIOSurfaceWidth, kIOSurfaceHeight, kIOSurfaceBytesPerElement};
	const void *values[] = {sizeNumber, sizeNumber, sizeNumber};
	CFDictionaryRef properties = CFDictionaryCreate(NULL, keys, values, 3,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	IOSurfaceRef surface = IOSurfaceCreate(properties);
	CFRelease(properties);
	CFRelease(sizeNumber);
	CHECK(surface);

	mach_port_t port = IOSurfaceCreateMachPort(surface);
	CHECK(MACH_PORT_VALID(port));
	IOSurfaceRef peer = IOSurfaceLookupFromMachPort(port);
	mach_port_deallocate(mach_task_self(), port);
	CHECK(peer);

	uint8_t input[132], expected[132] = {0}, output[133];
	size_t length = sizeof(expected);
	memset(output, 0xee, sizeof(output));
	CHECK(get(peer, output, &length) == kIOReturnSuccess);
	CHECK(length == sizeof(expected) && output[132] == 0xee);
	CHECK(memcmp(output, expected, length) == 0);

	memset(input, 0x7d, sizeof(input));
	expected[59] = expected[60] = 0x7d;
	CHECK(set(surface, input, sizeof(input), 0xc0) == kIOReturnSuccess);
	CHECK(get(peer, output, &length) == kIOReturnSuccess);
	CHECK(memcmp(output, expected, length) == 0);

	memset(expected, 0x7d, 32);
	CHECK(set(peer, input, sizeof(input), 1) == kIOReturnSuccess);
	memset(input, 0x39, sizeof(input));
	memset(expected, 0, 32);
	expected[0] = expected[1] = 0x39;
	expected[59] = 0;
	CHECK(set(surface, input, 2, 0x41) == kIOReturnSuccess);
	CHECK(get(peer, output, &length) == kIOReturnSuccess);
	CHECK(memcmp(output, expected, length) == 0);

	length = 2;
	output[2] = 0xee;
	CHECK(get(peer, output, &length) == kIOReturnSuccess);
	CHECK(length == 2 && output[0] == 0x39 && output[1] == 0x39 && output[2] == 0xee);
	length = sizeof(output);
	CHECK(get(peer, output, &length) == kIOReturnError);
	CHECK(set(peer, output, length, 1) == kIOReturnError);
	CHECK(get(NULL, output, &length) == kIOReturnBadArgument);
	CHECK(set(NULL, output, sizeof(input), 1) == kIOReturnBadArgument);

	CFRelease(peer);
	CFRelease(surface);
	puts("PASS IOSurface shared bulk attachments");
	return 0;
}
