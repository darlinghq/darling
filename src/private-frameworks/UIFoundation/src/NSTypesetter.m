#import "UIFoundation-ExtraIvars.h"
#import "NSTypesetter_concrete.h"
#import "NSLayoutManager-Private.h"
#import <AppKit/NSAttributedString.h>
#import <AppKit/NSParagraphStyle.h>
#import <Foundation/NSRaise.h>
#import <AppKit/NSTextAttachment.h>
#import <AppKit/NSTextStorage.h>
#import <AppKit/NSTextTab.h>
#import <AppKit/NSTypesetter.h>
#import <AppKit/NSATSTypesetter.h>
#import "NSTextAttachment-Private.h"

@class NSAttributedString;

@implementation NSTypesetter

+ allocWithZone: (NSZone *) zone {
    if (self == [NSTypesetter class])
        return NSAllocateObject([NSTypesetter_concrete class], 0, zone);

    return [super allocWithZone: zone];
}

+ (NSTypesetterBehavior) defaultTypesetterBehavior {
    return NSTypesetterBehavior_10_4;
}

+ (NSSize) printingAdjustmentInLayoutManager: (NSLayoutManager *) layoutManager
                forNominallySpacedGlyphRange: (NSRange) glyphRange
                                packedGlyphs:
                                        (const unsigned char *) packedGlyphs
                                       count: (NSUInteger) count
{
    return NSMakeSize(0, 0);
}

// The system typesetter is one NSATSTypesetter shared by every caller, whatever the receiving class and the requested
// behavior (NSATSTypesetter owns the instance and keeps no layout state in it).
+ sharedSystemTypesetterForBehavior: (NSTypesetterBehavior) behavior {
    return [NSATSTypesetter sharedSystemTypesetter];
}

+ sharedSystemTypesetter {
    return [self sharedSystemTypesetterForBehavior:
                         [self defaultTypesetterBehavior]];
}

- (instancetype) init {
    if ((self = [super init]) != nil)
        UIF_EXTRA_NSTypesetter(self)->_behavior = [[self class] defaultTypesetterBehavior];
    return self;
}

- (void) dealloc {
    [UIF_EXTRA_NSTypesetter(self)->_layoutManager release];
    UIF_EXTRA_NSTypesetter(self)->_textContainers = nil;
    [UIF_EXTRA_NSTypesetter(self)->_attributedString release];
    UIF_EXTRA_NSTypesetter(self)->_string = nil;
    UIF_EXTRA_FREE(NSTypesetter, self);
    [super dealloc];
}

- (NSTypesetterBehavior) typesetterBehavior {
    return UIF_EXTRA_NSTypesetter(self)->_behavior;
}

- (float) hyphenationFactor {
    return UIF_EXTRA_NSTypesetter(self)->_hyphenationFactor;
}

- (CGFloat) lineFragmentPadding {
    return UIF_EXTRA_NSTypesetter(self)->_lineFragmentPadding;
}

- (BOOL) usesFontLeading {
    return UIF_EXTRA_NSTypesetter(self)->_usesFontLeading;
}

- (BOOL) bidiProcessingEnabled {
    return UIF_EXTRA_NSTypesetter(self)->_bidiProcessingEnabled;
}

- (void) setTypesetterBehavior: (NSTypesetterBehavior) behavior {
    UIF_EXTRA_NSTypesetter(self)->_behavior = behavior;
}

- (void) setHyphenationFactor: (float) factor {
    UIF_EXTRA_NSTypesetter(self)->_hyphenationFactor = factor;
}

- (void) setLineFragmentPadding: (CGFloat) padding {
    UIF_EXTRA_NSTypesetter(self)->_lineFragmentPadding = padding;
}

- (void) setUsesFontLeading: (BOOL) flag {
    UIF_EXTRA_NSTypesetter(self)->_usesFontLeading = flag;
}

- (void) setBidiProcessingEnabled: (BOOL) flag {
    UIF_EXTRA_NSTypesetter(self)->_bidiProcessingEnabled = flag;
}

