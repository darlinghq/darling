#import <Foundation/Foundation.h>

typedef NSString *AVMetadataKey;
typedef NSString *AVMetadataKeySpace;

extern const AVMetadataKeySpace AVMetadataKeySpaceCommon;
extern const AVMetadataKeySpace AVMetadataKeySpaceQuickTimeUserData;
extern const AVMetadataKeySpace AVMetadataKeySpaceISOUserData;
extern const AVMetadataKeySpace AVMetadataKeySpaceQuickTimeMetadata;
extern const AVMetadataKey AVMetadataQuickTimeMetadataKeyContentIdentifier;
// Private: the maker-note key (as a string) under which an asset identifier is stored.
extern NSString *const AVAppleMakerNote_AssetIdentifier;

typedef NSString *AVMetadataFormat;
extern const AVMetadataFormat AVMetadataFormatISOUserData;

extern const AVMetadataKey AVMetadataCommonKeyAlbumName;
extern const AVMetadataKey AVMetadataCommonKeyArtist;
extern const AVMetadataKey AVMetadataCommonKeyArtwork;
extern const AVMetadataKey AVMetadataCommonKeyDescription;
extern const AVMetadataKey AVMetadataCommonKeyTitle;

extern const AVMetadataKey AVMetadataID3MetadataKeyUserURL;
extern const AVMetadataKey AVMetadataQuickTimeUserDataKeyTaggedCharacteristic;

typedef NSString *AVMediaType;
typedef NSString *AVFileType;

extern const AVMediaType AVMediaTypeAudio;
extern const AVMediaType AVMediaTypeMuxed;
extern const AVMediaType AVMediaTypeVideo;
extern const AVMediaType AVMediaTypeTimecode;
extern const AVMediaType AVMediaTypeMetadata;

typedef NSString * AVFileTypeProfile;
typedef NSString * AVMediaCharacteristic;

extern AVFileTypeProfile const AVFileTypeProfileMPEG4AppleHLS API_AVAILABLE(macos(11.0));
extern AVFileTypeProfile const AVFileTypeProfileMPEG4CMAFCompliant API_AVAILABLE(macos(11.0));
extern AVMediaCharacteristic const AVMediaCharacteristicCarriesVideoStereoMetadata API_AVAILABLE(macos(14.0));
extern AVMediaCharacteristic const AVMediaCharacteristicContainsAlphaChannel API_AVAILABLE(macos(10.15));
extern AVMediaCharacteristic const AVMediaCharacteristicContainsHDRVideo API_AVAILABLE(macos(11.0));
extern AVMediaCharacteristic const AVMediaCharacteristicContainsOnlyForcedSubtitles API_AVAILABLE(macos(10.8));
extern AVMediaCharacteristic const AVMediaCharacteristicContainsStereoMultiviewVideo API_AVAILABLE(macos(14.0));
extern AVMediaCharacteristic const AVMediaCharacteristicDescribesMusicAndSoundForAccessibility API_AVAILABLE(macos(10.8));
extern AVMediaCharacteristic const AVMediaCharacteristicDescribesVideoForAccessibility API_AVAILABLE(macos(10.8));
extern AVMediaCharacteristic const AVMediaCharacteristicDubbedTranslation API_AVAILABLE(macos(10.11));
extern AVMediaCharacteristic const AVMediaCharacteristicEasyToRead API_AVAILABLE(macos(10.8));
extern AVMediaCharacteristic const AVMediaCharacteristicEnhancesSpeechIntelligibility API_AVAILABLE(macos(14.0));
extern AVMediaCharacteristic const AVMediaCharacteristicFrameBased API_AVAILABLE(macos(10.7));
extern AVMediaCharacteristic const AVMediaCharacteristicIndicatesHorizontalFieldOfView API_AVAILABLE(macos(14.0));
extern AVMediaCharacteristic const AVMediaCharacteristicIndicatesNonRectilinearProjection API_AVAILABLE(macos(26.0));
extern AVMediaCharacteristic const AVMediaCharacteristicIsAuxiliaryContent API_AVAILABLE(macos(10.8));
extern AVMediaCharacteristic const AVMediaCharacteristicIsMainProgramContent API_AVAILABLE(macos(10.8));
extern AVMediaCharacteristic const AVMediaCharacteristicIsOriginalContent API_AVAILABLE(macos(10.14));
extern AVMediaCharacteristic const AVMediaCharacteristicLanguageTranslation API_AVAILABLE(macos(10.11));
extern AVMediaCharacteristic const AVMediaCharacteristicLegible API_AVAILABLE(macos(10.7));
extern AVMediaCharacteristic const AVMediaCharacteristicMachineGenerated API_AVAILABLE(macos(26.0));
extern AVMediaCharacteristic const AVMediaCharacteristicTactileMinimal API_AVAILABLE(macos(14.0));
extern AVMediaCharacteristic const AVMediaCharacteristicTranscribesSpokenDialogForAccessibility API_AVAILABLE(macos(10.8));
extern AVMediaCharacteristic const AVMediaCharacteristicUsesWideGamutColorSpace API_AVAILABLE(macos(10.12));
extern AVMediaCharacteristic const AVMediaCharacteristicVoiceOverTranslation API_AVAILABLE(macos(10.11));
extern AVMediaType const AVMediaTypeAuxiliaryPicture API_AVAILABLE(macos(11.0));
extern AVMediaType const AVMediaTypeClosedCaption API_AVAILABLE(macos(10.7));
extern AVMediaType const AVMediaTypeDepthData API_AVAILABLE(macos(10.13));
extern AVMediaType const AVMediaTypeHaptic API_AVAILABLE(macos(10.12));
extern AVMediaType const AVMediaTypeSubtitle API_AVAILABLE(macos(10.7));
extern AVMediaType const AVMediaTypeText API_AVAILABLE(macos(10.7));

extern NSString *const AVMediaCharacteristicVisual;
extern NSString *const AVMediaCharacteristicAudible;

extern const AVFileType AVFileTypeMPEG4;
extern const AVFileType AVFileTypeQuickTimeMovie;
extern AVFileType const AVFileTypeQuickTimeAudio;
extern AVFileType const AVFileTypeAppleM4V;
extern AVFileType const AVFileTypeAppleM4A;
extern AVFileType const AVFileType3GPP;
extern AVFileType const AVFileType3GPP2;
extern AVFileType const AVFileTypeCoreAudioFormat;
extern AVFileType const AVFileTypeWAVE;
extern AVFileType const AVFileTypeAIFF;
extern AVFileType const AVFileTypeAIFC;
extern AVFileType const AVFileTypeAMR;
extern AVFileType const AVFileTypeMPEGLayer3;
extern AVFileType const AVFileTypeSunAU;
extern AVFileType const AVFileTypeAC3;
extern AVFileType const AVFileTypeEnhancedAC3;
extern AVFileType const AVFileTypeJPEG;
extern AVFileType const AVFileTypeDNG;
extern AVFileType const AVFileTypeHEIC;
extern AVFileType const AVFileTypeAVCI;
extern AVFileType const AVFileTypeHEIF;
extern AVFileType const AVFileTypeTIFF;
extern AVFileType const AVFileTypeAppleiTT;
extern AVFileType const AVFileTypeSCC;
extern AVFileType const AVFileTypeAHAP;
extern AVFileType const AVFileTypeDICOM;
