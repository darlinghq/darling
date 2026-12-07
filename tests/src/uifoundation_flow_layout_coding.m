// CFLAGS: -framework Foundation -framework AppKit
// Copyright (C) 2026 Cristian Magherusan-Stanciu
//
// NSCollectionViewFlowLayout keyed archiving (UIFoundation, re-exported by AppKit): a layout decodes the settings a
// nib or a macOS archive holds, a layout archives only what differs from the defaults, and a collection view lays its
// items out with the layout it decoded. The archive keys are the ones macOS 26.1 writes (tests/collection-view.md);
// FakeFlow writes them one by one, so the decoder is checked against that list and not against our own encoder.
//
// Prints PASS or FAIL lines, then ALL PASSED or FAILED n.
#import <AppKit/AppKit.h>
#include <objc/runtime.h>
#include <stdarg.h>
#include <math.h>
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
    fflush(stdout);
    if (!ok)
        failures++;
}

// The settings of a flow layout as an archive holds them; every field is optional (NAN, NSIntegerMin or a negative pin flag
// means "not archived"), as a default layout archives none
@interface FakeFlow : NSObject {
@public
    NSValue *itemSize, *inset, *header, *footer;
    double interitem, line;
    NSInteger direction;
    int pinHeaders, pinFooters; // -1 not archived
}
@end

@implementation FakeFlow
- (instancetype) init {
    if ((self = [super init]) != nil) {
        interitem = NAN;
        line = NAN;
        direction = NSIntegerMin;
        pinHeaders = pinFooters = -1;
    }
    return self;
}
- (void) dealloc {
    [itemSize release];
    [inset release];
    [header release];
    [footer release];
    [super dealloc];
}
- (void) encodeWithCoder: (NSCoder *) coder {
    if (itemSize != nil)
        [coder encodeObject: itemSize forKey: @"NSItemSize"];
    if (!isnan(interitem))
        [coder encodeDouble: interitem forKey: @"NSInteritemSpacing"];
    if (!isnan(line))
        [coder encodeDouble: line forKey: @"NSLineSpacing"];
    if (direction != NSIntegerMin)
        [coder encodeInteger: direction forKey: @"NSScrollDirection"];
    if (inset != nil)
        [coder encodeObject: inset forKey: @"NSSectionInset"];
    if (header != nil)
        [coder encodeObject: header forKey: @"NSHeaderReferenceSize"];
    if (footer != nil)
        [coder encodeObject: footer forKey: @"NSFooterReferenceSize"];
    if (pinHeaders >= 0)
        [coder encodeBool: pinHeaders forKey: @"NSSectionHeadersPinToVisibleBounds"];
    if (pinFooters >= 0)
        [coder encodeBool: pinFooters forKey: @"NSSectionFootersPinToVisibleBounds"];
}
@end

// The private object a collection view archives its layout in (key UICollectionLayout)
@interface FakeCore : NSObject {
@public
    id layout;
}
@end
@implementation FakeCore
- (void) encodeWithCoder: (NSCoder *) coder {
    [coder encodeObject: layout forKey: @"UICollectionLayout"];
}
@end

static id roundTrip(id root, NSString *className, Class stand, NSString *className2, Class stand2)
{
    NSMutableData *data = [NSMutableData data];
    NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initForWritingWithMutableData: data];
    if (className != nil)
        [archiver setClassName: className forClass: stand];
    if (className2 != nil)
        [archiver setClassName: className2 forClass: stand2];
    [archiver encodeObject: root forKey: @"root"];
    [archiver finishEncoding];
    [archiver release];
    NSKeyedUnarchiver *unarchiver = [[NSKeyedUnarchiver alloc] initForReadingWithData: data];
    id result = [[unarchiver decodeObjectForKey: @"root"] retain];
    [unarchiver finishDecoding];
    [unarchiver release];
    return [result autorelease];
}

static NSCollectionViewFlowLayout *decodeFake(FakeFlow *fake)
{
    return roundTrip(fake, @"NSCollectionViewFlowLayout", [FakeFlow class], nil, Nil);
}

static BOOL sameSize(NSSize a, NSSize b) { return NSEqualSizes(a, b); }

