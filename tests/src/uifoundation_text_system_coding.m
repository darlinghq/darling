// CFLAGS: -framework AppKit
// Copyright (C) 2027 Cristian Magherusan-Stanciu
//
// Keyed archiving of the text system (UIFoundation): what NSKeyedArchiver writes comes back with the same text,
// attributes and settings. The attribute keys are those of swift-corelibs-foundation's NSAttributedString, and
// HandWrittenStorage writes them one by one, so the decoder is not only checked against our own encoder.
//
// Prints PASS or FAIL lines, then ALL PASSED or FAILED n.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    fflush(stdout);
    if (!ok)
        failures++;
}

static id roundTrip(id object)
{
    return [NSKeyedUnarchiver unarchiveObjectWithData: [NSKeyedArchiver archivedDataWithRootObject: object]];
}

// Whether both hold the same text with equal values of the attributes at every index. Attachments have no equality of
// their own, so they are compared by what they archive, and fonts by name and size.
static BOOL sameText(NSAttributedString *a, NSAttributedString *b)
{
    if (![[a string] isEqualToString: [b string]])
        return NO;
    for (NSUInteger i = 0; i < [a length]; i++) {
        NSDictionary *one = [a attributesAtIndex: i effectiveRange: NULL];
        NSDictionary *other = [b attributesAtIndex: i effectiveRange: NULL];
        if ([one count] != [other count])
            return NO;
        for (NSString *name in one) {
            id value = [one objectForKey: name], copy = [other objectForKey: name];
            if ([value isKindOfClass: [NSTextAttachment class]]) {
                if (![copy isKindOfClass: [NSTextAttachment class]] ||
                    ![[value contents] isEqual: [copy contents]] || ![[value fileType] isEqual: [copy fileType]] ||
                    !NSEqualRects(NSRectFromCGRect([value bounds]), NSRectFromCGRect([copy bounds])))
                    return NO;
            } else if ([value isKindOfClass: [NSFont class]]) {
                // A font has no equality of its own either.
                if (![[value fontName] isEqual: [copy fontName]] || [value pointSize] != [copy pointSize])
                    return NO;
            } else if (![value isEqual: copy]) {
                printf("  %s differs at %lu: %s, %s\n", [name UTF8String], (unsigned long) i,
                       [[value description] UTF8String], [[copy description] UTF8String]);
                return NO;
            }
        }
    }
    return YES;
}

// Text with repeated and distinct runs, one longer than a byte can count.
static NSTextStorage *styledStorage(void)
{
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setAlignment: NSTextAlignmentCenter];
    [style setHeadIndent: 7];
    [style setParagraphSpacing: 3];
    NSDictionary *plain = @{ NSFontAttributeName : [NSFont userFontOfSize: 13] };
    NSDictionary *fancy = @{
        NSFontAttributeName : [NSFont boldSystemFontOfSize: 18],
        NSForegroundColorAttributeName : [NSColor colorWithCalibratedRed: 1 green: 0 blue: 0 alpha: 1],
        NSParagraphStyleAttributeName : style,
        NSLinkAttributeName : [NSURL URLWithString: @"https://www.darlinghq.org/"],
        NSUnderlineStyleAttributeName : @1,
    };
    NSString *longRun = [@"" stringByPaddingToLength: 300 withString: @"word " startingAtIndex: 0];
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: longRun attributes: plain] autorelease];
    for (NSDictionary *attributes in @[ fancy, plain ]) {
        NSAttributedString *run = [[[NSAttributedString alloc] initWithString: @"run " attributes: attributes] autorelease];
        [storage appendAttributedString: run];
    }
    NSTextAttachment *attachment =
            [[[NSTextAttachment alloc] initWithData: [@"data" dataUsingEncoding: NSUTF8StringEncoding]
                                             ofType: @"public.plain-text"] autorelease];
    [attachment setBounds: CGRectMake(0, 0, 12, 12)];
    [storage appendAttributedString: [NSAttributedString attributedStringWithAttachment: attachment]];
    return storage;
}

