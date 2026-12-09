// Copyright (C) 2026 Darling developers
//
// NSTextContentManager / NSTextContentStorage location and offset handling, and
// NSTextStorage empty beginEditing/endEditing batches. Provenance: macOS 26.1.0
// (arm64) black-box probe (p7-out.txt) for foreign/nil locations, out-of-bounds
// offset -> nil, and empty beginEditing/endEditing (will=0, did=0), plus
// Darling _NSTextOffsetLocation arithmetic and overflow-guard checks.
// No display needed. MRC.
#import <AppKit/AppKit.h>
#include <limits.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

@interface ForeignTextLocation : NSObject <NSTextLocation> {
    NSInteger _tag;
}
- (instancetype) initWithTag: (NSInteger) tag;
@end

@implementation ForeignTextLocation
- (instancetype) initWithTag: (NSInteger) tag {
    if ((self = [super init]))
        _tag = tag;
    return self;
}
- (NSComparisonResult) compare: (id<NSTextLocation>) location {
    if (![(id) location isKindOfClass: [ForeignTextLocation class]])
        return NSOrderedSame;
    NSInteger other = ((ForeignTextLocation *) location)->_tag;
    if (_tag < other)
        return NSOrderedAscending;
    if (_tag > other)
        return NSOrderedDescending;
    return NSOrderedSame;
}
@end

@interface EditObserver : NSObject {
@public
    int willCount;
    int didCount;
}
@end

@implementation EditObserver
- (void) willProcess: (NSNotification *) note {
    willCount++;
}
- (void) didProcess: (NSNotification *) note {
    didCount++;
}
@end

@interface EmptyEditSubclassStorage : NSTextStorage {
    NSMutableAttributedString *_contents;
@public
    int fixes;
}
@end

@implementation EmptyEditSubclassStorage
- (instancetype) initWithString: (NSString *) string {
    if ((self = [super init]))
        _contents = [[NSMutableAttributedString alloc] initWithString: string];
    return self;
}
- (void) dealloc {
    [_contents release];
    [super dealloc];
}
- (NSString *) string {
    return [_contents string];
}
- (NSDictionary *) attributesAtIndex: (NSUInteger) index effectiveRange: (NSRangePointer) range {
    return [_contents attributesAtIndex: index effectiveRange: range];
}
- (void) replaceCharactersInRange: (NSRange) range withString: (NSString *) string {
    NSUInteger before = [_contents length];
    [_contents replaceCharactersInRange: range withString: string];
    [self edited: NSTextStorageEditedCharacters range: range changeInLength: (NSInteger) [_contents length] - (NSInteger) before];
}
- (void) setAttributes: (NSDictionary *) attributes range: (NSRange) range {
    [_contents setAttributes: attributes range: range];
    [self edited: NSTextStorageEditedAttributes range: range changeInLength: 0];
}
- (void) fixAttributesInRange: (NSRange) range {
    fixes++;
}
@end

static BOOL raisesInvalidArgument(void (^block)(void)) {
    @try {
        block();
    } @catch (NSException *exception) {
        return [[exception name] isEqualToString: NSInvalidArgumentException];
    }
    return NO;
}

