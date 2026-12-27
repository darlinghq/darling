/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Darling Developers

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

#import "AVAssetWriterPrivate.h"
#import "AVPlaybackEngine.h"
#import <AVFoundation/AVAsset.h>
#import <AVFoundation/AVAssetExportSession.h>
#import <AVFoundation/AVAssetExportSessionInternal.h>
#import <AVFoundation/AVAssetReader.h>
#import <AVFoundation/AVAssetReaderTrackOutput.h>
#import <AVFoundation/AVAssetTrack.h>
#import <AVFoundation/AVURLAsset.h>
#import <darling-stub-forwarding.h>
#include <pthread.h>
#include <unistd.h>

@implementation AVAssetExportSession

// AVAssetExportPresetPassthrough is in neither list, as documented.
+ (NSArray<NSString *> *)allExportPresets { return @[]; }
+ (NSArray<NSString *> *)exportPresetsCompatibleWithAsset:(AVAsset *)asset { return @[]; }

+ (instancetype)exportSessionWithAsset:(AVAsset *)asset presetName:(NSString *)presetName
{
	return [[[self alloc] initWithAsset:asset presetName:presetName] autorelease];
}

- (instancetype)initWithAsset:(AVAsset *)asset presetName:(NSString *)presetName
{
	self = [super init];
	if (self == nil)
		return nil;
	if (![presetName isEqualToString:AVAssetExportPresetPassthrough]) {
		[self release];
		return nil;
	}
	_exportSession = [[AVAssetExportSessionInternal alloc] init];
	_exportSession->asset = [asset retain];
	_exportSession->timeRange = CMTimeRangeMake(kCMTimeZero, kCMTimePositiveInfinity);
	pthread_mutex_init(&_exportSession->lock, NULL);
	return self;
}

- (void)dealloc
{
	if (_exportSession != nil) {
		[_exportSession->asset release];
		[_exportSession->outputFileType release];
		[_exportSession->outputURL release];
		[_exportSession->metadata release];
		[_exportSession->audioMix release];
		[_exportSession->videoComposition release];
		[_exportSession->error release];
		pthread_mutex_destroy(&_exportSession->lock);
		[_exportSession release];
	}
	[super dealloc];
}

- (NSString *)presetName { return AVAssetExportPresetPassthrough; }
- (AVAsset *)asset { return _exportSession->asset; }
- (NSArray<AVFileType> *)supportedFileTypes { return @[ AVFileTypeQuickTimeMovie, AVFileTypeMPEG4 ]; } // what AVAssetWriter writes

- (AVAssetExportSessionStatus)status
{
	pthread_mutex_lock(&_exportSession->lock);
	AVAssetExportSessionStatus status = _exportSession->status;
	pthread_mutex_unlock(&_exportSession->lock);
	return status;
}

- (NSError *)error
{
	pthread_mutex_lock(&_exportSession->lock);
	NSError *error = [[_exportSession->error retain] autorelease];
	pthread_mutex_unlock(&_exportSession->lock);
	return error;
}

- (float)progress
{
	pthread_mutex_lock(&_exportSession->lock);
	float progress = _exportSession->progress;
	pthread_mutex_unlock(&_exportSession->lock);
	return progress;
}

#pragma mark - Settings

- (void)_checkNotStarted:(SEL)setter
{
	if ([self status] != AVAssetExportSessionStatusUnknown)
		[NSException raise:NSInternalInconsistencyException
			format:@"*** -[AVAssetExportSession %@] Cannot be changed after an export has started", NSStringFromSelector(setter)];
}

- (AVFileType)outputFileType { return _exportSession->outputFileType; }
- (void)setOutputFileType:(AVFileType)type
{
	[self _checkNotStarted:_cmd];
	[_exportSession->outputFileType autorelease];
	_exportSession->outputFileType = [type copy];
}

- (NSURL *)outputURL { return _exportSession->outputURL; }
- (void)setOutputURL:(NSURL *)url
{
	[self _checkNotStarted:_cmd];
	[_exportSession->outputURL autorelease];
	_exportSession->outputURL = [url copy];
}

