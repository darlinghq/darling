// CFLAGS: -Isrc/private-frameworks/SearchFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework SearchFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The class of SearchFoundation that Mail imports: it is Darling's, and it ignores messages that it does not know. */

#import <SearchFoundation/SearchFoundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		fprintf(stderr, "FAIL: %s\n", what);
		++failures;
	}
}

@protocol UnknownMethods
+ (id)darlingUnknownClassMethod;
- (id)darlingUnknown:(id)first with:(id)second;
@end

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	Dl_info info = {0};
	Class cls = [SFResultSection class];
	expect(dladdr((const void *)cls, &info) != 0 && info.dli_fname != NULL &&
	      strstr(info.dli_fname, "/SearchFoundation.framework/") != NULL, "the class comes from SearchFoundation");
	printf("SearchFoundation loaded from %s\n", info.dli_fname ? info.dli_fname : "(unknown)");

	SFResultSection *object = [[SFResultSection alloc] init];
	expect(object != nil, "an instance can be made");
	expect([object isEqual:object], "an inherited method works");
	expect([[object methodSignatureForSelector:@selector(isEqual:)] methodReturnLength] == sizeof(BOOL),
	      "an inherited method keeps its signature");
	expect([(id<UnknownMethods>)object darlingUnknown:@"a" with:@"b"] == nil, "an unknown method returns nil");
	expect([(Class<UnknownMethods>)cls darlingUnknownClassMethod] == nil, "an unknown class method returns nil");
	[object release];

	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool drain];
	return failures != 0;
}
