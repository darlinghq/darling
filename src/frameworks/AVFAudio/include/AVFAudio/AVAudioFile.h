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

#ifndef AVFAUDIO_AVAUDIOFILE_H
#define AVFAUDIO_AVAUDIOFILE_H

#import <Foundation/Foundation.h>
#import <AVFAudio/AVAudioFormat.h>
#import <AVFAudio/AVAudioTypes.h>

@class AVAudioPCMBuffer;

NS_ASSUME_NONNULL_BEGIN

// An audio file that is read or written in sequence, through PCM buffers in its processing format.
@interface AVAudioFile : NSObject
{
@private
	NSURL* _url;
	AVAudioFormat* _fileFormat;
	AVAudioFormat* _processingFormat;
	void* _file; // ExtAudioFileRef, NULL once closed
	AVAudioFramePosition _closedLength;
	AVAudioFramePosition _closedPosition;
}

- (nullable instancetype)initForReading:(NSURL*)fileURL error:(NSError**)outError;
- (nullable instancetype)initForReading:(NSURL*)fileURL
	commonFormat:(AVAudioCommonFormat)format
	interleaved:(BOOL)interleaved
	error:(NSError**)outError;
- (nullable instancetype)initForWriting:(NSURL*)fileURL
	settings:(NSDictionary<NSString*, id>*)settings
	error:(NSError**)outError;
- (nullable instancetype)initForWriting:(NSURL*)fileURL
	settings:(NSDictionary<NSString*, id>*)settings
	commonFormat:(AVAudioCommonFormat)format
	interleaved:(BOOL)interleaved
	error:(NSError**)outError;

- (void)close;

- (BOOL)readIntoBuffer:(AVAudioPCMBuffer*)buffer error:(NSError**)outError;
- (BOOL)readIntoBuffer:(AVAudioPCMBuffer*)buffer frameCount:(AVAudioFrameCount)frames error:(NSError**)outError;
- (BOOL)writeFromBuffer:(const AVAudioPCMBuffer*)buffer error:(NSError**)outError;

@property (nonatomic, readonly) BOOL isOpen;
@property (nonatomic, readonly) NSURL* url;
@property (nonatomic, readonly) AVAudioFormat* fileFormat;
@property (nonatomic, readonly) AVAudioFormat* processingFormat;
@property (nonatomic, readonly) AVAudioFramePosition length;
@property (nonatomic) AVAudioFramePosition framePosition;

@end

NS_ASSUME_NONNULL_END

#endif
