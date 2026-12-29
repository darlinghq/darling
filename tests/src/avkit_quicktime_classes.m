// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework AVKit
// Observed via clean-room black-box probe (in6-probe8-20261226, p-avkit) on macOS 26.
#import <AVKit/AVKit.h>
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int check_chain(const char *name, Class cls, const char *const *expected, size_t n)
{
    if (!cls) {
        fprintf(stderr, "FAIL: %s class missing\n", name);
        return 1;
    }
    Class cur = cls;
    for (size_t i = 0; i < n; i++) {
        if (!cur) {
            fprintf(stderr, "FAIL: %s chain ended early at index %zu (expected %s)\n", name, i, expected[i]);
            return 1;
        }
        const char *got = class_getName(cur);
        if (strcmp(got, expected[i]) != 0) {
            fprintf(stderr, "FAIL: %s chain[%zu] expected %s, got %s\n", name, i, expected[i], got);
            return 1;
        }
        cur = class_getSuperclass(cur);
    }
    if (cur != Nil) {
        fprintf(stderr, "FAIL: %s chain continued past %s to %s\n", name, expected[n - 1], class_getName(cur));
        return 1;
    }
    return 0;
}

static int check_proto(const char *name, Class cls, Protocol *proto, int expected)
{
    if (!cls || !proto) {
        fprintf(stderr, "FAIL: %s check_proto received NULL class or protocol\n", name);
        return 1;
    }
    int got = class_conformsToProtocol(cls, proto) ? 1 : 0;
    if (got != expected) {
        fprintf(stderr, "FAIL: %s conformsTo %s expected %d, got %d\n",
                name, protocol_getName(proto), expected, got);
        return 1;
    }
    return 0;
}

int main(void)
{
    @autoreleasepool {
        int fails = 0;

        Class cIdent = NSClassFromString(@"AVAssetIdentifier");
        Class cTime = NSClassFromString(@"AVTimecode");
        Class cVolView = NSClassFromString(@"AVVolumeControlView");
        Class cVolSlider = NSClassFromString(@"AVVolumeControlSlider");

        if (cIdent != [AVAssetIdentifier class] || cTime != [AVTimecode class] ||
            cVolView != [AVVolumeControlView class] || cVolSlider != [AVVolumeControlSlider class]) {
            fprintf(stderr, "FAIL: NSClassFromString mismatch against direct class refs\n");
            fails++;
        }

        const char *const chain_ident[] = { "AVAssetIdentifier", "NSObject" };
        const char *const chain_time[] = { "AVTimecode", "NSObject" };
        const char *const chain_vol_view[] = { "AVVolumeControlView", "NSView", "NSResponder", "NSObject" };
        const char *const chain_vol_slider[] = { "AVVolumeControlSlider", "AVVolumeControlView", "NSView", "NSResponder", "NSObject" };

        fails += check_chain("AVAssetIdentifier", cIdent, chain_ident, 2);
        fails += check_chain("AVTimecode", cTime, chain_time, 2);
        fails += check_chain("AVVolumeControlView", cVolView, chain_vol_view, 4);
        fails += check_chain("AVVolumeControlSlider", cVolSlider, chain_vol_slider, 5);

        Protocol *pCopying = @protocol(NSCopying);
        Protocol *pSecure = @protocol(NSSecureCoding);
        fails += check_proto("AVAssetIdentifier", cIdent, pCopying, 1);
        fails += check_proto("AVAssetIdentifier", cIdent, pSecure, 0);
        fails += check_proto("AVTimecode", cTime, pCopying, 0);
        fails += check_proto("AVTimecode", cTime, pSecure, 0);
        fails += check_proto("AVVolumeControlSlider", cVolSlider, pCopying, 0);
        fails += check_proto("AVVolumeControlSlider", cVolSlider, pSecure, 0);

        id a = [[AVAssetIdentifier alloc] init];
        id b = [a copy];
        if (!a || !b || ![b isKindOfClass:[AVAssetIdentifier class]]) {
            fprintf(stderr, "FAIL: AVAssetIdentifier copy failed (a=%p b=%p)\n", a, b);
            fails++;
        }
        [b release];
        [a release];

        if (fails)
            return 1;
        printf("PASS: avkit-quicktime-classes\n");
        return 0;
    }
}
