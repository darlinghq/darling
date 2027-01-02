/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <AppKit/AppKit.h>
#import <PDFKit/PDFKitExport.h>
#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFDestination.h>

@class PDFAction, PDFDocumentView, PDFSelection, PDFView, PDFViewLayout;

PDFKIT_EXPORT NSNotificationName const PDFViewDocumentChangedNotification;
PDFKIT_EXPORT NSNotificationName const PDFViewPageChangedNotification;
PDFKIT_EXPORT NSNotificationName const PDFViewSelectionChangedNotification;
PDFKIT_EXPORT NSNotificationName const PDFViewAnnotationHitNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewAnnotationWillHitNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewChangedHistoryNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewCopyPermissionNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewDisplayBoxChangedNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewDisplayModeChangedNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewPrintPermissionNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewScaleChangedNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewVisiblePagesChangedNotification;
PDFKIT_EXPORT NSNotificationName const PDFViewAnnotationsDidChangeNotification;

// How a PDF view lays out the pages of its document.
typedef NS_ENUM(NSInteger, PDFDisplayMode) {
    kPDFDisplaySinglePage = 0,
    kPDFDisplaySinglePageContinuous = 1,
    kPDFDisplayTwoUp = 2,
    kPDFDisplayTwoUpContinuous = 3,
};

// Which way the pages of the continuous display follow each other.
typedef NS_ENUM(NSInteger, PDFDisplayDirection) {
    kPDFDisplayDirectionVertical = 0,
    kPDFDisplayDirectionHorizontal = 1,
};

// What the pointer is over. GUESS: the numeric values; the documentation gives the names only.
typedef NS_OPTIONS(NSInteger, PDFAreaOfInterest) {
    kPDFNoArea = 0,
    kPDFPageArea = 1 << 0,
    kPDFTextArea = 1 << 1,
    kPDFAnnotationArea = 1 << 2,
    kPDFLinkArea = 1 << 3,
    kPDFControlArea = 1 << 4,
    kPDFTextFieldArea = 1 << 5,
    kPDFIconArea = 1 << 6,
    kPDFPopupArea = 1 << 7,
    kPDFImageArea = 1 << 8,
};

@protocol PDFViewDelegate <NSObject>
@optional
- (void)PDFViewWillClickOnLink:(PDFView *)sender withURL:(NSURL *)url;
- (void)PDFViewPerformFind:(PDFView *)sender;
- (void)PDFViewPerformGoToPage:(PDFView *)sender;
- (void)PDFViewPerformPrint:(PDFView *)sender;
- (void)PDFViewOpenPDF:(PDFView *)sender forRemoteGoToAction:(id)action;
@end

@interface PDFView : NSView
{
@private
    PDFDocument *_document;
    PDFPage *_currentPage;
    id<PDFViewDelegate> _delegate; // weak reference, see PDFView.m
    PDFDisplayMode _displayMode;
    PDFDisplayBox _displayBox;
    BOOL _displaysPageBreaks;
    NSEdgeInsets _pageBreakMargins;
    BOOL _displaysAsBook;
    BOOL _autoScales;
    CGFloat _scaleFactor;
    CGFloat _minScaleFactor;
    CGFloat _maxScaleFactor;
    NSColor *_backgroundColor;
    PDFSelection *_currentSelection;
    NSEdgeInsets _documentMargins;
    PDFDocumentView *_documentView;
    // one pointer only: the i386 slice must not grow the class (AGENTS.md, section 14)
    struct DarlingPDFViewState *_darlingState;
    BOOL _invalidatingDocumentView;
    PDFViewLayout *_viewLayout;
    BOOL _enableTileUpdates;
    BOOL _enableSwipeGestures;
    BOOL _allowsDarkAppearanceContent;
    BOOL _formDetectionEnabled;
}

@property (nonatomic, retain) PDFDocument *document;
@property (nonatomic, readonly) NSView *documentView;
@property (nonatomic, readonly) PDFPage *currentPage;
@property (nonatomic, readonly) PDFDestination *currentDestination;
@property (nonatomic, readonly) NSArray<PDFPage *> *visiblePages;
@property (nonatomic, assign) id<PDFViewDelegate> delegate;

