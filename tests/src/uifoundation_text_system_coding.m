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
    copy = unarchiveHandWritten(bad, sizeof bad);
    expect([copy length] == 302 && [[copy attributesAtIndex: 0 effectiveRange: NULL] count] == 0,
           "a run past the end of the string loses the attributes, not the text");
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

// An attribute value that cannot be read back: its initWithCoder: raises, or answers nil.
@interface RaisingValue : NSObject <NSCoding>
@end
@implementation RaisingValue
- (void) encodeWithCoder: (NSCoder *) coder {
}
- (instancetype) initWithCoder: (NSCoder *) coder {
    [NSException raise: NSGenericException format: @"broken value"];
    return nil;
}
@end

@interface NilValue : NSObject <NSCoding>
@end
@implementation NilValue
- (void) encodeWithCoder: (NSCoder *) coder {
}
- (instancetype) initWithCoder: (NSCoder *) coder {
    [self release];
    return nil;
}
@end

// The storage and its layout manager.
static NSArray *brokenSystem(id value)
{
    NSTextStorage *storage = styledStorage();
    [storage addAttribute: @"TestBrokenValue" value: value range: NSMakeRange(2, 5)];
    return @[ storage, textSystem(storage) ];
}

// NSKeyedUnarchiver: all the attributes go, the rest of the archive is read.
static void expectLoadsWithoutAttributes(NSData *data, const char *what)
{
    NSArray *copies = [NSKeyedUnarchiver unarchiveObjectWithData: data];
    NSLayoutManager *copy = [copies objectAtIndex: 1];
    NSTextStorage *storage = [copy textStorage];
    expect([storage length] > 300 && [[storage attributesAtIndex: 0 effectiveRange: NULL] count] == 0 &&
                   [[copy textContainers] count] == 2 &&
                   [[[copy textContainers] objectAtIndex: 1] layoutManager] == copy,
           what);
}

static void test_broken_values_in_a_keyed_archive(void)
{
    expectLoadsWithoutAttributes([NSKeyedArchiver archivedDataWithRootObject: brokenSystem([[RaisingValue new] autorelease])],
                                 "a value that raises does not fail the archive");
    expectLoadsWithoutAttributes([NSKeyedArchiver archivedDataWithRootObject: brokenSystem([[NilValue new] autorelease])],
                                 "a value that reads as nil does not fail the archive");

    NSMutableData *data = [NSMutableData data];
    NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initForWritingWithMutableData: data] autorelease];
    [archiver setClassName: @"NoSuchAttributeClass" forClass: [NilValue class]];
    [archiver encodeObject: brokenSystem([[NilValue new] autorelease]) forKey: @"root"];
    [archiver finishEncoding];
    expectLoadsWithoutAttributes(data, "a value of a missing class does not fail the archive");
}

// UINibEncoder and UINibDecoder are UIFoundation's; AppKit's headers do not declare them.
@interface NSCoder (NibArchive)
- (instancetype) initForWritingWithMutableData: (NSMutableData *) data;
- (instancetype) initForReadingWithData: (NSData *) data;
- (void) finishEncoding;
@end

static void test_broken_values_in_a_nib_archive(void)
{
    for (id value in @[ [[RaisingValue new] autorelease], [[NilValue new] autorelease] ]) {
        NSMutableData *data = [NSMutableData data];
        NSCoder *encoder = [[[NSClassFromString(@"UINibEncoder") alloc] initForWritingWithMutableData: data] autorelease];
        NSTextStorage *storage = [brokenSystem(value) objectAtIndex: 0];
        [encoder encodeObject: storage forKey: @"root"];
        [encoder finishEncoding];
        NSCoder *decoder = [[[NSClassFromString(@"UINibDecoder") alloc] initForReadingWithData: data] autorelease];
        NSTextStorage *copy = [decoder decodeObjectForKey: @"root"];
        [storage removeAttribute: @"TestBrokenValue" range: NSMakeRange(0, [storage length])];
        expect(copy != nil && sameText(storage, copy), "a nib archive leaves out just the broken attribute");
    }
}

// The decoders after a caught one still read their own object, in an XML archive too.
static void test_broken_value_in_an_xml_archive(void)
{
    NSMutableData *data = [NSMutableData data];
    NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initForWritingWithMutableData: data] autorelease];
    [archiver setOutputFormat: NSPropertyListXMLFormat_v1_0];
    [archiver encodeObject: brokenSystem([[RaisingValue new] autorelease]) forKey: @"root"];
    [archiver finishEncoding];
    expectLoadsWithoutAttributes(data, "a value that raises does not fail an XML archive");
}

// An archive can name a font that lacks its characters; reading it replaces the font, as an edit would.
@interface HandWrittenFont : NSObject
@end
@implementation HandWrittenFont
- (void) encodeWithCoder: (NSCoder *) coder {
    [coder encodeObject: @"\u65e5\u672c" forKey: @"NSString"];
    [coder encodeObject: @{ NSFontAttributeName : [NSFont fontWithName: @"Courier" size: 12] } forKey: @"NSAttributes"];
}
@end

