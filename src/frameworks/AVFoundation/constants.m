/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <Foundation/NSString.h>
#import <AVFoundation/AVFoundation.h>

NSString *const AVAssetExportPresetHighestQuality = @"AVAssetExportPresetHighestQuality";
NSString *const AVAssetExportPresetMediumQuality = @"AVAssetExportPresetMediumQuality";
NSString *const AVAssetExportPresetLowQuality = @"AVAssetExportPresetLowQuality";
// The documentation gives no string value for this preset; macOS 26.7.3 and 10.14.4 report the symbol
// name, as for the three presets above (black-box observation).
// Test: tests/src/avfoundation_constants.m
NSString *const AVAssetExportPresetAppleM4A = @"AVAssetExportPresetAppleM4A";
// The documentation gives no string value for this preset; macOS 26.7.3 and 10.14.4 report the symbol name, as for
// AVAssetExportPresetAppleM4A and the three quality presets above (black-box observation).
// Test: tests/src/avfoundation_constants.m
NSString *const AVAssetExportPresetAppleM4V720pHD = @"AVAssetExportPresetAppleM4V720pHD";
NSString *const AVCaptureDeviceWasConnectedNotification = @"AVCaptureDeviceWasConnectedNotification";
NSString *const AVCaptureDeviceWasDisconnectedNotification = @"AVCaptureDeviceWasDisconnectedNotification";
NSString *const AVCaptureSessionDidStartRunningNotification = @"AVCaptureSessionDidStartRunningNotification";
NSString *const AVCaptureSessionDidStopRunningNotification = @"AVCaptureSessionDidStopRunningNotification";
NSString *const AVCaptureSessionErrorKey = @"AVCaptureSessionErrorKey";
NSString *const AVCaptureSessionRuntimeErrorNotification = @"AVCaptureSessionRuntimeErrorNotification";
NSString *const AVChannelLayoutKey = @"AVChannelLayoutKey";
NSString *const AVErrorDeviceKey = @"AVErrorDeviceKey";
NSString *const AVErrorFileSizeKey = @"AVErrorFileSizeKey";
NSString *const AVErrorMediaSubTypeKey = @"AVErrorMediaSubTypeKey";
NSString *const AVErrorMediaTypeKey = @"AVErrorMediaTypeKey";
NSString *const AVErrorTimeKey = @"AVErrorTimeKey";
NSString *const AVErrorPIDKey = @"AVErrorPIDKey";
NSString *const AVErrorRecordingSuccessfullyFinishedKey = @"AVErrorRecordingSuccessfullyFinishedKey";
NSString *const AVErrorPresentationTimeStampKey = @"AVErrorPresentationTimeStampKey";
NSString *const AVErrorPersistentTrackIDKey = @"AVErrorPersistentTrackIDKey";
NSString *const AVErrorFileTypeKey = @"AVErrorFileTypeKey";
NSString *const AVFormatIDKey = @"AVFormatIDKey";
NSString *const AVLinearPCMBitDepthKey = @"AVLinearPCMBitDepthKey";
NSString *const AVLinearPCMIsBigEndianKey = @"AVLinearPCMIsBigEndianKey";
NSString *const AVLinearPCMIsFloatKey = @"AVLinearPCMIsFloatKey";
NSString *const AVLinearPCMIsNonInterleaved = @"AVLinearPCMIsNonInterleaved";
NSString *const AVNumberOfChannelsKey = @"AVNumberOfChannelsKey";
NSString *const AVPlayerItemDidPlayToEndTimeNotification = @"AVPlayerItemDidPlayToEndTimeNotification";
NSString *const AVPlayerItemFailedToPlayToEndTimeNotification = @"AVPlayerItemFailedToPlayToEndTimeNotification";
NSString *const AVPlayerItemPlaybackStalledNotification = @"AVPlayerItemPlaybackStalledNotification";
NSString *const AVPlayerWaitingToMinimizeStallsReason = @"AVPlayerWaitingToMinimizeStallsReason";
NSString *const AVPlayerWaitingWhileEvaluatingBufferingRateReason = @"AVPlayerWaitingWhileEvaluatingBufferingRateReason";
NSString *const AVPlayerWaitingWithNoItemToPlayReason = @"AVPlayerWaitingWithNoItemToPlayReason";
NSString *const AVPlayerItemTimeJumpedNotification = @"AVPlayerItemTimeJumpedNotification";
NSNotificationName const AVSampleBufferAudioRendererWasFlushedAutomaticallyNotification = @"AVSampleBufferAudioRendererWasFlushedAutomaticallyNotification";
NSString *const AVSampleRateKey = @"AVSampleRateKey";
NSString *const AVURLAssetPreferPreciseDurationAndTimingKey = @"AVURLAssetPreferPreciseDurationAndTimingKey";
// The header gives no string value; the symbol name is used, as for the keys above.
// Test: tests/src/avf_gaps.m
NSString *const AVURLAssetShouldParseExternalSphericalTagsKey = @"AVURLAssetShouldParseExternalSphericalTagsKey";
NSString *const AVVideoAverageBitRateKey = @"AverageBitRate";
NSString *const AVVideoCodecAppleProRes422 = @"apcn";
NSString *const AVVideoCodecAppleProRes4444 = @"ap4h";
NSString *const AVVideoCodecH264 = @"avc1";
NSString *const AVVideoCodecHEVC = @"hvc1";
NSString *const AVVideoCodecJPEG = @"jpeg";
NSString *const AVVideoCodecKey = @"AVVideoCodecKey";
NSString *const AVVideoCodecTypeJPEG = @"jpeg";
NSString *const AVVideoCodecTypeAppleProRes422HQ = @"apch";
NSString *const AVVideoCodecTypeAppleProRes422LT = @"apcs";
NSString *const AVVideoCodecTypeAppleProRes422Proxy = @"apco";
NSString *const AVVideoTransferFunction_IEC_sRGB = @"IEC_sRGB";
NSString *const AVVideoTransferFunction_Linear = @"Linear";
NSString *const AVAssetImageGeneratorDynamicRangePolicyMatchSource = @"MatchSource";
// GUESS (not in the public headers, not observed): the string values, taken from the symbol names.
AVAssetImageGeneratorApertureMode const AVAssetImageGeneratorApertureModeCleanAperture = @"AVAssetImageGeneratorApertureModeCleanAperture";
AVAssetImageGeneratorApertureMode const AVAssetImageGeneratorApertureModeProductionAperture = @"AVAssetImageGeneratorApertureModeProductionAperture";
AVAssetImageGeneratorApertureMode const AVAssetImageGeneratorApertureModeEncodedPixels = @"AVAssetImageGeneratorApertureModeEncodedPixels";
NSString *const AVVideoCompressionPropertiesKey = @"AVVideoCompressionPropertiesKey";
NSString *const AVVideoHeightKey = @"AVVideoHeightKey";
NSString *const AVVideoMaxKeyFrameIntervalKey = @"MaxKeyFrameInterval";
// Matches the encoder setting reported by macOS 26.7.3.
NSString *const AVVideoExpectedSourceFrameRateKey = @"ExpectedFrameRate";
NSString *const AVVideoWidthKey = @"AVVideoWidthKey";

