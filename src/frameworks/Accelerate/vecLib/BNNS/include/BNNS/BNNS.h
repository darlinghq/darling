/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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


#ifndef _BNNS_H_
#define _BNNS_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#ifndef __has_feature
#define __has_feature(x) 0
#endif
#ifndef __has_extension
#define __has_extension(x) 0
#endif

#if __has_feature(objc_fixed_enum) || __has_extension(cxx_strong_enums)
#define BNNS_ENUM(_name, _type, ...) \
    typedef enum : _type { __VA_ARGS__ } _name
#else
#define BNNS_ENUM(_name, _type, ...) \
    enum { __VA_ARGS__ }; typedef _type _name
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define BNNS_MAX_TENSOR_DIMENSION 8

typedef int (*BNNSAlloc)(void **memptr, size_t alignment, size_t size);
typedef void (*BNNSFree)(void *ptr);

BNNS_ENUM(BNNSDataType, uint32_t,
    BNNSDataTypeFloatBit         = 0x10000,
    BNNSDataTypeFloat16          = BNNSDataTypeFloatBit | 16,
    BNNSDataTypeFloat32          = BNNSDataTypeFloatBit | 32,
    BNNSDataTypeBFloat16         = BNNSDataTypeFloatBit | 0x8000 | 16,

    BNNSDataTypeIntBit           = 0x20000,
    BNNSDataTypeInt1             = BNNSDataTypeIntBit | 1,
    BNNSDataTypeInt2             = BNNSDataTypeIntBit | 2,
    BNNSDataTypeInt4             = BNNSDataTypeIntBit | 4,
    BNNSDataTypeInt8             = BNNSDataTypeIntBit | 8,
    BNNSDataTypeInt16            = BNNSDataTypeIntBit | 16,
    BNNSDataTypeInt32            = BNNSDataTypeIntBit | 32,
    BNNSDataTypeInt64            = BNNSDataTypeIntBit | 64,

    BNNSDataTypeUIntBit          = 0x40000,
    BNNSDataTypeUInt1            = BNNSDataTypeUIntBit | 1,
    BNNSDataTypeUInt2            = BNNSDataTypeUIntBit | 2,
    BNNSDataTypeUInt3            = BNNSDataTypeUIntBit | 3,
    BNNSDataTypeUInt4            = BNNSDataTypeUIntBit | 4,
    BNNSDataTypeUInt6            = BNNSDataTypeUIntBit | 6,
    BNNSDataTypeUInt8            = BNNSDataTypeUIntBit | 8,
    BNNSDataTypeUInt16           = BNNSDataTypeUIntBit | 16,
    BNNSDataTypeUInt32           = BNNSDataTypeUIntBit | 32,
    BNNSDataTypeUInt64           = BNNSDataTypeUIntBit | 64,

    BNNSDataTypeIndexedBit       = 0x80000,
    BNNSDataTypeIndexed1         = BNNSDataTypeIndexedBit | 1,
    BNNSDataTypeIndexed2         = BNNSDataTypeIndexedBit | 2,
    BNNSDataTypeIndexed4         = BNNSDataTypeIndexedBit | 4,
    BNNSDataTypeIndexed8         = BNNSDataTypeIndexedBit | 8,

    BNNSDataTypeMiscellaneousBit = 0x100000,
    BNNSDataTypeBoolean          = BNNSDataTypeMiscellaneousBit | 8
);

BNNS_ENUM(BNNSFlags, uint32_t,
    BNNSFlagsUseClientPtr = 0x0001
);

