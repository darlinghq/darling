// Copyright (C) 2026 Lubos Dolezel
//
// MPSGraph execution on a Metal device: each graph's results are compared with values computed
// here on the CPU. Covers feeds from NSData and MTLBuffer, NumPy broadcasting, float32/float16/
// int32/int8/uint8/bool, arithmetic, reductions, matrix multiplication, shape operations,
// variables with assignment, results written into caller tensor data, asynchronous runs and
// compiled executables. Exits 77 when there is no Metal device.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <MetalPerformanceShaders/MetalPerformanceShaders.h>
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static MPSGraphDevice *g_device;

static MPSGraphTensorData *feed(const void *bytes, size_t length, MPSShape *shape, MPSDataType type)
{
    return [[[MPSGraphTensorData alloc] initWithDevice:g_device
                                                  data:[NSData dataWithBytes:bytes length:length]
                                                 shape:shape
                                              dataType:type] autorelease];
}

static void readBack(MPSGraphTensorData *data, void *out)
{
    [[data mpsndarray] readBytes:out strideBytes:NULL];
}

static BOOL sameShape(MPSGraphTensorData *data, MPSShape *shape)
{
    return data != nil && [data.shape isEqualToArray:shape];
}

static BOOL closeF(const float *a, const float *b, size_t n, float tolerance)
{
    for (size_t i = 0; i < n; i++) {
        if (isnan(a[i]) != isnan(b[i]))
            return NO;
        if (!isnan(a[i]) && fabsf(a[i] - b[i]) > tolerance * fmaxf(1.0f, fabsf(b[i]))) {
            printf("  element %zu: got %g, expected %g\n", i, a[i], b[i]);
            return NO;
        }
    }
    return YES;
}

static NSDictionary *run(MPSGraph *graph, NSDictionary *feeds, NSArray *targets)
{
    return [graph runWithFeeds:feeds targetTensors:targets targetOperations:nil];
}

static void testArithmetic(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @2, @3 ] dataType:MPSDataTypeFloat32 name:@"a"];
    MPSGraphTensor *b = [graph placeholderWithShape:@[ @3 ] dataType:MPSDataTypeFloat32 name:@"b"];
    MPSGraphTensor *sum = [graph additionWithPrimaryTensor:a secondaryTensor:b name:nil];
    MPSGraphTensor *product = [graph multiplicationWithPrimaryTensor:a secondaryTensor:b name:nil];
    MPSGraphTensor *quotient = [graph divisionWithPrimaryTensor:a secondaryTensor:b name:nil];
    MPSGraphTensor *two = [graph constantWithScalar:2.0 dataType:MPSDataTypeFloat32];
    MPSGraphTensor *power = [graph powerWithPrimaryTensor:a secondaryTensor:two name:nil];
    MPSGraphTensor *root = [graph squareRootWithTensor:[graph absoluteWithTensor:a name:nil] name:nil];
    MPSGraphTensor *greater = [graph greaterThanWithPrimaryTensor:a secondaryTensor:b name:nil];
    MPSGraphTensor *chosen = [graph selectWithPredicateTensor:greater truePredicateTensor:a falsePredicateTensor:b name:nil];
    MPSGraphTensor *clamped = [graph clampWithTensor:a
                                      minValueTensor:[graph constantWithScalar:-1.0 dataType:MPSDataTypeFloat32]
                                      maxValueTensor:[graph constantWithScalar:2.5 dataType:MPSDataTypeFloat32]
                                                name:nil];
    MPSGraphTensor *exponent = [graph exponentWithTensor:a name:nil];
    MPSGraphTensor *negated = [graph negativeWithTensor:a name:nil];
    MPSGraphTensor *rounded = [graph rintWithTensor:a name:nil];

    float av[6] = { 1.5f, -2.0f, 3.0f, 0.5f, 4.0f, -6.5f };
    float bv[3] = { 2.0f, -1.0f, 0.25f };
    NSDictionary *results = run(graph, @{ a: feed(av, sizeof(av), @[ @2, @3 ], MPSDataTypeFloat32),
                                          b: feed(bv, sizeof(bv), @[ @3 ], MPSDataTypeFloat32) },
                                @[ sum, product, quotient, power, root, greater, chosen, clamped, exponent, negated, rounded ]);
    CHECK(results != nil);
    if (results == nil)
        return;
    float e[6], got[6];
    unsigned char flags[6];
    CHECK(sameShape(results[sum], (@[ @2, @3 ])));

