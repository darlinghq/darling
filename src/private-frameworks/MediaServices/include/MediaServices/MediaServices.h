/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MEDIASERVICES_H
#define MEDIASERVICES_H

#import <Foundation/Foundation.h>

#ifndef MEDIASERVICES_EXPORT
#define MEDIASERVICES_EXPORT __attribute__((visibility("default")))
#endif

MEDIASERVICES_EXPORT extern NSString * const MSVArtworkServiceErrorDomain;
MEDIASERVICES_EXPORT extern NSString * const MSVAutoBugCaptureDomainAirTraffic;
MEDIASERVICES_EXPORT extern NSString * const MSVAutoBugCaptureDomainMediaFoundation;
MEDIASERVICES_EXPORT extern NSString * const MSVAutoBugCaptureDomainMediaLibrary;
MEDIASERVICES_EXPORT extern NSString * const MSVAutoBugCaptureDomainMediaPlayer;
MEDIASERVICES_EXPORT extern NSString * const MSVAutoBugCaptureDomainMediaRemote;
MEDIASERVICES_EXPORT extern NSString * const MSVAutoBugCaptureDomainMusicLibrary;
MEDIASERVICES_EXPORT extern NSString * const MSVAutoBugCaptureDomainRadio;
MEDIASERVICES_EXPORT extern NSString * const MSVAutoBugCaptureDomainStoreBookKeeper;
MEDIASERVICES_EXPORT extern NSString * const MSVAutoBugCaptureDomainiTunesCloud;
MEDIASERVICES_EXPORT extern NSString * const MSVErrorDomain;
MEDIASERVICES_EXPORT extern NSString * const MSVHasherErrorDomain;
MEDIASERVICES_EXPORT extern NSString * const MSVLyricsTTMLParserErrorDomain;
MEDIASERVICES_EXPORT extern NSString * const MSVNanoIDDefaultCharacters;
MEDIASERVICES_EXPORT extern NSString * const MSVNanoIDNoSimilarCharacters;
MEDIASERVICES_EXPORT extern NSString * const MSVNanoIDTaggedPointerCharacters;
MEDIASERVICES_EXPORT extern NSString * const MSVOPACKDecoderErrorDomain;
MEDIASERVICES_EXPORT extern NSString * const MSVQRConnectionError;
MEDIASERVICES_EXPORT extern NSString * const MSVQRConnectionRPCError;
MEDIASERVICES_EXPORT extern NSString * const MSVQRSessionServerError;
MEDIASERVICES_EXPORT extern NSString * const MSVSQLDatabaseErrorDomain;
MEDIASERVICES_EXPORT extern NSString * const MSVSegmentCodingPackageInfoKeyPackageTypeIdentifier;
MEDIASERVICES_EXPORT extern NSString * const MSVStreamReaderErrorDomain;
MEDIASERVICES_EXPORT extern NSString * const MSVStreamWriterErrorDomain;
MEDIASERVICES_EXPORT extern NSString * const MSVTrialExperimentDidReceiveUpdateNotification;

