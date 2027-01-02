/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <AuthKit/AuthKit.h>
#import <darling-stub-forwarding.h>
#import "DarlingAnisetteClient.h"
#import <sys/sysctl.h>
#import <unistd.h>
#import <uuid/uuid.h>

static NSString *SystemString(const char *name)
{
    char value[256];
    size_t size = sizeof value - 1;

    if (sysctlbyname(name, value, &size, NULL, 0) != 0) {
        return nil;
    }
    value[size] = '\0';
    return value[0] ? [NSString stringWithUTF8String:value] : nil;
}

// QUIRK: the description has the form
//   <model> <macOS;version;build> <com.apple.AuthKit/1 (bundle identifier/bundle version)>
// with the model of hw.model, the build of kern.osversion and the CFBundleVersion of the main bundle. Without a bundle
// identifier it says "(null)", and without a bundle version "1.0".
// Not documented. Evidence: black-box observation on macOS 27.3 (tier 2).
// Test: tests/authkit-device.m
static NSString *SystemDescription(void)
{
    NSOperatingSystemVersion version = [[NSProcessInfo processInfo] operatingSystemVersion];
    NSString *versionString = [NSString stringWithFormat:@"%ld.%ld", (long)version.majorVersion, (long)version.minorVersion];
    NSBundle *bundle = [NSBundle mainBundle];
    id bundleVersion = [[bundle infoDictionary] objectForKey:@"CFBundleVersion"];

    if (version.patchVersion != 0) {
        versionString = [versionString stringByAppendingFormat:@".%ld", (long)version.patchVersion];
    }
    return [NSString stringWithFormat:@"<%@> <macOS;%@;%@> <com.apple.AuthKit/1 (%@/%@)>",
        SystemString("hw.model") ?: @"Unknown", versionString, SystemString("kern.osversion") ?: @"Unknown",
        [bundle bundleIdentifier] ?: @"(null)", bundleVersion ?: @"1.0"];
}

@implementation AKDevice

+ (AKDevice *)currentDevice
{
    static AKDevice *device;
    static dispatch_once_t once;

    dispatch_once(&once, ^{
        device = [[AKDevice alloc] init];
    });
    return device;
}

// QUIRK: the UUID of gethostuuid() as an upper case string.
// Not documented. Evidence: black-box observation on macOS 27.3 (tier 2).
// Test: tests/authkit-device.m
//
// If a machine identity is configured, its device is described instead, because the machine data that AKAppleIDSession
// adds to requests belongs to that device. Returns nil if the system has no host UUID.
- (NSString *)uniqueDeviceIdentifier
{
    DarlingAnisetteClient *client = [DarlingAnisetteClient sharedClient];

    if (client) {
        return [client deviceIdentifier];
    }

    uuid_t uuid;
    struct timespec timeout = { 0, 0 };

    if (gethostuuid(uuid, &timeout) != 0) {
        return nil;
    }
    return [[[[NSUUID alloc] initWithUUIDBytes:uuid] autorelease] UUIDString];
}

- (NSString *)serverFriendlyDescription
{
    return [[DarlingAnisetteClient sharedClient] clientDescription] ?: SystemDescription();
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
