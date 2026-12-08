/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// A PowerPC program that uses AudioFile, ExtAudioFile and AudioConverter (Mac OS X 10.5 API) on big-endian data: an AIFF
// file, whose samples are big-endian like the program's own, a WAVE file, whose samples are little-endian and have to be
// swapped, a conversion to native floating-point samples, and a conversion of mu-law (a codec the host's FFmpeg decodes,
// whose output is little-endian) to the program's 16-bit integers.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreServices/CoreServices.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define FRAMES 4410
#define RATE 44100.0

static int g_failed;

static void expect(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		g_failed = 1;
}

static SInt16 sampleAt(int frame, int channel)
{
	return (SInt16)(((frame * 7) % 20011) - 10005 + channel);
}

static AudioStreamBasicDescription pcm16(UInt32 flags)
{
	AudioStreamBasicDescription f;
	memset(&f, 0, sizeof(f));
	f.mSampleRate = RATE;
	f.mFormatID = kAudioFormatLinearPCM;
	f.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked | flags;
	f.mBytesPerPacket = f.mBytesPerFrame = 4;
	f.mFramesPerPacket = 1;
	f.mChannelsPerFrame = 2;
	f.mBitsPerChannel = 16;
	return f;
}

static CFURLRef urlFor(const char* path)
{
	return CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*)path, strlen(path), false);
}

// Writes the samples to a file of the type; the samples are in the byte order of the file's format
static int writeFile(const char* path, AudioFileTypeID type, const AudioStreamBasicDescription* format, const SInt16* samples)
{
	CFURLRef url = urlFor(path);
	AudioFileID file = NULL;
	OSStatus s = AudioFileCreateWithURL(url, type, format, kAudioFileFlags_EraseFile, &file);
	CFRelease(url);
	if (s != noErr || file == NULL)
		return -1;
	UInt32 packets = FRAMES;
	s = AudioFileWritePackets(file, false, FRAMES * 4, NULL, 0, &packets, samples);
	AudioFileClose(file);
	return s == noErr && packets == FRAMES ? 0 : -2;
}

static void testFile(const char* path, AudioFileTypeID type, int fileIsBigEndian)
{
	const int hostBig = (kAudioFormatFlagsNativeEndian & kAudioFormatFlagIsBigEndian) != 0;
	const AudioStreamBasicDescription format = pcm16(fileIsBigEndian ? kAudioFormatFlagIsBigEndian : 0);
	SInt16* samples = malloc(FRAMES * 4);
	for (int i = 0; i < FRAMES; i++)
		for (int c = 0; c < 2; c++) {
			SInt16 v = sampleAt(i, c);
			// the file's order: swapped when it differs from the program's
			samples[i * 2 + c] = fileIsBigEndian == hostBig ? v : (SInt16)__builtin_bswap16((UInt16)v);
		}
	expect(writeFile(path, type, &format, samples) == 0, "AudioFileCreateWithURL, AudioFileWritePackets");
	free(samples);

	CFURLRef url = urlFor(path);
	AudioFileID file = NULL;
	expect(AudioFileOpenURL(url, kAudioFileReadPermission, 0, &file) == noErr && file != NULL, "AudioFileOpenURL");
	AudioStreamBasicDescription back;
	UInt32 size = sizeof(back);
	expect(AudioFileGetProperty(file, kAudioFilePropertyDataFormat, &size, &back) == noErr && back.mSampleRate == RATE &&
		back.mChannelsPerFrame == 2 && back.mBitsPerChannel == 16 &&
		((back.mFormatFlags & kAudioFormatFlagIsBigEndian) != 0) == fileIsBigEndian, "the data format (byte order of the file)");
	UInt64 count = 0;
	size = sizeof(count);
	expect(AudioFileGetProperty(file, kAudioFilePropertyAudioDataPacketCount, &size, &count) == noErr && count == FRAMES,
		"the packet count");
	SInt16* raw = malloc(FRAMES * 4);
	UInt32 bytes = FRAMES * 4, packets = FRAMES;
	expect(AudioFileReadPacketData(file, false, &bytes, NULL, 0, &packets, raw) == noErr && packets == FRAMES, "AudioFileReadPacketData");
	int wrong = 0;
	for (int i = 0; i < FRAMES * 2; i++) {
		SInt16 v = fileIsBigEndian == hostBig ? raw[i] : (SInt16)__builtin_bswap16((UInt16)raw[i]);
		if (v != sampleAt(i / 2, i % 2))
			wrong++;
	}
	expect(wrong == 0, "the samples as written");
	free(raw);
	AudioFileClose(file);

	// the same through ExtAudioFile, as native floating-point numbers
	ExtAudioFileRef ext = NULL;
	expect(ExtAudioFileOpenURL(url, &ext) == noErr && ext != NULL, "ExtAudioFileOpenURL");
	CFRelease(url);
	AudioStreamBasicDescription client;
	memset(&client, 0, sizeof(client));
	client.mSampleRate = RATE;
	client.mFormatID = kAudioFormatLinearPCM;
	client.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
	client.mBytesPerPacket = client.mBytesPerFrame = 8;
	client.mFramesPerPacket = 1;
	client.mChannelsPerFrame = 2;
	client.mBitsPerChannel = 32;
	expect(ExtAudioFileSetProperty(ext, kExtAudioFileProperty_ClientDataFormat, sizeof(client), &client) == noErr,
		"the client data format");
	float* floats = malloc(FRAMES * 8);
	AudioBufferList list;
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = 2;
	list.mBuffers[0].mDataByteSize = FRAMES * 8;
	list.mBuffers[0].mData = floats;
	UInt32 frames = FRAMES;
	expect(ExtAudioFileRead(ext, &frames, &list) == noErr && frames == FRAMES, "ExtAudioFileRead");
	wrong = 0;
	for (int i = 0; i < FRAMES * 2; i++)
		if (fabsf(floats[i] - sampleAt(i / 2, i % 2) / 32768.0f) > 1e-4f)
			wrong++;
	expect(wrong == 0, "the samples as floating-point numbers");
	free(floats);
	ExtAudioFileDispose(ext);
}

