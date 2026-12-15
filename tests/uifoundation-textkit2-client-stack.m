// Copyright (C) 2026 Darling developers
//
// A TextKit 2 stack built by the client (content storage -> addTextLayoutManager: -> layoutManager.textContainer =
// container) and a text view made on that container with -initWithFrame:textContainer:.
// -[NSTextContainer textLayoutManager] answers the layout manager the container was given to; a content storage that gets
// another text storage moves the text views of its layout managers to it, as -[NSLayoutManager replaceTextStorage:] does.
// Provenance: macOS 26.1.0 (arm64) black-box probe P37 (p37-out.txt) for the view following textContentStorage.textStorage
// (cases 3 and 4) and for case 1, where a +textViewUsingTextLayoutManager: view follows it too; Darling does not follow
// there, and the check marked GAP records that. Checks marked "Darling's choice" were not probed.
// No display needed. Built without ARC: clang -framework AppKit uifoundation-textkit2-client-stack.m
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

@interface NSTextContainer (ClientStackTest)
- (NSTextLayoutManager *) textLayoutManager;
@end

// Like the container a client app subclasses: it answers no layout manager of its own.
@interface NilLayoutManagerContainer : NSTextContainer
@end

@implementation NilLayoutManagerContainer
- (NSLayoutManager *) layoutManager {
    return nil;
}
@end

@interface SizeObserver : NSObject
@end

@implementation SizeObserver
- (void) observeValueForKeyPath: (NSString *) keyPath ofObject: (id) object change: (NSDictionary *) change context: (void *) context {
}
@end

static NSTextContainer *newContainer(Class cls) {
    return [[cls alloc] initWithSize: NSMakeSize(300, 1e7)];
}

static void textLayoutManagerBackPointer(void) {
    NSTextContainer *c = newContainer([NSTextContainer class]);
    NSTextLayoutManager *lm = [[NSTextLayoutManager alloc] init];
    CHECK([c textLayoutManager] == nil, "container without a layout manager answers nil");
    lm.textContainer = c;
    CHECK([c textLayoutManager] == lm, "lm.textContainer = c: c.textLayoutManager == lm");
    lm.textContainer = nil;
    CHECK([c textLayoutManager] == nil, "lm.textContainer = nil clears it");

    // The Notes shape: a subclass whose -layoutManager is nil, observed with KVO.
    NSTextContainer *sub = newContainer([NilLayoutManagerContainer class]);
    SizeObserver *observer = [[SizeObserver alloc] init];
    [sub addObserver: observer forKeyPath: @"lineFragmentPadding" options: NSKeyValueObservingOptionNew context: NULL];
    lm.textContainer = sub;
    CHECK([sub layoutManager] == nil, "subclass -layoutManager stays nil");
    CHECK([sub textLayoutManager] == lm, "subclass observed with KVO: textLayoutManager == lm");
    [sub removeObserver: observer forKeyPath: @"lineFragmentPadding"];

    // Darling's choice: the container the layout manager left answers nil.
    lm.textContainer = c;
    CHECK([sub textLayoutManager] == nil, "old container answers nil after the layout manager moved (Darling's choice)");
    CHECK([c textLayoutManager] == lm, "new container answers the layout manager");

    // A second layout manager takes the container; the first one going away leaves the second.
    NSTextLayoutManager *lm2 = [[NSTextLayoutManager alloc] init];
    lm2.textContainer = c;
    CHECK([c textLayoutManager] == lm2, "lm2.textContainer = c: c.textLayoutManager == lm2");
    [lm release];
    CHECK([c textLayoutManager] == lm2, "releasing lm1 leaves c.textLayoutManager == lm2");
    [lm2 release];
    CHECK([c textLayoutManager] == nil, "releasing the last layout manager leaves nil, not a dangling pointer");

    [observer release];
    [sub release];
    [c release];
}

static void factoryViewIsNotAClientStack(void) {
    NSTextView *view = [NSTextView textViewUsingTextLayoutManager: YES];
    CHECK(view.textLayoutManager != nil, "factory view has a text layout manager");
    CHECK([view.textContainer textLayoutManager] == nil, "factory view's container: textLayoutManager stays nil");

    NSTextStorage *before = view.textStorage;
    NSTextStorage *s = [[NSTextStorage alloc] initWithString: @"abc"];
    view.textContentStorage.textStorage = s;
    // GAP: macOS follows the content storage here (P37 case 1); Darling points the content storage back at the view's.
    CHECK(view.textStorage == before, "GAP P37 case 1: factory view keeps its storage after cs.textStorage = S");
    [s release];
}

