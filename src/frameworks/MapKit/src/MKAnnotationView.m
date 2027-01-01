/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import "MKAnnotationDrawing.h"
#import "MKAnnotationViewSize.h"
#import "MKOverlayInternal.h"
#import <MapKit/MKMapView.h>
#import <darling-stub-forwarding.h>

@implementation MKAnnotationView

@synthesize annotation = _annotation;
@synthesize reuseIdentifier = _reuseIdentifier;
@synthesize enabled = _enabled;
@synthesize image = _image;
@synthesize calloutOffset = _calloutOffset;
@synthesize canShowCallout = _canShowCallout;

- (void)_darlingPlaceAgain
{
    id map = [self superview];
    if ([map isKindOfClass:[MKMapView class]])
        [map _darlingPlaceAnnotationView:self];
}

- (CGPoint)centerOffset
{
    return _centerOffset;
}

- (void)setCenterOffset:(CGPoint)offset
{
    if (CGPointEqualToPoint(offset, _centerOffset))
        return;
    _centerOffset = offset;
    [self _darlingPlaceAgain];
}

- (BOOL)isSelected
{
    return _selected;
}

- (void)setSelected:(BOOL)selected
{
    [self setSelected:selected animated:NO];
}

- (void)setSelected:(BOOL)selected animated:(BOOL)animated
{
    _selected = selected;
}

- (void)prepareForReuse
{
}

- (instancetype)initWithFrame:(NSRect)frame
{
    if ((self = [super initWithFrame:frame])) {
        _enabled = YES;
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder])) {
        _enabled = YES;
    }
    return self;
}

- (instancetype)initWithAnnotation:(id<MKAnnotation>)annotation reuseIdentifier:(NSString *)reuseIdentifier
{
    if ((self = [super initWithFrame:NSZeroRect])) {
        _annotation = [annotation retain];
        _reuseIdentifier = [reuseIdentifier copy];
        _enabled = YES;
    }
    return self;
}

// GUESS: removing the image leaves the frame as it is.
- (void)setImage:(MKPlatformImage *)image
{
    [image retain];
    [_image release];
    _image = image;
    if (image != nil) {
        MKSetAnnotationViewSize(self, NSSizeToCGSize([image size]));
        [self _darlingPlaceAgain];
    }
    [self _darlingNeedsDisplay];
}

- (void)_darlingRedrawMap
{
    id map = [self superview];
    if ([map isKindOfClass:[MKMapView class]])
        [map _darlingRedraw];
}

- (void)_darlingNeedsDisplay
{
    // Some properties may be set on any thread.
    if (![NSThread isMainThread]) {
        [self performSelectorOnMainThread:_cmd withObject:nil waitUntilDone:NO];
        return;
    }
#if MAPKIT_UIKIT
    self.opaque = NO;
    [self setNeedsDisplay];
#else
    [self setNeedsDisplay:YES];
#endif
}

// QUIRK: the image fills the view, also if the view got another size or shape since.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_annotation_drawing.m.
- (void)drawRect:(CGRect)dirtyRect
{
    [super drawRect:dirtyRect];
    if (_image != nil)
        DarlingMKDrawImage(_image, self.bounds);
}

- (void)dealloc
{
    [_image release];
    [_annotation release];
    [_reuseIdentifier release];
    [super dealloc];
}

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

@end
