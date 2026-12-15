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

#import <UIFoundation/NSTextLayoutManagerFragments.h>
#import <UIFoundation/NSTextViewportLayoutController.h>
#import "NSTextKit2-Private.h"

@implementation NSTextViewportLayoutController

- (instancetype) initWithTextLayoutManager: (NSTextLayoutManager *) textLayoutManager {
    self = [super init];
    if (self != nil)
        _textLayoutManager = textLayoutManager;
    return self;
}

- (void) dealloc {
    [_renderingSurfaceUpdater release];
    [_viewportRange release];
    [super dealloc];
}

- (NSTextLayoutManager *) textLayoutManager {
    return _textLayoutManager;
}

- (id<NSTextViewportLayoutControllerDelegate>) delegate {
    return _delegate;
}

- (void) setDelegate: (id<NSTextViewportLayoutControllerDelegate>) delegate {
    _delegate = delegate;
}

// The delegate's bounds; a change of their top since the offset was set means the client has scrolled by it.
- (CGRect) _delegateBounds {
    CGRect bounds = [_delegate viewportBoundsForTextViewportLayoutController: self];
    if (CGRectGetMinY(bounds) != _offsetBase) {
        _verticalOffset = 0;
        _offsetBase = CGRectGetMinY(bounds);
    }
    return bounds;
}

- (CGRect) viewportBounds {
    CGRect bounds = [self _delegateBounds];
    bounds.origin.y += _verticalOffset;
    return bounds;
}

- (NSTextRange *) viewportRange {
    return _viewportRange;
}

// macOS calls the updater from -layoutViewport (P38); what it passes is not probed yet (P39), so Darling stores it only
// (Darling's choice). A copy of a heap block is the same object, so the getter returns what was set (P38).
- (void) setRenderingSurfaceUpdater: (void (^)(void)) updater {
    void (^copied)(void) = [updater copy];
    [_renderingSurfaceUpdater release];
    _renderingSurfaceUpdater = copied;
}

- (void (^)(void)) renderingSurfaceUpdater {
    return _renderingSurfaceUpdater;
}

- (void) layoutViewport {
    CGRect bounds = [self viewportBounds];
    if ([_delegate respondsToSelector: @selector(textViewportLayoutControllerWillLayout:)])
        [_delegate textViewportLayoutControllerWillLayout: self];

    __block id<NSTextLocation> first = nil, last = nil;
    NSTextLayoutManager *manager = _textLayoutManager;
    NSTextLayoutFragment *start = [manager textLayoutFragmentForPosition: CGPointMake(0, MAX(0, CGRectGetMinY(bounds)))];
    id<NSTextViewportLayoutControllerDelegate> delegate = _delegate;
    [manager enumerateTextLayoutFragmentsFromLocation: [[start rangeInElement] location]
                                              options: NSTextLayoutFragmentEnumerationOptionsEnsuresLayout |
                                                      NSTextLayoutFragmentEnumerationOptionsEnsuresExtraLineFragment
                                           usingBlock: ^BOOL (NSTextLayoutFragment *fragment) {
        CGRect frame = [fragment layoutFragmentFrame];
        if (CGRectGetMinY(frame) - [fragment topMargin] >= CGRectGetMaxY(bounds))
            return NO;
        if (CGRectGetMaxY(frame) + [fragment bottomMargin] <= CGRectGetMinY(bounds))
            return YES;
        if (first == nil)
            first = [[fragment rangeInElement] location];
        last = [[fragment rangeInElement] endLocation];
        [delegate textViewportLayoutController: self configureRenderingSurfaceForTextLayoutFragment: fragment];
        return YES;
    }];

    [_viewportRange release];
    _viewportRange = first != nil ? [[NSTextRange alloc] initWithLocation: first endLocation: last] : nil;
    if ([_delegate respondsToSelector: @selector(textViewportLayoutControllerDidLayout:)])
        [_delegate textViewportLayoutControllerDidLayout: self];
}

- (CGFloat) relocateViewportToTextLocation: (id<NSTextLocation>) textLocation {
    NSTextLayoutFragment *fragment = [_textLayoutManager textLayoutFragmentForLocation: textLocation];
    if (fragment == nil)
        return 0;
    CGFloat top = CGRectGetMinY([self viewportBounds]);
    _verticalOffset = CGRectGetMinY([fragment layoutFragmentFrame]) - _offsetBase;
    return CGRectGetMinY([fragment layoutFragmentFrame]) - top;
}

- (void) adjustViewportByVerticalOffset: (CGFloat) verticalOffset {
    [self _delegateBounds];
    _verticalOffset += verticalOffset;
}

@end

@implementation NSTextLayoutManager (UIFoundationViewport)

- (NSTextViewportLayoutController *) textViewportLayoutController {
    if (TLM_LAYOUT(self)->_viewportLayoutController == nil)
        TLM_LAYOUT(self)->_viewportLayoutController = [[NSTextViewportLayoutController alloc] initWithTextLayoutManager: self];
    return TLM_LAYOUT(self)->_viewportLayoutController;
}

@end
