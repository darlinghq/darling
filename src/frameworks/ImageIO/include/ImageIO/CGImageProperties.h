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
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtAboutCvTerm API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtAboutCvTermCvId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtAboutCvTermId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtAboutCvTermName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtAboutCvTermRefinedAbout API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtAddlModelInfo API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkCircaDateCreated API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkContentDescription API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkContributionDescription API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkCopyrightNotice API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkCopyrightOwnerID API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkCopyrightOwnerName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkCreator API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkCreatorID API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkDateCreated API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkLicensorID API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkLicensorName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkOrObject API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkPhysicalDescription API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkSource API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkSourceInvURL API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkSourceInventoryNo API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkStylePeriod API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtArtworkTitle API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtAudioBitrate API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtAudioBitrateMode API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtAudioChannelCount API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtCircaDateCreated API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtContainerFormat API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtContainerFormatIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtContainerFormatName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtContributor API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtContributorIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtContributorName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtContributorRole API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtControlledVocabularyTerm API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtCopyrightYear API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtCreator API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtCreatorIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtCreatorName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtCreatorRole API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDataOnScreen API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegion API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionD API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionH API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionText API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionUnit API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionW API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionX API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionY API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDigitalImageGUID API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDigitalSourceFileType API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDopesheet API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDopesheetLink API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDopesheetLinkLink API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtDopesheetLinkLinkQualifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtEmbdEncRightsExpr API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtEmbeddedEncodedRightsExpr API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtEmbeddedEncodedRightsExprLangID API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtEmbeddedEncodedRightsExprType API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtEpisode API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtEpisodeIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtEpisodeName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtEpisodeNumber API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtEvent API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtExternalMetadataLink API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtFeedIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtGenre API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtGenreCvId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtGenreCvTermId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtGenreCvTermName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtGenreCvTermRefinedAbout API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtHeadline API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtIPTCLastEdited API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLinkedEncRightsExpr API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLinkedEncodedRightsExpr API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLinkedEncodedRightsExprLangID API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLinkedEncodedRightsExprType API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationCity API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationCountryCode API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationCountryName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationCreated API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationLocationId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationLocationName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationProvinceState API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationShown API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationSublocation API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtLocationWorldRegion API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtMaxAvailHeight API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtMaxAvailWidth API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtModelAge API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtOrganisationInImageCode API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtOrganisationInImageName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonHeard API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonHeardIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonHeardName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImage API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImageCharacteristic API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImageCvTermCvId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImageCvTermId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImageCvTermName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImageCvTermRefinedAbout API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImageDescription API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImageId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImageName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPersonInImageWDetails API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtProductInImage API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtProductInImageDescription API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtProductInImageGTIN API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtProductInImageName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPublicationEvent API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPublicationEventDate API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPublicationEventIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtPublicationEventName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRating API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRatingRegion API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionCity API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionCountryCode API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionCountryName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionGPSAltitude API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionGPSLatitude API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionGPSLongitude API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionLocationId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionLocationName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionProvinceState API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionSublocation API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingRegionWorldRegion API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingScaleMaxValue API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingScaleMinValue API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingSourceLink API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingValue API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRatingValueLogoLink API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRegistryEntryRole API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRegistryID API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRegistryItemID API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtRegistryOrganisationID API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtReleaseReady API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSeason API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSeasonIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSeasonName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSeasonNumber API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSeries API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSeriesIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSeriesName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtShownEvent API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtShownEventIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtShownEventName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtStorylineIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtStreamReady API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtStylePeriod API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSupplyChainSource API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSupplyChainSourceIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtSupplyChainSourceName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtTemporalCoverage API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtTemporalCoverageFrom API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtTemporalCoverageTo API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtTranscript API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtTranscriptLink API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtTranscriptLinkLink API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtTranscriptLinkLinkQualifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtVideoBitrate API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtVideoBitrateMode API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtVideoDisplayAspectRatio API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtVideoEncodingProfile API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtVideoShotType API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtVideoShotTypeIdentifier API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtVideoShotTypeName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtVideoStreamsCount API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtVisualColor API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtWorkflowTag API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtWorkflowTagCvId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtWorkflowTagCvTermId API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtWorkflowTagCvTermName API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExtWorkflowTagCvTermRefinedAbout API_AVAILABLE(macos(10.13.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCActionAdvised API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCByline API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCBylineTitle API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCCaptionAbstract API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCCategory API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContact API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContactInfoAddress API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContactInfoCity API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContactInfoCountry API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContactInfoEmails API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContactInfoPhones API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContactInfoPostalCode API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContactInfoStateProvince API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContactInfoWebURLs API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContentLocationCode API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCContentLocationName API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCCopyrightNotice API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCCountryPrimaryLocationCode API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCCountryPrimaryLocationName API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCCreatorContactInfo API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCDigitalCreationTime API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCEditStatus API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCEditorialUpdate API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExpirationDate API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCExpirationTime API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCHeadline API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCImageOrientation API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCImageType API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCLanguageIdentifier API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCObjectAttributeReference API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCObjectCycle API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCObjectName API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCObjectTypeReference API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCOriginalTransmissionReference API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCOriginatingProgram API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCProgramVersion API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCProvinceState API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCReferenceDate API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCReferenceNumber API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCReferenceService API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCReleaseDate API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCReleaseTime API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCRightsUsageTerms API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCScene API_AVAILABLE(macos(10.6));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCSource API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCSpecialInstructions API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCStarRating API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCSubjectReference API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCSupplementalCategory API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCTimeCreated API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCUrgency API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyIPTCWriterEditor API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSAltitude API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSAltitudeRef API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSAreaInformation API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDOP API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDateStamp API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDestBearing API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDestBearingRef API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDestDistance API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDestDistanceRef API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDestLatitude API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDestLatitudeRef API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDestLongitude API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDestLongitudeRef API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSDifferental API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSHPositioningError API_AVAILABLE(macos(10.10));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSImgDirection API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSImgDirectionRef API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSMapDatum API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSMeasureMode API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSProcessingMethod API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSSatellites API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSSpeed API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSSpeedRef API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSStatus API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSTimeStamp API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSTrack API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSTrackRef API_AVAILABLE(macos(10.4));
IMAGEIO_EXTERN const CFStringRef kCGImagePropertyGPSVersion API_AVAILABLE(macos(10.4));

#endif /* _IMAGEIO_CGIMAGEPROPERTIES_H_ */