static void test_decoded_fonts_are_fixed(void)
{
    NSTextStorage *storage = [[[NSTextStorage alloc]
            initWithString: @"\u65e5\u672c"
                attributes: @{ NSFontAttributeName : [NSFont fontWithName: @"Courier" size: 12] }] autorelease];
    NSMutableData *data = [NSMutableData data];
    NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initForWritingWithMutableData: data] autorelease];
    [archiver setClassName: @"NSTextStorage" forClass: [HandWrittenFont class]];
    [archiver encodeObject: [[[HandWrittenFont alloc] init] autorelease] forKey: @"root"];
    [archiver finishEncoding];
    NSTextStorage *copy = [NSKeyedUnarchiver unarchiveObjectWithData: data];
    NSFont *font = [storage attribute: NSFontAttributeName atIndex: 0 effectiveRange: NULL];
    NSFont *decoded = [copy attribute: NSFontAttributeName atIndex: 0 effectiveRange: NULL];
    expect(decoded != nil && [[decoded fontName] isEqual: [font fontName]], "the decoded text has the fixed font");
}

static void test_storage_under_secure_coding(void)
{
    NSTextStorage *storage = styledStorage();
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject: storage];
    NSKeyedUnarchiver *unarchiver = [[[NSKeyedUnarchiver alloc] initForReadingWithData: data] autorelease];
    [unarchiver setRequiresSecureCoding: YES];
    NSTextStorage *copy = [unarchiver decodeObjectOfClass: [NSTextStorage class] forKey: NSKeyedArchiveRootObjectKey];
    expect(sameText(storage, copy), "secure coding reads the attributes");
}

static void test_textkit2_container_keeps_its_text(void)
{
    NSTextContentStorage *content = [[[NSTextContentStorage alloc] init] autorelease];
    NSTextLayoutManager *textLayoutManager = [[[NSTextLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithSize: NSMakeSize(100, 1000)] autorelease];
    [content addTextLayoutManager: textLayoutManager];
    [textLayoutManager setTextContainer: container];
    [[content textStorage] setAttributedString: styledStorage()];

    NSArray *copies = roundTrip(@[ [content textStorage], container ]);
    NSTextContainer *copy = [copies objectAtIndex: 1];
    expect([copy layoutManager] != nil && sameText([content textStorage], [[copy layoutManager] textStorage]),
           "a TextKit 2 container comes back with its text");
}

@interface TextDelegate : NSObject <NSCoding>
@end
@implementation TextDelegate
- (void) encodeWithCoder: (NSCoder *) coder {
}
- (instancetype) initWithCoder: (NSCoder *) coder {
    return [self init];
}
@end

// Delegates are kept only when the archive holds them anyway.
static void test_delegates_are_conditional(void)
{
    NSTextStorage *storage = styledStorage();
    NSLayoutManager *manager = textSystem(storage);
    TextDelegate *delegate = [[[TextDelegate alloc] init] autorelease];
    [storage setDelegate: (id) delegate];
    [manager setDelegate: (id) delegate];

    NSArray *copies = roundTrip(@[ storage, manager ]);
    NSLayoutManager *alone = [copies objectAtIndex: 1];
    expect([alone delegate] == nil && [[alone textStorage] delegate] == nil, "a delegate alone is not archived");

    NSArray *both = roundTrip(@[ storage, manager, delegate ]);
    NSLayoutManager *copy = [both objectAtIndex: 1];
    expect([copy delegate] == [both objectAtIndex: 2] && [[copy textStorage] delegate] == [both objectAtIndex: 2],
           "a delegate that is archived anyway is connected");
}

static void test_storage_through_a_typedstream(void)
{
    NSTextStorage *storage = styledStorage();
    [storage removeAttribute: NSAttachmentAttributeName range: NSMakeRange(0, [storage length])];
    NSTextStorage *copy = [NSUnarchiver unarchiveObjectWithData: [NSArchiver archivedDataWithRootObject: storage]];
    expect([copy isKindOfClass: [NSTextStorage class]] && [[copy string] isEqual: [storage string]],
           "NSArchiver keeps the text");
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
    run(test_broken_values_in_a_keyed_archive, "test_broken_values_in_a_keyed_archive raised");
    run(test_broken_values_in_a_nib_archive, "test_broken_values_in_a_nib_archive raised");
    run(test_broken_value_in_an_xml_archive, "test_broken_value_in_an_xml_archive raised");
    run(test_decoded_fonts_are_fixed, "test_decoded_fonts_are_fixed raised");
    run(test_textkit2_container_keeps_its_text, "test_textkit2_container_keeps_its_text raised");
    run(test_delegates_are_conditional, "test_delegates_are_conditional raised");
    run(test_storage_through_a_typedstream, "test_storage_through_a_typedstream raised");
    run(test_storage_under_secure_coding, "test_storage_under_secure_coding raised");
    if (failures)
        printf("FAILED %d\n", failures);
    else
        printf("ALL PASSED\n");
    return failures != 0;
}
