// Copyright (C) 2026 Lubos Dolezel
//
// MPSGraph image operations on a Metal device: convolution (2D, 3D, transposed, depthwise),
// pooling, normalization, padding, resizing, grid sampling, stencils and the space-to-depth/batch
// operations, each compared with values computed here on the CPU. Gradients of linear operations
// are checked with the adjoint identity <g, A x> = <At g, x>. Exits 77 without a Metal device.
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

static MPSGraphTensorData *feed(const float *values, MPSShape *shape)
{
    size_t n = 1;
    for (NSNumber *d in shape)
        n *= d.unsignedIntegerValue;
    return [[[MPSGraphTensorData alloc] initWithDevice:g_device
                                                  data:[NSData dataWithBytes:values length:n * sizeof(float)]
                                                 shape:shape
                                              dataType:MPSDataTypeFloat32] autorelease];
}

// deterministic values in [-2, 2)
static void fill(float *v, size_t n, unsigned seed)
{
    for (size_t i = 0; i < n; i++) {
        seed = seed * 1103515245u + 12345u;
        v[i] = (float)((seed >> 16) % 400) / 100.0f - 2.0f;
    }
}

static BOOL closeF(const float *a, const float *b, size_t n, float tolerance)
{
    for (size_t i = 0; i < n; i++) {
        if (!(fabsf(a[i] - b[i]) <= tolerance * fmaxf(1.0f, fabsf(b[i])))) {
            printf("  element %zu: got %g, expected %g\n", i, a[i], b[i]);
            return NO;
        }
    }
    return YES;
}

static double dot(const float *a, const float *b, size_t n)
{
    double s = 0;
    for (size_t i = 0; i < n; i++)
        s += (double)a[i] * b[i];
    return s;
}

// Runs the graph with the feeds and copies each target into the matching buffer. Returns NO (and
// records a failure) when the run fails or a result does not have the expected element count.
static BOOL run(MPSGraph *graph, NSDictionary *feeds, NSArray *targets, void **outputs, const size_t *counts)
{
    NSDictionary *results = [graph runWithFeeds:feeds targetTensors:targets targetOperations:nil];
    if (results == nil) {
        CHECK(results != nil);
        return NO;
    }
    for (NSUInteger i = 0; i < targets.count; i++) {
        MPSGraphTensorData *data = results[targets[i]];
        size_t n = 1;
        for (NSNumber *d in data.shape)
            n *= d.unsignedIntegerValue;
        CHECK(data != nil && n == counts[i]);
        if (data == nil || n != counts[i])
            return NO;
        [[data mpsndarray] readBytes:outputs[i] strideBytes:NULL];
    }
    return YES;
}

static MPSGraphTensor *placeholder(MPSGraph *graph, MPSShape *shape)
{
    return [graph placeholderWithShape:shape dataType:MPSDataTypeFloat32 name:nil];
}

// NCDHW by OIDHW reference convolution (2D convolutions have depth 1).
typedef struct Conv {
    int n, ci, co, groups, in[3], k[3], s[3], d[3], pad[3], out[3];
} Conv;

static void refConv(const Conv *c, const float *x, const float *w, float *y)
{
    int cig = c->ci / c->groups, cog = c->co / c->groups;
    for (int n = 0; n < c->n; n++)
    for (int co = 0; co < c->co; co++)
    for (int oz = 0; oz < c->out[0]; oz++)
    for (int oy = 0; oy < c->out[1]; oy++)
    for (int ox = 0; ox < c->out[2]; ox++) {
        double acc = 0;
        for (int i = 0; i < cig; i++)
        for (int kz = 0; kz < c->k[0]; kz++)
        for (int ky = 0; ky < c->k[1]; ky++)
        for (int kx = 0; kx < c->k[2]; kx++) {
            int z = oz * c->s[0] - c->pad[0] + kz * c->d[0];
            int yy = oy * c->s[1] - c->pad[1] + ky * c->d[1];
            int xx = ox * c->s[2] - c->pad[2] + kx * c->d[2];
            if (z < 0 || z >= c->in[0] || yy < 0 || yy >= c->in[1] || xx < 0 || xx >= c->in[2])
                continue;
            int ci = (co / cog) * cig + i;
            acc += (double)x[(((n * c->ci + ci) * c->in[0] + z) * c->in[1] + yy) * c->in[2] + xx]
                 * w[(((co * cig + i) * c->k[0] + kz) * c->k[1] + ky) * c->k[2] + kx];
        }
        y[(((n * c->co + co) * c->out[0] + oz) * c->out[1] + oy) * c->out[2] + ox] = (float)acc;
    }
}

