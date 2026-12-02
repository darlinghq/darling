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
// Observed on macOS 10.14.4 (i386, tier 2): vd-upstream/mac-probes/rl1207-host6/sound/sp5.c, sp5b.c, sp6.c.
// Test: tests/src/sound_manager_converter.c

#include <CarbonSound/Sound.h>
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
};

namespace
{

bool supported(OSType f)
{
	switch (f)
	{
		case k8BitOffsetBinaryFormat: case k16BitBigEndianFormat: case k16BitLittleEndianFormat:
		case kFloat32Format: case kFloat64Format: case k24BitFormat: case k32BitFormat:
		case kULawCompression: case kALawCompression:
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

bool validDescription(const SoundComponentData* d)
{
	return supported(d->format) && d->numChannels >= 1 && d->numChannels <= 2;
}

// Converts `frames` input frames; the result is appended to `out` in output frame layout.
void convert(OpaqueSoundConverter* sc, const uint8_t* in, unsigned long frames, std::vector<uint8_t>& out)
{
	const unsigned inCh = sc->in.numChannels, outCh = sc->out.numChannels;
	const unsigned inStep = inCh * sc->inBytes;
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
			frame[c] = readSample(sc->in.format, in + i * inStep + c * sc->inBytes);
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

} // namespace

OSErr SoundConverterOpen(const SoundComponentData* inputFormat, const SoundComponentData* outputFormat, SoundConverter* sc)
{
	if (!inputFormat || !outputFormat || !sc)
		return paramErr;
	if (!validDescription(inputFormat) || !validDescription(outputFormat))
		return siInvalidCompression;
	OpaqueSoundConverter* c = new OpaqueSoundConverter;
	c->in = *inputFormat;
	c->out = *outputFormat;
	c->inBytes = bytesPerSample(inputFormat->format);
	c->outBytes = bytesPerSample(outputFormat->format);
	c->ratio = inputFormat->sampleRate && outputFormat->sampleRate ? (double) outputFormat->sampleRate / inputFormat->sampleRate : 1.0;
	*sc = c;
	return noErr;
}

OSErr SoundConverterClose(SoundConverter sc)
{
	if (!sc)
		return paramErr;
	delete sc;
	return noErr;
}

OSErr SoundConverterGetBufferSizes(SoundConverter sc, unsigned long inputBytesTarget, unsigned long* inputFrames,
	unsigned long* inputBytes, unsigned long* outputBytes)
{
	if (!sc || !inputFrames || !inputBytes || !outputBytes)
		return paramErr;
	// the target bounds the larger of the input and the output buffer; the output is given room for two more frames
	double inFrame = sc->in.numChannels * sc->inBytes;
	double outFrame = sc->out.numChannels * sc->outBytes;
	double largest = std::max(inFrame, outFrame * sc->ratio);
	unsigned long frames = (unsigned long) (inputBytesTarget / largest);
	*inputFrames = frames;
	*inputBytes = (unsigned long) (frames * inFrame);
	*outputBytes = (unsigned long) (((unsigned long) (frames * sc->ratio) + 2) * outFrame);
	return noErr;
}

OSErr SoundConverterBeginConversion(SoundConverter sc)
{
	if (!sc)
		return paramErr;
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
	if (!sc || !infoPtr)
		return paramErr;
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
	bool more = true;
	while (out.size() < outputBufferByteSize && more)
	{
		SoundComponentDataPtr data = nullptr;
		more = fillBufferDataUPP(&data, fillBufferDataRefCon);
		if (!data || !data->buffer || data->sampleCount <= 0)
			break;
		convert(sc, data->buffer, data->sampleCount, out);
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
