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

// MPSGraphRandomOps: Philox 4x32-10 on the GPU. A random state is an int32 tensor of seven values
// (MPSGraphIndexMSL.h); Apple does not specify its layout or its streams, so neither are compatible
// with macOS. An operation without a state or a seed draws a new
// key every run.

#import "MPSGraphKernel.h"
#import "MPSGraphIndexMSL.h"
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>

#include <stdlib.h>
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

#define FAIL(...) return fail(error, MPSGraphMakeError(__VA_ARGS__))

@implementation MPSGraphRandomOpDescriptor

@synthesize distribution = _distribution;
@synthesize dataType = _dataType;
@synthesize min = _min;
@synthesize max = _max;
@synthesize mean = _mean;
@synthesize standardDeviation = _standardDeviation;
@synthesize minInteger = _minInteger;
@synthesize maxInteger = _maxInteger;
@synthesize samplingMethod = _samplingMethod;

+ (MPSGraphRandomOpDescriptor *)descriptorWithDistribution:(MPSGraphRandomDistribution)distribution
                                                  dataType:(MPSDataType)dataType
{
    MPSGraphRandomOpDescriptor *descriptor = [[[self alloc] init] autorelease];
    BOOL uniform = distribution == MPSGraphRandomDistributionUniform;
    descriptor.distribution = distribution;
    descriptor.dataType = dataType;
    descriptor.min = uniform ? 0 : -2;
    descriptor.max = uniform ? 1 : 2;
    descriptor.standardDeviation = uniform ? 0 : 1;
    descriptor.maxInteger = uniform ? INT32_MAX : 0;
    return descriptor;
}

- (id)copyWithZone:(NSZone *)zone
{
    MPSGraphRandomOpDescriptor *copy = [[[self class] allocWithZone:zone] init];
    copy.distribution = _distribution;
    copy.dataType = _dataType;
    copy.min = _min;
    copy.max = _max;
    copy.mean = _mean;
    copy.standardDeviation = _standardDeviation;
    copy.minInteger = _minInteger;
    copy.maxInteger = _maxInteger;
    copy.samplingMethod = _samplingMethod;
    return copy;
}

@end

// ---- kernels ----

// Operands: [state,] [shape tensor] for random; input, rate for dropout.
static BOOL inferRandom(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    MPSDataType dataType = (MPSDataType)[attributes[@"dataType"] unsignedIntValue];
    MPSGraphRandomKind kind = (MPSGraphRandomKind)[attributes[@"kind"] intValue];
    char *probe = MPSGraphMSLRandom(kind, dataType, 0);
    if (probe == NULL)
        FAIL(@"random: data type 0x%x is not available for this distribution", (unsigned)dataType);
    free(probe);
    BOOL stateful = [attributes[@"stateful"] boolValue];
    if (stateful && inputs[0].rank >= 0 && MPSGraphTypeElementCount(&inputs[0]) >= 0 &&
        (inputs[0].dataType != MPSDataTypeInt32 || MPSGraphTypeElementCount(&inputs[0]) < MPSGRAPH_PHILOX_USED))
        FAIL(@"random: the state must be a Philox state tensor");

    int64_t dims[MPSGRAPH_MAX_RANK];
    NSUInteger rank = 0;
    NSArray<NSNumber *> *shape = attributes[@"shape"];
    BOOL known = YES;
    if (shape != nil) {
        if (shape.count > MPSGRAPH_MAX_RANK)
            FAIL(@"random: rank too large");
        for (rank = 0; rank < shape.count; rank++)
            dims[rank] = shape[rank].longLongValue;
    } else {
        const MPSGraphTypeInfo *tensor = &inputs[stateful ? 1 : 0];
        if (tensor->hostData == NULL)
            known = NO;
        else if (!MPSGraphReadHostIntegers(tensor, dims, MPSGRAPH_MAX_RANK, &rank, error))
            return NO;
    }
    MPSGraphTypeInfo type = MPSGraphTypeMake(dataType, known ? (int32_t)rank : -1, dims);
    MPSGraphTypeListAppend(outputs, &type);
    if (stateful) {
        int64_t words = MPSGRAPH_PHILOX_WORDS;
        type = MPSGraphTypeMake(MPSDataTypeInt32, 1, &words);
        if (inputs[0].rank >= 0 && MPSGraphTypeElementCount(&inputs[0]) >= 0) {
            type = inputs[0];
            type.hostData = NULL;
        }
        MPSGraphTypeListAppend(outputs, &type);
    }
    return YES;
}

