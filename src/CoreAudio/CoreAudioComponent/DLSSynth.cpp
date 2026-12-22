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

// What the headers leave open (the error codes, the instrument IDs, which properties can be read)
// follows macOS 26.7.3, observed with tests/src/audiotoolbox_dlssynth.c and similar calls.

#include "DLSSynth.h"
#include "AUOutputElement.h"
#include "AUPlugInDispatch.h"
#include <CarbonCore/MacErrors.h>
#include <CoreFoundation/CoreFoundation.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <unistd.h>

namespace
{

// Note instance IDs start above the MIDI note numbers, which StopNote takes for notes started by
// MIDI events, and above the counter FluidSynth numbers those notes with.
const NoteInstanceID kFirstNoteInstanceID = 0x10000000;

// QUIRK: an instrument ID is (bank select MSB << 16) | (LSB << 8) | program, with MSB 0x79 for
// melodic and 0x78 for percussion instruments.
// Evidence: black-box calls on macOS 26.7.3 (tier 2). Test: tests/src/audiotoolbox_dlssynth.c
// The instrument IDs of macOS: the General MIDI 2 bank select values (MSB, LSB) and the program.
const UInt32 kMelodicBankMSB = 0x79;
const UInt32 kPercussionBankMSB = 0x78;
// SoundFont 2 keeps the percussion presets in bank 128.
const int kSoundFontPercussionBank = 128;

// General MIDI sound banks that host distributions install, seen from the guest through the host's
// root. The files come first: the "default" names are links that some distributions point elsewhere.
const char* const kHostSoundBanks[] = {
	"/Volumes/SystemRoot/usr/share/soundfonts/FluidR3_GM.sf2",
	"/Volumes/SystemRoot/usr/share/sounds/sf2/FluidR3_GM.sf2",
	"/Volumes/SystemRoot/usr/share/soundfonts/default.sf2",
	"/Volumes/SystemRoot/usr/share/sounds/sf2/default-GM.sf2",
	"/Volumes/SystemRoot/usr/share/soundfonts/freepats-general-midi.sf2",
	"/Volumes/SystemRoot/usr/share/sounds/sf2/TimGM6mb.sf2",
};

std::string defaultSoundBank()
{
	for (const char* path : kHostSoundBanks)
	{
		if (access(path, R_OK) == 0)
			return path;
	}
	return std::string();
}

void quietLog(int level, const char* message, void* data)
{
}

void setUpLogging()
{
	static std::once_flag once;
	std::call_once(once, [] {
		for (int level : { FLUID_WARN, FLUID_INFO, FLUID_DBG })
			fluid_set_log_function(level, quietLog, nullptr);
	});
}

OSStatus filePath(CFURLRef url, std::string& path)
{
	char buffer[PATH_MAX];
	if (!url || CFGetTypeID(url) != CFURLGetTypeID()
			|| !CFURLGetFileSystemRepresentation(url, true, reinterpret_cast<UInt8*>(buffer), sizeof(buffer)))
		return kAudioUnitErr_InvalidPropertyValue;
	// QUIRK: setting a sound bank that does not exist is fnfErr.
	// Evidence: black-box calls on macOS 26.7.3 (tier 2). Test: tests/src/audiotoolbox_dlssynth.c
	if (access(buffer, R_OK) != 0)
		return fnfErr;
	path = buffer;
	return noErr;
}

int clamp7(long value)
{
	return static_cast<int>(std::min(127L, std::max(0L, value)));
}

#define SYNTH(self) static_cast<DLSSynth*>((AUBase*) &static_cast<AudioComponentPlugInInstance*>(self)->mInstanceStorage)

// The selectors of the music device, which the AUBase dispatcher of this build leaves out
// (CA_BASIC_AU_FEATURES). They are render-time calls and take no unit lock.
OSStatus methodMIDIEvent(void* self, UInt32 status, UInt32 data1, UInt32 data2, UInt32 offset)
{
	try { return SYNTH(self)->MIDIEvent(status, data1, data2, offset); }
	catch (...) { return kAudio_MemFullError; }
}

OSStatus methodSysEx(void* self, const UInt8* data, UInt32 length)
{
	try { return SYNTH(self)->SysEx(data, length); }
	catch (...) { return kAudio_MemFullError; }
}

OSStatus methodStartNote(void* self, MusicDeviceInstrumentID instrument, MusicDeviceGroupID group,
	NoteInstanceID* outNote, UInt32 offset, const MusicDeviceNoteParams* params)
{
	if (!params)
		return kAudio_ParamError;
	try { return SYNTH(self)->StartNote(instrument, group, outNote, offset, *params); }
	catch (...) { return kAudio_MemFullError; }
}

OSStatus methodStopNote(void* self, MusicDeviceGroupID group, NoteInstanceID note, UInt32 offset)
{
	try { return SYNTH(self)->StopNote(group, note, offset); }
	catch (...) { return kAudio_MemFullError; }
}

struct DLSSynthLookup
{
	static AudioComponentMethod Lookup(SInt16 selector)
	{
		switch (selector)
		{
			case kMusicDeviceMIDIEventSelect: return (AudioComponentMethod) methodMIDIEvent;
			case kMusicDeviceSysExSelect: return (AudioComponentMethod) methodSysEx;
			case kMusicDeviceStartNoteSelect: return (AudioComponentMethod) methodStartNote;
			case kMusicDeviceStopNoteSelect: return (AudioComponentMethod) methodStopNote;
			default: return AUBaseLookup::Lookup(selector);
		}
	}
};

}

