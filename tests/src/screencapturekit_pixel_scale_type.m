// Copyright (C) 2026 Darling contributors
//
// -[SCContentFilter pointPixelScale] returns a float, not a CGFloat: a program built with the macOS SDK reads only the
// 32 bits of a float, which are 0 when the method returns 1 or 2 as a double. The type was read from the class on
// macOS 26.7.3.
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		char type[16] = "";
		Method getter = class_getInstanceMethod([SCContentFilter class], @selector(pointPixelScale));
		CHECK(getter != NULL);
		if (getter)
			method_getReturnType(getter, type, sizeof(type));
		printf("type of pointPixelScale: '%s'\n", type);
		CHECK(strcmp(type, "f") == 0);

		__block SCDisplay *display = nil;
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		[SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent *content, NSError *error) {
			display = [content.displays.firstObject retain];
			dispatch_semaphore_signal(done);
		}];
		dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
		if (!display) {
			printf("SKIP: no display to make a filter for\n");
			return failures ? 1 : 77;
		}

		// The call as a program built with the macOS SDK makes it, whatever Darling's header declares.
		SCContentFilter *filter = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
		float scale = ((float (*)(id, SEL))objc_msgSend)(filter, @selector(pointPixelScale));
		printf("scale %g, content %g x %g points\n", scale, filter.contentRect.size.width, filter.contentRect.size.height);
		CHECK(scale >= 1);
		CHECK(filter.pointPixelScale == scale);
		[filter release];
		[display release];
	}
	if (!failures)
		printf("OK\n");
	return failures ? 1 : 0;
}
