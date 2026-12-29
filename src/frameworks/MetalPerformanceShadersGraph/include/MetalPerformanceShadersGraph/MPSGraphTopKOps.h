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

#ifndef MPSGraphTopKOps_h
#define MPSGraphTopKOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@interface MPSGraph (TopKOps)

- (NSArray<MPSGraphTensor *> *)topKWithSourceTensor:(MPSGraphTensor *)source k:(NSUInteger)k name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));
- (NSArray<MPSGraphTensor *> *)topKWithSourceTensor:(MPSGraphTensor *)source kTensor:(MPSGraphTensor *)kTensor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));
- (NSArray<MPSGraphTensor *> *)topKWithSourceTensor:(MPSGraphTensor *)source axis:(NSInteger)axis k:(NSUInteger)k name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));
- (NSArray<MPSGraphTensor *> *)topKWithSourceTensor:(MPSGraphTensor *)source axisTensor:(MPSGraphTensor *)axisTensor kTensor:(MPSGraphTensor *)kTensor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));
- (NSArray<MPSGraphTensor *> *)bottomKWithSourceTensor:(MPSGraphTensor *)source axis:(NSInteger)axis k:(NSUInteger)k name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));
- (NSArray<MPSGraphTensor *> *)bottomKWithSourceTensor:(MPSGraphTensor *)source axisTensor:(MPSGraphTensor *)axisTensor kTensor:(MPSGraphTensor *)kTensor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));
- (MPSGraphTensor *)topKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source k:(NSUInteger)k name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)topKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source kTensor:(MPSGraphTensor *)kTensor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0));
- (MPSGraphTensor *)topKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source axis:(NSInteger)axis k:(NSUInteger)k name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));
- (MPSGraphTensor *)topKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source axisTensor:(MPSGraphTensor *)axisTensor kTensor:(MPSGraphTensor *)kTensor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));
- (MPSGraphTensor *)bottomKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source axis:(NSInteger)axis k:(NSUInteger)k name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));
- (MPSGraphTensor *)bottomKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source axisTensor:(MPSGraphTensor *)axisTensor kTensor:(MPSGraphTensor *)kTensor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphTopKOps_h */
