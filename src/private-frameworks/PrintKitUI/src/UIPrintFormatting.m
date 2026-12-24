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
/*
 * UIPrintInfo, UIPrintPaper, the page renderer and the print formatters.
 * Text is laid out with CoreText.
 */
#import "UIKitPrivate.h"
#import "PrintKitUIPrivate.h"
#import <CoreText/CoreText.h>

NSString *const UIPrintErrorDomain = @"UIPrintErrorDomain";

@implementation UIPrintInfo

+ (UIPrintInfo *)printInfo
{
	return [self printInfoWithDictionary:nil];
}

+ (UIPrintInfo *)printInfoWithDictionary:(NSDictionary *)dictionary
{
	UIPrintInfo *info = [[self alloc] init];
	info.jobName = [dictionary objectForKey:@"UIPrintInfoJobName"]
		?: [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleName"] ?: @"Untitled";
	info.outputType = [[dictionary objectForKey:@"UIPrintInfoOutputType"] integerValue];
	info.orientation = [[dictionary objectForKey:@"UIPrintInfoOrientation"] integerValue];
	NSNumber *duplex = [dictionary objectForKey:@"UIPrintInfoDuplex"];
	info.duplex = duplex != nil ? [duplex integerValue] : UIPrintInfoDuplexLongEdge;
	info.printerID = [dictionary objectForKey:@"UIPrintInfoPrinterID"];
	return info;
}

- (NSDictionary *)dictionaryRepresentation
{
	NSMutableDictionary *result = [NSMutableDictionary dictionary];
	[result setValue:_jobName forKey:@"UIPrintInfoJobName"];
	[result setValue:_printerID forKey:@"UIPrintInfoPrinterID"];
	[result setObject:[NSNumber numberWithInteger:_outputType] forKey:@"UIPrintInfoOutputType"];
	[result setObject:[NSNumber numberWithInteger:_orientation] forKey:@"UIPrintInfoOrientation"];
	[result setObject:[NSNumber numberWithInteger:_duplex] forKey:@"UIPrintInfoDuplex"];
	return result;
}

- (id)copyWithZone:(NSZone *)zone
{
	return [[self class] printInfoWithDictionary:[self dictionaryRepresentation]];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	self = [[self class] printInfoWithDictionary:[coder decodeObjectForKey:@"UIPrintInfo"]];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:[self dictionaryRepresentation] forKey:@"UIPrintInfo"];
}

@end

@implementation UIPrintPaper

- (instancetype)_initWithSize:(CGSize)size printableRect:(CGRect)printable
{
	if ((self = [super init])) {
		_paperSize = size;
		_printableRect = printable;
	}
	return self;
}

/* The smallest paper that holds the content, or else the largest. */
+ (UIPrintPaper *)bestPaperForPageSize:(CGSize)contentSize withPapersFromArray:(NSArray<UIPrintPaper *> *)paperList
{
	UIPrintPaper *best = nil, *largest = nil;
	for (UIPrintPaper *paper in paperList) {
		CGSize size = paper.paperSize;
		if (largest == nil || size.width * size.height > largest.paperSize.width * largest.paperSize.height)
			largest = paper;
		if (size.width >= contentSize.width && size.height >= contentSize.height
		    && (best == nil || size.width * size.height < best.paperSize.width * best.paperSize.height))
			best = paper;
	}
	return best ?: largest;
}

- (CGRect)printRect { return _printableRect; }

@end

@implementation UIPrinterDestination

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithURL:(NSURL *)url
{
	if ((self = [super init]))
		_URL = [url copy];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self initWithURL:[coder decodeObjectOfClass:[NSURL class] forKey:@"URL"]])) {
		_displayName = [coder decodeObjectOfClass:[NSString class] forKey:@"displayName"];
		_txtRecord = [coder decodeObjectOfClass:[NSData class] forKey:@"txtRecord"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_URL forKey:@"URL"];
	[coder encodeObject:_displayName forKey:@"displayName"];
	[coder encodeObject:_txtRecord forKey:@"txtRecord"];
}

@end

@implementation UIPrintServiceExtension

- (NSArray<UIPrinterDestination *> *)printerDestinationsForPrintInfo:(UIPrintInfo *)printInfo
{
	return [NSArray array];
}

@end

#pragma mark - Formatters