#define ELEMENTWISE(tensor, expr, tolerance) \
    do { \
        for (int i = 0; i < 6; i++) { float x = av[i], y = bv[i % 3]; (void)y; e[i] = (expr); } \
        readBack(results[tensor], got); \
        CHECK(closeF(got, e, 6, tolerance)); \
    } while (0)

    ELEMENTWISE(sum, x + y, 0);
    ELEMENTWISE(product, x * y, 0);
    ELEMENTWISE(quotient, x / y, 1e-6f);
    ELEMENTWISE(power, x * x, 1e-5f);
    ELEMENTWISE(root, sqrtf(fabsf(x)), 1e-6f);
    ELEMENTWISE(chosen, x > y ? x : y, 0);
    ELEMENTWISE(clamped, fminf(fmaxf(x, -1.0f), 2.5f), 0);
    ELEMENTWISE(exponent, expf(x), 1e-5f);
    ELEMENTWISE(negated, -x, 0);
    ELEMENTWISE(rounded, rintf(x), 0);

    CHECK(((MPSGraphTensorData *)results[greater]).dataType == MPSDataTypeBool);
    readBack(results[greater], flags);
    for (int i = 0; i < 6; i++)
        CHECK(flags[i] == (av[i] > bv[i % 3] ? 1 : 0));
}

static void testIntegerTypes(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @4 ] dataType:MPSDataTypeInt32 name:nil];
    MPSGraphTensor *b = [graph placeholderWithShape:@[ @4 ] dataType:MPSDataTypeInt32 name:nil];
    MPSGraphTensor *modulo = [graph floorModuloWithPrimaryTensor:a secondaryTensor:b name:nil];
    MPSGraphTensor *quotient = [graph divisionWithPrimaryTensor:a secondaryTensor:b name:nil];
    MPSGraphTensor *shifted = [graph bitwiseLeftShiftWithPrimaryTensor:a
                                                       secondaryTensor:[graph constantWithScalar:2 dataType:MPSDataTypeInt32]
                                                                  name:nil];
    MPSGraphTensor *u8 = [graph placeholderWithShape:@[ @4 ] dataType:MPSDataTypeUInt8 name:nil];
    MPSGraphTensor *u8sum = [graph additionWithPrimaryTensor:u8 secondaryTensor:u8 name:nil];
    MPSGraphTensor *i8 = [graph placeholderWithShape:@[ @4 ] dataType:MPSDataTypeInt8 name:nil];
    MPSGraphTensor *i8abs = [graph absoluteWithTensor:i8 name:nil];
    MPSGraphTensor *notTensor = [graph notWithTensor:[graph equalWithPrimaryTensor:a secondaryTensor:b name:nil] name:nil];

    int32_t av[4] = { 7, -7, 9, -9 }, bv[4] = { 3, 3, -4, -4 };
    uint8_t uv[4] = { 1, 100, 27, 127 };
    int8_t iv[4] = { -5, 5, -128 + 1, 0 };
    NSDictionary *results = run(graph, @{ a: feed(av, sizeof(av), @[ @4 ], MPSDataTypeInt32),
                                          b: feed(bv, sizeof(bv), @[ @4 ], MPSDataTypeInt32),
                                          u8: feed(uv, sizeof(uv), @[ @4 ], MPSDataTypeUInt8),
                                          i8: feed(iv, sizeof(iv), @[ @4 ], MPSDataTypeInt8) },
                                @[ modulo, quotient, shifted, u8sum, i8abs, notTensor ]);
    CHECK(results != nil);
    if (results == nil)
        return;
    int32_t got[4];
    readBack(results[modulo], got);
    for (int i = 0; i < 4; i++)
        CHECK(got[i] == av[i] % bv[i]); // see test_quirk_integer_floor_modulo_is_truncated
    readBack(results[quotient], got);
    for (int i = 0; i < 4; i++)
        CHECK(got[i] == av[i] / bv[i]);
    readBack(results[shifted], got);
    for (int i = 0; i < 4; i++)
        CHECK(got[i] == (int32_t)((uint32_t)av[i] << 2));
    uint8_t u[4];
    readBack(results[u8sum], u);
    for (int i = 0; i < 4; i++)
        CHECK(u[i] == (uint8_t)(uv[i] + uv[i]));
    int8_t s[4];
    readBack(results[i8abs], s);
    for (int i = 0; i < 4; i++)
        CHECK(s[i] == (int8_t)abs(iv[i]));
    uint8_t flags[4];
    readBack(results[notTensor], flags);
    for (int i = 0; i < 4; i++)
        CHECK(flags[i] == (av[i] != bv[i]));
}

