// Copyright (C) 2026 Darling Team
// Classes that Xcode binds against exist as NSObject subclasses and tolerate unknown messages.
// marker: DEVMISC_STUB_CLASSES_V1
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <objc/runtime.h>

static int checkClass(const char *image, const char *name)
{
    dlopen(image, RTLD_LAZY);
    Class c = objc_getClass(name);
    if (!c) {
        fprintf(stderr, "DEVMISC_STUB_CLASSES_V1: class %s missing\n", name);
        return 0;
    }
    if (class_getSuperclass(c) != [NSObject class]) {
        fprintf(stderr, "DEVMISC_STUB_CLASSES_V1: %s superclass is not NSObject\n", name);
        return 0;
    }
    id obj = [[c alloc] init];
    @try {
        [obj performSelector:NSSelectorFromString(@"devmiscUnknownSelector")];
    } @catch (id e) {
        fprintf(stderr, "DEVMISC_STUB_CLASSES_V1: %s raised on an unknown selector\n", name);
        [obj release];
        return 0;
    }
    [obj release];
    printf("%s ok\n", name);
    return 1;
}

int main(void)
{
    @autoreleasepool {
        int ok = 1;
        ok &= checkClass("/System/Library/PrivateFrameworks/AuthKitUI.framework/AuthKitUI", "AKAuthenticationUIProviderImp");
        ok &= checkClass("/Library/Developer/PrivateFrameworks/CoreSimulator.framework/CoreSimulator", "SimMachPort");
        ok &= checkClass("/System/Library/Frameworks/IOSurface.framework/IOSurface", "IOSurfaceDebugDescription");
        ok &= checkClass("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", "ATAudioTap");
        ok &= checkClass("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", "ATAudioTapDescription");
        ok &= checkClass("/System/Library/PrivateFrameworks/IconServices.framework/IconServices", "ISImageDescriptor");
        if (!ok)
            return 1;
        puts("DEVMISC_STUB_CLASSES_V1 PASS");
    }
    return 0;
}
