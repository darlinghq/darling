/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// Image metadata and XMP (ISO 16684-1): the XMP packet of a metadata object, the metadata object of an XMP packet,
// and the XMP properties that stand for image properties. A metadata object keeps its values by path
// ("prefix:name"), as in CGImageDestination.m.

#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>

struct XMPNamespace
{
	const char *prefix;
	const char *uri;
};

// The namespaces of the XMP specification and of the standards that name their properties with XMP
static const struct XMPNamespace kNamespaces[] = {
	{ "tiff", "http://ns.adobe.com/tiff/1.0/" },
	{ "exif", "http://ns.adobe.com/exif/1.0/" },
	{ "exifEX", "http://cipa.jp/exif/1.0/" },
	{ "aux", "http://ns.adobe.com/exif/1.0/aux/" },
	{ "dc", "http://purl.org/dc/elements/1.1/" },
	{ "xmp", "http://ns.adobe.com/xap/1.0/" },
	{ "xmpRights", "http://ns.adobe.com/xap/1.0/rights/" },
	{ "photoshop", "http://ns.adobe.com/photoshop/1.0/" },
	{ "Iptc4xmpCore", "http://iptc.org/std/Iptc4xmpCore/1.0/xmlns/" },
	// IPTC Photo Metadata Standard, IPTC Extension schema:
	// https://iptc.org/std/photometadata/specification/IPTC-PhotoMetadata
	{ "Iptc4xmpExt", "http://iptc.org/std/Iptc4xmpExt/2008-02-29/" },
};

static NSString *const kRDFNamespace = @"http://www.w3.org/1999/02/22-rdf-syntax-ns#";

static NSString *prefixForURI(NSString *uri)
{
	for (size_t i = 0; i < sizeof(kNamespaces) / sizeof(kNamespaces[0]); i++)
		if ([uri isEqualToString:[NSString stringWithUTF8String:kNamespaces[i].uri]])
			return [NSString stringWithUTF8String:kNamespaces[i].prefix];
	return nil;
}

static const char *uriForPrefix(NSString *prefix)
{
	for (size_t i = 0; i < sizeof(kNamespaces) / sizeof(kNamespaces[0]); i++)
		if ([prefix isEqualToString:[NSString stringWithUTF8String:kNamespaces[i].prefix]])
			return kNamespaces[i].uri;
	return NULL;
}

struct XMPProperty
{
	const CFStringRef *dictionary;
	const CFStringRef *property;
	const char *path;
};

