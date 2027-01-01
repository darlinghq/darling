// SPDX-License-Identifier: GPL-3.0-only
// A client of the device: an IOProc that writes a ramp (every sample of frame k is k), records its time stamps, and can do something
// inside the call; a listener that counts notifications.
#pragma once
#include <functional>
#include <vector>
#include "dhb_test.h"

struct Io
{
	std::atomic<int> calls{0}, entered{0}; // entered counts at the start of a call
	std::mutex mu;
	std::vector<double> outSample, nowSample;
	std::vector<uint64_t> outHost, nowHost;
	std::function<void(int)> onCall; // inside the IOProc, with the call number from 1
	float next = 0;
	uint32_t frames = 0;
	static OSStatus proc(AudioObjectID, const AudioTimeStamp *now, const AudioBufferList *, const AudioTimeStamp *, AudioBufferList *out, const AudioTimeStamp *outT, void *cd)
	{
		Io *io = static_cast<Io*>(cd);
		io->entered++;
		const AudioBuffer &b = out->mBuffers[0];
		float *f = static_cast<float*>(b.mData);
		const uint32_t n = b.mDataByteSize / (4 * b.mNumberChannels);
		{
			std::lock_guard<std::mutex> g(io->mu);
			for (uint32_t i = 0; i < n; i++)
				for (uint32_t c = 0; c < b.mNumberChannels; c++)
					*f++ = io->next + float(i);
			io->next += float(n);
			io->frames = n;
			io->outSample.push_back(outT->mSampleTime); io->outHost.push_back(outT->mHostTime);
			io->nowSample.push_back(now->mSampleTime); io->nowHost.push_back(now->mHostTime);
		}
		int call = ++io->calls;
		if (io->onCall)
			io->onCall(call);
		return 0;
	}
};

struct Listener
{
	std::atomic<int> stopped{0}, alive{0}, devices{0}, rate{0}, format{0}, defOut{0};
	std::function<void()> onStopped;
	std::mutex omu;
	std::vector<AudioObjectPropertySelector> order; // every notification, in the order they came
	static OSStatus proc(AudioObjectID, UInt32 n, const AudioObjectPropertyAddress *a, void *cd)
	{
		Listener *l = static_cast<Listener*>(cd);
		for (UInt32 i = 0; i < n; i++)
			{ { std::lock_guard<std::mutex> g(l->omu); l->order.push_back(a[i].mSelector); }
			switch (a[i].mSelector)
			{
				case kAudioDevicePropertyIOStoppedAbnormally: l->stopped++; if (l->onStopped) l->onStopped(); break;
				case kAudioDevicePropertyDeviceIsAlive: l->alive++; break;
				case kAudioHardwarePropertyDevices: l->devices++; break;
				case kAudioDevicePropertyNominalSampleRate: l->rate++; break;
				case kAudioDevicePropertyStreamFormat: l->format++; break;
				case kAudioHardwarePropertyDefaultOutputDevice: l->defOut++; break;
			} }
		return 0;
	}
	long at(AudioObjectPropertySelector sel, int nth = 0) // the place of the nth notification of sel, -1 if none
	{
		std::lock_guard<std::mutex> g(omu);
		for (size_t i = 0; i < order.size(); i++)
			if (order[i] == sel && nth-- == 0)
				return long(i);
		return -1;
	}
	void listen(AudioHardwareImpl *o, AudioObjectPropertySelector s)
	{
		AudioObjectPropertyAddress a = { s, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
		o->addPropertyListener(&a, proc, this);
	}
};

static inline void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

static inline bool waitFor(const std::function<bool()> &f, int ms = 3000)
{
	for (int i = 0; i < ms; i++) { if (f()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
	return f();
}
