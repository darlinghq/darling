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

#import <AVFAudio/AVAudioConverter.h>
#import <AudioToolbox/AudioConverter.h>
#import "AVFAudioStub.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const OSStatus kAVAudioConverterNoDataNowSentinel = 'ndnw';

static BOOL failWithStatus(OSStatus status, NSError **outError)
{
	if (outError)
		*outError = [NSError errorWithDomain:NSOSStatusErrorDomain code:status userInfo:nil];
	return NO;
}

static BOOL formatsMatch(AVAudioFormat *a, AVAudioFormat *b)
{
	const AudioStreamBasicDescription *asbdA = a.streamDescription;
	const AudioStreamBasicDescription *asbdB = b.streamDescription;
	return asbdA && asbdB && memcmp(asbdA, asbdB, sizeof(AudioStreamBasicDescription)) == 0;
}

static void setUInt32Prop(void *converter, AudioConverterPropertyID prop, UInt32 value)
{
	if (converter)
		AudioConverterSetProperty((AudioConverterRef)converter, prop, sizeof(value), &value);
}

typedef struct AVAudioConverterInputContext {
	AVAudioConverterInputBlock inputBlock;
	AVAudioFormat *inputFormat;
	NSMutableArray<AVAudioBuffer *> *retainedBuffers;
	AVAudioBuffer *lastBuffer;
	BOOL sawNoDataNow;
	BOOL sawEndOfStream;
} AVAudioConverterInputContext;

static OSStatus emptyInput(UInt32 *ioNumberDataPackets, AudioBufferList *ioData, OSStatus status)
{
	*ioNumberDataPackets = 0;
	for (UInt32 i = 0; ioData && i < ioData->mNumberBuffers; i++) {
		ioData->mBuffers[i].mDataByteSize = 0;
		ioData->mBuffers[i].mData = NULL;
	}
	return status;
}

static OSStatus AVAudioConverterInputProc(AudioConverterRef inAudioConverter,
	UInt32 *ioNumberDataPackets, AudioBufferList *ioData,
	AudioStreamPacketDescription **outDataPacketDescription, void *inUserData)
{
	(void)inAudioConverter;
	if (outDataPacketDescription)
		*outDataPacketDescription = NULL;

	AVAudioConverterInputContext *ctx = (AVAudioConverterInputContext *)inUserData;
	AVAudioConverterInputStatus status = AVAudioConverterInputStatus_NoDataNow;
	AVAudioBuffer *buffer = ctx->inputBlock(*ioNumberDataPackets, &status);

	if (status == AVAudioConverterInputStatus_EndOfStream) {
		ctx->sawEndOfStream = YES;
		return emptyInput(ioNumberDataPackets, ioData, noErr);
	}
	if (status == AVAudioConverterInputStatus_NoDataNow || !buffer) {
		ctx->sawNoDataNow = YES;
		return emptyInput(ioNumberDataPackets, ioData, kAVAudioConverterNoDataNowSentinel);
	}
	if (!formatsMatch(buffer.format, ctx->inputFormat))
		return emptyInput(ioNumberDataPackets, ioData, kAudioConverterErr_FormatNotSupported);
	const AudioBufferList *srcList = buffer.audioBufferList;
	if (!ioData || !srcList || srcList->mNumberBuffers == 0 || srcList->mNumberBuffers > ioData->mNumberBuffers)
		return emptyInput(ioNumberDataPackets, ioData, kAudio_ParamError);
	UInt32 packets = 0;
	if ([buffer isKindOfClass:[AVAudioPCMBuffer class]]) {
		packets = ((AVAudioPCMBuffer *)buffer).frameLength;
	} else {
		const AudioStreamBasicDescription *asbd = ctx->inputFormat.streamDescription;
		packets = (asbd && asbd->mBytesPerPacket > 0)
			? srcList->mBuffers[0].mDataByteSize / asbd->mBytesPerPacket
			: (srcList->mBuffers[0].mDataByteSize > 0 ? 1 : 0);
	}
	if (packets == 0) {
		ctx->sawNoDataNow = YES;
		return emptyInput(ioNumberDataPackets, ioData, kAVAudioConverterNoDataNowSentinel);
	}
	[ctx->retainedBuffers addObject:buffer];
	ctx->lastBuffer = buffer;
	ioData->mNumberBuffers = srcList->mNumberBuffers;
	for (UInt32 i = 0; i < srcList->mNumberBuffers; i++)
		ioData->mBuffers[i] = srcList->mBuffers[i];
	*ioNumberDataPackets = packets;
	return noErr;
}

@implementation AVAudioConverter

@synthesize inputFormat = _inputFormat, outputFormat = _outputFormat, channelMap = _channelMap,
	magicCookie = _magicCookie, downmix = _downmix, dither = _dither,
	sampleRateConverterQuality = _sampleRateConverterQuality,
	sampleRateConverterAlgorithm = _sampleRateConverterAlgorithm,
	primeMethod = _primeMethod, primeInfo = _primeInfo;

