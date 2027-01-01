// CFLAGS: -fobjc-arc -framework Foundation -framework Metal -framework PencilKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * PKMetalUtility of PencilKit says whether Metal has a device. Without a device this checks only the answer NO, which is
 * inferred; the output names the device, or says that there is none.
 */

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface PKMetalUtility : NSObject
+ (BOOL)isMetalAvailable;
@end

static int failures;

static void expect(int ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	failures += !ok;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		Dl_info info;
		Class utility = [PKMetalUtility class];
		expect(dladdr((__bridge void *)utility, &info) && strstr(info.dli_fname, "/PencilKit.framework/"),
		       "PKMetalUtility is from PencilKit");
		expect([utility superclass] == [NSObject class], "it derives from NSObject");

		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		printf("default Metal device: %s\n", device ? device.name.UTF8String : "none");
		expect([PKMetalUtility isMetalAvailable] == (device != nil), "isMetalAvailable tells whether there is a device");
		expect([PKMetalUtility isMetalAvailable] == (device != nil), "a second call gives the same answer");
		expect(![utility instancesRespondToSelector:@selector(isMetalAvailable)], "it is a class method only");
	}
	printf("%s: pencilkit_metal\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