struct feed { const UInt8* data; UInt32 packets; int done; AudioStreamPacketDescription desc[1]; };

static OSStatus feedProc(AudioConverterRef converter, UInt32* packets, AudioBufferList* data,
	AudioStreamPacketDescription** descriptions, void* userData)
{
	struct feed* f = userData;
	if (f->done) {
		*packets = 0;
		return noErr;
	}
	f->done = 1;
	*packets = f->packets;
	data->mNumberBuffers = 1;
	data->mBuffers[0].mNumberChannels = 1;
	data->mBuffers[0].mDataByteSize = f->packets;
	data->mBuffers[0].mData = (void*)f->data;
	return noErr;
}

static void testMuLaw(void)
{
	AudioStreamBasicDescription in;
	memset(&in, 0, sizeof(in));
	in.mSampleRate = 8000;
	in.mFormatID = kAudioFormatULaw;
	in.mBytesPerPacket = 1;
	in.mFramesPerPacket = 1;
	in.mChannelsPerFrame = 1;
	in.mBitsPerChannel = 8;
	AudioStreamBasicDescription out = pcm16(kAudioFormatFlagsNativeEndian);
	out.mSampleRate = 8000;
	out.mChannelsPerFrame = 1;
	out.mBytesPerPacket = out.mBytesPerFrame = 2;
	AudioConverterRef converter = NULL;
	expect(AudioConverterNew(&in, &out, &converter) == noErr && converter != NULL, "AudioConverterNew (mu-law to 16-bit)");
	if (converter == NULL)
		return;
	// G.711 mu-law: 0xFF is zero, 0x00 the most negative and 0x80 the most positive value (-32124 and 32124)
	const UInt8 codes[4] = { 0xFF, 0x00, 0x80, 0xFF };
	struct feed f = { codes, 4, 0 };
	SInt16 pcm[8] = { 0 };
	AudioBufferList list;
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = 1;
	list.mBuffers[0].mDataByteSize = sizeof(pcm);
	list.mBuffers[0].mData = pcm;
	UInt32 packets = 4;
	OSStatus s = AudioConverterFillComplexBuffer(converter, feedProc, &f, &packets, &list, NULL);
	printf("mu-law: status %d, %u packets: %d %d %d %d\n", (int)s, (unsigned)packets, pcm[0], pcm[1], pcm[2], pcm[3]);
	expect(packets == 4 && pcm[0] == 0 && pcm[1] == -32124 && pcm[2] == 32124 && pcm[3] == 0, "the decoded samples");
	AudioConverterDispose(converter);
}

int main(int argc, char** argv)
{
	const char* dir = argc > 1 ? argv[1] : "/tmp";
	char path[1024];
	snprintf(path, sizeof(path), "%s/ppc_audiofile.aiff", dir);
	testFile(path, kAudioFileAIFFType, 1);
	unlink(path);
	snprintf(path, sizeof(path), "%s/ppc_audiofile.wav", dir);
	testFile(path, kAudioFileWAVEType, 0);
	unlink(path);
	testMuLaw();

	CFURLRef url = urlFor("/nonexistent/none.wav");
	AudioFileID file = NULL;
	expect(AudioFileOpenURL(url, kAudioFileReadPermission, 0, &file) != noErr, "a missing file does not open");
	CFRelease(url);
	printf("%s\n", g_failed ? "FAIL" : "PASS");
	return g_failed;
}
