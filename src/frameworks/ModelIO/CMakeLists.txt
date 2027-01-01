project(ModelIO)

remove_sdk_framework(ModelIO)

# The USD reader: TinyUSDZ plus the glue that turns a stage into indexed triangle data. It is a library of its own, in the
# way mslc is for Metal, because TinyUSDZ is 64-bit C++ that the 32-bit slices of the framework cannot use. The framework
# loads it when an asset is read from a USD file.
include(${CMAKE_SOURCE_DIR}/src/external/tinyusdz/darling/sources.cmake)

set(DYLIB_INSTALL_NAME "/usr/lib/darling/libmdlusd.dylib")
set(DARLING_LIB_64BIT_ONLY TRUE)
add_darling_library(mdlusd ${TINYUSDZ_C_SOURCES} ${TINYUSDZ_CXX_SOURCES} src/MDLUSDReader.cpp)
set(DARLING_LIB_64BIT_ONLY FALSE)

# In a build of the 32-bit slices only, mdlusd is a skipped placeholder with nothing to install.
get_target_property(mdlusd_skipped mdlusd DARLING_NO_SLICE)
if (NOT mdlusd_skipped)
    install(TARGETS mdlusd DESTINATION libexec/darling/usr/lib/darling)
endif ()

target_include_directories(mdlusd PRIVATE ${TINYUSDZ_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(mdlusd PRIVATE ${TINYUSDZ_DEFINITIONS})
target_compile_options(mdlusd PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${TINYUSDZ_CXX_FORCED_INCLUDE}>")
set_target_properties(mdlusd PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(mdlusd PRIVATE cxx system clang_rt_osx)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "217.43.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ModelIO
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/ModelIO"
    MODULE_MAP "module.modulemap"
)

add_framework(ModelIO
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/ModelIO.m
        src/MDLTextureFilter.m
        src/MDLTextureSampler.m
        src/MDLMaterialProperty.m
        src/MDLScatteringFunction.m
        src/MDLPhysicallyPlausibleScatteringFunction.m
        src/MDLMaterial.m
        src/MDLMaterialPropertyConnection.m
        src/MDLMaterialPropertyNode.m
        src/MDLMaterialPropertyGraph.m
        src/MDLMorphDeformer.m
        src/MDLRelativeAssetResolver.m
        src/MDLPathAssetResolver.m
        src/MDLBundleAssetResolver.m
        src/MDLArchiveAssetResolver.m
        src/_MDLProbeCluster.m
        src/MDLAsset.m
        src/MDLLight.m
        src/MDLPhysicallyPlausibleLight.m
        src/MDLAreaLight.m
        src/MDLPhotometricLight.m
        src/MDLTransformRotateXOp.m
        src/MDLTransformRotateYOp.m
        src/MDLTransformRotateZOp.m
        src/MDLTransformTranslateOp.m
        src/MDLTransformRotateOp.m
        src/MDLTransformScaleOp.m
        src/MDLTransformOrientOp.m
        src/MDLTransformMatrixOp.m
        src/MDLTransformStack.m
        src/MDLLightProbe.m
        src/MDLVolumeGrid.m
        src/MDLSubmeshTopology.m
        src/MDLSubmesh.m
        src/MDLCamera.m
        src/MDLStereoscopicCamera.m
        src/MDLInteractiveCameraController.m
        src/MDLVoxelArray.m
        src/MDLVertexBufferLayout.m
        src/MDLVertexAttribute.m
        src/MDLVertexDescriptor.m
        src/MDLAnimatedValue.m
        src/MDLAnimatedScalarArray.m
        src/MDLAnimatedVector3Array.m
        src/MDLAnimatedQuaternionArray.m
        src/MDLAnimatedScalar.m
        src/MDLAnimatedVector2.m
        src/MDLAnimatedVector3.m
        src/MDLAnimatedVector4.m
        src/MDLAnimatedQuaternion.m
        src/MDLAnimatedMatrix4x4.m
        src/MDLMatrix4x4Array.m
        src/MDLVertexAttributeData.m
        src/MDLMesh.m
        src/MDLSkeleton.m
        src/MDLPackedJointAnimation.m
        src/MDLAnimationBindComponent.m
        src/MDLMemoryMappedData.m
        src/MDLScene.m
        src/MDLTransform.m
        src/_MDL_DarwinHelper__internal.m
        src/MDLSkinDeformer.m
        src/MDLMeshBufferMap.m
        src/MDLMeshBufferZoneDefault.m
        src/MDLMeshBufferData.m
        src/MDLMeshBufferDataAllocator.m
        src/MDLMeshBufferAllocatorDefault.m
        src/MDLObject.m
        src/MDLObjectContainer.m
        src/MDLTexture.m
        src/MDLNoiseTexture.m
        src/MDLURLTexture.m
        src/MDLCheckerboardTexture.m
        src/MDLColorSwatchTexture.m
        src/MDLSkyCubeTexture.m
        src/MDLNormalMapTexture.m

    DEPENDENCIES
        system
        objc
        Foundation
        CoreGraphics
        ImageIO
)
