// Copyright (C) 2026 Lubos Dolezel
//
// The DLSSynth music device (kAudioUnitType_MusicDevice, kAudioUnitSubType_DLSSynth) rendered offline:
// the component, the sound bank property, the instrument properties, MusicDeviceMIDIEvent, SysEx,
// StartNote and StopNote, the sample offset of an event, and playing through an AUGraph into a generic
// output unit. The sound font is made by this test from a generated sine wave, so no sound data is
// shipped. Where the headers are silent (error codes, instrument IDs, what is readable), the expected
// values are those of macOS 26.7.3, observed with these calls.
//
// clang audiotoolbox_dlssynth.c -framework AudioToolbox -framework CoreServices -framework CoreFoundation
#include <AudioToolbox/AudioToolbox.h>
#include <CoreServices/CoreServices.h>
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_STATUS(expr, want) do { OSStatus s_ = (expr); if (s_ != (want)) { printf("FAIL %d: %s = %d, expected %d\n", __LINE__, #expr, (int) s_, (int) (want)); g_failures++; } } while (0)

// ---- a SoundFont 2 bank made from a generated sine wave (SoundFont 2.04 specification) ----
typedef struct { uint8_t data[32768]; size_t len; } SF2Buffer;

static void sf2_u8(SF2Buffer* b, unsigned v) { b->data[b->len++] = (uint8_t) v; }
static void sf2_u16(SF2Buffer* b, unsigned v) { sf2_u8(b, v & 0xff); sf2_u8(b, (v >> 8) & 0xff); }
static void sf2_u32(SF2Buffer* b, uint32_t v) { sf2_u16(b, v & 0xffff); sf2_u16(b, v >> 16); }
static void sf2_tag(SF2Buffer* b, const char* t) { memcpy(b->data + b->len, t, 4); b->len += 4; }
static void sf2_name(SF2Buffer* b, const char* n) { char s[20] = {0}; strncpy(s, n, 19); memcpy(b->data + b->len, s, 20); b->len += 20; }
static size_t sf2_open(SF2Buffer* b, const char* id) { sf2_tag(b, id); sf2_u32(b, 0); return b->len; }
static void sf2_close(SF2Buffer* b, size_t at)
{
	uint32_t n = (uint32_t) (b->len - at);
	uint8_t* p = b->data + at - 4;
	p[0] = n & 0xff; p[1] = (n >> 8) & 0xff; p[2] = (n >> 16) & 0xff; p[3] = n >> 24;
}
static void sf2_gen(SF2Buffer* b, unsigned op, int amount) { sf2_u16(b, op); sf2_u16(b, (unsigned) amount & 0xffff); }

// One cycle of a 440 Hz sine is 100 points at 44000 Hz. Preset 0 ("Sine") has root key 69, so key 69
// plays 440 Hz; preset 1 ("Octave") has root key 57, so the same key plays 880 Hz.
#define SF2_POINTS 2000
static int writeSoundFont(const char* path)
{
	static SF2Buffer b;
	b.len = 0;
	size_t riff = sf2_open(&b, "RIFF");
	sf2_tag(&b, "sfbk");

	size_t list = sf2_open(&b, "LIST"); sf2_tag(&b, "INFO");
	size_t c = sf2_open(&b, "ifil"); sf2_u16(&b, 2); sf2_u16(&b, 1); sf2_close(&b, c);
	c = sf2_open(&b, "isng"); memcpy(b.data + b.len, "EMU8000\0", 8); b.len += 8; sf2_close(&b, c);
	c = sf2_open(&b, "INAM"); memcpy(b.data + b.len, "Darling test\0\0", 14); b.len += 14; sf2_close(&b, c);
	sf2_close(&b, list);

	list = sf2_open(&b, "LIST"); sf2_tag(&b, "sdta");
	c = sf2_open(&b, "smpl");
	for (int i = 0; i < SF2_POINTS; i++)
		sf2_u16(&b, (unsigned) (int16_t) lround(16000.0 * sin(2.0 * 3.14159265358979323846 * i / 100.0)));
	for (int i = 0; i < 46; i++)
		sf2_u16(&b, 0);
	sf2_close(&b, c);
	sf2_close(&b, list);

	list = sf2_open(&b, "LIST"); sf2_tag(&b, "pdta");
	c = sf2_open(&b, "phdr");
	const char* presets[3] = { "Sine", "Octave", "EOP" };
	for (int i = 0; i < 3; i++)
	{
		sf2_name(&b, presets[i]);
		sf2_u16(&b, i < 2 ? i : 0); sf2_u16(&b, 0); sf2_u16(&b, i);
		sf2_u32(&b, 0); sf2_u32(&b, 0); sf2_u32(&b, 0);
	}
	sf2_close(&b, c);
	c = sf2_open(&b, "pbag"); for (int i = 0; i < 3; i++) { sf2_u16(&b, i); sf2_u16(&b, 0); } sf2_close(&b, c);
	c = sf2_open(&b, "pmod"); for (int i = 0; i < 10; i++) sf2_u8(&b, 0); sf2_close(&b, c);
	c = sf2_open(&b, "pgen"); sf2_gen(&b, 41, 0); sf2_gen(&b, 41, 1); sf2_gen(&b, 0, 0); sf2_close(&b, c);
	c = sf2_open(&b, "inst");
	sf2_name(&b, "Sine"); sf2_u16(&b, 0);
	sf2_name(&b, "Octave"); sf2_u16(&b, 1);
	sf2_name(&b, "EOI"); sf2_u16(&b, 2);
	sf2_close(&b, c);
	// Each zone: release 0.1 s, looped, the sample last (8.1.2: releaseVolEnv, sampleModes, sampleID).
	c = sf2_open(&b, "ibag"); sf2_u16(&b, 0); sf2_u16(&b, 0); sf2_u16(&b, 3); sf2_u16(&b, 0); sf2_u16(&b, 7); sf2_u16(&b, 0); sf2_close(&b, c);
	c = sf2_open(&b, "imod"); for (int i = 0; i < 10; i++) sf2_u8(&b, 0); sf2_close(&b, c);
	c = sf2_open(&b, "igen");
	sf2_gen(&b, 38, -3986); sf2_gen(&b, 54, 1); sf2_gen(&b, 53, 0);
	sf2_gen(&b, 38, -3986); sf2_gen(&b, 54, 1); sf2_gen(&b, 58, 57); sf2_gen(&b, 53, 0);
	sf2_gen(&b, 0, 0);
	sf2_close(&b, c);
	c = sf2_open(&b, "shdr");
	sf2_name(&b, "Sine"); sf2_u32(&b, 0); sf2_u32(&b, SF2_POINTS); sf2_u32(&b, 100); sf2_u32(&b, SF2_POINTS - 100);
	sf2_u32(&b, 44000); sf2_u8(&b, 69); sf2_u8(&b, 0); sf2_u16(&b, 0); sf2_u16(&b, 1);
	sf2_name(&b, "EOS"); for (int i = 0; i < 26; i++) sf2_u8(&b, 0);
	sf2_close(&b, c);
	sf2_close(&b, list);
	sf2_close(&b, riff);

	FILE* f = fopen(path, "wb");
	if (!f)
		return 0;
	int ok = fwrite(b.data, 1, b.len, f) == b.len;
	return fclose(f) == 0 && ok;
}

// ---- offline rendering ----
#define BLOCK 512
static float g_left[BLOCK], g_right[BLOCK];
static Float64 g_position;

typedef struct { float peak; double freq; int first; } Signal;

static OSStatus renderBlock(AudioUnit unit)
{
	struct { AudioBufferList list; AudioBuffer second; } buffers;
	buffers.list.mNumberBuffers = 2;
	buffers.list.mBuffers[0] = (AudioBuffer) { 1, sizeof(g_left), g_left };
	buffers.list.mBuffers[1] = (AudioBuffer) { 1, sizeof(g_right), g_right };
	AudioTimeStamp time = {0};
	time.mSampleTime = g_position;
	time.mFlags = kAudioTimeStampSampleTimeValid;
	g_position += BLOCK;
	AudioUnitRenderActionFlags flags = 0;
	return AudioUnitRender(unit, &flags, &time, 0, BLOCK, &buffers.list);
}

// Renders blocks and measures the left channel: its peak, the frequency from the rising zero crossings,
// and the first frame above the noise floor (-1 if there is none). The right channel must carry the same.
static Signal listen(AudioUnit unit, int blocks)
{
	Signal signal = { 0, 0, -1 };
	float previous = 0;
	int crossings = 0, firstCrossing = 0, lastCrossing = 0;
	float rightPeak = 0;
	for (int k = 0; k < blocks; k++)
	{
		OSStatus status = renderBlock(unit);
		if (status != noErr)
		{
			printf("FAIL: AudioUnitRender %d\n", (int) status);
			g_failures++;
			break;
		}
		for (int i = 0; i < BLOCK; i++)
		{
			const float v = g_left[i];
			const int frame = k * BLOCK + i;
			if (fabsf(v) > signal.peak)
				signal.peak = fabsf(v);
			if (fabsf(g_right[i]) > rightPeak)
				rightPeak = fabsf(g_right[i]);
			if (fabsf(v) > 0.001f && signal.first < 0)
				signal.first = frame;
			if (previous < 0 && v >= 0)
			{
				if (!crossings++)
					firstCrossing = frame;
				lastCrossing = frame;
			}
			previous = v;
		}
	}
	if (crossings > 1)
		signal.freq = (crossings - 1) * 44100.0 / (lastCrossing - firstCrossing);
	CHECK(fabsf(rightPeak - signal.peak) < 0.01f);
	return signal;
}

static int sounds(Signal s, double freq) { return s.peak > 0.02f && fabs(s.freq - freq) < freq * 0.01; }

// Lets the released notes end.
static void settle(AudioUnit unit) { listen(unit, 40); }

static UInt32 instrumentCount(AudioUnit unit)
{
	UInt32 count = 9999, size = sizeof(count);
	CHECK_STATUS(AudioUnitGetProperty(unit, kMusicDeviceProperty_InstrumentCount, kAudioUnitScope_Global, 0, &count, &size), noErr);
	return count;
}

int main(void)
{
	const char* tmp = getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp";
	char bank[1024], missing[1024], broken[1024];
	snprintf(bank, sizeof(bank), "%s/dlssynth-test-%d.sf2", tmp, (int) getpid());
	snprintf(missing, sizeof(missing), "%s/dlssynth-none-%d.sf2", tmp, (int) getpid());
	snprintf(broken, sizeof(broken), "%s/dlssynth-bad-%d.sf2", tmp, (int) getpid());
	CHECK(writeSoundFont(bank));
	FILE* f = fopen(broken, "wb");
	fputs("not a sound bank", f);
	fclose(f);
	CFURLRef bankURL = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) bank, strlen(bank), false);
	CFURLRef missingURL = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) missing, strlen(missing), false);
	CFURLRef brokenURL = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) broken, strlen(broken), false);

	AudioComponentDescription description = { kAudioUnitType_MusicDevice, kAudioUnitSubType_DLSSynth, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent component = AudioComponentFindNext(NULL, &description);
	CHECK(component != NULL);
	if (!component)
		return 1;
	AudioUnit unit = NULL;
	CHECK_STATUS(AudioComponentInstanceNew(component, &unit), noErr);
	if (!unit)
		return 1;

	// Stereo float output at 44100 Hz, no input.
	AudioStreamBasicDescription format;
	UInt32 size = sizeof(format), elements = 9;
	CHECK_STATUS(AudioUnitGetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &format, &size), noErr);
	CHECK(format.mSampleRate == 44100 && format.mChannelsPerFrame == 2 && (format.mFormatFlags & kAudioFormatFlagIsFloat));
	size = sizeof(elements);
	CHECK_STATUS(AudioUnitGetProperty(unit, kAudioUnitProperty_ElementCount, kAudioUnitScope_Input, 0, &elements, &size), noErr);
	CHECK(elements == 0);

	// Events and instruments need an initialized unit.
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x90, 69, 100, 0), kAudioUnitErr_Uninitialized);
	CHECK_STATUS(MusicDeviceSysEx(unit, (const UInt8*) "\xf0\x7e\x7f\x09\x01\xf7", 6), kAudioUnitErr_Uninitialized);
	UInt32 count = 0;
	size = sizeof(count);
	CHECK_STATUS(AudioUnitGetProperty(unit, kMusicDeviceProperty_InstrumentCount, kAudioUnitScope_Global, 0, &count, &size), kAudioUnitErr_Uninitialized);

	// The sound bank property: a CFURLRef that can be written but not read back.
	Boolean writable = 0;
	CHECK_STATUS(AudioUnitGetPropertyInfo(unit, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Global, 0, &size, &writable), noErr);
	CHECK(size == sizeof(CFURLRef) && writable);
	CFURLRef url = NULL;
	size = sizeof(url);
	CHECK_STATUS(AudioUnitGetProperty(unit, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Global, 0, &url, &size), kAudioUnitErr_InvalidProperty);
	CHECK_STATUS(AudioUnitSetProperty(unit, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Global, 0, &missingURL, sizeof(missingURL)), fnfErr);
	CHECK_STATUS(AudioUnitSetProperty(unit, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Output, 0, &bankURL, sizeof(bankURL)), kAudioUnitErr_InvalidScope);
	CHECK_STATUS(AudioUnitSetProperty(unit, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Global, 0, &bankURL, sizeof(bankURL)), noErr);

	CHECK_STATUS(AudioUnitInitialize(unit), noErr);

	// The instruments of the bank; the ID is bank MSB (0x79 for melodic), bank LSB and program.
	CHECK(instrumentCount(unit) == 2);
	const char* names[2] = { "Sine", "Octave" };
	for (UInt32 i = 0; i < 2; i++)
	{
		MusicDeviceInstrumentID instrument = 0;
		size = sizeof(instrument);
		CHECK_STATUS(AudioUnitGetProperty(unit, kMusicDeviceProperty_InstrumentNumber, kAudioUnitScope_Global, i, &instrument, &size), noErr);
		CHECK(instrument == 0x790000 + i);
		char name[256] = "";
		size = sizeof(name);
		CHECK_STATUS(AudioUnitGetProperty(unit, kMusicDeviceProperty_InstrumentName, kAudioUnitScope_Global, instrument, name, &size), noErr);
		CHECK(strcmp(name, names[i]) == 0);
	}
	MusicDeviceInstrumentID instrument = 0;
	size = sizeof(instrument);
	CHECK_STATUS(AudioUnitGetProperty(unit, kMusicDeviceProperty_InstrumentNumber, kAudioUnitScope_Global, 2, &instrument, &size), kAudioUnitErr_IllegalInstrument);
	// An ID that the bank does not have has an empty name.
	char unknown[256] = "?";
	size = sizeof(unknown);
	CHECK_STATUS(AudioUnitGetProperty(unit, kMusicDeviceProperty_InstrumentName, kAudioUnitScope_Global, 0x790005, unknown, &size), noErr);
	CHECK(unknown[0] == 0);

	// Without the reverb a released note ends with its envelope.
	UInt32 reverb = 7;
	size = sizeof(reverb);
	CHECK_STATUS(AudioUnitGetProperty(unit, kAudioUnitProperty_UsesInternalReverb, kAudioUnitScope_Global, 0, &reverb, &size), noErr);
	CHECK(reverb == 1);
	reverb = 0;
	CHECK_STATUS(AudioUnitSetProperty(unit, kAudioUnitProperty_UsesInternalReverb, kAudioUnitScope_Global, 0, &reverb, sizeof(reverb)), noErr);

	Signal s = listen(unit, 4);
	CHECK(s.peak == 0);

	// Note on, at the right pitch; note off decays to silence.
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x90, 69, 100, 0), noErr);
	s = listen(unit, 20);
	CHECK(sounds(s, 440));
	CHECK(s.first >= 0 && s.first < 64);
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x80, 69, 0, 0), noErr);
	Signal release = listen(unit, 4);
	CHECK(release.peak > 0.001f && release.peak <= s.peak * 1.01f);
	settle(unit);
	CHECK(listen(unit, 4).peak < 0.0005f);

	// An octave up; a note on with velocity 0 is a note off.
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x90, 81, 100, 0), noErr);
	CHECK(sounds(listen(unit, 20), 880));
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x90, 81, 0, 0), noErr);
	settle(unit);
	CHECK(listen(unit, 4).peak < 0.0005f);

	// Program change selects the instrument of a channel.
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0xc3, 1, 0, 0), noErr);
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x93, 69, 100, 0), noErr);
	CHECK(sounds(listen(unit, 20), 880));
	// All sound off (controller 120).
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0xb3, 120, 0, 0), noErr);
	settle(unit);
	CHECK(listen(unit, 4).peak < 0.0005f);

	// An event at a sample offset is applied there, also beyond the next block. (The synthesizer of
	// Darling applies events at its next 64-sample period, and the note rises from there.)
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x90, 69, 100, 1100), noErr);
	s = listen(unit, 8);
	CHECK(s.first >= 1100 && s.first < 1100 + 128);
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x80, 69, 0, 0), noErr);
	settle(unit);

	// System messages and a status byte below 0x80 do nothing; a GM system on is accepted.
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x00, 69, 100, 0), noErr);
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0xf8, 0, 0, 0), noErr);
	CHECK(listen(unit, 2).peak < 0.0005f);
	CHECK_STATUS(MusicDeviceSysEx(unit, (const UInt8*) "\xf0\x7e\x7f\x09\x01\xf7", 6), noErr);
	listen(unit, 1);

	// StartNote gives each note an ID that StopNote takes; the group is the channel.
	MusicDeviceNoteParams params = {0};
	params.argCount = 2;
	params.mPitch = 69;
	params.mVelocity = 100;
	NoteInstanceID first = 0, second = 0;
	CHECK_STATUS(MusicDeviceStartNote(unit, kMusicNoteEvent_UseGroupInstrument, 0, &first, 0, &params), noErr);
	CHECK(sounds(listen(unit, 20), 440));
	CHECK_STATUS(MusicDeviceStopNote(unit, 0, first, 0), noErr);
	settle(unit);
	CHECK(listen(unit, 4).peak < 0.0005f);
	// An instrument ID plays the note with that instrument.
	CHECK_STATUS(MusicDeviceStartNote(unit, 0x790001, 5, &second, 0, &params), noErr);
	CHECK(second != first);
	CHECK(sounds(listen(unit, 20), 880));
	CHECK_STATUS(MusicDeviceStopNote(unit, 5, second, 0), noErr);
	settle(unit);
	CHECK(listen(unit, 4).peak < 0.0005f);
	// A fractional pitch is a part of a semitone.
	params.mPitch = 69.5f;
	CHECK_STATUS(MusicDeviceStartNote(unit, kMusicNoteEvent_UseGroupInstrument, 0, &first, 0, &params), noErr);
	s = listen(unit, 40);
	CHECK(s.freq > 448 && s.freq < 458);
	CHECK_STATUS(MusicDeviceStopNote(unit, 0, first, 0), noErr);
	settle(unit);
	CHECK_STATUS(MusicDeviceStopNote(unit, 0, 4242, 0), noErr);
	CHECK_STATUS(MusicDeviceStartNote(unit, kMusicNoteEvent_UseGroupInstrument, 0, NULL, 0, &params), noErr);
	CHECK_STATUS(AudioUnitReset(unit, kAudioUnitScope_Global, 0), noErr);
	settle(unit);

	// Reset silences.
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x90, 69, 100, 0), noErr);
	listen(unit, 2);
	CHECK_STATUS(AudioUnitReset(unit, kAudioUnitScope_Global, 0), noErr);
	settle(unit);
	CHECK(listen(unit, 4).peak < 0.0005f);

	// Another bank can be set on the initialized unit, here again from an FSRef.
	FSRef ref;
	CHECK_STATUS(FSPathMakeRef((const UInt8*) bank, &ref, NULL), noErr);
	CHECK_STATUS(AudioUnitSetProperty(unit, kMusicDeviceProperty_SoundBankFSRef, kAudioUnitScope_Global, 0, &ref, sizeof(ref)), noErr);
	CHECK(instrumentCount(unit) == 2);
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x90, 69, 100, 0), noErr);
	CHECK(sounds(listen(unit, 20), 440));
	CHECK_STATUS(AudioUnitUninitialize(unit), noErr);
	CHECK_STATUS(MusicDeviceMIDIEvent(unit, 0x90, 69, 100, 0), kAudioUnitErr_Uninitialized);
	CHECK_STATUS(AudioComponentInstanceDispose(unit), noErr);

	// Darling only: a file that is not a sound bank is reported (macOS 26.7.3 crashes on it).
