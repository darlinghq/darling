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

#import "MPSGraphInternal.h"
#import "MPSGraphRun.h"
#import <MetalPerformanceShaders/MPSNDArray.h>

#include <string.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@protocol _MPSGraphBackingObjectLike <NSObject>
@optional
- (id<MTLDevice>)device;
- (MPSDataType)dataType;
- (MPSShape *)shape;
- (NSUInteger)length;
- (NSUInteger)rows;
- (NSUInteger)columns;
- (NSUInteger)numberOfDimensions;
- (NSUInteger)lengthOfDimension:(NSUInteger)dimensionIndex;
- (NSUInteger)width;
- (NSUInteger)height;
- (NSUInteger)featureChannels;
- (NSUInteger)featureChannelFormat;
- (id)descriptor;
- (id<MTLBuffer>)data;
- (id)matrixDescriptor;
- (NSUInteger)rowBytes;
- (NSUInteger)offset;
@end

static MPSDataType _MPSGraphDataTypeFromImageFormat(NSUInteger fmt)
{
    switch (fmt) {
        case 1: /* MPSImageFeatureChannelFormatUnorm8 */
        case 2: /* MPSImageFeatureChannelFormatUnorm16 */
        case 4: /* MPSImageFeatureChannelFormatFloat32 */
            return MPSDataTypeFloat32;
        case 3: /* MPSImageFeatureChannelFormatFloat16 */
            return MPSDataTypeFloat16;
        default:
            return MPSDataTypeInvalid;
    }
}

static MPSShape *_MPSGraphShapeWithLeadingOnes(MPSShape *baseShape, NSUInteger targetRank)
{
    if (baseShape == nil || targetRank < 1 || targetRank > 16) {
        return nil;
    }
    NSUInteger baseCount = [baseShape count];
    if (targetRank < baseCount) {
        if (baseCount == 2 && targetRank == 1) {
            NSUInteger r = [baseShape[0] unsignedIntegerValue];
            NSUInteger c = [baseShape[1] unsignedIntegerValue];
            if (r == 1) {
                return @[ baseShape[1] ];
            }
            if (c == 1) {
                return @[ baseShape[0] ];
            }
        }
        return nil;
    }
    NSMutableArray<NSNumber *> *result = [NSMutableArray arrayWithCapacity:targetRank];
    for (NSUInteger i = 0; i < targetRank - baseCount; i++) {
        [result addObject:@1];
    }
    [result addObjectsFromArray:baseShape];
    return [[result copy] autorelease];
}

@interface MPSGraphTensorData (MPSGraphRunPacking)
- (NSData *)_packedBytes;
@end

@implementation MPSGraphTensorData

- (instancetype)init
{
    [self release];
    return nil;
}

