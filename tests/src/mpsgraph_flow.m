// Copyright (C) 2026 Lubos Dolezel
//
// MPSGraph control flow, calls, Fourier transforms, RNN layers, sparse tensors and executable
// packages on a Metal device, compared with values computed here on the CPU (RNN gradients against
// central differences of the CPU forward pass). Exits 77 when there is no Metal device.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <MetalPerformanceShaders/MetalPerformanceShaders.h>
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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

static BOOL closeF(const float *got, const float *expected, size_t n, float tolerance)
{
    for (size_t i = 0; i < n; i++) {
        if (fabsf(got[i] - expected[i]) > tolerance * fmaxf(1.0f, fabsf(expected[i]))) {
            printf("  element %zu: got %g, expected %g\n", i, got[i], expected[i]);
            return NO;
        }
    }
    return YES;
}

static MPSGraphTensor *scalar(MPSGraph *graph, double value, MPSDataType type)
{
    return [graph constantWithScalar:value dataType:type];
}

// ---- control flow ----

static void testIf(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = [graph placeholderWithShape:@[ @3 ] dataType:MPSDataTypeFloat32 name:@"x"];
    MPSGraphTensor *p = [graph placeholderWithShape:@[ @1 ] dataType:MPSDataTypeBool name:@"p"];
    MPSGraphTensor *counter = [graph variableWithData:[NSMutableData dataWithLength:4] shape:@[ @1 ]
                                             dataType:MPSDataTypeFloat32 name:@"counter"];
    NSArray *out = [graph ifWithPredicateTensor:p
                                      thenBlock:^NSArray<MPSGraphTensor *> * {
        [graph assignVariable:counter
            withValueOfTensor:[graph additionWithPrimaryTensor:counter
                                               secondaryTensor:scalar(graph, 1, MPSDataTypeFloat32) name:nil]
                         name:nil];
        return @[ [graph multiplicationWithPrimaryTensor:x secondaryTensor:x name:nil] ];
    }
                                      elseBlock:^NSArray<MPSGraphTensor *> * {
        return @[ [graph negativeWithTensor:x name:nil] ];
    }
                                           name:nil];
    CHECK(out.count == 1);
    if (out.count != 1)
        return;
    float xv[3] = { 1, -2, 3 }, got[3], count;
    for (int taken = 1; taken >= 0; taken--) {
        uint8_t pv = (uint8_t)taken;
        NSDictionary *results = [graph runWithFeeds:@{ x: feed(xv, sizeof(xv), @[ @3 ], MPSDataTypeFloat32),
                                                       p: feed(&pv, 1, @[ @1 ], MPSDataTypeBool) }
                                      targetTensors:@[ out[0] ] targetOperations:nil];
        CHECK(results != nil);
        if (results == nil)
            return;
        readBack(results[out[0]], got);
        for (int i = 0; i < 3; i++)
            CHECK(got[i] == (taken ? xv[i] * xv[i] : -xv[i]));
    }
    // the assignment in the taken branch did not run: test_quirk_if_block_drops_assignments
    NSDictionary *results = [graph runWithFeeds:@{} targetTensors:@[ [graph readVariable:counter name:nil] ]
                               targetOperations:nil];
    readBack(results.allValues.firstObject, &count);
    CHECK(count == 0);
}

