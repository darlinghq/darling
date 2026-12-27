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

#import <MapKit/MKAnnotationView.h>
#import <MapKit/MKMapView.h>
#import <MapKit/MKMultiPoint.h>
#import <MapKit/MKOverlayRenderer.h>

@interface MKAnnotationView (DarlingInternal)
- (void)_darlingNeedsDisplay;
- (void)_darlingPlaceAgain;
// The map draws what is outside of the view, such as a title.
- (void)_darlingRedrawMap;
@end

@interface MKMapView (DarlingInternal)
- (void)_darlingPlaceAnnotationView:(MKAnnotationView *)view;
- (void)_darlingRedraw;
@end

// Sent when a renderer wants its overlay drawn again. The object is the renderer.
static NSString * const DarlingMKRendererNeedsDisplay = @"DarlingMKRendererNeedsDisplay";

static inline void DarlingMKAddPoints(CGMutablePathRef path, MKOverlayRenderer *renderer, MKMultiPoint *shape)
{
    MKMapPoint *points = [shape points];
    for (NSUInteger i = 0; i < shape.pointCount; i++)
    {
        CGPoint point = [renderer pointForMapPoint:points[i]];
        if (i == 0)
            CGPathMoveToPoint(path, NULL, point.x, point.y);
        else
            CGPathAddLineToPoint(path, NULL, point.x, point.y);
    }
}