- (instancetype)initFromFormat:(AVAudioFormat *)fromFormat toFormat:(AVAudioFormat *)toFormat
{
	if (!fromFormat || !toFormat || !fromFormat.streamDescription || !toFormat.streamDescription) {
		[self release];
		return nil;
	}

	AudioConverterRef converter = NULL;
	if (AudioConverterNew(fromFormat.streamDescription, toFormat.streamDescription, &converter) != noErr || !converter) {
		[self release];
		return nil;
	}
	if (!(self = [super init])) {
		AudioConverterDispose(converter);
		return nil;
	}

	_converter = converter;
	_inputFormat = [fromFormat retain];
	_outputFormat = [toFormat retain];
	_sampleRateConverterQuality = kAudioConverterQuality_Medium;
	_primeMethod = AVAudioConverterPrimeMethod_Normal;
	_primeInfo = (AVAudioConverterPrimeInfo){ 0, 0 };

	UInt32 word = 0, size = sizeof(word);
	if (AudioConverterGetProperty(converter, kAudioConverterSampleRateConverterQuality, &size, &word) == noErr)
		_sampleRateConverterQuality = (NSInteger)word;
	size = sizeof(word);
	if (AudioConverterGetProperty(converter, kAudioConverterPrimeMethod, &size, &word) == noErr)
		_primeMethod = (AVAudioConverterPrimeMethod)word;

	AudioConverterPrimeInfo info = { 0, 0 };
	size = sizeof(info);
	if (AudioConverterGetProperty(converter, kAudioConverterPrimeInfo, &size, &info) == noErr)
		_primeInfo = (AVAudioConverterPrimeInfo){ info.leadingFrames, info.trailingFrames };

	UInt32 mapSize = 0;
	if (AudioConverterGetPropertyInfo(converter, kAudioConverterChannelMap, &mapSize, NULL) == noErr && mapSize >= sizeof(SInt32)) {
		SInt32 *rawMap = malloc(mapSize);
		if (rawMap) {
			if (AudioConverterGetProperty(converter, kAudioConverterChannelMap, &mapSize, rawMap) == noErr) {
				UInt32 count = mapSize / (UInt32)sizeof(SInt32);
				NSMutableArray<NSNumber *> *arr = [[NSMutableArray alloc] initWithCapacity:count];
				for (UInt32 i = 0; i < count; i++)
					[arr addObject:@(rawMap[i])];
				_channelMap = [arr copy];
				[arr release];
			}
			free(rawMap);
		}
	}
	if (!_channelMap)
		_channelMap = [[NSArray alloc] init];
	return self;
}

- (void)dealloc
{
	if (_converter)
		AudioConverterDispose((AudioConverterRef)_converter);
	[_lastInputBuffer release];
	[_inputFormat release];
	[_outputFormat release];
	[_channelMap release];
	[_magicCookie release];
	[_sampleRateConverterAlgorithm release];
	[super dealloc];
}

- (void)reset
{
	[_lastInputBuffer release];
	_lastInputBuffer = nil;
	if (_converter)
		AudioConverterReset((AudioConverterRef)_converter);
}

- (void)setChannelMap:(NSArray<NSNumber *> *)channelMap
{
	if (!_converter || !channelMap)
		return;
	NSUInteger count = channelMap.count;
	if (count == 0 || count > UINT32_MAX / sizeof(SInt32))
		return;
	for (NSUInteger i = 0; i < count; i++) {
		if (![channelMap[i] isKindOfClass:[NSNumber class]])
			return;
	}
	SInt32 *rawMap = malloc((size_t)count * sizeof(SInt32));
	if (!rawMap)
		return;
	for (NSUInteger i = 0; i < count; i++)
		rawMap[i] = (SInt32)[channelMap[i] intValue];
	OSStatus status = AudioConverterSetProperty((AudioConverterRef)_converter, kAudioConverterChannelMap,
		(UInt32)(count * sizeof(SInt32)), rawMap);
	free(rawMap);
	if (status != noErr)
		return;
	NSArray<NSNumber *> *copy = [channelMap copy];
	[_channelMap release];
	_channelMap = copy;
}

- (void)setMagicCookie:(NSData *)magicCookie
{
	if (_magicCookie == magicCookie)
		return;
	NSData *copy = [magicCookie copy];
	[_magicCookie release];
	_magicCookie = copy;
	if (_converter && copy && copy.length > 0)
		AudioConverterSetProperty((AudioConverterRef)_converter, kAudioConverterDecompressionMagicCookie,
			(UInt32)copy.length, copy.bytes);
}

- (void)setSampleRateConverterQuality:(NSInteger)sampleRateConverterQuality
{
	_sampleRateConverterQuality = sampleRateConverterQuality;
	setUInt32Prop(_converter, kAudioConverterSampleRateConverterQuality, (UInt32)sampleRateConverterQuality);
}

- (void)setPrimeMethod:(AVAudioConverterPrimeMethod)primeMethod
{
	_primeMethod = primeMethod;
	setUInt32Prop(_converter, kAudioConverterPrimeMethod, (UInt32)primeMethod);
}

