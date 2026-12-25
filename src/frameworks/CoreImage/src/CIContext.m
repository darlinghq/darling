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

#import <CoreImage/CIContext.h>
#import <CoreImage/CIImage.h>
#import <darling-stub-forwarding.h>

NSString * const kCIContextOutputColorSpace = @"output_color_space";
NSString * const kCIContextUseSoftwareRenderer = @"software_renderer";
NSString * const kCIContextWorkingColorSpace = @"working_color_space";

// Value observed on macOS 26.1 (Build 25B78) via black-box inspection.
// Test: tests/src/coreimage_sdk_constants.m
NSString *const kCIContextOutputPremultiplied = @"output_premultiplied";

@implementation CIContext

+ (CIContext *) context {
    return [self contextWithOptions: nil];
}

+ (CIContext *) contextWithOptions: (NSDictionary *) options {
    return [[[self alloc] initWithOptions: options] autorelease];
}

- (instancetype) initWithOptions: (NSDictionary *) options {
    return [super init];
}

- (CGImageRef) createCGImage: (CIImage *) image fromRect: (CGRect) rect {
    CGImageRef source = [image CGImage];
    if (source == NULL) {
        return NULL;
    }
    CGRect extent = [image extent];
    CGRect area = CGRectIntersection(CGRectIntegral(rect), extent);
    if (CGRectIsNull(area) || CGRectIsEmpty(area)) {
        return NULL;
    }
    // A CGImage has its origin at the top left, a CIImage at the bottom left.
    CGRect top = CGRectMake(area.origin.x - extent.origin.x, CGRectGetMaxY(extent) - CGRectGetMaxY(area),
                            area.size.width, area.size.height);
    return CGImageCreateWithImageInRect(source, top);
}

// The extent's origin goes to the buffer's origin; a 32BGRA buffer is the only format supported.
- (void) render: (CIImage *) image toCVPixelBuffer: (CVPixelBufferRef) buffer {
    CGImageRef source = [image CGImage];
    if (source == NULL || buffer == NULL || CVPixelBufferGetPixelFormatType(buffer) != kCVPixelFormatType_32BGRA) {
        return;
    }
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CVPixelBufferLockBaseAddress(buffer, 0);
    CGContextRef context = CGBitmapContextCreate(CVPixelBufferGetBaseAddress(buffer), CVPixelBufferGetWidth(buffer),
        CVPixelBufferGetHeight(buffer), 8, CVPixelBufferGetBytesPerRow(buffer), space,
        kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    if (context != NULL) {
        CGContextClearRect(context, CGRectMake(0, 0, CVPixelBufferGetWidth(buffer), CVPixelBufferGetHeight(buffer)));
        CGContextDrawImage(context, CGRectMake(0, 0, CGImageGetWidth(source), CGImageGetHeight(source)), source);
        CGContextRelease(context);
    }
    CVPixelBufferUnlockBaseAddress(buffer, 0);
    CGColorSpaceRelease(space);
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
