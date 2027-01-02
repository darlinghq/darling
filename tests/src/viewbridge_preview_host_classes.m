// CFLAGS: -F/System/Library/PrivateFrameworks -framework ViewBridge -framework Foundation -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// The ViewBridge classes Xcode imports and their superclasses on macOS 26.1 (probe X84b):
// NSPreviewHostViewController : NSViewController, NSPreviewHostViewControllerParameters : NSObject,
// NSRemoteViewControllerParameters : NSRemoteViewControllerParametersForService :
// NSRemoteViewControllerParametersForServiceBase : NSObject. Marker: viewbridge-preview-host-classes.
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static void checkClass(NSString *name, NSString *superName)
{
	Class cls = NSClassFromString(name);
	Class super_ = NSClassFromString(superName);
	CHECK(cls != Nil);
	CHECK(super_ != Nil);
	CHECK(cls != Nil && [cls superclass] == super_);
	if (cls != Nil)
		CHECK([[[cls alloc] init] autorelease] != nil);
}

int main(void)
{
	@autoreleasepool {
		id parameters = [[[NSClassFromString(@"NSRemoteViewControllerParameters") alloc] init] autorelease];
		CHECK([[parameters copy] autorelease] != nil);
		checkClass(@"NSPreviewHostViewController", @"NSViewController");
		checkClass(@"NSPreviewHostViewControllerParameters", @"NSObject");
		checkClass(@"NSRemoteViewControllerParameters", @"NSRemoteViewControllerParametersForService");
		checkClass(@"NSRemoteViewControllerParametersForService", @"NSRemoteViewControllerParametersForServiceBase");
		checkClass(@"NSRemoteViewControllerParametersForServiceBase", @"NSObject");
	}
	printf(failures ? "FAILED viewbridge-preview-host-classes\n" : "ALL PASSED viewbridge-preview-host-classes\n");
	return failures != 0;
}
