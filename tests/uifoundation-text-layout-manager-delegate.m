// Copyright (C) 2026 Darling developers
//
// NSTextLayoutManager.delegate (public API, macOS 12), tested against the public documentation: the delegate is weak (not
// retained, and nil once it is gone), and textLayoutManager:textLayoutFragmentForLocation:inTextElement: supplies the layout fragment of each
// paragraph. A nil answer gets the default fragment; that is Darling's choice, since the Swift signature allows no nil.
// The other two delegate methods are declared but Darling's layout does not consult them yet.
// No display needed. Built without ARC: clang -framework AppKit uifoundation-text-layout-manager-delegate.m
#import <AppKit/AppKit.h>
#import <UIFoundation/NSTextElement.h>
#import <UIFoundation/NSTextLayoutManagerFragments.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

// The delegate is not in Darling's public headers yet; the selectors are the documented ones.
@interface NSTextLayoutManager (DelegateTest)
- (id) delegate;
- (void) setDelegate: (id) delegate;
@end

@interface CustomFragment : NSTextLayoutFragment
@end

@implementation CustomFragment
@end

@interface FragmentDelegate : NSObject  {
@public
    BOOL custom;
    BOOL badRange; // answers a fragment that covers no text, which is an error (Darling's choice)
    NSMutableArray *offsets;
    NSMutableArray *elementLengths;
}
@end

@implementation FragmentDelegate
- (instancetype) init {
    if ((self = [super init])) {
        custom = YES;
        offsets = [[NSMutableArray alloc] init];
        elementLengths = [[NSMutableArray alloc] init];
    }
    return self;
}
- (void) dealloc {
    [offsets release];
    [elementLengths release];
    [super dealloc];
}
- (NSTextLayoutFragment *) textLayoutManager: (NSTextLayoutManager *) manager
               textLayoutFragmentForLocation: (id<NSTextLocation>) location
                               inTextElement: (NSTextElement *) element {
    [offsets addObject: [NSNumber numberWithInteger: [[manager textContentManager] offsetFromLocation: [[manager documentRange] location] toLocation: location]]];
    [elementLengths addObject: [NSNumber numberWithInteger: [[(NSTextParagraph *) element attributedString] length]]];
    if (!custom)
        return nil;
    if (badRange) {
        NSTextRange *empty = [[[NSTextRange alloc] initWithLocation: location] autorelease];
        return [[[CustomFragment alloc] initWithTextElement: element range: empty] autorelease];
    }
    return [[[CustomFragment alloc] initWithTextElement: element range: nil] autorelease];
}
@end

// Has no delegate method at all.
@interface PlainDelegate : NSObject
@end

@implementation PlainDelegate
@end

static NSArray *layoutClasses(NSTextLayoutManager *lm) {
    NSMutableArray *classes = [NSMutableArray array];
    [lm ensureLayoutForRange: [lm documentRange]];
    [lm enumerateTextLayoutFragmentsFromLocation: [[lm documentRange] location]
                                         options: 0
                                      usingBlock: ^BOOL (NSTextLayoutFragment *fragment) {
        [classes addObject: NSStringFromClass([fragment class])];
        return YES;
    }];
    return classes;
}

// Reading the weak delegate (and a layout, which reads it) leaves an autorelease pending, as objc_loadWeak does, so each runs in
// a pool of its own: counting retains or deallocating the delegate afterwards would otherwise see it.
static NSArray *fragmentClasses(NSTextLayoutManager *lm) {
    NSArray *classes = nil;
    @autoreleasepool {
        classes = [layoutClasses(lm) retain];
    }
    return [classes autorelease];
}

static BOOL delegateIs(NSTextLayoutManager *lm, id expected) {
    @autoreleasepool {
        return [lm delegate] == expected;
    }
}

static NSTextLayoutManager *newManager(NSTextContentStorage **csOut) {
    NSTextContentStorage *cs = [[NSTextContentStorage alloc] init];
    NSTextLayoutManager *lm = [[NSTextLayoutManager alloc] init];
    [cs addTextLayoutManager: lm];
    NSTextContainer *c = [[NSTextContainer alloc] initWithSize: NSMakeSize(300, 1e7)];
    lm.textContainer = c;
    [c release];
    NSTextStorage *s = [[NSTextStorage alloc] initWithString: @"one\ntwo22\nthree"];
    cs.textStorage = s;
    [s release];
    *csOut = cs;
    return lm;
}

