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

#import <MetalPerformanceShadersGraph/MPSGraphTensorData.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@implementation MPSGraphTensorData

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _shape = [[NSArray alloc] init];
        _dataType = MPSDataTypeInvalid;
        _device = [[MPSGraphDevice deviceWithMTLDevice:nil] retain];
        _data = nil;
        _buffer = nil;
        _rowBytes = 0;
        _ndarray = nil;
        _backingObject = nil;
    }
    return self;
}

- (instancetype)initWithDevice:(MPSGraphDevice *)device
                          data:(NSData *)data
                         shape:(MPSShape *)shape
                      dataType:(MPSDataType)dataType
{
    self = [super init];
    if (self != nil) {
        _device = device != nil ? [device retain] : [[MPSGraphDevice deviceWithMTLDevice:nil] retain];
        _data = data != nil ? [data copy] : [[NSData alloc] init];
        _shape = shape != nil ? [shape copy] : [[NSArray alloc] init];
        _dataType = dataType;
        _buffer = nil;
        _rowBytes = 0;
        _ndarray = nil;
        _backingObject = nil;
    }
    return self;
}

- (instancetype)initWithMTLBuffer:(id<MTLBuffer>)buffer
                            shape:(MPSShape *)shape
                         dataType:(MPSDataType)dataType
{
    return [self initWithMTLBuffer:buffer shape:shape dataType:dataType rowBytes:0];
}

- (instancetype)initWithMTLBuffer:(id<MTLBuffer>)buffer
                            shape:(MPSShape *)shape
                         dataType:(MPSDataType)dataType
                         rowBytes:(NSUInteger)rowBytes
{
    self = [super init];
    if (self != nil) {
        id<MTLDevice> mtlDevice = nil;
        if (buffer != nil && [(id)buffer respondsToSelector:@selector(device)]) {
            mtlDevice = [(id)buffer performSelector:@selector(device)];
        }
        _device = [[MPSGraphDevice deviceWithMTLDevice:mtlDevice] retain];
        _buffer = [(id)buffer retain];
        _shape = shape != nil ? [shape copy] : [[NSArray alloc] init];
        _dataType = dataType;
        _rowBytes = rowBytes;
        _data = nil;
        _ndarray = nil;
        _backingObject = nil;
    }
    return self;
}

- (instancetype)_initWithBackingObject:(id)backingObject
                               ndarray:(MPSNDArray *)ndarray
{
    self = [super init];
    if (self != nil) {
        _device = [[MPSGraphDevice deviceWithMTLDevice:nil] retain];
        _shape = [[NSArray alloc] init];
        _dataType = MPSDataTypeInvalid;
        _data = nil;
        _buffer = nil;
        _rowBytes = 0;
        _ndarray = [ndarray retain];
        _backingObject = [backingObject retain];
    }
    return self;
}

- (instancetype)initWithMPSMatrix:(MPSMatrix *)matrix
{
    return [self _initWithBackingObject:matrix ndarray:nil];
}

- (instancetype)initWithMPSMatrix:(MPSMatrix *)matrix rank:(NSUInteger)rank
{
    (void)rank;
    return [self _initWithBackingObject:matrix ndarray:nil];
}

- (instancetype)initWithMPSVector:(MPSVector *)vector
{
    return [self _initWithBackingObject:vector ndarray:nil];
}

- (instancetype)initWithMPSVector:(MPSVector *)vector rank:(NSUInteger)rank
{
    (void)rank;
    return [self _initWithBackingObject:vector ndarray:nil];
}

- (instancetype)initWithMPSNDArray:(MPSNDArray *)ndarray
{
    return [self _initWithBackingObject:ndarray ndarray:ndarray];
}

- (instancetype)initWithMPSImageBatch:(MPSImageBatch *)imageBatch
{
    return [self _initWithBackingObject:imageBatch ndarray:nil];
}

- (instancetype)initWithMTLTensor:(id<MTLTensor>)tensor
{
    return [self _initWithBackingObject:tensor ndarray:nil];
}

- (void)dealloc
{
    [_shape release];
    [_device release];
    [_data release];
    [(id)_buffer release];
    [_ndarray release];
    [_backingObject release];
    [super dealloc];
}

- (MPSShape *)shape
{
    return [[_shape copy] autorelease];
}

- (MPSDataType)dataType
{
    return _dataType;
}

- (MPSGraphDevice *)device
{
    return [[_device retain] autorelease];
}

- (MPSNDArray *)mpsndarray
{
    return [[_ndarray retain] autorelease];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
