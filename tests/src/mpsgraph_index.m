// Copyright (C) 2026 Lubos Dolezel
//
// MPSGraph gather, scatter, sort, topK, nonZero, oneHot, bandPart, cumulative, inverse, random and
// quantization ops on a Metal device, against values computed here on the CPU. Random values are
// checked for determinism from a seed or state and for the moments of their distribution (Apple's
// streams are not specified). Exits 77 when there is no Metal device.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <MetalPerformanceShaders/MetalPerformanceShaders.h>
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static MPSGraphDevice *g_device;

static MPSGraphTensor *constantF(MPSGraph *g, const float *v, MPSShape *shape)
{
    NSUInteger n = 1;
    for (NSNumber *d in shape)
        n *= d.unsignedIntegerValue;
    return [g constantWithData:[NSData dataWithBytes:v length:n * 4] shape:shape dataType:MPSDataTypeFloat32];
}

static MPSGraphTensor *constantI(MPSGraph *g, const int32_t *v, MPSShape *shape)
{
    NSUInteger n = 1;
    for (NSNumber *d in shape)
        n *= d.unsignedIntegerValue;
    return [g constantWithData:[NSData dataWithBytes:v length:n * 4] shape:shape dataType:MPSDataTypeInt32];
}

// Runs one tensor and reads it back; NO when the run failed or the shape differs.
static BOOL evaluate(MPSGraph *g, MPSGraphTensor *t, MPSShape *shape, void *out)
{
    MPSGraphTensorData *data = [g runWithFeeds:@{} targetTensors:@[ t ] targetOperations:nil][t];
    if (data == nil || (shape != nil && ![data.shape isEqualToArray:shape]))
        return NO;
    [[data mpsndarray] readBytes:out strideBytes:NULL];
    return YES;
}

static BOOL equalF(const float *a, const float *b, size_t n, float tolerance)
{
    for (size_t i = 0; i < n; i++) {
        if (fabsf(a[i] - b[i]) > tolerance * fmaxf(1.0f, fabsf(b[i]))) {
            printf("  element %zu: got %g, expected %g\n", i, a[i], b[i]);
            return NO;
        }
    }
    return YES;
}

static BOOL equalI(const int32_t *a, const int32_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            printf("  element %zu: got %d, expected %d\n", i, a[i], b[i]);
            return NO;
        }
    }
    return YES;
}

#define EXPECT_F(tensor, shape, ...) \
    do { \
        const float e_[] = { __VA_ARGS__ }; \
        float got_[sizeof(e_) / sizeof(e_[0])]; \
        CHECK(evaluate(g, tensor, shape, got_) && equalF(got_, e_, sizeof(e_) / sizeof(e_[0]), 1e-5f)); \
    } while (0)
#define EXPECT_I(tensor, shape, ...) \
    do { \
        const int32_t e_[] = { __VA_ARGS__ }; \
        int32_t got_[sizeof(e_) / sizeof(e_[0])]; \
        CHECK(evaluate(g, tensor, shape, got_) && equalI(got_, e_, sizeof(e_) / sizeof(e_[0]))); \
    } while (0)
#define S(...) @[ __VA_ARGS__ ]

