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
// it was (macOS 26.7.3 keeps the tracks it had read). The result codes and what becomes of files that are not
// well formed are those observed there (black box): kAudioUnitErr_UnknownFileType for another magic, a header
// shorter than 6 bytes, format 2 and above and a header without tracks, kAudioUnitErr_InvalidFile for a file
// that is cut short, lacks an End of Track or has an undefined status, and -1 for a path that cannot be read.
//
// What macOS does differently for broken or unusual files is not copied: it returns noErr for a tempo event of
// the wrong length or of 0, and loads no events of a chunk that has an F7 escape event.
//
// SMPTE time divisions are kAudio_UnimplementedError here. macOS 26.7.3 returns noErr for them and gives the
// events the negated number of seconds as their time, which is not copied.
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

// The events of one MTrk chunk. Tempo, time signature and SMPTE offset events go to the tempo track; a chunk
// with nothing else gets no track of its own.
OSStatus parseTrack(const uint8_t* data, size_t len, ParsedFile& file)
{
	struct Note { double start; uint8_t velocity; size_t order; };
	std::vector<Note> sounding[16][128];
	// The events with their place in the file; a note has that of its start.
	std::vector<std::pair<size_t, MusicEvent>> events;
	size_t order = 0;
	bool ended = false, stopped = false, unfinishedSysEx = false;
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
		events.emplace_back(note.order, std::move(event));
	};

	while (pos < len && !ended) {
		uint32_t delta = 0;
		if (!readVLQ(data, len, pos, delta) || pos >= len)
			return kAudioUnitErr_InvalidFile;
		tick += delta;
		beat = double(tick) / file.timeResolution;

		uint8_t status = data[pos];
		if (status & 0x80u) {
			pos++;
			if (status < 0xF0u)
				runningStatus = status;
		} else if (runningStatus) {
			status = runningStatus;
		} else {
			// A data byte without running status, which meta and system exclusive events end: the rest of
			// the chunk is dropped without an error.
			stopped = true;
			break;
		}
		if (status >= 0xF0u)
			runningStatus = 0;

		if (status == 0xFFu) {
			if (pos >= len)
				return kAudioUnitErr_InvalidFile;
			const uint8_t metaType = data[pos++];
			uint32_t metaLen = 0;
			// An End of Track event ends the chunk, even one cut off before its length.
			if (metaType == 0x2Fu) {
				ended = true;
				break;
			}
			if (!readVLQ(data, len, pos, metaLen) || metaLen > len - pos)
				return kAudioUnitErr_InvalidFile;
			if (metaType == 0x51u) {
				if (metaLen != 3)
					return kAudioUnitErr_InvalidFile;
				const uint32_t mpq = (uint32_t(data[pos]) << 16) | (uint32_t(data[pos + 1]) << 8) | uint32_t(data[pos + 2]);
				if (mpq == 0)
					return kAudioUnitErr_InvalidFile;
				const ExtendedTempoEvent tempo = { 60000000.0 / double(mpq) };
				file.tempoTrack.push_back(structEvent(beat, kMusicEventType_ExtendedTempo, tempo));
			} else {
				const bool tempoMap = metaType == 0x54u || metaType == 0x58u;
				std::vector<UInt8> bytes(offsetof(MIDIMetaEvent, data) + metaLen, 0);
				bytes[offsetof(MIDIMetaEvent, metaEventType)] = metaType;
				const UInt32 length = metaLen;
				std::memcpy(bytes.data() + offsetof(MIDIMetaEvent, dataLength), &length, sizeof(length));
				std::memcpy(bytes.data() + offsetof(MIDIMetaEvent, data), data + pos, metaLen);
				MusicEvent event(beat, kMusicEventType_Meta, std::move(bytes));
				if (tempoMap)
					file.tempoTrack.push_back(std::move(event));
				else
					events.emplace_back(order++, std::move(event));
			}
			pos += metaLen;
		} else if (status == 0xF0u || status == 0xF7u) {
			uint32_t sysLen = 0;
			if (!readVLQ(data, len, pos, sysLen) || sysLen > len - pos)
				return kAudioUnitErr_InvalidFile;
			// An F0 event holds the message without its F0. One that does not end with F7 is kept as it is,
			// and a file that continues it in F7 events is rejected.
			if (status == 0xF0u)
				unfinishedSysEx = sysLen == 0 || data[pos + sysLen - 1] != 0xF7u;
			else if (unfinishedSysEx)
				return kAudioUnitErr_InvalidFile;
			const UInt32 length = sysLen + (status == 0xF0u ? 1 : 0);
			std::vector<UInt8> bytes(offsetof(MIDIRawData, data), 0);
			std::memcpy(bytes.data() + offsetof(MIDIRawData, length), &length, sizeof(length));
			if (status == 0xF0u)
				bytes.push_back(0xF0u);
			bytes.insert(bytes.end(), data + pos, data + pos + sysLen);
			events.emplace_back(order++, MusicEvent(beat, kMusicEventType_MIDIRawData, std::move(bytes)));
			pos += sysLen;
		} else if (status >= 0x80u && status < 0xF0u) {
			const uint8_t kind = status & 0xF0u;
			const uint8_t channel = status & 0x0Fu;
			const size_t dataBytes = (kind == 0xC0u || kind == 0xD0u) ? 1 : 2;
			if (dataBytes > len - pos)
				return kAudioUnitErr_InvalidFile;
			const uint8_t d1 = data[pos++];
			// The top bit of a second data byte is ignored.
			const uint8_t d2 = (dataBytes == 2) ? (data[pos++] & 0x7Fu) : 0;
			if (d1 & 0x80u)
				return kAudioUnitErr_InvalidFile;
			if (kind == 0x90u && d2 > 0) {
				sounding[channel][d1].push_back({ beat, d2, order++ });
			} else if (kind == 0x80u || kind == 0x90u) {
				// The release velocity of a note on with velocity 0 is 0. Of overlapping notes of one key, the
				// one that started last ends first.
				std::vector<Note>& notes = sounding[channel][d1];
				if (!notes.empty()) {
					addNote(channel, d1, notes.back(), d2);
					notes.pop_back();
				}
			} else {
				const MIDIChannelMessage message = { status, d1, d2, 0 };
				events.emplace_back(order++, structEvent(beat, kMusicEventType_MIDIChannelMessage, message));
			}
		} else {
			return kAudioUnitErr_InvalidFile;
		}
	}

	if (!ended && !stopped)
		return kAudioUnitErr_InvalidFile;

	const double endBeat = beat;

	// A note that is never ended has no duration.
	for (int channel = 0; channel < 16; channel++) {
		for (int key = 0; key < 128; key++) {
			for (const Note& note : sounding[channel][key]) {
				beat = note.start;
				addNote(channel, key, note, 0);
			}
		}
	}

	if (events.empty())
		return noErr;

	// Time never goes back within a chunk, so the order of the file is also the order of time.
	std::sort(events.begin(), events.end(),
		[](const std::pair<size_t, MusicEvent>& x, const std::pair<size_t, MusicEvent>& y) { return x.first < y.first; });
	std::unique_ptr<OpaqueMusicTrack> track(new OpaqueMusicTrack);
	track->events.reserve(events.size());
	for (std::pair<size_t, MusicEvent>& e : events)
		track->events.push_back(std::move(e.second));
	// The End of Track event gives the exact end of the track.
	if (ended) {
		track->hasLength = true;
		track->length = endBeat;
	}
	file.tracks.push_back(std::move(track));
	return noErr;
}