- (NSRange) characterRangeForGlyphRange: (NSRange) glyphRange
                       actualGlyphRange: (NSRange *) actualGlyphRange
{
    return [UIF_EXTRA_NSTypesetter(self)->_layoutManager characterRangeForGlyphRange: glyphRange
                                      actualGlyphRange: actualGlyphRange];
}

- (NSRange) glyphRangeForCharacterRange: (NSRange) characterRange
                   actualCharacterRange: (NSRange *) actualCharacterRange
{
    return [UIF_EXTRA_NSTypesetter(self)->_layoutManager glyphRangeForCharacterRange: characterRange
                                  actualCharacterRange: actualCharacterRange];
}

// Limitation: glyphs map 1:1 to characters here, which is right for simple
// scripts; combining characters, surrogate pairs and ligatures are not mapped
// through the font.
- (NSUInteger) getGlyphsInRange: (NSRange) glyphRange
                         glyphs: (NSGlyph *) glyphs
               characterIndexes: (NSUInteger *) characterIndexes
              glyphInscriptions: (NSGlyphInscription *) glyphInscriptions
                    elasticBits: (BOOL *) elasticBits
                     bidiLevels: (unsigned char *) bidiLevels
{
    if (characterIndexes) {
        for (NSUInteger i = 0; i < glyphRange.length; ++i) {
            characterIndexes[i] = glyphRange.location + i;
        }
    }
    if (glyphInscriptions) {
        for (NSUInteger i = 0; i < glyphRange.length; ++i) {
            glyphInscriptions[i] = 0;
        }
    }
    if (elasticBits) {
        for (NSUInteger i = 0; i < glyphRange.length; ++i) {
            elasticBits[i] = NO;
        }
    }
    if (bidiLevels) {
        for (NSUInteger i = 0; i < glyphRange.length; ++i) {
            bidiLevels[i] = 0;
        }
    }
    return glyphRange.length;
}

- (void) getLineFragmentRect: (NSRect *) fragmentRect
                       usedRect: (NSRect *) usedRect
                  remainingRect: (NSRect *) remainingRect
        forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                   proposedRect: (NSRect) proposedRect
                    lineSpacing: (CGFloat) lineSpacing
         paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
          paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    NSTypesetter_concrete *engine = [NSTypesetter_concrete _activeEngineForTypesetter: self];
    if (engine != nil) {
        [engine _computeLineFragmentRect: fragmentRect
                                usedRect: usedRect
                           remainingRect: remainingRect
                 forStartingGlyphAtIndex: startingGlyphIndex
                            proposedRect: proposedRect
                             lineSpacing: lineSpacing
                  paragraphSpacingBefore: paragraphSpacingBefore
                   paragraphSpacingAfter: paragraphSpacingAfter];
        return;
    }
    NSInvalidAbstractInvocation();
}

- (void) setLineFragmentRect: (NSRect) fragmentRect
               forGlyphRange: (NSRange) glyphRange
                    usedRect: (NSRect) usedRect
              baselineOffset: (CGFloat) baselineOffset
{
    [UIF_EXTRA_NSTypesetter(self)->_layoutManager setLineFragmentRect: fragmentRect
                          forGlyphRange: glyphRange
                               usedRect: usedRect];
}

- (void) substituteGlyphsInRange: (NSRange) glyphRange
                      withGlyphs: (NSGlyph *) glyphs
{
    // do nothing
}

- (void) insertGlyph: (NSGlyph) glyph
          atGlyphIndex: (NSUInteger) glyphIndex
        characterIndex: (NSUInteger) characterIndex
{
    [UIF_EXTRA_NSTypesetter(self)->_layoutManager insertGlyph: glyph
                   atGlyphIndex: glyphIndex
                 characterIndex: characterIndex];
}

- (void) deleteGlyphsInRange: (NSRange) glyphRange {
    [UIF_EXTRA_NSTypesetter(self)->_layoutManager deleteGlyphsInRange: glyphRange];
}

