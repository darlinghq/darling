// Copyright (C) 2026 Lubos Dolezel
//
// MusicPlayer (MusicPlayer.h). A new player is stopped, at time 0, with a play rate of 1.0 and no
// sequence (MusicPlayerGetSequence then returns kAudioToolboxErr_NoSequence). A sequence cannot be
// set on a playing player nor disposed while a player has it. The time is in beats, not range
// checked, and can be set while playing. A started player's time keeps increasing, scaled by the
// rate through the tempo of the sequence, until it is stopped, and a stopped player stays where it
// got to. The rate must be greater than zero. Time checks use bounds any scheduler satisfies.
// What the documentation leaves open (codes for a player with no sequence, a sequence in use and a bad rate or
// time, starting a started player, the time after setting a sequence) is what macOS 26.7.3 does, observed with
// these checks.
//
// Playback (checkPlayback) goes to a music device the test registers itself, the only node of a graph, so it needs
// no audio output: note-ons and note-offs arrive in order at about their times, the user callback is called, a
// muted track is silent, a looped section repeats and stopping ends the sounding notes.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/HostTime.h>
#include <pthread.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// MusicPlayerStart needs somewhere to send the events: on a Mac with no audio output (a session with no sound) the
// default graph cannot start and Start fails with kAudioToolboxErr_InvalidPlayerState. Where CoreMIDI can make a
// virtual destination (found at run time; Darling's CoreMIDI cannot, and the player needs none there) a track with
// that destination makes the sequence startable. If the player still cannot start the test says so and stops.
typedef OSStatus (*ClientCreateFunction)(CFStringRef, void*, void*, UInt32*);
typedef OSStatus (*DestinationCreateFunction)(UInt32, CFStringRef, void (*)(const void*, void*, void*), void*, UInt32*);

static void ignoreMIDI(const void* packets, void* refCon, void* connRefCon) { (void) packets; (void) refCon; (void) connRefCon; }

static UInt32 g_destination = 0;

static OSStatus newSequence(MusicSequence* outSequence)
{
	OSStatus status = NewMusicSequence(outSequence);
	if (status != noErr)
		return status;
	if (g_destination == 0)
	{
		ClientCreateFunction clientCreate = (ClientCreateFunction) dlsym(RTLD_DEFAULT, "MIDIClientCreate");
		DestinationCreateFunction destinationCreate = (DestinationCreateFunction) dlsym(RTLD_DEFAULT, "MIDIDestinationCreate");
		UInt32 client = 0, destination = 0;
		if (clientCreate && destinationCreate && clientCreate(CFSTR("test"), NULL, NULL, &client) == noErr
			&& destinationCreate(client, CFSTR("test"), ignoreMIDI, NULL, &destination) == noErr)
			g_destination = destination;
	}
	if (g_destination != 0)
	{
		MusicTrack track = NULL;
		if (MusicSequenceNewTrack(*outSequence, &track) == noErr)
			MusicTrackSetDestMIDIEndpoint(track, g_destination);
	}
	return noErr;
}

// Whether a player can start a sequence made by newSequence on this machine
static int canStart(void)
{
	MusicSequence seq = NULL;
	MusicPlayer player = NULL;
	if (newSequence(&seq) != noErr || NewMusicPlayer(&player) != noErr || MusicPlayerSetSequence(player, seq) != noErr)
		return 0;
	OSStatus status = MusicPlayerStart(player);
	MusicPlayerStop(player);
	MusicPlayerSetSequence(player, NULL);
	DisposeMusicPlayer(player);
	DisposeMusicSequence(seq);
	return status == noErr;
}

static double timeOf(MusicPlayer player)
{
	MusicTimeStamp t = -12345;
	CHECK(MusicPlayerGetTime(player, &t) == noErr);
	return t;
}

static int playing(MusicPlayer player)
{
	Boolean b = 9;
	CHECK(MusicPlayerIsPlaying(player, &b) == noErr);
	CHECK(b == 0 || b == 1);
	return b;
}

// The capturing music device.
typedef struct
{
	UInt32 status, data1;
	double seconds; // since the player was started
} Received;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static Received g_received[64];
static int g_count = 0;
static UInt64 g_start = 0;
static int g_userEvents = 0;
static double g_userBeat = -1;
static UInt32 g_userByte = 0;

static double sinceStart(void)
{
	return (AudioGetCurrentHostTime() - g_start) / AudioGetHostClockFrequency();
}

