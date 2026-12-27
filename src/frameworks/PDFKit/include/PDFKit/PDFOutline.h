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

#import <PDFKit/PDFKitExport.h>
#import <Foundation/Foundation.h>

@class PDFAction, PDFDestination, PDFDocument;

NS_ASSUME_NONNULL_BEGIN

// An item of a document's table of contents, or the invisible root that holds the top items.
// https://developer.apple.com/documentation/pdfkit/pdfoutline
// A parent retains its children. parent and document are weak.
@interface PDFOutline : NSObject
{
@private
    NSMutableArray * _Nullable _children;
    PDFOutline * _Nullable _parent; // weak
    PDFDocument * _Nullable _document; // weak, set on a root only
    NSString * _Nullable _label;
    PDFAction * _Nullable _action;
    BOOL _isOpen;
}

@property (nonatomic, readonly, nullable) PDFDocument *document;
@property (nonatomic, readonly, nullable) PDFOutline *parent;
@property (nonatomic, readonly) NSUInteger numberOfChildren;
@property (nonatomic, readonly) NSUInteger index;
@property (nonatomic, copy, nullable) NSString *label;
@property (nonatomic) BOOL isOpen;
// An outline item has one action. destination is that of a PDFActionGoTo, and setting a
// destination makes such an action.
@property (nonatomic, retain, nullable) PDFDestination *destination;
@property (nonatomic, retain, nullable) PDFAction *action;

- (nullable PDFOutline *)childAtIndex:(NSUInteger)index;
- (void)insertChild:(PDFOutline *)child atIndex:(NSUInteger)index;
- (void)removeFromParent;

@end

NS_ASSUME_NONNULL_END
