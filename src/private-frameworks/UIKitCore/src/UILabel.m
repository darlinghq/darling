/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
#import "UIKitLayoutPrivate.h"
#import "UIKitPrivate.h"
#import <CoreText/CoreText.h>
#import "UIKitNibCoding.h"

/* AppKit's UIFont wraps an NSFont. */
@interface UIFont (UILabelWrappedFont)
- (id)_wrappedFont;
@end

@interface NSObject (UILabelSystemFont)
/* Of the string drawing UILabel shares with AppKit; 0 for a font that is not the system font. */
- (CGFloat)_systemStringLineHeight;
@end

/* UILabel lays out and draws through CoreText (the layer UIKit's text sits
 * on): one framesetter over the label's text and attributes. */
/* The size of a text, and what it was measured with.  A layout pass asks for the same few sizes of a label again and again. */
@interface _UILabelMeasurement : NSObject {
@public
	NSAttributedString *string;
	CGSize available, size;
	CGFloat lineHeight;
	NSInteger lines;
}
@end

@implementation _UILabelMeasurement
@end

@implementation UILabel {
	NSString *_text;
	UIFont *_font;
	UIColor *_textColor;
	UIColor *_highlightedTextColor;
	NSTextAlignment _textAlignment;
	NSLineBreakMode _lineBreakMode;
	NSInteger _numberOfLines;
	BOOL _disabled;
	BOOL _highlighted;
	CGFloat _preferredMaxLayoutWidth;
	/* The width the layout engine found for the label; a wrapping label
	 * without a preferred width is as high as its text is at this width. */
	NSMutableArray<_UILabelMeasurement *> *_measurements;    /* the latest first */
	CGFloat _layoutWidth;
	/* Set while the text has its own attributes; its string is _text. */
	NSAttributedString *_attributedText;
	UIColor *_shadowColor;
	CGSize _shadowOffset;
	BOOL _adjustsFontSizeToFitWidth;
	CGFloat _minimumScaleFactor;
	UIBaselineAdjustment _baselineAdjustment;
}

/* How far below the baseline the font's descenders are drawn. */
static CGFloat descenderDepth(id font)
{
	UniChar character = 'p';
	CGGlyph glyph = 0;
	if (!CTFontGetGlyphsForCharacters((CTFontRef)font, &character, &glyph, 1))
		return 0;
	CGPathRef path = CTFontCreatePathForGlyph((CTFontRef)font, glyph, NULL);
	if (path == NULL)
		return 0;
	CGFloat depth = -CGRectGetMinY(CGPathGetPathBoundingBox(path));
	CGPathRelease(path);
	return depth;
}

static UIFont *defaultFont(void)
{
	return [UIFont systemFontOfSize:[UIFont labelFontSize]];
}

- (void)_labelInit
{
	_numberOfLines = 1;
	_shadowOffset = CGSizeMake(0, -1);
	_textAlignment = NSTextAlignmentNatural;
	_lineBreakMode = NSLineBreakByTruncatingTail;
	[self setUserInteractionEnabled:NO];
	[self setOpaque:NO];
	[self setContentMode:UIViewContentModeRedraw];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _labelInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _labelInit];
	if (self != nil)
		UINibDecodeLabel(self, coder);
	return self;
}

- (void)_textChanged
{
	[self setNeedsDisplay];
	[self invalidateIntrinsicContentSize];
}

- (NSString *)text { return _text; }
/* Setting what a label already has leaves it alone. Code that configures its
 * views from layoutSubviews would otherwise never come to rest, as redrawing
 * and a new intrinsic size call for another layout pass. */
- (void)setText:(NSString *)text
{
	if (_attributedText == nil && (text == _text || [_text isEqualToString:text]))
		return;
	_text = [text copy];
	_attributedText = nil;
	[self _textChanged];
}
- (NSAttributedString *)attributedText
{
	if (_attributedText != nil)
		return _attributedText;
	if (_text == nil)
		return nil;
	NSMutableParagraphStyle *paragraph = [NSMutableParagraphStyle new];
	paragraph.alignment = _textAlignment;
	paragraph.lineBreakMode = _lineBreakMode;
	return [[NSAttributedString alloc] initWithString:_text
	                                       attributes:@{ NSFontAttributeName : [self font],
	                                                     NSForegroundColorAttributeName : [self textColor],
	                                                     NSParagraphStyleAttributeName : paragraph }];
}
- (void)setAttributedText:(NSAttributedString *)text
{
	if (text == _attributedText ? text != nil || _text == nil : [_attributedText isEqualToAttributedString:text])
		return;
	_attributedText = [text copy];
	_text = [[text string] copy];
	[self _takeStyleOfText];
	[self _textChanged];
}
/* The style properties follow the attributes the text has at its start; those
 * it does not have there leave them alone. */
