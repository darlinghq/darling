// Copyright (C) 2026 Lubos Dolezel
//
// An observer of NSTextStorageDidProcessEditingNotification that raises
// propagates its exception out of the edit (or of -endEditing) to the caller,
// and the storage keeps processing the edits made afterwards: each later
// edit, batched or not, posts the notifications again with its own edited
// range. No display needed. MRC.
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

static BOOL raises(void (^block)(void)) {
    @try {
        block();
    } @catch (NSException *exception) {
        return [[exception name] isEqualToString: @"TestObserverException"];
    }
    return NO;
}

int main(void) {
    @autoreleasepool {
        NSTextStorage *storage = [[NSTextStorage alloc] initWithString: @"Hello world"];
        Observer *observer = [[Observer alloc] init];
        [[NSNotificationCenter defaultCenter] addObserver: observer selector: @selector(didProcess:)
                                                     name: NSTextStorageDidProcessEditingNotification object: storage];

        observer->raiseNext = YES;
        CHECK(raises(^{ [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"]; }),
              "an observer's exception leaves a single edit");
        int before = observer->processed;
        [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"H"];
        CHECK(observer->processed == before + 1, "an edit after it is processed");

        observer->raiseNext = YES;
        CHECK(raises(^{
            [storage beginEditing];
            [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"];
            [storage endEditing];
        }), "an observer's exception leaves -endEditing");
        before = observer->processed;
        observer->lastRange = NSMakeRange(NSNotFound, 0);
        [storage beginEditing];
        [storage replaceCharactersInRange: NSMakeRange(6, 5) withString: @"there"];
        [storage endEditing];
        CHECK(observer->processed == before + 1, "a batch after it is processed");
        CHECK(NSEqualRanges(observer->lastRange, NSMakeRange(6, 5)), "the batch after it reports its own edited range");
        before = observer->processed;
        [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"];
        CHECK(observer->processed == before + 1, "a single edit after it is processed");

        [[NSNotificationCenter defaultCenter] removeObserver: observer];
        [observer release];
        [storage release];
    }
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
