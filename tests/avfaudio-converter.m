// Copyright (C) 2026 Darling Developers
//
// Guest test for AVAudioConverter (simple PCM conversion, pull-based resampling,
// NoDataNow/EndOfStream status mapping, reset, and property round-trips).
// Build:
//   guest-cc.sh -o avfaudio-converter tests/avfaudio-converter.m \
//       -framework Foundation -framework AVFAudio -framework AudioToolbox -framework CoreAudio -lm
#import <AVFAudio/AVFAudio.h>
#import <AudioToolbox/AudioConverter.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int g_failures = 0;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("FAIL %d: %s\n", __LINE__, #cond); \
		g_failures++; \
	} \
} while (0)

static void testInit(void)
{
	AVAudioFormat *f44 = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:44100.0 channels:2] autorelease];
	AVAudioFormat *f48 = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000.0 channels:2] autorelease];
	CHECK(f44 != nil && f48 != nil);

	CHECK([[[AVAudioConverter alloc] initFromFormat:(id)nil toFormat:f48] autorelease] == nil);
	CHECK([[[AVAudioConverter alloc] initFromFormat:f44 toFormat:(id)nil] autorelease] == nil);
	CHECK([[[AVAudioConverter alloc] initFromFormat:(id)nil toFormat:(id)nil] autorelease] == nil);

	AVAudioConverter *conv = [[[AVAudioConverter alloc] initFromFormat:f44 toFormat:f48] autorelease];
	CHECK(conv != nil);
	CHECK([conv.inputFormat isEqual:f44]);
	CHECK([conv.outputFormat isEqual:f48]);
}

static void testSimpleConversion(void)
{
	AVAudioFormat *fFloat = [[[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatFloat32
		sampleRate:44100.0 channels:2 interleaved:NO] autorelease];
	AVAudioFormat *fInt16 = [[[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatInt16
		sampleRate:44100.0 channels:2 interleaved:YES] autorelease];
	AVAudioConverter *toInt16 = [[[AVAudioConverter alloc] initFromFormat:fFloat toFormat:fInt16] autorelease];
	CHECK(toInt16 != nil);

	const AVAudioFrameCount frames = 128;
	AVAudioPCMBuffer *inBuf = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:fFloat frameCapacity:frames] autorelease];
	AVAudioPCMBuffer *outBuf = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:fInt16 frameCapacity:frames] autorelease];
	inBuf.frameLength = frames;

	for (AVAudioFrameCount i = 0; i < frames; i++) {
		inBuf.floatChannelData[0][i] = 0.5f;
		inBuf.floatChannelData[1][i] = -0.5f;
	}

	NSError *err = nil;
	CHECK([toInt16 convertToBuffer:outBuf fromBuffer:inBuf error:&err]);
	CHECK(err == nil);
	CHECK(outBuf.frameLength == frames);
	CHECK(outBuf.stride == 2);

	const int16_t *interleaved = (const int16_t *)outBuf.audioBufferList->mBuffers[0].mData;
	int badSamples = 0;
	for (AVAudioFrameCount i = 0; i < frames; i++) {
		int16_t l = interleaved[i * 2];
		int16_t r = interleaved[i * 2 + 1];
		if (abs((int)l - 16384) > 1 || abs((int)r - (-16384)) > 1)
			badSamples++;
	}
	CHECK(badSamples == 0);

	// Round-trip Int16 interleaved -> Float32 non-interleaved.
	AVAudioConverter *toFloat = [[[AVAudioConverter alloc] initFromFormat:fInt16 toFormat:fFloat] autorelease];
	AVAudioPCMBuffer *rtBuf = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:fFloat frameCapacity:frames] autorelease];
	CHECK(toFloat != nil);
	err = nil;
	CHECK([toFloat convertToBuffer:rtBuf fromBuffer:outBuf error:&err]);
	CHECK(err == nil && rtBuf.frameLength == frames);
	int rtBad = 0;
	for (AVAudioFrameCount i = 0; i < frames; i++) {
		if (fabsf(rtBuf.floatChannelData[0][i] - 0.5f) > 1e-3f ||
			fabsf(rtBuf.floatChannelData[1][i] - (-0.5f)) > 1e-3f)
			rtBad++;
	}
	CHECK(rtBad == 0);

	// Zero-frame input succeeds and sets output frameLength to 0.
	inBuf.frameLength = 0;
	outBuf.frameLength = 10;
	err = nil;
	CHECK([toInt16 convertToBuffer:outBuf fromBuffer:inBuf error:&err]);
	CHECK(err == nil && outBuf.frameLength == 0);

	// Insufficient output capacity fails with error.
	AVAudioPCMBuffer *smallOut = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:fInt16 frameCapacity:32] autorelease];
	inBuf.frameLength = frames;
	err = nil;
	CHECK(![toInt16 convertToBuffer:smallOut fromBuffer:inBuf error:&err]);
	CHECK(err != nil && [err.domain isEqualToString:NSOSStatusErrorDomain]);

	// Sample rate mismatch fails with error.
	AVAudioFormat *f48 = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000.0 channels:2] autorelease];
	AVAudioConverter *mismatch = [[[AVAudioConverter alloc] initFromFormat:fFloat toFormat:f48] autorelease];
	AVAudioPCMBuffer *out48 = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f48 frameCapacity:frames] autorelease];
	err = nil;
	CHECK(![mismatch convertToBuffer:out48 fromBuffer:inBuf error:&err]);
	CHECK(err != nil && [err.domain isEqualToString:NSOSStatusErrorDomain]);
}

