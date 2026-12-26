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
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetReaderTrackOutput_ReferenceSampleExtraction = @"AVCFAssetReaderTrackOutput_ReferenceSampleExtraction";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyAsset = @"TrackAsset";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyAssociatedSubtitleTrack = @"TrackAssociatedSubtitleTrack";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyAvailableMetadataFormats = @"TrackAvailableMetadataFormats";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyCommonMetadata = @"TrackCommonMetadata";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyContainsMixedSubtitles = @"TrackContainsMixedSubtitles";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyContainsOnlyForcedSubtitles = @"TrackContainsOnlyForcedSubtitles";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyEnabled = @"TrackEnabled";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyEstimatedDataRate = @"TrackEstimatedDataRate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyExcludedFromAutoselectionInTrackGroup = @"TrackExcludedFromAutoselectionInTrackGroup";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyExtendedLanguageTag = @"TrackExtendedLanguageTag";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyFallbackTrack = @"TrackFallbackTrack";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyFormatDescriptions = @"TrackFormatDescriptions";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyFrameReorderingRequired = @"TrackFrameReorderingRequired";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyLanguageCode = @"TrackLanguageCode";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyLayer = @"TrackLayer";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyLocale = @"TrackLocale";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyMediaType = @"TrackMediaType";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyNaturalSize = @"TrackNaturalSize";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyNaturalTimeScale = @"TrackNaturalTimeScale";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyNominalFrameRate = @"TrackNominalFrameRate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyPairedForcedOnlySubtitlesTrack = @"TrackPairedForcedOnlySubtitlesTrack";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyPlayable = @"TrackPlayable";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyPreferredTransform = @"TrackPreferredTransform";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyPreferredVolume = @"TrackPreferredVolume";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertySegments = @"TrackSegments";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertySelfContained = @"TrackSelfContained";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyTimeRange = @"TrackTimeRange";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyTotalSampleDataLength = @"TrackTotalSampleDataLength";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAssetTrackPropertyTrackID = @"TrackID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAudioTimePitchAlgorithmSpectral = @"Spectral";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAudioTimePitchAlgorithmTimeDomain = @"TimeDomain";
AVFOUNDATIONCF_EXPORT NSString * const AVCFAudioTimePitchAlgorithmVarispeed = @"Varispeed";
AVFOUNDATIONCF_EXPORT NSString * const AVCFChannelLayoutKey = @"AVCFChannelLayoutKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeyRequestHLSMethodKey = @"HLSMethodKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeyRequestProtocolVersionsKey = @"ProtocolVersionsKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeyRequestRandomDeviceIdentifierSeedKey = @"RandomDeviceIdentifierSeedKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeyRequestRetryReason_ReceivedObsoleteContentKey = @"ReceivedObsoleteContentKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeyRequestRetryReason_ReceivedResponseWithExpiredLease = @"ReceivedResponseWithExpiredLease";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeyRequestRetryReason_TimedOut = @"TimedOut";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeyRequestShouldRandomizeDeviceIdentifierKey = @"ShouldRandomizeDeviceIdentifierKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeyRequest_RequiresValidationDataInSecureTokenKey = @"RequiresValidationDataInSecureTokenKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeySessionServerPlaybackContextOption_ProtocolVersions = @"ProtocolVersions";
AVFOUNDATIONCF_EXPORT NSString * const AVCFContentKeySessionServerPlaybackContextOption_ServerChallenge = @"ServerChallenge";
AVFOUNDATIONCF_EXPORT NSString * const AVCFCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime = @"AVCFCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime";
AVFOUNDATIONCF_EXPORT NSString * const AVCFCoordinatedPlaybackSuspensionReason_AudioSessionInterrupted = @"AVCFCoordinatedPlaybackSuspensionReason_AudioSessionInterrupted";
AVFOUNDATIONCF_EXPORT NSString * const AVCFCoordinatedPlaybackSuspensionReason_CoordinatedPlaybackNotPossible = @"AVCFCoordinatedPlaybackSuspensionReason_CoordinatedPlaybackNotPossible";
AVFOUNDATIONCF_EXPORT NSString * const AVCFCoordinatedPlaybackSuspensionReason_PlayingInterstitial = @"AVCFCoordinatedPlaybackSuspensionReason_PlayingInterstitial";
AVFOUNDATIONCF_EXPORT NSString * const AVCFCoordinatedPlaybackSuspensionReason_StallRecovery = @"AVCFCoordinatedPlaybackSuspensionReason_StallRecovery";
AVFOUNDATIONCF_EXPORT NSString * const AVCFCoordinatedPlaybackSuspensionReason_UserActionRequired = @"AVCFCoordinatedPlaybackSuspensionReason_UserActionRequired";
AVFOUNDATIONCF_EXPORT NSString * const AVCFExternalProtectionMonitorExternalProtectionStateChangedNotification = @"AVCFExternalProtectionMonitorExternalProtectionStateChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileType3GPP = @"public.3gpp";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeAIFC = @"public.aifc-audio";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeAIFF = @"public.aiff-audio";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeAMR = @"org.3gpp.adaptive-multi-rate-audio";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeAppleM4A = @"com.apple.m4a-audio";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeAppleM4V = @"com.apple.m4v-video";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeCoreAudioFormat = @"com.apple.coreaudio-format";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeHEIF = @"public.heif";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeJPEG = @"public.jpeg";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeMPEG4 = @"public.mpeg-4";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeProfileMPEG4AppleHLS = @"MPEG4AppleHLS";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeProfileMPEG4CMAFCompliant = @"MPEG4CMAFCompliant";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeQuickTimeMovie = @"com.apple.quicktime-movie";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFileTypeWAVE = @"com.microsoft.waveform-audio";
AVFOUNDATIONCF_EXPORT NSString * const AVCFFormatIDKey = @"AVCFFormatIDKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFInitializeProtectedContentPlaybackSupportAudioKey = @"AVCFInitializeProtectedContentPlaybackSupportAudioKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFInitializeProtectedContentPlaybackSupportExternalProtectionKey = @"AVInitializeProtectedContentPlaybackSupportExternalProtectionKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFInitializeProtectedContentPlaybackSupportStorageURLKey = @"AVCFInitializeProtectedContentPlaybackSupportStorageURLKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFInitializeProtectedContentPlaybackSupportVideoKey = @"AVCFInitializeProtectedContentPlaybackSupportVideoKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFLayerVideoGravityResize = @"AVCFLayerVideoGravityResize";
AVFOUNDATIONCF_EXPORT NSString * const AVCFLayerVideoGravityResizeAspect = @"AVCFLayerVideoGravityResizeAspect";
AVFOUNDATIONCF_EXPORT NSString * const AVCFLayerVideoGravityResizeAspectFill = @"AVCFLayerVideoGravityResizeAspectFill";
AVFOUNDATIONCF_EXPORT NSString * const AVCFLinearPCMBitDepthKey = @"AVCFLinearPCMBitDepthKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFLinearPCMIsBigEndianKey = @"AVCFLinearPCMIsBigEndianKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFLinearPCMIsFloatKey = @"AVCFLinearPCMIsFloatKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFLinearPCMIsNonInterleavedKey = @"AVCFLinearPCMIsNonInterleaved";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicAudible = @"AVCFMediaCharacteristicAudible";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicBinauralForHeadphones = @"public.binaural-for-headphones";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicContainsOnlyForcedSubtitles = @"public.subtitles.forced-only";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicDescribesMusicAndSoundForAccessibility = @"public.accessibility.describes-music-and-sound";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicDescribesVideoForAccessibility = @"public.accessibility.describes-video";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicDubbedTranslation = @"public.translation.dubbed";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicEasyToRead = @"public.easy-to-read";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicEnhancesSpeechIntelligibility = @"public.accessibility.enhances-speech-intelligibility";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicFrameBased = @"AVCFMediaCharacteristicFrameBased";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicHasLanguageDisplayNameAsName = @"com.apple.has-language-display-name-as-name";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicIndicatesNonRectilinearProjection = @"public.indicates-non-rectilinear-projection";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicIsAudioDownmix = @"public.downmix";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicIsAuxiliaryContent = @"public.auxiliary-content";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicIsMainProgramContent = @"public.main-program-content";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicIsOriginalContent = @"public.original-content";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicLanguageTranslation = @"public.translation";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicLegible = @"AVCFMediaCharacteristicLegible";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicTranscribesSpokenDialogForAccessibility = @"public.accessibility.transcribes-spoken-dialog";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicVisual = @"AVCFMediaCharacteristicVisual";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaCharacteristicVoiceOverTranslation = @"public.translation.voice-over";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaTypeAudio = @"soun";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaTypeClosedCaption = @"clcp";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaTypeMetadata = @"meta";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaTypeMuxed = @"muxx";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaTypeSubtitle = @"sbtl";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaTypeText = @"text";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaTypeTimecode = @"tmcd";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaTypeTimedMetadata = @"tmet";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMediaTypeVideo = @"vide";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadata3GPUserDataKeyAuthor = @"auth";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadata3GPUserDataKeyCopyright = @"cprt";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadata3GPUserDataKeyDescription = @"dscp";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadata3GPUserDataKeyGenre = @"gnre";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadata3GPUserDataKeyLocation = @"loci";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadata3GPUserDataKeyPerformer = @"perf";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadata3GPUserDataKeyRecordingYear = @"yrrc";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadata3GPUserDataKeyThumbnail = @"thmb";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadata3GPUserDataKeyTitle = @"titl";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyAlbumName = @"albumName";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyArtist = @"artist";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyArtwork = @"artwork";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyAuthor = @"author";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyContributor = @"contributor";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyCopyrights = @"copyrights";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyCreationDate = @"creationDate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyCreator = @"creator";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyDescription = @"description";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyFormat = @"format";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyIdentifier = @"identifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyLanguage = @"language";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyLastModifiedDate = @"lastModifiedDate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyLocation = @"location";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyMake = @"make";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyModel = @"model";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyPublisher = @"publisher";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyRelation = @"relation";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeySoftware = @"software";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeySource = @"source";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeySubject = @"subject";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyTitle = @"title";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataCommonKeyType = @"type";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataExtraAttributeBaseURIKey = @"baseURL";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataExtraAttributeDataTypeKey = @"dataType";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataExtraAttributeHREFKey = @"HREF";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataExtraAttributeValueURIKey = @"URL";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataFormatHLSMetadata = @"com.apple.quicktime.HLS";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataFormatID3Metadata = @"org.id3";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataFormatISOUserData = @"org.mp4ra";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataFormatQuickTimeMetadata = @"com.apple.quicktime.mdta";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataFormatQuickTimeUserData = @"com.apple.quicktime.udta";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataFormatiTunesMetadata = @"com.apple.itunes";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyAlbumSortOrder = @"TSOA";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyAlbumTitle = @"TALB";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyAttachedPicture = @"APIC";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyAudioEncryption = @"AENC";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyAudioSeekPointIndex = @"ASPI";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyBand = @"TPE2";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyBeatsPerMinute = @"TBPM";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyComments = @"COMM";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyCommercialInformation = @"WCOM";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyCommerical = @"COMR";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyComposer = @"TCOM";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyConductor = @"TPE3";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyContentGroupDescription = @"TIT1";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyContentType = @"TCON";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyCopyright = @"TCOP";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyCopyrightInformation = @"WCOP";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyDate = @"TDAT";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyEncodedBy = @"TENC";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyEncodedWith = @"TSSE";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyEncodingTime = @"TDEN";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyEncryption = @"ENCR";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyEqualization = @"EQUA";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyEqualization2 = @"EQU2";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyEventTimingCodes = @"ETCO";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyFileOwner = @"TOWN";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyFileType = @"TFLT";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyGeneralEncapsulatedObject = @"GEOB";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyGroupIdentifier = @"GRID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyInitialKey = @"TKEY";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyInternationalStandardRecordingCode = @"TSRC";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyInternetRadioStationName = @"TRSN";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyInternetRadioStationOwner = @"TRSO";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyInvolvedPeopleList_v23 = @"IPLS";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyInvolvedPeopleList_v24 = @"TIPL";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyLanguage = @"TLAN";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyLeadPerformer = @"TPE1";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyLength = @"TLEN";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyLink = @"LINK";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyLyricist = @"TEXT";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyMPEGLocationLookupTable = @"MLLT";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyMediaType = @"TMED";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyModifiedBy = @"TPE4";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyMood = @"TMOO";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyMusicCDIdentifier = @"MCDI";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyMusicianCreditsList = @"TMCL";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOfficialArtistWebpage = @"WOAR";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOfficialAudioFileWebpage = @"WOAF";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOfficialAudioSourceWebpage = @"WOAS";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOfficialInternetRadioStationHomepage = @"WORS";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOfficialPublisherWebpage = @"WPUB";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOriginalAlbumTitle = @"TOAL";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOriginalArtist = @"TOPE";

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
