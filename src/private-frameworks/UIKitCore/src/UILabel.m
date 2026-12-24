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
#import "UIKitPrivate.h"
#import <CoreText/CoreText.h>
#import "UIKitNibCoding.h"

/* UILabel lays out and draws through CoreText (the layer UIKit's text sits
 * on): one framesetter over the label's text and attributes. */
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
}

static UIFont *defaultFont(void)
{
	return [UIFont systemFontOfSize:17];
}

- (void)_labelInit
{
	_numberOfLines = 1;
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
- (void)setText:(NSString *)text { _text = [text copy]; [self _textChanged]; }
- (UIFont *)font { return _font ?: defaultFont(); }
- (void)setFont:(UIFont *)font { _font = font; [self _textChanged]; }
- (UIColor *)textColor { return _textColor ?: [UIColor blackColor]; }
- (void)setTextColor:(UIColor *)color { _textColor = color; [self setNeedsDisplay]; }
- (UIColor *)highlightedTextColor { return _highlightedTextColor; }
- (void)setHighlightedTextColor:(UIColor *)color { _highlightedTextColor = color; [self setNeedsDisplay]; }
- (NSTextAlignment)textAlignment { return _textAlignment; }
- (void)setTextAlignment:(NSTextAlignment)alignment { _textAlignment = alignment; [self setNeedsDisplay]; }
- (NSLineBreakMode)lineBreakMode { return _lineBreakMode; }
- (void)setLineBreakMode:(NSLineBreakMode)mode { _lineBreakMode = mode; [self _textChanged]; }
- (NSInteger)numberOfLines { return _numberOfLines; }
- (void)setNumberOfLines:(NSInteger)lines { _numberOfLines = lines; [self _textChanged]; }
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

/* Lines that wrap keep their wrapping mode; the truncating modes truncate
 * the last line, which CoreText applies to a single-line layout. */
- (CTFramesetterRef)_createFramesetter
{
	NSString *text = _text;
	if ([text length] == 0)
		return NULL;
	UIFont *font = [self font];
	CTFontRef ctFont = CTFontCreateWithName((__bridge CFStringRef)[font fontName], [font pointSize], NULL);
	CTTextAlignment alignment = coreTextAlignment(_textAlignment);
	CTLineBreakMode breakMode = (CTLineBreakMode)_lineBreakMode;
	if (_numberOfLines != 1 && breakMode >= kCTLineBreakByTruncatingHead)
		breakMode = kCTLineBreakByWordWrapping;
	CTParagraphStyleSetting settings[] = {
		{ kCTParagraphStyleSpecifierAlignment, sizeof(alignment), &alignment },
		{ kCTParagraphStyleSpecifierLineBreakMode, sizeof(breakMode), &breakMode },
	};
	CTParagraphStyleRef paragraph = CTParagraphStyleCreate(settings, 2);
	NSMutableDictionary *attributes = [NSMutableDictionary dictionary];
	if (ctFont != NULL)
		attributes[(__bridge NSString *)kCTFontAttributeName] = (__bridge id)ctFont;
	attributes[(__bridge NSString *)kCTForegroundColorAttributeName] = (__bridge id)[[self _drawingColor] CGColor];
	if (paragraph != NULL)
		attributes[(__bridge NSString *)kCTParagraphStyleAttributeName] = (__bridge id)paragraph;
	NSAttributedString *string = [[NSAttributedString alloc] initWithString:text attributes:attributes];
	CTFramesetterRef framesetter = CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)string);
	if (paragraph != NULL)
		CFRelease(paragraph);
	if (ctFont != NULL)
		CFRelease(ctFont);
	return framesetter;
}

/* The rectangle the text needs, at the top-left of bounds, at most
 * numberOfLines lines (0 means no limit) high. */
- (CGRect)textRectForBounds:(CGRect)bounds limitedToNumberOfLines:(NSInteger)numberOfLines
{
	CTFramesetterRef framesetter = [self _createFramesetter];
	if (framesetter == NULL)
		return CGRectMake(bounds.origin.x, bounds.origin.y, 0, 0);
	CGFloat lineHeight = [[self font] lineHeight];
	CGFloat maxHeight = numberOfLines > 0 ? ceil(lineHeight * numberOfLines) : CGFLOAT_MAX;
	CGFloat maxWidth = numberOfLines == 1 ? CGFLOAT_MAX : bounds.size.width;
	/* A line CoreText lays out can be a little taller than the font's line
	 * height, and one that does not fit the constraint is left out, so the
	 * line limit is applied to the result only. */
	CGSize size = CTFramesetterSuggestFrameSizeWithConstraints(framesetter, CFRangeMake(0, 0), NULL,
	                                                           CGSizeMake(maxWidth, CGFLOAT_MAX), NULL);
	CFRelease(framesetter);
	size.width = MIN(ceil(size.width), bounds.size.width);
	size.height = MIN(ceil(MAX(size.height, lineHeight)), MIN(maxHeight, bounds.size.height));
	return CGRectMake(bounds.origin.x, bounds.origin.y, size.width, size.height);
}

- (CGSize)sizeThatFits:(CGSize)size
{
	CGRect bounds = CGRectMake(0, 0, size.width > 0 ? size.width : CGFLOAT_MAX, CGFLOAT_MAX);
	return [self textRectForBounds:bounds limitedToNumberOfLines:_numberOfLines].size;
}

- (CGSize)intrinsicContentSize
{
	CGFloat width = _numberOfLines != 1 && _preferredMaxLayoutWidth > 0 ? _preferredMaxLayoutWidth : CGFLOAT_MAX;
	CGRect bounds = CGRectMake(0, 0, width, CGFLOAT_MAX);
	return [self textRectForBounds:bounds limitedToNumberOfLines:_numberOfLines].size;
}

/* The text is drawn vertically centred in the rectangle. */
- (void)drawTextInRect:(CGRect)rect
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CTFramesetterRef framesetter = [self _createFramesetter];
	if (context == NULL || framesetter == NULL) {
		if (framesetter != NULL)
			CFRelease(framesetter);
		return;
	}
	CGRect textRect = [self textRectForBounds:rect limitedToNumberOfLines:_numberOfLines];
	CGFloat top = rect.origin.y + floor((rect.size.height - textRect.size.height) / 2);
	CGFloat width = _numberOfLines == 1 ? MAX(rect.size.width, textRect.size.width) : rect.size.width;
	CGContextSaveGState(context);
	CGContextClipToRect(context, rect);
	/* CoreText lays out upwards from the bottom-left corner. */
	CGContextTranslateCTM(context, 0, top + textRect.size.height);
	CGContextScaleCTM(context, 1, -1);
	CGContextSetTextMatrix(context, CGAffineTransformIdentity);
	/* Room below for lines taller than the font's line height; the clip
	 * keeps the drawing inside rect. */
	CGFloat slack = ceil(textRect.size.height / MAX([[self font] lineHeight], 1)) * 2;
	CGPathRef path = CGPathCreateWithRect(CGRectMake(rect.origin.x, -slack, width, textRect.size.height + slack), NULL);
	CTFrameRef frame = CTFramesetterCreateFrame(framesetter, CFRangeMake(0, 0), path, NULL);
	if (frame != NULL) {
		CTFrameDraw(frame, context);
		CFRelease(frame);
	}
	CGPathRelease(path);
	CGContextRestoreGState(context);
	CFRelease(framesetter);
}

- (void)drawRect:(CGRect)rect
{
	[self drawTextInRect:[self bounds]];
}

@end
