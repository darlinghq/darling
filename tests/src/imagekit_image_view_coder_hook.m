// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK test (black-box observation on macOS 26.7.3): IKImageView has a method _didInitWithCoder of its own,
// which Interface Builder replaces, and decoding an IKImageView from a keyed archive does not send it.
// No window. Prints PASS and exits 0.
#import <AppKit/AppKit.h>
#import <Quartz/Quartz.h>
#import <objc/runtime.h>
#include <stdio.h>

static int calls;

static void count(id self, SEL _cmd) {
    calls++;
}

int main(void) {
    @autoreleasepool {
        SEL hook = NSSelectorFromString(@"_didInitWithCoder");
        if (![IKImageView instancesRespondToSelector: hook] || [NSView instancesRespondToSelector: hook]) {
            printf("FAIL IKImageView has no hook of its own\n");
            return 1;
        }
        method_setImplementation(class_getInstanceMethod([IKImageView class], hook), (IMP) count);

        IKImageView *view = [[IKImageView alloc] initWithFrame: NSMakeRect(0, 0, 50, 50)];
        NSData *data = [NSKeyedArchiver archivedDataWithRootObject: view];
        id decoded = [NSKeyedUnarchiver unarchiveObjectWithData: data];
        if (![decoded isKindOfClass: [IKImageView class]] || calls != 0) {
            printf("FAIL decoded %d, hook calls %d\n", decoded != nil, calls);
            return 1;
        }
        printf("PASS\n");
    }
    return 0;
}
