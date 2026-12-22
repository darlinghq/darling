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

#include <VideoToolbox/VTDecompressionProperties.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/videotoolbox_key_constants.m
const CFStringRef kVTDecodeFrameOptionKey_ContentAnalyzerCropRectangle = CFSTR("ContentAnalyzerCropRectangle");
const CFStringRef kVTDecodeFrameOptionKey_ContentAnalyzerRotation = CFSTR("ContentAnalyzerRotation");
const CFStringRef kVTDecompressionPropertyKey_AllowBitstreamToChangeFrameDimensions = CFSTR("AllowBitstreamToChangeFrameDimensions");
const CFStringRef kVTDecompressionPropertyKey_DecoderProducesRAWOutput = CFSTR("DecoderProducesRAWOutput");
const CFStringRef kVTDecompressionPropertyKey_GeneratePerFrameHDRDisplayMetadata = CFSTR("GeneratePerFrameHDRDisplayMetadata");
const CFStringRef kVTDecompressionPropertyKey_MaximizePowerEfficiency = CFSTR("MaximizePowerEfficiency");
const CFStringRef kVTDecompressionPropertyKey_OnlyTheseFrames = CFSTR("OnlyTheseFrames");
const CFStringRef kVTDecompressionPropertyKey_PixelBufferPoolIsShared = CFSTR("PixelBufferPoolIsShared");
const CFStringRef kVTDecompressionPropertyKey_PixelFormatsWithReducedResolutionSupport = CFSTR("PixelFormatsWithReducedResolutionSupport");
const CFStringRef kVTDecompressionPropertyKey_PixelTransferProperties = CFSTR("PixelTransferProperties");
const CFStringRef kVTDecompressionPropertyKey_PropagatePerFrameHDRDisplayMetadata = CFSTR("PropagatePerFrameHDRDisplayMetadata");
const CFStringRef kVTDecompressionPropertyKey_ReducedCoefficientDecode = CFSTR("ReducedCoefficientDecode");
const CFStringRef kVTDecompressionPropertyKey_ReducedFrameDelivery = CFSTR("ReducedFrameDelivery");
const CFStringRef kVTDecompressionPropertyKey_ReducedResolutionDecode = CFSTR("ReducedResolutionDecode");
const CFStringRef kVTDecompressionPropertyKey_RequestRAWOutput = CFSTR("RequestRAWOutput");
const CFStringRef kVTDecompressionPropertyKey_RequestedMVHEVCVideoLayerIDs = CFSTR("RequestedMVHEVCVideoLayerIDs");
const CFStringRef kVTDecompressionPropertyKey_SuggestedQualityOfServiceTiers = CFSTR("SuggestedQualityOfServiceTiers");
const CFStringRef kVTDecompressionPropertyKey_SupportedPixelFormatsOrderedByPerformance = CFSTR("SupportedPixelFormatsOrderedByPerformance");
const CFStringRef kVTDecompressionPropertyKey_SupportedPixelFormatsOrderedByQuality = CFSTR("SupportedPixelFormatsOrderedByQuality");
const CFStringRef kVTDecompressionPropertyKey_UsingGPURegistryID = CFSTR("UsingMetalRegistryID");
const CFStringRef kVTDecompressionResolutionKey_Height = CFSTR("Height");
const CFStringRef kVTDecompressionResolutionKey_Width = CFSTR("Width");
const CFStringRef kVTVideoDecoderSpecification_PreferredDecoderGPURegistryID = CFSTR("PreferredDecoderGPURegistryID");
const CFStringRef kVTVideoDecoderSpecification_RequiredDecoderGPURegistryID = CFSTR("RequiredDecoderGPURegistryID");
const CFStringRef kVTDecompressionProperty_DeinterlaceMode_VerticalFilter = CFSTR("VerticalFilter");
const CFStringRef kVTDecompressionProperty_FieldMode_BothFields = CFSTR("BothFields");
const CFStringRef kVTDecompressionProperty_FieldMode_BottomFieldOnly = CFSTR("BottomFieldOnly");
const CFStringRef kVTDecompressionProperty_FieldMode_SingleField = CFSTR("SingleField");
const CFStringRef kVTDecompressionProperty_FieldMode_TopFieldOnly = CFSTR("TopFieldOnly");
const CFStringRef kVTDecompressionProperty_OnlyTheseFrames_AllFrames = CFSTR("AllFrames");
const CFStringRef kVTDecompressionProperty_OnlyTheseFrames_IFrames = CFSTR("IFrames");
const CFStringRef kVTDecompressionProperty_OnlyTheseFrames_KeyFrames = CFSTR("KeyFrames");
const CFStringRef kVTDecompressionProperty_OnlyTheseFrames_NonDroppableFrames = CFSTR("NonDroppableFrames");
const CFStringRef kVTDecompressionProperty_TemporalLevelLimit = CFSTR("TemporalLevelLimit");
const CFStringRef kVTRAWProcessingParameterListElement_Description = CFSTR("Description");
const CFStringRef kVTRAWProcessingParameterListElement_Label = CFSTR("Label");
const CFStringRef kVTRAWProcessingParameterListElement_ListElementID = CFSTR("ListElementID");
const CFStringRef kVTRAWProcessingParameterValueType_Boolean = CFSTR("Boolean");
const CFStringRef kVTRAWProcessingParameterValueType_Float = CFSTR("Float");
const CFStringRef kVTRAWProcessingParameterValueType_Integer = CFSTR("Integer");
const CFStringRef kVTRAWProcessingParameterValueType_List = CFSTR("List");
const CFStringRef kVTRAWProcessingParameterValueType_SubGroup = CFSTR("SubGroup");
const CFStringRef kVTRAWProcessingParameter_CameraValue = CFSTR("CameraValue");
const CFStringRef kVTRAWProcessingParameter_CurrentValue = CFSTR("CurrentValue");
const CFStringRef kVTRAWProcessingParameter_Description = CFSTR("Description");
const CFStringRef kVTRAWProcessingParameter_Enabled = CFSTR("Enabled");
const CFStringRef kVTRAWProcessingParameter_InitialValue = CFSTR("InitialValue");
const CFStringRef kVTRAWProcessingParameter_Key = CFSTR("Key");
const CFStringRef kVTRAWProcessingParameter_ListArray = CFSTR("ListArray");
const CFStringRef kVTRAWProcessingParameter_MaximumValue = CFSTR("MaximumValue");
const CFStringRef kVTRAWProcessingParameter_MinimumValue = CFSTR("MinimumValue");
const CFStringRef kVTRAWProcessingParameter_Name = CFSTR("Name");
const CFStringRef kVTRAWProcessingParameter_NeutralValue = CFSTR("NeutralValue");
const CFStringRef kVTRAWProcessingParameter_SubGroup = CFSTR("SubGroup");
const CFStringRef kVTRAWProcessingParameter_ValueType = CFSTR("ValueType");
const CFStringRef kVTRAWProcessingPropertyKey_MetadataForSidecarFile = CFSTR("MetadataForSidecarFile");
const CFStringRef kVTRAWProcessingPropertyKey_MetalDeviceRegistryID = CFSTR("MetalDevice");
const CFStringRef kVTRAWProcessingPropertyKey_OutputColorAttachments = CFSTR("OutputColorAttachments");
VTExtensionPropertiesKey const kVTExtensionProperties_CodecNameKey = CFSTR("MediaExtensionCodecName");
VTExtensionPropertiesKey const kVTExtensionProperties_ContainingBundleNameKey = CFSTR("MediaExtensionContainingBundleName");
VTExtensionPropertiesKey const kVTExtensionProperties_ContainingBundleURLKey = CFSTR("MediaExtensionContainingBundleURL");
VTExtensionPropertiesKey const kVTExtensionProperties_ExtensionURLKey = CFSTR("MediaExtensionURL");

