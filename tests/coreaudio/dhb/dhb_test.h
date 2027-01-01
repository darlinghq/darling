// SPDX-License-Identifier: GPL-3.0-only
// Tests of the libdarlinghost backend of CoreAudio (src/CoreAudio/CoreAudio/darlinghost/) against the scripted provider of dhb_fake.h.
// One line per check: "ok   name" or "FAIL name: got X, want Y". Host program; dhb.sh builds and runs it.
#pragma once
#include <stdio.h>
#include <atomic>
#include <mutex>
#include <string>
#include <CarbonCore/MacErrors.h>
#include <memory>
#include <unordered_map>
#include "dhb_fake.h"

extern Fake *fake;
extern int failed, ran;
extern std::atomic<long> beats; // progress for the watchdog: a check, or beat() inside a long loop
extern std::mutex lastMu;
extern std::string lastName;
static inline void beat() { beats++; }
static inline void note(const std::string &n) { { std::lock_guard<std::mutex> g(lastMu); lastName = n; } beat(); }
#define CHECK(name, got, want) do { long long g_ = (long long)(got), w_ = (long long)(want); const std::string n_ = (name); ran++; note(n_); \
	if (g_ == w_) printf("ok   %s\n", n_.c_str()); else { failed++; printf("FAIL %s: got %lld, want %lld\n", n_.c_str(), g_, w_); } } while (0)

// A new provider, short retry times.
struct World
{
	std::unordered_map<AudioObjectID, std::unique_ptr<AudioHardwareImpl>> map;
	Fake f;
	World() { fake = &f; DHResetForTest(); DHGetTuning() = DHTuning(); DHGetHooks().endDelayMs = DHGetHooks().destroyGapMs = DHGetHooks().preCallMs = DHGetHooks().timeGapMs = DHGetHooks().wakeGapMs = DHGetHooks().fmtGapMs = 0; DHGetHooks().failThread = false; DHGetTuning().retryMs = 60; DHGetTuning().limitRetryMs = 300; DHInitObjects(map); }
	~World() { DHDrain(); fake = nullptr; }
	DHLink ensure(DHHandle *h = nullptr) { DHHandle x; return DHEnsure(h ? h : &x); }
	AudioHardwareImplDH *dev() { return DHDevice(); }
	AudioHardwareImplDHSystem *sys() { return DHSystem(); }
};

static inline OSStatus getProp(AudioHardwareImpl *o, AudioObjectPropertySelector s, void *out, UInt32 *size, AudioObjectPropertyScope sc = kAudioObjectPropertyScopeGlobal)
{
	AudioObjectPropertyAddress a = { s, sc, kAudioObjectPropertyElementMaster };
	return o->getPropertyData(&a, 0, nullptr, size, out);
}
static inline UInt32 getU32(AudioHardwareImpl *o, AudioObjectPropertySelector s, AudioObjectPropertyScope sc = kAudioObjectPropertyScopeGlobal)
{
	UInt32 v = 0xdead, size = sizeof(v);
	return getProp(o, s, &v, &size, sc) == 0 ? v : 0xbad;
}
static inline UInt32 getSize(AudioHardwareImpl *o, AudioObjectPropertySelector s, AudioObjectPropertyScope sc = kAudioObjectPropertyScopeGlobal)
{
	UInt32 size = 0;
	AudioObjectPropertyAddress a = { s, sc, kAudioObjectPropertyElementMaster };
	return o->getPropertyDataSize(&a, 0, nullptr, &size) == 0 ? size : 0xbad;
}

void link();
void props();
void streams();
void deaths();
void races();
void timesSection();
void life();
void devices();
