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

// Method bodies of IKImageViewAPI.h, included in IKImageView and IKImageView2. Both have
// the ivars _scrollView and _canvas. Forwarding for everything else stays, so that a run of
// an application shows which other methods it uses.

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

// The canvas reports changes of the zoom factor itself: fitting and zooming change it too.
+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    return ![key isEqualToString: @"zoomFactor"] && [super automaticallyNotifiesObserversForKey: key];
}

- (instancetype)initWithFrame:(NSRect)frame
{
    if ((self = [super initWithFrame: frame]))
        [self ik_setUp];
    return self;
}

// QUIRK: IKImageView has this private method, which Interface Builder (ibtoold) replaces; it stops with
// an assertion when the class does not have it. Evidence: black-box observation on macOS 26.7.3 (tier 2):
// the method is IKImageView's own, not NSView's, and decoding an IKImageView from a keyed archive or a nib
// does not send it. Test: tests/src/imagekit_image_view_coder_hook.m
- (void)_didInitWithCoder
{
}

// GUESS: the coder keys are Darling's own. Settings of an Interface Builder archive other
// than the ones NSView reads are not applied, and the image is not archived.
- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder: coder])) {
        [self ik_setUp];
        if ([coder allowsKeyedCoding] && [coder containsValueForKey: @"IKDarlingZoomFactor"]) {
            [self setAutoresizes: [coder decodeBoolForKey: @"IKDarlingAutoresizes"]];
            [self setHasHorizontalScroller: [coder decodeBoolForKey: @"IKDarlingHorizontalScroller"]];
            [self setHasVerticalScroller: [coder decodeBoolForKey: @"IKDarlingVerticalScroller"]];
            [self setAutohidesScrollers: [coder decodeBoolForKey: @"IKDarlingAutohidesScrollers"]];
            [self setZoomFactor: [coder decodeDoubleForKey: @"IKDarlingZoomFactor"]];
            [self setRotationAngle: [coder decodeDoubleForKey: @"IKDarlingRotationAngle"]];
            [self setBackgroundColor: [coder decodeObjectForKey: @"IKDarlingBackgroundColor"]];
        }
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    // The scroll view is made again on decoding, so it stays out of the archive.
    [_scrollView removeFromSuperview];
    @try {
        [super encodeWithCoder: coder];
    } @finally {
        [self addSubview: _scrollView positioned: NSWindowBelow relativeTo: nil];
    }
    if ([coder allowsKeyedCoding]) {
        [coder encodeBool: [self autoresizes] forKey: @"IKDarlingAutoresizes"];
        [coder encodeBool: [self hasHorizontalScroller] forKey: @"IKDarlingHorizontalScroller"];
        [coder encodeBool: [self hasVerticalScroller] forKey: @"IKDarlingVerticalScroller"];
        [coder encodeBool: [self autohidesScrollers] forKey: @"IKDarlingAutohidesScrollers"];
        [coder encodeDouble: [self zoomFactor] forKey: @"IKDarlingZoomFactor"];
        [coder encodeDouble: [self rotationAngle] forKey: @"IKDarlingRotationAngle"];
        [coder encodeObject: _canvas->_background forKey: @"IKDarlingBackgroundColor"];
    }
}

- (void)dealloc
{
    [_canvas release];
    [_scrollView release];
    [super dealloc];
}

- (void)resizeSubviewsWithOldSize:(NSSize)oldSize
{
    [super resizeSubviewsWithOldSize: oldSize];
    [_canvas relayout];
}

- (void)setImage:(CGImageRef)image imageProperties:(NSDictionary *)metaData
{
    [_canvas setImage: image imageProperties: metaData];
}

- (void)setImageWithURL:(NSURL *)url { [_canvas setImageWithURL: url]; }
- (CGImageRef)image { return [_canvas image]; }
- (NSSize)imageSize { return [_canvas imageSize]; }
- (NSDictionary *)imageProperties { return [_canvas imageProperties]; }

- (CGFloat)zoomFactor { return [_canvas zoomFactor]; }
- (void)setZoomFactor:(CGFloat)zoomFactor { [_canvas setZoomFactor: zoomFactor center: NULL]; }

- (void)setImageZoomFactor:(CGFloat)zoomFactor centerPoint:(NSPoint)centerPoint
{
    [_canvas setZoomFactor: zoomFactor center: &centerPoint];
}

- (void)zoomImageToFit:(id)sender { [_canvas zoomToFit]; }
- (void)zoomImageToActualSize:(id)sender { [self setZoomFactor: 1]; }
- (void)zoomImageToRect:(NSRect)rect { [_canvas zoomToImageRect: rect]; }
// GUESS: the step of one zoom in or out.
- (void)zoomIn:(id)sender { [self setZoomFactor: [self zoomFactor] * M_SQRT2]; }
- (void)zoomOut:(id)sender { [self setZoomFactor: [self zoomFactor] / M_SQRT2]; }