@implementation UIPrintFormatter {
	__weak UIPrintPageRenderer *_renderer;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_maximumContentHeight = CGFLOAT_MAX;
		_maximumContentWidth = CGFLOAT_MAX;
		_startPage = NSNotFound;
	}
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIPrintFormatter *copy = [[[self class] allocWithZone:zone] init];
	copy.maximumContentHeight = _maximumContentHeight;
	copy.maximumContentWidth = _maximumContentWidth;
	copy.perPageContentInsets = _perPageContentInsets;
	copy.contentInsets = _contentInsets;
	copy.startPage = _startPage;
	return copy;
}

- (UIPrintPageRenderer *)printPageRenderer { return _renderer; }
- (void)_setRenderer:(UIPrintPageRenderer *)renderer { _renderer = renderer; }
- (void)removeFromPrintPageRenderer { [_renderer _removeFormatter:self]; }

/* The area of a page the formatter's content occupies. */
- (CGRect)_contentRectForPageAtIndex:(NSInteger)index
{
	UIPrintPageRenderer *renderer = _renderer;
	CGRect rect = [renderer printableRect];
	rect.origin.y += [renderer headerHeight];
	rect.size.height -= [renderer headerHeight] + [renderer footerHeight];
	rect = UIEdgeInsetsInsetRect(rect, _perPageContentInsets);
	/* contentInsets indents from the paper's edges; its top applies to the
	 * first page only. */
	CGRect paper = [renderer paperRect];
	UIEdgeInsets insets = _contentInsets;
	if (index != _startPage)
		insets.top = 0;
	rect = CGRectIntersection(rect, UIEdgeInsetsInsetRect(paper, insets));
	rect.size.width = MIN(rect.size.width, _maximumContentWidth);
	rect.size.height = MIN(rect.size.height, _maximumContentHeight);
	return rect;
}

- (BOOL)requiresMainThread { return YES; }

- (CGRect)rectForPageAtIndex:(NSInteger)pageIndex
{
	if (pageIndex < _startPage || pageIndex >= _startPage + [self pageCount])
		return CGRectZero;
	return [self _contentRectForPageAtIndex:pageIndex];
}

- (NSInteger)pageCount { return 0; }
- (void)drawInRect:(CGRect)rect forPageAtIndex:(NSInteger)pageIndex {}

@end

@implementation UISimpleTextPrintFormatter {
	NSString *_text;
	NSAttributedString *_attributedText;
}

- (instancetype)initWithText:(NSString *)text
{
	if ((self = [super init])) {
		_text = [text copy];
		_textAlignment = NSTextAlignmentNatural;
	}
	return self;
}

- (instancetype)initWithAttributedText:(NSAttributedString *)attributedText
{
	if ((self = [self initWithText:[attributedText string]]))
		_attributedText = [attributedText copy];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UISimpleTextPrintFormatter *copy = [super copyWithZone:zone];
	copy->_text = _text;
	copy->_attributedText = _attributedText;
	copy.font = _font;
	copy.color = _color;
	copy.textAlignment = _textAlignment;
	return copy;
}

- (NSString *)text { return _text; }
- (void)setText:(NSString *)text { _text = [text copy]; _attributedText = nil; }
- (NSAttributedString *)attributedText { return _attributedText; }
- (void)setAttributedText:(NSAttributedString *)text { _attributedText = [text copy]; _text = [[text string] copy]; }

/* The text with CoreText attributes. */
- (NSAttributedString *)_layoutText
{
	UIFont *fallback = _font ?: [UIFont systemFontOfSize:12];
	UIColor *color = _color ?: [UIColor blackColor];
	NSAttributedString *source = _attributedText ?: [[NSAttributedString alloc] initWithString:_text ?: @""];
	NSMutableAttributedString *result = [[NSMutableAttributedString alloc] initWithString:[source string]];
	CTTextAlignment alignment = _textAlignment == NSTextAlignmentCenter ? kCTTextAlignmentCenter
		: _textAlignment == NSTextAlignmentRight ? kCTTextAlignmentRight
		: _textAlignment == NSTextAlignmentJustified ? kCTTextAlignmentJustified
		: _textAlignment == NSTextAlignmentLeft ? kCTTextAlignmentLeft : kCTTextAlignmentNatural;
	CTParagraphStyleSetting setting = { kCTParagraphStyleSpecifierAlignment, sizeof(alignment), &alignment };
	CTParagraphStyleRef paragraph = CTParagraphStyleCreate(&setting, 1);
	[source enumerateAttributesInRange:NSMakeRange(0, [source length]) options:0
	                        usingBlock:^(NSDictionary *attributes, NSRange range, BOOL *stop) {
		UIFont *font = [attributes objectForKey:@"NSFont"] ?: fallback;
		UIColor *ink = [attributes objectForKey:@"NSColor"];
		CTFontRef ct = CTFontCreateWithName((__bridge CFStringRef)[font fontName], [font pointSize], NULL);
		[result addAttribute:(__bridge NSString *)kCTFontAttributeName value:(__bridge id)ct range:range];
		CFRelease(ct);
		CGColorRef cg = [ink respondsToSelector:@selector(CGColor)] ? [ink CGColor] : [color CGColor];
		[result addAttribute:(__bridge NSString *)kCTForegroundColorAttributeName value:(__bridge id)cg range:range];
		[result addAttribute:(__bridge NSString *)kCTParagraphStyleAttributeName value:(__bridge id)paragraph
		               range:range];
	}];
	CFRelease(paragraph);
	return result;
}

