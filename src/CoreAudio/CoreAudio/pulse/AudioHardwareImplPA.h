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

#ifndef AUDIOHARDWAREIMPLPA_H
#define AUDIOHARDWAREIMPLPA_H
#include "../AudioHardwareImpl.h"
#include "PADispatchMainLoop.h"
#include "PADeviceRegistry.h"
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class PADispatchMainLoop;

// A device's stream object has the ID kPAStreamObjectBase | <device ID>.
static const AudioObjectID kPAStreamObjectBase = 0x44410000u;

// Whether hardware may be taken for exclusive use by this process (kAudioHardwarePropertyHogModeIsAllowed).
bool PAHogModeIsAllowed();

// Defined in AudioHardware.cpp. Shared so AudioHardwareImplPA can add/remove
// dynamically-discovered PulseAudio devices from the same object map used
// to dispatch AudioObjectID-based CoreAudio calls.
std::unordered_map<AudioObjectID, std::unique_ptr<AudioHardwareImpl>>& PAGetObjectMap();
// Guards PAGetObjectMap(): it changes on PulseAudio events while clients look objects up.
std::mutex& PAGetObjectMapMutex();

class AudioHardwareImplPA : public AudioHardwareImpl
{
public:
	AudioHardwareImplPA(AudioObjectID myId, const char* paRole = nullptr);
	~AudioHardwareImplPA();

	OSStatus getPropertyData(const AudioObjectPropertyAddress* inAddress, UInt32 inQualifierDataSize,
		const void* inQualifierData, UInt32* ioDataSize, void* outData) override;

	OSStatus setPropertyData(const AudioObjectPropertyAddress* inAddress, UInt32 inQualifierDataSize,
		const void* inQualifierData, UInt32 inDataSize, const void* inData) override;

	void getPAContext(const std::function<void(pa_context*)>& cb);
	// Runs the block on the PulseAudio queue and waits for it (directly, if already on that queue).
	void syncPA(const std::function<void()>& block);
	bool onPAQueue() const { auto l = loop(); return l && l->onQueue(); }
	std::shared_ptr<PADispatchMainLoop> paLoop() const { return loop(); }
	// The PulseAudio sink/source streams connect to; nullptr selects the server default.
	virtual const char* paDeviceName() const { return nullptr; }
	OSStatus start(AudioDeviceIOProcID inProcID, AudioTimeStamp* ioRequestedStartTime, UInt32 inFlags) override;
	OSStatus stop(AudioDeviceIOProcID inProcID) override;
	static pa_sample_spec paSampleSpecForASBD(const AudioStreamBasicDescription& asbd, bool* convertSignedUnsigned = nullptr);
	static bool paAvailable();
	// Set by output streams: frames queued ahead of the block being rendered, 0 if not measured yet.
	void setMeasuredOutputLatency(uint32_t frames) { m_measuredOutputLatency.store(frames, std::memory_order_relaxed); }

	OSStatus addPropertyListener(const AudioObjectPropertyAddress* inAddress,
		AudioObjectPropertyListenerProc inListener, void* inClientData) override;

	// Synchronously (re)enumerates PulseAudio sinks/sources, adding
	// AudioHardwareImplPADevice entries to PAGetObjectMap() and marking the ones that are
	// gone as dead, and tells the listeners what changed. Safe to call repeatedly (e.g. on
	// every kAudioHardwarePropertyDevices query, or whenever PulseAudio reports a sink/source
	// change). When the server does not answer, the list stays as it was and false is
	// returned. On the PulseAudio queue, which can't wait for the server, the refresh is
	// only scheduled.
	bool refreshDeviceList();

	// False once the sink or source behind the object has gone away.
	bool isAlive() const { return m_alive.load(); }

	// Called by a stream on the PulseAudio queue when the server has ended it. All IO of the
	// device in this process stops, and the listeners are told.
	void streamFailed(uint32_t serial);
	// Called by a stream when the server ran out of, or could not take, data.
	void streamOverloaded();

	// All currently-known dynamically-discovered device AudioObjectIDs
	// (does not include the 3 fixed role IDs +1/+2/+3).
	std::vector<AudioObjectID> allDeviceIds() const;

	// The device that PulseAudio's default sink (or source) is, or kAudioObjectUnknown when it is not known.
	AudioObjectID defaultDeviceId(bool input, bool* serverReachable = nullptr);
	// The device with the UID, or kAudioObjectUnknown.
	AudioObjectID deviceForUID(CFStringRef uid);
	// Makes the device the default sink (or source) of PulseAudio.
	OSStatus setDefaultDevice(AudioObjectID device, bool input);
	OSStatus isPropertySettable(const AudioObjectPropertyAddress* inAddress, Boolean* outIsSettable) override;
protected:
	// Called after IO of the device has started or stopped, from the thread that did it.
	virtual void ioStateChanged() {}
	AudioHardwareStream* createStream(AudioDeviceIOProc callback, void* clientData) override;
	bool validateFormat(const AudioStreamBasicDescription* asbd) const override;
private:
	// Seeded so dynamically discovered device IDs never collide with the 4
	// fixed IDs (0..3: system object, default-output, default-input, event-output).
	static PADeviceRegistry& registry();
	// Refreshes the list and tells the listeners about default devices that changed.
	void handleServerChange();
	void announceDefaults();
	void reconnect();
	static void contextStateChanged(pa_context* c, void* self);
private:
	// Changed only on the loop once the loop is published, so code on the loop reads it without a lock.
	pa_context* m_context = nullptr;
	std::atomic<bool> m_contextDead{false};
	std::atomic<bool> m_reconnecting{false};
	// The connection that reports changes of the server (guarded by the refresh mutex).
	pa_context* m_subscribed = nullptr;
	// Guards the default device state below.
	std::mutex m_defaultsMutex;
	// The default output [0] and input [1] last looked up, and last told to the listeners.
	AudioObjectID m_lastDefault[2] = {};
	AudioObjectID m_announcedDefault[2] = {};
	bool m_haveAnnounced[2] = {};
	// Whether a device list has been read from the server (guarded by the refresh mutex).
	bool m_listKnown = false;
	// Set, with m_context, once the connection has worked and never replaced: syncPA runs blocks on the loop from any
	// thread, so a loop that is still being set up (or one that failed) must not be visible to them. loop() is for
	// those threads.
	std::shared_ptr<PADispatchMainLoop> m_loop;
	std::shared_ptr<PADispatchMainLoop> loop() const { return std::atomic_load(&m_loop); }
	const char* m_paRole;
	std::mutex m_contextMutex;
	// When the last attempt to connect failed (guarded by m_contextMutex): for a while after it, calls that need the server
	// fail at once instead of each waiting for a server that does not answer.
	bool m_connectFailed = false;
	std::chrono::steady_clock::time_point m_connectFailedAt;
	std::atomic<uint32_t> m_measuredOutputLatency{0};
protected:
	std::atomic<bool> m_alive{true};
	void markDead() { m_alive = false; }
};

#endif
