// SPDX-License-Identifier: GPL-3.0-only
// What VTPixelTransferSession.c and VTCompressionSession.c take from the rest of Darling, so that the file can be compiled on a Mac host with
// the tests of tests/coremedia: the probes for the FFmpeg libraries (the Mac's own are linked) and the names of the
// properties, which Apple's VideoToolbox is not linked for.
#include <CoreFoundation/CoreFoundation.h>
#include <stdbool.h>
#include <stddef.h>

// VTSessions.c asks whether FFmpeg can be loaded; the Mac's libraries are linked.
bool VTFFmpegAvailable(void) { return true; }

int darling_avutil_available(void) { return 1; }
int darling_avutil_available_for(const char *const *names, size_t count) { return 1; }
int darling_swscale_available(void) { return 1; }
int darling_swscale_available_for(const char *const *names, size_t count) { return 1; }

#define NAME(symbol) const CFStringRef symbol = CFSTR(#symbol)
NAME(kVTPixelTransferPropertyKey_DestinationCleanAperture);
NAME(kVTPixelTransferPropertyKey_DestinationColorPrimaries);
NAME(kVTPixelTransferPropertyKey_DestinationPixelAspectRatio);
NAME(kVTPixelTransferPropertyKey_DestinationTransferFunction);
NAME(kVTPixelTransferPropertyKey_DestinationYCbCrMatrix);
NAME(kVTPixelTransferPropertyKey_DownsamplingMode);
NAME(kVTPixelTransferPropertyKey_RealTime);
NAME(kVTPixelTransferPropertyKey_ScalingMode);
NAME(kVTPropertyReadWriteStatusKey);
NAME(kVTPropertyReadWriteStatus_ReadWrite);
NAME(kVTScalingMode_CropSourceToCleanAperture);
NAME(kVTScalingMode_Letterbox);
NAME(kVTScalingMode_Trim);

NAME(kVTCompressionPropertyKey_AverageBitRate);
NAME(kVTCompressionPropertyKey_DataRateLimits);
NAME(kVTCompressionPropertyKey_EncoderID);
NAME(kVTCompressionPropertyKey_ExpectedFrameRate);
NAME(kVTCompressionPropertyKey_PixelTransferProperties);
NAME(kVTCompressionPropertyKey_ProfileLevel);
NAME(kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder);
NAME(kVTCompressionPropertyKey_YCbCrMatrix);
NAME(kVTEncodeFrameOptionKey_ForceKeyFrame);
NAME(kVTH264EntropyMode_CAVLC);
NAME(kVTPropertySupportedValueListKey);
NAME(kVTScalingMode_Normal);
NAME(kVTVideoEncoderList_CodecName);
NAME(kVTVideoEncoderList_CodecType);
NAME(kVTVideoEncoderList_DisplayName);
NAME(kVTVideoEncoderList_EncoderID);
NAME(kVTVideoEncoderList_EncoderName);
NAME(kVTVideoEncoderList_IsHardwareAccelerated);
NAME(kVTVideoEncoderList_PerformanceRating);
NAME(kVTVideoEncoderList_QualityRating);
NAME(kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder);
NAME(kVTVideoEncoderSpecification_EnableLowLatencyRateControl);
NAME(kVTVideoEncoderSpecification_EncoderID);
NAME(kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder);
