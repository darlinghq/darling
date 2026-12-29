// Copyright (C) 2026 Lubos Dolezel
// CFLAGS: -framework Foundation -framework AppKit
// Keyed paragraph-style archives observed through public API on macOS 26.7.3.
#import <AppKit/AppKit.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

@interface NSObject (ParagraphStyleSecureCodingTest)
+ (BOOL) supportsSecureCoding;
@end

// private properties, which macOS has but does not declare
@interface NSParagraphStyle (ParagraphStylePrivateTest)
- (BOOL) isFullyJustified;
- (BOOL) spansAllLines;
- (NSInteger) compositionLanguage;
- (NSLineBreakMode) secondaryLineBreakMode;
- (NSInteger) headerLevel;
@end

static int failures;

// Some checks cover what only Darling does: reading its earlier documents, and keeping what macOS would drop.
static BOOL onDarling(void)
{
    return access("/Volumes/SystemRoot", F_OK) == 0;
}

static void expect(BOOL condition, const char *format, ...) __attribute__((format(printf, 2, 3)));
static void expect(BOOL condition, const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    printf("%s ", condition ? "PASS" : "FAIL");
    vprintf(format, ap);
    printf("\n");
    va_end(ap);
    if (!condition)
        failures++;
}

static NSString *uidXML(unsigned value)
{
    return [NSString stringWithFormat: @"<dict><key>CF$UID</key><integer>%u</integer></dict>", value];
}

static NSData *shortParagraphArchive(NSString *className, NSString *fields, NSString *extraObjects)
{
    NSString *classes = [className isEqual: @"NSMutableParagraphStyle"]
            ? @"<string>NSMutableParagraphStyle</string><string>NSParagraphStyle</string><string>NSObject</string>"
            : @"<string>NSParagraphStyle</string><string>NSObject</string>";
    NSString *xml = [NSString stringWithFormat:
            @"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
             "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">"
             "<plist version=\"1.0\"><dict>"
             "<key>$archiver</key><string>NSKeyedArchiver</string>"
             "<key>$objects</key><array><string>$null</string>"
             "<dict>%@<key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array>%@</array><key>$classname</key><string>%@</string></dict>"
             "%@</array><key>$top</key><dict><key>root</key>%@</dict>"
             "<key>$version</key><integer>100000</integer></dict></plist>",
            fields, uidXML(2), classes, className, extraObjects ? extraObjects : @"", uidXML(1)];
    return [xml dataUsingEncoding: NSUTF8StringEncoding];
}

static id decodeShortArchive(NSString *className, NSString *fields, NSString *extraObjects)
{
    @try {
        return [NSKeyedUnarchiver unarchiveObjectWithData: shortParagraphArchive(className, fields, extraObjects)];
    } @catch (NSException *exception) {
        return nil;
    }
}

static void addInteger(NSMutableString *fields, NSString *key, long long value)
{
    [fields appendFormat: @"<key>%@</key><integer>%lld</integer>", key, value];
}

static void addReal(NSMutableString *fields, NSString *key, double value)
{
    [fields appendFormat: @"<key>%@</key><real>%.17g</real>", key, value];
}

static void addUID(NSMutableString *fields, NSString *key, unsigned value)
{
    [fields appendFormat: @"<key>%@</key>%@", key, uidXML(value)];
}

static void addBool(NSMutableString *fields, NSString *key, BOOL value)
{
    [fields appendFormat: @"<key>%@</key><%@/>", key, value ? @"true" : @"false"];
}

typedef enum {
    FixtureDefault, FixtureMutableDefault, FixtureAlignment, FixtureAllowsTightening,
    FixtureDefaultTabInterval, FixtureDirection, FixtureFirstLineIndent, FixtureHeadIndent,
    FixtureHeaderLevel, FixtureHyphenation, FixtureLineHeightMultiple, FixtureLineSpacing,
    FixtureLineBreak, FixtureMaximumLineHeight, FixtureMinimumLineHeight, FixtureParagraphSpacing,
    FixtureParagraphSpacingBefore, FixtureTailIndent, FixtureTightening, FixtureEverything
} FixtureKind;

typedef struct {
    const char *name;
    FixtureKind kind;
    double value;
} Fixture;

static const Fixture simpleFixtures[] = {
    {"alignment-0", FixtureAlignment, 0}, {"alignment-1", FixtureAlignment, 1},
    {"alignment-2", FixtureAlignment, 2}, {"alignment-3", FixtureAlignment, 3},
    {"alignment-4", FixtureAlignment, 4}, {"allowsTightening-no", FixtureAllowsTightening, 0},
    {"allowsTightening-yes", FixtureAllowsTightening, 1}, {"default", FixtureDefault, 0},
    {"defaultTabInterval", FixtureDefaultTabInterval, 11.5}, {"direction-1", FixtureDirection, -1},
    {"direction0", FixtureDirection, 0}, {"direction1", FixtureDirection, 1},
    {"everything", FixtureEverything, 0}, {"firstLineHeadIndent", FixtureFirstLineIndent, 8.5},
    {"headIndent", FixtureHeadIndent, 6.5}, {"headerLevel", FixtureHeaderLevel, 2},
    {"hyphenationFactor", FixtureHyphenation, .75}, {"lineHeightMultiple", FixtureLineHeightMultiple, 1.25},
    {"lineSpacing", FixtureLineSpacing, 3.5}, {"linebreak-0", FixtureLineBreak, 0},
    {"linebreak-1", FixtureLineBreak, 1}, {"linebreak-2", FixtureLineBreak, 2},
    {"linebreak-3", FixtureLineBreak, 3}, {"linebreak-4", FixtureLineBreak, 4},
    {"linebreak-5", FixtureLineBreak, 5}, {"maximumLineHeight", FixtureMaximumLineHeight, 10.5},
    {"minimumLineHeight", FixtureMinimumLineHeight, 9.5}, {"mutable-default", FixtureMutableDefault, 0},
    {"paragraphSpacing", FixtureParagraphSpacing, 4.5},
    {"paragraphSpacingBefore", FixtureParagraphSpacingBefore, 5.5},
    {"tailIndent", FixtureTailIndent, -7.5}, {"tighteningFactor", FixtureTightening, .125}
};

// By the archived number, which is that of x86_64 on arm64 too.
static const NSTextAlignment alignments[] = {NSTextAlignmentLeft, NSTextAlignmentRight, NSTextAlignmentCenter,
                                             NSTextAlignmentJustified, NSTextAlignmentNatural};

static NSMutableParagraphStyle *styleForFixture(const Fixture *fixture)
{
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    switch (fixture->kind) {
    case FixtureAlignment: [style setAlignment: alignments[(int) fixture->value]]; break;
    case FixtureAllowsTightening: [style setAllowsDefaultTighteningForTruncation: fixture->value != 0]; break;
    case FixtureDefaultTabInterval: [style setDefaultTabInterval: fixture->value]; break;
    case FixtureDirection: [style setBaseWritingDirection: (NSWritingDirection) fixture->value]; break;
    case FixtureFirstLineIndent: [style setFirstLineHeadIndent: fixture->value]; break;
    case FixtureHeadIndent: [style setHeadIndent: fixture->value]; break;
    case FixtureHeaderLevel: [style setHeaderLevel: (NSInteger) fixture->value]; break;
    case FixtureHyphenation: [style setHyphenationFactor: fixture->value]; break;
    case FixtureLineHeightMultiple: [style setLineHeightMultiple: fixture->value]; break;
    case FixtureLineSpacing: [style setLineSpacing: fixture->value]; break;
    case FixtureLineBreak: [style setLineBreakMode: (NSLineBreakMode) fixture->value]; break;
    case FixtureMaximumLineHeight: [style setMaximumLineHeight: fixture->value]; break;
    case FixtureMinimumLineHeight: [style setMinimumLineHeight: fixture->value]; break;
    case FixtureParagraphSpacing: [style setParagraphSpacing: fixture->value]; break;
    case FixtureParagraphSpacingBefore: [style setParagraphSpacingBefore: fixture->value]; break;
    case FixtureTailIndent: [style setTailIndent: fixture->value]; break;
    case FixtureTightening: [style setTighteningFactorForTruncation: fixture->value]; break;
    case FixtureEverything:
        [style setAlignment: NSTextAlignmentCenter]; [style setLineSpacing: 3];
        [style setParagraphSpacing: 4]; [style setHeadIndent: 6]; [style setTailIndent: -7];
        [style setFirstLineHeadIndent: 8]; [style setMinimumLineHeight: 9];
        [style setMaximumLineHeight: 30]; [style setLineHeightMultiple: 1.5];
        [style setDefaultTabInterval: 36]; [style setLineBreakMode: NSLineBreakByTruncatingTail];
        [style setBaseWritingDirection: NSWritingDirectionRightToLeft]; [style setHyphenationFactor: .5];
        break;
    default: break;
    }
    return style;
}

static NSMutableString *fieldsForFixture(const Fixture *fixture)
{
    NSMutableString *fields = [NSMutableString string];
    BOOL tightening = fixture->kind != FixtureAllowsTightening || fixture->value != 0;
    NSInteger alignment = fixture->kind == FixtureAlignment ? (NSInteger) fixture->value : 4;
    if (fixture->kind == FixtureEverything)
        alignment = 2;
    if (alignment != 0)
        addInteger(fields, @"NSAlignment", alignment);
    if (tightening)
        addInteger(fields, @"NSAllowsTighteningForTruncation", 1);
    addUID(fields, @"NSTabStops", 0);
    switch (fixture->kind) {
    case FixtureDefaultTabInterval: addReal(fields, @"NSDefaultTabInterval", fixture->value); break;
    case FixtureDirection:
        if (fixture->value != -1) addInteger(fields, @"NSWritingDirection", (long long) fixture->value + 1);
        break;
    case FixtureFirstLineIndent: addReal(fields, @"NSFirstLineHeadIndent", fixture->value); break;
    case FixtureHeadIndent: addReal(fields, @"NSHeadIndent", fixture->value); break;
    case FixtureHeaderLevel: addReal(fields, @"NSHeaderLevel", fixture->value); break;
    case FixtureHyphenation: addReal(fields, @"NSHyphenationFactor", fixture->value); break;
    case FixtureLineHeightMultiple: addReal(fields, @"NSLineHeightMultiple", fixture->value); break;
    case FixtureLineSpacing: addReal(fields, @"NSLineSpacing", fixture->value); break;
    case FixtureLineBreak:
        if (fixture->value != 0) addInteger(fields, @"NSLineBreakMode", (long long) fixture->value);
        break;
    case FixtureMaximumLineHeight: addReal(fields, @"NSMaxLineHeight", fixture->value); break;
    case FixtureMinimumLineHeight: addReal(fields, @"NSMinLineHeight", fixture->value); break;
    case FixtureParagraphSpacing: addReal(fields, @"NSParagraphSpacing", fixture->value); break;
    case FixtureParagraphSpacingBefore: addReal(fields, @"NSParagraphSpacingBefore", fixture->value); break;
    case FixtureTailIndent: addReal(fields, @"NSTailIndent", fixture->value); break;
    case FixtureTightening: addReal(fields, @"NSTighteningFactorForTruncation", fixture->value); break;
    case FixtureEverything:
        addReal(fields, @"NSDefaultTabInterval", 36); addReal(fields, @"NSFirstLineHeadIndent", 8);
        addReal(fields, @"NSHeadIndent", 6); addReal(fields, @"NSHyphenationFactor", .5);
        addInteger(fields, @"NSLineBreakMode", 4); addReal(fields, @"NSLineHeightMultiple", 1.5);
        addReal(fields, @"NSLineSpacing", 3); addReal(fields, @"NSMaxLineHeight", 30);
        addReal(fields, @"NSMinLineHeight", 9); addReal(fields, @"NSParagraphSpacing", 4);
        addReal(fields, @"NSTailIndent", -7); addInteger(fields, @"NSWritingDirection", 2);
        break;
    default: break;
    }
    return fields;
}

