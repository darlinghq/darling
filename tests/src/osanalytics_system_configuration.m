// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Darling-only placeholder test: asserts Darling's GUESS NSObject placeholder
// class OSASystemConfiguration in OSAnalytics fails loud on unimplemented
// instance and class selectors.

#import <Foundation/Foundation.h>
#import <dlfcn.h>
#import <objc/runtime.h>
#import <stdio.h>

int main(void) {
    @autoreleasepool {
        void *h = dlopen("/System/Library/PrivateFrameworks/OSAnalytics.framework/Versions/A/OSAnalytics", RTLD_NOW);
        if (!h) {
            fprintf(stderr, "FAIL: dlopen OSAnalytics: %s\n", dlerror());
            return 1;
        }
        Class cls = objc_getClass("OSASystemConfiguration");
        if (!cls) {
            fprintf(stderr, "FAIL: missing class OSASystemConfiguration\n");
            return 1;
        }
        if (class_getSuperclass(cls) != [NSObject class]) {
            fprintf(stderr, "FAIL: OSASystemConfiguration superclass is not NSObject\n");
            return 1;
        }
        id obj = [[cls alloc] init];
        if (!obj) {
            fprintf(stderr, "FAIL: [[OSASystemConfiguration alloc] init] returned nil\n");
            return 1;
        }
        SEL probe = NSSelectorFromString(@"_darlingUnimplementedProbeSelector");
        BOOL inst_threw = NO;
        @try {
            [obj performSelector:probe];
        } @catch (NSException *ex) {
            inst_threw = [[ex name] isEqualToString:NSInvalidArgumentException];
        }
#if !__has_feature(objc_arc)
        [obj release];
#endif
        if (!inst_threw) {
            fprintf(stderr, "FAIL: unimplemented instance selector did not throw NSInvalidArgumentException\n");
            return 1;
        }
        BOOL cls_threw = NO;
        @try {
            [cls performSelector:probe];
        } @catch (NSException *ex) {
            cls_threw = [[ex name] isEqualToString:NSInvalidArgumentException];
        }
        if (!cls_threw) {
            fprintf(stderr, "FAIL: unimplemented class selector did not throw NSInvalidArgumentException\n");
            return 1;
        }
        puts("PASS: osanalytics_system_configuration");
        return 0;
    }
}