- (void)setPrimeInfo:(AVAudioConverterPrimeInfo)primeInfo
{
	_primeInfo = primeInfo;
	if (_converter) {
		AudioConverterPrimeInfo info = { primeInfo.leadingFrames, primeInfo.trailingFrames };
		AudioConverterSetProperty((AudioConverterRef)_converter, kAudioConverterPrimeInfo, sizeof(info), &info);
	}
}

- (BOOL)convertToBuffer:(AVAudioPCMBuffer *)outputBuffer fromBuffer:(const AVAudioPCMBuffer *)inputBuffer error:(NSError **)outError
{
	if (!_converter || !outputBuffer || !inputBuffer ||
		![outputBuffer isKindOfClass:[AVAudioPCMBuffer class]] ||
		![inputBuffer isKindOfClass:[AVAudioPCMBuffer class]])
		return failWithStatus(kAudio_ParamError, outError);
	if (_inputFormat.sampleRate != _outputFormat.sampleRate)
		return failWithStatus(kAudioConverterErr_OperationNotSupported, outError);
	if (!formatsMatch(inputBuffer.format, _inputFormat) || !formatsMatch(outputBuffer.format, _outputFormat))
		return failWithStatus(kAudioConverterErr_FormatNotSupported, outError);

	AVAudioFrameCount frames = inputBuffer.frameLength;
	if (frames == 0) {
		outputBuffer.frameLength = 0;
		return YES;
	}
	if (outputBuffer.frameCapacity < frames) {
		outputBuffer.frameLength = 0;
		return failWithStatus(kAudioConverterErr_InvalidOutputSize, outError);
	}

	outputBuffer.frameLength = outputBuffer.frameCapacity;
	OSStatus status = AudioConverterConvertComplexBuffer((AudioConverterRef)_converter,
		frames, inputBuffer.audioBufferList, outputBuffer.mutableAudioBufferList);
	if (status != noErr) {
		outputBuffer.frameLength = 0;
		return failWithStatus(status, outError);
	}
	outputBuffer.frameLength = frames;
	return YES;
}

- (AVAudioConverterOutputStatus)convertToBuffer:(AVAudioBuffer *)outputBuffer error:(NSError **)outError withInputFromBlock:(AVAudioConverterInputBlock)inputBlock
{
	AVAudioPCMBuffer *pcmOut = [outputBuffer isKindOfClass:[AVAudioPCMBuffer class]] ? (AVAudioPCMBuffer *)outputBuffer : nil;
	if (!_converter || !outputBuffer || !inputBlock) {
		if (pcmOut)
			pcmOut.frameLength = 0;
		failWithStatus(kAudio_ParamError, outError);
		return AVAudioConverterOutputStatus_Error;
	}
	if (!formatsMatch(outputBuffer.format, _outputFormat)) {
		if (pcmOut)
			pcmOut.frameLength = 0;
		failWithStatus(kAudioConverterErr_FormatNotSupported, outError);
		return AVAudioConverterOutputStatus_Error;
	}

	UInt32 outPackets = 0;
	AudioBufferList *outList = NULL;

	if (pcmOut) {
		pcmOut.frameLength = pcmOut.frameCapacity;
		outList = pcmOut.mutableAudioBufferList;
		outPackets = pcmOut.frameCapacity;
	} else {
		outList = outputBuffer.mutableAudioBufferList;
		const AudioStreamBasicDescription *asbd = _outputFormat.streamDescription;
		if (outList && outList->mNumberBuffers > 0 && asbd && asbd->mBytesPerPacket > 0)
			outPackets = outList->mBuffers[0].mDataByteSize / asbd->mBytesPerPacket;
	}
	if (!outList) {
		if (pcmOut)
			pcmOut.frameLength = 0;
		failWithStatus(kAudio_ParamError, outError);
		return AVAudioConverterOutputStatus_Error;
	}

	AVAudioConverterInputContext ctx = {
		inputBlock, _inputFormat, [[NSMutableArray alloc] init], nil, NO, NO
	};
	OSStatus err = AudioConverterFillComplexBuffer((AudioConverterRef)_converter,
		AVAudioConverterInputProc, &ctx, &outPackets, outList, NULL);

	if (ctx.lastBuffer && ctx.lastBuffer != _lastInputBuffer) {
		[ctx.lastBuffer retain];
		[_lastInputBuffer release];
		_lastInputBuffer = ctx.lastBuffer;
	}
	[ctx.retainedBuffers release];

	if (err != noErr && err != kAVAudioConverterNoDataNowSentinel) {
		if (pcmOut)
			pcmOut.frameLength = 0;
		failWithStatus(err, outError);
		return AVAudioConverterOutputStatus_Error;
	}

	if (pcmOut)
		pcmOut.frameLength = outPackets > pcmOut.frameCapacity ? pcmOut.frameCapacity : outPackets;

	if (outPackets > 0)
		return AVAudioConverterOutputStatus_HaveData;
	if (ctx.sawNoDataNow)
		return AVAudioConverterOutputStatus_InputRanDry;
	return AVAudioConverterOutputStatus_EndOfStream;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return AVAudioStubSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    NSLog(@"Stub called: %@ in %@", NSStringFromSelector([anInvocation selector]), [self class]);
}

@end