static BOOL fixtureMatchesStyle(const Fixture *fixture, NSParagraphStyle *style)
{
    NSParagraphStyle *expected = fixture->kind == FixtureDefault ? [NSParagraphStyle defaultParagraphStyle]
                                                                 : styleForFixture(fixture);
    return [style isEqual: expected];
}

// A property list parser turns the {CF$UID = n} dictionaries of a keyed archive into objects with no public accessor, so
// the archive is parsed with the key renamed.
static id archivePropertyList(NSData *data)
{
    NSData *xml = data;
    if ([data length] >= 6 && memcmp([data bytes], "bplist", 6) == 0) {
        xml = [NSPropertyListSerialization dataWithPropertyList:
                [NSPropertyListSerialization propertyListWithData: data options: 0 format: NULL error: NULL]
                                                         format: NSPropertyListXMLFormat_v1_0 options: 0 error: NULL];
    }
    NSString *text = [[[NSString alloc] initWithData: xml encoding: NSUTF8StringEncoding] autorelease];
    text = [text stringByReplacingOccurrencesOfString: @"<key>CF$UID</key>" withString: @"<key>CF.UID</key>"];
    return [NSPropertyListSerialization propertyListWithData: [text dataUsingEncoding: NSUTF8StringEncoding]
                                                     options: NSPropertyListImmutable format: NULL error: NULL];
}

static NSDictionary *archiveDictionary(id object)
{
    NSMutableData *data = [NSMutableData data];
    NSKeyedArchiver *coder = [[NSKeyedArchiver alloc] initForWritingWithMutableData: data];
    [coder setOutputFormat: NSPropertyListXMLFormat_v1_0];
    [coder encodeObject: object forKey: @"root"];
    [coder finishEncoding];
    [coder release];
    return archivePropertyList(data);
}

static NSUInteger uidValue(id object)
{
    return (NSUInteger) [[object objectForKey: @"CF.UID"] unsignedLongLongValue];
}

static NSDictionary *rootArchiveObject(NSDictionary *archive)
{
    NSArray *objects = [archive objectForKey: @"$objects"];
    NSDictionary *top = [archive objectForKey: @"$top"];
    return [objects objectAtIndex: uidValue([top objectForKey: @"root"])];
}

static NSSet *keysWithoutClass(NSDictionary *dictionary)
{
    NSMutableSet *keys = [NSMutableSet setWithArray: [dictionary allKeys]];
    [keys removeObject: @"$class"];
    return keys;
}

static NSSet *expectedKeys(const Fixture *fixture)
{
    NSMutableSet *keys = [NSMutableSet setWithObjects: @"NSTabStops", nil];
    if (!(fixture->kind == FixtureAlignment && fixture->value == 0))
        [keys addObject: @"NSAlignment"];
    if (!(fixture->kind == FixtureAllowsTightening && fixture->value == 0))
        [keys addObject: @"NSAllowsTighteningForTruncation"];
    NSMutableString *fields = fieldsForFixture(fixture);
    NSArray *names = [NSArray arrayWithObjects: @"NSDefaultTabInterval", @"NSFirstLineHeadIndent", @"NSHeadIndent",
            @"NSHeaderLevel", @"NSHyphenationFactor", @"NSLineBreakMode", @"NSLineHeightMultiple", @"NSLineSpacing",
            @"NSMaxLineHeight", @"NSMinLineHeight", @"NSParagraphSpacing", @"NSParagraphSpacingBefore", @"NSTailIndent",
            @"NSTighteningFactorForTruncation", @"NSWritingDirection", nil];
    NSEnumerator *enumerator = [names objectEnumerator];
    NSString *name;
    while ((name = [enumerator nextObject]) != nil)
        if ([fields rangeOfString: [NSString stringWithFormat: @"<key>%@</key>", name]].location != NSNotFound)
            [keys addObject: name];
    return keys;
}

static BOOL samePropertyListForm(id actual, id expected)
{
    if ([actual isKindOfClass: [NSDictionary class]] && [expected isKindOfClass: [NSDictionary class]]) {
        if ([actual count] != [expected count])
            return NO;
        NSEnumerator *enumerator = [actual keyEnumerator];
        id key;
        while ((key = [enumerator nextObject]) != nil)
            if ([expected objectForKey: key] == nil ||
                !samePropertyListForm([actual objectForKey: key], [expected objectForKey: key]))
                return NO;
        return YES;
    }
    if ([actual isKindOfClass: [NSArray class]] && [expected isKindOfClass: [NSArray class]]) {
        if ([actual count] != [expected count])
            return NO;
        NSUInteger i;
        for (i = 0; i < [actual count]; i++)
            if (!samePropertyListForm([actual objectAtIndex: i], [expected objectAtIndex: i]))
                return NO;
        return YES;
    }
    if ([actual isKindOfClass: [NSNumber class]] && [expected isKindOfClass: [NSNumber class]])
        return strcmp([actual objCType], [expected objCType]) == 0 && [actual isEqual: expected];
    return [actual isEqual: expected];
}

static BOOL isRealNumber(id value)
{
    return [value isKindOfClass: [NSNumber class]] &&
           (strcmp([value objCType], @encode(double)) == 0 || strcmp([value objCType], @encode(float)) == 0);
}

static BOOL isIntegerNumber(id value)
{
    if (![value isKindOfClass: [NSNumber class]] || isRealNumber(value))
        return NO;
    return strcmp([value objCType], @encode(BOOL)) != 0 && strcmp([value objCType], "B") != 0;
}

static void test_simple_fixtures(void)
{
    unsigned i;
    for (i = 0; i < sizeof(simpleFixtures) / sizeof(simpleFixtures[0]); i++) {
        const Fixture *fixture = &simpleFixtures[i];
        NSString *className = fixture->kind == FixtureDefault ? @"NSParagraphStyle" : @"NSMutableParagraphStyle";
        NSParagraphStyle *loaded = decodeShortArchive(className, fieldsForFixture(fixture), nil);
        expect(loaded != nil && fixtureMatchesStyle(fixture, loaded), "%s loads", fixture->name);

        id source = fixture->kind == FixtureDefault ? (id) [NSParagraphStyle defaultParagraphStyle]
                                                    : (id) styleForFixture(fixture);
        NSDictionary *written = rootArchiveObject(archiveDictionary(source));
        NSDictionary *expectedArchive = archivePropertyList(shortParagraphArchive(className, fieldsForFixture(fixture), nil));
        NSDictionary *expected = rootArchiveObject(expectedArchive);
        expect(samePropertyListForm(written, expected) &&
               [keysWithoutClass(written) isEqual: expectedKeys(fixture)],
               "%s writes exact keys, types and values", fixture->name);
    }
}

static void test_additional_paragraph_fields(void)
{
    unsigned field;
    for (field = 0; field < 6; field++) {
        NSMutableString *fields = fieldsForFixture(&simpleFixtures[27]);
        NSMutableParagraphStyle *source = [[[NSMutableParagraphStyle alloc] init] autorelease];
        NSString *name;
        switch (field) {
        case 0:
            name = @"NSUsesDefaultHyphenation"; addBool(fields, name, YES); [source setUsesDefaultHyphenation: YES]; break;
        case 1:
            name = @"NSLineBreakStrategy"; addInteger(fields, name, 1); [source setLineBreakStrategy: 1]; break;
        case 2:
            name = @"NSCompositionLanguage"; addInteger(fields, name, 1); [source setCompositionLanguage: 1]; break;
        case 3:
            // full justification is the justified alignment, with no key of its own
            name = @"fullyJustified";
            [fields replaceOccurrencesOfString: @"<key>NSAlignment</key><integer>4</integer>"
                                    withString: @"<key>NSAlignment</key><integer>3</integer>"
                                       options: 0 range: NSMakeRange(0, [fields length])];
            [source setFullyJustified: YES]; break;
        case 4:
            name = @"NSSecondaryLineBreakMode"; addInteger(fields, name, 5); [source setSecondaryLineBreakMode: 5]; break;
        default:
            name = @"NSSpansAllLines"; addBool(fields, name, YES); [source setSpansAllLines: YES]; break;
        }
        NSParagraphStyle *loaded = decodeShortArchive(@"NSMutableParagraphStyle", fields, nil);
        BOOL loadedValue;
        switch (field) {
        case 0: loadedValue = [loaded usesDefaultHyphenation]; break;
        case 1: loadedValue = [loaded lineBreakStrategy] == 1; break;
        case 2: loadedValue = [loaded compositionLanguage] == 1; break;
        case 3: loadedValue = [loaded isFullyJustified]; break;
        case 4: loadedValue = [loaded secondaryLineBreakMode] == 0; break;   // written, but not read back
        default: loadedValue = [loaded spansAllLines]; break;
        }
        expect(loaded != nil && loadedValue, "%s loads with its observed omission value", [name UTF8String]);
        NSDictionary *written = rootArchiveObject(archiveDictionary(source));
        NSDictionary *expectedArchive = archivePropertyList(shortParagraphArchive(@"NSMutableParagraphStyle", fields, nil));
        expect(samePropertyListForm(written, rootArchiveObject(expectedArchive)),
               "%s writes exact keys, types and values", [name UTF8String]);
    }
}

static NSString *baseNestedFields(NSString *key)
{
    NSMutableString *fields = [NSMutableString string];
    addInteger(fields, @"NSAlignment", 4);
    addInteger(fields, @"NSAllowsTighteningForTruncation", 1);
    addUID(fields, @"NSTabStops", [key isEqual: @"NSTabStops"] ? 3 : 0);
    if (![key isEqual: @"NSTabStops"])
        addUID(fields, key, 3);
    return fields;
}

static NSSet *setOfNames(NSString *first, ...)
{
    NSMutableSet *set = [NSMutableSet set];
    va_list ap;
    NSString *name = first;
    va_start(ap, first);
    while (name != nil) {
        [set addObject: name];
        name = va_arg(ap, NSString *);
    }
    va_end(ap);
    return set;
}

static NSString *archivedClassName(NSDictionary *archive, NSDictionary *object)
{
    id classUID = [object objectForKey: @"$class"];
    if (classUID == nil)
        return nil;
    NSArray *objects = [archive objectForKey: @"$objects"];
    NSDictionary *descriptor = [objects objectAtIndex: uidValue(classUID)];
    return [descriptor objectForKey: @"$classname"];
}

static NSArray *archivedObjectsOfClass(NSDictionary *archive, NSString *className)
{
    NSMutableArray *result = [NSMutableArray array];
    NSEnumerator *enumerator = [[archive objectForKey: @"$objects"] objectEnumerator];
    id object;
    while ((object = [enumerator nextObject]) != nil)
        if ([object isKindOfClass: [NSDictionary class]] &&
            [archivedClassName(archive, object) isEqual: className])
            [result addObject: object];
    return result;
}

static id resolvedArchiveValue(NSDictionary *archive, id value)
{
    if ([value isKindOfClass: [NSDictionary class]] && [value objectForKey: @"CF.UID"] != nil)
        return [[archive objectForKey: @"$objects"] objectAtIndex: uidValue(value)];
    return value;
}

