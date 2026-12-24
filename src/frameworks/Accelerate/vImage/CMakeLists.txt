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

    DEPENDENCIES
        system
        CoreFoundation
        CoreGraphics
        CoreVideo
)

target_include_directories(vImage PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../include)

InstallSymlink(Accelerate.framework/Versions/A/Frameworks/vImage.framework ${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/vImage.framework)