/* The character range of every page. */
- (NSArray<NSValue *> *)_pageRangesForFramesetter:(CTFramesetterRef)framesetter length:(NSUInteger)length
{
	NSMutableArray *ranges = [NSMutableArray array];
	NSUInteger location = 0;
	while (location < length) {
		CGRect rect = [self _contentRectForPageAtIndex:[self startPage] + (NSInteger)[ranges count]];
		if (CGRectIsEmpty(rect))
			break;
		CGPathRef path = CGPathCreateWithRect(CGRectMake(0, 0, rect.size.width, rect.size.height), NULL);
		CTFrameRef frame = CTFramesetterCreateFrame(framesetter, CFRangeMake(location, 0), path, NULL);
		CFRange visible = CTFrameGetVisibleStringRange(frame);
		CFRelease(frame);
		CGPathRelease(path);
		if (visible.length <= 0)
			break;
		[ranges addObject:[NSValue valueWithRange:NSMakeRange(location, visible.length)]];
		location += visible.length;
	}
	return ranges;
}

- (NSInteger)pageCount
{
	NSAttributedString *text = [self _layoutText];
	CTFramesetterRef framesetter = CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)text);
	NSInteger count = [[self _pageRangesForFramesetter:framesetter length:[text length]] count];
	CFRelease(framesetter);
	return count;
}

- (void)drawInRect:(CGRect)rect forPageAtIndex:(NSInteger)pageIndex
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	NSAttributedString *text = [self _layoutText];
	CTFramesetterRef framesetter = CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)text);
	NSArray *ranges = [self _pageRangesForFramesetter:framesetter length:[text length]];
	NSInteger page = pageIndex - [self startPage];
	if (context != NULL && page >= 0 && page < (NSInteger)[ranges count]) {
		NSRange range = [[ranges objectAtIndex:page] rangeValue];
		CGPathRef path = CGPathCreateWithRect(CGRectMake(0, 0, rect.size.width, rect.size.height), NULL);
		CTFrameRef frame = CTFramesetterCreateFrame(framesetter, CFRangeMake(range.location, range.length),
		                                            path, NULL);
		CGContextSaveGState(context);
		/* CoreText lays out with the origin at the bottom-left. */
		CGContextTranslateCTM(context, rect.origin.x, CGRectGetMaxY(rect));
		CGContextScaleCTM(context, 1, -1);
		CGContextSetTextMatrix(context, CGAffineTransformIdentity);
		CTFrameDraw(frame, context);
		CGContextRestoreGState(context);
		CFRelease(frame);
		CGPathRelease(path);
	}
	CFRelease(framesetter);
}

@end

/* The text of an HTML document, from AppKit's HTML import.  It has no styles
 * yet, so neither does the printed page. */
static NSString *plainTextFromMarkup(NSString *markup)
{
	NSData *data = [markup ?: @"" dataUsingEncoding:NSUTF8StringEncoding];
	NSDictionary *options = [NSDictionary dictionaryWithObjectsAndKeys:
		NSHTMLTextDocumentType, NSDocumentTypeDocumentOption,
		[NSNumber numberWithUnsignedInteger:NSUTF8StringEncoding], NSCharacterEncodingDocumentOption, nil];
	NSAttributedString *text = [[NSAttributedString alloc] initWithData:data options:options
	                                                 documentAttributes:NULL error:NULL];
	return [[text string] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]] ?: @"";
}

@implementation UIMarkupTextPrintFormatter {
	NSString *_markupText;
	UISimpleTextPrintFormatter *_text;
}

- (instancetype)initWithMarkupText:(NSString *)markupText
{
	if ((self = [super init]))
		[self setMarkupText:markupText];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIMarkupTextPrintFormatter *copy = [super copyWithZone:zone];
	[copy setMarkupText:_markupText];
	return copy;
}