static NSArray *resolvedArchiveArray(NSDictionary *archive, id value)
{
    id array = resolvedArchiveValue(archive, value);
    NSArray *objects = [array isKindOfClass: [NSArray class]] ? array : [array objectForKey: @"NS.objects"];
    NSMutableArray *result = [NSMutableArray array];
    NSEnumerator *enumerator = [objects objectEnumerator];
    id object;
    while ((object = [enumerator nextObject]) != nil)
        [result addObject: resolvedArchiveValue(archive, object)];
    return result;
}

static NSDictionary *resolvedArchiveDictionary(NSDictionary *archive, id value)
{
    NSDictionary *dictionary = resolvedArchiveValue(archive, value);
    NSArray *keys = resolvedArchiveArray(archive, [dictionary objectForKey: @"NS.keys"]);
    NSArray *objects = resolvedArchiveArray(archive, [dictionary objectForKey: @"NS.objects"]);
    NSMutableDictionary *result = [NSMutableDictionary dictionary];
    NSUInteger i;
    if ([keys count] != [objects count])
        return nil;
    for (i = 0; i < [keys count]; i++)
        [result setObject: [objects objectAtIndex: i] forKey: [keys objectAtIndex: i]];
    return result;
}

static void checkNestedWriting(NSParagraphStyle *style, NSString *fixture)
{
    NSDictionary *archive = archiveDictionary(style);
    NSDictionary *root = rootArchiveObject(archive);
    NSSet *base = setOfNames(@"NSAlignment", @"NSAllowsTighteningForTruncation", @"NSTabStops", nil);
    if ([fixture isEqual: @"tabs-none"] || [fixture isEqual: @"tabs"])
        expect([keysWithoutClass(root) isEqual: base], "%s writes exact paragraph keys", [fixture UTF8String]);
    else {
        NSMutableSet *expected = [NSMutableSet setWithSet: base];
        [expected addObject: [fixture isEqual: @"textLists"] ? @"NSTextLists" : @"NSTextBlocks"];
        expect([keysWithoutClass(root) isEqual: expected], "%s writes exact paragraph keys", [fixture UTF8String]);
    }

    if ([fixture isEqual: @"tabs"]) {
        NSArray *tabs = archivedObjectsOfClass(archive, @"NSTextTab");
        expect([tabs count] == 4, "tabs writes four NSTextTab objects");
        if ([tabs count] == 4) {
            expect([keysWithoutClass([tabs objectAtIndex: 0]) isEqual: setOfNames(@"NSLocation", nil)] &&
                   [keysWithoutClass([tabs objectAtIndex: 1]) isEqual: setOfNames(@"NSLocation", @"NSType", nil)] &&
                   [keysWithoutClass([tabs objectAtIndex: 2]) isEqual: setOfNames(@"NSLocation", @"NSType", nil)] &&
                   [keysWithoutClass([tabs objectAtIndex: 3]) isEqual:
                           setOfNames(@"NSLocation", @"NSType", @"NSTextAlignment", @"NSTabOptions", nil)],
                   "tabs writes exact nested keys");
            expect([[[tabs objectAtIndex: 0] objectForKey: @"NSLocation"] doubleValue] == 20 &&
                   isRealNumber([[tabs objectAtIndex: 0] objectForKey: @"NSLocation"]) &&
                   isRealNumber([[tabs objectAtIndex: 1] objectForKey: @"NSLocation"]) &&
                   isRealNumber([[tabs objectAtIndex: 2] objectForKey: @"NSLocation"]) &&
                   isRealNumber([[tabs objectAtIndex: 3] objectForKey: @"NSLocation"]) &&
                   [[[tabs objectAtIndex: 1] objectForKey: @"NSLocation"] doubleValue] == 40 &&
                   [[[tabs objectAtIndex: 2] objectForKey: @"NSLocation"] doubleValue] == 60 &&
                   [[[tabs objectAtIndex: 3] objectForKey: @"NSLocation"] doubleValue] == 80 &&
                   isIntegerNumber([[tabs objectAtIndex: 1] objectForKey: @"NSType"]) &&
                   isIntegerNumber([[tabs objectAtIndex: 2] objectForKey: @"NSType"]) &&
                   isIntegerNumber([[tabs objectAtIndex: 3] objectForKey: @"NSType"]) &&
                   [[[tabs objectAtIndex: 1] objectForKey: @"NSType"] integerValue] == 1 &&
                   [[[tabs objectAtIndex: 2] objectForKey: @"NSType"] integerValue] == 2 &&
                   [[[tabs objectAtIndex: 3] objectForKey: @"NSType"] integerValue] == 3 &&
                   [[[tabs objectAtIndex: 3] objectForKey: @"NSTextAlignment"] integerValue] == 4,
                   "tabs writes exact nested values");
            NSDictionary *options = resolvedArchiveDictionary(archive,
                    [[tabs objectAtIndex: 3] objectForKey: @"NSTabOptions"]);
            NSDictionary *terminators = [options objectForKey: NSTabColumnTerminatorsAttributeName];
            expect([options count] == 1 && [archivedClassName(archive, terminators) isEqual: @"NSCharacterSet"] &&
                   isIntegerNumber([terminators objectForKey: @"NSRange"]) &&
                   [[terminators objectForKey: @"NSRange"] unsignedLongLongValue] == 188978561025ULL,
                   "tabs writes exact decimal option value");
        }
    } else if ([fixture isEqual: @"textBlock"]) {
        NSDictionary *block = [archivedObjectsOfClass(archive, @"NSTextBlock") firstObject];
        expect(block != nil && [keysWithoutClass(block) isEqual: setOfNames(@"NSBackgroundColor", @"NSParam0",
                @"NSParam12", @"NSParam13", @"NSParam14", @"NSParam15", @"NSValueTypes", nil)],
                "textBlock writes exact nested keys");
        expect([[block objectForKey: @"NSParam0"] doubleValue] == 50 &&
               [[block objectForKey: @"NSParam12"] doubleValue] == 2 &&
               [[block objectForKey: @"NSValueTypes"] unsignedLongLongValue] == 1073741825ULL,
               "textBlock writes exact nested values");
        NSDictionary *color = resolvedArchiveValue(archive, [block objectForKey: @"NSBackgroundColor"]);
        expect([archivedClassName(archive, color) isEqual: @"NSColor"], "textBlock writes a background color");
    } else if ([fixture isEqual: @"textLists"]) {
        NSDictionary *list = [archivedObjectsOfClass(archive, @"NSTextList") firstObject];
        expect(list != nil && [keysWithoutClass(list) isEqual:
                setOfNames(@"NSMarkerFormat", @"NSMarkerTextAttachment", @"NSOptions", nil)] &&
               [[resolvedArchiveValue(archive, [list objectForKey: @"NSMarkerFormat"]) description]
                       isEqual: @"{decimal}."] &&
               uidValue([list objectForKey: @"NSMarkerTextAttachment"]) == 0 &&
               [[list objectForKey: @"NSOptions"] integerValue] == 1,
               "textLists writes exact nested keys and values");
    } else if ([fixture isEqual: @"textTableBlock"]) {
        NSDictionary *block = [archivedObjectsOfClass(archive, @"NSTextTableBlock") firstObject];
        NSDictionary *table = [archivedObjectsOfClass(archive, @"NSTextTable") firstObject];
        expect(block != nil && [keysWithoutClass(block) isEqual:
                setOfNames(@"NSColNum", @"NSColSpan", @"NSRowNum", @"NSRowSpan", @"NSTable", nil)] &&
               [[block objectForKey: @"NSColNum"] integerValue] == 0 &&
               [[block objectForKey: @"NSColSpan"] integerValue] == 2 &&
               [[block objectForKey: @"NSRowNum"] integerValue] == 1 &&
               [[block objectForKey: @"NSRowSpan"] integerValue] == 2,
               "textTableBlock writes exact block keys and values");
        expect(table != nil && [keysWithoutClass(table) isEqual: setOfNames(@"NSNumCols", @"NSTableFlags", nil)] &&
               [[table objectForKey: @"NSNumCols"] integerValue] == 2 &&
               [[table objectForKey: @"NSTableFlags"] integerValue] == 7,
               "textTableBlock writes exact table keys and values");
    }
}

static void test_nested_fixtures(void)
{
    NSString *arrayClass = @"<dict><key>$classes</key><array><string>NSArray</string><string>NSObject</string></array>"
                            "<key>$classname</key><string>NSArray</string></dict>";
    NSString *tabClass = @"<dict><key>$classes</key><array><string>NSTextTab</string><string>NSObject</string></array>"
                          "<key>$classname</key><string>NSTextTab</string></dict>";
    NSString *tabsNoneExtra = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array></array><key>$class</key>%@</dict>%@", uidXML(4), arrayClass];
    NSMutableParagraphStyle *tabsNone = decodeShortArchive(@"NSMutableParagraphStyle",
            baseNestedFields(@"NSTabStops"), tabsNoneExtra);
    expect(tabsNone != nil && [[tabsNone tabStops] count] == 0, "tabs-none loads");
    checkNestedWriting(tabsNone, @"tabs-none");

    NSString *tabsExtra = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array>%@%@%@%@</array><key>$class</key>%@</dict>%@"
             "<dict><key>NSLocation</key><real>20</real><key>$class</key>%@</dict>"
             "<dict><key>NSLocation</key><real>40</real><key>NSType</key><integer>1</integer><key>$class</key>%@</dict>"
             "<dict><key>NSLocation</key><real>60</real><key>NSType</key><integer>2</integer><key>$class</key>%@</dict>"
             "<dict><key>NSLocation</key><real>80</real><key>NSTabOptions</key>%@<key>NSTextAlignment</key><integer>4</integer>"
             "<key>NSType</key><integer>3</integer><key>$class</key>%@</dict>%@"
             "<dict><key>NS.keys</key><array>%@</array><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>"
             "<string>NSTabColumnTerminatorsAttributeName</string>"
             "<dict><key>NSRange</key><integer>188978561025</integer><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSDictionary</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSDictionary</string></dict>"
             "<dict><key>$classes</key><array><string>NSCharacterSet</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSCharacterSet</string></dict>",
            uidXML(5), uidXML(6), uidXML(7), uidXML(8), uidXML(4), arrayClass,
            uidXML(9), uidXML(9), uidXML(9), uidXML(10), uidXML(9), tabClass,
            uidXML(11), uidXML(12), uidXML(13), uidXML(14)];
    NSMutableParagraphStyle *tabs = decodeShortArchive(@"NSMutableParagraphStyle", baseNestedFields(@"NSTabStops"), tabsExtra);
    expect(tabs != nil && [[tabs tabStops] count] == 4 && [[[tabs tabStops] objectAtIndex: 3] tabStopType] == NSDecimalTabStopType,
           "tabs loads");
    checkNestedWriting(tabs, @"tabs");

    NSString *blockExtra = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>%@"
             "<dict><key>NSBackgroundColor</key>%@<key>NSParam0</key><real>50</real>"
             "<key>NSParam12</key><real>2</real><key>NSParam13</key><real>2</real>"
             "<key>NSParam14</key><real>2</real><key>NSParam15</key><real>2</real>"
             "<key>NSValueTypes</key><integer>1073741825</integer><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSTextBlock</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSTextBlock</string></dict>"
             "<dict><key>NSColorSpace</key><integer>1</integer><key>NSRGB</key><data>MSAwIDAA</data><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSColor</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSColor</string></dict>",
            uidXML(5), uidXML(4), arrayClass, uidXML(7), uidXML(6), uidXML(8)];
    NSMutableParagraphStyle *blockStyle = decodeShortArchive(@"NSMutableParagraphStyle",
            baseNestedFields(@"NSTextBlocks"), blockExtra);
    NSTextBlock *block = [[blockStyle textBlocks] firstObject];
    expect(block != nil && [block valueForDimension: NSTextBlockWidth] == 50 &&
           [block valueTypeForDimension: NSTextBlockWidth] == NSTextBlockPercentageValueType &&
           [block widthForLayer: NSTextBlockBorder edge: NSMinXEdge] == 2 &&
           [block verticalAlignment] == NSTextBlockMiddleAlignment && [block backgroundColor] != nil,
           "textBlock loads");
    checkNestedWriting(blockStyle, @"textBlock");

    NSString *listExtra = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>%@"
             "<dict><key>NSMarkerFormat</key>%@<key>NSMarkerTextAttachment</key>%@"
             "<key>NSOptions</key><integer>1</integer><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSTextList</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSTextList</string></dict><string>{decimal}.</string>",
            uidXML(5), uidXML(4), arrayClass, uidXML(7), uidXML(0), uidXML(6)];
    NSMutableParagraphStyle *listStyle = decodeShortArchive(@"NSMutableParagraphStyle",
            baseNestedFields(@"NSTextLists"), listExtra);
    NSTextList *list = [[listStyle textLists] firstObject];
    expect(list != nil && [[list markerFormat] isEqual: @"{decimal}."] && [list listOptions] == 1, "textLists loads");
    checkNestedWriting(listStyle, @"textLists");

    NSString *tableExtra = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>%@"
             "<dict><key>NSColNum</key><integer>0</integer><key>NSColSpan</key><integer>2</integer>"
             "<key>NSRowNum</key><integer>1</integer><key>NSRowSpan</key><integer>2</integer>"
             "<key>NSTable</key>%@<key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSTextTableBlock</string><string>NSTextBlock</string>"
             "<string>NSObject</string></array><key>$classname</key><string>NSTextTableBlock</string></dict>"
             "<dict><key>NSNumCols</key><integer>2</integer><key>NSTableFlags</key><integer>7</integer><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSTextTable</string><string>NSTextBlock</string>"
             "<string>NSObject</string></array><key>$classname</key><string>NSTextTable</string></dict>",
            uidXML(5), uidXML(4), arrayClass, uidXML(7), uidXML(6), uidXML(8)];
    NSMutableParagraphStyle *tableStyle = decodeShortArchive(@"NSMutableParagraphStyle",
            baseNestedFields(@"NSTextBlocks"), tableExtra);
    NSTextTableBlock *tableBlock = [[tableStyle textBlocks] firstObject];
    expect(tableBlock != nil && [tableBlock startingRow] == 1 && [tableBlock rowSpan] == 2 &&
           [tableBlock startingColumn] == 0 && [tableBlock columnSpan] == 2 &&
           [[tableBlock table] numberOfColumns] == 2 && [[tableBlock table] collapsesBorders] &&
           [[tableBlock table] hidesEmptyCells] &&
           [[tableBlock table] layoutAlgorithm] == NSTextTableFixedLayoutAlgorithm,
           "textTableBlock loads");
    checkNestedWriting(tableStyle, @"textTableBlock");
}

