/* Copyright (c) 2008 Christopher J. W. Lloyd

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#ifndef _IMAGEIO_CGIMAGEPROPERTIES_H_
#define _IMAGEIO_CGIMAGEPROPERTIES_H_

#include <ImageIO/ImageIOBase.h>
#include <CoreFoundation/CoreFoundation.h>

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyDPIWidth;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyDPIHeight;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPixelHeight;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPixelWidth;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyOrientation;

// Values stored under kCGImagePropertyOrientation (EXIF/TIFF orientation).
typedef CF_ENUM(uint32_t, CGImagePropertyOrientation) {
    kCGImagePropertyOrientationUp = 1,
    kCGImagePropertyOrientationUpMirrored = 2,
    kCGImagePropertyOrientationDown = 3,
    kCGImagePropertyOrientationDownMirrored = 4,
    kCGImagePropertyOrientationLeftMirrored = 5,
    kCGImagePropertyOrientationRight = 6,
    kCGImagePropertyOrientationRightMirrored = 7,
    kCGImagePropertyOrientationLeft = 8,
};

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyExifDictionary;

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFXResolution;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFYResolution;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFOrientation;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFResolutionUnit;

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHasAlpha;

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGAuthor;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGDescription;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGXPixelsPerMeter;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGYPixelsPerMeter;

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyJFIFDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyJFIFVersion;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyJFIFXDensity;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyJFIFYDensity;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyJFIFDensityUnit;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyJFIFIsProgressive;

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGIFDelayTime;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGIFDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyWebPDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGIFLoopCount;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGIFUnclampedDelayTime;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGIFHasGlobalColorMap;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGIFImageColorMap;

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCKeywords;

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyAPNGDelayTime;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyAPNGLoopCount;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyAPNGUnclampedDelayTime;

IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespaceExif;
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixExif;

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyWidth;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHeight;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyDepth;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPixelFormat;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyColorModel;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyColorModelRGB;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyColorModelGray;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyColorModelCMYK;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSLatitude;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSLatitudeRef;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSLongitude;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSLongitudeRef;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyExifDateTimeOriginal;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyExifOffsetTimeOriginal;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyExifUserComment;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyExifPixelXDimension;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyExifPixelYDimension;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHEICSDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHEICSDelayTime;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHEICSUnclampedDelayTime;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCCity;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCCredit;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCSubLocation;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDigitalSourceType;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationGPSAltitude;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationGPSLatitude;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationGPSLongitude;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFArtist;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFCopyright;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFDocumentName;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFImageDescription;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyMakerAppleDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyExifDateTimeDigitized;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCDateCreated;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCDigitalCreationDate;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyRawDictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFDateTime;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyExifExposureTime;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyExifISOSpeedRatings;

IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTGADictionary;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTGACompression;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFCompression;
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGChromaticities API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGComment API_AVAILABLE(macos(10.14));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGCopyright API_AVAILABLE(macos(10.7));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGCreationTime API_AVAILABLE(macos(10.7));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGDisclaimer API_AVAILABLE(macos(10.14));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGInterlaceType API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGModificationTime API_AVAILABLE(macos(10.7));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGPixelsAspectRatio API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGSoftware API_AVAILABLE(macos(10.7));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGSource API_AVAILABLE(macos(10.14));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGTitle API_AVAILABLE(macos(10.7));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGTransparency API_AVAILABLE(macos(10.13));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGWarning API_AVAILABLE(macos(10.14));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPNGsRGBIntent API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFHostComputer API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFMake API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFModel API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFPhotometricInterpretation API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFPrimaryChromaticities API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFSoftware API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFTileLength API_AVAILABLE(macos(10.11));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFTileWidth API_AVAILABLE(macos(10.11));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFTransferFunction API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFWhitePoint API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFXPosition API_AVAILABLE(macos(14.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyTIFFYPosition API_AVAILABLE(macos(14.4));
IMAGEIO_EXTERN const CFStringRef kCGImageProperty8BIMDictionary API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImageProperty8BIMLayerNames API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImageProperty8BIMVersion API_AVAILABLE(macos(10.10));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyAPNGCanvasPixelHeight API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyAPNGCanvasPixelWidth API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyAPNGFrameInfoArray API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyAVISDictionary API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGIFCanvasPixelHeight API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGIFCanvasPixelWidth API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGIFFrameInfoArray API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHEICSCanvasPixelHeight API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHEICSCanvasPixelWidth API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHEICSFrameInfoArray API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHEICSLoopCount API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyHEIFDictionary API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyOpenEXRAspectRatio API_AVAILABLE(macos(10.9));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyOpenEXRCompression API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyOpenEXRDictionary API_AVAILABLE(macos(10.9));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyWebPCanvasPixelHeight API_AVAILABLE(macos(11.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyWebPCanvasPixelWidth API_AVAILABLE(macos(11.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyWebPDelayTime API_AVAILABLE(macos(11.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyWebPFrameInfoArray API_AVAILABLE(macos(11.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyWebPLoopCount API_AVAILABLE(macos(11.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyWebPUnclampedDelayTime API_AVAILABLE(macos(11.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyASTCBlockSize4x4 API_AVAILABLE(macos(26.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyASTCBlockSize8x8 API_AVAILABLE(macos(26.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyBCEncoder API_AVAILABLE(macos(10.14));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyBCFormat API_AVAILABLE(macos(10.14));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyFileSize API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageBaseline API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageDisparityAdjustment API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageIndexLeft API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageIndexMonoscopic API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageIndexRight API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageIsAlternateImage API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageIsLeftImage API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageIsMonoscopicImage API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageIsRightImage API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImageStereoAggressors API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupImagesAlternate API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupIndex API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupMonoscopicImageLocation API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupType API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupTypeAlternate API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroupTypeStereoPair API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGroups API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyImageCount API_AVAILABLE(macos(10.13));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyImageIndex API_AVAILABLE(macos(12.0));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyNamedColorSpace API_AVAILABLE(macos(10.13));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPVREncoder API_AVAILABLE(macos(10.12));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyPrimaryImage API_AVAILABLE(macos(10.13));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyThumbnailImages API_AVAILABLE(macos(10.13));
IMAGEIO_EXTERN const CFStringRef kCFErrorDomainCGImageMetadata API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataEnumerateRecursively API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespaceDublinCore API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespaceExifAux API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespaceExifEX API_AVAILABLE(macos(10.9));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespaceIPTCCore API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespaceIPTCExtension API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespacePhotoshop API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespaceTIFF API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespaceXMPBasic API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataNamespaceXMPRights API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixDublinCore API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixExifAux API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixExifEX API_AVAILABLE(macos(10.9));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixIPTCCore API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixIPTCExtension API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixPhotoshop API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixTIFF API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixXMPBasic API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataPrefixXMPRights API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataShouldExcludeXMP API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kIIOCameraExtrinsics_CoordinateSystemID API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kIIOCameraExtrinsics_Position API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kIIOCameraExtrinsics_Rotation API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kIIOCameraModelType_GenericPinhole API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kIIOCameraModelType_SimplifiedPinhole API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kIIOCameraModel_Intrinsics API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kIIOCameraModel_ModelType API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kIIOMetadata_CameraExtrinsicsKey API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kIIOMetadata_CameraModelKey API_AVAILABLE(macos(13.0));
IMAGEIO_EXTERN const CFStringRef kIIOMonoscopicImageLocation_Center API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kIIOMonoscopicImageLocation_Left API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kIIOMonoscopicImageLocation_Right API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kIIOMonoscopicImageLocation_Unspecified API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kIIOStereoAggressors_Severity API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kIIOStereoAggressors_SubTypeURI API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kIIOStereoAggressors_Type API_AVAILABLE(macos(15.0));

#endif /* _IMAGEIO_CGIMAGEPROPERTIES_H_ */