const CFStringRef kVTDecompressionPropertyKey_DeinterlaceMode = CFSTR("DeinterlaceMode");
const CFStringRef kVTDecompressionPropertyKey_FieldMode = CFSTR("FieldMode");
const CFStringRef kVTDecompressionProperty_DeinterlaceMode_Temporal = CFSTR("Temporal");
const CFStringRef kVTDecompressionProperty_FieldMode_DeinterlaceFields = CFSTR("DeinterlaceFields");

const CFStringRef kVTVideoDecoderSpecification_RequireHardwareAcceleratedVideoDecoder = CFSTR("RequireHardwareAcceleratedVideoDecoder");
const CFStringRef kVTVideoDecoderSpecification_EnableHardwareAcceleratedVideoDecoder = CFSTR("EnableHardwareAcceleratedVideoDecoder");
const CFStringRef kVTDecompressionPropertyKey_RealTime = CFSTR("RealTime");
const CFStringRef kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder = CFSTR("UsingHardwareAcceleratedVideoDecoder");
const CFStringRef kVTDecompressionPropertyKey_ThreadCount = CFSTR("ThreadCount");
const CFStringRef kVTDecompressionPropertyKey_NumberOfFramesBeingDecoded = CFSTR("NumberOfFramesBeingDecoded");
const CFStringRef kVTDecompressionPropertyKey_MinOutputPresentationTimeStampOfFramesBeingDecoded = CFSTR("MinOutputPresentationTimeStampOfFramesBeingDecoded");
const CFStringRef kVTDecompressionPropertyKey_MaxOutputPresentationTimeStampOfFramesBeingDecoded = CFSTR("MaxOutputPresentationTimeStampOfFramesBeingDecoded");
const CFStringRef kVTDecompressionPropertyKey_PixelBufferPool = CFSTR("PixelBufferPool");
const CFStringRef kVTDecompressionPropertyKey_OutputPoolRequestedMinimumBufferCount = CFSTR("OutputPoolRequestedMinimumBufferCount");
const CFStringRef kVTDecompressionPropertyKey_ContentHasInterframeDependencies = CFSTR("ContentHasInterframeDependencies");