OSStatus parseFile(const uint8_t* bytes, size_t length, ParsedFile& file)
{
	if (length < 8)
		return kAudioUnitErr_InvalidFile;
	if (std::memcmp(bytes, "MThd", 4) != 0)
		return kAudioUnitErr_UnknownFileType;

	const uint32_t headerLength = readBE32(bytes + 4);
	if (headerLength < 6)
		return kAudioUnitErr_UnknownFileType;
	if (length < 14 || headerLength > length - 8)
		return kAudioUnitErr_InvalidFile;

	const uint16_t format = readBE16(bytes + 8);
	const uint16_t numTracks = readBE16(bytes + 10);
	const uint16_t division = readBE16(bytes + 12);
	if (format >= 2 || numTracks == 0)
		return kAudioUnitErr_UnknownFileType;
	if (division & 0x8000u)
		return kAudio_UnimplementedError;
	// A division of 0 is read as 480.
	file.timeResolution = static_cast<SInt16>(division ? division : 480);

	size_t pos = 8 + headerLength;
	for (uint16_t found = 0; found < numTracks; ) {
		if (length - pos < 8)
			return kAudioUnitErr_InvalidFile;
		const uint32_t chunkLength = readBE32(bytes + pos + 4);
		const bool isTrack = std::memcmp(bytes + pos, "MTrk", 4) == 0;
		pos += 8;
		if (chunkLength > length - pos)
			return kAudioUnitErr_InvalidFile;
		// Chunks of other types are skipped.
		if (isTrack) {
			OSStatus status = parseTrack(bytes + pos, chunkLength, file);
			if (status != noErr)
				return status;
			found++;
		}
		pos += chunkLength;
	}
	return noErr;
}

// kMusicSequenceLoadSMF_ChannelsToTracks: one track for each channel, in channel order, then one for the other
// events if there are any. Each is as long as the longest track of the file.
void splitByChannel(ParsedFile& file)
{
	std::unique_ptr<OpaqueMusicTrack> split[17];
	MusicTimeStamp length = 0;
	for (std::unique_ptr<OpaqueMusicTrack>& track : file.tracks) {
		if (track->hasLength)
			length = std::max(length, track->length);
		for (MusicEvent& e : track->events) {
			int slot = 16;
			if (e.type == kMusicEventType_MIDINoteMessage)
				slot = e.data[offsetof(MIDINoteMessage, channel)] & 0x0F;
			else if (e.type == kMusicEventType_MIDIChannelMessage)
				slot = e.data[offsetof(MIDIChannelMessage, status)] & 0x0F;
			if (!split[slot])
				split[slot].reset(new OpaqueMusicTrack);
			musicimpl::insertEvent(split[slot].get(), std::move(e));
		}
	}
	file.tracks.clear();
	for (std::unique_ptr<OpaqueMusicTrack>& track : split) {
		if (!track)
			continue;
		track->hasLength = true;
		track->length = length;
		file.tracks.push_back(std::move(track));
	}
}

OSStatus loadFile(MusicSequence sequence, const uint8_t* bytes, size_t length, MusicSequenceLoadFlags flags)
{
	ParsedFile file;
	OSStatus status = parseFile(bytes, length, file);
	if (status != noErr)
		return status;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	if (flags & kMusicSequenceLoadSMF_ChannelsToTracks)
		splitByChannel(file);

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
	// A missing or unreadable file and a directory are -1.
	if (stat(path, &info) != 0 || S_ISDIR(info.st_mode))
		return -1;
	// A device is not a MIDI file, and neither is anything this large.
	if (!S_ISREG(info.st_mode) || info.st_size > 0x10000000)
		return kAudioUnitErr_InvalidFile;
	FILE* fp = std::fopen(path, "rb");
	if (!fp)
		return -1;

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
