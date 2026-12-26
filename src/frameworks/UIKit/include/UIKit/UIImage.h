/*
 * Copyright (c) 2011, The Iconfactory. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * 3. Neither the name of The Iconfactory nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE ICONFACTORY BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once
#import <Foundation/NSObject.h>
#import <Foundation/NSData.h>
#import <CoreGraphics/CGImage.h>

typedef NS_ENUM(NSInteger, UIImageOrientation) {
    UIImageOrientationUp,
    UIImageOrientationDown,
    UIImageOrientationLeft,
    UIImageOrientationRight,
    UIImageOrientationUpMirrored,
    UIImageOrientationDownMirrored,
    UIImageOrientationLeftMirrored,
    UIImageOrientationRightMirrored,
};

NS_ASSUME_NONNULL_BEGIN
@interface UIImage : NSObject <NSCopying> {
@private
    CGImageRef _CGImage;
    CGFloat _scale;
    UIImageOrientation _orientation;
}
+ (nullable UIImage *)imageWithCGImage:(nullable CGImageRef)image;
+ (nullable UIImage *)imageWithCGImage:(nullable CGImageRef)image scale:(CGFloat)scale orientation:(UIImageOrientation)orientation;
- (nullable instancetype)initWithCGImage:(nullable CGImageRef)image;
- (nullable instancetype)initWithCGImage:(nullable CGImageRef)image scale:(CGFloat)scale orientation:(UIImageOrientation)orientation;
@property(nonatomic, readonly, nullable) CGImageRef CGImage;
@property(nonatomic, readonly) CGSize size;
@property(nonatomic, readonly) CGFloat scale;
@property(nonatomic, readonly) UIImageOrientation imageOrientation;
@end
@interface UIImage (UIKitCoreLoading)
+ (nullable UIImage *)imageNamed:(NSString *)name;
+ (nullable UIImage *)imageWithContentsOfFile:(NSString *)path;
+ (nullable UIImage *)imageWithData:(NSData *)data;
+ (nullable UIImage *)imageWithData:(NSData *)data scale:(CGFloat)scale;
- (void)drawAtPoint:(CGPoint)point;
- (void)drawInRect:(CGRect)rect;
@end

FOUNDATION_EXPORT NSData * _Nullable UIImagePNGRepresentation(UIImage * _Nullable image) NS_SWIFT_NAME(UIImage.pngData(self:));
FOUNDATION_EXPORT NSData * _Nullable UIImageJPEGRepresentation(UIImage *image, CGFloat compressionQuality)
    NS_SWIFT_NAME(UIImage.jpegData(self:compressionQuality:));
NS_ASSUME_NONNULL_END
