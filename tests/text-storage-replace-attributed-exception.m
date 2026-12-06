// Copyright (C) 2026 Lubos Dolezel
//
// -[NSTextStorage replaceCharactersInRange:withAttributedString:] and
// -[NSTextStorage setAttributedString:] with an attributed string whose
// attributes cannot be read (attributesAtIndex:effectiveRange: raises): the
// exception reaches the caller and the storage is left as it was, with no edit
// recorded and nothing for the observers, and later edits are processed
// normally. Observed on macOS 26.7.3 and Mac OS X 10.14.4 (x86_64). A
// replacement that does not raise reports the same mask, range and delta as
// ever. No display needed. MRC.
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

static void reset(NSTextStorage *storage, Observer *observer) {
    [storage setAttributedString: [[[NSAttributedString alloc] initWithString: @"Hello world"] autorelease]];
    observer->processed = 0;
}

static void checkLaterEdit(const char *label, NSTextStorage *storage, Observer *observer) {
    char name[160];
    observer->processed = 0;
    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"];
    snprintf(name, sizeof name, "%s: a later single edit is processed once, with its own delta and range", label);
    CHECK(observer->processed == 1 && observer->delta == 0 && NSEqualRanges(observer->range, NSMakeRange(0, 1)), name);
    observer->processed = 0;
    [storage beginEditing];
    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"Hi, h"];
    [storage endEditing];
    snprintf(name, sizeof name, "%s: a later batch is processed once, with its own delta and range", label);
    CHECK(observer->processed == 1 && observer->delta == 4 && NSEqualRanges(observer->range, NSMakeRange(0, 5)), name);
}

static BOOL raises(void (^block)(void)) {
    @try {
        block();
    } @catch (NSException *exception) {
        return [[exception name] isEqualToString: @"TestReplaceException"];
    }
    return NO;
}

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

        RaisingAttributedString *raising = [[RaisingAttributedString alloc] init];

        // Inside a batch.
        reset(storage, observer);
        [storage beginEditing];
        CHECK(raises(^{ [storage replaceCharactersInRange: NSMakeRange(0, [storage length]) withAttributedString: raising]; }),
              "batched raising replace: the exception propagates");
        CHECK([[storage string] isEqualToString: @"Hello world"], "batched raising replace: the characters are unchanged");
        CHECK([storage changeInLength] == 0 && ([storage editedMask] & NSTextStorageEditedCharacters) == 0,
              "batched raising replace: no character edit is recorded");
        [storage endEditing];
        printf("INFO batched raising replace: notifications at -endEditing: %d\n", observer->processed);
        checkLaterEdit("batched raising replace", storage, observer);

        // With no batch open.
        reset(storage, observer);
        CHECK(raises(^{ [storage replaceCharactersInRange: NSMakeRange(0, [storage length]) withAttributedString: raising]; }),
              "unbatched raising replace: the exception propagates");
        CHECK([[storage string] isEqualToString: @"Hello world"], "unbatched raising replace: the characters are unchanged");
        CHECK(observer->processed == 0, "unbatched raising replace: observers are not notified");
        checkLaterEdit("unbatched raising replace", storage, observer);

        // setAttributedString: with the same string.
        reset(storage, observer);
        CHECK(raises(^{ [storage setAttributedString: raising]; }), "raising setAttributedString: the exception propagates");
        CHECK([[storage string] isEqualToString: @"Hello world"], "raising setAttributedString: the characters are unchanged");
        printf("INFO raising setAttributedString: notifications: %d\n", observer->processed);
        checkLaterEdit("raising setAttributedString", storage, observer);

        [raising release];
        [[NSNotificationCenter defaultCenter] removeObserver: observer];
        [storage release];
        [observer release];
    }
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
