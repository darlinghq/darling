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