// Which XMP property an image property is (black-box observation of
// CGImageMetadataSetValueMatchingImageProperty on macOS 26.7.3). The IPTC Extension properties are not mapped.
// Test: tests/src/imageio_metadata_xmp.m
bool CGImageMetadataSetValueMatchingImageProperty(CGMutableImageMetadataRef metadata, CFStringRef dictionaryName,
	CFStringRef propertyName, CFTypeRef value)
{
	static const struct XMPProperty properties[] = {
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifApertureValue, "exif:ApertureValue" },
		{ &kCGImagePropertyExifAuxDictionary, &kCGImagePropertyExifAuxFirmware, "aux:Firmware" },
		{ &kCGImagePropertyExifAuxDictionary, &kCGImagePropertyExifAuxFlashCompensation, "aux:FlashCompensation" },
		{ &kCGImagePropertyExifAuxDictionary, &kCGImagePropertyExifAuxImageNumber, "aux:ImageNumber" },
		{ &kCGImagePropertyExifAuxDictionary, &kCGImagePropertyExifAuxLensID, "aux:LensID" },
		{ &kCGImagePropertyExifAuxDictionary, &kCGImagePropertyExifAuxLensInfo, "aux:LensInfo" },
		{ &kCGImagePropertyExifAuxDictionary, &kCGImagePropertyExifAuxLensModel, "aux:Lens" },
		{ &kCGImagePropertyExifAuxDictionary, &kCGImagePropertyExifAuxLensSerialNumber, "aux:LensSerialNumber" },
		{ &kCGImagePropertyExifAuxDictionary, &kCGImagePropertyExifAuxOwnerName, "aux:OwnerName" },
		{ &kCGImagePropertyExifAuxDictionary, &kCGImagePropertyExifAuxSerialNumber, "aux:SerialNumber" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifBodySerialNumber, "exifEX:BodySerialNumber" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifBrightnessValue, "exif:BrightnessValue" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifCameraOwnerName, "exifEX:CameraOwnerName" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifCFAPattern, "exif:CFAPattern" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifColorSpace, "exif:ColorSpace" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifComponentsConfiguration, "exif:ComponentsConfiguration" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifCompositeImage, "exif:CompositeImage" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifCompressedBitsPerPixel, "exif:CompressedBitsPerPixel" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifContrast, "exif:Contrast" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifCustomRendered, "exif:CustomRendered" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifDateTimeDigitized, "xmp:CreateDate" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifDateTimeOriginal, "photoshop:DateCreated" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifDeviceSettingDescription, "exif:DeviceSettingDescription" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifDigitalZoomRatio, "exif:DigitalZoomRatio" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifExposureBiasValue, "exif:ExposureBiasValue" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifExposureIndex, "exif:ExposureIndex" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifExposureMode, "exif:ExposureMode" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifExposureProgram, "exif:ExposureProgram" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifExposureTime, "exif:ExposureTime" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFileSource, "exif:FileSource" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFlash, "exif:Flash" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFlashEnergy, "exif:FlashEnergy" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFlashPixVersion, "exif:FlashPixVersion" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFNumber, "exif:FNumber" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFocalLength, "exif:FocalLength" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFocalLenIn35mmFilm, "exif:FocalLenIn35mmFilm" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFocalPlaneResolutionUnit, "exif:FocalPlaneResolutionUnit" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFocalPlaneXResolution, "exif:FocalPlaneXResolution" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifFocalPlaneYResolution, "exif:FocalPlaneYResolution" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifGainControl, "exif:GainControl" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifGamma, "exifEX:Gamma" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifImageUniqueID, "exif:ImageUniqueID" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifISOSpeed, "exifEX:ISOSpeed" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifISOSpeedLatitudeyyy, "exifEX:ISOSpeedLatitudeyyy" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifISOSpeedLatitudezzz, "exifEX:ISOSpeedLatitudezzz" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifISOSpeedRatings, "exif:ISOSpeedRatings" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifLensMake, "exifEX:LensMake" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifLensModel, "exifEX:LensModel" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifLensSerialNumber, "exifEX:LensSerialNumber" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifLensSpecification, "exifEX:LensSpecification" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifLightSource, "exif:LightSource" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifMakerNote, "exif:MakerNote" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifMaxApertureValue, "exif:MaxApertureValue" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifMeteringMode, "exif:MeteringMode" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifOECF, "exif:OECF" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifOffsetTime, "exif:OffsetTime" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifOffsetTimeDigitized, "exif:OffsetTimeDigitized" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifOffsetTimeOriginal, "exif:OffsetTimeOriginal" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifPixelXDimension, "exif:PixelXDimension" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifPixelYDimension, "exif:PixelYDimension" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifRecommendedExposureIndex, "exifEX:RecommendedExposureIndex" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifRelatedSoundFile, "exif:RelatedSoundFile" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSaturation, "exif:Saturation" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSceneCaptureType, "exif:SceneCaptureType" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSceneType, "exif:SceneType" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSensingMethod, "exif:SensingMethod" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSensitivityType, "exifEX:SensitivityType" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSharpness, "exif:Sharpness" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifShutterSpeedValue, "exif:ShutterSpeedValue" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSourceExposureTimesOfCompositeImage, "exif:SourceExposureTimesOfCompositeImage" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSourceImageNumberOfCompositeImage, "exif:SourceImageNumberOfCompositeImage" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSpatialFrequencyResponse, "exif:SpatialFrequencyResponse" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSpectralSensitivity, "exif:SpectralSensitivity" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifStandardOutputSensitivity, "exifEX:StandardOutputSensitivity" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSubjectArea, "exif:SubjectArea" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSubjectDistance, "exif:SubjectDistance" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSubjectDistRange, "exif:SubjectDistRange" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSubjectLocation, "exif:SubjectLocation" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSubsecTime, "exif:SubsecTime" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSubsecTimeDigitized, "exif:SubsecTimeDigitized" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSubsecTimeOrginal, "exif:SubsecTimeOriginal" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifSubsecTimeOriginal, "exif:SubsecTimeOriginal" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifUserComment, "exif:UserComment" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifVersion, "exif:ExifVersion" },
		{ &kCGImagePropertyExifDictionary, &kCGImagePropertyExifWhiteBalance, "exif:WhiteBalance" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSAltitude, "exif:GPSAltitude" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSAltitudeRef, "exif:GPSAltitudeRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSAreaInformation, "exif:GPSAreaInformation" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDateStamp, "exif:GPSTimeStamp" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDestBearing, "exif:GPSDestBearing" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDestBearingRef, "exif:GPSDestBearingRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDestDistance, "exif:GPSDestDistance" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDestDistanceRef, "exif:GPSDestDistanceRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDestLatitude, "exif:GPSDestLatitude" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDestLatitudeRef, "exif:GPSDestLatitudeRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDestLongitude, "exif:GPSDestLongitude" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDestLongitudeRef, "exif:GPSDestLongitudeRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDifferental, "exif:GPSDifferential" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSDOP, "exif:GPSDOP" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSHPositioningError, "exif:GPSHPositioningError" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSImgDirection, "exif:GPSImgDirection" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSImgDirectionRef, "exif:GPSImgDirectionRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSLatitude, "exif:GPSLatitude" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSLatitudeRef, "exif:GPSLatitudeRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSLongitude, "exif:GPSLongitude" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSLongitudeRef, "exif:GPSLongitudeRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSMapDatum, "exif:GPSMapDatum" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSMeasureMode, "exif:GPSMeasureMode" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSProcessingMethod, "exif:GPSProcessingMethod" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSSatellites, "exif:GPSSatellites" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSSpeed, "exif:GPSSpeed" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSSpeedRef, "exif:GPSSpeedRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSStatus, "exif:GPSStatus" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSTimeStamp, "exif:GPSTimeStamp" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSTrack, "exif:GPSTrack" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSTrackRef, "exif:GPSTrackRef" },
		{ &kCGImagePropertyGPSDictionary, &kCGImagePropertyGPSVersion, "exif:GPSVersionID" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCActionAdvised, "Iptc4xmpCore:IIM2-042" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCByline, "dc:creator" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCBylineTitle, "photoshop:AuthorsPosition" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCCaptionAbstract, "dc:description" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCCategory, "photoshop:Category" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCCity, "photoshop:City" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCContact, "Iptc4xmpCore:Contact" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCContentLocationCode, "Iptc4xmpCore:IIM2-026" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCContentLocationName, "Iptc4xmpCore:IIM2-027" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCCopyrightNotice, "dc:rights" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCCountryPrimaryLocationCode, "Iptc4xmpCore:CountryCode" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCCountryPrimaryLocationName, "photoshop:Country" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCCreatorContactInfo, "Iptc4xmpCore:CreatorContactInfo" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCCredit, "photoshop:Credit" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCDateCreated, "photoshop:DateCreated" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCDigitalCreationDate, "xmp:CreateDate" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCDigitalCreationTime, "xmp:CreateDate" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCEditStatus, "Iptc4xmpCore:IIM2-007" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCExtHeadline, "photoshop:Headline" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCExtLocationCity, "photoshop:City" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCFixtureIdentifier, "Iptc4xmpCore:IIM2-022" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCHeadline, "photoshop:Headline" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCImageOrientation, "Iptc4xmpCore:IIM2-131" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCImageType, "Iptc4xmpCore:IIM2-130" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCKeywords, "dc:subject" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCLanguageIdentifier, "Iptc4xmpCore:IIM2-135" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCObjectAttributeReference, "Iptc4xmpCore:IntellectualGenre" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCObjectName, "dc:title" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCObjectTypeReference, "Iptc4xmpCore:IIM2-003" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCOriginalTransmissionReference, "photoshop:TransmissionReference" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCOriginatingProgram, "Iptc4xmpCore:IIM2-065" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCProgramVersion, "Iptc4xmpCore:IIM2-070" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCProvinceState, "photoshop:State" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCReferenceDate, "Iptc4xmpCore:IIM2-047" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCReferenceNumber, "Iptc4xmpCore:IIM2-050" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCReferenceService, "Iptc4xmpCore:IIM2-045" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCRightsUsageTerms, "xmpRights:UsageTerms" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCScene, "Iptc4xmpCore:Scene" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCSource, "photoshop:Source" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCSpecialInstructions, "photoshop:Instructions" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCStarRating, "xmp:Rating" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCSubjectReference, "Iptc4xmpCore:SubjectCode" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCSubLocation, "Iptc4xmpCore:Location" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCSupplementalCategory, "photoshop:SupplementalCategories" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCTimeCreated, "photoshop:DateCreated" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCUrgency, "photoshop:Urgency" },
		{ &kCGImagePropertyIPTCDictionary, &kCGImagePropertyIPTCWriterEditor, "photoshop:CaptionWriter" },
		{ &kCGImagePropertyPNGDictionary, &kCGImagePropertyPNGAuthor, "dc:creator" },
		{ &kCGImagePropertyPNGDictionary, &kCGImagePropertyPNGComment, "exif:UserComment" },
		{ &kCGImagePropertyPNGDictionary, &kCGImagePropertyPNGCopyright, "dc:rights" },
		{ &kCGImagePropertyPNGDictionary, &kCGImagePropertyPNGDescription, "dc:description" },
		{ &kCGImagePropertyPNGDictionary, &kCGImagePropertyPNGSoftware, "xmp:CreatorTool" },
		{ &kCGImagePropertyPNGDictionary, &kCGImagePropertyPNGTitle, "dc:title" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFArtist, "dc:creator" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFCompression, "tiff:Compression" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFCopyright, "dc:rights" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFDateTime, "xmp:ModifyDate" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFDocumentName, "tiff:DocumentName" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFHostComputer, "tiff:HostComputer" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFImageDescription, "dc:description" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFMake, "tiff:Make" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFModel, "tiff:Model" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFOrientation, "tiff:Orientation" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFPhotometricInterpretation, "tiff:PhotometricInterpretation" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFPrimaryChromaticities, "tiff:PrimaryChromaticities" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFResolutionUnit, "tiff:ResolutionUnit" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFSoftware, "xmp:CreatorTool" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFTileLength, "tiff:TileLength" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFTileWidth, "tiff:TileWidth" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFTransferFunction, "tiff:TransferFunction" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFWhitePoint, "tiff:WhitePoint" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFXPosition, "tiff:XPosition" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFXResolution, "tiff:XResolution" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFYPosition, "tiff:YPosition" },
		{ &kCGImagePropertyTIFFDictionary, &kCGImagePropertyTIFFYResolution, "tiff:YResolution" },	};

	if (!metadata || !dictionaryName || !propertyName || !value)
		return false;
	for (size_t i = 0; i < sizeof(properties) / sizeof(properties[0]); i++)
	{
		if (CFEqual(dictionaryName, *properties[i].dictionary) && CFEqual(propertyName, *properties[i].property))
		{
			return CGImageMetadataSetValueWithPath(metadata, NULL,
				(CFStringRef) [NSString stringWithUTF8String:properties[i].path], value);
		}
	}
	return false;
}

