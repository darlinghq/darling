// CFLAGS: -framework AppKit -lX11
/*
 * X11 AppKit fixed-size window contract.
 * Build inside Darling with:
 *   clang -fno-objc-arc -framework AppKit \
 *       tests/src/x11_fixed_window_size_contract.m \
 *       tests/src/x11_fixed_window_size_contract_x11.c -lX11 \
 *       -o /tmp/x11-fixed-size
 * Run with: /tmp/x11-fixed-size
 */
#import <AppKit/AppKit.h>
#include <stdio.h>

extern int DarlingX11ReadNormalHints(unsigned long window,
                                     int *hasMinAndMax,
                                     int *minWidth, int *minHeight,
                                     int *maxWidth, int *maxHeight);
extern void DarlingX11RequestResize(unsigned long window,
                                   unsigned int width,
                                   unsigned int height);

static int failures;
#define CHECK(condition) do { \
    if (!(condition)) { \
        printf("FAIL line %d: %s\n", __LINE__, #condition); \
        failures++; \
    } \
} while (0)

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        const NSSize fixedSize = NSMakeSize(320, 240);
        NSWindow *window = [[NSWindow alloc]
                initWithContentRect:NSMakeRect(50, 50,
                                               fixedSize.width, fixedSize.height)
                          styleMask:(NSWindowStyleMaskTitled |
                                     NSWindowStyleMaskResizable)
                            backing:NSBackingStoreBuffered
                              defer:NO];
        [window setMinSize:fixedSize];
        [window setMaxSize:fixedSize];
        [window orderFront:nil];

        unsigned long xid = (unsigned long)[window windowNumber];
        int hasMinAndMax = 0;
        int minWidth = 0, minHeight = 0, maxWidth = 0, maxHeight = 0;
        CHECK(DarlingX11ReadNormalHints(xid, &hasMinAndMax,
                                        &minWidth, &minHeight,
                                        &maxWidth, &maxHeight));
        CHECK(hasMinAndMax);
        CHECK(minWidth == fixedSize.width);
        CHECK(minHeight == fixedSize.height);
        CHECK(maxWidth == fixedSize.width);
        CHECK(maxHeight == fixedSize.height);

        // The window manager receives this ConfigureRequest and applies the
        // advertised fixed size when honoring ICCCM WM_NORMAL_HINTS.
        DarlingX11RequestResize(xid, fixedSize.width + 60, fixedSize.height + 30);
        [[NSRunLoop currentRunLoop]
                runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
        CHECK(NSEqualSizes([window frame].size, fixedSize));

        [window close];
        [window release];
        if (failures)
            printf("FAIL: %d check(s)\n", failures);
        else
            printf("PASS\n");
        return failures ? 1 : 0;
    }
}
