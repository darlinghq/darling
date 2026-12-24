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
 * UIPrintInteractionController, UIPrinter and the printer picker: jobs run
 * through AppKit printing, as under Mac Catalyst.
 */
#import "UIKitPanelPrivate.h"
#import "PrintKitUIPrivate.h"
#import <UIKitMacHelper/UIMHPanels.h>
#import <UIKitMacHelper/UIMHPrinting.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@interface UIPrintInteractionController () <UIMHPrintSource>
@end

/* The pages of one printing item: an image, or a page of a PDF document. */
static void addItemPages(id item, NSMutableArray *pages)
{
	if ([item isKindOfClass:[UIImage class]]) {
		[pages addObject:item];
		return;
	}
	if ([item isKindOfClass:[NSURL class]])
		item = [NSData dataWithContentsOfURL:item];
	if (![item isKindOfClass:[NSData class]])
		return;
	CGDataProviderRef provider = CGDataProviderCreateWithCFData((__bridge CFDataRef)item);
	CGPDFDocumentRef document = CGPDFDocumentCreateWithProvider(provider);
	CGDataProviderRelease(provider);
	if (document != NULL) {
		for (size_t i = 1; i <= CGPDFDocumentGetNumberOfPages(document); i++)
			[pages addObject:[NSArray arrayWithObjects:(__bridge id)document, [NSNumber numberWithUnsignedLong:i], nil]];
		CGPDFDocumentRelease(document);
	} else {
		UIImage *image = [UIImage imageWithData:item];
		if (image != nil)
			[pages addObject:image];
	}
}

@implementation UIPrintInteractionController {
	UIPrintPageRenderer *_activeRenderer;
	NSArray *_pages;
	UIPrintPaper *_paper;
	BOOL _presented;
	NSUInteger _generation;
}

+ (UIPrintInteractionController *)sharedPrintController
{
	static UIPrintInteractionController *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ shared = [[self alloc] init]; });
	return shared;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_showsNumberOfCopies = YES;
		_showsPageRange = YES;
		_showsPaperOrientation = YES;
	}
	return self;
}

+ (BOOL)isPrintingAvailable { return YES; }

+ (NSSet<NSString *> *)printableUTIs
{
	return [NSSet setWithObjects:@"com.adobe.pdf", @"public.png", @"public.jpeg", @"public.tiff",
	                             @"com.compuserve.gif", @"com.microsoft.bmp", nil];
}

+ (BOOL)canPrintURL:(NSURL *)url
{
	NSString *type = [[UTType typeWithFilenameExtension:[url pathExtension]] identifier];
	return [url isFileURL] && type != nil && [[self printableUTIs] containsObject:type];
}

+ (BOOL)canPrintData:(NSData *)data
{
	NSMutableArray *pages = [NSMutableArray array];
	addItemPages(data, pages);
	return [pages count] > 0;
}

- (UIPrintPaper *)printPaper { return _paper; }

/* The four content properties exclude each other. */
- (void)_clearContent
{
	_printingItem = nil;
	_printingItems = nil;
	_printFormatter = nil;
	_printPageRenderer = nil;
}

- (void)setPrintingItem:(id)item { [self _clearContent]; _printingItem = item; }
- (void)setPrintingItems:(NSArray *)items { [self _clearContent]; _printingItems = [items copy]; }
- (void)setPrintFormatter:(UIPrintFormatter *)formatter { [self _clearContent]; _printFormatter = formatter; }
- (void)setPrintPageRenderer:(UIPrintPageRenderer *)renderer { [self _clearContent]; _printPageRenderer = renderer; }

#pragma mark - UIMHPrintSource

- (NSInteger)numberOfPagesForPaper:(UIMHPaper)paper
{
	CGRect whole = CGRectMake(0, 0, paper.size.width, paper.size.height);
	_paper = [[UIPrintPaper alloc] _initWithSize:paper.size printableRect:paper.printableRect];
	id<UIPrintInteractionControllerDelegate> delegate = _delegate;
	if ([delegate respondsToSelector:@selector(printInteractionController:choosePaper:)])
		[delegate printInteractionController:self choosePaper:[NSArray arrayWithObject:_paper]];
	_activeRenderer = _printPageRenderer;
	if (_activeRenderer == nil && _printFormatter != nil) {
		_activeRenderer = [[UIPrintPageRenderer alloc] init];
		[_activeRenderer addPrintFormatter:_printFormatter startingAtPageAtIndex:0];
	}
	if (_activeRenderer != nil) {
		[_activeRenderer _setPaperRect:whole printableRect:paper.printableRect];
		NSInteger count = [_activeRenderer numberOfPages];
		if (count > 0)
			[_activeRenderer prepareForDrawingPages:NSMakeRange(0, count)];
		return count;
	}
	NSMutableArray *pages = [NSMutableArray array];
	for (id item in _printingItems ?: [NSArray arrayWithObjects:_printingItem, nil])
		addItemPages(item, pages);
	_pages = pages;
	return (NSInteger)[pages count];
}