// 2D convolution in NCHW/OIHW with explicit padding: forward, both gradients and the transpose.
static void testConvolution2D(void)
{
    Conv c = { 2, 4, 6, 2, { 1, 5, 6 }, { 1, 3, 2 }, { 1, 2, 1 }, { 1, 1, 2 }, { 0, 1, 1 }, { 1, 3, 6 } };
    size_t xn = 2 * 4 * 5 * 6, wn = 6 * 2 * 3 * 2, yn = 2 * 6 * 3 * 6;
    float x[240], w[72], g[216], y[216], ey[216], dx[240], dw[72], t[240];
    fill(x, xn, 1);
    fill(w, wn, 2);
    fill(g, yn, 3);

    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphConvolution2DOpDescriptor *desc = [MPSGraphConvolution2DOpDescriptor
        descriptorWithStrideInX:1 strideInY:2 dilationRateInX:2 dilationRateInY:1 groups:2 paddingLeft:1 paddingRight:1
                     paddingTop:1 paddingBottom:1 paddingStyle:MPSGraphPaddingStyleExplicit
                     dataLayout:MPSGraphTensorNamedDataLayoutNCHW weightsLayout:MPSGraphTensorNamedDataLayoutOIHW];
    MPSGraphTensor *X = placeholder(graph, @[ @2, @4, @5, @6 ]), *W = placeholder(graph, @[ @6, @2, @3, @2 ]);
    MPSGraphTensor *G = placeholder(graph, @[ @2, @6, @3, @6 ]);
    MPSGraphTensor *Y = [graph convolution2DWithSourceTensor:X weightsTensor:W descriptor:desc name:nil];
    MPSGraphTensor *DX = [graph convolution2DDataGradientWithIncomingGradientTensor:G weightsTensor:W
        outputShape:@[ @2, @4, @5, @6 ] forwardConvolutionDescriptor:desc name:nil];
    MPSGraphTensor *DW = [graph convolution2DWeightsGradientWithIncomingGradientTensor:G sourceTensor:X
        outputShape:@[ @6, @2, @3, @2 ] forwardConvolutionDescriptor:desc name:nil];
    MPSGraphTensor *T = [graph convolutionTranspose2DWithSourceTensor:G weightsTensor:W
        outputShape:@[ @2, @4, @5, @6 ] descriptor:desc name:nil];
    void *out[4] = { y, dx, dw, t };
    size_t counts[4] = { yn, xn, wn, xn };
    if (!run(graph, @{ X: feed(x, @[ @2, @4, @5, @6 ]), W: feed(w, @[ @6, @2, @3, @2 ]), G: feed(g, @[ @2, @6, @3, @6 ]) },
             @[ Y, DX, DW, T ], out, counts))
        return;
    refConv(&c, x, w, ey);
    CHECK(closeF(y, ey, yn, 1e-4f));
    double lhs = dot(g, ey, yn);
    CHECK(fabs(lhs - dot(dx, x, xn)) < 1e-2);
    CHECK(fabs(lhs - dot(dw, w, wn)) < 1e-2);
    CHECK(closeF(t, dx, xn, 1e-5f));
}

// NHWC/HWIO with TF_SAME, against the NCHW reference after permuting.
static void testConvolutionLayouts(void)
{
    Conv c = { 1, 2, 3, 1, { 1, 5, 4 }, { 1, 3, 3 }, { 1, 2, 2 }, { 1, 1, 1 }, { 0, 1, 0 }, { 1, 3, 2 } };
    float x[40], w[54], xl[40], wl[54], y[18], ey[18], eyl[18];
    fill(x, 40, 4);
    fill(w, 54, 5);
    for (int ch = 0; ch < 2; ch++)
        for (int i = 0; i < 20; i++)
            xl[i * 2 + ch] = x[ch * 20 + i];
    for (int o = 0; o < 3; o++)
        for (int i = 0; i < 2; i++)
            for (int k = 0; k < 9; k++)
                wl[(k * 2 + i) * 3 + o] = w[(o * 2 + i) * 9 + k];
    // TF_SAME: height 5 -> 3 with one row before and after; width 4 -> 2 with the single column after
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphConvolution2DOpDescriptor *desc = [MPSGraphConvolution2DOpDescriptor
        descriptorWithStrideInX:2 strideInY:2 dilationRateInX:1 dilationRateInY:1 groups:1
                   paddingStyle:MPSGraphPaddingStyleTF_SAME dataLayout:MPSGraphTensorNamedDataLayoutNHWC
                  weightsLayout:MPSGraphTensorNamedDataLayoutHWIO];
    MPSGraphTensor *X = placeholder(graph, @[ @1, @5, @4, @2 ]), *W = placeholder(graph, @[ @3, @3, @2, @3 ]);
    MPSGraphTensor *Y = [graph convolution2DWithSourceTensor:X weightsTensor:W descriptor:desc name:nil];
    void *out[1] = { y };
    size_t counts[1] = { 18 };
    if (!run(graph, @{ X: feed(xl, @[ @1, @5, @4, @2 ]), W: feed(wl, @[ @3, @3, @2, @3 ]) }, @[ Y ], out, counts))
        return;
    refConv(&c, x, w, ey);
    for (int ch = 0; ch < 3; ch++)
        for (int i = 0; i < 6; i++)
            eyl[i * 3 + ch] = ey[ch * 6 + i];
    CHECK(closeF(y, eyl, 18, 1e-4f));
}

static void testConvolution3D(void)
{
    Conv c = { 1, 2, 2, 1, { 3, 4, 4 }, { 2, 2, 3 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 0, 1 }, { 4, 3, 4 } };
    float x[96], w[48], y[96], ey[96], dx[96], dw[48], g[96];
    fill(x, 96, 6);
    fill(w, 48, 7);
    fill(g, 96, 8);
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphConvolution3DOpDescriptor *desc = [MPSGraphConvolution3DOpDescriptor
        descriptorWithStrideInX:1 strideInY:1 strideInZ:1 dilationRateInX:1 dilationRateInY:1 dilationRateInZ:1
                         groups:1 paddingLeft:1 paddingRight:1 paddingTop:0 paddingBottom:0 paddingFront:1 paddingBack:1
                   paddingStyle:MPSGraphPaddingStyleExplicit dataLayout:MPSGraphTensorNamedDataLayoutNCDHW
                  weightsLayout:MPSGraphTensorNamedDataLayoutOIDHW];
    MPSGraphTensor *X = placeholder(graph, @[ @1, @2, @3, @4, @4 ]), *W = placeholder(graph, @[ @2, @2, @2, @2, @3 ]);
    MPSGraphTensor *G = placeholder(graph, @[ @1, @2, @4, @3, @4 ]);
    MPSGraphTensor *Y = [graph convolution3DWithSourceTensor:X weightsTensor:W descriptor:desc name:nil];
    MPSGraphTensor *DX = [graph convolution3DDataGradientWithIncomingGradientTensor:G weightsTensor:W
        outputShape:@[ @1, @2, @3, @4, @4 ] forwardConvolutionDescriptor:desc name:nil];
    MPSGraphTensor *DW = [graph convolution3DWeightsGradientWithIncomingGradientTensor:G sourceTensor:X
        outputShape:@[ @2, @2, @2, @2, @3 ] forwardConvolutionDescriptor:desc name:nil];
    void *out[3] = { y, dx, dw };
    size_t counts[3] = { 96, 96, 48 };
    if (!run(graph, @{ X: feed(x, @[ @1, @2, @3, @4, @4 ]), W: feed(w, @[ @2, @2, @2, @2, @3 ]),
                       G: feed(g, @[ @1, @2, @4, @3, @4 ]) }, @[ Y, DX, DW ], out, counts))
        return;
    refConv(&c, x, w, ey);
    CHECK(closeF(y, ey, 96, 1e-4f));
    double lhs = dot(g, ey, 96);
    CHECK(fabs(lhs - dot(dx, x, 96)) < 1e-2);
    CHECK(fabs(lhs - dot(dw, w, 48)) < 1e-2);
}