static void test_storage_keeps_attributes(void)
{
    NSTextStorage *storage = styledStorage();
    NSTextStorage *copy = roundTrip(storage);
    expect([copy isKindOfClass: [NSTextStorage class]], "a text storage unarchives as a text storage");
    expect(sameText(storage, copy), "text and attributes of several runs survive");

    NSTextStorage *one = [[[NSTextStorage alloc]
            initWithString: @"one run"
                attributes: @{ NSFontAttributeName : [NSFont userFontOfSize: 20] }] autorelease];
    expect(sameText(one, roundTrip(one)), "a single run survives");

    NSTextStorage *empty = roundTrip([[[NSTextStorage alloc] init] autorelease]);
    expect([empty isKindOfClass: [NSTextStorage class]] && [empty length] == 0, "an empty storage survives");
}

// Writes the attributed string keys itself: 300 characters of one dictionary, 2 of another.
@interface HandWrittenStorage : NSObject {
@public
    NSData *runs;
}
@end

@implementation HandWrittenStorage
- (void) encodeWithCoder: (NSCoder *) coder {
    [coder encodeObject: [@"" stringByPaddingToLength: 302 withString: @"a" startingAtIndex: 0] forKey: @"NSString"];
    [coder encodeObject: @[ @{ @"first" : @1 }, @{ @"second" : @2 } ] forKey: @"NSAttributes"];
    [coder encodeObject: runs forKey: @"NSAttributeInfo"];
}
@end

static id unarchiveHandWritten(const uint8_t *bytes, NSUInteger length)
{
    HandWrittenStorage *fake = [[[HandWrittenStorage alloc] init] autorelease];
    fake->runs = [NSData dataWithBytes: bytes length: length];
    NSMutableData *data = [NSMutableData data];
    NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initForWritingWithMutableData: data] autorelease];
    [archiver setClassName: @"NSTextStorage" forClass: [HandWrittenStorage class]];
    [archiver encodeObject: fake forKey: @"root"];
    [archiver finishEncoding];
    return [NSKeyedUnarchiver unarchiveObjectWithData: data];
}

static void test_storage_decodes_the_run_table(void)
{
    const uint8_t good[] = {0xac, 0x02, 0x00, 0x02, 0x01};
    NSTextStorage *copy = unarchiveHandWritten(good, sizeof good);
    NSRange first = NSMakeRange(0, 0), second = NSMakeRange(0, 0);
    expect([copy length] == 302 &&
                   [[[copy attributesAtIndex: 0 effectiveRange: &first] objectForKey: @"first"] isEqual: @1] &&
                   [[[copy attributesAtIndex: 300 effectiveRange: &second] objectForKey: @"second"] isEqual: @2] &&
                   NSEqualRanges(first, NSMakeRange(0, 300)) && NSEqualRanges(second, NSMakeRange(300, 2)),
           "runs of a hand written archive are read");

    const uint8_t bad[] = {0xac, 0x02, 0x00, 0x03, 0x01};
    BOOL raised = NO;
    @try {
        unarchiveHandWritten(bad, sizeof bad);
    } @catch (NSException *exception) {
        raised = [[exception name] isEqualToString: NSInvalidArgumentException];
    }
    expect(raised, "a run past the end of the string is refused");
}

static void run(void (*test)(void), const char *name)
{
    @autoreleasepool {
        @try {
            test();
        } @catch (NSException *exception) {
            printf("  %s\n", [[exception description] UTF8String]);
            expect(NO, name);
        }
    }
}

int main(void)
{
    run(test_storage_keeps_attributes, "test_storage_keeps_attributes raised");
    run(test_storage_decodes_the_run_table, "test_storage_decodes_the_run_table raised");
    if (failures)
        printf("FAILED %d\n", failures);
    else
        printf("ALL PASSED\n");
    return failures != 0;
}
