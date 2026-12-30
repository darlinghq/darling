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

// Music sequences and their tracks (MusicPlayer.h): creating and disposing sequences, adding,
// removing and finding tracks.
//
// A new sequence has only its tempo track. The track count and the track accessors leave the tempo
// track out; it is reached through MusicSequenceGetTempoTrack.

#include <AudioToolbox/MusicPlayer.h>
#include <CarbonCore/MacErrors.h>
#include <algorithm>
#include <new>
#include "MusicSequenceImpl.h"

OpaqueMusicSequence::OpaqueMusicSequence()
{
	tempoTrack.sequence = this;
}

namespace
{

std::vector<std::unique_ptr<OpaqueMusicTrack>>::iterator findTrack(OpaqueMusicSequence* sequence, MusicTrack track)
{
	return std::find_if(sequence->tracks.begin(), sequence->tracks.end(),
		[track](const std::unique_ptr<OpaqueMusicTrack>& t) { return t.get() == track; });
}

}

OSStatus NewMusicSequence(MusicSequence* outSequence)
{
	if (!outSequence)
		return kAudio_ParamError;

	OpaqueMusicSequence* sequence = new (std::nothrow) OpaqueMusicSequence;
	if (!sequence)
		return kAudio_MemFullError;

	*outSequence = sequence;
	return noErr;
}

OSStatus DisposeMusicSequence(MusicSequence inSequence)
{
	if (!inSequence)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());

	// A sequence cannot be disposed while a player has it: kAudioToolboxErr_CannotDoInCurrentContext
	// (observed on macOS 26.7.3, tests/src/audiotoolbox_music_player.c).
	if (inSequence->playerCount > 0)
		return kAudioToolboxErr_CannotDoInCurrentContext;

	// The default graph belongs to the sequence; a graph the client set does not.
	if (inSequence->graph && inSequence->graphOwned)
		DisposeAUGraph(inSequence->graph);
	delete inSequence;
	return noErr;
}

OSStatus MusicSequenceNewTrack(MusicSequence inSequence, MusicTrack* outTrack)
{
	if (!inSequence || !outTrack)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());

	std::unique_ptr<OpaqueMusicTrack> track(new (std::nothrow) OpaqueMusicTrack);
	if (!track)
		return kAudio_MemFullError;
	track->sequence = inSequence;

	// The new track goes after all existing ones.
	inSequence->tracks.push_back(std::move(track));
	*outTrack = inSequence->tracks.back().get();
	return noErr;
}

OSStatus MusicSequenceDisposeTrack(MusicSequence inSequence, MusicTrack inTrack)
{
	if (!inSequence || !inTrack)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());

	auto it = findTrack(inSequence, inTrack);
	// A track that is not in the sequence, or the tempo track, which cannot be removed: kAudio_ParamError
	// (observed on macOS 26.7.3 and 10.14.4, tests/src/audiotoolbox_music_sequence_tracks.c).
	if (it == inSequence->tracks.end())
		return kAudio_ParamError;

	inSequence->tracks.erase(it);
	return noErr;
}

OSStatus MusicSequenceGetTrackCount(MusicSequence inSequence, UInt32* outNumberOfTracks)
{
	if (!inSequence || !outNumberOfTracks)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	*outNumberOfTracks = static_cast<UInt32>(inSequence->tracks.size());
	return noErr;
}

OSStatus MusicSequenceGetIndTrack(MusicSequence inSequence, UInt32 inTrackIndex, MusicTrack* outTrack)
{
	if (!inSequence || !outTrack)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());

	// An index outside 0 .. track count - 1 is kAudioToolboxErr_TrackIndexError (observed on macOS 26.7.3
	// and 10.14.4, tests/src/audiotoolbox_music_sequence_tracks.c).
	if (inTrackIndex >= inSequence->tracks.size())
		return kAudioToolboxErr_TrackIndexError;

	*outTrack = inSequence->tracks[inTrackIndex].get();
	return noErr;
}

OSStatus MusicSequenceGetTrackIndex(MusicSequence inSequence, MusicTrack inTrack, UInt32* outTrackIndex)
{
	if (!inSequence || !inTrack || !outTrackIndex)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());

	auto it = findTrack(inSequence, inTrack);
	if (it == inSequence->tracks.end())
	{
		// A track that is not one of the tracks (the tempo track is not) is kAudioToolboxErr_TrackNotFound,
		// observed on macOS 26.7.3 and 10.14.4.
		return kAudioToolboxErr_TrackNotFound;
	}

	*outTrackIndex = static_cast<UInt32>(it - inSequence->tracks.begin());
	return noErr;
}