static void testPullResamplingAndReset(void)
{
	AVAudioFormat *f44 = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:44100.0 channels:2] autorelease];
	AVAudioFormat *f48 = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000.0 channels:2] autorelease];
	AVAudioConverter *conv = [[[AVAudioConverter alloc] initFromFormat:f44 toFormat:f48] autorelease];
	CHECK(conv != nil);

	const AVAudioFrameCount totalIn = 4410;
	const AVAudioFrameCount chunkSize = 1024;
	const double freq = 440.0;
	const double twoPi = 6.28318530717958647692;

	for (int pass = 0; pass < 2; pass++) {
		__block AVAudioFrameCount fed = 0;
		AVAudioPCMBuffer *outBuf = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f48 frameCapacity:512] autorelease];
		AVAudioFrameCount totalOut = 0;
		float peak = 0.0f;
		float maxDelta = 0.0f;
		float prevSample = 0.0f;
		BOOL havePrev = NO;
		BOOL sawBadFloat = NO;
		BOOL sawHaveData = NO;
		BOOL sawEOS = NO;

		for (int iter = 0; iter < 40; iter++) {
			NSError *err = nil;
			AVAudioConverterOutputStatus st = [conv convertToBuffer:outBuf error:&err
				withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount inPackets, AVAudioConverterInputStatus *outStatus) {
					(void)inPackets;
					if (fed >= totalIn) {
						*outStatus = AVAudioConverterInputStatus_EndOfStream;
						return nil;
					}
					AVAudioFrameCount n = totalIn - fed;
					if (n > chunkSize)
						n = chunkSize;
					AVAudioPCMBuffer *inChunk = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f44 frameCapacity:n] autorelease];
					inChunk.frameLength = n;
					for (AVAudioFrameCount i = 0; i < n; i++) {
						float s = (float)sin(twoPi * freq * (double)(fed + i) / 44100.0);
						inChunk.floatChannelData[0][i] = s;
						inChunk.floatChannelData[1][i] = -s;
					}
					fed += n;
					*outStatus = AVAudioConverterInputStatus_HaveData;
					return inChunk;
				}];

			CHECK(err == nil);
			if (st == AVAudioConverterOutputStatus_HaveData) {
				sawHaveData = YES;
				CHECK(outBuf.frameLength > 0);
				for (AVAudioFrameCount i = 0; i < outBuf.frameLength; i++) {
					float s0 = outBuf.floatChannelData[0][i];
					float s1 = outBuf.floatChannelData[1][i];
					if (isnan(s0) || isinf(s0) || isnan(s1) || isinf(s1))
						sawBadFloat = YES;
					if (fabsf(s0) > peak)
						peak = fabsf(s0);
					if (havePrev) {
						float d = fabsf(s0 - prevSample);
						if (d > maxDelta)
							maxDelta = d;
					}
					prevSample = s0;
					havePrev = YES;
				}
				totalOut += outBuf.frameLength;
			} else if (st == AVAudioConverterOutputStatus_EndOfStream) {
				sawEOS = YES;
				CHECK(outBuf.frameLength == 0);
				break;
			} else {
				CHECK(0);
				break;
			}
		}

		CHECK(sawHaveData);
		CHECK(sawEOS);
		CHECK(!sawBadFloat);
		CHECK(totalOut >= 4600 && totalOut <= 5000);
		CHECK(peak > 0.7f && peak < 1.15f);
		CHECK(maxDelta < 0.2f);

		// Reset and verify a second full pass works cleanly.
		[conv reset];
	}
}

