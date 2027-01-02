/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <ImageKit/ImageKit.h>
#import <ImageKit/IKImageView2.h>
#import <darling-stub-forwarding.h>
#import "IKDarlingImageCanvas.h"
#include <math.h>

@implementation IKImageView2

- (void)ik_setUp
{
    _scrollView = [[IKImageView2ScrollView alloc] initWithFrame: [self bounds]];
    [_scrollView setDrawsBackground: NO];
    // GUESS: no scrollers until asked for; those that show hide when there is nothing to scroll.
    [_scrollView setAutohidesScrollers: YES];
    _canvas = [[IKDarlingImageCanvas alloc] initWithScrollView: _scrollView];
    [_scrollView setDocumentView: _canvas];
    // Below any subviews an archive brought, so that they stay in front of the image.
    [self addSubview: _scrollView positioned: NSWindowBelow relativeTo: nil];
    [_canvas relayout];
}

#include "IKImageViewMethods.inc"

// An image point in the middle of the view, as far as the scroll range allows.
- (void)ik_centerImagePoint:(NSPoint)point
{
    [_canvas scrollToImageRect: NSMakeRect(point.x, point.y, 0, 0)];
}

- (void)ik_setSticky:(BOOL)flag
{
    if (flag) {
        _canvas->_autoresizes = YES;
        [_canvas zoomToFit];
    } else {
        _canvas->_fits = NO;
    }
}

- (void)setImageURL:(NSURL *)url imageAtIndex:(NSUInteger)index
    withDisplayProperties:(NSDictionary *)properties
{
    if (![_canvas setImageWithURL: url index: index])
        return;
    CGFloat zoom = [[properties objectForKey: kIKInitialZoomFactor] doubleValue];
    NSNumber *sticky = [properties objectForKey: kIKKeepZoomToFitSticky];
    BOOL fit = [[properties objectForKey: kIKZoomToFitOnStart] boolValue];
    NSValue *center = [properties objectForKey: kIKInitialCenter];
    NSSize size = [_canvas pixelSize];
    // Preview sends a huge point when it has no center.
    BOOL centered = center && NSPointInRect([center pointValue], NSMakeRect(0, 0, size.width, size.height));
    if (fit)
        [_canvas zoomToFit];
    else if (zoom > 0 && centered)
        [_canvas setZoomFactor: zoom middle: [center pointValue]];
    else if (zoom > 0)
        [_canvas setZoomFactor: zoom center: NULL];
    // A fit asked for on a view without a size waits for its layout, so the view stays sticky until a zoom is set.
    if (sticky && (fit ? [sticky boolValue] || !NSIsEmptyRect([self bounds]) : ![sticky boolValue]))
        [self ik_setSticky: [sticky boolValue]];
    if (centered && !_canvas->_fits)
        [self ik_centerImagePoint: [center pointValue]];
    [[NSNotificationCenter defaultCenter]
        postNotificationName: IKImageCompletedInitialLoadingNotification object: self];
}

- (NSScrollView *)scrollView { return _scrollView; }

- (NSRect)imageRectInView
{
    NSSize size = [_canvas pixelSize];
    return [self image] ? [self convertImageRectToViewRect: NSMakeRect(0, 0, size.width, size.height)]
        : NSZeroRect;
}

- (NSPoint)convertPointToImage:(NSPoint)viewPoint
{
    return [self convertViewPointToImagePoint: viewPoint];
}

- (CGFloat)minZoomFactor { return _canvas->_minimumZoom; }
- (CGFloat)maxZoomFactor { return _canvas->_maximumZoom; }

- (void)setMinZoomFactor:(CGFloat)zoomFactor
{
    [_canvas setMinimumZoom: zoomFactor maximumZoom: _canvas->_maximumZoom];
}

- (void)setMaxZoomFactor:(CGFloat)zoomFactor
{
    [_canvas setMinimumZoom: _canvas->_minimumZoom maximumZoom: zoomFactor];
}

- (CGFloat)zoomToFitScaleFactor { return [_canvas fittingZoom]; }
- (BOOL)stickyZoomToFit { return _canvas->_fits && _canvas->_autoresizes; }

- (void)setStickyZoomToFit:(BOOL)flag { [self ik_setSticky: flag]; }

// Not through the simpler setters: a subclass may override -setZoomFactor: to call this method.
- (void)setZoomFactor:(CGFloat)zoomFactor centeredAtImagePoint:(NSPoint)point
    animate:(BOOL)animate stickyFit:(BOOL)stickyFit
{
    if (stickyFit) {
        [self ik_setSticky: YES];
    } else {
        [_canvas setZoomFactor: zoomFactor middle: point];
    }
}

- (BOOL)isAnimatingTransform { return NO; }
// Stored only: loading is always synchronous.
- (BOOL)loadsSynchronously { return _loadsSynchronously; }
- (void)setLoadsSynchronously:(BOOL)flag { _loadsSynchronously = flag; }

@end
