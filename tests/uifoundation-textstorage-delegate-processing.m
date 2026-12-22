// CFLAGS: -framework AppKit
// Guest test: -[NSTextStorage processEditing] sends the NSTextStorageDelegate methods
// -textStorage:willProcessEditing:range:changeInLength: and -textStorage:didProcessEditing:range:changeInLength:
// (macOS 10.11 and later) to a delegate that implements them, once per processing, with the edited mask, edited range
// and change in length of the processing. Notes' note object is the delegate of its editor's text storage and
// implements only these methods; without them its title stayed "New Note" while the text changed.
// Provenance: NSTextStorage.h and the NSTextStorageDelegate documentation (public). The order of a delegate method and
// the notification of the same phase is not asserted, nor whether a character edit alone also reports attributes
// (both unprobed).
//
// Built without ARC (-fno-objc-arc). Prints PASS or FAIL lines, then ALL PASSED or FAILED n.
#import <AppKit/AppKit.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (c) printf("PASS %s\n", #c); else { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static char order[32];
static int orderLen;
static void mark(char c) { if (orderLen < 31) order[orderLen++] = c; }

@interface ModernDelegate : NSObject <NSTextStorageDelegate> {
@public
    int willCount, didCount;
    NSTextStorageEditActions willMask, didMask;
    NSRange willRange, didRange;
    NSInteger willDelta, didDelta;
}
@end

@implementation ModernDelegate
- (void) textStorage: (NSTextStorage *) storage willProcessEditing: (NSTextStorageEditActions) mask
               range: (NSRange) range changeInLength: (NSInteger) delta {
    willCount++;
    willMask = mask;
    willRange = range;
    willDelta = delta;
    mark('w');
}
- (void) textStorage: (NSTextStorage *) storage didProcessEditing: (NSTextStorageEditActions) mask
               range: (NSRange) range changeInLength: (NSInteger) delta {
    didCount++;
    didMask = mask;
    didRange = range;
    didDelta = delta;
    mark('d');
}
@end


// A delegate that implements only the did method
@interface DidOnlyDelegate : NSObject <NSTextStorageDelegate> {
@public
    int didCount;
}
@end
@implementation DidOnlyDelegate
- (void) textStorage: (NSTextStorage *) storage didProcessEditing: (NSTextStorageEditActions) mask
               range: (NSRange) range changeInLength: (NSInteger) delta {
    didCount++;
}
@end

// A delegate that implements only the will method
@interface WillOnlyDelegate : NSObject <NSTextStorageDelegate> {
@public
    int willCount;
}
@end
@implementation WillOnlyDelegate
- (void) textStorage: (NSTextStorage *) storage willProcessEditing: (NSTextStorageEditActions) mask
               range: (NSRange) range changeInLength: (NSInteger) delta {
    willCount++;
}
@end

// A delegate that removes itself in the will method
@interface LeavingDelegate : ModernDelegate
@end
@implementation LeavingDelegate
- (void) textStorage: (NSTextStorage *) storage willProcessEditing: (NSTextStorageEditActions) mask
               range: (NSRange) range changeInLength: (NSInteger) delta {
    [super textStorage: storage willProcessEditing: mask range: range changeInLength: delta];
    [storage setDelegate: nil];
}
@end

@interface PhaseObserver : NSObject
@end
@implementation PhaseObserver
- (void) willProcess: (NSNotification *) note {
    mark('W');
}
- (void) didProcess: (NSNotification *) note {
    mark('D');
}
@end

// A text storage that records when its attributes are fixed
@interface FixingStorage : NSTextStorage {
    NSMutableAttributedString *backing;
}
@end
@implementation FixingStorage
- (instancetype) initWithString: (NSString *) string {
    if ((self = [super init]))
        backing = [[NSMutableAttributedString alloc] initWithString: string];
    return self;
}
- (void) dealloc { [backing release]; [super dealloc]; }
- (NSString *) string { return [backing string]; }
- (NSDictionary *) attributesAtIndex: (NSUInteger) index effectiveRange: (NSRangePointer) range {
    return [backing attributesAtIndex: index effectiveRange: range];
}
- (void) replaceCharactersInRange: (NSRange) range withString: (NSString *) string {
    [backing replaceCharactersInRange: range withString: string];
    [self edited: NSTextStorageEditedCharacters range: range changeInLength: (NSInteger) [string length] - (NSInteger) range.length];
}
- (void) setAttributes: (NSDictionary *) attributes range: (NSRange) range {
    [backing setAttributes: attributes range: range];
    [self edited: NSTextStorageEditedAttributes range: range changeInLength: 0];
}
- (void) fixAttributesInRange: (NSRange) range {
    mark('F');
    [super fixAttributesInRange: range];
}
@end

