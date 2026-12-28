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

// The instance variables live in this object, reached through the one instance variable the class has on
// macOS: the 32-bit Objective-C ABI does not allow them in the @implementation, and an application's
// subclass expects the instance size of macOS.
@interface _AVAssetReaderState : NSObject {
@public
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
@end
@implementation _AVAssetReaderState
@end

#define STATE(self_) ((_AVAssetReaderState *)(self_)->_priv)

@implementation AVAssetReader

+ (instancetype)assetReaderWithAsset:(AVAsset *)asset error:(NSError **)outError
{
	return [[[self alloc] initWithAsset:asset error:outError] autorelease];
}

- (instancetype)initWithAsset:(AVAsset *)asset error:(NSError **)outError
{
	self = [super init];
	if (self == nil)
		return nil;
	_priv = [[_AVAssetReaderState alloc] init];
	BOOL url = [asset isKindOfClass:[AVURLAsset class]] && [[(AVURLAsset *)asset URL] isFileURL];
	if (!url && ![asset isKindOfClass:[AVComposition class]]) {
		if (outError != NULL)
			*outError = [NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11838 userInfo:@{
				NSLocalizedDescriptionKey: @"AVAssetReader reads local files, and compositions of one local file, only" }];
		[self release];
		return nil;
	}
	STATE(self)->_asset = [asset retain];
	STATE(self)->_outputs = [[NSMutableArray alloc] init];
	STATE(self)->_queues = [[NSMutableDictionary alloc] init];
	STATE(self)->_ended = [[NSMutableSet alloc] init];
	STATE(self)->_bindings = [[NSMutableDictionary alloc] init];
	STATE(self)->_range = kCMTimeRangeInvalid;
	pthread_mutex_init(&STATE(self)->_lock, NULL);
	return self;
}

- (void)dealloc
{
	for (AVAssetReaderOutput *output in STATE(self)->_outputs)
		[output _setReader:nil];
	if (STATE(self)->_media != NULL)
		AVPEMediaClose(STATE(self)->_media);
	[STATE(self)->_asset release];
	[STATE(self)->_error release];
	[STATE(self)->_outputs release];
	[STATE(self)->_queues release];
	[STATE(self)->_ended release];
	[STATE(self)->_url release];
	[STATE(self)->_bindings release];
	pthread_mutex_destroy(&STATE(self)->_lock);
	[_priv release];
	[super dealloc];
}

- (AVAsset *)asset { return STATE(self)->_asset; }

- (AVAssetReaderStatus)status
{
	pthread_mutex_lock(&STATE(self)->_lock);
	AVAssetReaderStatus status = STATE(self)->_status;
	pthread_mutex_unlock(&STATE(self)->_lock);
	return status;
}

- (NSError *)error
{
	pthread_mutex_lock(&STATE(self)->_lock);
	NSError *error = [[STATE(self)->_error retain] autorelease];
	pthread_mutex_unlock(&STATE(self)->_lock);
	return error;
}

- (NSArray *)outputs { return [[STATE(self)->_outputs copy] autorelease]; }
- (CMTimeRange)timeRange { return STATE(self)->_range; }
- (void)setTimeRange:(CMTimeRange)range { STATE(self)->_range = range; }

- (BOOL)canAddOutput:(AVAssetReaderOutput *)output
{
	return [self status] == AVAssetReaderStatusUnknown && [output isKindOfClass:[AVAssetReaderTrackOutput class]] &&
		[[(AVAssetReaderTrackOutput *)output track] asset] == STATE(self)->_asset;
}

- (void)addOutput:(AVAssetReaderOutput *)output
{
	if (![self canAddOutput:output])
		[NSException raise:NSInvalidArgumentException format:@"The output cannot be added to this reader"];
	[STATE(self)->_outputs addObject:output];
	[output _setReader:self];
}

- (BOOL)startReading
{
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_status != AVAssetReaderStatusUnknown) {
		pthread_mutex_unlock(&STATE(self)->_lock);
		return NO;
	}
	BOOL ok = [self _resolveOutputs];
	if (ok)
		STATE(self)->_media = AVPEMediaOpen([[STATE(self)->_url path] fileSystemRepresentation]);
	ok = ok && STATE(self)->_media != NULL;
	for (AVAssetReaderOutput *output in STATE(self)->_outputs) {
		BOOL found = NO;
		for (int i = 0; ok && i < AVPEMediaTrackCount(STATE(self)->_media); i++)
			found |= AVPEMediaTrack(STATE(self)->_media, i)->trackID == [self _fileTrackIDForOutput:output];
		ok &= found;
	}
	if (ok) {
		STATE(self)->_status = AVAssetReaderStatusReading;
	} else {
		STATE(self)->_status = AVAssetReaderStatusFailed;
		STATE(self)->_error = [[NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11800 userInfo:@{
			NSLocalizedDescriptionKey: @"The media could not be opened for reading" }] retain];
	}
	pthread_mutex_unlock(&STATE(self)->_lock);
	return ok;
}

