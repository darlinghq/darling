// Copyright (C) 2026 Lubos Dolezel
//
// -[NSTextStorage replaceCharactersInRange:withAttributedString:] changes the
// characters before it reads the attributes to copy. When reading them raises,
// the edit is still recorded: the observers are told the characters changed by
// the delta that really happened, instead of an empty edit that leaves their
// per-character state at the old length. A replacement that does not raise
// reports the same mask, range and delta as ever. No display needed. MRC.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

// Reports 7 characters and raises once asked for their attributes.
@interface RaisingAttributedString : NSAttributedString
@end

@implementation RaisingAttributedString
- (NSString *) string {
    return @"changed";
}
- (NSDictionary *) attributesAtIndex: (NSUInteger) index effectiveRange: (NSRangePointer) range {
    [NSException raise: @"TestReplaceException" format: @"attributes raised"];
    return nil;
}
@end

@interface Observer : NSObject {
@public
    int processed;
    NSUInteger mask;
    NSRange range;
    NSInteger delta;
    NSUInteger length;
}
@end

@implementation Observer
- (void) didProcess: (NSNotification *) note {
    NSTextStorage *storage = [note object];
    processed++;
    mask = [storage editedMask];
    range = [storage editedRange];
    delta = [storage changeInLength];
    length = [storage length];
}
@end

int main(void) {
    @autoreleasepool {
        Observer *observer = [[Observer alloc] init];
        NSTextStorage *storage = [[NSTextStorage alloc] initWithString: @"Hello world"];
        [[NSNotificationCenter defaultCenter] addObserver: observer selector: @selector(didProcess:)
                                                     name: NSTextStorageDidProcessEditingNotification object: storage];

        // A replacement that does not raise: one notification, unchanged values.
        NSAttributedString *bye = [[NSAttributedString alloc] initWithString: @"Bye"];
        [storage replaceCharactersInRange: NSMakeRange(0, 5) withAttributedString: bye];
        CHECK(observer->processed == 1, "normal replace: processed once");
        CHECK([[storage string] isEqualToString: @"Bye world"], "normal replace: string replaced");
        CHECK(observer->mask == (NSTextStorageEditedAttributes | NSTextStorageEditedCharacters),
              "normal replace: mask is attributes and characters");
        CHECK(NSEqualRanges(observer->range, NSMakeRange(0, 3)), "normal replace: edited range is the new text");
        CHECK(observer->delta == -2, "normal replace: change in length");
        [bye release];

        // The same replacement inside a batch whose attribute copy raises.
        [storage setAttributedString: [[[NSAttributedString alloc] initWithString: @"Hello world"] autorelease]];
        observer->processed = 0;
        RaisingAttributedString *raising = [[RaisingAttributedString alloc] init];
        NSUInteger before = [storage length];
        BOOL raised = NO;
        [storage beginEditing];
        @try {
            [storage replaceCharactersInRange: NSMakeRange(0, before) withAttributedString: raising];
        } @catch (NSException *exception) {
            raised = [[exception name] isEqualToString: @"TestReplaceException"];
        }
        CHECK(raised, "raising replace: the exception propagates");
        CHECK([[storage string] isEqualToString: @"changed"], "raising replace: the characters did change");
        CHECK([storage changeInLength] == (NSInteger) [storage length] - (NSInteger) before,
              "raising replace: recorded delta matches the real length change");
        CHECK([storage changeInLength] == -4, "raising replace: recorded delta is -4");
        CHECK(([storage editedMask] & NSTextStorageEditedCharacters) != 0,
              "raising replace: characters are marked edited");
        CHECK(NSEqualRanges([storage editedRange], NSMakeRange(0, [storage length])),
              "raising replace: edited range covers the new text");
        [storage endEditing];
        CHECK(observer->processed == 1, "raising replace: the batch is processed once");
        CHECK(observer->length == 7 && observer->delta == -4 && observer->mask == (NSTextStorageEditedAttributes | NSTextStorageEditedCharacters) &&
              NSEqualRanges(observer->range, NSMakeRange(0, 7)),
              "raising replace: observer sees mask, range and delta of the change");

        // The same raise with no batch open: processed at once, exactly once.
        [storage setAttributedString: [[[NSAttributedString alloc] initWithString: @"Hello world"] autorelease]];
        observer->processed = 0;
        before = [storage length];
        raised = NO;
        @try {
            [storage replaceCharactersInRange: NSMakeRange(0, before) withAttributedString: raising];
        } @catch (NSException *exception) {
            raised = [[exception name] isEqualToString: @"TestReplaceException"];
        }
        CHECK(raised, "unbatched raising replace: the exception propagates");
        CHECK([[storage string] isEqualToString: @"changed"], "unbatched raising replace: the characters did change");
        CHECK(observer->processed == 1, "unbatched raising replace: processed exactly once");
        CHECK(observer->delta == -4 && NSEqualRanges(observer->range, NSMakeRange(0, 7)),
              "unbatched raising replace: observer sees delta -4 and range (0,7)");
        observer->processed = 0;
        [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"];
        CHECK(observer->processed == 1, "unbatched raising replace: a later single edit notifies once");
        [raising release];

        [[NSNotificationCenter defaultCenter] removeObserver: observer];
        [storage release];
        [observer release];
    }
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
