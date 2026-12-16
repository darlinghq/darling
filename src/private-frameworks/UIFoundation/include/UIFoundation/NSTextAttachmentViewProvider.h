/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#include <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>

@class NSTextAttachment, NSTextContainer, NSTextLayoutManager, NSView;
@protocol NSTextLocation;

@interface NSTextAttachmentViewProvider : NSObject {
    id _textAttachment;
    id _textLayoutManager;
    id<NSTextLocation> _location;
    NSView *_view;
    BOOL _tracksTextAttachmentViewBounds;
    BOOL _didLoadView;
}

- (instancetype) initWithTextAttachment: (NSTextAttachment *) textAttachment
                             parentView: (NSView *) parentView
                      textLayoutManager: (NSTextLayoutManager *) textLayoutManager
                               location: (id<NSTextLocation>) location;

@property(readonly, assign) NSTextAttachment *textAttachment;
@property(readonly, assign) NSTextLayoutManager *textLayoutManager;
@property(readonly, retain) id<NSTextLocation> location;
@property(retain) NSView *view;
@property BOOL tracksTextAttachmentViewBounds;

- (void) loadView;

- (CGRect) attachmentBoundsForAttributes: (NSDictionary *) attributes
                                location: (id<NSTextLocation>) location
                           textContainer: (NSTextContainer *) textContainer
                    proposedLineFragment: (CGRect) proposedLineFragment
                                position: (CGPoint) position;

- (void) _setLocation: (id<NSTextLocation>) location;

@end
