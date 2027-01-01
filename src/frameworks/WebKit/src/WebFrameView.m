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

// The frame views of the proxy WebView (see RunnerProtocol/WKRProtocol.h). The WebView draws the page itself, from the
// runner's surface; a frame view and its document view are for what an application asks them for: the size of the
// document, printing, and PDF data. All of it comes from the runner as PDF, which is drawn here, so what is printed
// goes through this process's NSPrintOperation, with its panel and its headers and footers.

#import <WebKit/WebFrameView.h>
#import <WebKit/WebFrame.h>
#import <WebKit/WebView.h>
#import <AppKit/AppKit.h>
#import "WebViewInternal.h"
#import "WKStubForwarding.h"
#include "WKRLegacyWire.h"

@interface WebFrameViewPrivate : NSObject {
@public
    WebFrame *frame;           // not retained: the frame owns its view
    WebHTMLView *documentView;
}
@end

@implementation WebFrameViewPrivate
- (void)dealloc {
    [documentView release];
    [super dealloc];
}
@end

@interface WebHTMLViewPrivate : NSObject {
@public
    WebFrame *frame;           // not retained
    // while printing
    CGPDFDocumentRef pages;
    NSSize pageSize;
}
@end

@implementation WebHTMLViewPrivate
- (void)dealloc {
    CGPDFDocumentRelease(pages);
    [super dealloc];
}
@end

static CGPDFDocumentRef newDocument(NSData *data) {
    CGDataProviderRef provider = data != nil ? CGDataProviderCreateWithCFData((CFDataRef)data) : NULL;
    CGPDFDocumentRef document = provider != NULL ? CGPDFDocumentCreateWithProvider(provider) : NULL;
    CGDataProviderRelease(provider);
    return document;
}

// Draws a page of the document with its top left corner at the point, in a flipped view.
static void drawPage(CGPDFDocumentRef document, size_t number, NSPoint topLeft, NSSize size) {
    CGPDFPageRef page = document != NULL ? CGPDFDocumentGetPage(document, number) : NULL;
    CGContextRef context = (CGContextRef)[[NSGraphicsContext currentContext] graphicsPort];
    CGRect box;
    if (page == NULL || context == NULL) {
        return;
    }
    box = CGPDFPageGetBoxRect(page, kCGPDFMediaBox);
    CGContextSaveGState(context);
    CGContextTranslateCTM(context, topLeft.x, topLeft.y + size.height);
    CGContextScaleCTM(context, 1, -1);
    CGContextTranslateCTM(context, -box.origin.x, -box.origin.y);
    CGContextDrawPDFPage(context, page);
    CGContextRestoreGState(context);
}

@implementation WebHTMLView

- (id)_initWithWebFrame:(WebFrame *)frame {
    self = [super initWithFrame:NSZeroRect];
    if (self != nil) {
        _private = [[WebHTMLViewPrivate alloc] init];
        _private->frame = frame;
    }
    return self;
}

- (void)_detachFromWebFrame {
    _private->frame = nil;
}

- (void)dealloc {
    [_private release];
    [super dealloc];
}

- (BOOL)isFlipped {
    return YES;
}

// The document view is as large as the document.
- (void)_updateSize {
    NSSize size = NSZeroSize;
    [_private->frame _PDFOfKind:WKR_PDF_SIZE rect:NSZeroRect documentSize:&size];
    [self setFrameSize:size];
}

- (NSData *)dataWithPDFInsideRect:(NSRect)rect {
    return [_private->frame _PDFOfKind:WKR_PDF_RECT rect:rect documentSize:NULL];
}

- (void)drawRect:(NSRect)rect {
    CGPDFDocumentRef document;
    if (_private->pages != NULL) {
        // the pages lie one below the other
        size_t count = CGPDFDocumentGetNumberOfPages(_private->pages), number;
        for (number = 1; number <= count; number++) {
            NSRect page = NSMakeRect(0, (number - 1) * _private->pageSize.height, _private->pageSize.width, _private->pageSize.height);
            if (NSIntersectsRect(rect, page)) {
                drawPage(_private->pages, number, page.origin, page.size);
            }
        }
        return;
    }
    document = newDocument([self dataWithPDFInsideRect:rect]);
    drawPage(document, 1, rect.origin, rect.size);
    CGPDFDocumentRelease(document);
}

