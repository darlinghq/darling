// CFLAGS: -Isrc/private-frameworks/FinderKit/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -framework AppKit -F/System/Library/PrivateFrameworks -framework FinderKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The class of FinderKit that Preview imports: it is Darling's, and it ignores messages that it does not know. */

#import <FinderKit/FinderKit.h>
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
	       strstr(info.dli_fname, "/FinderKit.framework/") != NULL, name, "comes from FinderKit");
	printf("%s loaded from %s\n", name, info.dli_fname ? info.dli_fname : "(unknown)");

	expect([(Class<UnknownMethods>)cls darlingUnknownClassMethod] == nil, name, "an unknown class method returns nil");

	id object = nil;
	@try {
		object = [[cls alloc] init];
	} @catch (NSException *exception) {
		/* A view may need a window server. Any other exception is a failure. */
		if (![[exception name] isEqualToString:@"NSWindowServerCommunicationException"])
			@throw;
		printf("SKIP: no window server, so no instance of %s\n", name);
		return;
	}
	expect(object != nil, name, "an instance can be made");
	expect([object isEqual:object], name, "an inherited method works");
	expect([[object methodSignatureForSelector:@selector(isEqual:)] methodReturnLength] == sizeof(BOOL), name,
	       "an inherited method keeps its signature");
	expect([(id<UnknownMethods>)object darlingUnknown:@"a" with:@"b"] == nil, name, "an unknown method returns nil");
	[object release];
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	expect([FIIconView isSubclassOfClass:[NSView class]], "FIIconView", "is a view");
	checkClass([FIIconView class], "FIIconView");
	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool drain];
	return failures != 0;
}
