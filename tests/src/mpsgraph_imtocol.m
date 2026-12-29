// Copyright (C) 2026 Lubos Dolezel

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <MetalPerformanceShaders/MetalPerformanceShaders.h>
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static unsigned failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL %d: %s\n", __LINE__, #test); failures++; } } while (0)

static MPSGraphImToColOpDescriptor *descriptor(void)
{
    return [MPSGraphImToColOpDescriptor descriptorWithKernelWidth:2 kernelHeight:2 strideInX:1 strideInY:1
                                                dilationRateInX:1 dilationRateInY:1 paddingLeft:1 paddingRight:0
                                                     paddingTop:0 paddingBottom:0 dataLayout:MPSGraphTensorNamedDataLayoutNCHW];
}

static void testDescriptor(void)
{
    Class cls = NSClassFromString(@"MPSGraphImToColOpDescriptor");
    CHECK(cls != Nil);
    CHECK(class_getSuperclass(cls) == [MPSGraphObject class]);
    CHECK([cls conformsToProtocol:@protocol(NSCopying)]);
    CHECK([cls respondsToSelector:@selector(descriptorWithKernelWidth:kernelHeight:strideInX:strideInY:
                                            dilationRateInX:dilationRateInY:paddingLeft:paddingRight:
                                            paddingTop:paddingBottom:dataLayout:)]);
    CHECK([cls respondsToSelector:@selector(descriptorWithKernelWidth:kernelHeight:strideInX:strideInY:
                                            dilationRateInX:dilationRateInY:dataLayout:)]);
    const SEL selectors[] = {
        @selector(kernelWidth), @selector(setKernelWidth:), @selector(kernelHeight), @selector(setKernelHeight:),
        @selector(strideInX), @selector(setStrideInX:), @selector(strideInY), @selector(setStrideInY:),
        @selector(dilationRateInX), @selector(setDilationRateInX:), @selector(dilationRateInY), @selector(setDilationRateInY:),
        @selector(paddingLeft), @selector(setPaddingLeft:), @selector(paddingRight), @selector(setPaddingRight:),
        @selector(paddingTop), @selector(setPaddingTop:), @selector(paddingBottom), @selector(setPaddingBottom:),
        @selector(dataLayout), @selector(setDataLayout:), @selector(copyWithZone:),
        @selector(setExplicitPaddingWithPaddingLeft:paddingRight:paddingTop:paddingBottom:),
    };
    for (unsigned i = 0; i < sizeof(selectors) / sizeof(selectors[0]); i++)
        CHECK([cls instancesRespondToSelector:selectors[i]]);
    Class graph = NSClassFromString(@"MPSGraph");
    CHECK([graph instancesRespondToSelector:@selector(imToColWithSourceTensor:descriptor:name:)]);
    CHECK([graph instancesRespondToSelector:@selector(colToImWithSourceTensor:outputShape:descriptor:name:)]);

    MPSGraphImToColOpDescriptor *d =
        [MPSGraphImToColOpDescriptor descriptorWithKernelWidth:2 kernelHeight:3 strideInX:4 strideInY:5
                                                dilationRateInX:6 dilationRateInY:7 dataLayout:MPSGraphTensorNamedDataLayoutNHWC];
    CHECK(d != nil);
    CHECK(d.paddingLeft == 0 && d.paddingRight == 0 && d.paddingTop == 0 && d.paddingBottom == 0);
    [d setExplicitPaddingWithPaddingLeft:8 paddingRight:9 paddingTop:10 paddingBottom:11];
    MPSGraphImToColOpDescriptor *copy = [[d copy] autorelease];
    CHECK(copy != d);
    d.kernelWidth = d.kernelHeight = d.strideInX = d.strideInY = d.dilationRateInX = d.dilationRateInY = 1;
    d.dataLayout = MPSGraphTensorNamedDataLayoutNCHW;
    [d setExplicitPaddingWithPaddingLeft:0 paddingRight:0 paddingTop:0 paddingBottom:0];
    CHECK(copy.kernelWidth == 2 && copy.kernelHeight == 3 && copy.strideInX == 4 && copy.strideInY == 5);
    CHECK(copy.dilationRateInX == 6 && copy.dilationRateInY == 7 && copy.dataLayout == MPSGraphTensorNamedDataLayoutNHWC);
    CHECK(copy.paddingLeft == 8 && copy.paddingRight == 9 && copy.paddingTop == 10 && copy.paddingBottom == 11);
}

static void expect(NSDictionary *results, MPSGraphTensor *tensor, MPSShape *shape, const float *expected, size_t count)
{
    MPSGraphTensorData *data = results[tensor];
    CHECK([data.shape isEqualToArray:shape]);
    if (![data.shape isEqualToArray:shape])
        return;
    float actual[12];
    [[data mpsndarray] readBytes:actual strideBytes:NULL];
    CHECK(memcmp(actual, expected, count * sizeof(*expected)) == 0);
}