- (NSString *)markupText { return _markupText; }

- (void)setMarkupText:(NSString *)markupText
{
	_markupText = [markupText copy];
	_text = [[UISimpleTextPrintFormatter alloc] initWithText:plainTextFromMarkup(markupText)];
}

/* The inner formatter lays out in this one's place. */
- (UISimpleTextPrintFormatter *)_textFormatter
{
	[_text _setRenderer:[self printPageRenderer]];
	_text.startPage = self.startPage;
	_text.perPageContentInsets = self.perPageContentInsets;
	_text.contentInsets = self.contentInsets;
	_text.maximumContentHeight = self.maximumContentHeight;
	_text.maximumContentWidth = self.maximumContentWidth;
	return _text;
}

- (NSInteger)pageCount { return [[self _textFormatter] pageCount]; }

- (void)drawInRect:(CGRect)rect forPageAtIndex:(NSInteger)pageIndex
{
	[[self _textFormatter] drawInRect:rect forPageAtIndex:pageIndex];
}

@end

@interface UIViewPrintFormatter ()
@property (nonatomic, readwrite, strong) UIView *view;
@end

/* Present in QuartzCore builds that can render layers. */
@interface CALayer (PrintKitUIRender)
- (void)renderInContext:(CGContextRef)context;
@end

static BOOL overrides(UIView *view, SEL selector)
{
	return [[view class] instanceMethodForSelector:selector] != [UIView instanceMethodForSelector:selector];
}

/* A view and its subviews.  A view with drawRect:forViewPrintFormatter: draws
 * its own printed form, drawRect: stays vector output, and a view without
 * subviews or drawing of its own is rendered from its layer (images, borders,
 * rounded corners). */
static void drawViewTree(UIView *view, UIViewPrintFormatter *formatter, CGContextRef context)
{
	CGContextSaveGState(context);
	CGRect bounds = [view bounds];
	if (overrides(view, @selector(drawRect:forViewPrintFormatter:))) {
		[view drawRect:bounds forViewPrintFormatter:formatter];
		CGContextRestoreGState(context);
		return;
	}
	if ([[view subviews] count] == 0 && !overrides(view, @selector(drawRect:))
	    && [[view layer] respondsToSelector:@selector(renderInContext:)]) {
		[[view layer] renderInContext:context];
		CGContextRestoreGState(context);
		return;
	}
	if ([view clipsToBounds])
		CGContextClipToRect(context, bounds);
	CGColorRef background = [[view backgroundColor] CGColor];
	if (background != NULL) {
		CGContextSetFillColorWithColor(context, background);
		CGContextFillRect(context, bounds);
	}
	[view drawRect:bounds];
	for (UIView *subview in [view subviews]) {
		if ([subview isHidden] || [subview alpha] <= 0)
			continue;
		CGContextSaveGState(context);
		CGRect frame = [subview frame];
		CGContextTranslateCTM(context, frame.origin.x - bounds.origin.x, frame.origin.y - bounds.origin.y);
		CGContextTranslateCTM(context, -[subview bounds].origin.x, -[subview bounds].origin.y);
		drawViewTree(subview, formatter, context);
		CGContextRestoreGState(context);
	}
	CGContextRestoreGState(context);
}

/* Draws a view's hierarchy, scaled down to the page width and cut into pages. */
@implementation UIViewPrintFormatter

- (id)copyWithZone:(NSZone *)zone
{
	UIViewPrintFormatter *copy = [super copyWithZone:zone];
	copy.view = _view;
	return copy;
}

- (CGFloat)_scale
{
	CGFloat width = [self _contentRectForPageAtIndex:self.startPage].size.width;
	CGFloat viewWidth = [_view bounds].size.width;
	return viewWidth > width && viewWidth > 0 ? width / viewWidth : 1;
}

- (NSInteger)pageCount
{
	CGFloat page = [self _contentRectForPageAtIndex:self.startPage + 1].size.height;
	if (page <= 0)
		return 0;
	return (NSInteger)ceil([_view bounds].size.height * [self _scale] / page);
}

- (void)drawInRect:(CGRect)rect forPageAtIndex:(NSInteger)pageIndex
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context == NULL)
		return;
	CGContextSaveGState(context);
	CGContextClipToRect(context, rect);
	CGFloat scale = [self _scale];
	CGContextTranslateCTM(context, rect.origin.x, rect.origin.y - (pageIndex - self.startPage) * rect.size.height);
	CGContextScaleCTM(context, scale, scale);
	drawViewTree(_view, self, context);
	CGContextRestoreGState(context);
}