static void testDepthwise(void)
{
    // 2 input channels with multiplier 2: output channel c * 2 + m uses weights[m][c]
    float x[2 * 16], w[2 * 2 * 4], y[4 * 9], ey[4 * 9], g[4 * 9], dx[2 * 16], dw[16];
    fill(x, 32, 9);
    fill(w, 16, 10);
    fill(g, 36, 11);
    for (int c = 0; c < 4; c++)
        for (int oy = 0; oy < 3; oy++)
            for (int ox = 0; ox < 3; ox++) {
                double acc = 0;
                for (int ky = 0; ky < 2; ky++)
                    for (int kx = 0; kx < 2; kx++)
                        acc += (double)x[(c / 2) * 16 + (oy + ky) * 4 + ox + kx] * w[((c % 2) * 2 + c / 2) * 4 + ky * 2 + kx];
                ey[c * 9 + oy * 3 + ox] = (float)acc;
            }
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphDepthwiseConvolution2DOpDescriptor *desc = [MPSGraphDepthwiseConvolution2DOpDescriptor
        descriptorWithDataLayout:MPSGraphTensorNamedDataLayoutNCHW weightsLayout:MPSGraphTensorNamedDataLayoutOIHW];
    MPSGraphTensor *X = placeholder(graph, @[ @1, @2, @4, @4 ]), *W = placeholder(graph, @[ @2, @2, @2, @2 ]);
    MPSGraphTensor *G = placeholder(graph, @[ @1, @4, @3, @3 ]);
    MPSGraphTensor *Y = [graph depthwiseConvolution2DWithSourceTensor:X weightsTensor:W descriptor:desc name:nil];
    MPSGraphTensor *DX = [graph depthwiseConvolution2DDataGradientWithIncomingGradientTensor:G weightsTensor:W
        outputShape:@[ @1, @2, @4, @4 ] descriptor:desc name:nil];
    MPSGraphTensor *DW = [graph depthwiseConvolution2DWeightsGradientWithIncomingGradientTensor:G sourceTensor:X
        outputShape:@[ @2, @2, @2, @2 ] descriptor:desc name:nil];
    // 3D: CDHW source, one 1x2x2 filter per channel
    float x3[2 * 2 * 9], w3[2 * 4], y3[2 * 2 * 4], ey3[2 * 2 * 4];
    fill(x3, 36, 12);
    fill(w3, 8, 13);
    for (int c = 0; c < 2; c++)
        for (int z = 0; z < 2; z++)
            for (int oy = 0; oy < 2; oy++)
                for (int ox = 0; ox < 2; ox++) {
                    double acc = 0;
                    for (int ky = 0; ky < 2; ky++)
                        for (int kx = 0; kx < 2; kx++)
                            acc += (double)x3[((c * 2 + z) * 3 + oy + ky) * 3 + ox + kx] * w3[c * 4 + ky * 2 + kx];
                    ey3[((c * 2 + z) * 2 + oy) * 2 + ox] = (float)acc;
                }
    MPSGraphDepthwiseConvolution3DOpDescriptor *desc3 = [MPSGraphDepthwiseConvolution3DOpDescriptor
        descriptorWithPaddingStyle:MPSGraphPaddingStyleExplicit];
    MPSGraphTensor *X3 = placeholder(graph, @[ @2, @2, @3, @3 ]), *W3 = placeholder(graph, @[ @2, @1, @2, @2 ]);
    MPSGraphTensor *Y3 = [graph depthwiseConvolution3DWithSourceTensor:X3 weightsTensor:W3 descriptor:desc3 name:nil];
    void *out[4] = { y, dx, dw, y3 };
    size_t counts[4] = { 36, 32, 16, 16 };
    if (!run(graph, @{ X: feed(x, @[ @1, @2, @4, @4 ]), W: feed(w, @[ @2, @2, @2, @2 ]), G: feed(g, @[ @1, @4, @3, @3 ]),
                       X3: feed(x3, @[ @2, @2, @3, @3 ]), W3: feed(w3, @[ @2, @1, @2, @2 ]) }, @[ Y, DX, DW, Y3 ],
             out, counts))
        return;
    CHECK(closeF(y, ey, 36, 1e-4f));
    double lhs = dot(g, ey, 36);
    CHECK(fabs(lhs - dot(dx, x, 32)) < 1e-2);
    (void)dw; // not the adjoint here: test_quirk_depthwise_weights_gradient
    CHECK(closeF(y3, ey3, 16, 1e-4f));
}

