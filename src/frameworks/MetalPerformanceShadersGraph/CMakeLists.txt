project(MetalPerformanceShadersGraph)

remove_sdk_framework(MetalPerformanceShadersGraph)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MetalPerformanceShadersGraph
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/MetalPerformanceShadersGraph"
)

add_framework(MetalPerformanceShadersGraph
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/MPSGraphCore.m
        src/MPSGraphTensorData.m
        src/MPSGraph.m
        src/MPSGraphExecutableDescriptors.m
        src/MPSGraphExecutable.m
        src/MPSGraphKernelSupport.m
        src/MPSGraphRunner.m
        src/MPSGraphElementwise.m
        src/MPSGraphMemoryOps.m
        src/MPSGraphArithmeticOps.m
        src/MPSGraphReductionOps.m
        src/MPSGraphMatrixMultiplicationOps.m
        src/MPSGraphTensorShapeOps.m
        src/MPSGraphMSL.c
        src/MPSGraphArithmeticMSL.c
        src/MPSGraphReductionMSL.c
        src/MPSGraphMatrixMultiplicationMSL.c
        src/MPSGraphControlFlowOps.m
        src/MPSGraphCallOps.m
        src/MPSGraphFourierTransformOps.m
        src/MPSGraphRNNOps.m
        src/MPSGraphSparseOps.m
        src/MPSGraphFlowMSL.c
        src/MPSGraphPackage.m
        src/MPSGraphConvolutionOps.m
        src/MPSGraphPoolingOps.m
        src/MPSGraphNormalizationOps.m
        src/MPSGraphSpatialOps.m
        src/MPSGraphConvolutionMSL.c
        src/MPSGraphPoolingMSL.c
        src/MPSGraphNormalizationMSL.c
        src/MPSGraphSpatialMSL.c
        src/MPSGraphImToColOps.m
        src/MPSGraphImToColMSL.c
        src/MPSGraphImToColMSL.h
        include/MetalPerformanceShadersGraph/MPSGraphImToColOps.h
        src/MPSGraphIndexOps.m
        src/MPSGraphRandomOps.m
        src/MPSGraphQuantizationOps.m
        src/MPSGraphIndexMSL.c
        src/MPSGraphRandomMSL.c
        src/MPSGraphActivationOps.m
        src/MPSGraphActivationMSL.c
        src/MPSGraphLossOps.m
        src/MPSGraphOptimizerOps.m
        src/MPSGraphAutomaticDifferentiation.m

    DEPENDENCIES
        system
        objc
        Foundation
        Metal
        MetalPerformanceShaders
)

target_include_directories(MetalPerformanceShadersGraph PRIVATE include)
