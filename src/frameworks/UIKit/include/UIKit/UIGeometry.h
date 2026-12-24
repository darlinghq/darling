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

#ifndef DARLING_UIKIT_GEOMETRY_H
#define DARLING_UIKIT_GEOMETRY_H

#import <Foundation/NSString.h>
#import <CoreGraphics/CGGeometry.h>

FOUNDATION_EXPORT NSString *NSStringFromCGSize(CGSize size);
FOUNDATION_EXPORT NSString *NSStringFromCGPoint(CGPoint point);
FOUNDATION_EXPORT NSString *NSStringFromCGRect(CGRect rect);
FOUNDATION_EXPORT CGPoint CGPointFromString(NSString *string);
FOUNDATION_EXPORT CGSize CGSizeFromString(NSString *string);
FOUNDATION_EXPORT CGRect CGRectFromString(NSString *string);

typedef NS_OPTIONS(NSUInteger, UIRectEdge) {
	UIRectEdgeNone = 0,
	UIRectEdgeTop = 1 << 0,
	UIRectEdgeLeft = 1 << 1,
	UIRectEdgeBottom = 1 << 2,
	UIRectEdgeRight = 1 << 3,
	UIRectEdgeAll = UIRectEdgeTop | UIRectEdgeLeft | UIRectEdgeBottom | UIRectEdgeRight,
};

typedef struct UIEdgeInsets {
    CGFloat top, left, bottom, right;
} UIEdgeInsets;

typedef struct UIOffset {
    CGFloat horizontal, vertical;
} UIOffset;

FOUNDATION_EXPORT const UIEdgeInsets UIEdgeInsetsZero;
FOUNDATION_EXPORT const UIOffset UIOffsetZero;

static inline UIEdgeInsets UIEdgeInsetsMake(CGFloat top, CGFloat left, CGFloat bottom, CGFloat right)
{
    UIEdgeInsets insets = {top, left, bottom, right};
    return insets;
}

static inline UIOffset UIOffsetMake(CGFloat horizontal, CGFloat vertical)
{
    UIOffset offset = {horizontal, vertical};
    return offset;
}

static inline BOOL UIEdgeInsetsEqualToEdgeInsets(UIEdgeInsets insets1, UIEdgeInsets insets2)
{
    return insets1.top == insets2.top && insets1.left == insets2.left &&
           insets1.bottom == insets2.bottom && insets1.right == insets2.right;
}

static inline BOOL UIOffsetEqualToOffset(UIOffset offset1, UIOffset offset2)
{
    return offset1.horizontal == offset2.horizontal && offset1.vertical == offset2.vertical;
}

// No clamping: an over-inset rect gets a negative size.
static inline CGRect UIEdgeInsetsInsetRect(CGRect rect, UIEdgeInsets insets)
{
    rect.origin.x += insets.left;
    rect.origin.y += insets.top;
    rect.size.width -= insets.left + insets.right;
    rect.size.height -= insets.top + insets.bottom;
    return rect;
}

#ifdef __OBJC__
#import <Foundation/NSCoder.h>
#import <CoreGraphics/CGAffineTransform.h>

/* Geometry values in keyed archives.  A keyed archiver stores them as the
 * strings NSStringFromCGRect() and friends make; a compiled nib stores them as
 * a list of numbers.  Both are decoded; a missing key decodes as zero. */
@interface NSCoder (UIGeometryKeyedCoding)
- (void)encodeCGPoint:(CGPoint)point forKey:(NSString *)key;
- (void)encodeCGVector:(CGVector)vector forKey:(NSString *)key;
- (void)encodeCGSize:(CGSize)size forKey:(NSString *)key;
- (void)encodeCGRect:(CGRect)rect forKey:(NSString *)key;
- (void)encodeCGAffineTransform:(CGAffineTransform)transform forKey:(NSString *)key;
- (void)encodeUIEdgeInsets:(UIEdgeInsets)insets forKey:(NSString *)key;
- (void)encodeUIOffset:(UIOffset)offset forKey:(NSString *)key;
- (CGPoint)decodeCGPointForKey:(NSString *)key;
- (CGVector)decodeCGVectorForKey:(NSString *)key;
- (CGSize)decodeCGSizeForKey:(NSString *)key;
- (CGRect)decodeCGRectForKey:(NSString *)key;
- (CGAffineTransform)decodeCGAffineTransformForKey:(NSString *)key;
- (UIEdgeInsets)decodeUIEdgeInsetsForKey:(NSString *)key;
- (UIOffset)decodeUIOffsetForKey:(NSString *)key;
@end
#endif

typedef NS_OPTIONS(NSUInteger, UIDirectionalRectEdge) {
	UIDirectionalRectEdgeNone = 0,
	UIDirectionalRectEdgeTop = 1,
	UIDirectionalRectEdgeLeading = 2,
	UIDirectionalRectEdgeBottom = 4,
	UIDirectionalRectEdgeTrailing = 1UL << 3,
	UIDirectionalRectEdgeAll = 15,
};

#endif
