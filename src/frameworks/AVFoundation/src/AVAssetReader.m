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
#import <AVFoundation/AVComposition.h>
#import <AVFoundation/AVCompositionTrack.h>
#import <AVFoundation/AVCompositionTrackSegment.h>
#import <AVFoundation/AVAssetTrackSegment.h>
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

// Where the samples of one output come from.
@interface AVARBinding : NSObject {
@public
	CMPersistentTrackID trackID;
	CMTime shift;
	CMTimeRange source;
}
@end
@implementation AVARBinding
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
	NSURL *_url; // the file the samples are read from
	NSMutableDictionary *_bindings; // output (as a pointer value) -> AVARBinding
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
	BOOL url = [asset isKindOfClass:[AVURLAsset class]] && [[(AVURLAsset *)asset URL] isFileURL];
	if (!url && ![asset isKindOfClass:[AVComposition class]]) {
		if (outError != NULL)
			*outError = [NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11838 userInfo:@{
				NSLocalizedDescriptionKey: @"AVAssetReader reads local files, and compositions of one local file, only" }];
		[self release];
		return nil;
	}
	_asset = [asset retain];
	_outputs = [[NSMutableArray alloc] init];
	_queues = [[NSMutableDictionary alloc] init];
	_ended = [[NSMutableSet alloc] init];
	_bindings = [[NSMutableDictionary alloc] init];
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
	[_url release];
	[_bindings release];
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
	BOOL ok = [self _resolveOutputs];
	if (ok)
		_media = AVPEMediaOpen([[_url path] fileSystemRepresentation]);
	ok = ok && _media != NULL;
	for (AVAssetReaderOutput *output in _outputs) {
		BOOL found = NO;
		for (int i = 0; ok && i < AVPEMediaTrackCount(_media); i++)
			found |= AVPEMediaTrack(_media, i)->trackID == [self _fileTrackIDForOutput:output];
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

// A file asset is read as it is. A track of a composition is read from the one file that all its tracks use, when each
// has one segment that is not empty: its source track, the time range in the file, and the shift to the composition's time.
- (BOOL)_resolveOutputs
{
	if ([_asset isKindOfClass:[AVURLAsset class]]) {
		_url = [[(AVURLAsset *)_asset URL] retain];
		for (AVAssetReaderOutput *output in _outputs) {
			AVARBinding *binding = [[[AVARBinding alloc] init] autorelease];
			binding->trackID = [output _trackID];
			binding->shift = kCMTimeZero;
			binding->source = kCMTimeRangeInvalid;
			_bindings[[NSValue valueWithPointer:output]] = binding;
		}
		return YES;
	}
	for (AVAssetReaderOutput *output in _outputs) {
		AVCompositionTrackSegment *segment = nil;
		for (AVCompositionTrackSegment *candidate in [(AVCompositionTrack *)[(AVAssetReaderTrackOutput *)output track] segments]) {
			if ([candidate isEmpty])
				continue;
			if (segment != nil)
				return NO; // more than one piece
			segment = candidate;
		}
		if (segment == nil || (_url != nil && ![_url isEqual:[segment sourceURL]]))
			return NO;
		_url = [[segment sourceURL] retain];
		CMTimeMapping mapping = [segment timeMapping];
		AVARBinding *binding = [[[AVARBinding alloc] init] autorelease];
		binding->trackID = [segment sourceTrackID];
		binding->shift = CMTimeSubtract(mapping.target.start, mapping.source.start);
		binding->source = mapping.source;
		_bindings[[NSValue valueWithPointer:output]] = binding;
	}
	return _url != nil;
}

- (CMPersistentTrackID)_fileTrackIDForOutput:(AVAssetReaderOutput *)output
{
	return ((AVARBinding *)_bindings[[NSValue valueWithPointer:output]])->trackID;
}

- (CMTime)_timeShiftForOutput:(AVAssetReaderOutput *)output
{
	return ((AVARBinding *)_bindings[[NSValue valueWithPointer:output]])->shift;
}

- (CMTimeRange)_sourceRangeForOutput:(AVAssetReaderOutput *)output
{
	return ((AVARBinding *)_bindings[[NSValue valueWithPointer:output]])->source;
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
		if (AVPEMediaTrack(_media, i)->trackID == [self _fileTrackIDForOutput:output])
			return AVPEMediaTrack(_media, i);
	return NULL;
}

- (CFTypeRef)_copyFormatDescriptionForOutput:(AVAssetReaderOutput *)output
{
	pthread_mutex_lock(&_lock);
	CFTypeRef description = NULL;
	for (int i = 0; _media != NULL && i < AVPEMediaTrackCount(_media); i++)
		if (AVPEMediaTrack(_media, i)->trackID == [self _fileTrackIDForOutput:output])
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
				wanted |= AVPEMediaTrack(_media, i)->trackID == [self _fileTrackIDForOutput:o] && AVPEMediaTrack(_media, i)->streamIndex == packet.streamIndex;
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