extern "C" __attribute__((visibility("default"))) void* DLSSynthFactory(const AudioComponentDescription* inDesc)
{
	return APFactory<DLSSynthLookup, DLSSynth>::Factory(inDesc);
}

DLSSynth::DLSSynth(AudioComponentInstance inInstance)
: AUBase(inInstance, 0, 1), m_nextNote(kFirstNoteInstanceID)
{
}

DLSSynth::~DLSSynth()
{
	Cleanup();
}

OSStatus DLSSynth::Initialize()
{
	OSStatus status = AUBase::Initialize();
	if (status != noErr)
		return status;

	const CAStreamBasicDescription& out = GetStreamFormat(kAudioUnitScope_Output, 0);
	// The sample rates FluidSynth renders at
	if (out.mSampleRate < 8000 || out.mSampleRate > 96000 || out.NumberChannels() > 2)
		return kAudioUnitErr_FormatNotSupported;

	setUpLogging();
	std::lock_guard<std::mutex> guard(m_synthMutex);
	m_settings = new_fluid_settings();
	if (!m_settings)
		return kAudio_MemFullError;
	fluid_settings_setnum(m_settings, "synth.sample-rate", out.mSampleRate);
	fluid_settings_setint(m_settings, "synth.midi-channels", 16);
	fluid_settings_setint(m_settings, "synth.lock-memory", 0);
	// General MIDI 2 bank select, as the instrument IDs of macOS
	fluid_settings_setstr(m_settings, "synth.midi-bank-select", "gm2");
	m_synth = new_fluid_synth(m_settings);
	if (!m_synth)
	{
		delete_fluid_settings(m_settings);
		m_settings = nullptr;
		return kAudioUnitErr_FailedInitialization;
	}
	fluid_synth_reverb_on(m_synth, -1, m_reverb ? 1 : 0);

	std::string path = m_bankPath;
	const bool chosen = !path.empty();
	if (!chosen)
		path = defaultSoundBank();
	if (!path.empty())
		status = loadBank(path);
	else
	{
		static std::once_flag once;
		std::call_once(once, [] {
			fprintf(stderr, "DLSSynth: no General MIDI sound font on the host (see the Darling documentation); "
				"the music device is silent\n");
		});
	}
	// A broken bank of the host leaves the device silent; one that the program chose is an error.
	if (status != noErr && !chosen)
		status = noErr;
	if (status != noErr)
	{
		delete_fluid_synth(m_synth);
		delete_fluid_settings(m_settings);
		m_synth = nullptr;
		m_settings = nullptr;
	}
	return status;
}

void DLSSynth::Cleanup()
{
	{
		std::lock_guard<std::mutex> guard(m_synthMutex);
		if (m_synth)
			delete_fluid_synth(m_synth);
		if (m_settings)
			delete_fluid_settings(m_settings);
		m_synth = nullptr;
		m_settings = nullptr;
		m_soundFont = -1;
		m_instruments.clear();
	}
	{
		std::lock_guard<std::mutex> guard(m_queueMutex);
		m_events.clear();
	}
	AUBase::Cleanup();
}

OSStatus DLSSynth::Reset(AudioUnitScope inScope, AudioUnitElement inElement)
{
	{
		std::lock_guard<std::mutex> guard(m_queueMutex);
		m_events.clear();
	}
	{
		std::lock_guard<std::mutex> guard(m_synthMutex);
		if (m_synth)
			fluid_synth_all_sounds_off(m_synth, -1);
	}
	return AUBase::Reset(inScope, inElement);
}

