// CFLAGS: -framework Foundation -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// NSCollectionViewFlowLayout (UIFoundation, re-exported by AppKit): where it
// places items, the content size, the elements in a rect, when a bounds change
// invalidates it, and the drop targets and inter-item gaps it reports. The
// collection view is the document view of a scroll view in a window, as
// applications use it. The documentation gives the spacings only as minimums;
// every frame here was observed on macOS 26.7.3 and 10.14.4 (both x86_64,
// tests/collection-view.md), and the program passes unchanged on both.
//
// Prints PASS or FAIL lines, then ALL PASSED or FAILED n.
#import <AppKit/AppKit.h>
#include <stdarg.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *format, ...) __attribute__((format(printf, 2, 3)));
static void expect(BOOL ok, const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    printf("%s ", ok ? "PASS" : "FAIL");
    vprintf(format, ap);
    printf("\n");
    va_end(ap);
    if (!ok)
        failures++;
}

// Item counts per section and, optionally, per-item sizes (cycled) from the flow layout delegate
@interface Source : NSObject <NSCollectionViewDataSource, NSCollectionViewDelegateFlowLayout> {
@public
    NSArray *counts;
    NSArray *sizes;
}
@end

@implementation Source
- (void) dealloc {
    [counts release];
    [sizes release];
    [super dealloc];
}
- (NSInteger) numberOfSectionsInCollectionView: (NSCollectionView *) view {
    return [counts count];
}
- (NSInteger) collectionView: (NSCollectionView *) view numberOfItemsInSection: (NSInteger) section {
    return [[counts objectAtIndex: section] integerValue];
}
- (NSCollectionViewItem *) collectionView: (NSCollectionView *) view itemForRepresentedObjectAtIndexPath: (NSIndexPath *) path {
    return [view makeItemWithIdentifier: @"item" forIndexPath: path];
}
- (NSSize) collectionView: (NSCollectionView *) view layout: (NSCollectionViewLayout *) layout
    sizeForItemAtIndexPath: (NSIndexPath *) path
{
    return [[sizes objectAtIndex: path.item % [sizes count]] sizeValue];
}
@end

@interface Item : NSCollectionViewItem
@end
@implementation Item
- (void) loadView {
    self.view = [[[NSView alloc] initWithFrame: NSMakeRect(0, 0, 1, 1)] autorelease];
}
@end

static NSMutableArray *keep; // windows and data sources stay alive until the end

static NSCollectionView *makeView(NSSize size, NSCollectionViewFlowLayout *layout, NSArray *counts, NSArray *sizes)
{
    NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(0, 0, size.width, size.height)
                                                   styleMask: NSWindowStyleMaskBorderless
                                                     backing: NSBackingStoreBuffered
                                                       defer: NO];
    NSScrollView *scroll = [[[NSScrollView alloc] initWithFrame: NSMakeRect(0, 0, size.width, size.height)] autorelease];
    NSCollectionView *view = [[[NSCollectionView alloc] initWithFrame: NSMakeRect(0, 0, size.width, size.height)] autorelease];
    Source *source = [[[Source alloc] init] autorelease];
    source->counts = [counts retain];
    source->sizes = [sizes retain];
    view.collectionViewLayout = layout;
    [view registerClass: [Item class] forItemWithIdentifier: @"item"];
    view.dataSource = source;
    if (sizes != nil)
        view.delegate = source;
    scroll.documentView = view;
    [window.contentView addSubview: scroll];
    [keep addObject: window];
    [keep addObject: source];
    [window release];
    [view reloadData];
    [window layoutIfNeeded];
    [window display];
    [view layoutSubtreeIfNeeded];
    [layout prepareLayout];
    return view;
}

static NSCollectionViewFlowLayout *flow(CGFloat width, CGFloat height, NSEdgeInsets inset)
{
    NSCollectionViewFlowLayout *layout = [[[NSCollectionViewFlowLayout alloc] init] autorelease];
    layout.itemSize = NSMakeSize(width, height);
    layout.sectionInset = inset;
    return layout;
}

static NSValue *size(CGFloat width, CGFloat height)
{
    return [NSValue valueWithSize: NSMakeSize(width, height)];
}

// expected: {section, item, x, y, width, height} per item, in order
static void checkFrames(const char *name, NSCollectionView *view, const double (*expected)[6], int count, NSSize content)
{
    NSCollectionViewLayout *layout = view.collectionViewLayout;
    for (int i = 0; i < count; i++) {
        NSIndexPath *path = [NSIndexPath indexPathForItem: (NSInteger) expected[i][1] inSection: (NSInteger) expected[i][0]];
        NSRect want = NSMakeRect(expected[i][2], expected[i][3], expected[i][4], expected[i][5]);
        NSRect got = [layout layoutAttributesForItemAtIndexPath: path].frame;
        expect(NSEqualRects(got, want), "%s: item %ld/%ld at %s (want %s)", name, (long) path.section, (long) path.item,
               [NSStringFromRect(got) UTF8String], [NSStringFromRect(want) UTF8String]);
    }
    expect(NSEqualSizes(layout.collectionViewContentSize, content), "%s: content size %s (want %s)", name,
           [NSStringFromSize(layout.collectionViewContentSize) UTF8String], [NSStringFromSize(content) UTF8String]);
}

