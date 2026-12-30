/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <ktrace/ktrace.h>
#import <darling-stub-forwarding.h>
#include <dispatch/dispatch.h>
#include <errno.h>

static ktrace_file_t unsupported(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSLog(@"ktrace is a placeholder: trace files cannot be opened or created");
	});
	errno = ENOTSUP;
	return NULL;
}

ktrace_file_t ktrace_file_open(const char *path, bool unknown)
{
	return unsupported();
}

ktrace_file_t ktrace_file_create(void *unknown, const char *path)
{
	return unsupported();
}

void ktrace_file_close(ktrace_file_t file)
{
}

int ktrace_file_iterate(void)
{
	errno = ENOTSUP;
	return -1;
}

int ktrace_file_append_log_content_from_store(void)
{
	errno = ENOTSUP;
	return -1;
}

void *ktrace_chunk_map_data(ktrace_chunk_t chunk, off_t offset, size_t size)
{
	errno = ENOTSUP;
	return NULL;
}

void ktrace_chunk_unmap_data(ktrace_chunk_t chunk, void *data, size_t size)
{
}

size_t ktrace_chunk_size(ktrace_chunk_t chunk)
{
	return 0;
}

uint32_t ktrace_chunk_tag(ktrace_chunk_t chunk)
{
	return 0;
}

@implementation KtraceLoggingDataSource
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	NSMethodSignature *signature = [super methodSignatureForSelector:selector];
	return signature ? signature : DarlingStubMethodSignature(selector);
}
+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}
- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	NSMethodSignature *signature = [super methodSignatureForSelector:selector];
	return signature ? signature : DarlingStubMethodSignature(selector);
}
- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}
@end