// QUIRK: what macOS 27.3 arm64 gives, with a stride, a dilation and padding that it ignores.
static void test_quirk_depthwise_weights_gradient(void)
{
    // input channels 2 and 3, weights of multiplier 2 for a 1x1 filter and one-hot gradients
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphDepthwiseConvolution2DOpDescriptor *desc = [MPSGraphDepthwiseConvolution2DOpDescriptor
        descriptorWithDataLayout:MPSGraphTensorNamedDataLayoutNCHW weightsLayout:MPSGraphTensorNamedDataLayoutOIHW];
    MPSGraphTensor *X = placeholder(graph, @[ @1, @2, @1, @1 ]), *G = placeholder(graph, @[ @1, @4, @1, @1 ]);
    MPSGraphTensor *DW = [graph depthwiseConvolution2DWeightsGradientWithIncomingGradientTensor:G sourceTensor:X
        outputShape:@[ @2, @2, @1, @1 ] descriptor:desc name:nil];
    float x[2] = { 2, 3 };
    const float expected[4][4] = { { 2, 0, 0, 0 }, { 0, 2, 2, 0 }, { 0, 0, 0, 3 }, { 0, 0, 0, 0 } };
    for (int o = 0; o < 4; o++) {
        float g[4] = { 0 }, dw[4];
        g[o] = 1;
        void *out[1] = { dw };
        size_t counts[1] = { 4 };
        if (!run(graph, @{ X: feed(x, @[ @1, @2, @1, @1 ]), G: feed(g, @[ @1, @4, @1, @1 ]) }, @[ DW ], out, counts))
            return;
        CHECK(closeF(dw, expected[o], 4, 1e-6f));
    }

    // 3 input channels, multiplier 2, a 2x2 filter on 4x4, stride 2, dilation 2, explicit padding 1
    MPSGraphDepthwiseConvolution2DOpDescriptor *padded = [MPSGraphDepthwiseConvolution2DOpDescriptor
        descriptorWithDataLayout:MPSGraphTensorNamedDataLayoutNCHW weightsLayout:MPSGraphTensorNamedDataLayoutOIHW];
    padded.strideInX = padded.strideInY = 2;
    padded.dilationRateInX = padded.dilationRateInY = 2;
    padded.paddingStyle = MPSGraphPaddingStyleExplicit;
    padded.paddingLeft = padded.paddingRight = padded.paddingTop = padded.paddingBottom = 1;
    float xv[3 * 16], gv[6 * 4], dw[24], expectedDw[24];
    fill(xv, 48, 31);
    fill(gv, 24, 32);
    MPSGraphTensor *X2 = placeholder(graph, @[ @1, @3, @4, @4 ]), *G2 = placeholder(graph, @[ @1, @6, @2, @2 ]);
    MPSGraphTensor *DW2 = [graph depthwiseConvolution2DWeightsGradientWithIncomingGradientTensor:G2 sourceTensor:X2
        outputShape:@[ @2, @3, @2, @2 ] descriptor:padded name:nil];
    for (int m = 0; m < 2; m++)
        for (int c = 0; c < 3; c++)
            for (int ky = 0; ky < 2; ky++)
                for (int kx = 0; kx < 2; kx++) {
                    double sum = 0;
                    for (int oy = 0; oy < 2; oy++)
                        for (int ox = 0; ox < 2; ox++)
                            sum += (double)gv[(c + m) * 4 + oy * 2 + ox] * xv[((c + m) / 2) * 16 + (oy + ky) * 4 + ox + kx];
                    expectedDw[((m * 3 + c) * 2 + ky) * 2 + kx] = (float)sum;
                }
    void *out[1] = { dw };
    size_t counts[1] = { 24 };
    if (!run(graph, @{ X2: feed(xv, @[ @1, @3, @4, @4 ]), G2: feed(gv, @[ @1, @6, @2, @2 ]) }, @[ DW2 ], out, counts))
        return;
    CHECK(closeF(dw, expectedDw, 24, 1e-4f));
}

// 2D pooling, NCHW 1x1x5x5, window 3, stride 2, padding 1.
static void testPooling(void)
{
    float x[25], g[9], mx[9], avg[9], all[9], mg[25], ig[25], ag[25];
    int32_t global[9], local[9];
    float emx[9], eavg[9], eall[9], emg[25] = { 0 }, eag[25] = { 0 };
    int32_t eglobal[9], elocal[9];
    fill(x, 25, 14);
    for (int i = 0; i < 25; i++)
        x[i] += i * 0.001f; // no ties
    fill(g, 9, 15);
    for (int oy = 0; oy < 3; oy++)
        for (int ox = 0; ox < 3; ox++) {
            float best = -INFINITY, sum = 0;
            int at = 0, tap = 0, n = 0, o = oy * 3 + ox;
            for (int ky = 0; ky < 3; ky++)
                for (int kx = 0; kx < 3; kx++) {
                    int yy = oy * 2 - 1 + ky, xx = ox * 2 - 1 + kx;
                    if (yy < 0 || yy >= 5 || xx < 0 || xx >= 5)
                        continue;
                    float v = x[yy * 5 + xx];
                    if (v > best) {
                        best = v;
                        at = yy * 5 + xx;
                        tap = ky * 3 + kx;
                    }
                    sum += v;
                    n++;
                }
            emx[o] = best;
            eavg[o] = sum / n;
            eall[o] = sum / 9;
            eglobal[o] = at;
            elocal[o] = tap;
            emg[at] += g[o];
            for (int ky = 0; ky < 3; ky++)
                for (int kx = 0; kx < 3; kx++) {
                    int yy = oy * 2 - 1 + ky, xx = ox * 2 - 1 + kx;
                    if (yy >= 0 && yy < 5 && xx >= 0 && xx < 5)
                        eag[yy * 5 + xx] += g[o] / n;
                }
        }
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphPooling2DOpDescriptor *desc = [MPSGraphPooling2DOpDescriptor
        descriptorWithKernelWidth:3 kernelHeight:3 strideInX:2 strideInY:2 paddingStyle:MPSGraphPaddingStyleExplicit
                       dataLayout:MPSGraphTensorNamedDataLayoutNCHW];
    [desc setExplicitPaddingWithPaddingLeft:1 paddingRight:1 paddingTop:1 paddingBottom:1];
    desc.returnIndicesMode = MPSGraphPoolingReturnIndicesGlobalFlatten2D;
    MPSGraphPooling2DOpDescriptor *withZeros = [[desc copy] autorelease];
    withZeros.includeZeroPadToAverage = YES;
    withZeros.returnIndicesMode = MPSGraphPoolingReturnIndicesLocalFlatten2D;
    MPSGraphTensor *X = placeholder(graph, @[ @1, @1, @5, @5 ]), *G = placeholder(graph, @[ @1, @1, @3, @3 ]);
    NSArray *pair = [graph maxPooling2DReturnIndicesWithSourceTensor:X descriptor:desc name:nil];
    NSArray *localPair = [graph maxPooling2DReturnIndicesWithSourceTensor:X descriptor:withZeros name:nil];
    MPSGraphTensor *Avg = [graph avgPooling2DWithSourceTensor:X descriptor:desc name:nil];
    MPSGraphTensor *All = [graph avgPooling2DWithSourceTensor:X descriptor:withZeros name:nil];
    MPSGraphTensor *MG = [graph maxPooling2DGradientWithGradientTensor:G sourceTensor:X descriptor:desc name:nil];
    MPSGraphTensor *IG = [graph maxPooling2DGradientWithGradientTensor:G indicesTensor:pair[1]
        outputShape:@[ @1, @1, @5, @5 ] descriptor:desc name:nil];
    MPSGraphTensor *AG = [graph avgPooling2DGradientWithGradientTensor:G sourceTensor:X descriptor:desc name:nil];
    void *out[8] = { mx, global, local, avg, all, mg, ig, ag };
    size_t counts[8] = { 9, 9, 9, 9, 9, 25, 25, 25 };
    if (!run(graph, @{ X: feed(x, @[ @1, @1, @5, @5 ]), G: feed(g, @[ @1, @1, @3, @3 ]) },
             @[ pair[0], pair[1], localPair[1], Avg, All, MG, IG, AG ], out, counts))
        return;
    CHECK(closeF(mx, emx, 9, 0));
    CHECK(memcmp(global, eglobal, sizeof(global)) == 0);
    CHECK(memcmp(local, elocal, sizeof(local)) == 0);
    CHECK(closeF(avg, eavg, 9, 1e-5f));
    CHECK(closeF(all, eall, 9, 1e-5f));
    CHECK(closeF(mg, emg, 25, 1e-5f));
    CHECK(closeF(ig, emg, 25, 1e-5f));
    CHECK(closeF(ag, eag, 25, 1e-5f));
}

