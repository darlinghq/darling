/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

#import <PDFKit/PDFDocument.h>
#import <CoreGraphics/CoreGraphics.h>

@class PDFDestination, PDFDocumentReader;

// Marks a dictionary or array of the file as seen; NO if it already was.
static inline BOOL DarlingPDFVisit(CFMutableSetRef seen, const void *object)
{
    if (CFSetContainsValue(seen, object))
        return NO;
    CFSetAddValue(seen, object);
    return YES;
}

// Where the links and outline items of one document lead. The page tree and the name tree are read
// once. Test: tests/src/pdfkit_outline.m, pdfkit_links.m
@interface DarlingPDFTargetReader : NSObject
{
    PDFDocument *_document; // weak: the document keeps this reader
    PDFDocumentReader *_lock;
    CGPDFDocumentRef _documentRef; // kept by _lock
    CGPDFDictionaryRef _catalog;
    CFMutableDictionaryRef _pageNumbers; // page dictionary -> index + 1
    NSMutableDictionary *_names; // name bytes -> NSValue of the destination object
    NSMutableIndexSet *_unreadablePages;
    BOOL _raised;
}
- (instancetype)initWithDocument:(PDFDocument *)document documentRef:(CGPDFDocumentRef)documentRef;
// The destination an object of the file stands for: an array, a dictionary with /D, or a name of one.
// Call without the lock of the document's reader: it asks the document for pages.
- (nullable PDFDestination *)destinationFromObject:(CGPDFObjectRef)object of:(PDFDocument *)document;
@end
