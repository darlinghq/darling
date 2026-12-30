#include <CoreFoundation/CoreFoundation.h>

const CFStringRef kCVImageBufferPixelAspectRatioKey = CFSTR("CVPixelAspectRatio");
const CFStringRef kCVImageBufferGammaLevelKey = CFSTR("CVImageBufferGammaLevel");
const CFStringRef kCVImageBufferYCbCrMatrixKey = CFSTR("CVImageBufferYCbCrMatrix");
const CFStringRef kCVImageBufferColorPrimariesKey = CFSTR("CVImageBufferColorPrimaries");
const CFStringRef kCVImageBufferTransferFunctionKey = CFSTR("CVImageBufferTransferFunction");
const CFStringRef kCVImageBufferAmbientViewingEnvironmentKey = CFSTR("AmbientViewingEnvironment");
const CFStringRef kCVImageBufferChromaLocationBottomFieldKey = CFSTR("CVImageBufferChromaLocationBottomField");
const CFStringRef kCVImageBufferChromaLocationTopFieldKey = CFSTR("CVImageBufferChromaLocationTopField");

const CFStringRef kCVImageBufferPixelAspectRatioHorizontalSpacingKey = CFSTR("HorizontalSpacing");
const CFStringRef kCVImageBufferPixelAspectRatioVerticalSpacingKey = CFSTR("VerticalSpacing");

const CFStringRef kCVImageBufferYCbCrMatrix_ITU_R_709_2 = CFSTR("ITU_R_709_2");
const CFStringRef kCVImageBufferYCbCrMatrix_ITU_R_601_4 = CFSTR("ITU_R_601_4");
const CFStringRef kCVImageBufferYCbCrMatrix_SMPTE_240M_1995 = CFSTR("SMPTE_240M_1995");

const CFStringRef kCVImageBufferColorPrimaries_ITU_R_709_2 = CFSTR("ITU_R_709_2");
const CFStringRef kCVImageBufferColorPrimaries_EBU_3213 = CFSTR("EBU_3213");
const CFStringRef kCVImageBufferColorPrimaries_SMPTE_C = CFSTR("SMPTE_C");

const CFStringRef kCVImageBufferTransferFunction_ITU_R_709_2 = CFSTR("ITU_R_709_2");
const CFStringRef kCVImageBufferTransferFunction_SMPTE_240M_1995 = CFSTR("SMPTE_240M_1995");
const CFStringRef kCVImageBufferTransferFunction_UseGamma = CFSTR("UseGamma");

const CFStringRef kCVImageBufferChromaLocation_Left = CFSTR("Left");
const CFStringRef kCVImageBufferChromaLocation_Bottom = CFSTR("Bottom");
const CFStringRef kCVImageBufferChromaLocation_BottomLeft = CFSTR("BottomLeft");
const CFStringRef kCVImageBufferChromaLocation_Center = CFSTR("Center");
const CFStringRef kCVImageBufferChromaLocation_DV420 = CFSTR("DV 4:2:0");
const CFStringRef kCVImageBufferChromaLocation_Top = CFSTR("Top");
const CFStringRef kCVImageBufferChromaLocation_TopLeft = CFSTR("TopLeft");

const CFStringRef kCVImageBufferCGColorSpaceKey = CFSTR("CGColorSpace");

const CFStringRef kCVImageBufferColorPrimaries_ITU_R_2020 = CFSTR("ITU_R_2020");
const CFStringRef kCVImageBufferColorPrimaries_P3_D65 = CFSTR("P3_D65");
const CFStringRef kCVImageBufferColorPrimaries_DCI_P3 = CFSTR("DCI_P3");
const CFStringRef kCVImageBufferColorPrimaries_P22 = CFSTR("P22");
const CFStringRef kCVImageBufferYCbCrMatrix_ITU_R_2020 = CFSTR("ITU_R_2020");

