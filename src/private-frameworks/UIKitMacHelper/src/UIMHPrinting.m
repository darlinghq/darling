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
/* Printing through NSPrintOperation: a view that stacks the job's pages. */
#import <UIKitMacHelper/UIMHPrinting.h>
#import <AppKit/AppKit.h>

@implementation UIMHPrintSettings
@end

@interface _UIMHPrintView : NSView
@property (nonatomic, strong) id<UIMHPrintSource> source;
@property (nonatomic) UIMHPaper paper;
@property (nonatomic) NSInteger pageCount;
@end

@implementation _UIMHPrintView

- (BOOL)isFlipped
{
	return YES;
}

- (BOOL)knowsPageRange:(NSRangePointer)range
{
	_pageCount = [_source numberOfPagesForPaper:_paper];
	[self setFrameSize:NSMakeSize(_paper.size.width, _paper.size.height * MAX(_pageCount, 1))];
	*range = NSMakeRange(1, (NSUInteger)MAX(_pageCount, 0));
	return YES;
}

- (NSRect)rectForPage:(NSInteger)page
{
	return NSMakeRect(0, (page - 1) * _paper.size.height, _paper.size.width, _paper.size.height);
}

- (void)drawRect:(NSRect)dirty
{
	CGContextRef context = [[NSGraphicsContext currentContext] graphicsPort];
	if (context == NULL || _paper.size.height <= 0)
		return;
	NSInteger first = MAX(0, (NSInteger)floor(NSMinY(dirty) / _paper.size.height));
	NSInteger last = MIN(_pageCount, (NSInteger)ceil(NSMaxY(dirty) / _paper.size.height));
	for (NSInteger page = first; page < last; page++) {
		CGContextSaveGState(context);
		CGContextTranslateCTM(context, 0, page * _paper.size.height);
		CGContextClipToRect(context, CGRectMake(0, 0, _paper.size.width, _paper.size.height));
		[_source drawPageAtIndex:page paper:_paper context:context];
		CGContextRestoreGState(context);
	}
}

@end

static NSPrintInfo *printInfoForOrientation(BOOL landscape)
{
	NSPrintInfo *info = [[NSPrintInfo sharedPrintInfo] copy];
	/* The paper and printing orientation values agree: portrait 0, landscape 1. */
	[info setOrientation:(NSPrintingOrientation)(landscape ? 1 : 0)];
	return info;
}

static UIMHPaper paperFromInfo(NSPrintInfo *info)
{
	UIMHPaper paper;
	paper.size = [info paperSize];
	/* AppKit's page bounds have a bottom-left origin. */
	NSRect printable = [info imageablePageBounds];
	paper.printableRect = CGRectMake(printable.origin.x, paper.size.height - NSMaxY(printable),
	                                 printable.size.width, printable.size.height);
	if (CGRectIsEmpty(paper.printableRect))
		paper.printableRect = CGRectMake(0, 0, paper.size.width, paper.size.height);
	return paper;
}

@implementation UIMHPrinting

+ (UIMHPaper)defaultPaperForLandscape:(BOOL)landscape
{
	return paperFromInfo(printInfoForOrientation(landscape));
}

+ (NSArray<NSString *> *)printerNames
{
	return [NSPrinter printerNames];
}

+ (void)printSource:(id<UIMHPrintSource>)source settings:(UIMHPrintSettings *)settings
         completion:(void (^)(BOOL))completion
{
	NSPrintInfo *info = printInfoForOrientation([settings landscape]);
	if ([settings printerName] != nil) {
		NSPrinter *printer = [NSPrinter printerWithName:[settings printerName]];
		if (printer != nil)
			[info setPrinter:printer];
	}
	if ([settings copies] > 1)
		[[info dictionary] setObject:[NSNumber numberWithInteger:[settings copies]] forKey:NSPrintCopies];
	/* The source draws the whole sheet and applies its own margins. */
	[info setTopMargin:0];
	[info setBottomMargin:0];
	[info setLeftMargin:0];
	[info setRightMargin:0];
	[info setHorizontallyCentered:NO];
	[info setVerticallyCentered:NO];

	_UIMHPrintView *view = [[_UIMHPrintView alloc] initWithFrame:NSZeroRect];
	view.source = source;
	view.paper = paperFromInfo(info);
	NSRange pages;
	[view knowsPageRange:&pages];
	if (pages.length == 0) {
		completion(NO);
		return;
	}
	NSPrintOperation *operation = [NSPrintOperation printOperationWithView:view printInfo:info];
	[operation setShowsPrintPanel:[settings showsPanel]];
	if ([settings jobName] != nil)
		[operation setJobTitle:[settings jobName]];
	completion([operation runOperation]);
}

@end
