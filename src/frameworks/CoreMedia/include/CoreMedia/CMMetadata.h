/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#ifndef _CMMETADATA_H_
#define _CMMETADATA_H_

#include <CoreMedia/CMBase.h>

CM_EXPORT const CFStringRef kCMMetadataBaseDataType_UTF8;
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_AffineTransformF64 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_BMP API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_DimensionsF32 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_ExtendedRasterRectangleValue API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_Float32 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_Float64 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_GIF API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_JPEG API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_JSON API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_PNG API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_PerspectiveTransformF64 API_AVAILABLE(macos(10.15));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_PointF32 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_PolygonF32 API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_PolylineF32 API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_RasterRectangleValue API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_RawData API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_RectF32 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_SInt16 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_SInt32 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_SInt64 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_SInt8 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_UInt16 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_UInt32 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_UInt64 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_UInt8 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataBaseDataType_UTF16 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataDataType_QuickTimeMetadataDirection API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataDataType_QuickTimeMetadataLocation_ISO6709 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataDataType_QuickTimeMetadataMilliLux API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMMetadataDataType_QuickTimeMetadataUUID API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataDirection_Facing API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataDisplayMaskRectangleMono API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataDisplayMaskRectangleStereoLeft API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataDisplayMaskRectangleStereoRight API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataLivePhotoStillImageTransform API_AVAILABLE(macos(10.15));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataLivePhotoStillImageTransformReferenceDimensions API_AVAILABLE(macos(10.15.1));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataLocation_ISO6709 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataPreferredAffineTransform API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataPresentationImmersiveMedia API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataSceneIlluminance API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataSegmentIdentifier API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataSpatialAudioMix API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMMetadataIdentifier_QuickTimeMetadataVideoOrientation API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMMetadataKeySpace_HLSDateRange API_AVAILABLE(macos(10.11.3));
CM_EXPORT const CFStringRef kCMMetadataKeySpace_ID3 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataKeySpace_ISOUserData API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataKeySpace_Icy API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataKeySpace_QuickTimeMetadata API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataKeySpace_QuickTimeUserData API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataKeySpace_iTunes API_AVAILABLE(macos(10.10));

#endif