- (void)_takeStyleOfText
{
	if ([_attributedText length] == 0)
		return;
	NSDictionary *attributes = [_attributedText attributesAtIndex:0 effectiveRange:NULL];
	UIFont *font = attributes[NSFontAttributeName];
	if (font != nil)
		_font = font;
	UIColor *color = attributes[NSForegroundColorAttributeName];
	if (color != nil)
		_textColor = color;
	NSParagraphStyle *paragraph = attributes[NSParagraphStyleAttributeName];
	if (paragraph != nil) {
		_textAlignment = paragraph.alignment;
		_lineBreakMode = paragraph.lineBreakMode;
	}
	NSShadow *shadow = attributes[NSShadowAttributeName];
	if (shadow != nil) {
		_shadowColor = shadow.shadowColor;
		_shadowOffset = shadow.shadowOffset;
	}
}
/* Setting the alignment or line break mode applies it to an attributed text's
 * paragraph styles too. */
- (void)_changeParagraphStyles:(void (^)(NSMutableParagraphStyle *paragraph))change
{
	if ([_attributedText length] == 0)
		return;
	NSMutableAttributedString *text = [_attributedText mutableCopy];
	[_attributedText enumerateAttribute:NSParagraphStyleAttributeName inRange:NSMakeRange(0, [text length]) options:0
	                         usingBlock:^(NSParagraphStyle *old, NSRange range, BOOL *stop) {
		NSMutableParagraphStyle *paragraph = old != nil ? [old mutableCopy] : [NSMutableParagraphStyle new];
		if (old == nil) {
			paragraph.alignment = self->_textAlignment;
			paragraph.lineBreakMode = self->_lineBreakMode;
		}
		change(paragraph);
		[text addAttribute:NSParagraphStyleAttributeName value:paragraph range:range];
	}];
	_attributedText = [text copy];
}
/* Setting the font or colour of a label with an attributed text applies it to
 * the whole string. */
- (void)_setAttribute:(NSAttributedStringKey)name value:(id)value
{
	if (_attributedText == nil)
		return;
	NSMutableAttributedString *text = [_attributedText mutableCopy];
	NSRange all = NSMakeRange(0, [text length]);
	if (value != nil)
		[text addAttribute:name value:value range:all];
	else
		[text removeAttribute:name range:all];
	_attributedText = [text copy];
}
- (UIColor *)shadowColor { return _shadowColor; }
- (void)setShadowColor:(UIColor *)color { _shadowColor = color; [self setNeedsDisplay]; }
- (CGSize)shadowOffset { return _shadowOffset; }
- (void)setShadowOffset:(CGSize)offset { _shadowOffset = offset; [self setNeedsDisplay]; }
- (BOOL)adjustsFontSizeToFitWidth { return _adjustsFontSizeToFitWidth; }
- (void)setAdjustsFontSizeToFitWidth:(BOOL)adjusts { _adjustsFontSizeToFitWidth = adjusts; [self setNeedsDisplay]; }
- (CGFloat)minimumScaleFactor { return _minimumScaleFactor; }
- (void)setMinimumScaleFactor:(CGFloat)factor { _minimumScaleFactor = factor; [self setNeedsDisplay]; }
- (UIBaselineAdjustment)baselineAdjustment { return _baselineAdjustment; }
- (void)setBaselineAdjustment:(UIBaselineAdjustment)adjustment { _baselineAdjustment = adjustment; [self setNeedsDisplay]; }
- (UIFont *)font { return _font ?: defaultFont(); }
- (void)setFont:(UIFont *)font
{
	if (_attributedText == nil && (font == [self font] || [[self font] isEqual:font]))
		return;
	_font = font;
	[self _setAttribute:NSFontAttributeName value:[self font]];
	[self _textChanged];
}
- (UIColor *)textColor { return _textColor ?: [UIColor blackColor]; }
- (void)setTextColor:(UIColor *)color
{
	if (_attributedText == nil && (color == [self textColor] || [[self textColor] isEqual:color]))
		return;
	_textColor = color;
	[self _setAttribute:NSForegroundColorAttributeName value:[self textColor]];
	[self setNeedsDisplay];
}
- (UIColor *)highlightedTextColor { return _highlightedTextColor; }
- (void)setHighlightedTextColor:(UIColor *)color { _highlightedTextColor = color; [self setNeedsDisplay]; }
- (NSTextAlignment)textAlignment { return _textAlignment; }
- (void)setTextAlignment:(NSTextAlignment)alignment 
{
	_textAlignment = alignment;
	[self _changeParagraphStyles:^(NSMutableParagraphStyle *paragraph) { paragraph.alignment = alignment; }];
	[self setNeedsDisplay];
}
- (NSLineBreakMode)lineBreakMode { return _lineBreakMode; }
- (void)setLineBreakMode:(NSLineBreakMode)mode
{
	if (mode == _lineBreakMode)
		return;
	_lineBreakMode = mode;
	[self _changeParagraphStyles:^(NSMutableParagraphStyle *paragraph) { paragraph.lineBreakMode = mode; }];
	[self _textChanged];
}
- (NSInteger)numberOfLines { return _numberOfLines; }
- (void)setNumberOfLines:(NSInteger)lines
{
	if (lines == _numberOfLines)
		return;
	_numberOfLines = lines;
	[self _textChanged];
}
- (BOOL)isEnabled { return !_disabled; }
- (void)setEnabled:(BOOL)enabled { _disabled = !enabled; [self setNeedsDisplay]; }
- (BOOL)isHighlighted { return _highlighted; }
- (void)setHighlighted:(BOOL)highlighted { _highlighted = highlighted; [self setNeedsDisplay]; }
- (CGFloat)preferredMaxLayoutWidth { return _preferredMaxLayoutWidth; }
- (void)setPreferredMaxLayoutWidth:(CGFloat)width { _preferredMaxLayoutWidth = width; [self invalidateIntrinsicContentSize]; }