/* GUESS: signatures unknown. */
MEDIASERVICES_EXPORT void *MSVArchivedDataWithRootObject(void);
MEDIASERVICES_EXPORT void *MSVArtworkAssetFileExtensions(void);
MEDIASERVICES_EXPORT void *MSVAuditTokenForCurrentProcess(void);
MEDIASERVICES_EXPORT void *MSVBundleIDForAuditToken(void);
MEDIASERVICES_EXPORT void *MSVBundleIDForTCCIdentity(void);
MEDIASERVICES_EXPORT void *MSVCopyDeviceUniqueIdentifier(void);
MEDIASERVICES_EXPORT void *MSVCopyLocalizedModelName(void);
MEDIASERVICES_EXPORT void *MSVCopySystemBuildVersion(void);
MEDIASERVICES_EXPORT void *MSVCreateTemporaryFileHandle(void);
MEDIASERVICES_EXPORT void *MSVCryptoDigestForString(void);
MEDIASERVICES_EXPORT void *MSVCurrentProcessIsNonUIPlaybackService(void);
MEDIASERVICES_EXPORT void *MSVDeviceHasCellularBaseband(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsAppleTV(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsAudioAccessory(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsHomePod(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsHomePodMini(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsInternalCarry(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsMac(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsROSDevice(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsWatch(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsiPad(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsiPhone(void);
MEDIASERVICES_EXPORT void *MSVDeviceIsiPod(void);
MEDIASERVICES_EXPORT void *MSVDeviceOSHasInternalDiagnostics(void);
MEDIASERVICES_EXPORT void *MSVDeviceOSIsInternalInstall(void);
MEDIASERVICES_EXPORT void *MSVDeviceSupportsDelegatedIdentities(void);
MEDIASERVICES_EXPORT void *MSVDeviceSupportsEnhancedMusic(void);
MEDIASERVICES_EXPORT void *MSVDeviceSupportsExtendedColorDisplay(void);
MEDIASERVICES_EXPORT void *MSVDeviceSupportsLosslessMusic(void);
MEDIASERVICES_EXPORT void *MSVDeviceSupportsMediaDownloads(void);
MEDIASERVICES_EXPORT void *MSVDeviceSupportsMultiChannelMusic(void);
MEDIASERVICES_EXPORT void *MSVDeviceSupportsMultipleLibraries(void);
MEDIASERVICES_EXPORT void *MSVDeviceSupportsSideLoadedMediaContent(void);
MEDIASERVICES_EXPORT void *MSVDeviceSupportsVocalAttenuation(void);
MEDIASERVICES_EXPORT void *MSVEnableDirStatsForDirectory(void);
MEDIASERVICES_EXPORT void *MSVGetCurrentThreadPriority(void);
MEDIASERVICES_EXPORT void *MSVGetDeviceHardwarePlatform(void);
MEDIASERVICES_EXPORT void *MSVGetDeviceProductType(void);
MEDIASERVICES_EXPORT void *MSVGetDiskUsageForPath(void);
MEDIASERVICES_EXPORT void *MSVGetKernelBootTime(void);
MEDIASERVICES_EXPORT void *MSVGetMaximumScreenScale(void);
MEDIASERVICES_EXPORT void *MSVGetMaximumScreenSize(void);
MEDIASERVICES_EXPORT void *MSVGetProcessLaunchTime(void);
MEDIASERVICES_EXPORT void *MSVGzipCompressData(void);
MEDIASERVICES_EXPORT void *MSVGzipCompressFile(void);
MEDIASERVICES_EXPORT void *MSVGzipDecompressData(void);
MEDIASERVICES_EXPORT void *MSVGzipDecompressFile(void);
MEDIASERVICES_EXPORT void *MSVHasherCreate(void);
MEDIASERVICES_EXPORT void *MSVHasherDigestDataBlocksFromURL(void);
MEDIASERVICES_EXPORT void *MSVHasherSharedSeed(void);
MEDIASERVICES_EXPORT void *MSVHomeSharingCacheDirectory(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesAddImageToDestination(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesAddJPEGToDestination(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesAddSourceImageToDestination(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesAddSourceImageToJPEGDestination(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesCopyUTTypeForImage(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesCopyUTTypeForImageFormat(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesCreateDataImageDestination(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesCreateFileImageDestination(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesCreateImageFromSource(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesCreateImageSource(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesImageFormatSupportsTransparency(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesMakeBoundingBoxSize(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesResizeSourceImageToDestination(void);
MEDIASERVICES_EXPORT void *MSVImageUtilitiesResizeSourceImageToJPEGDestination(void);
MEDIASERVICES_EXPORT void *MSVKeychainCopyKeychainValue(void);

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
MEDIASERVICES_EXPORT extern const void *MSVBackgroundTaskInvalid;
MEDIASERVICES_EXPORT extern const unsigned char MSVHashZero[32];
MEDIASERVICES_EXPORT extern const void *MSVHasherSeedZero;
MEDIASERVICES_EXPORT extern const void *MSVImageUtilitiesDefaultImageCompressionQuality;

MEDIASERVICES_EXPORT @interface MSVABTestGenerator : NSObject @end
MEDIASERVICES_EXPORT @interface MSVARC4RandomSource : NSObject @end
MEDIASERVICES_EXPORT @interface MSVArtworkColorAnalysis : NSObject @end
MEDIASERVICES_EXPORT @interface MSVArtworkColorAnalyzer : NSObject @end
MEDIASERVICES_EXPORT @interface MSVArtworkService : NSObject @end
MEDIASERVICES_EXPORT @interface MSVArtworkServiceRequest : NSObject @end
MEDIASERVICES_EXPORT @interface MSVArtworkServiceResizeRequestDestination : NSObject @end
MEDIASERVICES_EXPORT @interface MSVAutoBugCapture : NSObject @end
MEDIASERVICES_EXPORT @interface MSVBackgroundTaskProvider : NSObject @end
MEDIASERVICES_EXPORT @interface MSVBidirectionalDictionary : NSObject @end
MEDIASERVICES_EXPORT @interface MSVBlockGuard : NSObject @end
MEDIASERVICES_EXPORT @interface MSVBloomFilter : NSObject @end
MEDIASERVICES_EXPORT @interface MSVCallback : NSObject @end
MEDIASERVICES_EXPORT @interface MSVDistributedNotificationObserver : NSObject @end
MEDIASERVICES_EXPORT @interface MSVEntitlementUtilities : NSObject @end
MEDIASERVICES_EXPORT @interface MSVExtendableBackgroundTaskProvider : NSObject @end
MEDIASERVICES_EXPORT @interface MSVFileBufferedPipe : NSObject @end
MEDIASERVICES_EXPORT @interface MSVFinally : NSObject @end
MEDIASERVICES_EXPORT @interface MSVFrameworkDescription : NSObject @end
MEDIASERVICES_EXPORT @interface MSVLRUDictionary : NSObject @end
MEDIASERVICES_EXPORT @interface MSVLyricsAudioAttributes : NSObject @end
MEDIASERVICES_EXPORT @interface MSVLyricsSongInfo : NSObject @end
MEDIASERVICES_EXPORT @interface MSVLyricsTTMLParser : NSObject @end
MEDIASERVICES_EXPORT @interface MSVLyricsXMLElement : NSObject @end
MEDIASERVICES_EXPORT @interface MSVMarkdownTable : NSObject @end
MEDIASERVICES_EXPORT @interface MSVMessageParser : NSObject @end
MEDIASERVICES_EXPORT @interface MSVMultiCallback : NSObject @end
MEDIASERVICES_EXPORT @interface MSVPair : NSObject @end
MEDIASERVICES_EXPORT @interface MSVPersistentTimer : NSObject @end
MEDIASERVICES_EXPORT @interface MSVPropertyListEncoder : NSObject @end
MEDIASERVICES_EXPORT @interface MSVQRConnection : NSObject @end
MEDIASERVICES_EXPORT @interface MSVQRConnectionMessageCoder : NSObject @end
MEDIASERVICES_EXPORT @interface MSVRandomDistribution : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSQLDatabase : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSQLDatabaseTransaction : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSQLStatement : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSectionedCollection : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSegmentedCodingPackage : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSonicAssertion : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSonicBackgroundTaskProvider : NSObject @end
MEDIASERVICES_EXPORT @interface MSVStreamReader : NSObject @end
MEDIASERVICES_EXPORT @interface MSVStreamWriter : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSystemDialog : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSystemDialogOptions : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSystemDialogResponse : NSObject @end
MEDIASERVICES_EXPORT @interface MSVSystemDialogTextField : NSObject @end
MEDIASERVICES_EXPORT @interface MSVTaskAssertion : NSObject @end
MEDIASERVICES_EXPORT @interface MSVTimer : NSObject @end
MEDIASERVICES_EXPORT @interface MSVTrialExperiment : NSObject @end
MEDIASERVICES_EXPORT @interface MSVVariableIntervalTimer : NSObject @end
MEDIASERVICES_EXPORT @interface MSVWatchdog : NSObject @end
MEDIASERVICES_EXPORT @interface MSVXPCTransaction : NSObject @end
MEDIASERVICES_EXPORT @interface MSVArtworkServiceColorAnalysisRequest : MSVArtworkServiceRequest @end
MEDIASERVICES_EXPORT @interface MSVArtworkServiceConversionRequest : MSVArtworkServiceRequest @end
MEDIASERVICES_EXPORT @interface MSVArtworkServiceOperation : NSOperation @end
MEDIASERVICES_EXPORT @interface MSVArtworkServiceResizeRequest : MSVArtworkServiceRequest @end
MEDIASERVICES_EXPORT @interface MSVAsyncOperation : NSOperation @end
MEDIASERVICES_EXPORT @interface MSVDefaultDictionary : NSMutableDictionary @end
MEDIASERVICES_EXPORT @interface MSVLyricsAgent : MSVLyricsXMLElement @end
MEDIASERVICES_EXPORT @interface MSVLyricsElement : MSVLyricsXMLElement @end
MEDIASERVICES_EXPORT @interface MSVLyricsSongWriter : MSVLyricsXMLElement @end
MEDIASERVICES_EXPORT @interface MSVLyricsTranslation : MSVLyricsXMLElement @end
MEDIASERVICES_EXPORT @interface MSVLyricsTransliteration : MSVLyricsXMLElement @end
MEDIASERVICES_EXPORT @interface MSVMutableArtworkColorAnalysis : MSVArtworkColorAnalysis @end
MEDIASERVICES_EXPORT @interface MSVMutableBidirectionalDictionary : MSVBidirectionalDictionary @end
MEDIASERVICES_EXPORT @interface MSVMutableSectionedCollection : MSVSectionedCollection @end
MEDIASERVICES_EXPORT @interface MSVOPACKDecoder : NSCoder @end
MEDIASERVICES_EXPORT @interface MSVOPACKEncoder : NSCoder @end
MEDIASERVICES_EXPORT @interface MSVSQLRowEnumerator : NSEnumerator @end
MEDIASERVICES_EXPORT @interface MSVSegmentedDecoder : NSCoder @end
MEDIASERVICES_EXPORT @interface MSVSegmentedEncoder : NSCoder @end
MEDIASERVICES_EXPORT @interface MSVWeakProxy : NSProxy @end
MEDIASERVICES_EXPORT @interface MSVXPCConnection : NSXPCConnection @end
MEDIASERVICES_EXPORT @interface MSVXPCListener : NSXPCListener @end
MEDIASERVICES_EXPORT @interface MSVArtworkServiceColorAnalysisOperation : MSVArtworkServiceOperation @end
MEDIASERVICES_EXPORT @interface MSVAsyncBlockOperation : MSVAsyncOperation @end
MEDIASERVICES_EXPORT @interface MSVLyricsSection : MSVLyricsElement @end
MEDIASERVICES_EXPORT @interface MSVLyricsTextElement : MSVLyricsElement @end
MEDIASERVICES_EXPORT @interface MSVLyricsLine : MSVLyricsTextElement @end
MEDIASERVICES_EXPORT @interface MSVLyricsWord : MSVLyricsTextElement @end
MEDIASERVICES_EXPORT @interface MSVLyricsTranslationText : MSVLyricsLine @end
MEDIASERVICES_EXPORT @interface MSVLyricsTransliterationText : MSVLyricsLine @end

#endif
