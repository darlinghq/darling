// Copyright (C) 2026 Lubos Dolezel
//
// MPSGraph activations, losses, optimizers and gradientForPrimaryTensor:, compared with values
// computed here on the CPU. The gradients of a two-layer network are compared with central finite
// differences of a double precision implementation of the same network. Exits 77 when there is no
// Metal device.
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

static MPSGraphTensorData *feed(const float *values, MPSShape *shape)
{
    size_t count = 1;
    for (NSNumber *dim in shape)
        count *= dim.unsignedIntegerValue;
    return [[[MPSGraphTensorData alloc] initWithDevice:g_device
                                                  data:[NSData dataWithBytes:values length:count * sizeof(float)]
                                                 shape:shape
                                              dataType:MPSDataTypeFloat32] autorelease];
}

static MPSGraphTensor *placeholder(MPSGraph *graph, MPSShape *shape)
{
    return [graph placeholderWithShape:shape dataType:MPSDataTypeFloat32 name:nil];
}

// The result has count elements within tolerance of the expected ones.
static void expect(int line, NSDictionary *results, MPSGraphTensor *tensor, const double *expected, size_t count,
                   double tolerance)
{
    float got[64];
    MPSGraphTensorData *data = results[tensor];
    size_t elements = 1;
    for (NSNumber *dim in data.shape)
        elements *= dim.unsignedIntegerValue;
    if (data == nil || elements != count || count > 64) {
        printf("FAIL %d: no result of %zu elements\n", line, count);
        g_failures++;
        return;
    }
    [[data mpsndarray] readBytes:got strideBytes:NULL];
    for (size_t i = 0; i < count; i++) {
        if (!(fabs(got[i] - expected[i]) <= tolerance * fmax(1.0, fabs(expected[i])))) {
            printf("FAIL %d: element %zu is %g, expected %g\n", line, i, got[i], expected[i]);
            g_failures++;
            return;
        }
    }
}
#define EXPECT(results, tensor, expected, count) expect(__LINE__, results, tensor, expected, count, 2e-5)

static NSDictionary *run(MPSGraph *graph, NSDictionary *feeds, NSArray *targets)
{
    NSDictionary *results = [graph runWithFeeds:feeds targetTensors:targets targetOperations:nil];
    CHECK(results != nil);
    return results;
}

static double sigmoid(double x) { return 1.0 / (1.0 + exp(-x)); }

static void testActivations(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = placeholder(graph, @[ @2, @3 ]);
    MPSGraphTensor *d = placeholder(graph, @[ @2, @3 ]);
    float xv[6] = { -2.0f, -0.5f, 0.25f, 3.0f, 1.0f, -1.0f };
    float dv[6] = { 1.0f, 2.0f, -1.0f, 0.5f, -2.0f, 3.0f };

    MPSGraphTensor *relu = [graph reLUWithTensor:x name:nil];
    MPSGraphTensor *leaky = [graph leakyReLUWithTensor:x alpha:0.2 name:nil];
    MPSGraphTensor *sig = [graph sigmoidWithTensor:x name:nil];
    MPSGraphTensor *soft = [graph softMaxWithTensor:x axis:1 name:nil];
    MPSGraphTensor *reluG = [graph reLUGradientWithIncomingGradient:d sourceTensor:x name:nil];
    MPSGraphTensor *leakyG = [graph leakyReLUGradientWithIncomingGradient:d sourceTensor:x
                                                              alphaTensor:[graph constantWithScalar:0.2 dataType:MPSDataTypeFloat32]
                                                                     name:nil];
    MPSGraphTensor *sigG = [graph sigmoidGradientWithIncomingGradient:d sourceTensor:x name:nil];
    MPSGraphTensor *softG = [graph softMaxGradientWithIncomingGradient:d sourceTensor:x axis:-1 name:nil];

    NSDictionary *r = run(graph, @{ x: feed(xv, @[ @2, @3 ]), d: feed(dv, @[ @2, @3 ]) },
                          @[ relu, leaky, sig, soft, reluG, leakyG, sigG, softG ]);
    if (r == nil)
        return;
    double e[6], p[6], g[6];
    for (int i = 0; i < 6; i++)
        e[i] = fmax(xv[i], 0);
    EXPECT(r, relu, e, 6);
    for (int i = 0; i < 6; i++)
        e[i] = xv[i] > 0 ? xv[i] : 0.2 * xv[i];
    EXPECT(r, leaky, e, 6);
    for (int i = 0; i < 6; i++)
        e[i] = sigmoid(xv[i]);
    EXPECT(r, sig, e, 6);
    for (int row = 0; row < 2; row++) {
        double sum = 0;
        for (int i = 3 * row; i < 3 * row + 3; i++)
            sum += exp(xv[i]);
        for (int i = 3 * row; i < 3 * row + 3; i++) {
            p[i] = exp(xv[i]) / sum;
        }
        for (int i = 3 * row; i < 3 * row + 3; i++)
            g[i] = dv[i] * p[i] * (1 - p[i]); // see test_quirk_softmax_gradient_is_diagonal
    }
    EXPECT(r, soft, p, 6);
    EXPECT(r, softG, g, 6);
    for (int i = 0; i < 6; i++)
        e[i] = xv[i] > 0 ? dv[i] : 0;
    EXPECT(r, reluG, e, 6);
    for (int i = 0; i < 6; i++)
        e[i] = xv[i] > 0 ? dv[i] : 0.2 * dv[i];
    EXPECT(r, leakyG, e, 6);
    for (int i = 0; i < 6; i++)
        e[i] = dv[i] * sigmoid(xv[i]) * (1 - sigmoid(xv[i]));
    EXPECT(r, sigG, e, 6);
}

