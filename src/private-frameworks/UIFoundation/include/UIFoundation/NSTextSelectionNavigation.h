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

// TextKit 2 text selection navigation (public API, macOS 12), written from the public documentation.

#import <AppKit/NSTextRange.h>
#import <AppKit/NSTextSelection.h>
#import <CoreGraphics/CGGeometry.h>
#import <Foundation/Foundation.h>

typedef NS_ENUM(NSInteger, NSTextSelectionNavigationDirection) {
    NSTextSelectionNavigationDirectionForward,
    NSTextSelectionNavigationDirectionBackward,
    NSTextSelectionNavigationDirectionRight,
    NSTextSelectionNavigationDirectionLeft,
    NSTextSelectionNavigationDirectionUp,
    NSTextSelectionNavigationDirectionDown,
};

typedef NS_ENUM(NSInteger, NSTextSelectionNavigationDestination) {
    NSTextSelectionNavigationDestinationCharacter,
    NSTextSelectionNavigationDestinationWord,
    NSTextSelectionNavigationDestinationLine,
    NSTextSelectionNavigationDestinationSentence,
    NSTextSelectionNavigationDestinationParagraph,
    NSTextSelectionNavigationDestinationContainer,
    NSTextSelectionNavigationDestinationDocument,
};

typedef NS_OPTIONS(NSUInteger, NSTextSelectionNavigationModifier) {
    NSTextSelectionNavigationModifierExtend = (1 << 0),
    NSTextSelectionNavigationModifierVisual = (1 << 1),
    NSTextSelectionNavigationModifierMultiple = (1 << 2),
};

@protocol NSTextSelectionDataSource;

// The writing direction enum and NSTextSelectionDataSource are declared in NSTextKit2-Private.h.
@interface NSTextSelectionNavigation : NSObject {
    id _dataSource; // weak: objc_storeWeak / objc_loadWeak only
    BOOL _allowsNonContiguousRanges;
    BOOL _rotatesCoordinateSystemForLayoutOrientation;
}
- (instancetype) initWithDataSource: (id<NSTextSelectionDataSource>) dataSource;
@property(readonly) id<NSTextSelectionDataSource> textSelectionDataSource;
@property BOOL allowsNonContiguousRanges;
@property BOOL rotatesCoordinateSystemForLayoutOrientation;
- (void) flushLayoutCache;
- (NSTextSelection *) destinationSelectionForTextSelection: (NSTextSelection *) textSelection
                                                 direction: (NSTextSelectionNavigationDirection) direction
                                               destination: (NSTextSelectionNavigationDestination) destination
                                                 extending: (BOOL) extending
                                                  confined: (BOOL) confined;
- (NSArray *) textSelectionsInteractingAtPoint: (CGPoint) point
                         inContainerAtLocation: (id<NSTextLocation>) containerLocation
                                       anchors: (NSArray *) anchors
                                     modifiers: (NSTextSelectionNavigationModifier) modifiers
                                     selecting: (BOOL) selecting
                                        bounds: (CGRect) bounds;
- (NSTextSelection *) textSelectionForSelectionGranularity: (NSTextSelectionGranularity) granularity
                                    enclosingTextSelection: (NSTextSelection *) textSelection;
- (NSTextSelection *) textSelectionForSelectionGranularity: (NSTextSelectionGranularity) granularity
                                            enclosingPoint: (CGPoint) point
                                     inContainerAtLocation: (id<NSTextLocation>) location;
// The writing direction is an NSTextSelectionNavigationWritingDirection.
- (id<NSTextLocation>) resolvedInsertionLocationForTextSelection: (NSTextSelection *) textSelection
                                                writingDirection: (NSInteger) writingDirection;
- (NSArray *) deletionRangesForTextSelection: (NSTextSelection *) textSelection
                                   direction: (NSTextSelectionNavigationDirection) direction
                                 destination: (NSTextSelectionNavigationDestination) destination
                         allowsDecomposition: (BOOL) allowsDecomposition;
@end
