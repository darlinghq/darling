// Copyright (C) 2026 Lubos Dolezel
//
// +[PKHost defaultHost] returns a non-nil host that is the same instance on every call.
//   clang -fno-objc-arc -framework Foundation -o /tmp/pluginkit-default-host tests/pluginkit-default-host.m
//   (run inside Darling; any arch)
// Exits non-zero on failure.
#import <Foundation/Foundation.h>
#include <dlfcn.h>

@interface NSObject (PlugInKitProbe)
+ (id)defaultHost;
@end

static int fail;

static void expect(BOOL ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

int main(void)
{
	@autoreleasepool {
		void* h = dlopen("/System/Library/PrivateFrameworks/PlugInKit.framework/PlugInKit", RTLD_NOW);
		expect(h != NULL, "PlugInKit loads");
		if (!h)
			return 1;

		Class hostClass = NSClassFromString(@"PKHost");
		expect(hostClass != Nil, "PKHost exists");
		expect([hostClass respondsToSelector:@selector(defaultHost)], "PKHost responds to +defaultHost");
		id host = [hostClass defaultHost];
		expect(host != nil, "+defaultHost returns a host");
		expect(host == [hostClass defaultHost], "+defaultHost returns the same instance twice");
	}
	return fail;
}
