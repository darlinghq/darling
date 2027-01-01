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

#ifndef MPSGraphSampleGridOps_h
#define MPSGraphSampleGridOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>
#import <MetalPerformanceShadersGraph/MPSGraphResizeOps.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@interface MPSGraph (SampleGridOps)

- (MPSGraphTensor *)sampleGridWithSourceTensor:(MPSGraphTensor *)source
                              coordinateTensor:(MPSGraphTensor *)coordinates
                                        layout:(MPSGraphTensorNamedDataLayout)layout
                          normalizeCoordinates:(BOOL)normalizeCoordinates
                           relativeCoordinates:(BOOL)relativeCoordinates
                                  alignCorners:(BOOL)alignCorners
                                   paddingMode:(MPSGraphPaddingMode)paddingMode
                           nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                 constantValue:(double)constantValue
                                          name:(NSString * _Nullable)name;

- (MPSGraphTensor *)sampleGridWithSourceTensor:(MPSGraphTensor *)source
                              coordinateTensor:(MPSGraphTensor *)coordinates
                                        layout:(MPSGraphTensorNamedDataLayout)layout
                          normalizeCoordinates:(BOOL)normalizeCoordinates
                           relativeCoordinates:(BOOL)relativeCoordinates
                                  alignCorners:(BOOL)alignCorners
                                   paddingMode:(MPSGraphPaddingMode)paddingMode
                                  samplingMode:(MPSGraphResizeMode)samplingMode
                                 constantValue:(double)constantValue
                                          name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphSampleGridOps_h */
