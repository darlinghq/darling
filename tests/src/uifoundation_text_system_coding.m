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

// Implemented by UIFoundation, not declared by the AppKit header here.
@interface NSLayoutManager (Hyphenation)
- (float) hyphenationFactor;
- (void) setHyphenationFactor: (float) factor;
@end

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

// A layout manager with two containers over the styled text. Only settings the archive has keys for differ from the
// defaults.
static NSLayoutManager *textSystem(NSTextStorage *storage)
{
    NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
    [storage addLayoutManager: manager];
    NSTextContainer *first = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(120, 10000000)] autorelease];
    NSTextContainer *second = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(250, 10000000)] autorelease];
    [first setWidthTracksTextView: YES];
    [second setHeightTracksTextView: YES];
    [manager addTextContainer: first];
    [manager addTextContainer: second];
    return manager;
}

static NSRect usedRect(NSTextContainer *container)
{
    [[container layoutManager] ensureLayoutForTextContainer: container];
    return [[container layoutManager] usedRectForTextContainer: container];
}

static void expectSameSystem(NSLayoutManager *manager, NSLayoutManager *copy, const char *root)
{
    printf("  from the %s\n", root);
    expect(copy != nil && copy != manager && [[copy textContainers] count] == 2, "both containers come back");
    NSTextStorage *storage = [copy textStorage];
    expect(storage != nil && [[storage layoutManagers] count] == 1 &&
                   [[storage layoutManagers] objectAtIndex: 0] == copy,
           "the storage has the one copied layout manager");
    expect(sameText([manager textStorage], storage), "the storage keeps text and attributes");
    for (NSUInteger i = 0; i < [[copy textContainers] count]; i++) {
        NSTextContainer *a = [[manager textContainers] objectAtIndex: i];
        NSTextContainer *b = [[copy textContainers] objectAtIndex: i];
        expect([b layoutManager] == copy && [b textView] == nil, "a container leads back to the copy");
        expect([b containerSize].width == [a containerSize].width &&
                       [b widthTracksTextView] == [a widthTracksTextView] &&
                       [b heightTracksTextView] == [a heightTracksTextView] &&
                       [b lineFragmentPadding] == [a lineFragmentPadding],
               "width and tracking flags survive");
    }
    NSRect original = usedRect([[manager textContainers] objectAtIndex: 0]);
    NSRect copied = usedRect([[copy textContainers] objectAtIndex: 0]);
    expect(NSHeight(original) > 30 && NSEqualRects(original, copied), "the copy lays out to the same used rect");
}

static void test_archive_from_the_layout_manager(void)
{
    NSTextStorage *storage = styledStorage();
    NSLayoutManager *manager = textSystem(storage);
    NSArray *copies = roundTrip(@[ storage, manager ]);
    expectSameSystem(manager, [copies objectAtIndex: 1], "layout manager");
}

static void test_archive_from_a_container(void)
{
    NSTextStorage *storage = styledStorage();
    NSLayoutManager *manager = textSystem(storage);
    NSArray *copies = roundTrip(@[ storage, [[manager textContainers] objectAtIndex: 1] ]);
    NSTextContainer *copy = [copies objectAtIndex: 1];
    expect([[[copy layoutManager] textContainers] indexOfObjectIdenticalTo: copy] == 1,
           "the archived container is one of the copied layout manager's");
    expectSameSystem(manager, [copy layoutManager], "second container");
}

// Settings that only keys of our own carry.
static void test_settings_of_our_own_keys(void)
{
    NSTextStorage *storage = styledStorage();
    NSLayoutManager *manager = textSystem(storage);
    NSTextContainer *container = [[manager textContainers] objectAtIndex: 0];
    [container setContainerSize: NSMakeSize(120, 400)];
    [container setLineFragmentPadding: 0];
    [container setMaximumNumberOfLines: 3];
    [container setLineBreakMode: NSLineBreakByTruncatingTail];
    [manager setUsesFontLeading: YES];
    [manager setShowsInvisibleCharacters: YES];
    [manager setShowsControlCharacters: YES];
    [manager setAllowsNonContiguousLayout: YES];
    [manager setUsesDefaultHyphenation: YES];
    [manager setHyphenationFactor: 0.5];
    [manager setUsesScreenFonts: ![manager usesScreenFonts]];
    [manager setDefaultAttachmentScaling: NSImageScaleProportionallyDown];
    NSTextContainer *wide = [[manager textContainers] objectAtIndex: 1];
    [wide setContainerSize: NSMakeSize(CGFLOAT_MAX, CGFLOAT_MAX)];

    NSArray *copies = roundTrip(@[ storage, manager ]);
    NSLayoutManager *copy = [copies objectAtIndex: 1];
    NSTextContainer *other = [[copy textContainers] objectAtIndex: 0];
    expect(NSEqualSizes([other containerSize], NSMakeSize(120, 400)) && [other lineFragmentPadding] == 0 &&
                   [other maximumNumberOfLines] == 3 && [other lineBreakMode] == NSLineBreakByTruncatingTail,
           "container height, padding, line limit and line break mode survive");
    expect([copy usesFontLeading] && [copy showsInvisibleCharacters] && [copy showsControlCharacters] &&
                   [copy allowsNonContiguousLayout] && [copy usesDefaultHyphenation] && [copy hyphenationFactor] == 0.5f &&
                   [copy usesScreenFonts] == [manager usesScreenFonts] &&
                   [copy defaultAttachmentScaling] == NSImageScaleProportionallyDown,
           "layout manager settings survive");
    expect(NSEqualSizes([[[copy textContainers] objectAtIndex: 1] containerSize], NSMakeSize(CGFLOAT_MAX, CGFLOAT_MAX)),
           "an unlimited size stays finite");
    expect(NSEqualRects(usedRect(container), usedRect(other)), "a limited container lays out to the same used rect");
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
    run(test_archive_from_the_layout_manager, "test_archive_from_the_layout_manager raised");
    run(test_archive_from_a_container, "test_archive_from_a_container raised");
    run(test_settings_of_our_own_keys, "test_settings_of_our_own_keys raised");
    if (failures)
        printf("FAILED %d\n", failures);
    else
        printf("ALL PASSED\n");
    return failures != 0;
}
