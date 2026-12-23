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

@interface UIGraphicsRendererContext ()
- (instancetype)_initWithContext:(CGContextRef)context format:(UIGraphicsRendererFormat *)format;
@end

@interface UIGraphicsRenderer ()
+ (Class)_formatClass;
@end

@implementation UIGraphicsPDFRendererFormat

- (instancetype)init
{
	if ((self = [super init]))
		_documentInfo = @{};
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIGraphicsPDFRendererFormat *copy = [super copyWithZone:zone];
	copy.documentInfo = _documentInfo;
	return copy;
}

@end

@interface UIGraphicsPDFRendererContext ()
- (void)_endPage;
@end

@implementation UIGraphicsPDFRendererContext {
	BOOL _pageOpen;
	CGRect _bounds;
}

- (CGRect)pdfContextBounds
{
	return CGRectIsEmpty(_bounds) ? [[self format] bounds] : _bounds;
}

- (void)beginPage
{
	[self beginPageWithBounds:[[self format] bounds] pageInfo:@{}];
}

/* Pages use UIKit's top-left origin.  The page box is given to Core Graphics
 * as the media box; the other boxes of the page info are not applied. */
- (void)beginPageWithBounds:(CGRect)bounds pageInfo:(NSDictionary<NSString *, id> *)pageInfo
{
	[self _endPage];
	_bounds = bounds;
	CGContextRef context = [self CGContext];
	CGContextBeginPage(context, &bounds);
	_pageOpen = YES;
	CGContextSaveGState(context);
	CGContextTranslateCTM(context, 0, bounds.size.height);
	CGContextScaleCTM(context, 1, -1);
}

- (void)_endPage
{
	if (!_pageOpen)
		return;
	CGContextRestoreGState([self CGContext]);
	CGContextEndPage([self CGContext]);
	_pageOpen = NO;
}

- (void)setURL:(NSURL *)url forRect:(CGRect)rect
{
	CGPDFContextSetURLForRect([self CGContext], (__bridge CFURLRef)url, rect);
}

- (void)addDestinationWithName:(NSString *)name atPoint:(CGPoint)point
{
	CGPDFContextAddDestinationAtPoint([self CGContext], (__bridge CFStringRef)name, point);
}

- (void)setDestinationWithName:(NSString *)name forRect:(CGRect)rect
{
	CGPDFContextSetDestinationForRect([self CGContext], (__bridge CFStringRef)name, rect);
}

@end

@implementation UIGraphicsPDFRenderer

+ (Class)_formatClass
{
	return [UIGraphicsPDFRendererFormat class];
}

- (NSData *)PDFDataWithActions:(NS_NOESCAPE UIGraphicsPDFDrawingActions)actions
{
	UIGraphicsPDFRendererFormat *format = [self format];
	CGRect bounds = [format bounds];
	/* US Letter when no size was given. */
	if (CGRectIsEmpty(bounds))
		bounds = CGRectMake(0, 0, 612, 792);
	NSMutableData *data = [NSMutableData data];
	CGDataConsumerRef consumer = CGDataConsumerCreateWithCFData((__bridge CFMutableDataRef)data);
	CGContextRef context = CGPDFContextCreate(consumer, &bounds, (__bridge CFDictionaryRef)[format documentInfo]);
	CGDataConsumerRelease(consumer);
	if (context == NULL)
		return data;
	UIGraphicsPDFRendererContext *rendererContext =
		[[UIGraphicsPDFRendererContext alloc] _initWithContext:context format:format];
	UIGraphicsPushContext(context);
	@try {
		if (actions != nil)
			actions(rendererContext);
	} @finally {
		UIGraphicsPopContext();
		[rendererContext _endPage];
		CGPDFContextClose(context);
		CGContextRelease(context);
	}
	return data;
}

- (BOOL)writePDFToURL:(NSURL *)url withActions:(NS_NOESCAPE UIGraphicsPDFDrawingActions)actions error:(NSError **)error
{
	return [[self PDFDataWithActions:actions] writeToURL:url options:NSDataWritingAtomic error:error];
}

@end