// The values of a metadata object that is made by this library: a CFDictionary
static NSDictionary *valuesOf(CGImageMetadataRef metadata)
{
	if (!metadata || CFGetTypeID(metadata) != CFDictionaryGetTypeID())
		return nil;
	return (NSDictionary *) metadata;
}

CGMutableImageMetadataRef CGImageMetadataCreateMutableCopy(CGImageMetadataRef metadata)
{
	NSDictionary *values = valuesOf(metadata);
	if (!values)
		return NULL;
	CGMutableImageMetadataRef copy = CGImageMetadataCreateMutable();
	NSEnumerator *paths = [values keyEnumerator];
	NSString *path;
	while (copy && (path = [paths nextObject]) != nil)
		CGImageMetadataSetValueWithPath(copy, NULL, (CFStringRef) path, (CFTypeRef) [values objectForKey:path]);
	return copy;
}

static void appendEscaped(NSMutableString *out, NSString *text)
{
	NSMutableString *escaped = [NSMutableString stringWithString:text];
	[escaped replaceOccurrencesOfString:@"&" withString:@"&amp;" options:NSLiteralSearch range:NSMakeRange(0, [escaped length])];
	[escaped replaceOccurrencesOfString:@"<" withString:@"&lt;" options:NSLiteralSearch range:NSMakeRange(0, [escaped length])];
	[escaped replaceOccurrencesOfString:@">" withString:@"&gt;" options:NSLiteralSearch range:NSMakeRange(0, [escaped length])];
	[out appendString:escaped];
}

