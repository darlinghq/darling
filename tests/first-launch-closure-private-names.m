// Copyright (C) 2026 Lubos Dolezel
//
// The names of the CarouselServices, GraphicsServices and Rapport private frameworks and of the AVFoundation
// QuickTime metadata constants resolve. RPErrorDomain and the AVFoundation values are black-box observations on
// macOS 26.7.3; the CarouselServices value, the GraphicsServices function and the RPIdentity methods are stubs
// (behaviour not established) and are only checked to exist.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); failures++; } } while (0)

static void *open_fw(const char *path)
{
    void *h = dlopen(path, RTLD_NOW);
    CHECK(h != NULL, "cannot load %s: %s", path, dlerror());
    return h;
}

static NSString *string_const(void *h, const char *name)
{
    void *p = h ? dlsym(h, name) : NULL;
    CHECK(p != NULL, "%s is not exported", name);
    return p ? *(NSString *const *)p : nil;
}

int main(void)
{
    @autoreleasepool {
        void *av = open_fw("/System/Library/Frameworks/AVFoundation.framework/AVFoundation");
        CHECK([string_const(av, "AVMetadataKeySpaceQuickTimeMetadata") isEqual:@"mdta"], "AVMetadataKeySpaceQuickTimeMetadata");
        CHECK([string_const(av, "AVMetadataQuickTimeMetadataKeyContentIdentifier") isEqual:@"com.apple.quicktime.content.identifier"], "ContentIdentifier key");
        CHECK([string_const(av, "AVAppleMakerNote_AssetIdentifier") isEqual:@"17"], "AVAppleMakerNote_AssetIdentifier");

        void *cs = open_fw("/System/Library/PrivateFrameworks/CarouselServices.framework/CarouselServices");
        CHECK(string_const(cs, "CSLSOpenApplicationOptionTerminateRunningProcess") != nil, "CSLS option key");

        void *gs = open_fw("/System/Library/PrivateFrameworks/GraphicsServices.framework/GraphicsServices");
        void (*setKeyboard)(int, int, int) = gs ? dlsym(gs, "GSEventSetHardwareKeyboardAttachedWithCountryCodeAndType") : NULL;
        CHECK(setKeyboard != NULL, "GSEventSetHardwareKeyboardAttachedWithCountryCodeAndType is not exported");
        if (setKeyboard) setKeyboard(1, 0, 0);

        void *rp = open_fw("/System/Library/PrivateFrameworks/Rapport.framework/Rapport");
        CHECK([string_const(rp, "RPErrorDomain") isEqual:@"RPErrorDomain"], "RPErrorDomain");
        Class identity = NSClassFromString(@"RPIdentity");
        CHECK(identity != Nil, "RPIdentity class");
        CHECK(identity && [[identity new] isKindOfClass:[NSObject class]], "RPIdentity is an NSObject");
    }
    if (failures) return 1;
    printf("PASS: first-launch-closure-private-names\n");
    return 0;
}
