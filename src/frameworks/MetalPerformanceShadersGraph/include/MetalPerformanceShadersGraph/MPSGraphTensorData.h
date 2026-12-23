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

#ifndef MPSGraphTensorData_h
#define MPSGraphTensorData_h

#import <MetalPerformanceShadersGraph/MPSGraphCore.h>
#import <MetalPerformanceShadersGraph/MPSGraphDevice.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphTensorData : MPSGraphObject
{
@private
    MPSShape *_shape;
    MPSDataType _dataType;
    MPSGraphDevice *_device;
    NSData *_data;
    id<MTLBuffer> _buffer;
    NSUInteger _rowBytes;
    MPSNDArray *_ndarray;
    id _backingObject;
}

@property (readonly, copy, nonatomic) MPSShape *shape;
@property (readonly, nonatomic) MPSDataType dataType;
@property (readonly, nonatomic) MPSGraphDevice *device;

- (instancetype)initWithDevice:(MPSGraphDevice *)device
                          data:(NSData *)data
                         shape:(MPSShape *)shape
                      dataType:(MPSDataType)dataType;

- (instancetype)initWithMTLBuffer:(id<MTLBuffer>)buffer
                            shape:(MPSShape *)shape
                         dataType:(MPSDataType)dataType;

- (instancetype)initWithMTLBuffer:(id<MTLBuffer>)buffer
                            shape:(MPSShape *)shape
                         dataType:(MPSDataType)dataType
                         rowBytes:(NSUInteger)rowBytes
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (instancetype)initWithMPSMatrix:(MPSMatrix *)matrix;
- (instancetype)initWithMPSMatrix:(MPSMatrix *)matrix rank:(NSUInteger)rank;
- (instancetype)initWithMPSVector:(MPSVector *)vector;
- (instancetype)initWithMPSVector:(MPSVector *)vector rank:(NSUInteger)rank;
- (instancetype)initWithMPSNDArray:(MPSNDArray *)ndarray;
- (instancetype)initWithMPSImageBatch:(MPSImageBatch *)imageBatch;
- (instancetype)initWithMTLTensor:(id<MTLTensor>)tensor
    MPS_AVAILABLE_STARTING(macos(16.0), ios(19.0), tvos(19.0));

- (nullable MPSNDArray *)mpsndarray;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphTensorData_h */
