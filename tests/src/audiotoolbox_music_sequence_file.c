// Copyright (C) 2026 Lubos Dolezel
//
// MusicSequenceFileLoadData and MusicSequenceFileLoad (MusicPlayer.h) on small Standard MIDI Files made
// from the "Standard MIDI Files 1.0" specification: the tempo map of a format 1 file, the time resolution,
// files that are refused and leave the sequence as it was, and writing a sequence that is read back. The result
// codes and the handling of overlapping and unended notes, of kMusicSequenceLoadSMF_ChannelsToTracks and of the
// meta events are what macOS 26.7.3 does with the same bytes.
#include <AudioToolbox/AudioToolbox.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// Format 1, 96 ticks per quarter note: a tempo map, then one note of a quarter.
static const UInt8 kFile[] = {
	'M','T','h','d', 0,0,0,6, 0,1, 0,2, 0,96,
	'M','T','r','k', 0,0,0,11, 0x00,0xFF,0x51,0x03,0x07,0xA1,0x20, 0x00,0xFF,0x2F,0x00,
	'M','T','r','k', 0,0,0,11, 0x00,0x90,60,100, 0x60,60,0, 0x00,0xFF,0x2F,0x00
};

static OSStatus load(MusicSequence sequence, const UInt8* bytes, size_t length)
{
	CFDataRef data = CFDataCreate(NULL, bytes, length);
	OSStatus status = MusicSequenceFileLoadData(sequence, data, kMusicSequenceFile_MIDIType,
		kMusicSequenceLoadSMF_PreserveTracks);
	CFRelease(data);
	return status;
}

static UInt32 trackCount(MusicSequence sequence)
{
	UInt32 count = 99;
	CHECK(MusicSequenceGetTrackCount(sequence, &count) == noErr);
	return count;
}

// One track: a time signature, two overlapping notes of one key on channel 1, then a note on channel 0 that
// never ends.
static const UInt8 kNotes[] = {
	'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96,
	'M','T','r','k', 0,0,0,32, 0x00,0xFF,0x58,0x04,4,2,24,8, 0x00,0x91,60,100, 0x60,0x91,60,50,
	0x60,0x81,60,11, 0x60,0x81,60,22, 0x00,0x90,62,90, 0x00,0xFF,0x2F,0x00
};

// The note at the iterator, which then moves on.
static MIDINoteMessage nextNote(MusicEventIterator iterator, MusicTimeStamp* time)
{
	MIDINoteMessage note = { 0 };
	MusicEventType type = 0;
	const void* event = NULL;
	UInt32 size = 0;
	CHECK(MusicEventIteratorGetEventInfo(iterator, time, &type, &event, &size) == noErr);
	CHECK(type == kMusicEventType_MIDINoteMessage);
	if (type == kMusicEventType_MIDINoteMessage)
		note = *(const MIDINoteMessage*) event;
	MusicEventIteratorNextEvent(iterator);
	return note;
}

static void testNotes(void)
{
	MusicSequence sequence = NULL;
	CHECK(NewMusicSequence(&sequence) == noErr);
	CFDataRef data = CFDataCreate(NULL, kNotes, sizeof(kNotes));
	CHECK(MusicSequenceFileLoadData(sequence, data, kMusicSequenceFile_MIDIType, 0) == noErr);
	MusicTrack track = NULL;
	CHECK(MusicSequenceGetIndTrack(sequence, 0, &track) == noErr);
	MusicEventIterator iterator = NULL;
	CHECK(NewMusicEventIterator(track, &iterator) == noErr);
	MusicTimeStamp time = -1;
	// The note that started last ends first.
	MIDINoteMessage note = nextNote(iterator, &time);
	CHECK(time == 0 && note.velocity == 100 && note.releaseVelocity == 22 && note.duration == 3.0f);
	note = nextNote(iterator, &time);
	CHECK(time == 1 && note.velocity == 50 && note.releaseVelocity == 11 && note.duration == 1.0f);
	note = nextNote(iterator, &time);
	CHECK(time == 3 && note.note == 62 && note.releaseVelocity == 0 && note.duration == 0.0f);
	DisposeMusicEventIterator(iterator);
	DisposeMusicSequence(sequence);

	CHECK(NewMusicSequence(&sequence) == noErr);
	CHECK(MusicSequenceFileLoadData(sequence, data, kMusicSequenceFile_MIDIType,
		kMusicSequenceLoadSMF_ChannelsToTracks) == noErr);
	CHECK(trackCount(sequence) == 2);
	CHECK(MusicSequenceGetIndTrack(sequence, 0, &track) == noErr);
	CHECK(NewMusicEventIterator(track, &iterator) == noErr);
	CHECK(nextNote(iterator, &time).channel == 0);
	DisposeMusicEventIterator(iterator);
	DisposeMusicSequence(sequence);
	CFRelease(data);
}

