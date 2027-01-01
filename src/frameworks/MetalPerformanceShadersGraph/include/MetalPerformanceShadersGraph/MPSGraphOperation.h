/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef MPSGraphOperation_h
#define MPSGraphOperation_h

#import <MetalPerformanceShadersGraph/MPSGraphCore.h>
#import <MetalPerformanceShadersGraph/MPSGraphTensor.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@class MPSGraph;

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphOperation : MPSGraphObject <NSCopying>
{
@private
    NSArray<MPSGraphTensor *> *_inputTensors;
    NSArray<MPSGraphTensor *> *_outputTensors;
    NSArray<MPSGraphOperation *> *_controlDependencies;
    MPSGraph *_graph;
    NSString *_name;
    const void *_kernel;
    NSDictionary *_attributes;
    NSMutableDictionary *_state;
}

@property (readonly, nonnull, nonatomic) NSArray<MPSGraphTensor *> *inputTensors;
@property (readonly, nonnull, nonatomic) NSArray<MPSGraphTensor *> *outputTensors;
@property (readonly, nonnull, nonatomic) NSArray<MPSGraphOperation *> *controlDependencies;
@property (readonly, nonatomic) MPSGraph *graph;
@property (readonly, nonnull, nonatomic) NSString *name;

- (instancetype)init NS_UNAVAILABLE;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphOperation_h */