// 4D pooling over 2x2 blocks of the two innermost dimensions of 2x1x4x4.
static void testPooling4D(void)
{
    float x[32], l2[8], g[8], lg[32], el2[8], elg[32];
    fill(x, 32, 16);
    fill(g, 8, 17);
    for (int b = 0; b < 2; b++)
        for (int oy = 0; oy < 2; oy++)
            for (int ox = 0; ox < 2; ox++) {
                int o = b * 4 + oy * 2 + ox;
                double s = 0;
                for (int k = 0; k < 4; k++) {
                    float v = x[b * 16 + (oy * 2 + k / 2) * 4 + ox * 2 + k % 2];
                    s += (double)v * v;
                }
                el2[o] = (float)sqrt(s);
                for (int k = 0; k < 4; k++) {
                    int at = b * 16 + (oy * 2 + k / 2) * 4 + ox * 2 + k % 2;
                    elg[at] = (float)(g[o] * x[at] / sqrt(s));
                }
            }
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphPooling4DOpDescriptor *desc = [MPSGraphPooling4DOpDescriptor
        descriptorWithKernelSizes:@[ @1, @1, @2, @2 ] strides:@[ @1, @1, @2, @2 ] dilationRates:@[ @1, @1, @1, @1 ]
                    paddingValues:@[ @0, @0, @0, @0, @0, @0, @0, @0 ] paddingStyle:MPSGraphPaddingStyleExplicit];
    MPSGraphTensor *X = placeholder(graph, @[ @2, @1, @4, @4 ]), *G = placeholder(graph, @[ @2, @1, @2, @2 ]);
    MPSGraphTensor *Y = [graph L2NormPooling4DWithSourceTensor:X descriptor:desc name:nil];
    MPSGraphTensor *DX = [graph L2NormPooling4DGradientWithGradientTensor:G sourceTensor:X descriptor:desc name:nil];
    void *out[2] = { l2, lg };
    size_t counts[2] = { 8, 32 };
    if (!run(graph, @{ X: feed(x, @[ @2, @1, @4, @4 ]), G: feed(g, @[ @2, @1, @2, @2 ]) }, @[ Y, DX ], out, counts))
        return;
    CHECK(closeF(l2, el2, 8, 1e-5f));
    CHECK(closeF(lg, elg, 32, 1e-4f));
}

// Batch normalization of a 4x3 (batch x channel) tensor, and its gradients against numeric
// derivatives of sum(g * normalize(x)).
static double normLoss(const double *x, const float *gamma, const float *beta, const float *g, double eps)
{
    double loss = 0;
    for (int c = 0; c < 3; c++) {
        double mean = 0, var = 0;
        for (int n = 0; n < 4; n++)
            mean += x[n * 3 + c] / 4;
        for (int n = 0; n < 4; n++)
            var += (x[n * 3 + c] - mean) * (x[n * 3 + c] - mean) / 4;
        for (int n = 0; n < 4; n++)
            loss += g[n * 3 + c] * (gamma[c] * (x[n * 3 + c] - mean) / sqrt(var + eps) + beta[c]);
    }
    return loss;
}

