// CFLAGS: -framework Foundation -framework AVFoundation
// Copyright (C) 2026 Darling developers
//
// AVFoundation string constants: the strings are the ones Apple's library holds
// (macOS 26.6.2, 25G83, read with dlsym inside Darling).
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#define ROW(constant, expected) #constant, &constant, expected

static const struct {
	const char *name;
	NSString *const *constant;
	NSString *expected;
} rows[] = {
	{ROW(AVMetadataIdentifierID3MetadataAlbumSortOrder, @"id3/TSOA")},
	{ROW(AVMetadataIdentifierID3MetadataAlbumTitle, @"id3/TALB")},
	{ROW(AVMetadataIdentifierID3MetadataAttachedPicture, @"id3/APIC")},
	{ROW(AVMetadataIdentifierID3MetadataAudioEncryption, @"id3/AENC")},
	{ROW(AVMetadataIdentifierID3MetadataAudioSeekPointIndex, @"id3/ASPI")},
	{ROW(AVMetadataIdentifierID3MetadataBand, @"id3/TPE2")},
	{ROW(AVMetadataIdentifierID3MetadataBeatsPerMinute, @"id3/TBPM")},
	{ROW(AVMetadataIdentifierID3MetadataComments, @"id3/COMM")},
	{ROW(AVMetadataIdentifierID3MetadataCommercial, @"id3/COMR")},
	{ROW(AVMetadataIdentifierID3MetadataCommercialInformation, @"id3/WCOM")},
	{ROW(AVMetadataIdentifierID3MetadataCommerical, @"id3/COMR")},
	{ROW(AVMetadataIdentifierID3MetadataComposer, @"id3/TCOM")},
	{ROW(AVMetadataIdentifierID3MetadataConductor, @"id3/TPE3")},
	{ROW(AVMetadataIdentifierID3MetadataContentGroupDescription, @"id3/TIT1")},
	{ROW(AVMetadataIdentifierID3MetadataContentType, @"id3/TCON")},
	{ROW(AVMetadataIdentifierID3MetadataCopyright, @"id3/TCOP")},
	{ROW(AVMetadataIdentifierID3MetadataCopyrightInformation, @"id3/WCOP")},
	{ROW(AVMetadataIdentifierID3MetadataDate, @"id3/TDAT")},
	{ROW(AVMetadataIdentifierID3MetadataEncodedBy, @"id3/TENC")},
	{ROW(AVMetadataIdentifierID3MetadataEncodedWith, @"id3/TSSE")},
	{ROW(AVMetadataIdentifierID3MetadataEncodingTime, @"id3/TDEN")},
	{ROW(AVMetadataIdentifierID3MetadataEncryption, @"id3/ENCR")},
	{ROW(AVMetadataIdentifierID3MetadataEqualization, @"id3/EQUA")},
	{ROW(AVMetadataIdentifierID3MetadataEqualization2, @"id3/EQU2")},
	{ROW(AVMetadataIdentifierID3MetadataEventTimingCodes, @"id3/ETCO")},
	{ROW(AVMetadataIdentifierID3MetadataFileOwner, @"id3/TOWN")},
	{ROW(AVMetadataIdentifierID3MetadataFileType, @"id3/TFLT")},
	{ROW(AVMetadataIdentifierID3MetadataGeneralEncapsulatedObject, @"id3/GEOB")},
	{ROW(AVMetadataIdentifierID3MetadataGroupIdentifier, @"id3/GRID")},
	{ROW(AVMetadataIdentifierID3MetadataInitialKey, @"id3/TKEY")},
	{ROW(AVMetadataIdentifierID3MetadataInternationalStandardRecordingCode, @"id3/TSRC")},
	{ROW(AVMetadataIdentifierID3MetadataInternetRadioStationName, @"id3/TRSN")},
	{ROW(AVMetadataIdentifierID3MetadataInternetRadioStationOwner, @"id3/TRSO")},
	{ROW(AVMetadataIdentifierID3MetadataInvolvedPeopleList_v23, @"id3/IPLS")},
	{ROW(AVMetadataIdentifierID3MetadataInvolvedPeopleList_v24, @"id3/TIPL")},
	{ROW(AVMetadataIdentifierID3MetadataLanguage, @"id3/TLAN")},
	{ROW(AVMetadataIdentifierID3MetadataLeadPerformer, @"id3/TPE1")},
	{ROW(AVMetadataIdentifierID3MetadataLength, @"id3/TLEN")},
	{ROW(AVMetadataIdentifierID3MetadataLink, @"id3/LINK")},
	{ROW(AVMetadataIdentifierID3MetadataLyricist, @"id3/TEXT")},
	{ROW(AVMetadataIdentifierID3MetadataMPEGLocationLookupTable, @"id3/MLLT")},
	{ROW(AVMetadataIdentifierID3MetadataMediaType, @"id3/TMED")},
	{ROW(AVMetadataIdentifierID3MetadataModifiedBy, @"id3/TPE4")},
	{ROW(AVMetadataIdentifierID3MetadataMood, @"id3/TMOO")},
	{ROW(AVMetadataIdentifierID3MetadataMusicCDIdentifier, @"id3/MCDI")},
	{ROW(AVMetadataIdentifierID3MetadataMusicianCreditsList, @"id3/TMCL")},
	{ROW(AVMetadataIdentifierID3MetadataOfficialArtistWebpage, @"id3/WOAR")},
	{ROW(AVMetadataIdentifierID3MetadataOfficialAudioFileWebpage, @"id3/WOAF")},
	{ROW(AVMetadataIdentifierID3MetadataOfficialAudioSourceWebpage, @"id3/WOAS")},
	{ROW(AVMetadataIdentifierID3MetadataOfficialInternetRadioStationHomepage, @"id3/WORS")},
	{ROW(AVMetadataIdentifierID3MetadataOfficialPublisherWebpage, @"id3/WPUB")},
	{ROW(AVMetadataIdentifierID3MetadataOriginalAlbumTitle, @"id3/TOAL")},
	{ROW(AVMetadataIdentifierID3MetadataOriginalArtist, @"id3/TOPE")},
	{ROW(AVMetadataIdentifierID3MetadataOriginalFilename, @"id3/TOFN")},
	{ROW(AVMetadataIdentifierID3MetadataOriginalLyricist, @"id3/TOLY")},
	{ROW(AVMetadataIdentifierID3MetadataOriginalReleaseTime, @"id3/TDOR")},
	{ROW(AVMetadataIdentifierID3MetadataOriginalReleaseYear, @"id3/TORY")},
	{ROW(AVMetadataIdentifierID3MetadataOwnership, @"id3/OWNE")},
	{ROW(AVMetadataIdentifierID3MetadataPartOfASet, @"id3/TPOS")},
	{ROW(AVMetadataIdentifierID3MetadataPayment, @"id3/WPAY")},
	{ROW(AVMetadataIdentifierID3MetadataPerformerSortOrder, @"id3/TSOP")},
	{ROW(AVMetadataIdentifierID3MetadataPlayCounter, @"id3/PCNT")},
	{ROW(AVMetadataIdentifierID3MetadataPlaylistDelay, @"id3/TDLY")},
	{ROW(AVMetadataIdentifierID3MetadataPopularimeter, @"id3/POPM")},
	{ROW(AVMetadataIdentifierID3MetadataPositionSynchronization, @"id3/POSS")},
	{ROW(AVMetadataIdentifierID3MetadataPrivate, @"id3/PRIV")},
	{ROW(AVMetadataIdentifierID3MetadataProducedNotice, @"id3/TPRO")},
	{ROW(AVMetadataIdentifierID3MetadataPublisher, @"id3/TPUB")},
	{ROW(AVMetadataIdentifierID3MetadataRecommendedBufferSize, @"id3/RBUF")},
	{ROW(AVMetadataIdentifierID3MetadataRecordingDates, @"id3/TRDA")},
	{ROW(AVMetadataIdentifierID3MetadataRecordingTime, @"id3/TDRC")},
	{ROW(AVMetadataIdentifierID3MetadataRelativeVolumeAdjustment, @"id3/RVAD")},
	{ROW(AVMetadataIdentifierID3MetadataRelativeVolumeAdjustment2, @"id3/RVA2")},
	{ROW(AVMetadataIdentifierID3MetadataReleaseTime, @"id3/TDRL")},
	{ROW(AVMetadataIdentifierID3MetadataReverb, @"id3/RVRB")},
	{ROW(AVMetadataIdentifierID3MetadataSeek, @"id3/SEEK")},
	{ROW(AVMetadataIdentifierID3MetadataSetSubtitle, @"id3/TSST")},
	{ROW(AVMetadataIdentifierID3MetadataSignature, @"id3/SIGN")},
	{ROW(AVMetadataIdentifierID3MetadataSize, @"id3/TSIZ")},
	{ROW(AVMetadataIdentifierID3MetadataSubTitle, @"id3/TIT3")},
	{ROW(AVMetadataIdentifierID3MetadataSynchronizedLyric, @"id3/SYLT")},
	{ROW(AVMetadataIdentifierID3MetadataSynchronizedTempoCodes, @"id3/SYTC")},
	{ROW(AVMetadataIdentifierID3MetadataTaggingTime, @"id3/TDTG")},
	{ROW(AVMetadataIdentifierID3MetadataTermsOfUse, @"id3/USER")},
	{ROW(AVMetadataIdentifierID3MetadataTime, @"id3/TIME")},
	{ROW(AVMetadataIdentifierID3MetadataTitleDescription, @"id3/TIT2")},
	{ROW(AVMetadataIdentifierID3MetadataTitleSortOrder, @"id3/TSOT")},
	{ROW(AVMetadataIdentifierID3MetadataTrackNumber, @"id3/TRCK")},
	{ROW(AVMetadataIdentifierID3MetadataUniqueFileIdentifier, @"id3/UFID")},
	{ROW(AVMetadataIdentifierID3MetadataUnsynchronizedLyric, @"id3/USLT")},
	{ROW(AVMetadataIdentifierID3MetadataUserText, @"id3/TXXX")},
	{ROW(AVMetadataIdentifierID3MetadataUserURL, @"id3/WXXX")},
	{ROW(AVMetadataIdentifierID3MetadataYear, @"id3/TYER")},
};

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
			NSString *value = *rows[i].constant;
			if (![value isEqualToString:rows[i].expected]) {
				printf("FAIL: %s is \"%s\", expected \"%s\"\n", rows[i].name, [value UTF8String] ?: "(nil)", [rows[i].expected UTF8String]);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
