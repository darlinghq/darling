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
#import "PDFNameList.h"

@class PDFAction, PDFDocumentReader;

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
    DarlingPDFNameList _names; // name -> destination object
    BOOL _namesRead;
    // Many entries may share one string object: its URL is made once and shared.
    CFMutableDictionaryRef _urls; // string -> NSURL, NSNull if it makes none
    size_t _textBytes; // of the file's text, how much may still be converted
    NSMutableIndexSet *_unreadablePages;
    BOOL _raised;
}
- (instancetype)initWithDocument:(PDFDocument *)document documentRef:(CGPDFDocumentRef)documentRef;
// The action of a link annotation or an outline item: a GoTo one for /Dest, else what /A says.
// Call without the lock of the document's reader: it asks the document for pages.
- (nullable PDFAction *)actionOfDictionary:(CGPDFDictionaryRef)dictionary;
// Inside that lock: NO once the document has no room left for the text of this string.
- (BOOL)takeTextOfString:(CGPDFStringRef)string;
@end

@interface PDFDocument (PDFKitTargets)
// nil while the document is locked and without a file.
- (nullable DarlingPDFTargetReader *)_targets;
@end
