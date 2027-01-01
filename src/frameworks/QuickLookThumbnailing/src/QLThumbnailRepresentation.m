/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <AppKit/NSImage.h>
#import "QLThumbnailing-Private.h"

@implementation QLThumbnailRepresentation

@synthesize CGImage = _CGImage;
@synthesize NSImage = _NSImage;
@synthesize type = _type;
@synthesize contentRect = _contentRect;

- (instancetype)_darlingInitWithImage:(CGImageRef)image scale:(CGFloat)scale contentRect:(CGRect)contentRect
{
    if ((self = [super init])) {
        _CGImage = CGImageRetain(image);
        // Looked up, because a program without AppKit can use this framework as well.
        _NSImage = [[NSClassFromString(@"NSImage") alloc] initWithCGImage:image
                                                                     size:NSMakeSize(CGImageGetWidth(image) / scale, CGImageGetHeight(image) / scale)];
        _type = QLThumbnailRepresentationTypeThumbnail;
        _contentRect = contentRect;
    }
    return self;
}

- (void)dealloc
{
    CGImageRelease(_CGImage);
    [_NSImage release];
    [super dealloc];
}

@end
