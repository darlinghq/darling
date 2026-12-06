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

// An i386 program that decodes a small audio file and a small H.264 stream: the in-process i386 bridge's media path
// (AudioToolbox and VideoToolbox calling the host's FFmpeg libraries).
//
// - The audio file is a 1 s 440 Hz sine at 44100 Hz in AAC (any container AudioFile opens). ExtAudioFile reads it as
//   48000 Hz float PCM, which takes the AAC decoder and a sample rate conversion; the result must have the tone's
//   length, level and frequency.
// - The video is an Annex B H.264 stream of 64x64 frames of one colour. VideoToolbox decodes each frame to 32BGRA; the
//   frames' centre pixel must have that colour.
//
// Make the inputs with the host's ffmpeg:
//   ffmpeg -f lavfi -i sine=frequency=440:duration=1:sample_rate=44100 -c:a aac tone.m4a
//   ffmpeg -f lavfi -i color=c=0xff0000:s=64x64:d=0.2:r=25 -c:v libx264 -pix_fmt yuv420p -f h264 red.h264
// Build (host clang and ld64, Darling's SDK, linking the installed frameworks by path):
//   clang -target i386-apple-macos10.13 -isysroot $SDK -iframework $SDK/System/Library/Frameworks/CoreServices.framework/Frameworks \
//       -iframework $SDK/System/Library/Frameworks/ApplicationServices.framework/Frameworks -Wall -o decode32 i386_media_decode.c \
//       .../AudioToolbox .../VideoToolbox .../CoreMedia .../CoreVideo .../CoreFoundation .../libSystem.B.dylib
// Run:
//   darling shell /Volumes/SystemRoot/path/to/decode32 /Volumes/SystemRoot/path/to/tone.m4a \
//       /Volumes/SystemRoot/path/to/red.h264 ff0000
#include <AudioToolbox/ExtendedAudioFile.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CVPixelBuffer.h>
#include <VideoToolbox/VTDecompressionSession.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failed;

static void expect(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		g_failed = 1;
}

static void decode_audio(const char* path)
{
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*)path, strlen(path), false);
	ExtAudioFileRef file = NULL;
	OSStatus s = ExtAudioFileOpenURL(url, &file);
	CFRelease(url);
	printf("ExtAudioFileOpenURL: %d\n", (int)s);
	expect(s == noErr && file != NULL, "the audio file opens");
	if (file == NULL)
		return;
	AudioStreamBasicDescription in;
	UInt32 size = sizeof(in);
	s = ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileDataFormat, &size, &in);
	printf("file format: %.0f Hz, '%c%c%c%c', %u channel(s)\n", in.mSampleRate, (char)(in.mFormatID >> 24),
		(char)(in.mFormatID >> 16), (char)(in.mFormatID >> 8), (char)in.mFormatID, (unsigned)in.mChannelsPerFrame);
	expect(s == noErr && in.mFormatID == kAudioFormatMPEG4AAC, "it is AAC");

	const double rate = 48000;
	AudioStreamBasicDescription out = { rate, kAudioFormatLinearPCM,
		kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 4, 1, 4, 1, 32, 0 };
	s = ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat, sizeof(out), &out);
	expect(s == noErr, "48000 Hz float client format");

	static float samples[2 * 48000];
	UInt32 total = 0;
	for (;;) {
		UInt32 frames = 4096;
		if (total + frames > sizeof(samples) / sizeof(samples[0]))
			frames = sizeof(samples) / sizeof(samples[0]) - total;
		AudioBufferList list = { 1, { { 1, frames * 4, samples + total } } };
		s = ExtAudioFileRead(file, &frames, &list);
		if (s != noErr || frames == 0)
			break;
		total += frames;
	}
	ExtAudioFileDispose(file);
	printf("read status %d, %u frames (%.3f s)\n", (int)s, (unsigned)total, total / rate);
	expect(s == noErr && total > 0.95 * rate && total < 1.1 * rate, "about one second of audio");

	// level and frequency of the middle half
	double sum = 0;
	unsigned crossings = 0;
	const UInt32 from = total / 4, to = 3 * total / 4;
	for (UInt32 i = from; i < to; i++) {
		sum += samples[i] * samples[i];
		if (i > from && (samples[i - 1] < 0) != (samples[i] < 0))
			crossings++;
	}
	const double rms = to > from ? sqrt(sum / (to - from)) : 0;
	const double freq = to > from ? crossings / 2.0 / ((to - from) / rate) : 0;
	printf("rms %.3f, frequency %.1f Hz\n", rms, freq);
	// lavfi's sine has an amplitude of 1/8
	expect(rms > 0.05 && rms < 0.15, "the tone's level");
	expect(fabs(freq - 440) < 5, "the tone's frequency");
}