const CFStringRef kCVImageBufferTransferFunction_ITU_R_2020 = CFSTR("ITU_R_2020");
const CFStringRef kCVImageBufferTransferFunction_ITU_R_2100_HLG = CFSTR("ITU_R_2100_HLG");
const CFStringRef kCVImageBufferTransferFunction_Linear = CFSTR("Linear");
const CFStringRef kCVImageBufferTransferFunction_SMPTE_ST_2084_PQ = CFSTR("SMPTE_ST_2084_PQ");
const CFStringRef kCVImageBufferTransferFunction_SMPTE_ST_428_1 = CFSTR("SMPTE_ST_428_1");
const CFStringRef kCVImageBufferTransferFunction_SMPTE_C = CFSTR("SMPTE_C");
// Values observed on macOS 26 by printing the public constants (rung 4).
const CFStringRef kCVImageBufferTransferFunction_sRGB = CFSTR("IEC_sRGB");
const CFStringRef kCVBufferPropagatedAttachmentsKey = CFSTR("PropagatedAttachments");
const CFStringRef kCVImageBufferContentLightLevelInfoKey = CFSTR("ContentLightLevelInfo");
const CFStringRef kCVImageBufferMasteringDisplayColorVolumeKey = CFSTR("MasteringDisplayColorVolume");
const CFStringRef kCVPixelBufferPoolAllocationThresholdKey = CFSTR("BufferPoolAllocationThreshold");

const CFStringRef kCVPixelBufferOpenGLCompatibilityKey = CFSTR("OpenGLCompatibility");
const CFStringRef kCVPixelBufferPixelFormatTypeKey = CFSTR("PixelFormatType");
const CFStringRef kCVPixelBufferCGBitmapContextCompatibilityKey = CFSTR("CGBitmapContextCompatibility");
const CFStringRef kCVPixelBufferCGImageCompatibilityKey = CFSTR("CGImageCompatibility");
#if !defined(__ppc__)
const CFStringRef kCVPixelBufferIOSurfacePropertiesKey = CFSTR("IOSurfaceProperties");
const CFStringRef kCVPixelBufferMetalCompatibilityKey = CFSTR("MetalCompatibility");
#endif
const CFStringRef kCVPixelBufferBytesPerRowAlignmentKey = CFSTR("BytesPerRowAlignment");
// The attribute that names the alignment of the planes of a planar buffer. The value of the string follows the
// neighbouring alignment key (inference: the public header documents only the constant's name); the attribute is
// accepted in pixel buffer attributes and does not change how the planes are laid out.
const CFStringRef kCVPixelBufferPlaneAlignmentKey = CFSTR("PlaneAlignment");
const CFStringRef kCVPixelBufferHeightKey = CFSTR("Height");
const CFStringRef kCVPixelBufferWidthKey = CFSTR("Width");
const CFStringRef kCVPixelBufferExtendedPixelsRightKey = CFSTR("ExtendedPixelsRight");
const CFStringRef kCVPixelBufferExtendedPixelsBottomKey = CFSTR("ExtendedPixelsBottom");
const CFStringRef kCVPixelFormatComponentRange = CFSTR("ComponentRange");
const CFStringRef kCVPixelFormatComponentRange_VideoRange = CFSTR("VideoRange");
const CFStringRef kCVPixelFormatComponentRange_FullRange = CFSTR("FullRange");
const CFStringRef kCVPixelFormatComponentRange_WideRange = CFSTR("WideRange");
#if !defined(__ppc__)
const CFStringRef kCVPixelBufferIOSurfaceOpenGLTextureCompatibilityKey = CFSTR("IOSurfaceOpenGLTextureCompatibility");
const CFStringRef kCVOpenGLESTextureCacheMaximumTextureAgeKey = CFSTR("MaximumTextureAge");
#endif
const CFStringRef kCVPixelBufferPoolMaximumBufferAgeKey = CFSTR("MaximumBufferAge");
const CFStringRef kCVPixelBufferPoolMinimumBufferCountKey = CFSTR("MinimumBufferCount");

const CFStringRef kCVImageBufferCleanApertureKey = CFSTR("CVCleanAperture");
const CFStringRef kCVImageBufferCleanApertureWidthKey = CFSTR("Width");
const CFStringRef kCVImageBufferCleanApertureHeightKey = CFSTR("Height");
const CFStringRef kCVImageBufferCleanApertureHorizontalOffsetKey = CFSTR("HorizontalOffset");
const CFStringRef kCVImageBufferCleanApertureVerticalOffsetKey = CFSTR("VerticalOffset");

const CFStringRef kCVImageBufferDisplayDimensionsKey = CFSTR("CVDisplayDimensions");
const CFStringRef kCVImageBufferDisplayWidthKey = CFSTR("Width");
const CFStringRef kCVImageBufferDisplayHeightKey = CFSTR("Height");

// Values printed from the constants of macOS's own CoreVideo; names from the public SDK headers.

