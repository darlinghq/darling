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

#import "AVAssetReaderPrivate.h"
#import <AVFoundation/AVURLAsset.h>
#import <AVFoundation/AVAssetTrack.h>
#include <pthread.h>
#include <stdlib.h>

// A packet waiting for the output of its track.
@interface AVARPacket : NSObject {
@public
	AVPEPacket packet;
}
@end

@implementation AVARPacket
- (void)dealloc
{
	free(packet.data);
	[super dealloc];
}
@end

@implementation AVAssetReader {
	AVAsset *_asset;
	pthread_mutex_t _lock; // serializes the demuxer and the queues
	AVAssetReaderStatus _status;
	NSError *_error;
	NSMutableArray *_outputs;
	CMTimeRange _range;
	AVPEMedia *_media;
	NSMutableDictionary *_queues; // stream index -> NSMutableArray of AVARPacket
	NSMutableSet *_ended;
	BOOL _eof;
}

+ (instancetype)assetReaderWithAsset:(AVAsset *)asset error:(NSError **)outError
{
	return [[[self alloc] initWithAsset:asset error:outError] autorelease];
}

- (instancetype)initWithAsset:(AVAsset *)asset error:(NSError **)outError
{
	self = [super init];
	if (self == nil)
		return nil;
	if (![asset isKindOfClass:[AVURLAsset class]] || ![[(AVURLAsset *)asset URL] isFileURL]) {
		if (outError != NULL)
			*outError = [NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11838 userInfo:@{
				NSLocalizedDescriptionKey: @"AVAssetReader reads local files only" }];
		[self release];
		return nil;
	}
	_asset = [asset retain];
	_outputs = [[NSMutableArray alloc] init];
	_queues = [[NSMutableDictionary alloc] init];
	_ended = [[NSMutableSet alloc] init];
	_range = kCMTimeRangeInvalid;
	pthread_mutex_init(&_lock, NULL);
	return self;
}

- (void)dealloc
{
	for (AVAssetReaderOutput *output in _outputs)
		[output _setReader:nil];
	if (_media != NULL)
		AVPEMediaClose(_media);
	[_asset release];
	[_error release];
	[_outputs release];
	[_queues release];
	[_ended release];
	pthread_mutex_destroy(&_lock);
	[super dealloc];
}

- (AVAsset *)asset { return _asset; }

