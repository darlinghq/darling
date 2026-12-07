// Copyright (C) 2026 Lubos Dolezel
//
// A mutation that raises between -beginEditing and -endEditing inside
// -[NSTextStorage setAttributedString:] or -[NSTextContentStorage
// setAttributedString:] propagates to the caller, and the storage keeps
// processing the edits made afterwards: the batch is closed, so a later edit
// posts the processing notifications again. No display needed. MRC.
// The NSTextStorage checks pass on macOS 26.7.3 as well.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

// Raises once the storage is already being changed.
@interface RaisingAttributedString : NSAttributedString
@end

@implementation RaisingAttributedString
- (NSString *) string {
    return @"changed";
}
- (NSDictionary *) attributesAtIndex: (NSUInteger) index effectiveRange: (NSRangePointer) range {
    [NSException raise: @"TestBatchException" format: @"attributes raised"];
    return nil;
}
@end

// A storage whose bulk replacement raises, as a subclass may.
@interface RaisingStorage : NSTextStorage {
    NSMutableAttributedString *_contents;
}
@end

@implementation RaisingStorage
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
- (void) replaceCharactersInRange: (NSRange) range withAttributedString: (NSAttributedString *) other {
    [NSException raise: @"TestBatchException" format: @"replacement raised"];
}
- (void) fixAttributesInRange: (NSRange) range {
    // Not calling super keeps the attributes as they are.
}
@end

@interface Observer : NSObject {
@public
    int processed;
}
@end

@implementation Observer
- (void) didProcess: (NSNotification *) note {
    processed++;
}
@end

static BOOL raises(void (^block)(void)) {
    @try {
        block();
    } @catch (NSException *exception) {
        return [[exception name] isEqualToString: @"TestBatchException"];
    }
    return NO;
}

static void checkRecovers(const char *label, NSTextStorage *storage, Observer *observer) {
    char name[160];
    int before = observer->processed;
    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"J"];
    snprintf(name, sizeof name, "%s: a single edit after it is processed", label);
    CHECK(observer->processed == before + 1, name);

    before = observer->processed;
    [storage beginEditing];
    [storage replaceCharactersInRange: NSMakeRange(0, 1) withString: @"H"];
    [storage endEditing];
    snprintf(name, sizeof name, "%s: a batch after it is processed once", label);
    CHECK(observer->processed == before + 1, name);
}

int main(void) {
    @autoreleasepool {
        Observer *observer = [[Observer alloc] init];

        NSTextStorage *storage = [[NSTextStorage alloc] initWithString: @"Hello world"];
        [[NSNotificationCenter defaultCenter] addObserver: observer selector: @selector(didProcess:)
                                                     name: NSTextStorageDidProcessEditingNotification object: storage];
        RaisingAttributedString *raising = [[RaisingAttributedString alloc] init];
        CHECK(raises(^{ [storage setAttributedString: raising]; }),
              "NSTextStorage: an exception inside the batch of setAttributedString: propagates");
        checkRecovers("NSTextStorage", storage, observer);
        [raising release];
        [[NSNotificationCenter defaultCenter] removeObserver: observer];
        [storage release];

        RaisingStorage *custom = [[RaisingStorage alloc] initWithString: @"Hello world"];
        [[NSNotificationCenter defaultCenter] addObserver: observer selector: @selector(didProcess:)
                                                     name: NSTextStorageDidProcessEditingNotification object: custom];
        NSTextContentStorage *content = [[NSTextContentStorage alloc] init];
        [content setTextStorage: custom];
        NSAttributedString *value = [[NSAttributedString alloc] initWithString: @"new"];
        // macOS 26.7.3 does not send this storage's -replaceCharactersInRange:withAttributedString:
        // from -[NSTextContentStorage setAttributedString:], so nothing raises there; when the
        // replacement is sent and raises, the exception must be the storage's own.
        BOOL raisedOther = NO;
        @try {
            [content setAttributedString: value];
        } @catch (NSException *exception) {
            raisedOther = ![[exception name] isEqualToString: @"TestBatchException"];
        }
        CHECK(!raisedOther,
              "NSTextContentStorage: an exception inside the batch of setAttributedString: propagates unchanged");
        checkRecovers("NSTextContentStorage", custom, observer);
        [value release];
        [content release];
        [[NSNotificationCenter defaultCenter] removeObserver: observer];
        [custom release];

        [observer release];
    }
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
