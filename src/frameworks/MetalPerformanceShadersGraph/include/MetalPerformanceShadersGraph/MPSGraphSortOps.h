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

#ifndef MPSGraphSortOps_h
#define MPSGraphSortOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@interface MPSGraph (SortOps)

- (MPSGraphTensor *)sortWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis descending:(BOOL)descending name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
- (MPSGraphTensor *)sortWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor descending:(BOOL)descending name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
- (MPSGraphTensor *)sortWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
- (MPSGraphTensor *)sortWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
- (MPSGraphTensor *)argSortWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis descending:(BOOL)descending name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
- (MPSGraphTensor *)argSortWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor descending:(BOOL)descending name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
- (MPSGraphTensor *)argSortWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
- (MPSGraphTensor *)argSortWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphSortOps_h */