- (AVAssetReaderStatus)status
{
	pthread_mutex_lock(&_lock);
	AVAssetReaderStatus status = _status;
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

- (NSArray *)outputs { return [[_outputs copy] autorelease]; }
- (CMTimeRange)timeRange { return _range; }
- (void)setTimeRange:(CMTimeRange)range { _range = range; }

- (BOOL)canAddOutput:(AVAssetReaderOutput *)output
{
	return [self status] == AVAssetReaderStatusUnknown && [output isKindOfClass:[AVAssetReaderTrackOutput class]] &&
		[[(AVAssetReaderTrackOutput *)output track] asset] == _asset;
}

- (void)addOutput:(AVAssetReaderOutput *)output
{
	if (![self canAddOutput:output])
		[NSException raise:NSInvalidArgumentException format:@"The output cannot be added to this reader"];
	[_outputs addObject:output];
	[output _setReader:self];
}

- (BOOL)startReading
{
	pthread_mutex_lock(&_lock);
	if (_status != AVAssetReaderStatusUnknown) {
		pthread_mutex_unlock(&_lock);
		return NO;
	}
	_media = AVPEMediaOpen([[[(AVURLAsset *)_asset URL] path] fileSystemRepresentation]);
	BOOL ok = _media != NULL;
	for (AVAssetReaderOutput *output in _outputs) {
		BOOL found = NO;
		for (int i = 0; ok && i < AVPEMediaTrackCount(_media); i++)
			found |= AVPEMediaTrack(_media, i)->trackID == [output _trackID];
		ok &= found;
	}
	if (ok) {
		_status = AVAssetReaderStatusReading;
	} else {
		_status = AVAssetReaderStatusFailed;
		_error = [[NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11800 userInfo:@{
			NSLocalizedDescriptionKey: @"The media could not be opened for reading" }] retain];
	}
	pthread_mutex_unlock(&_lock);
	return ok;
}

- (void)cancelReading
{
	pthread_mutex_lock(&_lock);
	if (_status == AVAssetReaderStatusReading || _status == AVAssetReaderStatusUnknown)
		_status = AVAssetReaderStatusCancelled;
	pthread_mutex_unlock(&_lock);
}

- (void)_failWithMessage:(NSString *)message
{
	pthread_mutex_lock(&_lock);
	if (_status == AVAssetReaderStatusReading) {
		_status = AVAssetReaderStatusFailed;
		_error = [[NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11800 userInfo:@{
			NSLocalizedDescriptionKey: message }] retain];
	}
	pthread_mutex_unlock(&_lock);
}

- (void)_outputDidFinish:(AVAssetReaderOutput *)output
{
	pthread_mutex_lock(&_lock);
	[_ended addObject:[NSValue valueWithPointer:output]];
	if (_status == AVAssetReaderStatusReading && [_ended count] == [_outputs count])
		_status = AVAssetReaderStatusCompleted;
	pthread_mutex_unlock(&_lock);
}

// The track info of the output's track; _lock is held and the media open.
- (const AVPETrackInfo *)_infoForOutput:(AVAssetReaderOutput *)output
{
	for (int i = 0; i < AVPEMediaTrackCount(_media); i++)
		if (AVPEMediaTrack(_media, i)->trackID == [output _trackID])
			return AVPEMediaTrack(_media, i);
	return NULL;
}

- (CFTypeRef)_copyFormatDescriptionForOutput:(AVAssetReaderOutput *)output
{
	pthread_mutex_lock(&_lock);
	CFTypeRef description = NULL;
	for (int i = 0; _media != NULL && i < AVPEMediaTrackCount(_media); i++)
		if (AVPEMediaTrack(_media, i)->trackID == [output _trackID])
			description = AVPEMediaCopyFormatDescription(_media, i);
	pthread_mutex_unlock(&_lock);
	return description;
}

- (int)_readPacket:(AVPEPacket *)out forOutput:(AVAssetReaderOutput *)output
{
	pthread_mutex_lock(&_lock);
	int result = -1;
	const AVPETrackInfo *info = _status == AVAssetReaderStatusReading ? [self _infoForOutput:output] : NULL;
	NSNumber *key = info ? @(info->streamIndex) : nil;
	while (info != NULL && _status == AVAssetReaderStatusReading) {
		NSMutableArray *own = _queues[key];
		if ([own count] > 0) {
			AVARPacket *first = [own objectAtIndex:0];
			*out = first->packet;
			first->packet.data = NULL; // the caller owns the data now
			[own removeObjectAtIndex:0];
			result = 1;
			break;
		}
		if (_eof) {
			result = 0;
			break;
		}
		AVPEPacket packet;
		if (!AVPEMediaReadPacket(_media, &packet)) {
			_eof = YES;
			continue;
		}
		BOOL wanted = NO;
		for (AVAssetReaderOutput *o in _outputs)
			for (int i = 0; i < AVPEMediaTrackCount(_media); i++)
				wanted |= AVPEMediaTrack(_media, i)->trackID == [o _trackID] && AVPEMediaTrack(_media, i)->streamIndex == packet.streamIndex;
		if (!wanted) {
			free(packet.data);
			continue;
		}
		AVARPacket *held = [[[AVARPacket alloc] init] autorelease];
		held->packet = packet;
		NSNumber *streamKey = @(packet.streamIndex);
		NSMutableArray *queue = _queues[streamKey];
		if (queue == nil)
			_queues[streamKey] = queue = [NSMutableArray array];
		[queue addObject:held];
	}
	pthread_mutex_unlock(&_lock);
	return result;
}

@end
