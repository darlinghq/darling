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

#import "IKDarlingImageCanvas.h"
#import <ImageIO/ImageIO.h>
#include <math.h>

@implementation IKDarlingImageCanvas

- (instancetype)initWithScrollView:(NSScrollView *)scroll
{
    if ((self = [super initWithFrame: NSZeroRect])) {
        _scroll = scroll;
        _zoom = 1;
        _autoresizes = YES;
    }
    return self;
}

- (void)dealloc
{
    CGImageRelease(_image);
    [_imageProperties release];
    [_background release];
    [_toolMode release];
    [_overlays release];
    [super dealloc];
}

- (CGRect)imageBounds
{
    return CGRectMake(0, 0, CGImageGetWidth(_image), CGImageGetHeight(_image));
}

// The size of a rectangle of the image once scaled and rotated.
- (NSSize)extentOfSize:(NSSize)size zoom:(CGFloat)zoom
{
    CGAffineTransform t = CGAffineTransformRotate(CGAffineTransformMakeScale(zoom, zoom), _angle);
    CGRect r = CGRectApplyAffineTransform(CGRectMake(0, 0, size.width, size.height), t);
    // Quarter turns leave rounding noise that must not produce a scroller.
    return NSMakeSize(ceil(r.size.width - 1e-4), ceil(r.size.height - 1e-4));
}

- (CGAffineTransform)imageTransform
{
    NSRect bounds = [self bounds];
    CGRect image = [self imageBounds];
    CGAffineTransform t = CGAffineTransformMakeTranslation(NSMidX(bounds), NSMidY(bounds));
    t = CGAffineTransformScale(t, _zoom, _zoom);
    t = CGAffineTransformRotate(t, _angle);
    t = CGAffineTransformScale(t, _flipHorizontal ? -1 : 1, _flipVertical ? -1 : 1);
    return CGAffineTransformTranslate(t, -image.size.width / 2, -image.size.height / 2);
}

// The zoom at which a part of the image of the given size fills the view. 0 if unknown.
- (CGFloat)zoomFittingSize:(NSSize)size
{
    NSSize available = [_scroll frame].size;
    if (![_scroll autohidesScrollers])
        available = [[_scroll contentView] frame].size;
    NSSize extent = CGRectApplyAffineTransform(CGRectMake(0, 0, size.width, size.height),
        CGAffineTransformMakeRotation(_angle)).size;
    if (available.width <= 0 || available.height <= 0 || extent.width <= 0 || extent.height <= 0)
        return 0;
    return MIN(available.width / extent.width, available.height / extent.height);
}

- (void)scrollClipToOrigin:(NSPoint)origin
{
    NSClipView *clip = [_scroll contentView];
    [clip scrollToPoint: [clip constrainScrollPoint: origin]];
    [_scroll reflectScrolledClipView: clip];
}

// Sizes this view to the zoomed image, at least as large as the visible area.
- (void)tileDocument
{
    NSSize extent = _image ? [self extentOfSize: [self imageBounds].size zoom: _zoom] : NSZeroSize;
    [self setFrameSize: extent];
    // Twice: the first pass decides which scrollers show, the second sizes the clip view.
    [_scroll tile];
    [_scroll tile];
    NSSize visible = [[_scroll contentView] frame].size;
    [self setFrameSize: NSMakeSize(MAX(extent.width, visible.width), MAX(extent.height, visible.height))];
    [_scroll reflectScrolledClipView: [_scroll contentView]];
    [self setNeedsDisplay: YES];
}

- (void)centerCanvasPoint:(NSPoint)point
{
    NSSize visible = [[_scroll contentView] bounds].size;
    [self scrollClipToOrigin: NSMakePoint(point.x - visible.width / 2, point.y - visible.height / 2)];
}

// Follows the size of the host view, keeping the middle of the visible area.
- (void)relayout
{
    NSRect visible = [[_scroll contentView] bounds];
    NSPoint keep = NSZeroPoint;
    if (_image)
        keep = NSIsEmptyRect(visible)
            ? NSMakePoint(CGImageGetWidth(_image) / 2.0, CGImageGetHeight(_image) / 2.0)
            : [self imagePointFromCanvasPoint: NSMakePoint(NSMidX(visible), NSMidY(visible))];
    [_scroll setFrame: [[_scroll superview] bounds]];
    if (_fits && _autoresizes && _image) {
        CGFloat zoom = [self zoomFittingSize: [self imageBounds].size];
        if (zoom > 0)
            _zoom = zoom;
    }
    [self tileDocument];
    if (_image)
        [self centerCanvasPoint: [self canvasPointFromImagePoint: keep]];
}

- (void)setImage:(CGImageRef)image imageProperties:(NSDictionary *)properties
{
    CGImageRetain(image);
    CGImageRelease(_image);
    _image = image;
    [_imageProperties autorelease];
    _imageProperties = [properties copy];
    _fits = _autoresizes;
    [self relayout];
    [self centerCanvasPoint: NSMakePoint(NSMidX([self bounds]), NSMidY([self bounds]))];
}