static float heightFromDelegate(WebView *webView, SEL selector) {
    id delegate = [webView UIDelegate];
    if (![delegate respondsToSelector:selector]) {
        return 0;
    }
    return ((float (*)(id, SEL, id))[delegate methodForSelector:selector])(delegate, selector, webView);
}

static NSString *const kTopMargin = @"WebKitOriginalTopPrintingMargin";
static NSString *const kBottomMargin = @"WebKitOriginalBottomPrintingMargin";

// The header and the footer of the UI delegate are drawn in the margins, which grow by their heights. The original
// margins are kept in the print info, as an operation may ask for its pages more than once.
- (void)_adjustMargins:(NSPrintInfo *)printInfo {
    WebView *webView = [_private->frame webView];
    NSMutableDictionary *dictionary = [printInfo dictionary];
    double scale = [self _scaleOf:printInfo];
    if ([dictionary objectForKey:kTopMargin] == nil) {
        [dictionary setObject:[NSNumber numberWithDouble:[printInfo topMargin]] forKey:kTopMargin];
        [dictionary setObject:[NSNumber numberWithDouble:[printInfo bottomMargin]] forKey:kBottomMargin];
    }
    [printInfo setTopMargin:[[dictionary objectForKey:kTopMargin] doubleValue]
        + heightFromDelegate(webView, @selector(webViewHeaderHeight:)) * scale];
    [printInfo setBottomMargin:[[dictionary objectForKey:kBottomMargin] doubleValue]
        + heightFromDelegate(webView, @selector(webViewFooterHeight:)) * scale];
}

- (double)_scaleOf:(NSPrintInfo *)printInfo {
    double scale = [[[printInfo dictionary] objectForKey:NSPrintScalingFactor] doubleValue];
    return scale > 0 ? scale : 1;
}

// The view divides itself into pages, which AppKit does not scale then. Not public; WebKit's document views have it.
- (CGFloat)_provideTotalScaleFactorForPrintOperation:(NSPrintOperation *)operation {
    return [self _scaleOf:[operation printInfo]];
}

- (BOOL)knowsPageRange:(NSRangePointer)range {
    NSPrintInfo *printInfo = [[NSPrintOperation currentOperation] printInfo];
    NSSize paper = [printInfo paperSize];
    double scale = [self _scaleOf:printInfo];
    NSData *data;

    [self _adjustMargins:printInfo];
    CGPDFDocumentRelease(_private->pages);
    _private->pageSize = NSMakeSize(floor((paper.width - [printInfo leftMargin] - [printInfo rightMargin]) / scale),
                                    floor((paper.height - [printInfo topMargin] - [printInfo bottomMargin]) / scale));
    data = [_private->frame _PDFOfKind:WKR_PDF_PAGES
                                  rect:NSMakeRect(0, 0, _private->pageSize.width, _private->pageSize.height) documentSize:NULL];
    _private->pages = newDocument(data);
    if (_private->pages == NULL) {
        return NO;
    }
    *range = NSMakeRange(1, CGPDFDocumentGetNumberOfPages(_private->pages));
    // -endDocument is not called for an operation that ends before it draws
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(_endPrinting) object:nil];
    [self performSelector:@selector(_endPrinting) withObject:nil afterDelay:0];
    return YES;
}

- (void)_endPrinting {
    CGPDFDocumentRelease(_private->pages);
    _private->pages = NULL;
}

- (NSRect)rectForPage:(NSInteger)page {
    return NSMakeRect(0, (page - 1) * _private->pageSize.height, _private->pageSize.width, _private->pageSize.height);
}