int main(void) {
    @autoreleasepool {
        ForeignTextLocation *foreignA = [[[ForeignTextLocation alloc] initWithTag: 1] autorelease];
        ForeignTextLocation *foreignB = [[[ForeignTextLocation alloc] initWithTag: 2] autorelease];

        // Directly observed in p7-out.txt (macOS 26.1.0 arm64):
        // NSTextContentManager returns NSNotFound from offsetFromLocation:toLocation:
        // for foreign/nil locations, and nil from locationFromLocation:withOffset:.
        NSTextContentManager *manager = [[[NSTextContentManager alloc] init] autorelease];
        CHECK([manager offsetFromLocation: foreignA toLocation: foreignA] == NSNotFound,
              "NSTextContentManager offsetFromLocation: foreign/same returns NSNotFound");
        CHECK([manager offsetFromLocation: foreignA toLocation: foreignB] == NSNotFound,
              "NSTextContentManager offsetFromLocation: foreign/foreign returns NSNotFound");
        CHECK([manager offsetFromLocation: nil toLocation: foreignB] == NSNotFound,
              "NSTextContentManager offsetFromLocation: nil/foreign returns NSNotFound");
        CHECK([manager offsetFromLocation: nil toLocation: nil] == NSNotFound,
              "NSTextContentManager offsetFromLocation: nil/nil returns NSNotFound");
        CHECK([manager locationFromLocation: foreignA withOffset: 2] == nil,
              "NSTextContentManager locationFromLocation: foreign returns nil");
        // Darling base-class guard (not directly probed in p7-out.txt):
        CHECK([manager offsetFromLocation: foreignA toLocation: nil] == NSNotFound,
              "NSTextContentManager offsetFromLocation: foreign/nil returns NSNotFound");
        CHECK([manager locationFromLocation: nil withOffset: 0] == nil,
              "NSTextContentManager locationFromLocation: nil returns nil");

        // Directly observed in p7-out.txt (macOS 26.1.0 arm64):
        // start->end offset == 5 (not NSNotFound), and out-of-bounds +100 -> nil.
        NSTextContentStorage *content = [[[NSTextContentStorage alloc] init] autorelease];
        [content setAttributedString: [[[NSAttributedString alloc] initWithString: @"Hello"] autorelease]];
        id<NSTextLocation> start = [[content documentRange] location];
        id<NSTextLocation> end = [[content documentRange] endLocation];

        CHECK([content offsetFromLocation: start toLocation: end] == 5,
              "NSTextContentStorage offsetFromLocation: start to end is 5");
        CHECK([content locationFromLocation: start withOffset: 100] == nil,
              "NSTextContentStorage out-of-bounds +100 from start returns nil");

        // Darling _NSTextOffsetLocation arithmetic and overflow-guard checks
        // (beyond the single +5 / +100 cases probed in p7-out.txt):
        id<NSTextLocation> loc0 = [content locationFromLocation: start withOffset: 0];
        id<NSTextLocation> loc3 = [content locationFromLocation: start withOffset: 3];
        id<NSTextLocation> loc5 = [content locationFromLocation: start withOffset: 5];
        id<NSTextLocation> loc1 = [content locationFromLocation: loc3 withOffset: -2];
        id<NSTextLocation> locStartFromEnd = [content locationFromLocation: end withOffset: -5];

        CHECK(loc0 != nil && [content offsetFromLocation: start toLocation: loc0] == 0,
              "NSTextContentStorage offset 0 from start");
        CHECK(loc3 != nil && [content offsetFromLocation: start toLocation: loc3] == 3,
              "NSTextContentStorage offset +3 from start");
        CHECK(loc5 != nil && [content offsetFromLocation: start toLocation: loc5] == 5,
              "NSTextContentStorage offset +5 reaches end");
        CHECK(loc1 != nil && [content offsetFromLocation: start toLocation: loc1] == 1,
              "NSTextContentStorage negative offset from middle");
        CHECK(locStartFromEnd != nil && [content offsetFromLocation: start toLocation: locStartFromEnd] == 0,
              "NSTextContentStorage offset -5 from end reaches start");
        CHECK([content offsetFromLocation: end toLocation: start] == -5,
              "NSTextContentStorage offsetFromLocation: end to start is -5");
        CHECK([content offsetFromLocation: loc3 toLocation: loc3] == 0,
              "NSTextContentStorage offsetFromLocation: same location is 0");

        CHECK([content locationFromLocation: start withOffset: -1] == nil,
              "NSTextContentStorage before start returns nil");
        CHECK([content locationFromLocation: start withOffset: 6] == nil,
              "NSTextContentStorage past end returns nil");
        CHECK([content locationFromLocation: end withOffset: 1] == nil,
              "NSTextContentStorage +1 from end returns nil");
        CHECK([content locationFromLocation: start withOffset: NSIntegerMax] == nil,
              "NSTextContentStorage NSIntegerMax from start returns nil");
        CHECK([content locationFromLocation: end withOffset: NSIntegerMax] == nil,
              "NSTextContentStorage NSIntegerMax from end returns nil");
        CHECK([content locationFromLocation: start withOffset: NSIntegerMin] == nil,
              "NSTextContentStorage NSIntegerMin from start returns nil");
        CHECK([content locationFromLocation: end withOffset: NSIntegerMin] == nil,
              "NSTextContentStorage NSIntegerMin from end returns nil");

        // Directly observed in p7-out.txt (macOS 26.1.0 arm64):
        // foreign and nil locations raise NSInvalidArgumentException.
        CHECK(raisesInvalidArgument(^{ (void) [content locationFromLocation: foreignA withOffset: 1]; }),
              "NSTextContentStorage locationFromLocation: foreign raises NSInvalidArgumentException");
        CHECK(raisesInvalidArgument(^{ (void) [content offsetFromLocation: foreignA toLocation: foreignA]; }),
              "NSTextContentStorage offsetFromLocation: foreign/same raises NSInvalidArgumentException");
        CHECK(raisesInvalidArgument(^{ (void) [content offsetFromLocation: foreignA toLocation: foreignB]; }),
              "NSTextContentStorage offsetFromLocation: foreign/foreign raises NSInvalidArgumentException");
        CHECK(raisesInvalidArgument(^{ (void) [content offsetFromLocation: foreignA toLocation: start]; }),
              "NSTextContentStorage offsetFromLocation: foreign/start raises NSInvalidArgumentException");
        CHECK(raisesInvalidArgument(^{ (void) [content offsetFromLocation: start toLocation: foreignA]; }),
              "NSTextContentStorage offsetFromLocation: start/foreign raises NSInvalidArgumentException");
        CHECK(raisesInvalidArgument(^{ (void) [content offsetFromLocation: nil toLocation: start]; }),
              "NSTextContentStorage offsetFromLocation: nil/start raises NSInvalidArgumentException");
        CHECK(raisesInvalidArgument(^{ (void) [content offsetFromLocation: start toLocation: nil]; }),
              "NSTextContentStorage offsetFromLocation: start/nil raises NSInvalidArgumentException");
        // Darling nil-location guard (not directly probed in p7-out.txt):
        CHECK(raisesInvalidArgument(^{ (void) [content locationFromLocation: nil withOffset: 0]; }),
              "NSTextContentStorage locationFromLocation: nil raises NSInvalidArgumentException");
        CHECK(raisesInvalidArgument(^{ (void) [content offsetFromLocation: nil toLocation: nil]; }),
              "NSTextContentStorage offsetFromLocation: nil/nil raises NSInvalidArgumentException");

        // Directly observed in p7-out.txt (macOS 26.1.0 arm64):
        // NSTextStorage empty beginEditing/endEditing produces will=0, did=0.
        EditObserver *observer = [[[EditObserver alloc] init] autorelease];
        NSTextStorage *plain = [[[NSTextStorage alloc] initWithString: @"Hello"] autorelease];
        [[NSNotificationCenter defaultCenter] addObserver: observer selector: @selector(willProcess:)
                                                     name: NSTextStorageWillProcessEditingNotification object: plain];
        [[NSNotificationCenter defaultCenter] addObserver: observer selector: @selector(didProcess:)
                                                     name: NSTextStorageDidProcessEditingNotification object: plain];

        [plain beginEditing];
        [plain endEditing];
        CHECK(observer->willCount == 0 && observer->didCount == 0,
              "NSTextStorage empty beginEditing/endEditing produces will=0, did=0");

        [plain beginEditing];
        [plain beginEditing];
        [plain endEditing];
        [plain endEditing];
        CHECK(observer->willCount == 0 && observer->didCount == 0,
              "NSTextStorage nested empty beginEditing/endEditing produces will=0, did=0");

        [plain beginEditing];
        [plain replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"];
        [plain endEditing];
        CHECK(observer->willCount == 1 && observer->didCount == 1,
              "NSTextStorage non-empty beginEditing/endEditing produces will=1, did=1");

        [plain beginEditing];
        [plain endEditing];
        CHECK(observer->willCount == 1 && observer->didCount == 1,
              "NSTextStorage empty beginEditing/endEditing after real edit produces no extra notifications");

        [[NSNotificationCenter defaultCenter] removeObserver: observer];

        // Same check on an NSTextStorage subclass.
        observer->willCount = 0;
        observer->didCount = 0;
        EmptyEditSubclassStorage *sub = [[[EmptyEditSubclassStorage alloc] initWithString: @"Hello"] autorelease];
        [[NSNotificationCenter defaultCenter] addObserver: observer selector: @selector(willProcess:)
                                                     name: NSTextStorageWillProcessEditingNotification object: sub];
        [[NSNotificationCenter defaultCenter] addObserver: observer selector: @selector(didProcess:)
                                                     name: NSTextStorageDidProcessEditingNotification object: sub];

        [sub beginEditing];
        [sub endEditing];
        CHECK(observer->willCount == 0 && observer->didCount == 0 && sub->fixes == 0,
              "NSTextStorage subclass empty beginEditing/endEditing produces will=0, did=0, fixes=0");

        [sub beginEditing];
        [sub replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"];
        [sub endEditing];
        CHECK(observer->willCount == 1 && observer->didCount == 1 && sub->fixes == 1,
              "NSTextStorage subclass non-empty beginEditing/endEditing produces will=1, did=1, fixes=1");

        [[NSNotificationCenter defaultCenter] removeObserver: observer];
    }
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
