/* Copyright (C) 2026 Lubos Dolezel

 This file is part of Darling.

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

#import "MPSGraphImageSupport.h"
#import "MPSGraphImToColMSL.h"
#import <MetalPerformanceShadersGraph/MPSGraphImToColOps.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

@implementation MPSGraphImToColOpDescriptor

@synthesize kernelWidth = _kernelWidth, kernelHeight = _kernelHeight, strideInX = _strideInX, strideInY = _strideInY,
    dilationRateInX = _dilationRateInX, dilationRateInY = _dilationRateInY, paddingLeft = _paddingLeft,
    paddingRight = _paddingRight, paddingTop = _paddingTop, paddingBottom = _paddingBottom, dataLayout = _dataLayout;

+ (instancetype)descriptorWithKernelWidth:(NSUInteger)kernelWidth kernelHeight:(NSUInteger)kernelHeight
                                 strideInX:(NSUInteger)strideInX strideInY:(NSUInteger)strideInY
                           dilationRateInX:(NSUInteger)dilationRateInX dilationRateInY:(NSUInteger)dilationRateInY
                               paddingLeft:(NSUInteger)paddingLeft paddingRight:(NSUInteger)paddingRight
                                paddingTop:(NSUInteger)paddingTop paddingBottom:(NSUInteger)paddingBottom
                                dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
{
    MPSGraphImToColOpDescriptor *d = [[[self alloc] init] autorelease];
    d.kernelWidth = kernelWidth;
    d.kernelHeight = kernelHeight;
    d.strideInX = strideInX;
    d.strideInY = strideInY;
    d.dilationRateInX = dilationRateInX;
    d.dilationRateInY = dilationRateInY;
    d.dataLayout = dataLayout;
    [d setExplicitPaddingWithPaddingLeft:paddingLeft paddingRight:paddingRight
                              paddingTop:paddingTop paddingBottom:paddingBottom];
    return d;
}

+ (instancetype)descriptorWithKernelWidth:(NSUInteger)kernelWidth kernelHeight:(NSUInteger)kernelHeight
                                 strideInX:(NSUInteger)strideInX strideInY:(NSUInteger)strideInY
                           dilationRateInX:(NSUInteger)dilationRateInX dilationRateInY:(NSUInteger)dilationRateInY
                                dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
{
    // GUESS: Without explicit padding, use only windows that fit the image.
    return [self descriptorWithKernelWidth:kernelWidth kernelHeight:kernelHeight strideInX:strideInX strideInY:strideInY
                            dilationRateInX:dilationRateInX dilationRateInY:dilationRateInY
                                paddingLeft:0 paddingRight:0 paddingTop:0 paddingBottom:0 dataLayout:dataLayout];
}

- (void)setExplicitPaddingWithPaddingLeft:(NSUInteger)paddingLeft paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop paddingBottom:(NSUInteger)paddingBottom
{
    _paddingLeft = paddingLeft;
    _paddingRight = paddingRight;
    _paddingTop = paddingTop;
    _paddingBottom = paddingBottom;
}

- (instancetype)copyWithZone:(NSZone *)zone
{
    MPSGraphImToColOpDescriptor *d = [[[self class] allocWithZone:zone] init];
    if (d != nil) {
        d->_kernelWidth = _kernelWidth;
        d->_kernelHeight = _kernelHeight;
        d->_strideInX = _strideInX;
        d->_strideInY = _strideInY;
        d->_dilationRateInX = _dilationRateInX;
        d->_dilationRateInY = _dilationRateInY;
        d->_paddingLeft = _paddingLeft;
        d->_paddingRight = _paddingRight;
        d->_paddingTop = _paddingTop;
        d->_paddingBottom = _paddingBottom;
        d->_dataLayout = _dataLayout;
    }
    return d;
}

@end

static const char kFold = 1;

static BOOL isFold(MPSGraphOperation *op)
{
    return MPSGraphOperationKernel(op)->data == &kFold;
}

static BOOL checkShape(const MPSGraphTypeInfo *type, int rank, NSError **error)
{
    if (type->rank < 0)
        return YES;
    if (type->rank != rank)
        return imageFail(error, MPSGraphMakeError(@"images must have rank four and columns rank three"));
    BOOL unknown = NO;
    for (int d = 0; d < rank; d++) {
        if (type->shape[d] < -1 || type->shape[d] > INT32_MAX)
            return imageFail(error, MPSGraphMakeError(@"invalid image or column dimension"));
        unknown |= type->shape[d] == -1;
    }
    uint32_t count;
    if (!unknown && (!imageCount(type, &count, error) ||
        count > NSUIntegerMax / MPSGraphElementSize(type->dataType)))
        return imageFail(error, MPSGraphMakeError(@"image or column tensor is too large"));
    return YES;
}

static BOOL window(int64_t length, NSUInteger kernel, NSUInteger stride, NSUInteger dilation,
                   NSUInteger low, NSUInteger high, int64_t *blocks, NSError **error)
{
    if (kernel > INT32_MAX || stride > INT32_MAX || dilation > INT32_MAX ||
        low > INT32_MAX || high > INT32_MAX ||
        (int64_t)low + high + (length < 0 ? 0 : length) > INT32_MAX)
        return imageFail(error, MPSGraphMakeError(@"image window dimensions are too large"));
    int64_t leadingPad;
    return imageWindow(length, kernel, stride, dilation, MPSGraphPaddingStyleExplicit, low, high, NO,
                       blocks, &leadingPad, error);
}

static BOOL getBlocks(MPSGraphImToColOpDescriptor *d, int64_t height, int64_t width, int64_t *sizes, NSError **error)
{
    return window(height, d.kernelHeight, d.strideInY, d.dilationRateInY, d.paddingTop, d.paddingBottom,
                  &sizes[MPSGraphColumnBlockY], error) &&
           window(width, d.kernelWidth, d.strideInX, d.dilationRateInX, d.paddingLeft, d.paddingRight,
                  &sizes[MPSGraphColumnBlockX], error);
}

static BOOL resolveLength(int64_t *length, int64_t blocks, NSUInteger stride, NSUInteger kernel,
                          NSUInteger dilation, NSUInteger low, NSUInteger high, NSError **error)
{
    if (*length >= 0 || blocks < 0 || stride != 1)
        return YES;
    int64_t value = blocks + (int64_t)(kernel - 1) * (int64_t)dilation - (int64_t)low - (int64_t)high;
    if (blocks == 0 || value < 0)
        return imageFail(error, MPSGraphMakeError(@"column grid does not match an image length"));
    *length = value;
    return YES;
}

static BOOL describe(MPSGraphOperation *op, const MPSGraphTypeInfo *input, const MPSGraphTypeInfo *imageLike,
                     MPSGraphTypeInfo *out, MPSGraphImToColParams *p, NSError **error)
{
    BOOL fold = isFold(op);
    NSDictionary *attrs = MPSGraphOperationAttributes(op);
    MPSGraphImToColOpDescriptor *d = attrs[@"descriptor"];
    if (MPSGraphMSLStorageType(input->dataType) == NULL)
        return imageFail(error, MPSGraphMakeError(@"image to columns does not support this data type"));
    if (!checkShape(input, fold ? 3 : 4, error))
        return NO;
    if (d.dataLayout != MPSGraphTensorNamedDataLayoutNCHW && d.dataLayout != MPSGraphTensorNamedDataLayoutNHWC)
        return imageFail(error, MPSGraphMakeError(@"image layout must be NCHW or NHWC"));

    BOOL channelsLast = d.dataLayout == MPSGraphTensorNamedDataLayoutNHWC;
    unsigned c = channelsLast ? 3 : 1, h = channelsLast ? 1 : 2, w = channelsLast ? 2 : 3;
    MPSGraphTypeInfo image = { .dataType = input->dataType, .rank = -1 };
    if (!fold)
        image = *input;
    else if (imageLike != NULL)
        image = *imageLike;
    else if (!imageShapeOperand(attrs[@"outputShape"], NULL, image.shape, &image.rank, error))
        return NO;
    image.dataType = input->dataType;
    image.hostData = NULL;
    if (!checkShape(&image, 4, error))
        return NO;
    if (image.rank < 0) {
        image.rank = 4;
        for (int i = 0; i < 4; i++)
            image.shape[i] = -1;
    }

    int64_t sizes[MPSGraphColumnAxisCount] = {
        [MPSGraphColumnBatch] = image.shape[0], [MPSGraphColumnChannel] = image.shape[c],
        [MPSGraphColumnKernelY] = d.kernelHeight, [MPSGraphColumnKernelX] = d.kernelWidth,
    };
    if (!getBlocks(d, image.shape[h], image.shape[w], sizes, error))
        return NO;
    if (fold && input->rank == 3) {
        if (!MPSGraphColumnResolve(sizes, input->shape))
            return imageFail(error, MPSGraphMakeError(@"column tensor shape is inconsistent with the image"));
        image.shape[0] = sizes[MPSGraphColumnBatch];
        image.shape[c] = sizes[MPSGraphColumnChannel];
        // With unit stride each column grid size determines one image length.
        if (imageLike == NULL &&
            (!resolveLength(&image.shape[h], sizes[MPSGraphColumnBlockY], d.strideInY, d.kernelHeight,
                            d.dilationRateInY, d.paddingTop, d.paddingBottom, error) ||
             !resolveLength(&image.shape[w], sizes[MPSGraphColumnBlockX], d.strideInX, d.kernelWidth,
                            d.dilationRateInX, d.paddingLeft, d.paddingRight, error)))
            return NO;
        if (!checkShape(&image, 4, error) || !getBlocks(d, image.shape[h], image.shape[w], sizes, error))
            return NO;
    }

    MPSGraphTypeInfo columns = { .dataType = input->dataType, .rank = 3 };
    if (!MPSGraphColumnLayout(sizes, columns.shape, NULL))
        return imageFail(error, MPSGraphMakeError(@"column tensor dimensions overflow"));
    if (!checkShape(&columns, 3, error))
        return NO;
    if (fold && input->rank == 3) {
        for (int i = 0; i < 3; i++) {
            if (columns.shape[i] >= 0 && input->shape[i] >= 0 && columns.shape[i] != input->shape[i])
                return imageFail(error, MPSGraphMakeError(@"column tensor shape is inconsistent with the image"));
        }
    }

    *out = fold ? image : columns;
    if (p == NULL)
        return YES;
    if (!imageCount(out, &p->count, error) || (p->count != 0 &&
        !MPSGraphColumnLayout(sizes, columns.shape, p->columnStride)))
        return imageFail(error, MPSGraphMakeError(@"cannot encode unresolved image or column dimensions"));
    if (p->count == 0)
        return YES;
    for (unsigned i = 0; i < MPSGraphColumnAxisCount; i++)
        p->columnSize[i] = (uint32_t)sizes[i];
    p->imageHeight = (uint32_t)image.shape[h];
    p->imageWidth = (uint32_t)image.shape[w];
    p->imageChannels = (uint32_t)image.shape[c];
    p->channelsLast = channelsLast;
    p->strideY = (uint32_t)d.strideInY;
    p->strideX = (uint32_t)d.strideInX;
    p->dilationY = (uint32_t)d.dilationRateInY;
    p->dilationX = (uint32_t)d.dilationRateInX;
    p->padTop = (uint32_t)d.paddingTop;
    p->padLeft = (uint32_t)d.paddingLeft;
    return YES;
}

static BOOL inferColumns(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo out;
    if (!describe(op, &inputs[0], inputCount == 2 ? &inputs[1] : NULL, &out, NULL, error))
        return NO;
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

static BOOL encodeColumns(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                           NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    MPSGraphTypeInfo out;
    MPSGraphImToColParams p = { 0 };
    if (!describe(op, &inputs[0].type, inputCount == 2 ? &inputs[1].type : NULL, &out, &p, error))
        return NO;
    if (p.count == 0)
        return YES;
    BOOL fold = isFold(op);
    uint32_t threads = MPSGraphImToColThreads(fold, &p);
    MPSGraphBinding bindings[2] = { { inputs[0].buffer, inputs[0].offset }, { outputs[0].buffer, outputs[0].offset } };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLImToCol(fold, out.dataType), "mpsgraph_columns",
                                   bindings, 2, &p, sizeof(p), threads, error);
}

static NSArray *gradientColumns(MPSGraph *graph, MPSGraphOperation *op, NSArray *outputGradients, NSError **error)
{
    NSDictionary *attrs = @{ @"descriptor": MPSGraphOperationAttributes(op)[@"descriptor"] };
    if (isFold(op)) {
        MPSGraphTensor *grad = [graph _tensorWithKernel:"imToCol" inputs:@[ outputGradients[0] ] attributes:attrs name:nil];
        return op.inputTensors.count == 2 ? @[ grad, [NSNull null] ] : @[ grad ];
    }
    // Taking the image shape from the operand also handles dynamic input dimensions.
    return @[ [graph _tensorWithKernel:"colToIm" inputs:@[ outputGradients[0], op.inputTensors[0] ]
                            attributes:attrs name:nil] ];
}

static const MPSGraphKernel kColumnKernels[] = {
    { "imToCol", 0, inferColumns, encodeColumns, NULL, NULL, gradientColumns },
    { "colToIm", 0, inferColumns, encodeColumns, NULL, &kFold, gradientColumns },
};
MPSGRAPH_REGISTER_KERNELS(kColumnKernels)

@implementation MPSGraph (ImToColOps)

- (MPSGraphTensor *)imToColWithSourceTensor:(MPSGraphTensor *)source
                                descriptor:(MPSGraphImToColOpDescriptor *)descriptor name:(NSString *)name
{
    return [self _tensorWithKernel:"imToCol" inputs:@[ source ]
                        attributes:@{ @"descriptor": [[descriptor copy] autorelease] } name:name];
}

- (MPSGraphTensor *)colToImWithSourceTensor:(MPSGraphTensor *)source outputShape:(MPSShape *)outputShape
                                descriptor:(MPSGraphImToColOpDescriptor *)descriptor name:(NSString *)name
{
    return [self _tensorWithKernel:"colToIm" inputs:@[ source ]
                        attributes:@{ @"descriptor": [[descriptor copy] autorelease],
                                      @"outputShape": [[outputShape copy] autorelease] } name:name];
}

@end

#pragma clang diagnostic pop