static void testLoops(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *start = [graph placeholderWithShape:@[ @2 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *limit = [graph placeholderWithShape:@[ @1 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *one = scalar(graph, 1, MPSDataTypeFloat32);
    // while x[0] < limit: x = 2x + 1
    NSArray *doubled = [graph whileWithInitialInputs:@[ start ]
                                              before:^MPSGraphTensor *(NSArray<MPSGraphTensor *> *args,
                                                                       NSMutableArray<MPSGraphTensor *> *results) {
        [results addObject:args[0]];
        MPSGraphTensor *first = [graph sliceTensor:args[0] dimension:0 start:0 length:1 name:nil];
        return [graph lessThanWithPrimaryTensor:first secondaryTensor:limit name:nil];
    }
                                               after:^NSArray<MPSGraphTensor *> *(NSArray<MPSGraphTensor *> *args) {
        MPSGraphTensor *twice = [graph additionWithPrimaryTensor:args[0] secondaryTensor:args[0] name:nil];
        return @[ [graph additionWithPrimaryTensor:twice secondaryTensor:one name:nil] ];
    }
                                                name:nil];
    // for i in [2, 11) step 3: acc += i * start
    NSArray *summed = [graph forLoopWithLowerBound:scalar(graph, 2, MPSDataTypeInt32)
                                        upperBound:scalar(graph, 11, MPSDataTypeInt32)
                                              step:scalar(graph, 3, MPSDataTypeInt32)
                              initialBodyArguments:@[ start ]
                                              body:^NSArray<MPSGraphTensor *> *(MPSGraphTensor *i,
                                                                                NSArray<MPSGraphTensor *> *args) {
        MPSGraphTensor *f = [graph castTensor:i toType:MPSDataTypeFloat32 name:nil];
        MPSGraphTensor *term = [graph multiplicationWithPrimaryTensor:f secondaryTensor:start name:nil];
        return @[ [graph additionWithPrimaryTensor:args[0] secondaryTensor:term name:nil] ];
    }
                                              name:nil];
    // nested: 3 times, if i == 1 add 10 else add 1
    NSArray *nested = [graph forLoopWithNumberOfIterations:scalar(graph, 3, MPSDataTypeInt32)
                                      initialBodyArguments:@[ start ]
                                                      body:^NSArray<MPSGraphTensor *> *(MPSGraphTensor *i,
                                                                                        NSArray<MPSGraphTensor *> *args) {
        MPSGraphTensor *isOne = [graph equalWithPrimaryTensor:i secondaryTensor:scalar(graph, 1, MPSDataTypeInt32)
                                                         name:nil];
        return [graph ifWithPredicateTensor:isOne
                                  thenBlock:^NSArray<MPSGraphTensor *> * {
            return @[ [graph additionWithPrimaryTensor:args[0] secondaryTensor:scalar(graph, 10, MPSDataTypeFloat32) name:nil] ];
        }
                                  elseBlock:^NSArray<MPSGraphTensor *> * {
            return @[ [graph additionWithPrimaryTensor:args[0] secondaryTensor:one name:nil] ];
        }
                                       name:nil];
    }
                                                      name:nil];

    float sv[2] = { 1, 5 }, lv = 20, got[2];
    NSDictionary *results = [graph runWithFeeds:@{ start: feed(sv, sizeof(sv), @[ @2 ], MPSDataTypeFloat32),
                                                   limit: feed(&lv, 4, @[ @1 ], MPSDataTypeFloat32) }
                                  targetTensors:@[ doubled[0], summed[0], nested[0] ] targetOperations:nil];
    CHECK(results != nil);
    if (results == nil)
        return;
    float e[2] = { sv[0], sv[1] };
    while (e[0] < lv) {
        e[0] = 2 * e[0] + 1;
        e[1] = 2 * e[1] + 1;
    }
    readBack(results[doubled[0]], got);
    CHECK(closeF(got, e, 2, 0));
    for (int j = 0; j < 2; j++) {
        e[j] = sv[j];
        for (int i = 2; i < 11; i += 3)
            e[j] += i * sv[j];
    }
    readBack(results[summed[0]], got);
    CHECK(closeF(got, e, 2, 0));
    e[0] = sv[0] + 12;
    e[1] = sv[1] + 12;
    readBack(results[nested[0]], got);
    CHECK(closeF(got, e, 2, 0));
}

static void testControlDependency(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *v = [graph variableWithData:[NSMutableData dataWithLength:4] shape:@[ @1 ]
                                       dataType:MPSDataTypeFloat32 name:@"v"];
    MPSGraphOperation *assign = [graph assignVariable:v withValueOfTensor:scalar(graph, 7, MPSDataTypeFloat32) name:nil];
    NSArray *read = [graph controlDependencyWithOperations:@[ assign ]
                                            dependentBlock:^NSArray<MPSGraphTensor *> * {
        return @[ [graph readVariable:v name:nil] ];
    }
                                                      name:nil];
    float got = 0;
    NSDictionary *results = [graph runWithFeeds:@{} targetTensors:read targetOperations:nil];
    CHECK(results != nil);
    if (results != nil) {
        readBack(results[read[0]], &got);
        CHECK(got == 7);
    }
}

// ---- calls and packages ----

static MPSGraphExecutable *compileSquarePlusOne(void)
{
    MPSGraph *callee = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = [callee placeholderWithShape:@[ @3 ] dataType:MPSDataTypeFloat32 name:@"x"];
    MPSGraphTensor *y = [callee additionWithPrimaryTensor:[callee squareWithTensor:x name:nil]
                                          secondaryTensor:scalar(callee, 1, MPSDataTypeFloat32) name:nil];
    MPSGraphShapedType *type = [[[MPSGraphShapedType alloc] initWithShape:@[ @3 ] dataType:MPSDataTypeFloat32] autorelease];
    return [callee compileWithDevice:g_device feeds:@{ x: type } targetTensors:@[ y ] targetOperations:nil
               compilationDescriptor:nil];
}

static void testCallAndPackage(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *a = [graph placeholderWithShape:@[ @3 ] dataType:MPSDataTypeFloat32 name:@"a"];
    MPSGraphShapedType *type = [[[MPSGraphShapedType alloc] initWithShape:@[ @3 ] dataType:MPSDataTypeFloat32] autorelease];
    NSArray *called = [graph callSymbolName:@"sq" inputTensors:@[ a ] outputTypes:@[ type ] name:nil];
    CHECK(called.count == 1);
    if (called.count != 1)
        return;
    MPSGraphCompilationDescriptor *compilation = [[[MPSGraphCompilationDescriptor alloc] init] autorelease];
    compilation.callables = @{ @"sq": compileSquarePlusOne() };
    MPSGraphExecutionDescriptor *execution = [[[MPSGraphExecutionDescriptor alloc] init] autorelease];
    execution.compilationDescriptor = compilation;
    execution.waitUntilCompleted = YES;
    float av[3] = { 1, 2, -3 }, got[3], e[3] = { 2, 5, 10 };
    NSDictionary *results = [graph runAsyncWithFeeds:@{ a: feed(av, sizeof(av), @[ @3 ], MPSDataTypeFloat32) }
                                       targetTensors:called targetOperations:nil executionDescriptor:execution];
    CHECK(results != nil);
    if (results != nil) {
        readBack(results[called[0]], got);
        CHECK(closeF(got, e, 3, 0));
    }

    // a loop and a call through a package
    NSArray *looped = [graph forLoopWithNumberOfIterations:scalar(graph, 2, MPSDataTypeInt32)
                                      initialBodyArguments:called
                                                      body:^NSArray<MPSGraphTensor *> *(MPSGraphTensor *i,
                                                                                        NSArray<MPSGraphTensor *> *args) {
        return @[ [graph additionWithPrimaryTensor:args[0] secondaryTensor:a name:nil] ];
    }
                                                      name:nil];
    MPSGraphExecutable *executable = [graph compileWithDevice:g_device feeds:@{ a: type } targetTensors:looped
                                             targetOperations:nil compilationDescriptor:compilation];
    NSURL *url = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
                                            [[NSUUID UUID] UUIDString]]];
    [executable serializeToMPSGraphPackageAtURL:url descriptor:nil];
    MPSGraphExecutable *loaded = [[[MPSGraphExecutable alloc] initWithMPSGraphPackageAtURL:url
                                                                     compilationDescriptor:compilation] autorelease];
    CHECK(loaded != nil);
    if (loaded != nil) {
        id<MTLCommandQueue> queue = [g_device.metalDevice newCommandQueue];
        NSArray *outputs = [loaded runWithMTLCommandQueue:queue
                                              inputsArray:@[ feed(av, sizeof(av), @[ @3 ], MPSDataTypeFloat32) ]
                                             resultsArray:nil executionDescriptor:nil];
        CHECK(outputs.count == 1);
        if (outputs.count == 1) {
            readBack(outputs[0], got);
            for (int i = 0; i < 3; i++)
                e[i] = av[i] * av[i] + 1 + 2 * av[i];
            CHECK(closeF(got, e, 3, 0));
        }
        [(id)queue release];
    }
    [[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
}

// QUIRK: macOS 27.3 arm64 reports no feed or target tensors for a loaded package, and runs it.
static void test_quirk_loaded_package_reports_no_tensors(void)
{
    MPSGraphExecutable *executable = compileSquarePlusOne();
    CHECK(executable.feedTensors.count == 1 && executable.targetTensors.count == 1);
    NSURL *url = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
                                            [[NSUUID UUID] UUIDString]]];
    [executable serializeToMPSGraphPackageAtURL:url descriptor:nil];
    MPSGraphExecutable *loaded = [[[MPSGraphExecutable alloc] initWithMPSGraphPackageAtURL:url
                                                                     compilationDescriptor:nil] autorelease];
    CHECK(loaded != nil && loaded.feedTensors == nil && loaded.targetTensors == nil);
    float av[3] = { 1, 2, -3 }, got[3], expected[3] = { 2, 5, 10 };
    id<MTLCommandQueue> queue = [g_device.metalDevice newCommandQueue];
    NSArray *outputs = [loaded runWithMTLCommandQueue:queue
                                          inputsArray:@[ feed(av, sizeof(av), @[ @3 ], MPSDataTypeFloat32) ]
                                         resultsArray:nil executionDescriptor:nil];
    CHECK(outputs.count == 1);
    if (outputs.count == 1) {
        readBack(outputs[0], got);
        CHECK(closeF(got, expected, 3, 0));
    }
    [(id)queue release];
    [[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
}

// ---- Fourier transforms ----

static void testFFT(void)
{
    enum { R = 2, C = 6 };
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = [graph placeholderWithShape:@[ @(R), @(C) ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphFFTDescriptor *forward = [MPSGraphFFTDescriptor descriptor];
    MPSGraphFFTDescriptor *backward = [MPSGraphFFTDescriptor descriptor];
    backward.inverse = YES;
    backward.scalingMode = MPSGraphFFTScalingModeSize;
    MPSGraphTensor *full = [graph fastFourierTransformWithTensor:x axes:@[ @0, @1 ] descriptor:forward name:nil];
    MPSGraphTensor *half = [graph realToHermiteanFFTWithTensor:x axes:@[ @0, @1 ] descriptor:forward name:nil];
    MPSGraphTensor *back = [graph HermiteanToRealFFTWithTensor:half axes:@[ @0, @1 ] descriptor:backward name:nil];
    float xv[R * C] = { 1, 2, -1, 0.5f, 3, -2, 0, 1, 1.5f, -3, 2, 0.25f };
    NSDictionary *results = [graph runWithFeeds:@{ x: feed(xv, sizeof(xv), @[ @(R), @(C) ], MPSDataTypeFloat32) }
                                  targetTensors:@[ full, half, back ] targetOperations:nil];
    CHECK(results != nil);
    if (results == nil)
        return;
    float gotFull[R * C * 2], gotHalf[R * (C / 2 + 1) * 2], gotBack[R * C];
    readBack(results[full], gotFull);
    readBack(results[half], gotHalf);
    readBack(results[back], gotBack);
    for (int u = 0; u < R; u++) {
        for (int v = 0; v < C; v++) {
            float re = 0, im = 0;
            for (int r = 0; r < R; r++) {
                for (int c = 0; c < C; c++) {
                    float angle = -2 * (float)M_PI * ((float)(u * r) / R + (float)(v * c) / C);
                    re += xv[r * C + c] * cosf(angle);
                    im += xv[r * C + c] * sinf(angle);
                }
            }
            float expected[2] = { re, im };
            CHECK(closeF(&gotFull[(u * C + v) * 2], expected, 2, 1e-4f));
            if (v <= C / 2)
                CHECK(closeF(&gotHalf[(u * (C / 2 + 1) + v) * 2], expected, 2, 1e-4f));
        }
    }
    CHECK(closeF(gotBack, xv, R * C, 1e-4f));
}

// ---- RNN ----

enum { T = 3, N = 2, H = 2, XW = 3 };
enum { kSimple, kLSTM, kGRU };

typedef struct RNNCase {
    int kind;
    BOOL resetAfter, flipZ;
    double R[4 * H * H], W[4 * H * XW], b[4 * H], p[4 * H], b2[H], h0[N * H], c0[N * H], x[T * N * XW];
} RNNCase;

static double sig(double v)
{
    return 1 / (1 + exp(-v));
}

// The CPU forward pass with default activations and orders (simple: tanh); h is [T][N][H].
static void rnnForward(const RNNCase *k, double *h)
{
    int gates = k->kind == kSimple ? 1 : k->kind == kLSTM ? 4 : 3;
    double hp[N * H], cp[N * H];
    memcpy(hp, k->h0, sizeof(hp));
    memcpy(cp, k->c0, sizeof(cp));
    for (int t = 0; t < T; t++) {
        for (int n = 0; n < N; n++) {
            double in[4][H], rec[4][H], next[H];
            for (int g = 0; g < gates; g++) {
                for (int u = 0; u < H; u++) {
                    int row = g * H + u;
                    in[g][u] = k->b[row];
                    for (int i = 0; i < XW; i++)
                        in[g][u] += k->W[row * XW + i] * k->x[(t * N + n) * XW + i];
                    rec[g][u] = 0;
                    for (int j = 0; j < H; j++)
                        rec[g][u] += k->R[row * H + j] * hp[n * H + j];
                }
            }
            for (int u = 0; u < H; u++) {
                if (k->kind == kSimple) {
                    next[u] = tanh(in[0][u] + rec[0][u]);
                } else if (k->kind == kLSTM) {
                    double a[4];
                    for (int g = 0; g < 4; g++)
                        a[g] = in[g][u] + rec[g][u] + k->p[g * H + u] * cp[n * H + u];
                    double c = sig(a[1]) * cp[n * H + u] + sig(a[0]) * tanh(a[2]);
                    // the output gate reads the new cell: test_quirk_lstm_peephole
                    a[3] = in[3][u] + rec[3][u] + k->p[3 * H + u] * c;
                    next[u] = sig(a[3]) * tanh(c);
                    cp[n * H + u] = c;
                } else {
                    double z = sig(in[0][u] + rec[0][u]);
                    double sum = 0;
                    for (int j = 0; j < H; j++) {
                        double reset = sig(in[1][j] + rec[1][j]);
                        sum += k->R[(2 * H + u) * H + j] * hp[n * H + j] * (k->resetAfter ? 1 : reset);
                    }
                    if (k->resetAfter)
                        sum = (sum + k->b2[u]) * sig(in[1][u] + rec[1][u]);
                    double o = tanh(in[2][u] + sum);
                    next[u] = k->flipZ ? (1 - z) * hp[n * H + u] + z * o : z * hp[n * H + u] + (1 - z) * o;
                }
            }
            for (int u = 0; u < H; u++) {
                h[(t * N + n) * H + u] = next[u];
                hp[n * H + u] = next[u];
            }
        }
    }
}

static double rnnLoss(const RNNCase *k, const double *weights)
{
    double h[T * N * H], loss = 0;
    rnnForward(k, h);
    for (int i = 0; i < T * N * H; i++)
        loss += h[i] * weights[i];
    return loss;
}

static MPSGraphTensorData *feedDoubles(const double *values, size_t n, MPSShape *shape)
{
    float f[64];
    for (size_t i = 0; i < n; i++)
        f[i] = (float)values[i];
    return feed(f, n * sizeof(float), shape, MPSDataTypeFloat32);
}

// Gradient of the loss with respect to n values of the case, by central differences.
static BOOL matchesNumeric(RNNCase *k, double *values, size_t n, const double *weights, MPSGraphTensorData *got)
{
    float analytic[64], numeric[64];
    readBack(got, analytic);
    for (size_t i = 0; i < n; i++) {
        double saved = values[i];
        values[i] = saved + 1e-5;
        double plus = rnnLoss(k, weights);
        values[i] = saved - 1e-5;
        double minus = rnnLoss(k, weights);
        values[i] = saved;
        numeric[i] = (float)((plus - minus) / 2e-5);
    }
    return closeF(analytic, numeric, n, 1e-3f);
}

static void testRNN(int kind, BOOL resetAfter, BOOL flipZ)
{
    static RNNCase k;
    memset(&k, 0, sizeof(k));
    k.kind = kind;
    k.resetAfter = resetAfter;
    k.flipZ = flipZ;
    int gates = kind == kSimple ? 1 : kind == kLSTM ? 4 : 3;
    double weights[T * N * H];
    srand48(7 + kind);
    double *all[] = { k.R, k.W, k.b, k.p, k.b2, k.h0, k.c0, k.x, weights };
    size_t counts[] = { gates * H * H, gates * H * XW, gates * H, 4 * H, H, N * H, N * H, T * N * XW, T * N * H };
    for (int a = 0; a < 9; a++)
        for (size_t i = 0; i < counts[a]; i++)
            all[a][i] = drand48() - 0.5;

    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSShape *rShape = @[ @(gates * H), @(H) ], *wShape = @[ @(gates * H), @(XW) ], *bShape = @[ @(gates * H) ];
    MPSShape *xShape = @[ @(T), @(N), @(XW) ], *stateShape = @[ @(N), @(H) ], *hShape = @[ @(T), @(N), @(H) ];
    MPSGraphTensor *(^placeholder)(MPSShape *) = ^(MPSShape *shape) {
        return [graph placeholderWithShape:shape dataType:MPSDataTypeFloat32 name:nil];
    };
    MPSGraphTensor *x = placeholder(xShape), *r = placeholder(rShape), *w = placeholder(wShape);
    MPSGraphTensor *b = placeholder(bShape), *h0 = placeholder(stateShape), *dh = placeholder(hShape);
    MPSGraphTensor *c0 = placeholder(stateShape), *p = placeholder(@[ @(4 * H) ]), *b2 = placeholder(@[ @(H) ]);
    NSArray *forward = nil, *gradients = nil;
    NSMutableDictionary *feeds = [NSMutableDictionary dictionary];
    feeds[x] = feedDoubles(k.x, T * N * XW, xShape);
    feeds[r] = feedDoubles(k.R, gates * H * H, rShape);
    feeds[w] = feedDoubles(k.W, gates * H * XW, wShape);
    feeds[b] = feedDoubles(k.b, gates * H, bShape);
    feeds[h0] = feedDoubles(k.h0, N * H, stateShape);
    feeds[dh] = feedDoubles(weights, T * N * H, hShape);
    if (kind == kSimple) {
        MPSGraphSingleGateRNNDescriptor *d = [MPSGraphSingleGateRNNDescriptor descriptor];
        d.activation = MPSGraphRNNActivationTanh;
        d.training = YES;
        forward = [graph singleGateRNNWithSourceTensor:x recurrentWeight:r inputWeight:w bias:b initState:h0
                                            descriptor:d name:nil];
        gradients = [graph singleGateRNNGradientsWithSourceTensor:x recurrentWeight:r sourceGradient:dh
                                                           zState:forward[1] inputWeight:w bias:b initState:h0
                                                       descriptor:d name:nil];
    } else if (kind == kLSTM) {
        MPSGraphLSTMDescriptor *d = [MPSGraphLSTMDescriptor descriptor];
        d.training = YES;
        feeds[c0] = feedDoubles(k.c0, N * H, stateShape);
        feeds[p] = feedDoubles(k.p, 4 * H, @[ @(4 * H) ]);
        forward = [graph LSTMWithSourceTensor:x recurrentWeight:r inputWeight:w bias:b initState:h0 initCell:c0
                                         mask:nil peephole:p descriptor:d name:nil];
        gradients = [graph LSTMGradientsWithSourceTensor:x recurrentWeight:r sourceGradient:dh zState:forward[2]
                                           cellOutputFwd:forward[1] stateGradient:nil cellGradient:nil
                                             inputWeight:w bias:b initState:h0 initCell:c0 mask:nil peephole:p
                                              descriptor:d name:nil];
    } else {
        MPSGraphGRUDescriptor *d = [MPSGraphGRUDescriptor descriptor];
        d.training = YES;
        d.resetAfter = resetAfter;
        d.flipZ = flipZ;
        feeds[b2] = feedDoubles(k.b2, H, @[ @(H) ]);
        forward = [graph GRUWithSourceTensor:x recurrentWeight:r inputWeight:w bias:b initState:h0 mask:nil
                               secondaryBias:b2 descriptor:d name:nil];
        gradients = [graph GRUGradientsWithSourceTensor:x recurrentWeight:r sourceGradient:dh zState:forward[1]
                                              outputFwd:forward[0] stateGradient:nil inputWeight:w bias:b initState:h0
                                                   mask:nil secondaryBias:b2 descriptor:d name:nil];
    }
    NSDictionary *results = [graph runWithFeeds:feeds
                                  targetTensors:[forward arrayByAddingObjectsFromArray:gradients]
                               targetOperations:nil];
    CHECK(results != nil);
    if (results == nil)
        return;
    double h[T * N * H];
    float e[T * N * H], got[T * N * H];
    rnnForward(&k, h);
    for (int i = 0; i < T * N * H; i++)
        e[i] = (float)h[i];
    readBack(results[forward[0]], got);
    CHECK(closeF(got, e, T * N * H, 1e-5f));

    // source, R, W, b, initial state, initial cell or secondary bias, then peephole (LSTM)
    CHECK(gradients.count == (kind == kSimple ? 5 : kind == kLSTM ? 7 : 6));
    CHECK(matchesNumeric(&k, k.x, T * N * XW, weights, results[gradients[0]]));
    CHECK(matchesNumeric(&k, k.R, gates * H * H, weights, results[gradients[1]]));
    CHECK(matchesNumeric(&k, k.W, gates * H * XW, weights, results[gradients[2]]));
    CHECK(matchesNumeric(&k, k.b, gates * H, weights, results[gradients[3]]));
    if (kind == kLSTM) {
        CHECK(matchesNumeric(&k, k.h0, N * H, weights, results[gradients[4]]));
        CHECK(matchesNumeric(&k, k.c0, N * H, weights, results[gradients[5]]));
        CHECK(matchesNumeric(&k, k.p, 4 * H, weights, results[gradients[6]]));
    } else {
        CHECK(matchesNumeric(&k, k.h0, N * H, weights, results[gradients[4]]));
        if (kind == kGRU && resetAfter)
            CHECK(matchesNumeric(&k, k.b2, H, weights, results[gradients[5]]));
    }
}

// Without input weights, bidirectional: each direction reads its own half of the source.
static void testBidirectionalRNN(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = [graph placeholderWithShape:@[ @3, @1, @2 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *r = [graph placeholderWithShape:@[ @2, @1, @1 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphSingleGateRNNDescriptor *d = [MPSGraphSingleGateRNNDescriptor descriptor];
    d.activation = MPSGraphRNNActivationNone;
    d.bidirectional = YES;
    NSArray *out = [graph singleGateRNNWithSourceTensor:x recurrentWeight:r initState:nil descriptor:d name:nil];
    float xv[6] = { 1, 10, 2, 20, 3, 30 }, rv[2] = { 0.5f, 2 }, got[6];
    NSDictionary *results = [graph runWithFeeds:@{ x: feed(xv, sizeof(xv), @[ @3, @1, @2 ], MPSDataTypeFloat32),
                                                   r: feed(rv, sizeof(rv), @[ @2, @1, @1 ], MPSDataTypeFloat32) }
                                  targetTensors:out targetOperations:nil];
    CHECK(results != nil);
    if (results == nil)
        return;
    readBack(results[out[0]], got);
    // forward: 1, 2 + 0.5, 3 + 1.25; backward: 30, 20 + 60, 10 + 160
    float e[6] = { 1, 170, 2.5f, 80, 4.25f, 30 };
    CHECK(closeF(got, e, 6, 1e-6f));
}

// ---- sparse ----

static void testSparse(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    // [[0, 1, 0], [2, 0, 3]] in all three storage types
    float values[3] = { 1, 2, 3 }, cscValues[3] = { 2, 1, 3 };
    int32_t cooRows[3] = { 0, 1, 1 }, cooColumns[3] = { 1, 0, 2 };
    int32_t csrColumns[3] = { 1, 0, 2 }, csrStarts[3] = { 0, 1, 3 };
    int32_t cscRows[3] = { 1, 0, 1 }, cscStarts[4] = { 0, 1, 2, 3 };
    MPSGraphTensor *(^ints)(const int32_t *, NSUInteger) = ^(const int32_t *v, NSUInteger n) {
        return [graph constantWithData:[NSData dataWithBytes:v length:n * 4] shape:@[ @(n) ] dataType:MPSDataTypeInt32];
    };
    MPSGraphTensor *(^floats)(const float *) = ^(const float *v) {
        return [graph constantWithData:[NSData dataWithBytes:v length:12] shape:@[ @3 ] dataType:MPSDataTypeFloat32];
    };
    NSArray *tensors = @[
        [graph sparseTensorWithType:MPSGraphSparseStorageCOO tensors:@[ floats(values), ints(cooRows, 3), ints(cooColumns, 3) ]
                              shape:@[ @2, @3 ] dataType:MPSDataTypeFloat32 name:nil],
        [graph sparseTensorWithType:MPSGraphSparseStorageCSR tensors:@[ floats(values), ints(csrColumns, 3), ints(csrStarts, 3) ]
                              shape:@[ @2, @3 ] dataType:MPSDataTypeFloat32 name:nil],
        [graph sparseTensorWithDescriptor:[MPSGraphCreateSparseOpDescriptor descriptorWithStorageType:MPSGraphSparseStorageCSC
                                                                                             dataType:MPSDataTypeFloat32]
                                  tensors:@[ floats(cscValues), ints(cscRows, 3), ints(cscStarts, 4) ]
                                    shape:@[ @2, @3 ] name:nil],
    ];
    NSDictionary *results = [graph runWithFeeds:@{} targetTensors:tensors targetOperations:nil];
    CHECK(results != nil);
    if (results == nil)
        return;
    float e[6] = { 0, 1, 0, 2, 0, 3 }, got[6];
    readBack(results[tensors[0]], got);
    CHECK(closeF(got, e, 6, 0));
}

// QUIRK: macOS 27.3 arm64 gives zeros for CSR and CSC.
static void test_quirk_sparse_csr_csc_are_zero(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    float values[3] = { 1, 2, 3 };
    int32_t csrColumns[3] = { 1, 0, 2 }, csrStarts[3] = { 0, 1, 3 };
    int32_t cscRows[3] = { 1, 0, 1 }, cscStarts[4] = { 0, 1, 2, 3 };
    MPSGraphTensor *(^ints)(const int32_t *, NSUInteger) = ^(const int32_t *v, NSUInteger n) {
        return [graph constantWithData:[NSData dataWithBytes:v length:n * 4] shape:@[ @(n) ] dataType:MPSDataTypeInt32];
    };
    MPSGraphTensor *v = [graph constantWithData:[NSData dataWithBytes:values length:12] shape:@[ @3 ]
                                       dataType:MPSDataTypeFloat32];
    MPSGraphTensor *csr = [graph sparseTensorWithType:MPSGraphSparseStorageCSR
                                              tensors:@[ v, ints(csrColumns, 3), ints(csrStarts, 3) ]
                                                shape:@[ @2, @3 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *csc = [graph sparseTensorWithType:MPSGraphSparseStorageCSC
                                              tensors:@[ v, ints(cscRows, 3), ints(cscStarts, 4) ]
                                                shape:@[ @2, @3 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *sum = [graph additionWithPrimaryTensor:csr secondaryTensor:scalar(graph, 10, MPSDataTypeFloat32)
                                                      name:nil];
    NSDictionary *results = [graph runWithFeeds:@{} targetTensors:@[ csr, csc, sum ] targetOperations:nil];
    CHECK(results != nil);
    if (results == nil)
        return;
    float zeros[6] = { 0 }, tens[6] = { 10, 10, 10, 10, 10, 10 }, got[6];
    readBack(results[csr], got);
    CHECK(closeF(got, zeros, 6, 0));
    readBack(results[csc], got);
    CHECK(closeF(got, zeros, 6, 0));
    readBack(results[sum], got);
    CHECK(closeF(got, tens, 6, 0));
}

// QUIRK: one step of a one-unit LSTM with a large output peephole, as macOS 27.3 arm64 computes it,
// and the order in which it returns the gradients.
static void test_quirk_lstm_peephole(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    float xv = 1, rv[4] = { 0 }, wv[4] = { 0.5f, -0.25f, 1.0f, 0.25f }, bv[4] = { 0 };
    float h0v = 0, c0v = 0.5f, pv[4] = { 0, 0, 0, 3 }, dhv = 1;
    MPSGraphTensor *(^placeholder)(MPSShape *) = ^(MPSShape *shape) {
        return [graph placeholderWithShape:shape dataType:MPSDataTypeFloat32 name:nil];
    };
    MPSGraphTensor *x = placeholder(@[ @1, @1, @1 ]), *r = placeholder(@[ @4, @1 ]), *w = placeholder(@[ @4, @1 ]);
    MPSGraphTensor *b = placeholder(@[ @4 ]), *h0 = placeholder(@[ @1, @1 ]), *c0 = placeholder(@[ @1, @1 ]);
    MPSGraphTensor *p = placeholder(@[ @4 ]), *dh = placeholder(@[ @1, @1, @1 ]);
    MPSGraphLSTMDescriptor *d = [MPSGraphLSTMDescriptor descriptor];
    d.training = YES;
    NSArray *forward = [graph LSTMWithSourceTensor:x recurrentWeight:r inputWeight:w bias:b initState:h0 initCell:c0
                                              mask:nil peephole:p descriptor:d name:nil];
    NSArray *gradients = [graph LSTMGradientsWithSourceTensor:x recurrentWeight:r sourceGradient:dh zState:forward[2]
                                                cellOutputFwd:forward[1] stateGradient:nil cellGradient:nil
                                                  inputWeight:w bias:b initState:h0 initCell:c0 mask:nil peephole:p
                                                   descriptor:d name:nil];
    NSDictionary *results = [graph runWithFeeds:@{ x: feed(&xv, 4, @[ @1, @1, @1 ], MPSDataTypeFloat32),
                                                   r: feed(rv, 16, @[ @4, @1 ], MPSDataTypeFloat32),
                                                   w: feed(wv, 16, @[ @4, @1 ], MPSDataTypeFloat32),
                                                   b: feed(bv, 16, @[ @4 ], MPSDataTypeFloat32),
                                                   h0: feed(&h0v, 4, @[ @1, @1 ], MPSDataTypeFloat32),
                                                   c0: feed(&c0v, 4, @[ @1, @1 ], MPSDataTypeFloat32),
                                                   p: feed(pv, 16, @[ @4 ], MPSDataTypeFloat32),
                                                   dh: feed(&dhv, 4, @[ @1, @1, @1 ], MPSDataTypeFloat32) }
                                  targetTensors:[forward arrayByAddingObjectsFromArray:gradients]
                               targetOperations:nil];
    CHECK(results != nil);
    if (results == nil)
        return;
    double cell = sig(wv[1]) * c0v + sig(wv[0]) * tanh(wv[2]);
    float got[4], expected = (float)(sig(wv[3] + pv[3] * cell) * tanh(cell));
    readBack(results[forward[0]], got);
    CHECK(closeF(got, &expected, 1, 1e-5f));
    CHECK(gradients.count == 7);
    if (gradients.count != 7)
        return;
    // the initial cell's gradient is sixth, the peephole's seventh; only the output peephole sees
    // the new cell
    CHECK(((MPSGraphTensorData *)results[gradients[5]]).shape.count == 2);
    readBack(results[gradients[6]], got);
    double o = sig(wv[3] + pv[3] * cell);
    float outputPeephole = (float)(tanh(cell) * o * (1 - o) * cell);
    CHECK(closeF(got + 3, &outputPeephole, 1, 1e-5f));
}

// QUIRK: as observed on macOS 27.3 arm64.
static void test_quirk_if_block_drops_assignments(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = [graph placeholderWithShape:@[ @1 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *p = [graph placeholderWithShape:@[ @1 ] dataType:MPSDataTypeBool name:nil];
    MPSGraphTensor *ignored = [graph variableWithData:[NSMutableData dataWithLength:4] shape:@[ @1 ]
                                             dataType:MPSDataTypeFloat32 name:@"ignored"];
    MPSGraphTensor *used = [graph variableWithData:[NSMutableData dataWithLength:4] shape:@[ @1 ]
                                          dataType:MPSDataTypeFloat32 name:@"used"];
    MPSGraphOperation *(^increment)(MPSGraphTensor *) = ^(MPSGraphTensor *variable) {
        return [graph assignVariable:variable
                   withValueOfTensor:[graph additionWithPrimaryTensor:variable
                                                      secondaryTensor:scalar(graph, 1, MPSDataTypeFloat32) name:nil]
                                name:nil];
    };
    NSArray *out = [graph ifWithPredicateTensor:p
                                      thenBlock:^NSArray<MPSGraphTensor *> * {
        increment(ignored);
        return [graph controlDependencyWithOperations:@[ increment(used) ]
                                       dependentBlock:^NSArray<MPSGraphTensor *> * {
            return @[ [graph multiplicationWithPrimaryTensor:x secondaryTensor:x name:nil] ];
        }
                                                 name:nil];
    }
                                      elseBlock:^NSArray<MPSGraphTensor *> * {
        return @[ x ];
    }
                                           name:nil];
    float xv = 3, got;
    uint8_t pv = 1;
    NSDictionary *results = [graph runWithFeeds:@{ x: feed(&xv, 4, @[ @1 ], MPSDataTypeFloat32),
                                                   p: feed(&pv, 1, @[ @1 ], MPSDataTypeBool) }
                                  targetTensors:@[ out[0] ] targetOperations:nil];
    CHECK(results != nil);
    if (results == nil)
        return;
    readBack(results[out[0]], &got);
    CHECK(got == 9);
    MPSGraphTensor *readIgnored = [graph readVariable:ignored name:nil];
    MPSGraphTensor *readUsed = [graph readVariable:used name:nil];
    results = [graph runWithFeeds:@{} targetTensors:@[ readIgnored, readUsed ] targetOperations:nil];
    readBack(results[readIgnored], &got);
    CHECK(got == 0);
    readBack(results[readUsed], &got);
    CHECK(got == 1);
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
        testIf();
        testLoops();
        testControlDependency();
        testCallAndPackage();
        test_quirk_loaded_package_reports_no_tensors();
        testFFT();
        testRNN(kSimple, NO, NO);
        testRNN(kLSTM, NO, NO);
        testRNN(kGRU, NO, NO);
        testRNN(kGRU, YES, YES);
        testBidirectionalRNN();
        testSparse();
        test_quirk_sparse_csr_csc_are_zero();
        test_quirk_lstm_peephole();
        test_quirk_if_block_drops_assignments();
        [(id)device release];
    }
    if (g_failures == 0)
        printf("PASS\n");
    return g_failures ? 1 : 0;
}
