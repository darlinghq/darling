/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _VTDECOMPRESSIONPROPERTIES_H_
#define _VTDECOMPRESSIONPROPERTIES_H_

#include <CoreFoundation/CoreFoundation.h>
#include <VideoToolbox/VTBase.h>

VT_EXPORT CFStringRef const kVTVideoDecoderSpecification_RequireHardwareAcceleratedVideoDecoder;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_RealTime;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_DeinterlaceMode;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_FieldMode;
VT_EXPORT CFStringRef const kVTDecompressionProperty_DeinterlaceMode_Temporal;
VT_EXPORT CFStringRef const kVTDecompressionProperty_FieldMode_DeinterlaceFields;
VT_EXPORT CFStringRef const kVTVideoDecoderSpecification_EnableHardwareAcceleratedVideoDecoder;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_ThreadCount;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_NumberOfFramesBeingDecoded;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_MinOutputPresentationTimeStampOfFramesBeingDecoded;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_MaxOutputPresentationTimeStampOfFramesBeingDecoded;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_PixelBufferPool;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_OutputPoolRequestedMinimumBufferCount;
VT_EXPORT CFStringRef const kVTDecompressionPropertyKey_ContentHasInterframeDependencies;
VT_EXPORT const CFStringRef kVTDecodeFrameOptionKey_ContentAnalyzerCropRectangle API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTDecodeFrameOptionKey_ContentAnalyzerRotation API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_AllowBitstreamToChangeFrameDimensions API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_DecoderProducesRAWOutput API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_GeneratePerFrameHDRDisplayMetadata API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_MaximizePowerEfficiency API_AVAILABLE(macos(10.14));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_OnlyTheseFrames API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_PixelBufferPoolIsShared API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_PixelFormatsWithReducedResolutionSupport API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_PixelTransferProperties API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_PropagatePerFrameHDRDisplayMetadata API_AVAILABLE(macos(11.0));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_ReducedCoefficientDecode API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_ReducedFrameDelivery API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_ReducedResolutionDecode API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_RequestRAWOutput API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_RequestedMVHEVCVideoLayerIDs API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_SuggestedQualityOfServiceTiers API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_SupportedPixelFormatsOrderedByPerformance API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_SupportedPixelFormatsOrderedByQuality API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionPropertyKey_UsingGPURegistryID API_AVAILABLE(macos(10.15));
VT_EXPORT const CFStringRef kVTDecompressionResolutionKey_Height API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionResolutionKey_Width API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTVideoDecoderSpecification_PreferredDecoderGPURegistryID API_AVAILABLE(macos(10.13));
VT_EXPORT const CFStringRef kVTVideoDecoderSpecification_RequiredDecoderGPURegistryID API_AVAILABLE(macos(10.13));
VT_EXPORT const CFStringRef kVTDecompressionProperty_DeinterlaceMode_VerticalFilter API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionProperty_FieldMode_BothFields API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionProperty_FieldMode_BottomFieldOnly API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionProperty_FieldMode_SingleField API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionProperty_FieldMode_TopFieldOnly API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionProperty_OnlyTheseFrames_AllFrames API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionProperty_OnlyTheseFrames_IFrames API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionProperty_OnlyTheseFrames_KeyFrames API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionProperty_OnlyTheseFrames_NonDroppableFrames API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTDecompressionProperty_TemporalLevelLimit API_AVAILABLE(macos(10.13));
VT_EXPORT const CFStringRef kVTRAWProcessingParameterListElement_Description API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameterListElement_Label API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameterListElement_ListElementID API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameterValueType_Boolean API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameterValueType_Float API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameterValueType_Integer API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameterValueType_List API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameterValueType_SubGroup API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_CameraValue API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_CurrentValue API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_Description API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_Enabled API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_InitialValue API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_Key API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_ListArray API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_MaximumValue API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_MinimumValue API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_Name API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_NeutralValue API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_SubGroup API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingParameter_ValueType API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingPropertyKey_MetadataForSidecarFile API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTRAWProcessingPropertyKey_MetalDeviceRegistryID API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTRAWProcessingPropertyKey_OutputColorAttachments API_AVAILABLE(macos(15.0));

typedef CFStringRef VTExtensionPropertiesKey;

VT_EXPORT VTExtensionPropertiesKey const kVTExtensionProperties_CodecNameKey API_AVAILABLE(macos(15.0));
VT_EXPORT VTExtensionPropertiesKey const kVTExtensionProperties_ContainingBundleNameKey API_AVAILABLE(macos(15.0));
VT_EXPORT VTExtensionPropertiesKey const kVTExtensionProperties_ContainingBundleURLKey API_AVAILABLE(macos(15.0));
VT_EXPORT VTExtensionPropertiesKey const kVTExtensionProperties_ExtensionIdentifierKey;
VT_EXPORT VTExtensionPropertiesKey const kVTExtensionProperties_ExtensionNameKey;
VT_EXPORT VTExtensionPropertiesKey const kVTExtensionProperties_ExtensionURLKey API_AVAILABLE(macos(15.0));

#endif
