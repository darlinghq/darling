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
/* UIGraphicsPDFRenderer and the UIGraphicsBeginPDFContext functions, over
 * CoreGraphics PDF contexts, with UIKit's top-left origin. */
#import "UIKitPrivate.h"

static const CGRect defaultPage = { { 0, 0 }, { 612, 792 } };

@interface UIGraphicsRendererContext (UIKitCorePDF)
- (instancetype)_initWithContext:(CGContextRef)context format:(UIGraphicsRendererFormat *)format;
@end

static void beginPage(CGContextRef context, CGRect bounds, NSDictionary *info)
{
	NSMutableDictionary *pageInfo = [NSMutableDictionary dictionaryWithDictionary:info ?: [NSDictionary dictionary]];
	[pageInfo setObject:[NSData dataWithBytes:&bounds length:sizeof(bounds)] forKey:(__bridge id)kCGPDFContextMediaBox];
	CGPDFContextBeginPage(context, (__bridge CFDictionaryRef)pageInfo);
	CGContextTranslateCTM(context, 0, CGRectGetMaxY(bounds) + bounds.origin.y);
	CGContextScaleCTM(context, 1, -1);
}

static CGContextRef createPDFContext(CFMutableDataRef data, CGRect bounds, NSDictionary *info)
{
	CGDataConsumerRef consumer = CGDataConsumerCreateWithCFData(data);
	CGContextRef context = CGPDFContextCreate(consumer, &bounds, (__bridge CFDictionaryRef)info);
	CGDataConsumerRelease(consumer);
	return context;
}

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

@implementation UIGraphicsPDFRendererContext {
	BOOL _pageOpen;
	CGRect _pageBounds;
}

- (CGRect)pdfContextBounds
{
	return _pageOpen ? _pageBounds : [[self format] bounds];
}

- (void)_endPage
{
	if (_pageOpen)
		CGPDFContextEndPage([self CGContext]);
	_pageOpen = NO;
}

- (void)beginPage
{
	[self beginPageWithBounds:[[self format] bounds] pageInfo:[NSDictionary dictionary]];
}

- (void)beginPageWithBounds:(CGRect)bounds pageInfo:(NSDictionary<NSString *, id> *)pageInfo
{
	[self _endPage];
	beginPage([self CGContext], bounds, pageInfo);
	_pageOpen = YES;
	_pageBounds = bounds;
}

- (void)setURL:(NSURL *)url forRect:(CGRect)rect
{
	CGPDFContextSetURLForRect([self CGContext], (__bridge CFURLRef)url,
	                          CGContextConvertRectToDeviceSpace([self CGContext], rect));
}

- (void)addDestinationWithName:(NSString *)name atPoint:(CGPoint)point
{
	CGPDFContextAddDestinationAtPoint([self CGContext], (__bridge CFStringRef)name,
	                                  CGContextConvertPointToDeviceSpace([self CGContext], point));
}

- (void)setDestinationWithName:(NSString *)name forRect:(CGRect)rect
{
	CGPDFContextSetDestinationForRect([self CGContext], (__bridge CFStringRef)name,
	                                  CGContextConvertRectToDeviceSpace([self CGContext], rect));
}

@end

@implementation UIGraphicsPDFRenderer

+ (Class)_formatClass
{
	return [UIGraphicsPDFRendererFormat class];
}

- (instancetype)initWithBounds:(CGRect)bounds format:(UIGraphicsRendererFormat *)format
{
	return [super initWithBounds:CGRectIsEmpty(bounds) ? defaultPage : bounds format:format];
}

- (NSData *)PDFDataWithActions:(NS_NOESCAPE UIGraphicsPDFDrawingActions)actions
{
	UIGraphicsPDFRendererFormat *format = (id)[self format];
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	CGContextRef context = createPDFContext(data, [format bounds], [format documentInfo]);
	if (context == NULL) {
		CFRelease(data);
		return nil;
	}
	UIGraphicsPDFRendererContext *rendererContext =
		[[UIGraphicsPDFRendererContext alloc] _initWithContext:context format:format];
	UIGraphicsPushContext(context);
	@try {
		if (actions != nil)
			actions(rendererContext);
	} @finally {
		[rendererContext _endPage];
		UIGraphicsPopContext();
	}
	CGPDFContextClose(context);
	CGContextRelease(context);
	return (__bridge_transfer NSData *)data;
}

- (BOOL)writePDFToURL:(NSURL *)url withActions:(NS_NOESCAPE UIGraphicsPDFDrawingActions)actions
                error:(NSError **)error
{
	return [[self PDFDataWithActions:actions] writeToURL:url options:NSDataWritingAtomic error:error];
}

@end

#pragma mark - The function interface

@interface _UIPDFJob : NSObject {
@public
	CGContextRef _context;
	CGRect _defaultBounds;
	CGRect _pageBounds;
	BOOL _pageOpen;
	NSMutableData *_data;
	NSString *_path;
}
@end

@implementation _UIPDFJob
@end

static NSString *const jobKey = @"org.darling.UIKit.pdfJob";

static _UIPDFJob *currentJob(void)
{
	return [[[NSThread currentThread] threadDictionary] objectForKey:jobKey];
}

static BOOL beginJob(NSMutableData *data, NSString *path, CGRect bounds, NSDictionary *info)
{
	_UIPDFJob *job = [[_UIPDFJob alloc] init];
	job->_defaultBounds = CGRectIsEmpty(bounds) ? defaultPage : bounds;
	job->_data = data;
	job->_path = [path copy];
	job->_context = createPDFContext((__bridge CFMutableDataRef)data, job->_defaultBounds, info);
	if (job->_context == NULL)
		return NO;
	[[[NSThread currentThread] threadDictionary] setObject:job forKey:jobKey];
	UIGraphicsPushContext(job->_context);
	return YES;
}

BOOL UIGraphicsBeginPDFContextToFile(NSString *path, CGRect bounds, NSDictionary *documentInfo)
{
	return beginJob([NSMutableData data], path, bounds, documentInfo);
}

void UIGraphicsBeginPDFContextToData(NSMutableData *data, CGRect bounds, NSDictionary *documentInfo)
{
	beginJob(data, nil, bounds, documentInfo);
}

void UIGraphicsBeginPDFPageWithInfo(CGRect bounds, NSDictionary *pageInfo)
{
	_UIPDFJob *job = currentJob();
	if (job == nil)
		return;
	if (job->_pageOpen)
		CGPDFContextEndPage(job->_context);
	job->_pageBounds = bounds;
	beginPage(job->_context, bounds, pageInfo);
	job->_pageOpen = YES;
}

void UIGraphicsBeginPDFPage(void)
{
	_UIPDFJob *job = currentJob();
	if (job != nil)
		UIGraphicsBeginPDFPageWithInfo(job->_defaultBounds, nil);
}

CGRect UIGraphicsGetPDFContextBounds(void)
{
	_UIPDFJob *job = currentJob();
	if (job == nil)
		return CGRectZero;
	return job->_pageOpen ? job->_pageBounds : job->_defaultBounds;
}

void UIGraphicsEndPDFContext(void)
{
	_UIPDFJob *job = currentJob();
	if (job == nil)
		return;
	if (job->_pageOpen)
		CGPDFContextEndPage(job->_context);
	CGPDFContextClose(job->_context);
	UIGraphicsPopContext();
	CGContextRelease(job->_context);
	if (job->_path != nil)
		[job->_data writeToFile:job->_path atomically:YES];
	[[[NSThread currentThread] threadDictionary] removeObjectForKey:jobKey];
}
