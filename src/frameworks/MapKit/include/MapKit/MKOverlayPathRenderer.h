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

#ifndef _MKOverlayPathRenderer_H_
#define _MKOverlayPathRenderer_H_

#import <MapKit/MKOverlayRenderer.h>
#import <MapKit/MKPlatformTypes.h>

NS_ASSUME_NONNULL_BEGIN

@interface MKOverlayPathRenderer : MKOverlayRenderer
{
@private
    MKPlatformColor *_fillColor;
    MKPlatformColor *_strokeColor;
    CGFloat _lineWidth;
    CGLineJoin _lineJoin;
    CGLineCap _lineCap;
    CGFloat _miterLimit;
    CGFloat _lineDashPhase;
    NSArray<NSNumber *> *_lineDashPattern;
    CGPathRef _path;
}

@property (strong, nullable) MKPlatformColor *fillColor;
@property (strong, nullable) MKPlatformColor *strokeColor;
// In points of the screen, whatever the zoom.
@property CGFloat lineWidth;
@property CGLineJoin lineJoin;
@property CGLineCap lineCap;
@property CGFloat miterLimit;
@property CGFloat lineDashPhase;
@property (copy, nullable) NSArray<NSNumber *> *lineDashPattern;
// Made by -createPath when it is first asked for.
@property (null_resettable) CGPathRef path;

// For subclasses: sets the path.
- (void)createPath;
- (void)invalidatePath;

- (void)applyStrokePropertiesToContext:(CGContextRef)context atZoomScale:(MKZoomScale)zoomScale;
- (void)applyFillPropertiesToContext:(CGContextRef)context atZoomScale:(MKZoomScale)zoomScale;
- (void)strokePath:(CGPathRef)path inContext:(CGContextRef)context;
- (void)fillPath:(CGPathRef)path inContext:(CGContextRef)context;

@end

NS_ASSUME_NONNULL_END

#endif