// GUESS: a URL that cannot be read leaves the view as it is. No EXIF orientation is applied.
- (void)setImageWithURL:(NSURL *)url
{
    CGImageSourceRef source = url ? CGImageSourceCreateWithURL((CFURLRef)url, NULL) : NULL;
    if (!source)
        return;
    CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    if (image) {
        NSDictionary *properties = (NSDictionary *)CGImageSourceCopyPropertiesAtIndex(source, 0, NULL);
        [self setImage: image imageProperties: properties];
        [properties release];
        CGImageRelease(image);
    }
    CFRelease(source);
}

- (CGImageRef)image { return _image; }

- (NSSize)imageSize
{
    return _image ? NSSizeFromCGSize([self imageBounds].size) : NSZeroSize;
}

- (NSDictionary *)imageProperties { return _imageProperties; }
- (CGFloat)zoomFactor { return _zoom; }
- (CGFloat)rotationAngle { return _angle; }

// Applies a zoom and an angle, keeping an image point (by default the one in the middle
// of the visible area) where it was, as far as the scroll range allows.
- (void)changeZoom:(CGFloat)zoom angle:(CGFloat)angle center:(const NSPoint *)imagePoint
{
    NSPoint keep = NSZeroPoint;
    NSRect visible = [[_scroll contentView] bounds];
    if (_image)
        keep = imagePoint ? *imagePoint
            : [self imagePointFromCanvasPoint: NSMakePoint(NSMidX(visible), NSMidY(visible))];
    NSPoint before = [self convertPoint: [self canvasPointFromImagePoint: keep] toView: _scroll];
    _zoom = zoom;
    _angle = angle;
    [self tileDocument];
    NSPoint after = [self convertPoint: [self canvasPointFromImagePoint: keep] toView: _scroll];
    NSPoint origin = [[_scroll contentView] bounds].origin;
    [self scrollClipToOrigin: NSMakePoint(origin.x + after.x - before.x, origin.y + after.y - before.y)];
}

- (void)setZoomFactor:(CGFloat)zoom center:(const NSPoint *)imagePoint
{
    if (!(zoom > 0) || isinf(zoom))
        return;
    _fits = NO;
    [self changeZoom: zoom angle: _angle center: imagePoint];
}

- (void)setRotationAngle:(CGFloat)angle center:(const NSPoint *)imagePoint
{
    if (isfinite(angle))
        [self changeZoom: _zoom angle: angle center: imagePoint];
}

- (void)zoomToFit
{
    _fits = YES;
    CGFloat zoom = _image ? [self zoomFittingSize: [self imageBounds].size] : 0;
    if (zoom > 0)
        _zoom = zoom;
    [self tileDocument];
}

- (void)zoomToImageRect:(NSRect)rect
{
    CGFloat zoom = _image ? [self zoomFittingSize: rect.size] : 0;
    if (zoom <= 0)
        return;
    _fits = NO;
    _zoom = zoom;
    [self tileDocument];
    [self centerCanvasPoint: [self canvasPointFromImagePoint: NSMakePoint(NSMidX(rect), NSMidY(rect))]];
}

- (void)flipHorizontal:(BOOL)horizontal
{
    if (horizontal)
        _flipHorizontal = !_flipHorizontal;
    else
        _flipVertical = !_flipVertical;
    [self setNeedsDisplay: YES];
}

// GUESS: the point becomes the lower left corner of the visible area.
- (void)scrollToImagePoint:(NSPoint)point
{
    if (_image)
        [self scrollClipToOrigin: [self canvasPointFromImagePoint: point]];
}

// GUESS: centers the rectangle.
- (void)scrollToImageRect:(NSRect)rect
{
    if (_image)
        [self centerCanvasPoint: [self canvasPointFromImagePoint: NSMakePoint(NSMidX(rect), NSMidY(rect))]];
}

// Without an image the conversions return their argument.
- (NSPoint)canvasPointFromImagePoint:(NSPoint)point
{
    return _image ? NSPointFromCGPoint(CGPointApplyAffineTransform(NSPointToCGPoint(point),
        [self imageTransform])) : point;
}

- (NSPoint)imagePointFromCanvasPoint:(NSPoint)point
{
    return _image ? NSPointFromCGPoint(CGPointApplyAffineTransform(NSPointToCGPoint(point),
        CGAffineTransformInvert([self imageTransform]))) : point;
}

- (NSRect)canvasRectFromImageRect:(NSRect)rect
{
    return _image ? NSRectFromCGRect(CGRectApplyAffineTransform(NSRectToCGRect(rect),
        [self imageTransform])) : rect;
}

- (NSRect)imageRectFromCanvasRect:(NSRect)rect
{
    return _image ? NSRectFromCGRect(CGRectApplyAffineTransform(NSRectToCGRect(rect),
        CGAffineTransformInvert([self imageTransform]))) : rect;
}

- (void)drawRect:(NSRect)dirtyRect
{
    [(_background ?: [NSColor windowBackgroundColor]) set];
    NSRectFill(dirtyRect);
    if (!_image)
        return;
    CGContextRef context = (CGContextRef)[[NSGraphicsContext currentContext] graphicsPort];
    CGContextSaveGState(context);
    CGContextConcatCTM(context, [self imageTransform]);
    CGContextDrawImage(context, [self imageBounds], _image);
    CGContextRestoreGState(context);
}

@end
