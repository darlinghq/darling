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

#include <AudioToolbox/AudioFile.h>
#include <AudioToolbox/MusicPlayer.h>
#include <CarbonCore/MacErrors.h>
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <new>
#include <sys/stat.h>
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

// Reading a Standard MIDI File (the "Standard MIDI Files 1.0" specification of the MIDI Association).
//
// A file is parsed whole before the sequence is touched, so a file that is rejected leaves the sequence as
// it was. What is not supported (SMPTE time divisions, format 2, system exclusive messages split over
// several events, kMusicSequenceLoadSMF_ChannelsToTracks) is kAudio_UnimplementedError.
//
// GUESS: the result codes for a file that is not well formed (kAudioFileInvalidFileError) and for the
// unsupported cases.
namespace
{

struct ParsedFile
{
	SInt16 timeResolution = 480;
	std::vector<MusicEvent> tempoTrack;
	std::vector<std::unique_ptr<OpaqueMusicTrack>> tracks;
};

uint32_t readBE32(const uint8_t* p)
{
	return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

uint16_t readBE16(const uint8_t* p)
{
	return static_cast<uint16_t>((uint16_t(p[0]) << 8) | uint16_t(p[1]));
}

// A variable length quantity: at most four bytes.
bool readVLQ(const uint8_t* data, size_t len, size_t& pos, uint32_t& outVal)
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

template <typename T>
MusicEvent structEvent(MusicTimeStamp time, MusicEventType type, const T& value)
{
	return MusicEvent(time, type, &value, sizeof(value));
}

// The events of one MTrk chunk. tempoMapOnly says that the chunk may be the tempo map of the file, which
// gets no track of its own when it has no channel or system exclusive messages.
OSStatus parseTrack(const uint8_t* data, size_t len, bool tempoMapOnly, ParsedFile& file)
{
	struct Note { double start; uint8_t velocity; };
	std::vector<Note> sounding[16][128];
	std::vector<MusicEvent> events, metaEvents;
	bool hasMessages = false, ended = false;
	uint64_t tick = 0;
	double beat = 0;
	uint8_t runningStatus = 0;
	size_t pos = 0;

	auto addNote = [&](uint8_t channel, uint8_t key, const Note& note, uint8_t releaseVelocity) {
		MIDINoteMessage msg = {};
		msg.channel = channel;
		msg.note = key;
		msg.velocity = note.velocity;
		msg.releaseVelocity = releaseVelocity;
		msg.duration = static_cast<Float32>(beat - note.start);
		MusicEvent event = structEvent(note.start, kMusicEventType_MIDINoteMessage, msg);
		auto at = std::upper_bound(events.begin(), events.end(), note.start,
			[](double time, const MusicEvent& e) { return time < e.time; });
		events.insert(at, std::move(event));
	};

	while (pos < len && !ended) {
		uint32_t delta = 0;
		if (!readVLQ(data, len, pos, delta) || pos >= len)
			return kAudioFileInvalidFileError;
		tick += delta;
		beat = double(tick) / file.timeResolution;

		uint8_t status = data[pos];
		if (status & 0x80u) {
			pos++;
			if (status < 0xF0u)
				runningStatus = status;
		} else {
			// The specification ends running status at a meta or system exclusive event; it is kept here, as
			// that only matters for a file that relies on it.
			status = runningStatus;
		}

		if (status == 0xFFu) {
			if (pos >= len)
				return kAudioFileInvalidFileError;
			const uint8_t metaType = data[pos++];
			uint32_t metaLen = 0;
			if (!readVLQ(data, len, pos, metaLen) || metaLen > len - pos)
				return kAudioFileInvalidFileError;
			if (metaType == 0x2Fu) {
				ended = true;
			} else if (metaType == 0x51u) {
				if (metaLen != 3)
					return kAudioFileInvalidFileError;
				const uint32_t mpq = (uint32_t(data[pos]) << 16) | (uint32_t(data[pos + 1]) << 8) | uint32_t(data[pos + 2]);
				if (mpq == 0)
					return kAudioFileInvalidFileError;
				const ExtendedTempoEvent tempo = { 60000000.0 / double(mpq) };
				file.tempoTrack.push_back(structEvent(beat, kMusicEventType_ExtendedTempo, tempo));
			} else {
				std::vector<UInt8> bytes(offsetof(MIDIMetaEvent, data) + metaLen, 0);
				bytes[offsetof(MIDIMetaEvent, metaEventType)] = metaType;
				const UInt32 length = metaLen;
				std::memcpy(bytes.data() + offsetof(MIDIMetaEvent, dataLength), &length, sizeof(length));
				std::memcpy(bytes.data() + offsetof(MIDIMetaEvent, data), data + pos, metaLen);
				metaEvents.emplace_back(beat, kMusicEventType_Meta, std::move(bytes));
			}
			pos += metaLen;
		} else if (status == 0xF0u || status == 0xF7u) {
			uint32_t sysLen = 0;
			if (!readVLQ(data, len, pos, sysLen) || sysLen > len - pos)
				return kAudioFileInvalidFileError;
			// An F0 event holds the message without its F0; it is complete when it ends with F7.
			if (status == 0xF0u && (sysLen == 0 || data[pos + sysLen - 1] != 0xF7u))
				return kAudio_UnimplementedError;
			const UInt32 length = sysLen + (status == 0xF0u ? 1 : 0);
			std::vector<UInt8> bytes(offsetof(MIDIRawData, data), 0);
			std::memcpy(bytes.data() + offsetof(MIDIRawData, length), &length, sizeof(length));
			if (status == 0xF0u)
				bytes.push_back(0xF0u);
			bytes.insert(bytes.end(), data + pos, data + pos + sysLen);
			events.emplace_back(beat, kMusicEventType_MIDIRawData, std::move(bytes));
			hasMessages = true;
			pos += sysLen;
		} else if (status >= 0x80u && status < 0xF0u) {
			const uint8_t kind = status & 0xF0u;
			const uint8_t channel = status & 0x0Fu;
			const size_t dataBytes = (kind == 0xC0u || kind == 0xD0u) ? 1 : 2;
			if (dataBytes > len - pos)
				return kAudioFileInvalidFileError;
			const uint8_t d1 = data[pos++];
			const uint8_t d2 = (dataBytes == 2) ? data[pos++] : 0;
			if ((d1 | d2) & 0x80u)
				return kAudioFileInvalidFileError;
			hasMessages = true;
			if (kind == 0x90u && d2 > 0) {
				sounding[channel][d1].push_back({ beat, d2 });
			} else if (kind == 0x80u || kind == 0x90u) {
				// A note on with velocity 0 is a note off with velocity 64.
				std::vector<Note>& notes = sounding[channel][d1];
				if (!notes.empty()) {
					// GUESS: of overlapping notes of one key, the one that started first ends first.
					addNote(channel, d1, notes.front(), kind == 0x80u ? d2 : 64);
					notes.erase(notes.begin());
				}
			} else {
				const MIDIChannelMessage message = { status, d1, d2, 0 };
				events.push_back(structEvent(beat, kMusicEventType_MIDIChannelMessage, message));
			}
		} else {
			return kAudioFileInvalidFileError;
		}
	}

	// GUESS: a note that is never ended lasts to the end of its track.
	for (int channel = 0; channel < 16; channel++) {
		for (int key = 0; key < 128; key++) {
			for (const Note& note : sounding[channel][key])
				addNote(channel, key, note, 64);
		}
	}

	if (tempoMapOnly && !hasMessages) {
		for (MusicEvent& e : metaEvents)
			file.tempoTrack.push_back(std::move(e));
		return noErr;
	}

	std::unique_ptr<OpaqueMusicTrack> track(new OpaqueMusicTrack);
	track->events = std::move(events);
	for (MusicEvent& e : metaEvents)
		musicimpl::insertEvent(track.get(), std::move(e));
	// The End of Track event gives the exact end of the track.
	if (ended) {
		track->hasLength = true;
		track->length = beat;
	}
	file.tracks.push_back(std::move(track));
	return noErr;
}

OSStatus parseFile(const uint8_t* bytes, size_t length, ParsedFile& file)
{
	if (length < 14 || std::memcmp(bytes, "MThd", 4) != 0)
		return kAudioFileInvalidFileError;

	const uint32_t headerLength = readBE32(bytes + 4);
	if (headerLength < 6 || headerLength > length - 8)
		return kAudioFileInvalidFileError;

	const uint16_t format = readBE16(bytes + 8);
	const uint16_t numTracks = readBE16(bytes + 10);
	const uint16_t division = readBE16(bytes + 12);
	if (format > 2 || division == 0)
		return kAudioFileInvalidFileError;
	if (format == 2 || (division & 0x8000u))
		return kAudio_UnimplementedError;
	file.timeResolution = static_cast<SInt16>(division);

	size_t pos = 8 + headerLength;
	for (uint16_t found = 0; found < numTracks; ) {
		if (length - pos < 8)
			return kAudioFileInvalidFileError;
		const uint32_t chunkLength = readBE32(bytes + pos + 4);
		const bool isTrack = std::memcmp(bytes + pos, "MTrk", 4) == 0;
		pos += 8;
		if (chunkLength > length - pos)
			return kAudioFileInvalidFileError;
		// Chunks of other types are skipped.
		if (isTrack) {
			OSStatus status = parseTrack(bytes + pos, chunkLength, format == 0 || found == 0, file);
			if (status != noErr)
				return status;
			found++;
		}
		pos += chunkLength;
	}
	return noErr;
}

OSStatus loadFile(MusicSequence sequence, const uint8_t* bytes, size_t length, MusicSequenceLoadFlags flags)
{
	if (flags & kMusicSequenceLoadSMF_ChannelsToTracks)
		return kAudio_UnimplementedError;

	ParsedFile file;
	OSStatus status = parseFile(bytes, length, file);
	if (status != noErr)
		return status;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	// GUESS: a tempo map cannot go into a sequence whose beats are seconds or samples.
	if (sequence->type != kMusicSequenceType_Beats && !file.tempoTrack.empty())
		return kAudioToolboxErr_InvalidSequenceType;

	sequence->tracks.reserve(sequence->tracks.size() + file.tracks.size());
	sequence->tempoTrack.events.reserve(sequence->tempoTrack.events.size() + file.tempoTrack.size());
	for (MusicEvent& e : file.tempoTrack)
		musicimpl::insertEvent(&sequence->tempoTrack, std::move(e));
	for (std::unique_ptr<OpaqueMusicTrack>& track : file.tracks) {
		track->sequence = sequence;
		sequence->tracks.push_back(std::move(track));
	}
	sequence->timeResolution = file.timeResolution;
	return noErr;
}

}

OSStatus MusicSequenceFileLoadData(MusicSequence inSequence, CFDataRef inData,
	MusicSequenceFileTypeID inFileTypeHint, MusicSequenceLoadFlags inFlags)
{
	(void)inFileTypeHint;
	if (!inSequence || !inData)
		return kAudio_ParamError;
	try {
		return loadFile(inSequence, CFDataGetBytePtr(inData), static_cast<size_t>(CFDataGetLength(inData)), inFlags);
	} catch (const std::bad_alloc&) {
		return kAudio_MemFullError;
	}
}

OSStatus MusicSequenceFileLoad(MusicSequence inSequence, CFURLRef inFileRef,
	MusicSequenceFileTypeID inFileTypeHint, MusicSequenceLoadFlags inFlags)
{
	(void)inFileTypeHint;
	if (!inSequence || !inFileRef)
		return kAudio_ParamError;
	char path[4096];
	if (!CFURLGetFileSystemRepresentation(inFileRef, true, reinterpret_cast<UInt8*>(path), sizeof(path)))
		return kAudio_ParamError;

	struct stat info;
	if (stat(path, &info) != 0)
		return kAudio_FileNotFoundError;
	// A directory or a device is not a MIDI file, and neither is anything this large.
	if (!S_ISREG(info.st_mode) || info.st_size > 0x10000000)
		return kAudioFileInvalidFileError;
	FILE* fp = std::fopen(path, "rb");
	if (!fp)
		return kAudio_FilePermissionError;

	try {
		std::vector<uint8_t> buf(static_cast<size_t>(info.st_size));
		const size_t n = buf.empty() ? 0 : std::fread(buf.data(), 1, buf.size(), fp);
		std::fclose(fp);
		fp = nullptr;
		if (n != buf.size())
			return kAudioFileUnspecifiedError;
		return loadFile(inSequence, buf.data(), n, inFlags);
	} catch (const std::bad_alloc&) {
		if (fp)
			std::fclose(fp);
		return kAudio_MemFullError;
	}
}

// Writing a MIDI file is not implemented: no file is created or changed, and no data is returned.
OSStatus MusicSequenceFileCreateData(MusicSequence inSequence, MusicSequenceFileTypeID inFileType,
	MusicSequenceFileFlags inFlags, SInt16 inResolution, CFDataRef *outData)
{
	(void)inFileType; (void)inFlags; (void)inResolution;
	if (!inSequence || !outData)
		return kAudio_ParamError;
	*outData = nullptr;
	return kAudio_UnimplementedError;
}

OSStatus MusicSequenceFileCreate(MusicSequence inSequence, CFURLRef inFileRef,
	MusicSequenceFileTypeID inFileType, MusicSequenceFileFlags inFlags, SInt16 inResolution)
{
	(void)inFileType; (void)inFlags; (void)inResolution;
	if (!inSequence || !inFileRef)
		return kAudio_ParamError;
	return kAudio_UnimplementedError;
}
