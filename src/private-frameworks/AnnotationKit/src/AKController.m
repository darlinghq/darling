/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import "AKInternal.h"

@implementation AKModelController

- (instancetype)init
{
	if ((self = [super init]))
		_pageModelControllers = [[NSArray alloc] init];
	return self;
}

- (void)dealloc
{
	[_pageModelControllers release];
	[super dealloc];
}

- (NSArray *)pageModelControllers
{
	return _pageModelControllers;
}

// Darling's own, for PDFKit: one page model per page. The pages that stay keep theirs.
- (void)_darlingSetPageCount:(NSUInteger)count
{
	if (count == [_pageModelControllers count])
		return;
	NSMutableArray *pages = [NSMutableArray arrayWithCapacity:count];
	for (NSUInteger i = 0; i < count; i++) {
		if (i < [_pageModelControllers count])
			[pages addObject:[_pageModelControllers objectAtIndex:i]];
		else
			[pages addObject:[[[AKPageModelController alloc] init] autorelease]];
	}
	[self willChangeValueForKey:@"pageModelControllers"];
	[_pageModelControllers release];
	_pageModelControllers = [pages copy];
	[self didChangeValueForKey:@"pageModelControllers"];
}

AK_FORWARDS_UNKNOWN_SELECTORS

@end

@interface AKModelController (Darling)
- (void)_darlingSetPageCount:(NSUInteger)count;
@end

@implementation AKController

- (instancetype)init
{
	if ((self = [super init])) {
		_modelController = [[AKModelController alloc] init];
		_toolbarViews = [[NSMutableDictionary alloc] init];
	}
	return self;
}

- (void)dealloc
{
	[_modelController release];
	[_toolbarViews release];
	[_toolbarTarget release];
	objc_storeWeak(&_pdfView, nil);
	[super dealloc];
}

- (AKModelController *)modelController
{
	return _modelController;
}

- (NSUInteger)currentPageIndex
{
	return _currentPageIndex;
}

// Stub: the author is not recorded on the annotations that the markup commands make.
- (void)setAuthor:(NSString *)author
{
	(void)author;
}

// Accepted, no effect: Darling draws no annotations. The name is from an application's message; that it takes a CGFloat,
// as NSScreen's extended dynamic range headroom is one, is a GUESS.
- (void)setAvailableHeadroom:(CGFloat)headroom
{
	(void)headroom;
}

// Stub: Darling gathers no usage statistics.
- (void)beginLogging:(id)log documentType:(NSString *)documentType
{
	(void)log;
	(void)documentType;
}

// Darling's own, for PDFKit.
- (void)_darlingSetPDFView:(id)view
{
	objc_storeWeak(&_pdfView, view);
}

- (void)_darlingSetPageCount:(NSUInteger)count
{
	[_modelController _darlingSetPageCount:count];
}

- (void)_darlingSetCurrentPageIndex:(NSUInteger)index
{
	if (index == _currentPageIndex)
		return;
	[self willChangeValueForKey:@"currentPageIndex"];
	_currentPageIndex = index;
	[self didChangeValueForKey:@"currentPageIndex"];
}

AK_FORWARDS_UNKNOWN_SELECTORS

@end