struct video_state {
	int frames;
	int bad;
	uint8_t want[3]; // R, G, B
};

static void decoded(void* refcon, void* frameRefcon, OSStatus status, VTDecodeInfoFlags flags, CVImageBufferRef image,
	CMTime pts, CMTime duration)
{
	struct video_state* v = refcon;
	if (status != noErr || image == NULL) {
		printf("frame: status %d\n", (int)status);
		v->bad++;
		return;
	}
	CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
	const uint8_t* base = CVPixelBufferGetBaseAddress(image);
	const size_t stride = CVPixelBufferGetBytesPerRow(image);
	const size_t w = CVPixelBufferGetWidth(image), h = CVPixelBufferGetHeight(image);
	const OSType format = CVPixelBufferGetPixelFormatType(image);
	const uint8_t* p = base ? base + (h / 2) * stride + (w / 2) * 4 : NULL;
	int ok = format == kCVPixelFormatType_32BGRA && w == 64 && h == 64 && p != NULL;
	if (ok)
		for (int c = 0; c < 3; c++)
			ok &= abs((int)p[2 - c] - (int)v->want[c]) <= 24;
	if (v->frames == 0 || !ok)
		printf("frame %d: %zux%zu '%c%c%c%c', centre %02x%02x%02x\n", v->frames, w, h, (char)(format >> 24),
			(char)(format >> 16), (char)(format >> 8), (char)format, p ? p[2] : 0, p ? p[1] : 0, p ? p[0] : 0);
	CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
	if (!ok)
		v->bad++;
	v->frames++;
}

// The next NAL unit of an Annex B stream after *at: its start and length; false at the end
static int next_nal(const uint8_t* data, size_t size, size_t* at, const uint8_t** nal, size_t* len)
{
	size_t i = *at;
	while (i + 3 <= size && !(data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1))
		i++;
	if (i + 3 > size)
		return 0;
	i += 3;
	size_t j = i;
	while (j + 3 <= size && !(data[j] == 0 && data[j + 1] == 0 && (data[j + 2] == 1 || (data[j + 2] == 0 &&
		j + 3 < size && data[j + 3] == 1))))
		j++;
	if (j + 3 > size)
		j = size;
	*nal = data + i;
	*len = j - i;
	*at = j;
	return 1;
}

