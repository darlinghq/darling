// Copyright (C) 2026 Darling developers
//
// NSTextContentManager.delegate and the NSTextContentStorage delegate (public API, macOS 12), tested against the public
// documentation: the delegate is weak (not retained, nil once it is gone); textContentStorage:textParagraphWithRange: supplies
// the paragraph element of each paragraph; textContentManager:shouldEnumerateTextElement:options: skips the elements it
// rejects in -enumerateTextElementsFromLocation:options:usingBlock:. Darling's choices, not probed: nil gets the default
// paragraph, a paragraph of other text keeps the storage range, and layout does not consult shouldEnumerate.
// No display needed. Built without ARC: clang -framework AppKit uifoundation-text-content-storage-delegate.m
#import <AppKit/AppKit.h>
#import <UIFoundation/NSTextElement.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

// The delegate is not in Darling's public headers yet; the selectors are the documented ones.
@interface NSTextContentManager (DelegateTest)
- (id) delegate;
- (void) setDelegate: (id) delegate;
@end

@interface CustomParagraph : NSTextParagraph
@end

@implementation CustomParagraph
@end

@interface ParagraphDelegate : NSObject {
@public
    BOOL custom;
    BOOL wrongText;      // answers a paragraph of other (display) text
    BOOL rejectSecond;   // shouldEnumerate answers NO for the second paragraph
    NSMutableArray *asked;
}
@end

@implementation ParagraphDelegate
- (instancetype) init {
    if ((self = [super init])) {
        custom = YES;
        asked = [[NSMutableArray alloc] init];
    }
    return self;
}
- (void) dealloc {
    [asked release];
    [super dealloc];
}
- (NSTextParagraph *) textContentStorage: (NSTextContentStorage *) storage textParagraphWithRange: (NSRange) range {
    [asked addObject: NSStringFromRange(range)];
    if (!custom)
        return nil;
    NSAttributedString *text = wrongText ? [[[NSAttributedString alloc] initWithString: @"?"] autorelease]
                                         : [[storage textStorage] attributedSubstringFromRange: range];
    return [[[CustomParagraph alloc] initWithAttributedString: text] autorelease];
}
- (BOOL) textContentManager: (NSTextContentManager *) manager shouldEnumerateTextElement: (NSTextElement *) element
                    options: (NSTextContentManagerEnumerationOptions) options {
    return !(rejectSecond && [manager offsetFromLocation: [[manager documentRange] location] toLocation: [[element elementRange] location]] == 4);
}
@end

// Has no delegate method at all.
@interface PlainDelegate : NSObject
@end

@implementation PlainDelegate
@end

// Each element as "Class start-end"; the delegate is read (autoreleased, as objc_loadWeak does) in a pool of its own, so
// counting retains or deallocating the delegate afterwards does not see it.
static NSArray *elements(NSTextContentStorage *cs) {
    NSMutableArray *result = [[NSMutableArray alloc] init];
    @autoreleasepool {
        [cs enumerateTextElementsFromLocation: nil
                                      options: NSTextContentManagerEnumerationOptionsNone
                                   usingBlock: ^BOOL (NSTextElement *element) {
            NSTextRange *range = [element elementRange];
            NSInteger start = [cs offsetFromLocation: [[cs documentRange] location] toLocation: [range location]];
            NSInteger end = [cs offsetFromLocation: [[cs documentRange] location] toLocation: [range endLocation]];
            [result addObject: [NSString stringWithFormat: @"%@ %ld-%ld", NSStringFromClass([element class]), (long) start, (long) end]];
            return YES;
        }];
    }
    return [result autorelease];
}

static BOOL delegateIs(NSTextContentStorage *cs, id expected) {
    @autoreleasepool {
        return [cs delegate] == expected;
    }
}

static NSArray *strings(NSString *first, NSString *second, NSString *third) {
    NSMutableArray *a = [NSMutableArray array];
    if (first)
        [a addObject: first];
    if (second)
        [a addObject: second];
    if (third)
        [a addObject: third];
    return a;
}