@property (nonatomic) PDFDisplayMode displayMode;
@property (nonatomic) PDFDisplayBox displayBox;
@property (nonatomic) PDFDisplayDirection displayDirection;
@property (nonatomic) BOOL displaysPageBreaks;
@property (nonatomic) NSEdgeInsets pageBreakMargins;
@property (nonatomic) BOOL displaysAsBook;
@property (nonatomic) BOOL autoScales;
@property (nonatomic) CGFloat scaleFactor;
@property (nonatomic) CGFloat minScaleFactor;
@property (nonatomic) CGFloat maxScaleFactor;
@property (nonatomic, readonly) CGFloat scaleFactorForSizeToFit;
@property (nonatomic, retain) NSColor *backgroundColor;
@property (nonatomic, retain) PDFSelection *currentSelection;

- (void)goToPage:(PDFPage *)page;
- (void)goToDestination:(PDFDestination *)destination;
- (void)performAction:(PDFAction *)action;
- (void)goToFirstPage:(id)sender;
- (void)goToLastPage:(id)sender;
- (void)goToNextPage:(id)sender;
- (void)goToPreviousPage:(id)sender;
- (BOOL)canGoToFirstPage;
- (BOOL)canGoToLastPage;
- (BOOL)canGoToNextPage;
- (BOOL)canGoToPreviousPage;

- (void)zoomIn:(id)sender;
- (void)zoomOut:(id)sender;
- (BOOL)canZoomIn;
- (BOOL)canZoomOut;

- (void)layoutDocumentView;
- (void)annotationsChangedOnPage:(PDFPage *)page;
- (void)drawPage:(PDFPage *)page toContext:(CGContextRef)context;
- (NSSize)rowSizeForPage:(PDFPage *)page;

- (NSPoint)convertPoint:(NSPoint)point toPage:(PDFPage *)page;
- (NSPoint)convertPoint:(NSPoint)point fromPage:(PDFPage *)page;
- (NSRect)convertRect:(NSRect)rect toPage:(PDFPage *)page;
- (NSRect)convertRect:(NSRect)rect fromPage:(PDFPage *)page;
- (PDFPage *)pageForPoint:(NSPoint)point nearest:(BOOL)nearest;

@end

@interface PDFView (AreaOfInterest)
// Of a point of the view.
- (PDFAreaOfInterest)areaOfInterestForPoint:(NSPoint)point;
- (PDFAreaOfInterest)areaOfInterestForMouse:(NSEvent *)event;
- (void)setCursorForAreaOfInterest:(PDFAreaOfInterest)area;
@end

@interface PDFView (Selection)
// Drawn like the current selection, each with its colour.
@property (nonatomic, copy) NSArray<PDFSelection *> *highlightedSelections;

// Nothing is animated.
- (void)setCurrentSelection:(PDFSelection *)selection animate:(BOOL)animate;
- (void)clearSelection;
- (void)selectAll:(id)sender;
- (void)copy:(id)sender;
- (void)goToSelection:(PDFSelection *)selection;
- (void)scrollSelectionToVisible:(id)sender;
@end

// Private, called by Preview. Test: tests/src/pdfkit_view_preview.m
@interface PDFView (PreviewPrivate)
- (void)setDocument:(PDFDocument *)document waitDuration:(NSTimeInterval)duration;
- (NSEdgeInsets)documentMargins;
- (void)setDocumentMargins:(NSEdgeInsets)margins;
- (CGFloat)autoScaleFactorForPageWithSize:(NSSize)size;
- (PDFViewLayout *)PDFLayout;
- (void)setEnableTileUpdates:(BOOL)flag;
- (void)enableSwipeGestures:(BOOL)flag;
- (void)setAllowsDarkAppearanceContent:(BOOL)flag;
- (void)setFormDetectionEnabled:(BOOL)flag;
@end
