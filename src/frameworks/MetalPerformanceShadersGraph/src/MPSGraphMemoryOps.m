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

// MPSGraphMemoryOps: placeholders (fed by the caller), constants and variables (buffers the
// operation keeps per Metal device), reading and assigning variables.

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphMemoryOps.h>

#include <math.h>
#include <string.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

static BOOL fail(NSError **error, NSError *value)
{
    if (error != NULL)
        *error = value;
    return NO;
}

// The output type recorded in the attributes "shape" and "dataType".
static BOOL inferFromAttributes(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                                MPSGraphTypeList *outputs, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    MPSGraphTypeInfo type = MPSGraphTypeFromShape((MPSDataType)[attributes[@"dataType"] unsignedIntValue],
                                                  attributes[@"shape"]);
    NSData *data = attributes[@"data"];
    if (data != nil && ![attributes[@"variable"] boolValue])
        type.hostData = data.bytes;
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

// The operation's buffer for the encoder's device, made from its "data" the first time.
static id<MTLBuffer> bufferForDevice(MPSGraphOperation *op, id<MTLDevice> device)
{
    NSMutableDictionary *state = MPSGraphOperationState(op);
    NSValue *key = [NSValue valueWithPointer:(const void *)device];
    @synchronized(op) {
        id<MTLBuffer> buffer = state[key];
        if (buffer == nil) {
            NSData *data = MPSGraphOperationAttributes(op)[@"data"];
            buffer = data.length > 0
                ? [device newBufferWithBytes:data.bytes length:data.length options:MTLResourceStorageModeShared]
                : [device newBufferWithLength:1 options:MTLResourceStorageModeShared];
            if (buffer == nil)
                return nil;
            state[key] = buffer;
            [(id)buffer release];
        }
        return [[(id)buffer retain] autorelease];
    }
}

static BOOL provideConstant(MPSGraphEncoder *encoder, MPSGraphOperation *op, MPSGraphValue *output,
                            BOOL *hostReady, NSError **error)
{
    output->buffer = bufferForDevice(op, [encoder device]);
    output->offset = 0;
    if (output->buffer == nil)
        return fail(error, MPSGraphMakeError(@"cannot allocate the buffer of constant %@", op.name));
    // a constant's buffer is never written, so its contents are its value
    *hostReady = YES;
    return YES;
}

static BOOL provideVariable(MPSGraphEncoder *encoder, MPSGraphOperation *op, MPSGraphValue *output,
                            BOOL *hostReady, NSError **error)
{
    output->buffer = bufferForDevice(op, [encoder device]);
    output->offset = 0;
    if (output->buffer == nil)
        return fail(error, MPSGraphMakeError(@"cannot allocate the buffer of variable %@", op.name));
    // assignments still in flight on the GPU may change it
    *hostReady = NO;
    return YES;
}

static BOOL inferSameAsInput(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                             MPSGraphTypeList *outputs, NSError **error)
{
    if (inputCount != 1)
        return fail(error, MPSGraphMakeError(@"expected one operand"));
    MPSGraphTypeInfo type = inputs[0];
    type.hostData = NULL;
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeCopy(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                       NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    return MPSGraphEncodeContiguousCopy(encoder, &inputs[0], &outputs[0], error);
}

static BOOL inferAssign(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    if (inputCount != 2)
        return fail(error, MPSGraphMakeError(@"assignVariable takes a variable and a value"));
    int64_t variableCount = MPSGraphTypeElementCount(&inputs[0]);
    int64_t valueCount = MPSGraphTypeElementCount(&inputs[1]);
    if (variableCount >= 0 && valueCount >= 0 && variableCount != valueCount)
        return fail(error, MPSGraphMakeError(@"cannot assign %lld elements to a variable of %lld",
                                             (long long)valueCount, (long long)variableCount));
    return YES;
}

static BOOL encodeAssign(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    return MPSGraphEncodeContiguousCopy(encoder, &inputs[1], &inputs[0], error);
}

static const MPSGraphKernel kMemoryKernels[] = {
    { "placeholder", MPSGraphKernelMustBeFed, inferFromAttributes, NULL, NULL, NULL, NULL },
    { "constant", 0, inferFromAttributes, NULL, provideConstant, NULL, NULL },
    { "variable", 0, inferFromAttributes, NULL, provideVariable, NULL, NULL },
    // a read takes a copy, so that it keeps the value the variable had at this point of the run
    { "readVariable", 0, inferSameAsInput, encodeCopy, NULL, NULL, NULL },
    { "assignVariable", MPSGraphKernelSideEffect, inferAssign, encodeAssign, NULL, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kMemoryKernels)

// Elements of a scalar converted to a data type, repeated count times.
static NSData *filledData(double scalar, MPSDataType dataType, NSUInteger count)
{
    size_t size = MPSGraphElementSize(dataType);
    if (size == 0)
        return nil;
    NSMutableData *data = [NSMutableData dataWithLength:size * count];
    uint8_t element[8];
    switch (dataType) {
        case MPSDataTypeFloat32: { float v = (float)scalar; memcpy(element, &v, 4); break; }
        case MPSDataTypeFloat16: { _Float16 v = (_Float16)scalar; memcpy(element, &v, 2); break; }
        case MPSDataTypeBFloat16: {
            float f = (float)scalar;
            uint32_t bits;
            memcpy(&bits, &f, 4);
            uint16_t v = (uint16_t)((bits + 0x7fff + ((bits >> 16) & 1)) >> 16);
            memcpy(element, &v, 2);
            break;
        }
        case MPSDataTypeInt8: { int8_t v = (int8_t)scalar; memcpy(element, &v, 1); break; }
        case MPSDataTypeInt16: { int16_t v = (int16_t)scalar; memcpy(element, &v, 2); break; }
        case MPSDataTypeInt32: { int32_t v = (int32_t)scalar; memcpy(element, &v, 4); break; }
        case MPSDataTypeInt64: { int64_t v = (int64_t)scalar; memcpy(element, &v, 8); break; }
        case MPSDataTypeUInt8: { uint8_t v = (uint8_t)scalar; memcpy(element, &v, 1); break; }
        case MPSDataTypeUInt16: { uint16_t v = (uint16_t)scalar; memcpy(element, &v, 2); break; }
        case MPSDataTypeUInt32: { uint32_t v = (uint32_t)scalar; memcpy(element, &v, 4); break; }
        case MPSDataTypeUInt64: { uint64_t v = (uint64_t)scalar; memcpy(element, &v, 8); break; }
        case MPSDataTypeBool: element[0] = scalar != 0.0 ? 1 : 0; break;
        default: return nil;
    }
    uint8_t *bytes = data.mutableBytes;
    for (NSUInteger i = 0; i < count; i++)
        memcpy(bytes + i * size, element, size);
    return data;
}

static NSUInteger staticElementCount(MPSShape *shape, BOOL *ok)
{
    NSUInteger count = 1;
    *ok = shape != nil;
    for (NSNumber *dim in shape) {
        if (dim.longLongValue < 0) {
            *ok = NO;
            return 0;
        }
        count *= dim.unsignedIntegerValue;
    }
    return count;
}

@implementation MPSGraphVariableOp

- (MPSShape *)shape
{
    return MPSGraphOperationAttributes(self)[@"shape"] ?: @[];
}

- (MPSDataType)dataType
{
    return (MPSDataType)[MPSGraphOperationAttributes(self)[@"dataType"] unsignedIntValue];
}

@end

@implementation MPSGraph (MemoryOps)

- (MPSGraphTensor *)placeholderWithShape:(MPSShape *)shape
                                dataType:(MPSDataType)dataType
                                    name:(NSString *)name
{
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithObject:@(dataType) forKey:@"dataType"];
    if (shape != nil)
        attributes[@"shape"] = [[shape copy] autorelease];
    MPSGraphTensor *tensor = [self _tensorWithKernel:"placeholder" inputs:@[] attributes:attributes name:name];
    @synchronized(self) {
        [_placeholderTensors addObject:tensor];
    }
    return tensor;
}

- (MPSGraphTensor *)placeholderWithShape:(MPSShape *)shape
                                    name:(NSString *)name
{
    return [self placeholderWithShape:shape dataType:MPSDataTypeFloat32 name:name];
}

- (MPSGraphTensor *)_constantWithData:(NSData *)data shape:(MPSShape *)shape dataType:(MPSDataType)dataType
{
    NSDictionary *attributes = @{
        @"data": data != nil ? [[data copy] autorelease] : [NSData data],
        @"shape": shape != nil ? [[shape copy] autorelease] : @[],
        @"dataType": @(dataType),
    };
    BOOL ok = NO;
    NSUInteger count = staticElementCount(shape, &ok);
    if (!ok || data == nil || data.length < count * MPSGraphElementSize(dataType) || MPSGraphElementSize(dataType) == 0) {
        NSLog(@"MPSGraph: constant data of %lu bytes does not fill shape %@ of data type 0x%x",
              (unsigned long)data.length, shape, (unsigned)dataType);
    }
    return [self _tensorWithKernel:"constant" inputs:@[] attributes:attributes name:nil];
}

- (MPSGraphTensor *)constantWithData:(NSData *)data
                               shape:(MPSShape *)shape
                            dataType:(MPSDataType)dataType
{
    return [self _constantWithData:data shape:shape dataType:dataType];
}

- (MPSGraphTensor *)constantWithScalar:(double)scalar
                              dataType:(MPSDataType)dataType
{
    // a one-element tensor of shape [1]
    return [self constantWithScalar:scalar shape:@[ @1 ] dataType:dataType];
}

- (MPSGraphTensor *)constantWithScalar:(double)scalar
                                 shape:(MPSShape *)shape
                              dataType:(MPSDataType)dataType
{
    BOOL ok = NO;
    NSUInteger count = staticElementCount(shape, &ok);
    return [self _constantWithData:filledData(scalar, dataType, ok ? count : 0) shape:shape dataType:dataType];
}

- (MPSGraphTensor *)_variableWithData:(NSData *)data
                                shape:(MPSShape *)shape
                             dataType:(MPSDataType)dataType
                                 name:(NSString *)name
{
    NSDictionary *attributes = @{
        @"data": data != nil ? [[data copy] autorelease] : [NSData data],
        @"shape": shape != nil ? [[shape copy] autorelease] : @[],
        @"dataType": @(dataType),
        @"variable": @YES,
    };
    MPSGraphOperation *op = [self _addOperationOfClass:[MPSGraphVariableOp class]
                                                kernel:"variable"
                                                inputs:@[]
                                            attributes:attributes
                                                  name:name];
    return op.outputTensors.count > 0 ? op.outputTensors[0] : MPSGraphInvalidOutput(op);
}

- (MPSGraphTensor *)variableWithData:(NSData *)data
                               shape:(MPSShape *)shape
                            dataType:(MPSDataType)dataType
                                name:(NSString *)name
{
    return [self _variableWithData:data shape:shape dataType:dataType name:name];
}

- (MPSGraphTensor *)variableFromTensorWithTensor:(MPSGraphTensor *)tensor
                                            name:(NSString *)name
{
    // The initial value is taken when the graph is built, so it must be a constant.
    NSData *data = nil;
    const MPSGraphKernel *kernel = MPSGraphOperationKernel(tensor.operation);
    if (kernel != NULL && strcmp(kernel->name, "constant") == 0)
        data = MPSGraphOperationAttributes(tensor.operation)[@"data"];
    else
        NSLog(@"MPSGraph: variableFromTensorWithTensor: needs a constant tensor for the initial value");
    return [self _variableWithData:data shape:tensor.shape dataType:tensor.dataType name:name];
}

- (MPSGraphTensor *)readVariable:(MPSGraphTensor *)variable
                            name:(NSString *)name
{
    return [self _tensorWithKernel:"readVariable" inputs:@[ variable ] attributes:nil name:name];
}

- (MPSGraphOperation *)assignVariable:(MPSGraphTensor *)variable
                    withValueOfTensor:(MPSGraphTensor *)tensor
                                 name:(NSString *)name
{
    if (![variable.operation isKindOfClass:[MPSGraphVariableOp class]])
        NSLog(@"MPSGraph: assignVariable: the tensor assigned to is not a variable");
    return [self _addOperationWithKernel:"assignVariable" inputs:@[ variable, tensor ] attributes:nil name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
