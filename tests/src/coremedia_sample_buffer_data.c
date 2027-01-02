/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// The data of a CMSampleBuffer: its readiness, setting the data after creation, PCM audio in and out of an
// AudioBufferList, and copies with new timing. Expected values follow the documentation; the status codes it does
// not spell out were observed on macOS 26.7.3, where this program passes too.
// Prints PASS when everything holds; the exit code is the number of failed checks.

#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

typedef struct {
	UInt32 mNumberBuffers;
	AudioBuffer mBuffers[2];
} BufferList;

#define LIST(list) ((AudioBufferList *)&(list))

static const int16_t left[4] = { 1, 2, 3, 4 }, right[4] = { 11, 12, 13, 14 };
static const int16_t interleaved[8] = { 1, 11, 2, 12, 3, 13, 4, 14 };
static const int16_t planar[8] = { 1, 2, 3, 4, 11, 12, 13, 14 };

// 16-bit stereo; planar audio has the channels one after the other
static CMFormatDescriptionRef stereo(Boolean isPlanar, AudioFormatID formatID)
{
	AudioStreamBasicDescription asbd = { .mSampleRate = 48000, .mFormatID = formatID, .mFramesPerPacket = 1,
		.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked
			| (isPlanar ? kAudioFormatFlagIsNonInterleaved : 0),
		.mBytesPerPacket = isPlanar ? 2 : 4, .mBytesPerFrame = isPlanar ? 2 : 4, .mChannelsPerFrame = 2,
		.mBitsPerChannel = 16 };
	CMFormatDescriptionRef format = NULL;
	CHECK(CMAudioFormatDescriptionCreate(NULL, &asbd, 0, NULL, 0, NULL, NULL, &format) == noErr);
	return format;
}

static CMBlockBufferRef blockOf(const void *bytes, size_t length)
{
	CMBlockBufferRef block = NULL;
	CHECK(CMBlockBufferCreateWithMemoryBlock(NULL, NULL, length, NULL, NULL, 0, length,
		kCMBlockBufferAssureMemoryNowFlag, &block) == noErr);
	CHECK(CMBlockBufferReplaceDataBytes(bytes, block, 0, length) == noErr);
	return block;
}

static const CMSampleTimingInfo audioTiming = { { 1, 48000, kCMTimeFlags_Valid, 0 }, { 0, 48000, kCMTimeFlags_Valid, 0 },
	{ 0, 0, 0, 0 } };

static CMSampleBufferRef sampleBuffer(CMBlockBufferRef block, Boolean ready, CMFormatDescriptionRef format)
{
	CMSampleBufferRef sbuf = NULL;
	CHECK(CMSampleBufferCreate(NULL, block, ready, NULL, NULL, format, 4, 1, &audioTiming, 0, NULL, &sbuf) == noErr);
	return sbuf;
}

static void test_readiness(void)
{
	CMBlockBufferRef block = blockOf(interleaved, 16);
	OSStatus status = 777;

	CMSampleBufferRef sbuf = sampleBuffer(block, false, NULL);
	CHECK(!CMSampleBufferHasDataFailed(sbuf, &status) && status == 777);
	CHECK(CMSampleBufferMakeDataReady(sbuf) == kCMSampleBufferError_BufferNotReady);
	CHECK(CMSampleBufferSetDataReady(sbuf) == noErr && CMSampleBufferDataIsReady(sbuf));
	CHECK(CMSampleBufferSetDataReady(sbuf) == noErr);
	// ready data cannot fail any more
	CHECK(CMSampleBufferSetDataFailed(sbuf, -5) == kCMSampleBufferError_AlreadyHasDataBuffer);
	CHECK(CMSampleBufferDataIsReady(sbuf) && !CMSampleBufferHasDataFailed(sbuf, NULL));
	CFRelease(sbuf);

	// a failure is final, and the first status is kept
	sbuf = sampleBuffer(block, false, NULL);
	CHECK(CMSampleBufferSetDataFailed(sbuf, -5) == noErr);
	CHECK(CMSampleBufferHasDataFailed(sbuf, &status) && status == -5);
	CHECK(CMSampleBufferHasDataFailed(sbuf, NULL));
	CHECK(!CMSampleBufferDataIsReady(sbuf));
	CHECK(CMSampleBufferMakeDataReady(sbuf) == -5);
	CHECK(CMSampleBufferSetDataReady(sbuf) == -5 && !CMSampleBufferDataIsReady(sbuf));
	CHECK(CMSampleBufferSetDataFailed(sbuf, -6) == kCMSampleBufferError_DataFailed);
	CHECK(CMSampleBufferHasDataFailed(sbuf, &status) && status == -5);
	CFRelease(sbuf);

	// failing without an error gives the general one
	sbuf = sampleBuffer(block, false, NULL);
	CHECK(CMSampleBufferSetDataFailed(sbuf, noErr) == noErr);
	CHECK(CMSampleBufferHasDataFailed(sbuf, &status) && status == kCMSampleBufferError_DataFailed);
	CFRelease(sbuf);

	CHECK(CMSampleBufferSetDataReady(NULL) == kCMSampleBufferError_RequiredParameterMissing);
	CHECK(CMSampleBufferSetDataFailed(NULL, -5) == kCMSampleBufferError_RequiredParameterMissing);
	CHECK(!CMSampleBufferHasDataFailed(NULL, NULL));
	CFRelease(block);
}