static void test_row_distribution(void)
{
    NSEdgeInsets none = NSEdgeInsetsZero;
    // Full rows are justified: the first item at the left, the last at the right, equal gaps between
    {
        const double e[][6] = {{0, 0, 0, 0, 80, 30}, {0, 1, 120, 0, 80, 30}, {0, 2, 0, 40, 80, 30},
            {0, 3, 120, 40, 80, 30}, {0, 4, 0, 80, 80, 30}};
        checkFrames("200 wide", makeView(NSMakeSize(200, 100), flow(80, 30, none), @[@5], nil), e, 5, NSMakeSize(200, 110));
    }
    // Items of one size: the last row keeps the columns of the full rows
    {
        const double e[][6] = {{0, 0, 0, 0, 80, 30}, {0, 1, 110, 0, 80, 30}, {0, 2, 220, 0, 80, 30},
            {0, 3, 0, 40, 80, 30}, {0, 4, 110, 40, 80, 30}};
        checkFrames("300 wide", makeView(NSMakeSize(300, 100), flow(80, 30, none), @[@5], nil), e, 5, NSMakeSize(300, 70));
    }
    {
        const double e[][6] = {{0, 0, 0, 0, 80, 30}, {0, 1, 170, 0, 80, 30}, {0, 2, 0, 40, 80, 30},
            {0, 3, 170, 40, 80, 30}, {0, 4, 0, 80, 80, 30}};
        checkFrames("250 wide", makeView(NSMakeSize(250, 100), flow(80, 30, none), @[@5], nil), e, 5, NSMakeSize(250, 110));
    }
    // Fewer items than columns: still on the columns
    {
        const double e[][6] = {{0, 0, 0, 0, 80, 30}, {0, 1, 110, 0, 80, 30}};
        checkFrames("fewer than the columns", makeView(NSMakeSize(300, 100), flow(80, 30, none), @[@2], nil), e, 2,
                    NSMakeSize(300, 30));
    }
    // One column: centered
    {
        const double e[][6] = {{0, 0, -25, 0, 250, 30}, {0, 1, -25, 40, 250, 30}};
        checkFrames("item wider than the view", makeView(NSMakeSize(200, 100), flow(250, 30, none), @[@2], nil), e, 2,
                    NSMakeSize(200, 70));
    }
    // A single column that fits: centered too
    {
        const double e[][6] = {{0, 0, 20, 0, 80, 30}, {0, 2, 20, 80, 80, 30}, {1, 0, 20, 110, 80, 30}};
        checkFrames("one column", makeView(NSMakeSize(120, 100), flow(80, 30, none), @[@3, @1], nil), e, 3,
                    NSMakeSize(120, 140));
    }
    // Default 50x50 items
    {
        const double e[][6] = {{0, 0, 0, 0, 50, 50}, {0, 1, 75, 0, 50, 50}, {0, 2, 150, 0, 50, 50}, {0, 3, 0, 60, 50, 50}};
        NSCollectionViewFlowLayout *layout = [[[NSCollectionViewFlowLayout alloc] init] autorelease];
        checkFrames("default item size", makeView(NSMakeSize(200, 100), layout, @[@4], nil), e, 4, NSMakeSize(200, 110));
    }
    // Spacings other than the defaults
    {
        NSCollectionViewFlowLayout *layout = flow(80, 30, none);
        layout.minimumInteritemSpacing = 20;
        layout.minimumLineSpacing = 5;
        const double e[][6] = {{0, 0, 0, 0, 80, 30}, {0, 1, 110, 0, 80, 30}, {0, 2, 220, 0, 80, 30},
            {0, 3, 0, 35, 80, 30}, {0, 4, 110, 35, 80, 30}};
        checkFrames("spacing 20 and 5", makeView(NSMakeSize(300, 100), layout, @[@5], nil), e, 5, NSMakeSize(300, 65));
    }
    checkFrames("empty", makeView(NSMakeSize(200, 100), flow(80, 30, none), @[@0], nil), NULL, 0, NSMakeSize(200, 0));
}

static void test_section_insets(void)
{
    const double e[][6] = {{0, 0, 10, 5, 80, 30}, {0, 1, 110, 5, 80, 30}, {0, 2, 10, 45, 80, 30}};
    checkFrames("insets", makeView(NSMakeSize(200, 100), flow(80, 30, NSEdgeInsetsMake(5, 10, 5, 10)), @[@3], nil), e, 3,
                NSMakeSize(200, 80));
}