OSStatus MusicSequenceGetTempoTrack(MusicSequence inSequence, MusicTrack* outTrack)
{
	if (!inSequence || !outTrack)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	*outTrack = &inSequence->tempoTrack;
	return noErr;
}

OSStatus MusicTrackGetSequence(MusicTrack inTrack, MusicSequence* outSequence)
{
	if (!inTrack || !outSequence)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	*outSequence = inTrack->sequence;
	return noErr;
}

static uint32_t readBE32(const uint8_t* p)
{
	return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

static uint16_t readBE16(const uint8_t* p)
{
	return (uint16_t(p[0]) << 8) | uint16_t(p[1]);
}

static bool readVLQ(const uint8_t* data, size_t len, size_t& pos, uint32_t& outVal)
{
	uint32_t val = 0;
	for (int i = 0; i < 4; i++) {
		if (pos >= len)
			return false;
		uint8_t b = data[pos++];
		val = (val << 7) | (b & 0x7Fu);
		if ((b & 0x80u) == 0) {
			outVal = val;
			return true;
		}
	}
	return false;
}

OSStatus MusicSequenceFileLoadData(MusicSequence inSequence, CFDataRef inData,
	MusicSequenceFileTypeID inFileTypeHint, MusicSequenceLoadFlags inFlags)
{
	(void)inFileTypeHint;
	(void)inFlags;
	if (!inSequence || !inData)
		return kAudio_ParamError;

	const uint8_t* bytes = CFDataGetBytePtr(inData);
	CFIndex length = CFDataGetLength(inData);
	if (!bytes || length < 14 || memcmp(bytes, "MThd", 4) != 0)
		return kAudioToolboxErr_InvalidPlayerState;

	uint32_t hdrLen = readBE32(bytes + 4);
	if (hdrLen < 6 || 8 + static_cast<CFIndex>(hdrLen) > length)
		return kAudioToolboxErr_InvalidPlayerState;

	uint16_t numTracks = readBE16(bytes + 10);
	uint16_t division = readBE16(bytes + 12);
	double ticksPerQuarter = (division & 0x8000u) ? 480.0 : (division ? double(division) : 480.0);

	size_t pos = 8 + hdrLen;
	for (uint16_t t = 0; t < numTracks && pos + 8 <= static_cast<size_t>(length); t++) {
		if (memcmp(bytes + pos, "MTrk", 4) != 0) {
			uint32_t skip = readBE32(bytes + pos + 4);
			pos += 8 + skip;
			continue;
		}
		uint32_t trkLen = readBE32(bytes + pos + 4);
		pos += 8;
		size_t trkEnd = pos + trkLen;
		if (trkEnd > static_cast<size_t>(length))
			trkEnd = static_cast<size_t>(length);

		MusicTrack track = nullptr;
		if (MusicSequenceNewTrack(inSequence, &track) != noErr)
			return kAudio_MemFullError;

		struct ActiveNote { double startBeat; uint8_t vel; bool active; };
		ActiveNote activeNotes[16][128];
		memset(activeNotes, 0, sizeof(activeNotes));

		uint64_t tick = 0;
		uint8_t runningStatus = 0;
		while (pos < trkEnd) {
			uint32_t delta = 0;
			if (!readVLQ(bytes, trkEnd, pos, delta))
				break;
			tick += delta;
			double beat = double(tick) / ticksPerQuarter;
			if (pos >= trkEnd)
				break;

			uint8_t status = bytes[pos];
			if (status & 0x80u) {
				pos++;
				if (status < 0xF0u)
					runningStatus = status;
			} else {
				status = runningStatus;
			}

			if (status == 0xFFu) {
				if (pos >= trkEnd) break;
				uint8_t metaType = bytes[pos++];
				uint32_t metaLen = 0;
				if (!readVLQ(bytes, trkEnd, pos, metaLen) || pos + metaLen > trkEnd) break;
				if (metaType == 0x51u && metaLen == 3) {
					uint32_t mpq = (uint32_t(bytes[pos]) << 16) | (uint32_t(bytes[pos + 1]) << 8) | uint32_t(bytes[pos + 2]);
					if (mpq > 0) {
						MusicTrack tempoTrack = nullptr;
						if (MusicSequenceGetTempoTrack(inSequence, &tempoTrack) == noErr && tempoTrack) {
							MusicTrackNewExtendedTempoEvent(tempoTrack, beat, 60000000.0 / double(mpq));
						}
					}
				}
				pos += metaLen;
			} else if (status == 0xF0u || status == 0xF7u) {
				uint32_t sysLen = 0;
				if (!readVLQ(bytes, trkEnd, pos, sysLen) || pos + sysLen > trkEnd) break;
				pos += sysLen;
			} else if ((status & 0xF0u) >= 0x80u && (status & 0xF0u) <= 0xE0u) {
				uint8_t hi = status & 0xF0u;
				uint8_t ch = status & 0x0Fu;
				size_t dataBytes = (hi == 0xC0u || hi == 0xD0u) ? 1 : 2;
				if (pos + dataBytes > trkEnd) break;
				uint8_t d1 = bytes[pos++];
				uint8_t d2 = (dataBytes == 2) ? bytes[pos++] : 0;
				if (hi == 0x90u && d2 > 0) {
					activeNotes[ch][d1 & 0x7Fu] = ActiveNote{beat, d2, true};
				} else if (hi == 0x80u || (hi == 0x90u && d2 == 0)) {
					auto& an = activeNotes[ch][d1 & 0x7Fu];
					if (an.active) {
						MIDINoteMessage msg{};
						msg.channel = ch;
						msg.note = d1 & 0x7Fu;
						msg.velocity = an.vel;
						msg.releaseVelocity = d2;
						msg.duration = float(beat > an.startBeat ? (beat - an.startBeat) : 0.01);
						MusicTrackNewMIDINoteEvent(track, an.startBeat, &msg);
						an.active = false;
					}
				} else {
					MIDIChannelMessage cm{};
					cm.status = status;
					cm.data1 = d1;
					cm.data2 = d2;
					MusicTrackNewMIDIChannelEvent(track, beat, &cm);
				}
			} else {
				break;
			}
		}
		pos = trkEnd;
	}
	return noErr;
}

OSStatus MusicSequenceFileLoad(MusicSequence inSequence, CFURLRef inFileRef,
	MusicSequenceFileTypeID inFileTypeHint, MusicSequenceLoadFlags inFlags)
{
	if (!inSequence || !inFileRef)
		return kAudio_ParamError;
	char path[4096];
	if (!CFURLGetFileSystemRepresentation(inFileRef, true, reinterpret_cast<UInt8*>(path), sizeof(path)))
		return kAudio_ParamError;
	FILE* fp = fopen(path, "rb");
	if (!fp)
		return -43; /* fnfErr */
	fseek(fp, 0, SEEK_END);
	long sz = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	if (sz <= 0) {
		fclose(fp);
		return kAudioToolboxErr_InvalidPlayerState;
	}
	std::vector<uint8_t> buf(static_cast<size_t>(sz));
	size_t n = fread(buf.data(), 1, buf.size(), fp);
	fclose(fp);
	CFDataRef data = CFDataCreate(kCFAllocatorDefault, buf.data(), static_cast<CFIndex>(n));
	OSStatus err = MusicSequenceFileLoadData(inSequence, data, inFileTypeHint, inFlags);
	CFRelease(data);
	return err;
}

OSStatus MusicSequenceFileCreateData(MusicSequence inSequence, MusicSequenceFileTypeID inFileType,
	MusicSequenceFileFlags inFlags, SInt16 inResolution, CFDataRef *outData)
{
	(void)inSequence; (void)inFileType; (void)inFlags;
	if (!outData)
		return kAudio_ParamError;
	uint16_t res = (inResolution > 0) ? static_cast<uint16_t>(inResolution) : 480;
	const uint8_t emptySmf[] = {
		'M','T','h','d', 0,0,0,6, 0,1, 0,1, uint8_t(res >> 8), uint8_t(res & 0xFF),
		'M','T','r','k', 0,0,0,4, 0x00, 0xFF, 0x2F, 0x00
	};
	*outData = CFDataCreate(kCFAllocatorDefault, emptySmf, sizeof(emptySmf));
	return noErr;
}

OSStatus MusicSequenceFileCreate(MusicSequence inSequence, CFURLRef inFileRef,
	MusicSequenceFileTypeID inFileType, MusicSequenceFileFlags inFlags, SInt16 inResolution)
{
	if (!inSequence || !inFileRef)
		return kAudio_ParamError;
	CFDataRef data = nullptr;
	OSStatus err = MusicSequenceFileCreateData(inSequence, inFileType, inFlags, inResolution, &data);
	if (err != noErr || !data)
		return err;
	char path[4096];
	if (!CFURLGetFileSystemRepresentation(inFileRef, true, reinterpret_cast<UInt8*>(path), sizeof(path))) {
		CFRelease(data);
		return kAudio_ParamError;
	}
	FILE* fp = fopen(path, "wb");
	if (!fp) {
		CFRelease(data);
		return kAudio_ParamError;
	}
	fwrite(CFDataGetBytePtr(data), 1, static_cast<size_t>(CFDataGetLength(data)), fp);
	fclose(fp);
	CFRelease(data);
	return noErr;
}
