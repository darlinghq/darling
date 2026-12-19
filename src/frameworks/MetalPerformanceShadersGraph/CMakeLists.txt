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

    DEPENDENCIES
        system
        objc
        Foundation
)

target_include_directories(MetalPerformanceShadersGraph PRIVATE include)
