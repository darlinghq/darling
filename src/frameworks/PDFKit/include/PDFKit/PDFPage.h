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

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <PDFKit/PDFKitExport.h>

@class NSImage, PDFAnnotation, PDFDocument, PDFDocumentReader, PDFSelection;

typedef NS_ENUM(NSInteger, PDFDisplayBox) {
    kPDFDisplayBoxMediaBox = 0,
    kPDFDisplayBoxCropBox = 1,
    kPDFDisplayBoxBleedBox = 2,
    kPDFDisplayBoxTrimBox = 3,
    kPDFDisplayBoxArtBox = 4,
};

typedef NSString *PDFPageImageInitializationOption;

// Options of -[PDFPage initWithImage:options:] (macOS 13).
PDFKIT_EXPORT PDFPageImageInitializationOption const PDFPageImageInitializationOptionMediaBox;
PDFKIT_EXPORT PDFPageImageInitializationOption const PDFPageImageInitializationOptionRotation;
PDFKIT_EXPORT PDFPageImageInitializationOption const PDFPageImageInitializationOptionUpscaleIfSmaller;
PDFKIT_EXPORT PDFPageImageInitializationOption const PDFPageImageInitializationOptionCompressionQuality;

PDFKIT_EXPORT NSNotificationName const PDFPageAnnotationAddedNotification;
PDFKIT_EXPORT NSNotificationName const PDFPageAnnotationRemovedNotification;
PDFKIT_EXPORT NSNotificationName const PDFPageDrawingCompleteNotification;
PDFKIT_EXPORT NSString * const PDFPageImageProperty_DarkModeRendering;
PDFKIT_EXPORT NSString * const PDFPageImageProperty_DrawAnnotations;
PDFKIT_EXPORT NSString * const PDFPageImageProperty_DrawBookmark;
PDFKIT_EXPORT NSString * const PDFPageImageProperty_WithRotation;

NS_ASSUME_NONNULL_BEGIN

@interface PDFPage : NSObject
{
@private
    CGPDFPageRef _Nullable _pageRef;
    PDFDocument * _Nullable _document; // weak reference, see PDFPage.m
    NSInteger _rotation;
    PDFDocumentReader * _Nullable _reader;
    NSUInteger _pageIndex;
    struct DarlingPDFPageState * _Nullable _darlingState; // see PDFPageAnnotations.m
}

- (instancetype)init;

@property (nonatomic, readonly, nullable) CGPDFPageRef pageRef;
// Weak reference in PDFKit's interface; clears to nil when the document is deallocated.
@property (nonatomic, readonly, nullable) PDFDocument *document;
@property (nonatomic, readonly, nullable) NSString *label;
@property (nonatomic) NSInteger rotation;

// The text of the page in content order; nil for a page of a locked document.
@property (nonatomic, readonly, nullable) NSString *string;
@property (nonatomic, readonly) NSUInteger numberOfCharacters;
// In page space, for one UTF-16 unit of string.
- (CGRect)characterBoundsAtIndex:(NSInteger)index;
// The index of the character at a point in page space, -1 where there is none.
- (NSInteger)characterIndexAtPoint:(CGPoint)point;

- (nullable PDFSelection *)selectionForRange:(NSRange)range;
- (nullable PDFSelection *)selectionForRect:(CGRect)rect;
- (nullable PDFSelection *)selectionForWordAtPoint:(CGPoint)point;
- (nullable PDFSelection *)selectionForLineAtPoint:(CGPoint)point;
- (nullable PDFSelection *)selectionFromPoint:(CGPoint)startPoint toPoint:(CGPoint)endPoint;

- (CGRect)boundsForBox:(PDFDisplayBox)box;
- (void)drawWithBox:(PDFDisplayBox)box toContext:(CGContextRef)context;
// The page on white, as large as fits in size at one pixel per point,
// cut to whole pixels; empty for a size or a box without an area, or where a side is below one pixel.
- (NSImage *)thumbnailOfSize:(NSSize)size forBox:(PDFDisplayBox)box;

@end

// https://developer.apple.com/documentation/pdfkit/pdfpage
@interface PDFPage (Annotations)
// In the order of the file, read on first use.
@property (nonatomic, readonly) NSArray<PDFAnnotation *> *annotations;
@property (nonatomic) BOOL displaysAnnotations;
- (void)addAnnotation:(PDFAnnotation *)annotation;
- (void)removeAnnotation:(PDFAnnotation *)annotation;
// The topmost one that is displayed at a point in page space; not a pop-up.
- (nullable PDFAnnotation *)annotationAtPoint:(CGPoint)point;
@end

NS_ASSUME_NONNULL_END