static void test_two_sections(void)
{
    // No line spacing between sections
    {
        const double e[][6] = {{0, 0, 0, 0, 80, 30}, {0, 1, 120, 0, 80, 30}, {0, 2, 0, 40, 80, 30},
            {1, 0, 0, 70, 80, 30}, {1, 1, 120, 70, 80, 30}};
        checkFrames("two sections", makeView(NSMakeSize(200, 100), flow(80, 30, NSEdgeInsetsZero), @[@3, @2], nil), e, 5,
                    NSMakeSize(200, 100));
    }
    {
        const double e[][6] = {{0, 0, 10, 5, 80, 30}, {0, 1, 110, 5, 80, 30}, {0, 2, 10, 45, 80, 30},
            {1, 0, 10, 85, 80, 30}, {1, 1, 110, 85, 80, 30}};
        checkFrames("two sections with insets",
                    makeView(NSMakeSize(200, 100), flow(80, 30, NSEdgeInsetsMake(5, 10, 5, 10)), @[@3, @2], nil), e, 5,
                    NSMakeSize(200, 120));
    }
    {
        const double e[][6] = {{0, 2, 220, 0, 80, 30}, {1, 0, 0, 30, 80, 30}};
        checkFrames("a second section of one item",
                    makeView(NSMakeSize(300, 100), flow(80, 30, NSEdgeInsetsZero), @[@3, @1], nil), e, 2, NSMakeSize(300, 60));
    }
}

static void test_delegate_item_sizes(void)
{
    NSEdgeInsets none = NSEdgeInsetsZero;
    // A row is as tall as its tallest item, the others centered in it; mixed sizes pack the last row to the left
    {
        const double e[][6] = {{0, 0, 0, 10, 80, 30}, {0, 1, 120, 0, 80, 50}, {0, 2, 0, 70, 80, 20}, {0, 3, 90, 60, 80, 40}};
        checkFrames("delegate heights", makeView(NSMakeSize(200, 100), flow(80, 30, none), @[@4],
                    @[size(80, 30), size(80, 50), size(80, 20), size(80, 40)]), e, 4, NSMakeSize(200, 100));
    }
    {
        const double e[][6] = {{0, 0, 0, 0, 60, 30}, {0, 1, 70, 0, 100, 30}, {0, 2, 180, 0, 40, 30}};
        checkFrames("delegate widths, one row", makeView(NSMakeSize(250, 100), flow(80, 30, none), @[@3],
                    @[size(60, 30), size(100, 30), size(40, 30)]), e, 3, NSMakeSize(250, 30));
    }
    // A row of one item that isn't the last is centered
    {
        const double e[][6] = {{0, 0, 50, 0, 150, 30}, {0, 1, 0, 40, 150, 30}, {0, 2, 190, 40, 60, 30}, {0, 3, 0, 80, 60, 30}};
        checkFrames("delegate widths 150, 150, 60, 60", makeView(NSMakeSize(250, 100), flow(80, 30, none), @[@4],
                    @[size(150, 30), size(150, 30), size(60, 30), size(60, 30)]), e, 4, NSMakeSize(250, 110));
    }
    {
        const double e[][6] = {{0, 0, 0, 0, 100, 30}, {0, 1, 190, 0, 60, 30}, {0, 2, 0, 40, 100, 30},
            {0, 3, 150, 40, 100, 30}, {0, 4, 0, 80, 60, 30}};
        checkFrames("delegate widths 100, 60, 100", makeView(NSMakeSize(250, 100), flow(80, 30, none), @[@5],
                    @[size(100, 30), size(60, 30), size(100, 30)]), e, 5, NSMakeSize(250, 110));
    }
    // The delegate giving every item one size is the same as itemSize: the last row keeps the columns
    {
        const double e[][6] = {{0, 0, 0, 0, 60, 30}, {0, 1, 95, 0, 60, 30}, {0, 2, 190, 0, 60, 30},
            {0, 3, 0, 40, 60, 30}, {0, 4, 95, 40, 60, 30}};
        checkFrames("delegate one size", makeView(NSMakeSize(250, 100), flow(80, 30, none), @[@5], @[size(60, 30)]), e, 5,
                    NSMakeSize(250, 70));
    }
}

static void test_horizontal_direction(void)
{
    NSCollectionViewFlowLayout *layout = flow(80, 30, NSEdgeInsetsZero);
    layout.scrollDirection = NSCollectionViewScrollDirectionHorizontal;
    expect(layout.scrollDirection == NSCollectionViewScrollDirectionHorizontal, "the scroll direction is kept");
    const double e[][6] = {{0, 0, 0, 0, 80, 30}, {0, 1, 0, 70, 80, 30}, {0, 2, 90, 0, 80, 30},
        {0, 3, 90, 70, 80, 30}, {0, 4, 180, 0, 80, 30}};
    checkFrames("horizontal", makeView(NSMakeSize(200, 100), layout, @[@5], nil), e, 5, NSMakeSize(260, 100));
}

static NSString *paths(NSArray *attributes)
{
    NSMutableArray *names = [NSMutableArray array];
    for (NSCollectionViewLayoutAttributes *a in attributes)
        [names addObject: [NSString stringWithFormat: @"%ld/%ld", (long) a.indexPath.section, (long) a.indexPath.item]];
    [names sortUsingSelector: @selector(compare:)];
    return [names componentsJoinedByString: @" "];
}

