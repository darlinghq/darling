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

#ifndef MPSGraphSparseOps_h
#define MPSGraphSparseOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

typedef NS_ENUM(uint64_t, MPSGraphSparseStorageType) {
    MPSGraphSparseStorageCOO = 0,
    MPSGraphSparseStorageCSC = 1,
    MPSGraphSparseStorageCSR = 2,
} MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0))
@interface MPSGraphCreateSparseOpDescriptor : MPSGraphObject <NSCopying>
{
@private
    MPSGraphSparseStorageType _sparseStorageType;
    MPSDataType _dataType;
}
@property (nonatomic, readwrite) MPSGraphSparseStorageType sparseStorageType;
@property (nonatomic, readwrite) MPSDataType dataType;
+ (nullable instancetype)descriptorWithStorageType:(MPSGraphSparseStorageType)sparseStorageType
                                          dataType:(MPSDataType)dataType;
@end

@interface MPSGraph (MPSGraphSparseOps)

- (MPSGraphTensor *)sparseTensorWithDescriptor:(MPSGraphCreateSparseOpDescriptor *)sparseDescriptor
                                       tensors:(NSArray<MPSGraphTensor *> *)inputTensorArray
                                         shape:(MPSShape *)shape
                                          name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)sparseTensorWithType:(MPSGraphSparseStorageType)sparseStorageType
                                 tensors:(NSArray<MPSGraphTensor *> *)inputTensorArray
                                   shape:(MPSShape *)shape
                                dataType:(MPSDataType)dataType
                                    name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphSparseOps_h */
