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

#import <AppKit/AppKit.h>
#import <ImageKit/IKImageView2ScrollView.h>

@class CALayer, IKDarlingImageCanvas;

// Not documented by Apple. GUESS: an NSView with the API of IKImageView whose _scrollView,
// which subclasses in applications use, is the scroll view that shows the image.
@interface IKImageView2 : NSView {
    IKImageView2ScrollView *_scrollView;
    IKDarlingImageCanvas *_canvas;
    BOOL _loadsSynchronously;
}
#include <ImageKit/IKImageViewAPI.h>

// INFERRED: signatures, types and behaviour below come from the selector names and from how
// Preview calls them.
- (void)setImageURL:(NSURL *)url imageAtIndex:(NSUInteger)index
    withDisplayProperties:(NSDictionary *)properties;
- (NSScrollView *)scrollView;
- (NSRect)imageRectInView;
- (NSPoint)convertPointToImage:(NSPoint)viewPoint;
- (CGFloat)minZoomFactor;
- (void)setMinZoomFactor:(CGFloat)zoomFactor;
- (CGFloat)maxZoomFactor;
- (void)setMaxZoomFactor:(CGFloat)zoomFactor;
- (CGFloat)zoomToFitScaleFactor;
- (BOOL)stickyZoomToFit;
- (void)setStickyZoomToFit:(BOOL)flag;
- (void)setZoomFactor:(CGFloat)zoomFactor centeredAtImagePoint:(NSPoint)point
    animate:(BOOL)animate stickyFit:(BOOL)stickyFit;
- (BOOL)isAnimatingTransform;
- (BOOL)loadsSynchronously;
- (void)setLoadsSynchronously:(BOOL)flag;
@end
