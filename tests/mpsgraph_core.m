// Clean-room test for MetalPerformanceShadersGraph core types, descriptors,
// and executable surfaces. Written against public macOS SDK headers.
#import <Foundation/Foundation.h>
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
#import <objc/runtime.h>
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
        MPSGraphShapedType *st1 = [[MPSGraphShapedType alloc] initWithShape:shape23 dataType:MPSDataTypeFloat32];
        MPSGraphShapedType *st2 = [[MPSGraphShapedType alloc] initWithShape:shape23 dataType:MPSDataTypeFloat32];
        MPSGraphShapedType *st3 = [[MPSGraphShapedType alloc] initWithShape:shape24 dataType:MPSDataTypeFloat16];
        MPSGraphShapedType *stCopy = [st1 copy];
        CHECK(st1 != nil && [st1.shape isEqualToArray:shape23]);
        CHECK(st1.dataType == MPSDataTypeFloat32);
        CHECK([st1 isEqualTo:st2]);
        CHECK([st1 isEqual:stCopy]);
        CHECK([st1 hash] == [st2 hash]);
        CHECK(![st1 isEqualTo:st3]);
        CHECK(![st1 isEqualTo:nil]);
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
        CHECK([td mpsndarray] == nil);
        [td release];

        MPSGraphCompilationDescriptor *compDesc = [[MPSGraphCompilationDescriptor alloc] init];
        CHECK(compDesc != nil);
        CHECK(compDesc.optimizationLevel == MPSGraphOptimizationLevel1);
        CHECK(compDesc.waitForCompilationCompletion == NO);
        CHECK(compDesc.optimizationProfile == MPSGraphOptimizationProfilePerformance);
        CHECK(compDesc.reducedPrecisionFastMath == MPSGraphReducedPrecisionFastMathDefault);
        compDesc.optimizationLevel = MPSGraphOptimizationLevel0;
        compDesc.waitForCompilationCompletion = YES;
        dispatch_queue_t q = dispatch_queue_create("org.darlinghq.mpsgraph.test", DISPATCH_QUEUE_SERIAL);
        compDesc.dispatchQueue = q;
        CHECK(compDesc.dispatchQueue == q);
        dispatch_release(q);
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
        CHECK(compCopy.dispatchQueue == q);

        MPSGraphExecutionDescriptor *execDesc = [[MPSGraphExecutionDescriptor alloc] init];
        CHECK(execDesc != nil);
        CHECK(execDesc.waitUntilCompleted == NO);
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
        CHECK(exeDescCopy != nil);
        CHECK(exeDescCopy.compilerOptions == 3);
        CHECK(exeDescCopy.waitForCompilationCompletion == YES);
        CHECK(exeDescCopy.preferSynchronousExecution == YES);
        [exeDescCopy release];
        [exeDesc release];

        MPSGraphExecutableSerializationDescriptor *serDesc = [[MPSGraphExecutableSerializationDescriptor alloc] init];
        CHECK(serDesc != nil);
        CHECK(serDesc.append == NO);
        CHECK(serDesc.deploymentPlatform == MPSGraphDeploymentPlatformMacOS);
        serDesc.append = YES;
        serDesc.minimumDeploymentTarget = @"14.0";
        CHECK([serDesc.minimumDeploymentTarget isEqualToString:@"14.0"]);
        [serDesc release];

        MPSGraph *graph = [[MPSGraph alloc] init];
        CHECK(graph != nil);
        CHECK(graph.options == MPSGraphOptionsDefault);
        CHECK([graph.placeholderTensors count] == 0);

        MPSGraphExecutable *executable = [graph compileWithDevice:dev
                                                            feeds:@{}
                                                    targetTensors:@[]
                                                 targetOperations:nil
                                            compilationDescriptor:compDesc];
        CHECK(executable != nil);
        CHECK(compiledCalled == YES);
        CHECK(executable.options == MPSGraphOptionsDefault);

        MPSGraphExecutableExecutionDescriptor *exeExecDesc = [[MPSGraphExecutableExecutionDescriptor alloc] init];
        __block BOOL schedCalled = NO;
        __block BOOL compCalled = NO;
        exeExecDesc.scheduledHandler = ^(NSArray<MPSGraphTensorData *> *results, NSError *err) {
            (void)results;
            (void)err;
            schedCalled = YES;
        };
        exeExecDesc.completionHandler = ^(NSArray<MPSGraphTensorData *> *results, NSError *err) {
            (void)results;
            (void)err;
            compCalled = YES;
        };
        id dummyQueue = [[NSObject alloc] init];
        NSArray<MPSGraphTensorData *> *runResults = [executable runWithMTLCommandQueue:(id<MTLCommandQueue>)dummyQueue
                                                                           inputsArray:@[]
                                                                          resultsArray:nil
                                                                   executionDescriptor:exeExecDesc];
        CHECK(runResults != nil && [runResults count] == 0);
        CHECK(schedCalled == YES && compCalled == YES);
        [dummyQueue release];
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