// QUIRK: observed on macOS 27.3 arm64, inputs and outputs below.
static void test_quirk_integer_floor_modulo_is_truncated(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @8 ] dataType:MPSDataTypeInt32 name:nil];
    MPSGraphTensor *b = [graph placeholderWithShape:@[ @8 ] dataType:MPSDataTypeInt32 name:nil];
    MPSGraphTensor *modulo = [graph floorModuloWithPrimaryTensor:a secondaryTensor:b name:nil];
    int32_t av[8] = { 7, -7, 7, -7, 5, 0, -128, 6 }, bv[8] = { 3, 3, -3, -3, 0, 5, -1, 3 };
    int32_t expected[8] = { 1, -1, 1, -1, 5, 0, 0, 0 }, got[8];
    NSDictionary *results = run(graph, @{ a: feed(av, sizeof(av), @[ @8 ], MPSDataTypeInt32),
                                          b: feed(bv, sizeof(bv), @[ @8 ], MPSDataTypeInt32) }, @[ modulo ]);
    CHECK(results != nil);
    if (results == nil)
        return;
    readBack(results[modulo], got);
    for (int i = 0; i < 8; i++)
        CHECK(got[i] == expected[i]);
}

static void testFloat16(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @4 ] dataType:MPSDataTypeFloat16 name:nil];
    MPSGraphTensor *product = [graph multiplicationWithPrimaryTensor:a secondaryTensor:a name:nil];
    MPSGraphTensor *asFloat = [graph castTensor:product toType:MPSDataTypeFloat32 name:nil];
    _Float16 av[4] = { 0.5f16, -1.5f16, 2.0f16, 3.25f16 };
    NSDictionary *results = run(graph, @{ a: feed(av, sizeof(av), @[ @4 ], MPSDataTypeFloat16) }, @[ product, asFloat ]);
    CHECK(results != nil);
    if (results == nil)
        return;
    _Float16 half[4];
    float got[4], e[4];
    readBack(results[product], half);
    readBack(results[asFloat], got);
    for (int i = 0; i < 4; i++) {
        e[i] = (float)av[i] * (float)av[i];
        CHECK((float)half[i] == e[i]);
    }
    CHECK(closeF(got, e, 4, 0));
}