static void test_additional_list_fields(void)
{
    NSString *arrayClass = @"<dict><key>$classes</key><array><string>NSArray</string><string>NSObject</string></array>"
                            "<key>$classname</key><string>NSArray</string></dict>";
    unsigned startCase;
    for (startCase = 0; startCase < 2; startCase++) {
        NSString *format = startCase ? @"{decimal}." : @"{disc}";
        NSString *startField = startCase ? @"<key>NSStart</key><integer>7</integer>" : @"";
        NSString *extra = [NSString stringWithFormat:
                @"<dict><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>%@"
                 "<dict><key>NSMarkerFormat</key>%@<key>NSMarkerTextAttachment</key>%@%@"
                 "<key>$class</key>%@</dict>"
                 "<dict><key>$classes</key><array><string>NSTextList</string><string>NSObject</string></array>"
                 "<key>$classname</key><string>NSTextList</string></dict><string>%@</string>",
                uidXML(5), uidXML(4), arrayClass, uidXML(7), uidXML(0), startField, uidXML(6), format];
        NSMutableParagraphStyle *loadedStyle = decodeShortArchive(@"NSMutableParagraphStyle",
                baseNestedFields(@"NSTextLists"), extra);
        NSTextList *loaded = [[loadedStyle textLists] firstObject];
        expect(loaded != nil && [[loaded markerFormat] isEqual: format] && [loaded listOptions] == 0 &&
               [loaded startingItemNumber] == (startCase ? 7 : 1),
               "%s loads", startCase ? "list-start7" : "list-options0");

        NSTextList *source = [[[NSTextList alloc] initWithMarkerFormat: format options: 0] autorelease];
        if (startCase)
            [source setStartingItemNumber: 7];
        NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
        [style setTextLists: [NSArray arrayWithObject: source]];
        NSDictionary *archive = archiveDictionary(style);
        NSDictionary *written = [archivedObjectsOfClass(archive, @"NSTextList") firstObject];
        NSSet *keys = startCase
                ? setOfNames(@"NSMarkerFormat", @"NSMarkerTextAttachment", @"NSStart", nil)
                : setOfNames(@"NSMarkerFormat", @"NSMarkerTextAttachment", nil);
        expect(written != nil && [keysWithoutClass(written) isEqual: keys] &&
               [[resolvedArchiveValue(archive, [written objectForKey: @"NSMarkerFormat"]) description]
                       isEqual: format] &&
               uidValue([written objectForKey: @"NSMarkerTextAttachment"]) == 0 &&
               (!startCase || (isIntegerNumber([written objectForKey: @"NSStart"]) &&
                               [[written objectForKey: @"NSStart"] integerValue] == 7)),
               "%s writes exact keys", startCase ? "list-start7" : "list-options0");
    }
}

static NSMutableParagraphStyle *decodeModernTab(NSInteger alignment, CGFloat location, NSDictionary *options,
                                                 BOOL writeType, NSInteger type)
{
    NSString *arrayClass = @"<dict><key>$classes</key><array><string>NSArray</string><string>NSObject</string></array>"
                            "<key>$classname</key><string>NSArray</string></dict>";
    NSString *tabClass = @"<dict><key>$classes</key><array><string>NSTextTab</string><string>NSObject</string></array>"
                          "<key>$classname</key><string>NSTextTab</string></dict>";
    NSString *dictionaryClass = @"<dict><key>$classes</key><array><string>NSDictionary</string><string>NSObject</string></array>"
                                 "<key>$classname</key><string>NSDictionary</string></dict>";
    NSMutableString *tabFields = [NSMutableString string];
    addReal(tabFields, @"NSLocation", location);
    addUID(tabFields, @"NSTabOptions", 7);
    addInteger(tabFields, @"NSTextAlignment", alignment);
    if (writeType)
        addInteger(tabFields, @"NSType", type);
    NSString *dictionary;
    NSString *tail;
    if ([options count] == 0) {
        dictionary = [NSString stringWithFormat:
                @"<dict><key>NS.keys</key><array></array><key>NS.objects</key><array></array><key>$class</key>%@</dict>",
                uidXML(8)];
        tail = dictionaryClass;
    } else if ([options objectForKey: @"CustomOption"] != nil) {
        dictionary = [NSString stringWithFormat:
                @"<dict><key>NS.keys</key><array>%@</array><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>",
                uidXML(8), uidXML(9), uidXML(10)];
        tail = [NSString stringWithFormat: @"<string>CustomOption</string><string>CustomValue</string>%@", dictionaryClass];
    } else {
        dictionary = [NSString stringWithFormat:
                @"<dict><key>NS.keys</key><array>%@</array><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>",
                uidXML(8), uidXML(9), uidXML(10)];
        tail = [NSString stringWithFormat:
                @"<string>NSTabColumnTerminatorsAttributeName</string>"
                 "<dict><key>NSString</key>%@<key>$class</key>%@</dict>%@"
                 "<dict><key>$classes</key><array><string>NSCharacterSet</string><string>NSObject</string></array>"
                 "<key>$classname</key><string>NSCharacterSet</string></dict><string>;</string>",
                uidXML(12), uidXML(11), dictionaryClass];
    }
    NSString *extra = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>%@"
             "<dict>%@<key>$class</key>%@</dict>%@%@%@",
            uidXML(5), uidXML(4), arrayClass, tabFields, uidXML(6), tabClass, dictionary, tail];
    return decodeShortArchive(@"NSMutableParagraphStyle", baseNestedFields(@"NSTabStops"), extra);
}

static void checkModernTabWriting(NSString *name, NSTextTab *tab, NSInteger alignment, CGFloat location,
                                  NSDictionary *options, BOOL writeType, NSInteger type)
{
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setTabStops: [NSArray arrayWithObject: tab]];
    NSDictionary *archive = archiveDictionary(style);
    NSDictionary *written = [archivedObjectsOfClass(archive, @"NSTextTab") firstObject];
    NSSet *keys = writeType
            ? setOfNames(@"NSLocation", @"NSTabOptions", @"NSTextAlignment", @"NSType", nil)
            : setOfNames(@"NSLocation", @"NSTabOptions", @"NSTextAlignment", nil);
    NSDictionary *writtenOptions = resolvedArchiveDictionary(archive, [written objectForKey: @"NSTabOptions"]);
    BOOL optionsMatch = [options count] == 0 ? [writtenOptions count] == 0 : [writtenOptions count] == 1;
    if ([options objectForKey: @"CustomOption"] != nil)
        optionsMatch = optionsMatch && [[writtenOptions objectForKey: @"CustomOption"] isEqual: @"CustomValue"];
    else if ([options count] != 0) {
        NSDictionary *characterSet = [writtenOptions objectForKey: NSTabColumnTerminatorsAttributeName];
        optionsMatch = optionsMatch && [archivedClassName(archive, characterSet) isEqual: @"NSCharacterSet"] &&
                [[resolvedArchiveValue(archive, [characterSet objectForKey: @"NSString"]) description] isEqual: @";"];
    }
    expect(written != nil && [keysWithoutClass(written) isEqual: keys] &&
           isRealNumber([written objectForKey: @"NSLocation"]) &&
           isIntegerNumber([written objectForKey: @"NSTextAlignment"]) &&
           [[written objectForKey: @"NSLocation"] doubleValue] == location &&
           [[written objectForKey: @"NSTextAlignment"] integerValue] == alignment &&
           (!writeType || (isIntegerNumber([written objectForKey: @"NSType"]) &&
                           [[written objectForKey: @"NSType"] integerValue] == type)) && optionsMatch,
           "%s writes exact keys, types and values", [name UTF8String]);
}

