// CFLAGS: -framework AppKit -framework AVKit
// The private AVKit timeline classes that programs link to: they load, with the superclasses seen on macOS.
#import <AVKit/AVKit.h>
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <stdio.h>

int main(void) {
    @autoreleasepool {
        const char *names[] = {"AVMediaTimelineControl", "AVTimeRangeMark", "AVTimeRangeMarkUIProxy"};
        Class supers[] = {[NSView class], [NSObject class], [NSObject class]};
        for (int i = 0; i < 3; i++) {
            Class found = objc_getClass(names[i]);
            if (!found || class_getSuperclass(found) != supers[i]) {
                fprintf(stderr, "FAIL: %s is missing or has another superclass\n", names[i]);
                return 1;
            }
        }
        // A program that only looks the classes up by name must still load the framework.
        (void)[AVPlayerView class];
    }
    puts("PASS");
    return 0;
}
