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
