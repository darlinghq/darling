/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef AUDIOHARDWARE_PW_CONFIG_H
#define AUDIOHARDWARE_PW_CONFIG_H

#include <CoreAudio/AudioHardware.h>
#include <pipe_client.h>
#include <string>
#include <vector>

// The stream objects of this backend live outside the range used for audio
// objects. Their low 16 bits are the ID of the device that owns the stream.
static const AudioObjectID kPWStreamObjectBase = 0x44570000u;

// These object IDs are kept for clients that remember the backend's role
// devices. The server's actual sinks and sources get IDs starting here.
static const AudioObjectID kPWDeviceObjectBase = 0x0100u;
static const AudioObjectID kPWDefaultOutputObject = kAudioObjectSystemObject + 1;
static const AudioObjectID kPWDefaultInputObject = kAudioObjectSystemObject + 2;
static const AudioObjectID kPWSystemOutputObject = kAudioObjectSystemObject + 3;

// One device discovered on the PipeWire server.
struct PWDeviceInfo
{
	AudioObjectID id = kAudioObjectUnknown;
	uint32_t nodeId = 0; // PipeWire global id, used as a stream target
	std::string name;   // node description, for kAudioDevicePropertyDeviceNameCFString
	std::string uid;    // opaque, stable for the lifetime of the process
	bool input = false;
	bool isDefault = false;
	uint32_t channels = 2;
	uint32_t rate = 48000;
};

// Queries the server and replaces the known device list. IDs and UIDs are
// assigned deterministically from the enumeration order. Returns false when no
// server can be reached; the previous list is left alone in that case.
bool PWRefreshAudioDevices();
const std::vector<PWDeviceInfo>& PWAudioDevices();
// Looks up a server device. The role object IDs also resolve, to the current
// default of that direction, so their streams and volume follow the server.
const PWDeviceInfo* PWDeviceInfoForID(AudioObjectID deviceID);

// True for a stream object of this backend. When deviceID is not null, the
// owning device's ID is stored there.
bool PWIsStreamObject(AudioObjectID objectID, AudioObjectID* deviceID);

// The UID strings of the role devices, or the UID of a discovered device. NULL
// for an unknown object ID.
const char* PWUIDForDevice(AudioObjectID deviceID);
// The object ID of a device with this UID, or kAudioObjectUnknown.
AudioObjectID PWDeviceForUID(const char* uid);

// The default devices returned by the HAL: the server's current defaults when
// known, otherwise the role placeholders.
AudioObjectID PWDefaultOutputDevice();
AudioObjectID PWDefaultInputDevice();
AudioObjectID PWSystemOutputDevice();

// Fills a PipeWire audio stream configuration from the HAL's format. The shared
// client always negotiates interleaved 32-bit float; rate, channel count and
// target come from the device. Returns false for an unusable format.
bool PWStreamConfigForASBD(const AudioStreamBasicDescription& asbd, bool capture,
	uint32_t targetId, const char* role, darling_pw_stream_config* out);

// The rates this backend can ask PipeWire to negotiate, plus the current one.
std::vector<Float64> PWAvailableSampleRates(Float64 currentRate);

// Number of whole frames in a byte count, rounded down.
uint32_t PWFramesForBytes(size_t bytes, uint32_t bytesPerFrame);

#endif /* AUDIOHARDWARE_PW_CONFIG_H */