- (void)drawPageAtIndex:(NSInteger)index paper:(UIMHPaper)paper context:(CGContextRef)context
{
	UIGraphicsPushContext(context);
	if (_activeRenderer != nil) {
		[_activeRenderer drawPageAtIndex:index inRect:paper.printableRect];
	} else if (index < (NSInteger)[_pages count]) {
		id page = [_pages objectAtIndex:index];
		CGRect area = paper.printableRect;
		if ([page isKindOfClass:[UIImage class]]) {
			/* Fitted to the printable area, keeping the proportions. */
			CGSize size = [(UIImage *)page size];
			CGFloat scale = MIN(1, MIN(area.size.width / size.width, area.size.height / size.height));
			[page drawInRect:CGRectMake(CGRectGetMidX(area) - size.width * scale / 2,
			                            CGRectGetMidY(area) - size.height * scale / 2,
			                            size.width * scale, size.height * scale)];
		} else {
			CGPDFDocumentRef document = (__bridge CGPDFDocumentRef)[page objectAtIndex:0];
			CGPDFPageRef pdf = CGPDFDocumentGetPage(document, [[page objectAtIndex:1] unsignedLongValue]);
			CGContextSaveGState(context);
			CGContextTranslateCTM(context, 0, CGRectGetMaxY(area) + area.origin.y);
			CGContextScaleCTM(context, 1, -1);
			CGContextConcatCTM(context, CGPDFPageGetDrawingTransform(pdf, kCGPDFMediaBox, area, 0, true));
			CGContextDrawPDFPage(context, pdf);
			CGContextRestoreGState(context);
		}
	}
	UIGraphicsPopContext();
}

#pragma mark - Running a job

- (void)_runWithPanel:(BOOL)panel printer:(NSString *)printer
    completionHandler:(UIPrintInteractionCompletionHandler)completion
{
	if (_printingItem == nil && _printingItems == nil && _printFormatter == nil && _printPageRenderer == nil) {
		if (completion != nil)
			completion(self, NO, [NSError errorWithDomain:UIPrintErrorDomain code:UIPrintNoContentError userInfo:nil]);
		return;
	}
	NSUInteger generation = ++_generation;
	_presented = YES;
	id<UIPrintInteractionControllerDelegate> delegate = _delegate;
	if (panel && [delegate respondsToSelector:@selector(printInteractionControllerWillPresentPrinterOptions:)])
		[delegate printInteractionControllerWillPresentPrinterOptions:self];
	/* The panel is modal: run it from the run loop, not from the caller. */
	dispatch_async(dispatch_get_main_queue(), ^{
		if (generation != self->_generation)
			return;
		UIMHPrintSettings *settings = [[UIMHPrintSettings alloc] init];
		settings.jobName = self->_printInfo.jobName;
		settings.landscape = self->_printInfo.orientation == UIPrintInfoOrientationLandscape;
		settings.grayscale = self->_printInfo.outputType == UIPrintInfoOutputGrayscale
			|| self->_printInfo.outputType == UIPrintInfoOutputPhotoGrayscale;
		settings.showsPanel = panel;
		settings.printerName = printer;
		if (panel && [delegate respondsToSelector:@selector(printInteractionControllerDidPresentPrinterOptions:)])
			[delegate printInteractionControllerDidPresentPrinterOptions:self];
		if ([delegate respondsToSelector:@selector(printInteractionControllerWillStartJob:)])
			[delegate printInteractionControllerWillStartJob:self];
		[UIMHPrinting printSource:self settings:settings completion:^(BOOL completed) {
			self->_presented = NO;
			self->_activeRenderer = nil;
			self->_pages = nil;
			if ([delegate respondsToSelector:@selector(printInteractionControllerDidFinishJob:)])
				[delegate printInteractionControllerDidFinishJob:self];
			if (panel && [delegate respondsToSelector:@selector(printInteractionControllerDidDismissPrinterOptions:)])
				[delegate printInteractionControllerDidDismissPrinterOptions:self];
			if (completion != nil)
				completion(self, completed, nil);
		}];
	});
}

- (BOOL)presentAnimated:(BOOL)animated completionHandler:(UIPrintInteractionCompletionHandler)completion
{
	[self _runWithPanel:YES printer:nil completionHandler:completion];
	return YES;
}