int main(void) {
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    NSTextStorage *storage = [[NSTextStorage alloc] initWithString: @"New Note"];
    ModernDelegate *delegate = [ModernDelegate new];
    [storage setDelegate: delegate];

    // One unbatched character edit: replace "New Note" by "Table test"
    [storage replaceCharactersInRange: NSMakeRange(0, 8) withString: @"Table test"];
    CHECK(delegate->willCount == 1);
    CHECK(delegate->didCount == 1);
    CHECK(strstr(order, "w") != NULL && strchr(order, 'd') > strchr(order, 'w'));
    CHECK((delegate->didMask & NSTextStorageEditedCharacters) != 0);
    CHECK(NSEqualRanges(delegate->didRange, NSMakeRange(0, 10)));
    CHECK(delegate->didDelta == 2);
    CHECK((delegate->willMask & NSTextStorageEditedCharacters) != 0);
    CHECK(NSEqualRanges(delegate->willRange, NSMakeRange(0, 10)));
    CHECK(delegate->willDelta == 2);
    CHECK([[storage string] isEqualToString: @"Table test"]);

    // A batched character and attribute edit is processed once, at the final endEditing
    delegate->willCount = delegate->didCount = 0;
    [storage beginEditing];
    [storage replaceCharactersInRange: NSMakeRange(10, 0) withString: @"!"];
    [storage addAttribute: NSForegroundColorAttributeName value: [NSColor redColor] range: NSMakeRange(0, 5)];
    CHECK(delegate->didCount == 0);
    [storage endEditing];
    CHECK(delegate->willCount == 1);
    CHECK(delegate->didCount == 1);
    CHECK(delegate->didMask == (NSTextStorageEditedCharacters | NSTextStorageEditedAttributes));
    CHECK(NSEqualRanges(delegate->didRange, NSMakeRange(0, 11)));
    CHECK(delegate->didDelta == 1);

    // No delegate methods after the delegate is removed
    delegate->willCount = delegate->didCount = 0;
    [storage setDelegate: nil];
    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"t"];
    CHECK(delegate->willCount == 0 && delegate->didCount == 0);

    // The will method comes before attribute fixing, the did method after it
    FixingStorage *fixing = [[FixingStorage alloc] initWithString: @"New Note"];
    ModernDelegate *fixingDelegate = [ModernDelegate new];
    PhaseObserver *phaseObserver = [PhaseObserver new];
    [[NSNotificationCenter defaultCenter] addObserver: phaseObserver selector: @selector(willProcess:)
                                                  name: NSTextStorageWillProcessEditingNotification object: fixing];
    [[NSNotificationCenter defaultCenter] addObserver: phaseObserver selector: @selector(didProcess:)
                                                  name: NSTextStorageDidProcessEditingNotification object: fixing];
    [fixing setDelegate: fixingDelegate];
    orderLen = 0;
    memset(order, 0, sizeof order);
    [fixing replaceCharactersInRange: NSMakeRange(0, 3) withString: @"Old"];
    printf("order with attribute fixing: %s\n", order);
    CHECK(strchr(order, 'w') != NULL && strchr(order, 'F') != NULL && strchr(order, 'w') < strchr(order, 'F'));
    CHECK(strchr(order, 'd') != NULL && strrchr(order, 'F') < strchr(order, 'd'));
    CHECK(strchr(order, 'W') != NULL && strchr(order, 'w') != NULL && strchr(order, 'W') < strchr(order, 'w'));
    CHECK(strchr(order, 'D') != NULL && strchr(order, 'd') != NULL && strchr(order, 'D') < strchr(order, 'd'));

    // An attribute-only edit reports attributes and no characters
    fixingDelegate->didCount = 0;
    [fixing setAttributes: @{} range: NSMakeRange(0, 3)];
    CHECK(fixingDelegate->didCount == 1);
    CHECK((fixingDelegate->didMask & NSTextStorageEditedAttributes) != 0);
    CHECK((fixingDelegate->didMask & NSTextStorageEditedCharacters) == 0);
    [[NSNotificationCenter defaultCenter] removeObserver: phaseObserver];
    [phaseObserver release];
    [fixing setDelegate: nil];
    [fixing release];
    [fixingDelegate release];

    // A delegate that implements only the did method gets it, and the storage does not send it the will method
    DidOnlyDelegate *didOnly = [DidOnlyDelegate new];
    [storage setDelegate: didOnly];
    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"T"];
    CHECK(didOnly->didCount == 1);
    [storage setDelegate: nil];
    [didOnly release];

    // A delegate that implements only the will method gets it, and the storage does not send it the did method
    WillOnlyDelegate *willOnly = [WillOnlyDelegate new];
    [storage setDelegate: willOnly];
    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"T"];
    CHECK(willOnly->willCount == 1);
    [storage setDelegate: nil];
    [willOnly release];

    // A delegate that removes itself in the will method is not sent the did method
    LeavingDelegate *leaving = [LeavingDelegate new];
    [storage setDelegate: leaving];
    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"T"];
    CHECK(leaving->willCount == 1);
    CHECK(leaving->didCount == 0);
    [leaving release];

    [storage release];
    [delegate release];
    [pool release];
    if (failures) printf("FAILED %d\n", failures); else printf("ALL PASSED\n");
    return failures ? 1 : 0;
}
