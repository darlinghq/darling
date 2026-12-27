/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PENCILKIT_PKSTROKEPATH_H
#define PENCILKIT_PKSTROKEPATH_H

#import <PencilKit/PKStrokePoint.h>

NS_ASSUME_NONNULL_BEGIN

NS_SWIFT_NAME(PKFloatRange)
@interface PKFloatRange : NSObject <NSCopying>
- (instancetype)initWithLowerBound:(CGFloat)lowerBound upperBound:(CGFloat)upperBound;
@property (nonatomic, readonly) CGFloat lowerBound;
@property (nonatomic, readonly) CGFloat upperBound;
@end

/* A uniform cubic B-spline. */
NS_SWIFT_NAME(PKStrokePathReference)
@interface PKStrokePath : NSObject <NSCopying>
- (instancetype)initWithControlPoints:(NSArray<PKStrokePoint *> *)controlPoints creationDate:(NSDate *)creationDate NS_DESIGNATED_INITIALIZER;
- (instancetype)init;
@property (nonatomic, readonly) NSUInteger count;
@property (nonatomic, readonly) NSDate *creationDate;
- (PKStrokePoint *)pointAtIndex:(NSUInteger)i;
- (PKStrokePoint *)objectAtIndexedSubscript:(NSUInteger)i;
- (CGPoint)interpolatedLocationAt:(CGFloat)parametricValue;
- (PKStrokePoint *)interpolatedPointAt:(CGFloat)parametricValue;
- (void)enumerateInterpolatedPointsInRange:(PKFloatRange *)range strideByDistance:(CGFloat)distanceStep usingBlock:(void (NS_NOESCAPE ^)(PKStrokePoint *point, BOOL *stop))block;
- (void)enumerateInterpolatedPointsInRange:(PKFloatRange *)range strideByTime:(NSTimeInterval)timeStep usingBlock:(void (NS_NOESCAPE ^)(PKStrokePoint *point, BOOL *stop))block;
- (void)enumerateInterpolatedPointsInRange:(PKFloatRange *)range strideByParametricStep:(CGFloat)parametricStep usingBlock:(void (NS_NOESCAPE ^)(PKStrokePoint *point, BOOL *stop))block;
- (CGFloat)parametricValue:(CGFloat)parametricValue offsetByDistance:(CGFloat)distanceStep;
- (CGFloat)parametricValue:(CGFloat)parametricValue offsetByTime:(NSTimeInterval)timeStep;
@end

NS_ASSUME_NONNULL_END

#endif
