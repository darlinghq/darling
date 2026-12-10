// Copyright (C) 2026 Lubos Dolezel
//
// When an observer of NSTextStorageDidProcessEditingNotification raises, the
// exception propagates out of the edit (or -endEditing) and the storage stays
// in editing mode: a subsequent plain or batched edit remains buffered until
// one extra -endEditing closes the interrupted edit, after which plain edits
// process normally again. Matches macOS 26.7.3 and Mac OS X 10.14.4. MRC.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

@interface Observer : NSObject {
@public
    int processed;
    NSRange lastRange;
    BOOL raiseNext;
}
@end

@implementation Observer
- (void) didProcess: (NSNotification *) note {
    processed++;
    lastRange = [(NSTextStorage *) [note object] editedRange];
    if (raiseNext) {
        raiseNext = NO;
        [NSException raise: @"TestObserverException" format: @"observer raised"];
    }
}
@end

static void checkRecoverySequence(NSTextStorage *storage, Observer *observer, const char *label) {
    int before = observer->processed;

    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"H"];
    CHECK(observer->processed == before, "plain edit after exception stays buffered");

    [storage beginEditing];
    [storage replaceCharactersInRange: NSMakeRange(6, 5) withString: @"there"];
    [storage endEditing];
    CHECK(observer->processed == before, "batch after exception stays buffered");

    [storage endEditing];
    CHECK(observer->processed == before + 1, "one extra endEditing processes buffered edits");

    observer->lastRange = NSMakeRange(NSNotFound, 0);
    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"];
    CHECK(observer->processed == before + 2, "plain edit after recovery is processed");
    CHECK(NSEqualRanges(observer->lastRange, NSMakeRange(0, 1)), label);
}

int main(void) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSTextStorage *storage = [[NSTextStorage alloc] initWithString: @"Hello world"];
    Observer *observer = [[Observer alloc] init];
    [[NSNotificationCenter defaultCenter] addObserver: observer
                                             selector: @selector(didProcess:)
                                                 name: NSTextStorageDidProcessEditingNotification
                                               object: storage];

    BOOL caught = NO;
    observer->raiseNext = YES;
    @try {
        [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"];
    } @catch (NSException *exception) {
        caught = [[exception name] isEqualToString: @"TestObserverException"];
    }
    CHECK(caught, "an observer's exception leaves a single edit");
    checkRecoverySequence(storage, observer, "plain edit after single-edit recovery reports its own edited range");

    caught = NO;
    observer->raiseNext = YES;
    @try {
        [storage beginEditing];
        [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"K"];
        [storage endEditing];
    } @catch (NSException *exception) {
        caught = [[exception name] isEqualToString: @"TestObserverException"];
    }
    CHECK(caught, "an observer's exception leaves -endEditing");
    checkRecoverySequence(storage, observer, "plain edit after batch-edit recovery reports its own edited range");

    [[NSNotificationCenter defaultCenter] removeObserver: observer];
    [observer release];
    [storage release];
    [pool release];
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