- (BOOL)presentFromRect:(CGRect)rect inView:(UIView *)view animated:(BOOL)animated
      completionHandler:(UIPrintInteractionCompletionHandler)completion
{
	return [self presentAnimated:animated completionHandler:completion];
}

- (BOOL)presentFromBarButtonItem:(UIBarButtonItem *)item animated:(BOOL)animated
               completionHandler:(UIPrintInteractionCompletionHandler)completion
{
	return [self presentAnimated:animated completionHandler:completion];
}

- (BOOL)printToPrinter:(UIPrinter *)printer completionHandler:(UIPrintInteractionCompletionHandler)completion
{
	[self _runWithPanel:NO printer:printer.displayName completionHandler:completion];
	return YES;
}

/* Withdraws a panel that is not up yet. */
- (void)dismissAnimated:(BOOL)animated
{
	if (_presented) {
		_generation++;
		_presented = NO;
	}
}

@end

@implementation UIPrinter {
	NSString *_displayName;
}

+ (UIPrinter *)printerWithURL:(NSURL *)url
{
	UIPrinter *printer = [[self alloc] init];
	printer->_URL = [url copy];
	printer->_displayName = [[url lastPathComponent] copy];
	return printer;
}

- (NSString *)displayName { return _displayName; }
- (NSString *)displayLocation { return nil; }
- (NSString *)makeAndModel { return nil; }
- (UIPrinterJobTypes)supportedJobTypes { return UIPrinterJobTypeDocument | UIPrinterJobTypePhoto; }
- (BOOL)supportsColor { return YES; }
- (BOOL)supportsDuplex { return NO; }
- (NSSet<NSString *> *)supportedContentTypes { return [UIPrintInteractionController printableUTIs]; }

- (void)contactPrinter:(void (^)(BOOL available))completionHandler
{
	BOOL available = [[UIMHPrinting printerNames] containsObject:_displayName];
	dispatch_async(dispatch_get_main_queue(), ^{ completionHandler(available); });
}

@end

@implementation UIPrinterPickerController {
	NSUInteger _generation;
}

+ (UIPrinterPickerController *)printerPickerControllerWithInitiallySelectedPrinter:(UIPrinter *)printer
{
	UIPrinterPickerController *picker = [[self alloc] init];
	picker->_selectedPrinter = printer;
	return picker;
}

- (BOOL)_presentAt:(CGRect)anchor completionHandler:(UIPrinterPickerCompletionHandler)completion
{
	NSArray<NSString *> *names = [UIMHPrinting printerNames];
	if ([names count] == 0)
		return NO;
	id<UIPrinterPickerControllerDelegate> delegate = _delegate;
	if ([delegate respondsToSelector:@selector(printerPickerControllerWillPresent:)])
		[delegate printerPickerControllerWillPresent:self];
	NSUInteger generation = ++_generation;
	[UIMHPanels showMenuWithTitles:names atRect:anchor completion:^(NSUInteger index) {
		if (generation != self->_generation)
			return;
		BOOL selected = index < [names count];
		if (selected) {
			NSString *name = [[names objectAtIndex:index]
				stringByAddingPercentEscapesUsingEncoding:NSUTF8StringEncoding];
			UIPrinter *printer = [UIPrinter printerWithURL:
				[NSURL URLWithString:[NSString stringWithFormat:@"ipp://localhost/printers/%@", name]]];
			self->_selectedPrinter = printer;
			if ([delegate respondsToSelector:@selector(printerPickerControllerDidSelectPrinter:)])
				[delegate printerPickerControllerDidSelectPrinter:self];
		}
		if ([delegate respondsToSelector:@selector(printerPickerControllerDidDismiss:)])
			[delegate printerPickerControllerDidDismiss:self];
		if (completion != nil)
			completion(self, selected, nil);
	}];
	return YES;
}

- (BOOL)presentAnimated:(BOOL)animated completionHandler:(UIPrinterPickerCompletionHandler)completion
{
	return [self _presentAt:CGRectNull completionHandler:completion];
}

- (BOOL)presentFromRect:(CGRect)rect inView:(UIView *)view animated:(BOOL)animated
      completionHandler:(UIPrinterPickerCompletionHandler)completion
{
	return [self _presentAt:_UIKitAnchorRect(view, rect, nil) completionHandler:completion];
}

- (BOOL)presentFromBarButtonItem:(UIBarButtonItem *)item animated:(BOOL)animated
               completionHandler:(UIPrinterPickerCompletionHandler)completion
{
	return [self _presentAt:_UIKitAnchorRect(nil, CGRectNull, item) completionHandler:completion];
}

- (void)dismissAnimated:(BOOL)animated
{
	_generation++;
}

@end
