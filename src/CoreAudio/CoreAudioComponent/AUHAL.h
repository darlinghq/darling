/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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

#ifndef CAC_AUHAL_H
#define CAC_AUHAL_H
#include "AUBase.h"
#include "AURingBuffer.h"
#include <CoreAudio/AudioHardware.h>
#include <atomic>
#include <memory>
#include <stdint.h>
#include <vector>

class AUHAL : public AUBase
{
public:
	AUHAL(AudioComponentInstance inInstance, bool supportRecording = true);
	~AUHAL();

	UInt32 GetChannelLayoutTags(AudioUnitScope scope, AudioUnitElement element, AudioChannelLayoutTag* tags) override;
	UInt32 GetAudioChannelLayout(AudioUnitScope scope, AudioUnitElement element, AudioChannelLayout* layout, Boolean& writable) override;
	OSStatus SetAudioChannelLayout(AudioUnitScope scope, AudioUnitElement element, const AudioChannelLayout* layout) override;
	bool CanScheduleParameters() const override;
	bool StreamFormatWritable(AudioUnitScope scope, AudioUnitElement element) override;
	OSStatus Version() override;

	OSStatus Start() override;
	OSStatus Stop() override;

	OSStatus SetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, const void* inData, UInt32 inDataSize) override;
	OSStatus GetPropertyInfo(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, UInt32& outDataSize, Boolean& outWritable) override;
	OSStatus GetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, void* outData) override;

	OSStatus RenderBus(AudioUnitRenderActionFlags& ioActionFlags, const AudioTimeStamp& inTimeStamp, UInt32 inBusNumber, UInt32 inNumberFrames) override;

	// Only reachable while stopped (StreamFormatWritable() requires !m_running);
	// invalidates m_recordRingBuffer so a changed channel count can't be read
	// through a ring buffer still sized/channeled for the old format.
	OSStatus ChangeStreamFormat(AudioUnitScope inScope, AudioUnitElement inElement,
		const CAStreamBasicDescription& inPrevFormat, const CAStreamBasicDescription& inNewFormat) override;

	// The client sides accept any format PulseAudio converts and our copies handle,
	// in either layout; the device sides keep AUBase's canonical rule.
	bool ValidFormat(AudioUnitScope inScope, AudioUnitElement inElement,
		const CAStreamBasicDescription& inNewFormat) override;

	static OSStatus ComponentEntryDispatch(ComponentParameters *params, AUHAL *This);
private:
	static OSStatus playbackCallback(AudioObjectID inObjectID,
		const AudioTimeStamp* inNow, const AudioBufferList* inInputData,
		const AudioTimeStamp* inInputTime,
		AudioBufferList* outOutputData, const AudioTimeStamp* inOutputTime,
		void* inClientData);
	static OSStatus recordCallback(AudioObjectID inObjectID,
		const AudioTimeStamp* inNow, const AudioBufferList* inInputData,
		const AudioTimeStamp* inInputTime,
		AudioBufferList* outOutputData, const AudioTimeStamp* inOutputTime,
		void* inClientData);

	OSStatus doPlayback(const AudioTimeStamp* inNow, AudioBufferList* outOutputData, const AudioTimeStamp* inOutputTime);
	OSStatus doRecord(const AudioTimeStamp* inNow, const AudioBufferList* inInputData, const AudioTimeStamp* inInputTime);

	// Listens for a device of the unit to stop IO on its own (kAudioDevicePropertyIOStoppedAbnormally).
	static OSStatus deviceStopped(AudioObjectID inObjectID, UInt32 inNumberAddresses,
		const AudioObjectPropertyAddress* inAddresses, void* inClientData);
	void watchDevices(bool watch);
	// Stops and removes the IOProcs, whether or not their IO still runs.
	void removeIOProcs();
	// The device in use; the default one is looked up again when the unit's own choice has gone.
	static void followDefaultDevice(AudioDeviceID& device, bool chosen, AudioHardwarePropertyID defaultSelector);

	// The devices the IOProcs were made on; the unit's devices may be changed once it has stopped on its own.
	AudioDeviceID m_outputProcDevice = kAudioObjectUnknown, m_inputProcDevice = kAudioObjectUnknown;
	// Identifies the current run to deviceStopped(), 0 while no device is watched.
	uintptr_t m_watchToken = 0;
	// Set when a device of the running unit stopped on its own.
	std::atomic<bool> m_lost{false};
	bool m_outputDeviceChosen = false, m_inputDeviceChosen = false;

protected:
	// Whether the client gets silence in place of what the input device records. Asked on the recording thread.
	virtual bool recordingMuted() const { return false; }

	// For a unit that processes what it records, knowing what it plays. Called by Start() before the devices run, with
	// the client's format of each enabled direction or null. If it returns true, the devices run in interleaved
	// float32 with the client's rate and channels, and the two functions below get their sound.
	virtual bool prepareProcessing(const CAStreamBasicDescription* playback, const CAStreamBasicDescription* recording) { return false; }
	// Sound given to the output device; time is when its first frame is heard. On the playback thread.
	virtual void soundPlayed(const Float32* samples, UInt32 frames, const AudioTimeStamp& time) {}
	// Changes recorded sound in place and returns by how many frames the result is delayed. On the recording thread.
	virtual UInt32 processRecording(Float32* samples, UInt32 frames, const AudioTimeStamp& time) { return 0; }

	AURenderCallbackStruct m_outputAvailableCb = { 0 };
	bool m_enableOutput = true, m_enableInput = false;
	std::atomic<bool> m_running{false};
	// kAudioUnitProperty_RenderQuality. The units of the macOS HAL output family use it for their format
	// converter; this unit renders in the device format and keeps the value for clients only.
	UInt32 m_renderQuality = kRenderQuality_Medium;

	AudioDeviceID m_outputDevice, m_inputDevice;
	AudioDeviceIOProcID m_outputProcID = 0, m_inputProcID = 0;

	// Holds interleaved data in the bus 1 output format. Constructed in Start() (while !m_running, before the recording IOProc
	// is installed) so doRecord() and Render() -- which run on separate
	// threads once started -- never race over construction. Decouples the
	// HAL's IOProc callback rate from Render()'s AU-render-pull rate; an
	// underflowing Render() is silence-filled rather than blocking the
	// render thread.
	std::unique_ptr<AURingBuffer> m_recordRingBuffer;
	std::vector<unsigned char> m_recordScratch;

	// The device takes only the interleaved float32 format (the PipeWire HAL) and the client format is another one: the
	// samples are converted from the client format in doPlayback(). Set in Start().
	bool m_convertPlayback = false;
	// Set in Start() when the device also requires a fixed sample rate or channel count (e.g. AudioHardwareImplDH).
	Float64 m_playbackDeviceRate = 0;
	UInt32 m_playbackDeviceChannels = 0;
	double m_resamplePos = 0.0;
	std::vector<float> m_resampleBuf;
	// The same for recording: the device delivers float32, doRecord() converts to the client's sample type. Set in Start().
	bool m_convertRecord = false;
	std::vector<unsigned char> m_recordConverted;

	// What prepareProcessing() returned, and the recorded sound that is being processed
	bool m_process = false;
	std::vector<Float32> m_recordProcessed;

	// Conversion storage for planar and converted client formats. Playback callbacks run serially.
	std::vector<unsigned char> m_playbackSamples;
	std::vector<unsigned char> m_playbackBufferList;
};

#endif
