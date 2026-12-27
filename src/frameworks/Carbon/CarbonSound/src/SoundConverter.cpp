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

// Sound converters: conversion between linear PCM formats ('raw ', 'twos', 'sowt', 'fl32', 'fl64',
// 'in24', 'in32'), mono and stereo, the logarithmic 'ulaw' and 'alaw' and between sample rates.
// 32-bit only, as in the public Sound Manager. 'ima4' and the MACE formats are not converted.
//
// QDesign Music ('QDMC', 'QDM2') input is decompressed too. Layering: the decoding is that of AudioToolbox's
// AudioConverter (kAudioFormatQDesign, kAudioFormatQDesign2), whose decoder needs the atoms of the sound description
// that the QuickTime and Sound Manager documentation give to a converter with
// SoundConverterSetInfo(siDecompressionParams): the infoPtr is a Handle holding them, either alone or inside their
// 'wave' atom. The frames of a compressed input are its packets (sampleCount of SoundComponentData, inputFrames of
// the buffer routines); a packet's size is stated by the atoms. The decompressed samples are then converted like linear
// PCM. Without valid parameters, SoundConverterBeginConversion and the conversion routines return siInvalidCompression.
//
// Observed on macOS 10.14.4 (i386, tier 2): vd-upstream/mac-probes/rl1207-host6/sound/sp5.c, sp5b.c, sp6.c.
// Test: tests/src/sound_manager_converter.c

#include <CarbonSound/Sound.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudioTypes.h>
#include <algorithm>
#include <math.h>
#include <string.h>
#include <vector>

#if !__LP64__

struct OpaqueSoundConverter
{
	SoundComponentData in, out;
	unsigned inBytes, outBytes; // bytes per sample, per channel
	double ratio;               // output rate / input rate
	UnsignedFixed rate = 0, mult = 0x10000, quality = 0;
	short volume[2] = { 0x0100, 0x0100 };
	SInt32 rolloff = 0;
	SInt32 clock = 0;
	std::vector<uint8_t> pending; // converted frames not yet delivered by SoundConverterFillBuffer
	double position = 0;         // fractional input position for rate conversion
	std::vector<float> history;  // last input frame

	// QDesign Music input: the decoder, once the decompression parameters are set, and the form its output takes
	bool compressed = false;
	AudioConverterRef decoder = nullptr;
	UInt32 packetBytes = 0;      // bytes of an input frame (a packet)
	UInt32 packetFrames = 0;     // frames of audio that a packet decodes to
	bool streamDone = false;     // the input callback has said that it has no more
	OSType pcmFormat;            // the format of the samples that convert() reads
	unsigned pcmBytes;           // its bytes per sample
};