static void testReductions(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @2, @3 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *rowSums = [graph reductionSumWithTensor:a axis:1 name:nil];
    MPSGraphTensor *columnMax = [graph reductionMaximumWithTensor:a axis:0 name:nil];
    MPSGraphTensor *total = [graph reductionSumWithTensor:a axes:nil name:nil];
    MPSGraphTensor *product = [graph reductionProductWithTensor:a axes:@[ @0, @1 ] name:nil];
    MPSGraphTensor *argMax = [graph reductionArgMaximumWithTensor:a axis:1 name:nil];
    MPSGraphTensor *argMin = [graph reductionArgMinimumWithTensor:a axis:-2 name:nil];
    MPSGraphTensor *any = [graph reductionOrWithTensor:[graph greaterThanWithPrimaryTensor:a
                                                                       secondaryTensor:[graph constantWithScalar:3.5 dataType:MPSDataTypeFloat32]
                                                                                  name:nil]
                                                  axis:1
                                                  name:nil];
    float av[6] = { 1, 5, 2, 4, -3, 4 };
    NSDictionary *results = run(graph, @{ a: feed(av, sizeof(av), @[ @2, @3 ], MPSDataTypeFloat32) },
                                @[ rowSums, columnMax, total, product, argMax, argMin, any ]);
    CHECK(results != nil);
    if (results == nil)
        return;
    float got[3];
    CHECK(sameShape(results[rowSums], (@[ @2, @1 ])));
    readBack(results[rowSums], got);
    CHECK(got[0] == 8 && got[1] == 5);
    CHECK(sameShape(results[columnMax], (@[ @1, @3 ])));
    readBack(results[columnMax], got);
    CHECK(got[0] == 4 && got[1] == 5 && got[2] == 4);
    CHECK(sameShape(results[total], (@[ @1, @1 ])));
    readBack(results[total], got);
    CHECK(got[0] == 13);
    readBack(results[product], got);
    CHECK(got[0] == 1 * 5 * 2 * 4 * -3 * 4);
    int32_t index[3];
    CHECK(((MPSGraphTensorData *)results[argMax]).dataType == MPSDataTypeInt32);
    readBack(results[argMax], index);
    CHECK(index[0] == 1 && index[1] == 0); // the first of equal maxima
    readBack(results[argMin], index);
    CHECK(index[0] == 0 && index[1] == 1 && index[2] == 0);
    uint8_t flags[2];
    readBack(results[any], flags);
    CHECK(flags[0] == 1 && flags[1] == 1);
}