static void test_make_data_ready_handler(void)
{
	__block int calls = 0;
	__block OSStatus result = -88;
	__block CMSampleBufferRef seen = NULL;
	CMSampleBufferMakeDataReadyHandler handler = ^OSStatus(CMSampleBufferRef sbuf) {
		calls++;
		seen = sbuf;
		return result;
	};
	CMSampleBufferRef sbuf = NULL;
	CHECK(CMSampleBufferCreateWithMakeDataReadyHandler(NULL, NULL, false, NULL, 4, 0, NULL, 0, NULL, &sbuf, handler) == noErr);
	CHECK(calls == 0 && !CMSampleBufferDataIsReady(sbuf));
	CHECK(CMSampleBufferMakeDataReady(sbuf) == -88 && calls == 1 && seen == sbuf);
	CHECK(!CMSampleBufferDataIsReady(sbuf) && !CMSampleBufferHasDataFailed(sbuf, NULL));
	result = noErr;
	CHECK(CMSampleBufferMakeDataReady(sbuf) == noErr && calls == 2 && CMSampleBufferDataIsReady(sbuf));
	CHECK(CMSampleBufferMakeDataReady(sbuf) == noErr && calls == 2);
	CFRelease(sbuf);

	CHECK(CMSampleBufferCreateWithMakeDataReadyHandler(NULL, NULL, false, NULL, 4, 0, NULL, 0, NULL, &sbuf, NULL) == noErr);
	CHECK(CMSampleBufferMakeDataReady(sbuf) == kCMSampleBufferError_BufferNotReady);
	CFRelease(sbuf);
	CHECK(CMSampleBufferCreateWithMakeDataReadyHandler(NULL, NULL, false, NULL, 4, 2, NULL, 0, NULL, &sbuf, handler)
		== kCMSampleBufferError_InvalidEntryCount && sbuf == NULL);
}

static void test_set_data_buffer(void)
{
	CMBlockBufferRef block = blockOf(interleaved, 16);
	CMSampleBufferRef sbuf = sampleBuffer(NULL, false, NULL);
	CHECK(CMSampleBufferSetDataBuffer(sbuf, NULL) == kCMSampleBufferError_RequiredParameterMissing);
	CHECK(CMSampleBufferSetDataBuffer(NULL, block) == kCMSampleBufferError_RequiredParameterMissing);
	CFIndex before = CFGetRetainCount(block);
	CHECK(CMSampleBufferSetDataBuffer(sbuf, block) == noErr);
	CHECK(CMSampleBufferGetDataBuffer(sbuf) == block && CFGetRetainCount(block) == before + 1);
	// readiness is a separate matter
	CHECK(!CMSampleBufferDataIsReady(sbuf));
	CHECK(CMSampleBufferSetDataBuffer(sbuf, block) == kCMSampleBufferError_AlreadyHasDataBuffer);
	CFRelease(sbuf);
	CHECK(CFGetRetainCount(block) == before);

	// an image is data as well
	CVPixelBufferRef pixels = NULL;
	CMVideoFormatDescriptionRef format = NULL;
	CHECK(CVPixelBufferCreate(NULL, 8, 8, kCVPixelFormatType_32BGRA, NULL, &pixels) == kCVReturnSuccess);
	CHECK(CMVideoFormatDescriptionCreateForImageBuffer(NULL, pixels, &format) == noErr);
	CHECK(CMSampleBufferCreateReadyWithImageBuffer(NULL, pixels, format, &audioTiming, &sbuf) == noErr);
	// QUIRK: an image sample is as big as its pixel buffer's data size, although it has no sample size entries.
	// Test: this check.
	CHECK(CMSampleBufferGetTotalSampleSize(sbuf) == CVPixelBufferGetDataSize(pixels) && CVPixelBufferGetDataSize(pixels) > 0);
	CHECK(CMSampleBufferSetDataBuffer(sbuf, block) == kCMSampleBufferError_AlreadyHasDataBuffer);
	BufferList list = { 1, { { 2, 16, (void *)interleaved } } };
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL, 0, LIST(list))
		== kCMSampleBufferError_AlreadyHasDataBuffer);
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 0, 1, LIST(list))
		== kCMSampleBufferError_InvalidMediaTypeForOperation);
	CFRelease(sbuf);
	CFRelease(format);
	CFRelease(pixels);
	CFRelease(block);
}