static void testGatherScatter(void)
{
    MPSGraph *g = [[MPSGraph new] autorelease];
    const float sv[6] = { 1, 2, 3, 4, 5, 6 };
    MPSGraphTensor *src = constantF(g, sv, S(@3, @2));
    const int32_t iv[3] = { 2, 0, 5 };
    MPSGraphTensor *idx = constantI(g, iv, S(@3));
    EXPECT_F([g gatherWithUpdatesTensor:src indicesTensor:idx axis:0 batchDimensions:0 name:nil], S(@3, @2),
             5, 6, 1, 2, 0, 0);
    const int32_t nd[4] = { 1, 1, 2, 0 };
    EXPECT_F([g gatherNDWithUpdatesTensor:src indicesTensor:constantI(g, nd, S(@2, @2)) batchDimensions:0 name:nil],
             S(@2), 4, 5);
    const int32_t along[6] = { 1, 0, 0, 1, 1, 1 };
    EXPECT_F([g gatherAlongAxis:1 withUpdatesTensor:src indicesTensor:constantI(g, along, S(@3, @2)) name:nil], S(@3, @2),
             2, 1, 3, 4, 6, 6);

    const float uv[3] = { 10, 20, 30 };
    MPSGraphTensor *up = constantF(g, uv, S(@3));
    const int32_t si[3] = { 1, 3, 1 };
    MPSGraphTensor *ndIdx = constantI(g, si, S(@3, @1));
    EXPECT_F([g scatterNDWithUpdatesTensor:up indicesTensor:ndIdx shape:S(@5) batchDimensions:0 name:nil], S(@5),
             0, 40, 0, 20, 0);
    // elements no update reaches hold the value that leaves the mode's operation unchanged
    float most[5];
    CHECK(evaluate(g, [g scatterNDWithUpdatesTensor:up indicesTensor:ndIdx shape:S(@5) batchDimensions:0
                                              mode:MPSGraphScatterModeMax name:nil], S(@5), most));
    CHECK(most[0] == -INFINITY && most[1] == 30 && most[2] == -INFINITY && most[3] == 20 && most[4] == -INFINITY);
    EXPECT_F([g scatterNDWithUpdatesTensor:up indicesTensor:ndIdx shape:S(@5) batchDimensions:0
                                      mode:MPSGraphScatterModeMul name:nil], S(@5), 1, 300, 1, 20, 1);
    const float dv[5] = { 1, 2, 3, 4, 5 };
    MPSGraphTensor *data = constantF(g, dv, S(@5));
    EXPECT_F([g scatterNDWithDataTensor:data updatesTensor:up indicesTensor:ndIdx batchDimensions:0
                                   mode:MPSGraphScatterModeMul name:nil], S(@5), 1, 600, 3, 80, 5);
    EXPECT_F([g scatterWithDataTensor:data updatesTensor:up indicesTensor:constantI(g, si, S(@3)) axis:0
                                 mode:MPSGraphScatterModeAdd name:nil], S(@5), 1, 42, 3, 24, 5);

    // the example of the documentation of scatterAlongAxis
    const float zv[12] = { 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3 }, w[6] = { 1, 2, 3, 4, 5, 6 };
    const int32_t wi[6] = { 2, 1, 0, 1, 3, 2 };
    EXPECT_F([g scatterAlongAxis:0 withDataTensor:constantF(g, zv, S(@4, @3)) updatesTensor:constantF(g, w, S(@2, @3))
                   indicesTensor:constantI(g, wi, S(@2, @3)) mode:MPSGraphScatterModeAdd name:nil],
             S(@4, @3), 0, 0, 3, 5, 3, 1, 3, 2, 8, 3, 8, 3);
}

