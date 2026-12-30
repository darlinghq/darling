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
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <new>
#include <sys/stat.h>
#include <unistd.h>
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

// Writing a Standard MIDI File: format 1, the tempo track first, then one chunk per track. Events that a MIDI file
// cannot hold (user events, extended notes, parameters, AU presets) are left out.
// GUESS: what macOS does with those, and the result codes for the failures here and below.
namespace
{

void writeBE(std::vector<UInt8>& out, uint32_t value, int bytes)
{
	for (int shift = (bytes - 1) * 8; shift >= 0; shift -= 8)
		out.push_back(static_cast<UInt8>(value >> shift));
}

void writeVLQ(std::vector<UInt8>& out, uint32_t value)
{
	UInt8 bytes[5];
	int count = 0;
	do {
		bytes[count++] = value & 0x7Fu;
		value >>= 7;
	} while (value);
	while (count > 1)
		out.push_back(bytes[--count] | 0x80u);
	out.push_back(bytes[0]);
}

// One message of a chunk. Of the messages of one tick the ends of notes come first, so that a note that ends where
// the next one of its key starts is read back as two notes.
struct TimedMessage
{
	uint64_t tick;
	int order;
	std::vector<UInt8> bytes;
};

// The ticks of a position; positions before the start are moved to it.
bool tickOf(MusicTimeStamp beats, SInt16 resolution, uint64_t& tick)
{
	const double ticks = beats * resolution;
	// Not a number fails this comparison too. The limit keeps every delta time writable.
	if (!(ticks <= double(0x0FFFFFFF)))
		return false;
	tick = ticks > 0 ? static_cast<uint64_t>(ticks + 0.5) : 0;
	return true;
}

bool writeTrack(const OpaqueMusicTrack& track, SInt16 resolution, std::vector<UInt8>& out)
{
	std::vector<TimedMessage> messages;
	uint64_t end = 0;

	for (const MusicEvent& event : track.events) {
		uint64_t tick = 0;
		if (!tickOf(event.time, resolution, tick))
			return false;
		std::vector<UInt8> bytes;

		if (event.type == kMusicEventType_MIDINoteMessage) {
			MIDINoteMessage note;
			std::memcpy(&note, event.data.data(), sizeof(note));
			uint64_t off = 0;
			if (!tickOf(event.time + note.duration, resolution, off))
				return false;
			// A note on and off in one tick would be read in the wrong order.
			off = std::max(off, tick + 1);
			const UInt8 channel = note.channel & 0x0Fu;
			const UInt8 key = note.note & 0x7Fu;
			const UInt8 velocity = std::max<UInt8>(note.velocity & 0x7Fu, 1);
			bytes = { static_cast<UInt8>(0x90u | channel), key, velocity };
			messages.push_back({ off, 0, { static_cast<UInt8>(0x80u | channel), key,
				static_cast<UInt8>(note.releaseVelocity & 0x7Fu) } });
			end = std::max(end, off);
		} else if (event.type == kMusicEventType_MIDIChannelMessage) {
			MIDIChannelMessage message;
			std::memcpy(&message, event.data.data(), sizeof(message));
			const UInt8 kind = message.status & 0xF0u;
			if (message.status < 0x80u || message.status >= 0xF0u)
				continue;
			bytes = { message.status, static_cast<UInt8>(message.data1 & 0x7Fu) };
			if (kind != 0xC0u && kind != 0xD0u)
				bytes.push_back(message.data2 & 0x7Fu);
		} else if (event.type == kMusicEventType_MIDIRawData) {
			UInt32 length = 0;
			std::memcpy(&length, event.data.data() + offsetof(MIDIRawData, length), sizeof(length));
			const UInt8* data = event.data.data() + offsetof(MIDIRawData, data);
			if (length == 0 || length > 0x0FFFFFFFu)
				continue;
			// An F0 event leaves out its F0; anything else is written as it is, in an F7 event.
			const bool sysex = data[0] == 0xF0u;
			bytes.push_back(sysex ? 0xF0u : 0xF7u);
			writeVLQ(bytes, length - (sysex ? 1 : 0));
			bytes.insert(bytes.end(), data + (sysex ? 1 : 0), data + length);
		} else if (event.type == kMusicEventType_Meta) {
			const UInt8 metaType = event.data[offsetof(MIDIMetaEvent, metaEventType)];
			UInt32 length = 0;
			std::memcpy(&length, event.data.data() + offsetof(MIDIMetaEvent, dataLength), sizeof(length));
			const UInt8* data = event.data.data() + offsetof(MIDIMetaEvent, data);
			// The End of Track event is written below.
			if (metaType == 0x2Fu || metaType >= 0x80u || length > 0x0FFFFFFFu)
				continue;
			bytes = { 0xFFu, metaType };
			writeVLQ(bytes, length);
			bytes.insert(bytes.end(), data, data + length);
		} else if (event.type == kMusicEventType_ExtendedTempo) {
			ExtendedTempoEvent tempo;
			std::memcpy(&tempo, event.data.data(), sizeof(tempo));
			if (!(tempo.bpm > 0))
				continue;
			const uint32_t mpq = static_cast<uint32_t>(std::min(std::max(60000000.0 / tempo.bpm + 0.5, 1.0), double(0xFFFFFF)));
			bytes = { 0xFFu, 0x51u, 3 };
			writeBE(bytes, mpq, 3);
		} else {
			continue;
		}
		messages.push_back({ tick, 1, std::move(bytes) });
		end = std::max(end, tick);
	}

	std::stable_sort(messages.begin(), messages.end(), [](const TimedMessage& a, const TimedMessage& b) {
		return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
	});

	if (track.hasLength) {
		uint64_t length = 0;
		if (!tickOf(track.length, resolution, length))
			return false;
		end = std::max(end, length);
	}

	std::vector<UInt8> chunk;
	uint64_t last = 0;
	for (const TimedMessage& message : messages) {
		writeVLQ(chunk, static_cast<uint32_t>(message.tick - last));
		last = message.tick;
		chunk.insert(chunk.end(), message.bytes.begin(), message.bytes.end());
	}
	writeVLQ(chunk, static_cast<uint32_t>(end - last));
	chunk.insert(chunk.end(), { 0xFFu, 0x2Fu, 0x00u });

	out.insert(out.end(), { 'M', 'T', 'r', 'k' });
	writeBE(out, static_cast<uint32_t>(chunk.size()), 4);
	out.insert(out.end(), chunk.begin(), chunk.end());
	return true;
}

// A resolution of 0 stands for the time resolution of the sequence (MusicPlayer.h).
OSStatus writeFile(MusicSequence sequence, MusicSequenceFileTypeID fileType, SInt16 resolution, std::vector<UInt8>& out)
{
	if (fileType == kMusicSequenceFile_iMelodyType)
		return kAudio_UnimplementedError;
	if ((fileType != kMusicSequenceFile_MIDIType && fileType != kMusicSequenceFile_AnyType) || resolution < 0)
		return kAudio_ParamError;

	std::lock_guard<std::mutex> guard(musicimpl::lock());
	// The times of a file are in beats.
	if (sequence->type != kMusicSequenceType_Beats)
		return kAudioToolboxErr_InvalidSequenceType;
	if (resolution == 0)
		resolution = sequence->timeResolution;
	if (resolution <= 0 || sequence->tracks.size() >= 0xFFFF)
		return kAudio_ParamError;

	out.insert(out.end(), { 'M', 'T', 'h', 'd' });
	writeBE(out, 6, 4);
	writeBE(out, 1, 2);
	writeBE(out, static_cast<uint32_t>(sequence->tracks.size() + 1), 2);
	writeBE(out, static_cast<uint32_t>(resolution), 2);
	if (!writeTrack(sequence->tempoTrack, resolution, out))
		return kAudio_ParamError;
	for (const std::unique_ptr<OpaqueMusicTrack>& track : sequence->tracks) {
		if (!writeTrack(*track, resolution, out))
			return kAudio_ParamError;
	}
	return noErr;
}

}