// The size of an image sample is the data size of its pixel buffer, whatever made the buffer.
static size_t imageSampleSize(CVPixelBufferRef pixels)
{
	CMVideoFormatDescriptionRef format = NULL;
	CMSampleBufferRef sbuf = NULL;
	size_t size = (size_t) -1;
	CHECK(CMVideoFormatDescriptionCreateForImageBuffer(NULL, pixels, &format) == noErr);
	CHECK(CMSampleBufferCreateReadyWithImageBuffer(NULL, pixels, format, &audioTiming, &sbuf) == noErr);
	if (sbuf != NULL) {
		size = CMSampleBufferGetTotalSampleSize(sbuf);
		CFRelease(sbuf);
	}
	CFRelease(format);
	return size;
}

static void test_image_sample_size(void)
{
	CVPixelBufferRef pixels = NULL;
	// planar: the planes are in the size, which is not the size of the first plane or nothing
	CHECK(CVPixelBufferCreate(NULL, 33, 19, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &pixels) == kCVReturnSuccess);
	CHECK(CVPixelBufferGetDataSize(pixels) > 33 * 19 * 3 / 2);
	CHECK(imageSampleSize(pixels) == CVPixelBufferGetDataSize(pixels));
	CFRelease(pixels);

	// a wrapped buffer with a data size that the height does not divide: neither rows times height nor 0
	static uint8_t luma[64 * 8], chroma[64 * 4], whole[100];
	void* bases[2] = { luma, chroma };
	size_t widths[2] = { 16, 8 }, heights[2] = { 8, 4 }, rows[2] = { 64, 64 };
	CHECK(CVPixelBufferCreateWithPlanarBytes(NULL, 16, 8, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, whole, sizeof whole, 2,
		bases, widths, heights, rows, NULL, NULL, NULL, &pixels) == kCVReturnSuccess);
	CHECK(imageSampleSize(pixels) == 100);
	CFRelease(pixels);

	// a stride wider than the row: the rows are counted with their padding
	static uint8_t bgra[64 * 3];
	CHECK(CVPixelBufferCreateWithBytes(NULL, 10, 3, kCVPixelFormatType_32BGRA, bgra, 64, NULL, NULL, NULL, &pixels) == kCVReturnSuccess);
	CHECK(imageSampleSize(pixels) == 64 * 3);
	CFRelease(pixels);
}

static Boolean dataIs(CMSampleBufferRef sbuf, const void *bytes, size_t length)
{
	char data[16];
	CMBlockBufferRef block = CMSampleBufferGetDataBuffer(sbuf);
	return CMBlockBufferGetDataLength(block) == length && CMBlockBufferCopyDataBytes(block, 0, length, data) == noErr
		&& memcmp(data, bytes, length) == 0;
}

static void test_set_from_audio_buffer_list(void)
{
	CMFormatDescriptionRef interleavedFormat = stereo(false, kAudioFormatLinearPCM);
	CMFormatDescriptionRef planarFormat = stereo(true, kAudioFormatLinearPCM);
	BufferList one = { 1, { { 2, 16, (void *)interleaved } } };
	BufferList two = { 2, { { 1, 8, (void *)left }, { 1, 8, (void *)right } } };

	// the data is a copy, and is ready
	CMSampleBufferRef sbuf = sampleBuffer(NULL, false, interleavedFormat);
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL, 0, NULL) == kCMSampleBufferError_RequiredParameterMissing);
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(NULL, NULL, NULL, 0, LIST(one)) == kCMSampleBufferError_RequiredParameterMissing);
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL, 0, LIST(one)) == noErr);
	CHECK(CMSampleBufferDataIsReady(sbuf) && dataIs(sbuf, interleaved, 16));
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL, 0, LIST(one)) == kCMSampleBufferError_AlreadyHasDataBuffer);
	CFRelease(sbuf);

	// the channels of planar audio follow each other in one block
	sbuf = sampleBuffer(NULL, false, planarFormat);
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL, 0, LIST(two)) == noErr);
	CHECK(dataIs(sbuf, planar, 16) && CMBlockBufferIsRangeContiguous(CMSampleBufferGetDataBuffer(sbuf), 0, 16));
	CFRelease(sbuf);

	// each channel starts at a multiple of 16 when that is asked for
	sbuf = sampleBuffer(NULL, false, planarFormat);
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL,
		kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment, LIST(two)) == noErr);
	CHECK(dataIs(sbuf, planar, 16));
	for (size_t offset = 0; offset < 16; offset += 8) {
		size_t length = 0;
		char *data = NULL;
		CHECK(CMBlockBufferGetDataPointer(CMSampleBufferGetDataBuffer(sbuf), offset, &length, NULL, &data) == noErr);
		CHECK(((uintptr_t)data & 15) == 0 && length == 8);
	}
	CFRelease(sbuf);

	// the list must have the buffers of the format, with the frames of all samples
	BufferList wrong[] = { { 1, { { 2, 12, (void *)interleaved } } }, { 1, { { 1, 16, (void *)interleaved } } },
		{ 1, { { 2, 16, NULL } } }, two };
	for (size_t i = 0; i < sizeof(wrong) / sizeof(*wrong); i++) {
		sbuf = sampleBuffer(NULL, false, interleavedFormat);
		CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL, 0, LIST(wrong[i]))
			== kCMSampleBufferError_RequiredParameterMissing);
		CHECK(CMSampleBufferGetDataBuffer(sbuf) == NULL && !CMSampleBufferDataIsReady(sbuf));
		CFRelease(sbuf);
	}

	// compressed audio is one buffer of any length
	CMFormatDescriptionRef aac = stereo(false, kAudioFormatMPEG4AAC);
	one.mBuffers[0].mDataByteSize = 14;
	sbuf = sampleBuffer(NULL, false, aac);
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL, 0, LIST(two)) == kCMSampleBufferError_RequiredParameterMissing);
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL, 0, LIST(one)) == noErr);
	CHECK(dataIs(sbuf, interleaved, 14));
	CFRelease(sbuf);

	sbuf = sampleBuffer(NULL, false, NULL);
	CHECK(CMSampleBufferSetDataBufferFromAudioBufferList(sbuf, NULL, NULL, 0, LIST(one)) == kCMFormatDescriptionError_InvalidParameter);
	CFRelease(sbuf);
	CFRelease(aac);
	CFRelease(planarFormat);
	CFRelease(interleavedFormat);
}