- (void) setNotShownAttribute: (BOOL) flag forGlyphRange: (NSRange) range {
    NSInteger i, max = NSMaxRange(range);

    for (i = range.location; i < max; i++)
        [UIF_EXTRA_NSTypesetter(self)->_layoutManager setNotShownAttribute: flag forGlyphAtIndex: i];
}

- (void) setDrawsOutsideLineFragment: (BOOL) flag
                       forGlyphRange: (NSRange) range
{
    int i, max = NSMaxRange(range);

    for (i = range.location; i < max; i++)
        [UIF_EXTRA_NSTypesetter(self)->_layoutManager setDrawsOutsideLineFragment: flag forGlyphAtIndex: i];
}

- (void) setLocation: (NSPoint) location
            withAdvancements: (const CGFloat *) nominalAdvancements
        forStartOfGlyphRange: (NSRange) glyphRange
{
    [UIF_EXTRA_NSTypesetter(self)->_layoutManager setLocation: location forStartOfGlyphRange: glyphRange];
}

- (void) setAttachmentSize: (NSSize) size forGlyphRange: (NSRange) glyphRange {
    [UIF_EXTRA_NSTypesetter(self)->_layoutManager setAttachmentSize: size forGlyphRange: glyphRange];
}

- (void) setBidiLevels: (const unsigned char *) bidiLevels
         forGlyphRange: (NSRange) glyphRange
{

    // do nothing
}

- (void) willSetLineFragmentRect: (NSRect *) fragmentRect
                   forGlyphRange: (NSRange) glyphRange
                        usedRect: (NSRect *) usedRect
                  baselineOffset: (CGFloat *) baselineOffset
{
    // do nothing
}

- (BOOL) shouldBreakLineByHyphenatingBeforeCharacterAtIndex:
        (NSUInteger) characterIndex
{
    NSInvalidAbstractInvocation();
    return NO;
}

- (BOOL) shouldBreakLineByWordBeforeCharacterAtIndex:
        (NSUInteger) characterIndex
{
    NSInvalidAbstractInvocation();
    return NO;
}

- (float) hyphenationFactorForGlyphAtIndex: (NSUInteger) glyphIndex {
    return 0.0;
}

- (UTF32Char) hyphenCharacterForGlyphAtIndex: (NSUInteger) glyphIndex {
    return '-';
}

- (NSRect) boundingBoxForControlGlyphAtIndex: (NSUInteger) glyphIndex
                            forTextContainer: (NSTextContainer *) textContainer
                        proposedLineFragment: (NSRect) proposedRect
                               glyphPosition: (NSPoint) glyphPosition
                              characterIndex: (NSUInteger) characterIndex
{
    NSInvalidAbstractInvocation();
    return NSMakeRect(0, 0, 0, 0);
}

- (NSAttributedString *) attributedString {
    return UIF_EXTRA_NSTypesetter(self)->_attributedString;
}

- (NSDictionary *) attributesForExtraLineFragment {
    NSInvalidAbstractInvocation();
    return nil;
}

- (NSLayoutManager *) layoutManager {
    return UIF_EXTRA_NSTypesetter(self)->_layoutManager;
}

- (NSArray *) textContainers {
    return UIF_EXTRA_NSTypesetter(self)->_textContainers;
}

- (NSTextContainer *) currentTextContainer {
    return UIF_EXTRA_NSTypesetter(self)->_currentTextContainer;
}

- (NSParagraphStyle *) currentParagraphStyle {
    return UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle;
}

- (NSRange) paragraphCharacterRange {
    NSRange glyphRange = [self paragraphGlyphRange];
    if (UIF_EXTRA_NSTypesetter(self)->_layoutManager == nil)
        return glyphRange;
    return [self characterRangeForGlyphRange: glyphRange actualGlyphRange: NULL];
}

- (NSRange) paragraphGlyphRange {
    NSTypesetter_concrete *engine = [NSTypesetter_concrete _activeEngineForTypesetter: self];
    if (engine != nil)
        return [engine _activeParagraphGlyphRange];
    return NSMakeRange(0, 0);
}

