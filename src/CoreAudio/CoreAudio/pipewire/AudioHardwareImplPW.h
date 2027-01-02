/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef AUDIOHARDWAREIMPLPW_H
#define AUDIOHARDWAREIMPLPW_H

#include "../AudioHardwareImpl.h"
#include "PWConfig.h"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

struct darling_pw_volume;

class AudioHardwareStreamPW;

// The HAL objects describe roles (default output, input, system output). Their
// volume and mute follow the server's default sink or source node (pipe_volume.h);
// while no server can be reached the values are kept locally.
class AudioHardwareImplPW : public AudioHardwareImpl
{
public:
	explicit AudioHardwareImplPW(AudioObjectID myId);
	~AudioHardwareImplPW() override;

	OSStatus getPropertyData(const AudioObjectPropertyAddress* address,
		UInt32 qualifierDataSize, const void* qualifierData,
		UInt32* ioDataSize, void* outData) override;
	OSStatus setPropertyData(const AudioObjectPropertyAddress* address,
		UInt32 qualifierDataSize, const void* qualifierData,
		UInt32 dataSize, const void* inData) override;
	OSStatus isPropertySettable(const AudioObjectPropertyAddress* address,
		Boolean* outIsSettable) override;
	OSStatus addPropertyListener(const AudioObjectPropertyAddress* address,
		AudioObjectPropertyListenerProc listener, void* clientData) override;
	OSStatus stop(AudioDeviceIOProcID procID) override;
	OSStatus getCurrentTime(AudioTimeStamp* outTime) override;

	void setLatencyFrames(uint32_t frames) { m_latencyFrames.store(frames); }
	void advanceSampleClock(uint64_t frames) { m_sampleClock.fetch_add(frames); }
	uint32_t nodeId() const { return m_nodeId; }

	// False once the node of a device is gone; the object stays, as clients hold its ID.
	bool isAlive() const { return m_alive.load(); }
	void markDead() { m_alive = false; }
	// The channel count and rate of the node, or of the default node for a role object.
	void setNodeFormat(uint32_t channels, uint32_t rate) { m_channels = channels; m_rate = rate; }

	OSStatus start(AudioDeviceIOProcID procID, AudioTimeStamp* requestedStartTime, UInt32 flags) override;

	// The connection to the server is lost: running IO stops and the volume connection is closed.
	void serverLost();
	// Opens the volume connection again if a client listens for volume or mute changes.
	void watchVolumeAgain();

protected:
	AudioHardwareImplPW(AudioObjectID myId, const char* name, const char* uid,
		bool input, const char* role, uint32_t nodeId = 0,
		uint32_t channels = 0, uint32_t rate = 0);

	bool isInputDevice() const override { return m_input; }
	void refreshFormat() override;
	std::vector<Float64> availableSampleRates() override;
	Float64 nominalSampleRate() override;
	AudioHardwareStream* createStream(AudioDeviceIOProc callback, void* clientData) override;
	bool validateFormat(const AudioStreamBasicDescription* format) const override;

	bool systemObject() const { return m_system; }
	const std::string& role() const { return m_role; }

private:
	OSStatus systemPropertyData(const AudioObjectPropertyAddress* address,
		UInt32 qualifierDataSize, const void* qualifierData,
		UInt32* ioDataSize, void* outData);
	OSStatus devicePropertyData(const AudioObjectPropertyAddress* address,
		UInt32* ioDataSize, void* outData);
	OSStatus translateUID(const AudioObjectPropertyAddress* address,
		UInt32 qualifierDataSize, const void* qualifierData,
		UInt32* ioDataSize, void* outData);
	OSStatus setNominalRate(Float64 rate);

	static std::atomic<UInt32>* systemSetting(AudioObjectPropertySelector selector);
	static bool uidFromCFString(CFStringRef string, std::string& out);
	void applyNodeFormat(uint32_t channels, uint32_t rate);
	static OSStatus reply(UInt32* ioDataSize, void* outData, const void* value, UInt32 size);
	static OSStatus replyArray(UInt32* ioDataSize, void* outData,
		const void* values, UInt32 count, UInt32 elementSize);
	bool hasActiveStreams();
	// Waits for the callbacks of a stream to end, then takes it out of m_streams, if it is still there.
	void retire(AudioDeviceIOProcID procID, const std::shared_ptr<AudioHardwareStreamPW>& stream);
	// Connects to the server's default node for volume and mute, if not yet done.
	// Returns the connection or nullptr when no server can be reached.
	std::shared_ptr<darling_pw_volume> volumeClient();
	// Makes a sink or source the default of the server, for the system object.
	OSStatus setDefaultDevice(AudioObjectID device, bool input);
	static void watchVolumes();
	void volumeChanged();
	bool ownsScope(UInt32 scope) const;
	// True for the input or output scope that is the device's own.
	void notifyOwnSection(AudioObjectPropertySelector selector);
	bool sideOf(UInt32 scope) const;

	bool m_system;
	bool m_input;
	std::string m_role;
	uint32_t m_nodeId = 0;
	std::atomic<uint32_t> m_channels{0};
	std::atomic<uint32_t> m_rate{0};
	std::atomic<bool> m_alive{true};
	Float64 m_nominalRate = 0;
	std::atomic<uint32_t> m_latencyFrames{0};
	std::atomic<uint64_t> m_sampleClock{0};
	std::atomic<Float32> m_volume{1.0f};
	std::atomic<UInt32> m_mute{0};
	std::mutex m_volumeMutex;
	// A client may still use a connection that serverLost() has dropped.
	std::shared_ptr<darling_pw_volume> m_volumeOwner;
	std::atomic<bool> m_volumeWatched{false};
	std::chrono::steady_clock::time_point m_volumeAttempt{};
};

// One of the server's actual sinks or sources.
class AudioHardwareImplPWDevice : public AudioHardwareImplPW
{
public:
	AudioHardwareImplPWDevice(AudioObjectID myId, const PWDeviceInfo& info, const char* role);
};

class AudioHardwareImplPWOutput : public AudioHardwareImplPW
{
public:
	explicit AudioHardwareImplPWOutput(AudioObjectID myId, const char* role = nullptr);
};

class AudioHardwareImplPWInput : public AudioHardwareImplPW
{
public:
	explicit AudioHardwareImplPWInput(AudioObjectID myId);
};

// Starts the thread that follows the server's devices and defaults: it updates the objects of
// the HAL and notifies the listeners of the system object and of the devices that are gone.
void PWStartDeviceMonitor();

#endif /* AUDIOHARDWAREIMPLPW_H */