OSStatus MusicSequenceFileCreateData(MusicSequence inSequence, MusicSequenceFileTypeID inFileType,
	MusicSequenceFileFlags inFlags, SInt16 inResolution, CFDataRef *outData)
{
	(void)inFlags; // only about files
	if (!inSequence || !outData)
		return kAudio_ParamError;
	*outData = nullptr;
	try {
		std::vector<UInt8> bytes;
		const OSStatus status = writeFile(inSequence, inFileType, inResolution, bytes);
		if (status != noErr)
			return status;
		*outData = CFDataCreate(kCFAllocatorDefault, bytes.data(), static_cast<CFIndex>(bytes.size()));
		return *outData ? noErr : kAudio_MemFullError;
	} catch (const std::bad_alloc&) {
		return kAudio_MemFullError;
	}
}

// An existing file is replaced only with kMusicSequenceFileFlags_EraseFile; without it the file is left as it is.
OSStatus MusicSequenceFileCreate(MusicSequence inSequence, CFURLRef inFileRef,
	MusicSequenceFileTypeID inFileType, MusicSequenceFileFlags inFlags, SInt16 inResolution)
{
	if (!inSequence || !inFileRef)
		return kAudio_ParamError;
	char path[4096];
	if (!CFURLGetFileSystemRepresentation(inFileRef, true, reinterpret_cast<UInt8*>(path), sizeof(path)))
		return kAudio_ParamError;

	try {
		std::vector<UInt8> bytes;
		const OSStatus status = writeFile(inSequence, inFileType, inResolution, bytes);
		if (status != noErr)
			return status;

		const bool erase = (inFlags & kMusicSequenceFileFlags_EraseFile) != 0;
		const int fd = open(path, O_WRONLY | O_CREAT | (erase ? O_TRUNC : O_EXCL), 0666);
		if (fd < 0)
			return errno == EEXIST ? dupFNErr : kAudio_FilePermissionError;
		size_t done = 0;
		while (done < bytes.size()) {
			const ssize_t n = write(fd, bytes.data() + done, bytes.size() - done);
			if (n < 0 && errno == EINTR)
				continue;
			if (n <= 0)
				break;
			done += static_cast<size_t>(n);
		}
		if (close(fd) != 0 || done != bytes.size())
			return kAudioFileUnspecifiedError;
		return noErr;
	} catch (const std::bad_alloc&) {
		return kAudio_MemFullError;
	}
}