static void checkDefaults(const char *name, NSCollectionViewFlowLayout *l)
{
    expect([l isKindOfClass: [NSCollectionViewFlowLayout class]], "%s: is a flow layout", name);
    expect(sameSize(l.itemSize, NSMakeSize(50, 50)), "%s: item size 50x50 (%g x %g)", name, l.itemSize.width, l.itemSize.height);
    expect(l.minimumInteritemSpacing == 10 && l.minimumLineSpacing == 10, "%s: spacings 10 (%g, %g)", name,
           l.minimumInteritemSpacing, l.minimumLineSpacing);
    expect(l.scrollDirection == NSCollectionViewScrollDirectionVertical, "%s: vertical", name);
    expect(NSEdgeInsetsEqual(l.sectionInset, NSEdgeInsetsZero), "%s: no insets", name);
    expect(sameSize(l.headerReferenceSize, NSZeroSize) && sameSize(l.footerReferenceSize, NSZeroSize),
           "%s: no header or footer size", name);
    expect(!l.sectionHeadersPinToVisibleBounds && !l.sectionFootersPinToVisibleBounds, "%s: nothing pinned", name);
    expect(sameSize(l.estimatedItemSize, NSZeroSize), "%s: no estimated size", name);
}

static void test_defaults_when_nothing_archived(void)
{
    checkDefaults("empty archive", decodeFake([[[FakeFlow alloc] init] autorelease]));
    NSCollectionViewFlowLayout *plain = [[[NSCollectionViewFlowLayout alloc] init] autorelease];
    checkDefaults("default layout round trip", roundTrip(plain, nil, Nil, nil, Nil));
}

// The values the probe on macOS 26.1 archived for a layout with every public setting changed
static void test_decodes_every_archived_key(void)
{
    FakeFlow *fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = [[NSValue valueWithSize: NSMakeSize(123, 77)] retain];
    fake->interitem = 7;
    fake->line = 9;
    fake->direction = 1;
    fake->inset = [[NSValue valueWithEdgeInsets: NSEdgeInsetsMake(1, 2, 3, 4)] retain];
    fake->header = [[NSValue valueWithSize: NSMakeSize(11, 13)] retain];
    fake->footer = [[NSValue valueWithSize: NSMakeSize(17, 19)] retain];
    fake->pinHeaders = fake->pinFooters = 1;
    NSCollectionViewFlowLayout *l = decodeFake(fake);
    expect([l isKindOfClass: [NSCollectionViewFlowLayout class]], "all keys: is a flow layout");
    expect(sameSize(l.itemSize, NSMakeSize(123, 77)), "all keys: item size (%g x %g)", l.itemSize.width, l.itemSize.height);
    expect(l.minimumInteritemSpacing == 7, "all keys: interitem spacing %g", l.minimumInteritemSpacing);
    expect(l.minimumLineSpacing == 9, "all keys: line spacing %g", l.minimumLineSpacing);
    expect(l.scrollDirection == NSCollectionViewScrollDirectionHorizontal, "all keys: horizontal (%ld)", (long) l.scrollDirection);
    NSEdgeInsets i = l.sectionInset;
    expect(i.top == 1 && i.left == 2 && i.bottom == 3 && i.right == 4, "all keys: insets %g/%g/%g/%g", i.top, i.left, i.bottom, i.right);
    expect(sameSize(l.headerReferenceSize, NSMakeSize(11, 13)), "all keys: header size (%g x %g)",
           l.headerReferenceSize.width, l.headerReferenceSize.height);
    expect(sameSize(l.footerReferenceSize, NSMakeSize(17, 19)), "all keys: footer size (%g x %g)",
           l.footerReferenceSize.width, l.footerReferenceSize.height);
    expect(l.sectionHeadersPinToVisibleBounds, "all keys: headers pinned");
    expect(l.sectionFootersPinToVisibleBounds, "all keys: footers pinned");
    expect(sameSize(l.estimatedItemSize, NSZeroSize), "all keys: estimated size stays zero");
}

// Each key alone changes its property and nothing else
static void test_each_key_alone(void)
{
    FakeFlow *fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = [[NSValue valueWithSize: NSMakeSize(30, 40)] retain];
    NSCollectionViewFlowLayout *l = decodeFake(fake);
    expect(sameSize(l.itemSize, NSMakeSize(30, 40)) && l.minimumInteritemSpacing == 10 && l.minimumLineSpacing == 10,
           "item size alone: the spacings keep their defaults");

    fake = [[[FakeFlow alloc] init] autorelease];
    fake->interitem = 0;
    l = decodeFake(fake);
    expect(l.minimumInteritemSpacing == 0 && l.minimumLineSpacing == 10 && sameSize(l.itemSize, NSMakeSize(50, 50)),
           "interitem spacing 0 alone is kept (not the default 10)");

    fake = [[[FakeFlow alloc] init] autorelease];
    fake->line = 0;
    l = decodeFake(fake);
    expect(l.minimumLineSpacing == 0 && l.minimumInteritemSpacing == 10, "line spacing 0 alone is kept");

    fake = [[[FakeFlow alloc] init] autorelease];
    fake->pinFooters = 1;
    l = decodeFake(fake);
    expect(l.sectionFootersPinToVisibleBounds && !l.sectionHeadersPinToVisibleBounds, "footer pinning alone");

    fake = [[[FakeFlow alloc] init] autorelease];
    fake->pinHeaders = 1;
    l = decodeFake(fake);
    expect(l.sectionHeadersPinToVisibleBounds && !l.sectionFootersPinToVisibleBounds, "header pinning alone");
}