static void testSortAndTopK(void)
{
    MPSGraph *g = [[MPSGraph new] autorelease];
    const float v[8] = { 3, 1, 4, 1, 5, -9, 2, 6 };
    MPSGraphTensor *x = constantF(g, v, S(@2, @4));
    EXPECT_F([g sortWithTensor:x axis:1 name:nil], S(@2, @4), 1, 1, 3, 4, -9, 2, 5, 6);
    EXPECT_I([g argSortWithTensor:x axis:1 name:nil], S(@2, @4), 1, 3, 0, 2, 1, 2, 0, 3);
    EXPECT_F([g sortWithTensor:x axis:0 descending:YES name:nil], S(@2, @4), 5, 1, 4, 6, 3, -9, 2, 1);
    NSArray<MPSGraphTensor *> *top = [g topKWithSourceTensor:x k:2 name:nil];
    EXPECT_F(top[0], S(@2, @2), 4, 3, 6, 5);
    EXPECT_I(top[1], S(@2, @2), 2, 0, 3, 0);
    NSArray<MPSGraphTensor *> *bottom = [g bottomKWithSourceTensor:x axis:1 k:1 name:nil];
    EXPECT_F(bottom[0], S(@2, @1), 1, -9);
    const float gv[4] = { 1, 2, 3, 4 };
    EXPECT_F([g topKWithGradientTensor:constantF(g, gv, S(@2, @2)) source:x k:2 name:nil], S(@2, @4),
             2, 0, 1, 0, 4, 0, 0, 3);

    // a long line, merged over many passes
    enum { N = 1000 };
    static float r[N], sorted[N], got[N];
    static int32_t order[N];
    uint32_t seed = 12345;
    for (int i = 0; i < N; i++) {
        seed = seed * 1103515245 + 12345;
        r[i] = sorted[i] = (float)((seed >> 16) % 37);
    }
    for (int i = 1; i < N; i++) {
        float key = sorted[i];
        int j = i - 1;
        for (; j >= 0 && sorted[j] > key; j--)
            sorted[j + 1] = sorted[j];
        sorted[j + 1] = key;
    }
    MPSGraphTensor *lx = constantF(g, r, S(@(N)));
    CHECK(evaluate(g, [g sortWithTensor:lx axis:0 name:nil], S(@(N)), got) && equalF(got, sorted, N, 0));
    CHECK(evaluate(g, [g argSortWithTensor:lx axis:0 name:nil], S(@(N)), order));
    for (int i = 0; i < N; i++) {
        CHECK(r[order[i]] == sorted[i]);
        CHECK(i == 0 || sorted[i] != sorted[i - 1] || order[i] > order[i - 1]); // stable
    }
}

static void testOtherOps(void)
{
    MPSGraph *g = [[MPSGraph new] autorelease];
    const float z[6] = { 1, 0, 3, 0, 10, 0 };
    MPSGraphTensor *zt = constantF(g, z, S(@2, @3));
    EXPECT_I([g nonZeroIndicesOfTensor:zt name:nil], S(@3, @2), 0, 0, 0, 2, 1, 1);
    const int32_t oi[2] = { 2, 0 };
    EXPECT_F([g oneHotWithIndicesTensor:constantI(g, oi, S(@2)) depth:3 name:nil], S(@2, @3), 0, 0, 1, 1, 0, 0);
    EXPECT_F([g oneHotWithIndicesTensor:constantI(g, oi, S(@2)) depth:3 axis:0 dataType:MPSDataTypeFloat32
                                onValue:5 offValue:-1 name:nil], S(@3, @2), -1, 5, -1, -1, 5, -1);
    const float m[9] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };
    MPSGraphTensor *mt = constantF(g, m, S(@3, @3));
    EXPECT_F([g bandPartWithTensor:mt numLower:0 numUpper:-1 name:nil], S(@3, @3), 1, 2, 3, 0, 5, 6, 0, 0, 9);
    EXPECT_F([g bandPartWithTensor:mt numLower:1 numUpper:0 name:nil], S(@3, @3), 1, 0, 0, 4, 5, 0, 0, 8, 9);

    const float c[6] = { 1, 2, 3, 4, -1, 5 };
    MPSGraphTensor *ct = constantF(g, c, S(@2, @3));
    EXPECT_F([g cumulativeSumWithTensor:ct axis:1 name:nil], S(@2, @3), 1, 3, 6, 4, 3, 8);
    EXPECT_F([g cumulativeSumWithTensor:ct axis:1 exclusive:YES reverse:NO name:nil], S(@2, @3), 0, 1, 3, 0, 4, 3);
    EXPECT_F([g cumulativeProductWithTensor:ct axis:0 name:nil], S(@2, @3), 1, 2, 3, 4, -2, 15);
    EXPECT_F([g cumulativeMaximumWithTensor:ct axis:1 exclusive:YES reverse:NO name:nil], S(@2, @3),
             -FLT_MAX, 1, 2, -FLT_MAX, 4, 4);
    EXPECT_F([g cumulativeMinimumWithTensor:ct axis:1 exclusive:NO reverse:YES name:nil], S(@2, @3), 1, 2, 3, -1, -1, 5);

    const float a[8] = { 4, 7, 2, 6, 0, 1, 2, 0 }; // second matrix needs pivoting
    MPSGraphTensor *at = constantF(g, a, S(@2, @2, @2));
    EXPECT_F([g inverseOfTensor:at name:nil], S(@2, @2, @2), 0.6f, -0.7f, -0.2f, 0.4f, 0, 0.5f, 1, 0);
}