static void testLossAndOptimizers(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = placeholder(graph, @[ @2, @3 ]);
    MPSGraphTensor *labels = placeholder(graph, @[ @2, @3 ]);
    float xv[6] = { 1.0f, 2.0f, 0.5f, -1.0f, 0.0f, 3.0f };
    float lv[6] = { 0, 1, 0, 0.25f, 0.25f, 0.5f };
    MPSGraphLossReductionType types[3] = { MPSGraphLossReductionTypeAxis, MPSGraphLossReductionTypeSum,
                                           MPSGraphLossReductionTypeMean };
    MPSGraphTensor *loss[3];
    for (int i = 0; i < 3; i++)
        loss[i] = [graph softMaxCrossEntropyWithSourceTensor:x labelsTensor:labels axis:1 reductionType:types[i] name:nil];
    MPSGraphTensor *meanG = [graph softMaxCrossEntropyGradientWithIncomingGradientTensor:
                                       [graph constantWithScalar:1 dataType:MPSDataTypeFloat32]
                                                                            sourceTensor:x
                                                                            labelsTensor:labels
                                                                                    axis:1
                                                                           reductionType:MPSGraphLossReductionTypeMean
                                                                                    name:nil];
    MPSGraphTensor *rate = [graph constantWithScalar:0.1 dataType:MPSDataTypeFloat32];
    MPSGraphTensor *sgd = [graph stochasticGradientDescentWithLearningRateTensor:rate valuesTensor:x
                                                                  gradientTensor:labels name:nil];
    MPSGraphTensor *zero = [graph constantWithScalar:0 shape:@[ @2, @3 ] dataType:MPSDataTypeFloat32];
    NSArray *adam = [graph adamWithLearningRateTensor:rate
                                          beta1Tensor:[graph constantWithScalar:0.9 dataType:MPSDataTypeFloat32]
                                          beta2Tensor:[graph constantWithScalar:0.99 dataType:MPSDataTypeFloat32]
                                        epsilonTensor:[graph constantWithScalar:1e-3 dataType:MPSDataTypeFloat32]
                                     beta1PowerTensor:[graph constantWithScalar:0.9 dataType:MPSDataTypeFloat32]
                                     beta2PowerTensor:[graph constantWithScalar:0.99 dataType:MPSDataTypeFloat32]
                                         valuesTensor:x
                                       momentumTensor:zero
                                       velocityTensor:zero
                                maximumVelocityTensor:zero
                                       gradientTensor:x
                                                 name:nil];
    CHECK(adam.count == 4);

    NSDictionary *r = run(graph, @{ x: feed(xv, @[ @2, @3 ]), labels: feed(lv, @[ @2, @3 ]) },
                          @[ loss[0], loss[1], loss[2], meanG, sgd, adam[0], adam[1], adam[2], adam[3] ]);
    if (r == nil)
        return;
    double perRow[2], g[6];
    for (int row = 0; row < 2; row++) {
        double sum = 0, weights = 0;
        for (int i = 3 * row; i < 3 * row + 3; i++) {
            sum += exp(xv[i]);
            weights += lv[i];
        }
        perRow[row] = 0;
        for (int i = 3 * row; i < 3 * row + 3; i++) {
            perRow[row] -= lv[i] * log(exp(xv[i]) / sum);
            // not divided by the two rows: test_quirk_cross_entropy_gradient_mean_is_not_divided
            g[i] = weights * exp(xv[i]) / sum - lv[i];
        }
    }
    double total = perRow[0] + perRow[1], mean = total / 2;
    EXPECT(r, loss[0], perRow, 2);
    EXPECT(r, loss[1], &total, 1);
    EXPECT(r, loss[2], &mean, 1);
    EXPECT(r, meanG, g, 6);

    double values[6], momentum[6], velocity[6], updated[6];
    for (int i = 0; i < 6; i++)
        values[i] = xv[i] - 0.1 * lv[i];
    EXPECT(r, sgd, values, 6);
    double current = 0.1 * sqrt(1 - 0.99) / (1 - 0.9);
    for (int i = 0; i < 6; i++) {
        momentum[i] = 0.1 * xv[i];
        velocity[i] = 0.01 * xv[i] * xv[i];
        updated[i] = xv[i] - current * momentum[i] / (sqrt(velocity[i]) + 1e-3);
    }
    expect(__LINE__, r, adam[0], updated, 6, 1e-4);
    expect(__LINE__, r, adam[1], momentum, 6, 1e-4);
    expect(__LINE__, r, adam[2], velocity, 6, 1e-4);
    expect(__LINE__, r, adam[3], velocity, 6, 1e-4);

    // applying the descent to a variable changes it for the next run
    float initial[2] = { 1.0f, -1.0f }, step[2] = { 2.0f, 4.0f };
    MPSGraphTensor *variable = [graph variableWithData:[NSData dataWithBytes:initial length:sizeof(initial)]
                                                 shape:@[ @2 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *gradient = placeholder(graph, @[ @2 ]);
    MPSGraphOperation *apply = [graph applyStochasticGradientDescentWithLearningRateTensor:rate
                                                                                  variable:(MPSGraphVariableOp *)variable.operation
                                                                            gradientTensor:gradient
                                                                                      name:nil];
    [graph runWithFeeds:@{ gradient: feed(step, @[ @2 ]) } targetTensors:@[] targetOperations:@[ apply ]];
    MPSGraphTensor *read = [graph readVariable:variable name:nil];
    double after[2] = { 0.8, -1.4 };
    EXPECT(run(graph, @{}, @[ read ]), read, after, 2);
}

// ---- a two-layer network: x [4,3], W1 [3,5], b1 [5], sigmoid, W2 [5,3], b2 [3] ----

enum { N = 4, IN = 3, H = 5, OUT = 3, PARAMS = IN * H + H + H * OUT + OUT };

static const double inputs[N][IN] = { { 0.5, -1.0, 2.0 }, { 1.5, 0.25, -0.5 }, { -2.0, 1.0, 0.0 }, { 0.75, 0.75, -1.25 } };
static const int classes[N] = { 0, 2, 1, 2 };

static double networkLoss(const double *p)
{
    const double *w1 = p, *b1 = w1 + IN * H, *w2 = b1 + H, *b2 = w2 + H * OUT;
    double total = 0;
    for (int n = 0; n < N; n++) {
        double hidden[H], out[OUT], sum = 0;
        for (int h = 0; h < H; h++) {
            double v = b1[h];
            for (int i = 0; i < IN; i++)
                v += inputs[n][i] * w1[i * H + h];
            hidden[h] = sigmoid(v);
        }
        for (int o = 0; o < OUT; o++) {
            out[o] = b2[o];
            for (int h = 0; h < H; h++)
                out[o] += hidden[h] * w2[h * OUT + o];
            sum += exp(out[o]);
        }
        total -= log(exp(out[classes[n]]) / sum);
    }
    return total / N;
}

static void testNetworkGradients(void)
{
    double p[PARAMS], numeric[PARAMS];
    float pf[PARAMS], xv[N * IN], lv[N * OUT];
    for (int i = 0; i < PARAMS; i++) {
        pf[i] = (float)(sin(1.7 * i + 0.3) * 0.8);
        p[i] = pf[i];
    }
    for (int n = 0; n < N; n++) {
        for (int i = 0; i < IN; i++)
            xv[n * IN + i] = (float)inputs[n][i];
        for (int o = 0; o < OUT; o++)
            lv[n * OUT + o] = o == classes[n];
    }
    for (int i = 0; i < PARAMS; i++) {
        double saved = p[i];
        p[i] = saved + 1e-5;
        double plus = networkLoss(p);
        p[i] = saved - 1e-5;
        double minus = networkLoss(p);
        p[i] = saved;
        numeric[i] = (plus - minus) / 2e-5;
    }

    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = placeholder(graph, @[ @(N), @(IN) ]);
    MPSGraphTensor *labels = placeholder(graph, @[ @(N), @(OUT) ]);
    MPSShape *shapes[4] = { @[ @(IN), @(H) ], @[ @(H) ], @[ @(H), @(OUT) ], @[ @(OUT) ] };
    int offsets[4] = { 0, IN * H, IN * H + H, IN * H + H + H * OUT };
    int sizes[4] = { IN * H, H, H * OUT, OUT };
    MPSGraphTensor *w[4];
    for (int k = 0; k < 4; k++)
        w[k] = [graph variableWithData:[NSData dataWithBytes:pf + offsets[k] length:sizes[k] * sizeof(float)]
                                 shape:shapes[k] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *hidden = [graph matrixMultiplicationWithPrimaryTensor:x secondaryTensor:w[0] name:nil];
    hidden = [graph sigmoidWithTensor:[graph additionWithPrimaryTensor:hidden secondaryTensor:w[1] name:nil] name:nil];
    MPSGraphTensor *out = [graph matrixMultiplicationWithPrimaryTensor:hidden secondaryTensor:w[2] name:nil];
    out = [graph additionWithPrimaryTensor:out secondaryTensor:w[3] name:nil];
    MPSGraphTensor *loss = [graph softMaxCrossEntropyWithSourceTensor:out labelsTensor:labels axis:-1
                                                        reductionType:MPSGraphLossReductionTypeMean name:nil];
    NSDictionary *gradients = [graph gradientForPrimaryTensor:loss withTensors:@[ w[0], w[1], w[2], w[3] ] name:nil];
    CHECK(gradients.count == 4);
    if (gradients.count != 4)
        return;

    NSDictionary *r = run(graph, @{ x: feed(xv, @[ @(N), @(IN) ]), labels: feed(lv, @[ @(N), @(OUT) ]) },
                          @[ loss, gradients[w[0]], gradients[w[1]], gradients[w[2]], gradients[w[3]] ]);
    if (r == nil)
        return;
    double value = networkLoss(p);
    expect(__LINE__, r, loss, &value, 1, 1e-4);
    for (int k = 0; k < 4; k++)
        expect(__LINE__, r, gradients[w[k]], numeric + offsets[k], sizes[k], 1e-4);
}

// Gradients of shape operations and reductions, with known closed forms.
static void testOtherGradients(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = placeholder(graph, @[ @2, @3 ]);
    MPSGraphTensor *v = placeholder(graph, @[ @3 ]);
    MPSGraphTensor *unused = placeholder(graph, @[ @2 ]);
    float xv[6] = { 1, 5, 2, 0, 3, 4 };
    float vv[3] = { 2, -1, 0.5f };
    float uv[2] = { 1, 1 };

    // sum(transpose(x)[1:3, :]^2) keeps columns 1 and 2
    MPSGraphTensor *part = [graph sliceTensor:[graph transposeTensor:x dimension:0 withDimension:1 name:nil]
                                    dimension:0 start:1 length:2 name:nil];
    MPSGraphTensor *sliced = [graph reductionSumWithTensor:[graph squareWithTensor:part name:nil] axes:nil name:nil];
    // sum(concat(x, x^2)) has gradient 1 + 2x
    MPSGraphTensor *joined = [graph concatTensor:x withTensor:[graph squareWithTensor:x name:nil] dimension:1 name:nil];
    // the largest element of each row
    MPSGraphTensor *largest = [graph reductionMaximumWithTensor:x axis:1 name:nil];
    // the product of all elements, one of which is zero
    MPSGraphTensor *product = [graph reductionProductWithTensor:x axes:nil name:nil];
    // x . v, a matrix times a vector
    MPSGraphTensor *times = [graph matrixMultiplicationWithPrimaryTensor:x secondaryTensor:v name:nil];

    MPSGraphTensor *a = [graph gradientForPrimaryTensor:sliced withTensors:@[ x ] name:nil][x];
    MPSGraphTensor *b = [graph gradientForPrimaryTensor:joined withTensors:@[ x ] name:nil][x];
    MPSGraphTensor *c = [graph gradientForPrimaryTensor:largest withTensors:@[ x ] name:nil][x];
    MPSGraphTensor *d = [graph gradientForPrimaryTensor:product withTensors:@[ x ] name:nil][x];
    NSDictionary *both = [graph gradientForPrimaryTensor:times withTensors:@[ v, unused ] name:nil];

    NSDictionary *r = run(graph, @{ x: feed(xv, @[ @2, @3 ]), v: feed(vv, @[ @3 ]), unused: feed(uv, @[ @2 ]) },
                          @[ a, b, c, d, both[v], both[unused] ]);
    if (r == nil)
        return;
    double ea[6] = { 0, 10, 4, 0, 6, 8 };
    double eb[6] = { 3, 11, 5, 1, 7, 9 };
    double ec[6] = { 0, 1, 0, 0, 0, 1 };
    double ed[6] = { 0, 0, 0, 1 * 5 * 2 * 3 * 4, 0, 0 };
    double ev[3] = { 1, 8, 6 };
    double none[2] = { 0, 0 };
    EXPECT(r, a, ea, 6);
    EXPECT(r, b, eb, 6);
    EXPECT(r, c, ec, 6);
    EXPECT(r, d, ed, 6);
    EXPECT(r, both[v], ev, 3);
    EXPECT(r, both[unused], none, 2);
}

// QUIRK: the values below are those of macOS 27.3 arm64 for these inputs.
static void test_quirk_softmax_gradient_is_diagonal(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = placeholder(graph, @[ @2, @3 ]);
    MPSGraphTensor *d = placeholder(graph, @[ @2, @3 ]);
    float xv[6] = { 0.1f, 1.2f, -0.5f, 2.0f, 0.3f, 0.7f };
    float dv[6] = { 1.0f, 2.0f, 3.0f, -1.0f, 0.5f, 4.0f };
    MPSGraphTensor *gradient = [graph softMaxGradientWithIncomingGradient:d sourceTensor:x axis:0 name:nil];
    // gradientForPrimaryTensor: keeps the full product
    MPSGraphTensor *weighted = [graph multiplicationWithPrimaryTensor:[graph softMaxWithTensor:x axis:0 name:nil]
                                                      secondaryTensor:d name:nil];
    MPSGraphTensor *loss = [graph reductionSumWithTensor:weighted axes:nil name:nil];
    MPSGraphTensor *automatic = [graph gradientForPrimaryTensor:loss withTensors:@[ x ] name:nil][x];
    NSDictionary *r = run(graph, @{ x: feed(xv, @[ @2, @3 ]), d: feed(dv, @[ @2, @3 ]) }, @[ gradient, automatic ]);
    if (r == nil)
        return;
    double diagonal[6] = { 0.11318, 0.411001, 0.533683, -0.11318, 0.10275, 0.711578 };
    double full[6] = { 0.226361, 0.30825, -0.177894, -0.22636, -0.30825, 0.177894 };
    EXPECT(r, gradient, diagonal, 6);
    EXPECT(r, automatic, full, 6);
}

// QUIRK: as observed on macOS 27.3 arm64.
static void test_quirk_cross_entropy_gradient_mean_is_not_divided(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = placeholder(graph, @[ @2, @3 ]);
    MPSGraphTensor *labels = placeholder(graph, @[ @2, @3 ]);
    float xv[6] = { 0.1f, 1.2f, -0.5f, 2.0f, 0.3f, 0.7f };
    float lv[6] = { 0, 1, 0, 1, 0, 0 };
    MPSGraphTensor *explicitGradient = [graph softMaxCrossEntropyGradientWithIncomingGradientTensor:
                                                  [graph constantWithScalar:1 dataType:MPSDataTypeFloat32]
                                                                                       sourceTensor:x
                                                                                       labelsTensor:labels
                                                                                               axis:-1
                                                                                      reductionType:MPSGraphLossReductionTypeMean
                                                                                               name:nil];
    MPSGraphTensor *loss = [graph softMaxCrossEntropyWithSourceTensor:x labelsTensor:labels axis:-1
                                                        reductionType:MPSGraphLossReductionTypeMean name:nil];
    MPSGraphTensor *automatic = [graph gradientForPrimaryTensor:loss withTensors:@[ x ] name:nil][x];
    NSDictionary *r = run(graph, @{ x: feed(xv, @[ @2, @3 ]), labels: feed(lv, @[ @2, @3 ]) },
                          @[ explicitGradient, automatic ]);
    if (r == nil)
        return;
    double whole[6] = { 0.219636, -0.340176, 0.120539, -0.312816, 0.125537, 0.187279 };
    double divided[6] = { 0.109818, -0.170088, 0.0602695, -0.156408, 0.0627685, 0.0936397 };
    EXPECT(r, explicitGradient, whole, 6);
    EXPECT(r, automatic, divided, 6);
}

static void testFloat16Activations(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = [graph placeholderWithShape:@[ @2, @3 ] dataType:MPSDataTypeFloat16 name:nil];
    MPSGraphTensor *relu = [graph reLUWithTensor:x name:nil];
    MPSGraphTensor *sig = [graph sigmoidWithTensor:x name:nil];
    MPSGraphTensor *soft = [graph softMaxWithTensor:x axis:1 name:nil];
    _Float16 xv[6] = { -2.0f16, 0.0f16, 1.5f16, 3.0f16, -0.5f16, 0.25f16 };
    MPSGraphTensorData *data = [[[MPSGraphTensorData alloc] initWithDevice:g_device
                                                                      data:[NSData dataWithBytes:xv length:sizeof(xv)]
                                                                     shape:@[ @2, @3 ]
                                                                  dataType:MPSDataTypeFloat16] autorelease];
    NSDictionary *r = run(graph, @{ x: data }, @[ relu, sig, soft ]);
    if (r == nil)
        return;
    _Float16 rv[6], sv[6], mv[6];
    CHECK(((MPSGraphTensorData *)r[soft]).dataType == MPSDataTypeFloat16);
    [[r[relu] mpsndarray] readBytes:rv strideBytes:NULL];
    [[r[sig] mpsndarray] readBytes:sv strideBytes:NULL];
    [[r[soft] mpsndarray] readBytes:mv strideBytes:NULL];
    for (int i = 0; i < 6; i++) {
        double v = (float)xv[i], sum = 0;
        for (int k = 0; k < 3; k++)
            sum += exp((float)xv[i / 3 * 3 + k]);
        CHECK((float)rv[i] == (v > 0 ? v : 0));
        CHECK(fabs((float)sv[i] - 1.0 / (1.0 + exp(-v))) < 2e-3);
        CHECK(fabs((float)mv[i] - exp(v) / sum) < 2e-3);
    }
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
        testActivations();
        testLossAndOptimizers();
        testNetworkGradients();
        testOtherGradients();
        test_quirk_softmax_gradient_is_diagonal();
        test_quirk_cross_entropy_gradient_mean_is_not_divided();
        testFloat16Activations();
        [(id)device release];
    }
    if (g_failures == 0)
        printf("PASS\n");
    return g_failures ? 1 : 0;
}
