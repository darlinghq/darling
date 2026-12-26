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

@class PDFPage, PDFView;

PDFKIT_EXPORT NSString * const PDFThumbnailViewDocumentEditedNotification;

@interface PDFThumbnailView : NSView
{
@private
    PDFView *_pdfView; // weak reference, see PDFThumbnailView.m
    NSColor *_backgroundColor;
    NSSize _thumbnailSize;
    NSInteger _maximumNumberOfColumns;
    BOOL _allowsDragging;
    BOOL _allowsMultipleSelection;
}

@property (nonatomic, assign) PDFView *PDFView;
@property (nonatomic, retain) NSColor *backgroundColor;
@property (nonatomic, readonly) NSArray<PDFPage *> *selectedPages;
@property (nonatomic) NSSize thumbnailSize;
@property (nonatomic) NSInteger maximumNumberOfColumns;
@property (nonatomic) BOOL allowsDragging;
@property (nonatomic) BOOL allowsMultipleSelection;

@end