static CTTextAlignment coreTextAlignment(NSTextAlignment alignment)
{
	switch (alignment) {
	case NSTextAlignmentLeft: return kCTTextAlignmentLeft;
	case NSTextAlignmentRight: return kCTTextAlignmentRight;
	case NSTextAlignmentCenter: return kCTTextAlignmentCenter;
	case NSTextAlignmentJustified: return kCTTextAlignmentJustified;
	default: return kCTTextAlignmentNatural;
	}
}

- (UIColor *)_drawingColor
{
	if (_highlighted && _highlightedTextColor != nil)
		return _highlightedTextColor;
	UIColor *color = [self textColor];
	return _disabled ? [color colorWithAlphaComponent:0.5] : color;
}

static void setFontAttribute(NSMutableAttributedString *string, UIFont *font, CGFloat scale, NSRange range)
{
	CTFontRef ctFont = CTFontCreateWithName((__bridge CFStringRef)[font fontName], [font pointSize] * scale, NULL);
	if (ctFont == NULL)
		return;
	[string addAttribute:(__bridge NSString *)kCTFontAttributeName value:(__bridge id)ctFont range:range];
	CFRelease(ctFont);
}

/* The label's text as CoreText draws it: every run has a CoreText font and
 * colour.  scale shrinks the fonts; color, when given, replaces every colour
 * (the shadow pass).  The clipping and truncating modes break lines between
 * words; they show in the last line only, see -_createLastLine:... */
- (NSAttributedString *)_drawnStringWithScale:(CGFloat)scale color:(UIColor *)color
{
	if ([_text length] == 0)
		return nil;
	CTTextAlignment alignment = coreTextAlignment(_textAlignment);
	CTLineBreakMode breakMode = _lineBreakMode == NSLineBreakByCharWrapping ? kCTLineBreakByCharWrapping
	                                                                        : kCTLineBreakByWordWrapping;
	CTParagraphStyleSetting settings[] = {
		{ kCTParagraphStyleSpecifierAlignment, sizeof(alignment), &alignment },
		{ kCTParagraphStyleSpecifierLineBreakMode, sizeof(breakMode), &breakMode },
	};
	CTParagraphStyleRef paragraph = CTParagraphStyleCreate(settings, 2);
	NSMutableAttributedString *string = [[NSMutableAttributedString alloc] initWithString:_text];
	NSRange all = NSMakeRange(0, [string length]);
	UIColor *base = color ?: [self _drawingColor];
	BOOL override = color != nil || _highlighted || _disabled;
	setFontAttribute(string, [self font], scale, all);
	[string addAttribute:(__bridge NSString *)kCTForegroundColorAttributeName value:(__bridge id)[base CGColor] range:all];
	[_attributedText enumerateAttributesInRange:all
	                                    options:0
	                                 usingBlock:^(NSDictionary *attributes, NSRange range, BOOL *stop) {
		UIFont *font = attributes[NSFontAttributeName];
		if (font != nil)
			setFontAttribute(string, font, scale, range);
		UIColor *foreground = attributes[NSForegroundColorAttributeName];
		if (foreground != nil && !override)
			[string addAttribute:(__bridge NSString *)kCTForegroundColorAttributeName
			               value:(__bridge id)[foreground CGColor] range:range];
		for (NSString *name in @[ NSUnderlineStyleAttributeName, NSKernAttributeName ])
			if (attributes[name] != nil)
				[string addAttribute:name value:attributes[name] range:range];
	}];
	if (paragraph != NULL)
		[string addAttribute:(__bridge NSString *)kCTParagraphStyleAttributeName value:(__bridge id)paragraph range:all];
	if (paragraph != NULL)
		CFRelease(paragraph);
	return string;
}

- (CTFramesetterRef)_createFramesetterWithScale:(CGFloat)scale color:(UIColor *)color
{
	NSAttributedString *string = [self _drawnStringWithScale:scale color:color];
	return string != nil ? CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)string) : NULL;
}

/* The last line shown when the text goes on after it, or NULL when that line
 * is drawn as it was broken.  One that is clipped runs on to the end of its
 * paragraph.  A truncated one is as much of the rest of its paragraph as fits
 * with an ellipsis, and without the blanks before one at the end; a paragraph
 * that fits gets an ellipsis at its end when others follow.
 * QUIRK: a label of one line that breaks between words is clipped instead.
 * Black-box observation of a Mac Catalyst program on macOS 26.7.3 (tier 2).
 * Test: tests/src/uikit_label_truncation.m */
