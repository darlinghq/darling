/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "PWConfig.h"
#include "../ProgramIdentity.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

namespace {
// Never destroyed: the monitor thread can still run while the process exits.
std::mutex& g_mutex = *new std::mutex();
std::vector<PWDeviceInfo>& g_devices = *new std::vector<PWDeviceInfo>();
bool g_listed = false;
AudioObjectID g_nextId = kPWDeviceObjectBase;

const PWDeviceInfo* findDefault(bool input)
{
	for (const auto& device : g_devices)
	{
		if (device.input == input && device.isDefault)
			return &device;
	}
	return nullptr;
}

// The object that stands for the default is one of the HAL's devices only while the nodes
// have never been listed. A server whose nodes include none of the asked direction has no
// default device in it, like a Mac without an output or input device. Called with g_mutex held.
AudioObjectID defaultNode(bool input, AudioObjectID placeholder)
{
	if (const PWDeviceInfo* device = findDefault(input))
		return device->id;
	return g_listed ? kAudioObjectUnknown : placeholder;
}

const PWDeviceInfo* findByID(AudioObjectID deviceID)
{
	for (const auto& device : g_devices)
	{
		if (device.id == deviceID)
			return &device;
	}
	return nullptr;
}
}

bool PWRefreshAudioDevices()
{
	constexpr uint32_t kMaxNodes = 128;
	darling_pw_audio_node nodes[kMaxNodes];
	const int count = darling_pw_enumerate_audio_nodes(nodes, kMaxNodes);
	if (count < 0)
		return false;

	std::vector<PWDeviceInfo> devices;
	devices.reserve(static_cast<size_t>(count));
	for (int i = 0; i < count; i++)
	{
		const auto& node = nodes[i];
		PWDeviceInfo device;
		device.nodeId = node.id;
		device.name = node.description[0] ? node.description : node.name;
		if (node.name[0] && device.name != node.name)
			device.name += " (" + std::string(node.name) + ")";
		// The node name is what the server keeps stable for a device, so the UID
		// that applications store for a preferred device survives restarts. The
		// global id (different on every server start) only disambiguates nodes
		// that publish no name or the same one.
		device.uid = "PipeWire:" + std::string(node.name);
		if (!node.name[0])
			device.uid += std::to_string(node.id);
		for (const auto& other : devices)
		{
			if (other.uid == device.uid)
			{
				device.uid += ":" + std::to_string(node.id);
				break;
			}
		}
		device.nodeName = node.name;
		device.input = node.input != 0;
		device.isDefault = node.is_default != 0;
		device.channels = node.channels ? node.channels : 2;
		device.rate = node.rate ? node.rate : 48000;
		devices.push_back(std::move(device));
	}

	// Enumeration order is the registry's, which is not stable across server
	// restarts. Sorting by identity keeps the HAL IDs and UIDs of a given node
	// the same as long as the node exists.
	std::sort(devices.begin(), devices.end(), [](const PWDeviceInfo& a, const PWDeviceInfo& b) {
		if (a.input != b.input)
			return !a.input;
		return a.uid < b.uid;
	});
	std::lock_guard<std::mutex> lock(g_mutex);
	for (auto& device : devices)
	{
		// The node id tells a node that was removed and added again from the one before.
		for (const auto& previous : g_devices)
		{
			if (previous.uid == device.uid && previous.nodeId == device.nodeId)
			{
				device.id = previous.id;
				break;
			}
		}
		if (device.id == kAudioObjectUnknown)
			device.id = g_nextId++;
	}
	g_devices = std::move(devices);
	g_listed = true;
	return true;
}

void PWForgetAudioDevices()
{
	std::lock_guard<std::mutex> lock(g_mutex);
	g_devices.clear();
}

std::vector<PWDeviceInfo> PWAudioDevices()
{
	std::lock_guard<std::mutex> lock(g_mutex);
	return g_devices;
}

