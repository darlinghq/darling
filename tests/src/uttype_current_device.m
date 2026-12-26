// Clean-room regression test for +[UTType _typeOfCurrentDevice]
// (private selector observed in a runtime exception on System Information).
// Build: clang -framework Foundation -fno-objc-arc tests/src/uttype_current_device.m
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *handle = dlopen("/System/Library/Frameworks/UniformTypeIdentifiers.framework/UniformTypeIdentifiers", RTLD_NOW);
	if (!handle)
		fprintf(stderr, "dlopen failed: %s\n", dlerror());
	CHECK(handle != NULL);

	Class utClass = NSClassFromString(@"UTType");
	CHECK(utClass != Nil);
	if (utClass != Nil) {
		SEL sel = @selector(_typeOfCurrentDevice);
		CHECK([utClass respondsToSelector: sel]);
		if ([utClass respondsToSelector: sel]) {
			id (*sendNoArg)(id, SEL) = (id (*)(id, SEL)) objc_msgSend;
			BOOL (*sendBoolNoArg)(id, SEL) = (BOOL (*)(id, SEL)) objc_msgSend;
			id dev = sendNoArg(utClass, sel);
			CHECK(dev != nil);
			CHECK([dev isKindOfClass: utClass]);
			id ident = sendNoArg(dev, @selector(identifier));
			CHECK([ident isKindOfClass: [NSString class]] && [(NSString *) ident isEqualToString: @"com.apple.mac"]);
			CHECK(sendBoolNoArg(dev, @selector(isDeclared)));
			CHECK(!sendBoolNoArg(dev, @selector(isDynamic)));
			id dev2 = sendNoArg(utClass, sel);
			CHECK(dev == dev2 && [dev isEqual: dev2]);
		}
	}

	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