int main(void) {
    @autoreleasepool {
        NSTextContentStorage *cs = [[NSTextContentStorage alloc] init];
        NSTextStorage *s = [[NSTextStorage alloc] initWithString: @"one\ntwo22\nthree"];
        cs.textStorage = s;
        [s release];
        NSArray *defaults = strings(@"NSTextParagraph 0-4", @"NSTextParagraph 4-10", @"NSTextParagraph 10-15");
        NSArray *customs = strings(@"CustomParagraph 0-4", @"CustomParagraph 4-10", @"CustomParagraph 10-15");

        CHECK(delegateIs(cs, nil), "no delegate before any set");
        CHECK([elements(cs) isEqual: defaults], "no delegate: default paragraphs");

        ParagraphDelegate *delegate = [[ParagraphDelegate alloc] init];
        NSUInteger retains = [delegate retainCount];
        [cs setDelegate: delegate];
        CHECK(delegateIs(cs, delegate), "delegate round trip");
        CHECK([delegate retainCount] == retains, "the delegate is not retained");
        if ([delegate retainCount] != retains)
            printf("  retainCount %lu, was %lu\n", (unsigned long) [delegate retainCount], (unsigned long) retains);

        NSArray *seen = elements(cs);
        CHECK([seen isEqual: customs], "delegate paragraph used for each paragraph, with the paragraph's range");
        if (![seen isEqual: customs])
            printf("  got %s\n", [[seen description] UTF8String]);
        NSArray *asked = strings(@"{0, 4}", @"{4, 6}", @"{10, 5}");
        CHECK([delegate->asked isEqual: asked], "the delegate is given each paragraph's character range");

        delegate->custom = NO;
        CHECK([elements(cs) isEqual: defaults], "delegate answering nil: default paragraphs (Darling's choice)");

        delegate->custom = YES;
        delegate->rejectSecond = YES;
        NSArray *filtered = strings(@"CustomParagraph 0-4", @"CustomParagraph 10-15", nil);
        seen = elements(cs);
        CHECK([seen isEqual: filtered], "shouldEnumerateTextElement: NO skips the element and goes on");
        if (![seen isEqual: filtered])
            printf("  got %s\n", [[seen description] UTF8String]);
        delegate->rejectSecond = NO;

        // A paragraph of other text is accepted: the element keeps the range of the characters it stands for.
        delegate->wrongText = YES;
        seen = elements(cs);
        CHECK([seen isEqual: customs], "a paragraph of other text keeps the storage ranges (Darling's choice)");
        if (![seen isEqual: customs])
            printf("  got %s\n", [[seen description] UTF8String]);
        BOOL laidOut = NO;
        @autoreleasepool {
            NSTextLayoutManager *lm = [[NSTextLayoutManager alloc] init];
            [cs addTextLayoutManager: lm];
            NSTextContainer *c = [[NSTextContainer alloc] initWithSize: NSMakeSize(300, 1e7)];
            lm.textContainer = c;
            [lm ensureLayoutForRange: [lm documentRange]];
            laidOut = YES;
            [cs removeTextLayoutManager: lm];
            [c release];
            [lm release];
        }
        CHECK(laidOut, "layout with a paragraph of other text does not crash");
        delegate->wrongText = NO;

        // A delegate without the methods gets the default paragraphs.
        PlainDelegate *plain = [[PlainDelegate alloc] init];
        [cs setDelegate: plain];
        CHECK([elements(cs) isEqual: defaults], "a delegate without the methods: default paragraphs");
        [plain release];
        [cs setDelegate: nil];

        // Weak: once the delegate is deallocated the content storage's delegate is nil and enumeration goes on with defaults.
        [cs setDelegate: delegate];
        [delegate release];
        CHECK(delegateIs(cs, nil), "a deallocated delegate reads back as nil");
        CHECK([elements(cs) isEqual: defaults], "enumeration after the delegate went away: default paragraphs");
        [cs setDelegate: nil];
        CHECK(delegateIs(cs, nil), "nil after setting nil");

        [cs release];
    }
    if (failures == 0)
        printf("PASS uifoundation-text-content-storage-delegate\n");
    return failures != 0;
}