static void test_get_audio_buffer_list(void)
{
	CMFormatDescriptionRef interleavedFormat = stereo(false, kAudioFormatLinearPCM);
	CMFormatDescriptionRef planarFormat = stereo(true, kAudioFormatLinearPCM);
	CMBlockBufferRef data = blockOf(interleaved, 16), planarData = blockOf(planar, 16), split = NULL, owner = NULL;
	const size_t oneSize = offsetof(BufferList, mBuffers[1]), twoSize = offsetof(BufferList, mBuffers[2]);
	const uint32_t aligned = kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment;
	BufferList list = { 0 };
	size_t size = 0;

	// one buffer for all channels, which is the data itself and outlives the sample buffer
	CMSampleBufferRef sbuf = sampleBuffer(data, true, interleavedFormat);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, &size, NULL, 0, NULL, NULL, 0, NULL) == noErr);
	CHECK(size == oneSize);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, &size, LIST(list), oneSize - 1, NULL, NULL, 0, &owner)
		== kCMSampleBufferError_ArrayTooSmall && owner == NULL);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, LIST(list), oneSize, NULL, NULL, 0, NULL)
		== kCMSampleBufferError_RequiredParameterMissing);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, LIST(list), oneSize, NULL, NULL, 0, &owner) == noErr);
	CHECK(owner == data);
	CFRelease(sbuf);
	CFRelease(data);
	CHECK(list.mNumberBuffers == 1 && list.mBuffers[0].mNumberChannels == 2 && list.mBuffers[0].mDataByteSize == 16);
	CHECK(memcmp(list.mBuffers[0].mData, interleaved, 16) == 0);
	CFRelease(owner);

	// one buffer per channel for planar audio; a channel that is not aligned is copied when it has to be
	for (uint32_t flags = 0; flags <= aligned; flags++) {
		sbuf = sampleBuffer(planarData, true, planarFormat);
		CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, &size, LIST(list), oneSize, NULL, NULL, flags, &owner)
			== kCMSampleBufferError_ArrayTooSmall && size == twoSize);
		CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, LIST(list), twoSize, NULL, NULL, flags, &owner) == noErr);
		CFRelease(sbuf);
		CHECK((owner == planarData) == (flags == 0) && CMBlockBufferGetDataLength(owner) == 16);
		CHECK(list.mNumberBuffers == 2 && list.mBuffers[0].mNumberChannels == 1 && list.mBuffers[1].mNumberChannels == 1);
		CHECK(list.mBuffers[0].mDataByteSize == 8 && memcmp(list.mBuffers[0].mData, left, 8) == 0);
		CHECK(list.mBuffers[1].mDataByteSize == 8 && memcmp(list.mBuffers[1].mData, right, 8) == 0);
		CHECK(flags == 0 || (((uintptr_t)list.mBuffers[0].mData | (uintptr_t)list.mBuffers[1].mData) & 15) == 0);
		CFRelease(owner);
	}

	// a channel that is in two pieces is copied, and the other one is not
	CHECK(CMBlockBufferCreateEmpty(NULL, 2, 0, &split) == noErr);
	CMBlockBufferRef pieces[] = { blockOf(planar, 6), blockOf((const char *)planar + 6, 10) };
	for (int i = 0; i < 2; i++) {
		CHECK(CMBlockBufferAppendBufferReference(split, pieces[i], 0, 0, 0) == noErr);
		CFRelease(pieces[i]);
	}
	char *second = NULL, all[16] = { 0 };
	CHECK(CMBlockBufferGetDataPointer(split, 8, NULL, NULL, &second) == noErr);
	sbuf = sampleBuffer(split, true, planarFormat);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, LIST(list), twoSize, NULL, NULL, 0, &owner) == noErr);
	CFRelease(sbuf);
	CFRelease(split);
	CHECK(memcmp(list.mBuffers[0].mData, left, 8) == 0 && list.mBuffers[1].mData == second && memcmp(second, right, 8) == 0);
	CHECK(owner != split && CMBlockBufferCopyDataBytes(owner, 0, 16, all) == noErr && memcmp(all, planar, 16) == 0);
	CFRelease(owner);

	// compressed audio is one buffer
	CMFormatDescriptionRef aac = stereo(false, kAudioFormatMPEG4AAC);
	sbuf = sampleBuffer(planarData, true, aac);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, LIST(list), oneSize, NULL, NULL, 0, &owner) == noErr);
	CHECK(owner == planarData && list.mNumberBuffers == 1 && list.mBuffers[0].mDataByteSize == 16);
	CFRelease(owner);
	CFRelease(sbuf);

	// the data has to be there, and to be audio
	sbuf = sampleBuffer(planarData, false, interleavedFormat);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, LIST(list), oneSize, NULL, NULL, 0, &owner)
		== kCMSampleBufferError_BufferNotReady);
	CFRelease(sbuf);
	sbuf = sampleBuffer(NULL, true, interleavedFormat);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, LIST(list), oneSize, NULL, NULL, 0, &owner)
		== kCMSampleBufferError_BufferNotReady);
	CFRelease(sbuf);
	sbuf = sampleBuffer(planarData, true, NULL);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, NULL, 0, NULL, NULL, 0, NULL)
		== kCMFormatDescriptionError_InvalidParameter);
	CFRelease(sbuf);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(NULL, &size, NULL, 0, NULL, NULL, 0, NULL)
		== kCMSampleBufferError_RequiredParameterMissing);
	// planar audio without channels has no buffers
	AudioStreamBasicDescription none = *CMAudioFormatDescriptionGetStreamBasicDescription(planarFormat);
	CMFormatDescriptionRef noChannels = NULL;
	none.mChannelsPerFrame = 0;
	CHECK(CMAudioFormatDescriptionCreate(NULL, &none, 0, NULL, 0, NULL, NULL, &noChannels) == noErr);
	sbuf = sampleBuffer(planarData, true, noChannels);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, NULL, 0, NULL, NULL, 0, NULL)
		== kCMSampleBufferError_InvalidMediaFormat);
	CHECK(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(sbuf, NULL, LIST(list), twoSize, NULL, NULL, 0, &owner)
		== kCMSampleBufferError_InvalidMediaFormat);
	CFRelease(sbuf);
	CFRelease(noChannels);
	CFRelease(planarData);
	CFRelease(aac);
	CFRelease(planarFormat);
	CFRelease(interleavedFormat);
}

