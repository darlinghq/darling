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


#include <BNNS/BNNS.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* BNNSApplyVectorActivationLayer(void)
{
    if (verbose) puts("STUB: BNNSApplyVectorActivationLayer called");
    return NULL;
}

void* BNNSDequantize(void)
{
    if (verbose) puts("STUB: BNNSDequantize called");
    return NULL;
}

void* BNNSFilterApply(void)
{
    if (verbose) puts("STUB: BNNSFilterApply called");
    return NULL;
}

void* BNNSFilterApplyBatch(void)
{
    if (verbose) puts("STUB: BNNSFilterApplyBatch called");
    return NULL;
}

void* BNNSFilterCreateConvolutionLayer(void)
{
    if (verbose) puts("STUB: BNNSFilterCreateConvolutionLayer called");
    return NULL;
}

void* BNNSFilterCreateConvolutionWeightsTensorConversionLayer(void)
{
    if (verbose) puts("STUB: BNNSFilterCreateConvolutionWeightsTensorConversionLayer called");
    return NULL;
}

void* BNNSFilterCreateFullyConnectedLayer(void)
{
    if (verbose) puts("STUB: BNNSFilterCreateFullyConnectedLayer called");
    return NULL;
}

void* BNNSFilterCreateImageTensorConversionLayer(void)
{
    if (verbose) puts("STUB: BNNSFilterCreateImageTensorConversionLayer called");
    return NULL;
}

void* BNNSFilterCreatePoolingLayer(void)
{
    if (verbose) puts("STUB: BNNSFilterCreatePoolingLayer called");
    return NULL;
}

void* BNNSFilterCreateTensorConvolutionLayer(void)
{
    if (verbose) puts("STUB: BNNSFilterCreateTensorConvolutionLayer called");
    return NULL;
}

void* BNNSFilterCreateVectorActivationLayer(void)
{
    if (verbose) puts("STUB: BNNSFilterCreateVectorActivationLayer called");
    return NULL;
}

void* BNNSFilterDestroy(void)
{
    if (verbose) puts("STUB: BNNSFilterDestroy called");
    return NULL;
}

// Copies between two dense or strided arrays of one type and layout. Conversions are not implemented.
int BNNSCopy(BNNSNDArrayDescriptor *dest, const BNNSNDArrayDescriptor *src, const BNNSFilterParameters *filter_params)
{
    if (dest == NULL || src == NULL || dest->data == NULL || src->data == NULL || dest->layout != src->layout ||
        dest->data_type != src->data_type)
        return -1;

    // A layout holds its rank in the upper half, a data type its width in bits in the lower one.
    size_t rank = src->layout >> 16, bits = src->data_type & 0x7fff;
    if (rank == 0 || rank > BNNS_MAX_TENSOR_DIMENSION || bits % 8 != 0 || bits == 0)
        return -1;

    size_t count = 1, src_dense[BNNS_MAX_TENSOR_DIMENSION], dest_dense[BNNS_MAX_TENSOR_DIMENSION];
    for (size_t i = 0; i < rank; i++) {
        if (dest->size[i] != src->size[i])
            return -1;
        src_dense[i] = src->stride[i] ? src->stride[i] : count;
        dest_dense[i] = dest->stride[i] ? dest->stride[i] : count;
        count *= src->size[i];
    }
    for (size_t n = 0; n < count; n++) {
        size_t rest = n, from = 0, to = 0;
        for (size_t i = 0; i < rank; i++) {
            size_t index = rest % src->size[i];
            rest /= src->size[i];
            from += index * src_dense[i];
            to += index * dest_dense[i];
        }
        memcpy((char *)dest->data + to * (bits / 8), (const char *)src->data + from * (bits / 8), bits / 8);
    }
    return 0;
}
