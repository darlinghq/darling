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

// Sound input: the Sound Input Manager (SPB calls) and the sound input component calls.
//
// There is no recording path yet, so the input side answers as a Mac whose only input device is
// not connected: the default device can be opened, reports itself as not connected with a
// stereo 16-bit format and no sample rate, and every request to record fails with noHardwareErr.
// The device list holds only the devices that a program signs in with SPBSignInDevice (a driver of its own); it is empty otherwise.
//
// Observed on macOS 10.14.4 (i386, tier 2) on a machine without sound input hardware:
// vd-upstream/mac-probes/rl1207-host6/sound/sp1.c and sp2.c.
// Test: tests/src/sound_manager_input.c

#include <CarbonSound/Sound.h>
#include <string.h>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#if !__LP64__

namespace
{

// Calls that name a device by a reference number that is not open fail with this error.
const OSErr kBadRefNum = siBadRefNum;

// QUIRK: SndRecord fails with -2004 when the machine has no sound input device, before it
// shows its dialog. The error has no name in the public headers. Not documented. Evidence:
// black-box observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/rl1207-host6/sound/sp1.c.
// Test: tests/src/sound_manager_input.c (quirk_snd_record_without_input)
const OSErr kNoInputDeviceErr = -2004;

std::mutex g_lock;
std::set<long> g_open;
long g_nextRef = 1;

// The signed-in devices in the order they signed in: driver reference number and the name (without its length byte)
std::vector<std::pair<short, std::string>> g_devices;

bool isOpen(long ref)
{
	std::lock_guard<std::mutex> lock(g_lock);
	return g_open.count(ref) != 0;
}

} // namespace

NumVersion SPBVersion(void)
{
	// version 1.5, the Sound Input Manager of Sound Manager 3.x
	const UInt32 raw = 0x01058000;
	NumVersion v;
	memcpy(&v, &raw, sizeof(v));
	return v;
}

// Inside Macintosh: Sound, "Sound Input Manager": the devices are counted from 1, and siBadSoundInDevice ends the list.
// A signed-in device has no icon here.
OSErr SPBGetIndexedDevice(short count, Str255 deviceName, Handle* deviceIconHandle)
{
	std::lock_guard<std::mutex> lock(g_lock);
	if (count < 1 || (size_t) count > g_devices.size())
		return siBadSoundInDevice;
	const std::string& name = g_devices[count - 1].second;
	if (deviceName)
	{
		deviceName[0] = (unsigned char) name.size();
		memcpy(deviceName + 1, name.data(), name.size());
	}
	if (deviceIconHandle)
		*deviceIconHandle = nullptr;
	return noErr;
}

OSErr SPBOpenDevice(ConstStr255Param deviceName, short permission, long* inRefNum)
{
	if (!inRefNum)
		return paramErr;
	// only the default device exists; a name selects a device of that name, which the list does not have
	if (deviceName && deviceName[0] != 0)
		return siBadSoundInDevice;
	std::lock_guard<std::mutex> lock(g_lock);
	*inRefNum = g_nextRef++;
	g_open.insert(*inRefNum);
	return noErr;
}

OSErr SPBCloseDevice(long inRefNum)
{
	std::lock_guard<std::mutex> lock(g_lock);
	return g_open.erase(inRefNum) ? noErr : kBadRefNum;
}

// Signing in a driver again gives it the new name.
OSErr SPBSignInDevice(short deviceRefNum, ConstStr255Param deviceName)
{
	if (!deviceName || deviceName[0] == 0)
		return siBadSoundInDevice;
	const std::string name((const char*) deviceName + 1, deviceName[0]);
	std::lock_guard<std::mutex> lock(g_lock);
	for (auto& device : g_devices)
	{
		if (device.first == deviceRefNum)
		{
			device.second = name;
			return noErr;
		}
	}
	g_devices.emplace_back(deviceRefNum, name);
	return noErr;
}

