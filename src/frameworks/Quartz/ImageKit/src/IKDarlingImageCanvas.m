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

// GUESS: the range of zoom factors, so that the document view keeps a finite size.
static const CGFloat IKDarlingMinimumZoom = 0.0001;
static const CGFloat IKDarlingMaximumZoom = 100;

@implementation IKDarlingImageCanvas

- (CGFloat)limitZoom:(CGFloat)zoom
{
    return MIN(MAX(zoom, _minimumZoom), _maximumZoom);
}

// Every change of the zoom factor goes through here: it is limited, and what is not a positive
// finite number is refused. Callers tell the observers of the host view, before and once the
// layout has followed: an observer may convert points. They tell them only of a real change, so
// that an observer may set the zoom too.
- (BOOL)takeZoom:(CGFloat)zoom
{
    if (!isfinite(zoom) || zoom <= 0)
        return NO;
    _zoom = [self limitZoom: zoom];
    return YES;
}

- (BOOL)willChangeZoomTo:(CGFloat)zoom
{
    if (!isfinite(zoom) || zoom <= 0 || [self limitZoom: zoom] == _zoom)
        return NO;
    [[_scroll superview] willChangeValueForKey: @"zoomFactor"];
    return YES;
}

- (void)didChangeZoom { [[_scroll superview] didChangeValueForKey: @"zoomFactor"]; }

