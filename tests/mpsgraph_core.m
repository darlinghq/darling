// Clean-room test for MetalPerformanceShadersGraph core types, descriptors,
// and executable surfaces. Written against public macOS SDK headers.
#import <Foundation/Foundation.h>
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
#import <objc/runtime.h>
#if __LP64__
#import <Metal/Metal.h>
#import <MetalPerformanceShaders/MetalPerformanceShaders.h>
#endif
#include <stdio.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        failures++; \
    } \
} while (0)

@interface _TestMockMTLBuffer : NSObject
{
@private
    NSUInteger _length;
    id _device;
}
- (instancetype)initWithLength:(NSUInteger)length device:(id)device;
- (NSUInteger)length;
- (id)device;
@end

@implementation _TestMockMTLBuffer
- (instancetype)initWithLength:(NSUInteger)length device:(id)device
{
    self = [super init];
    if (self != nil) {
        _length = length;
        _device = [device retain];
    }
    return self;
}
- (void)dealloc
{
    [_device release];
    [super dealloc];
}
- (NSUInteger)length { return _length; }
- (id)device { return [[_device retain] autorelease]; }
@end

@interface _TestMockMatrix : NSObject
{
@private
    NSUInteger _rows;
    NSUInteger _columns;
    MPSDataType _dataType;
}
- (instancetype)initWithRows:(NSUInteger)rows columns:(NSUInteger)columns dataType:(MPSDataType)dataType;
- (NSUInteger)rows;
- (NSUInteger)columns;
- (MPSDataType)dataType;
@end

@implementation _TestMockMatrix
- (instancetype)initWithRows:(NSUInteger)rows columns:(NSUInteger)columns dataType:(MPSDataType)dataType
{
    self = [super init];
    if (self != nil) {
        _rows = rows;
        _columns = columns;
        _dataType = dataType;
    }
    return self;
}
- (NSUInteger)rows { return _rows; }
- (NSUInteger)columns { return _columns; }
- (MPSDataType)dataType { return _dataType; }
@end

@interface _TestMockImage : NSObject
{
@private
    NSUInteger _width;
    NSUInteger _height;
    NSUInteger _featureChannels;
    NSUInteger _featureChannelFormat;
}
- (instancetype)initWithWidth:(NSUInteger)w height:(NSUInteger)h channels:(NSUInteger)c format:(NSUInteger)fmt;
- (NSUInteger)width;
- (NSUInteger)height;
- (NSUInteger)featureChannels;
- (NSUInteger)featureChannelFormat;
@end

@implementation _TestMockImage
- (instancetype)initWithWidth:(NSUInteger)w height:(NSUInteger)h channels:(NSUInteger)c format:(NSUInteger)fmt
{
    self = [super init];
    if (self != nil) {
        _width = w;
        _height = h;
        _featureChannels = c;
        _featureChannelFormat = fmt;
    }
    return self;
}
- (NSUInteger)width { return _width; }
- (NSUInteger)height { return _height; }
- (NSUInteger)featureChannels { return _featureChannels; }
- (NSUInteger)featureChannelFormat { return _featureChannelFormat; }
@end