- (CGFloat)rotationAngle { return [_canvas rotationAngle]; }
- (void)setRotationAngle:(CGFloat)angle { [_canvas setRotationAngle: angle center: NULL]; }

- (void)setRotationAngle:(CGFloat)angle centerPoint:(NSPoint)centerPoint
{
    [self willChangeValueForKey: @"rotationAngle"];
    [_canvas setRotationAngle: angle center: &centerPoint];
    [self didChangeValueForKey: @"rotationAngle"];
}

- (void)rotateImageLeft:(id)sender { [self setRotationAngle: [self rotationAngle] + M_PI_2]; }
- (void)rotateImageRight:(id)sender { [self setRotationAngle: [self rotationAngle] - M_PI_2]; }
- (void)flipImageHorizontal:(id)sender { [_canvas flipHorizontal: YES]; }
- (void)flipImageVertical:(id)sender { [_canvas flipHorizontal: NO]; }

- (void)scrollToPoint:(NSPoint)point { [_canvas scrollToImagePoint: point]; }
- (void)scrollToRect:(NSRect)rect { [_canvas scrollToImageRect: rect]; }

- (NSPoint)convertViewPointToImagePoint:(NSPoint)point
{
    return [_canvas imagePointFromCanvasPoint: [_canvas convertPoint: point fromView: self]];
}

- (NSRect)convertViewRectToImageRect:(NSRect)rect
{
    return [_canvas imageRectFromCanvasRect: [_canvas convertRect: rect fromView: self]];
}

- (NSPoint)convertImagePointToViewPoint:(NSPoint)point
{
    return [_canvas convertPoint: [_canvas canvasPointFromImagePoint: point] toView: self];
}

- (NSRect)convertImageRectToViewRect:(NSRect)rect
{
    return [_canvas convertRect: [_canvas canvasRectFromImageRect: rect] toView: self];
}

- (BOOL)autoresizes { return _canvas->_autoresizes; }

- (void)setAutoresizes:(BOOL)flag
{
    _canvas->_autoresizes = flag;
    [_canvas relayout];
}

- (BOOL)hasHorizontalScroller { return [_scrollView hasHorizontalScroller]; }
- (BOOL)hasVerticalScroller { return [_scrollView hasVerticalScroller]; }
- (BOOL)autohidesScrollers { return [_scrollView autohidesScrollers]; }

- (void)setHasHorizontalScroller:(BOOL)flag
{
    [_scrollView setHasHorizontalScroller: flag];
    [_canvas relayout];
}

- (void)setHasVerticalScroller:(BOOL)flag
{
    [_scrollView setHasVerticalScroller: flag];
    [_canvas relayout];
}

- (void)setAutohidesScrollers:(BOOL)flag
{
    [_scrollView setAutohidesScrollers: flag];
    [_canvas relayout];
}

- (NSColor *)backgroundColor { return _canvas->_background; }

- (void)setBackgroundColor:(NSColor *)color
{
    [_canvas->_background autorelease];
    _canvas->_background = [color retain];
    [_canvas setNeedsDisplay: YES];
}

- (NSString *)currentToolMode { return _canvas->_toolMode; }

- (void)setCurrentToolMode:(NSString *)mode
{
    [_canvas->_toolMode autorelease];
    _canvas->_toolMode = [mode copy];
}

- (id)delegate { return _canvas->_delegate; }
- (void)setDelegate:(id)delegate { _canvas->_delegate = delegate; }
- (BOOL)supportsDragAndDrop { return _canvas->_supportsDragAndDrop; }
- (void)setSupportsDragAndDrop:(BOOL)flag { _canvas->_supportsDragAndDrop = flag; }
- (BOOL)editable { return _canvas->_editable; }
- (void)setEditable:(BOOL)flag { _canvas->_editable = flag; }
- (BOOL)doubleClickOpensImageEditPanel { return _canvas->_doubleClickOpensPanel; }
- (void)setDoubleClickOpensImageEditPanel:(BOOL)flag { _canvas->_doubleClickOpensPanel = flag; }

- (void)setOverlay:(CALayer *)layer forType:(NSString *)type
{
    if (!type)
        return;
    if (!_canvas->_overlays)
        _canvas->_overlays = [[NSMutableDictionary alloc] init];
    if (layer)
        [_canvas->_overlays setObject: layer forKey: type];
    else
        [_canvas->_overlays removeObjectForKey: type];
}

- (CALayer *)overlayForType:(NSString *)type
{
    return type ? [_canvas->_overlays objectForKey: type] : nil;
}