static void test_additional_tab_fields(void)
{
    NSDictionary *custom = [NSDictionary dictionaryWithObject: @"CustomValue" forKey: @"CustomOption"];
    NSDictionary *empty = [NSDictionary dictionary];
    NSDictionary *terminators = [NSDictionary dictionaryWithObject:
            [NSCharacterSet characterSetWithCharactersInString: @";"] forKey: NSTabColumnTerminatorsAttributeName];
    NSMutableParagraphStyle *customLoaded = decodeModernTab(NSTextAlignmentJustified, 0, custom, NO, 0);
    NSMutableParagraphStyle *naturalLoaded = decodeModernTab(NSTextAlignmentNatural, 10, empty, NO, 0);
    NSMutableParagraphStyle *rightLoaded = decodeModernTab(1, 10, terminators, YES, 1);
    NSTextTab *customTab = [[customLoaded tabStops] firstObject];
    NSTextTab *naturalTab = [[naturalLoaded tabStops] firstObject];
    NSTextTab *rightTab = [[rightLoaded tabStops] firstObject];
    expect(customTab != nil && [customTab alignment] == NSTextAlignmentJustified && [customTab location] == 0 &&
           [[customTab options] isEqual: custom], "tab-custom loads");
    expect(naturalTab != nil && [naturalTab alignment] == NSTextAlignmentNatural && [naturalTab location] == 10 &&
           [[naturalTab options] count] == 0, "tab-natural loads");
    // the character set in this archive has the form Darling writes
    if (onDarling())
    expect(rightTab != nil && [rightTab alignment] == NSTextAlignmentRight && [rightTab location] == 10 &&
           [[[rightTab options] objectForKey: NSTabColumnTerminatorsAttributeName]
                   isEqual: [terminators objectForKey: NSTabColumnTerminatorsAttributeName]], "tab-right-options loads");

    NSTextTab *customSource = [[[NSTextTab alloc] initWithTextAlignment: NSTextAlignmentJustified
                                                               location: 0 options: custom] autorelease];
    NSTextTab *naturalSource = [[[NSTextTab alloc] initWithTextAlignment: NSTextAlignmentNatural
                                                                location: 10 options: empty] autorelease];
    NSTextTab *rightSource = [[[NSTextTab alloc] initWithTextAlignment: NSTextAlignmentRight
                                                              location: 10 options: terminators] autorelease];
    checkModernTabWriting(@"tab-custom", customSource, 3, 0, custom, NO, 0);
    checkModernTabWriting(@"tab-natural", naturalSource, 4, 10, empty, NO, 0);
    checkModernTabWriting(@"tab-right-options", rightSource, 1, 10, terminators, YES, 1);
}

static NSMutableParagraphStyle *decodeOneBlock(NSString *blockFields, NSString *tail)
{
    NSString *extra = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSArray</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSArray</string></dict>"
             "<dict>%@<key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSTextBlock</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSTextBlock</string></dict>%@",
            uidXML(5), uidXML(4), blockFields, uidXML(6), tail ? tail : @""];
    return decodeShortArchive(@"NSMutableParagraphStyle", baseNestedFields(@"NSTextBlocks"), extra);
}

static NSDictionary *writtenBlock(NSTextBlock *block, NSDictionary **archiveResult)
{
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setTextBlocks: [NSArray arrayWithObject: block]];
    NSDictionary *archive = archiveDictionary(style);
    if (archiveResult != NULL)
        *archiveResult = archive;
    return [archivedObjectsOfClass(archive, @"NSTextBlock") firstObject];
}

static void checkBlockParameterWriting(NSString *name, NSTextBlock *block, unsigned parameter,
                                       CGFloat value, uint32_t types)
{
    NSDictionary *written = writtenBlock(block, NULL);
    NSString *parameterKey = [NSString stringWithFormat: @"NSParam%u", parameter];
    expect(written != nil && [keysWithoutClass(written) isEqual:
            setOfNames(parameterKey, @"NSValueTypes", nil)] &&
           isRealNumber([written objectForKey: parameterKey]) &&
           isIntegerNumber([written objectForKey: @"NSValueTypes"]) &&
           [[written objectForKey: parameterKey] doubleValue] == value &&
           [[written objectForKey: @"NSValueTypes"] unsignedLongLongValue] == types,
           "%s writes exact keys, types and values", [name UTF8String]);
}

static void test_additional_block_parameters(void)
{
    static const NSTextBlockDimension dimensions[] = {
        NSTextBlockWidth, NSTextBlockMinimumWidth, NSTextBlockMaximumWidth,
        NSTextBlockHeight, NSTextBlockMinimumHeight, NSTextBlockMaximumHeight
    };
    unsigned i, edge;
    NSInteger layer;

    NSMutableParagraphStyle *emptyStyle = decodeOneBlock(@"", nil);
    NSTextBlock *empty = [[emptyStyle textBlocks] firstObject];
    expect(empty != nil && [keysWithoutClass(writtenBlock([[[NSTextBlock alloc] init] autorelease], NULL)) count] == 0,
           "block-empty loads and writes no fields");

    NSMutableParagraphStyle *contentStyle = decodeOneBlock(
            @"<key>NSParam0</key><real>31</real><key>NSValueTypes</key><integer>1</integer>", nil);
    NSTextBlock *content = [[contentStyle textBlocks] firstObject];
    expect(content != nil && [content contentWidth] == 31 &&
           [content contentWidthValueType] == NSTextBlockPercentageValueType, "block-contentwidth loads");
    NSTextBlock *contentSource = [[[NSTextBlock alloc] init] autorelease];
    [contentSource setContentWidth: 31 type: NSTextBlockPercentageValueType];
    expect([contentSource valueForDimension: NSTextBlockWidth] == 31 &&
           [contentSource valueTypeForDimension: NSTextBlockWidth] == NSTextBlockPercentageValueType,
           "content width and width dimension share one value");
    checkBlockParameterWriting(@"block-contentwidth", contentSource, 0, 31, 1);

    for (i = 0; i < sizeof(dimensions) / sizeof(dimensions[0]); i++) {
        NSTextBlockDimension dimension = dimensions[i];
        CGFloat value = 100 + dimension;
        uint32_t types = 1u << dimension;
        NSString *name = [NSString stringWithFormat: @"block-dim%ld", (long) dimension];
        NSString *fields = [NSString stringWithFormat:
                @"<key>NSParam%ld</key><real>%.0f</real><key>NSValueTypes</key><integer>%u</integer>",
                (long) dimension, (double) value, types];
        NSTextBlock *loaded = [[decodeOneBlock(fields, nil) textBlocks] firstObject];
        expect(loaded != nil && [loaded valueForDimension: dimension] == value &&
               [loaded valueTypeForDimension: dimension] == NSTextBlockPercentageValueType,
               "%s loads", [name UTF8String]);
        NSTextBlock *source = [[[NSTextBlock alloc] init] autorelease];
        [source setValue: value type: NSTextBlockPercentageValueType forDimension: dimension];
        if (dimension == NSTextBlockWidth)
            expect([source contentWidth] == value &&
                   [source contentWidthValueType] == NSTextBlockPercentageValueType,
                   "width dimension updates content width");
        checkBlockParameterWriting(name, source, (unsigned) dimension, value, types);
    }

    for (layer = NSTextBlockPadding; layer <= NSTextBlockMargin; layer++)
        for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++) {
            unsigned parameter = (unsigned) (12 + layer * 4 + edge);
            CGFloat value = 200 + (layer + 1) * 10 + edge;
            uint32_t types = 1u << parameter;
            NSString *name = [NSString stringWithFormat: @"block-layer%ld-edge%u", (long) layer, edge];
            NSString *fields = [NSString stringWithFormat:
                    @"<key>NSParam%u</key><real>%.0f</real><key>NSValueTypes</key><integer>%u</integer>",
                    parameter, (double) value, types];
            NSTextBlock *loaded = [[decodeOneBlock(fields, nil) textBlocks] firstObject];
            expect(loaded != nil && [loaded widthForLayer: layer edge: edge] == value &&
                   [loaded widthValueTypeForLayer: layer edge: edge] == NSTextBlockPercentageValueType,
                   "%s loads", [name UTF8String]);
            NSTextBlock *source = [[[NSTextBlock alloc] init] autorelease];
            [source setWidth: value type: NSTextBlockPercentageValueType forLayer: layer edge: edge];
            checkBlockParameterWriting(name, source, parameter, value, types);
        }
}

static NSMutableParagraphStyle *decodeBorderColors(BOOL allColors, BOOL malformed)
{
    NSString *objects;
    NSString *colors;
    NSString *colorObjects;
    if (malformed) {
        objects = [NSString stringWithFormat: @"%@%@%@", uidXML(9), uidXML(9), uidXML(9)];
        colorObjects = @"";
    } else if (allColors) {
        objects = [NSString stringWithFormat: @"%@%@%@%@", uidXML(11), uidXML(12), uidXML(13), uidXML(14)];
        colorObjects = [NSString stringWithFormat:
                @"<dict><key>NSColorSpace</key><integer>1</integer><key>NSRGB</key><data>MCAwIDEA</data><key>$class</key>%@</dict>"
                 "<dict><key>NSColorSpace</key><integer>1</integer><key>NSRGB</key><data>MC4yNSAwIDEA</data><key>$class</key>%@</dict>"
                 "<dict><key>NSColorSpace</key><integer>1</integer><key>NSRGB</key><data>MC41IDAgMQA=</data><key>$class</key>%@</dict>"
                 "<dict><key>NSColorSpace</key><integer>1</integer><key>NSRGB</key><data>MC43NSAwIDEA</data><key>$class</key>%@</dict>",
                uidXML(15), uidXML(15), uidXML(15), uidXML(15)];
    } else {
        objects = [NSString stringWithFormat: @"%@%@%@%@", uidXML(9), uidXML(9), uidXML(11), uidXML(9)];
        colorObjects = [NSString stringWithFormat:
                @"<dict><key>NSColorSpace</key><integer>1</integer><key>NSRGB</key><data>MC41IDAgMQA=</data><key>$class</key>%@</dict>",
                uidXML(12)];
    }
    colors = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>", objects, uidXML(8)];
    NSString *tail = [NSString stringWithFormat:
            @"%@<dict><key>$classes</key><array><string>NSMutableArray</string><string>NSArray</string>"
             "<string>NSObject</string></array><key>$classname</key><string>NSMutableArray</string></dict>"
             "<dict><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSNull</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSNull</string></dict>%@"
             "<dict><key>$classes</key><array><string>NSColor</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSColor</string></dict>",
            colors, uidXML(10), colorObjects];
    return decodeOneBlock([NSString stringWithFormat: @"<key>NSBorderColors</key>%@", uidXML(7)], tail);
}

static void checkBorderColorWriting(NSString *name, NSTextBlock *source, NSUInteger expectedColors)
{
    NSDictionary *archive = nil;
    NSDictionary *block = writtenBlock(source, &archive);
    id encodedColors = [block objectForKey: @"NSBorderColors"];
    NSDictionary *colorArray = resolvedArchiveValue(archive, encodedColors);
    NSArray *objects = resolvedArchiveArray(archive, encodedColors);
    NSUInteger colors = 0;
    NSUInteger i;
    BOOL valid = [objects count] == 4 && [archivedClassName(archive, colorArray) isEqual: @"NSMutableArray"];
    for (i = 0; i < [objects count]; i++) {
        NSDictionary *object = [objects objectAtIndex: i];
        NSString *className = archivedClassName(archive, object);
        BOOL shouldBeColor = expectedColors == 4 || (expectedColors == 1 && i == NSMaxXEdge);
        if ([className isEqual: @"NSColor"]) {
            colors++;
            valid = valid && shouldBeColor;
        } else if (![className isEqual: @"NSNull"] || shouldBeColor) {
            valid = NO;
        }
    }
    expect(block != nil && [keysWithoutClass(block) isEqual: setOfNames(@"NSBorderColors", nil)] &&
           valid && colors == expectedColors, "%s writes exact four-entry mutable color array", [name UTF8String]);
}

// for a damaged array: macOS keeps a short one and raises for the edges beyond it, Darling reports no colour
static NSColor *damagedBorderColor(NSTextBlock *block, unsigned edge)
{
    @try {
        return [block borderColorForEdge: edge];
    } @catch (NSException *exception) {
        return nil;
    }
}