// The layout decoded from `fake`, or nil if decoding raised
static NSCollectionViewFlowLayout *decodeNoRaise(FakeFlow *fake)
{
    @try {
        return decodeFake(fake);
    } @catch (NSException *e) {
        return nil;
    }
}

// A subclass's -init does not run while decoding: its settings would survive wherever the archive holds a default
static int subFlowInits;
@interface SubFlow : NSCollectionViewFlowLayout
@end
@implementation SubFlow
- (instancetype) init {
    if ((self = [super init]) != nil) {
        subFlowInits++;
        self.itemSize = NSMakeSize(100, 100);
        self.sectionInset = NSEdgeInsetsMake(9, 9, 9, 9);
        self.sectionHeadersPinToVisibleBounds = YES;
    }
    return self;
}
@end

static void test_subclass_init_does_not_run(void)
{
    SubFlow *made = [[[SubFlow alloc] init] autorelease];
    expect(sameSize(made.itemSize, NSMakeSize(100, 100)) && subFlowInits == 1, "SubFlow -init sets 100x100 and counts");
    FakeFlow *fake = [[[FakeFlow alloc] init] autorelease];
    fake->line = 3;
    SubFlow *l = roundTrip(fake, @"SubFlow", [FakeFlow class], nil, Nil);
    expect([l isKindOfClass: [SubFlow class]] && subFlowInits == 1, "a subclass's -init does not run while decoding (%d)", subFlowInits);
    expect(l.minimumLineSpacing == 3 && sameSize(l.itemSize, NSMakeSize(50, 50)) &&
               NSEdgeInsetsEqual(l.sectionInset, NSEdgeInsetsZero) && !l.sectionHeadersPinToVisibleBounds,
           "a subclass decodes with the defaults, not what its -init sets (%g x %g)", l.itemSize.width, l.itemSize.height);
}