- (NSRange) paragraphSeparatorCharacterRange {
    NSRange glyphRange = [self paragraphSeparatorGlyphRange];
    if (UIF_EXTRA_NSTypesetter(self)->_layoutManager == nil)
        return glyphRange;
    return [self characterRangeForGlyphRange: glyphRange actualGlyphRange: NULL];
}

- (NSRange) paragraphSeparatorGlyphRange {
    NSTypesetter_concrete *engine = [NSTypesetter_concrete _activeEngineForTypesetter: self];
    if (engine != nil)
        return [engine _activeParagraphSeparatorGlyphRange];
    return NSMakeRange(0, 0);
}

- (NSTypesetterControlCharacterAction) actionForControlCharacterAtIndex:
        (NSUInteger) characterIndex
{
    NSString *string = [UIF_EXTRA_NSTypesetter(self)->_attributedString string];
    unichar c = [string characterAtIndex: characterIndex];
    // A carriage return and line feed end one paragraph between them, at the line feed.
    if (c == 0x0d && characterIndex + 1 < [string length] && [string characterAtIndex: characterIndex + 1] == 0x0a)
        return NSTypesetterZeroAdvancementAction;
    // These end a line but not its paragraph, as observed on macOS 26 (black-box).
    // Test: tests/src/uifoundation_paragraph_indents.m
    if (c == 0x000B || c == 0x0085 || c == 0x2028)
        return NSTypesetterLineBreakAction;
    if ([[NSCharacterSet newlineCharacterSet] characterIsMember: c]) {
        return NSTypesetterParagraphBreakAction;
    }
    switch (c) {
    case '\n':
        return NSTypesetterParagraphBreakAction;

    case '\t':
        return NSTypesetterHorizontalTabAction;

    // Default-ignorable and bidirectional control characters take no room.
    // Test: tests/coretext-default-ignorables.m in darling-cocotron.
    case 0x00AD:
    case 0x034F:
    case 0x061C:
    case 0x115F:
    case 0x1160:
    case 0x17B4:
    case 0x17B5:
    case 0x200B ... 0x200F:
    case 0x202A ... 0x202E:
    case 0x2060 ... 0x206F:
    case 0x3164:
    case 0xFE00 ... 0xFE0F:
    case 0xFEFF:
    case 0xFFA0:
    case 0xFFF0 ... 0xFFFB:
        return NSTypesetterZeroAdvancementAction;

    default:
        return NSTypesetterWhitespaceAction;
    }
}

- (NSFont *) substituteFontForFont: (NSFont *) font {
    return [UIF_EXTRA_NSTypesetter(self)->_layoutManager substituteFontForFont: font] ?: font;
}

- (void) setAttributedString: (NSAttributedString *) text {
    text = [text retain];
    [UIF_EXTRA_NSTypesetter(self)->_attributedString release];
    UIF_EXTRA_NSTypesetter(self)->_attributedString = text;
    UIF_EXTRA_NSTypesetter(self)->_string = [UIF_EXTRA_NSTypesetter(self)->_attributedString string];
}

- (void) setHardInvalidation: (BOOL) invalidate
               forGlyphRange: (NSRange) glyphRange
{
    NSInvalidAbstractInvocation();
}

- (void) setParagraphGlyphRange: (NSRange) glyphRange
            separatorGlyphRange: (NSRange) separatorGlyphRange
{
    NSInvalidAbstractInvocation();
}

- (void) beginLineWithGlyphAtIndex: (NSUInteger) glyphIndex {
    NSInvalidAbstractInvocation();
}

- (void) endLineWithGlyphRange: (NSRange) glyphRange {
    NSInvalidAbstractInvocation();
}

- (void) beginParagraph {
    NSInvalidAbstractInvocation();
}

- (void) endParagraph {
    NSInvalidAbstractInvocation();
}

