// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Lubos Dolezel
// The Mac Catalyst AVRoutePickerView is a UIView, so it can be put into a view hierarchy.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	void *library = dlopen("/System/iOSSupport/System/Library/Frameworks/AVKit.framework/AVKit", RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		printf("FAIL dlopen: %s\n", dlerror());
		return 1;
	}
	Class class = (Class)dlsym(library, "OBJC_CLASS_$_AVRoutePickerView");
	const char *superclass = class ? class_getName(class_getSuperclass(class)) : "missing";
	int failed = strcmp(superclass, "UIView") != 0;
	if (failed)
		printf("FAIL AVRoutePickerView: superclass %s, expected UIView\n", superclass);
	else {
		// Messages it does not implement are answered, as the macOS class answers them.
		id view = [[class alloc] init];
		[view performSelector:NSSelectorFromString(@"routePickerButtonStyle")];
		[view setValue:@YES forKey:@"prioritizesVideoDevices"];
		failed = ![[view valueForKey:@"prioritizesVideoDevices"] boolValue];
		[view release];
	}
	printf("%s\n", failed ? "FAIL" : "PASS");
	[pool release];
	return failed;
}