// QUIRK test (see decodeStructure in NSCollectionViewFlowLayout.m): values of an unexpected kind do not raise. A value
// that is not an NSValue is ignored, an NSValue with contents of the field's size is read as the field, any other
// NSValue gives zero, and a scroll direction is taken as it is. Observed on macOS 10.14.4 and 26.7.3 (x86_64).
static void test_unusual_values_do_not_raise(void)
{
    NSValue *insets = [NSValue valueWithEdgeInsets: NSEdgeInsetsMake(1, 2, 3, 4)];
    NSValue *sz = [NSValue valueWithSize: NSMakeSize(5, 6)];
    NSCollectionViewFlowLayout *l;
    FakeFlow *fake = [[[FakeFlow alloc] init] autorelease];
    fake->direction = 7;
    l = decodeNoRaise(fake);
    expect(l != nil && l.scrollDirection == 7, "a scroll direction that is not 0 or 1 is kept (%ld)", (long) l.scrollDirection);
    fake = [[[FakeFlow alloc] init] autorelease];
    fake->direction = -1;
    l = decodeNoRaise(fake);
    expect(l != nil && l.scrollDirection == -1, "a negative scroll direction is kept (%ld)", (long) l.scrollDirection);

    fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = [insets retain];
    l = decodeNoRaise(fake);
    expect(l != nil && sameSize(l.itemSize, NSZeroSize), "an item size that holds insets gives 0 x 0 (%g x %g)",
           l.itemSize.width, l.itemSize.height);
    fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = [[NSNumber numberWithInt: 3] retain];
    l = decodeNoRaise(fake);
    expect(l != nil && sameSize(l.itemSize, NSZeroSize), "an item size that is a number gives 0 x 0 (%g x %g)",
           l.itemSize.width, l.itemSize.height);
    fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = [[NSValue valueWithPoint: NSMakePoint(5, 6)] retain];
    l = decodeNoRaise(fake);
    expect(l != nil && sameSize(l.itemSize, NSMakeSize(5, 6)), "an item size that holds a point is read as a size (%g x %g)",
           l.itemSize.width, l.itemSize.height);
    fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = (NSValue *) [@"{5, 6}" retain];
    l = decodeNoRaise(fake);
    expect(l != nil && sameSize(l.itemSize, NSMakeSize(50, 50)), "an item size that is a string is ignored (%g x %g)",
           l.itemSize.width, l.itemSize.height);
    fake = [[[FakeFlow alloc] init] autorelease];
    fake->header = [insets retain];
    l = decodeNoRaise(fake);
    expect(l != nil && sameSize(l.headerReferenceSize, NSZeroSize), "a header size that holds insets gives 0 x 0");
    fake = [[[FakeFlow alloc] init] autorelease];
    fake->footer = [[NSNumber numberWithInt: 3] retain];
    l = decodeNoRaise(fake);
    expect(l != nil && sameSize(l.footerReferenceSize, NSZeroSize), "a footer size that is a number gives 0 x 0");
    fake = [[[FakeFlow alloc] init] autorelease];
    fake->inset = [sz retain];
    l = decodeNoRaise(fake);
    expect(l != nil && NSEdgeInsetsEqual(l.sectionInset, NSEdgeInsetsZero), "a section inset that holds a size gives no insets");
    fake = [[[FakeFlow alloc] init] autorelease];
    fake->inset = [[NSValue valueWithRect: NSMakeRect(1, 2, 5, 6)] retain];
    l = decodeNoRaise(fake);
    expect(l != nil && NSEdgeInsetsEqual(l.sectionInset, NSEdgeInsetsMake(1, 2, 5, 6)),
           "a section inset that holds a rectangle is read as insets (%g %g %g %g)", l.sectionInset.top, l.sectionInset.left,
           l.sectionInset.bottom, l.sectionInset.right);
}

// A layout set by the program archives and comes back equal, whatever the property
static void test_round_trip_of_our_own_layout(void)
{
    NSCollectionViewFlowLayout *a = [[[NSCollectionViewFlowLayout alloc] init] autorelease];
    a.itemSize = NSMakeSize(123, 77);
    a.minimumInteritemSpacing = 7;
    a.minimumLineSpacing = 9;
    a.scrollDirection = NSCollectionViewScrollDirectionHorizontal;
    a.sectionInset = NSEdgeInsetsMake(1, 2, 3, 4);
    a.headerReferenceSize = NSMakeSize(11, 13);
    a.footerReferenceSize = NSMakeSize(17, 19);
    a.sectionHeadersPinToVisibleBounds = YES;
    a.sectionFootersPinToVisibleBounds = YES;
    NSCollectionViewFlowLayout *b = roundTrip(a, nil, Nil, nil, Nil);
    expect(b != a && [b isKindOfClass: [NSCollectionViewFlowLayout class]], "round trip: a new flow layout");
    expect(sameSize(b.itemSize, a.itemSize) && b.minimumInteritemSpacing == 7 && b.minimumLineSpacing == 9,
           "round trip: item size and spacings");
    expect(b.scrollDirection == NSCollectionViewScrollDirectionHorizontal && NSEdgeInsetsEqual(b.sectionInset, a.sectionInset),
           "round trip: direction and insets");
    expect(sameSize(b.headerReferenceSize, a.headerReferenceSize) && sameSize(b.footerReferenceSize, a.footerReferenceSize),
           "round trip: header and footer sizes");
    expect(b.sectionHeadersPinToVisibleBounds && b.sectionFootersPinToVisibleBounds, "round trip: pinning");

    // One dimension off its default is enough to archive a size
    a = [[[NSCollectionViewFlowLayout alloc] init] autorelease];
    a.itemSize = NSMakeSize(50, 77);
    a.headerReferenceSize = NSMakeSize(0, 13);
    a.footerReferenceSize = NSMakeSize(17, 0);
    a.sectionInset = NSEdgeInsetsMake(0, 0, 3, 0);
    b = roundTrip(a, nil, Nil, nil, Nil);
    expect(sameSize(b.itemSize, NSMakeSize(50, 77)) && sameSize(b.headerReferenceSize, NSMakeSize(0, 13)) &&
               sameSize(b.footerReferenceSize, NSMakeSize(17, 0)) && NSEdgeInsetsEqual(b.sectionInset, a.sectionInset),
           "round trip: sizes and insets with one non-default component");
    FakeFlow *off = [[[FakeFlow alloc] init] autorelease];
    off->pinHeaders = 0;
    off->pinFooters = 0;
    b = decodeFake(off);
    expect(!b.sectionHeadersPinToVisibleBounds && !b.sectionFootersPinToVisibleBounds, "pin flags archived as 0 stay off");

    // Zero is not the default for a spacing: it must survive
    a = [[[NSCollectionViewFlowLayout alloc] init] autorelease];
    a.minimumInteritemSpacing = 0;
    a.minimumLineSpacing = 0;
    b = roundTrip(a, nil, Nil, nil, Nil);
    expect(b.minimumInteritemSpacing == 0 && b.minimumLineSpacing == 0, "round trip: zero spacings");
}