// With m_synthMutex held and m_synth created
OSStatus DLSSynth::loadBank(const std::string& path)
{
	const int soundFont = fluid_synth_sfload(m_synth, path.c_str(), 1);
	if (soundFont == FLUID_FAILED)
		return kAudioUnitErr_InvalidFile;
	if (m_soundFont >= 0)
		fluid_synth_sfunload(m_synth, m_soundFont, 1);
	m_soundFont = soundFont;

	struct Preset { bool percussion; int bank, program; std::string name; };
	std::vector<Preset> presets;
	fluid_sfont_t* sfont = fluid_synth_get_sfont_by_id(m_synth, soundFont);
	fluid_sfont_iteration_start(sfont);
	while (fluid_preset_t* preset = fluid_sfont_iteration_next(sfont))
	{
		const int bank = fluid_preset_get_banknum(preset);
		presets.push_back({ bank == kSoundFontPercussionBank, bank, fluid_preset_get_num(preset), fluid_preset_get_name(preset) });
	}
	// QUIRK: instruments are listed by program, then bank, percussion last.
	// Evidence: black-box calls on macOS 26.7.3 (tier 2). Test: tests/src/audiotoolbox_dlssynth.c (two programs of one bank).
	// The order of macOS: by program, then bank; percussion last
	std::sort(presets.begin(), presets.end(), [](const Preset& a, const Preset& b) {
		if (a.percussion != b.percussion)
			return !a.percussion;
		return a.program != b.program ? a.program < b.program : a.bank < b.bank;
	});
	m_instruments.clear();
	for (const Preset& preset : presets)
	{
		const UInt32 msb = preset.percussion ? kPercussionBankMSB : kMelodicBankMSB;
		const UInt32 lsb = preset.percussion ? 0 : preset.bank & 0x7f;
		m_instruments.push_back({ (msb << 16) | (lsb << 8) | (preset.program & 0x7f), preset.name });
	}
	return noErr;
}

OSStatus DLSSynth::setBank(const std::string& path)
{
	std::lock_guard<std::mutex> guard(m_synthMutex);
	if (m_synth)
	{
		OSStatus status = loadBank(path);
		if (status != noErr)
			return status;
	}
	m_bankPath = path;
	return noErr;
}

OSStatus DLSSynth::GetPropertyInfo(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement,
	UInt32& outDataSize, Boolean& outWritable)
{
	UInt32 size;
	bool writable = false;
	switch (inID)
	{
		case kMusicDeviceProperty_SoundBankURL: size = sizeof(CFURLRef); writable = true; break;
		case kMusicDeviceProperty_SoundBankFSRef: size = sizeof(FSRef); writable = true; break;
		case kMusicDeviceProperty_InstrumentCount: size = sizeof(UInt32); break;
		case kMusicDeviceProperty_InstrumentNumber: size = sizeof(MusicDeviceInstrumentID); break;
		case kMusicDeviceProperty_InstrumentName: size = 256; break;
		case kAudioUnitProperty_UsesInternalReverb: size = sizeof(UInt32); writable = true; break;
		default:
			return AUBase::GetPropertyInfo(inID, inScope, inElement, outDataSize, outWritable);
	}
	if (inScope != kAudioUnitScope_Global)
		return kAudioUnitErr_InvalidScope;
	outDataSize = size;
	outWritable = writable;
	return noErr;
}