// A file asset is read as it is. A track of a composition is read from the one file that all its tracks use, when each
// has one segment that is not empty: its source track, the time range in the file, and the shift to the composition's time.
- (BOOL)_resolveOutputs
{
	if ([STATE(self)->_asset isKindOfClass:[AVURLAsset class]]) {
		STATE(self)->_url = [[(AVURLAsset *)STATE(self)->_asset URL] retain];
		for (AVAssetReaderOutput *output in STATE(self)->_outputs) {
			AVARBinding *binding = [[[AVARBinding alloc] init] autorelease];
			binding->trackID = [output _trackID];
			binding->shift = kCMTimeZero;
			binding->source = kCMTimeRangeInvalid;
			STATE(self)->_bindings[[NSValue valueWithPointer:output]] = binding;
		}
		return YES;
	}
	for (AVAssetReaderOutput *output in STATE(self)->_outputs) {
		AVCompositionTrackSegment *segment = nil;
		for (AVCompositionTrackSegment *candidate in [(AVCompositionTrack *)[(AVAssetReaderTrackOutput *)output track] segments]) {
			if ([candidate isEmpty])
				continue;
			if (segment != nil)
				return NO; // more than one piece
			segment = candidate;
		}
		if (segment == nil || (STATE(self)->_url != nil && ![STATE(self)->_url isEqual:[segment sourceURL]]))
			return NO;
		STATE(self)->_url = [[segment sourceURL] retain];
		CMTimeMapping mapping = [segment timeMapping];
		AVARBinding *binding = [[[AVARBinding alloc] init] autorelease];
		binding->trackID = [segment sourceTrackID];
		binding->shift = CMTimeSubtract(mapping.target.start, mapping.source.start);
		binding->source = mapping.source;
		STATE(self)->_bindings[[NSValue valueWithPointer:output]] = binding;
	}
	return STATE(self)->_url != nil;
}

- (CMPersistentTrackID)_fileTrackIDForOutput:(AVAssetReaderOutput *)output
{
	return ((AVARBinding *)STATE(self)->_bindings[[NSValue valueWithPointer:output]])->trackID;
}

- (CMTime)_timeShiftForOutput:(AVAssetReaderOutput *)output
{
	return ((AVARBinding *)STATE(self)->_bindings[[NSValue valueWithPointer:output]])->shift;
}

- (CMTimeRange)_sourceRangeForOutput:(AVAssetReaderOutput *)output
{
	return ((AVARBinding *)STATE(self)->_bindings[[NSValue valueWithPointer:output]])->source;
}

- (void)cancelReading
{
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_status == AVAssetReaderStatusReading || STATE(self)->_status == AVAssetReaderStatusUnknown)
		STATE(self)->_status = AVAssetReaderStatusCancelled;
	pthread_mutex_unlock(&STATE(self)->_lock);
}

- (void)_failWithMessage:(NSString *)message
{
	pthread_mutex_lock(&STATE(self)->_lock);
	if (STATE(self)->_status == AVAssetReaderStatusReading) {
		STATE(self)->_status = AVAssetReaderStatusFailed;
		STATE(self)->_error = [[NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11800 userInfo:@{
			NSLocalizedDescriptionKey: message }] retain];
	}
	pthread_mutex_unlock(&STATE(self)->_lock);
}

