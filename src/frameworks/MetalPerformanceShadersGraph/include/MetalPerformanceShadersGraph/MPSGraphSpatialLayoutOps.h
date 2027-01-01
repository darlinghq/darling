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

#ifndef MPSGraphSpatialLayoutOps_h
#define MPSGraphSpatialLayoutOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@interface MPSGraph (SpatialLayoutOps)

- (MPSGraphTensor *)batchToSpaceTensor:(MPSGraphTensor *)tensor
                           spatialAxes:(NSArray<NSNumber *> *)spatialAxes
                             batchAxis:(NSInteger)batchAxis
                       blockDimensions:(NSArray<NSNumber *> *)blockDimensions
                  usePixelShuffleOrder:(BOOL)usePixelShuffleOrder
                                  name:(NSString * _Nullable)name;

- (MPSGraphTensor *)batchToSpaceTensor:(MPSGraphTensor *)tensor
                     spatialAxesTensor:(MPSGraphTensor *)spatialAxesTensor
                       batchAxisTensor:(MPSGraphTensor *)batchAxisTensor
                 blockDimensionsTensor:(MPSGraphTensor *)blockDimensionsTensor
                  usePixelShuffleOrder:(BOOL)usePixelShuffleOrder
                                  name:(NSString * _Nullable)name;

- (MPSGraphTensor *)depthToSpace2DTensor:(MPSGraphTensor *)tensor
                               widthAxis:(NSUInteger)widthAxis
                              heightAxis:(NSUInteger)heightAxis
                               depthAxis:(NSUInteger)depthAxis
                               blockSize:(NSUInteger)blockSize
                    usePixelShuffleOrder:(BOOL)usePixelShuffleOrder
                                    name:(NSString * _Nullable)name;

- (MPSGraphTensor *)depthToSpace2DTensor:(MPSGraphTensor *)tensor
                         widthAxisTensor:(MPSGraphTensor *)widthAxisTensor
                        heightAxisTensor:(MPSGraphTensor *)heightAxisTensor
                         depthAxisTensor:(MPSGraphTensor *)depthAxisTensor
                               blockSize:(NSUInteger)blockSize
                    usePixelShuffleOrder:(BOOL)usePixelShuffleOrder
                                    name:(NSString * _Nullable)name;

- (MPSGraphTensor *)spaceToDepth2DTensor:(MPSGraphTensor *)tensor
                               widthAxis:(NSUInteger)widthAxis
                              heightAxis:(NSUInteger)heightAxis
                               depthAxis:(NSUInteger)depthAxis
                               blockSize:(NSUInteger)blockSize
                    usePixelShuffleOrder:(BOOL)usePixelShuffleOrder
                                    name:(NSString * _Nullable)name;

- (MPSGraphTensor *)spaceToDepth2DTensor:(MPSGraphTensor *)tensor
                         widthAxisTensor:(MPSGraphTensor *)widthAxisTensor
                        heightAxisTensor:(MPSGraphTensor *)heightAxisTensor
                         depthAxisTensor:(MPSGraphTensor *)depthAxisTensor
                               blockSize:(NSUInteger)blockSize
                    usePixelShuffleOrder:(BOOL)usePixelShuffleOrder
                                    name:(NSString * _Nullable)name;

- (MPSGraphTensor *)spaceToBatchTensor:(MPSGraphTensor *)tensor
                           spatialAxes:(NSArray<NSNumber *> *)spatialAxes
                             batchAxis:(NSInteger)batchAxis
                       blockDimensions:(NSArray<NSNumber *> *)blockDimensions
                  usePixelShuffleOrder:(BOOL)usePixelShuffleOrder
                                  name:(NSString * _Nullable)name;

- (MPSGraphTensor *)spaceToBatchTensor:(MPSGraphTensor *)tensor
                     spatialAxesTensor:(MPSGraphTensor *)spatialAxesTensor
                       batchAxisTensor:(MPSGraphTensor *)batchAxisTensor
                 blockDimensionsTensor:(MPSGraphTensor *)blockDimensionsTensor
                  usePixelShuffleOrder:(BOOL)usePixelShuffleOrder
                                  name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphSpatialLayoutOps_h */