@end

@implementation UIView (UIPrintFormatter)

- (UIViewPrintFormatter *)viewPrintFormatter
{
	UIViewPrintFormatter *formatter = [[UIViewPrintFormatter alloc] init];
	formatter.view = self;
	return formatter;
}

- (void)drawRect:(CGRect)rect forViewPrintFormatter:(UIViewPrintFormatter *)formatter
{
	[self drawRect:rect];
}

@end

#pragma mark - Page renderer

@implementation UIPrintPageRenderer {
	NSMutableArray<UIPrintFormatter *> *_formatters;
	/* Read by name by applications that render to PDF. */
	CGRect _paperRect;
	CGRect _printableRect;
}

- (CGRect)paperRect { return _paperRect; }
- (CGRect)printableRect { return _printableRect; }

- (void)_setPaperRect:(CGRect)paper printableRect:(CGRect)printable
{
	_paperRect = paper;
	_printableRect = printable;
}

- (NSArray<UIPrintFormatter *> *)printFormatters { return _formatters; }

- (void)setPrintFormatters:(NSArray<UIPrintFormatter *> *)formatters
{
	for (UIPrintFormatter *formatter in _formatters)
		[formatter _setRenderer:nil];
	_formatters = [formatters mutableCopy];
	for (UIPrintFormatter *formatter in _formatters)
		[formatter _setRenderer:self];
}

- (void)addPrintFormatter:(UIPrintFormatter *)formatter startingAtPageAtIndex:(NSInteger)pageIndex
{
	if (_formatters == nil)
		_formatters = [NSMutableArray array];
	formatter.startPage = pageIndex;
	[formatter _setRenderer:self];
	[_formatters addObject:formatter];
}

- (void)_removeFormatter:(UIPrintFormatter *)formatter
{
	[formatter _setRenderer:nil];
	[_formatters removeObjectIdenticalTo:formatter];
}

- (NSArray<UIPrintFormatter *> *)printFormattersForPageAtIndex:(NSInteger)pageIndex
{
	NSMutableArray *result = [NSMutableArray array];
	for (UIPrintFormatter *formatter in _formatters)
		if (pageIndex >= formatter.startPage && pageIndex < formatter.startPage + [formatter pageCount])
			[result addObject:formatter];
	return [result count] > 0 ? result : nil;
}

- (NSInteger)numberOfPages
{
	NSInteger pages = 0;
	for (UIPrintFormatter *formatter in _formatters)
		if (formatter.startPage != NSNotFound)
			pages = MAX(pages, formatter.startPage + [formatter pageCount]);
	return pages;
}

- (void)prepareForDrawingPages:(NSRange)range {}

- (UIPrintRenderingQuality)currentRenderingQualityForRequestedRenderingQuality:(UIPrintRenderingQuality)quality
{
	return UIPrintRenderingQualityBest;
}

- (void)drawPageAtIndex:(NSInteger)pageIndex inRect:(CGRect)printableRect
{
	CGRect content = printableRect;
	content.origin.y += _headerHeight;
	content.size.height -= _headerHeight + _footerHeight;
	if (_headerHeight > 0)
		[self drawHeaderForPageAtIndex:pageIndex inRect:CGRectMake(printableRect.origin.x, printableRect.origin.y,
		                                                           printableRect.size.width, _headerHeight)];
	[self drawContentForPageAtIndex:pageIndex inRect:content];
	for (UIPrintFormatter *formatter in [self printFormattersForPageAtIndex:pageIndex])
		[self drawPrintFormatter:formatter forPageAtIndex:pageIndex];
	if (_footerHeight > 0)
		[self drawFooterForPageAtIndex:pageIndex inRect:CGRectMake(printableRect.origin.x,
			CGRectGetMaxY(printableRect) - _footerHeight, printableRect.size.width, _footerHeight)];
}

- (void)drawPrintFormatter:(UIPrintFormatter *)printFormatter forPageAtIndex:(NSInteger)pageIndex
{
	[printFormatter drawInRect:[printFormatter rectForPageAtIndex:pageIndex] forPageAtIndex:pageIndex];
}

- (void)drawHeaderForPageAtIndex:(NSInteger)pageIndex inRect:(CGRect)headerRect {}
- (void)drawContentForPageAtIndex:(NSInteger)pageIndex inRect:(CGRect)contentRect {}
- (void)drawFooterForPageAtIndex:(NSInteger)pageIndex inRect:(CGRect)footerRect {}

@end