// CVBuffer.h
const CFStringRef kCVBufferMovieTimeKey = CFSTR("QTMovieTime");
const CFStringRef kCVBufferNonPropagatedAttachmentsKey = CFSTR("NonPropagatedAttachments");
const CFStringRef kCVBufferTimeScaleKey = CFSTR("TimeScale");
const CFStringRef kCVBufferTimeValueKey = CFSTR("TimeValue");

// CVImageBuffer.h
const CFStringRef kCVImageBufferAlphaChannelIsOpaque = CFSTR("AlphaChannelIsOpaque");
const CFStringRef kCVImageBufferAlphaChannelModeKey = CFSTR("AlphaChannelMode");
const CFStringRef kCVImageBufferAlphaChannelMode_PremultipliedAlpha = CFSTR("PremultipliedAlpha");
const CFStringRef kCVImageBufferAlphaChannelMode_StraightAlpha = CFSTR("StraightAlpha");
const CFStringRef kCVImageBufferChromaSubsamplingKey = CFSTR("CVImageBufferChromaSubsampling");
const CFStringRef kCVImageBufferChromaSubsampling_420 = CFSTR("4:2:0");
const CFStringRef kCVImageBufferChromaSubsampling_422 = CFSTR("4:2:2");
const CFStringRef kCVImageBufferFieldCountKey = CFSTR("CVFieldCount");
const CFStringRef kCVImageBufferFieldDetailKey = CFSTR("CVFieldDetail");
const CFStringRef kCVImageBufferFieldDetailSpatialFirstLineEarly = CFSTR("SpatialFirstLineEarly");
const CFStringRef kCVImageBufferFieldDetailSpatialFirstLineLate = CFSTR("SpatialFirstLineLate");
const CFStringRef kCVImageBufferFieldDetailTemporalBottomFirst = CFSTR("TemporalBottomFirst");
const CFStringRef kCVImageBufferFieldDetailTemporalTopFirst = CFSTR("TemporalTopFirst");
const CFStringRef kCVImageBufferICCProfileKey = CFSTR("CVImageBufferICCProfile");
const CFStringRef kCVImageBufferLogTransferFunctionKey = CFSTR("LogTransferFunction");
const CFStringRef kCVImageBufferPreferredCleanApertureKey = CFSTR("CVPreferredCleanAperture");
const CFStringRef kCVImageBufferRegionOfInterestKey = CFSTR("RegionOfInterest");
const CFStringRef kCVImageBufferYCbCrMatrix_DCI_P3 = CFSTR("DCI_P3");
const CFStringRef kCVImageBufferYCbCrMatrix_P3_D65 = CFSTR("P3_D65");
const CFStringRef kCVImageBufferHorizontalDisparityAdjustmentKey = CFSTR("HorizontalDisparityAdjustment");
// GUESS: the two strings.
const CFStringRef kCVImageBufferDisplayMaskRectangleStereoLeftKey = CFSTR("DisplayMaskRectangleStereoLeft");
const CFStringRef kCVImageBufferDisplayMaskRectangleStereoRightKey = CFSTR("DisplayMaskRectangleStereoRight");

// CVPixelBuffer.h
const CFStringRef kCVPixelBufferExtendedPixelsLeftKey = CFSTR("ExtendedPixelsLeft");
const CFStringRef kCVPixelBufferExtendedPixelsTopKey = CFSTR("ExtendedPixelsTop");
#if !defined(__ppc__)
const CFStringRef kCVPixelBufferIOSurfacePurgeableKey = CFSTR("IOSurfacePurgeable");
#endif
const CFStringRef kCVPixelBufferMemoryAllocatorKey = CFSTR("MemoryAllocator");
const CFStringRef kCVPixelBufferProResRAWKey_BlackLevel = CFSTR("ProResRAW_BlackLevel");
const CFStringRef kCVPixelBufferProResRAWKey_ColorMatrix = CFSTR("ProResRAW_ColorMatrix");
const CFStringRef kCVPixelBufferProResRAWKey_GainFactor = CFSTR("ProResRAW_GainFactor");
const CFStringRef kCVPixelBufferProResRAWKey_MetadataExtension = CFSTR("ProResRAW_MetadataExtension");
const CFStringRef kCVPixelBufferProResRAWKey_RecommendedCrop = CFSTR("ProResRAW_RecommendedCrop");
const CFStringRef kCVPixelBufferProResRAWKey_SenselSitingOffsets = CFSTR("ProResRAW_SenselSitingOffsets");
const CFStringRef kCVPixelBufferProResRAWKey_WhiteBalanceBlueFactor = CFSTR("ProResRAW_WhiteBalanceBlueFactor");
const CFStringRef kCVPixelBufferProResRAWKey_WhiteBalanceCCT = CFSTR("ProResRAW_WhiteBalanceCCT");
const CFStringRef kCVPixelBufferProResRAWKey_WhiteBalanceRedFactor = CFSTR("ProResRAW_WhiteBalanceRedFactor");
const CFStringRef kCVPixelBufferProResRAWKey_WhiteLevel = CFSTR("ProResRAW_WhiteLevel");
const CFStringRef kCVPixelBufferVersatileBayerKey_BayerPattern = CFSTR("ProResRAW_BayerPattern");