#ifndef TEST_ON_MACOS
	CHECK_STATUS(AudioComponentInstanceNew(component, &unit), noErr);
	CHECK_STATUS(AudioUnitSetProperty(unit, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Global, 0, &brokenURL, sizeof(brokenURL)), noErr);
	CHECK_STATUS(AudioUnitInitialize(unit), kAudioUnitErr_InvalidFile);
	CHECK_STATUS(AudioUnitSetProperty(unit, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Global, 0, &bankURL, sizeof(bankURL)), noErr);
	CHECK_STATUS(AudioUnitInitialize(unit), noErr);
	CHECK_STATUS(AudioUnitSetProperty(unit, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Global, 0, &brokenURL, sizeof(brokenURL)), kAudioUnitErr_InvalidFile);
	CHECK(instrumentCount(unit) == 2);
	CHECK_STATUS(AudioComponentInstanceDispose(unit), noErr);
#endif

	// Through an AUGraph: the music device into a generic output unit that is pulled.
	AUGraph graph = NULL;
	AUNode synthNode = 0, outputNode = 0;
	AudioComponentDescription outputDescription = { kAudioUnitType_Output, kAudioUnitSubType_GenericOutput, kAudioUnitManufacturer_Apple, 0, 0 };
	CHECK_STATUS(NewAUGraph(&graph), noErr);
	CHECK_STATUS(AUGraphAddNode(graph, &description, &synthNode), noErr);
	CHECK_STATUS(AUGraphAddNode(graph, &outputDescription, &outputNode), noErr);
	CHECK_STATUS(AUGraphOpen(graph), noErr);
	CHECK_STATUS(AUGraphConnectNodeInput(graph, synthNode, 0, outputNode, 0), noErr);
	AudioUnit synth = NULL, output = NULL;
	CHECK_STATUS(AUGraphNodeInfo(graph, synthNode, NULL, &synth), noErr);
	CHECK_STATUS(AUGraphNodeInfo(graph, outputNode, NULL, &output), noErr);
	CHECK_STATUS(AudioUnitSetProperty(synth, kMusicDeviceProperty_SoundBankURL, kAudioUnitScope_Global, 0, &bankURL, sizeof(bankURL)), noErr);
	CHECK_STATUS(AUGraphInitialize(graph), noErr);
	CHECK_STATUS(MusicDeviceMIDIEvent(synth, 0x90, 69, 100, 0), noErr);
	CHECK(sounds(listen(output, 20), 440));
	CHECK_STATUS(AUGraphUninitialize(graph), noErr);
	CHECK_STATUS(DisposeAUGraph(graph), noErr);

	CFRelease(bankURL);
	CFRelease(missingURL);
	CFRelease(brokenURL);
	unlink(bank);
	unlink(broken);
	if (g_failures)
		printf("%d failures\n", g_failures);
	else
		printf("PASS\n");
	return g_failures != 0;
}
