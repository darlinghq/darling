// CFLAGS: -framework AppKit -framework Foundation
/*
 * Contract checks for NSSplitViewItem properties added to the public API.
 * Build against AppKit and run under Darling.
 */
#import <AppKit/NSSplitViewItem.h>
#include <stdio.h>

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
        NSSplitViewItem *item = [[NSSplitViewItem alloc] init];
        CHECK(item != nil);
        CHECK(item.titlebarSeparatorStyle == NSTitlebarSeparatorStyleAutomatic);
        CHECK(!item.automaticallyAdjustsSafeAreaInsets);

        item.automaticallyAdjustsSafeAreaInsets = YES;
        CHECK(item.automaticallyAdjustsSafeAreaInsets);
        item.automaticallyAdjustsSafeAreaInsets = NO;
        CHECK(!item.automaticallyAdjustsSafeAreaInsets);

        item.titlebarSeparatorStyle = NSTitlebarSeparatorStyleNone;
        CHECK(item.titlebarSeparatorStyle == NSTitlebarSeparatorStyleNone);
        item.titlebarSeparatorStyle = NSTitlebarSeparatorStyleLine;
        CHECK(item.titlebarSeparatorStyle == NSTitlebarSeparatorStyleLine);
        item.titlebarSeparatorStyle = NSTitlebarSeparatorStyleShadow;
        CHECK(item.titlebarSeparatorStyle == NSTitlebarSeparatorStyleShadow);
        item.automaticallyAdjustsSafeAreaInsets = YES;

        NSData *archive = [NSKeyedArchiver archivedDataWithRootObject: item];
        NSSplitViewItem *decoded = [NSKeyedUnarchiver unarchiveObjectWithData: archive];
        CHECK(decoded != nil);
        CHECK(decoded.titlebarSeparatorStyle == NSTitlebarSeparatorStyleShadow);
        CHECK(decoded.automaticallyAdjustsSafeAreaInsets);

        // NSSplitViewItem's existing Xcode compatibility implementation
        // provides the NSAnimatablePropertyContainer animator proxy.
        id animator = [item animator];
        CHECK(animator != nil);
        [animator setTitlebarSeparatorStyle: NSTitlebarSeparatorStyleNone];
        CHECK(item.titlebarSeparatorStyle == NSTitlebarSeparatorStyleNone);

        [item release];
        if (failures)
            printf("FAIL: %d check(s)\n", failures);
        else
            printf("PASS\n");
        return failures ? 1 : 0;
    }
}