static void testNoDataNowAndProperties(void)
{
	AVAudioFormat *f44 = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:44100.0 channels:2] autorelease];
	AVAudioConverter *conv = [[[AVAudioConverter alloc] initFromFormat:f44 toFormat:f44] autorelease];
	CHECK(conv != nil);

	// NoDataNow -> InputRanDry with frameLength == 0 and no error.
	AVAudioPCMBuffer *outBuf = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f44 frameCapacity:64] autorelease];
	NSError *err = nil;
	AVAudioConverterOutputStatus st = [conv convertToBuffer:outBuf error:&err
		withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount inPackets, AVAudioConverterInputStatus *outStatus) {
			(void)inPackets;
			*outStatus = AVAudioConverterInputStatus_NoDataNow;
			return nil;
		}];
	CHECK(st == AVAudioConverterOutputStatus_InputRanDry);
	CHECK(err == nil);
	CHECK(outBuf.frameLength == 0);

	// Property round-trips.
	conv.primeMethod = AVAudioConverterPrimeMethod_Pre;
	CHECK(conv.primeMethod == AVAudioConverterPrimeMethod_Pre);
	conv.primeMethod = AVAudioConverterPrimeMethod_None;
	CHECK(conv.primeMethod == AVAudioConverterPrimeMethod_None);

	conv.sampleRateConverterQuality = kAudioConverterQuality_High;
	CHECK(conv.sampleRateConverterQuality == kAudioConverterQuality_High);

	AVAudioConverterPrimeInfo info = { 16, 32 };
	conv.primeInfo = info;
	CHECK(conv.primeInfo.leadingFrames == 16 && conv.primeInfo.trailingFrames == 32);

	conv.downmix = YES;
	conv.dither = YES;
	CHECK(conv.downmix && conv.dither);

	NSData *cookie = [NSData dataWithBytes:"cook" length:4];
	conv.magicCookie = cookie;
	CHECK([conv.magicCookie isEqualToData:cookie]);

	conv.sampleRateConverterAlgorithm = @"Normal";
	CHECK([conv.sampleRateConverterAlgorithm isEqualToString:@"Normal"]);

	// Channel map swap [1, 0] and verify it actually swaps stereo channels.
	NSArray<NSNumber *> *swap = @[@1, @0];
	conv.channelMap = swap;
	CHECK([conv.channelMap isEqualToArray:swap]);

	AVAudioPCMBuffer *inBuf = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f44 frameCapacity:16] autorelease];
	inBuf.frameLength = 16;
	for (AVAudioFrameCount i = 0; i < 16; i++) {
		inBuf.floatChannelData[0][i] = 0.25f;
		inBuf.floatChannelData[1][i] = -0.75f;
	}
	err = nil;
	CHECK([conv convertToBuffer:outBuf fromBuffer:inBuf error:&err]);
	CHECK(err == nil && outBuf.frameLength == 16);
	CHECK(fabsf(outBuf.floatChannelData[0][0] - (-0.75f)) < 1e-5f);
	CHECK(fabsf(outBuf.floatChannelData[1][0] - 0.25f) < 1e-5f);

	// Rejected short channelMap must leave existing channelMap unchanged.
	conv.channelMap = @[@0];
	CHECK([conv.channelMap isEqualToArray:swap]);
}