static void testQuantization(void)
{
    MPSGraph *g = [[MPSGraph new] autorelease];
    const float v[4] = { -1.0f, 0.26f, 1.0f, 100.0f };
    MPSGraphTensor *x = constantF(g, v, S(@4));
    MPSGraphTensor *q = [g quantizeTensor:x scale:0.5 zeroPoint:3 dataType:MPSDataTypeInt8 name:nil];
    int8_t got[4];
    const int8_t expected[4] = { 1, 4, 5, 127 };
    CHECK(evaluate(g, q, S(@4), got) && memcmp(got, expected, 4) == 0);
    EXPECT_F([g dequantizeTensor:q scale:0.5 zeroPoint:3 dataType:MPSDataTypeFloat32 name:nil], S(@4), -1, 0.5f, 1, 62);
    const float per[4] = { 1, 2, 4, 8 }, scales[2] = { 1, 2 };
    MPSGraphTensor *px = constantF(g, per, S(@2, @2));
    MPSGraphTensor *pq = [g quantizeTensor:px scaleTensor:constantF(g, scales, S(@2)) zeroPoint:0
                                  dataType:MPSDataTypeUInt8 axis:1 name:nil];
    uint8_t pg[4];
    const uint8_t pe[4] = { 1, 1, 4, 4 };
    CHECK(evaluate(g, pq, S(@2, @2), pg) && memcmp(pg, pe, 4) == 0);
    float table[256];
    for (int i = 0; i < 256; i++)
        table[i] = i * 0.25f;
    const uint8_t li[3] = { 0, 4, 255 };
    MPSGraphTensor *lt = [g constantWithData:[NSData dataWithBytes:li length:3] shape:S(@3) dataType:MPSDataTypeUInt8];
    EXPECT_F([g dequantizeTensor:lt LUTTensor:constantF(g, table, S(@256)) name:nil], S(@3), 0, 1, 63.75f);
}

enum { COUNT = 100000 };

static void moments(const float *v, double *mean, double *variance, float *lowest, float *highest)
{
    double sum = 0, squares = 0;
    *lowest = INFINITY;
    *highest = -INFINITY;
    for (int i = 0; i < COUNT; i++) {
        sum += v[i];
        squares += (double)v[i] * v[i];
        *lowest = fminf(*lowest, v[i]);
        *highest = fmaxf(*highest, v[i]);
    }
    *mean = sum / COUNT;
    *variance = squares / COUNT - *mean * *mean;
}

