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

// Sound headers: compression information, the header of a sound resource and of an AIFF file.
// 32-bit only, as in the public Sound Manager (the structures hold 32-bit pointers).
//
// Observed on macOS 10.14.4 (i386, tier 2): vd-upstream/mac-probes/rl1207-host6/sound/sp3.c and sp4.c.
// Test: tests/src/sound_manager_headers.c

#include <CarbonSound/Sound.h>
#include <CoreServices/CoreServices.h>
#include <string.h>
#include <algorithm>
#include <vector>

#if !__LP64__

namespace
{

const OSErr kNotAIFF = -208;

bool isPcm(OSType f)
{
	return f == k8BitOffsetBinaryFormat || f == k16BitBigEndianFormat || f == k16BitLittleEndianFormat
		|| f == kFloat32Format || f == kFloat64Format || f == k24BitFormat || f == k32BitFormat;
}

// The description of a format. `id` selects what is asked for: notCompressed for plain 8-bit or
// 16-bit PCM, threeToOne and sixToOne for MACE, fixedCompression and variableCompression for
// the formats that carry their own description.
OSErr compressionInfoFor(short id, OSType format, short numChannels, short sampleSize, CompressionInfo* cp)
{
	memset(cp, 0, sizeof(*cp));
	cp->recordSize = sizeof(CompressionInfo);

	if (id == threeToOne || id == sixToOne)
	{
		cp->format = id == threeToOne ? kMACE3Compression : kMACE6Compression;
		cp->compressionID = id;
		cp->samplesPerPacket = 6;
		cp->bytesPerPacket = id == threeToOne ? 2 : 1;
		cp->bytesPerFrame = cp->bytesPerPacket * numChannels;
		cp->bytesPerSample = 1;
		return noErr;
	}
	if (id == notCompressed)
	{
		// QUIRK: without a compression ID only 8-bit and 16-bit linear PCM can be described, whatever
		// format is asked for: 8-bit comes back as offset binary, anything else as 16-bit (big endian
		// for 'twos' and 'raw ', little endian for every other format, 'fl32' and 'in24' included).
		// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
		// vd-upstream/mac-probes/rl1207-host6/sound/sp3.c.
		// Test: tests/src/sound_manager_headers.c (quirk_compression_info_not_compressed)
		cp->samplesPerPacket = 1;
		if (sampleSize == 8)
		{
			cp->format = k8BitOffsetBinaryFormat;
			cp->compressionID = notCompressed;
			cp->bytesPerPacket = 1;
			cp->bytesPerSample = 1;
		}
		else
		{
			bool bigEndian = format == k16BitBigEndianFormat || format == k8BitOffsetBinaryFormat;
			cp->format = bigEndian ? k16BitBigEndianFormat : k16BitLittleEndianFormat;
			cp->compressionID = fixedCompression;
			cp->bytesPerPacket = 2;
			cp->bytesPerSample = 2;
		}
		cp->bytesPerFrame = cp->bytesPerPacket * numChannels;
		return noErr;
	}
	if (id != fixedCompression && id != variableCompression)
		return siInvalidCompression;

	cp->format = format;
	cp->compressionID = fixedCompression;
	cp->samplesPerPacket = 1;
	// QUIRK: bytesPerSample is the size of a sample once decoded and is 2 for every format
	// with a fixed compression, 'fl32', 'fl64', 'in24' and 'in32' included.
	// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), sp4.c.
	// Test: tests/src/sound_manager_headers.c (quirk_compression_info_fixed)
	cp->bytesPerSample = 2;
	switch (format)
	{
		case k8BitOffsetBinaryFormat:
		case k16BitBigEndianFormat:
		case k16BitLittleEndianFormat:
			if (sampleSize == 8)
			{
				cp->compressionID = notCompressed;
				cp->bytesPerPacket = 1;
				cp->bytesPerSample = 1;
			}
			else
				cp->bytesPerPacket = 2;
			break;
		case kFloat32Format: cp->bytesPerPacket = 4; break;
		case kFloat64Format: cp->bytesPerPacket = 8; break;
		case k24BitFormat: cp->bytesPerPacket = 3; break;
		case k32BitFormat: cp->bytesPerPacket = 4; break;
		case kULawCompression:
		case kALawCompression:
			cp->bytesPerPacket = 1;
			break;
		case kIMACompression:
			cp->samplesPerPacket = 64;
			cp->bytesPerPacket = 34;
			break;
		default:
			return siInvalidCompression;
	}
	cp->bytesPerFrame = cp->bytesPerPacket * numChannels;
	return noErr;
}

void putBE16(UInt8* p, unsigned v) { p[0] = v >> 8; p[1] = v; }
void putBE32(UInt8* p, UInt32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
UInt32 getBE32(const UInt8* p) { return ((UInt32) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
unsigned getBE16(const UInt8* p) { return (p[0] << 8) | p[1]; }

// A 16.16 unsigned fixed-point rate as an IEEE 80-bit extended number, big endian.
void fixedToExtended(UnsignedFixed rate, UInt8* out)
{
	memset(out, 0, 10);
	if (rate == 0)
		return;
	int top = 31;
	while (!((rate >> top) & 1))
		top--;
	putBE16(out, 16383 + top - 16);
	UInt64 mantissa = (UInt64) rate << (63 - top);
	for (int i = 0; i < 8; i++)
		out[2 + i] = (UInt8) (mantissa >> (56 - 8 * i));
}

UnsignedFixed extendedToFixed(const UInt8* in)
{
	int exponent = (int) (getBE16(in) & 0x7FFF) - 16383;
	UInt64 mantissa = 0;
	for (int i = 0; i < 8; i++)
		mantissa = (mantissa << 8) | in[2 + i];
	int shift = 63 - exponent - 16;
	if (mantissa == 0 || shift > 63)
		return 0;
	if (shift < 0)
		return 0xFFFFFFFF;
	return (UnsignedFixed) (mantissa >> shift);
}

} // namespace

OSErr GetCompressionInfo(short compressionID, OSType format, short numChannels, short sampleSize, CompressionInfoPtr cp)
{
	if (!cp)
		return paramErr;
	return compressionInfoFor(compressionID, format, numChannels, sampleSize, cp);
}

OSErr GetCompressionName(OSType compressionType, Str255 compressionName)
{
	const char* name;
	switch (compressionType)
	{
		case k8BitOffsetBinaryFormat: name = ""; break;
		case k16BitBigEndianFormat: name = "16-bit Big Endian"; break;
		case k16BitLittleEndianFormat: name = "16-bit Little Endian"; break;
		case kFloat32Format: name = "32-bit Floating Point"; break;
		case kFloat64Format: name = "64-bit Floating Point"; break;
		case k24BitFormat: name = "24-bit Integer"; break;
		case k32BitFormat: name = "32-bit Integer"; break;
		case kMACE3Compression: name = "MACE 3:1"; break;
		case kMACE6Compression: name = "MACE 6:1"; break;
		case kIMACompression: name = "IMA 4:1"; break;
		case kULawCompression: name = "\xB5Law 2:1"; break; // Mac Roman micro sign
		case kALawCompression: name = "ALaw 2:1"; break;
		case kQDesignCompression: name = "QDesign Music 1 Decoder"; break;
		case kQDesign2Compression: name = "QDesign Music 2"; break;
		case kQUALCOMMCompression: name = "Qualcomm PureVoice\xAA"; break; // Mac Roman trade mark sign
		case kFullMPEGLay3Format: name = "MPEG Layer-3 Audio"; break;
		case kMPEG4AudioFormat: name = "MPEG-4 Audio"; break;
		case kDVAudioFormat: name = "DV"; break;
		default: return siInvalidCompression;
	}
	size_t n = strlen(name);
	compressionName[0] = (UInt8) n;
	memcpy(compressionName + 1, name, n);
	return noErr;
}

OSErr SetupSndHeader(SndListHandle sndHandle, short numChannels, UnsignedFixed sampleRate, short sampleSize,
	OSType compressionType, short baseNote, unsigned long numBytes, short* headerLen)
{
	if (!sndHandle || !*sndHandle)
		return nilHandleErr;

	const bool plain = compressionType == kSoundNotCompressed;
	const bool standard = plain && numChannels == 1 && sampleSize == 8;
	CompressionInfo info;
	memset(&info, 0, sizeof(info));
	if (!plain)
	{
		short id = compressionType == kMACE3Compression ? threeToOne
			: compressionType == kMACE6Compression ? sixToOne : fixedCompression;
		OSErr error = compressionInfoFor(id, compressionType, numChannels, sampleSize, &info);
		if (error != noErr)
			return error;
		// the plain formats are described as a fixed compression in a header
		info.compressionID = (id == fixedCompression) ? fixedCompression : id;
	}

	// a resource of format 1 with one modifier and one command, then the sound header
	const size_t resourceLen = 20;
	const size_t soundLen = standard ? 22 : 64;
	const size_t total = resourceLen + soundLen;
	if ((size_t) GetHandleSize((Handle) sndHandle) < total)
	{
		SetHandleSize((Handle) sndHandle, total);
		if (MemError() != noErr)
			return MemError();
	}

	UInt32 init = numChannels == 2 ? initStereo : initMono;
	if (compressionType == kMACE3Compression)
		init |= initMACE3;
	else if (compressionType == kMACE6Compression)
		init |= initMACE6;

	// the resource is kept in the byte order of the processor, as the resource system leaves it
	UInt8* p = (UInt8*) *sndHandle;
	short* words = (short*) p;
	words[0] = firstSoundFormat;
	words[1] = 1; // modifiers
	words[2] = sampledSynth;
	memcpy(p + 6, &init, 4);
	words[5] = 1; // commands
	SndCommand cmd = { (unsigned short) (bufferCmd | dataOffsetFlag), 0, (SInt32) resourceLen };
	memcpy(p + 12, &cmd, 8);

	UInt8* h = p + resourceLen;
	memset(h, 0, soundLen);
	if (standard)
	{
		SoundHeader hdr;
		memset(&hdr, 0, sizeof(hdr));
		hdr.length = (UInt32) numBytes;
		hdr.sampleRate = sampleRate;
		hdr.encode = stdSH;
		hdr.baseFrequency = (UInt8) baseNote;
		memcpy(h, &hdr, soundLen);
	}
	else if (plain)
	{
		ExtSoundHeader hdr;
		memset(&hdr, 0, sizeof(hdr));
		hdr.numChannels = numChannels;
		hdr.sampleRate = sampleRate;
		hdr.encode = extSH;
		hdr.baseFrequency = (UInt8) baseNote;
		unsigned long bits = numChannels > 0 && sampleSize > 0 ? (unsigned long) numChannels * sampleSize : 0;
		hdr.numFrames = bits ? (UInt32) (numBytes * 8 / bits) : 0;
		fixedToExtended(sampleRate, (UInt8*) &hdr.AIFFSampleRate);
		hdr.sampleSize = sampleSize;
		memcpy(h, &hdr, soundLen);
	}
	else
	{
		CmpSoundHeader hdr;
		memset(&hdr, 0, sizeof(hdr));
		hdr.numChannels = numChannels;
		hdr.sampleRate = sampleRate;
		hdr.encode = cmpSH;
		hdr.baseFrequency = (UInt8) baseNote;
		hdr.numFrames = info.bytesPerFrame ? (UInt32) (numBytes / info.bytesPerFrame) : 0;
		fixedToExtended(sampleRate, (UInt8*) &hdr.AIFFSampleRate);
		hdr.compressionID = info.compressionID;
		if (info.compressionID == threeToOne || info.compressionID == sixToOne)
		{
			hdr.packetSize = info.compressionID == threeToOne ? threeToOnePacketSize : sixToOnePacketSize;
			hdr.snthID = info.compressionID == threeToOne ? MACE3snthID : MACE6snthID;
		}
		else
			hdr.format = info.format;
		hdr.sampleSize = info.bytesPerSample * 8;
		memcpy(h, &hdr, soundLen);
	}
	if (headerLen)
		*headerLen = (short) total;
	return noErr;
}

OSErr ParseSndHeader(SndListHandle sndHandle, SoundComponentData* sndInfo, unsigned long* numFrames, unsigned long* dataOffset)
{
	if (!sndHandle || !*sndHandle)
		return nilHandleErr;
	if (!sndInfo || !numFrames || !dataOffset)
		return paramErr;

	long offset;
	OSErr error = GetSoundHeaderOffset(sndHandle, &offset);
	if (error != noErr)
		return error;
	long size = GetHandleSize((Handle) sndHandle);
	if (offset < 0 || offset + 22 > size)
		return badFormat;

	const UInt8* h = (const UInt8*) *sndHandle + offset;
	memset(sndInfo, 0, sizeof(*sndInfo));
	if (h[20] == stdSH)
	{
		SoundHeader hdr;
		memcpy(&hdr, h, 22);
		sndInfo->format = k8BitOffsetBinaryFormat;
		sndInfo->numChannels = 1;
		sndInfo->sampleSize = 8;
		sndInfo->sampleRate = hdr.sampleRate;
		sndInfo->sampleCount = hdr.length;
		*numFrames = hdr.length;
		*dataOffset = offset + 22;
		return noErr;
	}
	if (offset + 64 > size)
		return badFormat;

	if (h[20] == extSH)
	{
		ExtSoundHeader hdr;
		memcpy(&hdr, h, 64);
		sndInfo->format = hdr.sampleSize == 8 ? k8BitOffsetBinaryFormat : k16BitBigEndianFormat;
		sndInfo->numChannels = (short) hdr.numChannels;
		sndInfo->sampleSize = hdr.sampleSize;
		sndInfo->sampleRate = hdr.sampleRate;
		sndInfo->sampleCount = hdr.numFrames;
		*numFrames = hdr.numFrames;
	}
	else if (h[20] == cmpSH)
	{
		CmpSoundHeader hdr;
		memcpy(&hdr, h, 64);
		OSType format = hdr.format;
		unsigned perPacket = 1;
		if (hdr.compressionID == threeToOne || hdr.compressionID == sixToOne)
		{
			format = hdr.compressionID == threeToOne ? kMACE3Compression : kMACE6Compression;
			perPacket = 6;
		}
		else if (format == kIMACompression)
			perPacket = 64;
		sndInfo->format = format;
		sndInfo->numChannels = (short) hdr.numChannels;
		sndInfo->sampleSize = hdr.sampleSize;
		sndInfo->sampleRate = hdr.sampleRate;
		sndInfo->sampleCount = hdr.numFrames * perPacket;
		*numFrames = hdr.numFrames;
	}
	else
		return badFormat;
	*dataOffset = offset + 64;
	return noErr;
}

OSErr SetupAIFFHeader(short fRefNum, short numChannels, UnsignedFixed sampleRate, short sampleSize,
	OSType compressionType, unsigned long numBytes, unsigned long numFrames)
{
	const bool aifc = compressionType != kSoundNotCompressed;
	CompressionInfo info;
	UInt16 bits = sampleSize;
	UInt32 frames = (UInt32) numFrames;
	UInt8 name[12] = { 0 };
	size_t nameLen = 0;

	if (aifc)
	{
		OSErr error = compressionInfoFor(fixedCompression, compressionType, numChannels, sampleSize, &info);
		if (error != noErr)
			return error;
		if (!isPcm(compressionType))
		{
			// the sound is described by what it decodes to
			bits = info.bytesPerSample * 8;
			if (info.samplesPerPacket > 1 && info.bytesPerFrame)
				frames = (UInt32) (numBytes / info.bytesPerFrame);
			memcpy(name, "\x07unknown", 8);
			nameLen = 8;
		}
		else
		{
			memcpy(name, "\x01 ", 2);
			nameLen = 2;
		}
	}

	UInt8 buf[96];
	size_t n = 0;
	auto tag = [&](const char* t) { memcpy(buf + n, t, 4); n += 4; };
	auto u32 = [&](UInt32 v) { putBE32(buf + n, v); n += 4; };
	auto u16 = [&](unsigned v) { putBE16(buf + n, v); n += 2; };

	const UInt32 commLen = 18 + (aifc ? 4 + nameLen : 0);
	tag("FORM");
	u32((UInt32) (4 + (aifc ? 12 : 0) + 8 + commLen + 16 + numBytes));
	tag(aifc ? "AIFC" : "AIFF");
	if (aifc)
	{
		tag("FVER");
		u32(4);
		u32(0xA2805140);
	}
	tag("COMM");
	u32(commLen);
	u16(numChannels);
	u32(frames);
	u16(bits);
	fixedToExtended(sampleRate, buf + n);
	n += 10;
	if (aifc)
	{
		u32(compressionType);
		memcpy(buf + n, name, nameLen);
		n += nameLen;
	}
	tag("SSND");
	u32((UInt32) (numBytes + 8));
	u32(0);
	u32(0);

	ByteCount written = 0;
	OSErr error = FSWriteFork(fRefNum, fsFromStart, 0, n, buf, &written);
	return error;
}

OSErr ParseAIFFHeader(short fRefNum, SoundComponentData* sndInfo, unsigned long* numFrames, unsigned long* dataOffset)
{
	if (!sndInfo || !numFrames || !dataOffset)
		return paramErr;

	UInt8 buf[512];
	ByteCount got = 0;
	OSErr error = FSReadFork(fRefNum, fsAtMark, 0, sizeof(buf), buf, &got);
	if (error != noErr && !(error == eofErr && got > 0))
		return error == eofErr ? kNotAIFF : error;
	if (got < 12 || memcmp(buf, "FORM", 4) != 0 || (memcmp(buf + 8, "AIFF", 4) != 0 && memcmp(buf + 8, "AIFC", 4) != 0))
		return kNotAIFF;

	const bool aifc = memcmp(buf + 8, "AIFC", 4) == 0;
	size_t pos = 12;
	bool haveComm = false;
	SoundComponentData info;
	memset(&info, 0, sizeof(info));
	UInt32 frames = 0;
	unsigned perPacket = 1;

	while (pos + 8 <= got)
	{
		UInt32 len = getBE32(buf + pos + 4);
		const UInt8* body = buf + pos + 8;
		if (memcmp(buf + pos, "COMM", 4) == 0)
		{
			if (len < 18 || pos + 8 + len > got)
				return kNotAIFF;
			info.numChannels = (short) getBE16(body);
			frames = getBE32(body + 2);
			info.sampleSize = (short) getBE16(body + 6);
			info.sampleRate = extendedToFixed(body + 8);
			if (aifc && len >= 22)
				info.format = getBE32(body + 18);
			else
				info.format = k16BitBigEndianFormat;
			if (info.format == kIMACompression)
				perPacket = 64;
			haveComm = true;
		}
		else if (memcmp(buf + pos, "SSND", 4) == 0)
		{
			if (!haveComm || pos + 16 > got)
				return kNotAIFF;
			info.sampleCount = frames * perPacket;
			*sndInfo = info;
			*numFrames = frames;
			*dataOffset = pos + 16 + getBE32(body);
			return noErr;
		}
		pos += 8 + len + (len & 1);
	}
	return kNotAIFF;
}


// ---- The byte order of 'snd ' resources ------------------------------------------------------
//
// The flipper of the 'snd ' type, which the Resource Manager runs on the data it reads from a file (big-endian) and on the data it writes
// to one: a program gets the commands and the sound header in the byte order of the processor, and the samples too when they are the
// 16-bit samples of an extended sound header. The samples of a compressed sound header keep the byte order that its format names.
// Observed on macOS 10.14.4 (i386, tier 2), with the errors. There, a list with a command after one that has a sound in the resource is
// converted as if the command followed the sound; here all the commands of the list are.
// Test: tests/src/sound_manager_resource_order.c
namespace
{

struct SndFlipper
{
	UInt8* data;
	size_t size;
	bool isNative;

	UInt32 read(size_t at, unsigned width) const
	{
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		const bool little = isNative;
#else
		const bool little = false;
#endif
		UInt32 value = 0;
		for (unsigned i = 0; i < width; i++)
			value = value << 8 | data[at + (little ? width - 1 - i : i)];
		return value;
	}

	void flip(size_t at, unsigned width) const
	{
		std::reverse(data + at, data + at + width);
	}

	// Checks the sound header at `at`, or with `change` converts it
	OSStatus header(size_t at, bool change) const
	{
		static const UInt8 standard[] = { 4, 4, 4, 4, 4, 1, 1 };
		// after the fields of a standard header: the frames, the rate, the marker chunk
		static const UInt8 extended[] = { 4, 10, 4, 4, 4, 2, 2, 4, 4, 4 };
		static const UInt8 compressed[] = { 4, 10, 4, 4, 4, 4, 4, 2, 2, 2, 2 };
		const size_t kStandardSize = 22, kLongSize = 64;

		if (at > size || size - at < kStandardSize)
			return errCoreEndianDataTooShortForFormat;
		const UInt8 encode = data[at + 20];
		size_t swapped = 0; // the 16-bit samples
		if (encode == stdSH)
		{
			if (read(at, 4) == 0 && read(at + 4, 4) > size - at - kStandardSize)
				return errCoreEndianDataTooShortForFormat;
		}
		else if (encode == extSH || encode == cmpSH)
		{
			if (size - at < kLongSize)
				return errCoreEndianDataTooShortForFormat;
			if (encode == extSH)
			{
				const UInt32 bits = read(at + 48, 2);
				if (bits != 8 && bits != 16)
					return errCoreEndianDataDoesNotMatchFormat;
				const UInt64 samples = (UInt64) read(at + 4, 4) * read(at + 22, 4);
				if (read(at, 4) == 0)
				{
					if (samples > (size - at - kLongSize) / (bits / 8))
						return errCoreEndianDataTooShortForFormat;
					swapped = bits == 16 ? (size_t) samples : 0;
				}
			}
		}
		else
			return errCoreEndianDataDoesNotMatchFormat;
		if (!change)
			return noErr;

		size_t field = at;
		for (UInt8 width : standard)
		{
			flip(field, width);
			field += width;
		}
		if (encode == extSH)
			for (UInt8 width : extended)
			{
				flip(field, width);
				field += width;
			}
		else if (encode == cmpSH)
			for (UInt8 width : compressed)
			{
				flip(field, width);
				field += width;
			}
		for (size_t i = 0; i < swapped; i++)
			flip(at + kLongSize + 2 * i, 2);
		return noErr;
	}

	OSStatus run() const
	{
		if (size < 4)
			return errCoreEndianDataTooShortForFormat;
		const UInt32 format = read(0, 2);
		if (format != firstSoundFormat && format != secondSoundFormat)
			return errCoreEndianDataDoesNotMatchFormat;

		// a first format: the number of modifiers and each of them, a number and its initialization option; a second one: the reference count
		const UInt32 modifiers = format == firstSoundFormat ? read(2, 2) : 0;
		const size_t list = 4 + (size_t) modifiers * 6;
		if (size < list + 2)
			return errCoreEndianDataTooShortForFormat;
		const UInt32 commands = read(list, 2);
		if (size < list + 2 + (size_t) commands * 8)
			return errCoreEndianDataTooShortForFormat;

		// everything is checked before anything is changed; commands may share a sound
		std::vector<size_t> sounds;
		for (UInt32 i = 0; i < commands; i++)
		{
			const size_t command = list + 2 + (size_t) i * 8;
			const UInt32 number = read(command, 2);
			if (number != (dataOffsetFlag | soundCmd) && number != (dataOffsetFlag | bufferCmd))
				continue;
			const size_t at = read(command + 4, 4);
			OSStatus error = header(at, false);
			if (error != noErr)
				return error;
			if (std::find(sounds.begin(), sounds.end(), at) == sounds.end())
				sounds.push_back(at);
		}
		for (size_t at : sounds)
			header(at, true);

		for (UInt32 i = 0; i < commands; i++)
		{
			const size_t command = list + 2 + (size_t) i * 8;
			flip(command, 2);
			flip(command + 2, 2);
			flip(command + 4, 4);
		}
		flip(list, 2);
		for (UInt32 i = 0; i < modifiers; i++)
		{
			flip(4 + (size_t) i * 6, 2);
			flip(6 + (size_t) i * 6, 4);
		}
		flip(2, 2);
		flip(0, 2);
		return noErr;
	}
};

OSStatus flipSound(uint32_t, uint32_t, int16_t, void* data, unsigned long size, Boolean isNative, void*)
{
	const SndFlipper flipper = { (UInt8*) data, size, (bool) isNative };
	return flipper.run();
}

__attribute__((constructor)) void installSoundFlipper()
{
	CoreEndianInstallFlipper(kCoreEndianResourceManagerDomain, 'snd ', flipSound, nullptr);
}

} // namespace

#endif