// Video output settings keys and values written by AVAssetWriterInput clients.
// Values observed on macOS 26.1 (Build 25B78) via black-box inspection.
// Test: tests/src/avfoundation_video_settings.m
NSString *const AVVideoCodecTypeH264 = @"avc1";
NSString *const AVVideoCodecTypeHEVC = @"hvc1";
NSString *const AVVideoCodecTypeAppleProRes422 = @"apcn";
NSString *const AVVideoCodecTypeAppleProRes4444 = @"ap4h";
NSString *const AVVideoProfileLevelKey = @"ProfileLevel";
NSString *const AVVideoProfileLevelH264HighAutoLevel = @"H264_High_AutoLevel";
NSString *const AVVideoAllowFrameReorderingKey = @"AllowFrameReordering";
NSString *const AVVideoColorPropertiesKey = @"AVVideoColorPropertiesKey";
NSString *const AVVideoColorPrimariesKey = @"ColorPrimaries";
NSString *const AVVideoColorPrimaries_ITU_R_709_2 = @"ITU_R_709_2";
NSString *const AVVideoColorPrimaries_EBU_3213 = @"EBU_3213";
NSString *const AVVideoColorPrimaries_SMPTE_C = @"SMPTE_C";
NSString *const AVVideoColorPrimaries_P3_D65 = @"P3_D65";
NSString *const AVVideoColorPrimaries_ITU_R_2020 = @"ITU_R_2020";
NSString *const AVVideoTransferFunctionKey = @"TransferFunction";
NSString *const AVVideoTransferFunction_ITU_R_709_2 = @"ITU_R_709_2";
NSString *const AVVideoTransferFunction_SMPTE_240M_1995 = @"SMPTE_240M_1995";
NSString *const AVVideoTransferFunction_SMPTE_ST_2084_PQ = @"SMPTE_ST_2084_PQ";
NSString *const AVVideoTransferFunction_ITU_R_2100_HLG = @"ITU_R_2100_HLG";
NSString *const AVVideoYCbCrMatrixKey = @"YCbCrMatrix";
NSString *const AVVideoYCbCrMatrix_ITU_R_709_2 = @"ITU_R_709_2";
NSString *const AVVideoYCbCrMatrix_ITU_R_601_4 = @"ITU_R_601_4";
NSString *const AVVideoYCbCrMatrix_SMPTE_240M_1995 = @"SMPTE_240M_1995";
NSString *const AVVideoYCbCrMatrix_ITU_R_2020 = @"ITU_R_2020";
NSString *const AVVideoPixelAspectRatioKey = @"AVVideoPixelAspectRatioKey";
NSString *const AVVideoPixelAspectRatioHorizontalSpacingKey = @"AVVideoPixelAspectRatioHorizontalSpacingKey";
NSString *const AVVideoPixelAspectRatioVerticalSpacingKey = @"AVVideoPixelAspectRatioVerticalSpacingKey";
NSString *const AVVideoCleanApertureKey = @"AVVideoCleanApertureKey";
NSString *const AVVideoCleanApertureWidthKey = @"AVVideoCleanApertureWidthKey";
NSString *const AVVideoCleanApertureHeightKey = @"AVVideoCleanApertureHeightKey";
NSString *const AVVideoCleanApertureHorizontalOffsetKey = @"AVVideoCleanApertureHorizontalOffsetKey";
NSString *const AVVideoCleanApertureVerticalOffsetKey = @"AVVideoCleanApertureVerticalOffsetKey";
NSString *const AVAssetExportPresetPassthrough = @"AVAssetExportPresetPassthrough";

NSString *const AVVideoScalingModeKey = @"AVVideoScalingModeKey";
NSString *const AVVideoScalingModeResizeAspectFill = @"AVVideoScalingModeResizeAspectFill";

const AVCaptureSessionPreset AVCaptureSessionPreset3840x2160 = @"AVCaptureSessionPreset3840x2160";
const AVCaptureSessionPreset AVCaptureSessionPreset1920x1080 = @"AVCaptureSessionPreset1920x1080";
const AVCaptureSessionPreset AVCaptureSessionPreset1280x720 = @"AVCaptureSessionPreset1280x720";
const AVCaptureSessionPreset AVCaptureSessionPreset960x540 = @"AVCaptureSessionPreset960x540";
const AVCaptureSessionPreset AVCaptureSessionPreset640x480 = @"AVCaptureSessionPreset640x480";
const AVCaptureSessionPreset AVCaptureSessionPreset352x288 = @"AVCaptureSessionPreset352x288";
const AVCaptureSessionPreset AVCaptureSessionPreset320x240 = @"AVCaptureSessionPreset320x240";
const AVCaptureSessionPreset AVCaptureSessionPresetiFrame1280x720 = @"AVCaptureSessionPresetiFrame1280x720";
const AVCaptureSessionPreset AVCaptureSessionPresetiFrame960x540 = @"AVCaptureSessionPresetiFrame960x540";
const AVCaptureSessionPreset AVCaptureSessionPresetHigh = @"AVCaptureSessionPresetHigh";
const AVCaptureSessionPreset AVCaptureSessionPresetLow = @"AVCaptureSessionPresetLow";
const AVCaptureSessionPreset AVCaptureSessionPresetMedium = @"AVCaptureSessionPresetMedium";

const NSErrorDomain AVFoundationErrorDomain = @"AVFoundationErrorDomain";

const AVFileType AVFileTypeMPEG4 = @"public.mpeg-4";
const AVFileType AVFileTypeQuickTimeMovie = @"com.apple.quicktime-movie";
const AVFileType AVFileTypeQuickTimeAudio = @"com.apple.quicktime-audio";
const AVFileType AVFileTypeAppleM4V = @"com.apple.m4v-video";
const AVFileType AVFileTypeAppleM4A = @"com.apple.m4a-audio";
const AVFileType AVFileType3GPP = @"public.3gpp";
const AVFileType AVFileType3GPP2 = @"public.3gpp2";
const AVFileType AVFileTypeCoreAudioFormat = @"com.apple.coreaudio-format";
const AVFileType AVFileTypeWAVE = @"com.microsoft.waveform-audio";
const AVFileType AVFileTypeAIFF = @"public.aiff-audio";
const AVFileType AVFileTypeAIFC = @"public.aifc-audio";
const AVFileType AVFileTypeAMR = @"org.3gpp.adaptive-multi-rate-audio";
const AVFileType AVFileTypeMPEGLayer3 = @"public.mp3";
const AVFileType AVFileTypeSunAU = @"public.au-audio";
const AVFileType AVFileTypeAC3 = @"public.ac3-audio";
const AVFileType AVFileTypeEnhancedAC3 = @"public.enhanced-ac3-audio";
const AVFileType AVFileTypeJPEG = @"public.jpeg";
const AVFileType AVFileTypeDNG = @"com.adobe.raw-image";
const AVFileType AVFileTypeHEIC = @"public.heic";
const AVFileType AVFileTypeAVCI = @"public.avci";
const AVFileType AVFileTypeHEIF = @"public.heif";
const AVFileType AVFileTypeTIFF = @"public.tiff";
const AVFileType AVFileTypeAppleiTT = @"com.apple.itunes-timed-text";
const AVFileType AVFileTypeSCC = @"com.scenarist.closed-caption";
const AVFileType AVFileTypeAHAP = @"public.haptics-content";
const AVFileType AVFileTypeDICOM = @"org.nema.dicom";

const AVAudioTimePitchAlgorithm AVAudioTimePitchAlgorithmTimeDomain = @"TimeDomain";
const AVAudioTimePitchAlgorithm AVAudioTimePitchAlgorithmSpectral = @"Spectral";
const AVAudioTimePitchAlgorithm AVAudioTimePitchAlgorithmVarispeed = @"Varispeed";
const AVAudioTimePitchAlgorithm AVAudioTimePitchAlgorithmLowQualityZeroLatency = @"LowQualityZeroLatency";

const AVLayerVideoGravity AVLayerVideoGravityResize = @"AVLayerVideoGravityResize";
const AVLayerVideoGravity AVLayerVideoGravityResizeAspect = @"AVLayerVideoGravityResizeAspect";
const AVLayerVideoGravity AVLayerVideoGravityResizeAspectFill = @"AVLayerVideoGravityResizeAspectFill";

const AVMediaType AVMediaTypeAudio = @"soun";
const AVMediaType AVMediaTypeMuxed = @"muxx";
const AVMediaType AVMediaTypeVideo = @"vide";
const AVMediaType AVMediaTypeTimecode = @"tmcd";
const AVMediaType AVMediaTypeMetadata = @"meta";