- (instancetype)initWithScrollView:(NSScrollView *)scroll
{
    if ((self = [super initWithFrame: NSZeroRect])) {
        _scroll = scroll;
        _zoom = 1;
        _minimumZoom = IKDarlingMinimumZoom;
        _maximumZoom = IKDarlingMaximumZoom;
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

// From the stored pixels to the picture as the EXIF orientation in its properties says to show it.
// Image coordinates stay those of the stored pixels, as in IKImageView on macOS 26.7.3.
- (CGAffineTransform)orientation
{
    static const signed char m[8][4] = {
        {1, 0, 0, 1}, {-1, 0, 0, 1}, {-1, 0, 0, -1}, {1, 0, 0, -1},
        {0, -1, -1, 0}, {0, -1, 1, 0}, {0, 1, 1, 0}, {0, 1, -1, 0}
    };
    NSInteger value = [[_imageProperties objectForKey: (id)kCGImagePropertyOrientation] integerValue];
    const signed char *o = m[value >= 1 && value <= 8 ? value - 1 : 0];
    return CGAffineTransformMake(o[0], o[1], o[2], o[3], 0, 0);
}

- (NSSize)pixelSize
{
    return _image ? NSSizeFromCGSize([self imageBounds].size) : NSZeroSize;
}

// The size of a rectangle of the image once scaled and rotated.
- (NSSize)extentOfSize:(NSSize)size zoom:(CGFloat)zoom
{
    CGAffineTransform t = CGAffineTransformConcat([self orientation],
        CGAffineTransformRotate(CGAffineTransformMakeScale(zoom, zoom), _angle));
    CGRect r = CGRectApplyAffineTransform(CGRectMake(0, 0, size.width, size.height), t);
    // Not rounded up: a fitted image must not get larger than a view of fractional size.
    // Rounding noise of quarter turns must not produce a scroller either.
    return NSMakeSize(MAX(r.size.width - 1e-4, 0), MAX(r.size.height - 1e-4, 0));
}

- (CGAffineTransform)imageTransform
{
    NSRect bounds = [self bounds];
    CGRect image = [self imageBounds];
    CGAffineTransform t = CGAffineTransformMakeTranslation(NSMidX(bounds), NSMidY(bounds));
    t = CGAffineTransformScale(t, _zoom, _zoom);
    t = CGAffineTransformRotate(t, _angle);
    t = CGAffineTransformScale(t, _flipHorizontal ? -1 : 1, _flipVertical ? -1 : 1);
    t = CGAffineTransformConcat([self orientation], t);
    return CGAffineTransformTranslate(t, -image.size.width / 2, -image.size.height / 2);
}

// The zoom at which a part of the image of the given size fills the view. 0 if unknown.
- (CGFloat)zoomFittingSize:(NSSize)size
{
    NSSize available = [_scroll frame].size;
    if (![_scroll autohidesScrollers])
        available = [[_scroll contentView] frame].size;
    NSSize extent = CGRectApplyAffineTransform(CGRectMake(0, 0, size.width, size.height),
        CGAffineTransformConcat([self orientation], CGAffineTransformMakeRotation(_angle))).size;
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

- (void)centerPicture
{
    [self centerCanvasPoint: NSMakePoint(NSMidX([self bounds]), NSMidY([self bounds]))];
}

// Follows the size of the host view, keeping the middle of the visible area, or showing the middle of a new picture.
- (void)relayout { [self relayoutCentered: NO]; }

- (void)relayoutCentered:(BOOL)centered
{
    NSRect visible = [[_scroll contentView] bounds];
    NSPoint keep = NSZeroPoint;
    if (_image)
        keep = NSIsEmptyRect(visible)
            ? NSMakePoint(CGImageGetWidth(_image) / 2.0, CGImageGetHeight(_image) / 2.0)
            : [self imagePointFromCanvasPoint: NSMakePoint(NSMidX(visible), NSMidY(visible))];
    [_scroll setFrame: [[_scroll superview] bounds]];
    BOOL changes = NO;
    if (_fits && _autoresizes && _image) {
        CGFloat zoom = [self zoomFittingSize: [self imageBounds].size];
        changes = [self willChangeZoomTo: zoom];
        [self takeZoom: zoom];
    }
    [self tileDocument];
    if (centered)
        [self centerPicture];
    else if (_image)
        [self centerCanvasPoint: [self canvasPointFromImagePoint: keep]];
    if (changes)
        [self didChangeZoom];
}

- (void)setImage:(CGImageRef)image imageProperties:(NSDictionary *)properties
{
    CGImageRetain(image);
    CGImageRelease(_image);
    _image = image;
    [_imageProperties autorelease];
    _imageProperties = [properties copy];
    _fits = _autoresizes;
    [self relayoutCentered: YES];
}

// GUESS: a URL that cannot be read leaves the view as it is.
- (void)setImageWithURL:(NSURL *)url
{
    [self setImageWithURL: url index: 0];
}

- (BOOL)setImageWithURL:(NSURL *)url index:(NSUInteger)index
{
    CGImageSourceRef source = url ? CGImageSourceCreateWithURL((CFURLRef)url, NULL) : NULL;
    if (!source)
        return NO;
    CGImageRef image = index < CGImageSourceGetCount(source)
        ? CGImageSourceCreateImageAtIndex(source, index, NULL) : NULL;
    BOOL loaded = image != NULL;
    if (image) {
        NSDictionary *properties = (NSDictionary *)CGImageSourceCopyPropertiesAtIndex(source, index, NULL);
        [self setImage: image imageProperties: properties];
        [properties release];
        CGImageRelease(image);
    }
    CFRelease(source);
    return loaded;
}

- (CGImageRef)image { return _image; }

- (NSSize)imageSize
{
    NSSize size = [self pixelSize];
    // A quarter turn swaps the sides.
    return [self orientation].b ? NSMakeSize(size.height, size.width) : size;
}

- (NSDictionary *)imageProperties { return _imageProperties; }
- (CGFloat)zoomFactor { return _zoom; }
- (CGFloat)rotationAngle { return _angle; }

// Applies a zoom and an angle, keeping an image point (by default the one in the middle
// of the visible area) where it was, as far as the scroll range allows. The offset from the
// visible origin is taken in the coordinates of this view: those of the scroll view are
// flipped.
- (void)changeZoom:(CGFloat)zoom angle:(CGFloat)angle center:(const NSPoint *)imagePoint
    middle:(const NSPoint *)middle
{
    NSPoint keep = NSZeroPoint;
    NSRect visible = [[_scroll contentView] bounds];
    if (imagePoint && !(isfinite(imagePoint->x) && isfinite(imagePoint->y)))
        imagePoint = NULL;
    if (_image)
        keep = imagePoint ? *imagePoint
            : [self imagePointFromCanvasPoint: NSMakePoint(NSMidX(visible), NSMidY(visible))];
    NSPoint before = [self canvasPointFromImagePoint: keep];
    NSSize offset = NSMakeSize(before.x - visible.origin.x, before.y - visible.origin.y);
    BOOL changes = [self willChangeZoomTo: zoom];
    _angle = angle;
    [self takeZoom: zoom];
    [self tileDocument];
    NSPoint after = [self canvasPointFromImagePoint: keep];
    [self scrollClipToOrigin: NSMakePoint(after.x - offset.width, after.y - offset.height)];
    if (middle && _image)
        [self centerCanvasPoint: [self canvasPointFromImagePoint: *middle]];
    if (changes)
        [self didChangeZoom];
}

- (void)setZoomFactor:(CGFloat)zoom center:(const NSPoint *)imagePoint
{
    if (!isfinite(zoom) || zoom <= 0)
        return;
    _fits = NO;
    [self changeZoom: zoom angle: _angle center: imagePoint middle: NULL];
}

// Centered before the observers are told, so that what they convert is where it ends up.
- (void)setZoomFactor:(CGFloat)zoom middle:(NSPoint)imagePoint
{
    if (isfinite(zoom) && zoom > 0)
        _fits = NO;
    else
        zoom = _zoom;
    [self changeZoom: zoom angle: _angle center: NULL middle: &imagePoint];
}

- (void)setRotationAngle:(CGFloat)angle center:(const NSPoint *)imagePoint
{
    if (isfinite(angle))
        [self changeZoom: _zoom angle: angle center: imagePoint middle: NULL];
}

- (void)zoomToFit
{
    _fits = YES;
    CGFloat zoom = _image ? [self zoomFittingSize: [self imageBounds].size] : 0;
    BOOL changes = [self willChangeZoomTo: zoom];
    [self takeZoom: zoom];
    [self tileDocument];
    [self centerPicture];
    if (changes)
        [self didChangeZoom];
}

// Our choice: not limited, so that a minimum taken from it can go down again for a larger picture.
// The limits apply when the zoom is set.
- (CGFloat)fittingZoom
{
    CGFloat zoom = _image ? [self zoomFittingSize: [self imageBounds].size] : 0;
    return zoom > 0 ? zoom : _zoom;
}

- (void)setMinimumZoom:(CGFloat)minimum maximumZoom:(CGFloat)maximum
{
    if (minimum <= 0)
        minimum = IKDarlingMinimumZoom;
    if (maximum <= 0)
        maximum = IKDarlingMaximumZoom;
    if (!isfinite(minimum) || !isfinite(maximum))
        return;
    _minimumZoom = minimum;
    _maximumZoom = maximum;
    [self changeZoom: _fits ? [self fittingZoom] : _zoom angle: _angle center: NULL middle: NULL];
}

- (void)zoomToImageRect:(NSRect)rect
{
    CGFloat zoom = _image ? [self zoomFittingSize: rect.size] : 0;
    if (!isfinite(zoom) || zoom <= 0)
        return;
    BOOL changes = [self willChangeZoomTo: zoom];
    [self takeZoom: zoom];
    _fits = NO;
    [self tileDocument];
    [self centerCanvasPoint: [self canvasPointFromImagePoint: NSMakePoint(NSMidX(rect), NSMidY(rect))]];
    if (changes)
        [self didChangeZoom];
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
    // Without a background color nothing is filled: a subclass of the host view may draw.
    if (_background) {
        [_background set];
        NSRectFillUsingOperation(dirtyRect, NSCompositeSourceOver);
    }
    if (!_image)
        return;
    CGContextRef context = (CGContextRef)[[NSGraphicsContext currentContext] graphicsPort];
    CGContextSaveGState(context);
    CGContextConcatCTM(context, [self imageTransform]);
    CGContextDrawImage(context, [self imageBounds], _image);
    CGContextRestoreGState(context);
}

@end
