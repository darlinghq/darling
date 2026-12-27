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
#import <AppKit/NSColor.h>
#import <PDFKit/PDFPage.h>

@class PDFDocument, PDFPage;

NS_ASSUME_NONNULL_BEGIN

// Ranges of the text of pages, sorted by page and position; overlapping and touching ones are one.
@interface PDFSelection : NSObject <NSCopying>
{
@private
    PDFDocument * _Nullable _document; // weak reference, see PDFSelection.m
    NSMutableArray * _Nullable _selectionPages;
    NSColor * _Nullable _color;
}

- (instancetype)initWithDocument:(nullable PDFDocument *)document;

@property (nonatomic, readonly) NSArray<PDFPage *> *pages;
// The text of the selection.
@property (nonatomic, readonly, nullable) NSString *string;
// In page space; CGRectZero for a page that is not selected.
- (CGRect)boundsForPage:(PDFPage *)page;

- (void)addSelection:(PDFSelection *)selection;
- (void)addSelections:(NSArray<PDFSelection *> *)selections;
- (NSArray<PDFSelection *> *)selectionsByLine;

- (NSUInteger)numberOfTextRangesOnPage:(PDFPage *)page;
- (NSRange)rangeAtIndex:(NSUInteger)index onPage:(PDFPage *)page;

// The colour of the highlight; without one the system's colours for selected text.
@property (nonatomic, copy, nullable) NSColor *color;
// Into the current graphics context, in page space measured from the origin of the box.
- (void)drawForPage:(PDFPage *)page active:(BOOL)active;
- (void)drawForPage:(PDFPage *)page withBox:(PDFDisplayBox)box active:(BOOL)active;

- (void)extendSelectionAtEnd:(NSInteger)succeed;
- (void)extendSelectionAtStart:(NSInteger)precede;

@end

NS_ASSUME_NONNULL_END
