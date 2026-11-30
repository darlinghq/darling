/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Darling Developers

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

#include <Foundation/Foundation.h>
#include <CoreVideo/CVPixelBuffer.h>
#include <CoreGraphics/CoreGraphics.h>

@class CIImage;

extern NSString *const kCIContextOutputPremultiplied;

@interface CIContext : NSObject

+ (CIContext *) contextWithOptions: (NSDictionary *) options;
// Renders on the CPU; the options are ignored.
- (instancetype) initWithOptions: (NSDictionary *) options;
// The part of the image inside rect (origin at the bottom left, clipped to the image's extent), as a new image the caller
// releases; NULL when nothing is left.
- (CGImageRef) createCGImage: (CIImage *) image fromRect: (CGRect) rect CF_RETURNS_RETAINED;
- (void) render: (CIImage *) image toCVPixelBuffer: (CVPixelBufferRef) buffer;

@end