static OSStatus deviceOpen(void* self, AudioComponentInstance instance) { (void) self; (void) instance; return noErr; }
static OSStatus deviceClose(void* self) { free(self); return noErr; }
static OSStatus deviceInitialize(void* self) { (void) self; return noErr; }

static OSStatus deviceMIDIEvent(void* self, UInt32 status, UInt32 data1, UInt32 data2, UInt32 offset)
{
	(void) self; (void) data2; (void) offset;
	pthread_mutex_lock(&g_lock);
	if (g_count < 64)
	{
		Received r = { status, data1, sinceStart() };
		g_received[g_count++] = r;
	}
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

static AudioComponentMethod deviceLookup(SInt16 selector)
{
	switch (selector)
	{
		case kAudioUnitInitializeSelect:
		case kAudioUnitUninitializeSelect: return (AudioComponentMethod) deviceInitialize;
		case kMusicDeviceMIDIEventSelect: return (AudioComponentMethod) deviceMIDIEvent;
		default: return NULL;
	}
}

static AudioComponentPlugInInterface* deviceFactory(const AudioComponentDescription* description)
{
	(void) description;
	AudioComponentPlugInInterface* device = calloc(1, sizeof(*device));
	device->Open = deviceOpen;
	device->Close = deviceClose;
	device->Lookup = deviceLookup;
	return device;
}

static void userCallback(void* data, MusicSequence sequence, MusicTrack track, MusicTimeStamp time,
	const MusicEventUserData* event, MusicTimeStamp start, MusicTimeStamp end)
{
	(void) sequence; (void) track; (void) start; (void) end;
	CHECK(data == &g_userEvents);
	pthread_mutex_lock(&g_lock);
	g_userEvents++;
	g_userBeat = time;
	g_userByte = event->length == 1 ? event->data[0] : 0;
	pthread_mutex_unlock(&g_lock);
}

// The time at which the message with these bytes arrived the given time (0 the first), or -1.
static double arrival(UInt32 status, UInt32 data1, int which)
{
	for (int i = 0; i < g_count; i++)
	{
		if (g_received[i].status == status && g_received[i].data1 == data1 && which-- == 0)
			return g_received[i].seconds;
	}
	return -1;
}

// The upper bound allows for a busy machine.
#define AT(when, expected) ((when) >= (expected) - 0.02 && (when) < (expected) + 0.2)

// At 120 beats per minute, the default, a beat is half a second.
static void checkPlayback(void)
{
	AudioComponentDescription description = { kAudioUnitType_MusicDevice, 'capt', 'Dtst', 0, 0 };
	CHECK(AudioComponentRegister(&description, CFSTR("Darling test: capture"), 0x00010000, deviceFactory) != NULL);
	AUGraph graph = NULL;
	AUNode node = 0;
	CHECK(NewAUGraph(&graph) == noErr && AUGraphAddNode(graph, &description, &node) == noErr);
	CHECK(AUGraphOpen(graph) == noErr);

	MusicSequence sequence = NULL;
	MusicTrack track = NULL, muted = NULL, looped = NULL;
	MusicPlayer player = NULL;
	CHECK(NewMusicSequence(&sequence) == noErr && NewMusicPlayer(&player) == noErr);
	CHECK(MusicSequenceSetAUGraph(sequence, graph) == noErr);
	CHECK(MusicSequenceSetUserCallback(sequence, userCallback, &g_userEvents) == noErr);
	CHECK(MusicSequenceNewTrack(sequence, &track) == noErr);
	CHECK(MusicSequenceNewTrack(sequence, &muted) == noErr);
	CHECK(MusicSequenceNewTrack(sequence, &looped) == noErr);
	CHECK(MusicTrackSetDestNode(track, node) == noErr);
	// The other two tracks have no destination: they play on the music device of the graph.

	MIDINoteMessage shortNote = { 1, 60, 100, 0, 0.5 };
	MIDINoteMessage longNote = { 1, 62, 100, 0, 100 };
	CHECK(MusicTrackNewMIDINoteEvent(track, 0.5, &shortNote) == noErr);
	CHECK(MusicTrackNewMIDINoteEvent(track, 1.5, &longNote) == noErr);
	MusicEventUserData user = { 1, { 42 } };
	CHECK(MusicTrackNewUserEvent(track, 1.0, &user) == noErr);

	MIDINoteMessage silent = { 1, 64, 100, 0, 0.5 };
	Boolean yes = 1;
	CHECK(MusicTrackNewMIDINoteEvent(muted, 0.5, &silent) == noErr);
	CHECK(MusicTrackSetProperty(muted, kSequenceTrackProperty_MuteStatus, &yes, sizeof(yes)) == noErr);

	MIDIChannelMessage control = { 0xB2, 7, 90, 0 };
	MusicTimeStamp length = 1;
	MusicTrackLoopInfo loop = { 1, 2 };
	CHECK(MusicTrackNewMIDIChannelEvent(looped, 0.25, &control) == noErr);
	CHECK(MusicTrackSetProperty(looped, kSequenceTrackProperty_TrackLength, &length, sizeof(length)) == noErr);
	CHECK(MusicTrackSetProperty(looped, kSequenceTrackProperty_LoopInfo, &loop, sizeof(loop)) == noErr);

	CHECK(MusicPlayerSetSequence(player, sequence) == noErr);
	CHECK(MusicPlayerPreroll(player) == noErr);
	g_start = AudioGetCurrentHostTime();
	CHECK(MusicPlayerStart(player) == noErr);
	usleep(1100000);
	CHECK(playing(player));
	const double stoppedAt = sinceStart();
	CHECK(MusicPlayerStop(player) == noErr);
	const int countAtStop = g_count;
	usleep(100000);

	pthread_mutex_lock(&g_lock);
	CHECK(g_count == countAtStop); // nothing after stopping
	CHECK(AT(arrival(0x91, 60, 0), 0.25));
	CHECK(AT(arrival(0x81, 60, 0), 0.5));
	CHECK(AT(arrival(0x91, 62, 0), 0.75));
	CHECK(arrival(0x81, 62, 0) >= stoppedAt - 0.02); // ended by stopping
	CHECK(arrival(0xB1, 123, 0) >= stoppedAt - 0.02);
	CHECK(arrival(0x91, 64, 0) == -1); // muted
	CHECK(AT(arrival(0xB2, 7, 0), 0.125));
	CHECK(AT(arrival(0xB2, 7, 1), 0.625));
	CHECK(arrival(0xB2, 7, 2) == -1); // two times in all
	CHECK(g_userEvents == 1 && g_userBeat == 1.0 && g_userByte == 42);
	pthread_mutex_unlock(&g_lock);

	CHECK(DisposeMusicPlayer(player) == noErr);
	CHECK(DisposeMusicSequence(sequence) == noErr);
	CHECK(DisposeAUGraph(graph) == noErr);
}

int main(void)
{
	checkPlayback();
	if (!canStart())
	{
		printf("SKIP: MusicPlayerStart does not work here (no audio output and no MIDI destination)\n");
		return g_failures ? 1 : 0;
	}
	MusicPlayer player = NULL;
	CHECK(NewMusicPlayer(NULL) == kAudio_ParamError);
	CHECK(NewMusicPlayer(&player) == noErr && player != NULL);

	// A new player.
	MusicSequence got = (MusicSequence) 1;
	CHECK(MusicPlayerGetSequence(player, &got) == kAudioToolboxErr_NoSequence);
	CHECK(!playing(player));
	CHECK(timeOf(player) == 0);
	Float64 rate = 0;
	CHECK(MusicPlayerGetPlayRateScalar(player, &rate) == noErr && rate == 1.0);

	// With no sequence there is nothing to preroll, start or stop (observed on macOS 26.7.3 and 10.14.4)
	CHECK(MusicPlayerPreroll(player) == kAudioToolboxErr_NoSequence);
	CHECK(MusicPlayerStart(player) == kAudioToolboxErr_NoSequence);
	CHECK(!playing(player));
	CHECK(MusicPlayerStop(player) == kAudioToolboxErr_NoSequence);

	// The sequence of a player; a sequence in use cannot be disposed (kAudioToolboxErr_CannotDoInCurrentContext,
	// observed on macOS 26.7.3).
	MusicSequence seq = NULL;
	MusicTrack tempo = NULL;
	CHECK(newSequence(&seq) == noErr);
	CHECK(MusicSequenceGetTempoTrack(seq, &tempo) == noErr);
	CHECK(MusicTrackNewExtendedTempoEvent(tempo, 0, 60) == noErr);
	CHECK(MusicPlayerSetSequence(player, seq) == noErr);
	CHECK(MusicPlayerGetSequence(player, &got) == noErr && got == seq);
	CHECK(DisposeMusicSequence(seq) == kAudioToolboxErr_CannotDoInCurrentContext);
	CHECK(MusicPlayerPreroll(player) == noErr);

	// Time while stopped; it is not range checked: a time below zero or not a number is accepted.
	CHECK(MusicPlayerSetTime(player, 3.5) == noErr);
	CHECK(timeOf(player) == 3.5);
	CHECK(MusicPlayerSetTime(player, -2.0) == noErr);
	CHECK(timeOf(player) == -2.0);
	CHECK(MusicPlayerSetTime(player, NAN) == noErr);
	CHECK(isnan(timeOf(player)));
	CHECK(MusicPlayerSetTime(player, 0) == noErr);

	// Rates: greater than zero; kAudio_ParamError otherwise (not a number too).
	CHECK(MusicPlayerSetPlayRateScalar(player, NAN) == kAudio_ParamError);
	CHECK(MusicPlayerSetPlayRateScalar(player, 0) == kAudio_ParamError);
	CHECK(MusicPlayerSetPlayRateScalar(player, -1) == kAudio_ParamError);
	CHECK(MusicPlayerGetPlayRateScalar(player, &rate) == noErr && rate == 1.0);
	CHECK(MusicPlayerSetPlayRateScalar(player, 8.0) == noErr);
	CHECK(MusicPlayerGetPlayRateScalar(player, &rate) == noErr && rate == 8.0);

	// Playing: at 60 beats per minute and a rate of 8, 0.25 seconds are at least 2 beats.
	CHECK(MusicPlayerStart(player) == noErr);
	CHECK(playing(player));
	// Starting a player that is playing is noErr.
	CHECK(MusicPlayerStart(player) == noErr);
	usleep(250000);
	double t1 = timeOf(player);
	CHECK(t1 >= 2.0 * 0.95);
	usleep(10000);
	CHECK(timeOf(player) >= t1);

	// A sequence cannot be set while the player plays: kAudioToolboxErr_InvalidPlayerState.
	CHECK(MusicPlayerSetSequence(player, NULL) == kAudioToolboxErr_InvalidPlayerState);
	CHECK(MusicPlayerGetSequence(player, &got) == noErr && got == seq);

	// Setting the time of a playing player: it continues from there.
	CHECK(MusicPlayerSetTime(player, 100.0) == noErr);
	double t2 = timeOf(player);
	CHECK(t2 >= 100.0);
	CHECK(playing(player));

	// Stopping keeps the position; a stopped player does not advance.
	CHECK(MusicPlayerStop(player) == noErr);
	CHECK(!playing(player));
	double stopped = timeOf(player);
	CHECK(stopped >= 100.0);
	usleep(50000);
	CHECK(timeOf(player) == stopped);
	CHECK(MusicPlayerStop(player) == noErr);

	// Changing the rate of a playing player continues from its position at the new rate: 0.05 seconds
	// at 1 beat a second, then 0.02 seconds at 1000 times that.
	CHECK(MusicPlayerSetTime(player, 0) == noErr);
	CHECK(MusicPlayerSetPlayRateScalar(player, 1.0) == noErr);
	CHECK(MusicPlayerStart(player) == noErr);
	usleep(50000);
	CHECK(MusicPlayerSetPlayRateScalar(player, 1000.0) == noErr);
	usleep(20000);
	CHECK(timeOf(player) >= 0.05 * 0.95 + 20.0 * 0.95);
	CHECK(MusicPlayerStop(player) == noErr);

	// The player does not own the sequence; it can be replaced or removed, and then the sequence can go.
	// QUIRK test: setting a sequence puts the time of the player back to 0 (observed on macOS 26.7.3).
	MusicSequence seq2 = NULL;
	CHECK(newSequence(&seq2) == noErr);
	CHECK(MusicPlayerSetTime(player, 7.0) == noErr);
	CHECK(MusicPlayerSetSequence(player, seq2) == noErr);
	CHECK(timeOf(player) == 0.0);
	CHECK(DisposeMusicSequence(seq) == noErr);
	CHECK(DisposeMusicSequence(seq2) == kAudioToolboxErr_CannotDoInCurrentContext);
	CHECK(MusicPlayerSetSequence(player, NULL) == noErr);
	CHECK(MusicPlayerGetSequence(player, &got) == kAudioToolboxErr_NoSequence);
	CHECK(DisposeMusicSequence(seq2) == noErr);

	// Disposing a player releases its sequence, even while it plays.
	CHECK(newSequence(&seq) == noErr);
	CHECK(MusicPlayerSetSequence(player, seq) == noErr);
	CHECK(MusicPlayerStart(player) == noErr);
	CHECK(DisposeMusicPlayer(player) == noErr);
	CHECK(DisposeMusicSequence(seq) == noErr);

	CHECK(DisposeMusicPlayer(NULL) == kAudio_ParamError);

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
