/* Copyright (c) 2006-2009 Christopher J. W. Lloyd <cjwl@objc.net>

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#import "NSTextStorage_concrete.h"
#import <AppKit/NSParagraphStyle.h>
#import <AppKit/NSShadow.h>
#import <AppKit/NSTextAttachment.h>
#import <AppKit/NSTextList.h>
#import <AppKit/NSTextTable.h>
#import <Foundation/Foundation.h>

@interface NSCoder (UIFTextStorageAttributes)
- (id) _darlingAttributesForKey: (NSString *) key; // UINibDecoder
@end

// AppKit's.
@interface NSMutableAttributedString (UIFTextStorageAttributeFixing)
- (void) fixAttributesInRange: (NSRange) range;
@end

static BOOL readRunNumber(const uint8_t *bytes, NSUInteger count, NSUInteger *offset, NSUInteger *value) {
    *value = 0;
    for (unsigned shift = 0; *offset < count && shift + 7 < 8 * sizeof(NSUInteger); shift += 7) {
        uint8_t byte = bytes[(*offset)++];
        *value |= (NSUInteger) (byte & 127) << shift;
        if (byte < 128)
            return YES;
    }
    return NO;
}

// The classes attribute values and what they hold are made of, for an unarchiver that requires secure coding.
static NSSet *attributeClasses(void) {
    NSMutableSet *classes = [NSMutableSet setWithObjects: [NSDictionary class], [NSArray class], [NSSet class],
                                                          [NSCharacterSet class], [NSString class], [NSValue class],
                                                          [NSData class], [NSURL class], [NSParagraphStyle class],
                                                          [NSTextTab class], [NSTextList class], [NSTextBlock class],
                                                          [NSShadow class], [NSTextAttachment class], nil];
    // AppKit's, which UIFoundation does not link.
    for (NSString *name in [NSArray arrayWithObjects: @"NSFont", @"NSFontDescriptor", @"NSColor", @"NSColorSpace", nil]) {
        Class class = NSClassFromString(name);
        if (class != Nil)
            [classes addObject: class];
    }
    return classes;
}

// Reads the attributes as Foundation writes them: one dictionary under NSAttributes, or for several runs an array of them
// and the run table under NSAttributeInfo. NO when there are some that cannot be read.
static BOOL insertAttributes(NSRangeEntries *entries, NSUInteger length, NSCoder *coder) {
    if (length == 0 || ![coder containsValueForKey: @"NSAttributes"]) {
        NSRangeEntryInsert(entries, NSMakeRange(0, length), [NSDictionary dictionary]);
        return YES;
    }

    id attributes = [coder respondsToSelector: @selector(_darlingAttributesForKey:)]
                            ? [(id) coder _darlingAttributesForKey: @"NSAttributes"]
                            : [coder decodeObjectOfClasses: attributeClasses() forKey: @"NSAttributes"];
    if (![coder containsValueForKey: @"NSAttributeInfo"]) {
        if (![attributes isKindOfClass: [NSDictionary class]])
            return NO;
        NSRangeEntryInsert(entries, NSMakeRange(0, length), attributes);
        return YES;
    }

    NSData *runs = [coder decodeObjectOfClass: [NSData class] forKey: @"NSAttributeInfo"];
    if (![attributes isKindOfClass: [NSArray class]] || ![runs isKindOfClass: [NSData class]])
        return NO;
    const uint8_t *bytes = [runs bytes];
    NSUInteger offset = 0, location = 0;
    while (location < length) {
        NSUInteger runLength, slot;
        if (!readRunNumber(bytes, [runs length], &offset, &runLength) ||
            !readRunNumber(bytes, [runs length], &offset, &slot) || runLength == 0 || runLength > length - location ||
            slot >= [attributes count] || ![[attributes objectAtIndex: slot] isKindOfClass: [NSDictionary class]])
            return NO;
        NSRangeEntryInsert(entries, NSMakeRange(location, runLength), [attributes objectAtIndex: slot]);
        location += runLength;
    }
    return YES;
}

// Attributes that cannot be read do not fail the archive, which loads without them: archives holding some loaded before
// they were read at all. UINibDecoder leaves out just the attribute concerned. NSKeyedUnarchiver cannot decode one value
// of a dictionary, so there all of them go; catching is safe because it restores its position when a nested object raises.
// With NSDecodingFailurePolicySetErrorAndReturn there is no exception to catch: a refused value sets the unarchiver's
// error, and the whole archive fails, as that policy has it.
static void decodeAttributes(NSRangeEntries *entries, NSUInteger length, NSCoder *coder) {
    @try {
        if (insertAttributes(entries, length, coder))
            return;
    } @catch (NSException *exception) {
    }
    NSResetRangeEntries(entries);
    NSRangeEntryInsert(entries, NSMakeRange(0, length), [NSDictionary dictionary]);
    NSLog(@"NSTextStorage: NSAttributes left out, a value did not decode");
}

@implementation NSTextStorage_concrete

+ (BOOL) supportsSecureCoding {
    return YES;
}

- initWithCoder: (NSCoder *) coder {
    [super initWithCoder: coder];

    if ([coder allowsKeyedCoding]) {
        NSKeyedUnarchiver *keyed = (NSKeyedUnarchiver *) coder;

        // A mutable copy, as -initWithString: keeps: the decoded string is immutable, and edits change it in place.
        NSString *decoded = [keyed decodeObjectOfClass: [NSString class] forKey: @"NSString"];
        _string = decoded ? [decoded mutableCopy] : [NSMutableString new];
        _rangeToAttributes = NSCreateRangeToCopiedObjectEntries(0);
        // After the string: the delegate can lead back to this storage, which then has its text.
        _delegate = [keyed decodeObjectForKey: @"NSDelegate"];
        decodeAttributes(_rangeToAttributes, [_string length], coder);
        // Once over the text, as an edit would: AppKit gives the characters a font lacks another one.
        if ([self respondsToSelector: @selector(fixAttributesInRange:)])
            [self fixAttributesInRange: NSMakeRange(0, [_string length])];
    } else {
        // QUIRK: NSArchiver (typedstream) layout of a text storage: the string,
        // then "iI" runs of (1-based attribute dictionary number, length)
        // covering it; a dictionary is archived right after the first run that
        // uses it. Not documented.
        // Evidence: archives written by NSArchiver on macOS 27 (tier 2, MC13.7,
        // fixtures textstorage.typedstream and attributedstring.typedstream).
        // Test: test_quirk_typedstream_text_storage in
        // tests/appkit-typedstream-text.m
        NSString *decoded = [coder decodeObject];
        _string = decoded ? [decoded mutableCopy] : [NSMutableString new];
        _rangeToAttributes = NSCreateRangeToCopiedObjectEntries(0);
        NSUInteger length = [_string length], location = 0;
        if (length == 0)
            NSRangeEntryInsert(_rangeToAttributes, NSMakeRange(0, 0), [NSDictionary dictionary]);
        NSMutableArray *dictionaries = [NSMutableArray array];
        while (location < length) {
            int number;
            unsigned int runLength;
            [coder decodeValuesOfObjCTypes: "iI", &number, &runLength];
            if (number == (int) [dictionaries count] + 1) {
                NSDictionary *attributes = [coder decodeObject];
                if (attributes != nil)
                    [dictionaries addObject: attributes];
            }
            if (number < 1 || number > (int) [dictionaries count] || runLength == 0 || runLength > length - location)
                [NSException raise: NSInvalidArgumentException
                            format: @"-[%@ %s]: bad attribute run %d length %u at %lu of %lu", [self class],
                                    sel_getName(_cmd), number, runLength, (unsigned long) location, (unsigned long) length];
            NSRangeEntryInsert(_rangeToAttributes, NSMakeRange(location, runLength), [dictionaries objectAtIndex: number - 1]);
            location += runLength;
        }
    }
    return self;
}

// Each initializer sets the storage up itself, never through another initializer of the receiver: a subclass that
// overrides several of them then sees exactly the one that was called.
static NSTextStorage_concrete *setUpStorage(NSTextStorage_concrete *self, NSString *string) {
    if (self->_layoutManagers == nil)
        self->_layoutManagers = [NSMutableArray new];
    self->_string = [string mutableCopy];
    self->_rangeToAttributes = NSCreateRangeToCopiedObjectEntries(0);
    NSRangeEntryInsert(self->_rangeToAttributes, NSMakeRange(0, [self->_string length]), [NSDictionary dictionary]);
    return self;
}

- init {
    return (self = [super init]) != nil ? setUpStorage(self, @"") : nil;
}

- initWithString: (NSString *) string {
    return setUpStorage(self, string);
}

- initWithString: (NSString *) string attributes: (NSDictionary *) attributes {
    // NSAttributedString only provides this initializer for its own concrete
    // classes, so the text storage supplies it for itself.
    setUpStorage(self, string);
    if ([attributes count] > 0)
        [self setAttributes: attributes range: NSMakeRange(0, [string length])];
    return self;
}

- initWithAttributedString: (NSAttributedString *) attributedString {
    setUpStorage(self, @"");
    [self setAttributedString: attributedString];
    return self;
}

- (void) dealloc {
    [_string release];
    NSFreeRangeEntries(_rangeToAttributes);
    [super dealloc];
}

- (NSString *) string {
    return _string;
}

- (NSDictionary *) attributesAtIndex: (NSUInteger) location
                      effectiveRange: (NSRangePointer) effectiveRangep
{
    NSDictionary *result;

    NSAssert2(location <= [self length], @"index %lu beyond length %lu", (unsigned long) location,
              (unsigned long) [self length]);

    if ((result = NSRangeEntryAtIndex(_rangeToAttributes, location,
                                      effectiveRangep)) == nil)
        result = [NSDictionary dictionary];

    if (effectiveRangep != NULL && effectiveRangep->length == NSNotFound)
        effectiveRangep->length = [self length] - effectiveRangep->location;

    return [[result retain] autorelease];
}

static inline NSInteger
replaceCharactersInRangeWithString(NSTextStorage_concrete *self, NSRange range,
                                   NSString *string)
{
    NSInteger delta = (NSInteger) [string length] - (NSInteger) range.length;

    [self->_string replaceCharactersInRange: range withString: string];

    // NSRangeEntriesDump(self->_rangeToAttributes);

    NSRangeEntriesExpandAndWipe(self->_rangeToAttributes, range, delta);
    if (NSCountRangeEntries(self->_rangeToAttributes) == 0)
        NSRangeEntryInsert(self->_rangeToAttributes,
                           NSMakeRange(0, [self->_string length]),
                           [NSDictionary dictionary]);

    NSRangeEntriesVerify(self->_rangeToAttributes, [self length]);

    return delta;
}

static inline void setAttributes(NSTextStorage_concrete *self,
                                 NSDictionary *attributes, NSRange range)
{
    if (attributes == nil)
        attributes = [NSDictionary dictionary];

    if ([self->_string length] == 0) {
        NSResetRangeEntries(self->_rangeToAttributes);
        NSRangeEntryInsert(self->_rangeToAttributes, range, attributes);
    } else if (range.length > 0) {
        NSRangeEntriesDivideAndConquer(self->_rangeToAttributes, range);
        NSRangeEntryInsert(self->_rangeToAttributes, range, attributes);
    }

    NSRangeEntriesVerify(self->_rangeToAttributes, [self length]);
}

static inline void
replaceCharactersInRangeWithAttributedString(NSTextStorage_concrete *self,
                                             NSRange replaced,
                                             NSAttributedString *other)
{
    NSString *string = [other string];
    NSUInteger location = 0;
    NSUInteger limit = [string length];

    // Read every attribute run of other before anything changes. When reading
    // them raises, the exception reaches the caller with the storage as it was
    // and no edit recorded, as on macOS (see
    // tests/text-storage-replace-attributed-exception.m).
    NSMutableArray *runAttributes = [NSMutableArray array];
    NSMutableArray *runRanges = [NSMutableArray array];
    while (location < limit) {
        NSRange effectiveRange;
        NSDictionary *attributes = [other attributesAtIndex: location
                                             effectiveRange: &effectiveRange];
        [runAttributes addObject: attributes ?: [NSDictionary dictionary]];
        [runRanges addObject: [NSValue valueWithRange: NSMakeRange(replaced.location + location,
                                                                   effectiveRange.length)]];
        location = NSMaxRange(effectiveRange);
    }

    NSInteger delta = replaceCharactersInRangeWithString(self, replaced, string);

    for (NSUInteger i = 0; i < [runRanges count]; i++)
        setAttributes(self, [runAttributes objectAtIndex: i],
                      [[runRanges objectAtIndex: i] rangeValue]);

    if (limit == 0) {
        // That will just try to merge attributes at the location when possible
        NSRangeEntryInsert(self->_rangeToAttributes,
                           NSMakeRange(replaced.location, 0), nil);
    }

    [self edited: NSTextStorageEditedAttributes | NSTextStorageEditedCharacters
                     range: replaced
            changeInLength: delta];
}

- (void) replaceCharactersInRange: (NSRange) range
                       withString: (NSString *) string
{
    NSInteger delta = replaceCharactersInRangeWithString(self, range, string);
    [self edited: NSTextStorageEditedAttributes | NSTextStorageEditedCharacters
                     range: range
            changeInLength: delta];
}

- (void) setAttributes: (NSDictionary *) attributes range: (NSRange) range {
    setAttributes(self, attributes, range);
    [self edited: NSTextStorageEditedAttributes range: range changeInLength: 0];
}

- (void) replaceCharactersInRange: (NSRange) replaced
             withAttributedString: (NSAttributedString *) other
{
    replaceCharactersInRangeWithAttributedString(self, replaced, other);
}

- (void) setAttributedString: (NSAttributedString *) attributedString {
    [self beginEditing];
    @try {
        replaceCharactersInRangeWithAttributedString(
                self, NSMakeRange(0, [self length]), attributedString);
    } @finally {
        [self endEditing];
    }
}

- (NSMutableString *) mutableString {
    return [[[NSClassFromString(
            @"NSMutableStringProxyForMutableAttributedString")
            allocWithZone: NULL]
            performSelector: @selector(initWithMutableAttributedString:)
                 withObject: self] autorelease];
}

- (void) fixAttributesAfterEditingRange: (NSRange) range {
}

@end
