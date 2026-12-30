// CFLAGS: -Isrc/private-frameworks/ktrace/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The names of ktrace that Xcode imports resolve, and no trace file can be opened or created. */

#import <ktrace/ktrace.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>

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
	void *image = dlopen("/System/Library/PrivateFrameworks/ktrace.framework/Versions/A/ktrace", RTLD_NOW);
	if (!image) {
		fprintf(stderr, "FAIL: %s\n", dlerror());
		return 1;
	}

	static const char *const names[] = {
		"ktrace_file_open", "ktrace_file_create", "ktrace_file_close", "ktrace_file_iterate",
		"ktrace_file_append_log_content_from_store", "ktrace_chunk_map_data", "ktrace_chunk_unmap_data",
		"ktrace_chunk_size", "ktrace_chunk_tag",
	};
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
		expect(dlsym(image, names[i]) != NULL, names[i]);

	__typeof__(&ktrace_file_open) openFile = (__typeof__(&ktrace_file_open))dlsym(image, "ktrace_file_open");
	__typeof__(&ktrace_file_create) createFile = (__typeof__(&ktrace_file_create))dlsym(image, "ktrace_file_create");
	if (openFile && createFile) {
		errno = 0;
		expect(openFile("/nonexistent.trace", false) == NULL && errno == ENOTSUP, "open fails with ENOTSUP");
		errno = 0;
		expect(createFile(NULL, "ktrace_placeholder.trace") == NULL && errno == ENOTSUP, "create fails with ENOTSUP");
	}

	Class cls = NSClassFromString(@"KtraceLoggingDataSource");
	expect(cls != Nil, "KtraceLoggingDataSource");
	id object = [[cls alloc] init];
	expect(object != nil, "an instance can be made");
	expect([(id<UnknownMethods>)object darlingUnknown:@"a" with:@"b"] == nil, "an unknown method returns nil");
	expect([(Class<UnknownMethods>)cls darlingUnknownClassMethod] == nil, "an unknown class method returns nil");
	[object release];

	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool drain];
	return failures != 0;
}