static void testNormalization(void)
{
    float x[12], g[12], gamma[3] = { 1.5f, -0.5f, 2.0f }, beta[3] = { 0.25f, 1.0f, -1.0f };
    float mean[3], var[3], var2[3], y[12], dgamma[3], dbeta[3], dx[12], edx[12];
    fill(x, 12, 18);
    fill(g, 12, 19);
    double xd[12];
    for (int i = 0; i < 12; i++)
        xd[i] = x[i];
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *X = placeholder(graph, @[ @4, @3 ]), *G = placeholder(graph, @[ @4, @3 ]);
    MPSGraphTensor *Gamma = placeholder(graph, @[ @1, @3 ]), *Beta = placeholder(graph, @[ @3 ]);
    MPSGraphTensor *M = [graph meanOfTensor:X axes:@[ @0 ] name:nil];
    MPSGraphTensor *V = [graph varianceOfTensor:X meanTensor:M axes:@[ @0 ] name:nil];
    MPSGraphTensor *V2 = [graph varianceOfTensor:X axes:@[ @0 ] name:nil];
    MPSGraphTensor *Y = [graph normalizationWithTensor:X meanTensor:M varianceTensor:V gammaTensor:Gamma betaTensor:Beta
                                               epsilon:0.01f name:nil];
    MPSGraphTensor *DGamma = [graph normalizationGammaGradientWithIncomingGradientTensor:G sourceTensor:X meanTensor:M
        varianceTensor:V reductionAxes:@[ @0 ] epsilon:0.01f name:nil];
    MPSGraphTensor *DBeta = [graph normalizationBetaGradientWithIncomingGradientTensor:G sourceTensor:X
        reductionAxes:@[ @0 ] name:nil];
    MPSGraphTensor *DX = [graph normalizationGradientWithIncomingGradientTensor:G sourceTensor:X meanTensor:M
        varianceTensor:V gammaTensor:Gamma gammaGradientTensor:DGamma betaGradientTensor:DBeta reductionAxes:@[ @0 ]
        epsilon:0.01f name:nil];
    void *out[7] = { mean, var, var2, y, dgamma, dbeta, dx };
    size_t counts[7] = { 3, 3, 3, 12, 3, 3, 12 };
    if (!run(graph, @{ X: feed(x, @[ @4, @3 ]), G: feed(g, @[ @4, @3 ]), Gamma: feed(gamma, @[ @1, @3 ]),
                       Beta: feed(beta, @[ @3 ]) }, @[ M, V, V2, Y, DGamma, DBeta, DX ], out, counts))
        return;
    for (int c = 0; c < 3; c++) {
        double m = 0, v = 0, sg = 0, sgx = 0;
        for (int n = 0; n < 4; n++)
            m += xd[n * 3 + c] / 4;
        for (int n = 0; n < 4; n++)
            v += (xd[n * 3 + c] - m) * (xd[n * 3 + c] - m) / 4;
        for (int n = 0; n < 4; n++) {
            double xhat = (xd[n * 3 + c] - m) / sqrt(v + 0.01);
            sg += g[n * 3 + c];
            sgx += g[n * 3 + c] * xhat;
            CHECK(fabs(y[n * 3 + c] - (gamma[c] * xhat + beta[c])) < 1e-4);
        }
        CHECK(fabs(mean[c] - m) < 1e-5 && fabs(var[c] - v) < 1e-4 && fabs(var2[c] - v) < 1e-4);
        CHECK(fabs(dbeta[c] - sg) < 1e-4);
        CHECK(fabs(dgamma[c] - sgx) < 1e-4);
    }
    for (int i = 0; i < 12; i++) {
        double save = xd[i], h = 1e-5;
        xd[i] = save + h;
        double up = normLoss(xd, gamma, beta, g, 0.01);
        xd[i] = save - h;
        double down = normLoss(xd, gamma, beta, g, 0.01);
        xd[i] = save;
        edx[i] = (float)((up - down) / (2 * h));
    }
    CHECK(closeF(dx, edx, 12, 1e-3f));
}

// 1-D padding of {1, 2, 3, 4} by 2 on each side in every mode, and the gradients.
static void testPadding(void)
{
    static const float expected[7][8] = {
        { 9, 9, 1, 2, 3, 4, 9, 9 },     // constant
        { 3, 2, 1, 2, 3, 4, 3, 2 },     // reflect
        { 2, 1, 1, 2, 3, 4, 4, 3 },     // symmetric
        { 1, 1, 1, 2, 3, 4, 4, 4 },     // clamp to edge
        { 0, 0, 1, 2, 3, 4, 0, 0 },     // zero
        { 2, 3, 1, 2, 3, 4, 2, 3 },     // periodic (end points identified)
        { -2, -3, 1, 2, 3, 4, -2, -3 }, // anti-periodic
    };
    float x[4] = { 1, 2, 3, 4 }, g[8], y[7][8], dx[7][4];
    fill(g, 8, 20);
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *X = placeholder(graph, @[ @4 ]), *G = placeholder(graph, @[ @8 ]);
    NSMutableArray *targets = [NSMutableArray array];
    void *out[14];
    size_t counts[14];
    for (int mode = 0; mode < 7; mode++) {
        [targets addObject:[graph padTensor:X withPaddingMode:(MPSGraphPaddingMode)mode leftPadding:@[ @2 ]
                               rightPadding:@[ @2 ] constantValue:9 name:nil]];
        out[mode * 2] = y[mode];
        counts[mode * 2] = 8;
        [targets addObject:[graph padGradientWithIncomingGradientTensor:G sourceTensor:X
            paddingMode:(MPSGraphPaddingMode)mode leftPadding:@[ @2 ] rightPadding:@[ @2 ] name:nil]];
        out[mode * 2 + 1] = dx[mode];
        counts[mode * 2 + 1] = 4;
    }
    if (!run(graph, @{ X: feed(x, @[ @4 ]), G: feed(g, @[ @8 ]) }, targets, out, counts))
        return;
    for (int mode = 0; mode < 7; mode++) {
        CHECK(closeF(y[mode], expected[mode], 8, 0));
        // the gradient is the adjoint of the linear part (the padding with a zero constant)
        float linear[8];
        memcpy(linear, expected[mode], sizeof(linear));
        if (mode == 0)
            linear[0] = linear[1] = linear[6] = linear[7] = 0;
        CHECK(fabs(dot(g, linear, 8) - dot(dx[mode], x, 4)) < 1e-3);
    }
}

