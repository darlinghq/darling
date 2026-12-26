/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * The attribute and key constants of NSMetadataQuery and NSMetadataItem, which macOS has in this framework;
 * Foundation re-exports them and CoreServices carries them through this subframework.
 * The names are those of Foundation's public header; the string values were read from the constants on
 * macOS 26.7.3 (10.14.4 has the same values).
 */
#include <CoreFoundation/CoreFoundation.h>

#define METADATA_KEY(name, value) const CFStringRef name = CFSTR(value)

METADATA_KEY(NSMetadataItemAcquisitionMakeKey, "kMDItemAcquisitionMake");
METADATA_KEY(NSMetadataItemAcquisitionModelKey, "kMDItemAcquisitionModel");
METADATA_KEY(NSMetadataItemAlbumKey, "kMDItemAlbum");
METADATA_KEY(NSMetadataItemAltitudeKey, "kMDItemAltitude");
METADATA_KEY(NSMetadataItemApertureKey, "kMDItemAperture");
METADATA_KEY(NSMetadataItemAppleLoopDescriptorsKey, "kMDItemAppleLoopDescriptors");
METADATA_KEY(NSMetadataItemAppleLoopsKeyFilterTypeKey, "kMDItemAppleLoopsKeyFilterType");
METADATA_KEY(NSMetadataItemAppleLoopsLoopModeKey, "kMDItemAppleLoopsLoopMode");
METADATA_KEY(NSMetadataItemAppleLoopsRootKeyKey, "kMDItemAppleLoopsRootKey");
METADATA_KEY(NSMetadataItemApplicationCategoriesKey, "kMDItemApplicationCategories");
METADATA_KEY(NSMetadataItemAttributeChangeDateKey, "kMDItemAttributeChangeDate");
METADATA_KEY(NSMetadataItemAudiencesKey, "kMDItemAudiences");
METADATA_KEY(NSMetadataItemAudioBitRateKey, "kMDItemAudioBitRate");
METADATA_KEY(NSMetadataItemAudioChannelCountKey, "kMDItemAudioChannelCount");
METADATA_KEY(NSMetadataItemAudioEncodingApplicationKey, "kMDItemAudioEncodingApplication");
METADATA_KEY(NSMetadataItemAudioSampleRateKey, "kMDItemAudioSampleRate");
METADATA_KEY(NSMetadataItemAudioTrackNumberKey, "kMDItemAudioTrackNumber");
METADATA_KEY(NSMetadataItemAuthorAddressesKey, "kMDItemAuthorAddresses");
METADATA_KEY(NSMetadataItemAuthorEmailAddressesKey, "kMDItemAuthorEmailAddresses");
METADATA_KEY(NSMetadataItemAuthorsKey, "kMDItemAuthors");
METADATA_KEY(NSMetadataItemBitsPerSampleKey, "kMDItemBitsPerSample");
METADATA_KEY(NSMetadataItemCFBundleIdentifierKey, "kMDItemCFBundleIdentifier");
METADATA_KEY(NSMetadataItemCameraOwnerKey, "kMDItemCameraOwner");
METADATA_KEY(NSMetadataItemCityKey, "kMDItemCity");
METADATA_KEY(NSMetadataItemCodecsKey, "kMDItemCodecs");
METADATA_KEY(NSMetadataItemColorSpaceKey, "kMDItemColorSpace");
METADATA_KEY(NSMetadataItemCommentKey, "kMDItemComment");
METADATA_KEY(NSMetadataItemComposerKey, "kMDItemComposer");
METADATA_KEY(NSMetadataItemContactKeywordsKey, "kMDItemContactKeywords");
METADATA_KEY(NSMetadataItemContentCreationDateKey, "kMDItemContentCreationDate");
METADATA_KEY(NSMetadataItemContentModificationDateKey, "kMDItemContentModificationDate");
METADATA_KEY(NSMetadataItemContentTypeKey, "kMDItemContentType");
METADATA_KEY(NSMetadataItemContentTypeTreeKey, "kMDItemContentTypeTree");
METADATA_KEY(NSMetadataItemContributorsKey, "kMDItemContributors");
METADATA_KEY(NSMetadataItemCopyrightKey, "kMDItemCopyright");
METADATA_KEY(NSMetadataItemCountryKey, "kMDItemCountry");
METADATA_KEY(NSMetadataItemCoverageKey, "kMDItemCoverage");
METADATA_KEY(NSMetadataItemCreatorKey, "kMDItemCreator");
METADATA_KEY(NSMetadataItemDateAddedKey, "kMDItemDateAdded");
METADATA_KEY(NSMetadataItemDeliveryTypeKey, "kMDItemDeliveryType");
METADATA_KEY(NSMetadataItemDescriptionKey, "kMDItemDescription");
METADATA_KEY(NSMetadataItemDirectorKey, "kMDItemDirector");
METADATA_KEY(NSMetadataItemDownloadedDateKey, "kMDItemDownloadedDate");
METADATA_KEY(NSMetadataItemDueDateKey, "kMDItemDueDate");
METADATA_KEY(NSMetadataItemDurationSecondsKey, "kMDItemDurationSeconds");
METADATA_KEY(NSMetadataItemEXIFGPSVersionKey, "kMDItemEXIFGPSVersion");
METADATA_KEY(NSMetadataItemEXIFVersionKey, "kMDItemEXIFVersion");
METADATA_KEY(NSMetadataItemEditorsKey, "kMDItemEditors");
METADATA_KEY(NSMetadataItemEmailAddressesKey, "kMDItemEmailAddresses");
METADATA_KEY(NSMetadataItemEncodingApplicationsKey, "kMDItemEncodingApplications");
METADATA_KEY(NSMetadataItemExecutableArchitecturesKey, "kMDItemExecutableArchitectures");
METADATA_KEY(NSMetadataItemExecutablePlatformKey, "kMDItemExecutablePlatform");
METADATA_KEY(NSMetadataItemExposureModeKey, "kMDItemExposureMode");
METADATA_KEY(NSMetadataItemExposureProgramKey, "kMDItemExposureProgram");
METADATA_KEY(NSMetadataItemExposureTimeSecondsKey, "kMDItemExposureTimeSeconds");
METADATA_KEY(NSMetadataItemExposureTimeStringKey, "kMDItemExposureTimeString");
METADATA_KEY(NSMetadataItemFNumberKey, "kMDItemFNumber");
METADATA_KEY(NSMetadataItemFinderCommentKey, "kMDItemFinderComment");
METADATA_KEY(NSMetadataItemFlashOnOffKey, "kMDItemFlashOnOff");
METADATA_KEY(NSMetadataItemFocalLength35mmKey, "kMDItemFocalLength35mm");
METADATA_KEY(NSMetadataItemFocalLengthKey, "kMDItemFocalLength");
METADATA_KEY(NSMetadataItemFontsKey, "kMDItemFonts");
METADATA_KEY(NSMetadataItemGPSAreaInformationKey, "kMDItemGPSAreaInformation");
METADATA_KEY(NSMetadataItemGPSDOPKey, "kMDItemGPSDOP");
METADATA_KEY(NSMetadataItemGPSDateStampKey, "kMDItemGPSDateStamp");
METADATA_KEY(NSMetadataItemGPSDestBearingKey, "kMDItemGPSDestBearing");
METADATA_KEY(NSMetadataItemGPSDestDistanceKey, "kMDItemGPSDestDistance");
METADATA_KEY(NSMetadataItemGPSDestLatitudeKey, "kMDItemGPSDestLatitude");
METADATA_KEY(NSMetadataItemGPSDestLongitudeKey, "kMDItemGPSDestLongitude");
METADATA_KEY(NSMetadataItemGPSDifferentalKey, "kMDItemGPSDifferental");
METADATA_KEY(NSMetadataItemGPSMapDatumKey, "kMDItemGPSMapDatum");
METADATA_KEY(NSMetadataItemGPSMeasureModeKey, "kMDItemGPSMeasureMode");
METADATA_KEY(NSMetadataItemGPSProcessingMethodKey, "kMDItemGPSProcessingMethod");
METADATA_KEY(NSMetadataItemGPSStatusKey, "kMDItemGPSStatus");
METADATA_KEY(NSMetadataItemGPSTrackKey, "kMDItemGPSTrack");
METADATA_KEY(NSMetadataItemGenreKey, "kMDItemGenre");
METADATA_KEY(NSMetadataItemHasAlphaChannelKey, "kMDItemHasAlphaChannel");
METADATA_KEY(NSMetadataItemHeadlineKey, "kMDItemHeadline");
METADATA_KEY(NSMetadataItemISOSpeedKey, "kMDItemISOSpeed");
METADATA_KEY(NSMetadataItemIdentifierKey, "kMDItemIdentifier");
METADATA_KEY(NSMetadataItemImageDirectionKey, "kMDItemImageDirection");
METADATA_KEY(NSMetadataItemInformationKey, "kMDItemInformation");
METADATA_KEY(NSMetadataItemInstantMessageAddressesKey, "kMDItemInstantMessageAddresses");
METADATA_KEY(NSMetadataItemInstructionsKey, "kMDItemInstructions");
METADATA_KEY(NSMetadataItemIsApplicationManagedKey, "kMDItemIsApplicationManaged");
METADATA_KEY(NSMetadataItemIsGeneralMIDISequenceKey, "kMDItemIsGeneralMIDISequence");
METADATA_KEY(NSMetadataItemIsLikelyJunkKey, "kMDItemIsLikelyJunk");
METADATA_KEY(NSMetadataItemKeySignatureKey, "kMDItemKeySignature");
METADATA_KEY(NSMetadataItemKeywordsKey, "kMDItemKeywords");
METADATA_KEY(NSMetadataItemKindKey, "kMDItemKind");
METADATA_KEY(NSMetadataItemLanguagesKey, "kMDItemLanguages");
METADATA_KEY(NSMetadataItemLastUsedDateKey, "kMDItemLastUsedDate");
METADATA_KEY(NSMetadataItemLatitudeKey, "kMDItemLatitude");
METADATA_KEY(NSMetadataItemLayerNamesKey, "kMDItemLayerNames");
METADATA_KEY(NSMetadataItemLensModelKey, "kMDItemLensModel");
METADATA_KEY(NSMetadataItemLongitudeKey, "kMDItemLongitude");
METADATA_KEY(NSMetadataItemLyricistKey, "kMDItemLyricist");
METADATA_KEY(NSMetadataItemMaxApertureKey, "kMDItemMaxAperture");
METADATA_KEY(NSMetadataItemMediaTypesKey, "kMDItemMediaTypes");
METADATA_KEY(NSMetadataItemMeteringModeKey, "kMDItemMeteringMode");
METADATA_KEY(NSMetadataItemMusicalGenreKey, "kMDItemMusicalGenre");
METADATA_KEY(NSMetadataItemMusicalInstrumentCategoryKey, "kMDItemMusicalInstrumentCategory");
METADATA_KEY(NSMetadataItemMusicalInstrumentNameKey, "kMDItemMusicalInstrumentName");
METADATA_KEY(NSMetadataItemNamedLocationKey, "kMDItemNamedLocation");
METADATA_KEY(NSMetadataItemNumberOfPagesKey, "kMDItemNumberOfPages");
METADATA_KEY(NSMetadataItemOrganizationsKey, "kMDItemOrganizations");
METADATA_KEY(NSMetadataItemOrientationKey, "kMDItemOrientation");
METADATA_KEY(NSMetadataItemOriginalFormatKey, "kMDItemOriginalFormat");
METADATA_KEY(NSMetadataItemOriginalSourceKey, "kMDItemOriginalSource");
METADATA_KEY(NSMetadataItemPageHeightKey, "kMDItemPageHeight");
METADATA_KEY(NSMetadataItemPageWidthKey, "kMDItemPageWidth");
METADATA_KEY(NSMetadataItemParticipantsKey, "kMDItemParticipants");
METADATA_KEY(NSMetadataItemPerformersKey, "kMDItemPerformers");
METADATA_KEY(NSMetadataItemPhoneNumbersKey, "kMDItemPhoneNumbers");
METADATA_KEY(NSMetadataItemPixelCountKey, "kMDItemPixelCount");
METADATA_KEY(NSMetadataItemPixelHeightKey, "kMDItemPixelHeight");
METADATA_KEY(NSMetadataItemPixelWidthKey, "kMDItemPixelWidth");
METADATA_KEY(NSMetadataItemProducerKey, "kMDItemProducer");
METADATA_KEY(NSMetadataItemProfileNameKey, "kMDItemProfileName");
METADATA_KEY(NSMetadataItemProjectsKey, "kMDItemProjects");
METADATA_KEY(NSMetadataItemPublishersKey, "kMDItemPublishers");
METADATA_KEY(NSMetadataItemRecipientAddressesKey, "kMDItemRecipientAddresses");
METADATA_KEY(NSMetadataItemRecipientEmailAddressesKey, "kMDItemRecipientEmailAddresses");
METADATA_KEY(NSMetadataItemRecipientsKey, "kMDItemRecipients");
METADATA_KEY(NSMetadataItemRecordingDateKey, "kMDItemRecordingDate");
METADATA_KEY(NSMetadataItemRecordingYearKey, "kMDItemRecordingYear");
METADATA_KEY(NSMetadataItemRedEyeOnOffKey, "kMDItemRedEyeOnOff");
METADATA_KEY(NSMetadataItemResolutionHeightDPIKey, "kMDItemResolutionHeightDPI");
METADATA_KEY(NSMetadataItemResolutionWidthDPIKey, "kMDItemResolutionWidthDPI");
METADATA_KEY(NSMetadataItemRightsKey, "kMDItemRights");
METADATA_KEY(NSMetadataItemSecurityMethodKey, "kMDItemSecurityMethod");
METADATA_KEY(NSMetadataItemSpeedKey, "kMDItemSpeed");
METADATA_KEY(NSMetadataItemStarRatingKey, "kMDItemStarRating");
METADATA_KEY(NSMetadataItemStateOrProvinceKey, "kMDItemStateOrProvince");
METADATA_KEY(NSMetadataItemStreamableKey, "kMDItemStreamable");
METADATA_KEY(NSMetadataItemSubjectKey, "kMDItemSubject");
METADATA_KEY(NSMetadataItemTempoKey, "kMDItemTempo");
METADATA_KEY(NSMetadataItemTextContentKey, "kMDItemTextContent");
METADATA_KEY(NSMetadataItemThemeKey, "kMDItemTheme");
METADATA_KEY(NSMetadataItemTimeSignatureKey, "kMDItemTimeSignature");
METADATA_KEY(NSMetadataItemTimestampKey, "kMDItemTimestamp");
METADATA_KEY(NSMetadataItemTitleKey, "kMDItemTitle");
METADATA_KEY(NSMetadataItemTotalBitRateKey, "kMDItemTotalBitRate");
METADATA_KEY(NSMetadataItemVersionKey, "kMDItemVersion");
METADATA_KEY(NSMetadataItemVideoBitRateKey, "kMDItemVideoBitRate");
METADATA_KEY(NSMetadataItemWhereFromsKey, "kMDItemWhereFroms");
METADATA_KEY(NSMetadataItemWhiteBalanceKey, "kMDItemWhiteBalance");
METADATA_KEY(NSMetadataItemXMPCredit, "kMDItemXMPCredit");
METADATA_KEY(NSMetadataItemXMPDigitalSourceType, "kMDItemXMPDigitalSourceType");
METADATA_KEY(NSMetadataQueryIndexedLocalComputerScope, "kMDQueryScopeComputerIndexed");
METADATA_KEY(NSMetadataQueryIndexedNetworkScope, "kMDQueryScopeNetworkIndexed");
METADATA_KEY(NSMetadataQueryUpdateAddedItemsKey, "kMDQueryUpdateAddedItems");
METADATA_KEY(NSMetadataQueryUpdateChangedItemsKey, "kMDQueryUpdateChangedItems");
METADATA_KEY(NSMetadataQueryUpdateRemovedItemsKey, "kMDQueryUpdateRemovedItems");
