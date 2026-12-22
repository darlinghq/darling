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
extern const AVMetadataKey AVMetadataCommonKeyIdentifier;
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