int main(void)
{
	MusicSequence sequence = NULL;
	CHECK(NewMusicSequence(&sequence) == noErr);
	CHECK(load(sequence, kFile, sizeof(kFile)) == noErr);
	// The tempo map is the tempo track, not a track of its own.
	CHECK(trackCount(sequence) == 1);

	MusicTrack tempo = NULL;
	CHECK(MusicSequenceGetTempoTrack(sequence, &tempo) == noErr);
	SInt16 resolution = 0;
	UInt32 size = sizeof(resolution);
	CHECK(MusicTrackGetProperty(tempo, kSequenceTrackProperty_TimeResolution, &resolution, &size) == noErr);
	CHECK(resolution == 96);

	MusicTrack track = NULL;
	CHECK(MusicSequenceGetIndTrack(sequence, 0, &track) == noErr);
	MusicEventIterator iterator = NULL;
	CHECK(NewMusicEventIterator(track, &iterator) == noErr);
	MusicTimeStamp time = -1;
	MusicEventType type = 0;
	const void* event = NULL;
	UInt32 eventSize = 0;
	CHECK(MusicEventIteratorGetEventInfo(iterator, &time, &type, &event, &eventSize) == noErr);
	CHECK(type == kMusicEventType_MIDINoteMessage && time == 0);
	if (type == kMusicEventType_MIDINoteMessage)
		CHECK(((const MIDINoteMessage*) event)->note == 60 && ((const MIDINoteMessage*) event)->duration == 1.0f);
	DisposeMusicEventIterator(iterator);

	// Cut off, with a chunk length past the end (negative as a 32-bit signed number), and with a SMPTE
	// division: refused, and nothing is added. (macOS loads the SMPTE one, with times that are not copied.)
	CHECK(load(sequence, kFile, sizeof(kFile) - 1) == kAudioUnitErr_InvalidFile);
	UInt8 bad[sizeof(kFile)];
	memcpy(bad, kFile, sizeof(kFile));
	memset(bad + 18, 0xFF, 4);
	CHECK(load(sequence, bad, sizeof(bad)) == kAudioUnitErr_InvalidFile);
	memcpy(bad, kFile, sizeof(kFile));
	bad[0] = 'X';
	CHECK(load(sequence, bad, sizeof(bad)) == kAudioUnitErr_UnknownFileType);
	memcpy(bad, kFile, sizeof(kFile));
	bad[9] = 2;
	CHECK(load(sequence, bad, sizeof(bad)) == kAudioUnitErr_UnknownFileType);
	memcpy(bad, kFile, sizeof(kFile));
	bad[12] = 0xE7;
	bad[13] = 40;
	CHECK(load(sequence, bad, sizeof(bad)) != noErr);
	CHECK(trackCount(sequence) == 1);

	CFURLRef directory = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) "/tmp", 4, true);
	CHECK(MusicSequenceFileLoad(sequence, directory, kMusicSequenceFile_MIDIType, 0) == -1);
	CFRelease(directory);

	// A sequence written to data and read back: the tempo, a program change and two notes of one key, one ending
	// where the other starts.
	MusicSequence written = NULL, readBack = NULL;
	MusicTrack out = NULL, outTempo = NULL;
	CHECK(NewMusicSequence(&written) == noErr && NewMusicSequence(&readBack) == noErr);
	CHECK(MusicSequenceGetTempoTrack(written, &outTempo) == noErr);
	CHECK(MusicTrackNewExtendedTempoEvent(outTempo, 0, 100.0) == noErr);
	CHECK(MusicSequenceNewTrack(written, &out) == noErr);
	MIDIChannelMessage program = { 0xC2, 17, 0, 0 };
	CHECK(MusicTrackNewMIDIChannelEvent(out, 0, &program) == noErr);
	MIDINoteMessage first = { 2, 64, 90, 20, 1.5f }, second = { 2, 64, 70, 30, 0.5f };
	CHECK(MusicTrackNewMIDINoteEvent(out, 0, &first) == noErr);
	CHECK(MusicTrackNewMIDINoteEvent(out, 1.5, &second) == noErr);

	CFDataRef data = NULL;
	CHECK(MusicSequenceFileCreateData(written, kMusicSequenceFile_MIDIType, 0, 0, &data) == noErr && data != NULL);
	if (data) {
		CHECK(load(readBack, CFDataGetBytePtr(data), CFDataGetLength(data)) == noErr);
		CHECK(trackCount(readBack) == 1);
		CHECK(MusicSequenceGetIndTrack(readBack, 0, &track) == noErr);
		CHECK(NewMusicEventIterator(track, &iterator) == noErr);
		int notes = 0, programs = 0;
		Boolean has = false;
		while (MusicEventIteratorHasCurrentEvent(iterator, &has) == noErr && has) {
			CHECK(MusicEventIteratorGetEventInfo(iterator, &time, &type, &event, &eventSize) == noErr);
			if (type == kMusicEventType_MIDINoteMessage) {
				const MIDINoteMessage* note = (const MIDINoteMessage*) event;
				const MIDINoteMessage* expected = notes ? &second : &first;
				CHECK(time == (notes ? 1.5 : 0.0) && note->channel == 2 && note->note == 64
					&& note->velocity == expected->velocity && note->releaseVelocity == expected->releaseVelocity
					&& note->duration == expected->duration);
				notes++;
			} else if (type == kMusicEventType_MIDIChannelMessage) {
				const MIDIChannelMessage* message = (const MIDIChannelMessage*) event;
				CHECK(message->status == 0xC2 && message->data1 == 17);
				programs++;
			}
			MusicEventIteratorNextEvent(iterator);
		}
		CHECK(notes == 2 && programs == 1);
		DisposeMusicEventIterator(iterator);
		CHECK(MusicSequenceGetTempoTrack(readBack, &tempo) == noErr);
		CHECK(NewMusicEventIterator(tempo, &iterator) == noErr);
		CHECK(MusicEventIteratorGetEventInfo(iterator, &time, &type, &event, &eventSize) == noErr);
		CHECK(type == kMusicEventType_ExtendedTempo && ((const ExtendedTempoEvent*) event)->bpm == 100.0);
		DisposeMusicEventIterator(iterator);
	}

	// An existing file is only replaced with kMusicSequenceFileFlags_EraseFile.
	char path[] = "/tmp/music_sequence_file.XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	CHECK(write(fd, "keep", 4) == 4);
	close(fd);
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), false);
	CHECK(MusicSequenceFileCreate(written, url, kMusicSequenceFile_MIDIType, 0, 0) != noErr);
	char contents[8] = { 0 };
	fd = open(path, O_RDONLY);
	CHECK(read(fd, contents, sizeof(contents)) == 4 && memcmp(contents, "keep", 4) == 0);
	close(fd);
	CHECK(MusicSequenceFileCreate(written, url, kMusicSequenceFile_MIDIType, kMusicSequenceFileFlags_EraseFile, 0) == noErr);
	fd = open(path, O_RDONLY);
	CHECK(read(fd, contents, sizeof(contents)) == 8 && memcmp(contents, "MThd", 4) == 0);
	close(fd);
	CFRelease(url);
	unlink(path);
	if (data)
		CFRelease(data);
	DisposeMusicSequence(readBack);
	DisposeMusicSequence(written);

	CHECK(DisposeMusicSequence(sequence) == noErr);
	testNotes();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
