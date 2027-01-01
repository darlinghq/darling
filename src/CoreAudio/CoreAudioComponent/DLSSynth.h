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

#ifndef _CA_DLS_SYNTH_H
#define _CA_DLS_SYNTH_H
#include "AUBase.h"
#include <AudioUnit/MusicDevice.h>
#include <fluidsynth.h>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

// 'aumu'/'dls '/'appl' -- the General MIDI software synthesizer (DLSMusicDevice), rendered by
// FluidSynth from a SoundFont 2 or DLS sound bank.
//
// Events (MIDI, system exclusive, StartNote and StopNote) are queued and applied while rendering, at
// the sample offset given from the start of the next rendered block.
class DLSSynth : public AUBase
{
public:
	DLSSynth(AudioComponentInstance inInstance);
	~DLSSynth();

	bool CanScheduleParameters() const override { return false; }
	bool StreamFormatWritable(AudioUnitScope scope, AudioUnitElement element) override { return !IsInitialized(); }
	OSStatus Initialize() override;
	void Cleanup() override;
	OSStatus Reset(AudioUnitScope inScope, AudioUnitElement inElement) override;
	OSStatus GetPropertyInfo(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement,
		UInt32& outDataSize, Boolean& outWritable) override;
	OSStatus GetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, void* outData) override;
	OSStatus SetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement,
		const void* inData, UInt32 inDataSize) override;
	OSStatus Render(AudioUnitRenderActionFlags& ioActionFlags, const AudioTimeStamp& inTimeStamp, UInt32 inNumberFrames) override;

	// The music device selectors (MusicDevice.h)
	OSStatus MIDIEvent(UInt32 inStatus, UInt32 inData1, UInt32 inData2, UInt32 inOffsetSampleFrame);
	OSStatus SysEx(const UInt8* inData, UInt32 inLength);
	OSStatus StartNote(MusicDeviceInstrumentID inInstrument, MusicDeviceGroupID inGroupID, NoteInstanceID* outNoteInstanceID,
		UInt32 inOffsetSampleFrame, const MusicDeviceNoteParams& inParams);
	OSStatus StopNote(MusicDeviceGroupID inGroupID, NoteInstanceID inNoteInstanceID, UInt32 inOffsetSampleFrame);

private:
	struct Event
	{
		enum Type { Midi, SystemExclusive, Start, Stop };
		Type type;
		UInt64 frame;
		UInt8 status, data1, data2;
		std::vector<UInt8> sysex;
		MusicDeviceInstrumentID instrument;
		MusicDeviceGroupID group;
		NoteInstanceID note;
		float pitch, velocity;
	};
	struct Instrument
	{
		MusicDeviceInstrumentID id;
		std::string name;
	};

	void queue(Event&& event, UInt32 offset);
	void apply(const Event& event);
	void applyMidi(UInt8 status, UInt8 data1, UInt8 data2);
	void startNote(const Event& event);
	fluid_preset_t* presetFor(MusicDeviceInstrumentID instrument, int channel);
	OSStatus setBank(const std::string& path);
	OSStatus loadBank(const std::string& path);

	// Guards the synthesizer, the loaded bank and the instrument list.
	std::mutex m_synthMutex;
	fluid_settings_t* m_settings = nullptr;
	fluid_synth_t* m_synth = nullptr;
	int m_soundFont = -1;
	std::vector<Instrument> m_instruments;
	std::string m_bankPath;
	std::atomic<bool> m_reverb { true };

	// Guards the queue and the frame the next render starts at.
	std::mutex m_queueMutex;
	std::vector<Event> m_events;
	UInt64 m_frame = 0;
	NoteInstanceID m_nextNote;
};

#endif