static BOOL newState(MPSGraphEncoder *encoder, NSNumber *seed, MPSGraphBinding *binding, NSError **error)
{
    id<MTLBuffer> buffer = [encoder bufferWithLength:MPSGRAPH_PHILOX_WORDS * 4];
    if (buffer == nil)
        FAIL(@"random: cannot allocate the state");
    uint32_t words[MPSGRAPH_PHILOX_WORDS] = { 0 };
    uint64_t key;
    if (seed != nil)
        key = seed.unsignedLongLongValue;
    else
        arc4random_buf(&key, sizeof(key));
    words[4] = (uint32_t)key;
    words[5] = (uint32_t)(key >> 32);
    memcpy([buffer contents], words, sizeof(words));
    binding->buffer = buffer;
    binding->offset = 0;
    return YES;
}

static BOOL encodeRandom(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    MPSGraphRandomKind kind = (MPSGraphRandomKind)[attributes[@"kind"] intValue];
    BOOL stateful = [attributes[@"stateful"] boolValue];
    uint64_t count = (uint64_t)MPSGraphTypeElementCount(&outputs[0].type);
    if (count > UINT32_MAX - 3)
        FAIL(@"random: tensor too large");

    MPSGraphRandomParams p;
    memset(&p, 0, sizeof(p));
    p.count = (uint32_t)count;
    p.stateWords = stateful ? (uint32_t)MPSGraphTypeElementCount(&inputs[0].type) : MPSGRAPH_PHILOX_WORDS;
    p.minimum = [attributes[@"min"] floatValue];
    p.maximum = [attributes[@"max"] floatValue];
    p.mean = [attributes[@"mean"] floatValue];
    p.deviation = [attributes[@"deviation"] floatValue];
    p.minimumInteger = (int32_t)[attributes[@"minInteger"] longLongValue];
    p.maximumInteger = (int32_t)[attributes[@"maxInteger"] longLongValue];

    MPSGraphBinding bindings[5];
    if (stateful) {
        bindings[0].buffer = inputs[0].buffer;
        bindings[0].offset = inputs[0].offset;
    } else if (!newState(encoder, attributes[@"seed"], &bindings[0], error)) {
        return NO;
    }
    bindings[1].buffer = outputs[0].buffer;
    bindings[1].offset = outputs[0].offset;
    if (stateful) {
        bindings[2].buffer = outputs[1].buffer;
        bindings[2].offset = outputs[1].offset;
    } else {
        bindings[2].buffer = [encoder bufferWithLength:MPSGRAPH_PHILOX_WORDS * 4];
        bindings[2].offset = 0;
    }
    NSUInteger bindingCount = 3;
    if (kind == MPSGraphRandomDropout) {
        if (inputs[1].type.dataType != MPSDataTypeFloat32 || MPSGraphTypeElementCount(&inputs[1].type) != 1)
            FAIL(@"dropout: the rate must be one float32 value");
        bindings[3].buffer = inputs[0].buffer;
        bindings[3].offset = inputs[0].offset;
        bindings[4].buffer = inputs[1].buffer;
        bindings[4].offset = inputs[1].offset;
        bindingCount = 5;
    }
    // at least one thread: thread 0 writes the state that follows this draw
    return MPSGraphEncoderDispatch(encoder,
                                   MPSGraphMSLRandom(kind, outputs[0].type.dataType,
                                                     MPSGraphElementSize(outputs[0].type.dataType)),
                                   "mpsgraph_random", bindings, bindingCount, &p, sizeof(p),
                                   p.count ? p.count : 1, error);
}

