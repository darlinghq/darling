// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreData/CoreData.h>
#import <Intents/Intents.h>
#import <QuartzCore/QuartzCore.h>
#import <darling-stub-class.h>
#include <math.h>
#include <objc/runtime.h>
#include <os/log.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

EXPORT NSString *const RCVoiceMemosAppGroupID = @"group.com.apple.VoiceMemos.shared";
EXPORT NSString *const RCVoiceMemosBundleID = @"com.apple.VoiceMemos";
EXPORT NSString *const RCVoiceMemosErrorDomain = @"com.apple.VoiceMemos.ErrorDomain";
EXPORT NSString *const RCSavedRecordingsModelDidFailToCreateDatabaseNotification = @"RCSavedRecordingsModelDidFailToCreateDatabaseNotification";
EXPORT NSString *const RCCloudRecording_EntityName = @"CloudRecording";
EXPORT NSString *const RCAudioFileExtensionM4A = @"m4a";
EXPORT NSString *const RCAudioFileExtensionQT = @"qt";
EXPORT NSString *const RCAudioFileExtensionQTA = @"qta";
EXPORT NSString *const kRCBackgroundContextName = @"background";
EXPORT NSString *const kVMLogCategoryDefault = @"Default";
EXPORT NSString *const kVMLogCategoryPointsOfInterest = @"PointsOfInterest";
EXPORT NSString *const kVMLogCategoryRoute = @"Route";
EXPORT NSString *const kVMLogCategoryService = @"Service";

// GUESS: the texts are the names. On macOS they are others.
EXPORT NSString *const RCRecordingShareMetadataKeyEnhanceEnabled = @"RCRecordingShareMetadataKeyEnhanceEnabled";
EXPORT NSString *const RCRecordingShareMetadataKeyLayerMix = @"RCRecordingShareMetadataKeyLayerMix";
EXPORT NSString *const RCRecordingShareMetadataKeyPlaybackRate = @"RCRecordingShareMetadataKeyPlaybackRate";
EXPORT NSString *const RCRecordingShareMetadataKeySkipSilenceEnabled = @"RCRecordingShareMetadataKeySkipSilenceEnabled";
EXPORT NSString *const RCRecordingShareMetadataKeySpeechIsolatorValue = @"RCRecordingShareMetadataKeySpeechIsolatorValue";

// Stubs: the methods of these classes are not known, so nothing is recorded or played.
DARLING_STUB_CLASS(FragmentConsolidator)
DARLING_STUB_CLASS_OF(PlaybackVoiceMemoIntent, INIntent)
DARLING_STUB_CLASS(RCAnalyticsUtilities)
DARLING_STUB_CLASS(RCAppGroupStorage)
DARLING_STUB_CLASS_OF(RCAssetWriter, AVAssetWriter)
DARLING_STUB_CLASS(RCBuiltinRecordingsFolder)
DARLING_STUB_CLASS(RCCaptureFormat)
DARLING_STUB_CLASS_OF(RCCloudRecording, NSManagedObject)
DARLING_STUB_CLASS(RCCloudSyncAccessManager)
DARLING_STUB_CLASS(RCComposition)
DARLING_STUB_CLASS(RCCompositionFragment)
DARLING_STUB_CLASS(RCManagedConfigurationHelper)
DARLING_STUB_CLASS(RCPersistentContainer)
DARLING_STUB_CLASS(RCQueryManager)
DARLING_STUB_CLASS(RCRegulatoryLogger)
DARLING_STUB_CLASS(RCSavedRecordingsModel)
DARLING_STUB_CLASS(RCSpatialAsset)
DARLING_STUB_CLASS(RCSSavedRecordingService)
DARLING_STUB_CLASS(RCVoiceMemoMetadata)
DARLING_STUB_CLASS(RCWaveform)
DARLING_STUB_CLASS(RCWaveformDataSource)
DARLING_STUB_CLASS(RCWaveformGenerator)
DARLING_STUB_CLASS_OF(RecordVoiceMemoIntent, INIntent)
DARLING_STUB_SUBCLASS(RCCaptureInputWaveformDataSource, RCWaveformDataSource)
DARLING_STUB_SUBCLASS(RCCompositionWaveformDataSource, RCWaveformDataSource)

EXPORT const NSInteger kDefaultFetchBatchSize = 100;
EXPORT const float kDefaultSpeechIsolatorValue = 0.5;

// Marks a text that needs no translation.
EXPORT NSString *RCLocalizationNotNeeded(NSString *text)
{
	return text;
}

// There are no translations here, so the key is the text.
EXPORT NSString *RCLocalizedFrameworkString(NSString *key)
{
	return key;
}

// 1 for 0 dB. 12 dB are a factor of 10. macOS calculates with floats too.
EXPORT double RCNormalizedDecibelValue(float decibels)
{
	return powf(10, decibels / 12);
}

EXPORT CFTimeInterval RCCurrentMediaTime(void)
{
	return CACurrentMediaTime();
}

EXPORT double VMAudioWriteDelay(void)
{
	return 0;
}

static NSURL *fileInContainer(NSString *name)
{
	NSURL *container = [[NSFileManager defaultManager] containerURLForSecurityApplicationGroupIdentifier:RCVoiceMemosAppGroupID];
	return container ? [NSURL fileURLWithPath:[[container path] stringByAppendingPathComponent:name] isDirectory:NO] : nil;
}