static void decode_video(const char* path, const char* colour)
{
	FILE* f = fopen(path, "rb");
	expect(f != NULL, "the video file opens");
	if (f == NULL)
		return;
	static uint8_t data[1 << 20];
	const size_t size = fread(data, 1, sizeof(data), f);
	fclose(f);

	struct video_state v = { 0, 0, { 0, 0, 0 } };
	unsigned rgb = (unsigned)strtoul(colour, NULL, 16);
	v.want[0] = rgb >> 16;
	v.want[1] = rgb >> 8;
	v.want[2] = rgb;

	const uint8_t* sps = NULL;
	const uint8_t* pps = NULL;
	size_t sps_len = 0, pps_len = 0, at = 0, len;
	const uint8_t* nal;
	while (next_nal(data, size, &at, &nal, &len)) {
		if ((nal[0] & 0x1f) == 7 && sps == NULL) {
			sps = nal;
			sps_len = len;
		} else if ((nal[0] & 0x1f) == 8 && pps == NULL) {
			pps = nal;
			pps_len = len;
		}
	}
	expect(sps != NULL && pps != NULL, "parameter sets in the stream");
	if (sps == NULL || pps == NULL)
		return;
	// the parameter sets as an avcC atom (ISO/IEC 14496-15) in the description's sample description extensions
	uint8_t avcc[1024];
	size_t n = 0;
	if (sps_len < 4 || 11 + sps_len + pps_len > sizeof(avcc))
		return;
	avcc[n++] = 1;
	avcc[n++] = sps[1];
	avcc[n++] = sps[2];
	avcc[n++] = sps[3];
	avcc[n++] = 0xff; // 4-byte lengths
	avcc[n++] = 0xe1; // one SPS
	avcc[n++] = sps_len >> 8;
	avcc[n++] = sps_len;
	memcpy(avcc + n, sps, sps_len);
	n += sps_len;
	avcc[n++] = 1;    // one PPS
	avcc[n++] = pps_len >> 8;
	avcc[n++] = pps_len;
	memcpy(avcc + n, pps, pps_len);
	n += pps_len;
	CFDataRef atom = CFDataCreate(NULL, avcc, n);
	const void* atom_keys[1] = { CFSTR("avcC") };
	const void* atom_values[1] = { atom };
	CFDictionaryRef atoms = CFDictionaryCreate(NULL, atom_keys, atom_values, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	const void* ext_keys[1] = { CFSTR("SampleDescriptionExtensionAtoms") };
	const void* ext_values[1] = { atoms };
	CFDictionaryRef extensions = CFDictionaryCreate(NULL, ext_keys, ext_values, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFRelease(atoms);
	CFRelease(atom);
	CMVideoFormatDescriptionRef desc = NULL;
	OSStatus s = CMVideoFormatDescriptionCreate(NULL, kCMVideoCodecType_H264, 64, 64, extensions, &desc);
	CFRelease(extensions);
	expect(s == noErr && desc != NULL, "a format description from them");
	if (desc == NULL)
		return;

	int32_t bgra = kCVPixelFormatType_32BGRA;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &bgra);
	const void* keys[1] = { kCVPixelBufferPixelFormatTypeKey };
	const void* values[1] = { number };
	CFDictionaryRef attrs = CFDictionaryCreate(NULL, keys, values, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFRelease(number);
	VTDecompressionOutputCallbackRecord cb = { decoded, &v };
	VTDecompressionSessionRef session = NULL;
	s = VTDecompressionSessionCreate(NULL, desc, NULL, attrs, &cb, &session);
	CFRelease(attrs);
	expect(s == noErr && session != NULL, "a decompression session");
	if (session == NULL)
		return;

	int sent = 0;
	at = 0;
	while (next_nal(data, size, &at, &nal, &len)) {
		const int type = nal[0] & 0x1f;
		if (type != 1 && type != 5)
			continue;
		// one slice per frame: a sample of one length-prefixed NAL unit
		uint8_t* sample = malloc(len + 4);
		sample[0] = len >> 24;
		sample[1] = len >> 16;
		sample[2] = len >> 8;
		sample[3] = len;
		memcpy(sample + 4, nal, len);
		CMBlockBufferRef block = NULL;
		CMSampleBufferRef buffer = NULL;
		const size_t sample_size = len + 4;
		CMSampleTimingInfo timing = { CMTimeMake(1, 25), CMTimeMake(sent, 25), kCMTimeInvalid };
		s = CMBlockBufferCreateWithMemoryBlock(NULL, sample, len + 4, kCFAllocatorMalloc, NULL, 0, len + 4, 0, &block);
		if (s == noErr)
			s = CMSampleBufferCreate(NULL, block, true, NULL, NULL, desc, 1, 1, &timing, 1, &sample_size, &buffer);
		if (s == noErr)
			s = VTDecompressionSessionDecodeFrame(session, buffer, 0, NULL, NULL);
		if (s != noErr)
			printf("frame %d: %d\n", sent, (int)s);
		if (buffer)
			CFRelease(buffer);
		if (block)
			CFRelease(block);
		sent++;
	}
	VTDecompressionSessionFinishDelayedFrames(session);
	VTDecompressionSessionWaitForAsynchronousFrames(session);
	VTDecompressionSessionInvalidate(session);
	CFRelease(session);
	CFRelease(desc);
	printf("video: %d sent, %d decoded, %d wrong\n", sent, v.frames, v.bad);
	expect(sent > 0 && v.frames == sent && v.bad == 0, "every frame decoded, in its colour");
}

int main(int argc, char** argv)
{
	if (argc != 4) {
		fprintf(stderr, "usage: %s <audio file> <h264 stream> <rrggbb>\n", argv[0]);
		return 2;
	}
	setvbuf(stdout, NULL, _IONBF, 0);
	decode_audio(argv[1]);
	decode_video(argv[2], argv[3]);
	printf("%s\n", g_failed ? "FAIL" : "PASS");
	return g_failed;
}
