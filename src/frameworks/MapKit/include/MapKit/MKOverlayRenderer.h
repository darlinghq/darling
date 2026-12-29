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

#ifndef _MKOverlayRenderer_H_
#define _MKOverlayRenderer_H_

#import <CoreGraphics/CoreGraphics.h>
#import <MapKit/MKOverlay.h>

// The size of a point of the screen divided by that of a map point.
typedef CGFloat MKZoomScale;

NS_ASSUME_NONNULL_BEGIN

// Draws an overlay. Its points are map points, counted from the top left corner of the overlay.
@interface MKOverlayRenderer : NSObject
{
@private
    id<MKOverlay> _overlay;
    CGFloat _alpha;
}

- (instancetype)initWithOverlay:(id<MKOverlay>)overlay;

@property (nonatomic, readonly) id<MKOverlay> overlay;
@property (nonatomic) CGFloat alpha;

- (CGPoint)pointForMapPoint:(MKMapPoint)mapPoint;
- (MKMapPoint)mapPointForPoint:(CGPoint)point;
- (CGRect)rectForMapRect:(MKMapRect)mapRect;
- (MKMapRect)mapRectForRect:(CGRect)rect;

- (BOOL)canDrawMapRect:(MKMapRect)mapRect zoomScale:(MKZoomScale)zoomScale;
- (void)drawMapRect:(MKMapRect)mapRect zoomScale:(MKZoomScale)zoomScale inContext:(CGContextRef)context;
- (void)setNeedsDisplay;
- (void)setNeedsDisplayInMapRect:(MKMapRect)mapRect;

@end

NS_ASSUME_NONNULL_END

#endif