static void testMatrixMultiplication(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @2, @2, @3 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *b = [graph placeholderWithShape:@[ @3, @2 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *c = [graph matrixMultiplicationWithPrimaryTensor:a secondaryTensor:b name:nil];
    MPSGraphTensor *ia = [graph placeholderWithShape:@[ @2, @2 ] dataType:MPSDataTypeInt32 name:nil];
    MPSGraphTensor *ic = [graph matrixMultiplicationWithPrimaryTensor:ia secondaryTensor:ia name:nil];
    float av[12], bv[6], e[8], got[8];
    for (int i = 0; i < 12; i++)
        av[i] = (float)(i - 4) * 0.5f;
    for (int i = 0; i < 6; i++)
        bv[i] = (float)(i + 1);
    for (int batch = 0; batch < 2; batch++)
        for (int m = 0; m < 2; m++)
            for (int n = 0; n < 2; n++) {
                float s = 0;
                for (int k = 0; k < 3; k++)
                    s += av[batch * 6 + m * 3 + k] * bv[k * 2 + n];
                e[batch * 4 + m * 2 + n] = s;
            }
    int32_t iv[4] = { 1, 2, 3, 4 };
    NSDictionary *results = run(graph, @{ a: feed(av, sizeof(av), @[ @2, @2, @3 ], MPSDataTypeFloat32),
                                          b: feed(bv, sizeof(bv), @[ @3, @2 ], MPSDataTypeFloat32),
                                          ia: feed(iv, sizeof(iv), @[ @2, @2 ], MPSDataTypeInt32) },
                                @[ c, ic ]);
    CHECK(results != nil);
    if (results == nil)
        return;
    CHECK(sameShape(results[c], (@[ @2, @2, @2 ])));
    readBack(results[c], got);
    CHECK(closeF(got, e, 8, 1e-6f));
    int32_t igot[4];
    readBack(results[ic], igot);
    CHECK(igot[0] == 7 && igot[1] == 10 && igot[2] == 15 && igot[3] == 22);
}

static void testShapeOps(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @2, @3 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *transposed = [graph transposeTensor:a dimension:0 withDimension:1 name:nil];
    MPSGraphTensor *reshaped = [graph reshapeTensor:a withShape:@[ @3, @-1 ] name:nil];
    MPSGraphTensor *sliced = [graph sliceTensor:a dimension:1 start:1 length:2 name:nil];
    MPSGraphTensor *strided = [graph sliceTensor:a starts:@[ @0, @2 ] ends:@[ @2, @-4 ] strides:@[ @1, @-2 ] name:nil];
    MPSGraphTensor *joined = [graph concatTensor:a withTensor:a dimension:0 name:nil];
    MPSGraphTensor *interleaved = [graph concatTensors:@[ a, a ] dimension:1 interleave:YES name:nil];
    MPSGraphTensor *broadcast = [graph broadcastTensor:[graph reshapeTensor:a withShape:@[ @2, @1, @3 ] name:nil]
                                               toShape:@[ @2, @2, @3 ]
                                                  name:nil];
    MPSGraphTensor *tiled = [graph tileTensor:a withMultiplier:@[ @1, @2 ] name:nil];
    MPSGraphTensor *reversed = [graph reverseTensor:a axes:@[ @1 ] name:nil];
    NSArray *parts = [graph splitTensor:a splitSizes:@[ @1, @2 ] axis:1 name:nil];
    MPSGraphTensor *stacked = [graph stackTensors:@[ a, a ] axis:0 name:nil];
    MPSGraphTensor *asInt = [graph castTensor:a toType:MPSDataTypeInt32 name:nil];
    MPSGraphTensor *expanded = [graph expandDimsOfTensor:a axis:1 name:nil];
    MPSGraphTensor *squeezed = [graph squeezeTensor:expanded name:nil];
    MPSGraphTensor *shape = [graph shapeOfTensor:a name:nil];
    MPSGraphTensor *coordinates = [graph coordinateAlongAxis:1 withShape:@[ @2, @3 ] name:nil];
    MPSGraphTensor *flat = [graph flatten2DTensor:stacked axis:1 name:nil];

    float av[6] = { 0, 1, 2, 3, 4, 5 };
    NSArray *targets = @[ transposed, reshaped, sliced, strided, joined, interleaved, broadcast, tiled, reversed,
                          parts[0], parts[1], stacked, asInt, squeezed, shape, coordinates, flat ];
    NSDictionary *results = run(graph, @{ a: feed(av, sizeof(av), @[ @2, @3 ], MPSDataTypeFloat32) }, targets);
    CHECK(results != nil);
    if (results == nil)
        return;
    float got[16];

#define EXPECT(tensor, shapeArray, ...) \
    do { \
        float expected[] = { __VA_ARGS__ }; \
        size_t n = sizeof(expected) / sizeof(expected[0]); \
        CHECK(sameShape(results[tensor], shapeArray)); \
        readBack(results[tensor], got); \
        CHECK(closeF(got, expected, n, 0)); \
    } while (0)

    EXPECT(transposed, (@[ @3, @2 ]), 0, 3, 1, 4, 2, 5);
    EXPECT(reshaped, (@[ @3, @2 ]), 0, 1, 2, 3, 4, 5);
    EXPECT(sliced, (@[ @2, @2 ]), 1, 2, 4, 5);
    EXPECT(strided, (@[ @2, @2 ]), 2, 0, 5, 3);
    EXPECT(joined, (@[ @4, @3 ]), 0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5);
    EXPECT(interleaved, (@[ @2, @6 ]), 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5);
    EXPECT(broadcast, (@[ @2, @2, @3 ]), 0, 1, 2, 0, 1, 2, 3, 4, 5, 3, 4, 5);
    EXPECT(tiled, (@[ @2, @6 ]), 0, 1, 2, 0, 1, 2, 3, 4, 5, 3, 4, 5);
    EXPECT(reversed, (@[ @2, @3 ]), 2, 1, 0, 5, 4, 3);
    EXPECT(parts[0], (@[ @2, @1 ]), 0, 3);
    EXPECT(parts[1], (@[ @2, @2 ]), 1, 2, 4, 5);
    EXPECT(stacked, (@[ @2, @2, @3 ]), 0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5);
    EXPECT(squeezed, (@[ @2, @3 ]), 0, 1, 2, 3, 4, 5);
    EXPECT(flat, (@[ @2, @6 ]), 0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5);

    int32_t ints[6];
    readBack(results[asInt], ints);
    for (int i = 0; i < 6; i++)
        CHECK(ints[i] == i);
    CHECK(sameShape(results[shape], (@[ @2 ])));
    readBack(results[shape], ints);
    CHECK(ints[0] == 2 && ints[1] == 3);
    readBack(results[coordinates], ints);
    for (int i = 0; i < 6; i++)
        CHECK(ints[i] == i % 3);
}

static void testVariables(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    float initial[2] = { 1, 2 };
    MPSGraphTensor *variable = [graph variableWithData:[NSData dataWithBytes:initial length:sizeof(initial)]
                                                 shape:@[ @2 ]
                                              dataType:MPSDataTypeFloat32
                                                  name:@"v"];
    CHECK([variable.operation isKindOfClass:[MPSGraphVariableOp class]]);
    MPSGraphTensor *read = [graph readVariable:variable name:nil];
    MPSGraphTensor *next = [graph additionWithPrimaryTensor:read
                                            secondaryTensor:[graph constantWithScalar:10 dataType:MPSDataTypeFloat32]
                                                       name:nil];
    MPSGraphOperation *assign = [graph assignVariable:variable withValueOfTensor:next name:nil];

    // the read in a run sees the value from before the run's assignment
    NSDictionary *results = [graph runWithFeeds:@{} targetTensors:@[ read ] targetOperations:@[ assign ]];
    float got[2];
    CHECK(results != nil);
    readBack(results[read], got);
    CHECK(got[0] == 1 && got[1] == 2);
    results = [graph runWithFeeds:@{} targetTensors:@[ read ] targetOperations:@[ assign ]];
    readBack(results[read], got);
    CHECK(got[0] == 11 && got[1] == 12);
    results = [graph runWithFeeds:@{} targetTensors:@[ variable ] targetOperations:nil];
    readBack(results[variable], got);
    CHECK(got[0] == 21 && got[1] == 22);
}

static void testQueuesBuffersAndExecutables(id<MTLDevice> device)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @4 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *b = [graph squareWithTensor:a name:nil];
    float av[4] = { 1, -2, 3, -4 }, got[4];
    id<MTLBuffer> input = [device newBufferWithBytes:av length:sizeof(av) options:MTLResourceStorageModeShared];
    id<MTLBuffer> output = [device newBufferWithLength:sizeof(av) options:MTLResourceStorageModeShared];
    id<MTLCommandQueue> queue = [device newCommandQueue];
    MPSGraphTensorData *inputData = [[[MPSGraphTensorData alloc] initWithMTLBuffer:input shape:@[ @4 ] dataType:MPSDataTypeFloat32] autorelease];
    MPSGraphTensorData *outputData = [[[MPSGraphTensorData alloc] initWithMTLBuffer:output shape:@[ @4 ] dataType:MPSDataTypeFloat32] autorelease];

    // results written into the caller's buffer
    [graph runWithMTLCommandQueue:queue feeds:@{ a: inputData } targetOperations:nil resultsDictionary:@{ b: outputData }];
    memcpy(got, [output contents], sizeof(got));
    CHECK(got[0] == 1 && got[1] == 4 && got[2] == 9 && got[3] == 16);

    // asynchronous run: the completion handler gets the results
    __block int completions = 0;
    __block float first = 0;
    MPSGraphExecutionDescriptor *descriptor = [[MPSGraphExecutionDescriptor new] autorelease];
    descriptor.waitUntilCompleted = YES;
    descriptor.completionHandler = ^(MPSGraphTensorDataDictionary *results, NSError *error) {
        float values[4];
        CHECK(error == nil);
        readBack(results[b], values);
        first = values[1];
        completions++;
    };
    NSDictionary *results = [graph runAsyncWithMTLCommandQueue:queue
                                                         feeds:@{ a: inputData }
                                                 targetTensors:@[ b ]
                                              targetOperations:nil
                                           executionDescriptor:descriptor];
    CHECK(results != nil);
    CHECK(completions == 1 && first == 4);

    // encoding into the caller's command buffer
    MPSCommandBuffer *commandBuffer = [MPSCommandBuffer commandBufferFromCommandQueue:queue];
    results = [graph encodeToCommandBuffer:commandBuffer feeds:@{ a: inputData } targetTensors:@[ b ] targetOperations:nil executionDescriptor:nil];
    [commandBuffer commit];
    [commandBuffer waitUntilCompleted];
    readBack(results[b], got);
    CHECK(got[3] == 16);

    // compiled executable: inputs follow feedTensors, results follow targetTensors
    MPSGraphShapedType *type = [[[MPSGraphShapedType alloc] initWithShape:@[ @4 ] dataType:MPSDataTypeFloat32] autorelease];
    MPSGraphExecutable *executable = [graph compileWithDevice:g_device
                                                        feeds:@{ a: type }
                                                targetTensors:@[ b ]
                                             targetOperations:nil
                                        compilationDescriptor:nil];
    NSArray *outputs = [executable runWithMTLCommandQueue:queue inputsArray:@[ inputData ] resultsArray:nil executionDescriptor:nil];
    CHECK(outputs.count == 1);
    if (outputs.count == 1) {
        readBack(outputs[0], got);
        CHECK(got[0] == 1 && got[2] == 9);
    }

    // an unfed placeholder: no results
    MPSGraphTensor *unfed = [graph placeholderWithShape:@[ @1 ] dataType:MPSDataTypeFloat32 name:nil];
    CHECK([graph runWithFeeds:@{} targetTensors:@[ unfed ] targetOperations:nil] == nil);

    [(id)input release];
    [(id)output release];
    [(id)queue release];
}

static void testFloat16LinearAlgebra(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @2, @3 ] dataType:MPSDataTypeFloat16 name:nil];
    MPSGraphTensor *b = [graph placeholderWithShape:@[ @3, @2 ] dataType:MPSDataTypeFloat16 name:nil];
    MPSGraphTensor *product = [graph matrixMultiplicationWithPrimaryTensor:a secondaryTensor:b name:nil];
    MPSGraphTensor *rows = [graph reductionSumWithTensor:a axis:1 name:nil];
    MPSGraphTensor *columns = [graph reductionMaximumWithTensor:a axis:0 name:nil];
    // every value and sum below is exact in half precision
    _Float16 av[6] = { 0.5f16, -1.5f16, 2.0f16, 3.0f16, 0.25f16, -4.0f16 };
    _Float16 bv[6] = { 1.0f16, 2.0f16, -2.0f16, 0.5f16, 4.0f16, 1.0f16 };
    NSDictionary *results = run(graph, @{ a: feed(av, sizeof(av), @[ @2, @3 ], MPSDataTypeFloat16),
                                          b: feed(bv, sizeof(bv), @[ @3, @2 ], MPSDataTypeFloat16) },
                                @[ product, rows, columns ]);
    CHECK(results != nil);
    if (results == nil)
        return;
    _Float16 got[4], sums[2], maxima[3];
    readBack(results[product], got);
    readBack(results[rows], sums);
    readBack(results[columns], maxima);
    for (int m = 0; m < 2; m++) {
        for (int n = 0; n < 2; n++) {
            float e = 0;
            for (int k = 0; k < 3; k++)
                e += (float)av[m * 3 + k] * (float)bv[k * 2 + n];
            CHECK((float)got[m * 2 + n] == e);
        }
        CHECK((float)sums[m] == (float)av[m * 3] + (float)av[m * 3 + 1] + (float)av[m * 3 + 2]);
    }
    for (int k = 0; k < 3; k++)
        CHECK((float)maxima[k] == fmaxf((float)av[k], (float)av[3 + k]));
}

int main(void)
{
    @autoreleasepool {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (device == nil) {
            printf("SKIP: no Metal device\n");
            return 77;
        }
        g_device = [MPSGraphDevice deviceWithMTLDevice:device];
        testArithmetic();
        testIntegerTypes();
        test_quirk_integer_floor_modulo_is_truncated();
        testFloat16();
        testFloat16LinearAlgebra();
        testReductions();
        testMatrixMultiplication();
        testShapeOps();
        testVariables();
        testQueuesBuffersAndExecutables(device);
        [(id)device release];
    }
    if (g_failures == 0)
        printf("PASS\n");
    return g_failures ? 1 : 0;
}