static void test_copy_pcm(void)
{
	CMFormatDescriptionRef interleavedFormat = stereo(false, kAudioFormatLinearPCM);
	CMFormatDescriptionRef planarFormat = stereo(true, kAudioFormatLinearPCM);
	CMBlockBufferRef block = blockOf(interleaved, 16);
	int16_t out[8] = { 0 }, out2[4] = { 0 };

	CMSampleBufferRef sbuf = sampleBuffer(block, true, interleavedFormat);
	BufferList one = { 1, { { 2, 16, out } } };
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 0, 4, LIST(one)) == noErr && memcmp(out, interleaved, 16) == 0);
	// the buffers have to be of the size of the frames
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 1, 2, LIST(one)) == kCMSampleBufferError_RequiredParameterMissing);
	one.mBuffers[0].mDataByteSize = 8;
	memset(out, 0, sizeof(out));
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 1, 2, LIST(one)) == noErr);
	CHECK(memcmp(out, interleaved + 2, 8) == 0 && out[4] == 0);
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 3, 2, LIST(one)) == kCMSampleBufferError_SampleIndexOutOfRange);
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 4, 0, LIST(one)) == kCMSampleBufferError_SampleIndexOutOfRange);
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 1, 0, LIST(one)) == kCMSampleBufferError_RequiredParameterMissing);
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, -1, 2, LIST(one)) == kCMBlockBufferBadOffsetParameterErr);
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 1, -1, LIST(one)) == kCMSampleBufferError_RequiredParameterMissing);
	CFRelease(sbuf);

	sbuf = sampleBuffer(block, false, interleavedFormat);
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 1, 2, LIST(one)) == kCMSampleBufferError_BufferNotReady);
	CFRelease(sbuf);
	sbuf = sampleBuffer(NULL, true, interleavedFormat);
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 1, 2, LIST(one)) == kCMSampleBufferError_BufferNotReady);
	CFRelease(sbuf);
	CMFormatDescriptionRef aac = stereo(false, kAudioFormatMPEG4AAC);
	sbuf = sampleBuffer(block, true, aac);
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 1, 2, LIST(one)) == kCMSampleBufferError_InvalidSampleData);
	CFRelease(sbuf);
	CFRelease(aac);
	CFRelease(block);

	block = blockOf(planar, 16);
	sbuf = sampleBuffer(block, true, planarFormat);
	BufferList two = { 2, { { 1, 4, out }, { 1, 4, out2 } } };
	CHECK(CMSampleBufferCopyPCMDataIntoAudioBufferList(sbuf, 1, 2, LIST(two)) == noErr);
	CHECK(memcmp(out, left + 1, 4) == 0 && memcmp(out2, right + 1, 4) == 0 && out2[2] == 0);
	CFRelease(sbuf);
	CFRelease(block);
	CFRelease(planarFormat);
	CFRelease(interleavedFormat);
}

