/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <CoreImage/CILanczosScaleTransform.h>
#import <CoreImage/CIImage.h>
#import <darling-stub-forwarding.h>

@implementation CILanczosScaleTransform

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 1.0] forKey: kCIInputScaleKey];
    [self setValue: [NSNumber numberWithDouble: 1.0] forKey: kCIInputAspectRatioKey];
}

- (CIImage *) outputImage {
    CGImageRef source = [inputImage CGImage];
    if (source == NULL) {
        return nil;
    }
    double scale = [inputScale doubleValue], aspect = [inputAspectRatio doubleValue];
    size_t width = (size_t)(CGImageGetWidth(source) * scale * aspect + 0.5);
    size_t height = (size_t)(CGImageGetHeight(source) * scale + 0.5);
    if (width == 0 || height == 0) {
        return nil;
    }
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(space);
    if (context == NULL) {
        return nil;
    }
    CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
    CGContextDrawImage(context, CGRectMake(0, 0, width, height), source);
    CGImageRef image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    CIImage *result = [CIImage imageWithCGImage: image];
    CGImageRelease(image);
    return result;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