- (void)beginDocument {
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(_endPrinting) object:nil];
    [super beginDocument];
}

- (void)endDocument {
    [super endDocument];
    [self _endPrinting];
}

- (void)_drawWithDelegate:(SEL)selector inRect:(NSRect)rect {
    WebView *webView = [_private->frame webView];
    id delegate = [webView UIDelegate];
    if ([delegate respondsToSelector:selector]) {
        [NSGraphicsContext saveGraphicsState];
        NSRectClip(rect);
        ((void (*)(id, SEL, id, NSRect))[delegate methodForSelector:selector])(delegate, selector, webView, rect);
        [NSGraphicsContext restoreGraphicsState];
    }
}

- (void)drawPageBorderWithSize:(NSSize)borderSize {
    NSPrintInfo *printInfo = [[NSPrintOperation currentOperation] printInfo];
    WebView *webView = [_private->frame webView];
    double scale = [self _scaleOf:printInfo];
    float header = heightFromDelegate(webView, @selector(webViewHeaderHeight:));
    float footer = heightFromDelegate(webView, @selector(webViewFooterHeight:));
    double left = [printInfo leftMargin] / scale;
    double width = ([printInfo paperSize].width - [printInfo leftMargin] - [printInfo rightMargin]) / scale;
    (void)borderSize;
    [self _drawWithDelegate:@selector(webView:drawHeaderInRect:)
                     inRect:NSMakeRect(left, ([printInfo paperSize].height - [printInfo topMargin]) / scale, width, header)];
    [self _drawWithDelegate:@selector(webView:drawFooterInRect:)
                     inRect:NSMakeRect(left, [printInfo bottomMargin] / scale - footer, width, footer)];
}

// WebDocumentView: the runner lays the document out
- (void)setDataSource:(WebDataSource *)dataSource { (void)dataSource; }
- (void)dataSourceUpdated:(WebDataSource *)dataSource { (void)dataSource; }
- (void)setNeedsLayout:(BOOL)flag { (void)flag; }
- (void)viewWillMoveToHostWindow:(NSWindow *)hostWindow { (void)hostWindow; }
- (void)viewDidMoveToHostWindow {}

@end

@implementation WebFrameView

- (id)_initWithWebFrame:(WebFrame *)frame {
    WebView *webView = [frame webView];
    self = [super initWithFrame:(webView != nil && [webView mainFrame] == frame ? [webView bounds] : NSZeroRect)];
    if (self != nil) {
        _private = [[WebFrameViewPrivate alloc] init];
        _private->frame = frame;
    }
    return self;
}

- (void)_detachFromWebFrame {
    _private->frame = nil;
    [_private->documentView _detachFromWebFrame];
}

- (void)dealloc {
    [_private release];
    [super dealloc];
}

- (WebFrame *)webFrame {
    return _private->frame;
}

- (NSView<WebDocumentView> *)documentView {
    if (_private->frame == nil || [_private->frame dataSource] == nil) {
        return nil;
    }
    if (_private->documentView == nil) {
        _private->documentView = [[WebHTMLView alloc] _initWithWebFrame:_private->frame];
    }
    [_private->documentView _updateSize];
    return (NSView<WebDocumentView> *)_private->documentView;
}

- (BOOL)canPrintHeadersAndFooters {
    return [self documentView] != nil;
}

- (NSPrintOperation *)printOperationWithPrintInfo:(NSPrintInfo *)printInfo {
    NSView *documentView = [self documentView];
    return documentView != nil ? [NSPrintOperation printOperationWithView:documentView printInfo:printInfo] : nil;
}

- (BOOL)documentViewShouldHandlePrint {
    return NO;
}

- (void)printDocumentView {
}

- (NSData *)dataWithPDFInsideRect:(NSRect)rect {
    WebView *webView = [_private->frame webView];
    if (webView != nil && [webView mainFrame] == _private->frame) {
        return [webView dataWithPDFInsideRect:rect];
    }
    return [super dataWithPDFInsideRect:rect];
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
