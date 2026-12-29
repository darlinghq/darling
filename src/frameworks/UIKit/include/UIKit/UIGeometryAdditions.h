/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#pragma once

#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>
#import <CoreGraphics/CGAffineTransform.h>
#import <AppKit/NSLayoutConstraint.h>
#import <UIKit/UIGeometry.h>

NS_ASSUME_NONNULL_BEGIN

FOUNDATION_EXPORT NSString *NSStringFromCGVector(CGVector vector);
FOUNDATION_EXPORT NSString *NSStringFromCGAffineTransform(CGAffineTransform transform);
FOUNDATION_EXPORT NSString *NSStringFromUIEdgeInsets(UIEdgeInsets insets);
FOUNDATION_EXPORT NSString *NSStringFromDirectionalEdgeInsets(NSDirectionalEdgeInsets insets);
FOUNDATION_EXPORT NSString *NSStringFromUIOffset(UIOffset offset);
FOUNDATION_EXPORT CGVector CGVectorFromString(NSString *string);
FOUNDATION_EXPORT CGAffineTransform CGAffineTransformFromString(NSString *string);
FOUNDATION_EXPORT UIEdgeInsets UIEdgeInsetsFromString(NSString *string);
FOUNDATION_EXPORT NSDirectionalEdgeInsets NSDirectionalEdgeInsetsFromString(NSString *string);
FOUNDATION_EXPORT UIOffset UIOffsetFromString(NSString *string);

static inline BOOL NSDirectionalEdgeInsetsEqualToDirectionalEdgeInsets(NSDirectionalEdgeInsets a, NSDirectionalEdgeInsets b)
{
	return a.top == b.top && a.leading == b.leading && a.bottom == b.bottom && a.trailing == b.trailing;
}

@interface NSValue (UIKitGeometry)
+ (NSValue *)valueWithCGPoint:(CGPoint)point;
+ (NSValue *)valueWithCGVector:(CGVector)vector;
+ (NSValue *)valueWithCGSize:(CGSize)size;
+ (NSValue *)valueWithCGRect:(CGRect)rect;
+ (NSValue *)valueWithCGAffineTransform:(CGAffineTransform)transform;
+ (NSValue *)valueWithUIEdgeInsets:(UIEdgeInsets)insets;
+ (NSValue *)valueWithDirectionalEdgeInsets:(NSDirectionalEdgeInsets)insets;
+ (NSValue *)valueWithUIOffset:(UIOffset)offset;
@property (nonatomic, readonly) CGPoint CGPointValue;
@property (nonatomic, readonly) CGVector CGVectorValue;
@property (nonatomic, readonly) CGSize CGSizeValue;
@property (nonatomic, readonly) CGRect CGRectValue;
@property (nonatomic, readonly) CGAffineTransform CGAffineTransformValue;
@property (nonatomic, readonly) UIEdgeInsets UIEdgeInsetsValue;
@property (nonatomic, readonly) NSDirectionalEdgeInsets directionalEdgeInsetsValue;
@property (nonatomic, readonly) UIOffset UIOffsetValue;
@end

NS_ASSUME_NONNULL_END