OSStatus DLSSynth::GetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, void* outData)
{
	switch (inID)
	{
		// QUIRK: the sound bank properties are writable but reading them is kAudioUnitErr_InvalidProperty.
		// Evidence: black-box calls on macOS 26.7.3 (tier 2). Test: tests/src/audiotoolbox_dlssynth.c
		case kMusicDeviceProperty_SoundBankURL:
		case kMusicDeviceProperty_SoundBankFSRef:
			// Set, but not read back
			return kAudioUnitErr_InvalidProperty;
		case kAudioUnitProperty_UsesInternalReverb:
			if (inScope != kAudioUnitScope_Global)
				return kAudioUnitErr_InvalidScope;
			*static_cast<UInt32*>(outData) = m_reverb ? 1 : 0;
			return noErr;
		case kMusicDeviceProperty_InstrumentCount:
		case kMusicDeviceProperty_InstrumentNumber:
		case kMusicDeviceProperty_InstrumentName:
		{
			if (inScope != kAudioUnitScope_Global)
				return kAudioUnitErr_InvalidScope;
			// QUIRK: the instrument properties, MIDI events and SysEx are kAudioUnitErr_Uninitialized before
			// AudioUnitInitialize; StartNote and StopNote do the same here.
			// Evidence: black-box calls on macOS 26.7.3 (tier 2). Test: tests/src/audiotoolbox_dlssynth.c
			if (!IsInitialized())
				return kAudioUnitErr_Uninitialized;
			std::lock_guard<std::mutex> guard(m_synthMutex);
			if (inID == kMusicDeviceProperty_InstrumentCount)
				*static_cast<UInt32*>(outData) = m_instruments.size();
			else if (inID == kMusicDeviceProperty_InstrumentNumber)
			{
				// QUIRK: an index out of range is kAudioUnitErr_IllegalInstrument.
				// Evidence: black-box calls on macOS 26.7.3 (tier 2). Test: tests/src/audiotoolbox_dlssynth.c
				// The element is the index of the instrument
				if (inElement >= m_instruments.size())
					return kAudioUnitErr_IllegalInstrument;
				*static_cast<MusicDeviceInstrumentID*>(outData) = m_instruments[inElement].id;
			}
			else
			{
				// QUIRK: the name of an unknown instrument ID is an empty string and noErr.
				// Evidence: black-box calls on macOS 26.7.3 (tier 2). Test: tests/src/audiotoolbox_dlssynth.c
				// The element is the instrument ID; an unknown one has an empty name
				char* name = static_cast<char*>(outData);
				name[0] = 0;
				for (const Instrument& instrument : m_instruments)
				{
					if (instrument.id == inElement)
					{
						strlcpy(name, instrument.name.c_str(), 256);
						break;
					}
				}
			}
			return noErr;
		}
		default:
			return AUBase::GetProperty(inID, inScope, inElement, outData);
	}
}

OSStatus DLSSynth::SetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement,
	const void* inData, UInt32 inDataSize)
{
	switch (inID)
	{
		case kMusicDeviceProperty_SoundBankURL:
		case kMusicDeviceProperty_SoundBankFSRef:
		{
			if (inScope != kAudioUnitScope_Global)
				return kAudioUnitErr_InvalidScope;
			std::string path;
			OSStatus status;
			if (inID == kMusicDeviceProperty_SoundBankURL)
			{
				if (!inData || inDataSize < sizeof(CFURLRef))
					return kAudioUnitErr_InvalidPropertyValue;
				status = filePath(*static_cast<const CFURLRef*>(inData), path);
			}
			else
			{
				if (!inData || inDataSize < sizeof(FSRef))
					return kAudioUnitErr_InvalidPropertyValue;
				// Darling declares the FSRef without const; it is only read
				CFURLRef url = CFURLCreateFromFSRef(nullptr, const_cast<FSRef*>(static_cast<const FSRef*>(inData)));
				if (!url)
					return fnfErr;
				status = filePath(url, path);
				CFRelease(url);
			}
			return status != noErr ? status : setBank(path);
		}
		case kAudioUnitProperty_UsesInternalReverb:
		{
			if (inScope != kAudioUnitScope_Global)
				return kAudioUnitErr_InvalidScope;
			if (!inData || inDataSize < sizeof(UInt32))
				return kAudioUnitErr_InvalidPropertyValue;
			m_reverb = *static_cast<const UInt32*>(inData) != 0;
			std::lock_guard<std::mutex> guard(m_synthMutex);
			if (m_synth)
				fluid_synth_reverb_on(m_synth, -1, m_reverb ? 1 : 0);
			return noErr;
		}
		default:
			return AUBase::SetProperty(inID, inScope, inElement, inData, inDataSize);
	}
}

void DLSSynth::queue(Event&& event, UInt32 offset)
{
	std::lock_guard<std::mutex> guard(m_queueMutex);
	event.frame = m_frame + offset;
	// Kept in the order of the frames; events of one frame keep the order they came in
	auto at = std::upper_bound(m_events.begin(), m_events.end(), event.frame,
		[](UInt64 frame, const Event& other) { return frame < other.frame; });
	m_events.insert(at, std::move(event));
}

