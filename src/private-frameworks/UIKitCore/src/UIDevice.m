/*
 * Copyright (c) 2011, The Iconfactory. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * 3. Neither the name of The Iconfactory nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE ICONFACTORY BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#import "UIKitPrivate.h"
#include <mach-o/loader.h>

extern uint32_t dyld_get_active_platform(void);
#import <UIKit/UIDevice.h>
#import <Foundation/NSProcessInfo.h>
#include <dispatch/dispatch.h>

NSNotificationName const UIDeviceOrientationDidChangeNotification = @"UIDeviceOrientationDidChangeNotification";
NSNotificationName const UIDeviceBatteryStateDidChangeNotification = @"UIDeviceBatteryStateDidChangeNotification";
NSNotificationName const UIDeviceBatteryLevelDidChangeNotification = @"UIDeviceBatteryLevelDidChangeNotification";
NSNotificationName const UIDeviceProximityStateDidChangeNotification = @"UIDeviceProximityStateDidChangeNotification";

@implementation UIDevice

+ (UIDevice *)currentDevice
{
    static UIDevice *device;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ device = [[UIDevice alloc] init]; });
    return device;
}

/*
 * name, model, localizedModel, systemName and userInterfaceIdiom describe the device an iOS or
 * Mac Catalyst process sees.  A Mac Catalyst process on macOS 26.7.3 answers "iPad", "iPad",
 * "iPad", "iPadOS" and, unless it is made for the Mac idiom, the Pad idiom, so the same values are returned here.  The documentation
 * says name is generic for callers without the user-assigned-name entitlement, which also keeps
 * the host name out of the answer.
 */
- (NSString *)name
{
    return @"iPad";
}

// The host operating system version as "major.minor": the patch component is not part of it
// (macOS 26.7.3 reports 26.7 to a Mac Catalyst process).
- (NSString *)systemVersion
{
    NSOperatingSystemVersion v = [[NSProcessInfo processInfo] operatingSystemVersion];
    return [NSString stringWithFormat:@"%ld.%ld", (long)v.majorVersion, (long)v.minorVersion];
}

- (NSString *)model
{
    return @"iPad";
}

// "_IPAD" also in an application with the Mac idiom, and for a nil key "(null)_IPAD" (observed on
// macOS 26.7.3).
+ (NSString *)modelSpecificLocalizedStringKeyForKey:(NSString *)key
{
    return [NSString stringWithFormat:@"%@_IPAD", key];
}

- (NSString *)localizedModel
{
    return @"iPad";
}

- (NSString *)systemName
{
    return @"iPadOS";
}

/* An application whose UIDeviceFamily holds 6 ("Optimize Interface for Mac") has the Mac idiom, whatever other
 * families it lists; any other Mac Catalyst process has the Pad idiom.  An iOS program never has the Mac idiom, which is for
 * Mac Catalyst alone (documentation of UIUserInterfaceIdiomMac).
 * GUESS: an iOS program made for the iPhone only gets the Pad idiom here for want of a device to ask. */
BOOL _UIKitHasMacIdiom(void)
{
    static BOOL mac;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        if (_UIKitIsIOS())
            return;
        id families = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"UIDeviceFamily"];
        for (id family in [families isKindOfClass:[NSArray class]] ? families : families != nil ? @[ families ] : @[])
            if ([family respondsToSelector:@selector(integerValue)] && [family integerValue] == 6)
                mac = YES;
    });
    return mac;
}

BOOL _UIKitIsIOS(void)
{
    uint32_t platform = dyld_get_active_platform();
    return platform == PLATFORM_IOS || platform == PLATFORM_IOSSIMULATOR;
}

- (UIUserInterfaceIdiom)userInterfaceIdiom
{
    return _UIKitHasMacIdiom() ? UIUserInterfaceIdiomMac : UIUserInterfaceIdiomPad;
}

// No orientation sensor exists, so the orientation is never determined.
- (UIDeviceOrientation)orientation
{
    return UIDeviceOrientationUnknown;
}

- (BOOL)isMultitaskingSupported
{
    return YES;
}

// Begin and end calls nest: generation is on while there are more begin than end calls, and an
// end call without a matching begin is ignored (observed on macOS 26.7.3 under Mac Catalyst).
- (BOOL)isGeneratingDeviceOrientationNotifications
{
    @synchronized(self) {
        return _uiOrientationGenerators > 0;
    }
}

- (void)beginGeneratingDeviceOrientationNotifications
{
    @synchronized(self) {
        _uiOrientationGenerators++;
    }
}

- (void)endGeneratingDeviceOrientationNotifications
{
    @synchronized(self) {
        if (_uiOrientationGenerators > 0)
            _uiOrientationGenerators--;
    }
}

@end