NSString *const AVMediaCharacteristicVisual = @"AVMediaCharacteristicVisual";
NSString *const AVMediaCharacteristicAudible = @"AVMediaCharacteristicAudible";

// The documentation gives no string value for this key space. macOS 26.7.3 and 10.14.4 report the
// four-character code "comn", like the sibling key spaces (black-box observation; the symbol name is
// not the value). Test: tests/src/avfoundation_constants.m
const AVMetadataKeySpace AVMetadataKeySpaceCommon = @"comn";

const AVMetadataKey AVMetadataCommonKeyAlbumName = @"albumName";
const AVMetadataKey AVMetadataCommonKeyArtist = @"artist";
const AVMetadataKey AVMetadataCommonKeyArtwork = @"artwork";
const AVMetadataKey AVMetadataCommonKeyDescription = @"description";
const AVMetadataKey AVMetadataCommonKeyTitle = @"title";

const AVMetadataKey AVMetadataID3MetadataKeyUserURL = @"WXXX";

// QuickTime four-character identifiers reported by macOS 26.7.3.
const AVMetadataKeySpace AVMetadataKeySpaceQuickTimeUserData = @"udta";

// Values observed through the public symbols on macOS 26.7.3 (black-box observation). The QuickTime metadata key
// space is the format's four-character code; the content identifier key is the documented reverse-DNS key name.
// AVAppleMakerNote_AssetIdentifier is private: it is the string "17" there. Test: tests/first-launch-closure-private-names.m
const AVMetadataKeySpace AVMetadataKeySpaceQuickTimeMetadata = @"mdta";
const AVMetadataKey AVMetadataQuickTimeMetadataKeyContentIdentifier = @"com.apple.quicktime.content.identifier";
NSString *const AVAppleMakerNote_AssetIdentifier = @"17";

// Public documentation names the ISO user data format by its registry "org.mp4ra"; the key space value
// "uiso" is the prefix of the item identifiers (uncertain: not probed on macOS). Test: tests/src/avfoundation_asset_metadata.m
const AVMetadataKeySpace AVMetadataKeySpaceISOUserData = @"uiso";
const AVMetadataFormat AVMetadataFormatISOUserData = @"org.mp4ra";

