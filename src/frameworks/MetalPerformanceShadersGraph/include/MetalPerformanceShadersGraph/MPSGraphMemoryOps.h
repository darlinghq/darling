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

#ifndef MPSGraphMemoryOps_h
#define MPSGraphMemoryOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphVariableOp : MPSGraphOperation

@property (readonly, nonnull, nonatomic) MPSShape *shape;
@property (readonly, nonatomic) MPSDataType dataType;

@end

@interface MPSGraph (MemoryOps)

- (MPSGraphTensor *)placeholderWithShape:(MPSShape * _Nullable)shape
                                dataType:(MPSDataType)dataType
                                    name:(NSString * _Nullable)name;

- (MPSGraphTensor *)placeholderWithShape:(MPSShape * _Nullable)shape
                                    name:(NSString * _Nullable)name;

- (MPSGraphTensor *)constantWithData:(NSData *)data
                               shape:(MPSShape *)shape
                            dataType:(MPSDataType)dataType;

- (MPSGraphTensor *)constantWithScalar:(double)scalar
                              dataType:(MPSDataType)dataType;

- (MPSGraphTensor *)constantWithScalar:(double)scalar
                                 shape:(MPSShape *)shape
                              dataType:(MPSDataType)dataType;

- (MPSGraphTensor *)variableWithData:(NSData *)data
                               shape:(MPSShape *)shape
                            dataType:(MPSDataType)dataType
                                name:(NSString * _Nullable)name;

- (MPSGraphTensor *)variableFromTensorWithTensor:(MPSGraphTensor *)tensor
                                            name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(15.0), ios(18.0), tvos(18.0));

- (MPSGraphTensor *)readVariable:(MPSGraphTensor *)variable
                            name:(NSString * _Nullable)name;

- (MPSGraphOperation *)assignVariable:(MPSGraphTensor *)variable
                    withValueOfTensor:(MPSGraphTensor *)tensor
                                 name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphMemoryOps_h */
