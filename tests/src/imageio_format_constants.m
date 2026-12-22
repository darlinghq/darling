// CFLAGS: -framework Foundation -framework ImageIO
// Copyright (C) 2026 Darling developers
//
// ImageIO string constants: the strings are the ones Apple's library holds.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

#define CF_ROW(constant, expected) #constant, &constant, CFSTR(expected)

static const struct {
	const char *name;
	const CFStringRef *constant;
	CFStringRef expected;
} cfRows[] = {
	{CF_ROW(kCGImagePropertyPNGChromaticities, "Chromaticities")},
	{CF_ROW(kCGImagePropertyPNGComment, "Comment")},
	{CF_ROW(kCGImagePropertyPNGCopyright, "Copyright")},
	{CF_ROW(kCGImagePropertyPNGCreationTime, "Creation Time")},
	{CF_ROW(kCGImagePropertyPNGDisclaimer, "Disclaimer")},
	{CF_ROW(kCGImagePropertyPNGInterlaceType, "InterlaceType")},
	{CF_ROW(kCGImagePropertyPNGModificationTime, "ModificationTime")},
	{CF_ROW(kCGImagePropertyPNGPixelsAspectRatio, "PixelAspectRatio")},
	{CF_ROW(kCGImagePropertyPNGSoftware, "Software")},
	{CF_ROW(kCGImagePropertyPNGSource, "Source")},
	{CF_ROW(kCGImagePropertyPNGTitle, "Title")},
	{CF_ROW(kCGImagePropertyPNGTransparency, "kCGImagePropertyPNGTransparency")},
	{CF_ROW(kCGImagePropertyPNGWarning, "Warning")},
	{CF_ROW(kCGImagePropertyPNGsRGBIntent, "sRGBIntent")},
	{CF_ROW(kCGImagePropertyTIFFHostComputer, "HostComputer")},
	{CF_ROW(kCGImagePropertyTIFFMake, "Make")},
	{CF_ROW(kCGImagePropertyTIFFModel, "Model")},
	{CF_ROW(kCGImagePropertyTIFFPhotometricInterpretation, "PhotometricInterpretation")},
	{CF_ROW(kCGImagePropertyTIFFPrimaryChromaticities, "PrimaryChromaticities")},
	{CF_ROW(kCGImagePropertyTIFFSoftware, "Software")},
	{CF_ROW(kCGImagePropertyTIFFTileLength, "TileLength")},
	{CF_ROW(kCGImagePropertyTIFFTileWidth, "TileWidth")},
	{CF_ROW(kCGImagePropertyTIFFTransferFunction, "TransferFunction")},
	{CF_ROW(kCGImagePropertyTIFFWhitePoint, "WhitePoint")},
	{CF_ROW(kCGImagePropertyTIFFXPosition, "XPosition")},
	{CF_ROW(kCGImagePropertyTIFFYPosition, "YPosition")},
	{CF_ROW(kCGImageProperty8BIMDictionary, "{8BIM}")},
	{CF_ROW(kCGImageProperty8BIMLayerNames, "LayerNames")},
	{CF_ROW(kCGImageProperty8BIMVersion, "Version")},
	{CF_ROW(kCGImagePropertyAPNGCanvasPixelHeight, "CanvasPixelHeight")},
	{CF_ROW(kCGImagePropertyAPNGCanvasPixelWidth, "CanvasPixelWidth")},
	{CF_ROW(kCGImagePropertyAPNGFrameInfoArray, "FrameInfo")},
	{CF_ROW(kCGImagePropertyAVISDictionary, "{AVIS}")},
	{CF_ROW(kCGImagePropertyGIFCanvasPixelHeight, "CanvasPixelHeight")},
	{CF_ROW(kCGImagePropertyGIFCanvasPixelWidth, "CanvasPixelWidth")},
	{CF_ROW(kCGImagePropertyGIFFrameInfoArray, "FrameInfo")},
	{CF_ROW(kCGImagePropertyHEICSCanvasPixelHeight, "CanvasPixelHeight")},
	{CF_ROW(kCGImagePropertyHEICSCanvasPixelWidth, "CanvasPixelWidth")},
	{CF_ROW(kCGImagePropertyHEICSFrameInfoArray, "FrameInfo")},
	{CF_ROW(kCGImagePropertyHEICSLoopCount, "LoopCount")},
	{CF_ROW(kCGImagePropertyHEIFDictionary, "{HEIF}")},
	{CF_ROW(kCGImagePropertyOpenEXRAspectRatio, "AspectRatio")},
	{CF_ROW(kCGImagePropertyOpenEXRCompression, "Compression")},
	{CF_ROW(kCGImagePropertyOpenEXRDictionary, "{EXR}")},
	{CF_ROW(kCGImagePropertyWebPCanvasPixelHeight, "CanvasPixelHeight")},
	{CF_ROW(kCGImagePropertyWebPCanvasPixelWidth, "CanvasPixelWidth")},
	{CF_ROW(kCGImagePropertyWebPDelayTime, "DelayTime")},
	{CF_ROW(kCGImagePropertyWebPFrameInfoArray, "FrameInfo")},
	{CF_ROW(kCGImagePropertyWebPLoopCount, "LoopCount")},
	{CF_ROW(kCGImagePropertyWebPUnclampedDelayTime, "UnclampedDelayTime")},
	{CF_ROW(kCGImagePropertyASTCBlockSize4x4, "kCGImagePropertyASTCBlockSize4x4")},
	{CF_ROW(kCGImagePropertyASTCBlockSize8x8, "kCGImagePropertyASTCBlockSize8x8")},
	{CF_ROW(kCGImagePropertyBCEncoder, "kCGImagePropertyBCEncoder")},
	{CF_ROW(kCGImagePropertyBCFormat, "kCGImagePropertyBCFormat")},
	{CF_ROW(kCGImagePropertyFileSize, "FileSize")},
	{CF_ROW(kCGImagePropertyGroupImageBaseline, "GroupImageBaseline")},
	{CF_ROW(kCGImagePropertyGroupImageDisparityAdjustment, "GroupImageDisparityAdjustment")},
	{CF_ROW(kCGImagePropertyGroupImageIndexLeft, "GroupImageIndexLeft")},
	{CF_ROW(kCGImagePropertyGroupImageIndexMonoscopic, "GroupImageIndexMonoscopic")},
	{CF_ROW(kCGImagePropertyGroupImageIndexRight, "GroupImageIndexRight")},
	{CF_ROW(kCGImagePropertyGroupImageIsAlternateImage, "GroupImageIsAlternateImage")},
	{CF_ROW(kCGImagePropertyGroupImageIsLeftImage, "GroupImageIsLeftImage")},
	{CF_ROW(kCGImagePropertyGroupImageIsMonoscopicImage, "GroupImageIsMonoscopicImage")},
	{CF_ROW(kCGImagePropertyGroupImageIsRightImage, "GroupImageIsRightImage")},
	{CF_ROW(kCGImagePropertyGroupImageStereoAggressors, "GroupImageStereoAggressors")},
	{CF_ROW(kCGImagePropertyGroupImagesAlternate, "GroupImages")},
	{CF_ROW(kCGImagePropertyGroupIndex, "GroupIndex")},
	{CF_ROW(kCGImagePropertyGroupMonoscopicImageLocation, "GroupImageIndexMonoscopicImageLocation")},
	{CF_ROW(kCGImagePropertyGroupType, "GroupType")},
	{CF_ROW(kCGImagePropertyGroupTypeAlternate, "Alternate")},
	{CF_ROW(kCGImagePropertyGroupTypeStereoPair, "StereoPair")},
	{CF_ROW(kCGImagePropertyGroups, "{Groups}")},
	{CF_ROW(kCGImagePropertyImageCount, "ImageCount")},
	{CF_ROW(kCGImagePropertyImageIndex, "ImageIndex")},
	{CF_ROW(kCGImagePropertyNamedColorSpace, "NamedColorSpace")},
	{CF_ROW(kCGImagePropertyPVREncoder, "kCGImagePropertyPVREncoder")},
	{CF_ROW(kCGImagePropertyPrimaryImage, "PrimaryImage")},
	{CF_ROW(kCGImagePropertyThumbnailImages, "ThumbnailImages")},
	{CF_ROW(kCFErrorDomainCGImageMetadata, "kCFErrorDomainCGImageMetadata")},
	{CF_ROW(kCGImageMetadataEnumerateRecursively, "kCGImageMetadataEnumerateRecursively")},
	{CF_ROW(kCGImageMetadataNamespaceDublinCore, "http://purl.org/dc/elements/1.1/")},
	{CF_ROW(kCGImageMetadataNamespaceExifAux, "http://ns.adobe.com/exif/1.0/aux/")},
	{CF_ROW(kCGImageMetadataNamespaceExifEX, "http://cipa.jp/exif/1.0/")},
	{CF_ROW(kCGImageMetadataNamespaceIPTCCore, "http://iptc.org/std/Iptc4xmpCore/1.0/xmlns/")},
	{CF_ROW(kCGImageMetadataNamespaceIPTCExtension, "http://iptc.org/std/Iptc4xmpExt/2008-02-29/")},
	{CF_ROW(kCGImageMetadataNamespacePhotoshop, "http://ns.adobe.com/photoshop/1.0/")},
	{CF_ROW(kCGImageMetadataNamespaceTIFF, "http://ns.adobe.com/tiff/1.0/")},
	{CF_ROW(kCGImageMetadataNamespaceXMPBasic, "http://ns.adobe.com/xap/1.0/")},
	{CF_ROW(kCGImageMetadataNamespaceXMPRights, "http://ns.adobe.com/xap/1.0/rights/")},
	{CF_ROW(kCGImageMetadataPrefixDublinCore, "dc")},
	{CF_ROW(kCGImageMetadataPrefixExifAux, "aux")},
	{CF_ROW(kCGImageMetadataPrefixExifEX, "exifEX")},
	{CF_ROW(kCGImageMetadataPrefixIPTCCore, "Iptc4xmpCore")},
	{CF_ROW(kCGImageMetadataPrefixIPTCExtension, "Iptc4xmpExt")},
	{CF_ROW(kCGImageMetadataPrefixPhotoshop, "photoshop")},
	{CF_ROW(kCGImageMetadataPrefixTIFF, "tiff")},
	{CF_ROW(kCGImageMetadataPrefixXMPBasic, "xmp")},
	{CF_ROW(kCGImageMetadataPrefixXMPRights, "xmpRights")},
	{CF_ROW(kCGImageMetadataShouldExcludeXMP, "kCGImageMetadataShouldExcludeXMP")},
	{CF_ROW(kIIOCameraExtrinsics_CoordinateSystemID, "CoordinateSystemID")},
	{CF_ROW(kIIOCameraExtrinsics_Position, "Position")},
	{CF_ROW(kIIOCameraExtrinsics_Rotation, "Rotation")},
	{CF_ROW(kIIOCameraModelType_GenericPinhole, "GenericPinhole")},
	{CF_ROW(kIIOCameraModelType_SimplifiedPinhole, "SimplifiedPinhole")},
	{CF_ROW(kIIOCameraModel_Intrinsics, "Intrinsics")},
	{CF_ROW(kIIOCameraModel_ModelType, "ModelType")},
	{CF_ROW(kIIOMetadata_CameraExtrinsicsKey, "CameraExtrinsics")},
	{CF_ROW(kIIOMetadata_CameraModelKey, "CameraModel")},
	{CF_ROW(kIIOMonoscopicImageLocation_Center, "Center")},
	{CF_ROW(kIIOMonoscopicImageLocation_Left, "Left")},
	{CF_ROW(kIIOMonoscopicImageLocation_Right, "Right")},
	{CF_ROW(kIIOMonoscopicImageLocation_Unspecified, "Unspecified")},
	{CF_ROW(kIIOStereoAggressors_Severity, "Severity")},
	{CF_ROW(kIIOStereoAggressors_SubTypeURI, "SubTypeURI")},
	{CF_ROW(kIIOStereoAggressors_Type, "Type")},
	{CF_ROW(kCGComputeHDRStats, "kCGComputeHDRStats")},
	{CF_ROW(kCGImageAnimationDelayTime, "DelayTime")},
	{CF_ROW(kCGImageAnimationLoopCount, "LoopCount")},
	{CF_ROW(kCGImageAnimationStartIndex, "StartIndex")},
	{CF_ROW(kCGImageAuxiliaryDataInfoColorSpace, "kCGImageAuxiliaryDataInfoColorSpace")},
	{CF_ROW(kCGImageAuxiliaryDataTypePortraitEffectsMatte, "kCGImageAuxiliaryDataTypePortraitEffectsMatte")},
	{CF_ROW(kCGImageAuxiliaryDataTypeSemanticSegmentationGlassesMatte, "kCGImageAuxiliaryDataTypeSemanticSegmentationGlassesMatte")},
	{CF_ROW(kCGImageAuxiliaryDataTypeSemanticSegmentationHairMatte, "kCGImageAuxiliaryDataTypeSemanticSegmentationHairMatte")},
	{CF_ROW(kCGImageAuxiliaryDataTypeSemanticSegmentationSkinMatte, "kCGImageAuxiliaryDataTypeSemanticSegmentationSkinMatte")},
	{CF_ROW(kCGImageAuxiliaryDataTypeSemanticSegmentationSkyMatte, "kCGImageAuxiliaryDataTypeSemanticSegmentationSkyMatte")},
	{CF_ROW(kCGImageAuxiliaryDataTypeSemanticSegmentationTeethMatte, "kCGImageAuxiliaryDataTypeSemanticSegmentationTeethMatte")},
	{CF_ROW(kCGImageDestinationDateTime, "kCGImageDestinationDateTime")},
	{CF_ROW(kCGImageDestinationEncodeBaseIsSDR, "kCGImageDestinationEncodeBaseIsSDR")},
	{CF_ROW(kCGImageDestinationEncodeToISOHDR, "kCGImageDestinationEncodeToISOHDR")},
	{CF_ROW(kCGImageDestinationEncodeToSDR, "kCGImageDestinationEncodeToSDR")},
	{CF_ROW(kCGImageDestinationEncodeTonemapMode, "kCGImageDestinationEncodeTonemapMode")},
	{CF_ROW(kCGImageDestinationOrientation, "kCGImageDestinationOrientation")},
	{CF_ROW(kCGImageProviderPreferredTileHeight, "kCGImageProviderPreferredTileHeight")},
	{CF_ROW(kCGImageProviderPreferredTileWidth, "kCGImageProviderPreferredTileWidth")},
	{CF_ROW(kCGImageSourceGenerateImageSpecificLumaScaling, "kCGImageSourceGenerateImageSpecificLumaScaling")},
};

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(cfRows) / sizeof(cfRows[0]); i++) {
			CFStringRef value = *cfRows[i].constant;
			if (value == NULL || !CFEqual(value, cfRows[i].expected)) {
				printf("FAIL: %s is \"%s\", expected \"%s\"\n", cfRows[i].name,
				    value ? [(NSString *)value UTF8String] : "(null)", [(NSString *)cfRows[i].expected UTF8String]);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
