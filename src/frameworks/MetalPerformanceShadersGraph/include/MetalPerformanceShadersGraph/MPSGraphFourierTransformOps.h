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

#ifndef MPSGraphFourierTransformOps_h
#define MPSGraphFourierTransformOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

typedef NS_ENUM(NSUInteger, MPSGraphFFTScalingMode) {
    MPSGraphFFTScalingModeNone = 0,
    MPSGraphFFTScalingModeSize = 1,
    MPSGraphFFTScalingModeUnitary = 2,
} MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0))
@interface MPSGraphFFTDescriptor : MPSGraphObject <NSCopying>
{
@private
    BOOL _inverse;
    BOOL _roundToOddHermitean;
    MPSGraphFFTScalingMode _scalingMode;
}
@property (nonatomic, readwrite) BOOL inverse;
@property (nonatomic, readwrite) MPSGraphFFTScalingMode scalingMode;
@property (nonatomic, readwrite) BOOL roundToOddHermitean;
+ (nullable instancetype)descriptor;
@end

@interface MPSGraph (MPSGraphFourierTransformOps)

- (MPSGraphTensor *)fastFourierTransformWithTensor:(MPSGraphTensor *)tensor
    axes:(NSArray<NSNumber *> *)axes
    descriptor:(MPSGraphFFTDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

- (MPSGraphTensor *)fastFourierTransformWithTensor:(MPSGraphTensor *)tensor
    axesTensor:(MPSGraphTensor *)axesTensor
    descriptor:(MPSGraphFFTDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

- (MPSGraphTensor *)realToHermiteanFFTWithTensor:(MPSGraphTensor *)tensor
    axes:(NSArray<NSNumber *> *)axes
    descriptor:(MPSGraphFFTDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

- (MPSGraphTensor *)realToHermiteanFFTWithTensor:(MPSGraphTensor *)tensor
    axesTensor:(MPSGraphTensor *)axesTensor
    descriptor:(MPSGraphFFTDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

- (MPSGraphTensor *)HermiteanToRealFFTWithTensor:(MPSGraphTensor *)tensor
    axes:(NSArray<NSNumber *> *)axes
    descriptor:(MPSGraphFFTDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

- (MPSGraphTensor *)HermiteanToRealFFTWithTensor:(MPSGraphTensor *)tensor
    axesTensor:(MPSGraphTensor *)axesTensor
    descriptor:(MPSGraphFFTDescriptor *)descriptor
    name:(NSString * _Nullable)name MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphFourierTransformOps_h */
