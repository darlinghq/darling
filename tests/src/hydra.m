// CFLAGS: -Isrc/private-frameworks/Hydra/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework Hydra -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The classes of Hydra that Preview imports: they are Darling's, and they ignore messages that they do not know. */

#import <Hydra/Hydra.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void expect(BOOL ok, const char *className, const char *what)
{
	if (!ok) {
		fprintf(stderr, "FAIL: %s: %s\n", className, what);
		++failures;
	}
}

@protocol UnknownMethods
+ (id)darlingUnknownClassMethod;
- (id)darlingUnknown:(id)first with:(id)second;
@end

static void checkClass(Class cls, const char *name)
{
	Dl_info info = {0};
	expect(dladdr((const void *)cls, &info) != 0 && info.dli_fname != NULL &&
	       strstr(info.dli_fname, "/Hydra.framework/") != NULL, name, "comes from Hydra");
	printf("%s loaded from %s\n", name, info.dli_fname ? info.dli_fname : "(unknown)");

	id object = [[cls alloc] init];
	expect(object != nil, name, "an instance can be made");
	expect([object isEqual:object], name, "an inherited method works");
	expect([[object methodSignatureForSelector:@selector(isEqual:)] methodReturnLength] == sizeof(BOOL), name,
	       "an inherited method keeps its signature");
	expect([(id<UnknownMethods>)object darlingUnknown:@"a" with:@"b"] == nil, name, "an unknown method returns nil");
	expect([(Class<UnknownMethods>)cls darlingUnknownClassMethod] == nil, name, "an unknown class method returns nil");
	[object release];
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	checkClass([HYDExportParams class], "HYDExportParams");
	checkClass([HYDRenderer class], "HYDRenderer");
	checkClass([HYDSceneNode class], "HYDSceneNode");
	checkClass([HYDStageTransformParams class], "HYDStageTransformParams");
	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool drain];
	return failures != 0;
}