BNNS_ENUM(BNNSDataLayout, uint32_t,
    BNNSDataLayoutVector                        = 0x10000,
    BNNSDataLayout1DLastMajor                   = 0x18000,
    BNNSDataLayout1DFirstMajor                  = 0x18001,

    BNNSDataLayoutRowMajorMatrix                = 0x20000,
    BNNSDataLayoutColumnMajorMatrix             = 0x20001,
    BNNSDataLayout2DLastMajor                   = 0x28000,
    BNNSDataLayout2DFirstMajor                  = 0x28001,
    BNNSDataLayoutFullyConnectedSparse          = 0x21001,

    BNNSDataLayoutImageCHW                      = 0x30000,
    BNNSDataLayoutSNE                           = 0x30001,
    BNNSDataLayoutNSE                           = 0x30002,
    BNNSDataLayoutMHA_DHK                       = 0x30003,
    BNNSDataLayout3DLastMajor                   = 0x38000,
    BNNSDataLayout3DFirstMajor                  = 0x38001,

    BNNSDataLayoutConvolutionWeightsOIHW        = 0x40000,
    BNNSDataLayoutConvolutionWeightsOIHrWr      = 0x40001,
    BNNSDataLayoutConvolutionWeightsIOHrWr      = 0x40002,
    BNNSDataLayoutConvolutionWeightsOIHW_Pack32 = 0x40010,
    BNNSDataLayout4DLastMajor                   = 0x48000,
    BNNSDataLayout4DFirstMajor                  = 0x48001,

    BNNSDataLayout5DLastMajor                   = 0x58000,
    BNNSDataLayout5DFirstMajor                  = 0x58001,

    BNNSDataLayout6DLastMajor                   = 0x68000,
    BNNSDataLayout6DFirstMajor                  = 0x68001,

    BNNSDataLayout7DLastMajor                   = 0x78000,
    BNNSDataLayout7DFirstMajor                  = 0x78001,

    BNNSDataLayout8DLastMajor                   = 0x88000,
    BNNSDataLayout8DFirstMajor                  = 0x88001
);

BNNS_ENUM(BNNSNDArrayFlags, uint32_t,
    BNNSNDArrayFlagBackpropSet        = 0,
    BNNSNDArrayFlagBackpropAccumulate = 1
);

BNNS_ENUM(BNNSRandomGeneratorMethod, uint32_t,
    BNNSRandomGeneratorMethodAES_CTR = 0
);

typedef struct {
    BNNSNDArrayFlags flags;
    BNNSDataLayout layout;

    size_t size[BNNS_MAX_TENSOR_DIMENSION];
    size_t stride[BNNS_MAX_TENSOR_DIMENSION];

    void *data;
    BNNSDataType data_type;

    void *table_data;
    BNNSDataType table_data_type;

    float data_scale;
    float data_bias;
} BNNSNDArrayDescriptor;

typedef struct {
    uint32_t flags;
    size_t n_threads;
    BNNSAlloc alloc_memory;
    BNNSFree free_memory;
} BNNSFilterParameters;

int BNNSCopy(BNNSNDArrayDescriptor *dest, const BNNSNDArrayDescriptor *src, const BNNSFilterParameters *filter_params);

typedef void *BNNSRandomGenerator;

BNNSRandomGenerator BNNSCreateRandomGenerator(BNNSRandomGeneratorMethod method,
                                              const BNNSFilterParameters *filter_params);
BNNSRandomGenerator BNNSCreateRandomGeneratorWithSeed(BNNSRandomGeneratorMethod method,
                                                      uint64_t seed,
                                                      const BNNSFilterParameters *filter_params);
void BNNSDestroyRandomGenerator(BNNSRandomGenerator generator);
int BNNSRandomFillUniformFloat(BNNSRandomGenerator generator,
                               BNNSNDArrayDescriptor *desc,
                               float a,
                               float b);

void* BNNSApplyVectorActivationLayer(void);
void* BNNSDequantize(void);
void* BNNSFilterApply(void);
void* BNNSFilterApplyBatch(void);
void* BNNSFilterCreateConvolutionLayer(void);
void* BNNSFilterCreateConvolutionWeightsTensorConversionLayer(void);
void* BNNSFilterCreateFullyConnectedLayer(void);
void* BNNSFilterCreateImageTensorConversionLayer(void);
void* BNNSFilterCreatePoolingLayer(void);
void* BNNSFilterCreateTensorConvolutionLayer(void);
void* BNNSFilterCreateVectorActivationLayer(void);
void* BNNSFilterDestroy(void);

#ifdef __cplusplus
}
#endif

#undef BNNS_ENUM

#endif
