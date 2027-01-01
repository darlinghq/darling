// CFLAGS: -framework Foundation -framework AppKit
// The macOS PhotosUI framework loads from its documented path, and PHLivePhotoView is an NSView that
// keeps the properties it is given.
#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void) {
    @autoreleasepool {
        if (!dlopen("/System/Library/Frameworks/PhotosUI.framework/PhotosUI", RTLD_NOW)) {
            printf("FAIL: %s\n", dlerror());
            return 1;
        }
        Class cls = NSClassFromString(@"PHLivePhotoView");
        if (![cls isSubclassOfClass: [NSView class]]) {
            printf("FAIL: no PHLivePhotoView view class\n");
            return 1;
        }
        NSView *view = [[[cls alloc] initWithFrame: NSMakeRect(0, 0, 10, 10)] autorelease];
        [view setValue: @YES forKey: @"muted"];
        if (![[view valueForKey: @"muted"] boolValue] || [view valueForKey: @"livePhoto"] != nil) {
            printf("FAIL: properties\n");
            return 1;
        }
        printf("OK\n");
        return 0;
    }
}