// CVPixelBufferIOSurface.h
#if !defined(__ppc__)
const CFStringRef kCVPixelBufferIOSurfaceCoreAnimationCompatibilityKey = CFSTR("IOSurfaceCoreAnimationCompatibility");
#endif

// CVPixelFormatDescription.h
const CFStringRef kCVPixelFormatBitsPerBlock = CFSTR("BitsPerBlock");
const CFStringRef kCVPixelFormatBitsPerComponent = CFSTR("BitsPerComponent");
const CFStringRef kCVPixelFormatBlackBlock = CFSTR("BlackBlock");
const CFStringRef kCVPixelFormatBlockHeight = CFSTR("BlockHeight");
const CFStringRef kCVPixelFormatBlockHorizontalAlignment = CFSTR("BlockHorizontalAlignment");
const CFStringRef kCVPixelFormatBlockVerticalAlignment = CFSTR("BlockVerticalAlignment");
const CFStringRef kCVPixelFormatBlockWidth = CFSTR("BlockWidth");
const CFStringRef kCVPixelFormatCGBitmapContextCompatibility = CFSTR("CGBitmapContextCompatibility");
const CFStringRef kCVPixelFormatCGBitmapInfo = CFSTR("CGBitmapInfo");
const CFStringRef kCVPixelFormatCGImageCompatibility = CFSTR("CGImageCompatibility");
const CFStringRef kCVPixelFormatCodecType = CFSTR("CodecType");
const CFStringRef kCVPixelFormatConstant = CFSTR("PixelFormat");
const CFStringRef kCVPixelFormatContainsAlpha = CFSTR("ContainsAlpha");
const CFStringRef kCVPixelFormatContainsGrayscale = CFSTR("ContainsGrayscale");
const CFStringRef kCVPixelFormatContainsRGB = CFSTR("ContainsRGB");
const CFStringRef kCVPixelFormatContainsSenselArray = CFSTR("ContainsSenselArray");
const CFStringRef kCVPixelFormatContainsYCbCr = CFSTR("ContainsYCbCr");
const CFStringRef kCVPixelFormatFillExtendedPixelsCallback = CFSTR("FillExtendedPixelsCallback");
const CFStringRef kCVPixelFormatFourCC = CFSTR("FourCC");
const CFStringRef kCVPixelFormatHorizontalSubsampling = CFSTR("HorizontalSubsampling");
const CFStringRef kCVPixelFormatName = CFSTR("Name");
const CFStringRef kCVPixelFormatOpenGLCompatibility = CFSTR("OpenGLCompatibility");
#if !defined(__ppc__)
const CFStringRef kCVPixelFormatOpenGLESCompatibility = CFSTR("OpenGLESCompatibility");
#endif
const CFStringRef kCVPixelFormatOpenGLFormat = CFSTR("OpenGLFormat");
const CFStringRef kCVPixelFormatOpenGLInternalFormat = CFSTR("OpenGLInternalFormat");
const CFStringRef kCVPixelFormatOpenGLType = CFSTR("OpenGLType");
const CFStringRef kCVPixelFormatPlanes = CFSTR("Planes");
const CFStringRef kCVPixelFormatQDCompatibility = CFSTR("QDCompatibility");
const CFStringRef kCVPixelFormatVerticalSubsampling = CFSTR("VerticalSubsampling");

// Private pixel-buffer pool scan option keys. GUESS: self-named CFStrings, not
// observed on macOS; nothing in Darling reads them yet.
const CFStringRef kCVPixelBufferPoolScanFreeIOSurfaces = CFSTR("CVPixelBufferPoolScanFreeIOSurfaces");
const CFStringRef kCVPixelBufferPoolScanUsedIOSurfaces = CFSTR("CVPixelBufferPoolScanUsedIOSurfaces");
