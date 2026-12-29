/* Copyright (C) 2026 Lubos Dolezel

 This file is part of Darling.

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

#ifndef MPSGraphImToColOps_h
#define MPSGraphImToColOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

MPS_CLASS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0))
@interface MPSGraphImToColOpDescriptor : MPSGraphObject <NSCopying>
{
@private
    NSUInteger _kernelWidth, _kernelHeight;
    NSUInteger _strideInX, _strideInY;
    NSUInteger _dilationRateInX, _dilationRateInY;
    NSUInteger _paddingLeft, _paddingRight, _paddingTop, _paddingBottom;
    MPSGraphTensorNamedDataLayout _dataLayout;
}

@property (nonatomic, readwrite) NSUInteger kernelWidth;
@property (nonatomic, readwrite) NSUInteger kernelHeight;
@property (nonatomic, readwrite) NSUInteger strideInX;
@property (nonatomic, readwrite) NSUInteger strideInY;
@property (nonatomic, readwrite) NSUInteger dilationRateInX;
@property (nonatomic, readwrite) NSUInteger dilationRateInY;
@property (nonatomic, readwrite) NSUInteger paddingLeft;
@property (nonatomic, readwrite) NSUInteger paddingRight;
@property (nonatomic, readwrite) NSUInteger paddingTop;
@property (nonatomic, readwrite) NSUInteger paddingBottom;
@property (nonatomic, readwrite) MPSGraphTensorNamedDataLayout dataLayout;

+ (nullable instancetype)descriptorWithKernelWidth:(NSUInteger)kernelWidth
                                      kernelHeight:(NSUInteger)kernelHeight
                                         strideInX:(NSUInteger)strideInX
                                         strideInY:(NSUInteger)strideInY
                                   dilationRateInX:(NSUInteger)dilationRateInX
                                   dilationRateInY:(NSUInteger)dilationRateInY
                                       paddingLeft:(NSUInteger)paddingLeft
                                      paddingRight:(NSUInteger)paddingRight
                                        paddingTop:(NSUInteger)paddingTop
                                     paddingBottom:(NSUInteger)paddingBottom
                                        dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout;

+ (nullable instancetype)descriptorWithKernelWidth:(NSUInteger)kernelWidth
                                      kernelHeight:(NSUInteger)kernelHeight
                                         strideInX:(NSUInteger)strideInX
                                         strideInY:(NSUInteger)strideInY
                                   dilationRateInX:(NSUInteger)dilationRateInX
                                   dilationRateInY:(NSUInteger)dilationRateInY
                                        dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout;

- (void)setExplicitPaddingWithPaddingLeft:(NSUInteger)paddingLeft
                              paddingRight:(NSUInteger)paddingRight
                                paddingTop:(NSUInteger)paddingTop
                             paddingBottom:(NSUInteger)paddingBottom;

@end

@interface MPSGraph (ImToColOps)

- (MPSGraphTensor *)imToColWithSourceTensor:(MPSGraphTensor *)source
                                descriptor:(MPSGraphImToColOpDescriptor *)descriptor
                                      name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

- (MPSGraphTensor *)colToImWithSourceTensor:(MPSGraphTensor *)source
                               outputShape:(MPSShape *)outputShape
                                descriptor:(MPSGraphImToColOpDescriptor *)descriptor
                                      name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphImToColOps_h */