- (BOOL)shouldOptimizeForNetworkUse { return _exportSession->optimize; }
- (void)setShouldOptimizeForNetworkUse:(BOOL)optimize { [self _checkNotStarted:_cmd]; _exportSession->optimize = optimize; }
- (CMTimeRange)timeRange { return _exportSession->timeRange; }
- (void)setTimeRange:(CMTimeRange)range { [self _checkNotStarted:_cmd]; _exportSession->timeRange = range; }
- (long long)fileLengthLimit { return _exportSession->fileLengthLimit; }
- (void)setFileLengthLimit:(long long)limit { [self _checkNotStarted:_cmd]; _exportSession->fileLengthLimit = limit; }

- (NSArray *)metadata { return _exportSession->metadata; }
- (void)setMetadata:(NSArray *)metadata
{
	[self _checkNotStarted:_cmd];
	[_exportSession->metadata autorelease];
	_exportSession->metadata = [metadata copy];
}

- (AVAudioMix *)audioMix { return _exportSession->audioMix; }
- (void)setAudioMix:(AVAudioMix *)mix
{
	[self _checkNotStarted:_cmd];
	[_exportSession->audioMix autorelease];
	_exportSession->audioMix = [mix retain];
}

- (AVVideoComposition *)videoComposition { return _exportSession->videoComposition; }
- (void)setVideoComposition:(AVVideoComposition *)composition
{
	[self _checkNotStarted:_cmd];
	[_exportSession->videoComposition autorelease];
	_exportSession->videoComposition = [composition retain];
}

#pragma mark - Exporting

// Whether the export is the whole asset as it is. A cut needs an edit list to stay decodable (it can start between two
// sync samples), which AVAssetWriter does not write; neither does it write metadata.
- (BOOL)_copiesEverything
{
	CMTimeRange range = _exportSession->timeRange;
	return [_exportSession->asset isKindOfClass:[AVURLAsset class]] && CMTimeCompare(range.start, kCMTimeZero) <= 0 &&
		CMTimeCompare(CMTimeRangeGetEnd(range), [_exportSession->asset duration]) >= 0 && _exportSession->fileLengthLimit == 0 &&
		[_exportSession->metadata count] == 0 && _exportSession->audioMix == nil && _exportSession->videoComposition == nil;
}