// The strings are the ones Apple's library holds (macOS 26.6.2, 25G83),
// read with dlsym inside Darling.
// Test: tests/src/avfoundation_metadata_constants.m
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAlbumSortOrder = @"id3/TSOA";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAlbumTitle = @"id3/TALB";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAttachedPicture = @"id3/APIC";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAudioEncryption = @"id3/AENC";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataAudioSeekPointIndex = @"id3/ASPI";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataBand = @"id3/TPE2";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataBeatsPerMinute = @"id3/TBPM";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataComments = @"id3/COMM";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCommercial = @"id3/COMR";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCommercialInformation = @"id3/WCOM";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCommerical = @"id3/COMR";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataComposer = @"id3/TCOM";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataConductor = @"id3/TPE3";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataContentGroupDescription = @"id3/TIT1";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataContentType = @"id3/TCON";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCopyright = @"id3/TCOP";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataCopyrightInformation = @"id3/WCOP";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataDate = @"id3/TDAT";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEncodedBy = @"id3/TENC";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEncodedWith = @"id3/TSSE";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEncodingTime = @"id3/TDEN";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEncryption = @"id3/ENCR";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEqualization = @"id3/EQUA";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEqualization2 = @"id3/EQU2";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataEventTimingCodes = @"id3/ETCO";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataFileOwner = @"id3/TOWN";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataFileType = @"id3/TFLT";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataGeneralEncapsulatedObject = @"id3/GEOB";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataGroupIdentifier = @"id3/GRID";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInitialKey = @"id3/TKEY";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInternationalStandardRecordingCode = @"id3/TSRC";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInternetRadioStationName = @"id3/TRSN";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInternetRadioStationOwner = @"id3/TRSO";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInvolvedPeopleList_v23 = @"id3/IPLS";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataInvolvedPeopleList_v24 = @"id3/TIPL";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLanguage = @"id3/TLAN";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLeadPerformer = @"id3/TPE1";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLength = @"id3/TLEN";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLink = @"id3/LINK";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataLyricist = @"id3/TEXT";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMPEGLocationLookupTable = @"id3/MLLT";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMediaType = @"id3/TMED";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataModifiedBy = @"id3/TPE4";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMood = @"id3/TMOO";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMusicCDIdentifier = @"id3/MCDI";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataMusicianCreditsList = @"id3/TMCL";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialArtistWebpage = @"id3/WOAR";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialAudioFileWebpage = @"id3/WOAF";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialAudioSourceWebpage = @"id3/WOAS";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialInternetRadioStationHomepage = @"id3/WORS";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOfficialPublisherWebpage = @"id3/WPUB";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalAlbumTitle = @"id3/TOAL";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalArtist = @"id3/TOPE";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalFilename = @"id3/TOFN";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalLyricist = @"id3/TOLY";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalReleaseTime = @"id3/TDOR";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOriginalReleaseYear = @"id3/TORY";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataOwnership = @"id3/OWNE";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPartOfASet = @"id3/TPOS";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPayment = @"id3/WPAY";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPerformerSortOrder = @"id3/TSOP";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPlayCounter = @"id3/PCNT";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPlaylistDelay = @"id3/TDLY";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPopularimeter = @"id3/POPM";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPositionSynchronization = @"id3/POSS";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPrivate = @"id3/PRIV";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataProducedNotice = @"id3/TPRO";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataPublisher = @"id3/TPUB";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRecommendedBufferSize = @"id3/RBUF";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRecordingDates = @"id3/TRDA";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRecordingTime = @"id3/TDRC";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRelativeVolumeAdjustment = @"id3/RVAD";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataRelativeVolumeAdjustment2 = @"id3/RVA2";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataReleaseTime = @"id3/TDRL";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataReverb = @"id3/RVRB";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSeek = @"id3/SEEK";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSetSubtitle = @"id3/TSST";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSignature = @"id3/SIGN";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSize = @"id3/TSIZ";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSubTitle = @"id3/TIT3";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSynchronizedLyric = @"id3/SYLT";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataSynchronizedTempoCodes = @"id3/SYTC";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTaggingTime = @"id3/TDTG";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTermsOfUse = @"id3/USER";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTime = @"id3/TIME";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTitleDescription = @"id3/TIT2";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTitleSortOrder = @"id3/TSOT";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataTrackNumber = @"id3/TRCK";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataUniqueFileIdentifier = @"id3/UFID";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataUnsynchronizedLyric = @"id3/USLT";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataUserText = @"id3/TXXX";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataUserURL = @"id3/WXXX";
AVMetadataIdentifier const AVMetadataIdentifierID3MetadataYear = @"id3/TYER";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataAlbumAndTrack = @"uiso/albm";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataAuthor = @"uiso/auth";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataCollection = @"uiso/coll";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataCopyright = @"uiso/cprt";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataDescription = @"uiso/dscp";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataGenre = @"uiso/gnre";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataKeywordList = @"uiso/kywd";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataLocation = @"uiso/loci";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataMediaClassification = @"uiso/clsf";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataMediaRating = @"uiso/rtng";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataPerformer = @"uiso/perf";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataRecordingYear = @"uiso/yrrc";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataThumbnail = @"uiso/thmb";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataTitle = @"uiso/titl";
AVMetadataIdentifier const AVMetadataIdentifier3GPUserDataUserRating = @"uiso/urat";
AVMetadataIdentifier const AVMetadataIdentifierISOUserDataAccessibilityDescription = @"uiso/ades";
AVMetadataIdentifier const AVMetadataIdentifierISOUserDataCopyright = @"uiso/cprt";
AVMetadataIdentifier const AVMetadataIdentifierISOUserDataDate = @"uiso/date";
AVMetadataIdentifier const AVMetadataIdentifierISOUserDataTaggedCharacteristic = @"uiso/tagc";
AVMetadataIdentifier const AVMetadataIdentifierIcyMetadataStreamTitle = @"icy/StreamTitle";
AVMetadataIdentifier const AVMetadataIdentifierIcyMetadataStreamURL = @"icy/StreamUrl";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAccountKind = @"itsk/akID";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAcknowledgement = @"itsk/%A9cak";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAlbum = @"itsk/%A9alb";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAlbumArtist = @"itsk/aART";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAppleID = @"itsk/apID";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataArranger = @"itsk/%A9arg";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataArtDirector = @"itsk/%A9ard";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataArtist = @"itsk/%A9ART";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataArtistID = @"itsk/atID";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataAuthor = @"itsk/%A9aut";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataBeatsPerMin = @"itsk/tmpo";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataComposer = @"itsk/%A9wrt";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataConductor = @"itsk/%A9con";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataContentRating = @"itsk/rtng";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataCopyright = @"itsk/cprt";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataCoverArt = @"itsk/covr";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataCredits = @"itsk/%A9src";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataDescription = @"itsk/%A9des";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataDirector = @"itsk/%A9dir";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataDiscCompilation = @"itsk/cpil";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataDiscNumber = @"itsk/disk";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataEQ = @"itsk/%A9equ";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataEncodedBy = @"itsk/%A9enc";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataEncodingTool = @"itsk/%A9too";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataExecProducer = @"itsk/%A9xpd";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataGenreID = @"itsk/geID";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataGrouping = @"itsk/grup";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataLinerNotes = @"itsk/%A9lnt";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataLyrics = @"itsk/%A9lyr";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataOnlineExtras = @"itsk/%A9url";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataOriginalArtist = @"itsk/%A9ope";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPerformer = @"itsk/%A9prf";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPhonogramRights = @"itsk/%A9phg";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPlaylistID = @"itsk/plID";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPredefinedGenre = @"itsk/gnre";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataProducer = @"itsk/%A9prd";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataPublisher = @"itsk/%A9pub";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataRecordCompany = @"itsk/%A9mak";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataReleaseDate = @"itsk/%A9day";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataSoloist = @"itsk/%A9sol";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataSongID = @"itsk/cnID";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataSongName = @"itsk/%A9nam";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataSoundEngineer = @"itsk/%A9sne";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataThanks = @"itsk/%A9thx";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataTrackNumber = @"itsk/trkn";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataTrackSubTitle = @"itsk/%A9st3";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataUserComment = @"itsk/%A9cmt";
AVMetadataIdentifier const AVMetadataIdentifieriTunesMetadataUserGenre = @"itsk/%A9gen";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAIMEData = @"mdta/com.apple.quicktime.aime-data";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAccessibilityDescription = @"mdta/com.apple.quicktime.accessibility.description";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAlbum = @"mdta/com.apple.quicktime.album";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataArranger = @"mdta/com.apple.quicktime.arranger";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataArtist = @"mdta/com.apple.quicktime.artist";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataArtwork = @"mdta/com.apple.quicktime.artwork";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAuthor = @"mdta/com.apple.quicktime.author";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataAutoLivePhoto = @"mdta/com.apple.quicktime.live-photo.auto";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraFocalLength35mmEquivalent = @"mdta/com.apple.quicktime.camera.focal_length.35mm_equivalent";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraFrameReadoutTime = @"mdta/com.apple.quicktime.camera.framereadouttimeinmicroseconds";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraISOSensitivity = @"mdta/org.smpte.rdd18.camera.isosensitivity";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraIdentifier = @"mdta/com.apple.quicktime.camera.identifier";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraLensIrisFNumber = @"mdta/com.apple.quicktime.camera.lens_irisfnumber";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraLensModel = @"mdta/com.apple.quicktime.camera.lens_model";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraShutterSpeedAngle = @"mdta/org.smpte.rdd18.camera.shutterspeed_angle";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraShutterSpeedTime = @"mdta/org.smpte.rdd18.camera.shutterspeed_time";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCameraWhiteBalance = @"mdta/org.smpte.rdd18.camera.whitebalance";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCinematicVideoIntent = @"mdta/com.apple.quicktime.cinematic-video-intent";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCollectionUser = @"mdta/com.apple.quicktime.collection.user";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataComment = @"mdta/com.apple.quicktime.comment";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataComposer = @"mdta/com.apple.quicktime.composer";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataContentIdentifier = @"mdta/com.apple.quicktime.content.identifier";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCopyright = @"mdta/com.apple.quicktime.copyright";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCreationDate = @"mdta/com.apple.quicktime.creationdate";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataCredits = @"mdta/com.apple.quicktime.credits";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDescription = @"mdta/com.apple.quicktime.description";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedCatBody = @"mdta/com.apple.quicktime.detected-cat-body";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedDogBody = @"mdta/com.apple.quicktime.detected-dog-body";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedFace = @"mdta/com.apple.quicktime.detected-face";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedHumanBody = @"mdta/com.apple.quicktime.detected-human-body";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDetectedSalientObject = @"mdta/com.apple.quicktime.detected-salient-object";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDirectionFacing = @"mdta/com.apple.quicktime.direction.facing";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDirectionMotion = @"mdta/com.apple.quicktime.direction.motion";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDirector = @"mdta/com.apple.quicktime.director";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataDisplayName = @"mdta/com.apple.quicktime.displayname";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataEncodedBy = @"mdta/com.apple.quicktime.encodedby";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataFullFrameRatePlaybackIntent = @"mdta/com.apple.quicktime.full-frame-rate-playback-intent";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataGenre = @"mdta/com.apple.quicktime.genre";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataInformation = @"mdta/com.apple.quicktime.information";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataIsMontage = @"mdta/com.apple.quicktime.is-montage";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataKeywords = @"mdta/com.apple.quicktime.keywords";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLivePhotoVitalityScore = @"mdta/com.apple.quicktime.live-photo.vitality-score";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLivePhotoVitalityScoringVersion = @"mdta/com.apple.quicktime.live-photo.vitality-scoring-version";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationBody = @"mdta/com.apple.quicktime.location.body";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationDate = @"mdta/com.apple.quicktime.location.date";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationHorizontalAccuracyInMeters = @"mdta/com.apple.quicktime.location.accuracy.horizontal";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationISO6709 = @"mdta/com.apple.quicktime.location.ISO6709";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationName = @"mdta/com.apple.quicktime.location.name";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationNote = @"mdta/com.apple.quicktime.location.note";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataLocationRole = @"mdta/com.apple.quicktime.location.role";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataMake = @"mdta/com.apple.quicktime.make";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataModel = @"mdta/com.apple.quicktime.model";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataOriginalArtist = @"mdta/com.apple.quicktime.originalartist";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPerformer = @"mdta/com.apple.quicktime.performer";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPhonogramRights = @"mdta/com.apple.quicktime.phonogramrights";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPreferredAffineTransform = @"mdta/com.apple.quicktime.preferred-affine-transform";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPresentationImmersiveMedia = @"mdta/com.apple.quicktime.video.presentation.immersive-media";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataProducer = @"mdta/com.apple.quicktime.producer";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataPublisher = @"mdta/com.apple.quicktime.publisher";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataRatingUser = @"mdta/com.apple.quicktime.rating.user";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataSoftware = @"mdta/com.apple.quicktime.software";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataSpatialOverCaptureQualityScore = @"mdta/com.apple.quicktime.spatial-overcapture.quality-score";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataSpatialOverCaptureQualityScoringVersion = @"mdta/com.apple.quicktime.spatial-overcapture.quality-scoring-version";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataTitle = @"mdta/com.apple.quicktime.title";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataVideoOrientation = @"mdta/com.apple.quicktime.video-orientation";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataWhiteBalanceByCCTColorMatrices = @"mdta/com.apple.proresraw.whitebalance.bycct.colormatrices";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataWhiteBalanceByCCTWhiteBalanceFactors = @"mdta/com.apple.proresraw.whitebalance.bycct.whitebalancefactors";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataYear = @"mdta/com.apple.quicktime.year";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeMetadataiXML = @"mdta/info.ixml.xml";
AVMetadataIdentifier const AVMetadataCommonIdentifierAccessibilityDescription = @"common/accessibilityDescription";
AVMetadataIdentifier const AVMetadataCommonIdentifierAlbumName = @"common/albumName";
AVMetadataIdentifier const AVMetadataCommonIdentifierArtist = @"common/artist";
AVMetadataIdentifier const AVMetadataCommonIdentifierArtwork = @"common/artwork";
AVMetadataIdentifier const AVMetadataCommonIdentifierAssetIdentifier = @"common/identifier";
AVMetadataIdentifier const AVMetadataCommonIdentifierAuthor = @"common/author";
AVMetadataIdentifier const AVMetadataCommonIdentifierContributor = @"common/contributor";
AVMetadataIdentifier const AVMetadataCommonIdentifierCopyrights = @"common/copyrights";
AVMetadataIdentifier const AVMetadataCommonIdentifierCreationDate = @"common/creationDate";
AVMetadataIdentifier const AVMetadataCommonIdentifierCreator = @"common/creator";
AVMetadataIdentifier const AVMetadataCommonIdentifierDescription = @"common/description";
AVMetadataIdentifier const AVMetadataCommonIdentifierFormat = @"common/format";
AVMetadataIdentifier const AVMetadataCommonIdentifierLanguage = @"common/language";
AVMetadataIdentifier const AVMetadataCommonIdentifierLastModifiedDate = @"common/lastModifiedDate";
AVMetadataIdentifier const AVMetadataCommonIdentifierLocation = @"common/location";
AVMetadataIdentifier const AVMetadataCommonIdentifierMake = @"common/make";
AVMetadataIdentifier const AVMetadataCommonIdentifierModel = @"common/model";
AVMetadataIdentifier const AVMetadataCommonIdentifierPublisher = @"common/publisher";
AVMetadataIdentifier const AVMetadataCommonIdentifierRelation = @"common/relation";
AVMetadataIdentifier const AVMetadataCommonIdentifierSoftware = @"common/software";
AVMetadataIdentifier const AVMetadataCommonIdentifierSource = @"common/source";
AVMetadataIdentifier const AVMetadataCommonIdentifierSubject = @"common/subject";
AVMetadataIdentifier const AVMetadataCommonIdentifierTitle = @"common/title";
AVMetadataIdentifier const AVMetadataCommonIdentifierType = @"common/type";
AVMetadataExtraAttributeKey const AVMetadataExtraAttributeBaseURIKey = @"baseURL";
AVMetadataExtraAttributeKey const AVMetadataExtraAttributeInfoKey = @"info";
AVMetadataExtraAttributeKey const AVMetadataExtraAttributeValueURIKey = @"URL";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataAccessibilityDescription = @"udta/%A9ade";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataAlbum = @"udta/%A9alb";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataArranger = @"udta/%A9arg";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataArtist = @"udta/%A9ART";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataAuthor = @"udta/%A9aut";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataChapter = @"udta/%A9chp";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataComment = @"udta/%A9cmt";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataComposer = @"udta/%A9com";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataCopyright = @"udta/%A9cpy";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataCreationDate = @"udta/%A9day";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataCredits = @"udta/%A9src";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataDescription = @"udta/%A9des";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataDirector = @"udta/%A9dir";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataDisclaimer = @"udta/%A9dis";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataEncodedBy = @"udta/%A9enc";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataFullName = @"udta/%A9nam";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataGenre = @"udta/%A9gen";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataHostComputer = @"udta/%A9hst";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataInformation = @"udta/%A9inf";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataKeywords = @"udta/%A9key";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataLocationISO6709 = @"udta/%A9xyz";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataMake = @"udta/%A9mak";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataModel = @"udta/%A9mod";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataOriginalArtist = @"udta/%A9ope";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataOriginalFormat = @"udta/%A9fmt";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataOriginalSource = @"udta/%A9src";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataPerformers = @"udta/%A9prf";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataPhonogramRights = @"udta/%A9phg";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataProducer = @"udta/%A9prd";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataProduct = @"udta/%A9PRD";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataPublisher = @"udta/%A9pub";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataSoftware = @"udta/%A9swr";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataSpecialPlaybackRequirements = @"udta/%A9req";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataTaggedCharacteristic = @"udta/tagc";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataTrack = @"udta/%A9trk";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataTrackName = @"udta/tnam";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataURLLink = @"udta/%A9url";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataWarning = @"udta/%A9wrn";
AVMetadataIdentifier const AVMetadataIdentifierQuickTimeUserDataWriter = @"udta/%A9wrt";
AVMetadataKey const AVMetadataID3MetadataKeyAlbumSortOrder = @"TSOA";
AVMetadataKey const AVMetadataID3MetadataKeyAlbumTitle = @"TALB";
AVMetadataKey const AVMetadataID3MetadataKeyAttachedPicture = @"APIC";
AVMetadataKey const AVMetadataID3MetadataKeyAudioEncryption = @"AENC";
AVMetadataKey const AVMetadataID3MetadataKeyAudioSeekPointIndex = @"ASPI";
AVMetadataKey const AVMetadataID3MetadataKeyBand = @"TPE2";
AVMetadataKey const AVMetadataID3MetadataKeyBeatsPerMinute = @"TBPM";
AVMetadataKey const AVMetadataID3MetadataKeyComments = @"COMM";
AVMetadataKey const AVMetadataID3MetadataKeyCommercial = @"COMR";
AVMetadataKey const AVMetadataID3MetadataKeyCommercialInformation = @"WCOM";
AVMetadataKey const AVMetadataID3MetadataKeyCommerical = @"COMR";
AVMetadataKey const AVMetadataID3MetadataKeyComposer = @"TCOM";
AVMetadataKey const AVMetadataID3MetadataKeyConductor = @"TPE3";
AVMetadataKey const AVMetadataID3MetadataKeyContentGroupDescription = @"TIT1";
AVMetadataKey const AVMetadataID3MetadataKeyContentType = @"TCON";
AVMetadataKey const AVMetadataID3MetadataKeyCopyright = @"TCOP";
AVMetadataKey const AVMetadataID3MetadataKeyCopyrightInformation = @"WCOP";
AVMetadataKey const AVMetadataID3MetadataKeyDate = @"TDAT";
AVMetadataKey const AVMetadataID3MetadataKeyEncodedBy = @"TENC";
AVMetadataKey const AVMetadataID3MetadataKeyEncodedWith = @"TSSE";
AVMetadataKey const AVMetadataID3MetadataKeyEncodingTime = @"TDEN";
AVMetadataKey const AVMetadataID3MetadataKeyEncryption = @"ENCR";
AVMetadataKey const AVMetadataID3MetadataKeyEqualization = @"EQUA";
AVMetadataKey const AVMetadataID3MetadataKeyEqualization2 = @"EQU2";
AVMetadataKey const AVMetadataID3MetadataKeyEventTimingCodes = @"ETCO";
AVMetadataKey const AVMetadataID3MetadataKeyFileOwner = @"TOWN";
AVMetadataKey const AVMetadataID3MetadataKeyFileType = @"TFLT";
AVMetadataKey const AVMetadataID3MetadataKeyGeneralEncapsulatedObject = @"GEOB";
AVMetadataKey const AVMetadataID3MetadataKeyGroupIdentifier = @"GRID";
AVMetadataKey const AVMetadataID3MetadataKeyInitialKey = @"TKEY";
AVMetadataKey const AVMetadataID3MetadataKeyInternationalStandardRecordingCode = @"TSRC";
AVMetadataKey const AVMetadataID3MetadataKeyInternetRadioStationName = @"TRSN";
AVMetadataKey const AVMetadataID3MetadataKeyInternetRadioStationOwner = @"TRSO";
AVMetadataKey const AVMetadataID3MetadataKeyInvolvedPeopleList_v23 = @"IPLS";
AVMetadataKey const AVMetadataID3MetadataKeyInvolvedPeopleList_v24 = @"TIPL";
AVMetadataKey const AVMetadataID3MetadataKeyLanguage = @"TLAN";
AVMetadataKey const AVMetadataID3MetadataKeyLeadPerformer = @"TPE1";
AVMetadataKey const AVMetadataID3MetadataKeyLength = @"TLEN";
AVMetadataKey const AVMetadataID3MetadataKeyLink = @"LINK";
AVMetadataKey const AVMetadataID3MetadataKeyLyricist = @"TEXT";
AVMetadataKey const AVMetadataID3MetadataKeyMPEGLocationLookupTable = @"MLLT";
AVMetadataKey const AVMetadataID3MetadataKeyMediaType = @"TMED";
AVMetadataKey const AVMetadataID3MetadataKeyModifiedBy = @"TPE4";
AVMetadataKey const AVMetadataID3MetadataKeyMood = @"TMOO";
AVMetadataKey const AVMetadataID3MetadataKeyMusicCDIdentifier = @"MCDI";
AVMetadataKey const AVMetadataID3MetadataKeyMusicianCreditsList = @"TMCL";
AVMetadataKey const AVMetadataID3MetadataKeyOfficialArtistWebpage = @"WOAR";
AVMetadataKey const AVMetadataID3MetadataKeyOfficialAudioFileWebpage = @"WOAF";
AVMetadataKey const AVMetadataID3MetadataKeyOfficialAudioSourceWebpage = @"WOAS";
AVMetadataKey const AVMetadataID3MetadataKeyOfficialInternetRadioStationHomepage = @"WORS";
AVMetadataKey const AVMetadataID3MetadataKeyOfficialPublisherWebpage = @"WPUB";
AVMetadataKey const AVMetadataID3MetadataKeyOriginalAlbumTitle = @"TOAL";
AVMetadataKey const AVMetadataID3MetadataKeyOriginalArtist = @"TOPE";
AVMetadataKey const AVMetadataID3MetadataKeyOriginalFilename = @"TOFN";
AVMetadataKey const AVMetadataID3MetadataKeyOriginalLyricist = @"TOLY";
AVMetadataKey const AVMetadataID3MetadataKeyOriginalReleaseTime = @"TDOR";
AVMetadataKey const AVMetadataID3MetadataKeyOriginalReleaseYear = @"TORY";
AVMetadataKey const AVMetadataID3MetadataKeyOwnership = @"OWNE";
AVMetadataKey const AVMetadataID3MetadataKeyPartOfASet = @"TPOS";
AVMetadataKey const AVMetadataID3MetadataKeyPayment = @"WPAY";
AVMetadataKey const AVMetadataID3MetadataKeyPerformerSortOrder = @"TSOP";
AVMetadataKey const AVMetadataID3MetadataKeyPlayCounter = @"PCNT";
AVMetadataKey const AVMetadataID3MetadataKeyPlaylistDelay = @"TDLY";
AVMetadataKey const AVMetadataID3MetadataKeyPopularimeter = @"POPM";
AVMetadataKey const AVMetadataID3MetadataKeyPositionSynchronization = @"POSS";
AVMetadataKey const AVMetadataID3MetadataKeyPrivate = @"PRIV";
AVMetadataKey const AVMetadataID3MetadataKeyProducedNotice = @"TPRO";
AVMetadataKey const AVMetadataID3MetadataKeyPublisher = @"TPUB";
AVMetadataKey const AVMetadataID3MetadataKeyRecommendedBufferSize = @"RBUF";
AVMetadataKey const AVMetadataID3MetadataKeyRecordingDates = @"TRDA";
AVMetadataKey const AVMetadataID3MetadataKeyRecordingTime = @"TDRC";
AVMetadataKey const AVMetadataID3MetadataKeyRelativeVolumeAdjustment = @"RVAD";
AVMetadataKey const AVMetadataID3MetadataKeyRelativeVolumeAdjustment2 = @"RVA2";
AVMetadataKey const AVMetadataID3MetadataKeyReleaseTime = @"TDRL";
AVMetadataKey const AVMetadataID3MetadataKeyReverb = @"RVRB";
AVMetadataKey const AVMetadataID3MetadataKeySeek = @"SEEK";
AVMetadataKey const AVMetadataID3MetadataKeySetSubtitle = @"TSST";
AVMetadataKey const AVMetadataID3MetadataKeySignature = @"SIGN";
AVMetadataKey const AVMetadataID3MetadataKeySize = @"TSIZ";
AVMetadataKey const AVMetadataID3MetadataKeySubTitle = @"TIT3";
AVMetadataKey const AVMetadataID3MetadataKeySynchronizedLyric = @"SYLT";
AVMetadataKey const AVMetadataID3MetadataKeySynchronizedTempoCodes = @"SYTC";
AVMetadataKey const AVMetadataID3MetadataKeyTaggingTime = @"TDTG";
AVMetadataKey const AVMetadataID3MetadataKeyTermsOfUse = @"USER";
AVMetadataKey const AVMetadataID3MetadataKeyTime = @"TIME";
AVMetadataKey const AVMetadataID3MetadataKeyTitleDescription = @"TIT2";
AVMetadataKey const AVMetadataID3MetadataKeyTitleSortOrder = @"TSOT";
AVMetadataKey const AVMetadataID3MetadataKeyTrackNumber = @"TRCK";
AVMetadataKey const AVMetadataID3MetadataKeyUniqueFileIdentifier = @"UFID";
AVMetadataKey const AVMetadataID3MetadataKeyUnsynchronizedLyric = @"USLT";
AVMetadataKey const AVMetadataID3MetadataKeyUserText = @"TXXX";
AVMetadataKey const AVMetadataID3MetadataKeyYear = @"TYER";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyAccessibilityDescription = @"com.apple.quicktime.accessibility.description";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyAlbum = @"com.apple.quicktime.album";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyArranger = @"com.apple.quicktime.arranger";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyArtist = @"com.apple.quicktime.artist";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyArtwork = @"com.apple.quicktime.artwork";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyAuthor = @"com.apple.quicktime.author";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCameraFocalLength35mmEquivalent = @"com.apple.quicktime.camera.focal_length.35mm_equivalent";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCameraFrameReadoutTime = @"com.apple.quicktime.camera.framereadouttimeinmicroseconds";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCameraISOSensitivity = @"org.smpte.rdd18.camera.isosensitivity";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCameraIdentifier = @"com.apple.quicktime.camera.identifier";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCameraLensIrisFNumber = @"com.apple.quicktime.camera.lens_irisfnumber";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCameraLensModel = @"com.apple.quicktime.camera.lens_model";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCameraShutterSpeedAngle = @"org.smpte.rdd18.camera.shutterspeed_angle";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCameraShutterSpeedTime = @"org.smpte.rdd18.camera.shutterspeed_time";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCameraWhiteBalance = @"org.smpte.rdd18.camera.whitebalance";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCinematicVideoIntent = @"com.apple.quicktime.cinematic-video-intent";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCollectionUser = @"com.apple.quicktime.collection.user";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyComment = @"com.apple.quicktime.comment";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyComposer = @"com.apple.quicktime.composer";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCopyright = @"com.apple.quicktime.copyright";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCreationDate = @"com.apple.quicktime.creationdate";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyCredits = @"com.apple.quicktime.credits";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyDescription = @"com.apple.quicktime.description";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyDirectionFacing = @"com.apple.quicktime.direction.facing";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyDirectionMotion = @"com.apple.quicktime.direction.motion";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyDirector = @"com.apple.quicktime.director";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyDisplayName = @"com.apple.quicktime.displayname";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyEncodedBy = @"com.apple.quicktime.encodedby";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyFullFrameRatePlaybackIntent = @"com.apple.quicktime.full-frame-rate-playback-intent";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyGenre = @"com.apple.quicktime.genre";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyInformation = @"com.apple.quicktime.information";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyIsMontage = @"com.apple.quicktime.is-montage";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyKeywords = @"com.apple.quicktime.keywords";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyLocationBody = @"com.apple.quicktime.location.body";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyLocationDate = @"com.apple.quicktime.location.date";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyLocationISO6709 = @"com.apple.quicktime.location.ISO6709";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyLocationName = @"com.apple.quicktime.location.name";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyLocationNote = @"com.apple.quicktime.location.note";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyLocationRole = @"com.apple.quicktime.location.role";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyMake = @"com.apple.quicktime.make";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyModel = @"com.apple.quicktime.model";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyOriginalArtist = @"com.apple.quicktime.originalartist";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyPerformer = @"com.apple.quicktime.performer";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyPhonogramRights = @"com.apple.quicktime.phonogramrights";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyProducer = @"com.apple.quicktime.producer";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyPublisher = @"com.apple.quicktime.publisher";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyRatingUser = @"com.apple.quicktime.rating.user";
AVMetadataKey const AVMetadataQuickTimeMetadataKeySoftware = @"com.apple.quicktime.software";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyTitle = @"com.apple.quicktime.title";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyWhiteBalanceByCCTColorMatrices = @"com.apple.proresraw.whitebalance.bycct.colormatrices";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyWhiteBalanceByCCTWhiteBalanceFactors = @"com.apple.proresraw.whitebalance.bycct.whitebalancefactors";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyYear = @"com.apple.quicktime.year";
AVMetadataKey const AVMetadataQuickTimeMetadataKeyiXML = @"info.ixml.xml";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyAccessibilityDescription = @"@ade";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyAlbum = @"@alb";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyArranger = @"@arg";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyArtist = @"@ART";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyAuthor = @"@aut";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyChapter = @"@chp";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyComment = @"@cmt";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyComposer = @"@com";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyCopyright = @"@cpy";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyCreationDate = @"@day";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyCredits = @"@src";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyDescription = @"@des";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyDirector = @"@dir";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyDisclaimer = @"@dis";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyEncodedBy = @"@enc";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyFullName = @"@nam";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyGenre = @"@gen";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyHostComputer = @"@hst";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyInformation = @"@inf";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyKeywords = @"@key";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyLocationISO6709 = @"@xyz";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyMake = @"@mak";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyModel = @"@mod";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyOriginalArtist = @"@ope";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyOriginalFormat = @"@fmt";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyOriginalSource = @"@src";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyPerformers = @"@prf";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyPhonogramRights = @"@phg";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyProducer = @"@prd";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyProduct = @"@PRD";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyPublisher = @"@pub";
AVMetadataKey const AVMetadataQuickTimeUserDataKeySoftware = @"@swr";
AVMetadataKey const AVMetadataQuickTimeUserDataKeySpecialPlaybackRequirements = @"@req";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyTrack = @"@trk";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyTrackName = @"tnam";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyURLLink = @"@url";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyWarning = @"@wrn";
AVMetadataKey const AVMetadataQuickTimeUserDataKeyWriter = @"@wrt";
AVMetadataKey const AVMetadata3GPUserDataKeyAlbumAndTrack = @"albm";
AVMetadataKey const AVMetadata3GPUserDataKeyAuthor = @"auth";
AVMetadataKey const AVMetadata3GPUserDataKeyCollection = @"coll";
AVMetadataKey const AVMetadata3GPUserDataKeyCopyright = @"cprt";
AVMetadataKey const AVMetadata3GPUserDataKeyDescription = @"dscp";
AVMetadataKey const AVMetadata3GPUserDataKeyGenre = @"gnre";
AVMetadataKey const AVMetadata3GPUserDataKeyKeywordList = @"kywd";
AVMetadataKey const AVMetadata3GPUserDataKeyLocation = @"loci";
AVMetadataKey const AVMetadata3GPUserDataKeyMediaClassification = @"clsf";
AVMetadataKey const AVMetadata3GPUserDataKeyMediaRating = @"rtng";
AVMetadataKey const AVMetadata3GPUserDataKeyPerformer = @"perf";
AVMetadataKey const AVMetadata3GPUserDataKeyRecordingYear = @"yrrc";
AVMetadataKey const AVMetadata3GPUserDataKeyThumbnail = @"thmb";
AVMetadataKey const AVMetadata3GPUserDataKeyTitle = @"titl";
AVMetadataKey const AVMetadata3GPUserDataKeyUserRating = @"urat";
AVMetadataKey const AVMetadataCommonKeyAccessibilityDescription = @"accessibilityDescription";
AVMetadataKey const AVMetadataCommonKeyAuthor = @"author";
AVMetadataKey const AVMetadataCommonKeyContributor = @"contributor";
AVMetadataKey const AVMetadataCommonKeyCopyrights = @"copyrights";
AVMetadataKey const AVMetadataCommonKeyCreationDate = @"creationDate";
AVMetadataKey const AVMetadataCommonKeyCreator = @"creator";
AVMetadataKey const AVMetadataCommonKeyFormat = @"format";
AVMetadataKey const AVMetadataCommonKeyLanguage = @"language";
AVMetadataKey const AVMetadataCommonKeyLastModifiedDate = @"lastModifiedDate";
AVMetadataKey const AVMetadataCommonKeyLocation = @"location";
AVMetadataKey const AVMetadataCommonKeyMake = @"make";
AVMetadataKey const AVMetadataCommonKeyModel = @"model";
AVMetadataKey const AVMetadataCommonKeyPublisher = @"publisher";
AVMetadataKey const AVMetadataCommonKeyRelation = @"relation";
AVMetadataKey const AVMetadataCommonKeySoftware = @"software";
AVMetadataKey const AVMetadataCommonKeySource = @"source";
AVMetadataKey const AVMetadataCommonKeySubject = @"subject";
AVMetadataKey const AVMetadataCommonKeyType = @"type";
AVMetadataKey const AVMetadataISOUserDataKeyAccessibilityDescription = @"ades";
AVMetadataKey const AVMetadataISOUserDataKeyCopyright = @"cprt";
AVMetadataKey const AVMetadataISOUserDataKeyDate = @"date";
AVMetadataKey const AVMetadataISOUserDataKeyTaggedCharacteristic = @"tagc";
AVMetadataKey const AVMetadataIcyMetadataKeyStreamTitle = @"StreamTitle";
AVMetadataKey const AVMetadataIcyMetadataKeyStreamURL = @"StreamUrl";
AVMetadataKey const AVMetadataiTunesMetadataKeyAccountKind = @"akID";
AVMetadataKey const AVMetadataiTunesMetadataKeyAcknowledgement = @"@cak";
AVMetadataKey const AVMetadataiTunesMetadataKeyAlbum = @"@alb";
AVMetadataKey const AVMetadataiTunesMetadataKeyAlbumArtist = @"aART";
AVMetadataKey const AVMetadataiTunesMetadataKeyAppleID = @"apID";
AVMetadataKey const AVMetadataiTunesMetadataKeyArranger = @"@arg";
AVMetadataKey const AVMetadataiTunesMetadataKeyArtDirector = @"@ard";
AVMetadataKey const AVMetadataiTunesMetadataKeyArtist = @"@ART";
AVMetadataKey const AVMetadataiTunesMetadataKeyArtistID = @"atID";
AVMetadataKey const AVMetadataiTunesMetadataKeyAuthor = @"@aut";
AVMetadataKey const AVMetadataiTunesMetadataKeyBeatsPerMin = @"tmpo";
AVMetadataKey const AVMetadataiTunesMetadataKeyComposer = @"@wrt";
AVMetadataKey const AVMetadataiTunesMetadataKeyConductor = @"@con";
AVMetadataKey const AVMetadataiTunesMetadataKeyContentRating = @"rtng";
AVMetadataKey const AVMetadataiTunesMetadataKeyCopyright = @"cprt";
AVMetadataKey const AVMetadataiTunesMetadataKeyCoverArt = @"covr";
AVMetadataKey const AVMetadataiTunesMetadataKeyCredits = @"@src";
AVMetadataKey const AVMetadataiTunesMetadataKeyDescription = @"@des";
AVMetadataKey const AVMetadataiTunesMetadataKeyDirector = @"@dir";
AVMetadataKey const AVMetadataiTunesMetadataKeyDiscCompilation = @"cpil";
AVMetadataKey const AVMetadataiTunesMetadataKeyDiscNumber = @"disk";
AVMetadataKey const AVMetadataiTunesMetadataKeyEQ = @"@equ";
AVMetadataKey const AVMetadataiTunesMetadataKeyEncodedBy = @"@enc";
AVMetadataKey const AVMetadataiTunesMetadataKeyEncodingTool = @"@too";
AVMetadataKey const AVMetadataiTunesMetadataKeyExecProducer = @"@xpd";
AVMetadataKey const AVMetadataiTunesMetadataKeyGenreID = @"geID";
AVMetadataKey const AVMetadataiTunesMetadataKeyGrouping = @"grup";
AVMetadataKey const AVMetadataiTunesMetadataKeyLinerNotes = @"@lnt";
AVMetadataKey const AVMetadataiTunesMetadataKeyLyrics = @"@lyr";
AVMetadataKey const AVMetadataiTunesMetadataKeyOnlineExtras = @"@url";
AVMetadataKey const AVMetadataiTunesMetadataKeyOriginalArtist = @"@ope";
AVMetadataKey const AVMetadataiTunesMetadataKeyPerformer = @"@prf";
AVMetadataKey const AVMetadataiTunesMetadataKeyPhonogramRights = @"@phg";
AVMetadataKey const AVMetadataiTunesMetadataKeyPlaylistID = @"plID";
AVMetadataKey const AVMetadataiTunesMetadataKeyPredefinedGenre = @"gnre";
AVMetadataKey const AVMetadataiTunesMetadataKeyProducer = @"@prd";
AVMetadataKey const AVMetadataiTunesMetadataKeyPublisher = @"@pub";
AVMetadataKey const AVMetadataiTunesMetadataKeyRecordCompany = @"@mak";
AVMetadataKey const AVMetadataiTunesMetadataKeyReleaseDate = @"@day";
AVMetadataKey const AVMetadataiTunesMetadataKeySoloist = @"@sol";
AVMetadataKey const AVMetadataiTunesMetadataKeySongID = @"cnID";
AVMetadataKey const AVMetadataiTunesMetadataKeySongName = @"@nam";
AVMetadataKey const AVMetadataiTunesMetadataKeySoundEngineer = @"@sne";
AVMetadataKey const AVMetadataiTunesMetadataKeyThanks = @"@thx";
AVMetadataKey const AVMetadataiTunesMetadataKeyTrackNumber = @"trkn";
AVMetadataKey const AVMetadataiTunesMetadataKeyTrackSubTitle = @"@st3";
AVMetadataKey const AVMetadataiTunesMetadataKeyUserComment = @"@cmt";
AVMetadataKey const AVMetadataiTunesMetadataKeyUserGenre = @"@gen";
AVMetadataFormat const AVMetadataFormatHLSMetadata = @"com.apple.quicktime.HLS";
AVMetadataFormat const AVMetadataFormatID3Metadata = @"org.id3";
AVMetadataFormat const AVMetadataFormatQuickTimeMetadata = @"com.apple.quicktime.mdta";
AVMetadataFormat const AVMetadataFormatQuickTimeUserData = @"com.apple.quicktime.udta";
AVMetadataFormat const AVMetadataFormatUnknown = @"public.unknown";
AVMetadataFormat const AVMetadataFormatiTunesMetadata = @"com.apple.itunes";
AVMetadataKeySpace const AVMetadataKeySpaceAudioFile = @"caaf";
AVMetadataKeySpace const AVMetadataKeySpaceHLSDateRange = @"lsdr";
AVMetadataKeySpace const AVMetadataKeySpaceID3 = @"org.id3";
AVMetadataKeySpace const AVMetadataKeySpaceIcy = @"icy";
AVMetadataKeySpace const AVMetadataKeySpaceiTunes = @"itsk";