- (void)_outputDidFinish:(AVAssetReaderOutput *)output
{
	pthread_mutex_lock(&STATE(self)->_lock);
	[STATE(self)->_ended addObject:[NSValue valueWithPointer:output]];
	if (STATE(self)->_status == AVAssetReaderStatusReading && [STATE(self)->_ended count] == [STATE(self)->_outputs count])
		STATE(self)->_status = AVAssetReaderStatusCompleted;
	pthread_mutex_unlock(&STATE(self)->_lock);
}

// The track info of the output's track; _lock is held and the media open.
- (const AVPETrackInfo *)_infoForOutput:(AVAssetReaderOutput *)output
{
	for (int i = 0; i < AVPEMediaTrackCount(STATE(self)->_media); i++)
		if (AVPEMediaTrack(STATE(self)->_media, i)->trackID == [self _fileTrackIDForOutput:output])
			return AVPEMediaTrack(STATE(self)->_media, i);
	return NULL;
}

- (CFTypeRef)_copyFormatDescriptionForOutput:(AVAssetReaderOutput *)output
{
	pthread_mutex_lock(&STATE(self)->_lock);
	CFTypeRef description = NULL;
	for (int i = 0; STATE(self)->_media != NULL && i < AVPEMediaTrackCount(STATE(self)->_media); i++)
		if (AVPEMediaTrack(STATE(self)->_media, i)->trackID == [self _fileTrackIDForOutput:output])
			description = AVPEMediaCopyFormatDescription(STATE(self)->_media, i);
	pthread_mutex_unlock(&STATE(self)->_lock);
	return description;
}

- (int)_readPacket:(AVPEPacket *)out forOutput:(AVAssetReaderOutput *)output
{
	pthread_mutex_lock(&STATE(self)->_lock);
	int result = -1;
	const AVPETrackInfo *info = STATE(self)->_status == AVAssetReaderStatusReading ? [self _infoForOutput:output] : NULL;
	NSNumber *key = info ? @(info->streamIndex) : nil;
	while (info != NULL && STATE(self)->_status == AVAssetReaderStatusReading) {
		NSMutableArray *own = STATE(self)->_queues[key];
		if ([own count] > 0) {
			AVARPacket *first = [own objectAtIndex:0];
			*out = first->packet;
			first->packet.data = NULL; // the caller owns the data now
			[own removeObjectAtIndex:0];
			result = 1;
			break;
		}
		if (STATE(self)->_eof) {
			result = 0;
			break;
		}
		AVPEPacket packet;
		if (!AVPEMediaReadPacket(STATE(self)->_media, &packet)) {
			STATE(self)->_eof = YES;
			if (AVPEMediaEndedEarly(STATE(self)->_media)) {
				STATE(self)->_status = AVAssetReaderStatusFailed;
				STATE(self)->_error = [[NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11880 userInfo:@{
					NSLocalizedDescriptionKey: @"The file ends before the last of its samples" }] retain];
			}
			continue;
		}
		BOOL wanted = NO;
		for (AVAssetReaderOutput *o in STATE(self)->_outputs)
			for (int i = 0; i < AVPEMediaTrackCount(STATE(self)->_media); i++)
				wanted |= AVPEMediaTrack(STATE(self)->_media, i)->trackID == [self _fileTrackIDForOutput:o] && AVPEMediaTrack(STATE(self)->_media, i)->streamIndex == packet.streamIndex;
		if (!wanted) {
			free(packet.data);
			continue;
		}
		AVARPacket *held = [[[AVARPacket alloc] init] autorelease];
		held->packet = packet;
		NSNumber *streamKey = @(packet.streamIndex);
		NSMutableArray *queue = STATE(self)->_queues[streamKey];
		if (queue == nil)
			STATE(self)->_queues[streamKey] = queue = [NSMutableArray array];
		[queue addObject:held];
	}
	pthread_mutex_unlock(&STATE(self)->_lock);
	return result;
}

@end
