/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#include <Foundation/Foundation.h>

#import <AVFoundation/AVAsynchronousKeyValueLoading.h>
#import <AVFoundation/AVMediaFormat.h>

NS_ASSUME_NONNULL_BEGIN

@class AVMetadataItemInternal;

typedef NSString * AVMetadataIdentifier;

extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAlbumSortOrder API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAlbumTitle API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAttachedPicture API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAudioEncryption API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAudioSeekPointIndex API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataBand API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataBeatsPerMinute API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataComments API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCommercial API_AVAILABLE(macos(10.11));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCommercialInformation API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCommerical API_DEPRECATED("Use AVMetadataIdentifierID3MetadataCommercial", macos(10.10, 10.11));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataComposer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataConductor API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataContentGroupDescription API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataContentType API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCopyright API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCopyrightInformation API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataDate API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEncodedBy API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEncodedWith API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEncodingTime API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEncryption API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEqualization API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEqualization2 API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEventTimingCodes API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataFileOwner API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataFileType API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataGeneralEncapsulatedObject API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataGroupIdentifier API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInitialKey API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInternationalStandardRecordingCode API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInternetRadioStationName API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInternetRadioStationOwner API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInvolvedPeopleList_v23 API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInvolvedPeopleList_v24 API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLanguage API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLeadPerformer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLength API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLink API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLyricist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMPEGLocationLookupTable API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMediaType API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataModifiedBy API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMood API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMusicCDIdentifier API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMusicianCreditsList API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialArtistWebpage API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialAudioFileWebpage API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialAudioSourceWebpage API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialInternetRadioStationHomepage API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialPublisherWebpage API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalAlbumTitle API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalArtist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalFilename API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalLyricist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalReleaseTime API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalReleaseYear API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOwnership API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPartOfASet API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPayment API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPerformerSortOrder API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPlayCounter API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPlaylistDelay API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPopularimeter API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPositionSynchronization API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPrivate API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataProducedNotice API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPublisher API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRecommendedBufferSize API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRecordingDates API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRecordingTime API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRelativeVolumeAdjustment API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRelativeVolumeAdjustment2 API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataReleaseTime API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataReverb API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSeek API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSetSubtitle API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSignature API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSize API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSubTitle API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSynchronizedLyric API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSynchronizedTempoCodes API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTaggingTime API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTermsOfUse API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTime API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTitleDescription API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTitleSortOrder API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTrackNumber API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataUniqueFileIdentifier API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataUnsynchronizedLyric API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataUserText API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataUserURL API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierID3MetadataYear API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataAlbumAndTrack API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataAuthor API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataCollection API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataCopyright API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataDescription API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataGenre API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataKeywordList API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataLocation API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataMediaClassification API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataMediaRating API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataPerformer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataRecordingYear API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataThumbnail API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataTitle API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataUserRating API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierISOUserDataAccessibilityDescription API_AVAILABLE(macos(11.0));
extern AVMetadataIdentifier const AVMetadataIdentifierISOUserDataCopyright API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierISOUserDataDate API_AVAILABLE(macos(10.12));
extern AVMetadataIdentifier const AVMetadataIdentifierISOUserDataTaggedCharacteristic API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierIcyMetadataStreamTitle API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierIcyMetadataStreamURL API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAccountKind API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAcknowledgement API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAlbum API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAlbumArtist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAppleID API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataArranger API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataArtDirector API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataArtist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataArtistID API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAuthor API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataBeatsPerMin API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataComposer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataConductor API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataContentRating API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataCopyright API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataCoverArt API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataCredits API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataDescription API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataDirector API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataDiscCompilation API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataDiscNumber API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataEQ API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataEncodedBy API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataEncodingTool API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataExecProducer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataGenreID API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataGrouping API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataLinerNotes API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataLyrics API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataOnlineExtras API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataOriginalArtist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPerformer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPhonogramRights API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPlaylistID API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPredefinedGenre API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataProducer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPublisher API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataRecordCompany API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataReleaseDate API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataSoloist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataSongID API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataSongName API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataSoundEngineer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataThanks API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataTrackNumber API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataTrackSubTitle API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataUserComment API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataUserGenre API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAIMEData API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAccessibilityDescription API_AVAILABLE(macos(11.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAlbum API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataArranger API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataArtist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataArtwork API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAuthor API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAutoLivePhoto API_AVAILABLE(macos(10.15));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraFocalLength35mmEquivalent API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraFrameReadoutTime API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraISOSensitivity API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraIdentifier API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraLensIrisFNumber API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraLensModel API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraShutterSpeedAngle API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraShutterSpeedTime API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraWhiteBalance API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCinematicVideoIntent API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCollectionUser API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataComment API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataComposer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataContentIdentifier API_AVAILABLE(macos(10.11));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCopyright API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCreationDate API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCredits API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDescription API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedCatBody API_AVAILABLE(macos(10.15));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedDogBody API_AVAILABLE(macos(10.15));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedFace API_AVAILABLE(macos(10.11));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedHumanBody API_AVAILABLE(macos(10.15));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedSalientObject API_AVAILABLE(macos(10.15));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDirectionFacing API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDirectionMotion API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDirector API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDisplayName API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataEncodedBy API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataFullFrameRatePlaybackIntent API_AVAILABLE(macos(15.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataGenre API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataInformation API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataIsMontage API_AVAILABLE(macos(12.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataKeywords API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLivePhotoVitalityScore API_AVAILABLE(macos(10.15));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLivePhotoVitalityScoringVersion API_AVAILABLE(macos(10.15));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationBody API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationDate API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationHorizontalAccuracyInMeters API_AVAILABLE(macos(11.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationISO6709 API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationName API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationNote API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationRole API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataMake API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataModel API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataOriginalArtist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPerformer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPhonogramRights API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPreferredAffineTransform API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPresentationImmersiveMedia API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataProducer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPublisher API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataRatingUser API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataSoftware API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataSpatialOverCaptureQualityScore API_AVAILABLE(macos(10.15));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataSpatialOverCaptureQualityScoringVersion API_AVAILABLE(macos(10.15));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataTitle API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataVideoOrientation API_AVAILABLE(macos(10.11));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataWhiteBalanceByCCTColorMatrices API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataWhiteBalanceByCCTWhiteBalanceFactors API_AVAILABLE(macos(26.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataYear API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataiXML API_AVAILABLE(macos(10.10));

typedef NSString * AVMetadataExtraAttributeKey;

extern AVMetadataIdentifier const AVMetadataCommonIdentifierAccessibilityDescription API_AVAILABLE(macos(11.0));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierAlbumName API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierArtist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierArtwork API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierAssetIdentifier API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierAuthor API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierContributor API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierCopyrights API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierCreationDate API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierCreator API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierDescription API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierFormat API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierLanguage API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierLastModifiedDate API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierLocation API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierMake API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierModel API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierPublisher API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierRelation API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierSoftware API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierSource API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierSubject API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierTitle API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataCommonIdentifierType API_AVAILABLE(macos(10.10));
extern AVMetadataExtraAttributeKey const AVMetadataExtraAttributeBaseURIKey API_AVAILABLE(macos(10.10));
extern AVMetadataExtraAttributeKey const AVMetadataExtraAttributeInfoKey API_AVAILABLE(macos(10.11));
extern AVMetadataExtraAttributeKey const AVMetadataExtraAttributeValueURIKey API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataAccessibilityDescription API_AVAILABLE(macos(11.0));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataAlbum API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataArranger API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataArtist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataAuthor API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataChapter API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataComment API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataComposer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataCopyright API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataCreationDate API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataCredits API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataDescription API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataDirector API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataDisclaimer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataEncodedBy API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataFullName API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataGenre API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataHostComputer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataInformation API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataKeywords API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataLocationISO6709 API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataMake API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataModel API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataOriginalArtist API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataOriginalFormat API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataOriginalSource API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataPerformers API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataPhonogramRights API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataProducer API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataProduct API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataPublisher API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataSoftware API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataSpecialPlaybackRequirements API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataTaggedCharacteristic API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataTrack API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataTrackName API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataURLLink API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataWarning API_AVAILABLE(macos(10.10));
extern AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataWriter API_AVAILABLE(macos(10.10));

@interface AVMetadataItem : NSObject <NSCopying, NSMutableCopying, AVAsynchronousKeyValueLoading> {
@private
    AVMetadataItemInternal *_internal;
}

@property (nonatomic, readonly, copy, nullable) NSString *identifier;
@property (nonatomic, readonly, copy, nullable) AVMetadataKeySpace keySpace;
@property (nonatomic, readonly, copy, nullable) id<NSObject, NSCopying> key;
@property (nonatomic, readonly, copy, nullable) NSData *dataValue;
@property (nonatomic, readonly, copy, nullable) id<NSObject, NSCopying> value;
@property (nonatomic, readonly, copy, nullable) NSString *dataType;

@end

@interface AVMetadataItem (AVMetadataItemTypeCoercion)

@property (nonatomic, readonly, nullable) NSString *stringValue;
@property (nonatomic, readonly, nullable) NSNumber *numberValue;
@property (nonatomic, readonly, nullable) NSDate *dateValue;

@end

NS_ASSUME_NONNULL_END