static void testPullEdgeCases(void)
{
	AVAudioFormat *f44 = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:44100.0 channels:2] autorelease];
	AVAudioFormat *f48 = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000.0 channels:2] autorelease];
	AVAudioConverter *conv = [[[AVAudioConverter alloc] initFromFormat:f44 toFormat:f44] autorelease];
	CHECK(conv != nil);

	// Partial output followed by NoDataNow mid-fill -> HaveData(20), then InputRanDry(0).
	__block int callCount = 0;
	AVAudioPCMBuffer *outBuf = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f44 frameCapacity:64] autorelease];
	NSError *err = nil;
	AVAudioConverterOutputStatus st = [conv convertToBuffer:outBuf error:&err
		withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount inPackets, AVAudioConverterInputStatus *outStatus) {
			(void)inPackets;
			if (callCount++ == 0) {
				AVAudioPCMBuffer *part = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f44 frameCapacity:20] autorelease];
				part.frameLength = 20;
				for (AVAudioFrameCount i = 0; i < 20; i++) {
					part.floatChannelData[0][i] = 0.25f;
					part.floatChannelData[1][i] = -0.25f;
				}
				*outStatus = AVAudioConverterInputStatus_HaveData;
				return part;
			}
			*outStatus = AVAudioConverterInputStatus_NoDataNow;
			return nil;
		}];
	CHECK(st == AVAudioConverterOutputStatus_HaveData);
	CHECK(err == nil && outBuf.frameLength == 20);
	CHECK(fabsf(outBuf.floatChannelData[0][19] - 0.25f) < 1e-5f);

	err = nil;
	st = [conv convertToBuffer:outBuf error:&err
		withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount inPackets, AVAudioConverterInputStatus *outStatus) {
			(void)inPackets;
			*outStatus = AVAudioConverterInputStatus_NoDataNow;
			return nil;
		}];
	CHECK(st == AVAudioConverterOutputStatus_InputRanDry);
	CHECK(err == nil && outBuf.frameLength == 0);

	// Non-resampling pull with input chunk (128) > output capacity (32) and nested autoreleasepool.
	[conv reset];
	__block BOOL supplied = NO;
	AVAudioPCMBuffer *smallOut = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f44 frameCapacity:32] autorelease];
	for (int chunk = 0; chunk < 4; chunk++) {
		@autoreleasepool {
			NSError *pullErr = nil;
			AVAudioConverterOutputStatus pullSt = [conv convertToBuffer:smallOut error:&pullErr
				withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount inPackets, AVAudioConverterInputStatus *outStatus) {
					(void)inPackets;
					if (!supplied) {
						supplied = YES;
						AVAudioPCMBuffer *big = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f44 frameCapacity:128] autorelease];
						big.frameLength = 128;
						for (AVAudioFrameCount i = 0; i < 128; i++) {
							big.floatChannelData[0][i] = (float)i / 128.0f;
							big.floatChannelData[1][i] = -(float)i / 128.0f;
						}
						*outStatus = AVAudioConverterInputStatus_HaveData;
						return big;
					}
					*outStatus = AVAudioConverterInputStatus_EndOfStream;
					return nil;
				}];
			CHECK(pullSt == AVAudioConverterOutputStatus_HaveData);
			CHECK(pullErr == nil && smallOut.frameLength == 32);
			int bad = 0;
			for (AVAudioFrameCount i = 0; i < 32; i++) {
				float expected = (float)(chunk * 32 + (int)i) / 128.0f;
				if (fabsf(smallOut.floatChannelData[0][i] - expected) > 1e-5f ||
					fabsf(smallOut.floatChannelData[1][i] - (-expected)) > 1e-5f)
					bad++;
			}
			CHECK(bad == 0);
		}
	}

	// Format mismatch and nil inputBlock reset output frameLength to 0 and return Error.
	AVAudioPCMBuffer *badOut = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:f48 frameCapacity:32] autorelease];
	badOut.frameLength = 10;
	err = nil;
	st = [conv convertToBuffer:badOut error:&err
		withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount inPackets, AVAudioConverterInputStatus *outStatus) {
			(void)inPackets;
			*outStatus = AVAudioConverterInputStatus_EndOfStream;
			return nil;
		}];
	CHECK(st == AVAudioConverterOutputStatus_Error);
	CHECK(err != nil && [err.domain isEqualToString:NSOSStatusErrorDomain]);
	CHECK(badOut.frameLength == 0);

	smallOut.frameLength = 10;
	err = nil;
	st = [conv convertToBuffer:smallOut error:&err withInputFromBlock:(id)nil];
	CHECK(st == AVAudioConverterOutputStatus_Error && err != nil && smallOut.frameLength == 0);
}

int main(void)
{
	@autoreleasepool {
		testInit();
		testSimpleConversion();
		testPullResamplingAndReset();
		testNoDataNowAndProperties();
		testPullEdgeCases();
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