static void clientStackFollowsContentStorage(void) {
    NSTextContentStorage *cs = [[NSTextContentStorage alloc] init];
    NSTextLayoutManager *lm = [[NSTextLayoutManager alloc] init];
    [cs addTextLayoutManager: lm];
    NSTextContainer *c = newContainer([NilLayoutManagerContainer class]);
    lm.textContainer = c;
    NSTextView *view = [[NSTextView alloc] initWithFrame: NSMakeRect(0, 0, 300, 200) textContainer: c];
    CHECK([c textLayoutManager] == lm, "the view does not take the container's text layout manager away");

    NSTextStorage *s = [[NSTextStorage alloc] initWithString: @"abc"];
    cs.textStorage = s;
    CHECK(view.textStorage == s, "cs.textStorage = S: view.textStorage == S");
    CHECK([view.string isEqualToString: @"abc"], "cs.textStorage = S: view.string is S's");

    NSTextStorage *s2 = [[NSTextStorage alloc] initWithString: @"xy"];
    view.selectedRange = NSMakeRange(3, 0);
    cs.textStorage = s2;
    CHECK(view.textStorage == s2, "second storage: view.textStorage == S2");
    CHECK(view.selectedRange.location <= 2, "second storage: the selection is clamped to the shorter text");

    cs.textStorage = nil;
    CHECK(YES, "cs.textStorage = nil with an attached view does not crash");
    cs.textStorage = s;
    CHECK(view.textStorage == s, "storage set again after nil: the view follows");

    [view release];
    [c release];
    [lm release];
    [cs release];
    [s2 release];
    [s release];
}

static void containerTakenByAnotherManager(void) {
    NSTextContentStorage *cs1 = [[NSTextContentStorage alloc] init];
    NSTextContentStorage *cs2 = [[NSTextContentStorage alloc] init];
    NSTextLayoutManager *lm1 = [[NSTextLayoutManager alloc] init];
    NSTextLayoutManager *lm2 = [[NSTextLayoutManager alloc] init];
    [cs1 addTextLayoutManager: lm1];
    [cs2 addTextLayoutManager: lm2];
    NSTextContainer *c = newContainer([NilLayoutManagerContainer class]);
    lm1.textContainer = c;
    lm2.textContainer = c;
    NSTextView *view = [[NSTextView alloc] initWithFrame: NSMakeRect(0, 0, 300, 200) textContainer: c];
    NSTextStorage *s2 = [[NSTextStorage alloc] initWithString: @"two"];
    cs2.textStorage = s2;
    CHECK(view.textStorage == s2, "the manager that has the container moves the view");
    NSTextStorage *x = [[NSTextStorage alloc] initWithString: @"x"];
    cs1.textStorage = x;
    CHECK(view.textStorage == s2, "a manager whose container was taken leaves the view alone");

    [x release];
    [s2 release];
    [view release];
    [c release];
    [lm2 release];
    [lm1 release];
    [cs2 release];
    [cs1 release];
}

static void replaceTextStorageUnchanged(void) {
    NSTextStorage *s1 = [[NSTextStorage alloc] initWithString: @"hello world"];
    NSTextStorage *s2 = [[NSTextStorage alloc] initWithString: @"ab"];
    NSLayoutManager *lm = [[NSLayoutManager alloc] init];
    NSTextContainer *c = newContainer([NSTextContainer class]);
    [lm addTextContainer: c];
    [s1 addLayoutManager: lm];
    NSTextView *view = [[NSTextView alloc] initWithFrame: NSMakeRect(0, 0, 300, 200) textContainer: c];
    view.selectedRange = NSMakeRange(8, 0);
    [lm replaceTextStorage: s2];
    CHECK(view.textStorage == s2, "replaceTextStorage: the view follows");
    CHECK([lm textStorage] == s2 && [[s1 layoutManagers] count] == 0 && [[s2 layoutManagers] count] == 1,
          "replaceTextStorage: the layout manager moved");
    CHECK(view.selectedRange.location == 2 && view.selectedRange.length == 0, "replaceTextStorage: the selection is clamped");
    BOOL raised = NO;
    @try {
        [lm replaceTextStorage: nil];
    } @catch (NSException *e) {
        raised = [[e name] isEqualToString: NSInvalidArgumentException];
    }
    CHECK(raised, "replaceTextStorage: nil still raises");

    [view release];
    [c release];
    [lm release];
    [s2 release];
    [s1 release];
}

int main(void) {
    @autoreleasepool {
        textLayoutManagerBackPointer();
        factoryViewIsNotAClientStack();
        clientStackFollowsContentStorage();
        containerTakenByAnotherManager();
        replaceTextStorageUnchanged();
    }
    if (failures == 0)
        printf("PASS uifoundation-textkit2-client-stack\n");
    return failures != 0;
}