static void test_elements_in_rect(void)
{
    NSCollectionView *view = makeView(NSMakeSize(250, 100), flow(80, 30, NSEdgeInsetsZero), @[@5], nil);
    NSCollectionViewLayout *layout = view.collectionViewLayout;
    NSString *got = paths([layout layoutAttributesForElementsInRect: NSMakeRect(0, 35, 250, 10)]);
    expect([got isEqual: @"0/2 0/3"], "elements in the second row's band: %s", [got UTF8String]);
    got = paths([layout layoutAttributesForElementsInRect: NSMakeRect(100, 0, 50, 200)]);
    expect([got isEqual: @""], "elements in the column gap: '%s'", [got UTF8String]);
    got = paths([layout layoutAttributesForElementsInRect: NSMakeRect(0, 0, 250, 200)]);
    expect([got isEqual: @"0/0 0/1 0/2 0/3 0/4"], "elements in the whole content: %s", [got UTF8String]);
}

static void test_cross_axis_change_invalidates(void)
{
    // The view is 250 wide and 110 high (its content); a vertical flow depends only on the width and the x origin.
    // Asked first, macOS 26.7.3 answers YES for any rect, so the first question is one whose answer is YES anyway.
    NSCollectionView *view = makeView(NSMakeSize(250, 100), flow(80, 30, NSEdgeInsetsZero), @[@5], nil);
    NSCollectionViewLayout *layout = view.collectionViewLayout;
    expect([layout shouldInvalidateLayoutForBoundsChange: NSMakeRect(0, 0, 300, 110)], "a new width invalidates");
    expect(![layout shouldInvalidateLayoutForBoundsChange: NSMakeRect(0, 10, 250, 110)], "scrolling does not invalidate");
    expect(![layout shouldInvalidateLayoutForBoundsChange: NSMakeRect(0, 10, 250, 100)], "scrolling and a new height don't");
    expect(![layout shouldInvalidateLayoutForBoundsChange: NSMakeRect(0, 0, 250, 500)], "a new height does not invalidate");
    expect([layout shouldInvalidateLayoutForBoundsChange: NSMakeRect(5, 0, 250, 110)], "a new x origin invalidates");
}

static void checkTarget(NSCollectionViewLayout *layout, NSPoint point, NSCollectionElementCategory category, NSInteger item,
                        NSRect frame, BOOL checkFrame)
{
    NSCollectionViewLayoutAttributes *a = [layout layoutAttributesForDropTargetAtPoint: point];
    expect(a != nil && a.representedElementCategory == category && a.indexPath.section == 0 && a.indexPath.item == item
               && (!checkFrame || NSEqualRects(a.frame, frame)),
           "drop target at %s: category %ld, item %ld, frame %s", [NSStringFromPoint(point) UTF8String],
           (long) a.representedElementCategory, (long) a.indexPath.item, [NSStringFromRect(a.frame) UTF8String]);
}

static void test_drop_target_on_item_and_in_gap(void)
{
    NSCollectionView *view = makeView(NSMakeSize(250, 100), flow(80, 30, NSEdgeInsetsZero), @[@5], nil);
    NSCollectionViewLayout *layout = view.collectionViewLayout;
    NSCollectionElementCategory item = NSCollectionElementCategoryItem, gap = NSCollectionElementCategoryInterItemGap;
    checkTarget(layout, NSMakePoint(10, 10), item, 0, NSMakeRect(0, 0, 80, 30), YES);
    checkTarget(layout, NSMakePoint(5, 95), item, 4, NSMakeRect(0, 80, 80, 30), YES);
    // Between two items of a row: the gap before the second, from one item to the other
    checkTarget(layout, NSMakePoint(85, 10), gap, 1, NSMakeRect(80, 0, 90, 30), YES);
    checkTarget(layout, NSMakePoint(100, 15), gap, 1, NSMakeRect(80, 0, 90, 30), YES);
    // Between rows: the gap before the first item of the next row
    checkTarget(layout, NSMakePoint(10, 35), gap, 2, NSZeroRect, NO);
    checkTarget(layout, NSMakePoint(200, 75), gap, 4, NSZeroRect, NO);

    // Gap attributes: before an item that starts a row they lie left of it, one interitem spacing wide; after the last
    // item, right of it
    const double e[][4] = {{-10, 0, 10, 30}, {80, 0, 90, 30}, {-10, 40, 10, 30}, {80, 40, 90, 30}, {-10, 80, 10, 30},
        {80, 80, 10, 30}};
    for (int i = 0; i <= 5; i++) {
        NSCollectionViewLayoutAttributes *a =
            [layout layoutAttributesForInterItemGapBeforeIndexPath: [NSIndexPath indexPathForItem: i inSection: 0]];
        NSRect want = NSMakeRect(e[i][0], e[i][1], e[i][2], e[i][3]);
        expect(a.representedElementCategory == gap && NSEqualRects(a.frame, want), "gap before item %d: %s (want %s)", i,
               [NSStringFromRect(a.frame) UTF8String], [NSStringFromRect(want) UTF8String]);
    }
}

