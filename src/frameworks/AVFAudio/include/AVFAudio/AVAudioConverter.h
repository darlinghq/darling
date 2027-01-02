/*
 This file is part of Darling.

 Copyright (C) 2025-2026 Darling Developers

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

#ifndef AVFAUDIO_AVAUDIOCONVERTER_H
#define AVFAUDIO_AVAUDIOCONVERTER_H

#import <Foundation/Foundation.h>
#import <AVFAudio/AVAudioTypes.h>
#import <AVFAudio/AVAudioFormat.h>
#import <AVFAudio/AVAudioBuffer.h>
#import <AVFAudio/AVAudioPCMBuffer.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, AVAudioConverterPrimeMethod) {
	AVAudioConverterPrimeMethod_Pre = 0,
	AVAudioConverterPrimeMethod_Normal = 1,
	AVAudioConverterPrimeMethod_None = 2
};
typedef struct AVAudioConverterPrimeInfo {
	AVAudioFrameCount leadingFrames;
	AVAudioFrameCount trailingFrames;
} AVAudioConverterPrimeInfo;
typedef NS_ENUM(NSInteger, AVAudioConverterInputStatus) {
	AVAudioConverterInputStatus_HaveData = 0,
	AVAudioConverterInputStatus_NoDataNow = 1,
	AVAudioConverterInputStatus_EndOfStream = 2
};
typedef NS_ENUM(NSInteger, AVAudioConverterOutputStatus) {
	AVAudioConverterOutputStatus_HaveData = 0,
	AVAudioConverterOutputStatus_InputRanDry = 1,
	AVAudioConverterOutputStatus_EndOfStream = 2,
	AVAudioConverterOutputStatus_Error = 3
};
typedef AVAudioBuffer * _Nullable (^AVAudioConverterInputBlock)(AVAudioPacketCount inNumberOfPackets, AVAudioConverterInputStatus *outStatus);

@interface AVAudioConverter : NSObject
{
@private
	void *_converter;
	AVAudioFormat *_inputFormat;
	AVAudioFormat *_outputFormat;
	NSArray<NSNumber *> *_channelMap;
	NSData *_magicCookie;
	BOOL _downmix;
	BOOL _dither;
	NSInteger _sampleRateConverterQuality;
	NSString *_sampleRateConverterAlgorithm;
	AVAudioConverterPrimeMethod _primeMethod;
	AVAudioConverterPrimeInfo _primeInfo;
	AVAudioBuffer *_lastInputBuffer;
}

- (nullable instancetype)initFromFormat:(AVAudioFormat *)fromFormat toFormat:(AVAudioFormat *)toFormat;
- (void)reset;

@property (nonatomic, readonly) AVAudioFormat *inputFormat;
@property (nonatomic, readonly) AVAudioFormat *outputFormat;
@property (nonatomic, retain) NSArray<NSNumber *> *channelMap;
@property (nonatomic, retain, nullable) NSData *magicCookie;
@property (nonatomic) BOOL downmix;
@property (nonatomic) BOOL dither;
@property (nonatomic) NSInteger sampleRateConverterQuality;
@property (nonatomic, copy, nullable) NSString *sampleRateConverterAlgorithm;
@property (nonatomic) AVAudioConverterPrimeMethod primeMethod;
@property (nonatomic) AVAudioConverterPrimeInfo primeInfo;

- (BOOL)convertToBuffer:(AVAudioPCMBuffer *)outputBuffer fromBuffer:(const AVAudioPCMBuffer *)inputBuffer error:(NSError **)outError;
- (AVAudioConverterOutputStatus)convertToBuffer:(AVAudioBuffer *)outputBuffer error:(NSError **)outError withInputFromBlock:(AVAudioConverterInputBlock)inputBlock;

@end

NS_ASSUME_NONNULL_END

#endif
