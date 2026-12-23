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

// MPSGraphSparseOps: a sparse tensor built from COO, CSC or CSR components. The graph has no sparse
// storage of its own: the result is the equivalent dense matrix, which every other operation
// takes. Values stored twice for one position add up (COO; see the quirk for CSR and CSC).

#import "MPSGraphKernel.h"
#import "MPSGraphFlowMSL.h"
#import <MetalPerformanceShadersGraph/MPSGraphSparseOps.h>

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

static BOOL inferSparse(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    if (inputCount != 3)
        return fail(error, MPSGraphMakeError(@"a sparse tensor takes the values and two index tensors"));
    MPSGraphTypeInfo type = MPSGraphTypeFromShape((MPSDataType)[attributes[@"dataType"] unsignedIntValue],
                                                  attributes[@"shape"]);
    if (type.rank != 2)
        return fail(error, MPSGraphMakeError(@"only two-dimensional sparse tensors are supported"));
    if (type.dataType == MPSDataTypeBool || MPSGraphTypeClassOf(type.dataType) == MPSGraphTypeClassUnsupported)
        return fail(error, MPSGraphMakeError(@"sparse tensors of data type 0x%x are not supported", (unsigned)type.dataType));
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

// The operand in the data type, converted on the GPU when needed.
static BOOL converted(MPSGraphEncoder *encoder, const MPSGraphValue *in, MPSDataType dataType, MPSGraphValue *out,
                      NSError **error)
{
    *out = *in;
    if (in->type.dataType == dataType)
        return YES;
    out->type.dataType = dataType;
    out->buffer = [encoder bufferWithLength:(NSUInteger)MPSGraphTypeElementCount(&in->type) * MPSGraphElementSize(dataType)];
    out->offset = 0;
    if (out->buffer == nil)
        return fail(error, MPSGraphMakeError(@"cannot allocate a buffer"));
    return MPSGraphEncodeContiguousCopy(encoder, in, out, error);
}

static BOOL encodeSparse(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    MPSGraphSparseParams params;
    memset(&params, 0, sizeof(params));
    params.storage = [MPSGraphOperationAttributes(op)[@"storage"] unsignedIntValue];
    params.rows = (uint32_t)outputs[0].type.shape[0];
    params.columns = (uint32_t)outputs[0].type.shape[1];
    int64_t values = MPSGraphTypeElementCount(&inputs[0].type);
    int64_t first = MPSGraphTypeElementCount(&inputs[1].type);
    int64_t second = MPSGraphTypeElementCount(&inputs[2].type);
    int64_t expected = params.storage == MPSGraphSparseStorageCOO ? values
                     : params.storage == MPSGraphSparseStorageCSC ? (int64_t)params.columns + 1
                                                                  : (int64_t)params.rows + 1;
    if (values > UINT32_MAX || first != values || second != expected)
        return fail(error, MPSGraphMakeError(@"sparse components of %lld, %lld and %lld elements do not fit the shape",
                                             (long long)values, (long long)first, (long long)second));
    params.values = (uint32_t)values;

    int64_t count = MPSGraphTypeElementCount(&outputs[0].type);
    if (count > UINT32_MAX)
        return fail(error, MPSGraphMakeError(@"sparse tensor of %lld elements is too large", (long long)count));
    // zero the dense matrix (a copy that reads one zero element for every position)
    MPSGraphValue zero = outputs[0];
    zero.type = MPSGraphTypeMake(outputs[0].type.dataType, 1, (const int64_t[]){ 1 });
    zero.buffer = [encoder bufferWithLength:MPSGraphElementSize(zero.type.dataType)];
    zero.offset = 0;
    if (zero.buffer == nil || [zero.buffer contents] == NULL)
        return fail(error, MPSGraphMakeError(@"cannot allocate a buffer"));
    memset([zero.buffer contents], 0, MPSGraphElementSize(zero.type.dataType));
    MPSGraphCopyParams fill;
    memset(&fill, 0, sizeof(fill));
    fill.count = (uint32_t)count;
    fill.rank = 1;
    fill.shape[0] = (uint32_t)count;
    fill.dstStride[0] = 1;
    if (!MPSGraphEncodeStridedCopy(encoder, &zero, &outputs[0], &fill, error))
        return NO;
    // QUIRK: CSR and CSC components give a matrix of zeros; only COO is scattered. Evidence:
    // black-box observation on macOS 27.3 arm64 (tier 2), with both constructors.
    // Test: test_quirk_sparse_csr_csc_are_zero.
    if (params.storage != MPSGraphSparseStorageCOO)
        return YES;
    if (values == 0 || count == 0)
        return YES;

    MPSGraphValue data, index0, index1;
    if (!converted(encoder, &inputs[0], outputs[0].type.dataType, &data, error) ||
        !converted(encoder, &inputs[1], MPSDataTypeInt32, &index0, error) ||
        !converted(encoder, &inputs[2], MPSDataTypeInt32, &index1, error))
        return NO;
    MPSGraphBinding bindings[4] = {
        { data.buffer, data.offset }, { index0.buffer, index0.offset }, { index1.buffer, index1.offset },
        { outputs[0].buffer, outputs[0].offset },
    };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLSparseScatter(outputs[0].type.dataType), "mpsgraph_sparse_scatter",
                                   bindings, 4, &params, sizeof(params), 1, error);
}