// The text of a simple value, or nil for a value XMP has no form for
static NSString *textOf(id value)
{
	if ([value isKindOfClass:[NSString class]])
		return value;
	if (CFGetTypeID((CFTypeRef) value) == CFBooleanGetTypeID())
		return CFBooleanGetValue((CFBooleanRef) value) ? @"True" : @"False";
	if ([value isKindOfClass:[NSNumber class]])
	{
		if (CFNumberIsFloatType((CFNumberRef) value))
			return [NSString stringWithFormat:@"%f", [value doubleValue]];
		return [value stringValue];
	}
	return nil;
}

// An XMP packet with the values that have a prefix of a known namespace
CFDataRef CGImageMetadataCreateXMPData(CGImageMetadataRef metadata, CFDictionaryRef options)
{
	NSDictionary *values = valuesOf(metadata);
	if (!values)
		return NULL;

	NSMutableString *namespaces = [NSMutableString string];
	NSMutableString *body = [NSMutableString string];
	NSMutableSet *declared = [NSMutableSet set];
	NSArray *paths = [[values allKeys] sortedArrayUsingSelector:@selector(compare:)];
	for (NSUInteger i = 0; i < [paths count]; i++)
	{
		NSString *path = [paths objectAtIndex:i];
		NSRange colon = [path rangeOfString:@":"];
		if (colon.location == NSNotFound)
			continue;
		NSString *prefix = [path substringToIndex:colon.location];
		const char *uri = uriForPrefix(prefix);
		if (!uri)
			continue;

		id value = [values objectForKey:path];
		NSMutableString *element = [NSMutableString string];
		if ([value isKindOfClass:[NSArray class]])
		{
			[element appendString:@"<rdf:Seq>"];
			for (NSUInteger j = 0; j < [value count]; j++)
			{
				NSString *text = textOf([value objectAtIndex:j]);
				if (!text)
					continue;
				[element appendString:@"<rdf:li>"];
				appendEscaped(element, text);
				[element appendString:@"</rdf:li>"];
			}
			[element appendString:@"</rdf:Seq>"];
		}
		else
		{
			NSString *text = textOf(value);
			if (!text)
				continue;
			appendEscaped(element, text);
		}
		if (![declared containsObject:prefix])
		{
			[declared addObject:prefix];
			[namespaces appendFormat:@" xmlns:%@=\"%s\"", prefix, uri];
		}
		[body appendFormat:@"   <%@>%@</%@>\n", path, element, path];
	}

	NSString *packet = [NSString stringWithFormat:@"<x:xmpmeta xmlns:x=\"adobe:ns:meta/\">\n"
		@" <rdf:RDF xmlns:rdf=\"%@\">\n  <rdf:Description rdf:about=\"\"%@>\n%@  </rdf:Description>\n </rdf:RDF>\n"
		@"</x:xmpmeta>\n", kRDFNamespace, namespaces, body];
	NSData *data = [packet dataUsingEncoding:NSUTF8StringEncoding];
	return data ? (CFDataRef) [data retain] : NULL;
}

