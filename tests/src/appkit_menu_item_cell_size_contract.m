/*
 * NSMenuItemCell sizing contract.
 * Build inside Darling with:
 *   clang -fno-objc-arc -framework AppKit \
 *       tests/src/appkit_menu_item_cell_size_contract.m \
 *       -o /tmp/menu-item-cell-size
 * Run with: /tmp/menu-item-cell-size
 */
#import <AppKit/NSMenuItemCell+XcodeAdditions.h>
#import <AppKit/NSMenuItem.h>
#import <AppKit/NSApplication.h>
#include <stdio.h>

static int failures;
#define CHECK(condition) do { \
    if (!(condition)) { \
        printf("FAIL line %d: %s\n", __LINE__, #condition); \
        failures++; \
    } \
} while (0)

@interface CountingMenuItemCell : NSMenuItemCell {
@public
    NSUInteger _sizeCalculationCount;
}
@end

@implementation CountingMenuItemCell
- (void) calcSize {
    _sizeCalculationCount++;
    [super calcSize];
}
@end

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:@"A"
                                                     action:NULL
                                              keyEquivalent:@"a"];
        CountingMenuItemCell *cell = [[CountingMenuItemCell alloc] init];
        cell.menuItem = item;

        CHECK([cell needsSizing]);
        CHECK([cell needsDisplay]);
        [cell calcSize];
        CHECK(cell->_sizeCalculationCount == 1);
        CHECK(![cell needsSizing]);

        // With needsSizing clear, reading cellSize leaves the cached sizing
        // state unchanged and does not request another calculation.
        (void)[cell cellSize];
        CHECK(cell->_sizeCalculationCount == 1);
        CHECK(![cell needsSizing]);

        [item setTitle:@"A substantially longer menu command"];
        [cell setNeedsSizing:YES];
        CHECK([cell needsSizing]);
        [cell calcSize];
        CHECK(cell->_sizeCalculationCount == 2);
        CHECK(![cell needsSizing]);

        [cell release];
        [item release];
        if (failures)
            printf("FAIL: %d check(s)\n", failures);
        else
            printf("PASS\n");
        return failures ? 1 : 0;
    }
}