- (instancetype)initWithDevice:(MPSGraphDevice *)device
                          data:(NSData *)data
                         shape:(MPSShape *)shape
                      dataType:(MPSDataType)dataType
{
    NSUInteger requiredBytes = 0;
    if (device == nil || data == nil || shape == nil ||
        !MPSGraphByteSizeForShapeAndDataType(shape, dataType, &requiredBytes) ||
        [data length] < requiredBytes) {
        [self release];
        return nil;
    }

    self = [super init];
    if (self != nil) {
        _device = [device retain];
        _data = [data copy];
        _shape = [shape copy];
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
    NSUInteger bits = 0;
    NSUInteger requiredBytes = 0;
    if (buffer == nil || shape == nil ||
        !MPSGraphDataTypeBitWidth(dataType, &bits) ||
        !MPSGraphByteSizeForShapeAndDataType(shape, dataType, &requiredBytes)) {
        [self release];
        return nil;
    }

    if (rowBytes != 0) {
        if (bits >= 8 && (rowBytes % (bits / 8)) != 0) {
            [self release];
            return nil;
        }
        NSUInteger rank = [shape count];
        if (rank > 0) {
            uint64_t lastDim = (uint64_t)[shape[rank - 1] unsignedIntegerValue];
            uint64_t rowBits = 0;
            if (__builtin_mul_overflow(lastDim, (uint64_t)bits, &rowBits)) {
                [self release];
                return nil;
            }
            uint64_t minRowBytes = (rowBits + 7ULL) >> 3;
            if ((uint64_t)rowBytes < minRowBytes) {
                [self release];
                return nil;
            }
            uint64_t outerRows = 1;
            for (NSUInteger i = 0; i < rank - 1; i++) {
                uint64_t dim = (uint64_t)[shape[i] unsignedIntegerValue];
                if (__builtin_mul_overflow(outerRows, dim, &outerRows)) {
                    [self release];
                    return nil;
                }
            }
            uint64_t stridedBytes = 0;
            if (__builtin_mul_overflow(outerRows, (uint64_t)rowBytes, &stridedBytes) ||
                stridedBytes > (uint64_t)NSUIntegerMax) {
                [self release];
                return nil;
            }
            requiredBytes = (NSUInteger)stridedBytes;
        }
    }

    if ([(id)buffer respondsToSelector:@selector(length)]) {
        NSUInteger bufLen = [(id<_MPSGraphBackingObjectLike>)buffer length];
        if (bufLen < requiredBytes) {
            [self release];
            return nil;
        }
    }

    self = [super init];
    if (self != nil) {
        id<MTLDevice> mtlDevice = nil;
        if ([(id)buffer respondsToSelector:@selector(device)]) {
            mtlDevice = [(id<_MPSGraphBackingObjectLike>)buffer device];
        }
        _device = [[MPSGraphDevice deviceWithMTLDevice:mtlDevice] retain];
        _buffer = [(id)buffer retain];
        _shape = [shape copy];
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
                                 shape:(MPSShape *)shape
                              dataType:(MPSDataType)dataType
                           metalDevice:(id<MTLDevice>)metalDevice
{
    if (backingObject == nil || shape == nil ||
        !MPSGraphByteSizeForShapeAndDataType(shape, dataType, NULL)) {
        [self release];
        return nil;
    }

    self = [super init];
    if (self != nil) {
        _device = [[MPSGraphDevice deviceWithMTLDevice:metalDevice] retain];
        _shape = [shape copy];
        _dataType = dataType;
        _data = nil;
        _buffer = nil;
        _rowBytes = 0;
        _ndarray = [ndarray retain];
        _backingObject = [backingObject retain];
    }
    return self;
}

- (MPSDataType)_extractDataTypeFromObject:(id)obj
{
    if ([obj respondsToSelector:@selector(dataType)]) {
        return [(id<_MPSGraphBackingObjectLike>)obj dataType];
    }
    if ([obj respondsToSelector:@selector(descriptor)]) {
        id desc = [(id<_MPSGraphBackingObjectLike>)obj descriptor];
        if (desc != nil && [desc respondsToSelector:@selector(dataType)]) {
            return [(id<_MPSGraphBackingObjectLike>)desc dataType];
        }
    }
    return MPSDataTypeInvalid;
}

- (instancetype)initWithMPSMatrix:(MPSMatrix *)matrix
{
    return [self initWithMPSMatrix:matrix rank:2];
}

- (instancetype)initWithMPSMatrix:(MPSMatrix *)matrix rank:(NSUInteger)rank
{
    if (matrix == nil || rank < 1 || rank > 16 ||
        ![(id)matrix respondsToSelector:@selector(rows)] ||
        ![(id)matrix respondsToSelector:@selector(columns)]) {
        [self release];
        return nil;
    }
    id<_MPSGraphBackingObjectLike> obj = (id<_MPSGraphBackingObjectLike>)matrix;
    MPSShape *baseShape = @[ @([obj rows]), @([obj columns]) ];
    MPSShape *shape = _MPSGraphShapeWithLeadingOnes(baseShape, rank);
    MPSDataType dt = [self _extractDataTypeFromObject:matrix];
    id<MTLDevice> dev = [(id)matrix respondsToSelector:@selector(device)] ? [obj device] : nil;
    return [self _initWithBackingObject:matrix ndarray:nil shape:shape dataType:dt metalDevice:dev];
}

- (instancetype)initWithMPSVector:(MPSVector *)vector
{
    return [self initWithMPSVector:vector rank:1];
}

- (instancetype)initWithMPSVector:(MPSVector *)vector rank:(NSUInteger)rank
{
    if (vector == nil || rank < 1 || rank > 16 ||
        ![(id)vector respondsToSelector:@selector(length)]) {
        [self release];
        return nil;
    }
    id<_MPSGraphBackingObjectLike> obj = (id<_MPSGraphBackingObjectLike>)vector;
    MPSShape *baseShape = @[ @([obj length]) ];
    MPSShape *shape = _MPSGraphShapeWithLeadingOnes(baseShape, rank);
    MPSDataType dt = [self _extractDataTypeFromObject:vector];
    id<MTLDevice> dev = [(id)vector respondsToSelector:@selector(device)] ? [obj device] : nil;
    return [self _initWithBackingObject:vector ndarray:nil shape:shape dataType:dt metalDevice:dev];
}

- (instancetype)initWithMPSNDArray:(MPSNDArray *)ndarray
{
    if (ndarray == nil) {
        [self release];
        return nil;
    }
    id<_MPSGraphBackingObjectLike> obj = (id<_MPSGraphBackingObjectLike>)ndarray;
    MPSShape *shape = nil;
    if ([(id)ndarray respondsToSelector:@selector(shape)]) {
        shape = [obj shape];
    } else if ([(id)ndarray respondsToSelector:@selector(numberOfDimensions)] &&
               [(id)ndarray respondsToSelector:@selector(lengthOfDimension:)]) {
        NSUInteger ndim = [obj numberOfDimensions];
        NSMutableArray<NSNumber *> *dims = [NSMutableArray arrayWithCapacity:ndim];
        // dimension 0 of an MPSNDArray is the fastest one, the last of a tensor shape
        for (NSUInteger i = ndim; i-- > 0;) {
            [dims addObject:@([obj lengthOfDimension:i])];
        }
        shape = dims;
    }
    MPSDataType dt = [self _extractDataTypeFromObject:ndarray];
    id<MTLDevice> dev = [(id)ndarray respondsToSelector:@selector(device)] ? [obj device] : nil;
    return [self _initWithBackingObject:ndarray ndarray:ndarray shape:shape dataType:dt metalDevice:dev];
}

- (instancetype)initWithMPSImageBatch:(MPSImageBatch *)imageBatch
{
    if (imageBatch == nil || ![imageBatch isKindOfClass:[NSArray class]] || [imageBatch count] == 0) {
        [self release];
        return nil;
    }
    id firstImage = [imageBatch firstObject];
    if (firstImage == nil ||
        ![firstImage respondsToSelector:@selector(height)] ||
        ![firstImage respondsToSelector:@selector(width)] ||
        ![firstImage respondsToSelector:@selector(featureChannels)]) {
        [self release];
        return nil;
    }
    id<_MPSGraphBackingObjectLike> img = (id<_MPSGraphBackingObjectLike>)firstImage;
    MPSShape *shape = @[ @([imageBatch count]), @([img height]), @([img width]), @([img featureChannels]) ];
    MPSDataType dt = [self _extractDataTypeFromObject:firstImage];
    if (dt == MPSDataTypeInvalid && [firstImage respondsToSelector:@selector(featureChannelFormat)]) {
        dt = _MPSGraphDataTypeFromImageFormat([img featureChannelFormat]);
    }
    id<MTLDevice> dev = [firstImage respondsToSelector:@selector(device)] ? [img device] : nil;
    return [self _initWithBackingObject:imageBatch ndarray:nil shape:shape dataType:dt metalDevice:dev];
}

- (instancetype)initWithMTLTensor:(id<MTLTensor>)tensor
{
    if (tensor == nil || ![(id)tensor respondsToSelector:@selector(shape)]) {
        [self release];
        return nil;
    }
    id<_MPSGraphBackingObjectLike> obj = (id<_MPSGraphBackingObjectLike>)tensor;
    MPSShape *shape = [obj shape];
    MPSDataType dt = [self _extractDataTypeFromObject:tensor];
    id<MTLDevice> dev = [(id)tensor respondsToSelector:@selector(device)] ? [obj device] : nil;
    return [self _initWithBackingObject:tensor ndarray:nil shape:shape dataType:dt metalDevice:dev];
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
    @synchronized(self) {
        if (_ndarray == nil)
            _ndarray = [self _makeNDArray];
        return [[_ndarray retain] autorelease];
    }
}

// An MPSNDArray with the elements: a view of a packed Metal buffer, otherwise a copy.
- (MPSNDArray *)_makeNDArray
{
    MPSShape *shape = _shape.count > 0 ? _shape : @[ @1 ];
    MPSNDArrayDescriptor *descriptor = [MPSNDArrayDescriptor descriptorWithDataType:_dataType shape:shape];
    if (descriptor == nil)
        return nil;
    if (_buffer != nil && _rowBytes == 0)
        return [[MPSNDArray alloc] initWithBuffer:_buffer offset:0 descriptor:descriptor];

    NSData *bytes = [self _packedBytes];
    id<MTLDevice> device = _device.metalDevice;
    if (device == nil && _buffer != nil)
        device = _buffer.device;
    id<MTLDevice> created = nil;
    if (device == nil)
        device = created = MTLCreateSystemDefaultDevice();
    MPSNDArray *array = (bytes != nil && device != nil)
        ? [[MPSNDArray alloc] initWithDevice:device descriptor:descriptor] : nil;
    [(id)created release];
    if (array != nil)
        [array writeBytes:(void *)bytes.bytes strideBytes:NULL];
    return array;
}

@end

@implementation MPSGraphTensorData (MPSGraphRun)

- (NSUInteger)_packedLength
{
    NSUInteger length = 0;
    if (!MPSGraphByteSizeForShapeAndDataType(_shape, _dataType, &length))
        return 0;
    return length;
}

// Copies rows of rowLength bytes, rowStride apart in src, into packed dst.
static void packRows(uint8_t *dst, const uint8_t *src, NSUInteger rows, NSUInteger rowLength, NSUInteger rowStride)
{
    for (NSUInteger r = 0; r < rows; r++)
        memcpy(dst + r * rowLength, src + r * rowStride, rowLength);
}

// The elements packed in host memory, or nil when they cannot be read on the CPU.
- (NSData *)_packedBytes
{
    NSUInteger length = [self _packedLength];
    NSUInteger rank = _shape.count;
    NSUInteger rowLength = 0;
    if (rank > 0)
        MPSGraphByteSizeForShapeAndDataType(@[ _shape[rank - 1] ], _dataType, &rowLength);
    NSUInteger rows = rowLength > 0 ? length / rowLength : 0;

    if (_data != nil)
        return [NSData dataWithBytes:_data.bytes length:length];
    if (_buffer != nil) {
        const uint8_t *contents = [_buffer contents];
        if (contents == NULL)
            return nil;
        if (_rowBytes == 0 || rank == 0)
            return [NSData dataWithBytes:contents length:length];
        NSMutableData *data = [NSMutableData dataWithLength:length];
        packRows(data.mutableBytes, contents, rows, rowLength, _rowBytes);
        return data;
    }
    if (_ndarray != nil) {
        NSMutableData *data = [NSMutableData dataWithLength:length];
        [_ndarray readBytes:data.mutableBytes strideBytes:NULL];
        return data;
    }
    id<_MPSGraphBackingObjectLike> object = _backingObject;
    if ([object respondsToSelector:@selector(data)] && [object respondsToSelector:@selector(rows)] &&
        [object respondsToSelector:@selector(matrixDescriptor)]) {
        // MPSMatrix: rows of rowBytes in its buffer
        id<MTLBuffer> buffer = [object data];
        id<_MPSGraphBackingObjectLike> descriptor = [object matrixDescriptor];
        NSUInteger rowBytes = [descriptor respondsToSelector:@selector(rowBytes)] ? [descriptor rowBytes] : rowLength;
        NSUInteger offset = [object respondsToSelector:@selector(offset)] ? [object offset] : 0;
        const uint8_t *contents = [buffer contents];
        if (contents == NULL || rowLength == 0)
            return nil;
        NSMutableData *data = [NSMutableData dataWithLength:length];
        packRows(data.mutableBytes, contents + offset, rows, rowLength, rowBytes);
        return data;
    }
    if ([object respondsToSelector:@selector(data)] && [object respondsToSelector:@selector(length)]) {
        // MPSVector: consecutive elements in its buffer
        id<MTLBuffer> buffer = [object data];
        NSUInteger offset = [object respondsToSelector:@selector(offset)] ? [object offset] : 0;
        const uint8_t *contents = [buffer contents];
        if (contents == NULL)
            return nil;
        return [NSData dataWithBytes:contents + offset length:length];
    }
    return nil;
}

- (BOOL)_getValue:(MPSGraphValue *)value
        hostReady:(BOOL *)hostReady
          encoder:(MPSGraphEncoder *)encoder
            error:(NSError **)error
{
    value->type = MPSGraphTypeFromShape(_dataType, _shape);
    value->offset = 0;
    *hostReady = NO;
    if (MPSGraphElementSize(_dataType) == 0) {
        if (error != NULL)
            *error = MPSGraphMakeError(@"fed tensor data has a data type kernels cannot read (0x%x)", (unsigned)_dataType);
        return NO;
    }
    if (_buffer != nil && _rowBytes == 0 && _buffer.device == [encoder device]) {
        value->buffer = _buffer;
        *hostReady = [_buffer contents] != NULL;
        return YES;
    }
    NSData *bytes = [self _packedBytes];
    NSUInteger length = [self _packedLength];
    id<MTLBuffer> buffer = bytes != nil ? [encoder bufferWithLength:length] : nil;
    if (buffer == nil || [buffer contents] == NULL) {
        if (error != NULL)
            *error = MPSGraphMakeError(@"the elements of fed tensor data cannot be read");
        return NO;
    }
    memcpy([buffer contents], bytes.bytes, length);
    value->buffer = buffer;
    *hostReady = YES;
    return YES;
}

- (BOOL)_getWritableValue:(MPSGraphValue *)value
{
    if (_buffer == nil || _rowBytes != 0)
        return NO;
    value->type = MPSGraphTypeFromShape(_dataType, _shape);
    value->buffer = _buffer;
    value->offset = 0;
    return YES;
}

- (BOOL)_canWriteBytesLater
{
    return _data != nil || _ndarray != nil;
}

- (void)_writeBytesLater:(const void *)bytes length:(NSUInteger)length
{
    @synchronized(self) {
        if (_ndarray != nil) {
            [_ndarray writeBytes:(void *)bytes strideBytes:NULL];
        } else if (_data != nil) {
            NSData *data = [[NSData alloc] initWithBytes:bytes length:length];
            [_data release];
            _data = data;
        }
    }
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