// An empty section takes drops too: the drop target in a view whose sections are all empty is the gap before the
// first section's first item, and the gap before an empty section's first item is one item, at the section's top
// inset and the leading edge (observed on macOS 26.7.3 and 10.14.4; the hosts also give that frame, with the item
// category, for any later index of the empty section, which is not pinned)
static void test_drop_target_in_empty_sections(void)
{
    NSEdgeInsets inset = NSEdgeInsetsMake(5, 7, 5, 7);
    NSCollectionView *view = makeView(NSMakeSize(300, 300), flow(80, 30, inset), @[@0], nil);
    NSCollectionViewLayout *layout = view.collectionViewLayout;
    NSCollectionElementCategory gap = NSCollectionElementCategoryInterItemGap;
    checkTarget(layout, NSMakePoint(150, 150), gap, 0, NSZeroRect, NO);
    checkTarget(layout, NSMakePoint(10, 10), gap, 0, NSZeroRect, NO);
    NSCollectionViewLayoutAttributes *a =
        [layout layoutAttributesForInterItemGapBeforeIndexPath: [NSIndexPath indexPathForItem: 0 inSection: 0]];
    expect(a != nil && NSEqualRects(a.frame, NSMakeRect(0, 5, 80, 30)), "gap before an empty section's first item: %s",
           [NSStringFromRect(a.frame) UTF8String]);

    // An empty section before one with items
    view = makeView(NSMakeSize(300, 300), flow(80, 30, inset), @[@0, @3], nil);
    layout = view.collectionViewLayout;
    a = [layout layoutAttributesForInterItemGapBeforeIndexPath: [NSIndexPath indexPathForItem: 0 inSection: 0]];
    expect(NSEqualRects(a.frame, NSMakeRect(0, 5, 80, 30)), "gap before the empty first section's item: %s",
           [NSStringFromRect(a.frame) UTF8String]);
    a = [layout layoutAttributesForInterItemGapBeforeIndexPath: [NSIndexPath indexPathForItem: 0 inSection: 1]];
    expect(NSEqualRects(a.frame, NSMakeRect(-3, 15, 10, 30)), "gap before the second section's first item: %s",
           [NSStringFromRect(a.frame) UTF8String]);
}

@interface NSCollectionViewFlowLayout (SupplementaryPinning)
- (BOOL) sectionHeadersPinToVisibleBounds;
- (void) setSectionHeadersPinToVisibleBounds: (BOOL) pin;
- (BOOL) sectionFootersPinToVisibleBounds;
- (void) setSectionFootersPinToVisibleBounds: (BOOL) pin;
@end

@interface HeaderFooterDelegate : Source {
@public
    NSArray *headerSizes;
    NSArray *footerSizes;
}
@end

@implementation HeaderFooterDelegate
- (void) dealloc {
    [headerSizes release];
    [footerSizes release];
    [super dealloc];
}
- (NSSize) collectionView: (NSCollectionView *) view layout: (NSCollectionViewLayout *) layout
    sizeForItemAtIndexPath: (NSIndexPath *) path
{
    return [(NSCollectionViewFlowLayout *) layout itemSize];
}
- (NSSize) collectionView: (NSCollectionView *) view layout: (NSCollectionViewLayout *) layout
    referenceSizeForHeaderInSection: (NSInteger) section
{
    return [[headerSizes objectAtIndex: section] sizeValue];
}
- (NSSize) collectionView: (NSCollectionView *) view layout: (NSCollectionViewLayout *) layout
    referenceSizeForFooterInSection: (NSInteger) section
{
    return [[footerSizes objectAtIndex: section] sizeValue];
}
@end