OSErr SPBSignOutDevice(short deviceRefNum)
{
	std::lock_guard<std::mutex> lock(g_lock);
	for (auto it = g_devices.begin(); it != g_devices.end(); ++it)
	{
		if (it->first == deviceRefNum)
		{
			g_devices.erase(it);
			return noErr;
		}
	}
	return siBadSoundInDevice;
}

OSErr SPBRecord(SPBPtr inParamPtr, Boolean asynchFlag)
{
	if (!inParamPtr)
		return paramErr;
	if (!isOpen(inParamPtr->inRefNum))
		return badComponentInstance;
	if (!inParamPtr->bufferPtr && !asynchFlag)
		return siNoBufferSpecified;
	// QUIRK: an asynchronous request that fails is still marked as in progress in the parameter
	// block's error field (it is set to 1) and its completion routine is not called.
	// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), sp2.c.
	// Test: tests/src/sound_manager_input.c (quirk_async_record_marks_in_progress)
	if (asynchFlag)
		inParamPtr->error = 1;
	return noHardwareErr;
}

OSErr SPBPauseRecording(long inRefNum)
{
	return isOpen(inRefNum) ? noErr : kBadRefNum;
}

OSErr SPBResumeRecording(long inRefNum)
{
	return isOpen(inRefNum) ? noErr : kBadRefNum;
}

OSErr SPBStopRecording(long inRefNum)
{
	return isOpen(inRefNum) ? noErr : kBadRefNum;
}

OSErr SPBGetRecordingStatus(long inRefNum, short* recordingStatus, short* meterLevel, unsigned long* totalSamplesToRecord,
	unsigned long* numberOfSamplesRecorded, unsigned long* totalMsecsToRecord, unsigned long* numberOfMsecsRecorded)
{
	return isOpen(inRefNum) ? (OSErr) noHardwareErr : kBadRefNum;
}

OSErr SPBGetDeviceInfo(long inRefNum, OSType infoType, void* infoData)
{
	if (!isOpen(inRefNum))
		return kBadRefNum;
	if (!infoData)
		return paramErr;
	switch (infoType)
	{
		case siSampleRate:
			*(UnsignedFixed*) infoData = 0;
			return noErr;
		case siSampleSize:
			*(short*) infoData = 16;
			return noErr;
		case siNumberChannels:
			*(short*) infoData = 2;
			return noErr;
		case siCompressionType:
			*(OSType*) infoData = k16BitLittleEndianFormat;
			return noErr;
		case siDeviceConnected:
			*(short*) infoData = siDeviceNotConnected;
			return noErr;
		case siContinuous:
			*(short*) infoData = 0;
			return noErr;
		case siAsync:
			*(short*) infoData = 1;
			return noErr;
		case siLevelMeterOnOff:
		case siHardwareBusy:
			return noHardwareErr;
	}
	return badComponentSelector;
}

OSErr SPBSetDeviceInfo(long inRefNum, OSType infoType, void* infoData)
{
	if (!isOpen(inRefNum))
		return kBadRefNum;
	switch (infoType)
	{
		case siSampleRate:
			return siInvalidSampleRate;
		case siSampleSize:
			return siInvalidSampleSize;
		case siNumberChannels:
			return notEnoughHardwareErr;
		case siCompressionType:
		case siRecordingQuality:
		case siContinuous:
		case siLevelMeterOnOff:
			return noErr;
		case siInputSource:
			return paramErr;
	}
	return badComponentSelector;
}

OSErr SPBMillisecondsToBytes(long inRefNum, long* milliseconds)
{
	if (!isOpen(inRefNum))
		return kBadRefNum;
	if (!milliseconds)
		return paramErr;
	*milliseconds = 0; // the device has no sample rate
	return noErr;
}

OSErr SPBBytesToMilliseconds(long inRefNum, long* byteCount)
{
	if (!isOpen(inRefNum))
		return kBadRefNum;
	if (!byteCount)
		return paramErr;
	*byteCount = 0x7FFFFFFF;
	return noErr;
}