- (CTLineRef)_createLastLineAt:(CFRange)broken ofString:(NSAttributedString *)string width:(CGFloat)width
{
	NSString *characters = [string string];
	NSUInteger start = broken.location, length = [characters length], end = 0, contents = 0;
	if (start + broken.length >= length || _lineBreakMode == NSLineBreakByCharWrapping
	    || (_lineBreakMode == NSLineBreakByWordWrapping && _numberOfLines != 1))
		return NULL;
	[characters getParagraphStart:NULL end:&end contentsEnd:&contents forRange:NSMakeRange(start, 0)];
	if (contents <= start)
		return NULL;
	NSAttributedString *rest = [string attributedSubstringFromRange:NSMakeRange(start, contents - start)];
	CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)rest);
	if (line == NULL || _lineBreakMode == NSLineBreakByWordWrapping || _lineBreakMode == NSLineBreakByClipping)
		return line;
	BOOL tail = _lineBreakMode == NSLineBreakByTruncatingTail;
	double natural = CTLineGetTypographicBounds(line, NULL, NULL, NULL) - CTLineGetTrailingWhitespaceWidth(line);
	if (natural <= width && !(tail && end < length))
		return line;
	NSUInteger styled = tail ? MIN(MAX(broken.length, 1), (CFIndex)[rest length]) - 1 : 0;
	NSAttributedString *ellipsis = [[NSAttributedString alloc] initWithString:@"\u2026"
	                                                               attributes:[rest attributesAtIndex:styled effectiveRange:NULL]];
	CTLineRef token = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)ellipsis);
	CTLineRef result = NULL;
	if (!tail) {
		CTLineTruncationType type = _lineBreakMode == NSLineBreakByTruncatingHead ? kCTLineTruncationStart : kCTLineTruncationMiddle;
		result = CTLineCreateTruncatedLine(line, width, type, token);
	} else if (token != NULL) {
		double room = width - CTLineGetTypographicBounds(token, NULL, NULL, NULL);
		CTTypesetterRef typesetter = CTTypesetterCreateWithAttributedString((__bridge CFAttributedStringRef)rest);
		NSUInteger kept = natural <= room ? [rest length] : 0;
		if (kept == 0 && room > 0 && typesetter != NULL)
			kept = MIN((NSUInteger)CTTypesetterSuggestClusterBreak(typesetter, 0, room), [rest length]);
		if (typesetter != NULL)
			CFRelease(typesetter);
		NSCharacterSet *blanks = [NSCharacterSet whitespaceCharacterSet];
		while (kept > 0 && [blanks characterIsMember:[[rest string] characterAtIndex:kept - 1]])
			kept--;
		NSMutableAttributedString *shown = [[rest attributedSubstringFromRange:NSMakeRange(0, kept)] mutableCopy];
		[shown appendAttributedString:ellipsis];
		result = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)shown);
	}
	if (token != NULL)
		CFRelease(token);
	if (result == NULL)
		return line;
	CFRelease(line);
	return result;
}

/* The text to draw through TextKit, or nil. CoreText draws no attachments, so a
 * string with any is measured and drawn by the string drawing of UIFoundation. */
- (NSAttributedString *)_attachmentString
{
	__block BOOL attachments = NO;
	[_attributedText enumerateAttribute:NSAttachmentAttributeName inRange:NSMakeRange(0, [_attributedText length]) options:0
	                         usingBlock:^(id value, NSRange range, BOOL *stop) {
		if (value != nil)
			attachments = *stop = YES;
	}];
	if (!attachments)
		return nil;
	NSMutableAttributedString *string = [_attributedText mutableCopy];
	NSMutableParagraphStyle *paragraph = [NSMutableParagraphStyle new];
	paragraph.alignment = _textAlignment;
	paragraph.lineBreakMode = _numberOfLines == 1 ? _lineBreakMode : NSLineBreakByWordWrapping;
	NSDictionary *defaults = @{ NSFontAttributeName: [self font], NSForegroundColorAttributeName: [self _drawingColor],
	                            NSParagraphStyleAttributeName: paragraph };
	[_attributedText enumerateAttributesInRange:NSMakeRange(0, [string length]) options:0
	                                 usingBlock:^(NSDictionary *attributes, NSRange range, BOOL *stop) {
		for (NSString *name in defaults)
			if (attributes[name] == nil)
				[string addAttribute:name value:defaults[name] range:range];
	}];
	return string;
}

/* The width of the widest line of a frame. QUIRK: a label is as wide as its text with the blanks at the end of a line,
 * which CTFramesetterSuggestFrameSizeWithConstraints() leaves out.
 * Black-box observation of a Mac Catalyst program on macOS 27.3 (tier 2). Test: tests/src/uikit_label_size_to_fit.m */
