/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Values of exported UIKit constants as read from a Mac Catalyst process on macOS 27.3 (26C62),
 * and UIGraphicsBeginImageContext and UIRectFill as documented.  No display is needed.
 */
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }

        CHECK([UIApplicationDidReceiveMemoryWarningNotification isEqualToString:@"UIApplicationDidReceiveMemoryWarningNotification"]);
        CHECK([UIApplicationLaunchOptionsURLKey isEqualToString:@"UIApplicationLaunchOptionsURLKey"]);
        CHECK([UIApplicationOpenURLOptionsSourceApplicationKey isEqualToString:@"UIApplicationOpenURLOptionsSourceApplicationKey"]);
        CHECK([UIApplicationOpenSettingsURLString isEqualToString:@"app-settings:"]);
        CHECK([UIApplicationOpenNotificationSettingsURLString isEqualToString:@"app-settings:notifications"]);
        CHECK([UIScreenModeDidChangeNotification isEqualToString:@"UIScreenModeDidChangeNotification"]);
        CHECK([UIDeviceBatteryLevelDidChangeNotification isEqualToString:@"UIDeviceBatteryLevelDidChangeNotification"]);
        CHECK([UIKeyInputDelete isEqualToString:@"\b"] && [UIKeyInputUpArrow isEqualToString:@"UIKeyInputUpArrow"]);
        CHECK(UIViewNoIntrinsicMetric == -1);
        CHECK(CGSizeEqualToSize(UILayoutFittingCompressedSize, CGSizeZero));
        CHECK(CGSizeEqualToSize(UILayoutFittingExpandedSize, CGSizeMake(10000, 10000)));
        CHECK(UINavigationControllerHideShowBarDuration == (CGFloat)0.2);
        CHECK([UIPasteboardOptionLocalOnly isEqualToString:@"localOnly"]);
        CHECK([UIPasteboardOptionExpirationDate isEqualToString:@"expirationDate"]);
        CHECK([UIPasteboardTypeAutomatic isEqualToString:@"com.apple.uikit.type-automatic"]);
        NSArray *listString = @[@"public.utf8-plain-text", @"public.text"];
        CHECK([UIPasteboardTypeListString isEqualToArray:listString]);
        CHECK(CGSizeEqualToSize([[UIView alloc] init].intrinsicContentSize, CGSizeMake(UIViewNoIntrinsicMetric, UIViewNoIntrinsicMetric)));

        // UIGraphicsBeginImageContext: scale 1 and the requested size; UIRectFill paints the fill colour.
        UIGraphicsBeginImageContext(CGSizeMake(3, 2));
        [[UIColor blueColor] setFill];
        UIRectFill(CGRectMake(0, 0, 3, 2));
        UIImage *image = UIGraphicsGetImageFromCurrentImageContext();
        UIGraphicsEndImageContext();
        CHECK(image.scale == 1 && CGSizeEqualToSize(image.size, CGSizeMake(3, 2)));
        CHECK(UIGraphicsGetCurrentContext() == NULL);
        CGImageRef bitmap = image.CGImage;
        CFDataRef pixels = CGDataProviderCopyData(CGImageGetDataProvider(bitmap));
        const UInt8 *p = CFDataGetBytePtr(pixels);
        BOOL blue = CFDataGetLength(pixels) >= 4 && p[2] == 255 && p[0] == 0 && p[1] == 0;
        BOOL blueBGRA = CFDataGetLength(pixels) >= 4 && p[0] == 255 && p[1] == 0 && p[2] == 0;
        CFRelease(pixels);
        CHECK(blue || blueBGRA);

        puts("PASS UIKit constant values, UIGraphicsBeginImageContext and UIRectFill");
    }
    return 0;
}