bool PWDeviceInfoForID(AudioObjectID deviceID, PWDeviceInfo& out)
{
	std::lock_guard<std::mutex> lock(g_mutex);
	const PWDeviceInfo* device = findByID(deviceID);
	if (!device && (deviceID == kPWDefaultOutputObject || deviceID == kPWSystemOutputObject))
		device = findDefault(false);
	if (!device && deviceID == kPWDefaultInputObject)
		device = findDefault(true);
	if (!device)
		return false;
	out = *device;
	return true;
}

bool PWIsStreamObject(AudioObjectID objectID, AudioObjectID* deviceID)
{
	if ((objectID & 0xffff0000u) != kPWStreamObjectBase)
		return false;
	if (deviceID)
		*deviceID = objectID & 0xffffu;
	return true;
}

std::string PWUIDForDevice(AudioObjectID deviceID)
{
	switch (deviceID)
	{
		case kPWDefaultOutputObject: return "PipeWire:Output";
		case kPWDefaultInputObject: return "PipeWire:Input";
		case kPWSystemOutputObject: return "PipeWire:SystemOutput";
		default: break;
	}
	std::lock_guard<std::mutex> lock(g_mutex);
	const auto* device = findByID(deviceID);
	return device ? device->uid : std::string();
}

AudioObjectID PWDeviceForUID(const char* uid)
{
	if (!uid)
		return kAudioObjectUnknown;
	if (!std::strcmp(uid, "PipeWire:Output"))
		return PWDefaultOutputDevice();
	if (!std::strcmp(uid, "PipeWire:Input"))
		return PWDefaultInputDevice();
	if (!std::strcmp(uid, "PipeWire:SystemOutput"))
		return PWSystemOutputDevice();
	std::lock_guard<std::mutex> lock(g_mutex);
	for (const auto& device : g_devices)
	{
		if (device.uid == uid)
			return device.id;
	}
	return kAudioObjectUnknown;
}

AudioObjectID PWDefaultOutputDevice()
{
	std::lock_guard<std::mutex> lock(g_mutex);
	return defaultNode(false, kPWDefaultOutputObject);
}

AudioObjectID PWDefaultInputDevice()
{
	std::lock_guard<std::mutex> lock(g_mutex);
	return defaultNode(true, kPWDefaultInputObject);
}

AudioObjectID PWSystemOutputDevice()
{
	return PWDefaultOutputDevice();
}

bool PWStreamConfigForASBD(const AudioStreamBasicDescription& asbd, bool capture,
	uint32_t targetId, const char* role, darling_pw_stream_config* out)
{
	if (!out || !asbd.mChannelsPerFrame || asbd.mSampleRate <= 0
		|| asbd.mSampleRate > 0xffffffffULL)
		return false;

	*out = darling_pw_stream_config{};
	out->media = DARLING_PW_MEDIA_AUDIO;
	out->capture = capture ? 1 : 0;
	out->name = "CoreAudio";
	// Only system sounds have a role. The session manager keeps the volume and mute of streams with a role under that role,
	// and those of the others under the program they belong to.
	if (role && !std::strcmp(role, "event"))
		out->role = "Notification";
	const ProgramIdentity& identity = programIdentity();
	out->application_name = identity.name.c_str();
	if (!identity.identifier.empty())
		out->application_id = identity.identifier.c_str();
	out->target_id = targetId;
	out->rate = static_cast<uint32_t>(asbd.mSampleRate);
	out->channels = asbd.mChannelsPerFrame;
#ifdef __BIG_ENDIAN__
	out->big_endian = 1;
#endif
	return true;
}

std::vector<Float64> PWAvailableSampleRates(Float64 currentRate)
{
	std::vector<Float64> rates = { 44100.0, 48000.0, 96000.0 };
	if (currentRate > 0)
		rates.push_back(currentRate);
	std::sort(rates.begin(), rates.end());
	rates.erase(std::unique(rates.begin(), rates.end()), rates.end());
	return rates;
}

uint32_t PWFramesForBytes(size_t bytes, uint32_t bytesPerFrame)
{
	if (!bytesPerFrame)
		return 0;
	const size_t frames = bytes / bytesPerFrame;
	return frames > 0xffffffffULL ? 0xffffffffu : static_cast<uint32_t>(frames);
}