static void test_additional_block_colors_and_bounds(void)
{
    NSTextBlock *edgeBlock = [[decodeBorderColors(NO, NO) textBlocks] firstObject];
    NSColor *edgeColor = [NSColor colorWithCalibratedRed: .5 green: 0 blue: 1 alpha: 1];
    expect(edgeBlock != nil && [edgeBlock borderColorForEdge: NSMinXEdge] == nil &&
           [edgeBlock borderColorForEdge: NSMinYEdge] == nil &&
           [[edgeBlock borderColorForEdge: NSMaxXEdge] isEqual: edgeColor] &&
           [edgeBlock borderColorForEdge: NSMaxYEdge] == nil, "block-bordercolor-edge2 loads");
    NSTextBlock *allBlock = [[decodeBorderColors(YES, NO) textBlocks] firstObject];
    unsigned edge;
    BOOL allPresent = allBlock != nil;
    for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++) {
        NSColor *expected = [NSColor colorWithCalibratedRed: edge / 4.0 green: 0 blue: 1 alpha: 1];
        allPresent = allPresent && [[allBlock borderColorForEdge: edge] isEqual: expected];
    }
    expect(allPresent, "block-bordercolors loads");

    NSTextBlock *edgeSource = [[[NSTextBlock alloc] init] autorelease];
    [edgeSource setBorderColor: [NSColor colorWithCalibratedRed: .5 green: 0 blue: 1 alpha: 1]
                      forEdge: NSMaxXEdge];
    checkBorderColorWriting(@"block-bordercolor-edge2", edgeSource, 1);
    NSTextBlock *allSource = [[[NSTextBlock alloc] init] autorelease];
    for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++)
        [allSource setBorderColor: [NSColor colorWithCalibratedRed: edge / 4.0 green: 0 blue: 1 alpha: 1]
                         forEdge: edge];
    checkBorderColorWriting(@"block-bordercolors", allSource, 4);

    NSTextBlock *malformed = [[decodeBorderColors(NO, YES) textBlocks] firstObject];
    BOOL unset = malformed != nil;
    for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++)
        unset = unset && damagedBorderColor(malformed, edge) == nil;
    expect(unset, "malformed NSBorderColors is treated as unset");
    NSString *wrongTypeTail = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array>%@%@%@%@</array><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSMutableArray</string><string>NSArray</string>"
             "<string>NSObject</string></array><key>$classname</key><string>NSMutableArray</string></dict>"
             "<dict><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSNull</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSNull</string></dict><string>wrong</string>",
            uidXML(9), uidXML(9), uidXML(11), uidXML(9), uidXML(8), uidXML(10)];
    NSTextBlock *wrongType = [[decodeOneBlock(
            [NSString stringWithFormat: @"<key>NSBorderColors</key>%@", uidXML(7)], wrongTypeTail) textBlocks] firstObject];
    unset = wrongType != nil;
    for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++)
        unset = unset && damagedBorderColor(wrongType, edge) == nil;
    expect(unset, "four-entry NSBorderColors with a wrong type is treated as unset");

    NSTextBlock *bounds = [[[NSTextBlock alloc] init] autorelease];
    [bounds setValue: 9 type: NSTextBlockPercentageValueType forDimension: (NSTextBlockDimension) 3];
    [bounds setWidth: 9 type: NSTextBlockPercentageValueType forLayer: (NSTextBlockLayer) 2 edge: NSMinXEdge];
    [bounds setWidth: 9 type: NSTextBlockPercentageValueType forLayer: NSTextBlockBorder edge: (NSRectEdge) 4];
    @try {
        [bounds setBorderColor: [NSColor blackColor] forEdge: (NSRectEdge) 4];
    } @catch (NSException *exception) {
        // macOS raises here
    }
    if (onDarling())   // macOS does not check the dimension and layer
    expect([bounds valueForDimension: (NSTextBlockDimension) 3] == 0 &&
           [bounds valueTypeForDimension: (NSTextBlockDimension) 3] == 0 &&
           [bounds widthForLayer: (NSTextBlockLayer) 2 edge: NSMinXEdge] == 0 &&
           [bounds widthValueTypeForLayer: (NSTextBlockLayer) 2 edge: NSMinXEdge] == 0 &&
           [bounds widthForLayer: NSTextBlockBorder edge: (NSRectEdge) 4] == 0 &&
           [bounds widthValueTypeForLayer: NSTextBlockBorder edge: (NSRectEdge) 4] == 0 &&
           damagedBorderColor(bounds, 4) == nil,
           "bad dimension, layer and edge getters return zero and setters do nothing");
}

static NSMutableParagraphStyle *decodeObservedTable(NSUInteger columns, NSUInteger flags)
{
    NSString *extra = [NSString stringWithFormat:
            @"<dict><key>NS.objects</key><array>%@</array><key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSArray</string><string>NSObject</string></array>"
             "<key>$classname</key><string>NSArray</string></dict>"
             "<dict><key>NSColNum</key><integer>0</integer><key>NSColSpan</key><integer>1</integer>"
             "<key>NSRowNum</key><integer>0</integer><key>NSRowSpan</key><integer>1</integer>"
             "<key>NSTable</key>%@<key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSTextTableBlock</string><string>NSTextBlock</string>"
             "<string>NSObject</string></array><key>$classname</key><string>NSTextTableBlock</string></dict>"
             "<dict><key>NSNumCols</key><integer>%lu</integer><key>NSTableFlags</key><integer>%lu</integer>"
             "<key>$class</key>%@</dict>"
             "<dict><key>$classes</key><array><string>NSTextTable</string><string>NSTextBlock</string>"
             "<string>NSObject</string></array><key>$classname</key><string>NSTextTable</string></dict>",
            uidXML(5), uidXML(4), uidXML(7), uidXML(6),
            (unsigned long) columns, (unsigned long) flags, uidXML(8)];
    return decodeShortArchive(@"NSMutableParagraphStyle", baseNestedFields(@"NSTextBlocks"), extra);
}

static void checkObservedTableWriting(NSString *name, NSUInteger columns, NSUInteger flags)
{
    NSTextTable *table = [[[NSTextTable alloc] init] autorelease];
    [table setNumberOfColumns: columns];
    [table setCollapsesBorders: (flags & 1) != 0];
    [table setHidesEmptyCells: (flags & 2) != 0];
    [table setLayoutAlgorithm: (flags & 4) != 0 ? NSTextTableFixedLayoutAlgorithm : NSTextTableAutomaticLayoutAlgorithm];
    NSTextTableBlock *block = [[[NSTextTableBlock alloc] initWithTable: table startingRow: 0 rowSpan: 1
                                                        startingColumn: 0 columnSpan: 1] autorelease];
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setTextBlocks: [NSArray arrayWithObject: block]];
    NSDictionary *archive = archiveDictionary(style);
    NSDictionary *writtenTable = [archivedObjectsOfClass(archive, @"NSTextTable") firstObject];
    NSDictionary *writtenBlock = [archivedObjectsOfClass(archive, @"NSTextTableBlock") firstObject];
    expect(writtenTable != nil && [keysWithoutClass(writtenTable) isEqual:
            setOfNames(@"NSNumCols", @"NSTableFlags", nil)] &&
           isIntegerNumber([writtenTable objectForKey: @"NSNumCols"]) &&
           isIntegerNumber([writtenTable objectForKey: @"NSTableFlags"]) &&
           [[writtenTable objectForKey: @"NSNumCols"] unsignedIntegerValue] == columns &&
           [[writtenTable objectForKey: @"NSTableFlags"] unsignedIntegerValue] == flags &&
           writtenBlock != nil && [keysWithoutClass(writtenBlock) isEqual:
            setOfNames(@"NSColNum", @"NSColSpan", @"NSRowNum", @"NSRowSpan", @"NSTable", nil)] &&
           isIntegerNumber([writtenBlock objectForKey: @"NSColNum"]) &&
           isIntegerNumber([writtenBlock objectForKey: @"NSColSpan"]) &&
           isIntegerNumber([writtenBlock objectForKey: @"NSRowNum"]) &&
           isIntegerNumber([writtenBlock objectForKey: @"NSRowSpan"]) &&
           [[writtenBlock objectForKey: @"NSColNum"] integerValue] == 0 &&
           [[writtenBlock objectForKey: @"NSColSpan"] integerValue] == 1 &&
           [[writtenBlock objectForKey: @"NSRowNum"] integerValue] == 0 &&
           [[writtenBlock objectForKey: @"NSRowSpan"] integerValue] == 1,
           "%s writes exact table and table-block keys and values", [name UTF8String]);
}

static void test_additional_table_fields(void)
{
    static const struct {
        const char *name;
        NSUInteger columns;
        NSUInteger flags;
    } cases[] = {
        {"table-default", 0, 0}, {"table-columns", 2, 0}, {"table-collapse", 2, 1},
        {"table-hide", 2, 2}, {"table-fixed", 2, 4}
    };
    unsigned i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        NSMutableParagraphStyle *style = decodeObservedTable(cases[i].columns, cases[i].flags);
        NSTextTableBlock *block = [[style textBlocks] firstObject];
        NSTextTable *table = [block table];
        expect(block != nil && table != nil && [block startingRow] == 0 && [block rowSpan] == 1 &&
               [block startingColumn] == 0 && [block columnSpan] == 1 &&
               [table numberOfColumns] == cases[i].columns &&
               [table collapsesBorders] == ((cases[i].flags & 1) != 0) &&
               [table hidesEmptyCells] == ((cases[i].flags & 2) != 0) &&
               [table layoutAlgorithm] == ((cases[i].flags & 4) != 0
                       ? NSTextTableFixedLayoutAlgorithm : NSTextTableAutomaticLayoutAlgorithm),
               "%s loads", cases[i].name);
        checkObservedTableWriting([NSString stringWithUTF8String: cases[i].name], cases[i].columns, cases[i].flags);
    }
}

static id roundTrip(id object, BOOL secure)
{
    NSError *error = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject: object requiringSecureCoding: secure error: &error];
    if (data == nil)
        return nil;
    if (!secure)
        return [NSKeyedUnarchiver unarchiveObjectWithData: data];
    NSSet *classes = [NSSet setWithObjects: [NSParagraphStyle class], [NSMutableParagraphStyle class], [NSTextTab class],
            [NSTextList class], [NSTextBlock class], [NSTextTable class], [NSTextTableBlock class], [NSArray class],
            [NSMutableArray class], [NSDictionary class], [NSMutableDictionary class], [NSString class],
            [NSCharacterSet class], [NSColor class], [NSNull class], nil];
    return [NSKeyedUnarchiver unarchivedObjectOfClasses: classes fromData: data error: &error];
}

static BOOL sameObject(id a, id b)
{
    return a == b || [a isEqual: b];
}

static BOOL sameListProperties(NSTextList *a, NSTextList *b)
{
    return a != nil && b != nil && sameObject([a markerFormat], [b markerFormat]) &&
           [a listOptions] == [b listOptions] && [a startingItemNumber] == [b startingItemNumber];
}

static BOOL sameBlockProperties(NSTextBlock *a, NSTextBlock *b)
{
    static const NSTextBlockDimension dimensions[] = {
        NSTextBlockWidth, NSTextBlockMinimumWidth, NSTextBlockMaximumWidth,
        NSTextBlockHeight, NSTextBlockMinimumHeight, NSTextBlockMaximumHeight
    };
    unsigned i, edge;
    NSInteger layer;
    if (a == nil || b == nil || !sameObject([a backgroundColor], [b backgroundColor]) ||
        [a verticalAlignment] != [b verticalAlignment] || [a contentWidth] != [b contentWidth] ||
        [a contentWidthValueType] != [b contentWidthValueType])
        return NO;
    for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++)
        if (!sameObject([a borderColorForEdge: edge], [b borderColorForEdge: edge]))
            return NO;
    for (i = 0; i < sizeof(dimensions) / sizeof(dimensions[0]); i++)
        if ([a valueForDimension: dimensions[i]] != [b valueForDimension: dimensions[i]] ||
            [a valueTypeForDimension: dimensions[i]] != [b valueTypeForDimension: dimensions[i]])
            return NO;
    for (layer = NSTextBlockPadding; layer <= NSTextBlockMargin; layer++)
        for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++)
            if ([a widthForLayer: layer edge: edge] != [b widthForLayer: layer edge: edge] ||
                [a widthValueTypeForLayer: layer edge: edge] != [b widthValueTypeForLayer: layer edge: edge])
                return NO;
    return YES;
}

