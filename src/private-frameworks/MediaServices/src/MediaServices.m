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
// -[NSProxy methodSignatureForSelector:] raises, so the instance side does not ask it.
MEDIASERVICES_EXPORT @implementation MSVWeakProxy
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s {
	NSMethodSignature *sig = [super methodSignatureForSelector:s];
	return sig ? sig : DarlingStubMethodSignature(s);
}
+ (void)forwardInvocation:(NSInvocation *)inv { MediaServicesForwardInvocation(self, inv); }
- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { return DarlingStubMethodSignature(s); }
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
