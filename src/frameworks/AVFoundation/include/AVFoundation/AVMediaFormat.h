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

typedef NSString *AVMediaType NS_EXTENSIBLE_STRING_ENUM;
typedef NSString *AVFileType NS_EXTENSIBLE_STRING_ENUM;

extern const AVMediaType AVMediaTypeAudio;
extern const AVMediaType AVMediaTypeMuxed;
extern const AVMediaType AVMediaTypeVideo;
extern const AVMediaType AVMediaTypeTimecode;
extern const AVMediaType AVMediaTypeMetadata;

extern NSString *const AVMediaCharacteristicVisual;
extern NSString *const AVMediaCharacteristicAudible;

extern const AVFileType AVFileTypeMPEG4 NS_SWIFT_NAME(mp4);
extern const AVFileType AVFileTypeQuickTimeMovie NS_SWIFT_NAME(mov);
extern AVFileType const AVFileTypeQuickTimeAudio NS_SWIFT_NAME(qta);
extern AVFileType const AVFileTypeAppleM4V NS_SWIFT_NAME(m4v);
extern AVFileType const AVFileTypeAppleM4A NS_SWIFT_NAME(m4a);
extern AVFileType const AVFileType3GPP NS_SWIFT_NAME(mobile3GPP);
extern AVFileType const AVFileType3GPP2 NS_SWIFT_NAME(mobile3GPP2);
extern AVFileType const AVFileTypeCoreAudioFormat NS_SWIFT_NAME(caf);
extern AVFileType const AVFileTypeWAVE NS_SWIFT_NAME(wav);
extern AVFileType const AVFileTypeAIFF NS_SWIFT_NAME(aiff);
extern AVFileType const AVFileTypeAIFC NS_SWIFT_NAME(aifc);
extern AVFileType const AVFileTypeAMR NS_SWIFT_NAME(amr);
extern AVFileType const AVFileTypeMPEGLayer3 NS_SWIFT_NAME(mp3);
extern AVFileType const AVFileTypeSunAU NS_SWIFT_NAME(au);
extern AVFileType const AVFileTypeAC3 NS_SWIFT_NAME(ac3);
extern AVFileType const AVFileTypeEnhancedAC3 NS_SWIFT_NAME(eac3);
extern AVFileType const AVFileTypeJPEG NS_SWIFT_NAME(jpg);
extern AVFileType const AVFileTypeDNG NS_SWIFT_NAME(dng);
extern AVFileType const AVFileTypeHEIC NS_SWIFT_NAME(heic);
extern AVFileType const AVFileTypeAVCI NS_SWIFT_NAME(avci);
extern AVFileType const AVFileTypeHEIF NS_SWIFT_NAME(heif);
extern AVFileType const AVFileTypeTIFF NS_SWIFT_NAME(tif);
extern AVFileType const AVFileTypeAppleiTT NS_SWIFT_NAME(appleiTT);
extern AVFileType const AVFileTypeSCC NS_SWIFT_NAME(SCC);
extern AVFileType const AVFileTypeAHAP NS_SWIFT_NAME(AHAP);
extern AVFileType const AVFileTypeDICOM NS_SWIFT_NAME(dcm);