static void test_section_headers_and_footers(void)
{
    NSCollectionViewFlowLayout *layout = flow(80, 30, NSEdgeInsetsMake(5, 10, 5, 10));
    layout.headerReferenceSize = NSMakeSize(0, 25);
    layout.footerReferenceSize = NSMakeSize(0, 15);

    // 200 wide, 2 items in section 0 (fit in 1 row of 30) and 1 item in section 1:
    // Sec 0: header [0..25], top inset [25..30], row [30..60], bottom inset [60..65], footer [65..80]
    // Sec 1: header [80..105], top inset [105..110], row [110..140], bottom inset [140..145], footer [145..160]
    NSCollectionView *view = makeView(NSMakeSize(200, 100), layout, @[@2, @1], nil);
    const double e[][6] = {{0, 0, 10, 30, 80, 30}, {0, 1, 110, 30, 80, 30}, {1, 0, 10, 110, 80, 30}};
    checkFrames("headers and footers", view, e, 3, NSMakeSize(200, 160));

    NSIndexPath *p0 = [NSIndexPath indexPathForItem: 0 inSection: 0];
    NSIndexPath *p1 = [NSIndexPath indexPathForItem: 0 inSection: 1];
    NSCollectionViewLayoutAttributes *h0 =
        [layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader atIndexPath: p0];
    NSCollectionViewLayoutAttributes *f0 =
        [layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionFooter atIndexPath: p0];
    NSCollectionViewLayoutAttributes *h1 =
        [layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader atIndexPath: p1];
    expect(h0 != nil && h0.representedElementCategory == NSCollectionElementCategorySupplementaryView &&
           NSEqualRects(h0.frame, NSMakeRect(0, 0, 200, 25)),
           "section 0 header frame: %s", [NSStringFromRect(h0.frame) UTF8String]);
    expect(f0 != nil && f0.representedElementCategory == NSCollectionElementCategorySupplementaryView &&
           NSEqualRects(f0.frame, NSMakeRect(0, 65, 200, 15)),
           "section 0 footer frame: %s", [NSStringFromRect(f0.frame) UTF8String]);
    expect(h1 != nil && NSEqualRects(h1.frame, NSMakeRect(0, 80, 200, 25)),
           "section 1 header frame: %s", [NSStringFromRect(h1.frame) UTF8String]);

    expect(h0.zIndex == 10 && f0.zIndex == 10, "unpinned headers and footers have z index 10 (%ld, %ld)",
           (long) h0.zIndex, (long) f0.zIndex);
    expect([layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader
                                                  atIndexPath: [NSIndexPath indexPathForItem: 3 inSection: 0]] != nil,
           "the item of the index path is ignored when asking for a header");

    NSArray *band = [layout layoutAttributesForElementsInRect: NSMakeRect(0, 0, 200, 70)];
    BOOL sawH0 = NO, sawF0 = NO, sawH1 = NO;
    for (NSCollectionViewLayoutAttributes *a in band) {
        if (a.representedElementCategory == NSCollectionElementCategorySupplementaryView) {
            if ([a.representedElementKind isEqualToString: NSCollectionElementKindSectionHeader] && a.indexPath.section == 0)
                sawH0 = YES;
            if ([a.representedElementKind isEqualToString: NSCollectionElementKindSectionFooter] && a.indexPath.section == 0)
                sawF0 = YES;
            if ([a.representedElementKind isEqualToString: NSCollectionElementKindSectionHeader] && a.indexPath.section == 1)
                sawH1 = YES;
        }
    }
    expect(sawH0 && sawF0 && !sawH1, "layoutAttributesForElementsInRect filters headers and footers (%d,%d,%d)",
           sawH0, sawF0, sawH1);

    // Horizontal direction uses width of header/footer reference sizes
    NSCollectionViewFlowLayout *hLayout = flow(80, 30, NSEdgeInsetsZero);
    hLayout.scrollDirection = NSCollectionViewScrollDirectionHorizontal;
    hLayout.headerReferenceSize = NSMakeSize(20, 0);
    hLayout.footerReferenceSize = NSMakeSize(10, 0);
    const double he[][6] = {{0, 0, 20, 0, 80, 30}, {0, 1, 20, 70, 80, 30}};
    NSCollectionView *hView = makeView(NSMakeSize(200, 100), hLayout, @[@2], nil);
    checkFrames("horizontal header and footer", hView, he, 2, NSMakeSize(110, 100));
    NSCollectionViewLayoutAttributes *hh =
        [hLayout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader atIndexPath: p0];
    NSCollectionViewLayoutAttributes *hf =
        [hLayout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionFooter atIndexPath: p0];
    expect(NSEqualRects(hh.frame, NSMakeRect(0, 0, 20, 100)) && NSEqualRects(hf.frame, NSMakeRect(100, 0, 10, 100)),
           "horizontal header/footer frames: %s / %s",
           [NSStringFromRect(hh.frame) UTF8String], [NSStringFromRect(hf.frame) UTF8String]);
}

static void test_delegate_header_footer_sizes(void)
{
    NSCollectionViewFlowLayout *layout = flow(80, 30, NSEdgeInsetsZero);
    layout.headerReferenceSize = NSMakeSize(0, 10);
    layout.footerReferenceSize = NSMakeSize(0, 10);

    NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(0, 0, 200, 100)
                                                   styleMask: NSWindowStyleMaskBorderless
                                                     backing: NSBackingStoreBuffered
                                                       defer: NO];
    NSScrollView *scroll = [[[NSScrollView alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)] autorelease];
    NSCollectionView *view = [[[NSCollectionView alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)] autorelease];
    HeaderFooterDelegate *delegate = [[[HeaderFooterDelegate alloc] init] autorelease];
    delegate->counts = [@[@1, @1] retain];
    delegate->headerSizes = [@[size(0, 40), size(0, 0)] retain];
    delegate->footerSizes = [@[size(0, 15), size(0, 25)] retain];
    view.collectionViewLayout = layout;
    [view registerClass: [Item class] forItemWithIdentifier: @"item"];
    view.dataSource = delegate;
    view.delegate = delegate;
    scroll.documentView = view;
    [window.contentView addSubview: scroll];
    [keep addObject: window];
    [keep addObject: delegate];
    [window release];
    [view reloadData];
    [window layoutIfNeeded];
    [view layoutSubtreeIfNeeded];
    [layout prepareLayout];

    // Sec 0: header [0..40], item [40..70], footer [70..85]
    // Sec 1: no header, item [85..115], footer [115..140]
    const double e[][6] = {{0, 0, 0, 40, 80, 30}, {1, 0, 0, 85, 80, 30}};
    checkFrames("delegate header/footer overrides", view, e, 2, NSMakeSize(200, 140));

    NSIndexPath *p0 = [NSIndexPath indexPathForItem: 0 inSection: 0];
    NSIndexPath *p1 = [NSIndexPath indexPathForItem: 0 inSection: 1];
    expect(NSEqualRects([layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader
                                                               atIndexPath: p0].frame, NSMakeRect(0, 0, 200, 40)),
           "delegate section 0 header override");
    // (what macOS answers for the section of a zero-height header differs between sections, so only the elements are pinned)
    BOOL zeroHeaderListed = NO;
    for (NSCollectionViewLayoutAttributes *a in [layout layoutAttributesForElementsInRect: NSMakeRect(-100, -100, 500, 500)])
        if (a.representedElementCategory == NSCollectionElementCategorySupplementaryView &&
            [a.representedElementKind isEqualToString: NSCollectionElementKindSectionHeader] && a.indexPath.section == 1)
            zeroHeaderListed = YES;
    expect(!zeroHeaderListed, "delegate zero-height header is not among the elements of a rect");
    expect(NSEqualRects([layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionFooter
                                                               atIndexPath: p1].frame, NSMakeRect(0, 115, 200, 25)),
           "delegate section 1 footer override");
}

