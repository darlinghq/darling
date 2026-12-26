/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AVFoundationCF/AVFoundationCF.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "AVFoundationCF.m must be compiled with MRC (-fno-objc-arc)"
#endif

AVFOUNDATIONCF_EXPORT NSString * const AVCFApplicationAuthorizationChallengeProviderFairPlay = @"8AA5E026-6533-437C-9751-B1E738A9929E";
AVFOUNDATIONCF_EXPORT NSString * const AVCFApplicationAuthorizationChallengeProviderNone = @"ApplicationAuthorizationChallengeProviderNone";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetAssociatedSubtitlesTrackReferencesKey = @"sbtl";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetConsolidateTrackFallbacksWithinMediaSelectionOptionsKey = @"AVCFAssetConsolidateTrackFallbacksWithinMediaSelectionOptionsKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadCompleteFailedNotification = @"AVCFAssetDownloadCompleteFailedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadCompleteNotificationErrorKey = @"AVCFAssetDownloadCompleteNotificationErrorKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadCompleteSuccessNotification = @"AVCFAssetDownloadCompleteSuccessNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionAllowHighDynamicRangeKey = @"AVCFAssetDownloadSessionAllowHighDynamicRangeKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionCurrentLoadedTimeRangesKey = @"AVCFAssetDownloadSessionCurrentLoadedTimeRangesKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionDidResolveMediaSelectionNotification = @"AVCFAssetDownloadSessionDidResolveMediaSelectionNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionDownloadFailedNotification = @"AVCFAssetDownloadSessionDownloadFailedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionDownloadInterstitials = @"AVCFAssetDownloadSessionDownloadInterstitials";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionDownloadSucceededNotification = @"AVCFAssetDownloadSessionDownloadSucceededNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionInterstitialMediaSelectionCriteria = @"AVCFAssetDownloadSessionInterstitialMediaSelectionCriteria";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionLoadedTimeRangesChangedNotification = @"AVCFAssetDownloadSessionLoadedTimeRangesChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionMaximumAudioSampleRateKey = @"AVCFAssetDownloadSessionMaximumAudioSampleRateKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionMediaSelectionKey = @"AVCFAssetDownloadSessionMediaSelectionKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelKey = @"AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelOnlyKey = @"AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelOnlyKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionMinimumRequiredMediaBitrateKey = @"AVCFAssetDownloadSessionMinimumRequiredMediaBitrateKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionMinimumRequiredPresentationSizeKey = @"AVCFAssetDownloadSessionMinimumRequiredPresentationSizeKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionNewlyLoadedTimeRangeKey = @"AVCFAssetDownloadSessionNewlyLoadedTimeRangeKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionPrefersLosslessAudioKey = @"AVCFAssetDownloadSessionPrefersLosslessAudioKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadSessionPrefersMostCompatibleRendition = @"AVCFAssetDownloadSessionPrefersMostCompatibleRendition";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadTaskMediaSelectionPrefersMultichannelForMostPreferredLanguageOnlyKey = @"AVCFAssetDownloadTaskMediaSelectionPrefersMultichannelForMostPreferredLanguageOnlyKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadTaskMediaSelectionsForMultichannelKey = @"AVCFAssetDownloadTaskMediaSelectionsForMultichannelKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetDownloadTaskMinimumRequiredMediaBitrateForHEVCKey = @"AVCFAssetDownloadTaskMinimumRequiredMediaBitrateForHEVCKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetAppleM4V1080pHD = @"AVCFAssetExportPresetAppleM4V1080pHD";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetAppleM4V720pHD = @"AVCFAssetExportPresetAppleM4V720pHD";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetAppleM4VAppleTV = @"AVCFAssetExportPresetAppleM4VAppleTV";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetAppleM4VAppleTVHiRes = @"AVCFAssetExportPresetAppleM4VAppleTVHiRes";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetAppleM4ViPod = @"AVCFAssetExportPresetAppleM4ViPod";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetFastStart = @"AVCFAssetExportPresetFastStart";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetICPL = @"AVCFAssetExportPresetICPL";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetICPLAux = @"AVCFAssetExportPresetICPLAux";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetICPLAuxHD = @"AVCFAssetExportPresetICPLAuxHD";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetICPLHD = @"AVCFAssetExportPresetICPLHD";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetPassthrough = @"AVCFAssetExportPresetPassthrough";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetPhotoStream = @"AVCFAssetExportPresetPhotoStream";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetExportPresetPhotoStreamHD = @"AVCFAssetExportPresetPhotoStreamHD";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetForcedOnlySubtitlesTrackReferencesKey = @"forc";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetImageGeneratorApertureModeCleanAperture = @"CleanAperture";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetImageGeneratorApertureModeEncodedPixels = @"EncodedPixels";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetImageGeneratorApertureModeProductionAperture = @"ProductionAperture";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyAvailableChapterLocales = @"AvailableChapterLocales";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyAvailableMediaCharacteristicsWithMediaSelectionOptions = @"AvailableMediaCharacteristicsWithMediaSelectionOptions";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyAvailableMetadataFormats = @"AvailableMetadataFormats";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyAvailableVideoDynamicRanges = @"AvailableVideoDynamicRanges";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyCommonMetadata = @"CommonMetadata";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyDuration = @"Duration";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyHasCompressedMovieAtom = @"HasCompressedMovieAtom";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyHasProtectedContent = @"HasProtectedContent";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyLyrics = @"Lyrics";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyMaximumVideoResolution = @"MaximumVideoResolution";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyNaturalSize = @"NaturalSize";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyPlayable = @"Playable";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyPreferredRate = @"PreferredRate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyPreferredTransform = @"PreferredTransform";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyResolvedURL = @"ResolvedContent";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetPropertyTracks = @"Tracks";

static inline void AVFoundationCFForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define AVFOUNDATIONCF_FWD_CLASS(Cls) \
	AVFOUNDATIONCF_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { AVFoundationCFForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { AVFoundationCFForwardInvocation(self, inv); } \
	@end

AVFOUNDATIONCF_FWD_CLASS(AVCFInternalPlayerLayer)
AVFOUNDATIONCF_FWD_CLASS(AVCFInternalSubtitleLayer)
AVFOUNDATIONCF_FWD_CLASS(AVCInternalHUDLayer)

#undef AVFOUNDATIONCF_FWD_CLASS