static void test_copy_with_new_timing(void)
{
	CMBlockBufferRef block = blockOf(interleaved, 16);
	CMSampleTimingInfo times[4];
	for (int i = 0; i < 4; i++)
		times[i] = (CMSampleTimingInfo){ CMTimeMake(1, 30), CMTimeMake(100 + i, 30), kCMTimeInvalid };

	CMSampleBufferRef sbuf = sampleBuffer(block, true, NULL), copy = NULL;
	CMSetAttachment(sbuf, CFSTR("propagated"), CFSTR("a"), kCMAttachmentMode_ShouldPropagate);
	CMSetAttachment(sbuf, CFSTR("local"), CFSTR("b"), kCMAttachmentMode_ShouldNotPropagate);
	CFMutableDictionaryRef second = (CFMutableDictionaryRef)CFArrayGetValueAtIndex(
		CMSampleBufferGetSampleAttachmentsArray(sbuf, true), 1);
	CFDictionarySetValue(second, kCMSampleAttachmentKey_NotSync, kCFBooleanTrue);
	CHECK(CMSampleBufferCreateCopyWithNewTiming(NULL, sbuf, 4, times, &copy) == noErr);
	CHECK(CMSampleBufferGetDataBuffer(copy) == block && CMSampleBufferDataIsReady(copy));
	CHECK(CMSampleBufferGetNumSamples(copy) == 4);
	CHECK(CMSampleBufferGetPresentationTimeStamp(copy).value == 100 && CMSampleBufferGetPresentationTimeStamp(sbuf).value == 0);
	CHECK(CMGetAttachment(copy, CFSTR("propagated"), NULL) != NULL && CMGetAttachment(copy, CFSTR("local"), NULL) == NULL);
	// the sample attachments are copied, not shared
	CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(copy, false);
	CHECK(attachments != NULL && CFArrayGetCount(attachments) == 4);
	CFDictionarySetValue(second, CFSTR("later"), kCFBooleanTrue);
	CHECK(attachments != NULL && CFDictionaryGetCount(CFArrayGetValueAtIndex(attachments, 1)) == 1);
	CFRelease(copy);

	CHECK(CMSampleBufferCreateCopyWithNewTiming(NULL, sbuf, 0, NULL, &copy) == noErr);
	CHECK(CMTIME_IS_INVALID(CMSampleBufferGetPresentationTimeStamp(copy)));
	CFRelease(copy);
	CHECK(CMSampleBufferCreateCopyWithNewTiming(NULL, sbuf, 2, times, &copy) == kCMSampleBufferError_InvalidEntryCount && copy == NULL);
	CHECK(CMSampleBufferCreateCopyWithNewTiming(NULL, sbuf, 1, NULL, &copy) == kCMSampleBufferError_RequiredParameterMissing);
	CHECK(CMSampleBufferCreateCopyWithNewTiming(NULL, NULL, 1, times, &copy) == kCMSampleBufferError_RequiredParameterMissing);
	CHECK(CMSampleBufferCreateCopyWithNewTiming(NULL, sbuf, 1, times, NULL) == kCMSampleBufferError_RequiredParameterMissing);
	CFRelease(sbuf);

	// the copy of a buffer that is not ready follows it, but not the other way round
	__block int calls = 0;
	CMSampleBufferMakeDataReadyHandler handler = ^OSStatus(CMSampleBufferRef unused) { calls++; return noErr; };
	CHECK(CMSampleBufferCreateWithMakeDataReadyHandler(NULL, block, false, NULL, 4, 0, NULL, 0, NULL, &sbuf, handler) == noErr);
	CHECK(CMSampleBufferCreateCopyWithNewTiming(NULL, sbuf, 1, times, &copy) == noErr && !CMSampleBufferDataIsReady(copy));
	CHECK(CMSampleBufferMakeDataReady(copy) == noErr && calls == 1);
	CHECK(CMSampleBufferDataIsReady(copy) && CMSampleBufferDataIsReady(sbuf));
	CFRelease(copy);
	CFRelease(sbuf);

	sbuf = sampleBuffer(block, false, NULL);
	CHECK(CMSampleBufferCreateCopyWithNewTiming(NULL, sbuf, 1, times, &copy) == noErr);
	CHECK(CMSampleBufferSetDataReady(copy) == noErr && CMSampleBufferDataIsReady(copy) && !CMSampleBufferDataIsReady(sbuf));
	CFRelease(copy);
	OSStatus status = noErr;
	CHECK(CMSampleBufferCreateCopyWithNewTiming(NULL, sbuf, 1, times, &copy) == noErr);
	CHECK(CMSampleBufferSetDataFailed(sbuf, -9) == noErr);
	CHECK(CMSampleBufferHasDataFailed(copy, &status) && status == -9 && CMSampleBufferMakeDataReady(copy) == -9);
	CFRelease(sbuf);
	CHECK(CMSampleBufferHasDataFailed(copy, NULL));
	CFRelease(copy);
	CFRelease(block);
}