// Copies the samples of every track into the output file. nil when the file is complete or the export was cancelled.
- (NSError *)_export
{
	if (![self _copiesEverything])
		return AVAWMakeError(AVAWErrorOperationNotSupported, @"Only a whole file, without changes, can be exported");
	NSArray<AVAssetTrack *> *tracks = [_exportSession->asset tracks];
	NSUInteger count = [tracks count];
	if (count == 0)
		return AVAWMakeError(AVAWErrorUnknown, @"The asset has no tracks that can be read");
	// Neither AVAssetTrack nor AVAssetWriter has these yet: the export would lack them without a sign of it.
	AVPEMedia *media = AVPEMediaOpen([[[(AVURLAsset *)_exportSession->asset URL] path] fileSystemRepresentation]);
	BOOL hidden = media != NULL && AVPEMediaHasHiddenContent(media);
	if (media != NULL)
		AVPEMediaClose(media);
	if (hidden)
		return AVAWMakeError(AVAWErrorOperationNotSupported, @"The asset has a rotated video track, or a track that is neither video nor audio");
	NSError *error = nil;
	AVAssetWriter *writer = [AVAssetWriter assetWriterWithURL:_exportSession->outputURL fileType:_exportSession->outputFileType error:&error];
	AVAssetReader *reader = writer ? [AVAssetReader assetReaderWithAsset:_exportSession->asset error:&error] : nil;
	if (reader == nil)
		return error;
	[writer setShouldOptimizeForNetworkUse:_exportSession->optimize];
	for (AVAssetTrack *track in tracks) {
		AVAssetWriterInput *input = [AVAssetWriterInput assetWriterInputWithMediaType:[track mediaType] outputSettings:nil];
		if (![writer canAddInput:input])
			return AVAWMakeError(AVAWErrorOperationNotSupported, @"The asset has a track that is neither video nor audio");
		[writer addInput:input];
		[reader addOutput:[AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track outputSettings:nil]];
	}
	if (![reader startReading])
		return [reader error];
	if (![writer startWriting])
		return [writer error];
	[writer startSessionAtSourceTime:kCMTimeZero];

	// Always the track that is behind, so that neither the reader nor the writer has to queue much of another one.
	double duration = CMTimeGetSeconds([_exportSession->asset duration]);
	NSArray<AVAssetReaderOutput *> *outputs = [reader outputs];
	NSArray<AVAssetWriterInput *> *inputs = [writer inputs];
	double *reached = calloc(count, sizeof(*reached));
	BOOL writing = YES;
	while (writing && [self status] == AVAssetExportSessionStatusExporting) {
		NSUInteger next = 0;
		for (NSUInteger i = 1; i < count; i++)
			if (reached[i] < reached[next])
				next = i;
		if (reached[next] == INFINITY)
			break;
		@autoreleasepool {
			CMSampleBufferRef sample = [outputs[next] copyNextSampleBuffer];
			AVAssetWriterInput *input = inputs[next];
			if (sample == NULL) {
				reached[next] = INFINITY;
				[input markAsFinished];
			} else {
				reached[next] = CMTimeGetSeconds(CMSampleBufferGetDecodeTimeStamp(sample));
				writing = [input appendSampleBuffer:sample];
				CFRelease(sample);
				pthread_mutex_lock(&_exportSession->lock);
				if (duration > 0)
					_exportSession->progress = fmin(fmax(reached[next] / duration, _exportSession->progress), 1);
				pthread_mutex_unlock(&_exportSession->lock);
			}
		}
	}
	free(reached);
	if ([self status] != AVAssetExportSessionStatusExporting || [reader status] == AVAssetReaderStatusFailed) {
		[writer cancelWriting]; // removes the file
		return [reader error];
	}
	return [writer finishWriting] ? nil : [writer error];
}

- (void)exportAsynchronouslyWithCompletionHandler:(void (^)(void))handler
{
	if (_exportSession->outputURL == nil)
		[NSException raise:NSInternalInconsistencyException format:@"*** -[AVAssetExportSession %@] outputURL cannot be nil", NSStringFromSelector(_cmd)];
	if (_exportSession->outputFileType == nil)
		[NSException raise:NSInternalInconsistencyException format:@"*** -[AVAssetExportSession %@] outputFileType cannot be nil", NSStringFromSelector(_cmd)];
	pthread_mutex_lock(&_exportSession->lock);
	BOOL first = _exportSession->status == AVAssetExportSessionStatusUnknown;
	if (first)
		_exportSession->status = AVAssetExportSessionStatusExporting;
	pthread_mutex_unlock(&_exportSession->lock);
	if (!first)
		[NSException raise:NSInternalInconsistencyException format:@"*** -[AVAssetExportSession %@] Cannot be called more than once", NSStringFromSelector(_cmd)];
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		@autoreleasepool {
			NSError *error = [self _export];
			pthread_mutex_lock(&_exportSession->lock);
			BOOL cancelled = _exportSession->status == AVAssetExportSessionStatusCancelled;
			if (!cancelled) {
				_exportSession->status = error ? AVAssetExportSessionStatusFailed : AVAssetExportSessionStatusCompleted;
				_exportSession->error = [error retain];
				if (error == nil)
					_exportSession->progress = 1;
			}
			pthread_mutex_unlock(&_exportSession->lock);
			if (cancelled && error == nil) // cancelled while the file was being finished
				unlink([[_exportSession->outputURL path] fileSystemRepresentation]);
			if (handler != NULL)
				handler();
		}
	});
}

- (void)cancelExport
{
	pthread_mutex_lock(&_exportSession->lock);
	if (_exportSession->status == AVAssetExportSessionStatusUnknown || _exportSession->status == AVAssetExportSessionStatusExporting)
		_exportSession->status = AVAssetExportSessionStatusCancelled;
	pthread_mutex_unlock(&_exportSession->lock);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
