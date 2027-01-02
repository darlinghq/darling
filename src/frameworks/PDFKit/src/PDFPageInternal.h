/*
 This file is part of Darling.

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

#import <PDFKit/PDFPage.h>

@class PDFDocument, PDFPageText;

// One for each CGPDFDocument, kept by the PDFDocument and its pages. Onyx2D fills its tables while it
// reads, so every read through CoreGraphics is inside @synchronized of this object.
@interface PDFDocumentReader : NSObject
{
@public
    CGPDFDocumentRef _documentRef;
    NSCache *_pageTexts; // by page index; read again when evicted
    id _find;            // the search under way, see PDFDocumentFind.m
    BOOL _outlineChanged;
    // Of the annotations of all pages, what has been read so far, see PDFPageAnnotations.m.
    NSUInteger _annotationsRead, _annotationValuesRead, _annotationBytesRead;
    unsigned _limitsLogged;
}
- (instancetype)initWithDocumentRef:(nullable CGPDFDocumentRef)documentRef;
@end

// What PDFPage keeps besides what its header declares.
struct DarlingPDFPageState {
    NSArray *annotations; // read on first use
    NSArray *read;        // as first read, for saving
    BOOL hidesAnnotations;
};

// From the space of a box of this unrotated size, its origin at zero, to the page turned by rotation.
static inline CGAffineTransform DarlingPDFPageTurn(NSInteger rotation, CGSize size)
{
    switch (rotation) {
        case 90:  return CGAffineTransformMake(0, -1, 1, 0, 0, size.width);
        case 180: return CGAffineTransformMake(-1, 0, 0, -1, size.width, size.height);
        case 270: return CGAffineTransformMake(0, 1, -1, 0, size.height, 0);
        default:  return CGAffineTransformIdentity;
    }
}

@interface PDFDocument (PDFKitInternal)
- (PDFDocumentReader *)_reader;
// The information dictionary of the file, as documentAttributes first gives it.
- (NSDictionary *)_darlingFileAttributes;
// Whether an action of the table of contents was changed where it is.
- (BOOL)_darlingOutlineActionChanged;
// Adds a selection for each match on the page, in the order of the text.
- (void)_addMatchesOfString:(NSString *)string options:(NSStringCompareOptions)options
                     onPage:(PDFPage *)page to:(NSMutableArray *)found;
@end

@interface PDFPage (PDFKitInternal)
- (nullable instancetype)_initWithCGPDFPage:(CGPDFPageRef)pageRef document:(nullable PDFDocument *)document;
- (void)_setDocument:(nullable PDFDocument *)document;
// Without a page, or in a locked document, nothing can be read.
- (BOOL)_isUnreadable;
// Whether the rotation is another one than the file gives.
- (BOOL)_darlingIsTurned;
// The place of the page in its document, NSNotFound without one.
- (NSUInteger)_pageIndex;
- (void)_setPageIndex:(NSUInteger)index;
- (nullable PDFPageText *)_pageText;
// Over the drawn page, into a box of this unrotated size.
- (void)_drawAnnotationsWithBox:(PDFDisplayBox)box size:(CGSize)size context:(CGContextRef)context;
// Of the characters fully inside the rectangle, the one closest to its upper left corner, or with
// atEnd to its lower right corner; lines come first. NSNotFound when there is none.
- (NSUInteger)_characterIndexInRect:(CGRect)rect atEnd:(BOOL)atEnd;
// The first character from the point on, or with atEnd the last one up to it, in the order of the text.
- (NSUInteger)_characterIndexFromPoint:(CGPoint)point atEnd:(BOOL)atEnd;
@end
