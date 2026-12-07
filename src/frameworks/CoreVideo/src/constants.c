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

const CFStringRef kCVPixelBufferIOSurfacePropertiesKey = CFSTR("IOSurfaceProperties");
const CFStringRef kCVPixelBufferOpenGLCompatibilityKey = CFSTR("OpenGLCompatibility");
const CFStringRef kCVPixelBufferPixelFormatTypeKey = CFSTR("PixelFormatType");
const CFStringRef kCVPixelBufferCGBitmapContextCompatibilityKey = CFSTR("CGBitmapContextCompatibility");
const CFStringRef kCVPixelBufferCGImageCompatibilityKey = CFSTR("CGImageCompatibility");
const CFStringRef kCVPixelBufferMetalCompatibilityKey = CFSTR("MetalCompatibility");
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
const CFStringRef kCVPixelBufferIOSurfaceOpenGLTextureCompatibilityKey = CFSTR("IOSurfaceOpenGLTextureCompatibility");
const CFStringRef kCVOpenGLESTextureCacheMaximumTextureAgeKey = CFSTR("MaximumTextureAge");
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
