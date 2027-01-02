// CFLAGS: -Isrc/private-frameworks/DocumentCamera/include -framework Foundation -F/System/Library/PrivateFrameworks -framework DocumentCamera -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The orientation functions of DocumentCamera, with the results that macOS 26.7 gives, and its two classes. */

#import <DocumentCamera/DocumentCamera.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void expect(int ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	failures += !ok;
}

static void expect_table(const char *name, long (*function)(long), const long expected[12])
{
	int ok = 1;
	for (long i = 0; i < 12; ++i) {
		long result = function(i - 1);
		if (result != expected[i]) {
			printf("%s(%ld) is %ld, expected %ld\n", name, i - 1, result, expected[i]);
			ok = 0;
		}
	}
	expect(ok, name);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		Dl_info info;
		expect(dladdr((void *)dc_orientationByRotatingLeft, &info) &&
		       strstr(info.dli_fname, "/DocumentCamera.framework/"), "the functions are from DocumentCamera");

		/* The first result is for -1, the last for 10. */
		expect_table("dc_orientationByRotatingLeft", dc_orientationByRotatingLeft,
			     (const long[]){ 2, 2, 3, 1, 0, 6, 7, 5, 4, 2, 2, 2 });
		expect_table("dc_orientationByRotatingRight", dc_orientationByRotatingRight,
			     (const long[]){ 3, 3, 2, 0, 1, 7, 6, 4, 5, 3, 3, 3 });
		expect_table("dc_clockwiseRotationsFromUpToMatchOrientation", dc_clockwiseRotationsFromUpToMatchOrientation,
			     (const long[]){ 0, 0, 2, 3, 1, 0, 2, 3, 1, 0, 0, 0 });

		expect([ICDocCamImageFilters superclass] == [NSObject class], "ICDocCamImageFilters derives from NSObject");
		expect([ICDocCamImageQuad superclass] == [NSObject class], "ICDocCamImageQuad derives from NSObject");

		/* Placeholder behavior of Darling: a method that is not implemented returns nil instead of raising. */
		SEL unknown = sel_registerName("documentCameraTestMethod");
		for (Class cls in @[ [ICDocCamImageFilters class], [ICDocCamImageQuad class] ]) {
			expect([cls performSelector:unknown] == nil, "an unknown class method returns nil");
			expect([[[cls new] autorelease] performSelector:unknown] == nil, "an unknown instance method returns nil");
		}
	}
	printf("%s: documentcamera\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
