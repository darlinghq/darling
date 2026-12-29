#import <UIKit/UIDevice.h>
#import <Foundation/NSObjCRuntime.h>
#import <Foundation/NSProcessInfo.h>
#import <Foundation/NSUUID.h>
#include <dlfcn.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
    @autoreleasepool {
        void *library = dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_LOCAL);
        if (!library) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }
        Class deviceClass = NSClassFromString(@"UIDevice");
        CHECK(deviceClass != Nil);
        UIDevice *device = [deviceClass currentDevice];
        CHECK(device != nil && device == [deviceClass currentDevice]);

        // Values a Mac Catalyst process sees on macOS 26.7.3.
        CHECK([device.name isEqualToString:@"iPad"] && [device.model isEqualToString:@"iPad"]);
        CHECK([device.localizedModel isEqualToString:@"iPad"] && [device.systemName isEqualToString:@"iPadOS"]);
        CHECK(device.userInterfaceIdiom == UIUserInterfaceIdiomPad);
        CHECK(UIUserInterfaceIdiomUnspecified == -1 && UIUserInterfaceIdiomPhone == 0 && UIUserInterfaceIdiomPad == 1 &&
              UIUserInterfaceIdiomTV == 2 && UIUserInterfaceIdiomCarPlay == 3 && UIUserInterfaceIdiomMac == 5 &&
              UIUserInterfaceIdiomVision == 6);

        // systemVersion is the host operating system version as "major.minor" (the patch is dropped).
        NSOperatingSystemVersion v = [[NSProcessInfo processInfo] operatingSystemVersion];
        NSString *expected = [NSString stringWithFormat:@"%ld.%ld", (long)v.majorVersion, (long)v.minorVersion];
        CHECK([device.systemVersion isEqualToString:expected]);
        CHECK(v.majorVersion > 0);

        CHECK(device.orientation == UIDeviceOrientationUnknown);
        CHECK(device.multitaskingSupported);
        CHECK(!device.generatesDeviceOrientationNotifications);
        // Begin and end calls nest; an unmatched end is ignored.
        [device endGeneratingDeviceOrientationNotifications];
        CHECK(!device.generatesDeviceOrientationNotifications);
        [device beginGeneratingDeviceOrientationNotifications];
        CHECK(device.generatesDeviceOrientationNotifications);
        [device beginGeneratingDeviceOrientationNotifications];
        [device endGeneratingDeviceOrientationNotifications];
        CHECK(device.generatesDeviceOrientationNotifications);
        [device endGeneratingDeviceOrientationNotifications];
        CHECK(!device.generatesDeviceOrientationNotifications);
        [device endGeneratingDeviceOrientationNotifications];
        [device beginGeneratingDeviceOrientationNotifications];
        CHECK(device.generatesDeviceOrientationNotifications);
        [device endGeneratingDeviceOrientationNotifications];
        CHECK(!device.generatesDeviceOrientationNotifications);

        CHECK(UIDeviceOrientationUnknown == 0 && UIDeviceOrientationPortrait == 1 &&
              UIDeviceOrientationPortraitUpsideDown == 2 && UIDeviceOrientationLandscapeLeft == 3 &&
              UIDeviceOrientationLandscapeRight == 4 && UIDeviceOrientationFaceUp == 5 &&
              UIDeviceOrientationFaceDown == 6);
        void *notification = dlsym(library, "UIDeviceOrientationDidChangeNotification");
        CHECK(notification);
        CHECK([*(__unsafe_unretained NSString **)notification isEqualToString:@"UIDeviceOrientationDidChangeNotification"]);

        // The vendor identifier is the same for each call; battery monitoring is off until enabled.
        NSUUID *vendor = [device identifierForVendor];
        CHECK([vendor isKindOfClass:[NSUUID class]] && [vendor isEqual:[device identifierForVendor]]);
        CHECK(![device isBatteryMonitoringEnabled]);
        puts("PASS UIKit UIDevice values");
    }
    return 0;
}