static void testRandom(void)
{
    MPSGraph *g = [[MPSGraph new] autorelease];
    static float a[COUNT], b[COUNT];
    double mean, variance;
    float lowest, highest;

    MPSGraphTensor *u = [g randomUniformTensorWithShape:S(@(COUNT)) seed:7 name:nil];
    CHECK(evaluate(g, u, S(@(COUNT)), a) && evaluate(g, u, S(@(COUNT)), b));
    CHECK(memcmp(a, b, sizeof(a)) == 0); // the same seed gives the same values
    moments(a, &mean, &variance, &lowest, &highest);
    CHECK(fabs(mean - 0.5) < 0.01 && fabs(variance - 1.0 / 12) < 0.005 && lowest >= 0 && highest < 1);
    CHECK(evaluate(g, [g randomUniformTensorWithShape:S(@(COUNT)) seed:8 name:nil], S(@(COUNT)), b));
    CHECK(memcmp(a, b, sizeof(a)) != 0);

    // a state continues its stream
    MPSGraphTensor *state = [g randomPhiloxStateTensorWithSeed:7 name:nil];
    NSArray<MPSGraphTensor *> *first = [g randomUniformTensorWithShape:S(@(COUNT)) stateTensor:state name:nil];
    NSArray<MPSGraphTensor *> *second = [g randomUniformTensorWithShape:S(@(COUNT)) stateTensor:first[1] name:nil];
    CHECK(evaluate(g, first[0], S(@(COUNT)), b) && memcmp(a, b, sizeof(a)) == 0);
    CHECK(evaluate(g, second[0], S(@(COUNT)), b) && memcmp(a, b, sizeof(a)) != 0);
    int32_t words[7];
    CHECK(evaluate(g, first[1], S(@7), words) && words[0] == COUNT / 4 && words[4] == 7);

    MPSGraphRandomNormalSamplingMethod methods[2] = { MPSGraphRandomNormalSamplingInvCDF,
                                                      MPSGraphRandomNormalSamplingBoxMuller };
    for (int m = 0; m < 2; m++) {
        MPSGraphRandomOpDescriptor *d = [MPSGraphRandomOpDescriptor
            descriptorWithDistribution:MPSGraphRandomDistributionNormal dataType:MPSDataTypeFloat32];
        d.mean = 2;
        d.standardDeviation = 3;
        d.samplingMethod = methods[m];
        CHECK(evaluate(g, [g randomTensorWithShape:S(@(COUNT)) descriptor:d seed:1 name:nil], S(@(COUNT)), a));
        moments(a, &mean, &variance, &lowest, &highest);
        CHECK(fabs(mean - 2) < 0.05 && fabs(variance - 9) < 0.2);
    }

    MPSGraphRandomOpDescriptor *t = [MPSGraphRandomOpDescriptor
        descriptorWithDistribution:MPSGraphRandomDistributionTruncatedNormal dataType:MPSDataTypeFloat32];
    CHECK(evaluate(g, [g randomTensorWithShape:S(@(COUNT)) descriptor:t seed:2 name:nil], S(@(COUNT)), a));
    moments(a, &mean, &variance, &lowest, &highest);
    // a standard normal truncated to [-2, 2] has variance 0.774
    CHECK(fabs(mean) < 0.02 && fabs(variance - 0.774) < 0.02 && lowest >= -2 && highest <= 2);

    MPSGraphRandomOpDescriptor *i = [MPSGraphRandomOpDescriptor
        descriptorWithDistribution:MPSGraphRandomDistributionUniform dataType:MPSDataTypeInt32];
    i.minInteger = -3;
    i.maxInteger = 3;
    static int32_t ints[COUNT];
    int histogram[7] = { 0 };
    CHECK(evaluate(g, [g randomTensorWithShape:S(@(COUNT)) descriptor:i seed:3 name:nil], S(@(COUNT)), ints));
    for (int k = 0; k < COUNT; k++) {
        CHECK(ints[k] >= -3 && ints[k] <= 3);
        if (ints[k] >= -3 && ints[k] <= 3)
            histogram[ints[k] + 3]++;
    }
    for (int k = 0; k < 7; k++)
        CHECK(abs(histogram[k] - COUNT / 7) < COUNT / 70);

    static float ones[COUNT];
    for (int k = 0; k < COUNT; k++)
        ones[k] = 1;
    CHECK(evaluate(g, [g dropoutTensor:constantF(g, ones, S(@(COUNT))) rate:0.25 name:nil], S(@(COUNT)), a));
    moments(a, &mean, &variance, &lowest, &highest);
    // three quarters kept, each scaled by 4: test_quirk_dropout_scales_by_inverse_rate
    CHECK(fabs(mean - 3) < 0.04 && lowest == 0 && highest == 4);
}