// a range of samples refers to the same bytes and starts at the time of its first sample
// The errors, the empty range and the planar copy are as observed on macOS 26.7.3 through the public API.
static void test_copy_for_range(void)
{
	CMBlockBufferRef block = blockOf(interleaved, 16);
	CMFormatDescriptionRef format = stereo(false, kAudioFormatLinearPCM), planarFormat = stereo(true, kAudioFormatLinearPCM);
	size_t frameSize = 4;
	CMSampleBufferRef sbuf = NULL, copy = NULL, none = NULL;
	CHECK(CMSampleBufferCreate(NULL, block, true, NULL, NULL, format, 4, 1, &audioTiming, 1, &frameSize, &sbuf) == noErr);
	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(1, 2), &copy) == noErr);
	CHECK(CMSampleBufferGetNumSamples(copy) == 2 && CMSampleBufferGetPresentationTimeStamp(copy).value == 1);
	CHECK(CMSampleBufferDataIsReady(copy));
#ifdef DARLING
	// a ready copy does not hold on to its original
	CHECK(CFGetRetainCount(sbuf) == 1);
#endif
	int16_t bytes[4] = { 0 };
	CMBlockBufferRef data = CMSampleBufferGetDataBuffer(copy);
	CHECK(CMBlockBufferGetDataLength(data) == 8 && CMBlockBufferCopyDataBytes(data, 0, 8, bytes) == noErr);
	CHECK(memcmp(bytes, interleaved + 2, 8) == 0);
	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(3, 2), &none)
		== kCMSampleBufferError_SampleIndexOutOfRange && none == NULL);
	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(4, 0), &none)
		== kCMSampleBufferError_SampleIndexOutOfRange && none == NULL);
	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(1, 0), &none) == noErr);
	CHECK(none != NULL && CMSampleBufferGetNumSamples(none) == 0 && CMSampleBufferGetDataBuffer(none) == NULL);
	if (none != NULL)
		CFRelease(none);
	none = NULL;
	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, NULL, CFRangeMake(0, 1), &none)
		== kCMSampleBufferError_RequiredParameterMissing);
	CFRelease(copy);
	// no attachments here, so that a range let through shows as a failed check
	const CFRange outside[3] = { { -1, 2 }, { 1, -1 }, { 1, LONG_MAX } };
	for (int i = 0; i < 3; i++)
		CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, outside[i], &none)
			== kCMSampleBufferError_SampleIndexOutOfRange && none == NULL);
	CFRelease(sbuf);
	// the copy of a buffer that is not ready follows it
	CHECK(CMSampleBufferCreate(NULL, block, false, NULL, NULL, format, 4, 1, &audioTiming, 1, &frameSize, &sbuf) == noErr);
	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(1, 2), &copy) == noErr);
	CHECK(!CMSampleBufferDataIsReady(copy));
	CHECK(CMSampleBufferSetDataReady(sbuf) == noErr && CMSampleBufferDataIsReady(copy));
	CFRelease(copy);
	CFRelease(sbuf);
	sbuf = NULL;
	CHECK(CMSampleBufferCreate(NULL, block, true, NULL, NULL, planarFormat, 4, 1, &audioTiming, 1, &frameSize, &sbuf) == noErr);
	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(1, 2), &copy) == noErr);
	CHECK(CMSampleBufferGetNumSamples(copy) == 2);
	CFRelease(copy);
	CFRelease(sbuf);
	CFRelease(planarFormat);
	CFRelease(format);
	CFRelease(block);
}