static CGFloat widestLine(CTFrameRef frame)
{
	CFArrayRef lines = CTFrameGetLines(frame);
	CGFloat widest = 0;
	for (CFIndex i = 0; i < CFArrayGetCount(lines); i++)
		widest = MAX(widest, CTLineGetTypographicBounds((CTLineRef)CFArrayGetValueAtIndex(lines, i), NULL, NULL, NULL));
	return widest;
}

/* The font scale that makes a single line fit width, no smaller than
 * minimumScaleFactor; 1 when the label does not shrink its text.
 * QUIRK: a minimumScaleFactor of 0 (the default) sets no lower limit, although
 * the documentation says the current font size is then the smallest.
 * Black-box observation of a Mac Catalyst program on macOS 26.7.3: a 40
 * character 20 pt label 100 points wide draws shrunk to fit with factor 0.
 * Test: tests/src/uikit_label_text.m. */
- (CGFloat)_scaleForWidth:(CGFloat)width
{
	if (!_adjustsFontSizeToFitWidth || _numberOfLines != 1 || width <= 0)
		return 1;
	CTFramesetterRef framesetter = [self _createFramesetterWithScale:1 color:nil];
	if (framesetter == NULL)
		return 1;
	CGPathRef path = CGPathCreateWithRect(CGRectMake(0, 0, CGFLOAT_MAX, 100000), NULL);
	CTFrameRef frame = CTFramesetterCreateFrame(framesetter, CFRangeMake(0, 0), path, NULL);
	CGPathRelease(path);
	CFRelease(framesetter);
	if (frame == NULL)
		return 1;
	CGFloat needed = widestLine(frame);
	CFRelease(frame);
	return needed <= width ? 1 : MAX(width / ceil(needed), MAX(MIN(_minimumScaleFactor, 1), 0));
}

/* The fonts of a range of the label's text. */
- (void)_enumerateFontsInRange:(NSRange)range usingBlock:(void (^)(UIFont *font))block
{
	if (_attributedText == nil) {
		block([self font]);
		return;
	}
	[_attributedText enumerateAttribute:NSFontAttributeName inRange:range options:0
	                         usingBlock:^(id font, NSRange run, BOOL *stop) {
		block(font ?: [self font]);
	}];
}

/* The height a line has: that of the string drawing for a line in the system
 * font, which is not always the sum of what CoreText reports for it (14 points
 * against 13 at 11 points).  0 when the line has no system font. */
- (CGFloat)_systemHeightOfLine:(CTLineRef)line scale:(CGFloat)scale
{
	CFRange range = CTLineGetStringRange(line);
	__block CGFloat system = 0;
	__block BOOL others = NO;
	[self _enumerateFontsInRange:NSMakeRange(range.location, range.length) usingBlock:^(UIFont *font) {
		CGFloat height = [[(scale == 1 ? font : [font fontWithSize:[font pointSize] * scale]) _wrappedFont] _systemStringLineHeight];
		if (height > 0)
			system = MAX(system, height);
		else
			others = YES;
	}];
	if (system > 0 && others) {
		CGFloat ascent, descent, leading;
		CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
		system = MAX(system, ascent + descent + leading);
	}
	return system;
}

/* The height of the first lines (all of them for 0) when any is in the system
 * font, else a negative number: CoreText's own measure then stands. widest gets
 * the width of the widest of all lines. */
- (CGFloat)_systemTextHeight:(CTFramesetterRef)framesetter width:(CGFloat)width scale:(CGFloat)scale
                       lines:(NSInteger)maximum available:(CGFloat)available widest:(CGFloat *)widest
{
	CGPathRef path = CGPathCreateWithRect(CGRectMake(0, 0, width, 100000), NULL);
	CTFrameRef frame = CTFramesetterCreateFrame(framesetter, CFRangeMake(0, 0), path, NULL);
	CGPathRelease(path);
	if (frame == NULL)
		return -1;
	*widest = widestLine(frame);
	CFArrayRef lines = CTFrameGetLines(frame);
	CFIndex count = CFArrayGetCount(lines);
	if (maximum > 0)
		count = MIN(count, maximum);
	CGFloat height = 0;
	BOOL system = NO;
	for (CFIndex i = 0; i < count; i++) {
		CTLineRef line = (CTLineRef)CFArrayGetValueAtIndex(lines, i);
		CGFloat ascent, descent, leading;
		CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
		CGFloat own = [self _systemHeightOfLine:line scale:scale];
		system = system || own > 0;
		own = own > 0 ? own : ascent + descent + leading;
		if (i > 0 && height + own > available + 0.01)
			break;
		height += own;
	}
	CFRelease(frame);
	return system ? height : -1;
}

/* The rectangle the text needs, at the top-left of bounds, at most
 * numberOfLines lines (0 means no limit) high. */