// QUIRK: as observed on macOS 27.3 arm64.
static void test_quirk_dropout_scales_by_inverse_rate(void)
{
    MPSGraph *g = [[MPSGraph new] autorelease];
    static float ones[COUNT], a[COUNT];
    for (int k = 0; k < COUNT; k++)
        ones[k] = 2;
    const float rates[3] = { 0.25f, 0.5f, 1.0f };
    for (int r = 0; r < 3; r++) {
        CHECK(evaluate(g, [g dropoutTensor:constantF(g, ones, S(@(COUNT))) rate:rates[r] name:nil], S(@(COUNT)), a));
        int kept = 0;
        for (int k = 0; k < COUNT; k++) {
            CHECK(a[k] == 0 || a[k] == 2 / rates[r]);
            kept += a[k] != 0;
        }
        CHECK(fabs((double)kept / COUNT - (1 - rates[r])) < 0.02);
    }
    // rate 0 keeps everything, scaled by infinity
    CHECK(evaluate(g, [g dropoutTensor:constantF(g, ones, S(@(COUNT))) rate:0 name:nil], S(@(COUNT)), a));
    CHECK(isinf(a[0]) && isinf(a[COUNT - 1]));
}

// QUIRK: macOS 27.3 arm64 makes states of seven words.
static void test_quirk_random_state_has_seven_words(void)
{
    MPSGraph *g = [[MPSGraph new] autorelease];
    MPSGraphTensor *state = [g randomPhiloxStateTensorWithSeed:7 name:nil];
    int32_t words[8];
    CHECK(state.shape.count == 1 && state.shape[0].intValue == 7);
    CHECK(evaluate(g, state, S(@7), words));
    NSArray<MPSGraphTensor *> *drawn = [g randomUniformTensorWithShape:S(@5) stateTensor:state name:nil];
    CHECK(drawn[1].shape.count == 1 && drawn[1].shape[0].intValue == 7);
    // a longer state is accepted and keeps its size
    const int32_t longer[8] = { 0, 0, 0, 0, 7, 0, 0, 11 };
    MPSGraphTensor *given = constantI(g, longer, S(@8));
    NSArray<MPSGraphTensor *> *next = [g randomUniformTensorWithShape:S(@5) stateTensor:given name:nil];
    CHECK(evaluate(g, next[1], S(@8), words) && words[0] == 2 && words[4] == 7 && words[7] == 11);
}

static void testFloat16Index(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    const _Float16 xv[6] = { 2.5f16, -1.0f16, 4.0f16, 0.5f16, 8.0f16, -3.0f16 };
    const int32_t at[2] = { 1, 0 };
    MPSGraphTensor *x = [graph constantWithData:[NSData dataWithBytes:xv length:sizeof(xv)] shape:@[ @2, @3 ]
                                       dataType:MPSDataTypeFloat16];
    MPSGraphTensor *picked = [graph gatherWithUpdatesTensor:x indicesTensor:constantI(graph, at, @[ @2 ]) axis:0
                                            batchDimensions:0 name:nil];
    MPSGraphTensor *sorted = [graph sortWithTensor:x axis:1 name:nil];
    NSArray<MPSGraphTensor *> *top = [graph topKWithSourceTensor:x k:2 name:nil];
    _Float16 p[6], s[6], t[4];
    CHECK(evaluate(graph, picked, @[ @2, @3 ], p));
    CHECK(evaluate(graph, sorted, @[ @2, @3 ], s));
    CHECK(evaluate(graph, top[0], @[ @2, @2 ], t));
    const _Float16 ep[6] = { 0.5f16, 8.0f16, -3.0f16, 2.5f16, -1.0f16, 4.0f16 };
    const _Float16 es[6] = { -1.0f16, 2.5f16, 4.0f16, -3.0f16, 0.5f16, 8.0f16 };
    const _Float16 et[4] = { 4.0f16, 2.5f16, 8.0f16, 0.5f16 };
    CHECK(memcmp(p, ep, sizeof(ep)) == 0);
    CHECK(memcmp(s, es, sizeof(es)) == 0);
    CHECK(memcmp(t, et, sizeof(et)) == 0);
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
        testGatherScatter();
        testSortAndTopK();
        testOtherOps();
        testQuantization();
        testRandom();
        test_quirk_dropout_scales_by_inverse_rate();
        test_quirk_random_state_has_seven_words();
        testFloat16Index();
        [(id)device release];
    }
    if (g_failures == 0)
        printf("PASS\n");
    return g_failures ? 1 : 0;
}