static void testGraph(id<MTLDevice> device)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSShape *imageShape = @[ @1, @1, @2, @3 ];
    MPSShape *columnShape = @[ @1, @4, @3 ];
    MPSGraphTensor *image = [graph placeholderWithShape:@[ @1, @1, @2, @-1 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphImToColOpDescriptor *d = descriptor();
    MPSGraphTensor *columns = [graph imToColWithSourceTensor:image descriptor:d name:@"columns"];
    MPSGraphTensor *folded = [graph colToImWithSourceTensor:columns outputShape:imageShape descriptor:d name:@"folded"];
    MPSGraphTensor *gradientImage = [graph gradientForPrimaryTensor:columns withTensors:@[ image ] name:nil][image];
    MPSGraphTensor *gradientColumns = [graph gradientForPrimaryTensor:folded withTensors:@[ columns ] name:nil][columns];
    CHECK(([columns.shape isEqualToArray:@[ @1, @4, @-1 ]]));
    CHECK([folded.shape isEqualToArray:imageShape]);
    CHECK(gradientImage != nil && gradientColumns != nil);
    if (gradientImage == nil || gradientColumns == nil)
        return;

    // The operation has already captured its descriptor.
    d.kernelWidth = 99;
    const float pixels[] = { 1, 2, 3, 4, 5, 6 };
    MPSGraphTensorData *feed = [[[MPSGraphTensorData alloc] initWithDevice:[MPSGraphDevice deviceWithMTLDevice:device]
        data:[NSData dataWithBytes:pixels length:sizeof(pixels)] shape:imageShape dataType:MPSDataTypeFloat32] autorelease];
    NSDictionary *results = [graph runWithFeeds:@{ image: feed }
                                  targetTensors:@[ columns, folded, gradientImage, gradientColumns ] targetOperations:nil];
    const float expectedColumns[] = { 0, 1, 2, 1, 2, 3, 0, 4, 5, 4, 5, 6 };
    const float expectedImage[] = { 2, 4, 3, 8, 10, 6 };
    const float expectedImageGradient[] = { 2, 2, 1, 2, 2, 1 };
    const float expectedColumnsGradient[] = { 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1 };
    expect(results, columns, columnShape, expectedColumns, 12);
    expect(results, folded, imageShape, expectedImage, 6);
    expect(results, gradientImage, imageShape, expectedImageGradient, 6);
    expect(results, gradientColumns, columnShape, expectedColumnsGradient, 12);

    MPSGraphTensor *staticColumns = [graph placeholderWithShape:columnShape dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *resolved = [graph colToImWithSourceTensor:staticColumns outputShape:@[ @-1, @-1, @-1, @-1 ]
                                                 descriptor:descriptor() name:nil];
    // The number of blocks does not say how many of them are in a row, so the image lengths stay open.
    CHECK(([resolved.shape isEqualToArray:@[ @1, @1, @-1, @-1 ]]));

    d = descriptor();
    d.kernelWidth = 5;
    MPSGraphTensor *tooWide = [graph imToColWithSourceTensor:image descriptor:d name:nil];
    CHECK(tooWide.dataType == MPSDataTypeFloat32);
    CHECK([graph runWithFeeds:@{ image: feed } targetTensors:@[ tooWide ] targetOperations:nil] == nil);
}

static void testInvalid(void)
{
    MPSGraph *graph = [[MPSGraph new] autorelease];
    MPSGraphTensor *x = [graph placeholderWithShape:@[ @1, @1, @2, @3 ] dataType:MPSDataTypeFloat32 name:nil];
    MPSGraphTensor *rankThree = [graph placeholderWithShape:@[ @1, @2, @3 ] dataType:MPSDataTypeFloat32 name:nil];
    CHECK([graph imToColWithSourceTensor:rankThree descriptor:descriptor() name:nil].dataType == MPSDataTypeInvalid);
    CHECK([graph colToImWithSourceTensor:rankThree outputShape:x.shape descriptor:descriptor() name:nil].dataType ==
          MPSDataTypeInvalid);
    CHECK([graph colToImWithSourceTensor:x outputShape:x.shape descriptor:descriptor() name:nil].dataType ==
          MPSDataTypeInvalid);
    MPSGraphImToColOpDescriptor *d = descriptor();
    d.strideInX = 0;
    CHECK([graph imToColWithSourceTensor:x descriptor:d name:nil].dataType == MPSDataTypeInvalid);
    d = descriptor();
    d.dilationRateInY = 0;
    CHECK([graph imToColWithSourceTensor:x descriptor:d name:nil].dataType == MPSDataTypeInvalid);
    d = descriptor();
    d.kernelWidth = 0;
    CHECK([graph imToColWithSourceTensor:x descriptor:d name:nil].dataType == MPSDataTypeInvalid);
    d.kernelWidth = 5;
    CHECK([graph imToColWithSourceTensor:x descriptor:d name:nil].dataType == MPSDataTypeInvalid);
}

int main(void)
{
    @autoreleasepool {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (device == nil) {
            printf("SKIP: no Metal device\n");
            return 77;
        }
        testDescriptor();
        testGraph(device);
        testInvalid();
        [(id)device release];
    }
    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