static void testResize(void)
{
    float x[4] = { 0, 1, 2, 3 }; // 1x1x2x2 NCHW
    float bilinear[16], aligned[16], nearest[16], g[16], dx[4];
    fill(g, 16, 21);
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *X = placeholder(graph, @[ @1, @1, @2, @2 ]), *G = placeholder(graph, @[ @1, @1, @4, @4 ]);
    MPSGraphTensor *B = [graph resizeTensor:X size:@[ @4, @4 ] mode:MPSGraphResizeBilinear centerResult:YES
                               alignCorners:NO layout:MPSGraphTensorNamedDataLayoutNCHW name:nil];
    MPSGraphTensor *A = [graph resizeTensor:X size:@[ @4, @4 ] mode:MPSGraphResizeBilinear centerResult:NO
                               alignCorners:YES layout:MPSGraphTensorNamedDataLayoutNCHW name:nil];
    MPSGraphTensor *N = [graph resizeTensor:X size:@[ @4, @4 ] mode:MPSGraphResizeNearest centerResult:NO
                               alignCorners:NO layout:MPSGraphTensorNamedDataLayoutNCHW name:nil];
    MPSGraphTensor *D = [graph resizeWithGradientTensor:G input:X mode:MPSGraphResizeBilinear centerResult:YES
                                           alignCorners:NO layout:MPSGraphTensorNamedDataLayoutNCHW name:nil];
    void *out[4] = { bilinear, aligned, nearest, dx };
    size_t counts[4] = { 16, 16, 16, 4 };
    if (!run(graph, @{ X: feed(x, @[ @1, @1, @2, @2 ]), G: feed(g, @[ @1, @1, @4, @4 ]) }, @[ B, A, N, D ], out, counts))
        return;
    static const float centred[4] = { 0, 0.25f, 0.75f, 1 };
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            CHECK(fabsf(bilinear[r * 4 + c] - (2 * centred[r] + centred[c])) < 1e-5f);
            CHECK(fabsf(aligned[r * 4 + c] - (2 * r / 3.0f + c / 3.0f)) < 1e-5f);
            // source positions 0, 0.5, 1, 1.5 rounded with ties upwards, then clamped
            int sr = r == 0 ? 0 : 1, sc = c == 0 ? 0 : 1;
            CHECK(nearest[r * 4 + c] == x[sr * 2 + sc]);
        }
    CHECK(fabs(dot(g, bilinear, 16) - dot(dx, x, 4)) < 1e-3);
}

static void testSampleGrid(void)
{
    float x[4] = { 10, 20, 30, 40 }; // 1x1x2x2
    // (x, y) pixel coordinates: the four pixels, then the middle and a point outside
    float grid[2 * 3 * 2] = { 0, 0, 1, 0, 0, 1, 1, 1, 0.5f, 0.5f, -3, 0 };
    float y[6], e[6] = { 10, 20, 30, 40, 25, 7 };
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *X = placeholder(graph, @[ @1, @1, @2, @2 ]), *C = placeholder(graph, @[ @1, @2, @3, @2 ]);
    MPSGraphTensor *Y = [graph sampleGridWithSourceTensor:X coordinateTensor:C layout:MPSGraphTensorNamedDataLayoutNCHW
        normalizeCoordinates:NO relativeCoordinates:NO alignCorners:NO paddingMode:MPSGraphPaddingModeConstant
        samplingMode:MPSGraphResizeBilinear constantValue:7 name:nil];
    void *out[1] = { y };
    size_t counts[1] = { 6 };
    if (!run(graph, @{ X: feed(x, @[ @1, @1, @2, @2 ]), C: feed(grid, @[ @1, @2, @3, @2 ]) }, @[ Y ], out, counts))
        return;
    CHECK(closeF(y, e, 6, 1e-5f));
}

static void testStencil(void)
{
    float x[16], w[4], sum[9], mx[9], esum[9], emx[9];
    fill(x, 16, 22);
    fill(w, 4, 23);
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) {
            float v[4] = { x[r * 4 + c] * w[0], x[r * 4 + c + 1] * w[1], x[(r + 1) * 4 + c] * w[2],
                           x[(r + 1) * 4 + c + 1] * w[3] };
            esum[r * 3 + c] = v[0] + v[1] + v[2] + v[3];
            emx[r * 3 + c] = fmaxf(fmaxf(v[0], v[1]), fmaxf(v[2], v[3]));
        }
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphStencilOpDescriptor *desc = [MPSGraphStencilOpDescriptor
        descriptorWithPaddingStyle:MPSGraphPaddingStyleTF_VALID];
    MPSGraphStencilOpDescriptor *maxDesc = [[desc copy] autorelease];
    maxDesc.reductionMode = MPSGraphReductionModeMax;
    MPSGraphTensor *X = placeholder(graph, @[ @1, @1, @4, @4 ]), *W = placeholder(graph, @[ @1, @1, @2, @2 ]);
    MPSGraphTensor *S = [graph stencilWithSourceTensor:X weightsTensor:W descriptor:desc name:nil];
    MPSGraphTensor *M = [graph stencilWithSourceTensor:X weightsTensor:W descriptor:maxDesc name:nil];
    void *out[2] = { sum, mx };
    size_t counts[2] = { 9, 9 };
    if (!run(graph, @{ X: feed(x, @[ @1, @1, @4, @4 ]), W: feed(w, @[ @1, @1, @2, @2 ]) }, @[ S, M ], out, counts))
        return;
    CHECK(closeF(sum, esum, 9, 1e-5f));
    CHECK(closeF(mx, emx, 9, 1e-5f));
}