static void test_section_headers_pin_to_visible_bounds(void)
{
    NSCollectionViewFlowLayout *layout = flow(80, 30, NSEdgeInsetsZero);
    layout.headerReferenceSize = NSMakeSize(0, 30);
    layout.footerReferenceSize = NSMakeSize(0, 20);
    layout.sectionHeadersPinToVisibleBounds = YES;
    expect(layout.sectionHeadersPinToVisibleBounds == YES, "sectionHeadersPinToVisibleBounds property round-trips");

    // 200 wide, 100 tall viewport; sec 0 has 6 items -> 3 rows (110 tall) + header 30 + footer 20 = 160
    // Sec 0: header [0..30], items [30..140], footer [140..160]
    // Sec 1: header [160..190], items [190..220], footer [220..240]
    NSCollectionView *view = makeView(NSMakeSize(200, 100), layout, @[@6, @2], nil);
    expect([layout shouldInvalidateLayoutForBoundsChange: NSMakeRect(0, 20, 200, 100)] &&
           [layout shouldInvalidateLayoutForBoundsChange: [view bounds]],
           "pinning layout invalidates on any bounds change");

    NSIndexPath *p0 = [NSIndexPath indexPathForItem: 0 inSection: 0];
    NSClipView *clip = (NSClipView *) [view superview];

    [clip scrollToPoint: NSMakePoint(0, 50)];
    [[clip enclosingScrollView] reflectScrolledClipView: clip];
    [view layoutSubtreeIfNeeded];

    NSCollectionViewLayoutAttributes *pinned =
        [layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader atIndexPath: p0];
    expect(pinned != nil && NSEqualRects(pinned.frame, NSMakeRect(0, 50, 200, 30)) && pinned.zIndex > 0,
           "pinned header tracks visible top at y=50 (got %s, z=%ld)",
           [NSStringFromRect(pinned.frame) UTF8String], (long) pinned.zIndex);

    // Elements in visibleRect {0, 50, 200, 100} must include the pinned header even though unpinned y was 0..30
    BOOL foundPinnedInRect = NO;
    for (NSCollectionViewLayoutAttributes *a in [layout layoutAttributesForElementsInRect: [view visibleRect]]) {
        if (a.representedElementCategory == NSCollectionElementCategorySupplementaryView &&
            [a.representedElementKind isEqualToString: NSCollectionElementKindSectionHeader] &&
            a.indexPath.section == 0 && NSEqualRects(a.frame, NSMakeRect(0, 50, 200, 30)))
            foundPinnedInRect = YES;
    }
    expect(foundPinnedInRect, "layoutAttributesForElementsInRect returns pinned header at scrolled visibleRect");

    // Scrolling past bodyMaxAlong - headerHeight (140 - 30 = 110) clamps header above footer
    [clip scrollToPoint: NSMakePoint(0, 125)];
    [[clip enclosingScrollView] reflectScrolledClipView: clip];
    [view layoutSubtreeIfNeeded];
    NSCollectionViewLayoutAttributes *clamped =
        [layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader atIndexPath: p0];
    expect(clamped != nil && NSEqualRects(clamped.frame, NSMakeRect(0, 110, 200, 30)),
           "pinned header clamps at y=110 above section footer (got %s)",
           [NSStringFromRect(clamped.frame) UTF8String]);

    // Section footer pinning: sec 0 footer [140..160] pins to bottom of visibleRect at scroll y=0 -> y=80
    layout.sectionHeadersPinToVisibleBounds = NO;
    layout.sectionFootersPinToVisibleBounds = YES;
    [clip scrollToPoint: NSMakePoint(0, 0)];
    [[clip enclosingScrollView] reflectScrolledClipView: clip];
    [view layoutSubtreeIfNeeded];
    NSCollectionViewLayoutAttributes *pinnedFooter =
        [layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionFooter atIndexPath: p0];
    expect(pinnedFooter != nil && NSEqualRects(pinnedFooter.frame, NSMakeRect(0, 80, 200, 20)) && pinnedFooter.zIndex > 0,
           "pinned footer tracks visible bottom at y=80 (got %s, z=%ld)",
           [NSStringFromRect(pinnedFooter.frame) UTF8String], (long) pinnedFooter.zIndex);

    // Scrolling further puts footer past visible bottom -> clamps at natural position y=140
    [clip scrollToPoint: NSMakePoint(0, 70)];
    [[clip enclosingScrollView] reflectScrolledClipView: clip];
    [view layoutSubtreeIfNeeded];
    NSCollectionViewLayoutAttributes *restFooter =
        [layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionFooter atIndexPath: p0];
    expect(restFooter != nil && NSEqualRects(restFooter.frame, NSMakeRect(0, 140, 200, 20)),
           "pinned footer clamps at natural bottom y=140 (got %s)",
           [NSStringFromRect(restFooter.frame) UTF8String]);

    // Empty section with header and footer: pinning does not move header past empty body
    NSCollectionViewFlowLayout *emptyPinLayout = flow(80, 30, NSEdgeInsetsZero);
    emptyPinLayout.headerReferenceSize = NSMakeSize(0, 30);
    emptyPinLayout.footerReferenceSize = NSMakeSize(0, 20);
    emptyPinLayout.sectionHeadersPinToVisibleBounds = YES;
    NSCollectionView *emptyPinView = makeView(NSMakeSize(200, 100), emptyPinLayout, @[@0, @3], nil);
    NSClipView *emptyClip = (NSClipView *) [emptyPinView superview];
    [emptyClip scrollToPoint: NSMakePoint(0, 20)];
    [[emptyClip enclosingScrollView] reflectScrolledClipView: emptyClip];
    [emptyPinView layoutSubtreeIfNeeded];
    expect(NSEqualRects([emptyPinLayout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader
                                                                      atIndexPath: p0].frame, NSMakeRect(0, 0, 200, 30)),
           "pinned header in empty section stays clamped at section start");

    // Horizontal pinning: header pins to visibleRect.origin.x
    NSCollectionViewFlowLayout *hPinLayout = flow(80, 30, NSEdgeInsetsZero);
    hPinLayout.scrollDirection = NSCollectionViewScrollDirectionHorizontal;
    hPinLayout.headerReferenceSize = NSMakeSize(25, 0);
    hPinLayout.sectionHeadersPinToVisibleBounds = YES;
    NSCollectionView *hPinView = makeView(NSMakeSize(150, 100), hPinLayout, @[@6], nil);
    NSClipView *hClip = (NSClipView *) [hPinView superview];
    [hClip scrollToPoint: NSMakePoint(40, 0)];
    [[hClip enclosingScrollView] reflectScrolledClipView: hClip];
    [hPinView layoutSubtreeIfNeeded];
    expect(NSEqualRects([hPinLayout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader
                                                                  atIndexPath: p0].frame, NSMakeRect(40, 0, 25, 100)),
           "horizontal pinned header tracks visible left at x=40");

    // Negative sizes ignored, and nil/unknown/out-of-range supplementary queries return nil
    NSCollectionViewFlowLayout *negLayout = flow(80, 30, NSEdgeInsetsZero);
    negLayout.headerReferenceSize = NSMakeSize(0, -10);
    negLayout.footerReferenceSize = NSMakeSize(0, -5);
    makeView(NSMakeSize(200, 100), negLayout, @[@1], nil);
    expect([negLayout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader atIndexPath: p0] == nil &&
           [negLayout layoutAttributesForSupplementaryViewOfKind: nil atIndexPath: p0] == nil &&
           [negLayout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader atIndexPath: nil] == nil &&
           [negLayout layoutAttributesForSupplementaryViewOfKind: @"UnknownKind" atIndexPath: p0] == nil &&
           [layout layoutAttributesForSupplementaryViewOfKind: NSCollectionElementKindSectionHeader
                                                  atIndexPath: [NSIndexPath indexPathForItem: 0 inSection: 9]] == nil,
           "negative sizes and invalid supplementary queries return nil");
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    [NSApplication sharedApplication];
    keep = [[NSMutableArray alloc] init];
    test_row_distribution();
    test_section_insets();
    test_two_sections();
    test_delegate_item_sizes();
    test_horizontal_direction();
    test_elements_in_rect();
    test_cross_axis_change_invalidates();
    test_drop_target_on_item_and_in_gap();
    test_drop_target_in_empty_sections();
    test_section_headers_and_footers();
    test_delegate_header_footer_sizes();
    test_section_headers_pin_to_visible_bounds();
    [keep release];
    [pool release];
    if (failures)
        printf("FAILED %d\n", failures);
    else
        printf("ALL PASSED\n");
    return failures != 0;
}