static BOOL sameTableProperties(NSTextTable *a, NSTextTable *b)
{
    return sameBlockProperties(a, b) && [a numberOfColumns] == [b numberOfColumns] &&
           [a collapsesBorders] == [b collapsesBorders] && [a hidesEmptyCells] == [b hidesEmptyCells] &&
           [a layoutAlgorithm] == [b layoutAlgorithm];
}

static BOOL sameTableBlockProperties(NSTextTableBlock *a, NSTextTableBlock *b)
{
    return sameBlockProperties(a, b) && sameTableProperties([a table], [b table]) &&
           [a startingRow] == [b startingRow] && [a rowSpan] == [b rowSpan] &&
           [a startingColumn] == [b startingColumn] && [a columnSpan] == [b columnSpan];
}

static BOOL sameParagraphProperties(NSParagraphStyle *a, NSParagraphStyle *b)
{
    if (a == nil || b == nil || [a alignment] != [b alignment] || [a lineSpacing] != [b lineSpacing] ||
        [a paragraphSpacing] != [b paragraphSpacing] || [a paragraphSpacingBefore] != [b paragraphSpacingBefore] ||
        [a headIndent] != [b headIndent] || [a tailIndent] != [b tailIndent] ||
        [a firstLineHeadIndent] != [b firstLineHeadIndent] || [a minimumLineHeight] != [b minimumLineHeight] ||
        [a maximumLineHeight] != [b maximumLineHeight] || [a lineHeightMultiple] != [b lineHeightMultiple] ||
        [a defaultTabInterval] != [b defaultTabInterval] || [a lineBreakMode] != [b lineBreakMode] ||
        [a baseWritingDirection] != [b baseWritingDirection] || [a hyphenationFactor] != [b hyphenationFactor] ||
        [a tighteningFactorForTruncation] != [b tighteningFactorForTruncation] ||
        [a allowsDefaultTighteningForTruncation] != [b allowsDefaultTighteningForTruncation] ||
        [a headerLevel] != [b headerLevel] ||
        [a usesDefaultHyphenation] != [b usesDefaultHyphenation] || [a lineBreakStrategy] != [b lineBreakStrategy] ||
        [a compositionLanguage] != [b compositionLanguage] ||
        [a isFullyJustified] != [b isFullyJustified] ||
        [a secondaryLineBreakMode] != [b secondaryLineBreakMode] || [a spansAllLines] != [b spansAllLines] ||
        ![[a tabStops] isEqual: [b tabStops]] || [[a textLists] count] != [[b textLists] count] ||
        [[a textBlocks] count] != [[b textBlocks] count])
        return NO;
    NSUInteger i;
    for (i = 0; i < [[a textLists] count]; i++)
        if (!sameListProperties([[a textLists] objectAtIndex: i], [[b textLists] objectAtIndex: i]))
            return NO;
    for (i = 0; i < [[a textBlocks] count]; i++) {
        NSTextBlock *left = [[a textBlocks] objectAtIndex: i];
        NSTextBlock *right = [[b textBlocks] objectAtIndex: i];
        if ([left isKindOfClass: [NSTextTableBlock class]]) {
            if (![right isKindOfClass: [NSTextTableBlock class]] ||
                !sameTableBlockProperties((NSTextTableBlock *) left, (NSTextTableBlock *) right))
                return NO;
        } else if (!sameBlockProperties(left, right)) {
            return NO;
        }
    }
    return YES;
}

static void setAllBlockProperties(NSTextBlock *block, CGFloat base)
{
    static const NSTextBlockDimension dimensions[] = {
        NSTextBlockWidth, NSTextBlockMinimumWidth, NSTextBlockMaximumWidth,
        NSTextBlockHeight, NSTextBlockMinimumHeight, NSTextBlockMaximumHeight
    };
    unsigned i, edge;
    NSInteger layer;
    for (i = 0; i < sizeof(dimensions) / sizeof(dimensions[0]); i++)
        [block setValue: base + dimensions[i] type: NSTextBlockPercentageValueType forDimension: dimensions[i]];
    for (layer = NSTextBlockPadding; layer <= NSTextBlockMargin; layer++)
        for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++)
            [block setWidth: base + 20 + layer * 4 + edge type: NSTextBlockPercentageValueType
                   forLayer: layer edge: edge];
    for (edge = NSMinXEdge; edge <= NSMaxYEdge; edge++)
        [block setBorderColor: [NSColor colorWithCalibratedRed: edge / 4.0 green: 0 blue: 1 alpha: 1]
                         forEdge: edge];
    [block setVerticalAlignment: NSTextBlockMiddleAlignment];
    [block setBackgroundColor: [NSColor colorWithCalibratedRed: 1 green: 0 blue: 0 alpha: 1]];
}

static NSMutableParagraphStyle *complexStyle(void)
{
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setAlignment: NSTextAlignmentCenter]; [style setLineSpacing: 3];
    [style setParagraphSpacing: 4]; [style setParagraphSpacingBefore: 5]; [style setHeadIndent: 6];
    [style setTailIndent: -7]; [style setFirstLineHeadIndent: 8]; [style setMinimumLineHeight: 9];
    [style setMaximumLineHeight: 30]; [style setLineHeightMultiple: 1.5]; [style setDefaultTabInterval: 36];
    [style setLineBreakMode: NSLineBreakByTruncatingTail];
    [style setBaseWritingDirection: NSWritingDirectionRightToLeft]; [style setHyphenationFactor: .5];
    [style setTighteningFactorForTruncation: .25]; [style setAllowsDefaultTighteningForTruncation: YES];
    [style setHeaderLevel: 2]; [style setUsesDefaultHyphenation: YES];
    [style setLineBreakStrategy: NSLineBreakStrategyPushOut];
    [style setCompositionLanguage: 1]; [style setSecondaryLineBreakMode: NSLineBreakByTruncatingMiddle];
    [style setSpansAllLines: YES];
    NSTextTab *left = [[[NSTextTab alloc] initWithType: NSLeftTabStopType location: 20] autorelease];
    NSTextTab *right = [[[NSTextTab alloc] initWithType: NSRightTabStopType location: 40] autorelease];
    NSTextTab *center = [[[NSTextTab alloc] initWithType: NSCenterTabStopType location: 60] autorelease];
    NSTextTab *decimal = [[[NSTextTab alloc] initWithType: NSDecimalTabStopType location: 80] autorelease];
    [style setTabStops: [NSArray arrayWithObjects: left, right, center, decimal, nil]];
    NSTextList *list = [[[NSTextList alloc] initWithMarkerFormat: @"{decimal}." options: NSTextListPrependEnclosingMarker] autorelease];
    [style setTextLists: [NSArray arrayWithObject: list]];
    NSTextBlock *block = [[[NSTextBlock alloc] init] autorelease];
    setAllBlockProperties(block, 50);
    NSTextTable *table = [[[NSTextTable alloc] init] autorelease];
    setAllBlockProperties(table, 100);
    [table setNumberOfColumns: 2]; [table setCollapsesBorders: YES]; [table setHidesEmptyCells: YES];
    [table setLayoutAlgorithm: NSTextTableFixedLayoutAlgorithm];
    NSTextTableBlock *tableBlock = [[[NSTextTableBlock alloc] initWithTable: table startingRow: 1 rowSpan: 2
                                                            startingColumn: 0 columnSpan: 2] autorelease];
    setAllBlockProperties(tableBlock, 150);
    [style setTextBlocks: [NSArray arrayWithObjects: block, tableBlock, nil]];
    return style;
}

static void test_complex_round_trips(void)
{
    NSMutableParagraphStyle *style = complexStyle();
    id plain = roundTrip(style, NO);
    id secure = roundTrip(style, YES);
    [style setSecondaryLineBreakMode: 0];   // written, but not read back
    expect(sameParagraphProperties(plain, style), "all observed properties round trip");
    if (onDarling())   // macOS refuses a plain text block when it decodes a style securely
    expect(sameParagraphProperties(secure, style), "all observed properties round trip with secure coding");
    expect([NSParagraphStyle supportsSecureCoding] && [NSMutableParagraphStyle supportsSecureCoding] &&
           [NSTextTab supportsSecureCoding] &&
           [NSTextList supportsSecureCoding] && [NSTextBlock supportsSecureCoding] &&
           [NSTextTable supportsSecureCoding] && [NSTextTableBlock supportsSecureCoding],
           "all coding classes support secure coding");
    expect(sameParagraphProperties(roundTrip([NSParagraphStyle defaultParagraphStyle], NO),
                                   [NSParagraphStyle defaultParagraphStyle]) &&
           sameParagraphProperties(roundTrip([NSParagraphStyle defaultParagraphStyle], YES),
                                   [NSParagraphStyle defaultParagraphStyle]),
           "immutable paragraph style round trips with ordinary and secure coding");

    NSTextBlock *allBlock = [[style textBlocks] objectAtIndex: 0];
    NSTextTableBlock *allTableBlock = [[style textBlocks] objectAtIndex: 1];
    NSTextTable *allTable = [allTableBlock table];
    expect(sameBlockProperties(roundTrip(allBlock, NO), allBlock) &&
           sameBlockProperties(roundTrip(allBlock, YES), allBlock),
           "text block with every property set round trips with ordinary and secure coding");
    expect(sameTableProperties(roundTrip(allTable, NO), allTable) &&
           sameTableProperties(roundTrip(allTable, YES), allTable),
           "text table with every property set round trips with ordinary and secure coding");
    expect(sameTableBlockProperties(roundTrip(allTableBlock, NO), allTableBlock) &&
           sameTableBlockProperties(roundTrip(allTableBlock, YES), allTableBlock),
           "table block round trips with ordinary and secure coding");

    NSDictionary *customOptions = [NSDictionary dictionaryWithObject: @"value" forKey: @"CustomOption"];
    NSTextTab *customTab = [[[NSTextTab alloc] initWithTextAlignment: NSTextAlignmentLeft
                                                           location: 0 options: customOptions] autorelease];
    if (onDarling())   // macOS drops options it does not know
    expect([roundTrip(customTab, NO) isEqual: customTab] && [roundTrip(customTab, YES) isEqual: customTab],
           "custom tab options round trip with ordinary and secure coding");
    NSTextList *startingList = [[[NSTextList alloc] initWithMarkerFormat: @"{decimal}." options: 1] autorelease];
    [startingList setStartingItemNumber: 7];
    expect(sameListProperties(roundTrip(startingList, NO), startingList) &&
           sameListProperties(roundTrip(startingList, YES), startingList),
           "starting item number round trips with ordinary and secure coding");

    // QUIRK: these classes keep NSObject identity equality even when their public properties match. Evidence:
    // black-box public-API observations on macOS 26.7.3 (tier 2). Test: this assertion group.
    NSTextBlock *equalBlockA = [[[NSTextBlock alloc] init] autorelease];
    NSTextBlock *equalBlockB = [[[NSTextBlock alloc] init] autorelease];
    NSTextTable *equalTableA = [[[NSTextTable alloc] init] autorelease];
    NSTextTable *equalTableB = [[[NSTextTable alloc] init] autorelease];
    NSTextTableBlock *equalCellA = [[[NSTextTableBlock alloc] initWithTable: equalTableA startingRow: 0 rowSpan: 1
                                                            startingColumn: 0 columnSpan: 1] autorelease];
    NSTextTableBlock *equalCellB = [[[NSTextTableBlock alloc] initWithTable: equalTableA startingRow: 0 rowSpan: 1
                                                            startingColumn: 0 columnSpan: 1] autorelease];
    NSTextList *equalListA = [[[NSTextList alloc] initWithMarkerFormat: @"{decimal}." options: 0] autorelease];
    NSTextList *equalListB = [[[NSTextList alloc] initWithMarkerFormat: @"{decimal}." options: 0] autorelease];
    expect(![equalBlockA isEqual: equalBlockB], "QUIRK: equal block properties do not make blocks equal");
    expect(![equalTableA isEqual: equalTableB], "QUIRK: equal table properties do not make tables equal");
    expect(![equalTableA isEqual: [[equalTableA copy] autorelease]], "QUIRK: a table is not equal to its copy");
    expect(![equalCellA isEqual: equalCellB], "QUIRK: equal cell properties do not make table blocks equal");
    expect(![equalListA isEqual: equalListB], "QUIRK: equal list properties do not make lists equal");

    NSTextTable *table = [[[NSTextTable alloc] init] autorelease];
    [table setNumberOfColumns: 2];
    NSTextTableBlock *first = [[[NSTextTableBlock alloc] initWithTable: table startingRow: 0 rowSpan: 1
                                                        startingColumn: 0 columnSpan: 1] autorelease];
    NSTextTableBlock *second = [[[NSTextTableBlock alloc] initWithTable: table startingRow: 0 rowSpan: 1
                                                         startingColumn: 1 columnSpan: 1] autorelease];
    NSArray *decoded = roundTrip([NSArray arrayWithObjects: first, second, nil], YES);
    expect([[decoded objectAtIndex: 0] table] == [[decoded objectAtIndex: 1] table], "table blocks retain shared table identity");
}

