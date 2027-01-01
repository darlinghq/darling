// SPDX-License-Identifier: GPL-3.0-only
// What VTPixelTransferSession.c takes from the rest of Darling, so that the file can be compiled on a Mac host with
// the tests of tests/coremedia: the probes for the FFmpeg libraries (the Mac's own are linked) and the names of the
// properties, which Apple's VideoToolbox is not linked for.
#include <CoreFoundation/CoreFoundation.h>
#include <stddef.h>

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
