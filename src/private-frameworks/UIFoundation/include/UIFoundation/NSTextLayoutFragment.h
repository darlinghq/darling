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
#import <AppKit/NSTextRange.h>

@class NSTextAttachmentViewProvider, NSTextElement, NSTextLayoutManager, NSTextLineFragment;

typedef NS_ENUM(NSInteger, NSTextLayoutFragmentState) {
    NSTextLayoutFragmentStateNone = 0,
    NSTextLayoutFragmentStateEstimatedUsageBounds,
    NSTextLayoutFragmentStateCalculatedUsageBounds,
    NSTextLayoutFragmentStateLayoutAvailable,
};

// One element of the text laid out (public API, macOS 12), written from the public documentation. Here a fragment is one
// paragraph: its lines are NSTextLineFragments, typeset by CoreText for the width of the layout manager's text container.
// layoutFragmentFrame is in the text container's coordinate space (y grows downwards); the line fragments'
// typographicBounds are in the fragment's own space, whose origin is the origin of layoutFragmentFrame.
@interface NSTextLayoutFragment : NSObject {
    NSTextElement *_textElement;
    NSTextRange *_rangeInElement;
    NSTextLayoutManager *_textLayoutManager;
    NSArray *_textLineFragments;
    NSOperationQueue *_layoutQueue;
    CGRect _layoutFragmentFrame;
    CGRect _renderingSurfaceBounds;
    CGFloat _leadingPadding;
    CGFloat _trailingPadding;
    CGFloat _topMargin;
    CGFloat _bottomMargin;
    NSTextLayoutFragmentState _state;
    NSAttributedString *_displayText; // the element's text with the default font where it has none
    NSArray *_textAttachmentViewProviders;
    NSDictionary *_attachmentFrames;
}

// A nil range is the whole element.
- (instancetype) initWithTextElement: (NSTextElement *) textElement range: (NSTextRange *) rangeInElement;

@property(readonly, assign) NSTextLayoutManager *textLayoutManager;
@property(readonly, retain) NSTextElement *textElement;
@property(readonly, retain) NSTextRange *rangeInElement;
// Empty until the fragment is laid out by its layout manager.
@property(readonly, copy) NSArray *textLineFragments;
@property(retain) NSOperationQueue *layoutQueue;
@property(readonly) NSTextLayoutFragmentState state;
@property(readonly) CGRect layoutFragmentFrame;
// The area the fragment draws in, relative to the origin of layoutFragmentFrame.
@property(readonly) CGRect renderingSurfaceBounds;
@property(readonly) CGFloat leadingPadding;
@property(readonly) CGFloat trailingPadding;
@property(readonly) CGFloat topMargin;
@property(readonly) CGFloat bottomMargin;
@property(readonly, copy) NSArray *textAttachmentViewProviders;

- (CGRect) frameForTextAttachmentAtLocation: (id<NSTextLocation>) location;

// Drops the lines; the layout manager lays the fragment out again when it is next asked for.
- (void) invalidateLayout;
// The point is where the fragment's origin goes; the lines hang below it, whichever way the context's y axis points.
- (void) drawAtPoint: (CGPoint) point inContext: (CGContextRef) context;

@end
