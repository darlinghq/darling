/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MediaServices/MediaServices.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MediaServices.m must be compiled with MRC (-fno-objc-arc)"
#endif

MEDIASERVICES_EXPORT NSString * const MSVArtworkServiceErrorDomain = @"MSVArtworkServiceErrorDomain";
MEDIASERVICES_EXPORT NSString * const MSVAutoBugCaptureDomainAirTraffic = @"AirTraffic";
MEDIASERVICES_EXPORT NSString * const MSVAutoBugCaptureDomainMediaFoundation = @"MediaFoundation";
MEDIASERVICES_EXPORT NSString * const MSVAutoBugCaptureDomainMediaLibrary = @"MediaLibrary";
MEDIASERVICES_EXPORT NSString * const MSVAutoBugCaptureDomainMediaPlayer = @"MediaPlayer";
MEDIASERVICES_EXPORT NSString * const MSVAutoBugCaptureDomainMediaRemote = @"MediaRemote";
MEDIASERVICES_EXPORT NSString * const MSVAutoBugCaptureDomainMusicLibrary = @"MusicLibrary";
MEDIASERVICES_EXPORT NSString * const MSVAutoBugCaptureDomainRadio = @"Radio";
MEDIASERVICES_EXPORT NSString * const MSVAutoBugCaptureDomainStoreBookKeeper = @"StoreBookKeeper";
MEDIASERVICES_EXPORT NSString * const MSVAutoBugCaptureDomainiTunesCloud = @"iTunesCloud";
MEDIASERVICES_EXPORT NSString * const MSVErrorDomain = @"MSVError";
MEDIASERVICES_EXPORT NSString * const MSVHasherErrorDomain = @"MSVHasherError";
MEDIASERVICES_EXPORT NSString * const MSVLyricsTTMLParserErrorDomain = @"MSVLyricsTTMLParserErrorDomain";
MEDIASERVICES_EXPORT NSString * const MSVNanoIDDefaultCharacters = @"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz-";
MEDIASERVICES_EXPORT NSString * const MSVNanoIDNoSimilarCharacters = @"346789ABCDEFGHJKLMNPQRTUVWXYabcdefghijkmnpqrtwxyz";
MEDIASERVICES_EXPORT NSString * const MSVNanoIDTaggedPointerCharacters = @"eilotrmapdnsIcufkMShjTRxgC4013bDNvwyUL2O856PB79AFKEWVzGJHYX";
MEDIASERVICES_EXPORT NSString * const MSVOPACKDecoderErrorDomain = @"MSVOPACKDecoderErrorDomain";
MEDIASERVICES_EXPORT NSString * const MSVQRConnectionError = @"MSVQRConnectionError";
MEDIASERVICES_EXPORT NSString * const MSVQRConnectionRPCError = @"MSVQRConnectionRPCError";
MEDIASERVICES_EXPORT NSString * const MSVQRSessionServerError = @"MSVQRSessionServerError";
MEDIASERVICES_EXPORT NSString * const MSVSQLDatabaseErrorDomain = @"MSVSQLDatabaseError";
MEDIASERVICES_EXPORT NSString * const MSVSegmentCodingPackageInfoKeyPackageTypeIdentifier = @"packageType";
MEDIASERVICES_EXPORT NSString * const MSVStreamReaderErrorDomain = @"MSVStreamReader";
MEDIASERVICES_EXPORT NSString * const MSVStreamWriterErrorDomain = @"MSVStreamWriter";
MEDIASERVICES_EXPORT NSString * const MSVTrialExperimentDidReceiveUpdateNotification = @"MSVTrialExperimentDidReceiveUpdateNotification";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define MEDIASERVICES_STUB_FN(fn) MEDIASERVICES_EXPORT void *fn(void) { return NULL; }
MEDIASERVICES_STUB_FN(MSVArchivedDataWithRootObject)
MEDIASERVICES_STUB_FN(MSVArtworkAssetFileExtensions)
MEDIASERVICES_STUB_FN(MSVAuditTokenForCurrentProcess)
MEDIASERVICES_STUB_FN(MSVBundleIDForAuditToken)
MEDIASERVICES_STUB_FN(MSVBundleIDForTCCIdentity)
MEDIASERVICES_STUB_FN(MSVCopyDeviceUniqueIdentifier)
MEDIASERVICES_STUB_FN(MSVCopyLocalizedModelName)
MEDIASERVICES_STUB_FN(MSVCopySystemBuildVersion)
MEDIASERVICES_STUB_FN(MSVCreateTemporaryFileHandle)
MEDIASERVICES_STUB_FN(MSVCryptoDigestForString)
MEDIASERVICES_STUB_FN(MSVCurrentProcessIsNonUIPlaybackService)
MEDIASERVICES_STUB_FN(MSVDeviceHasCellularBaseband)
MEDIASERVICES_STUB_FN(MSVDeviceIsAppleTV)
MEDIASERVICES_STUB_FN(MSVDeviceIsAudioAccessory)
MEDIASERVICES_STUB_FN(MSVDeviceIsHomePod)
MEDIASERVICES_STUB_FN(MSVDeviceIsHomePodMini)
MEDIASERVICES_STUB_FN(MSVDeviceIsInternalCarry)
MEDIASERVICES_STUB_FN(MSVDeviceIsMac)
MEDIASERVICES_STUB_FN(MSVDeviceIsROSDevice)
MEDIASERVICES_STUB_FN(MSVDeviceIsWatch)
MEDIASERVICES_STUB_FN(MSVDeviceIsiPad)
MEDIASERVICES_STUB_FN(MSVDeviceIsiPhone)
MEDIASERVICES_STUB_FN(MSVDeviceIsiPod)
MEDIASERVICES_STUB_FN(MSVDeviceOSHasInternalDiagnostics)
MEDIASERVICES_STUB_FN(MSVDeviceOSIsInternalInstall)
MEDIASERVICES_STUB_FN(MSVDeviceSupportsDelegatedIdentities)
MEDIASERVICES_STUB_FN(MSVDeviceSupportsEnhancedMusic)
MEDIASERVICES_STUB_FN(MSVDeviceSupportsExtendedColorDisplay)
MEDIASERVICES_STUB_FN(MSVDeviceSupportsLosslessMusic)
MEDIASERVICES_STUB_FN(MSVDeviceSupportsMediaDownloads)
MEDIASERVICES_STUB_FN(MSVDeviceSupportsMultiChannelMusic)
MEDIASERVICES_STUB_FN(MSVDeviceSupportsMultipleLibraries)
MEDIASERVICES_STUB_FN(MSVDeviceSupportsSideLoadedMediaContent)
MEDIASERVICES_STUB_FN(MSVDeviceSupportsVocalAttenuation)
MEDIASERVICES_STUB_FN(MSVEnableDirStatsForDirectory)
MEDIASERVICES_STUB_FN(MSVGetCurrentThreadPriority)
MEDIASERVICES_STUB_FN(MSVGetDeviceHardwarePlatform)
MEDIASERVICES_STUB_FN(MSVGetDeviceProductType)
MEDIASERVICES_STUB_FN(MSVGetDiskUsageForPath)
MEDIASERVICES_STUB_FN(MSVGetKernelBootTime)
MEDIASERVICES_STUB_FN(MSVGetMaximumScreenScale)
MEDIASERVICES_STUB_FN(MSVGetMaximumScreenSize)
MEDIASERVICES_STUB_FN(MSVGetProcessLaunchTime)
MEDIASERVICES_STUB_FN(MSVGzipCompressData)
MEDIASERVICES_STUB_FN(MSVGzipCompressFile)
MEDIASERVICES_STUB_FN(MSVGzipDecompressData)
MEDIASERVICES_STUB_FN(MSVGzipDecompressFile)
MEDIASERVICES_STUB_FN(MSVHasherCreate)
MEDIASERVICES_STUB_FN(MSVHasherDigestDataBlocksFromURL)
MEDIASERVICES_STUB_FN(MSVHasherSharedSeed)
MEDIASERVICES_STUB_FN(MSVHomeSharingCacheDirectory)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesAddImageToDestination)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesAddJPEGToDestination)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesAddSourceImageToDestination)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesAddSourceImageToJPEGDestination)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesCopyUTTypeForImage)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesCopyUTTypeForImageFormat)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesCreateDataImageDestination)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesCreateFileImageDestination)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesCreateImageFromSource)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesCreateImageSource)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesImageFormatSupportsTransparency)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesMakeBoundingBoxSize)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesResizeSourceImageToDestination)
MEDIASERVICES_STUB_FN(MSVImageUtilitiesResizeSourceImageToJPEGDestination)
MEDIASERVICES_STUB_FN(MSVKeychainCopyKeychainValue)
MEDIASERVICES_STUB_FN(MSVKeychainSetKeychainValue)
MEDIASERVICES_STUB_FN(MSVLaunchApplication)
MEDIASERVICES_STUB_FN(MSVLaunchApplicationWithOptions)
MEDIASERVICES_STUB_FN(MSVLogAddStateHandler)
MEDIASERVICES_STUB_FN(MSVLogDateFormatter)
MEDIASERVICES_STUB_FN(MSVLogRemoveStateHandler)
MEDIASERVICES_STUB_FN(MSVMediaAssetFileExtensions)
MEDIASERVICES_STUB_FN(MSVMediaLoggingDirectory)
MEDIASERVICES_STUB_FN(MSVMobileHomeDirectory)
MEDIASERVICES_STUB_FN(MSVNanoIDCreate)
MEDIASERVICES_STUB_FN(MSVNanoIDCreateEightChar)
MEDIASERVICES_STUB_FN(MSVNanoIDCreateFourChar)
MEDIASERVICES_STUB_FN(MSVNanoIDCreateTaggedPointer)
MEDIASERVICES_STUB_FN(MSVNanoIDCreateWithCharacters)
MEDIASERVICES_STUB_FN(MSVNanoIDCreateWithRandomSource)
MEDIASERVICES_STUB_FN(MSVOfflineHLSFileExtensions)
MEDIASERVICES_STUB_FN(MSVProcessCopyMediaFrameworksDescriptions)
MEDIASERVICES_STUB_FN(MSVProcessCopyUUID)
MEDIASERVICES_STUB_FN(MSVProcessHasInjectedFrameworks)
MEDIASERVICES_STUB_FN(MSVProcessIsDebugging)
MEDIASERVICES_STUB_FN(MSVProcessIsUsingRoots)
MEDIASERVICES_STUB_FN(MSVProcessLinkMediaFrameworks)
MEDIASERVICES_STUB_FN(MSVPropertyListDataClasses)
MEDIASERVICES_STUB_FN(MSVReplacementRangeForRanges)
MEDIASERVICES_STUB_FN(MSVSignedIntersectionRange)
MEDIASERVICES_STUB_FN(MSVSignedRangeFromString)
MEDIASERVICES_STUB_FN(MSVSignedSubtractedRange)
MEDIASERVICES_STUB_FN(MSVSignedUnionRange)
MEDIASERVICES_STUB_FN(MSVSystemRootDirectory)
MEDIASERVICES_STUB_FN(MSVTCCIdentityForAuditToken)
MEDIASERVICES_STUB_FN(MSVTCCIdentityForBundleID)
MEDIASERVICES_STUB_FN(MSVTCCIdentityForCurrentProcess)
MEDIASERVICES_STUB_FN(MSVTimelineChartPrefix)
MEDIASERVICES_STUB_FN(MSVUnarchivedObjectOfClass)
MEDIASERVICES_STUB_FN(MSVUnarchivedObjectOfClasses)
MEDIASERVICES_STUB_FN(MSVWeakLinkClass)
MEDIASERVICES_STUB_FN(MSVWeakLinkStringConstant)
MEDIASERVICES_STUB_FN(MSVWeakLinkSymbol)
MEDIASERVICES_STUB_FN(MSVWithCStringArray)
MEDIASERVICES_STUB_FN(NSStringFromMSVErrorCode)
MEDIASERVICES_STUB_FN(NSStringFromMSVHasherErrorCode)
MEDIASERVICES_STUB_FN(NSStringFromMSVSQLDatabaseErrorCode)
MEDIASERVICES_STUB_FN(NSStringFromMSVSignedRange)
MEDIASERVICES_STUB_FN(__MSVNanoIDSetTestingArc4StateSeed)
MEDIASERVICES_STUB_FN(msv_dispatch_async_on_queue)
MEDIASERVICES_STUB_FN(msv_dispatch_async_on_queue_with_qos)
MEDIASERVICES_STUB_FN(msv_dispatch_on_main_queue)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_bool)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_double)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_float)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_int)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_int32)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_int64)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_object)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_on_main_queue)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_on_queue)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_uint)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_uint32)
MEDIASERVICES_STUB_FN(msv_dispatch_sync_uint64)
#undef MEDIASERVICES_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
MEDIASERVICES_EXPORT const void *MSVBackgroundTaskInvalid = NULL;
MEDIASERVICES_EXPORT const unsigned char MSVHashZero[32] = {0}; // may be a struct
MEDIASERVICES_EXPORT const void *MSVHasherSeedZero = NULL;
MEDIASERVICES_EXPORT const void *MSVImageUtilitiesDefaultImageCompressionQuality = NULL;
MEDIASERVICES_EXPORT const void *MSVNanoIDDefaultSize = NULL;
MEDIASERVICES_EXPORT const void *MSVNanoIDTaggedPointerSize = NULL;
MEDIASERVICES_EXPORT const unsigned char MSVSignedRangeNotFound[32] = {0}; // may be a struct
MEDIASERVICES_EXPORT const unsigned char MSVSignedRangeZero[32] = {0}; // may be a struct