static const MPSGraphKernel kSparseKernels[] = {
    { "sparseTensor", 0, inferSparse, encodeSparse, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kSparseKernels)

@implementation MPSGraphCreateSparseOpDescriptor

+ (instancetype)descriptorWithStorageType:(MPSGraphSparseStorageType)sparseStorageType dataType:(MPSDataType)dataType
{
    MPSGraphCreateSparseOpDescriptor *descriptor = [[[self alloc] init] autorelease];
    descriptor.sparseStorageType = sparseStorageType;
    descriptor.dataType = dataType;
    return descriptor;
}

- (MPSGraphSparseStorageType)sparseStorageType { return _sparseStorageType; }
- (void)setSparseStorageType:(MPSGraphSparseStorageType)type { _sparseStorageType = type; }
- (MPSDataType)dataType { return _dataType; }
- (void)setDataType:(MPSDataType)dataType { _dataType = dataType; }

- (id)copyWithZone:(NSZone *)zone
{
    MPSGraphCreateSparseOpDescriptor *copy = [[[self class] allocWithZone:zone] init];
    copy->_sparseStorageType = _sparseStorageType;
    copy->_dataType = _dataType;
    return copy;
}

@end

@implementation MPSGraph (MPSGraphSparseOps)

- (MPSGraphTensor *)sparseTensorWithType:(MPSGraphSparseStorageType)sparseStorageType
                                 tensors:(NSArray<MPSGraphTensor *> *)inputTensorArray
                                   shape:(MPSShape *)shape
                                dataType:(MPSDataType)dataType
                                    name:(NSString *)name
{
    NSDictionary *attributes = @{ @"storage": @(sparseStorageType), @"dataType": @(dataType),
                                  @"shape": shape != nil ? [[shape copy] autorelease] : @[] };
    return [self _tensorWithKernel:"sparseTensor" inputs:inputTensorArray attributes:attributes name:name];
}

- (MPSGraphTensor *)sparseTensorWithDescriptor:(MPSGraphCreateSparseOpDescriptor *)sparseDescriptor
                                       tensors:(NSArray<MPSGraphTensor *> *)inputTensorArray
                                         shape:(MPSShape *)shape
                                          name:(NSString *)name
{
    return [self sparseTensorWithType:sparseDescriptor.sparseStorageType tensors:inputTensorArray shape:shape
                             dataType:sparseDescriptor.dataType name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