// A layout that has every setting at its default archives none of the keys, as on macOS
static void test_default_layout_archives_no_keys(void)
{
    NSCollectionViewFlowLayout *a = [[[NSCollectionViewFlowLayout alloc] init] autorelease];
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject: a];
    NSString *text = [[[NSString alloc] initWithData: data encoding: NSISOLatin1StringEncoding] autorelease];
    const char *keys[] = {"NSItemSize", "NSInteritemSpacing", "NSLineSpacing", "NSScrollDirection", "NSSectionInset",
                          "NSHeaderReferenceSize", "NSFooterReferenceSize", "NSSectionHeadersPinToVisibleBounds",
                          "NSSectionFootersPinToVisibleBounds"};
    int found = 0;
    for (size_t k = 0; k < sizeof keys / sizeof *keys; k++)
        if ([text rangeOfString: [NSString stringWithUTF8String: keys[k]]].location != NSNotFound) {
            printf("  default layout archives %s\n", keys[k]);
            found++;
        }
    expect([data length] > 0 && found == 0, "a default layout archives none of the nine keys");

    a.itemSize = NSMakeSize(60, 60);
    data = [NSKeyedArchiver archivedDataWithRootObject: a];
    text = [[[NSString alloc] initWithData: data encoding: NSISOLatin1StringEncoding] autorelease];
    expect([text rangeOfString: @"NSItemSize"].location != NSNotFound,
           "the same check finds NSItemSize once the item size changes");
}

// What NSCollectionView does with a decoded core: it takes collectionViewLayout from it
static void test_core_hands_over_the_layout(void)
{
    FakeFlow *fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = [[NSValue valueWithSize: NSMakeSize(80, 30)] retain];
    fake->interitem = 20;
    fake->line = 5;
    FakeCore *core = [[[FakeCore alloc] init] autorelease];
    core->layout = fake;
    id decoded = roundTrip(core, @"_NSCollectionViewCore", [FakeCore class], @"NSCollectionViewFlowLayout", [FakeFlow class]);
    expect([decoded isKindOfClass: NSClassFromString(@"_NSCollectionViewCore")], "core: decodes as _NSCollectionViewCore (%s)",
           decoded ? class_getName([decoded class]) : "nil");
    NSCollectionViewFlowLayout *l = [decoded respondsToSelector: @selector(collectionViewLayout)]
        ? [decoded performSelector: @selector(collectionViewLayout)]
        : nil;
    expect([l isKindOfClass: [NSCollectionViewFlowLayout class]], "core: collectionViewLayout is a flow layout");
    expect(sameSize(l.itemSize, NSMakeSize(80, 30)) && l.minimumInteritemSpacing == 20 && l.minimumLineSpacing == 5,
           "core: the layout kept its item size and spacings");
}

@interface Item : NSCollectionViewItem
@end
@implementation Item
- (void) loadView {
    self.view = [[[NSView alloc] initWithFrame: NSMakeRect(0, 0, 1, 1)] autorelease];
}
@end

@interface Source : NSObject <NSCollectionViewDataSource> {
@public
    NSInteger count;
}
@end
@implementation Source
- (NSInteger) collectionView: (NSCollectionView *) view numberOfItemsInSection: (NSInteger) section {
    return count;
}
- (NSCollectionViewItem *) collectionView: (NSCollectionView *) view itemForRepresentedObjectAtIndexPath: (NSIndexPath *) path {
    return [view makeItemWithIdentifier: @"item" forIndexPath: path];
}
@end