@interface OldStyleArchive : NSObject
@end
@implementation OldStyleArchive
- (void) encodeWithCoder: (NSCoder *)coder
{
    [coder encodeInt: 1 forKey: @"BaseWritingDirection"];
    [coder encodeFloat: 1 forKey: @"ParagraphSpacing"];
    [coder encodeFloat: 2 forKey: @"ParagraphSpacingBefore"];
    [coder encodeInteger: 3 forKey: @"HeaderLevel"];
    [coder encodeFloat: 4 forKey: @"FirstLineHeadIndent"];
    [coder encodeFloat: 5 forKey: @"HeadIndent"];
    [coder encodeFloat: -6 forKey: @"TailIndent"];
    [coder encodeInt: 2 forKey: @"Alignment"];
    [coder encodeInt: 4 forKey: @"LineBreakMode"];
    [coder encodeFloat: 7 forKey: @"MinimumLineHeight"];
    [coder encodeFloat: 8 forKey: @"MaximumLineHeight"];
    [coder encodeFloat: 1.5 forKey: @"LineHeightMultiple"];
    [coder encodeFloat: 9 forKey: @"LineSpacing"];
    [coder encodeFloat: 10 forKey: @"DefaultTabInterval"];
    NSTextTab *tab = [[[NSTextTab alloc] initWithType: NSRightTabStopType location: 13] autorelease];
    [coder encodeObject: [NSArray arrayWithObject: tab] forKey: @"Tabs"];
    NSTextBlock *block = [[[NSTextBlock alloc] init] autorelease];
    [block setValue: 14 type: NSTextBlockAbsoluteValueType forDimension: NSTextBlockWidth];
    [coder encodeObject: [NSArray arrayWithObject: block] forKey: @"Blocks"];
    NSTextList *list = [[[NSTextList alloc] initWithMarkerFormat: @"{decimal}" options: 1] autorelease];
    [coder encodeObject: [NSArray arrayWithObject: list] forKey: @"Lists"];
    [coder encodeFloat: .5 forKey: @"HyphenationFactor"];
    [coder encodeFloat: .25 forKey: @"TighteningFactor"];
    [coder encodeBool: YES forKey: @"AllowsDefaultTighteningForTruncation"];
    [coder encodeBool: YES forKey: @"UsesDefaultHyphenation"];
    [coder encodeInteger: 1 forKey: @"LineBreakStrategy"];
    [coder encodeInteger: 2 forKey: @"CompositionLanguage"];
    [coder encodeBool: YES forKey: @"FullyJustified"];
    [coder encodeInteger: 5 forKey: @"SecondaryLineBreakMode"];
    [coder encodeBool: YES forKey: @"SpansAllLines"];
}
@end

@interface OldTabArchive : NSObject
@end
@implementation OldTabArchive
- (void) encodeWithCoder: (NSCoder *)coder
{
    [coder encodeFloat: 17 forKey: @"Location"];
    [coder encodeInt: NSLeftTabStopType forKey: @"Type"];
    [coder encodeInteger: NSTextAlignmentJustified forKey: @"Alignment"];
    [coder encodeObject: [NSDictionary dictionaryWithObject: @"value" forKey: @"option"] forKey: @"Options"];
}
@end

@interface OldListArchive : NSObject
@end
@implementation OldListArchive
- (void) encodeWithCoder: (NSCoder *)coder
{
    [coder encodeObject: @"{decimal}." forKey: @"NSMarkerFormat"];
    [coder encodeInteger: 1 forKey: @"NSOptions"];
    [coder encodeInteger: 7 forKey: @"NSStartingItemNumber"];
}
@end

static id decodeMappedObject(id object, NSString *className)
{
    NSMutableData *data = [NSMutableData data];
    NSKeyedArchiver *coder = [[NSKeyedArchiver alloc] initForWritingWithMutableData: data];
    [coder setClassName: className forClass: [object class]];
    [coder encodeObject: object forKey: @"root"];
    [coder finishEncoding];
    [coder release];
    return [NSKeyedUnarchiver unarchiveObjectWithData: data];
}

static void test_old_and_missing_names(void)
{
    NSParagraphStyle *old = decodeMappedObject([[[OldStyleArchive alloc] init] autorelease], @"NSMutableParagraphStyle");
    expect([old baseWritingDirection] == 1 && [old paragraphSpacing] == 1 && [old paragraphSpacingBefore] == 2 &&
           [old headerLevel] == 3 && [old firstLineHeadIndent] == 4 && [old headIndent] == 5 && [old tailIndent] == -6 &&
           [old alignment] == NSTextAlignmentJustified && [old lineBreakMode] == 4 && [old minimumLineHeight] == 7 &&
           [old maximumLineHeight] == 8 && [old lineHeightMultiple] == 1.5 && [old lineSpacing] == 9 &&
           [old defaultTabInterval] == 10 && [[old tabStops] count] == 1 && [[old textBlocks] count] == 1 &&
           [[old textLists] count] == 1 && [old hyphenationFactor] == .5 &&
           [old tighteningFactorForTruncation] == .25 && [old allowsDefaultTighteningForTruncation] &&
           [old usesDefaultHyphenation] && [old lineBreakStrategy] == 1 && [old compositionLanguage] == 2 &&
           [old isFullyJustified] && [old secondaryLineBreakMode] == 5 && [old spansAllLines],
           "old Darling names load all values");

    NSTextTab *oldTab = (NSTextTab *) decodeMappedObject([[[OldTabArchive alloc] init] autorelease], @"NSTextTab");
    expect([oldTab location] == 17 && [oldTab alignment] == NSTextAlignmentJustified &&
           [[[oldTab options] objectForKey: @"option"] isEqual: @"value"],
           "old Darling tab names load all values");
    NSTextList *oldList = (NSTextList *) decodeMappedObject([[[OldListArchive alloc] init] autorelease], @"NSTextList");
    expect([[oldList markerFormat] isEqual: @"{decimal}."] && [oldList listOptions] == 1 &&
           [oldList startingItemNumber] == 7, "old Darling list starting number loads");

    NSParagraphStyle *missing = decodeShortArchive(@"NSMutableParagraphStyle", @"", nil);
    expect([missing alignment] == NSTextAlignmentLeft && [missing baseWritingDirection] == NSWritingDirectionNatural &&
           ![missing allowsDefaultTighteningForTruncation] && [[missing tabStops] count] != 0,
           "an archive with no fields uses macOS omission values");
}

@interface DamagedArchive : NSObject {
    NSString *_target;
}
- initWithTarget: (NSString *)target;
@end
@implementation DamagedArchive
- initWithTarget: (NSString *)target { if ((self = [super init]) != nil) _target = [target copy]; return self; }
- (void) dealloc { [_target release]; [super dealloc]; }
- (void) encodeWithCoder: (NSCoder *)coder
{
    if ([_target isEqual: @"NSParagraphStyle"] || [_target isEqual: @"NSMutableParagraphStyle"])
        [coder encodeObject: @"wrong" forKey: @"NSTabStops"];
    else if ([_target isEqual: @"NSTextTab"])
        [coder encodeObject: @"wrong" forKey: @"NSTabOptions"];
    else if ([_target isEqual: @"NSTextList"])
        [coder encodeObject: [NSArray array] forKey: @"NSMarkerFormat"];
    else if ([_target isEqual: @"NSTextBlock"]) {
        unsigned i;
        [coder encodeObject: @"wrong" forKey: @"NSBackgroundColor"];
        for (i = 0; i < 4096; i++)
            [coder encodeDouble: i forKey: [NSString stringWithFormat: @"NSParam%u", i]];
    }
    else if ([_target isEqual: @"NSTextTable"])
        [coder encodeInt64: -1 forKey: @"NSNumCols"];
    else {
        [coder encodeInt: [_target isEqual: @"NSTextTableBlockNoTable"] ? 0 : -1 forKey: @"NSColNum"];
        [coder encodeInt: 1 forKey: @"NSColSpan"];
        [coder encodeInt: 0 forKey: @"NSRowNum"];
        [coder encodeInt: 1 forKey: @"NSRowSpan"];
    }
}
@end

static void test_damaged_input(void)
{
    NSArray *targets = [NSArray arrayWithObjects: @"NSParagraphStyle", @"NSMutableParagraphStyle", @"NSTextTab",
            @"NSTextList", @"NSTextBlock", @"NSTextTable", @"NSTextTableBlock", @"NSTextTableBlockNoTable", nil];
    NSEnumerator *enumerator = [targets objectEnumerator];
    NSString *target;
    while ((target = [enumerator nextObject]) != nil) {
        BOOL survived = YES;
        @try {
            DamagedArchive *archive = [[[DamagedArchive alloc] initWithTarget: target] autorelease];
            (void) decodeMappedObject(archive, [target isEqual: @"NSTextTableBlockNoTable"] ? @"NSTextTableBlock" : target);
        } @catch (NSException *exception) {
            survived = YES;
        }
        expect(survived, "%s damaged archive does not crash", [target UTF8String]);
    }
}

int main(void)
{
    @autoreleasepool {
        test_simple_fixtures();
        test_additional_paragraph_fields();
        test_nested_fixtures();
        test_additional_list_fields();
        test_additional_tab_fields();
        test_additional_block_parameters();
        test_additional_block_colors_and_bounds();
        test_additional_table_fields();
        test_complex_round_trips();
        if (onDarling())
            test_old_and_missing_names();
        test_damaged_input();
    }
    if (failures != 0) {
        printf("FAILED %d\n", failures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