OSErr SndRecord(ModalFilterUPP filterProc, Point corner, OSType quality, SndListHandle* sndHandle)
{
	return kNoInputDeviceErr;
}

// The component calls of sound input components and sound components are made on component
// instances, which this Sound Manager does not create (the mixer cannot be opened without an
// output device either); every instance is therefore a bad one.
ComponentResult SndInputReadAsync(ComponentInstance self, SndInputCmpParamPtr SICParmPtr) { return badComponentInstance; }
ComponentResult SndInputReadSync(ComponentInstance self, SndInputCmpParamPtr SICParmPtr) { return badComponentInstance; }
ComponentResult SndInputPauseRecording(ComponentInstance self) { return badComponentInstance; }
ComponentResult SndInputResumeRecording(ComponentInstance self) { return badComponentInstance; }
ComponentResult SndInputStopRecording(ComponentInstance self) { return badComponentInstance; }
ComponentResult SndInputGetStatus(ComponentInstance self, short* recordingStatus, unsigned long* totalSamplesToRecord, unsigned long* numberOfSamplesRecorded) { return badComponentInstance; }
ComponentResult SndInputGetDeviceInfo(ComponentInstance self, OSType infoType, void* infoData) { return badComponentInstance; }
ComponentResult SndInputSetDeviceInfo(ComponentInstance self, OSType infoType, void* infoData) { return badComponentInstance; }
ComponentResult SndInputInitHardware(ComponentInstance self) { return badComponentInstance; }

ComponentResult SoundComponentInitOutputDevice(ComponentInstance ti, long actions) { return badComponentInstance; }
ComponentResult SoundComponentSetSource(ComponentInstance ti, SoundSource sourceID, ComponentInstance source) { return badComponentInstance; }
ComponentResult SoundComponentGetSource(ComponentInstance ti, SoundSource sourceID, ComponentInstance* source) { return badComponentInstance; }
ComponentResult SoundComponentGetSourceData(ComponentInstance ti, SoundComponentDataPtr* sourceData) { return badComponentInstance; }
ComponentResult SoundComponentSetOutput(ComponentInstance ti, SoundComponentDataPtr requested, SoundComponentDataPtr* actual) { return badComponentInstance; }
ComponentResult SoundComponentAddSource(ComponentInstance ti, SoundSource* sourceID) { return badComponentInstance; }
ComponentResult SoundComponentRemoveSource(ComponentInstance ti, SoundSource sourceID) { return badComponentInstance; }
ComponentResult SoundComponentGetInfo(ComponentInstance ti, SoundSource sourceID, OSType selector, void* infoPtr) { return badComponentInstance; }
ComponentResult SoundComponentSetInfo(ComponentInstance ti, SoundSource sourceID, OSType selector, void* infoPtr) { return badComponentInstance; }
ComponentResult SoundComponentStartSource(ComponentInstance ti, short count, SoundSource* sources) { return badComponentInstance; }
ComponentResult SoundComponentStopSource(ComponentInstance ti, short count, SoundSource* sources) { return badComponentInstance; }
ComponentResult SoundComponentPauseSource(ComponentInstance ti, short count, SoundSource* sources) { return badComponentInstance; }
ComponentResult SoundComponentPlaySourceBuffer(ComponentInstance ti, SoundSource sourceID, SoundParamBlockPtr pb, long actions) { return badComponentInstance; }

// QUIRK: without an output device the mixer cannot be opened and the call fails with badFormat,
// whatever format is asked for. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1207-host6/sound/sp4.c. Test: tests/src/sound_manager_misc.c
// (quirk_open_mixer_without_output). Opening a mixer on a machine with an output device is not
// implemented; the answer is the same.
OSErr OpenMixerSoundComponent(SoundComponentDataPtr outputDescription, long outputFlags, ComponentInstance* mixerComponent)
{
	return badFormat;
}

OSErr CloseMixerSoundComponent(ComponentInstance ci)
{
	return -3000; // an instance that was never opened
}

#endif