const AVMetadataKey AVMetadataQuickTimeUserDataKeyTaggedCharacteristic = @"tagc";

const AVCaptureSessionPreset AVCaptureSessionPresetPhoto = @"AVCaptureSessionPresetPhoto";

NSString *const AVCaptureDeviceTypeBuiltInWideAngleCamera = @"AVCaptureDeviceTypeBuiltInWideAngleCamera";
NSString *const AVCaptureDeviceTypeBuiltInTelephotoCamera = @"AVCaptureDeviceTypeBuiltInTelephotoCamera";
NSString *const AVCaptureDeviceTypeBuiltInUltraWideCamera = @"AVCaptureDeviceTypeBuiltInUltraWideCamera";
NSString *const AVCaptureDeviceTypeBuiltInDualCamera = @"AVCaptureDeviceTypeBuiltInDualCamera";
NSString *const AVCaptureDeviceTypeBuiltInDualWideCamera = @"AVCaptureDeviceTypeBuiltInDualWideCamera";
NSString *const AVCaptureDeviceTypeBuiltInTripleCamera = @"AVCaptureDeviceTypeBuiltInTripleCamera";
NSString *const AVCaptureDeviceTypeBuiltInTrueDepthCamera = @"AVCaptureDeviceTypeBuiltInTrueDepthCamera";
NSString *const AVCaptureDeviceTypeBuiltInLiDARDepthCamera = @"AVCaptureDeviceTypeBuiltInLiDARDepthCamera";
NSString *const AVCaptureDeviceTypeBuiltInMicrophone = @"AVCaptureDeviceTypeMicrophone";
NSString *const AVCaptureDeviceTypeMicrophone = @"AVCaptureDeviceTypeMicrophone";
NSString *const AVCaptureDeviceTypeExternalUnknown = @"AVCaptureDeviceTypeExternal";
NSString *const AVCaptureDeviceTypeExternal = @"AVCaptureDeviceTypeExternal";
NSString *const AVCaptureDeviceTypeContinuityCamera = @"AVCaptureDeviceTypeContinuityCamera";
NSString *const AVCaptureDeviceTypeDeskViewCamera = @"AVCaptureDeviceTypeDeskViewCamera";

@interface AVCaptureDeviceDiscoverySession : NSObject
@end
@implementation AVCaptureDeviceDiscoverySession
+ (id) discoverySessionWithDeviceTypes: (id) types mediaType: (id) mediaType position: (NSInteger) pos {
    return [[[self alloc] init] autorelease];
}
- (NSArray *) devices {
    return [NSArray array];
}
@end

@interface AVCapturePhotoOutput : NSObject
@end
@implementation AVCapturePhotoOutput
@end

@interface AVCapturePhotoSettings : NSObject
@end
@implementation AVCapturePhotoSettings
+ (id) photoSettings {
    return [[[self alloc] init] autorelease];
}
@end
