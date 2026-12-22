/* Copyright (c) 2008 Christopher J. W. Lloyd

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#include <CoreFoundation/CoreFoundation.h>
#include <ImageIO/CGImageProperties.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/imageio_documented_constants.m
const CFStringRef kCGImagePropertyIPTCExtAboutCvTerm = CFSTR("AboutCvTerm");
const CFStringRef kCGImagePropertyIPTCExtAboutCvTermCvId = CFSTR("AboutCvTermCvId");
const CFStringRef kCGImagePropertyIPTCExtAboutCvTermId = CFSTR("AboutCvTermId");
const CFStringRef kCGImagePropertyIPTCExtAboutCvTermName = CFSTR("AboutCvTermName");
const CFStringRef kCGImagePropertyIPTCExtAboutCvTermRefinedAbout = CFSTR("AboutCvTermRefinedAbout");
const CFStringRef kCGImagePropertyIPTCExtAddlModelInfo = CFSTR("AddlModelInfo");
const CFStringRef kCGImagePropertyIPTCExtArtworkCircaDateCreated = CFSTR("ArtworkCircaDateCreated");
const CFStringRef kCGImagePropertyIPTCExtArtworkContentDescription = CFSTR("ArtworkContentDescription");
const CFStringRef kCGImagePropertyIPTCExtArtworkContributionDescription = CFSTR("ArtworkContributionDescription");
const CFStringRef kCGImagePropertyIPTCExtArtworkCopyrightNotice = CFSTR("ArtworkCopyrightNotice");
const CFStringRef kCGImagePropertyIPTCExtArtworkCopyrightOwnerID = CFSTR("ArtworkCopyrightOwnerID");
const CFStringRef kCGImagePropertyIPTCExtArtworkCopyrightOwnerName = CFSTR("ArtworkCopyrightOwnerName");
const CFStringRef kCGImagePropertyIPTCExtArtworkCreator = CFSTR("ArtworkCreator");
const CFStringRef kCGImagePropertyIPTCExtArtworkCreatorID = CFSTR("ArtworkCreatorID");
const CFStringRef kCGImagePropertyIPTCExtArtworkDateCreated = CFSTR("ArtworkDateCreated");
const CFStringRef kCGImagePropertyIPTCExtArtworkLicensorID = CFSTR("ArtworkLicensorID");
const CFStringRef kCGImagePropertyIPTCExtArtworkLicensorName = CFSTR("ArtworkLicensorName");
const CFStringRef kCGImagePropertyIPTCExtArtworkOrObject = CFSTR("ArtworkOrObject");
const CFStringRef kCGImagePropertyIPTCExtArtworkPhysicalDescription = CFSTR("ArtworkPhysicalDescription");
const CFStringRef kCGImagePropertyIPTCExtArtworkSource = CFSTR("ArtworkSource");
const CFStringRef kCGImagePropertyIPTCExtArtworkSourceInvURL = CFSTR("ArtworkSourceInvURL");
const CFStringRef kCGImagePropertyIPTCExtArtworkSourceInventoryNo = CFSTR("ArtworkSourceInventoryNo");
const CFStringRef kCGImagePropertyIPTCExtArtworkStylePeriod = CFSTR("ArtworkStylePeriod");
const CFStringRef kCGImagePropertyIPTCExtArtworkTitle = CFSTR("ArtworkTitle");
const CFStringRef kCGImagePropertyIPTCExtAudioBitrate = CFSTR("AudioBitrate");
const CFStringRef kCGImagePropertyIPTCExtAudioBitrateMode = CFSTR("AudioBitrateMode");
const CFStringRef kCGImagePropertyIPTCExtAudioChannelCount = CFSTR("AudioChannelCount");
const CFStringRef kCGImagePropertyIPTCExtCircaDateCreated = CFSTR("CircaDateCreated");
const CFStringRef kCGImagePropertyIPTCExtContainerFormat = CFSTR("ContainerFormat");
const CFStringRef kCGImagePropertyIPTCExtContainerFormatIdentifier = CFSTR("ContainerFormatIdentifier");
const CFStringRef kCGImagePropertyIPTCExtContainerFormatName = CFSTR("ContainerFormatName");
const CFStringRef kCGImagePropertyIPTCExtContributor = CFSTR("Contributor");
const CFStringRef kCGImagePropertyIPTCExtContributorIdentifier = CFSTR("ContributorIdentifier");
const CFStringRef kCGImagePropertyIPTCExtContributorName = CFSTR("ContributorName");
const CFStringRef kCGImagePropertyIPTCExtContributorRole = CFSTR("ContributorRole");
const CFStringRef kCGImagePropertyIPTCExtControlledVocabularyTerm = CFSTR("ControlledVocabularyTerm");
const CFStringRef kCGImagePropertyIPTCExtCopyrightYear = CFSTR("CopyrightYear");
const CFStringRef kCGImagePropertyIPTCExtCreator = CFSTR("Creator");
const CFStringRef kCGImagePropertyIPTCExtCreatorIdentifier = CFSTR("CreatorIdentifier");
const CFStringRef kCGImagePropertyIPTCExtCreatorName = CFSTR("CreatorName");
const CFStringRef kCGImagePropertyIPTCExtCreatorRole = CFSTR("CreatorRole");
const CFStringRef kCGImagePropertyIPTCExtDataOnScreen = CFSTR("DataOnScreen");
const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegion = CFSTR("DataOnScreenRegion");
const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionD = CFSTR("DataOnScreenRegionD");
const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionH = CFSTR("DataOnScreenRegionH");
const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionText = CFSTR("DataOnScreenRegionText");
const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionUnit = CFSTR("DataOnScreenRegionUnit");
const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionW = CFSTR("DataOnScreenRegionW");
const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionX = CFSTR("DataOnScreenRegionX");
const CFStringRef kCGImagePropertyIPTCExtDataOnScreenRegionY = CFSTR("DataOnScreenRegionY");
const CFStringRef kCGImagePropertyIPTCExtDigitalImageGUID = CFSTR("DigitalImageGUID");
const CFStringRef kCGImagePropertyIPTCExtDigitalSourceFileType = CFSTR("DigitalSourceFileType");
const CFStringRef kCGImagePropertyIPTCExtDopesheet = CFSTR("Dopesheet");
const CFStringRef kCGImagePropertyIPTCExtDopesheetLink = CFSTR("DopesheetLink");
const CFStringRef kCGImagePropertyIPTCExtDopesheetLinkLink = CFSTR("DopesheetLinkLink");
const CFStringRef kCGImagePropertyIPTCExtDopesheetLinkLinkQualifier = CFSTR("DopesheetLinkLinkQualifier");
const CFStringRef kCGImagePropertyIPTCExtEmbdEncRightsExpr = CFSTR("EmbdEncRightsExpr");
const CFStringRef kCGImagePropertyIPTCExtEmbeddedEncodedRightsExpr = CFSTR("EmbeddedEncodedRightsExpr");
const CFStringRef kCGImagePropertyIPTCExtEmbeddedEncodedRightsExprLangID = CFSTR("EmbeddedEncodedRightsExprLangID");
const CFStringRef kCGImagePropertyIPTCExtEmbeddedEncodedRightsExprType = CFSTR("EmbeddedEncodedRightsExprType");
const CFStringRef kCGImagePropertyIPTCExtEpisode = CFSTR("Episode");
const CFStringRef kCGImagePropertyIPTCExtEpisodeIdentifier = CFSTR("EpisodeIdentifier");
const CFStringRef kCGImagePropertyIPTCExtEpisodeName = CFSTR("EpisodeName");
const CFStringRef kCGImagePropertyIPTCExtEpisodeNumber = CFSTR("EpisodeNumber");
const CFStringRef kCGImagePropertyIPTCExtEvent = CFSTR("Event");
const CFStringRef kCGImagePropertyIPTCExtExternalMetadataLink = CFSTR("ExternalMetadataLink");
const CFStringRef kCGImagePropertyIPTCExtFeedIdentifier = CFSTR("FeedIdentifier");
const CFStringRef kCGImagePropertyIPTCExtGenre = CFSTR("Genre");
const CFStringRef kCGImagePropertyIPTCExtGenreCvId = CFSTR("GenreCvId");
const CFStringRef kCGImagePropertyIPTCExtGenreCvTermId = CFSTR("GenreCvTermId");
const CFStringRef kCGImagePropertyIPTCExtGenreCvTermName = CFSTR("GenreCvTermName");
const CFStringRef kCGImagePropertyIPTCExtGenreCvTermRefinedAbout = CFSTR("GenreCvTermRefinedAbout");
const CFStringRef kCGImagePropertyIPTCExtHeadline = CFSTR("Headline");
const CFStringRef kCGImagePropertyIPTCExtIPTCLastEdited = CFSTR("IPTCLastEdited");
const CFStringRef kCGImagePropertyIPTCExtLinkedEncRightsExpr = CFSTR("LinkedEncRightsExpr");
const CFStringRef kCGImagePropertyIPTCExtLinkedEncodedRightsExpr = CFSTR("LinkedEncodedRightsExpr");
const CFStringRef kCGImagePropertyIPTCExtLinkedEncodedRightsExprLangID = CFSTR("LinkedEncodedRightsExprLangID");
const CFStringRef kCGImagePropertyIPTCExtLinkedEncodedRightsExprType = CFSTR("LinkedEncodedRightsExprType");
const CFStringRef kCGImagePropertyIPTCExtLocationCity = CFSTR("City");
const CFStringRef kCGImagePropertyIPTCExtLocationCountryCode = CFSTR("CountryCode");
const CFStringRef kCGImagePropertyIPTCExtLocationCountryName = CFSTR("CountryName");
const CFStringRef kCGImagePropertyIPTCExtLocationCreated = CFSTR("LocationCreated");
const CFStringRef kCGImagePropertyIPTCExtLocationIdentifier = CFSTR("Identifier");
const CFStringRef kCGImagePropertyIPTCExtLocationLocationId = CFSTR("LocationId");
const CFStringRef kCGImagePropertyIPTCExtLocationLocationName = CFSTR("LocationName");
const CFStringRef kCGImagePropertyIPTCExtLocationProvinceState = CFSTR("ProvinceState");
const CFStringRef kCGImagePropertyIPTCExtLocationShown = CFSTR("LocationShown");
const CFStringRef kCGImagePropertyIPTCExtLocationSublocation = CFSTR("Sublocation");
const CFStringRef kCGImagePropertyIPTCExtLocationWorldRegion = CFSTR("WorldRegion");
const CFStringRef kCGImagePropertyIPTCExtMaxAvailHeight = CFSTR("MaxAvailHeight");
const CFStringRef kCGImagePropertyIPTCExtMaxAvailWidth = CFSTR("MaxAvailWidth");
const CFStringRef kCGImagePropertyIPTCExtModelAge = CFSTR("ModelAge");
const CFStringRef kCGImagePropertyIPTCExtOrganisationInImageCode = CFSTR("OrganisationInImageCode");
const CFStringRef kCGImagePropertyIPTCExtOrganisationInImageName = CFSTR("OrganisationInImageName");
const CFStringRef kCGImagePropertyIPTCExtPersonHeard = CFSTR("PersonHeard");
const CFStringRef kCGImagePropertyIPTCExtPersonHeardIdentifier = CFSTR("PersonHeardIdentifier");
const CFStringRef kCGImagePropertyIPTCExtPersonHeardName = CFSTR("PersonHeardName");
const CFStringRef kCGImagePropertyIPTCExtPersonInImage = CFSTR("PersonInImage");
const CFStringRef kCGImagePropertyIPTCExtPersonInImageCharacteristic = CFSTR("PersonInImageCharacteristic");
const CFStringRef kCGImagePropertyIPTCExtPersonInImageCvTermCvId = CFSTR("PersonInImageCvTermCvId");
const CFStringRef kCGImagePropertyIPTCExtPersonInImageCvTermId = CFSTR("PersonInImageCvTermId");
const CFStringRef kCGImagePropertyIPTCExtPersonInImageCvTermName = CFSTR("PersonInImageCvTermName");
const CFStringRef kCGImagePropertyIPTCExtPersonInImageCvTermRefinedAbout = CFSTR("PersonInImageCvTermRefinedAbout");
const CFStringRef kCGImagePropertyIPTCExtPersonInImageDescription = CFSTR("PersonInImageDescription");
const CFStringRef kCGImagePropertyIPTCExtPersonInImageId = CFSTR("PersonInImageId");
const CFStringRef kCGImagePropertyIPTCExtPersonInImageName = CFSTR("PersonInImageName");
const CFStringRef kCGImagePropertyIPTCExtPersonInImageWDetails = CFSTR("PersonInImageWDetails");
const CFStringRef kCGImagePropertyIPTCExtProductInImage = CFSTR("ProductInImage");
const CFStringRef kCGImagePropertyIPTCExtProductInImageDescription = CFSTR("ProductInImageDescription");
const CFStringRef kCGImagePropertyIPTCExtProductInImageGTIN = CFSTR("ProductInImageGTIN");
const CFStringRef kCGImagePropertyIPTCExtProductInImageName = CFSTR("ProductInImageName");
const CFStringRef kCGImagePropertyIPTCExtPublicationEvent = CFSTR("PublicationEvent");
const CFStringRef kCGImagePropertyIPTCExtPublicationEventDate = CFSTR("PublicationEventDate");
const CFStringRef kCGImagePropertyIPTCExtPublicationEventIdentifier = CFSTR("PublicationEventIdentifier");
const CFStringRef kCGImagePropertyIPTCExtPublicationEventName = CFSTR("PublicationEventName");
const CFStringRef kCGImagePropertyIPTCExtRating = CFSTR("Rating");
const CFStringRef kCGImagePropertyIPTCExtRatingRatingRegion = CFSTR("RatingRatingRegion");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionCity = CFSTR("RatingRegionCity");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionCountryCode = CFSTR("RatingRegionCountryCode");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionCountryName = CFSTR("RatingRegionCountryName");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionGPSAltitude = CFSTR("RatingRegionGPSAltitude");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionGPSLatitude = CFSTR("RatingRegionGPSLatitude");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionGPSLongitude = CFSTR("RatingRegionGPSLongitude");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionIdentifier = CFSTR("RatingRegionIdentifier");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionLocationId = CFSTR("RatingRegionLocationId");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionLocationName = CFSTR("RatingRegionLocationName");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionProvinceState = CFSTR("RatingRegionProvinceState");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionSublocation = CFSTR("RatingRegionSublocation");
const CFStringRef kCGImagePropertyIPTCExtRatingRegionWorldRegion = CFSTR("RatingRegionWorldRegion");
const CFStringRef kCGImagePropertyIPTCExtRatingScaleMaxValue = CFSTR("RatingScaleMaxValue");
const CFStringRef kCGImagePropertyIPTCExtRatingScaleMinValue = CFSTR("RatingScaleMinValue");
const CFStringRef kCGImagePropertyIPTCExtRatingSourceLink = CFSTR("RatingSourceLink");
const CFStringRef kCGImagePropertyIPTCExtRatingValue = CFSTR("RatingValue");
const CFStringRef kCGImagePropertyIPTCExtRatingValueLogoLink = CFSTR("RatingValueLogoLink");
const CFStringRef kCGImagePropertyIPTCExtRegistryEntryRole = CFSTR("RegistryEntryRole");
const CFStringRef kCGImagePropertyIPTCExtRegistryID = CFSTR("RegistryID");
const CFStringRef kCGImagePropertyIPTCExtRegistryItemID = CFSTR("RegistryItemID");
const CFStringRef kCGImagePropertyIPTCExtRegistryOrganisationID = CFSTR("RegistryOrganisationID");
const CFStringRef kCGImagePropertyIPTCExtReleaseReady = CFSTR("ReleaseReady");
const CFStringRef kCGImagePropertyIPTCExtSeason = CFSTR("Season");
const CFStringRef kCGImagePropertyIPTCExtSeasonIdentifier = CFSTR("SeasonIdentifier");
const CFStringRef kCGImagePropertyIPTCExtSeasonName = CFSTR("SeasonName");
const CFStringRef kCGImagePropertyIPTCExtSeasonNumber = CFSTR("SeasonNumber");
const CFStringRef kCGImagePropertyIPTCExtSeries = CFSTR("Series");
const CFStringRef kCGImagePropertyIPTCExtSeriesIdentifier = CFSTR("SeriesIdentifier");
const CFStringRef kCGImagePropertyIPTCExtSeriesName = CFSTR("SeriesName");
const CFStringRef kCGImagePropertyIPTCExtShownEvent = CFSTR("ShownEvent");
const CFStringRef kCGImagePropertyIPTCExtShownEventIdentifier = CFSTR("ShownEventIdentifier");
const CFStringRef kCGImagePropertyIPTCExtShownEventName = CFSTR("ShownEventName");
const CFStringRef kCGImagePropertyIPTCExtStorylineIdentifier = CFSTR("StorylineIdentifier");
const CFStringRef kCGImagePropertyIPTCExtStreamReady = CFSTR("StreamReady");
const CFStringRef kCGImagePropertyIPTCExtStylePeriod = CFSTR("StylePeriod");
const CFStringRef kCGImagePropertyIPTCExtSupplyChainSource = CFSTR("SupplyChainSource");
const CFStringRef kCGImagePropertyIPTCExtSupplyChainSourceIdentifier = CFSTR("SupplyChainSourceIdentifier");
const CFStringRef kCGImagePropertyIPTCExtSupplyChainSourceName = CFSTR("SupplyChainSourceName");
const CFStringRef kCGImagePropertyIPTCExtTemporalCoverage = CFSTR("TemporalCoverage");
const CFStringRef kCGImagePropertyIPTCExtTemporalCoverageFrom = CFSTR("TemporalCoverageFrom");
const CFStringRef kCGImagePropertyIPTCExtTemporalCoverageTo = CFSTR("TemporalCoverageTo");
const CFStringRef kCGImagePropertyIPTCExtTranscript = CFSTR("Transcript");
const CFStringRef kCGImagePropertyIPTCExtTranscriptLink = CFSTR("TranscriptLink");
const CFStringRef kCGImagePropertyIPTCExtTranscriptLinkLink = CFSTR("TranscriptLinkLink");
const CFStringRef kCGImagePropertyIPTCExtTranscriptLinkLinkQualifier = CFSTR("TranscriptLinkLinkQualifier");
const CFStringRef kCGImagePropertyIPTCExtVideoBitrate = CFSTR("VideoBitrate");
const CFStringRef kCGImagePropertyIPTCExtVideoBitrateMode = CFSTR("VideoBitrateMode");
const CFStringRef kCGImagePropertyIPTCExtVideoDisplayAspectRatio = CFSTR("VideoDisplayAspectRatio");
const CFStringRef kCGImagePropertyIPTCExtVideoEncodingProfile = CFSTR("VideoEncodingProfile");
const CFStringRef kCGImagePropertyIPTCExtVideoShotType = CFSTR("VideoShotType");
const CFStringRef kCGImagePropertyIPTCExtVideoShotTypeIdentifier = CFSTR("VideoShotTypeIdentifier");
const CFStringRef kCGImagePropertyIPTCExtVideoShotTypeName = CFSTR("VideoShotTypeName");
const CFStringRef kCGImagePropertyIPTCExtVideoStreamsCount = CFSTR("VideoStreamsCount");
const CFStringRef kCGImagePropertyIPTCExtVisualColor = CFSTR("VisualColor");
const CFStringRef kCGImagePropertyIPTCExtWorkflowTag = CFSTR("WorkflowTag");
const CFStringRef kCGImagePropertyIPTCExtWorkflowTagCvId = CFSTR("WorkflowTagCvId");
const CFStringRef kCGImagePropertyIPTCExtWorkflowTagCvTermId = CFSTR("WorkflowTagCvTermId");
const CFStringRef kCGImagePropertyIPTCExtWorkflowTagCvTermName = CFSTR("WorkflowTagCvTermName");
const CFStringRef kCGImagePropertyIPTCExtWorkflowTagCvTermRefinedAbout = CFSTR("WorkflowTagCvTermRefinedAbout");
const CFStringRef kCGImagePropertyIPTCActionAdvised = CFSTR("ActionAdvised");
const CFStringRef kCGImagePropertyIPTCByline = CFSTR("Byline");
const CFStringRef kCGImagePropertyIPTCBylineTitle = CFSTR("BylineTitle");
const CFStringRef kCGImagePropertyIPTCCaptionAbstract = CFSTR("Caption/Abstract");
const CFStringRef kCGImagePropertyIPTCCategory = CFSTR("Category");
const CFStringRef kCGImagePropertyIPTCContact = CFSTR("Contact");
const CFStringRef kCGImagePropertyIPTCContactInfoAddress = CFSTR("CiAdrExtadr");
const CFStringRef kCGImagePropertyIPTCContactInfoCity = CFSTR("CiAdrCity");
const CFStringRef kCGImagePropertyIPTCContactInfoCountry = CFSTR("CiAdrCtry");
const CFStringRef kCGImagePropertyIPTCContactInfoEmails = CFSTR("CiEmailWork");
const CFStringRef kCGImagePropertyIPTCContactInfoPhones = CFSTR("CiTelWork");
const CFStringRef kCGImagePropertyIPTCContactInfoPostalCode = CFSTR("CiAdrPcode");
const CFStringRef kCGImagePropertyIPTCContactInfoStateProvince = CFSTR("CiAdrRegion");
const CFStringRef kCGImagePropertyIPTCContactInfoWebURLs = CFSTR("CiUrlWork");
const CFStringRef kCGImagePropertyIPTCContentLocationCode = CFSTR("ContentLocationCode");
const CFStringRef kCGImagePropertyIPTCContentLocationName = CFSTR("ContentLocationName");
const CFStringRef kCGImagePropertyIPTCCopyrightNotice = CFSTR("CopyrightNotice");
const CFStringRef kCGImagePropertyIPTCCountryPrimaryLocationCode = CFSTR("Country/PrimaryLocationCode");
const CFStringRef kCGImagePropertyIPTCCountryPrimaryLocationName = CFSTR("Country/PrimaryLocationName");
const CFStringRef kCGImagePropertyIPTCCreatorContactInfo = CFSTR("CreatorContactInfo");
const CFStringRef kCGImagePropertyIPTCDigitalCreationTime = CFSTR("DigitalCreationTime");
const CFStringRef kCGImagePropertyIPTCEditStatus = CFSTR("EditStatus");
const CFStringRef kCGImagePropertyIPTCEditorialUpdate = CFSTR("EditorialUpdate");
const CFStringRef kCGImagePropertyIPTCExpirationDate = CFSTR("ExpirationDate");
const CFStringRef kCGImagePropertyIPTCExpirationTime = CFSTR("ExpirationTime");
const CFStringRef kCGImagePropertyIPTCHeadline = CFSTR("Headline");
const CFStringRef kCGImagePropertyIPTCImageOrientation = CFSTR("ImageOrientation");
const CFStringRef kCGImagePropertyIPTCImageType = CFSTR("ImageType");
const CFStringRef kCGImagePropertyIPTCLanguageIdentifier = CFSTR("LanguageIdentifier");
const CFStringRef kCGImagePropertyIPTCObjectAttributeReference = CFSTR("ObjectAttributeReference");
const CFStringRef kCGImagePropertyIPTCObjectCycle = CFSTR("ObjectCycle");
const CFStringRef kCGImagePropertyIPTCObjectName = CFSTR("ObjectName");
const CFStringRef kCGImagePropertyIPTCObjectTypeReference = CFSTR("ObjectTypeReference");
const CFStringRef kCGImagePropertyIPTCOriginalTransmissionReference = CFSTR("OriginalTransmissionReference");
const CFStringRef kCGImagePropertyIPTCOriginatingProgram = CFSTR("OriginatingProgram");
const CFStringRef kCGImagePropertyIPTCProgramVersion = CFSTR("ProgramVersion");
const CFStringRef kCGImagePropertyIPTCProvinceState = CFSTR("Province/State");
const CFStringRef kCGImagePropertyIPTCReferenceDate = CFSTR("ReferenceDate");
const CFStringRef kCGImagePropertyIPTCReferenceNumber = CFSTR("ReferenceNumber");
const CFStringRef kCGImagePropertyIPTCReferenceService = CFSTR("ReferenceService");
const CFStringRef kCGImagePropertyIPTCReleaseDate = CFSTR("ReleaseDate");
const CFStringRef kCGImagePropertyIPTCReleaseTime = CFSTR("ReleaseTime");
const CFStringRef kCGImagePropertyIPTCRightsUsageTerms = CFSTR("UsageTerms");
const CFStringRef kCGImagePropertyIPTCScene = CFSTR("Scene");
const CFStringRef kCGImagePropertyIPTCSource = CFSTR("Source");
const CFStringRef kCGImagePropertyIPTCSpecialInstructions = CFSTR("SpecialInstructions");
const CFStringRef kCGImagePropertyIPTCStarRating = CFSTR("StarRating");
const CFStringRef kCGImagePropertyIPTCSubjectReference = CFSTR("SubjectReference");
const CFStringRef kCGImagePropertyIPTCSupplementalCategory = CFSTR("SupplementalCategory");
const CFStringRef kCGImagePropertyIPTCTimeCreated = CFSTR("TimeCreated");
const CFStringRef kCGImagePropertyIPTCUrgency = CFSTR("Urgency");
const CFStringRef kCGImagePropertyIPTCWriterEditor = CFSTR("Writer/Editor");
const CFStringRef kCGImagePropertyGPSAltitude = CFSTR("Altitude");
const CFStringRef kCGImagePropertyGPSAltitudeRef = CFSTR("AltitudeRef");
const CFStringRef kCGImagePropertyGPSAreaInformation = CFSTR("AreaInformation");
const CFStringRef kCGImagePropertyGPSDOP = CFSTR("DOP");
const CFStringRef kCGImagePropertyGPSDateStamp = CFSTR("DateStamp");
const CFStringRef kCGImagePropertyGPSDestBearing = CFSTR("DestBearing");
const CFStringRef kCGImagePropertyGPSDestBearingRef = CFSTR("DestBearingRef");
const CFStringRef kCGImagePropertyGPSDestDistance = CFSTR("DestDistance");
const CFStringRef kCGImagePropertyGPSDestDistanceRef = CFSTR("DestDistanceRef");
const CFStringRef kCGImagePropertyGPSDestLatitude = CFSTR("DestLatitude");
const CFStringRef kCGImagePropertyGPSDestLatitudeRef = CFSTR("DestLatitudeRef");
const CFStringRef kCGImagePropertyGPSDestLongitude = CFSTR("DestLongitude");
const CFStringRef kCGImagePropertyGPSDestLongitudeRef = CFSTR("DestLongitudeRef");
const CFStringRef kCGImagePropertyGPSDifferental = CFSTR("Differential");
const CFStringRef kCGImagePropertyGPSHPositioningError = CFSTR("HPositioningError");
const CFStringRef kCGImagePropertyGPSImgDirection = CFSTR("ImgDirection");
const CFStringRef kCGImagePropertyGPSImgDirectionRef = CFSTR("ImgDirectionRef");
const CFStringRef kCGImagePropertyGPSMapDatum = CFSTR("MapDatum");
const CFStringRef kCGImagePropertyGPSMeasureMode = CFSTR("MeasureMode");
const CFStringRef kCGImagePropertyGPSProcessingMethod = CFSTR("ProcessingMethod");
const CFStringRef kCGImagePropertyGPSSatellites = CFSTR("Satellites");
const CFStringRef kCGImagePropertyGPSSpeed = CFSTR("Speed");
const CFStringRef kCGImagePropertyGPSSpeedRef = CFSTR("SpeedRef");
const CFStringRef kCGImagePropertyGPSStatus = CFSTR("Status");
const CFStringRef kCGImagePropertyGPSTimeStamp = CFSTR("TimeStamp");
const CFStringRef kCGImagePropertyGPSTrack = CFSTR("Track");
const CFStringRef kCGImagePropertyGPSTrackRef = CFSTR("TrackRef");
const CFStringRef kCGImagePropertyGPSVersion = CFSTR("GPSVersion");
const CFStringRef kCGImagePropertyExifApertureValue = CFSTR("ApertureValue");
const CFStringRef kCGImagePropertyExifAuxDictionary = CFSTR("{ExifAux}");
const CFStringRef kCGImagePropertyExifAuxFirmware = CFSTR("Firmware");
const CFStringRef kCGImagePropertyExifAuxFlashCompensation = CFSTR("FlashCompensation");
const CFStringRef kCGImagePropertyExifAuxImageNumber = CFSTR("ImageNumber");
const CFStringRef kCGImagePropertyExifAuxLensID = CFSTR("LensID");
const CFStringRef kCGImagePropertyExifAuxLensInfo = CFSTR("LensInfo");
const CFStringRef kCGImagePropertyExifAuxLensModel = CFSTR("LensModel");
const CFStringRef kCGImagePropertyExifAuxLensSerialNumber = CFSTR("LensSerialNumber");
const CFStringRef kCGImagePropertyExifAuxOwnerName = CFSTR("OwnerName");
const CFStringRef kCGImagePropertyExifAuxSerialNumber = CFSTR("SerialNumber");
const CFStringRef kCGImagePropertyExifBodySerialNumber = CFSTR("BodySerialNumber");
const CFStringRef kCGImagePropertyExifBrightnessValue = CFSTR("BrightnessValue");
const CFStringRef kCGImagePropertyExifCFAPattern = CFSTR("CFAPattern");
const CFStringRef kCGImagePropertyExifCameraOwnerName = CFSTR("CameraOwnerName");
const CFStringRef kCGImagePropertyExifColorSpace = CFSTR("ColorSpace");
const CFStringRef kCGImagePropertyExifComponentsConfiguration = CFSTR("ComponentsConfiguration");
const CFStringRef kCGImagePropertyExifCompositeImage = CFSTR("CompositeImage");
const CFStringRef kCGImagePropertyExifCompressedBitsPerPixel = CFSTR("CompressedBitsPerPixel");
const CFStringRef kCGImagePropertyExifContrast = CFSTR("Contrast");
const CFStringRef kCGImagePropertyExifCustomRendered = CFSTR("CustomRendered");
const CFStringRef kCGImagePropertyExifDeviceSettingDescription = CFSTR("DeviceSettingDescription");
const CFStringRef kCGImagePropertyExifDigitalZoomRatio = CFSTR("DigitalZoomRatio");
const CFStringRef kCGImagePropertyExifExposureBiasValue = CFSTR("ExposureBiasValue");
const CFStringRef kCGImagePropertyExifExposureIndex = CFSTR("ExposureIndex");
const CFStringRef kCGImagePropertyExifExposureMode = CFSTR("ExposureMode");
const CFStringRef kCGImagePropertyExifExposureProgram = CFSTR("ExposureProgram");
const CFStringRef kCGImagePropertyExifFNumber = CFSTR("FNumber");
const CFStringRef kCGImagePropertyExifFileSource = CFSTR("FileSource");
const CFStringRef kCGImagePropertyExifFlash = CFSTR("Flash");
const CFStringRef kCGImagePropertyExifFlashEnergy = CFSTR("FlashEnergy");
const CFStringRef kCGImagePropertyExifFlashPixVersion = CFSTR("FlashPixVersion");
const CFStringRef kCGImagePropertyExifFocalLenIn35mmFilm = CFSTR("FocalLenIn35mmFilm");
const CFStringRef kCGImagePropertyExifFocalLength = CFSTR("FocalLength");
const CFStringRef kCGImagePropertyExifFocalPlaneResolutionUnit = CFSTR("FocalPlaneResolutionUnit");
const CFStringRef kCGImagePropertyExifFocalPlaneXResolution = CFSTR("FocalPlaneXResolution");
const CFStringRef kCGImagePropertyExifFocalPlaneYResolution = CFSTR("FocalPlaneYResolution");
const CFStringRef kCGImagePropertyExifGainControl = CFSTR("GainControl");
const CFStringRef kCGImagePropertyExifGamma = CFSTR("Gamma");
const CFStringRef kCGImagePropertyExifISOSpeed = CFSTR("ISOSpeed");
const CFStringRef kCGImagePropertyExifISOSpeedLatitudeyyy = CFSTR("ISOSpeedLatitudeyyy");
const CFStringRef kCGImagePropertyExifISOSpeedLatitudezzz = CFSTR("ISOSpeedLatitudezzz");
const CFStringRef kCGImagePropertyExifImageUniqueID = CFSTR("ImageUniqueID");
const CFStringRef kCGImagePropertyExifLensMake = CFSTR("LensMake");
const CFStringRef kCGImagePropertyExifLensModel = CFSTR("LensModel");
const CFStringRef kCGImagePropertyExifLensSerialNumber = CFSTR("LensSerialNumber");
const CFStringRef kCGImagePropertyExifLensSpecification = CFSTR("LensSpecification");
const CFStringRef kCGImagePropertyExifLightSource = CFSTR("LightSource");
const CFStringRef kCGImagePropertyExifMakerNote = CFSTR("MakerNote");
const CFStringRef kCGImagePropertyExifMaxApertureValue = CFSTR("MaxApertureValue");
const CFStringRef kCGImagePropertyExifMeteringMode = CFSTR("MeteringMode");
const CFStringRef kCGImagePropertyExifOECF = CFSTR("OECF");
const CFStringRef kCGImagePropertyExifOffsetTime = CFSTR("OffsetTime");
const CFStringRef kCGImagePropertyExifOffsetTimeDigitized = CFSTR("OffsetTimeDigitized");
const CFStringRef kCGImagePropertyExifRecommendedExposureIndex = CFSTR("RecommendedExposureIndex");
const CFStringRef kCGImagePropertyExifRelatedSoundFile = CFSTR("RelatedSoundFile");
const CFStringRef kCGImagePropertyExifSaturation = CFSTR("Saturation");
const CFStringRef kCGImagePropertyExifSceneCaptureType = CFSTR("SceneCaptureType");
const CFStringRef kCGImagePropertyExifSceneType = CFSTR("SceneType");
const CFStringRef kCGImagePropertyExifSensingMethod = CFSTR("SensingMethod");
const CFStringRef kCGImagePropertyExifSensitivityType = CFSTR("SensitivityType");
const CFStringRef kCGImagePropertyExifSharpness = CFSTR("Sharpness");
const CFStringRef kCGImagePropertyExifShutterSpeedValue = CFSTR("ShutterSpeedValue");
const CFStringRef kCGImagePropertyExifSourceExposureTimesOfCompositeImage = CFSTR("SourceExposureTimesOfCompositeImage");
const CFStringRef kCGImagePropertyExifSourceImageNumberOfCompositeImage = CFSTR("SourceImageNumberOfCompositeImage");
const CFStringRef kCGImagePropertyExifSpatialFrequencyResponse = CFSTR("SpatialFrequencyResponse");
const CFStringRef kCGImagePropertyExifSpectralSensitivity = CFSTR("SpectralSensitivity");
const CFStringRef kCGImagePropertyExifStandardOutputSensitivity = CFSTR("StandardOutputSensitivity");
const CFStringRef kCGImagePropertyExifSubjectArea = CFSTR("SubjectArea");
const CFStringRef kCGImagePropertyExifSubjectDistRange = CFSTR("SubjectDistRange");
const CFStringRef kCGImagePropertyExifSubjectDistance = CFSTR("SubjectDistance");
const CFStringRef kCGImagePropertyExifSubjectLocation = CFSTR("SubjectLocation");
const CFStringRef kCGImagePropertyExifSubsecTime = CFSTR("SubsecTime");
const CFStringRef kCGImagePropertyExifSubsecTimeDigitized = CFSTR("SubsecTimeDigitized");
const CFStringRef kCGImagePropertyExifSubsecTimeOrginal = CFSTR("SubsecTimeOriginal");
const CFStringRef kCGImagePropertyExifSubsecTimeOriginal = CFSTR("SubsecTimeOriginal");
const CFStringRef kCGImagePropertyExifVersion = CFSTR("ExifVersion");
const CFStringRef kCGImagePropertyExifWhiteBalance = CFSTR("WhiteBalance");
const CFStringRef kCGImagePropertyDNGActiveArea = CFSTR("ActiveArea");
const CFStringRef kCGImagePropertyDNGAnalogBalance = CFSTR("AnalogBalance");
const CFStringRef kCGImagePropertyDNGAntiAliasStrength = CFSTR("AntiAliasStrength");
const CFStringRef kCGImagePropertyDNGAsShotICCProfile = CFSTR("AsShotICCProfile");
const CFStringRef kCGImagePropertyDNGAsShotNeutral = CFSTR("AsShotNeutral");
const CFStringRef kCGImagePropertyDNGAsShotPreProfileMatrix = CFSTR("AsShotPreProfileMatrix");
const CFStringRef kCGImagePropertyDNGAsShotProfileName = CFSTR("AsShotProfileName");
const CFStringRef kCGImagePropertyDNGAsShotWhiteXY = CFSTR("AsShotWhiteXY");
const CFStringRef kCGImagePropertyDNGBackwardVersion = CFSTR("DNGBackwardVersion");
const CFStringRef kCGImagePropertyDNGBaselineExposure = CFSTR("BaselineExposure");
const CFStringRef kCGImagePropertyDNGBaselineExposureOffset = CFSTR("BaselineExposureOffset");
const CFStringRef kCGImagePropertyDNGBaselineNoise = CFSTR("BaselineNoise");
const CFStringRef kCGImagePropertyDNGBaselineSharpness = CFSTR("BaselineSharpness");
const CFStringRef kCGImagePropertyDNGBayerGreenSplit = CFSTR("BayerGreenSplit");
const CFStringRef kCGImagePropertyDNGBestQualityScale = CFSTR("BestQualityScale");
const CFStringRef kCGImagePropertyDNGBlackLevel = CFSTR("BlackLevel");
const CFStringRef kCGImagePropertyDNGBlackLevelDeltaH = CFSTR("BlackLevelDeltaH");
const CFStringRef kCGImagePropertyDNGBlackLevelDeltaV = CFSTR("BlackLevelDeltaV");
const CFStringRef kCGImagePropertyDNGBlackLevelRepeatDim = CFSTR("BlackLevelRepeatDim");
const CFStringRef kCGImagePropertyDNGCFALayout = CFSTR("CFALayout");
const CFStringRef kCGImagePropertyDNGCFAPlaneColor = CFSTR("CFAPlaneColor");
const CFStringRef kCGImagePropertyDNGCalibrationIlluminant1 = CFSTR("CalibrationIlluminant1");
const CFStringRef kCGImagePropertyDNGCalibrationIlluminant2 = CFSTR("CalibrationIlluminant2");
const CFStringRef kCGImagePropertyDNGCameraCalibration1 = CFSTR("CameraCalibration1");
const CFStringRef kCGImagePropertyDNGCameraCalibration2 = CFSTR("CameraCalibration2");
const CFStringRef kCGImagePropertyDNGCameraCalibrationSignature = CFSTR("CameraCalibrationSignature");
const CFStringRef kCGImagePropertyDNGCameraSerialNumber = CFSTR("CameraSerialNumber");
const CFStringRef kCGImagePropertyDNGChromaBlurRadius = CFSTR("ChromaBlurRadius");
const CFStringRef kCGImagePropertyDNGColorMatrix1 = CFSTR("ColorMatrix1");
const CFStringRef kCGImagePropertyDNGColorMatrix2 = CFSTR("ColorMatrix2");
const CFStringRef kCGImagePropertyDNGColorimetricReference = CFSTR("ColorimetricReference");
const CFStringRef kCGImagePropertyDNGCurrentICCProfile = CFSTR("CurrentICCProfile");
const CFStringRef kCGImagePropertyDNGCurrentPreProfileMatrix = CFSTR("CurrentPreProfileMatrix");
const CFStringRef kCGImagePropertyDNGDefaultBlackRender = CFSTR("DefaultBlackRender");
const CFStringRef kCGImagePropertyDNGDefaultCropOrigin = CFSTR("DefaultCropOrigin");
const CFStringRef kCGImagePropertyDNGDefaultCropSize = CFSTR("DefaultCropSize");
const CFStringRef kCGImagePropertyDNGDefaultScale = CFSTR("DefaultScale");
const CFStringRef kCGImagePropertyDNGDefaultUserCrop = CFSTR("DefaultUserCrop");
const CFStringRef kCGImagePropertyDNGDictionary = CFSTR("{DNG}");
const CFStringRef kCGImagePropertyDNGExtraCameraProfiles = CFSTR("ExtraCameraProfiles");
const CFStringRef kCGImagePropertyDNGFixVignetteRadial = CFSTR("FixVignetteRadial");
const CFStringRef kCGImagePropertyDNGForwardMatrix1 = CFSTR("ForwardMatrix1");
const CFStringRef kCGImagePropertyDNGForwardMatrix2 = CFSTR("ForwardMatrix2");
const CFStringRef kCGImagePropertyDNGLensInfo = CFSTR("LensInfo");
const CFStringRef kCGImagePropertyDNGLinearResponseLimit = CFSTR("LinearResponseLimit");
const CFStringRef kCGImagePropertyDNGLinearizationTable = CFSTR("LinearizationTable");
const CFStringRef kCGImagePropertyDNGLocalizedCameraModel = CFSTR("LocalizedCameraModel");
const CFStringRef kCGImagePropertyDNGMakerNoteSafety = CFSTR("MakerNoteSafety");
const CFStringRef kCGImagePropertyDNGMaskedAreas = CFSTR("MaskedAreas");
const CFStringRef kCGImagePropertyDNGNewRawImageDigest = CFSTR("NewRawImageDigest");
const CFStringRef kCGImagePropertyDNGNoiseProfile = CFSTR("NoiseProfile");
const CFStringRef kCGImagePropertyDNGNoiseReductionApplied = CFSTR("NoiseReductionApplied");
const CFStringRef kCGImagePropertyDNGOpcodeList1 = CFSTR("OpcodeList1");
const CFStringRef kCGImagePropertyDNGOpcodeList2 = CFSTR("DNGOpcodeList2");
const CFStringRef kCGImagePropertyDNGOpcodeList3 = CFSTR("DNGOpcodeList3");
const CFStringRef kCGImagePropertyDNGOriginalBestQualityFinalSize = CFSTR("OriginalBestQualityFinalSize");
const CFStringRef kCGImagePropertyDNGOriginalDefaultCropSize = CFSTR("OriginalDefaultCropSize");
const CFStringRef kCGImagePropertyDNGOriginalDefaultFinalSize = CFSTR("OriginalDefaultFinalSize");
const CFStringRef kCGImagePropertyDNGOriginalRawFileData = CFSTR("OriginalRawFileData");
const CFStringRef kCGImagePropertyDNGOriginalRawFileDigest = CFSTR("OriginalRawFileDigest");
const CFStringRef kCGImagePropertyDNGOriginalRawFileName = CFSTR("OriginalRawFileName");
const CFStringRef kCGImagePropertyDNGPreviewApplicationName = CFSTR("PreviewApplicationName");
const CFStringRef kCGImagePropertyDNGPreviewApplicationVersion = CFSTR("PreviewApplicationVersion");
const CFStringRef kCGImagePropertyDNGPreviewColorSpace = CFSTR("PreviewColorSpace");
const CFStringRef kCGImagePropertyDNGPreviewDateTime = CFSTR("PreviewDateTime");
const CFStringRef kCGImagePropertyDNGPreviewSettingsDigest = CFSTR("PreviewSettingsDigest");
const CFStringRef kCGImagePropertyDNGPreviewSettingsName = CFSTR("PreviewSettingsName");
const CFStringRef kCGImagePropertyDNGPrivateData = CFSTR("DNGPrivateData");
const CFStringRef kCGImagePropertyDNGProfileCalibrationSignature = CFSTR("ProfileCalibrationSignature");
const CFStringRef kCGImagePropertyDNGProfileCopyright = CFSTR("ProfileCopyright");
const CFStringRef kCGImagePropertyDNGProfileEmbedPolicy = CFSTR("ProfileEmbedPolicy");
const CFStringRef kCGImagePropertyDNGProfileHueSatMapData1 = CFSTR("ProfileHueSatMapData1");
const CFStringRef kCGImagePropertyDNGProfileHueSatMapData2 = CFSTR("ProfileHueSatMapData2");
const CFStringRef kCGImagePropertyDNGProfileHueSatMapDims = CFSTR("ProfileHueSatMapDims");
const CFStringRef kCGImagePropertyDNGProfileHueSatMapEncoding = CFSTR("ProfileHueSatMapEncoding");
const CFStringRef kCGImagePropertyDNGProfileLookTableData = CFSTR("ProfileLookTableData");
const CFStringRef kCGImagePropertyDNGProfileLookTableDims = CFSTR("ProfileLookTableDims");
const CFStringRef kCGImagePropertyDNGProfileLookTableEncoding = CFSTR("ProfileLookTableEncoding");
const CFStringRef kCGImagePropertyDNGProfileName = CFSTR("DNGProfileName");
const CFStringRef kCGImagePropertyDNGProfileToneCurve = CFSTR("ProfileToneCurve");
const CFStringRef kCGImagePropertyDNGRawDataUniqueID = CFSTR("DNGRawDataUniqueID");
const CFStringRef kCGImagePropertyDNGRawImageDigest = CFSTR("RawImageDigest");
const CFStringRef kCGImagePropertyDNGRawToPreviewGain = CFSTR("RawToPreviewGain");
const CFStringRef kCGImagePropertyDNGReductionMatrix1 = CFSTR("ReductionMatrix1");
const CFStringRef kCGImagePropertyDNGReductionMatrix2 = CFSTR("ReductionMatrix2");
const CFStringRef kCGImagePropertyDNGRowInterleaveFactor = CFSTR("RowInterleaveFactor");
const CFStringRef kCGImagePropertyDNGShadowScale = CFSTR("ShadowScale");
const CFStringRef kCGImagePropertyDNGSubTileBlockSize = CFSTR("SubTileBlockSize");
const CFStringRef kCGImagePropertyDNGUniqueCameraModel = CFSTR("UniqueCameraModel");
const CFStringRef kCGImagePropertyDNGVersion = CFSTR("DNGVersion");
const CFStringRef kCGImagePropertyDNGWarpFisheye = CFSTR("WarpFisheye");
const CFStringRef kCGImagePropertyDNGWarpRectilinear = CFSTR("WarpRectilinear");
const CFStringRef kCGImagePropertyDNGWhiteLevel = CFSTR("WhiteLevel");

const CFStringRef kCGImagePropertyPixelHeight=(CFStringRef)@"PixelHeight";
const CFStringRef kCGImagePropertyOrientation=(CFStringRef)@"Orientation";

const CFStringRef kCGImagePropertyTIFFDictionary=(CFStringRef)@"{TIFF}";
const CFStringRef kCGImagePropertyExifDictionary=(CFStringRef)@"{Exif}";

const CFStringRef kCGImagePropertyTIFFXResolution=(CFStringRef)@"XResolution";
const CFStringRef kCGImagePropertyTIFFYResolution=(CFStringRef)@"YResolution";
const CFStringRef kCGImagePropertyTIFFOrientation=(CFStringRef)@"Orientation";

const CFStringRef kCGImagePropertyDPIHeight = CFSTR("DPIHeight");
const CFStringRef kCGImagePropertyDPIWidth = CFSTR("DPIWidth");
const CFStringRef kCGImagePropertyPixelWidth = CFSTR("PixelWidth");
const CFStringRef kCGImagePropertyPNGDictionary = CFSTR("{PNG}");
const CFStringRef kCGImagePropertyPNGGamma = CFSTR("Gamma");
const CFStringRef kCGImagePropertyGIFDelayTime = CFSTR("DelayTime");
const CFStringRef kCGImagePropertyGIFDictionary = CFSTR("{GIF}");
const CFStringRef kCGImagePropertyGIFLoopCount = CFSTR("LoopCount");
const CFStringRef kCGImagePropertyGIFUnclampedDelayTime = CFSTR("UnclampedDelayTime");
const CFStringRef kCGImagePropertyGIFHasGlobalColorMap = CFSTR("HasGlobalColorMap");
const CFStringRef kCGImagePropertyGIFImageColorMap = CFSTR("ImageColorMap");

const CFStringRef kCGImagePropertyIPTCDictionary = CFSTR("{IPTC}");
const CFStringRef kCGImagePropertyIPTCKeywords = CFSTR("Keywords");

const CFStringRef kCGImagePropertyHasAlpha = CFSTR("HasAlpha");
const CFStringRef kCGImagePropertyProfileName = CFSTR("ProfileName"); // guessed value

const CFStringRef kCGImagePropertyAPNGDelayTime = CFSTR("DelayTime");
const CFStringRef kCGImagePropertyAPNGLoopCount = CFSTR("LoopCount");
const CFStringRef kCGImagePropertyAPNGUnclampedDelayTime = CFSTR("UnclampedDelayTime");

const CFStringRef kCGImageMetadataNamespaceExif = CFSTR("http://ns.adobe.com/exif/1.0/");
const CFStringRef kCGImageMetadataPrefixExif = CFSTR("exif");
const CFStringRef kCGImagePropertyPNGAuthor = CFSTR("Author");
const CFStringRef kCGImagePropertyPNGDescription = CFSTR("Description");

// The documentation names these keys but not their strings. The strings were
// read from the constants on macOS 26.7.3: a dictionary key is the key name
// without its kCGImageProperty<Dictionary> prefix, a dictionary is "{Name}",
// and the IPTC Ext keys drop "Ext" and "ExtLocation".
// Test: tests/src/imageio_property_names.c
const CFStringRef kCGImagePropertyWidth = CFSTR("Width");
const CFStringRef kCGImagePropertyHeight = CFSTR("Height");
const CFStringRef kCGImagePropertyDepth = CFSTR("Depth");
const CFStringRef kCGImagePropertyPixelFormat = CFSTR("PixelFormat");
const CFStringRef kCGImagePropertyColorModel = CFSTR("ColorModel");
const CFStringRef kCGImagePropertyColorModelRGB = CFSTR("RGB");
const CFStringRef kCGImagePropertyColorModelGray = CFSTR("Gray");
const CFStringRef kCGImagePropertyColorModelCMYK = CFSTR("CMYK");
const CFStringRef kCGImagePropertyGPSDictionary = CFSTR("{GPS}");
const CFStringRef kCGImagePropertyGPSLatitude = CFSTR("Latitude");
const CFStringRef kCGImagePropertyGPSLatitudeRef = CFSTR("LatitudeRef");
const CFStringRef kCGImagePropertyGPSLongitude = CFSTR("Longitude");
const CFStringRef kCGImagePropertyGPSLongitudeRef = CFSTR("LongitudeRef");
const CFStringRef kCGImagePropertyExifDateTimeOriginal = CFSTR("DateTimeOriginal");
const CFStringRef kCGImagePropertyExifOffsetTimeOriginal = CFSTR("OffsetTimeOriginal");
const CFStringRef kCGImagePropertyExifUserComment = CFSTR("UserComment");
// The keys of the TIFF and Exif tags they hold (TIFF 6.0 tag ResolutionUnit,
// Exif 2.3 tags PixelXDimension and PixelYDimension), and the WebP
// dictionary, named like the other format dictionaries ("{GIF}", "{PNG}").
// Inferred from that naming, not read on macOS.
const CFStringRef kCGImagePropertyTIFFResolutionUnit = CFSTR("ResolutionUnit");
const CFStringRef kCGImagePropertyExifPixelXDimension = CFSTR("PixelXDimension");
const CFStringRef kCGImagePropertyExifPixelYDimension = CFSTR("PixelYDimension");
const CFStringRef kCGImagePropertyWebPDictionary = CFSTR("{WebP}");
const CFStringRef kCGImagePropertyHEICSDictionary = CFSTR("{HEICS}");
const CFStringRef kCGImagePropertyHEICSDelayTime = CFSTR("DelayTime");
const CFStringRef kCGImagePropertyHEICSUnclampedDelayTime = CFSTR("UnclampedDelayTime");
const CFStringRef kCGImagePropertyIPTCCity = CFSTR("City");
const CFStringRef kCGImagePropertyIPTCCredit = CFSTR("Credit");
const CFStringRef kCGImagePropertyIPTCSubLocation = CFSTR("SubLocation");
const CFStringRef kCGImagePropertyIPTCExtDigitalSourceType = CFSTR("DigitalSourceType");
const CFStringRef kCGImagePropertyIPTCExtLocationGPSAltitude = CFSTR("GPSAltitude");
const CFStringRef kCGImagePropertyIPTCExtLocationGPSLatitude = CFSTR("GPSLatitude");
const CFStringRef kCGImagePropertyIPTCExtLocationGPSLongitude = CFSTR("GPSLongitude");
const CFStringRef kCGImagePropertyTIFFArtist = CFSTR("Artist");
const CFStringRef kCGImagePropertyTIFFCopyright = CFSTR("Copyright");
const CFStringRef kCGImagePropertyTIFFDocumentName = CFSTR("DocumentName");
const CFStringRef kCGImagePropertyTIFFImageDescription = CFSTR("ImageDescription");
const CFStringRef kCGImagePropertyMakerAppleDictionary = CFSTR("{MakerApple}");

// The documentation names these keys but not their strings. The values follow
// the naming convention of the constants above (a dictionary key is the key
// name without its kCGImageProperty<Dictionary> prefix, a dictionary is
// "{Name}") and were confirmed by printing the constants through the public
// API on macOS 26.7.3 and 10.14.4 (black-box observation).
// Test: tests/src/imageio_property_keys.c
const CFStringRef kCGImagePropertyExifDateTimeDigitized = CFSTR("DateTimeDigitized");
const CFStringRef kCGImagePropertyIPTCDateCreated = CFSTR("DateCreated");
const CFStringRef kCGImagePropertyIPTCDigitalCreationDate = CFSTR("DigitalCreationDate");
const CFStringRef kCGImagePropertyRawDictionary = CFSTR("{Raw}");
const CFStringRef kCGImagePropertyTIFFDateTime = CFSTR("DateTime");

// The documentation names these two keys of the {Exif} dictionary but not their
// strings. macOS 26.7.3 and 10.14.4 report the Exif tag names ExposureTime and
// ISOSpeedRatings, as for the neighbouring Exif keys (black-box observation of the
// exported constants).
// Test: tests/src/imageio_exif_exposure_iso.c
const CFStringRef kCGImagePropertyExifExposureTime = CFSTR("ExposureTime");
const CFStringRef kCGImagePropertyExifISOSpeedRatings = CFSTR("ISOSpeedRatings");

// JFIF dictionary and property keys, and PNG physical pixel density keys.
// Values follow the ImageIO property naming convention and match Onyx2D's
// O2EXIFDecoder.m ("{JFIF}", "JFIFVersion", "XDensity", "YDensity",
// "DensityUnit").
// Test: tests/src/imageio_properties.c
const CFStringRef kCGImagePropertyJFIFDictionary = CFSTR("{JFIF}");
const CFStringRef kCGImagePropertyJFIFVersion = CFSTR("JFIFVersion");
const CFStringRef kCGImagePropertyJFIFXDensity = CFSTR("XDensity");
const CFStringRef kCGImagePropertyJFIFYDensity = CFSTR("YDensity");
const CFStringRef kCGImagePropertyJFIFDensityUnit = CFSTR("DensityUnit");
const CFStringRef kCGImagePropertyJFIFIsProgressive = CFSTR("IsProgressive");

const CFStringRef kCGImagePropertyPNGXPixelsPerMeter = CFSTR("XPixelsPerMeter");
const CFStringRef kCGImagePropertyPNGYPixelsPerMeter = CFSTR("YPixelsPerMeter");

// "Compression" is the TIFF 6.0 name of tag 259. The TGA values are inferred from
// the naming of "{GIF}"/"{PNG}" and of the keys above, not observed on macOS; the
// TGA format has no Compression field, so TGACompression is the weakest guess.
// Test: tests/src/imageio_tga_tiff_keys.c
const CFStringRef kCGImagePropertyTGADictionary = CFSTR("{TGA}");
const CFStringRef kCGImagePropertyTGACompression = CFSTR("Compression");
const CFStringRef kCGImagePropertyTIFFCompression = CFSTR("Compression");