// Collects the properties of the rdf:Description elements: simple values, arrays (rdf:Seq, rdf:Bag, rdf:Alt) and
// the attribute form. Structures are left out.
@interface ImageIOXMPReader : NSObject <NSXMLParserDelegate>
{
@public
	NSMutableDictionary *_values;
	NSMutableDictionary *_prefixes; // document prefix -> namespace URI
	NSMutableString *_text;
	NSMutableArray *_items;
	NSString *_property;
	int _depth; // elements open
	int _descriptionDepth; // depth of the current rdf:Description, 0 outside
}
@end

@implementation ImageIOXMPReader

- (id)init
{
	if ((self = [super init]))
	{
		_values = [[NSMutableDictionary alloc] init];
		_prefixes = [[NSMutableDictionary alloc] init];
		_text = [[NSMutableString alloc] init];
	}
	return self;
}

- (void)dealloc
{
	[_values release];
	[_prefixes release];
	[_text release];
	[_items release];
	[_property release];
	[super dealloc];
}

- (NSString *)pathForName:(NSString *)name prefix:(NSString *)prefix uri:(NSString *)uri
{
	NSString *canonical = prefixForURI(uri);
	return [NSString stringWithFormat:@"%@:%@", canonical ? canonical : prefix, name];
}

- (void)parser:(NSXMLParser *)parser didStartMappingPrefix:(NSString *)prefix toURI:(NSString *)uri
{
	[_prefixes setObject:uri forKey:prefix];
}