- (CGRect)textRectForBounds:(CGRect)bounds limitedToNumberOfLines:(NSInteger)numberOfLines
{
	NSAttributedString *attachmentString = [self _attachmentString];
	if (attachmentString != nil) {
		CGFloat width = numberOfLines == 1 ? CGFLOAT_MAX : bounds.size.width;
		CGSize needed = [attachmentString boundingRectWithSize:CGSizeMake(width, CGFLOAT_MAX)
		                                               options:NSStringDrawingUsesLineFragmentOrigin context:nil].size;
		return CGRectMake(bounds.origin.x, bounds.origin.y, MIN(ceil(needed.width), bounds.size.width),
		                  MIN(ceil(needed.height), bounds.size.height));
	}
	CGFloat scale = [self _scaleForWidth:bounds.size.width];
	NSAttributedString *string = [self _drawnStringWithScale:scale color:nil];
	if (string == nil)
		return CGRectMake(bounds.origin.x, bounds.origin.y, 0, 0);
	CGFloat lineHeight = [[self font] lineHeight] * scale;
	for (_UILabelMeasurement *known in _measurements) {
		if (known->lines == numberOfLines && known->lineHeight == lineHeight
		    && CGSizeEqualToSize(known->available, bounds.size) && [known->string isEqualToAttributedString:string])
			return CGRectMake(bounds.origin.x, bounds.origin.y, known->size.width, known->size.height);
	}
	CTFramesetterRef framesetter = CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)string);
	if (framesetter == NULL)
		return CGRectMake(bounds.origin.x, bounds.origin.y, 0, 0);
	CGFloat maxHeight = numberOfLines > 0 ? ceil(lineHeight * numberOfLines) : CGFLOAT_MAX;
	CGFloat maxWidth = numberOfLines == 1 ? CGFLOAT_MAX : bounds.size.width;
	/* A line CoreText lays out can be a little taller than the font's line
	 * height, and one that does not fit the constraint is left out, so the
	 * line limit is applied to the result only. */
	CGSize size = CTFramesetterSuggestFrameSizeWithConstraints(framesetter, CFRangeMake(0, 0), NULL,
	                                                           CGSizeMake(maxWidth, CGFLOAT_MAX), NULL);
	CGFloat systemHeight = [self _systemTextHeight:framesetter width:maxWidth scale:scale lines:numberOfLines
	                                        available:bounds.size.height widest:&size.width];
	CFRelease(framesetter);
	size.width = MIN(ceil(size.width), bounds.size.width);
	size.height = systemHeight >= 0 ? MIN(ceil(systemHeight), bounds.size.height)
	                                : MIN(ceil(MAX(size.height, lineHeight)), MIN(maxHeight, bounds.size.height));
	_UILabelMeasurement *measured = [[_UILabelMeasurement alloc] init];
	measured->string = string;
	measured->available = bounds.size;
	measured->lineHeight = lineHeight;
	measured->lines = numberOfLines;
	measured->size = size;
	if (_measurements == nil)
		_measurements = [NSMutableArray array];
	if ([_measurements count] == 4)
		[_measurements removeLastObject];
	[_measurements insertObject:measured atIndex:0];
	return CGRectMake(bounds.origin.x, bounds.origin.y, size.width, size.height);
}

/* QUIRK: a label of one line has the size of its whole text whatever width is asked for, also when it may shrink its
 * font, so that -sizeToFit lets it grow for a longer text.  Not documented.  Evidence: black-box observation on
 * macOS 27.3 (Mac Catalyst, both idioms, tier 2).  Test: tests/src/uikit_label_size_to_fit.m */
- (CGSize)sizeThatFits:(CGSize)size
{
	BOOL limited = size.width > 0 && _numberOfLines != 1;
	CGRect bounds = CGRectMake(0, 0, limited ? size.width : CGFLOAT_MAX, CGFLOAT_MAX);
	return [self textRectForBounds:bounds limitedToNumberOfLines:_numberOfLines].size;
}

/* QUIRK: the baselines are those of the text the label itself holds, in that text's fonts.  A label
 * without text has them for the font its getter gives; one whose getter gives a text it does not hold,
 * as a subclass that shows its text in another label may, has its first at the top and its last at the
 * bottom edge.  Not documented.  Evidence: black-box observation on macOS 26.7.3 (Mac Catalyst, tier 2;
 * measured there for one line only).  Test: tests/src/uikit_baselines.m */
- (UIFont *)_fontOfBaseline:(BOOL)last
{
	if ([_text length] == 0 && [_attributedText length] == 0)
		return [[self text] length] == 0 ? [self font] : nil;
	UIFont *own = _font ?: defaultFont();
	if ([_attributedText length] == 0)
		return own;
	UIFont *found = nil;
	NSUInteger length = [_attributedText length];
	NSRange range = NSMakeRange(0, 0);
	while (NSMaxRange(range) < length) {
		UIFont *font = [_attributedText attribute:NSFontAttributeName atIndex:NSMaxRange(range) effectiveRange:&range] ?: own;
		if (found == nil || (_numberOfLines == 1 ? [font ascender] > [found ascender] : last))
			found = font;
	}
	return found;
}