static BOOL inferDropout(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo type = inputs[0];
    type.hostData = NULL;
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static const MPSGraphKernel kRandomKernels[] = {
    { "random", 0, inferRandom, encodeRandom, NULL, NULL },
    { "dropout", 0, inferDropout, encodeRandom, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kRandomKernels)

// ---- methods ----

static NSDictionary *randomAttributes(MPSGraphRandomOpDescriptor *descriptor, MPSShape *shape, NSNumber *seed,
                                      BOOL stateful)
{
    MPSGraphRandomKind kind = MPSGraphRandomUniform;
    if (descriptor.distribution == MPSGraphRandomDistributionNormal)
        kind = descriptor.samplingMethod == MPSGraphRandomNormalSamplingBoxMuller ? MPSGraphRandomNormalBoxMuller
                                                                                  : MPSGraphRandomNormalInverseCDF;
    else if (descriptor.distribution == MPSGraphRandomDistributionTruncatedNormal)
        kind = MPSGraphRandomTruncatedNormal; // the inverse CDF also when Box-Muller is asked for
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithDictionary:@{
        @"kind": @(kind),
        @"dataType": @((uint32_t)descriptor.dataType),
        @"min": @(descriptor.min),
        @"max": @(descriptor.max),
        @"mean": @(descriptor.mean),
        @"deviation": @(descriptor.standardDeviation),
        @"minInteger": @(descriptor.minInteger),
        @"maxInteger": @(descriptor.maxInteger),
        @"stateful": @(stateful),
    }];
    if (shape != nil)
        attributes[@"shape"] = [[shape copy] autorelease];
    if (seed != nil)
        attributes[@"seed"] = seed;
    return attributes;
}

static MPSGraphRandomOpDescriptor *uniformDescriptor(void)
{
    return [MPSGraphRandomOpDescriptor descriptorWithDistribution:MPSGraphRandomDistributionUniform
                                                         dataType:MPSDataTypeFloat32];
}

@implementation MPSGraph (RandomOps)

- (MPSGraphTensor *)randomPhiloxStateTensorWithCounterLow:(NSUInteger)counterLow
                                             counterHigh:(NSUInteger)counterHigh
                                                     key:(NSUInteger)key
                                                    name:(NSString *)name
{
    uint32_t words[MPSGRAPH_PHILOX_WORDS] = {
        (uint32_t)counterLow, (uint32_t)((uint64_t)counterLow >> 32),
        (uint32_t)counterHigh, (uint32_t)((uint64_t)counterHigh >> 32),
        (uint32_t)key, (uint32_t)((uint64_t)key >> 32),
    };
    return [self constantWithData:[NSData dataWithBytes:words length:sizeof(words)]
                            shape:@[ @(MPSGRAPH_PHILOX_WORDS) ]
                         dataType:MPSDataTypeInt32];
}

- (MPSGraphTensor *)randomPhiloxStateTensorWithSeed:(NSUInteger)seed name:(NSString *)name
{
    return [self randomPhiloxStateTensorWithCounterLow:0 counterHigh:0 key:seed name:name];
}

- (MPSGraphTensor *)randomTensorWithShape:(MPSShape *)shape
                               descriptor:(MPSGraphRandomOpDescriptor *)descriptor
                                     name:(NSString *)name
{
    return [self _tensorWithKernel:"random" inputs:@[] attributes:randomAttributes(descriptor, shape, nil, NO) name:name];
}

- (MPSGraphTensor *)randomTensorWithShape:(MPSShape *)shape
                               descriptor:(MPSGraphRandomOpDescriptor *)descriptor
                                     seed:(NSUInteger)seed
                                     name:(NSString *)name
{
    return [self _tensorWithKernel:"random" inputs:@[] attributes:randomAttributes(descriptor, shape, @(seed), NO) name:name];
}

- (NSArray<MPSGraphTensor *> *)randomTensorWithShape:(MPSShape *)shape
                                          descriptor:(MPSGraphRandomOpDescriptor *)descriptor
                                          stateTensor:(MPSGraphTensor *)state
                                                name:(NSString *)name
{
    return [self _addOperationWithKernel:"random" inputs:@[ state ]
                              attributes:randomAttributes(descriptor, shape, nil, YES) name:name].outputTensors;
}

- (MPSGraphTensor *)randomTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor
                                     descriptor:(MPSGraphRandomOpDescriptor *)descriptor
                                           name:(NSString *)name
{
    return [self _tensorWithKernel:"random" inputs:@[ shapeTensor ]
                        attributes:randomAttributes(descriptor, nil, nil, NO) name:name];
}

- (MPSGraphTensor *)randomTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor
                                     descriptor:(MPSGraphRandomOpDescriptor *)descriptor
                                           seed:(NSUInteger)seed
                                           name:(NSString *)name
{
    return [self _tensorWithKernel:"random" inputs:@[ shapeTensor ]
                        attributes:randomAttributes(descriptor, nil, @(seed), NO) name:name];
}

- (NSArray<MPSGraphTensor *> *)randomTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor
                                                descriptor:(MPSGraphRandomOpDescriptor *)descriptor
                                               stateTensor:(MPSGraphTensor *)state
                                                      name:(NSString *)name
{
    return [self _addOperationWithKernel:"random" inputs:@[ state, shapeTensor ]
                              attributes:randomAttributes(descriptor, nil, nil, YES) name:name].outputTensors;
}

- (MPSGraphTensor *)randomUniformTensorWithShape:(MPSShape *)shape name:(NSString *)name
{
    return [self randomTensorWithShape:shape descriptor:uniformDescriptor() name:name];
}

- (MPSGraphTensor *)randomUniformTensorWithShape:(MPSShape *)shape seed:(NSUInteger)seed name:(NSString *)name
{
    return [self randomTensorWithShape:shape descriptor:uniformDescriptor() seed:seed name:name];
}

- (NSArray<MPSGraphTensor *> *)randomUniformTensorWithShape:(MPSShape *)shape
                                                stateTensor:(MPSGraphTensor *)state
                                                       name:(NSString *)name
{
    return [self randomTensorWithShape:shape descriptor:uniformDescriptor() stateTensor:state name:name];
}

- (MPSGraphTensor *)randomUniformTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor name:(NSString *)name
{
    return [self randomTensorWithShapeTensor:shapeTensor descriptor:uniformDescriptor() name:name];
}

- (MPSGraphTensor *)randomUniformTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor
                                                  seed:(NSUInteger)seed
                                                  name:(NSString *)name
{
    return [self randomTensorWithShapeTensor:shapeTensor descriptor:uniformDescriptor() seed:seed name:name];
}

- (NSArray<MPSGraphTensor *> *)randomUniformTensorWithShapeTensor:(MPSGraphTensor *)shapeTensor
                                                      stateTensor:(MPSGraphTensor *)state
                                                             name:(NSString *)name
{
    return [self randomTensorWithShapeTensor:shapeTensor descriptor:uniformDescriptor() stateTensor:state name:name];
}

- (MPSGraphTensor *)dropoutTensor:(MPSGraphTensor *)tensor rate:(double)rate name:(NSString *)name
{
    return [self dropoutTensor:tensor
                    rateTensor:[self constantWithScalar:rate dataType:MPSDataTypeFloat32]
                          name:name];
}

- (MPSGraphTensor *)dropoutTensor:(MPSGraphTensor *)tensor rateTensor:(MPSGraphTensor *)rate name:(NSString *)name
{
    return [self _tensorWithKernel:"dropout" inputs:@[ tensor, rate ]
                        attributes:@{ @"kind": @(MPSGraphRandomDropout) } name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
