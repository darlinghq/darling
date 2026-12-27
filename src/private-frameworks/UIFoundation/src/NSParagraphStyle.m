/* Copyright (c) 2006-2007 Christopher J. W. Lloyd <cjwl@objc.net>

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

#import "UIFoundation-ExtraIvars.h"
#include <stdio.h>
#import <Foundation/NSKeyedArchiver.h>
#import <Foundation/NSLocale.h>

#import "NSParagraphStyle-Private.h"
#import <Foundation/NSRaise.h>
#import <AppKit/NSTextBlock.h>
#import <AppKit/NSTextList.h>
#import <AppKit/NSTextTab.h>
#import <AppKit/NSTextTable.h>
#import <AppKit/NSTextTableBlock.h>

static BOOL containsMacParagraphKey(NSCoder *coder) {
    static NSString *keys[] = {
        @"NSAlignment", @"NSAllowsTighteningForTruncation", @"NSDefaultTabInterval",
        @"NSFirstLineHeadIndent", @"NSHeadIndent", @"NSHeaderLevel",
        @"NSHyphenationFactor", @"NSLineBreakMode", @"NSLineHeightMultiple",
        @"NSLineSpacing", @"NSMaxLineHeight", @"NSMinLineHeight",
        @"NSParagraphSpacing", @"NSParagraphSpacingBefore", @"NSTabStops",
        @"NSTailIndent", @"NSTextBlocks", @"NSTextLists",
        @"NSTighteningFactorForTruncation", @"NSUsesDefaultHyphenation",
        @"NSLineBreakStrategy", @"NSCompositionLanguage", @"NSSecondaryLineBreakMode",
        @"NSSpansAllLines", @"NSWritingDirection"
    };
    unsigned i;
    for (i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
        if ([coder containsValueForKey: keys[i]])
            return YES;
    return NO;
}

static BOOL containsOldParagraphKey(NSCoder *coder) {
    static NSString *keys[] = {
        @"Alignment", @"AllowsDefaultTighteningForTruncation", @"BaseWritingDirection",
        @"Blocks", @"DefaultTabInterval", @"FirstLineHeadIndent", @"HeadIndent",
        @"HeaderLevel", @"HyphenationFactor", @"LineBreakMode", @"LineHeightMultiple",
        @"LineSpacing", @"Lists", @"MaximumLineHeight", @"MinimumLineHeight",
        @"ParagraphSpacing", @"ParagraphSpacingBefore", @"Tabs", @"TailIndent",
        @"TighteningFactor", @"UsesDefaultHyphenation", @"LineBreakStrategy",
        @"CompositionLanguage", @"FullyJustified", @"SecondaryLineBreakMode", @"SpansAllLines"
    };
    unsigned i;
    for (i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
        if ([coder containsValueForKey: keys[i]])
            return YES;
    return NO;
}

static id decodeParagraphCollection(NSCoder *coder, NSString *key, Class memberClass) {
    NSMutableSet *classes = [NSMutableSet setWithObjects: [NSArray class], [NSMutableArray class], memberClass, nil];
    if (memberClass == [NSTextBlock class]) {
        [classes addObject: [NSTextTable class]];
        [classes addObject: [NSTextTableBlock class]];
    }
    id collection = [coder decodeObjectOfClasses: classes forKey: key];
    if (collection != nil && ![collection isKindOfClass: [NSArray class]])
        [NSException raise: NSInvalidArgumentException format: @"invalid paragraph style collection"];
    return collection;
}

@implementation NSParagraphStyle

+ (BOOL) supportsSecureCoding {
    return YES;
}

+ (NSParagraphStyle *) defaultParagraphStyle {
    static NSParagraphStyle *shared = nil;

    if (shared == nil)
        shared = [self new];

    return shared;
}

// Right to left for languages written that way (Arabic, Hebrew, ...), left to
// right otherwise; nil means the user's preferred language.
+ (NSWritingDirection) defaultWritingDirectionForLanguage: (NSString *) languageName {
    NSString *language = languageName ? languageName : [[NSLocale preferredLanguages] firstObject];
    if (language == nil)
        return NSWritingDirectionLeftToRight;
    return [NSLocale characterDirectionForLanguage: language] ==
                           NSLocaleLanguageDirectionRightToLeft
                   ? NSWritingDirectionRightToLeft
                   : NSWritingDirectionLeftToRight;
}

+ (NSArray *) _defaultTabStops {
    static NSArray *shared = nil;

    if (shared == nil) {
        int i, count = 12;
        NSTextTab *tabs[count];

        for (i = 0; i < count; i++) {
            tabs[i] = [[[NSTextTab alloc] initWithType: NSLeftTabStopType
                                              location: (i + 1) * 28.0]
                    autorelease];
        }
        shared = [[NSArray alloc] initWithObjects: tabs count: count];
    }

    return shared;
}

- (void) _initWithDefaults {
    UIF_EXTRA_NSParagraphStyle(self)->_writingDirection = NSWritingDirectionNatural;
    UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_textBlocks = nil;
    UIF_EXTRA_NSParagraphStyle(self)->_textLists = nil;
    UIF_EXTRA_NSParagraphStyle(self)->_headerLevel = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_headIndent = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_tailIndent = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_alignment = NSNaturalTextAlignment;
    UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode = NSLineBreakByWordWrapping;
    UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_tabStops = [[[self class] _defaultTabStops] mutableCopy];
    UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_tighteningFactorForTruncation = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_usesDefaultHyphenation = NO;
    UIF_EXTRA_NSParagraphStyle(self)->_allowsDefaultTighteningForTruncation = YES;
    UIF_EXTRA_NSParagraphStyle(self)->_lineBreakStrategy = NSLineBreakStrategyNone;
    UIF_EXTRA_NSParagraphStyle(self)->_compositionLanguage = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_fullyJustified = NO;
    UIF_EXTRA_NSParagraphStyle(self)->_secondaryLineBreakMode = 0;
    UIF_EXTRA_NSParagraphStyle(self)->_spansAllLines = NO;
}

- initWithCoder: (NSCoder *) coder {
    if ([coder allowsKeyedCoding]) {
        BOOL macNames = containsMacParagraphKey(coder);
        BOOL oldNames = !macNames && containsOldParagraphKey(coder);
        NSArray *tabStops = nil;
        [self _initWithDefaults];

        // QUIRK: keyed archives use the NS-prefixed keys and omission values observed in archives that our own
        // programs wrote on macOS 26.7.3 (tier 2). A direction is stored plus one, tabs are always present, and alignment,
        // tightening and the numeric fields use their observed omission values. Test: uifoundation_paragraph_style_coding.
        if (!oldNames) {
            UIF_EXTRA_NSParagraphStyle(self)->_writingDirection = [coder containsValueForKey: @"NSWritingDirection"]
                    ? [coder decodeIntForKey: @"NSWritingDirection"] - 1 : NSWritingDirectionNatural;
            UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing = [coder decodeDoubleForKey: @"NSParagraphSpacing"];
            UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore = [coder decodeDoubleForKey: @"NSParagraphSpacingBefore"];
            UIF_EXTRA_NSParagraphStyle(self)->_textBlocks = [decodeParagraphCollection(coder, @"NSTextBlocks", [NSTextBlock class]) retain];
            UIF_EXTRA_NSParagraphStyle(self)->_textLists = [decodeParagraphCollection(coder, @"NSTextLists", [NSTextList class]) retain];
            UIF_EXTRA_NSParagraphStyle(self)->_headerLevel = (NSInteger) [coder decodeDoubleForKey: @"NSHeaderLevel"];
            UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent = [coder decodeDoubleForKey: @"NSFirstLineHeadIndent"];
            UIF_EXTRA_NSParagraphStyle(self)->_headIndent = [coder decodeDoubleForKey: @"NSHeadIndent"];
            UIF_EXTRA_NSParagraphStyle(self)->_tailIndent = [coder decodeDoubleForKey: @"NSTailIndent"];
            UIF_EXTRA_NSParagraphStyle(self)->_alignment = [coder decodeIntForKey: @"NSAlignment"];
            UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode = [coder decodeIntForKey: @"NSLineBreakMode"];
            UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight = [coder decodeDoubleForKey: @"NSMinLineHeight"];
            UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight = [coder decodeDoubleForKey: @"NSMaxLineHeight"];
            UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple = [coder decodeDoubleForKey: @"NSLineHeightMultiple"];
            UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing = [coder decodeDoubleForKey: @"NSLineSpacing"];
            UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval = [coder decodeDoubleForKey: @"NSDefaultTabInterval"];
            tabStops = decodeParagraphCollection(coder, @"NSTabStops", [NSTextTab class]);
            UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor = [coder decodeFloatForKey: @"NSHyphenationFactor"];
            UIF_EXTRA_NSParagraphStyle(self)->_tighteningFactorForTruncation =
                    [coder decodeFloatForKey: @"NSTighteningFactorForTruncation"];
            UIF_EXTRA_NSParagraphStyle(self)->_allowsDefaultTighteningForTruncation =
                    [coder decodeBoolForKey: @"NSAllowsTighteningForTruncation"];
            UIF_EXTRA_NSParagraphStyle(self)->_usesDefaultHyphenation =
                    [coder decodeBoolForKey: @"NSUsesDefaultHyphenation"];
            UIF_EXTRA_NSParagraphStyle(self)->_lineBreakStrategy =
                    [coder decodeIntegerForKey: @"NSLineBreakStrategy"];
            UIF_EXTRA_NSParagraphStyle(self)->_compositionLanguage =
                    [coder decodeIntegerForKey: @"NSCompositionLanguage"];
            UIF_EXTRA_NSParagraphStyle(self)->_secondaryLineBreakMode =
                    [coder decodeIntegerForKey: @"NSSecondaryLineBreakMode"];
            UIF_EXTRA_NSParagraphStyle(self)->_spansAllLines = [coder decodeBoolForKey: @"NSSpansAllLines"];
        } else {
            // Earlier Darling releases wrote these names. Keep reading them so their documents remain usable.
            UIF_EXTRA_NSParagraphStyle(self)->_writingDirection = [coder containsValueForKey: @"BaseWritingDirection"]
                    ? [coder decodeIntForKey: @"BaseWritingDirection"] : NSWritingDirectionNatural;
            UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing = [coder decodeFloatForKey: @"ParagraphSpacing"];
            UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore = [coder decodeFloatForKey: @"ParagraphSpacingBefore"];
            UIF_EXTRA_NSParagraphStyle(self)->_textBlocks = [decodeParagraphCollection(coder, @"Blocks", [NSTextBlock class]) retain];
            UIF_EXTRA_NSParagraphStyle(self)->_textLists = [decodeParagraphCollection(coder, @"Lists", [NSTextList class]) retain];
            UIF_EXTRA_NSParagraphStyle(self)->_headerLevel = [coder decodeIntegerForKey: @"HeaderLevel"];
            UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent = [coder decodeFloatForKey: @"FirstLineHeadIndent"];
            UIF_EXTRA_NSParagraphStyle(self)->_headIndent = [coder decodeFloatForKey: @"HeadIndent"];
            UIF_EXTRA_NSParagraphStyle(self)->_tailIndent = [coder decodeFloatForKey: @"TailIndent"];
            UIF_EXTRA_NSParagraphStyle(self)->_alignment = [coder decodeIntForKey: @"Alignment"];
            UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode = [coder decodeIntForKey: @"LineBreakMode"];
            UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight = [coder decodeFloatForKey: @"MinimumLineHeight"];
            UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight = [coder decodeFloatForKey: @"MaximumLineHeight"];
            UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple = [coder decodeFloatForKey: @"LineHeightMultiple"];
            UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing = [coder decodeFloatForKey: @"LineSpacing"];
            UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval = [coder decodeFloatForKey: @"DefaultTabInterval"];
            tabStops = decodeParagraphCollection(coder, @"Tabs", [NSTextTab class]);
            UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor = [coder decodeFloatForKey: @"HyphenationFactor"];
            UIF_EXTRA_NSParagraphStyle(self)->_tighteningFactorForTruncation = [coder decodeFloatForKey: @"TighteningFactor"];
            UIF_EXTRA_NSParagraphStyle(self)->_allowsDefaultTighteningForTruncation =
                    [coder decodeBoolForKey: @"AllowsDefaultTighteningForTruncation"];
            UIF_EXTRA_NSParagraphStyle(self)->_usesDefaultHyphenation = [coder decodeBoolForKey: @"UsesDefaultHyphenation"];
            UIF_EXTRA_NSParagraphStyle(self)->_lineBreakStrategy = [coder decodeIntegerForKey: @"LineBreakStrategy"];
            UIF_EXTRA_NSParagraphStyle(self)->_compositionLanguage = [coder decodeIntegerForKey: @"CompositionLanguage"];
            UIF_EXTRA_NSParagraphStyle(self)->_fullyJustified = [coder decodeBoolForKey: @"FullyJustified"];
            UIF_EXTRA_NSParagraphStyle(self)->_secondaryLineBreakMode =
                    [coder decodeIntegerForKey: @"SecondaryLineBreakMode"];
            UIF_EXTRA_NSParagraphStyle(self)->_spansAllLines = [coder decodeBoolForKey: @"SpansAllLines"];
        }
        [UIF_EXTRA_NSParagraphStyle(self)->_tabStops release];
        UIF_EXTRA_NSParagraphStyle(self)->_tabStops = tabStops ? [tabStops mutableCopy]
                                                               : [[[self class] _defaultTabStops] mutableCopy];
        UIF_EXTRA_NSParagraphStyle(self)->_horizontalAlignment =
                UIFHorizontalAlignmentForAlignment(UIF_EXTRA_NSParagraphStyle(self)->_alignment);

    } else {
        // QUIRK: NSArchiver (typedstream) layout of a paragraph style: the
        // type string "CC@S" (alignment in the legacy NSTextAlignment
        // numbering, the line break mode, the tab stops or nil, a short of
        // flags), then, when any flag is set, an array "[Nf]" with one float per
        // set flag in ascending bit order: 0x01 line spacing, 0x02 paragraph
        // spacing, 0x04 head indent, 0x08 tail indent, 0x10 first-line head
        // indent, 0x20 minimum line height, 0x40 maximum line height, 0x80 line
        // height multiple, 0x100 paragraph spacing before, 0x200 default tab
        // interval, 0x400 hyphenation factor. The base writing direction is not
        // archived. Flags outside that set are refused rather than guessed. Not
        // documented. Evidence: archives written by NSArchiver on macOS 26.7.3
        // (tier 2, MC26.12, MAC-EVIDENCE.md and mac-probes/v246-paragraphstyle-archive.m),
        // earlier an archive written on macOS 27 (MC13.7, fixture
        // paragraphstyle.typedstream). Test: test_quirk_typedstream_paragraph_style
        // and test_quirk_typedstream_paragraph_style_flags in
        // tests/appkit-typedstream-text.m
        unsigned char alignment, lineBreakMode;
        NSArray *tabStops;
        unsigned short flags;
        [coder decodeValuesOfObjCTypes: "CC@S", &alignment, &lineBreakMode, &tabStops, &flags];
        [tabStops autorelease];
        if (alignment > NSNaturalTextAlignment || lineBreakMode > NSLineBreakByTruncatingMiddle ||
            (flags & ~0x7ffu) != 0)
            [NSException raise: NSInvalidArgumentException
                        format: @"-[%@ %s]: unsupported archived values %u %u %u", [self class], sel_getName(_cmd),
                                alignment, lineBreakMode, flags];
        float values[11];
        unsigned valueCount = 0;
        for (unsigned bit = 0; bit < 11; bit++)
            if (flags & (1u << bit))
                valueCount++;
        if (valueCount > 0) {
            char type[16];
            snprintf(type, sizeof(type), "[%uf]", valueCount);
            [coder decodeValueOfObjCType: type at: values];
        }
        float fields[11] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        for (unsigned bit = 0, next = 0; bit < 11; bit++)
            if (flags & (1u << bit))
                fields[bit] = values[next++];
        [self _initWithDefaults];
        UIF_EXTRA_NSParagraphStyle(self)->_alignment = alignment;
        UIF_EXTRA_NSParagraphStyle(self)->_horizontalAlignment = UIFHorizontalAlignmentForAlignment(alignment);
        UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode = lineBreakMode;
        UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing = fields[0];
        UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing = fields[1];
        UIF_EXTRA_NSParagraphStyle(self)->_headIndent = fields[2];
        UIF_EXTRA_NSParagraphStyle(self)->_tailIndent = fields[3];
        UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent = fields[4];
        UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight = fields[5];
        UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight = fields[6];
        UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple = fields[7];
        UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore = fields[8];
        UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval = fields[9];
        UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor = fields[10];
        if (tabStops != nil) {
            [UIF_EXTRA_NSParagraphStyle(self)->_tabStops release];
            UIF_EXTRA_NSParagraphStyle(self)->_tabStops = [tabStops mutableCopy];
        }
    }

    return self;
}

- init {
    [self _initWithDefaults];
    return self;
}

- initWithParagraphStyle: (NSParagraphStyle *) other {
    UIF_EXTRA_NSParagraphStyle(self)->_writingDirection = UIF_EXTRA_NSParagraphStyle(other)->_writingDirection;
    UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing = UIF_EXTRA_NSParagraphStyle(other)->_paragraphSpacing;
    UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore = UIF_EXTRA_NSParagraphStyle(other)->_paragraphSpacingBefore;
    UIF_EXTRA_NSParagraphStyle(self)->_textBlocks = [UIF_EXTRA_NSParagraphStyle(other)->_textBlocks copy];
    UIF_EXTRA_NSParagraphStyle(self)->_textLists = [UIF_EXTRA_NSParagraphStyle(other)->_textLists copy];
    UIF_EXTRA_NSParagraphStyle(self)->_headerLevel = UIF_EXTRA_NSParagraphStyle(other)->_headerLevel;
    UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent = UIF_EXTRA_NSParagraphStyle(other)->_firstLineHeadIndent;
    UIF_EXTRA_NSParagraphStyle(self)->_headIndent = UIF_EXTRA_NSParagraphStyle(other)->_headIndent;
    UIF_EXTRA_NSParagraphStyle(self)->_tailIndent = UIF_EXTRA_NSParagraphStyle(other)->_tailIndent;
    UIF_EXTRA_NSParagraphStyle(self)->_alignment = UIF_EXTRA_NSParagraphStyle(other)->_alignment;
    UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode = UIF_EXTRA_NSParagraphStyle(other)->_lineBreakMode;
    UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight = UIF_EXTRA_NSParagraphStyle(other)->_minimumLineHeight;
    UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight = UIF_EXTRA_NSParagraphStyle(other)->_maximumLineHeight;
    UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple = UIF_EXTRA_NSParagraphStyle(other)->_lineHeightMultiple;
    UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing = UIF_EXTRA_NSParagraphStyle(other)->_lineSpacing;
    UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval = UIF_EXTRA_NSParagraphStyle(other)->_defaultTabInterval;
    UIF_EXTRA_NSParagraphStyle(self)->_tabStops = [UIF_EXTRA_NSParagraphStyle(other)->_tabStops mutableCopy];
    UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor = UIF_EXTRA_NSParagraphStyle(other)->_hyphenationFactor;
    UIF_EXTRA_NSParagraphStyle(self)->_tighteningFactorForTruncation = UIF_EXTRA_NSParagraphStyle(other)->_tighteningFactorForTruncation;
    UIF_EXTRA_NSParagraphStyle(self)->_horizontalAlignment = UIF_EXTRA_NSParagraphStyle(other)->_horizontalAlignment;
    UIF_EXTRA_NSParagraphStyle(self)->_usesDefaultHyphenation = UIF_EXTRA_NSParagraphStyle(other)->_usesDefaultHyphenation;
    UIF_EXTRA_NSParagraphStyle(self)->_allowsDefaultTighteningForTruncation = UIF_EXTRA_NSParagraphStyle(other)->_allowsDefaultTighteningForTruncation;
    UIF_EXTRA_NSParagraphStyle(self)->_lineBreakStrategy = UIF_EXTRA_NSParagraphStyle(other)->_lineBreakStrategy;
    UIF_EXTRA_NSParagraphStyle(self)->_compositionLanguage = UIF_EXTRA_NSParagraphStyle(other)->_compositionLanguage;
    UIF_EXTRA_NSParagraphStyle(self)->_fullyJustified = UIF_EXTRA_NSParagraphStyle(other)->_fullyJustified;
    UIF_EXTRA_NSParagraphStyle(self)->_secondaryLineBreakMode = UIF_EXTRA_NSParagraphStyle(other)->_secondaryLineBreakMode;
    UIF_EXTRA_NSParagraphStyle(self)->_spansAllLines = UIF_EXTRA_NSParagraphStyle(other)->_spansAllLines;
    return self;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    if ([coder isKindOfClass: [NSKeyedArchiver class]]) {
        if (UIF_EXTRA_NSParagraphStyle(self)->_writingDirection != NSWritingDirectionNatural)
            [coder encodeInt: UIF_EXTRA_NSParagraphStyle(self)->_writingDirection + 1 forKey: @"NSWritingDirection"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing forKey: @"NSParagraphSpacing"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore forKey: @"NSParagraphSpacingBefore"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_textBlocks != nil)
            [coder encodeObject: UIF_EXTRA_NSParagraphStyle(self)->_textBlocks forKey: @"NSTextBlocks"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_textLists != nil)
            [coder encodeObject: UIF_EXTRA_NSParagraphStyle(self)->_textLists forKey: @"NSTextLists"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_headerLevel != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_headerLevel forKey: @"NSHeaderLevel"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent forKey: @"NSFirstLineHeadIndent"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_headIndent != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_headIndent forKey: @"NSHeadIndent"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_tailIndent != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_tailIndent forKey: @"NSTailIndent"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_alignment != NSTextAlignmentLeft)
            [coder encodeInt: UIF_EXTRA_NSParagraphStyle(self)->_alignment forKey: @"NSAlignment"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode != NSLineBreakByWordWrapping)
            [coder encodeInt: UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode forKey: @"NSLineBreakMode"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight forKey: @"NSMinLineHeight"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight forKey: @"NSMaxLineHeight"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple forKey: @"NSLineHeightMultiple"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing forKey: @"NSLineSpacing"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval != 0)
            [coder encodeDouble: UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval forKey: @"NSDefaultTabInterval"];
        [coder encodeObject: [UIF_EXTRA_NSParagraphStyle(self)->_tabStops isEqual: [[self class] _defaultTabStops]]
                                     ? nil : UIF_EXTRA_NSParagraphStyle(self)->_tabStops
                     forKey: @"NSTabStops"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor != 0)
            [coder encodeFloat: UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor forKey: @"NSHyphenationFactor"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_tighteningFactorForTruncation != 0)
            [coder encodeFloat: UIF_EXTRA_NSParagraphStyle(self)->_tighteningFactorForTruncation
                        forKey: @"NSTighteningFactorForTruncation"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_allowsDefaultTighteningForTruncation)
            [coder encodeInt: 1 forKey: @"NSAllowsTighteningForTruncation"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_usesDefaultHyphenation)
            [coder encodeBool: YES forKey: @"NSUsesDefaultHyphenation"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_lineBreakStrategy != NSLineBreakStrategyNone)
            [coder encodeInteger: UIF_EXTRA_NSParagraphStyle(self)->_lineBreakStrategy forKey: @"NSLineBreakStrategy"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_compositionLanguage != 0)
            [coder encodeInteger: UIF_EXTRA_NSParagraphStyle(self)->_compositionLanguage forKey: @"NSCompositionLanguage"];
        // QUIRK: fullyJustified is omitted even when true. Evidence: a public-API archive from macOS 26.7.3
        // (tier 2). Test: uifoundation_paragraph_style_coding.
        if (UIF_EXTRA_NSParagraphStyle(self)->_secondaryLineBreakMode != 0)
            [coder encodeInteger: UIF_EXTRA_NSParagraphStyle(self)->_secondaryLineBreakMode forKey: @"NSSecondaryLineBreakMode"];
        if (UIF_EXTRA_NSParagraphStyle(self)->_spansAllLines)
            [coder encodeBool: YES forKey: @"NSSpansAllLines"];
    } else {
        NSUnimplementedMethod();
    }
}

- (void) dealloc {
    [UIF_EXTRA_NSParagraphStyle(self)->_textBlocks release];
    [UIF_EXTRA_NSParagraphStyle(self)->_textLists release];
    [UIF_EXTRA_NSParagraphStyle(self)->_tabStops release];
    UIF_EXTRA_FREE(NSParagraphStyle, self);
    [super dealloc];
}

- copyWithZone: (NSZone *) zone {
    return [self retain];
}

static inline id mutableCopyWithZone(NSParagraphStyle *self, NSZone *zone) {
    return [[NSMutableParagraphStyle allocWithZone: zone]
            initWithParagraphStyle: self];
}

- mutableCopy {
    return mutableCopyWithZone(self, NULL);
}

- mutableCopyWithZone: (NSZone *) zone {
    return mutableCopyWithZone(self, zone);
}

- (NSInteger) horizontalAlignment {
    return UIF_EXTRA_NSParagraphStyle(self)->_horizontalAlignment;
}

- (NSWritingDirection) baseWritingDirection {
    return UIF_EXTRA_NSParagraphStyle(self)->_writingDirection;
}

- (CGFloat) paragraphSpacing {
    return UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing;
}

- (CGFloat) paragraphSpacingBefore {
    return UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore;
}

- (NSArray *) textBlocks {
    return UIF_EXTRA_NSParagraphStyle(self)->_textBlocks;
}

- (NSArray *) textLists {
    return UIF_EXTRA_NSParagraphStyle(self)->_textLists;
}

- (NSInteger) headerLevel {
    return UIF_EXTRA_NSParagraphStyle(self)->_headerLevel;
}

- (CGFloat) firstLineHeadIndent {
    return UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent;
}

- (CGFloat) headIndent {
    return UIF_EXTRA_NSParagraphStyle(self)->_headIndent;
}

- (CGFloat) tailIndent {
    return UIF_EXTRA_NSParagraphStyle(self)->_tailIndent;
}

- (NSTextAlignment) alignment {
    return UIF_EXTRA_NSParagraphStyle(self)->_alignment;
}

- (NSLineBreakMode) lineBreakMode {
    return UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode;
}

- (CGFloat) minimumLineHeight {
    return UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight;
}

- (CGFloat) maximumLineHeight {
    return UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight;
}

- (CGFloat) lineHeightMultiple {
    return UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple;
}

- (CGFloat) lineSpacing {
    return UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing;
}

- (CGFloat) defaultTabInterval {
    return UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval;
}

- (NSArray *) tabStops {
    return [[UIF_EXTRA_NSParagraphStyle(self)->_tabStops copy] autorelease];
}

- (float) hyphenationFactor {
    return UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor;
}

- (float) tighteningFactorForTruncation {
    return UIF_EXTRA_NSParagraphStyle(self)->_tighteningFactorForTruncation;
}

- (BOOL) usesDefaultHyphenation {
    return UIF_EXTRA_NSParagraphStyle(self)->_usesDefaultHyphenation;
}

- (BOOL) allowsDefaultTighteningForTruncation {
    return UIF_EXTRA_NSParagraphStyle(self)->_allowsDefaultTighteningForTruncation;
}

- (NSLineBreakStrategy) lineBreakStrategy {
    return UIF_EXTRA_NSParagraphStyle(self)->_lineBreakStrategy;
}

// QUIRK: these private paragraph properties are stored, copied, compared and archived, but do not affect typesetting.
// Evidence: archives that our own programs wrote on macOS 26.7.3 after setting them (tier 2).
// Test: uifoundation_paragraph_style_coding.
- (NSInteger) compositionLanguage {
    return UIF_EXTRA_NSParagraphStyle(self)->_compositionLanguage;
}

- (BOOL) isFullyJustified {
    return UIF_EXTRA_NSParagraphStyle(self)->_fullyJustified;
}

- (NSLineBreakMode) secondaryLineBreakMode {
    return UIF_EXTRA_NSParagraphStyle(self)->_secondaryLineBreakMode;
}

- (BOOL) spansAllLines {
    return UIF_EXTRA_NSParagraphStyle(self)->_spansAllLines;
}

- (BOOL) isEqual: (id) object {
    if (self == object) {
        return YES;
    }
    if (![object isKindOfClass: [NSParagraphStyle class]]) {
        return NO;
    }
    NSParagraphStyle *other = (NSParagraphStyle *) object;
    return (UIF_EXTRA_NSParagraphStyle(self)->_writingDirection == UIF_EXTRA_NSParagraphStyle(other)->_writingDirection &&
            UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing == UIF_EXTRA_NSParagraphStyle(other)->_paragraphSpacing &&
            UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore == UIF_EXTRA_NSParagraphStyle(other)->_paragraphSpacingBefore &&
            UIF_EXTRA_NSParagraphStyle(self)->_headerLevel == UIF_EXTRA_NSParagraphStyle(other)->_headerLevel &&
            UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent == UIF_EXTRA_NSParagraphStyle(other)->_firstLineHeadIndent &&
            UIF_EXTRA_NSParagraphStyle(self)->_headIndent == UIF_EXTRA_NSParagraphStyle(other)->_headIndent &&
            UIF_EXTRA_NSParagraphStyle(self)->_tailIndent == UIF_EXTRA_NSParagraphStyle(other)->_tailIndent &&
            UIF_EXTRA_NSParagraphStyle(self)->_alignment == UIF_EXTRA_NSParagraphStyle(other)->_alignment &&
            UIF_EXTRA_NSParagraphStyle(self)->_horizontalAlignment == UIF_EXTRA_NSParagraphStyle(other)->_horizontalAlignment &&
            UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode == UIF_EXTRA_NSParagraphStyle(other)->_lineBreakMode &&
            UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight == UIF_EXTRA_NSParagraphStyle(other)->_minimumLineHeight &&
            UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight == UIF_EXTRA_NSParagraphStyle(other)->_maximumLineHeight &&
            UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple == UIF_EXTRA_NSParagraphStyle(other)->_lineHeightMultiple &&
            UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing == UIF_EXTRA_NSParagraphStyle(other)->_lineSpacing &&
            UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval == UIF_EXTRA_NSParagraphStyle(other)->_defaultTabInterval &&
            UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor == UIF_EXTRA_NSParagraphStyle(other)->_hyphenationFactor &&
            UIF_EXTRA_NSParagraphStyle(self)->_tighteningFactorForTruncation ==
                    UIF_EXTRA_NSParagraphStyle(other)->_tighteningFactorForTruncation &&
            UIF_EXTRA_NSParagraphStyle(self)->_usesDefaultHyphenation == UIF_EXTRA_NSParagraphStyle(other)->_usesDefaultHyphenation &&
            UIF_EXTRA_NSParagraphStyle(self)->_allowsDefaultTighteningForTruncation ==
                    UIF_EXTRA_NSParagraphStyle(other)->_allowsDefaultTighteningForTruncation &&
            UIF_EXTRA_NSParagraphStyle(self)->_lineBreakStrategy == UIF_EXTRA_NSParagraphStyle(other)->_lineBreakStrategy &&
            UIF_EXTRA_NSParagraphStyle(self)->_compositionLanguage == UIF_EXTRA_NSParagraphStyle(other)->_compositionLanguage &&
            UIF_EXTRA_NSParagraphStyle(self)->_fullyJustified == UIF_EXTRA_NSParagraphStyle(other)->_fullyJustified &&
            UIF_EXTRA_NSParagraphStyle(self)->_secondaryLineBreakMode == UIF_EXTRA_NSParagraphStyle(other)->_secondaryLineBreakMode &&
            UIF_EXTRA_NSParagraphStyle(self)->_spansAllLines == UIF_EXTRA_NSParagraphStyle(other)->_spansAllLines &&
            (UIF_EXTRA_NSParagraphStyle(self)->_tabStops == UIF_EXTRA_NSParagraphStyle(other)->_tabStops ||
             [UIF_EXTRA_NSParagraphStyle(self)->_tabStops isEqual: UIF_EXTRA_NSParagraphStyle(other)->_tabStops]) &&
            (UIF_EXTRA_NSParagraphStyle(self)->_textBlocks == UIF_EXTRA_NSParagraphStyle(other)->_textBlocks ||
             [UIF_EXTRA_NSParagraphStyle(self)->_textBlocks isEqual: UIF_EXTRA_NSParagraphStyle(other)->_textBlocks]) &&
            (UIF_EXTRA_NSParagraphStyle(self)->_textLists == UIF_EXTRA_NSParagraphStyle(other)->_textLists ||
             [UIF_EXTRA_NSParagraphStyle(self)->_textLists isEqual: UIF_EXTRA_NSParagraphStyle(other)->_textLists]));
}

// Equal styles hash equal: only the integer fields and counts that isEqual: compares (not the floats: 0.0 and -0.0
// are equal but hash apart).
- (NSUInteger) hash {
    NSUInteger hash = (NSUInteger) UIF_EXTRA_NSParagraphStyle(self)->_alignment;
    hash = hash * 31 + (NSUInteger) UIF_EXTRA_NSParagraphStyle(self)->_horizontalAlignment;
    hash = hash * 31 + (NSUInteger) UIF_EXTRA_NSParagraphStyle(self)->_writingDirection;
    hash = hash * 31 + (NSUInteger) UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode;
    hash = hash * 31 + (NSUInteger) UIF_EXTRA_NSParagraphStyle(self)->_headerLevel;
    hash = hash * 31 + [UIF_EXTRA_NSParagraphStyle(self)->_tabStops count];
    hash = hash * 31 + [UIF_EXTRA_NSParagraphStyle(self)->_textLists count];
    return hash;
}

- (NSString *) description {
    NSMutableString *tabsString = [NSMutableString stringWithString: @" (\n"];

    for (NSTextTab *tab in UIF_EXTRA_NSParagraphStyle(self)->_tabStops) {
        switch ([tab tabStopType]) {
        case NSLeftTabStopType:
            [tabsString
                    appendString: [NSString stringWithFormat: @"%fL",
                                                              [tab location]]];
            break;
        case NSRightTabStopType:
            [tabsString
                    appendString: [NSString stringWithFormat: @"%fR",
                                                              [tab location]]];
            break;
        case NSCenterTabStopType:
            [tabsString
                    appendString: [NSString stringWithFormat: @"%fC",
                                                              [tab location]]];
            break;
        case NSDecimalTabStopType:
            [tabsString
                    appendString: [NSString stringWithFormat: @"%fD",
                                                              [tab location]]];
            break;
        }
    }
    [tabsString appendString: @")"];

    return [NSString
            stringWithFormat:
                    @"Alignment %ld, LineSpacing %f, ParagraphSpacing %f, "
                    @"ParagraphSpacingBefore %f, HeadIndent %f, TailIndent %f, "
                    @"FirstLineHeadIndent %f, "
                    @"LineHeight %f/%f, LineHeightMultiple %f, LineBreakMode "
                    @"%lu, Tabs "
                    @"%@, "
                    @"DefaultTabInterval %f, Blocks %@, Lists %@, "
                    @"BaseWritingDirection "
                    @"%ld, "
                    @"HyphenationFactor %f, TighteningFactor %f, HeaderLevel "
                    @"%ld",
                    (long) UIF_EXTRA_NSParagraphStyle(self)->_alignment, UIF_EXTRA_NSParagraphStyle(self)->_lineSpacing, UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacing,
                    UIF_EXTRA_NSParagraphStyle(self)->_paragraphSpacingBefore, UIF_EXTRA_NSParagraphStyle(self)->_headIndent, UIF_EXTRA_NSParagraphStyle(self)->_tailIndent,
                    UIF_EXTRA_NSParagraphStyle(self)->_firstLineHeadIndent, UIF_EXTRA_NSParagraphStyle(self)->_minimumLineHeight,
                    UIF_EXTRA_NSParagraphStyle(self)->_maximumLineHeight, UIF_EXTRA_NSParagraphStyle(self)->_lineHeightMultiple, (unsigned long) UIF_EXTRA_NSParagraphStyle(self)->_lineBreakMode,
                    tabsString, UIF_EXTRA_NSParagraphStyle(self)->_defaultTabInterval, UIF_EXTRA_NSParagraphStyle(self)->_textBlocks, UIF_EXTRA_NSParagraphStyle(self)->_textLists,
                    (long) UIF_EXTRA_NSParagraphStyle(self)->_writingDirection, UIF_EXTRA_NSParagraphStyle(self)->_hyphenationFactor,
                    UIF_EXTRA_NSParagraphStyle(self)->_tighteningFactorForTruncation, (long) UIF_EXTRA_NSParagraphStyle(self)->_headerLevel];
}

@end