- (CGSize)intrinsicContentSize
{
	CGFloat width = _numberOfLines != 1 && _preferredMaxLayoutWidth > 0 ? _preferredMaxLayoutWidth : CGFLOAT_MAX;
	CGRect bounds = CGRectMake(0, 0, width, CGFLOAT_MAX);
	CGSize size = [self textRectForBounds:bounds limitedToNumberOfLines:_numberOfLines].size;
	/* Once layout has found the width, the size asked for is that of the
	 * wrapped text, so that neighbours keep their room; the next pass starts
	 * again from the unwrapped text. */
	if (_numberOfLines != 1 && _preferredMaxLayoutWidth <= 0 && _layoutWidth > 0 && size.width > _layoutWidth) {
		bounds.size.width = _layoutWidth;
		size = [self textRectForBounds:bounds limitedToNumberOfLines:_numberOfLines].size;
	}
	return size;
}

- (BOOL)_needsDoubleUpdateConstraintsPass
{
	/* A label placed by its frame, as a button's title is, is measured by its
	 * owner; a width left from that frame must not wrap it. */
	return _numberOfLines != 1 && _preferredMaxLayoutWidth <= 0 && [_text length] != 0
	        && ![self translatesAutoresizingMaskIntoConstraints];
}

- (void)_prepareForFirstIntrinsicContentSizeCalculation
{
	_layoutWidth = 0;
}

- (void)_prepareForSecondIntrinsicContentSizeCalculationWithLayoutEngineBounds:(CGRect)bounds
{
	_layoutWidth = bounds.size.width;
}

/* What CoreText needs for the lines the label shows. */
- (CGFloat)_heightOfLines:(CTFramesetterRef)framesetter width:(CGFloat)width
{
	CGPathRef path = CGPathCreateWithRect(CGRectMake(0, 0, width, 100000), NULL);
	CTFrameRef frame = CTFramesetterCreateFrame(framesetter, CFRangeMake(0, 0), path, NULL);
	CGPathRelease(path);
	if (frame == NULL)
		return 0;
	CFArrayRef lines = CTFrameGetLines(frame);
	CFIndex count = CFArrayGetCount(lines);
	if (_numberOfLines > 0)
		count = MIN(count, _numberOfLines);
	CGFloat height = 0;
	for (CFIndex i = 0; i < count; i++) {
		CGFloat ascent, descent, leading;
		CTLineGetTypographicBounds((CTLineRef)CFArrayGetValueAtIndex(lines, i), &ascent, &descent, &leading);
		height += ceil(ascent + descent + leading);
	}
	CFRelease(frame);
	return height;
}

- (void)_drawText:(CTFramesetterRef)framesetter inRect:(CGRect)rect textRect:(CGRect)textRect
          string:(NSAttributedString *)string scale:(CGFloat)scale context:(CGContextRef)context
{
	CGFloat pixels = [self contentScaleFactor];
	CGFloat top = rect.origin.y + round((rect.size.height - textRect.size.height) / 2 * pixels) / pixels;
	CGFloat width = _numberOfLines == 1 ? MAX(rect.size.width, textRect.size.width) : rect.size.width;
	CGContextSaveGState(context);
	/* CoreText lays out upwards from the bottom-left corner. */
	CGContextTranslateCTM(context, 0, top + textRect.size.height);
	CGContextScaleCTM(context, 1, -1);
	CGContextSetTextMatrix(context, CGAffineTransformIdentity);
	/* Room below for lines taller than the font's line height, as those with
	 * characters from a fallback font can be: CoreText leaves out a line that
	 * does not fit its path. The clip keeps the drawing inside rect. */
	CGFloat slack = ceil(textRect.size.height / MAX([[self font] lineHeight], 1)) * 2;
	CGFloat natural = [self _heightOfLines:framesetter width:width];
	slack = MAX(slack, ceil(natural - textRect.size.height) + 1);
	CGPathRef path = CGPathCreateWithRect(CGRectMake(rect.origin.x, -slack, width, textRect.size.height + slack), NULL);
	CTFrameRef frame = CTFramesetterCreateFrame(framesetter, CFRangeMake(0, 0), path, NULL);
	if (frame != NULL) {
		[self _drawFrame:frame origin:CGPointMake(rect.origin.x, -slack) size:CGSizeMake(rect.size.width, textRect.size.height)
		          string:string scale:scale context:context];
		CFRelease(frame);
	}
	CGPathRelease(path);
	CGContextRestoreGState(context);
}

/* Draws the frame's lines, with lines in the system font as far apart as
 * -_systemHeightOfLine: says and no more of them than the label shows. */
