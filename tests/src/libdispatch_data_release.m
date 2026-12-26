// Copyright (C) 2026 Lubos Dolezel
//
// A dispatch data object is destroyed, and its destructor called, when the last reference goes, whether that reference
// was taken with dispatch_retain() or with -retain. On 64-bit dispatch data is an NSData as well; on 32-bit x86 it is
// not (observed on macOS 10.14.4).
#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static dispatch_data_t makeData(dispatch_semaphore_t destroyed)
{
	static const char bytes[] = "data";
	return dispatch_data_create(bytes, sizeof(bytes), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
		dispatch_semaphore_signal(destroyed);
	});
}

static BOOL happened(dispatch_semaphore_t destroyed, int64_t milliseconds)
{
	return dispatch_semaphore_wait(destroyed, dispatch_time(DISPATCH_TIME_NOW, milliseconds * NSEC_PER_MSEC)) == 0;
}

int main(void)
{
	dispatch_semaphore_t destroyed = dispatch_semaphore_create(0);

	@autoreleasepool {
		dispatch_data_t data = makeData(destroyed);
		dispatch_retain(data);
		dispatch_release(data);
		expect(!happened(destroyed, 100), "a retained object lives");
		dispatch_release(data);
		expect(happened(destroyed, 10000), "the last dispatch_release() destroys it");

		data = makeData(destroyed);
		[(id)data retain];
		dispatch_release(data);
		expect(!happened(destroyed, 100), "-retain keeps it past dispatch_release()");
#if __LP64__
		expect([(NSData *)data length] == sizeof("data"), "it is an NSData as well");
#else
		expect(![(id)data isKindOfClass: [NSData class]], "it is no NSData on 32-bit");
#endif
		[(id)data release];
		expect(happened(destroyed, 10000), "the last -release destroys it");

		data = makeData(destroyed);
		NSArray *array = [[NSArray alloc] initWithObjects: (id)data, nil];
		dispatch_release(data);
		expect(!happened(destroyed, 100), "a collection keeps it");
		[array release];
		expect(happened(destroyed, 10000), "releasing the collection destroys it");

#if __LP64__
		data = makeData(destroyed);
		NSData *copy = [(NSData *)data copy];
		CFDataRef cfCopy = CFDataCreateCopy(NULL, (CFDataRef)(id)data);
		dispatch_release(data);
		expect([copy isEqualToData: (NSData *)cfCopy], "NSData and CFData copies read the same bytes");
		[copy release];
		CFRelease(cfCopy);
		expect(happened(destroyed, 10000), "releasing the NSData and CFData copies destroys it");
#endif

		// An NSData and a CFData made from the bytes of a data object, and the objects they came from
		data = makeData(destroyed);
		const void *bytes;
		size_t size;
		dispatch_data_t map = dispatch_data_create_map(data, &bytes, &size);
		NSData *made = [[NSData alloc] initWithBytes: bytes length: size];
		CFDataRef cfMade = CFDataCreate(NULL, bytes, size);
		dispatch_release(map);
		dispatch_release(data);
		expect([made isEqualToData: (NSData *)cfMade], "data made from the bytes is equal");
		[made release];
		CFRelease(cfMade);
		expect(happened(destroyed, 10000), "the data object and its map are destroyed");
	}
	return failures != 0;
}
