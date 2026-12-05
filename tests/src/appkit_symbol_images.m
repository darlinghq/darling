// CFLAGS: -framework AppKit
// AppKit's named-symbol APIs return nil when no matching system or
// bundle-owned image is available. Bundle lookup continues through
// NSBundle's imageForResource: path, which also checks the asset catalog.
#import <AppKit/AppKit.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        int failures = 0;
        NSString *missing = @"codex.symbol-that-does-not-exist";

        if ([NSImage imageWithSystemSymbolName:missing
                      accessibilityDescription:nil] != nil) {
            puts("FAIL missing system symbol should return nil");
            failures++;
        }
        if ([NSImage imageWithSymbolName:missing
                                  bundle:[NSBundle mainBundle]
                           variableValue:0.5] != nil) {
            puts("FAIL missing bundle symbol should return nil");
            failures++;
        }
        if ([NSImage imageWithSymbolName:nil
                                  bundle:[NSBundle mainBundle]
                           variableValue:0.5] != nil) {
            puts("FAIL nil symbol name should return nil");
            failures++;
        }

        puts(failures == 0 ? "PASS" : "FAIL");
        return failures == 0 ? 0 : 1;
    }
}