// As observed on macOS 26 (black-box), a superscript level raises by two fifths of the height of a line of the font, rounded up
// after the levels are counted, on top of the baseline offset.
- (CGFloat) _raiseForAttributes: (NSDictionary *) attributes inLayoutManager: (NSLayoutManager *) layoutManager {
    CGFloat raise = [[attributes objectForKey: NSBaselineOffsetAttributeName] doubleValue];
    int level = [[attributes objectForKey: NSSuperscriptAttributeName] intValue];
    if (level != 0) {
        NSFont *font = [self substituteFontForFont: NSFontAttributeInDictionary(attributes)];
        raise += ceil(level * ceilf([layoutManager _lineHeightForFont: font]) * 2 / 5);
    }
    return raise;
}

- (CGFloat) baselineOffsetInLayoutManager: (NSLayoutManager *) layoutManager
                               glyphIndex: (NSUInteger) glyphIndex
{
    // The glyph's location is its own bottom, which a baseline offset or the bounds of an attachment raise.
    NSUInteger index = [layoutManager characterIndexForGlyphAtIndex: glyphIndex];
    NSTextStorage *text = [layoutManager textStorage];
    NSDictionary *attributes = [text attributesAtIndex: index effectiveRange: NULL];
    CGFloat raise = [self _raiseForAttributes: attributes inLayoutManager: layoutManager];
    NSTextAttachment *attachment = [attributes objectForKey: NSAttachmentAttributeName];
    if (attachment != nil && [[text string] characterAtIndex: index] == NSAttachmentCharacter) {
        id<NSTextAttachmentCell> cell = [attachment attachmentCell];
        CGRect bounds;
        if (!NSTextAttachmentLayoutBounds(attachment, cell, attributes, index, &bounds))
            bounds.origin = NSPointToCGPoint([cell cellBaselineOffset]);
        raise += bounds.origin.y;
    }
    NSRect line = [layoutManager lineFragmentRectForGlyphAtIndex: glyphIndex effectiveRange: NULL];
    return NSHeight(line) - [layoutManager locationForGlyphAtIndex: glyphIndex].y - raise;
}

- (NSTextTab *) textTabForGlyphLocation: (CGFloat) location
                       writingDirection: (NSWritingDirection) direction
                            maxLocation: (CGFloat) maxLocation
{
    NSArray *stops = [UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle tabStops];
    NSInteger i, count = [stops count];

    for (i = 0; i < count; i++) {
        NSTextTab *tab = [stops objectAtIndex: i];
        CGFloat check = [tab location];

        if (check > maxLocation)
            break;

        if (check > location)
            return tab;
    }

    return nil;
}

- (void) getLineFragmentRect: (NSRect *) fragmentRect
                               usedRect: (NSRect *) usedRect
        forParagraphSeparatorGlyphRange: (NSRange) glyphRange
                       atProposedOrigin: (NSPoint) proposedOrigin
{
    NSInvalidAbstractInvocation();
}

static NSParagraphStyle *paragraphStyleAtGlyphIndex(NSTypesetter *self, NSUInteger glyphIndex) {
    NSAttributedString *attributed = UIF_EXTRA_NSTypesetter(self)->_attributedString;
    NSUInteger length = [attributed length];
    if (length == 0)
        return [NSParagraphStyle defaultParagraphStyle];
    NSUInteger charIndex = glyphIndex < length ? glyphIndex : length - 1;
    NSParagraphStyle *style = [attributed attribute: NSParagraphStyleAttributeName
                                              atIndex: charIndex
                                       effectiveRange: NULL];
    return style != nil ? style : [NSParagraphStyle defaultParagraphStyle];
}

- (NSParagraphStyle *) _paragraphStyleAfterGlyphIndex: (NSUInteger) glyphIndex {
    return paragraphStyleAtGlyphIndex(self, glyphIndex);
}

- (NSParagraphStyle *) _paragraphStyleBeforeGlyphIndex: (NSUInteger) glyphIndex {
    return paragraphStyleAtGlyphIndex(self, glyphIndex);
}