// A collection view of the given size, in a scroll view of that size, holding `count` items laid out by `layout`; the
// frames are those of the layout attributes, as in uifoundation_flow_layout.m
static void checkLaidOut(const char *name, NSCollectionViewFlowLayout *layout, NSSize size, NSInteger count,
                         const double (*expected)[2], NSSize content)
{
    Source *source = [[[Source alloc] init] autorelease];
    source->count = count;
    NSScrollView *scroll = [[[NSScrollView alloc] initWithFrame: NSMakeRect(0, 0, size.width, size.height)] autorelease];
    NSCollectionView *view = [[[NSCollectionView alloc] initWithFrame: NSMakeRect(0, 0, size.width, size.height)] autorelease];
    scroll.documentView = view;
    view.collectionViewLayout = layout;
    [view registerClass: [Item class] forItemWithIdentifier: @"item"];
    view.dataSource = source;
    [view reloadData];
    [scroll layoutSubtreeIfNeeded];
    [view layoutSubtreeIfNeeded];
    [layout prepareLayout];
    NSSize got = layout.collectionViewContentSize;
    expect(sameSize(got, content), "%s: content %g x %g (want %g x %g)", name, got.width, got.height, content.width, content.height);
    for (NSInteger i = 0; i < count; i++) {
        NSIndexPath *path = [NSIndexPath indexPathForItem: i inSection: 0];
        NSRect frame = [layout layoutAttributesForItemAtIndexPath: path].frame;
        NSRect want = NSMakeRect(expected[i][0], expected[i][1], layout.itemSize.width, layout.itemSize.height);
        expect(NSEqualRects(frame, want), "%s: item %ld at {%g, %g, %g, %g} (want {%g, %g, %g, %g})", name, (long) i,
               frame.origin.x, frame.origin.y, frame.size.width, frame.size.height, want.origin.x, want.origin.y,
               want.size.width, want.size.height);
    }
}

// The frames are those macOS gave the same settings (tests/collection-view.md); the settings come from an archive. The
// collection view is the document view of a scroll view and in no window: macOS 26.7.3 gives the layout no content
// size (0 x 0) for a collection view that is in no scroll view (the whole test passes on 10.14.4 and 26.7.3)
static void test_view_lays_out_a_decoded_layout(void)
{
    FakeFlow *fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = [[NSValue valueWithSize: NSMakeSize(80, 30)] retain];
    fake->interitem = 20;
    fake->line = 5;
    static const double spaced[5][2] = {{0, 0}, {110, 0}, {220, 0}, {0, 35}, {110, 35}};
    checkLaidOut("decoded spacings", decodeFake(fake), NSMakeSize(300, 200), 5, spaced, NSMakeSize(300, 65));

    fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = [[NSValue valueWithSize: NSMakeSize(80, 30)] retain];
    fake->inset = [[NSValue valueWithEdgeInsets: NSEdgeInsetsMake(5, 10, 5, 10)] retain];
    static const double inset[3][2] = {{10, 5}, {110, 5}, {10, 45}};
    checkLaidOut("decoded insets", decodeFake(fake), NSMakeSize(200, 200), 3, inset, NSMakeSize(200, 80));

    fake = [[[FakeFlow alloc] init] autorelease];
    fake->itemSize = [[NSValue valueWithSize: NSMakeSize(80, 30)] retain];
    fake->direction = 1;
    static const double horizontal[5][2] = {{0, 0}, {0, 70}, {90, 0}, {90, 70}, {180, 0}};
    checkLaidOut("decoded horizontal", decodeFake(fake), NSMakeSize(300, 100), 5, horizontal, NSMakeSize(260, 100));

    NSCollectionViewFlowLayout *own = [[[NSCollectionViewFlowLayout alloc] init] autorelease];
    own.itemSize = NSMakeSize(80, 30);
    own.minimumInteritemSpacing = 20;
    own.minimumLineSpacing = 5;
    checkLaidOut("round trip spacings", roundTrip(own, nil, Nil, nil, Nil), NSMakeSize(300, 200), 5, spaced, NSMakeSize(300, 65));
}

int main(void)
{
    @autoreleasepool {
        setvbuf(stdout, NULL, _IONBF, 0);
        test_defaults_when_nothing_archived();
        test_decodes_every_archived_key();
        test_each_key_alone();
        test_subclass_init_does_not_run();
        test_unusual_values_do_not_raise();
        test_round_trip_of_our_own_layout();
        test_default_layout_archives_no_keys();
        test_core_hands_over_the_layout();
        test_view_lays_out_a_decoded_layout();
    }
    printf(failures == 0 ? "ALL PASSED\n" : "FAILED %d\n", failures);
    return failures != 0;
}