- (void)_drawFrame:(CTFrameRef)frame origin:(CGPoint)corner size:(CGSize)size string:(NSAttributedString *)string
             scale:(CGFloat)scale context:(CGContextRef)context
{
	CFArrayRef lines = CTFrameGetLines(frame);
	CFIndex count = CFArrayGetCount(lines);
	BOOL system = NO;
	for (CFIndex i = 0; i < count && !system; i++)
		system = [self _systemHeightOfLine:(CTLineRef)CFArrayGetValueAtIndex(lines, i) scale:scale] > 0;
	/* With more room than the shown lines need, the frame can hold further ones. */
	if (_numberOfLines > 0)
		count = MIN(count, _numberOfLines);
	CGFloat used = 0;
	for (CFIndex i = 0; i < count; i++) {
		CTLineRef line = (CTLineRef)CFArrayGetValueAtIndex(lines, i);
		CGFloat ascent, descent, leading, own = [self _systemHeightOfLine:line scale:scale];
		CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
		used += own > 0 ? own : ascent + descent + leading;
		/* The text's height is rounded up to whole points. */
		if (i > 0 && used > size.height + 1)
			count = i;
	}
	CTLineRef last = count > 0 ? [self _createLastLineAt:CTLineGetStringRange((CTLineRef)CFArrayGetValueAtIndex(lines, count - 1))
	                                           ofString:string width:size.width] : NULL;
	if (!system && last == NULL && count == CFArrayGetCount(lines)) {
		CTFrameDraw(frame, context);
		return;
	}
	CGFloat shift = 0;
	for (CFIndex i = 0; i < count; i++) {
		CTLineRef line = (CTLineRef)CFArrayGetValueAtIndex(lines, i);
		CGPoint origin;
		CTFrameGetLineOrigins(frame, CFRangeMake(i, 1), &origin);
		CGFloat ascent, descent, leading;
		CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
		/* A fallback font that reaches higher than the label's font does not
		 * move a system font line's baseline down, out of the label. */
		CGFloat over = ascent - [[self font] ascender] * scale;
		CGFloat lift = system && over > 1 ? over : 0;
		CGFloat own = [self _systemHeightOfLine:line scale:scale];
		CGFloat baseline = corner.y + origin.y - shift + lift;
		/* A system font line's baseline is on a whole pixel, the one nearest to
		 * the font's ascender.  The face standing in for the system font can
		 * still reach below the line there; the baseline then moves up. */
		if (system && own > 0) {
			CGFloat pixels = [self contentScaleFactor];
			UIFont *font = scale == 1 ? [self font] : [[self font] fontWithSize:[[self font] pointSize] * scale];
			CGFloat room = own - round([font ascender] * pixels) / pixels;
			CGFloat deeper = descenderDepth([font _wrappedFont]) - room;
			baseline = round(baseline * pixels) / pixels + (deeper > 0 ? ceil(deeper * pixels) / pixels : 0);
		}
		if (i == count - 1 && last != NULL) {
			CGFloat flush = _textAlignment == NSTextAlignmentCenter ? 0.5
			              : _textAlignment == NSTextAlignmentRight || (_textAlignment == NSTextAlignmentNatural && origin.x > 0.5) ? 1 : 0;
			CGFloat room = size.width - (CTLineGetTypographicBounds(last, NULL, NULL, NULL) - CTLineGetTrailingWhitespaceWidth(last));
			CGContextSetTextPosition(context, corner.x + MAX(room, 0) * flush, baseline);
			CTLineDraw(last, context);
		} else {
			CGContextSetTextPosition(context, corner.x + origin.x, baseline);
			CTLineDraw(line, context);
		}
		if (own > 0)
			shift += own - (ascent + descent + leading);
	}
	if (last != NULL)
		CFRelease(last);
}

/* The text is drawn vertically centred in the rectangle, over its shadow. */
- (void)drawTextInRect:(CGRect)rect
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGFloat scale = [self _scaleForWidth:rect.size.width];
	if (context == NULL || [_text length] == 0)
		return;
	CGRect textRect = [self textRectForBounds:rect limitedToNumberOfLines:_numberOfLines];
	CGContextSaveGState(context);
	CGContextClipToRect(context, rect);
	NSAttributedString *attachmentString = [self _attachmentString];
	if (attachmentString != nil) {
		[attachmentString drawWithRect:CGRectMake(rect.origin.x, rect.origin.y + floor((rect.size.height - textRect.size.height) / 2),
		                                          rect.size.width, textRect.size.height)
		                       options:NSStringDrawingUsesLineFragmentOrigin context:nil];
		CGContextRestoreGState(context);
		return;
	}
	for (int pass = _shadowColor != nil ? 0 : 1; pass < 2; pass++) {
		NSAttributedString *string = [self _drawnStringWithScale:scale color:pass == 0 ? _shadowColor : nil];
		CTFramesetterRef framesetter = string != nil
			? CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)string) : NULL;
		if (framesetter == NULL)
			continue;
		CGRect target = pass == 0 ? CGRectOffset(rect, _shadowOffset.width, _shadowOffset.height) : rect;
		[self _drawText:framesetter inRect:target textRect:textRect string:string scale:scale context:context];
		CFRelease(framesetter);
	}
	CGContextRestoreGState(context);
}

- (void)drawRect:(CGRect)rect
{
	[self drawTextInRect:[self bounds]];
}

@end