static void testSpaceOps(void)
{
    float x[16], sd[16], sdp[16], back[16], sb[16], bs[16];
    for (int i = 0; i < 16; i++)
        x[i] = i; // 1x1x4x4 NCHW
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *X = placeholder(graph, @[ @1, @1, @4, @4 ]);
    MPSGraphTensor *D = [graph spaceToDepth2DTensor:X widthAxis:3 heightAxis:2 depthAxis:1 blockSize:2
                               usePixelShuffleOrder:NO name:nil];
    MPSGraphTensor *P = [graph spaceToDepth2DTensor:X widthAxis:3 heightAxis:2 depthAxis:1 blockSize:2
                               usePixelShuffleOrder:YES name:nil];
    MPSGraphTensor *Back = [graph depthToSpace2DTensor:D widthAxis:3 heightAxis:2 depthAxis:1 blockSize:2
                                  usePixelShuffleOrder:NO name:nil];
    MPSGraphTensor *B = [graph spaceToBatchTensor:X spatialAxes:@[ @2, @3 ] batchAxis:0 blockDimensions:@[ @2, @2 ]
                             usePixelShuffleOrder:NO name:nil];
    MPSGraphTensor *BBack = [graph batchToSpaceTensor:B spatialAxes:@[ @2, @3 ] batchAxis:0 blockDimensions:@[ @2, @2 ]
                                 usePixelShuffleOrder:NO name:nil];
    void *out[5] = { sd, sdp, back, sb, bs };
    size_t counts[5] = { 16, 16, 16, 16, 16 };
    if (!run(graph, @{ X: feed(x, @[ @1, @1, @4, @4 ]) }, @[ D, P, Back, B, BBack ], out, counts))
        return;
    // with one channel both orders give (block row, block column) as the depth
    for (int d = 0; d < 4; d++)
        for (int r = 0; r < 2; r++)
            for (int c = 0; c < 2; c++) {
                float e = x[(r * 2 + d / 2) * 4 + c * 2 + d % 2];
                int at = (d * 2 + r) * 2 + c;
                CHECK(sd[at] == e && sdp[at] == e && sb[at] == e);
            }
    CHECK(closeF(back, x, 16, 0));
    CHECK(closeF(bs, x, 16, 0));
}

// Half precision convolution and pooling with values that are exact in float16.
static void testFloat16Images(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphConvolution2DOpDescriptor *desc = [MPSGraphConvolution2DOpDescriptor
        descriptorWithStrideInX:1 strideInY:1 dilationRateInX:1 dilationRateInY:1 groups:1
                   paddingStyle:MPSGraphPaddingStyleTF_VALID dataLayout:MPSGraphTensorNamedDataLayoutNCHW
                  weightsLayout:MPSGraphTensorNamedDataLayoutOIHW];
    MPSGraphPooling2DOpDescriptor *pool = [MPSGraphPooling2DOpDescriptor
        descriptorWithKernelWidth:2 kernelHeight:2 strideInX:2 strideInY:2 paddingStyle:MPSGraphPaddingStyleTF_VALID
                       dataLayout:MPSGraphTensorNamedDataLayoutNCHW];
    MPSGraphTensor *X = [graph placeholderWithShape:@[ @1, @1, @4, @4 ] dataType:MPSDataTypeFloat16 name:nil];
    MPSGraphTensor *W = [graph placeholderWithShape:@[ @1, @1, @3, @3 ] dataType:MPSDataTypeFloat16 name:nil];
    MPSGraphTensor *C = [graph convolution2DWithSourceTensor:X weightsTensor:W descriptor:desc name:nil];
    MPSGraphTensor *M = [graph maxPooling2DWithSourceTensor:X descriptor:pool name:nil];
    MPSGraphTensor *A = [graph avgPooling2DWithSourceTensor:X descriptor:pool name:nil];
    _Float16 x[16], w[9], c[4], m[4], a[4];
    for (int i = 0; i < 16; i++)
        x[i] = (_Float16)((i * 7) % 11 - 5);
    for (int i = 0; i < 9; i++)
        w[i] = (_Float16)(i % 3 - 1) * 0.5f16;
    NSDictionary *results = [graph runWithFeeds:@{
            X: [[[MPSGraphTensorData alloc] initWithDevice:g_device data:[NSData dataWithBytes:x length:sizeof(x)]
                                                     shape:@[ @1, @1, @4, @4 ] dataType:MPSDataTypeFloat16] autorelease],
            W: [[[MPSGraphTensorData alloc] initWithDevice:g_device data:[NSData dataWithBytes:w length:sizeof(w)]
                                                     shape:@[ @1, @1, @3, @3 ] dataType:MPSDataTypeFloat16] autorelease] }
                                  targetTensors:@[ C, M, A ] targetOperations:nil];
    CHECK(results != nil);
    if (results == nil)
        return;
    [[results[C] mpsndarray] readBytes:c strideBytes:NULL];
    [[results[M] mpsndarray] readBytes:m strideBytes:NULL];
    [[results[A] mpsndarray] readBytes:a strideBytes:NULL];
    for (int oy = 0; oy < 2; oy++) {
        for (int ox = 0; ox < 2; ox++) {
            float conv = 0, best = -INFINITY, sum = 0;
            for (int ky = 0; ky < 3; ky++)
                for (int kx = 0; kx < 3; kx++)
                    conv += (float)x[(oy + ky) * 4 + ox + kx] * (float)w[ky * 3 + kx];
            for (int ky = 0; ky < 2; ky++)
                for (int kx = 0; kx < 2; kx++) {
                    float v = (float)x[(oy * 2 + ky) * 4 + ox * 2 + kx];
                    best = fmaxf(best, v);
                    sum += v;
                }
            CHECK((float)c[oy * 2 + ox] == conv);
            CHECK((float)m[oy * 2 + ox] == best);
            CHECK((float)a[oy * 2 + ox] == sum / 4);
        }
    }
}

int main(void)
{
    @autoreleasepool {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (device == nil) {
            printf("no Metal device\n");
            return 77;
        }
        g_device = [MPSGraphDevice deviceWithMTLDevice:device];
        testConvolution2D();
        testConvolutionLayouts();
        testConvolution3D();
        testDepthwise();
        test_quirk_depthwise_weights_gradient();
        testPooling();
        testPooling4D();
        testNormalization();
        testPadding();
        testResize();
        testSampleGrid();
        testStencil();
        testSpaceOps();
        testFloat16Images();
    }
    printf("%d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