int main(void) {
    @autoreleasepool {
        NSTextContentStorage *cs;
        NSTextLayoutManager *lm = newManager(&cs);
        NSArray *expected = [NSArray arrayWithObjects: @"NSTextLayoutFragment", @"NSTextLayoutFragment", @"NSTextLayoutFragment", nil];

        CHECK(delegateIs(lm, nil), "no delegate before any set");
        CHECK([fragmentClasses(lm) isEqual: expected], "no delegate: default fragments");

        FragmentDelegate *delegate = [[FragmentDelegate alloc] init];
        NSUInteger retains = [delegate retainCount];
        [lm setDelegate: delegate];
        CHECK(delegateIs(lm, delegate), "delegate round trip");
        CHECK([delegate retainCount] == retains, "the delegate is not retained");
        if ([delegate retainCount] != retains)
            printf("  retainCount %lu, was %lu\n", (unsigned long) [delegate retainCount], (unsigned long) retains);

        // The fragments made before the delegate was set are kept until the layout is invalidated.
        [lm invalidateLayoutForRange: [lm documentRange]];
        NSArray *classes = fragmentClasses(lm);
        NSArray *custom = [NSArray arrayWithObjects: @"CustomFragment", @"CustomFragment", @"CustomFragment", nil];
        CHECK([classes isEqual: custom], "delegate fragment used for each paragraph");
        NSArray *offsets = [NSArray arrayWithObjects: [NSNumber numberWithInt: 0], [NSNumber numberWithInt: 4], [NSNumber numberWithInt: 10], nil];
        CHECK([delegate->offsets isEqual: offsets], "the delegate is given each paragraph's start location");
        NSArray *lengths = [NSArray arrayWithObjects: [NSNumber numberWithInt: 4], [NSNumber numberWithInt: 6], [NSNumber numberWithInt: 5], nil];
        CHECK([delegate->elementLengths isEqual: lengths], "the delegate is given each paragraph's element");

        delegate->custom = NO;
        [lm invalidateLayoutForRange: [lm documentRange]];
        CHECK([fragmentClasses(lm) isEqual: expected], "delegate answering nil: default fragments (Darling's choice)");

        // A delegate that answers a fragment covering no text raises instead of laying out for ever.
        delegate->custom = YES;
        delegate->badRange = YES;
        [lm invalidateLayoutForRange: [lm documentRange]];
        BOOL raised = NO;
        // The pool of its own pops whatever the raise left pending.
        @autoreleasepool {
            @try {
                fragmentClasses(lm);
            } @catch (NSException *e) {
                raised = [[e name] isEqualToString: NSInternalInconsistencyException];
            }
        }
        CHECK(raised, "a delegate fragment with a bad range raises NSInternalInconsistencyException (Darling's choice)");
        delegate->badRange = NO;

        // A delegate without the method gets the default fragments.
        PlainDelegate *plain = [[PlainDelegate alloc] init];
        [lm setDelegate: plain];
        [lm invalidateLayoutForRange: [lm documentRange]];
        CHECK([fragmentClasses(lm) isEqual: expected], "a delegate without the method: default fragments");
        [plain release];
        [lm setDelegate: nil];

        // Weak: once the delegate is deallocated the layout manager's delegate is nil and layout goes on with defaults.
        [lm setDelegate: delegate];
        [delegate release];
        CHECK(delegateIs(lm, nil), "a deallocated delegate reads back as nil");
        [lm invalidateLayoutForRange: [lm documentRange]];
        CHECK([fragmentClasses(lm) isEqual: expected], "layout after the delegate went away: default fragments");
        [lm setDelegate: nil];
        CHECK(delegateIs(lm, nil), "nil after setting nil");

        [lm release];
        [cs release];
    }
    if (failures == 0)
        printf("PASS uifoundation-text-layout-manager-delegate\n");
    return failures != 0;
}