OSStatus DLSSynth::MIDIEvent(UInt32 inStatus, UInt32 inData1, UInt32 inData2, UInt32 inOffsetSampleFrame)
{
	if (!IsInitialized())
		return kAudioUnitErr_Uninitialized;
	// QUIRK: MusicDeviceMIDIEvent returns noErr for such a status byte.
	// Evidence: black-box calls on macOS 26.7.3 (tier 2). Test: tests/src/audiotoolbox_dlssynth.c
	// A data byte as the status, and system messages other than reset, change nothing
	if (inStatus < 0x80 || (inStatus >= 0xf0 && inStatus != 0xff))
		return noErr;
	Event event = {};
	event.type = Event::Midi;
	event.status = inStatus;
	event.data1 = inData1 & 0x7f;
	event.data2 = inData2 & 0x7f;
	queue(std::move(event), inOffsetSampleFrame);
	return noErr;
}

OSStatus DLSSynth::SysEx(const UInt8* inData, UInt32 inLength)
{
	if (!IsInitialized())
		return kAudioUnitErr_Uninitialized;
	if (!inData)
		return kAudio_ParamError;
	// FluidSynth takes the message without its first (F0) and last (F7) bytes
	if (inLength < 2 || inData[0] != 0xf0)
		return noErr;
	Event event = {};
	event.type = Event::SystemExclusive;
	event.sysex.assign(inData + 1, inData + inLength - (inData[inLength - 1] == 0xf7 ? 1 : 0));
	queue(std::move(event), 0);
	return noErr;
}

OSStatus DLSSynth::StartNote(MusicDeviceInstrumentID inInstrument, MusicDeviceGroupID inGroupID,
	NoteInstanceID* outNoteInstanceID, UInt32 inOffsetSampleFrame, const MusicDeviceNoteParams& inParams)
{
	if (!IsInitialized())
		return kAudioUnitErr_Uninitialized;
	if (inGroupID >= 16)
		return kAudioUnitErr_InvalidElement;
	Event event = {};
	event.type = Event::Start;
	event.instrument = inInstrument;
	event.group = inGroupID;
	event.pitch = inParams.mPitch;
	event.velocity = inParams.mVelocity;
	{
		std::lock_guard<std::mutex> guard(m_queueMutex);
		event.note = m_nextNote++;
		if (m_nextNote == 0)
			m_nextNote = kFirstNoteInstanceID;
	}
	// QUIRK: StartNote accepts a NULL note instance ID.
	// Evidence: black-box calls on macOS 26.7.3 (tier 2). Test: tests/src/audiotoolbox_dlssynth.c
	if (outNoteInstanceID)
		*outNoteInstanceID = event.note;
	queue(std::move(event), inOffsetSampleFrame);
	return noErr;
}

OSStatus DLSSynth::StopNote(MusicDeviceGroupID inGroupID, NoteInstanceID inNoteInstanceID, UInt32 inOffsetSampleFrame)
{
	if (!IsInitialized())
		return kAudioUnitErr_Uninitialized;
	if (inGroupID >= 16)
		return kAudioUnitErr_InvalidElement;
	Event event = {};
	event.type = Event::Stop;
	event.group = inGroupID;
	event.note = inNoteInstanceID;
	queue(std::move(event), inOffsetSampleFrame);
	return noErr;
}

void DLSSynth::applyMidi(UInt8 status, UInt8 data1, UInt8 data2)
{
	const int channel = status & 0x0f;
	switch (status & 0xf0)
	{
		case 0x80:
			fluid_synth_noteoff(m_synth, channel, data1);
			break;
		case 0x90:
			if (data2)
				fluid_synth_noteon(m_synth, channel, data1, data2);
			else
				fluid_synth_noteoff(m_synth, channel, data1);
			break;
		case 0xa0:
			fluid_synth_key_pressure(m_synth, channel, data1, data2);
			break;
		case 0xb0:
			fluid_synth_cc(m_synth, channel, data1, data2);
			break;
		case 0xc0:
			fluid_synth_program_change(m_synth, channel, data1);
			break;
		case 0xd0:
			fluid_synth_channel_pressure(m_synth, channel, data1);
			break;
		case 0xe0:
			fluid_synth_pitch_bend(m_synth, channel, data1 | (data2 << 7));
			break;
		case 0xf0:
			fluid_synth_system_reset(m_synth);
			fluid_synth_reverb_on(m_synth, -1, m_reverb ? 1 : 0);
			break;
	}
}

fluid_preset_t* DLSSynth::presetFor(MusicDeviceInstrumentID instrument, int channel)
{
	if (instrument == kMusicNoteEvent_UseGroupInstrument)
		return fluid_synth_get_channel_preset(m_synth, channel);
	fluid_sfont_t* sfont = fluid_synth_get_sfont_by_id(m_synth, m_soundFont);
	if (!sfont)
		return nullptr;
	const int bank = ((instrument >> 16) & 0x7f) == kPercussionBankMSB ? kSoundFontPercussionBank : (instrument >> 8) & 0x7f;
	return fluid_sfont_get_preset(sfont, bank, instrument & 0x7f);
}

