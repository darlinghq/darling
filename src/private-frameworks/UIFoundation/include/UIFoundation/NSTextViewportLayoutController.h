/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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
#import <AppKit/NSTextLayoutManager.h>
#import <UIFoundation/NSTextLayoutFragment.h>

@class NSTextViewportLayoutController;

// The viewport layout of TextKit 2 (public API, macOS 12), written from the public documentation: the controller lays out and
// reports the layout fragments that intersect a viewport (the visible part of the text container) and nothing else, so a
// view of a long text pays for what it shows.

@protocol NSTextViewportLayoutControllerDelegate <NSObject>
// The visible rectangle, in the text container's coordinate space.
- (CGRect) viewportBoundsForTextViewportLayoutController: (NSTextViewportLayoutController *) textViewportLayoutController;
// Called for each layout fragment that intersects the viewport, in order, once it is laid out: place or update its view.
- (void) textViewportLayoutController: (NSTextViewportLayoutController *) textViewportLayoutController
        configureRenderingSurfaceForTextLayoutFragment: (NSTextLayoutFragment *) textLayoutFragment;
@optional
- (void) textViewportLayoutControllerWillLayout: (NSTextViewportLayoutController *) textViewportLayoutController;
- (void) textViewportLayoutControllerDidLayout: (NSTextViewportLayoutController *) textViewportLayoutController;
@end

@interface NSTextViewportLayoutController : NSObject {
    NSTextLayoutManager *_textLayoutManager;
    id<NSTextViewportLayoutControllerDelegate> _delegate;
    NSTextRange *_viewportRange;
    CGFloat _verticalOffset;
    CGFloat _offsetBase; // the delegate's viewport top when the offset was set
    void (^_renderingSurfaceUpdater)(void);
}

- (instancetype) initWithTextLayoutManager: (NSTextLayoutManager *) textLayoutManager;

@property(readonly, assign) NSTextLayoutManager *textLayoutManager;
@property(assign) id<NSTextViewportLayoutControllerDelegate> delegate;
// The delegate's viewport bounds, moved by relocation and adjustment until the delegate's own bounds change (the client has
// then applied the move by scrolling, so it is not applied twice).
@property(readonly) CGRect viewportBounds;
// The text of the fragments the last layoutViewport reported; nil before any.
@property(readonly, retain) NSTextRange *viewportRange;

// The block macOS calls from -layoutViewport (black-box probe P38). Darling only keeps it, a copy as with any block property.
@property(copy) void (^renderingSurfaceUpdater)(void);

// Reports the fragments that intersect the viewport: willLayout, the configure call for each fragment, didLayout.
- (void) layoutViewport;
// Moves the viewport so that the fragment holding the location starts at its top. Returns how far the top moved, which is
// what the caller scrolls by; the next layoutViewport lays out the new viewport, whether the caller has scrolled yet or not.
- (CGFloat) relocateViewportToTextLocation: (id<NSTextLocation>) textLocation;
// Moves the viewport down by the offset (up when negative).
- (void) adjustViewportByVerticalOffset: (CGFloat) verticalOffset;

@end

@interface NSTextLayoutManager (UIFoundationViewport)
// The layout manager's viewport layout controller, made on first use. Layout fragments above the viewport are laid out too (the
// text above has to be measured to know where the viewport is), the ones below it are not.
@property(readonly, retain) NSTextViewportLayoutController *textViewportLayoutController;
@end
