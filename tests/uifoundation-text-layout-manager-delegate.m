// Copyright (C) 2026 Darling developers
//
// NSTextLayoutManager.delegate (public API, macOS 12), tested against the public documentation: the delegate is weak (not
// retained), and textLayoutManager:textLayoutFragmentForLocation:inTextElement: supplies the layout fragment of each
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
    return [[[CustomFragment alloc] initWithTextElement: element range: nil] autorelease];
}
@end

static NSArray *fragmentClasses(NSTextLayoutManager *lm) {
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

        CHECK([lm delegate] == nil, "no delegate before any set");
        CHECK([fragmentClasses(lm) isEqual: expected], "no delegate: default fragments");

        FragmentDelegate *delegate = [[FragmentDelegate alloc] init];
        NSUInteger retains = [delegate retainCount];
        [lm setDelegate: delegate];
        CHECK([lm delegate] == delegate, "delegate round trip");
        CHECK([delegate retainCount] == retains, "the delegate is not retained");

        // The fragments made before the delegate was set are kept; a text change makes new ones.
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

        // Weak: the delegate going away elsewhere does not crash a later set to nil.
        [lm setDelegate: delegate];
        [delegate release];
        [lm setDelegate: nil];
        CHECK([lm delegate] == nil, "nil after setting nil");
        CHECK([fragmentClasses(lm) isEqual: expected], "no delegate again: default fragments");

        [lm release];
        [cs release];
    }
    if (failures == 0)
        printf("PASS uifoundation-text-layout-manager-delegate\n");
    return failures != 0;
}