EXPORT NSURL *RCRecordingsDirectoryURL(void)
{
	return fileInContainer(@"Recordings");
}

EXPORT NSURL *RCCaptureDirectoryURL(void)
{
	return fileInContainer(@"Recordings/Capture");
}

EXPORT NSURL *RCCloudRecordingsStoreURL(void)
{
	return fileInContainer(@"Recordings/CloudRecordings.db");
}

EXPORT NSError *RCGenericErrorWithUnderlyingError(NSError *underlying)
{
	NSDictionary *info = underlying ? [NSDictionary dictionaryWithObject:underlying forKey:NSUnderlyingErrorKey] : nil;
	return [NSError errorWithDomain:RCVoiceMemosErrorDomain code:-1 userInfo:info];
}

EXPORT NSError *RCGenericError(void)
{
	return RCGenericErrorWithUnderlyingError(nil);
}

// The same log for each call with this category. GUESS: the default log for nil.
EXPORT os_log_t OSLogForCategory(NSString *category)
{
	static NSMutableDictionary *logs;
	if (!category) return OS_LOG_DEFAULT;
	@synchronized ([RCAnalyticsUtilities class]) {
		if (!logs) logs = [[NSMutableDictionary alloc] init];
		id log = [logs objectForKey:category];
		if (!log) {
			log = (id)os_log_create("com.apple.VoiceMemos", [category UTF8String]);
			[logs setObject:log forKey:category];
			[log release];
		}
		return (os_log_t)log;
	}
}

// Runs the block on the queue at this date, or soon if the date is over or nil. Never at once.
EXPORT void RCDispatchNoSoonerThan(NSDate *date, dispatch_queue_t queue, dispatch_block_t block)
{
	NSTimeInterval delay = date ? [date timeIntervalSinceNow] : 0;
	// A date such as distantFuture does not fit into a dispatch_time_t: the block never runs.
	// macOS (x86_64) does not wait for it.
	if (delay > 1e9) dispatch_after(DISPATCH_TIME_FOREVER, queue, block);
	else if (delay > 0) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, delay * NSEC_PER_SEC), queue, block);
	else dispatch_async(queue, block);
}

// Not a class of macOS: calls a block for each change of a key path, as long as the observed object lives.
@interface DarlingRCObserver : NSObject {
	id _object; // not retained: only this object owns the observer, so it lives longer
	NSString *_keyPath;
	dispatch_block_t _block;
}
@end

@implementation DarlingRCObserver

- (instancetype)initWithObject:(id)object keyPath:(NSString *)keyPath block:(dispatch_block_t)block
{
	if (!(self = [super init])) return nil;
	_object = object;
	_keyPath = [keyPath copy];
	_block = [block copy];
	[object addObserver:self forKeyPath:keyPath options:0 context:NULL];
	return self;
}

- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	if (_block) _block();
}

- (void)dealloc
{
	[_object removeObserver:self forKeyPath:_keyPath];
	[_keyPath release];
	[_block release];
	[super dealloc];
}

@end

// The result is only a token: the observed object keeps the observer, and releasing the token stops nothing, as on macOS.
// GUESS: nil for a missing object or key path.
EXPORT id RCObserveChangesToKeyPath(id object, NSString *keyPath, dispatch_block_t block)
{
	if (!object || !keyPath) return nil;
	DarlingRCObserver *observer = [[DarlingRCObserver alloc] initWithObject:object keyPath:keyPath block:block];
	objc_setAssociatedObject(object, observer, observer, OBJC_ASSOCIATION_RETAIN);
	[observer release];
	return [[[NSObject alloc] init] autorelease];
}

// Stub: its arguments are not known, so nothing is observed.
EXPORT id RCObserveChangesToKeyPaths(void)
{
	NSLog(@"VoiceMemos: stub RCObserveChangesToKeyPaths");
	return nil;
}

// Stub: its arguments are not known.
EXPORT id RCCatchTranscriptionDecodingError(void)
{
	NSLog(@"VoiceMemos: stub RCCatchTranscriptionDecodingError");
	return nil;
}

// Stub: its arguments and its result are not known.
EXPORT id RCGetAudioConfiguration(void)
{
	NSLog(@"VoiceMemos: stub RCGetAudioConfiguration");
	return nil;
}

EXPORT BOOL RCDeviceUnlockedSinceBoot(void)
{
	return YES;
}

EXPORT BOOL RCIsBeingUnitTested(void)
{
	return NO;
}

EXPORT BOOL RCIsInternalInstall(void)
{
	return NO;
}

EXPORT BOOL RCOverdubRecordingIsEnabled(void)
{
	return NO;
}

EXPORT BOOL RCSpatialAudioCaptureAvailable(void)
{
	return NO;
}

EXPORT BOOL RCSpatialEffectsAreAvailable(void)
{
	return NO;
}

EXPORT BOOL RCStereoRecordingIsAvailable(void)
{
	return NO;
}

EXPORT BOOL RCTranscribeAllAudioTracks(void)
{
	return NO;
}

// macOS gives YES for these two. Darling has neither spatial audio nor transcriptions.
EXPORT BOOL RCSpatialFeatureFlagIsEnabled(void)
{
	return NO;
}

EXPORT BOOL RCTranscriptionFeatureFlagIsEnabled(void)
{
	return NO;
}