int main(void)
{
    @autoreleasepool {
        Class cObject = objc_getClass("MPSGraphObject");
        Class cType = objc_getClass("MPSGraphType");
        Class cShapedType = objc_getClass("MPSGraphShapedType");
        Class cDevice = objc_getClass("MPSGraphDevice");
        Class cTensorData = objc_getClass("MPSGraphTensorData");
        Class cCompDesc = objc_getClass("MPSGraphCompilationDescriptor");
        Class cExecDesc = objc_getClass("MPSGraphExecutionDescriptor");
        Class cExeExecDesc = objc_getClass("MPSGraphExecutableExecutionDescriptor");
        Class cExeDesc = objc_getClass("MPSGraphExecutableDescriptor");
        Class cSerDesc = objc_getClass("MPSGraphExecutableSerializationDescriptor");
        Class cExecutable = objc_getClass("MPSGraphExecutable");
        Class cGraph = objc_getClass("MPSGraph");
        Class cTensor = objc_getClass("MPSGraphTensor");
        Class cOperation = objc_getClass("MPSGraphOperation");

        CHECK(cObject != Nil && class_getSuperclass(cObject) == [NSObject class]);
        CHECK(cType != Nil && class_getSuperclass(cType) == cObject);
        CHECK(cShapedType != Nil && class_getSuperclass(cShapedType) == cType);
        CHECK(cDevice != Nil && class_getSuperclass(cDevice) == cObject);
        CHECK(cTensorData != Nil && class_getSuperclass(cTensorData) == cObject);
        CHECK(cCompDesc != Nil && class_getSuperclass(cCompDesc) == cObject);
        CHECK(cExecDesc != Nil && class_getSuperclass(cExecDesc) == cObject);
        CHECK(cExeExecDesc != Nil && class_getSuperclass(cExeExecDesc) == cObject);
        CHECK(cExeDesc != Nil && class_getSuperclass(cExeDesc) == cObject);
        CHECK(cSerDesc != Nil && class_getSuperclass(cSerDesc) == cObject);
        CHECK(cExecutable != Nil && class_getSuperclass(cExecutable) == cObject);
        CHECK(cGraph != Nil && class_getSuperclass(cGraph) == cObject);
        CHECK(cTensor != Nil && class_getSuperclass(cTensor) == cObject);
        CHECK(cOperation != Nil && class_getSuperclass(cOperation) == cObject);

        MPSGraphType *baseType = [[MPSGraphType alloc] init];
        MPSGraphType *baseTypeCopy = [baseType copy];
        CHECK(baseType != nil && baseTypeCopy != nil);
        [baseTypeCopy release];
        [baseType release];

        NSArray<NSNumber *> *shape23 = @[@2, @3];
        NSArray<NSNumber *> *shape24 = @[@2, @4];
        NSArray<NSNumber *> *shape22 = @[@2, @2];
        NSMutableArray<NSNumber *> *mutShape = [NSMutableArray arrayWithArray:shape23];
        MPSGraphShapedType *st1 = [[MPSGraphShapedType alloc] initWithShape:mutShape dataType:MPSDataTypeFloat32];
        [mutShape addObject:@99];
        MPSGraphShapedType *st2 = [[MPSGraphShapedType alloc] initWithShape:shape23 dataType:MPSDataTypeFloat32];
        MPSGraphShapedType *st3 = [[MPSGraphShapedType alloc] initWithShape:shape24 dataType:MPSDataTypeFloat16];
        MPSGraphShapedType *stNilShape = [[MPSGraphShapedType alloc] initWithShape:nil dataType:MPSDataTypeFloat32];
        MPSGraphShapedType *stCopy = [st1 copy];
        CHECK(st1 != nil && [st1.shape isEqualToArray:shape23]);
        CHECK(st1.dataType == MPSDataTypeFloat32);
        CHECK([st1 isEqualTo:st2]);
        CHECK([st1 isEqual:stCopy]);
        CHECK([st1 hash] == [st2 hash]);
        CHECK(![st1 isEqualTo:st3]);
        CHECK(![st1 isEqualTo:stNilShape]);
        CHECK(![st1 isEqual:@"wrong-class"]);
        CHECK(![st1 isEqualTo:nil]);
        [stNilShape release];
        [stCopy release];
        [st3 release];
        [st2 release];
        [st1 release];

        MPSGraphDevice *dev = [MPSGraphDevice deviceWithMTLDevice:nil];
        CHECK(dev != nil);
        CHECK(dev.type == MPSGraphDeviceTypeMetal);
        CHECK(dev.metalDevice == nil);

        const float rawData[4] = { 1.0f, 2.0f, 3.0f, 4.0f };
        NSData *bytes = [NSData dataWithBytes:rawData length:sizeof(rawData)];
        MPSGraphTensorData *td = [[MPSGraphTensorData alloc] initWithDevice:dev
                                                                       data:bytes
                                                                      shape:shape22
                                                                   dataType:MPSDataTypeFloat32];
        CHECK(td != nil);
        CHECK([td.shape isEqualToArray:shape22]);
        CHECK(td.dataType == MPSDataTypeFloat32);
        CHECK(td.device == dev);
#if __LP64__
        // without a Metal device of its own the data goes into an array on the default device
        CHECK([[td mpsndarray] dataType] == MPSDataTypeFloat32);
#endif
        [td release];

#if __LP64__
        // the shape of a tensor lists the dimensions of an array from the slowest to the fastest
        id<MTLDevice> arrayDevice = MTLCreateSystemDefaultDevice();
        MPSNDArray *array = [[MPSNDArray alloc] initWithDevice:arrayDevice
            descriptor:[MPSNDArrayDescriptor descriptorWithDataType:MPSDataTypeFloat32 shape:@[@2, @3, @4]]];
        MPSGraphTensorData *arrayData = [[MPSGraphTensorData alloc] initWithMPSNDArray:array];
        CHECK([arrayData.shape isEqualToArray:(@[@2, @3, @4])]);
        [arrayData release];
        [array release];
        [arrayDevice release];
#endif

        // Validation rejections for MPSGraphTensorData
        NSData *shortBytes = [NSData dataWithBytes:rawData length:8];
        NSArray<NSNumber *> *negShape = @[@(-1), @2];
        NSArray<NSNumber *> *ovfShape = @[@(NSIntegerMax), @(NSIntegerMax)];
        NSData *nilData = nil;
        CHECK([[[MPSGraphTensorData alloc] initWithDevice:dev data:nilData shape:shape22 dataType:MPSDataTypeFloat32] autorelease] == nil);
        CHECK([[[MPSGraphTensorData alloc] initWithDevice:dev data:shortBytes shape:shape22 dataType:MPSDataTypeFloat32] autorelease] == nil);
        CHECK([[[MPSGraphTensorData alloc] initWithDevice:dev data:bytes shape:shape22 dataType:MPSDataTypeInvalid] autorelease] == nil);
        CHECK([[[MPSGraphTensorData alloc] initWithDevice:dev data:bytes shape:negShape dataType:MPSDataTypeFloat32] autorelease] == nil);
        CHECK([[[MPSGraphTensorData alloc] initWithDevice:dev data:bytes shape:ovfShape dataType:MPSDataTypeFloat32] autorelease] == nil);

        _TestMockMTLBuffer *smallBuf = [[_TestMockMTLBuffer alloc] initWithLength:8 device:nil];
        _TestMockMTLBuffer *okBuf = [[_TestMockMTLBuffer alloc] initWithLength:32 device:nil];
        id<MTLBuffer> nilBuffer = nil;
        CHECK([[[MPSGraphTensorData alloc] initWithMTLBuffer:nilBuffer shape:shape22 dataType:MPSDataTypeFloat32] autorelease] == nil);
        CHECK([[[MPSGraphTensorData alloc] initWithMTLBuffer:(id<MTLBuffer>)smallBuf shape:shape22 dataType:MPSDataTypeFloat32] autorelease] == nil);
        CHECK([[[MPSGraphTensorData alloc] initWithMTLBuffer:(id<MTLBuffer>)okBuf shape:shape22 dataType:MPSDataTypeFloat32 rowBytes:6] autorelease] == nil);
        CHECK([[[MPSGraphTensorData alloc] initWithMTLBuffer:(id<MTLBuffer>)okBuf shape:shape22 dataType:MPSDataTypeFloat32 rowBytes:4] autorelease] == nil);
        CHECK([[[MPSGraphTensorData alloc] initWithMTLBuffer:(id<MTLBuffer>)okBuf shape:shape22 dataType:MPSDataTypeFloat32 rowBytes:32] autorelease] == nil);
        MPSGraphTensorData *bufTD = [[MPSGraphTensorData alloc] initWithMTLBuffer:(id<MTLBuffer>)okBuf shape:shape22 dataType:MPSDataTypeFloat32 rowBytes:16];
        CHECK(bufTD != nil && [bufTD.shape isEqualToArray:shape22]);
        [bufTD release];
        [smallBuf release];
        [okBuf release];

        _TestMockMatrix *mat = [[_TestMockMatrix alloc] initWithRows:3 columns:4 dataType:MPSDataTypeFloat16];
        MPSGraphTensorData *matTD = [[MPSGraphTensorData alloc] initWithMPSMatrix:(MPSMatrix *)mat rank:4];
        NSArray<NSNumber *> *matExpected = @[@1, @1, @3, @4];
        CHECK(matTD != nil && [matTD.shape isEqualToArray:matExpected] && matTD.dataType == MPSDataTypeFloat16);
        CHECK([[[MPSGraphTensorData alloc] initWithMPSMatrix:(MPSMatrix *)mat rank:0] autorelease] == nil);
        [matTD release];
        [mat release];

        _TestMockImage *img = [[_TestMockImage alloc] initWithWidth:8 height:6 channels:3 format:1];
        NSArray *imgBatch = @[img];
        MPSGraphTensorData *imgTD = [[MPSGraphTensorData alloc] initWithMPSImageBatch:(MPSImageBatch *)imgBatch];
        NSArray<NSNumber *> *imgExpected = @[@1, @6, @8, @3];
        CHECK(imgTD != nil && [imgTD.shape isEqualToArray:imgExpected] && imgTD.dataType == MPSDataTypeFloat32);
        CHECK([[[MPSGraphTensorData alloc] initWithMPSImageBatch:(MPSImageBatch *)@[]] autorelease] == nil);
        [imgTD release];
        [img release];

        MPSGraphCompilationDescriptor *compDesc = [[MPSGraphCompilationDescriptor alloc] init];
        CHECK(compDesc != nil);
        CHECK(compDesc.optimizationLevel == MPSGraphOptimizationLevel1);
        CHECK(compDesc.waitForCompilationCompletion == NO);
        CHECK(compDesc.optimizationProfile == MPSGraphOptimizationProfilePerformance);
        CHECK(compDesc.reducedPrecisionFastMath == MPSGraphReducedPrecisionFastMathDefault);
        compDesc.optimizationLevel = MPSGraphOptimizationLevel0;
        compDesc.waitForCompilationCompletion = YES;
        dispatch_queue_t q1 = dispatch_queue_create("org.darlinghq.mpsgraph.test1", DISPATCH_QUEUE_SERIAL);
        dispatch_queue_t q2 = dispatch_queue_create("org.darlinghq.mpsgraph.test2", DISPATCH_QUEUE_SERIAL);
        compDesc.dispatchQueue = q1;
        CHECK(compDesc.dispatchQueue == q1);
        compDesc.dispatchQueue = q2;
        CHECK(compDesc.dispatchQueue == q2);
        compDesc.dispatchQueue = NULL;
        CHECK(compDesc.dispatchQueue == NULL);
        compDesc.dispatchQueue = q1;
        dispatch_release(q1);
        dispatch_release(q2);
        [compDesc disableTypeInference];

        __block BOOL compiledCalled = NO;
        compDesc.compilationCompletionHandler = ^(MPSGraphExecutable *exe, NSError *err) {
            (void)exe;
            (void)err;
            compiledCalled = YES;
        };
        MPSGraphCompilationDescriptor *compCopy = [compDesc copy];
        CHECK(compCopy != nil);
        CHECK(compCopy.optimizationLevel == MPSGraphOptimizationLevel0);
        CHECK(compCopy.waitForCompilationCompletion == YES);
        CHECK(compCopy.dispatchQueue == q1);

        MPSGraphExecutionDescriptor *execDesc = [[MPSGraphExecutionDescriptor alloc] init];
        CHECK(execDesc != nil && execDesc.waitUntilCompleted == NO);
        execDesc.waitUntilCompleted = YES;
        execDesc.compilationDescriptor = compCopy;
        CHECK(execDesc.compilationDescriptor.optimizationLevel == MPSGraphOptimizationLevel0);
        MPSGraphExecutionDescriptor *execCopy = [execDesc copy];
        CHECK(execCopy != nil && execCopy.waitUntilCompleted == YES);
        [execCopy release];
        [execDesc release];

        MPSGraphExecutableDescriptor *exeDesc = [[MPSGraphExecutableDescriptor alloc] init];
        CHECK(exeDesc != nil);
        exeDesc.compilerOptions = 3;
        exeDesc.waitForCompilationCompletion = YES;
        exeDesc.preferSynchronousExecution = YES;
        exeDesc.compilationDescriptor = compCopy;
        MPSGraphExecutableDescriptor *exeDescCopy = [exeDesc copy];
        CHECK(exeDescCopy != nil && exeDescCopy.compilerOptions == 3);
        CHECK(exeDescCopy.waitForCompilationCompletion == YES && exeDescCopy.preferSynchronousExecution == YES);
        [exeDescCopy release];
        [exeDesc release];

        MPSGraph *graph = [[MPSGraph alloc] init];
        CHECK(graph != nil && graph.options == MPSGraphOptionsDefault && [graph.placeholderTensors count] == 0);

        MPSGraphExecutable *executable = [graph compileWithDevice:dev
                                                            feeds:@{}
                                                    targetTensors:@[]
                                                 targetOperations:nil
                                            compilationDescriptor:compDesc];
        CHECK(executable != nil && compiledCalled == YES && executable.options == MPSGraphOptionsDefault);

        // Pure query check: getOutputTypesWithDevice must not fire compilationCompletionHandler
        compiledCalled = NO;
        NSArray<MPSGraphShapedType *> *outTypes = [executable getOutputTypesWithDevice:dev
                                                                            inputTypes:@[]
                                                                 compilationDescriptor:compDesc];
        CHECK(outTypes != nil && [outTypes count] == 0 && compiledCalled == NO);

        // Package validation & round-trip
        NSURL *nilPkg = nil;
        NSURL *badHTTP = [NSURL URLWithString:@"https://example.invalid/pkg"];
        NSURL *missingPkg = [NSURL fileURLWithPath:@"/tmp/mpsgraph_nonexistent_pkg_test"];
        CHECK([[[MPSGraphExecutable alloc] initWithMPSGraphPackageAtURL:nilPkg compilationDescriptor:nil] autorelease] == nil);
        CHECK([[[MPSGraphExecutable alloc] initWithMPSGraphPackageAtURL:badHTTP compilationDescriptor:nil] autorelease] == nil);
        CHECK([[[MPSGraphExecutable alloc] initWithMPSGraphPackageAtURL:missingPkg compilationDescriptor:nil] autorelease] == nil);
        CHECK([[[MPSGraphExecutable alloc] initWithCoreMLPackageAtURL:missingPkg compilationDescriptor:nil] autorelease] == nil);

        NSString *tmpPkgPath = [NSTemporaryDirectory() stringByAppendingPathComponent:@"darling_mpsgraph_test.mpsgraphpackage"];
        NSURL *tmpPkgURL = [NSURL fileURLWithPath:tmpPkgPath];
        [[NSFileManager defaultManager] removeItemAtPath:tmpPkgPath error:nil];
        MPSGraphExecutableSerializationDescriptor *serDesc = [[MPSGraphExecutableSerializationDescriptor alloc] init];
        CHECK(serDesc != nil && serDesc.append == NO && serDesc.deploymentPlatform == MPSGraphDeploymentPlatformMacOS);
        serDesc.minimumDeploymentTarget = @"14.0";
        executable.options = MPSGraphOptionsVerbose;
        [executable serializeToMPSGraphPackageAtURL:tmpPkgURL descriptor:serDesc];
        MPSGraphExecutable *loadedExe = [[MPSGraphExecutable alloc] initWithMPSGraphPackageAtURL:tmpPkgURL compilationDescriptor:nil];
        CHECK(loadedExe != nil && loadedExe.options == MPSGraphOptionsVerbose);
        [loadedExe release];
        [serDesc release];
        [[NSFileManager defaultManager] removeItemAtPath:tmpPkgPath error:nil];

        MPSGraphExecutableExecutionDescriptor *exeExecDesc = [[MPSGraphExecutableExecutionDescriptor alloc] init];
        __block BOOL schedCalled = NO;
        __block BOOL compCalled = NO;
        __block BOOL schedGotError = NO;
        __block BOOL compGotError = NO;
        exeExecDesc.scheduledHandler = ^(NSArray<MPSGraphTensorData *> *results, NSError *err) {
            (void)results;
            schedGotError = (err != nil);
            schedCalled = YES;
        };
        exeExecDesc.completionHandler = ^(NSArray<MPSGraphTensorData *> *results, NSError *err) {
            (void)results;
            compGotError = (err != nil);
            compCalled = YES;
        };
        // no command queue of its own
        NSArray<MPSGraphTensorData *> *runResults = [executable runWithMTLCommandQueue:(id<MTLCommandQueue>)nil
                                                                           inputsArray:@[]
                                                                          resultsArray:nil
                                                                   executionDescriptor:exeExecDesc];
#if __LP64__
        // the graph needs no inputs, so it runs on the default device
        CHECK(runResults != nil);
        CHECK(schedCalled == YES && compCalled == YES);
        CHECK(schedGotError == NO && compGotError == NO);
#else
        CHECK(runResults == nil);
        CHECK(schedCalled == YES && compCalled == YES);
        CHECK(schedGotError == YES && compGotError == YES);
#endif
        [exeExecDesc release];

        [graph release];
        [compCopy release];
        [compDesc release];
    }

    if (failures == 0) {
        printf("PASS: mpsgraph_core\n");
    }
    return failures != 0;
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
