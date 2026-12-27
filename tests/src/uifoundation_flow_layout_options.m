// CFLAGS: -framework Foundation -framework AppKit
//
// NSCollectionViewFlowLayout stores three private options: _setSingleColumnOrRow:,
// _setCollapsesSectionsToFirstItem: and _setRowAlignmentsOptions:. Only those
// names were seen at run time and their effect is unknown, so this checks that
// the values are kept and that no frame changes. The getters are Darling's own,
// so this is not a test of macOS.
//
// Prints PASS or FAIL lines, then ALL PASSED or FAILED n.
#import <AppKit/AppKit.h>
#include <stdio.h>

@interface NSCollectionViewFlowLayout (Options)
- (BOOL) _singleColumnOrRow;
- (void) _setSingleColumnOrRow: (BOOL) single;
- (BOOL) _collapsesSectionsToFirstItem;
- (void) _setCollapsesSectionsToFirstItem: (BOOL) collapses;
- (NSDictionary *) _rowAlignmentsOptions;
- (void) _setRowAlignmentsOptions: (NSDictionary *) options;
@end

static int failures;
static void expect(BOOL ok, const char *what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        failures++;
}

// Two sections, of four items and of one
@interface Source : NSObject <NSCollectionViewDataSource>
@end
@implementation Source
- (NSInteger) numberOfSectionsInCollectionView: (NSCollectionView *) view {
    return 2;
}
- (NSInteger) collectionView: (NSCollectionView *) view numberOfItemsInSection: (NSInteger) section {
    return section == 0 ? 4 : 1;
}
- (NSCollectionViewItem *) collectionView: (NSCollectionView *) view itemForRepresentedObjectAtIndexPath: (NSIndexPath *) path {
    return [view makeItemWithIdentifier: @"item" forIndexPath: path];
}
@end

@interface Item : NSCollectionViewItem
@end
@implementation Item
- (void) loadView {
    self.view = [[[NSView alloc] initWithFrame: NSMakeRect(0, 0, 1, 1)] autorelease];
}
@end

// The frames of all items and the content size, laid out afresh
static NSArray *frames(NSCollectionViewFlowLayout *layout)
{
    [layout invalidateLayout];
    [layout prepareLayout];
    NSMutableArray *result = [NSMutableArray array];
    for (NSInteger section = 0; section < 2; section++)
        for (NSInteger item = 0; item < (section == 0 ? 4 : 1); item++) {
            NSIndexPath *path = [NSIndexPath indexPathForItem: item inSection: section];
            [result addObject: NSStringFromRect([layout layoutAttributesForItemAtIndexPath: path].frame)];
        }
    [result addObject: NSStringFromSize(layout.collectionViewContentSize)];
    return result;
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    [NSApplication sharedApplication];
    NSCollectionViewFlowLayout *layout = [[[NSCollectionViewFlowLayout alloc] init] autorelease];
    if (![layout respondsToSelector: @selector(_setSingleColumnOrRow:)]
        || ![layout respondsToSelector: @selector(_setCollapsesSectionsToFirstItem:)]
        || ![layout respondsToSelector: @selector(_setRowAlignmentsOptions:)]) {
        printf("FAIL lacks a flow layout option setter\nFAILED 1\n");
        return 1;
    }
    layout.itemSize = NSMakeSize(80, 30);

    NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(0, 0, 300, 100)
                                                   styleMask: NSWindowStyleMaskBorderless
                                                     backing: NSBackingStoreBuffered
                                                       defer: NO];
    NSScrollView *scroll = [[[NSScrollView alloc] initWithFrame: NSMakeRect(0, 0, 300, 100)] autorelease];
    NSCollectionView *view = [[[NSCollectionView alloc] initWithFrame: NSMakeRect(0, 0, 300, 100)] autorelease];
    Source *source = [[Source alloc] init];
    view.collectionViewLayout = layout;
    [view registerClass: [Item class] forItemWithIdentifier: @"item"];
    view.dataSource = source;
    scroll.documentView = view;
    [window.contentView addSubview: scroll];
    [view reloadData];
    [window layoutIfNeeded];
    [view layoutSubtreeIfNeeded];

    NSArray *before = frames(layout);
    // The items share a row, so one item per line would change the frames
    expect(![[before objectAtIndex: 0] isEqual: [before objectAtIndex: 1]]
               && NSMinY(NSRectFromString([before objectAtIndex: 0])) == NSMinY(NSRectFromString([before objectAtIndex: 1])),
           "the first two items share a row");
    expect(![layout _singleColumnOrRow] && ![layout _collapsesSectionsToFirstItem] && [layout _rowAlignmentsOptions] == nil,
           "the options start off");

    [layout _setSingleColumnOrRow: YES];
    expect([layout _singleColumnOrRow] && ![layout _collapsesSectionsToFirstItem], "single column or row is stored");
    expect([frames(layout) isEqual: before], "single column or row changes no frame");
    [layout _setSingleColumnOrRow: NO];
    expect(![layout _singleColumnOrRow], "single column or row is off again");

    [layout _setCollapsesSectionsToFirstItem: YES];
    expect([layout _collapsesSectionsToFirstItem] && ![layout _singleColumnOrRow], "collapsing is stored");
    expect([frames(layout) isEqual: before], "collapsing changes no frame");
    [layout _setCollapsesSectionsToFirstItem: NO];
    expect(![layout _collapsesSectionsToFirstItem], "collapsing is off again");

    NSMutableDictionary *options = [NSMutableDictionary dictionaryWithObject: @1 forKey: @"key"];
    [layout _setRowAlignmentsOptions: options];
    [options removeAllObjects];
    expect([[layout _rowAlignmentsOptions] isEqual: @{@"key": @1}], "a copy of the row alignments is stored");
    expect([frames(layout) isEqual: before], "row alignments change no frame");
    [layout _setRowAlignmentsOptions: nil];
    expect([layout _rowAlignmentsOptions] == nil, "nil row alignments are stored");

    [window release];
    [source release];
    [pool release];
    if (failures)
        printf("FAILED %d\n", failures);
    else
        printf("ALL PASSED\n");
    return failures != 0;
}
