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
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOriginalFilename = @"TOFN";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOriginalLyricist = @"TOLY";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOriginalReleaseTime = @"TDOR";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOriginalReleaseYear = @"TORY";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyOwnership = @"OWNE";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyPartOfASet = @"TPOS";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyPayment = @"WPAY";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyPerformerSortOrder = @"TSOP";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyPlayCounter = @"PCNT";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyPlaylistDelay = @"TDLY";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyPopularimeter = @"POPM";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyPositionSynchronization = @"POSS";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyPrivate = @"PRIV";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyProducedNotice = @"TPRO";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyPublisher = @"TPUB";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyRecommendedBufferSize = @"RBUF";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyRecordingDates = @"TRDA";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyRecordingTime = @"TDRC";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyRelativeVolumeAdjustment = @"RVAD";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyRelativeVolumeAdjustment2 = @"RVA2";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyReleaseTime = @"TDRL";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyReverb = @"RVRB";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeySeek = @"SEEK";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeySetSubtitle = @"TSST";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeySignature = @"SIGN";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeySize = @"TSIZ";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeySubTitle = @"TIT3";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeySynchronizedLyric = @"SYLT";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeySynchronizedTempoCodes = @"SYTC";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyTaggingTime = @"TDTG";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyTermsOfUse = @"USER";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyTime = @"TIME";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyTitleDescription = @"TIT2";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyTitleSortOrder = @"TSOT";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyTrackNumber = @"TRCK";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyUniqueFileIdentifier = @"UFID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyUnsynchronizedLyric = @"USLT";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyUserText = @"TXXX";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyUserURL = @"WXXX";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataID3MetadataKeyYear = @"TYER";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataISOUserDataKeyCopyright = @"cprt";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataISOUserDataKeyTaggedCharacteristic = @"tagc";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataItemPropertyDataValue = @"DataValue";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataItemPropertyDateValue = @"DateValue";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataItemPropertyExtraAttributes = @"ExtraAttributes";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataItemPropertyNumberValue = @"NumberValue";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataItemPropertyStringValue = @"StringValue";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataItemPropertyValue = @"Value";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataKeySpaceCommon = @"comn";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataKeySpaceID3 = @"org.id3";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataKeySpaceISOUserData = @"uiso";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataKeySpaceM3U8 = @"m3u8";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataKeySpaceQuickTimeMetadata = @"mdta";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataKeySpaceQuickTimeUserData = @"udta";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataKeySpaceiTunes = @"itsk";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataM3U8MetadataKeyName = @"NAME";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyAlbum = @"com.apple.quicktime.album";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyArranger = @"com.apple.quicktime.arranger";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyArtist = @"com.apple.quicktime.artist";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyArtwork = @"com.apple.quicktime.artwork";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyAuthor = @"com.apple.quicktime.author";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyCameraFrameReadoutTime = @"com.apple.quicktime.camera.framereadouttimeinmicroseconds";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyCameraIdentifier = @"com.apple.quicktime.camera.identifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyComment = @"com.apple.quicktime.comment";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyComposer = @"com.apple.quicktime.composer";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyContentIdentifier = @"com.apple.quicktime.content.identifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyCopyright = @"com.apple.quicktime.copyright";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyCreationDate = @"com.apple.quicktime.creationdate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyCredits = @"com.apple.quicktime.credits";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyDescription = @"com.apple.quicktime.description";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyDirector = @"com.apple.quicktime.director";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyDisplayName = @"com.apple.quicktime.displayname";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyEncodedBy = @"com.apple.quicktime.encodedby";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyGenre = @"com.apple.quicktime.genre";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyInformation = @"com.apple.quicktime.information";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyKeywords = @"com.apple.quicktime.keywords";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyLocationISO6709 = @"com.apple.quicktime.location.ISO6709";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyMake = @"com.apple.quicktime.make";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyModel = @"com.apple.quicktime.model";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyOriginalArtist = @"com.apple.quicktime.originalartist";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyPerformer = @"com.apple.quicktime.performer";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyPhonogramRights = @"com.apple.quicktime.phonogramrights";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyProducer = @"com.apple.quicktime.producer";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyPublisher = @"com.apple.quicktime.publisher";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeySoftware = @"com.apple.quicktime.software";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyYear = @"com.apple.quicktime.year";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeMetadataKeyiXML = @"info.ixml.xml";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyAlbum = @"@alb";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyArranger = @"@arg";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyArtist = @"@ART";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyAuthor = @"@aut";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyChapter = @"@chp";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyClassicTrackName = @"name";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyComment = @"@cmt";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyComposer = @"@com";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyCopyright = @"@cpy";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyCreationDate = @"@day";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyCredits = @"@src";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyDescription = @"@des";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyDirector = @"@dir";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyDisclaimer = @"@dis";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyEncodedBy = @"@enc";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyFullName = @"@nam";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyGenre = @"@gen";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyHostComputer = @"@hst";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyInformation = @"@inf";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyKeywords = @"@key";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyLocationISO6709 = @"@xyz";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyMake = @"@mak";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyModel = @"@mod";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyOriginalArtist = @"@ope";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyOriginalFormat = @"@fmt";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyOriginalSource = @"@src";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyPerformers = @"@prf";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyPhonogramRights = @"@phg";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyProducer = @"@prd";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyProduct = @"@PRD";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyPublisher = @"@pub";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeySoftware = @"@swr";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeySpecialPlaybackRequirements = @"@req";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyTaggedCharacteristic = @"tagc";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyTrack = @"@trk";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyTrackName = @"tnam";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyURLLink = @"@url";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyWarning = @"@wrn";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataQuickTimeUserDataKeyWriter = @"@wrt";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyAccountKind = @"akID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyAcknowledgement = @"@cak";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyAlbum = @"@alb";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyAlbumArtist = @"aART";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyAppleID = @"apID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyArranger = @"@arg";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyArtDirector = @"@ard";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyArtist = @"@ART";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyArtistID = @"atID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyAuthor = @"@aut";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyBeatsPerMin = @"tmpo";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyComposer = @"@wrt";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyConductor = @"@con";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyContentRating = @"rtng";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyCopyright = @"cprt";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyCoverArt = @"covr";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyCredits = @"@src";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyDescription = @"@des";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyDirector = @"@dir";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyDiscCompilation = @"cpil";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyDiscNumber = @"disk";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyEQ = @"@equ";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyEncodedBy = @"@enc";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyEncodingTool = @"@too";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyExecProducer = @"@xpd";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyGenreID = @"geID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyGrouping = @"grup";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyLinerNotes = @"@lnt";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyLyrics = @"@lyr";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyOnlineExtras = @"@url";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyOriginalArtist = @"@ope";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyPerformer = @"@prf";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyPhonogramRights = @"@phg";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyPlaylistID = @"plID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyPredefinedGenre = @"gnre";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyProducer = @"@prd";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyPublisher = @"@pub";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyRecordCompany = @"@mak";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyReleaseDate = @"@day";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeySoloist = @"@sol";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeySongID = @"cnID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeySongName = @"@nam";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeySoundEngineer = @"@sne";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyThanks = @"@thx";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyTrackNumber = @"trkn";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyTrackSubTitle = @"@st3";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyUserComment = @"@cmt";
AVFOUNDATIONCF_EXPORT NSString * const AVCFMetadataiTunesMetadataKeyUserGenre = @"@gen";
AVFOUNDATIONCF_EXPORT NSString * const AVCFNumberOfChannelsKey = @"AVCFNumberOfChannelsKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationParticipantStateKeyCoordinatingStart = @"CoordinatingStart";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationParticipantStateKeyCurrentItemIdentifier = @"CurrentIdentifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationParticipantStateKeyExpectedEndTime = @"ExpectedEndTime";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationParticipantStateKeyNextItemIdentifier = @"NextIdentifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationParticipantStateKeyProtocolVersion = @"ProtocolVersion";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationParticipantStateKeyReadyToSetNonZeroRate = @"ReadyToSetNonZeroRate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationParticipantStateKeySuspensionReasons = @"SuspensionReasons";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationParticipantStateKeyUUID = @"UUID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationTransportControlStateKeyIsAuthoritative = @"IsAuthoritative";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationTransportControlStateKeyItemIdentifier = @"Identifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationTransportControlStateKeyItemTime = @"Time";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationTransportControlStateKeyLamportTimestamp = @"LamportTimestamp";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationTransportControlStateKeyNetworkTime = @"NetworkTime";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationTransportControlStateKeyOriginatorUUID = @"OriginatorUUID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationTransportControlStateKeyPrerollRate = @"PrerollRate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationTransportControlStateKeyRate = @"Rate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinationTransportControlStateKeySeekPrecision = @"SeekPrecision";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyCommand = @"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyCommand";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyParticipantUUID = @"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyParticipantUUID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyRate = @"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyRate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyTime = @"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyTime";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectNotification = @"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinatorPlaybackObjectCommandSetRate = @"AVCFPlaybackCoordinatorPlaybackObjectCommandSetRate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinatorPlaybackObjectCommandSetRateAndTime = @"AVCFPlaybackCoordinatorPlaybackObjectCommandSetRateAndTime";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinatorPlaybackObjectCommandSetTime = @"AVCFPlaybackCoordinatorPlaybackObjectCommandSetTime";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinator_OtherParticipantsDidChangeNotification = @"AVCFPlaybackCoordinator_OtherParticipantsDidChangeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlaybackCoordinator_SuspensionReasonsDidChangeNotification = @"AVCFPlaybackCoordinator_SuspensionReasonsDidChangeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerAppliesMediaSelectionCriteriaAutomaticallyKey = @"AVCFPlayerAppliesMediaSelectionCriteriaAutomaticallyKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerAudioSessionModeDefault = @"AVCFPlayerAudioSessionModeDefault";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerAudioSessionModeMoviePlayback = @"AVCFPlayerAudioSessionModeMoviePlayback";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerCanOverlapPlaybackConditionsDidChangeNotification = @"AVCFPlayerCanOverlapPlaybackConditionsDidChangeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerCurrentItemDidChangeAdvancementAfterErrorReason = @"ReasonAdvanceDueToError";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerCurrentItemDidChangeAdvancementAtItemEndTimeReason = @"ReasonAdvanceAtEnd";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerCurrentItemDidChangeAdvancementForOverlappedPlaybackReason = @"ReasonAdvanceForOverlappedPlayback";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerCurrentItemDidChangeEnqueueingReason = @"ReasonAddToPlayQueue";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerCurrentItemDidChangeReasonKey = @"ReasonForCurrentItemDidChange";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerCurrentItemDidChangeRemovalReason = @"ReasonRemoveFromPlayqueue";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerCurrentItemDidChangeUnknownReason = @"ReasonUnknown";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerCurrentPlayerItemChangedNotification = @"AVCFPlayerCurrentPlayerItemChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerEnableHardwareAcceleratedVideoDecoderKey = @"AVCFPlayerEnableHardwareAcceleratedVideoDecoderKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncNotification = @"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonCurrentSegmentChanged = @"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonCurrentSegmentChanged";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonKey = @"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonLoadedTimeRangesChanged = @"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonLoadedTimeRangesChanged";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonSegmentsChanged = @"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonSegmentsChanged";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerInterstitialEventJoinCue = @"AVCFPlayerInterstitialEventJoinCue";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerInterstitialEventLeaveCue = @"AVCFPlayerInterstitialEventLeaveCue";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeErrorKey = @"AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeErrorKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeEventKey = @"AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeEventKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeNotification = @"AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeStatusKey = @"AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeStatusKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerInterstitialEventMonitorCurrentEventDidChangeNotification = @"AVCFPlayerInterstitialEventMonitorCurrentEventDidChangeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerInterstitialEventMonitorEventsDidChangeNotification = @"AVCFPlayerInterstitialEventMonitorEventsDidChangeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerInterstitialEventNoCue = @"AVCFPlayerInterstitialEventNoCue";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerIsAirPlayVideoActiveDidChangeNotification = @"AVCFPlayerIsAirPlayVideoActiveDidChangeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerIsMutedChangedNotification = @"AVCFPlayerIsMutedChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemAudibleDRMInfoGroupID = @"AVCFPlayerItemAudibleDRMInfoGroupID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemBecameCurrentNotification = @"AVCFPlayerItemBecameCurrentNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemDidPlayToEndTimeNotification = @"AVCFPlayerItemDidPlayToEndTimeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemDurationChangedNotification = @"AVCFPlayerItemDurationChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemDurationParameter = @"CurrentDuration";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemDurationProperty = @"AVCFPlayerItemDuration";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemExternalProtectionRequiredForPlaybackChanged = @"AVCFPlayerItemExternalProtectionRequiredForPlaybackChanged";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemFailedToBecomeReadyForInspectionErrorKey = @"AVCFPlayerItemFailedToBecomeReadyForInspectionErrorKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemFailedToBecomeReadyForInspectionNotification = @"AVCFPlayerItemFailedToBecomeReadyForInspectionNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemFailedToBecomeReadyForPlaybackErrorKey = @"AVCFPlayerItemFailedToBecomeReadyForPlaybackErrorKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemFailedToBecomeReadyForPlaybackNotification = @"AVCFPlayerItemFailedToBecomeReadyForPlaybackNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemFailedToPlayToEndTimeErrorKey = @"AVCFPlayerItemFailedToPlayToEndTimeErrorKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemFailedToPlayToEndTimeNotification = @"AVCFPlayerItemFailedToPlayToEndTimeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemGaplessInfoDurationInFramesKey = @"AVCFPlayerItemGaplessInfoDurationInFramesKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemGaplessInfoEncodingDelayInFramesKey = @"AVCFPlayerItemGaplessInfoEncodingDelayInFramesKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemGaplessInfoEncodingDrainInFramesKey = @"AVCFPlayerItemGaplessInfoEncodingDrainInFramesKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemGaplessInfoHeuristicInfoKey = @"AVCFPlayerItemGaplessInfoHeuristicInfoKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemGaplessInfoLastPacketsResyncKey = @"AVCFPlayerItemGaplessInfoLastPacketsResyncKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemIsPlaybackBufferEmptyChangedNotification = @"AVCFPlayerItemIsPlaybackBufferEmptyChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemIsPlaybackBufferFullChangedNotification = @"AVCFPlayerItemIsPlaybackBufferFullChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemIsPlaybackLikelyToKeepUpChangedNotification = @"AVCFPlayerItemIsPlaybackLikelyToKeepUpChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemLegibleOutputTextStylingResolutionDefault = @"AVCFPlayerItemLegibleOutputTextStylingResolutionDefault";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemLegibleOutputTextStylingResolutionSourceAndRulesOnly = @"AVCFPlayerItemLegibleOutputTextStylingResolutionSourceAndRulesOnly";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemLoadedTimeRangesChangedNotification = @"AVCFPlayerItemLoadedTimeRangesChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemMediaSelectionDidChangeNotification = @"AVCFPlayerItemMediaSelectionDidChangeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemOverlappedPlaybackDidCompleteNotification = @"AVCFPlayerItemOverlappedPlaybackDidCompleteNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemOverlappedPlaybackWillBeginNotification = @"AVCFPlayerItemOverlappedPlaybackWillBeginNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemPlayerAttachedNotification = @"AVCFPlayerItemPlayerAttachedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemPresentationSizeChangedNotification = @"AVCFPlayerItemPresentationSizeChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemPresentationSizeParameter = @"CurrentDimensions";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemPresentationSizeProperty = @"AVCFPlayerItemPresentationSize";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemSeekDidCancelNotification = @"AVCFPlayerItemSeekDidCancelNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemSeekDidCompleteNotification = @"AVCFPlayerItemSeekDidCompleteNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemSeekableTimeRangesChangedNotification = @"AVCFPlayerItemSeekableTimeRangesChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemSpatialAudioRenderingDidChangeNotification = @"AVCFPlayerItemSpatialAudioRenderingDidChangeNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemStartedPlaybackNotification = @"AVCFPlayerItemStartedPlaybackNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemStatusChangedNotification = @"AVCFPlayerItemStatusChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemStatusParameter = @"CurrentStatus";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemStoppedBeingCurrentNotification = @"AVCFPlayerItemStoppedBeingCurrentNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemTimeJumpedNotification = @"AVCFPlayerItemTimeJumpedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemTimeJumpedOriginatingParticipantKey = @"AVCFPlayerItemTimeJumpedOriginatingParticipantKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemTimedMetadataChangedNotification = @"AVCFPlayerItemTimedMetadataChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemTracksChangedNotification = @"AVCFPlayerItemTracksChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemTracksParameter = @"CurrentTrackIDArray";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemTracksProperty = @"AVCFPlayerItemTracks";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerItemWasRemovedFromPlayQueueNotification = @"AVCFPlayerItemWasRemovedFromPlayQueueNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerLayerIsReadyForDisplayChangedNotification = @"AVCFPlayerLayerIsReadyForDisplayChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerLayerIsReadyForDisplayStatus = @"AVCFPlayerLayerIsReadyForDisplayStatus";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerMediaSelectionCriteriaKey = @"AVCFPlayerMediaSelectionCriteriaKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerMediaSelectionCriteriaPreferredCharacteristicsKey = @"AVCFPlayerMediaSelectionCriteriaPreferredCharacteristicsKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerMediaSelectionCriteriaPreferredLanguagesKey = @"AVCFPlayerMediaSelectionCriteriaPreferredLanguagesKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerMediaSelectionCriteriaPremiumCharacteristicsKey = @"AVCFPlayerMediaSelectionCriteriaPremiumCharacteristicsKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerMediaSelectionCriteriaPrincipalCharacteristicsKey = @"AVCFPlayerMediaSelectionCriteriaPrincipalCharacteristicsKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerMultichannelAudioStrategy_MatchMultichannelTrackPreferenceToAudioDevice = @"AVCFPlayerMultichannelAudioStrategy_MatchMultichannelTrackPreferenceToAudioDevice";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerMultichannelAudioStrategy_PreferAC3ViaExclusivePassthrough = @"AVCFPlayerMultichannelAudioStrategy_PreferAC3ViaExclusivePassthrough";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerMultichannelAudioStrategy_PreferExclusivePassthrough = @"AVCFPlayerMultichannelAudioStrategy_PreferExclusivePassthrough";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerMultichannelAudioStrategy_PreferStereo = @"AVCFPlayerMultichannelAudioStrategy_PreferStereo";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerOptionKey_LoggingIdentifier = @"AVCFPlayerOptionKey_LoggingIdentifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerOptionKey_SupportsAdvanceTimeForOverlappedPlayback = @"AVCFPlayerOptionKey_SupportsAdvanceTimeForOverlappedPlayback";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerOptionKey_SupportsSpeedRamps = @"AVCFPlayerOptionKey_SupportsSpeedRamps";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerPlaybackWasInterruptedNotification = @"AVCFPlayerPlaybackWasInterruptedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerRateChangedNotification = @"AVCFPlayerRateChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerRateDidChangeOriginatingParticipantKey = @"AVCFPlayerRateDidChangeOriginatingParticipantKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerStatusChangedNotification = @"AVCFPlayerStatusChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayerVolumeChangedNotification = @"AVCFPlayerVolumeChangedNotification";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPlayer_FigPlayerProperty_Rate = @"AVCFPlayer_FigPlayerProperty_Rate";
AVFOUNDATIONCF_EXPORT NSString * const AVCFPropertyListForProxyCreationOption_ReduceMetadataForPhotoLibrary = @"AVCFPropertyListForProxyCreationOption_ReduceMetadataForPhotoLibrary";
AVFOUNDATIONCF_EXPORT NSString * const AVCFProtectedContentProviderCommon = @"AVCFProtectedContentProviderCommon";
AVFOUNDATIONCF_EXPORT NSString * const AVCFProtectedContentProviderFairPlay = @"AVCFProtectedContentProviderFairPlay";
AVFOUNDATIONCF_EXPORT NSString * const AVCFSampleRateKey = @"AVCFSampleRateKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFStreamingKeyDeliveryContentKeyType = @"com.apple.streamingkeydelivery.contentkey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFStreamingKeyDeliveryPersistentContentKeyType = @"com.apple.streamingkeydelivery.persistentcontentkey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetAlternativeConfigurationContentProviderKey = @"ContentProvider";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetAlternativeConfigurationMediaIdentifierKey = @"MediaIdentifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetAlternativeConfigurationOptionsKey = @"AVCFURLAssetAlternativeConfigurationOptionsKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetAlternativeConfigurationServiceIdentifierKey = @"ServiceIdentifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetAlternativeConfigurationServiceInformationKey = @"ServiceInformationKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetAlternativeConfigurationServiceInformationSessionIDKey = @"QOSSessionID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetAlternativeConfigurationStorefrontIDKey = @"StorefrontID";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetAlternativeConfigurationiTunesServiceMonitoringKey = @"iTunesServiceMonitoringKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetCacheKey = @"AVCFURLAssetCacheKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetDownloadDestinationURLKey = @"AssetDownloadDestinationURLKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetHeaderFieldsKey = @"AVCFURLAssetHeaderFieldsKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetInheritURIQueryComponentFromReferencingURIKey = @"AVCFURLAssetInheritURIQueryComponentFromReferencingURIKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetInitialPreloadedPlaylistKey = @"AVCFURLAssetInitialPreloadedPlaylistKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetOptionKey_LoggingIdentifier = @"LoggingIdentifier";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetPlayabilityValidationPropertyListKey = @"AssetPlayabilityValidationPropertyList";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetPreferPreciseDurationAndTimingKey = @"AssetPreferPreciseDurationAndTiming";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetPrimarySessionIdentifierKey = @"AVCFURLAssetPrimarySessionIdentifierKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetProtectedContentSupportStorageURLKey = @"AssetProtectedContentSupportStorageURLKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetPurchaseBundleKey = @"AssetPurchaseBundleKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetReferenceRestrictionsKey = @"AssetReferenceRestrictionsKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetResolvedURLKey = @"AssetResolvedURLKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetShouldMatchDataInCacheByURLPathComponentOnlyKey = @"AVCFURLAssetShouldMatchDataInCacheByURLPathComponentOnlyKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetShouldMatchDataInCacheByURLWithoutQueryComponentKey = @"AVCFURLAssetShouldMatchDataInCacheByURLWithoutQueryComponentKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetShouldPrepareToOptimizeForExclusivePlaybackKey = @"AVCFURLAssetShouldPrepareToOptimizeForExclusivePlaybackKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentAlternateContentInfoAssetURLStringKey = @"AVCFURLAssetiTunesStoreContentAlternateContentInfoAssetURLStringKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentAlternateContentInfoKey = @"AVCFURLAssetiTunesStoreContentAlternateContentInfoKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentDSIDKey = @"AVCFURLAssetiTunesStoreContentDSIDKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentDownloadParametersKey = @"AVCFURLAssetiTunesStoreContentDownloadParametersKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentHLSAssetURLStringKey = @"AVCFURLAssetiTunesStoreContentHLSAssetURLStringKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentIDKey = @"AVCFURLAssetiTunesStoreContentIDKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentInfoKey = @"AVCFURLAssetiTunesStoreContentInfoKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentPurchasedMediaKindKey = @"AVCFURLAssetiTunesStoreContentPurchasedMediaKindKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentRentalIDKey = @"AVCFURLAssetiTunesStoreContentRentalIDKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentTypeKey = @"AVCFURLAssetiTunesStoreContentTypeKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFURLAssetiTunesStoreContentUserAgentKey = @"AVCFURLAssetiTunesStoreContentUserAgentKey";
AVFOUNDATIONCF_EXPORT NSString * const AVCFVideoFrameRateConversionAlgorithmFast = @"AVCFVideoFrameRateConversionAlgorithmFast";
AVFOUNDATIONCF_EXPORT NSString * const AVCFVideoFrameRateConversionAlgorithmPrecise = @"AVCFVideoFrameRateConversionAlgorithmPrecise";
AVFOUNDATIONCF_EXPORT NSString * const AVFoundationCFBundleIdentifier = @"com.apple.avfoundationcf";
AVFOUNDATIONCF_EXPORT NSString * const AVFoundationCFErrorDomain = @"AVFoundationCFErrorDomain";
AVFOUNDATIONCF_EXPORT NSString * const kAIGRequestKey_RequestID = @"RequestID";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperationType_Repackage = @"kAVCFMediaComputeOperationType_Repackage";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperationType_Transcode = @"kAVCFMediaComputeOperationType_Transcode";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_DTP_1280 = @"kAVCFMediaComputeOperation_Preset_DTP_1280";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_DTP_1920 = @"kAVCFMediaComputeOperation_Preset_DTP_1920";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_DTP_3840 = @"kAVCFMediaComputeOperation_Preset_DTP_3840";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_DTP_480 = @"kAVCFMediaComputeOperation_Preset_DTP_480";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_DTP_640 = @"kAVCFMediaComputeOperation_Preset_DTP_640";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_DTP_960 = @"kAVCFMediaComputeOperation_Preset_DTP_960";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_HEIF_Medium = @"kAVCFMediaComputeOperation_Preset_HEIF_Medium";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_ICPLAux = @"kAVCFMediaComputeOperation_Preset_ICPLAux";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_ICPLAuxHD = @"kAVCFMediaComputeOperation_Preset_ICPLAuxHD";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_1080 = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_1080";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_1080WithHDR = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_1080WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_126 = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_126";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_126WithHDR = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_126WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiView = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiViewWithHDR = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiViewWithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_1440_1440_MultiView = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_1440_1440_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_1440p = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_1440p";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiView = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiViewWithHDR = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiViewWithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1920_MultiView = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1920_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_2160 = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_2160";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_2160WithHDR = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_2160WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_480 = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_480";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_480WithHDR = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_480WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_480p = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_480p";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_720 = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_720";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_720WithHDR = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_720WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_960_960_MultiView = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_960_960_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_IFrameTrack_960p = @"kAVCFMediaComputeOperation_Preset_IFrameTrack_960p";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_JPEG_Medium = @"kAVCFMediaComputeOperation_Preset_JPEG_Medium";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_Original = @"kAVCFMediaComputeOperation_Preset_Original";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1280_720 = @"kAVCFMediaComputeOperation_Preset_fMP4_1280_720";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1280_720WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_1280_720WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120 = @"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60 = @"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiView = @"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiViewWithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiViewWithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1440_1440 = @"kAVCFMediaComputeOperation_Preset_fMP4_1440_1440";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1440_1440_MultiView = @"kAVCFMediaComputeOperation_Preset_fMP4_1440_1440_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080 = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120 = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60 = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiView = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHigh = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHigh";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHighWithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHighWithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewWithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewWithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_1920_1920_MultiView = @"kAVCFMediaComputeOperation_Preset_fMP4_1920_1920_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_3840_2160 = @"kAVCFMediaComputeOperation_Preset_fMP4_3840_2160";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_3840_2160WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_3840_2160WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60 = @"kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_480_480 = @"kAVCFMediaComputeOperation_Preset_fMP4_480_480";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_640_360 = @"kAVCFMediaComputeOperation_Preset_fMP4_640_360";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_640_360WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_640_360WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_640_360_60 = @"kAVCFMediaComputeOperation_Preset_fMP4_640_360_60";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_640_360_60WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_640_360_60WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_640_360_60_720pBitrate = @"kAVCFMediaComputeOperation_Preset_fMP4_640_360_60_720pBitrate";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_640_360_720pBitrate = @"kAVCFMediaComputeOperation_Preset_fMP4_640_360_720pBitrate";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_854_480 = @"kAVCFMediaComputeOperation_Preset_fMP4_854_480";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_854_480WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_854_480WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_854_480_60 = @"kAVCFMediaComputeOperation_Preset_fMP4_854_480_60";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_854_480_60WithHDR = @"kAVCFMediaComputeOperation_Preset_fMP4_854_480_60WithHDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_854_480_60_720pBitrate = @"kAVCFMediaComputeOperation_Preset_fMP4_854_480_60_720pBitrate";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_854_480_720pBitrate = @"kAVCFMediaComputeOperation_Preset_fMP4_854_480_720pBitrate";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_960_960 = @"kAVCFMediaComputeOperation_Preset_fMP4_960_960";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Preset_fMP4_960_960_MultiView = @"kAVCFMediaComputeOperation_Preset_fMP4_960_960_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Repackage_AudioFormat = @"kAVCFMediaComputeOperation_Repackage_AudioFormat";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeOperation_Repackage_fMP4Segment = @"kAVCFMediaComputeOperation_Repackage_fMP4Segment";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeRequest_Option_LogSuffix_Key = @"kAVCFMediaComputeRequest_Option_LogSuffix_Key";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeRequest_Option_OmitSceneLuminanceTrack = @"kAVCFMediaComputeRequest_Option_OmitSceneLuminanceTrack";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeRequest_Option_fMP4ExpectedTargetDuration = @"kAVCFMediaComputeRequest_Option_fMP4ExpectedTargetDuration";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeRequest_Option_fMP4RequestMaximunResolutionPreset = @"kAVCFMediaComputeRequest_Option_fMP4RequestMaximunResolutionPreset";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeRequest_RecoverableError_Key = @"kAVCFMediaComputeRequest_RecoverableError_Key";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeSettingsKey_DTP = @"kAVCFMediaComputeSettingsKey_DTP";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeSettingsKey_Height = @"kAVCFMediaComputeSettingsKey_Height";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeSettingsKey_IFrameTrack = @"kAVCFMediaComputeSettingsKey_IFrameTrack";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeSettingsKey_MaxFrameRate = @"kAVCFMediaComputeSettingsKey_MaxFrameRate";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeSettingsKey_MultiView = @"kAVCFMediaComputeSettingsKey_MultiView";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeSettingsKey_SDR = @"kAVCFMediaComputeSettingsKey_SDR";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeSettingsKey_VideoAverageBitRate = @"kAVCFMediaComputeSettingsKey_VideoAverageBitRate";
AVFOUNDATIONCF_EXPORT NSString * const kAVCFMediaComputeSettingsKey_Width = @"kAVCFMediaComputeSettingsKey_Width";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define AVFOUNDATIONCF_STUB_FN(fn) AVFOUNDATIONCF_EXPORT void *fn(void) { return NULL; }
AVFOUNDATIONCF_STUB_FN(AVCFAggregateAssetDownloadSessionCopyError)
AVFOUNDATIONCF_STUB_FN(AVCFAggregateAssetDownloadSessionCopyLoadedTimeRangesForMediaSelection)
AVFOUNDATIONCF_STUB_FN(AVCFAggregateAssetDownloadSessionCreateWithAsset)
AVFOUNDATIONCF_STUB_FN(AVCFAggregateAssetDownloadSessionGetDownloadStatus)
AVFOUNDATIONCF_STUB_FN(AVCFAggregateAssetDownloadSessionGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAggregateAssetDownloadSessionLoadMetadata)
AVFOUNDATIONCF_STUB_FN(AVCFAggregateAssetDownloadSessionPause)
AVFOUNDATIONCF_STUB_FN(AVCFAggregateAssetDownloadSessionStart)
AVFOUNDATIONCF_STUB_FN(AVCFAggregateAssetDownloadSessionStop)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheCopyAllKeys)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheCopyDefaultCache)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheCopyMediaSelectionOptionsInMediaSelectionGroup)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheCopyURL)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheCreateWithAsset)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheCreateWithURL)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheGetCurrentSize)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheGetMaxEntrySize)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheGetMaxSize)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheGetSizeOfEntryForKey)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheIsPlayableOffline)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheRemoveEntryForKey)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheSetMaxEntrySize)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCacheSetMaxSize)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCancelLoading)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyAssetTrackWithTrackID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyAssetTracks)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyAudioAlternatesTrackGroup)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyAvailableChapterLocales)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyAvailableMediaCharacteristicsWithMediaSelectionOptions)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyAvailableMetadataFormats)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyAvailableVideoDynamicRanges)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyChapterMetadataGroupsWithTitleLocale)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyCommonMetadata)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyCreationDate)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyLyrics)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyMetadataForFormat)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyPropertyListForProxy)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyResolvedURL)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopySubtitleAlternatesTrackGroup)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyTrackGroups)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyTracksWithMediaCharacteristic)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCopyTracksWithMediaType)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCreatePropertyListForProxyWithOptions)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCreateProxyWithPropertyList)
AVFOUNDATIONCF_STUB_FN(AVCFAssetCreateWithByteStreamAndOptions)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionCancelExport)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionCopyError)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionCopyMetadata)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionCopyMetadataItemFilter)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionCopyOutputFileType)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionCopyOutputURL)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionCopyPresetName)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionCopySupportedFileTypes)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionCreateWithAssetAndPreset)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionExportAsynchronouslyWithCompletionCallback)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionGetAudioMix)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionGetClassID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionGetProgress)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionGetStatus)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionGetTimeRange)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionGetVideoFrameRateConversionAlgorithm)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionSetAudioMix)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionSetMetadata)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionSetMetadataItemFilter)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionSetOutputFileType)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionSetOutputURL)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionSetTimeRange)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionSetUsesHardwareVideoEncoderIfAvailable)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionSetVideoFrameRateConversionAlgorithm)
AVFOUNDATIONCF_STUB_FN(AVCFAssetExportSessionUsesHardwareVideoEncoderIfAvailable)
AVFOUNDATIONCF_STUB_FN(AVCFAssetGetDuration)
AVFOUNDATIONCF_STUB_FN(AVCFAssetGetMaximumVideoResolution)
AVFOUNDATIONCF_STUB_FN(AVCFAssetGetNaturalSize)
AVFOUNDATIONCF_STUB_FN(AVCFAssetGetPreferredRate)
AVFOUNDATIONCF_STUB_FN(AVCFAssetGetPreferredTransform)
AVFOUNDATIONCF_STUB_FN(AVCFAssetGetSelectionGroupForMediaCharacteristic)
AVFOUNDATIONCF_STUB_FN(AVCFAssetGetStatusOfValueForProperty)
AVFOUNDATIONCF_STUB_FN(AVCFAssetGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetHasCompressedMovieAtom)
AVFOUNDATIONCF_STUB_FN(AVCFAssetHasProtectedContent)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorAppliesPreferredTrackTransform)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorCancelAllCGImageGeneration)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorCopyCGImageAtTime)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorCreateWithAsset)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorGenerateCGImagesAsynchronouslyForTimes)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorGetApertureMode)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorGetMaximumSize)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorGetRequestedTimeToleranceAfter)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorGetRequestedTimeToleranceBefore)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorSetApertureMode)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorSetAppliesPreferredTrackTransform)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorSetMaximumSize)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorSetRequestedTimeToleranceAfter)
AVFOUNDATIONCF_STUB_FN(AVCFAssetImageGeneratorSetRequestedTimeToleranceBefore)
AVFOUNDATIONCF_STUB_FN(AVCFAssetIsExportable)
AVFOUNDATIONCF_STUB_FN(AVCFAssetIsPlayable)
AVFOUNDATIONCF_STUB_FN(AVCFAssetIsProxy)
AVFOUNDATIONCF_STUB_FN(AVCFAssetIsReadable)
AVFOUNDATIONCF_STUB_FN(AVCFAssetLoadValuesAsynchronouslyForProperties)
AVFOUNDATIONCF_STUB_FN(AVCFAssetProvidesPreciseDurationAndTiming)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderAddOutput)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderAudioMixOutputCreateWithOutputSettings)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderCanAddOutput)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderCancelReading)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderCopyAsset)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderCopyError)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderCopyOutputs)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderCreateWithAsset)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderGetStatus)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderGetTimeRange)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderOutputCopyMediaType)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderOutputCopyNextSampleBuffer)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderOutputCopyOutputSettings)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderOutputCopyTrack)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderOutputCopyTracks)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderOutputGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderSetTimeRange)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderStartReading)
AVFOUNDATIONCF_STUB_FN(AVCFAssetReaderTrackOutputCreateWithOutputSettings)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoaderGetCallbackQueue)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoaderGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoaderSetCallbacks)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoadingRequestCopyRenewalDate)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoadingRequestCreateStreamingContentKeyRequestDataForApp)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoadingRequestFinishLoadingWithError)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoadingRequestFinishLoadingWithResponse)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoadingRequestGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoadingRequestGetURLRequest)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoadingRequestIsFinished)
AVFOUNDATIONCF_STUB_FN(AVCFAssetResourceLoadingRequestSetRenewalDate)
AVFOUNDATIONCF_STUB_FN(AVCFAssetShouldPrepareToOptimizeForExclusivePlayback)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackCopyAsset)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackCopyAvailableMetadataFormats)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackCopyCommonMetadata)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackCopyExtendedLanguageTag)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackCopyFormatDescriptions)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackCopyLanguageCode)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackCopyMetadataForFormat)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetEstimatedDataRate)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetMediaType)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetNaturalSize)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetNaturalTimeScale)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetNominalFrameRate)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetNonDroppableFrameRate)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetPreferredTransform)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetStatusOfValueForProperty)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetTimeRange)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetTotalSampleDataLength)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetTrackID)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGetUneditedSampleCount)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackGroupCreateWithAssetAndTrackIDs)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackHasMediaCharacteristic)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackIsEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackIsExcludedFromAutoselectionInTrackGroup)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackIsFrameReorderingRequired)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackIsPlayable)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackIsSelfContained)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackLoadValuesAsynchronouslyForProperties)
AVFOUNDATIONCF_STUB_FN(AVCFAssetTrackSetPreferredTransform)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixCreateMutable)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixEffectGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixGetInputParameters)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersAddEffect)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersCopyEffects)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersCreateMutableForCrossFadeWithTrack)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersCreateMutableWithTrack)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersGetAudioTapProcessor)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersGetAudioTimePitchAlgorithm)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersGetVolumeRamp)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersGetVolumeRampWithMode)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersRemoveAllEffects)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersRemoveEffect)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersSetAudioTapProcessor)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersSetAudioTimePitchAlgorithm)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersSetVolume)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersSetVolumeRamp)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixInputParametersSetVolumeRampWithMode)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectCopyDSPGraphText)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectCopyIdentifier)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectCopyParametersScheduled)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectCopyProperties)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectCreateWithDSPGraphTextAndScheduledParameterEvents)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectParameterCopyAsDictionary)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectParameterMakeFromDictionary)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectScheduledParameterEventCreate)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectScheduledParameterEventCreateWithCFParameters)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixProcessingEffectScheduledParameterEventGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFAudioMixSetInputParameters)
AVFOUNDATIONCF_STUB_FN(AVCFAudioTimePitchAlgorithmIsValid)
AVFOUNDATIONCF_STUB_FN(AVCFCompositionCreateMutable)
AVFOUNDATIONCF_STUB_FN(AVCFCompositionGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_CanProvidePersistableKey)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_CopyError)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_CopyIdentifier)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_CopyOptions)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_CreatePersistableKey)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_GetStatus)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_MakeKeyRequestData)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_ProcessKeyResponse)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_ProcessKeyResponseError)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyRequest_RespondByRequestingPersistableKeyRequest)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyResponse_CreateWithFairPlayKeyResponseData)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeyResponse_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_AddRecipient)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_CopyRecipients)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_CreateWithCallbacks)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_Expire)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_GetCallbackQueue)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_InvalidateAllPersistableKeys)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_InvalidatePersistableKey)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_MakeSecureTokenForExpirationDate)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_ProcessKeyRequest)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_RemoveRecipient)
AVFOUNDATIONCF_STUB_FN(AVCFContentKeySession_RenewExpiringResponseData)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackParticipant_CopyPlaybackSuspensionReasons)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackParticipant_CopyUUID)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackParticipant_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackParticipant_IsReadyToPlay)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackSuspension_CopyBeginDate)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackSuspension_CopyReason)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackSuspension_End)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackSuspension_EndProposingNewTime)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackSuspension_GetFigSuspension)
AVFOUNDATIONCF_STUB_FN(AVCFCoordinatedPlaybackSuspension_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFCreateLocalizedError)
AVFOUNDATIONCF_STUB_FN(AVCFCreateLocalizedErrorWithUnderlyingOSStatus)
AVFOUNDATIONCF_STUB_FN(AVCFDateRangeMetadataGroupCopyClassifyingLabel)
AVFOUNDATIONCF_STUB_FN(AVCFDateRangeMetadataGroupCopyEndDate)
AVFOUNDATIONCF_STUB_FN(AVCFDateRangeMetadataGroupCopyItems)
AVFOUNDATIONCF_STUB_FN(AVCFDateRangeMetadataGroupCopyStartDate)
AVFOUNDATIONCF_STUB_FN(AVCFDateRangeMetadataGroupCopyUniqueID)
AVFOUNDATIONCF_STUB_FN(AVCFDateRangeMetadataGroupGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFExternalProtectionMonitorGetExternalProtectionState)
AVFOUNDATIONCF_STUB_FN(AVCFExternalProtectionMonitorGetSharedMonitor)
AVFOUNDATIONCF_STUB_FN(AVCFLoggingIdentifier_Create)
AVFOUNDATIONCF_STUB_FN(AVCFLoggingIdentifier_CreateDerivedIdentifier)
AVFOUNDATIONCF_STUB_FN(AVCFLoggingIdentifier_CreateForAsset)
AVFOUNDATIONCF_STUB_FN(AVCFLoggingIdentifier_CreateForPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFLoggingIdentifier_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFLoggingIdentifier_Get_Name)
AVFOUNDATIONCF_STUB_FN(AVCFLoggingIdentifier_Get_cName)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeCopySettingsForPreset)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_Cancel)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_CopyAsset)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_CopySyncFrameAlignedTimeRanges)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_Create)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_CreateWithAsset)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_GetPriority)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_GetProgress)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_GetState)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_Resume)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_SetPriority)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_Start)
AVFOUNDATIONCF_STUB_FN(AVCFMediaComputeRequest_Suspend)
AVFOUNDATIONCF_STUB_FN(AVCFMediaCompute_CreateDestinationByteStream)
AVFOUNDATIONCF_STUB_FN(AVCFMediaCompute_CreateIFrameDestinationByteStream)
AVFOUNDATIONCF_STUB_FN(AVCFMediaCompute_CreateSourceByteStream)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCopyOptionsFromArrayFilteredAndSortedAccordingToPreferredLanguages)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCopyOptionsFromArrayWithLocale)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCopyOptionsFromArrayWithMediaCharacteristics)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCopyOptionsFromArrayWithoutMediaCharacteristics)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCopyPlayableOptionsFromArray)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCopySelectedMediaOptionInMediaSelectionGroup)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCreateMutableCopy)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCriteriaCreateFigDictionary)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCriteriaCreateWithFigDictionary)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionCriteriaGetFigMediaCharacteristicWithMediaCharacteristic)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionGroupAllowsEmptySelection)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionGroupCreateWithAssetAndDictionary)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionGroupGetDefaultOption)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionGroupGetOptionWithPropertyList)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionGroupGetOptions)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionGroupGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionMediaSelectionCriteriaCanBeAppliedAutomatically)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionCopyAvailableMetadataFormats)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionCopyCommonMetadata)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionCopyDisplayNameWithLocale)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionCopyLocale)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionCopyMediaSubTypes)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionCopyMetadataForFormat)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionCopyPropertyList)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionGetAssociatedOptionInGroup)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionGetExtendedLanguageTag)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionGetFallbackIDs)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionGetMediaCharacteristics)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionGetMediaType)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionGetOptionID)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionHasMediaCharacteristic)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionOptionIsPlayable)
AVFOUNDATIONCF_STUB_FN(AVCFMediaSelectionSelectMediaOptionInMediaSelectionGroup)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCancelLoading)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyCommonKey)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyDataType)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyDataTypeNameSpace)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyDataValue)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyDateValue)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyExtraAttributes)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyItemsFilteredByMetadataItemFilter)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyItemsWithKeyAndKeySpace)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyItemsWithLocale)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyKey)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyKeySpace)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyLocale)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyNumberValue)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyStringValue)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCopyValue)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCreateMutable)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemCreateMutableCopy)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemFilterCreateForSharing)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemFilterGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemGetDuration)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemGetStatusOfValueForProperty)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemGetTime)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemLoadValuesAsynchronouslyForProperties)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemSetDuration)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemSetExtraAttributes)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemSetKey)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemSetKeySpace)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemSetLocale)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemSetTime)
AVFOUNDATIONCF_STUB_FN(AVCFMetadataItemSetValue)
AVFOUNDATIONCF_STUB_FN(AVCFMutableCompositionInsertTimeRange)
AVFOUNDATIONCF_STUB_FN(AVCFMutableCompositionScaleTimeRange)
AVFOUNDATIONCF_STUB_FN(AVCFMutableMetadataItemGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_CopyOtherPlaybackParticipants)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_CopyPlaybackSuspensionReasons)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_CopySuspensionReasonsThatTriggerWaiting)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_CopyTrackedTransportControlState)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_CreateSuspensionForReason)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_ExpectedItemTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_GetMedium_Callbacks)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_GetParticipantLimitForWaitingOutSuspensions)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_GetPauseSnapsToMediaTimeOfOriginator)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_HandleNewParticipantStateDictionary)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_HandleNewTransportControlState)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_HandleRemovalOfParticipant)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_HandleReplacementParticipantStateDictionaries)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_SetMedium_Callbacks)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_SetParticipantLimitForWaitingOutSuspensions)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_SetPauseSnapsToMediaTimeOfOriginator)
AVFOUNDATIONCF_STUB_FN(AVCFPlaybackCoordinator_SetSuspensionReasonsThatTriggerWaiting)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerAddLayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerAllowsAirPlayVideoWhileExternalScreenIsActive)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerAppliesMediaSelectionCriteriaAutomatically)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCanOverlapPlaybackBetweenPlayerItems)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCopyAudioDeviceUID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCopyCurrentItem)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCopyDisplaysUsedForPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCopyMediaSelectionCriteriaForMediaCharacteristic)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCopyMultichannelAudioStrategy)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCopyPerformanceDictionary)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCreateBoundaryTimeObserverForTimes)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCreatePeriodicTimeObserverForInterval)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCreateWithPlayerItemAndOptions)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerCreateWithURLAndOptions)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerEligibleForHDRPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetActionAtItemEnd)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetAirPlayLocalPlaybackVolume)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetAllowsLegibleFallbackForAllAudibleMediaSelections)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetAudioSessionPlaybackMode)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetCurrentTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetExternalPlaybackInterstitialSchedulingStrategy)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetExternalProtectionStatus)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetNotificationQueue)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetPreventDisplaySleepDuringVideoPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetRate)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetStatus)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetSupportsAdvanceTimeForOverlappedPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerGetVolume)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEventMonitor_Copy_CurrentEvent)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEventMonitor_Copy_Events)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEventMonitor_Copy_InterstitialPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEventMonitor_Copy_PrimaryPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEventMonitor_Create)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEventMonitor_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Copy_AssetListResponse)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Copy_Cue)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Copy_Date)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Copy_PrimaryItem)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Copy_UserDefinedAttributes)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_AlignsResumptionWithPrimarySegmentBoundary)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_AlignsStartWithPrimarySegmentBoundary)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_ContentMayVary)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_PlayoutLimit)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_Restrictions)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_ResumptionOffset)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_SupplementsPrimaryContent)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_Time)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_TimelineOccupancy)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerInterstitialEvent_Get_WillPlayOnce)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerIsAirPlayLocalPlaybackEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerIsAirPlayVideoAllowed)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerIsAirPlayVideoAllowedWhileExternalScreenIsActive)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerIsClosedCaptionDisplayEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerIsExclusiveAudioDevicePassthroughActive)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerIsExternalPlaybackActive)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerIsMuted)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemAddOutput)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCancelPendingSeeks)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyCurrentDate)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyCurrentStableVariantID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyFigPlaybackItem)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyGaplessInfo)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyLoadedTimeRanges)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyLoudnessInfo)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyMediaKind)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyOutputs)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopySeekableTimeRanges)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopySpeedRamp)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyTemplatePlayerItem)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyTimedMetadata)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCopyTracks)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCreateWithAsset)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemCreateWithURL)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetAdvanceTimeForOverlappedPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetAllowedAudioSpatializationFormats)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetAsset)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetAudioMix)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetAudioTapProcessor)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetAutomaticallyHandlesInterstitialEvents)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetCurrentTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetDuration)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetForwardPlaybackEndTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetMaximumTimePlayedToSinceLastSeek)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetPreferredMaximumAudioSampleRate)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetPresentationSize)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetRequiredExternalProtectionMethod)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetResolutionCap)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetReversePlaybackEndTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetSelectedMediaOptionInMediaSelectionGroup)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetSelectedTrackIDInTrackGroup)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetSpeedRampAdjustabilityMargin)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetStatus)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetVariantIndex)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemGetVariantPreferences)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimelineInspection_Copy_CurrentDate)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimelineInspection_Get_CurrentTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimelineSnapshot_Copy_CurrentSegment)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimelineSnapshot_Copy_Segments)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimelineSnapshot_Get_Duration)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimelineSnapshot_Get_TypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimelineSnapshot_MapTimeToSegmentAtSegmentOffset)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimelineSnapshot_TypeCast)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimeline_Copy_CurrentSnapshot)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimeline_Get_TypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimeline_SeekToDate)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimeline_SeekToTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIntegratedTimeline_TypeCast)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIsApplicationAuthorizedForPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIsAudioDynamicRangeCompressionEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIsAuthorizationRequiredForPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIsContentAuthorizedForPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIsNonForcedSubtitleDisplayEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIsPlaybackBufferEmpty)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIsPlaybackBufferFull)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIsPlaybackLikelyToKeepUp)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemIsRenderingSpatialAudio)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemLegibleOutputCopyTextStylingResolution)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemLegibleOutputCreateWithMediaSubtypesForNativeRepresentation)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemLegibleOutputGetAdvanceIntervalForCallbackInvocation)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemLegibleOutputGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemLegibleOutputSetAdvanceIntervalForCallbackInvocation)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemLegibleOutputSetCallbacks)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemLegibleOutputSetTextStylingResolution)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemMakeReadyForInspection)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemMetadataCollectorAttachToPlayerItem)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemMetadataCollectorCreateWithClassifyingLabelsAndCallbacks)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemMetadataCollectorDetachFromPlayerItem)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemMetadataCollectorGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemOutputGetSuppressPlayerRendering)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemOutputItemTimeForHostTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemOutputItemTimeForHostUpTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemOutputSetSuppressPlayerRendering)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemPlayerAppliesAutomaticMediaSelectionToGroup)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemPrefersOfflinePlayableVariants)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemRemoveOutput)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemRestrictsAutomaticMediaSelectionToAvailableOfflineOptions)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSeekToDateWithCompletionCallback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSeekToTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSeekToTimeWithCompletionCallback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSeekToTimeWithTolerance)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSeekToTimeWithToleranceAndCompletionCallback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSegment_Copy_InterstitialEvent)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSegment_Copy_LoadedTimeRanges)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSegment_Copy_StartDate)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSegment_Get_TimeMapping)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSegment_Get_Type)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSegment_Get_TypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSelectMediaOptionAutomaticallyInMediaSelectionGroup)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSelectMediaOptionInMediaSelectionGroup)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSelectTrackWithIDInTrackGroup)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetAdvanceTimeForOverlappedPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetAllowedAudioSpatializationFormats)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetAudioDynamicRangeCompressionEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetAudioMix)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetAudioTapProcessor)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetAutomaticallyHandlesInterstitialEvents)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetForwardPlaybackEndTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetGaplessInfo)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetLoudnessInfo)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetMediaKind)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetNonForcedSubtitleDisplayEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetPreferredMaximumAudioSampleRate)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetPrefersOfflinePlayableVariants)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetResolutionCap)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetRestrictsAutomaticMediaSelectionToAvailableOfflineOptions)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetReversePlaybackEndTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetServiceIdentifier)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetShouldOptimizeForExclusivePlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetSpeedRamp)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetVariantIndex)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemSetVariantPreferences)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemShouldOptimizeForExclusivePlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemStepByCount)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemTrackCopyAssetTrack)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemTrackCopyFallbackTrack)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemTrackCopyLoudnessInfo)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemTrackEmploysExclusiveAudioDevicePassthrough)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemTrackGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemTrackIsEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemTrackSetEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItemTrackSetLoudnessInfo)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerItem_Copy_IntegratedTimeline)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerCopyCALayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerCopyHDRPreference)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerCopyPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerCreateWithAVCFPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerGetClosedCaptionLayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerIsReadyForDisplay)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerSetFrame)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerSetHDRPreference)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerLayerSetPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerObserverGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerPause)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerPlay)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerPlaybackCoordinator_CopyPlaybackCoordinator)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerPlaybackCoordinator_CopyPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerPlaybackCoordinator_GetCallbacks)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerPlaybackCoordinator_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerPlaybackCoordinator_SetCallbacks)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerRemoveLayer)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerRemoveObserver)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerReplaceCurrentItem)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSeekToTime)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSeekToTimeWithCompletionCallback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSeekToTimeWithTolerance)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSeekToTimeWithToleranceAndCompletionCallback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetActionAtItemEnd)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetAirPlayLocalPlaybackEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetAirPlayLocalPlaybackVolume)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetAllowsAirPlayVideo)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetAllowsLegibleFallbackForAllAudibleMediaSelections)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetAppliesMediaSelectionCriteriaAutomatically)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetAudioDeviceUID)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetAudioSessionPlaybackMode)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetClientEnforcedExternalProtectionMethod)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetClosedCaptionDisplayEnabled)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetDisplaysUsedForPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetExternalPlaybackInterstitialSchedulingStrategy)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetExternalPlaybackRoutingContext)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetLegibleFallbackMediaSelectionCriteria)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetMediaSelectionCriteriaForMediaCharacteristic)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetMultichannelAudioStrategy)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetMuted)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetPremiumCharacteristicsOverrideForDefaultMediaSelectionCriteriaForCharacteristic)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetPreventDisplaySleepDuringVideoPlayback)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetRate)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSetVolume)
AVFOUNDATIONCF_STUB_FN(AVCFPlayerSupportsSpeedRamps)
AVFOUNDATIONCF_STUB_FN(AVCFQueuePlayerAdvanceToNextItem)
AVFOUNDATIONCF_STUB_FN(AVCFQueuePlayerCanInsertItem)
AVFOUNDATIONCF_STUB_FN(AVCFQueuePlayerCopyCurrentItems)
AVFOUNDATIONCF_STUB_FN(AVCFQueuePlayerCreateWithPlayerItemsAndOptions)
AVFOUNDATIONCF_STUB_FN(AVCFQueuePlayerGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFQueuePlayerInsertItem)
AVFOUNDATIONCF_STUB_FN(AVCFQueuePlayerRemoveAllItems)
AVFOUNDATIONCF_STUB_FN(AVCFQueuePlayerRemoveItem)
AVFOUNDATIONCF_STUB_FN(AVCFRewriteMetadata)
AVFOUNDATIONCF_STUB_FN(AVCFScheduledAudioParametersCopyAudioVolumeCurve)
AVFOUNDATIONCF_STUB_FN(AVCFScheduledAudioParametersCreateMutable)
AVFOUNDATIONCF_STUB_FN(AVCFScheduledAudioParametersGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFScheduledAudioParametersGetVolumeRamp)
AVFOUNDATIONCF_STUB_FN(AVCFScheduledAudioParametersGetVolumeRampWithMode)
AVFOUNDATIONCF_STUB_FN(AVCFScheduledAudioParametersSetVolume)
AVFOUNDATIONCF_STUB_FN(AVCFScheduledAudioParametersSetVolumeRamp)
AVFOUNDATIONCF_STUB_FN(AVCFScheduledAudioParametersSetVolumeRampWithMode)
AVFOUNDATIONCF_STUB_FN(AVCFStreamDataParserGetStatusCopyError)
AVFOUNDATIONCF_STUB_FN(AVCFStreamDataParser_AppendStreamData)
AVFOUNDATIONCF_STUB_FN(AVCFStreamDataParser_CopyAsset)
AVFOUNDATIONCF_STUB_FN(AVCFStreamDataParser_CreateWithCallbacks)
AVFOUNDATIONCF_STUB_FN(AVCFStreamDataParser_GetShouldProvideMediaDataForTrackID)
AVFOUNDATIONCF_STUB_FN(AVCFStreamDataParser_GetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFStreamDataParser_ProvidePendingMediaData)
AVFOUNDATIONCF_STUB_FN(AVCFStreamDataParser_SetShouldProvideMediaDataForTrackID)
AVFOUNDATIONCF_STUB_FN(AVCFSubtitleLayerCopyCALayer)
AVFOUNDATIONCF_STUB_FN(AVCFSubtitleLayerCopyPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFSubtitleLayerCreateWithAVCFPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFSubtitleLayerGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFSubtitleLayerSetPlayer)
AVFOUNDATIONCF_STUB_FN(AVCFTimedMetadataGroupCopyItems)
AVFOUNDATIONCF_STUB_FN(AVCFTimedMetadataGroupGetTimeRange)
AVFOUNDATIONCF_STUB_FN(AVCFTimedMetadataGroupGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFTrackGroupCopyTrackIDs)
AVFOUNDATIONCF_STUB_FN(AVCFTrackGroupGetTypeID)
AVFOUNDATIONCF_STUB_FN(AVCFURLAssetCopyAllMediaSelections)
AVFOUNDATIONCF_STUB_FN(AVCFURLAssetCopyAssetCache)
AVFOUNDATIONCF_STUB_FN(AVCFURLAssetCopyAudiovisualMIMETypes)
AVFOUNDATIONCF_STUB_FN(AVCFURLAssetCopyCreationOptions)
AVFOUNDATIONCF_STUB_FN(AVCFURLAssetCopyPreferredMediaSelection)
AVFOUNDATIONCF_STUB_FN(AVCFURLAssetCopyURL)
AVFOUNDATIONCF_STUB_FN(AVCFURLAssetCreateWithURLAndOptions)
AVFOUNDATIONCF_STUB_FN(AVCFURLAssetGetResourceLoader)
AVFOUNDATIONCF_STUB_FN(AVCFURLAssetIsPlayableExtendedMIMEType)
AVFOUNDATIONCF_STUB_FN(AVCInstallLocalizationEngine)
AVFOUNDATIONCF_STUB_FN(_AVCFInitializeRetainedProtectedContentPlaybackSupportSessionAsynchronouslyForProviderWithOptions)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemCopyApplicationAuthorizationChallenge)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemCopyApplicationAuthorizationChallengeProvider)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemCopyRentalExpirationDate)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemCopyRentalPlaybackExpirationDate)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemCopyRentalPlaybackStartedDate)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemCopyRentalStartDate)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemIsExternalProtectionRequiredForPlayback)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemIsRental)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemIsRentalPlaybackStarted)
AVFOUNDATIONCF_STUB_FN(_AVCFPlayerItemSetApplicationAuthorizationChallengeResponse)
AVFOUNDATIONCF_STUB_FN(_AVCFUninitializeProtectedContentPlaybackSupportSession)
AVFOUNDATIONCF_STUB_FN(coordinatedPlaybackSuspension_GetFigSuspension)
AVFOUNDATIONCF_STUB_FN(event_Copy_InternalTemplateItems)
AVFOUNDATIONCF_STUB_FN(loggingIdentifier_Create)
AVFOUNDATIONCF_STUB_FN(urlAsset_copyURL)
AVFOUNDATIONCF_STUB_FN(urlAsset_getSelectionGroupForMediaCharacteristic)
#undef AVFOUNDATIONCF_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
AVFOUNDATIONCF_EXPORT const void *AVCFMediaComputeOperationIdx_Invalid = NULL;
AVFOUNDATIONCF_EXPORT const void *gWaitTimeForFrameColorConvertSecs = NULL;
AVFOUNDATIONCF_EXPORT const void *gnMaxSlicesForColorConvert = NULL;
AVFOUNDATIONCF_EXPORT const void *gnMinSliceHeightForColorConvert = NULL;
AVFOUNDATIONCF_EXPORT const void *kAVCFAssetExportSessionDesc = NULL;
AVFOUNDATIONCF_EXPORT const void *kAVCFAssetProxyVersionNumber = NULL;
AVFOUNDATIONCF_EXPORT const void *kAVCFPlayerInterstitialEventMonitorVTable = NULL;
AVFOUNDATIONCF_EXPORT const void *kAVCFPlayerInterstitialEventVTable = NULL;
AVFOUNDATIONCF_EXPORT const void *kAVCFPlayerItemIntegratedTimelineSnapshotVTable = NULL;
AVFOUNDATIONCF_EXPORT const void *kAVCFPlayerItemIntegratedTimelineVTable = NULL;
AVFOUNDATIONCF_EXPORT const void *kAVCFPlayerItemLegibleOutputDesc = NULL;
AVFOUNDATIONCF_EXPORT const void *kAVCFPlayerItemSegmentVTable = NULL;
AVFOUNDATIONCF_EXPORT const void *kPlayerItemITLSeekID_Invalid = NULL;
AVFOUNDATIONCF_EXPORT const void *sMonitorNotificationsCount = NULL;
AVFOUNDATIONCF_EXPORT const void *sTimelineNotificationsCount = NULL;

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