- (void)parser:(NSXMLParser *)parser didStartElement:(NSString *)name namespaceURI:(NSString *)uri
	qualifiedName:(NSString *)qualified attributes:(NSDictionary *)attributes
{
	_depth++;
	[_text setString:@""];
	BOOL rdf = [uri isEqualToString:kRDFNamespace];
	if (rdf && [name isEqualToString:@"Description"] && !_descriptionDepth)
	{
		_descriptionDepth = _depth;
		NSEnumerator *keys = [attributes keyEnumerator];
		NSString *key;
		while ((key = [keys nextObject]) != nil)
		{
			NSRange colon = [key rangeOfString:@":"];
			if (colon.location == NSNotFound)
				continue;
			NSString *prefix = [key substringToIndex:colon.location];
			NSString *namespaceURI = [_prefixes objectForKey:prefix];
			if (!namespaceURI || [namespaceURI isEqualToString:kRDFNamespace] || [prefix isEqualToString:@"xml"]
					|| [prefix isEqualToString:@"xmlns"])
				continue;
			[_values setObject:[attributes objectForKey:key]
				forKey:[self pathForName:[key substringFromIndex:colon.location + 1] prefix:prefix uri:namespaceURI]];
		}
	}
	else if (_descriptionDepth && _depth == _descriptionDepth + 1)
	{
		NSRange colon = [qualified rangeOfString:@":"];
		NSString *prefix = colon.location == NSNotFound ? nil : [qualified substringToIndex:colon.location];
		[_property release];
		_property = prefix ? [[self pathForName:name prefix:prefix uri:uri] retain] : nil;
		[_items release];
		_items = nil;
	}
	else if (_property && rdf && ([name isEqualToString:@"Seq"] || [name isEqualToString:@"Bag"]
			|| [name isEqualToString:@"Alt"]))
	{
		[_items release];
		_items = [[NSMutableArray alloc] init];
	}
}

- (void)parser:(NSXMLParser *)parser foundCharacters:(NSString *)string
{
	[_text appendString:string];
}

- (void)parser:(NSXMLParser *)parser didEndElement:(NSString *)name namespaceURI:(NSString *)uri
	qualifiedName:(NSString *)qualified
{
	if (_items && [uri isEqualToString:kRDFNamespace] && [name isEqualToString:@"li"])
		[_items addObject:[NSString stringWithString:_text]];
	else if (_property && _depth == _descriptionDepth + 1)
	{
		if (_items)
			[_values setObject:_items forKey:_property];
		else
			[_values setObject:[NSString stringWithString:_text] forKey:_property];
		[_property release];
		_property = nil;
	}
	else if (_depth == _descriptionDepth)
		_descriptionDepth = 0;
	_depth--;
	[_text setString:@""];
}

@end

// NULL for data that is not XMP with at least one property
CGImageMetadataRef CGImageMetadataCreateFromXMPData(CFDataRef data)
{
	if (!data || CFDataGetLength(data) == 0)
		return NULL;

	NSXMLParser *parser = [[NSXMLParser alloc] initWithData:(NSData *) data];
	ImageIOXMPReader *reader = [[ImageIOXMPReader alloc] init];
	[parser setShouldProcessNamespaces:YES];
	[parser setShouldReportNamespacePrefixes:YES];
	[parser setDelegate:reader];

	CGMutableImageMetadataRef metadata = NULL;
	if ([parser parse] && [reader->_values count] > 0)
	{
		metadata = CGImageMetadataCreateMutable();
		NSEnumerator *paths = [reader->_values keyEnumerator];
		NSString *path;
		while (metadata && (path = [paths nextObject]) != nil)
			CGImageMetadataSetValueWithPath(metadata, NULL, (CFStringRef) path,
				(CFTypeRef) [reader->_values objectForKey:path]);
	}
	[parser setDelegate:nil];
	[parser release];
	[reader release];
	return metadata;
}