void DLSSynth::startNote(const Event& event)
{
	// The pitch is a MIDI note number with a fraction of a semitone
	const float pitch = std::isfinite(event.pitch) ? std::min(127.0f, std::max(0.0f, event.pitch)) : 0;
	const int key = static_cast<int>(pitch);
	const int velocity = std::isfinite(event.velocity) ? clamp7(std::lround(event.velocity)) : 0;
	fluid_preset_t* preset = presetFor(event.instrument, event.group);
	if (!preset || velocity == 0)
		return;
	fluid_synth_start(m_synth, event.note, preset, 0, event.group, key, velocity);
	const float cents = (pitch - key) * 100;
	if (cents > 0)
	{
		fluid_voice_t* voices[64] = {};
		fluid_synth_get_voicelist(m_synth, voices, 64, event.note);
		for (int i = 0; i < 64 && voices[i]; i++)
		{
			fluid_voice_gen_incr(voices[i], GEN_FINETUNE, cents);
			fluid_voice_update_param(voices[i], GEN_FINETUNE);
		}
		// The voice functions only queue the change: a call of the synthesizer's API hands it to the renderer
		fluid_synth_get_voicelist(m_synth, voices, 64, event.note);
	}
}

// With m_synthMutex held
void DLSSynth::apply(const Event& event)
{
	switch (event.type)
	{
		case Event::Midi:
			applyMidi(event.status, event.data1, event.data2);
			break;
		case Event::SystemExclusive:
			fluid_synth_sysex(m_synth, reinterpret_cast<const char*>(event.sysex.data()), event.sysex.size(),
				nullptr, nullptr, nullptr, 0);
			break;
		case Event::Start:
			startNote(event);
			break;
		case Event::Stop:
			if (event.note < 128)
				fluid_synth_noteoff(m_synth, event.group, event.note);
			else
				fluid_synth_stop(m_synth, event.note);
			break;
	}
}

OSStatus DLSSynth::Render(AudioUnitRenderActionFlags& ioActionFlags, const AudioTimeStamp& inTimeStamp, UInt32 inNumberFrames)
{
	AudioBufferList& buffers = GetOutput(0)->GetBufferList();
	float* channel[2] = {};
	int stride = 1;
	if (buffers.mNumberBuffers >= 2)
	{
		channel[0] = static_cast<float*>(buffers.mBuffers[0].mData);
		channel[1] = static_cast<float*>(buffers.mBuffers[1].mData);
	}
	else if (buffers.mBuffers[0].mNumberChannels == 2)
	{
		channel[0] = static_cast<float*>(buffers.mBuffers[0].mData);
		channel[1] = channel[0] + 1;
		stride = 2;
	}

	// The events of this block, each with its frame relative to the block
	std::vector<Event> due;
	UInt64 start;
	{
		std::lock_guard<std::mutex> guard(m_queueMutex);
		start = m_frame;
		m_frame += inNumberFrames;
		auto end = std::find_if(m_events.begin(), m_events.end(),
			[this](const Event& event) { return event.frame >= m_frame; });
		due.assign(std::make_move_iterator(m_events.begin()), std::make_move_iterator(end));
		m_events.erase(m_events.begin(), end);
	}

	std::lock_guard<std::mutex> guard(m_synthMutex);
	if (!m_synth)
		return kAudioUnitErr_Uninitialized;

	// Mono output is the mean of the two channels
	std::vector<float> mono;
	if (!channel[0])
	{
		mono.resize(inNumberFrames * 2);
		channel[0] = mono.data();
		channel[1] = mono.data() + inNumberFrames;
	}

	UInt32 done = 0;
	auto event = due.begin();
	while (done < inNumberFrames)
	{
		while (event != due.end() && event->frame <= start + done)
			apply(*event++);
		const UInt32 until = event == due.end() ? inNumberFrames : static_cast<UInt32>(event->frame - start);
		fluid_synth_write_float(m_synth, until - done, channel[0], done * stride, stride, channel[1], done * stride, stride);
		done = until;
	}

	if (!mono.empty())
	{
		float* out = static_cast<float*>(buffers.mBuffers[0].mData);
		for (UInt32 i = 0; i < inNumberFrames; i++)
			out[i] = (channel[0][i] + channel[1][i]) / 2;
	}
	return noErr;
}