- (CGFloat) lineSpacingAfterGlyphAtIndex: (NSUInteger) glyphIndex
            withProposedLineFragmentRect: (NSRect) rect
{
    return [[self _paragraphStyleAfterGlyphIndex: glyphIndex] lineSpacing];
}

- (CGFloat) paragraphSpacingAfterGlyphAtIndex: (NSUInteger) glyphIndex
                 withProposedLineFragmentRect: (NSRect) rect
{
    return [[self _paragraphStyleAfterGlyphIndex: glyphIndex] paragraphSpacing];
}

- (CGFloat) paragraphSpacingBeforeGlyphAtIndex: (NSUInteger) glyphIndex
                  withProposedLineFragmentRect: (NSRect) rect
{
    if (glyphIndex == 0)
        return 0.0;
    return [[self _paragraphStyleBeforeGlyphIndex: glyphIndex]
            paragraphSpacingBefore];
}

- (NSUInteger) layoutParagraphAtPoint: (NSPoint *) point {
    [self beginParagraph];

    NSInvalidAbstractInvocation();

    [self endParagraph];
    return 0;
}

- (NSRange) layoutCharactersInRange: (NSRange) range
                    forLayoutManager: (NSLayoutManager *) layoutManager
        maximumNumberOfLineFragments: (NSUInteger) maximumNumberOfLineFragments
{
    NSUInteger length = [[layoutManager textStorage] length];
    if (range.location > length || range.length > length - range.location)
        [NSException raise: NSInvalidArgumentException format: @"character range %@ is outside the text storage",
                     NSStringFromRange(range)];
    if (range.length == 0)
        return range;

    return [layoutManager _layoutCharactersInRange: range usingTypesetter: self
                       maximumNumberOfLineFragments: maximumNumberOfLineFragments];
}

- (void) layoutGlyphsInLayoutManager: (NSLayoutManager *) layoutManager
                startingAtGlyphIndex: (NSUInteger) startGlyphIndex
            maxNumberOfLineFragments: (NSUInteger) maxNumLines
                      nextGlyphIndex: (NSUInteger *) nextGlyph
{
    [self _layoutGlyphsInLayoutManager: layoutManager
                  startingAtGlyphIndex: startGlyphIndex
                endingBeforeGlyphIndex: NSNotFound
              maxNumberOfLineFragments: maxNumLines
                        nextGlyphIndex: nextGlyph];
}

- (void) _layoutGlyphsInLayoutManager: (NSLayoutManager *) layoutManager
                 startingAtGlyphIndex: (NSUInteger) startGlyphIndex
               endingBeforeGlyphIndex: (NSUInteger) endGlyphIndex
             maxNumberOfLineFragments: (NSUInteger) maxNumLines
                       nextGlyphIndex: (NSUInteger *) nextGlyph
{
    NSTypesetter_concrete *typesetter = [[NSTypesetter_concrete alloc] init];
    @try {
        [typesetter _layoutGlyphsInLayoutManager: layoutManager
                            startingAtGlyphIndex: startGlyphIndex
                          endingBeforeGlyphIndex: endGlyphIndex
                        maxNumberOfLineFragments: maxNumLines
                                  nextGlyphIndex: nextGlyph
                                   forTypesetter: self];
    } @finally {
        [typesetter release];
    }
}

- (void) _movePerGlyphDataFromIndex: (NSUInteger) glyphIndex by: (NSInteger) delta {
}

#pragma mark NSGlyphStorage Protocol
- (NSUInteger) layoutOptions {
    return 0;
}

- (void) insertGlyphs: (const NSGlyph *) glyphs
                         length: (NSUInteger) length
        forStartingGlyphAtIndex: (NSUInteger) glyphIndex
                 characterIndex: (NSUInteger) characterIndex
{
    NSInvalidAbstractInvocation();
}

- (void) setIntAttribute: (NSInteger) intAttribute
                   value: (NSInteger) value
         forGlyphAtIndex: (NSUInteger) glyphIndex;
{
    NSInvalidAbstractInvocation();
}
@end
