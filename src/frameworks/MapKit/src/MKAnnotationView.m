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

#import "MKAnnotationViewSize.h"
#import <darling-stub-forwarding.h>

@implementation MKAnnotationView

@synthesize annotation = _annotation;
@synthesize reuseIdentifier = _reuseIdentifier;
@synthesize enabled = _enabled;
@synthesize image = _image;
@synthesize centerOffset = _centerOffset;
@synthesize calloutOffset = _calloutOffset;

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
    }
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
