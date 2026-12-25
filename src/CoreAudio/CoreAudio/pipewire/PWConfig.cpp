/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "PWConfig.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace {
std::vector<PWDeviceInfo> g_devices;

const PWDeviceInfo* findDefault(bool input)
{
	for (const auto& device : g_devices)
	{
		if (device.input == input && device.isDefault)
			return &device;
	}
	return nullptr;
}

// The object that stands for the default is one of the HAL's devices only while no nodes are
// known. A server whose nodes include none of the asked direction has no default device in it,
// like a Mac without an output or input device.
AudioObjectID defaultNode(bool input, AudioObjectID placeholder)
{
	if (const PWDeviceInfo* device = findDefault(input))
		return device->id;
	return g_devices.empty() ? placeholder : kAudioObjectUnknown;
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
	if (count <= 0)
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
	std::vector<std::pair<std::string, AudioObjectID>> previousIds;
	for (const auto& device : g_devices)
		previousIds.emplace_back(device.uid, device.id);
	for (size_t i = 0; i < devices.size(); i++)
	{
		AudioObjectID id = kPWDeviceObjectBase + static_cast<AudioObjectID>(i);
		for (const auto& previous : previousIds)
		{
			if (previous.first == devices[i].uid)
			{
				id = previous.second;
				break;
			}
		}
		devices[i].id = id;
	}
	g_devices = std::move(devices);
	return true;
}

const std::vector<PWDeviceInfo>& PWAudioDevices()
{
	return g_devices;
}

const PWDeviceInfo* PWDeviceInfoForID(AudioObjectID deviceID)
{
	if (const auto* device = findByID(deviceID))
		return device;
	if (deviceID == kPWDefaultOutputObject || deviceID == kPWSystemOutputObject)
		return findDefault(false);
	if (deviceID == kPWDefaultInputObject)
		return findDefault(true);
	return nullptr;
}

bool PWIsStreamObject(AudioObjectID objectID, AudioObjectID* deviceID)
{
	if ((objectID & 0xffff0000u) != kPWStreamObjectBase)
		return false;
	if (deviceID)
		*deviceID = objectID & 0xffffu;
	return true;
}

const char* PWUIDForDevice(AudioObjectID deviceID)
{
	switch (deviceID)
	{
		case kPWDefaultOutputObject: return "PipeWire:Output";
		case kPWDefaultInputObject: return "PipeWire:Input";
		case kPWSystemOutputObject: return "PipeWire:SystemOutput";
		default: break;
	}
	const auto* device = findByID(deviceID);
	return device ? device->uid.c_str() : nullptr;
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
	for (const auto& device : g_devices)
	{
		if (device.uid == uid)
			return device.id;
	}
	return kAudioObjectUnknown;
}

AudioObjectID PWDefaultOutputDevice()
{
	return defaultNode(false, kPWDefaultOutputObject);
}

AudioObjectID PWDefaultInputDevice()
{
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
	out->role = role ? role : (capture ? "capture" : "playback");
	out->target_id = targetId;
	out->rate = static_cast<uint32_t>(asbd.mSampleRate);
	out->channels = asbd.mChannelsPerFrame;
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
