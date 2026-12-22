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
	{CF_ROW(kCGImagePropertyIPTCExtAboutCvTerm, "AboutCvTerm")},
	{CF_ROW(kCGImagePropertyIPTCExtAboutCvTermCvId, "AboutCvTermCvId")},
	{CF_ROW(kCGImagePropertyIPTCExtAboutCvTermId, "AboutCvTermId")},
	{CF_ROW(kCGImagePropertyIPTCExtAboutCvTermName, "AboutCvTermName")},
	{CF_ROW(kCGImagePropertyIPTCExtAboutCvTermRefinedAbout, "AboutCvTermRefinedAbout")},
	{CF_ROW(kCGImagePropertyIPTCExtAddlModelInfo, "AddlModelInfo")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkCircaDateCreated, "ArtworkCircaDateCreated")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkContentDescription, "ArtworkContentDescription")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkContributionDescription, "ArtworkContributionDescription")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkCopyrightNotice, "ArtworkCopyrightNotice")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkCopyrightOwnerID, "ArtworkCopyrightOwnerID")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkCopyrightOwnerName, "ArtworkCopyrightOwnerName")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkCreator, "ArtworkCreator")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkCreatorID, "ArtworkCreatorID")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkDateCreated, "ArtworkDateCreated")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkLicensorID, "ArtworkLicensorID")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkLicensorName, "ArtworkLicensorName")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkOrObject, "ArtworkOrObject")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkPhysicalDescription, "ArtworkPhysicalDescription")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkSource, "ArtworkSource")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkSourceInvURL, "ArtworkSourceInvURL")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkSourceInventoryNo, "ArtworkSourceInventoryNo")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkStylePeriod, "ArtworkStylePeriod")},
	{CF_ROW(kCGImagePropertyIPTCExtArtworkTitle, "ArtworkTitle")},
	{CF_ROW(kCGImagePropertyIPTCExtAudioBitrate, "AudioBitrate")},
	{CF_ROW(kCGImagePropertyIPTCExtAudioBitrateMode, "AudioBitrateMode")},
	{CF_ROW(kCGImagePropertyIPTCExtAudioChannelCount, "AudioChannelCount")},
	{CF_ROW(kCGImagePropertyIPTCExtCircaDateCreated, "CircaDateCreated")},
	{CF_ROW(kCGImagePropertyIPTCExtContainerFormat, "ContainerFormat")},
	{CF_ROW(kCGImagePropertyIPTCExtContainerFormatIdentifier, "ContainerFormatIdentifier")},
	{CF_ROW(kCGImagePropertyIPTCExtContainerFormatName, "ContainerFormatName")},
	{CF_ROW(kCGImagePropertyIPTCExtContributor, "Contributor")},
	{CF_ROW(kCGImagePropertyIPTCExtContributorIdentifier, "ContributorIdentifier")},
	{CF_ROW(kCGImagePropertyIPTCExtContributorName, "ContributorName")},
	{CF_ROW(kCGImagePropertyIPTCExtContributorRole, "ContributorRole")},
	{CF_ROW(kCGImagePropertyIPTCExtControlledVocabularyTerm, "ControlledVocabularyTerm")},
	{CF_ROW(kCGImagePropertyIPTCExtCopyrightYear, "CopyrightYear")},
	{CF_ROW(kCGImagePropertyIPTCExtCreator, "Creator")},
	{CF_ROW(kCGImagePropertyIPTCExtCreatorIdentifier, "CreatorIdentifier")},
	{CF_ROW(kCGImagePropertyIPTCExtCreatorName, "CreatorName")},
	{CF_ROW(kCGImagePropertyIPTCExtCreatorRole, "CreatorRole")},
	{CF_ROW(kCGImagePropertyIPTCExtDataOnScreen, "DataOnScreen")},
	{CF_ROW(kCGImagePropertyIPTCExtDataOnScreenRegion, "DataOnScreenRegion")},
	{CF_ROW(kCGImagePropertyIPTCExtDataOnScreenRegionD, "DataOnScreenRegionD")},
	{CF_ROW(kCGImagePropertyIPTCExtDataOnScreenRegionH, "DataOnScreenRegionH")},
	{CF_ROW(kCGImagePropertyIPTCExtDataOnScreenRegionText, "DataOnScreenRegionText")},
	{CF_ROW(kCGImagePropertyIPTCExtDataOnScreenRegionUnit, "DataOnScreenRegionUnit")},
	{CF_ROW(kCGImagePropertyIPTCExtDataOnScreenRegionW, "DataOnScreenRegionW")},
	{CF_ROW(kCGImagePropertyIPTCExtDataOnScreenRegionX, "DataOnScreenRegionX")},
	{CF_ROW(kCGImagePropertyIPTCExtDataOnScreenRegionY, "DataOnScreenRegionY")},
	{CF_ROW(kCGImagePropertyIPTCExtDigitalImageGUID, "DigitalImageGUID")},
	{CF_ROW(kCGImagePropertyIPTCExtDigitalSourceFileType, "DigitalSourceFileType")},
	{CF_ROW(kCGImagePropertyIPTCExtDopesheet, "Dopesheet")},
	{CF_ROW(kCGImagePropertyIPTCExtDopesheetLink, "DopesheetLink")},
	{CF_ROW(kCGImagePropertyIPTCExtDopesheetLinkLink, "DopesheetLinkLink")},
	{CF_ROW(kCGImagePropertyIPTCExtDopesheetLinkLinkQualifier, "DopesheetLinkLinkQualifier")},
	{CF_ROW(kCGImagePropertyIPTCExtEmbdEncRightsExpr, "EmbdEncRightsExpr")},
	{CF_ROW(kCGImagePropertyIPTCExtEmbeddedEncodedRightsExpr, "EmbeddedEncodedRightsExpr")},
	{CF_ROW(kCGImagePropertyIPTCExtEmbeddedEncodedRightsExprLangID, "EmbeddedEncodedRightsExprLangID")},
	{CF_ROW(kCGImagePropertyIPTCExtEmbeddedEncodedRightsExprType, "EmbeddedEncodedRightsExprType")},
	{CF_ROW(kCGImagePropertyIPTCExtEpisode, "Episode")},
	{CF_ROW(kCGImagePropertyIPTCExtEpisodeIdentifier, "EpisodeIdentifier")},
	{CF_ROW(kCGImagePropertyIPTCExtEpisodeName, "EpisodeName")},
	{CF_ROW(kCGImagePropertyIPTCExtEpisodeNumber, "EpisodeNumber")},
	{CF_ROW(kCGImagePropertyIPTCExtEvent, "Event")},
	{CF_ROW(kCGImagePropertyIPTCExtExternalMetadataLink, "ExternalMetadataLink")},
	{CF_ROW(kCGImagePropertyIPTCExtFeedIdentifier, "FeedIdentifier")},
	{CF_ROW(kCGImagePropertyIPTCExtGenre, "Genre")},
	{CF_ROW(kCGImagePropertyIPTCExtGenreCvId, "GenreCvId")},
	{CF_ROW(kCGImagePropertyIPTCExtGenreCvTermId, "GenreCvTermId")},
	{CF_ROW(kCGImagePropertyIPTCExtGenreCvTermName, "GenreCvTermName")},
	{CF_ROW(kCGImagePropertyIPTCExtGenreCvTermRefinedAbout, "GenreCvTermRefinedAbout")},
	{CF_ROW(kCGImagePropertyIPTCExtHeadline, "Headline")},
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
