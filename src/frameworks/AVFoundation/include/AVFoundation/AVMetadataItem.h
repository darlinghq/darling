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

#import <AVFoundation/AVMediaFormat.h>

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

@interface AVMetadataItem : NSObject <NSCopying> {
@private
    AVMetadataItemInternal *_internal;
}

@property (nonatomic, readonly, copy) NSString *identifier;
@property (nonatomic, readonly, copy) AVMetadataKeySpace keySpace;
@property (nonatomic, readonly, copy) id<NSObject, NSCopying> key;
@property (nonatomic, readonly, copy) NSData *dataValue;
@property (nonatomic, readonly, copy) id<NSObject, NSCopying> value;
@property (nonatomic, readonly, copy) NSString *dataType;

@end
