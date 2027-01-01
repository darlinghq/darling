// Copyright (C) 2026 Lubos Dolezel
//
// AKDevice describes the current device to Apple's services. Observed on macOS 27.3; run it in a system where no machine
// identity is configured (src/private-frameworks/AuthKit/README.md). The program can also be run as the executable of an
// application bundle, with and without a CFBundleVersion, which changes the last part of the description.
//
// Never prints the identifier of the device.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/sysctl.h>
#include <unistd.h>
#include <uuid/uuid.h>

@interface NSObject (AKDevice)
+ (id)currentDevice;
- (NSString *)uniqueDeviceIdentifier;
- (NSString *)serverFriendlyDescription;
@end

static int failures;

static void check(BOOL condition, const char *what)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

static NSString *systemString(const char *name)
{
    char value[256] = "";
    size_t size = sizeof value - 1;

    sysctlbyname(name, value, &size, NULL, 0);
    return [NSString stringWithUTF8String:value];
}

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/Library/PrivateFrameworks/AuthKit.framework/AuthKit", RTLD_NOW)) {
            fprintf(stderr, "FAIL: cannot load AuthKit: %s\n", dlerror());
            return 1;
        }

        id device = [NSClassFromString(@"AKDevice") currentDevice];
        check(device != nil && device == [NSClassFromString(@"AKDevice") currentDevice], "currentDevice is one shared object");

        // QUIRK: the identifier is the host UUID in upper case.
        uuid_t uuid;
        struct timespec timeout = { 0, 0 };
        if (gethostuuid(uuid, &timeout) == 0) {
            NSString *expected = [[[[NSUUID alloc] initWithUUIDBytes:uuid] autorelease] UUIDString];
            check([[device uniqueDeviceIdentifier] isEqual:expected], "uniqueDeviceIdentifier is the host UUID");
        } else {
            check([device uniqueDeviceIdentifier] == nil, "no uniqueDeviceIdentifier without a host UUID");
        }

        // QUIRK: the parts of the description.
        NSOperatingSystemVersion version = [[NSProcessInfo processInfo] operatingSystemVersion];
        NSString *versionString = [NSString stringWithFormat:@"%ld.%ld", (long)version.majorVersion, (long)version.minorVersion];
        if (version.patchVersion != 0) {
            versionString = [versionString stringByAppendingFormat:@".%ld", (long)version.patchVersion];
        }
        NSBundle *bundle = [NSBundle mainBundle];
        NSString *expected = [NSString stringWithFormat:@"<%@> <macOS;%@;%@> <com.apple.AuthKit/1 (%@/%@)>",
            systemString("hw.model"), versionString, systemString("kern.osversion"), [bundle bundleIdentifier] ?: @"(null)",
            [[bundle infoDictionary] objectForKey:@"CFBundleVersion"] ?: @"1.0"];
        check([[device serverFriendlyDescription] isEqual:expected], "serverFriendlyDescription");
    }
    if (failures == 0) {
        printf("PASS: authkit-device\n");
    }
    return failures ? 1 : 0;
}
