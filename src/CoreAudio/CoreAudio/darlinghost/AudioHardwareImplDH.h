// SPDX-License-Identifier: GPL-3.0-only
// The libdarlinghost backend: the host's default output as one CoreAudio device. Object 1 is the system object, object 2 the output
// device, its stream object is 0x44410000 | 2. There is no input device. One dh_audio channel per started IOProc; the provider mixes.
#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include "DHBackend.h"

static const AudioObjectID kDHSystemObject = kAudioObjectSystemObject, kDHOutputObject = kAudioObjectSystemObject + 1;
static const AudioObjectID kDHStreamObjectBase = 0x44410000u;

#ifdef __BIG_ENDIAN__
static const uint32_t kDHFormat = DH_AFMT_F32BE; // native float32: the bridge never swaps audio data
#else
static const uint32_t kDHFormat = DH_AFMT_F32LE;
#endif

class AudioHardwareStreamDH;

// The connection of the process and what the device looks like. Probing is lazy (the first question, never inside a call_once)
// and repeats after DHTuning::retryMs while there is no device. Only DH_E_PROVIDER_GONE is final.
struct DHFormat { uint32_t rate = 0, period = 0, latencyUs = 0; };
enum DHLink { kDHNone, kDHReady, kDHGone, kDHChild };
struct DHHandle { uint32_t conn = 0; bool offscreen = false; DHFormat fmt; };

DH_HIDDEN DHLink DHEnsure(DHHandle *h);                       // may probe: one dh_connect and one open and close
DH_HIDDEN void DHMarkGone();                                  // the provider is gone, for good
DH_HIDDEN bool DHMarkDead();                                  // no device any more (this process asks again later); first caller only
DH_HIDDEN void DHSetFormat(const DHFormat &fmt);              // a new open showed another rate or period
DH_HIDDEN int32_t DHOpen(uint32_t conn, dh_audio_desc *d, uint32_t *ch); // DH_E_LIMIT is retried for a short time
DH_HIDDEN void DHDetach(std::function<void()> job);           // a thread for a job that must not run on the caller's
DH_HIDDEN void DHResetForTest();                              // tests: forget the connection (the provider of the test is another)
DH_HIDDEN void DHDrain();                                     // tests: wait for every detached job
DH_HIDDEN OSStatus DHStatus(int32_t rc);                      // an error of an open, as an OSStatus

class AudioHardwareImplDHSystem : public AudioHardwareImpl
{
public:
	AudioHardwareImplDHSystem() : AudioHardwareImpl(kDHSystemObject) {}
	OSStatus getPropertyData(const AudioObjectPropertyAddress*, UInt32, const void*, UInt32*, void*) override;
protected:
	AudioHardwareStream* createStream(AudioDeviceIOProc, void*) override { return nullptr; }
};

class AudioHardwareImplDH : public AudioHardwareImpl
{
public:
	AudioHardwareImplDH();
	OSStatus getPropertyData(const AudioObjectPropertyAddress*, UInt32, const void*, UInt32*, void*) override;
	OSStatus setPropertyData(const AudioObjectPropertyAddress*, UInt32, const void*, UInt32, const void*) override;
	OSStatus setBufferSize(uint32_t bufferSize) override;
	void refreshFormat() override;
	Float64 nominalSampleRate() override { return m_asbd.mSampleRate; }
	bool validateFormat(const AudioStreamBasicDescription *f) const override;
protected:
	AudioHardwareStream* createStream(AudioDeviceIOProc, void*) override { return nullptr; }
};

DH_HIDDEN AudioHardwareImplDH *DHDevice();
DH_HIDDEN AudioHardwareImplDHSystem *DHSystem();