// the samples of the range (2, 2) of the buffer below, one at a time
static OSStatus checkRangeSample(CMSampleBufferRef sample, CMItemCount index, void *count)
{
	int number = (int)index + 3;
	CHECK(CMSampleBufferGetTotalSampleSize(sample) == 2 * number);
	CHECK(CMSampleBufferGetPresentationTimeStamp(sample).value == 100 * number);
	CHECK(CMSampleBufferGetDecodeTimeStamp(sample).value == 10 * number);
	CHECK(CMSampleBufferGetDuration(sample).value == number);
	++*(int *)count;
	return noErr;
}

// four samples that differ in size and timing, with a mark on the third
static void test_copy_for_range_entries(void)
{
	uint8_t source[20], bytes[14] = { 0 };
	for (int i = 0; i < 20; i++)
		source[i] = i;
	CMBlockBufferRef block = blockOf(source, 20);
	static const size_t sizes[4] = { 2, 4, 6, 8 };
	CMSampleTimingInfo timings[4];
	for (int i = 0; i < 4; i++)
		timings[i] = (CMSampleTimingInfo){ CMTimeMake(i + 1, 1000), CMTimeMake(100 * (i + 1), 1000),
			CMTimeMake(10 * (i + 1), 1000) };
	CMSampleBufferRef sbuf = NULL, copy = NULL;
	CHECK(CMSampleBufferCreate(NULL, block, true, NULL, NULL, NULL, 4, 4, timings, 4, sizes, &sbuf) == noErr);
	CFArrayRef marks = CMSampleBufferGetSampleAttachmentsArray(sbuf, true);
	CFDictionarySetValue((CFMutableDictionaryRef)CFArrayGetValueAtIndex(marks, 2), CFSTR("mark"), kCFBooleanTrue);
	CMSetAttachment(sbuf, CFSTR("passed on"), kCFBooleanTrue, kCMAttachmentMode_ShouldPropagate);
	CMSetAttachment(sbuf, CFSTR("kept"), kCFBooleanTrue, kCMAttachmentMode_ShouldNotPropagate);

	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(2, 2), &copy) == noErr);
	CHECK(CMSampleBufferGetNumSamples(copy) == 2 && CMSampleBufferGetTotalSampleSize(copy) == 14);
	int seen = 0;
	CHECK(CMSampleBufferCallForEachSample(copy, checkRangeSample, &seen) == noErr && seen == 2);
	marks = CMSampleBufferGetSampleAttachmentsArray(copy, false);
	CHECK(marks != NULL && CFArrayGetCount(marks) == 2);
	CHECK(marks != NULL && CFDictionaryContainsKey(CFArrayGetValueAtIndex(marks, 0), CFSTR("mark")));
	CHECK(marks != NULL && !CFDictionaryContainsKey(CFArrayGetValueAtIndex(marks, 1), CFSTR("mark")));
	CHECK(CMGetAttachment(copy, CFSTR("passed on"), NULL) == kCFBooleanTrue);
	CHECK(CMGetAttachment(copy, CFSTR("kept"), NULL) == NULL);

	CMBlockBufferRef data = CMSampleBufferGetDataBuffer(copy);
	CHECK(CMBlockBufferGetDataLength(data) == 14 && CMBlockBufferCopyDataBytes(data, 0, 14, bytes) == noErr);
	CHECK(memcmp(bytes, source + 6, 14) == 0);
	// the copy refers to the bytes of the original
	const uint8_t changed = 200;
	CHECK(CMBlockBufferReplaceDataBytes(&changed, block, 6, 1) == noErr);
	CHECK(CMBlockBufferCopyDataBytes(data, 0, 1, bytes) == noErr && bytes[0] == 200);
	CFRelease(copy);
	copy = NULL;

	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(0, 1), NULL)
		== kCMSampleBufferError_RequiredParameterMissing);
	CFRelease(sbuf);

	// a buffer with data needs the sizes, for all of its samples too
	sbuf = sampleBuffer(block, true, NULL);
	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(1, 2), &copy)
		== kCMSampleBufferError_BufferHasNoSampleSizes && copy == NULL);
	CHECK(CMSampleBufferCopySampleBufferForRange(NULL, sbuf, CFRangeMake(0, 4), &copy)
		== kCMSampleBufferError_BufferHasNoSampleSizes && copy == NULL);
	CFRelease(sbuf);
	CFRelease(block);
}

int main(void)
{
	test_readiness();
	test_make_data_ready_handler();
	test_set_data_buffer();
	test_image_sample_size();
	test_set_from_audio_buffer_list();
	test_get_audio_buffer_list();
	test_copy_pcm();
	test_copy_with_new_timing();
	test_copy_for_range();
	test_copy_for_range_entries();
	if (failures == 0)
		printf("PASS\n");
	return failures;
}