static inline void MediaServicesForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define MEDIASERVICES_FWD_CLASS(Cls) \
	MEDIASERVICES_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MediaServicesForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MediaServicesForwardInvocation(self, inv); } \
	@end

MEDIASERVICES_FWD_CLASS(MSVABTestGenerator)
MEDIASERVICES_FWD_CLASS(MSVARC4RandomSource)
MEDIASERVICES_FWD_CLASS(MSVArtworkColorAnalysis)
MEDIASERVICES_FWD_CLASS(MSVArtworkColorAnalyzer)
MEDIASERVICES_FWD_CLASS(MSVArtworkService)
MEDIASERVICES_FWD_CLASS(MSVArtworkServiceRequest)
MEDIASERVICES_FWD_CLASS(MSVArtworkServiceResizeRequestDestination)
MEDIASERVICES_FWD_CLASS(MSVAutoBugCapture)
MEDIASERVICES_FWD_CLASS(MSVBackgroundTaskProvider)
MEDIASERVICES_FWD_CLASS(MSVBidirectionalDictionary)
MEDIASERVICES_FWD_CLASS(MSVBlockGuard)
MEDIASERVICES_FWD_CLASS(MSVBloomFilter)
MEDIASERVICES_FWD_CLASS(MSVCallback)
MEDIASERVICES_FWD_CLASS(MSVDistributedNotificationObserver)
MEDIASERVICES_FWD_CLASS(MSVEntitlementUtilities)
MEDIASERVICES_FWD_CLASS(MSVExtendableBackgroundTaskProvider)
MEDIASERVICES_FWD_CLASS(MSVFileBufferedPipe)
MEDIASERVICES_FWD_CLASS(MSVFinally)
MEDIASERVICES_FWD_CLASS(MSVFrameworkDescription)
MEDIASERVICES_FWD_CLASS(MSVLRUDictionary)
MEDIASERVICES_FWD_CLASS(MSVLyricsAudioAttributes)
MEDIASERVICES_FWD_CLASS(MSVLyricsSongInfo)
MEDIASERVICES_FWD_CLASS(MSVLyricsTTMLParser)
MEDIASERVICES_FWD_CLASS(MSVLyricsXMLElement)
MEDIASERVICES_FWD_CLASS(MSVMarkdownTable)
MEDIASERVICES_FWD_CLASS(MSVMessageParser)
MEDIASERVICES_FWD_CLASS(MSVMultiCallback)
MEDIASERVICES_FWD_CLASS(MSVPair)
MEDIASERVICES_FWD_CLASS(MSVPersistentTimer)
MEDIASERVICES_FWD_CLASS(MSVPropertyListEncoder)
MEDIASERVICES_FWD_CLASS(MSVQRConnection)
MEDIASERVICES_FWD_CLASS(MSVQRConnectionMessageCoder)
MEDIASERVICES_FWD_CLASS(MSVRandomDistribution)
MEDIASERVICES_FWD_CLASS(MSVSQLDatabase)
MEDIASERVICES_FWD_CLASS(MSVSQLDatabaseTransaction)
MEDIASERVICES_FWD_CLASS(MSVSQLStatement)
MEDIASERVICES_FWD_CLASS(MSVSectionedCollection)
MEDIASERVICES_FWD_CLASS(MSVSegmentedCodingPackage)
MEDIASERVICES_FWD_CLASS(MSVSonicAssertion)
MEDIASERVICES_FWD_CLASS(MSVSonicBackgroundTaskProvider)
MEDIASERVICES_FWD_CLASS(MSVStreamReader)
MEDIASERVICES_FWD_CLASS(MSVStreamWriter)
MEDIASERVICES_FWD_CLASS(MSVSystemDialog)
MEDIASERVICES_FWD_CLASS(MSVSystemDialogOptions)
MEDIASERVICES_FWD_CLASS(MSVSystemDialogResponse)
MEDIASERVICES_FWD_CLASS(MSVSystemDialogTextField)
MEDIASERVICES_FWD_CLASS(MSVTaskAssertion)
MEDIASERVICES_FWD_CLASS(MSVTimer)
MEDIASERVICES_FWD_CLASS(MSVTrialExperiment)
MEDIASERVICES_FWD_CLASS(MSVVariableIntervalTimer)
MEDIASERVICES_FWD_CLASS(MSVWatchdog)
MEDIASERVICES_FWD_CLASS(MSVXPCTransaction)
MEDIASERVICES_FWD_CLASS(MSVArtworkServiceColorAnalysisRequest)
MEDIASERVICES_FWD_CLASS(MSVArtworkServiceConversionRequest)
MEDIASERVICES_FWD_CLASS(MSVArtworkServiceOperation)
MEDIASERVICES_FWD_CLASS(MSVArtworkServiceResizeRequest)
MEDIASERVICES_FWD_CLASS(MSVAsyncOperation)
MEDIASERVICES_FWD_CLASS(MSVDefaultDictionary)
MEDIASERVICES_FWD_CLASS(MSVLyricsAgent)
MEDIASERVICES_FWD_CLASS(MSVLyricsElement)
MEDIASERVICES_FWD_CLASS(MSVLyricsSongWriter)
MEDIASERVICES_FWD_CLASS(MSVLyricsTranslation)
MEDIASERVICES_FWD_CLASS(MSVLyricsTransliteration)
MEDIASERVICES_FWD_CLASS(MSVMutableArtworkColorAnalysis)
MEDIASERVICES_FWD_CLASS(MSVMutableBidirectionalDictionary)
MEDIASERVICES_FWD_CLASS(MSVMutableSectionedCollection)
MEDIASERVICES_FWD_CLASS(MSVOPACKDecoder)
MEDIASERVICES_FWD_CLASS(MSVOPACKEncoder)
MEDIASERVICES_FWD_CLASS(MSVSQLRowEnumerator)
MEDIASERVICES_FWD_CLASS(MSVSegmentedDecoder)
MEDIASERVICES_FWD_CLASS(MSVSegmentedEncoder)
// -[NSProxy methodSignatureForSelector:] raises. NSProxy also asks for the signatures of NSObject methods that return BOOL.
MEDIASERVICES_EXPORT @implementation MSVWeakProxy
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s {
	NSMethodSignature *sig = [super methodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}
+ (void)forwardInvocation:(NSInvocation *)inv { MediaServicesForwardInvocation(self, inv); }
- (NSMethodSignature *)methodSignatureForSelector:(SEL)s {
	NSMethodSignature *sig = [NSObject instanceMethodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}
- (void)forwardInvocation:(NSInvocation *)inv { MediaServicesForwardInvocation(self, inv); }
@end
MEDIASERVICES_FWD_CLASS(MSVXPCConnection)
MEDIASERVICES_FWD_CLASS(MSVXPCListener)
MEDIASERVICES_FWD_CLASS(MSVArtworkServiceColorAnalysisOperation)
MEDIASERVICES_FWD_CLASS(MSVAsyncBlockOperation)
MEDIASERVICES_FWD_CLASS(MSVLyricsSection)
MEDIASERVICES_FWD_CLASS(MSVLyricsTextElement)
MEDIASERVICES_FWD_CLASS(MSVLyricsLine)
MEDIASERVICES_FWD_CLASS(MSVLyricsWord)
MEDIASERVICES_FWD_CLASS(MSVLyricsTranslationText)
MEDIASERVICES_FWD_CLASS(MSVLyricsTransliterationText)

#undef MEDIASERVICES_FWD_CLASS
