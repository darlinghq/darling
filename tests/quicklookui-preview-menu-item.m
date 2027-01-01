// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: QuickLookUI defines QLPreviewMenuItem, the menu item WebKit's views look up when they close (immediate
// actions). Same results on macOS 10.14.4 (x86_64): the class is in QuickLookUI and is an NSMenuItem subclass; it has
// a delegate and a preview style, which a new item has as nil and 0, and -close, which an item that shows nothing
// takes without complaint. The framework is opened by the path in the Quartz umbrella, as WebKit opens it (on macOS
// 10.14 that is where it is; elsewhere dyld's fallback framework search finds it). No ARC.
#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } } while (0)

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    void *library = dlopen("/System/Library/Frameworks/Quartz.framework/Frameworks/QuickLookUI.framework/QuickLookUI", RTLD_NOW);
    CHECK(library != NULL);

    Class itemClass = objc_getClass("QLPreviewMenuItem");
    CHECK(itemClass != Nil);
    if (itemClass == Nil) {
        printf("FAIL: %d\n", failures);
        return 1;
    }
    Dl_info info;
    CHECK(dladdr((void *)itemClass, &info) != 0 && strstr(info.dli_fname, "QuickLookUI") != NULL);
    CHECK(class_getSuperclass(itemClass) == [NSMenuItem class]);
    CHECK([itemClass instancesRespondToSelector:@selector(delegate)]);
    CHECK([itemClass instancesRespondToSelector:@selector(setDelegate:)]);
    CHECK([itemClass instancesRespondToSelector:@selector(previewStyle)]);
    CHECK([itemClass instancesRespondToSelector:@selector(setPreviewStyle:)]);
    CHECK([itemClass instancesRespondToSelector:@selector(close)]);

    id item = [[itemClass alloc] init];
    CHECK(item != nil);
    CHECK([item valueForKey:@"delegate"] == nil);
    CHECK([[item valueForKey:@"previewStyle"] integerValue] == 0);
    [item setValue:[NSNumber numberWithInteger:1] forKey:@"previewStyle"];
    CHECK([[item valueForKey:@"previewStyle"] integerValue] == 1);
    NSObject *delegate = [[NSObject alloc] init];
    [item setValue:delegate forKey:@"delegate"];
    CHECK([item valueForKey:@"delegate"] == delegate);
    [item setValue:nil forKey:@"delegate"];
    [delegate release];
    [item performSelector:@selector(close)];
    [item release];

    [pool release];
    printf(failures == 0 ? "PASS\n" : "FAIL: %d\n", failures);
    return failures != 0;
}
