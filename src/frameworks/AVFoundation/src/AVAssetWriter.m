/*
 This file is part of Darling.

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
#include <Block.h>
#include <pthread.h>
#include <unistd.h>

@implementation AVAssetWriter {
	NSURL *_url;
	AVFileType _fileType;
	pthread_mutex_t _lock;
	AVAssetWriterStatus _status;
	NSError *_error;
	NSMutableArray *_inputs;
	NSArray *_metadata;
	BOOL _optimize;
	CMTime _fragmentInterval;
	AVAWMux *_mux;
	BOOL _headerWritten;
	BOOL _finishing; // finishWriting was called: no input can deliver a first sample any more
	CMTime _start;
	BOOL _sessionStarted;
	NSMutableArray *_waiting; // packets that arrived before every track was known: { input, packet }
}

+ (instancetype)assetWriterWithURL:(NSURL *)outputURL fileType:(AVFileType)outputFileType error:(NSError **)outError
{
	return [[[self alloc] initWithURL:outputURL fileType:outputFileType error:outError] autorelease];
}

- (instancetype)initWithURL:(NSURL *)outputURL fileType:(AVFileType)outputFileType error:(NSError **)outError
{
	self = [super init];
	if (self == nil)
		return nil;
	NSError *error = nil;
	if (![outputURL isFileURL])
		error = AVAWMakeError(AVAWErrorOperationNotSupported, @"The output URL must be a file URL");
	else if (![outputFileType isEqualToString:AVFileTypeMPEG4] && ![outputFileType isEqualToString:AVFileTypeQuickTimeMovie])
		error = AVAWMakeError(AVAWErrorOperationNotSupported, @"Only MPEG-4 and QuickTime movie files can be written");
	else if ([[NSFileManager defaultManager] fileExistsAtPath:[outputURL path]])
		error = AVAWMakeError(AVAWErrorFileAlreadyExists, @"Cannot Save: the file already exists");
	if (error != nil) {
		if (outError != NULL)
			*outError = error;
		[self release];
		return nil;
	}
	_url = [outputURL copy];
	_fileType = [outputFileType copy];
	_inputs = [[NSMutableArray alloc] init];
	_waiting = [[NSMutableArray alloc] init];
	_fragmentInterval = kCMTimeInvalid;
	pthread_mutex_init(&_lock, NULL);
	return self;
}

- (void)dealloc
{
	for (AVAssetWriterInput *input in _inputs)
		[input _setWriter:nil];
	if (_mux != NULL)
		AVAWMuxAbort(_mux);
	[_url release];
	[_fileType release];
	[_error release];
	[_inputs release];
	[_waiting release];
	[_metadata release];
	pthread_mutex_destroy(&_lock);
	[super dealloc];
}

- (NSURL *)outputURL { return _url; }
- (AVFileType)outputFileType { return _fileType; }
- (NSArray *)metadata { return _metadata; }
- (void)setMetadata:(NSArray *)metadata { [_metadata autorelease]; _metadata = [metadata copy]; }
- (BOOL)shouldOptimizeForNetworkUse { return _optimize; }
- (void)setShouldOptimizeForNetworkUse:(BOOL)optimize { _optimize = optimize; }
- (CMTime)movieFragmentInterval { return _fragmentInterval; }
- (void)setMovieFragmentInterval:(CMTime)interval { _fragmentInterval = interval; }

- (AVAssetWriterStatus)status
{
	pthread_mutex_lock(&_lock);
	AVAssetWriterStatus status = _status;
	pthread_mutex_unlock(&_lock);
	return status;
}

- (NSError *)error
{
	pthread_mutex_lock(&_lock);
	NSError *error = [[_error retain] autorelease];
	pthread_mutex_unlock(&_lock);
	return error;
}

- (NSArray *)inputs
{
	pthread_mutex_lock(&_lock);
	NSArray *inputs = [[_inputs copy] autorelease];
	pthread_mutex_unlock(&_lock);
	return inputs;
}

#pragma mark - Setup

- (BOOL)canAddInput:(AVAssetWriterInput *)input
{
	return [self status] == AVAssetWriterStatusUnknown &&
		([[input mediaType] isEqualToString:AVMediaTypeVideo] || [[input mediaType] isEqualToString:AVMediaTypeAudio]);
}

- (void)addInput:(AVAssetWriterInput *)input
{
	if (![self canAddInput:input])
		[NSException raise:NSInvalidArgumentException format:@"The %@ input cannot be added to this writer (status %ld)", [input mediaType], (long)[self status]];
	pthread_mutex_lock(&_lock);
	[_inputs addObject:input];
	pthread_mutex_unlock(&_lock);
	[input _setWriter:self];
}

- (BOOL)startWriting
{
	pthread_mutex_lock(&_lock);
	if (_status != AVAssetWriterStatusUnknown) {
		pthread_mutex_unlock(&_lock);
		return NO;
	}
	char message[256] = "";
	_mux = AVAWMuxCreate([[_url path] fileSystemRepresentation],
		[_fileType isEqualToString:AVFileTypeQuickTimeMovie] ? AVAWMuxMOV : AVAWMuxMP4, message, sizeof(message));
	if (_mux == NULL) {
		_status = AVAssetWriterStatusFailed;
		_error = [AVAWMakeError(AVAWErrorUnknown, [NSString stringWithUTF8String:message]) retain];
		pthread_mutex_unlock(&_lock);
		return NO;
	}
	_status = AVAssetWriterStatusWriting;
	pthread_mutex_unlock(&_lock);
	return YES;
}

- (void)startSessionAtSourceTime:(CMTime)startTime
{
	pthread_mutex_lock(&_lock);
	_start = startTime;
	_sessionStarted = YES;
	pthread_mutex_unlock(&_lock);
}

- (void)endSessionAtSourceTime:(CMTime)endTime
{
	// The end time only trims the last sample's duration in the file; the samples written stay as appended.
}

#pragma mark - Samples from the inputs

- (void)_failWithError:(NSError *)error
{
	pthread_mutex_lock(&_lock);
	if (_status != AVAssetWriterStatusWriting) {
		pthread_mutex_unlock(&_lock);
		return;
	}
	_status = AVAssetWriterStatusFailed;
	_error = [error retain];
	NSArray *inputs = [[_inputs copy] autorelease];
	AVAWMux *mux = _mux;
	_mux = NULL;
	pthread_mutex_unlock(&_lock);
	for (AVAssetWriterInput *input in inputs)
		[input _shutDown];
	if (mux != NULL) {
		AVAWMuxAbort(mux);
		unlink([[_url path] fileSystemRepresentation]);
	}
}

- (void)_input:(AVAssetWriterInput *)input didProduce:(AVAWPacket *)packet format:(AVAWTrackFormat *)format
{
	pthread_mutex_lock(&_lock);
	if (_status == AVAssetWriterStatusWriting) {
		[_waiting addObject:@[ input, packet ]];
		[self _writeLocked];
	}
	pthread_mutex_unlock(&_lock);
}

- (void)_inputDidFinish:(AVAssetWriterInput *)input
{
	pthread_mutex_lock(&_lock);
	if (_status == AVAssetWriterStatusWriting)
		[self _writeLocked];
	pthread_mutex_unlock(&_lock);
}

// Writes the header once every input that will produce data has its format, then the waiting packets.
- (void)_writeLocked
{
	if (!_headerWritten) {
		BOOL any = NO;
		for (AVAssetWriterInput *input in _inputs) {
			if ([input _hasFormat])
				any = YES;
			else if (![input _isFinished] && !_finishing)
				return; // this input may still deliver its first sample
		}
		if (!any)
			return;
		for (AVAssetWriterInput *input in _inputs) {
			AVAWTrackFormat *format = [input _format];
			if (format == nil)
				continue;
			[input _setStream:format.audio
				? AVAWMuxAddAudio(_mux, format.codec, format.sampleRate, format.channels, [format.extradata bytes], [format.extradata length])
				: AVAWMuxAddVideo(_mux, format.codec, format.width, format.height, format.timeScale,
					[format.extradata bytes], [format.extradata length])];
			if ([input _stream] < 0) {
				[self _failLockedWithMessage:@"The file could not declare a track"];
				return;
			}
		}
		if (!AVAWMuxStart(_mux)) {
			[self _failLockedWithMessage:@"The file header could not be written"];
			return;
		}
		_headerWritten = YES;
	}
	NSArray *waiting = [_waiting copy];
	[_waiting removeAllObjects];
	for (NSArray *entry in waiting) {
		AVAssetWriterInput *input = entry[0];
		AVAWPacket *packet = entry[1];
		AVAWTrackFormat *format = [input _format];
		CMTime start = _sessionStarted ? _start : kCMTimeZero;
		int64_t pts = CMTimeConvertScale(CMTimeSubtract(packet.pts, start), format.timeScale, kCMTimeRoundingMethod_Default).value;
		int64_t dts = CMTimeConvertScale(CMTimeSubtract(packet.dts, start), format.timeScale, kCMTimeRoundingMethod_Default).value;
		int64_t duration = CMTIME_IS_VALID(packet.duration)
			? CMTimeConvertScale(packet.duration, format.timeScale, kCMTimeRoundingMethod_Default).value : 0;
		if (!AVAWMuxWrite(_mux, [input _stream], [packet.data bytes], [packet.data length], pts, dts, duration, packet.keyFrame)) {
			[self _failLockedWithMessage:@"A sample could not be written to the file"];
			break;
		}
	}
	[waiting release];
}

// _lock is held.
- (void)_failLockedWithMessage:(NSString *)message
{
	_status = AVAssetWriterStatusFailed;
	_error = [AVAWMakeError(AVAWErrorUnknown, message) retain];
	AVAWMuxAbort(_mux);
	_mux = NULL;
	unlink([[_url path] fileSystemRepresentation]);
}

#pragma mark - Finishing

- (void)finishWritingWithCompletionHandler:(void (^)(void))handler
{
	void (^done)(void) = [handler copy];
	pthread_mutex_lock(&_lock);
	BOOL writing = _status == AVAssetWriterStatusWriting;
	NSArray *inputs = [[_inputs copy] autorelease];
	pthread_mutex_unlock(&_lock);
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		if (writing) {
			for (AVAssetWriterInput *input in inputs)
				[input _drainEncoder];
			pthread_mutex_lock(&_lock);
			if (_status == AVAssetWriterStatusWriting) {
				_finishing = YES;
				[self _writeLocked];
				if (_status == AVAssetWriterStatusWriting) {
					if (!_headerWritten) {
						[self _failLockedWithMessage:@"No samples were appended"];
					} else {
						AVAWMux *mux = _mux;
						_mux = NULL;
						if (AVAWMuxFinish(mux)) {
							_status = AVAssetWriterStatusCompleted;
						} else {
							_status = AVAssetWriterStatusFailed;
							_error = [AVAWMakeError(AVAWErrorUnknown, @"The file could not be finished") retain];
							unlink([[_url path] fileSystemRepresentation]);
						}
					}
				}
			}
			pthread_mutex_unlock(&_lock);
		}
		if (done != NULL) {
			done();
			Block_release(done);
		}
	});
}

- (BOOL)finishWriting
{
	dispatch_semaphore_t finished = dispatch_semaphore_create(0);
	[self finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(finished); }];
	dispatch_semaphore_wait(finished, DISPATCH_TIME_FOREVER);
	dispatch_release(finished);
	return [self status] == AVAssetWriterStatusCompleted;
}

- (void)cancelWriting
{
	pthread_mutex_lock(&_lock);
	if (_status != AVAssetWriterStatusWriting) {
		pthread_mutex_unlock(&_lock);
		return;
	}
	_status = AVAssetWriterStatusCancelled;
	NSArray *inputs = [[_inputs copy] autorelease];
	AVAWMux *mux = _mux;
	_mux = NULL;
	pthread_mutex_unlock(&_lock);
	for (AVAssetWriterInput *input in inputs)
		[input _shutDown];
	if (mux != NULL) {
		AVAWMuxAbort(mux);
		unlink([[_url path] fileSystemRepresentation]);
	}
}

@end