namespace
{

bool isQDesign(OSType f)
{
	return f == kQDesignCompression || f == kQDesign2Compression;
}

bool supported(OSType f)
{
	switch (f)
	{
		case k8BitOffsetBinaryFormat: case k16BitBigEndianFormat: case k16BitLittleEndianFormat:
		case kFloat32Format: case kFloat64Format: case k24BitFormat: case k32BitFormat:
		case kULawCompression: case kALawCompression:
		case kQDesignCompression: case kQDesign2Compression:
			return true;
		default:
			return false;
	}
}

unsigned bytesPerSample(OSType f)
{
	switch (f)
	{
		case k8BitOffsetBinaryFormat: case kULawCompression: case kALawCompression: return 1;
		case k16BitBigEndianFormat: case k16BitLittleEndianFormat: return 2;
		case k24BitFormat: return 3;
		case k32BitFormat: case kFloat32Format: return 4;
		case kFloat64Format: return 8;
	}
	return 0;
}

int16_t ulawDecode(uint8_t u)
{
	u = ~u;
	int t = (((u & 0x0F) << 3) + 0x84) << ((u & 0x70) >> 4);
	return (int16_t) ((u & 0x80) ? (0x84 - t) : (t - 0x84));
}

uint8_t ulawEncode(int16_t s)
{
	// QUIRK: the most negative 16-bit sample encodes as 0x02, not as the clipped maximum 0x00.
	// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
	// vd-upstream/mac-probes/rl1207-host6/sound/sp5.c. Test: tests/src/sound_manager_converter.c
	// (conversion row sowt16->ulaw, input -32768)
	if (s == -32768)
		return 0x02;
	int v = s;
	int sign = 0;
	if (v < 0)
	{
		v = -v;
		sign = 0x80;
	}
	v = std::min(v, 32635) + 0x84;
	int exp = 7;
	for (int mask = 0x4000; (v & mask) == 0 && exp > 0; mask >>= 1)
		exp--;
	return (uint8_t) ~(sign | (exp << 4) | ((v >> (exp + 3)) & 0x0F));
}

int16_t alawDecode(uint8_t a)
{
	a ^= 0x55;
	int t = (a & 0x0F) << 4;
	int seg = (a & 0x70) >> 4;
	if (seg == 0)
		t += 8;
	else
		t = (t + 0x108) << (seg - 1);
	return (int16_t) ((a & 0x80) ? t : -t);
}

uint8_t alawEncode(int16_t s)
{
	int v = s >> 3;
	int mask = 0xD5;
	if (v < 0)
	{
		mask = 0x55;
		v = -v;
	}
	static const int segEnd[8] = { 0x1F, 0x3F, 0x7F, 0xFF, 0x1FF, 0x3FF, 0x7FF, 0xFFF };
	int seg = 0;
	while (seg < 8 && v > segEnd[seg])
		seg++;
	if (seg >= 8)
		return 0x7F ^ mask;
	int a = seg << 4;
	a |= seg < 2 ? (v >> 1) & 0x0F : (v >> seg) & 0x0F;
	return a ^ mask;
}

// One sample as a float in -1..1.
float readSample(OSType f, const uint8_t* p)
{
	switch (f)
	{
		case k8BitOffsetBinaryFormat:
		{
			// QUIRK: an 8-bit sample widens by repeating its bits (0x81 becomes 0x0101, 0x00 becomes 0x8080)
			// instead of being shifted. Not documented. Evidence: black-box observation on macOS 10.14.4
			// i386 (tier 2), vd-upstream/mac-probes/rl1207-host6/sound/sp5.c.
			// Test: tests/src/sound_manager_converter.c (conversion row raw8->twos16)
			int s = (int8_t) (p[0] ^ 0x80);
			return (float) ((s << 8) | (s & 0xFF)) / 32768.0f;
		}
		case kULawCompression: return ulawDecode(p[0]) / 32768.0f;
		case kALawCompression: return alawDecode(p[0]) / 32768.0f;
		case k16BitBigEndianFormat: return (int16_t) ((p[0] << 8) | p[1]) / 32768.0f;
		case k16BitLittleEndianFormat: return (int16_t) (p[0] | (p[1] << 8)) / 32768.0f;
		case k24BitFormat: return (int32_t) (((uint32_t) p[0] << 24) | (p[1] << 16) | (p[2] << 8)) / 2147483648.0f;
		case k32BitFormat: return (int32_t) (((uint32_t) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]) / 2147483648.0f;
		case kFloat32Format:
		{
			uint32_t u = ((uint32_t) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
			float x;
			memcpy(&x, &u, 4);
			return x;
		}
		case kFloat64Format:
		{
			uint64_t u = 0;
			for (int i = 0; i < 8; i++)
				u = (u << 8) | p[i];
			double x;
			memcpy(&x, &u, 8);
			return (float) x;
		}
	}
	return 0;
}

int16_t to16(float x)
{
	return (int16_t) std::max(-32768.0f, std::min(32767.0f, floorf(x * 32768.0f + 0.5f)));
}

// 8-bit offset binary from 16-bit: exact rounding of the 16-bit value, as observed.
uint8_t eight(float x)
{
	int v = (to16(x) + 128) >> 8;
	return (uint8_t) std::max(0, std::min(255, v + 128));
}

void writeSample(OSType f, float x, uint8_t* p)
{
	switch (f)
	{
		case k8BitOffsetBinaryFormat: p[0] = eight(x); return;
		case kULawCompression: p[0] = ulawEncode(to16(x)); return;
		case kALawCompression: p[0] = alawEncode(to16(x)); return;
		case k16BitBigEndianFormat: { int16_t s = to16(x); p[0] = s >> 8; p[1] = s; return; }
		case k16BitLittleEndianFormat: { int16_t s = to16(x); p[0] = s; p[1] = s >> 8; return; }
		case k24BitFormat:
		{
			// QUIRK: 16-bit samples converted to 'in24' and 'in32' repeat their bits in the low part
			// of the wider sample. Not documented. Evidence: black-box observation on macOS 10.14.4
			// i386 (tier 2), vd-upstream/mac-probes/rl1207-host6/sound/sp5.c.
			// Test: tests/src/sound_manager_converter.c (quirk_wide_pcm_repeats_bits)
			uint16_t s = (uint16_t) to16(x);
			p[0] = s >> 8; p[1] = s; p[2] = s >> 8;
			return;
		}
		case k32BitFormat:
		{
			uint16_t s = (uint16_t) to16(x);
			p[0] = s >> 8; p[1] = s; p[2] = s >> 8; p[3] = s;
			return;
		}
		case kFloat32Format:
		{
			float v = x;
			uint32_t u;
			memcpy(&u, &v, 4);
			p[0] = u >> 24; p[1] = u >> 16; p[2] = u >> 8; p[3] = u;
			return;
		}
		case kFloat64Format:
		{
			double v = x;
			uint64_t u;
			memcpy(&u, &v, 8);
			for (int i = 0; i < 8; i++)
				p[i] = (uint8_t) (u >> (56 - 8 * i));
			return;
		}
	}
}

bool validDescription(const SoundComponentData* d, bool input)
{
	if (isQDesign(d->format))
		return input && d->numChannels >= 1 && d->numChannels <= 2;
	return supported(d->format) && d->numChannels >= 1 && d->numChannels <= 2;
}

// QUIRK: 'NONE' (kSoundNotCompressed) as a converter's input or output format stands for uncompressed samples of the sample
// size's layout: unsigned 8 bit for 8, and signed 16 bit in the byte order of the machine for 16 or for a sample size of 0
// (little-endian, 'sowt', in the i386 slice, big-endian, 'twos', in the ppc one). The public documentation only names
// kSoundNotCompressed as the compression type of an uncompressed sound and says nothing of a converter's formats.
// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/wr5/sc_none.c (the byte order
// of the 16 bit samples, the offset binary 8 bit samples, the 0 sample size; the junk format 'ZZZZ' is refused with
// siInvalidCompression). The big-endian reading in the ppc slice is an inference (the byte order of that machine, which a
// Mac observation cannot show). Other sizes stay 'NONE', which is no format.
// Test: tests/src/sound_manager_converter.c (the 'NONE' rows).
SoundComponentData plainLayout(const SoundComponentData* d)
{
	SoundComponentData n = *d;
	if (n.format == kSoundNotCompressed)
	{
		if (n.sampleSize == 8)
			n.format = k8BitOffsetBinaryFormat;
		else if (n.sampleSize == 16 || n.sampleSize == 0)
		{
#ifdef __BIG_ENDIAN__
			n.format = k16BitBigEndianFormat;
#else
			n.format = k16BitLittleEndianFormat;
#endif
			n.sampleSize = 16;
		}
	}
	return n;
}

const OSStatus kNoDataForNow = 'nodt';

// Where the decoder takes its packets from: the input callback of SoundConverterFillBuffer, or the one buffer of
// SoundConverterConvertBuffer.
struct Feed
{
	OpaqueSoundConverter* sc;
	SoundConverterFillBufferDataUPP callback;
	void* refCon;
	const uint8_t* buffer;
	UInt32 bytes;
	bool given;
	bool done;
};

OSStatus feedPackets(AudioConverterRef, UInt32* packets, AudioBufferList* list, AudioStreamPacketDescription** descriptions, void* refCon)
{
	Feed* feed = static_cast<Feed*>(refCon);
	const uint8_t* data = nullptr;
	UInt32 bytes = 0;

	if (descriptions)
		*descriptions = nullptr;
	if (feed->callback)
	{
		if (!feed->done)
		{
			SoundComponentDataPtr component = nullptr;
			if (!InvokeSoundConverterFillBufferDataUPP(&component, feed->refCon, feed->callback))
				feed->done = true;
			if (component && component->buffer && component->sampleCount > 0)
			{
				data = component->buffer;
				bytes = (UInt32) component->sampleCount * feed->sc->packetBytes;
				// The extended form of the data says how many bytes there are, when it says so
				if (component->flags & kExtendedSoundData)
				{
					const ExtendedSoundComponentData* extended = (const ExtendedSoundComponentData*) component;
					if ((extended->extendedFlags & kExtendedSoundBufferSizeValid) && extended->bufferSize > 0)
						bytes = (UInt32) extended->bufferSize;
				}
			}
			else
				feed->done = true;
		}
		if (!data)
		{
			// the end of the stream
			*packets = 0;
			return noErr;
		}
	}
	else
	{
		if (feed->given)
		{
			// no more data for now: not the end of the stream
			*packets = 0;
			return kNoDataForNow;
		}
		feed->given = true;
		data = feed->buffer;
		bytes = feed->bytes;
	}
	*packets = bytes / feed->sc->packetBytes;
	list->mNumberBuffers = 1;
	list->mBuffers[0].mNumberChannels = feed->sc->in.numChannels;
	list->mBuffers[0].mDataByteSize = bytes;
	list->mBuffers[0].mData = const_cast<uint8_t*>(data);
	return noErr;
}

// Decodes up to `frames` frames of audio from the feed, to 16-bit big-endian samples. Returns the bytes written to
// `pcm`; `ended` says whether the decoder has no more output.
OSStatus decode(OpaqueSoundConverter* sc, Feed* feed, std::vector<uint8_t>& pcm, UInt32 frames, bool* ended)
{
	pcm.resize((size_t) frames * sc->in.numChannels * 2);

	AudioBufferList list;
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = sc->in.numChannels;
	list.mBuffers[0].mDataByteSize = (UInt32) pcm.size();
	list.mBuffers[0].mData = pcm.data();

	UInt32 got = frames;
	OSStatus status = AudioConverterFillComplexBuffer(sc->decoder, feedPackets, feed, &got, &list, NULL);
	pcm.resize((size_t) got * sc->in.numChannels * 2);
	*ended = got == 0;
	return status == kNoDataForNow ? noErr : status;
}

bool newDecoder(OpaqueSoundConverter* sc)
{
	AudioStreamBasicDescription in = {}, out = {};

	in.mSampleRate = sc->in.sampleRate / 65536.0;
	in.mFormatID = sc->in.format == kQDesignCompression ? kAudioFormatQDesign : kAudioFormatQDesign2;
	in.mChannelsPerFrame = sc->in.numChannels;
	out.mSampleRate = in.mSampleRate;
	out.mFormatID = kAudioFormatLinearPCM;
	out.mFormatFlags = kLinearPCMFormatFlagIsBigEndian | kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked;
	out.mFramesPerPacket = 1;
	out.mBytesPerPacket = out.mBytesPerFrame = 2 * sc->in.numChannels;
	out.mChannelsPerFrame = sc->in.numChannels;
	out.mBitsPerChannel = 16;
	return AudioConverterNew(&in, &out, &sc->decoder) == noErr;
}

// Converts `frames` input frames; the result is appended to `out` in output frame layout.
void convert(OpaqueSoundConverter* sc, const uint8_t* in, unsigned long frames, std::vector<uint8_t>& out)
{
	const unsigned inCh = sc->in.numChannels, outCh = sc->out.numChannels;
	const unsigned inStep = inCh * sc->pcmBytes;
	std::vector<float> frame(inCh), mapped(outCh), prev;
	const bool resample = sc->ratio != 1.0;
	const bool coarse = sc->outBytes <= 2 || sc->out.format == kULawCompression;
	const double step = 1.0 / sc->ratio; // input frames per output frame

	auto emit = [&](const std::vector<float>& f)
	{
		size_t at = out.size();
		out.resize(at + outCh * sc->outBytes);
		for (unsigned c = 0; c < outCh; c++)
		{
			uint8_t* p = &out[at + c * sc->outBytes];
			writeSample(sc->out.format, f[c], p);
		}
	};
	auto map = [&](const std::vector<float>& f)
	{
		if (inCh == outCh)
			return f;
		std::vector<float> r(outCh);
		if (outCh == 2)
			r[0] = r[1] = f[0];
		else
		{
			// QUIRK: the two channels of a sound are averaged rounding down, not to the nearest.
			// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), sp5.c.
			// Test: tests/src/sound_manager_converter.c (conversion row twos16 stereo->mono)
			float avg = (f[0] + f[1]) / 2;
			r[0] = coarse ? floorf(avg * 32768.0f + 0.001f) / 32768.0f : avg;
		}
		return r;
	};

	for (unsigned long i = 0; i < frames; i++)
	{
		for (unsigned c = 0; c < inCh; c++)
			frame[c] = readSample(sc->pcmFormat, in + i * inStep + c * sc->pcmBytes);
		std::vector<float> cur = map(frame);
		if (!resample)
		{
			emit(cur);
			continue;
		}
		if (sc->history.empty())
		{
			sc->history = cur;
			sc->position = 0;
		}
		// output frames whose position falls between the previous input frame and this one
		while (sc->position <= 1.0)
		{
			std::vector<float> o(outCh);
			for (unsigned c = 0; c < outCh; c++)
				o[c] = (float) (sc->history[c] + (cur[c] - sc->history[c]) * sc->position);
			emit(o);
			sc->position += step;
		}
		sc->position -= 1.0;
		sc->history = cur;
	}
}

// The decompression parameters of a compressed input are the atoms of its sound description: the infoPtr of
// SoundConverterSetInfo(siDecompressionParams) points at them (not at a Handle), the list ending with an empty atom (size 8,
// type 0), or at one 'wave' atom that holds them. The decoder refuses what it cannot read. The previous parameters stay in
// force on failure.
//
// QUIRK: no size is given, so the size of the atoms is found by walking them. Evidence: black-box observation on macOS
// 10.14.4 i386 (tier 2), vd-upstream/mac-probes/wr5/sc_qdmc.c: a pointer to the atoms is accepted (result 0), a Handle that
// holds them is refused. Test: tests/src/sound_manager_qdesign.c (test_parameters).
bool atomListSize(const uint8_t* p, size_t* total)
{
	const size_t kMaxAtomBytes = 4096;
	size_t at = 0;

	for (int atoms = 0; atoms < 32; atoms++)
	{
		const uint32_t size = ((uint32_t) p[at] << 24) | (p[at + 1] << 16) | (p[at + 2] << 8) | p[at + 3];
		const uint32_t type = ((uint32_t) p[at + 4] << 24) | (p[at + 5] << 16) | (p[at + 6] << 8) | p[at + 7];

		if (size < 8 || size > kMaxAtomBytes || at + size > kMaxAtomBytes)
			return false;
		at += size;
		if (type == 0 || type == 'wave')
		{
			*total = at;
			return true;
		}
	}
	return false;
}

OSErr setDecompressionParams(OpaqueSoundConverter* sc, const void* params)
{
	if (!sc->compressed)
		return siUnknownInfoType;
	if (!params)
		return paramErr;
	size_t size = 0;
	if (!atomListSize(static_cast<const uint8_t*>(params), &size))
		return siInvalidCompression;
	if (AudioConverterSetProperty(sc->decoder, kAudioConverterDecompressionMagicCookie, (UInt32) size, params) != noErr)
		return siInvalidCompression;

	// the cookie completes the description of the packets
	AudioStreamBasicDescription format;
	UInt32 formatSize = sizeof(format);
	if (AudioConverterGetProperty(sc->decoder, kAudioConverterCurrentInputStreamDescription, &formatSize, &format) != noErr
		|| !format.mBytesPerPacket || !format.mFramesPerPacket)
		return siInvalidCompression;
	sc->packetBytes = format.mBytesPerPacket;
	sc->packetFrames = format.mFramesPerPacket;
	return noErr;
}

} // namespace

OSErr SoundConverterOpen(const SoundComponentData* inputFormat, const SoundComponentData* outputFormat, SoundConverter* sc)
{
	if (!inputFormat || !outputFormat || !sc)
		return paramErr;
	const SoundComponentData inFormat = plainLayout(inputFormat), outFormat = plainLayout(outputFormat);
	if (!validDescription(&inFormat, true) || !validDescription(&outFormat, false))
		return siInvalidCompression;
	OpaqueSoundConverter* c = new OpaqueSoundConverter;
	c->in = inFormat;
	c->out = outFormat;
	c->compressed = isQDesign(inFormat.format);
	if (c->compressed)
	{
		// The decoder reads the decompression parameters, which come later: the sound's own description is not enough
		if (!newDecoder(c))
		{
			delete c;
			return siInvalidCompression;
		}
		c->pcmFormat = k16BitBigEndianFormat;
		c->pcmBytes = 2;
		c->inBytes = 0;
	}
	else
	{
		c->inBytes = bytesPerSample(inFormat.format);
		c->pcmFormat = inFormat.format;
		c->pcmBytes = c->inBytes;
	}
	c->outBytes = bytesPerSample(outFormat.format);
	c->ratio = inFormat.sampleRate && outFormat.sampleRate ? (double) outFormat.sampleRate / inFormat.sampleRate : 1.0;
	*sc = c;
	return noErr;
}

OSErr SoundConverterClose(SoundConverter sc)
{
	if (!sc)
		return paramErr;
	if (sc->decoder)
		AudioConverterDispose(sc->decoder);
	delete sc;
	return noErr;
}

OSErr SoundConverterGetBufferSizes(SoundConverter sc, unsigned long inputBytesTarget, unsigned long* inputFrames,
	unsigned long* inputBytes, unsigned long* outputBytes)
{
	if (!sc || !inputFrames || !inputBytes || !outputBytes)
		return paramErr;
	// the target bounds the larger of the input and the output buffer; the output is given room for two more frames
	// a frame of a compressed input is a packet, which decodes to several output frames
	if (sc->compressed && !sc->packetBytes)
		return siInvalidCompression;
	double inFrame = sc->compressed ? sc->packetBytes : sc->in.numChannels * sc->inBytes;
	double outFrame = sc->out.numChannels * sc->outBytes;
	double outPerIn = sc->ratio * (sc->compressed ? sc->packetFrames : 1);
	double largest = std::max(inFrame, outFrame * outPerIn);
	unsigned long frames = (unsigned long) (inputBytesTarget / largest);
	// QUIRK: for a compressed input, a target that is too small for one frame (one packet and what it decodes to) is an error,
	// -207, not a size of zero frames. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
	// vd-upstream/mac-probes/wr5/sc_qdmc.c (target 8192 for packets that decode to 32768 bytes).
	// Test: tests/src/sound_manager_qdesign.c (test_parameters).
	if (sc->compressed && frames == 0)
		return -207;
	*inputFrames = frames;
	*inputBytes = (unsigned long) (frames * inFrame);
	*outputBytes = (unsigned long) (((unsigned long) (frames * outPerIn) + 2) * outFrame);
	return noErr;
}

OSErr SoundConverterBeginConversion(SoundConverter sc)
{
	if (!sc)
		return paramErr;
	if (sc->compressed)
	{
		if (!sc->packetBytes)
			return siInvalidCompression;
		AudioConverterReset(sc->decoder);
		sc->streamDone = false;
		sc->pending.clear();
	}
	sc->history.clear();
	sc->position = 0;
	return noErr;
}

OSErr SoundConverterConvertBuffer(SoundConverter sc, const void* inputPtr, unsigned long inputFrames, void* outputPtr,
	unsigned long* outputFrames, unsigned long* outputBytes)
{
	if (!sc || !outputFrames || !outputBytes || (inputFrames && (!inputPtr || !outputPtr)))
		return paramErr;
	std::vector<uint8_t> out;
	if (sc->compressed)
	{
		if (!sc->packetBytes)
			return siInvalidCompression;
		Feed feed = { sc, nullptr, nullptr, (const uint8_t*) inputPtr, (UInt32) (inputFrames * sc->packetBytes), false, false };
		std::vector<uint8_t> pcm;
		bool ended = false;
		while (!ended)
		{
			OSStatus status = decode(sc, &feed, pcm, 8192, &ended);
			if (status != noErr)
				return siInvalidCompression;
			convert(sc, pcm.data(), pcm.size() / (2 * sc->in.numChannels), out);
		}
	}
	else
		convert(sc, (const uint8_t*) inputPtr, inputFrames, out);
	if (!out.empty())
		memcpy(outputPtr, out.data(), out.size());
	*outputBytes = out.size();
	*outputFrames = out.size() / (sc->out.numChannels * sc->outBytes);
	return noErr;
}

OSErr SoundConverterEndConversion(SoundConverter sc, void* outputPtr, unsigned long* outputFrames, unsigned long* outputBytes)
{
	if (!sc || !outputFrames || !outputBytes)
		return paramErr;
	*outputFrames = 0;
	*outputBytes = 0;
	sc->history.clear();
	return noErr;
}

OSErr SoundConverterGetInfo(SoundConverter sc, OSType selector, void* infoPtr)
{
	if (!sc || !infoPtr)
		return paramErr;
	switch (selector)
	{
		case siCompressionFactor:
			return GetCompressionInfo(notCompressed, sc->in.format, sc->in.numChannels, sc->in.sampleSize, (CompressionInfoPtr) infoPtr);
		case siRateMultiplier:
			*(UnsignedFixed*) infoPtr = sc->mult;
			return noErr;
		case siVolume:
			memcpy(infoPtr, sc->volume, sizeof(sc->volume));
			return noErr;
		case siRateConverterRollOffSlope:
			*(SInt32*) infoPtr = sc->rolloff;
			return noErr;
		case siSoundClock:
			return -2003;
	}
	return siUnknownInfoType;
}

OSErr SoundConverterSetInfo(SoundConverter sc, OSType selector, void* infoPtr)
{
	if (!sc)
		return paramErr;
	if (selector == siDecompressionParams)
		return setDecompressionParams(sc, infoPtr);
	if (!infoPtr)
	{
		// an unknown selector is one with no information too
		switch (selector)
		{
			case siSampleRate:
			case siRateMultiplier:
			case siVolume:
			case siQuality:
			case siRateConverterRollOffSlope:
			case siSoundClock:
				return paramErr;
		}
		return siUnknownInfoType;
	}
	switch (selector)
	{
		case siSampleRate:
			sc->rate = *(UnsignedFixed*) infoPtr;
			return noErr;
		case siRateMultiplier:
			sc->mult = *(UnsignedFixed*) infoPtr;
			return noErr;
		case siVolume:
			memcpy(sc->volume, infoPtr, sizeof(sc->volume));
			return noErr;
		case siQuality:
			sc->quality = *(UnsignedFixed*) infoPtr;
			return noErr;
		case siRateConverterRollOffSlope:
			sc->rolloff = *(SInt32*) infoPtr;
			return noErr;
		case siSoundClock:
			sc->clock = *(SInt32*) infoPtr;
			return noErr;
	}
	return siUnknownInfoType;
}

OSErr SoundConverterFillBuffer(SoundConverter sc, SoundConverterFillBufferDataUPP fillBufferDataUPP, void* fillBufferDataRefCon,
	void* outputBuffer, unsigned long outputBufferByteSize, unsigned long* bytesWritten, unsigned long* framesWritten,
	unsigned long* outputFlags)
{
	if (!sc || !fillBufferDataUPP || !outputBuffer || !bytesWritten || !framesWritten || !outputFlags)
		return paramErr;

	const unsigned outFrame = sc->out.numChannels * sc->outBytes;
	std::vector<uint8_t> out;
	out.swap(sc->pending);
	if (sc->compressed)
	{
		if (!sc->packetBytes)
		{
			sc->pending.swap(out);
			return siInvalidCompression;
		}
		// the decoder asks the callback for packets as it needs them, and is at the end of the stream when the callback
		// has no more
		Feed feed = { sc, fillBufferDataUPP, fillBufferDataRefCon, nullptr, 0, false, sc->streamDone };
		std::vector<uint8_t> pcm;
		bool ended = false;
		while (out.size() < outputBufferByteSize && !ended)
		{
			OSStatus status = decode(sc, &feed, pcm, sc->packetFrames, &ended);
			if (status != noErr)
			{
				sc->pending.swap(out);
				return siInvalidCompression;
			}
			convert(sc, pcm.data(), pcm.size() / (2 * sc->in.numChannels), out);
		}
		sc->streamDone = feed.done;
	}
	else
	{
		bool more = true;
		while (out.size() < outputBufferByteSize && more)
		{
			SoundComponentDataPtr data = nullptr;
			more = InvokeSoundConverterFillBufferDataUPP(&data, fillBufferDataRefCon, fillBufferDataUPP);
			if (!data || !data->buffer || data->sampleCount <= 0)
				break;
			convert(sc, data->buffer, data->sampleCount, out);
		}
	}

	unsigned long room = outputBufferByteSize / outFrame * outFrame;
	unsigned long n = std::min<unsigned long>(room, out.size() / outFrame * outFrame);
	memcpy(outputBuffer, out.data(), n);
	sc->pending.assign(out.begin() + n, out.end());
	*bytesWritten = n;
	*framesWritten = n / outFrame;
	*outputFlags = 0;
	if (n < room)
		*outputFlags |= kSoundConverterDidntFillBuffer;
	if (!sc->pending.empty())
		*outputFlags |= kSoundConverterHasLeftOverData;
	return noErr;
}

#endif
