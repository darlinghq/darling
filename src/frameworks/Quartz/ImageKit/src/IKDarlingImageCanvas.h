/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

// The document view of the scroll view inside IKImageView and IKImageView2: it holds the
// state of the documented IKImageView API and draws the image with Core Graphics.
//
// Apple's documentation gives the names and signatures. Everything else here is a GUESS:
// image coordinates are stored pixels with the origin at the lower left, a zoom factor is view
// points per pixel, angles are radians (counter-clockwise), flips apply to the image
// before its rotation, and centerPoint: names an image point to keep in place. The rectangle
// conversions give the bounding box, which at an oblique angle is larger than the rectangle.
@interface IKDarlingImageCanvas : NSView {
    CGImageRef _image;
    NSDictionary *_imageProperties;
    NSScrollView *_scroll; // not retained: it retains this view
    CGFloat _zoom;
    CGFloat _angle;
    BOOL _flipHorizontal;
    BOOL _flipVertical;
@public
    BOOL _fits; // fit again when the host view is resized
    CGFloat _minimumZoom;
    CGFloat _maximumZoom;
    BOOL _autoresizes;
    BOOL _supportsDragAndDrop;
    BOOL _editable;
    BOOL _doubleClickOpensPanel;
    NSColor *_background;
    NSString *_toolMode;
    id _delegate; // not retained
    NSMutableDictionary *_overlays; // stored, not drawn
}
- (instancetype)initWithScrollView:(NSScrollView *)scroll;
- (void)relayout;
- (void)setImage:(CGImageRef)image imageProperties:(NSDictionary *)properties;
- (void)setImageWithURL:(NSURL *)url;
// NO, and nothing changes, if the file has no such image.
- (BOOL)setImageWithURL:(NSURL *)url index:(NSUInteger)index;
- (CGImageRef)image;
// As shown: the sides are swapped by an EXIF orientation with a quarter turn.
- (NSSize)imageSize;
// Of the stored pixels, which image coordinates count.
- (NSSize)pixelSize;
- (NSDictionary *)imageProperties;
- (CGFloat)zoomFactor;
// Both do nothing with a nil center.
- (void)setZoomFactor:(CGFloat)zoom center:(const NSPoint *)imagePoint;
// Sets the zoom, if it is one, and puts the image point in the middle of the view.
- (void)setZoomFactor:(CGFloat)zoom middle:(NSPoint)imagePoint;
- (void)setRotationAngle:(CGFloat)angle center:(const NSPoint *)imagePoint;
- (CGFloat)rotationAngle;
- (void)zoomToFit;
- (CGFloat)fittingZoom;
// 0 or less stands for the default limit; NaN and infinity are refused.
- (void)setMinimumZoom:(CGFloat)minimum maximumZoom:(CGFloat)maximum;
- (void)zoomToImageRect:(NSRect)rect;
- (void)flipHorizontal:(BOOL)horizontal;
- (void)scrollToImagePoint:(NSPoint)point;
- (void)scrollToImageRect:(NSRect)rect;
- (NSPoint)canvasPointFromImagePoint:(NSPoint)point;
- (NSPoint)imagePointFromCanvasPoint:(NSPoint)point;
- (NSRect)canvasRectFromImageRect:(NSRect)rect;
- (NSRect)imageRectFromCanvasRect:(NSRect)rect;
@end
