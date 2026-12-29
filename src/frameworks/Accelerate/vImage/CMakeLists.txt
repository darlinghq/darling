project(vImage)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "545.0.0")

add_framework(vImage
    FAT
    CURRENT_VERSION
    VERSION "A"
    PARENT "Accelerate"

    SOURCES
        src/vImageAlpha.c
        src/vImage10Bit.c
        src/vImageConvertCore.c
        src/vImageConvolve.c
        src/vImageSepConvolve.c
        src/vImageConverter.c
        src/vImageUtilities.c
        src/vImageLegacy.c
        src/vImageMatrix.c
        src/vImageAlphaBlend.c
        src/vImageResampling.c
        src/vImageScale.c
        src/vImageOps.c
        src/vImagePerspective.c
        src/vImageRotate90.c
        src/vImageDeconvolve.c
        src/vImageMorphology.c
        src/vImageYpCbCr.c
        src/vImageRGBToYpCbCr.c
        src/vImageCVImageFormat.c
        src/vImageCVConverter.c
        src/vImageCVPixelBuffer.c
        src/vImagePNG.c
        src/vImagePacked.c
        src/vImageFlatten.c
        src/vImageHistogram.c
        src/vImageDepth.c
        src/vImageChannels.c
        src/vImageColorSpace.c
        src/vImageLookupTable.c
        src/vImageFloodFill.c
        src/vImagePackedPlanar.c
        src/vImageCurves.c
        src/vImageMultidimensionalTable.c
        src/vImageEncodeVectorOptions.c
        src/vImageVectorHalf.c

    DEPENDENCIES
        system
        CoreFoundation
        CoreGraphics
        CoreVideo
)

target_include_directories(vImage PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../include)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake), without the Core Video conversions, which the vImage of
# PowerPC Macs never had
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	darling_ppc_library(vImage
		SOURCES
			src/vImageAlpha.c
			src/vImage10Bit.c
			src/vImageConvertCore.c
			src/vImageConvolve.c
			src/vImageConverter.c
			src/vImageUtilities.c
			src/vImageLegacy.c
			src/vImageMatrix.c
			src/vImageAlphaBlend.c
			src/vImageResampling.c
			src/vImageScale.c
			src/vImageOps.c
			src/vImagePerspective.c
			src/vImageRotate90.c
			src/vImageMorphology.c
			src/vImageYpCbCr.c
			src/vImageRGBToYpCbCr.c
			src/vImagePNG.c
			src/vImagePacked.c
			src/vImageFlatten.c
			src/vImageHistogram.c
			src/vImageDepth.c
			src/vImageChannels.c
			src/vImageColorSpace.c
			src/vImageLookupTable.c
			src/vImageFloodFill.c
			src/vImagePackedPlanar.c
			src/vImageCurves.c
			src/vImageMultidimensionalTable.c
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/../include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		# GCC fuses a * b + c into one instruction by default; the other slices round each operation
		COMPILE_OPTIONS -ffp-contract=off
		OUTPUT_NAME vImage
		INSTALL_NAME /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vImage.framework/Versions/A/vImage
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system CoreFoundation CoreGraphics
		STATIC_LIBGCC)
	add_dependencies(vImage_ppc cf_ppc_mirror)
	darling_ppc_merge(vImage vImage)
endif ()

InstallSymlink(Accelerate.framework/Versions/A/Frameworks/vImage.framework ${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/vImage.framework)
