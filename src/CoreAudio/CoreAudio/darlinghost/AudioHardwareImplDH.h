// SPDX-License-Identifier: GPL-3.0-only
// The libdarlinghost backend: the host's default output as one CoreAudio device. Object 1 is the system object, object 2 the output
// device, its stream object is 0x44410000 | 2. There is no input device. One dh_audio channel per started IOProc; the provider mixes.
#pragma once
#include <atomic>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include "DHBackend.h"
#include "DHClock.h"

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
struct DHFormat { uint32_t rate = 0, period = 0, latencyFrames = 0, generation = 0; }; // latency: device plus stream, no target
enum DHLink { kDHNone, kDHReady, kDHGone, kDHChild };
struct DHHandle { uint32_t conn = 0; bool offscreen = false; DHFormat fmt; };

DH_HIDDEN DHLink DHEnsure(DHHandle *h);                       // may probe: one dh_connect and one open and close
DH_HIDDEN bool DHMarkLost(int32_t rc, bool needSeen);          // the one decision that the provider (DH_E_PROVIDER_GONE) or the device (DH_E_PROVIDER) is lost; true once
DH_HIDDEN bool DHMarkGone();                                  // the provider is gone, for good; true for the first caller only
DH_HIDDEN bool DHForked();                                    // this is a child of the process that connected
// The first line of every entry of the device: a child of a fork answers before it takes any lock (a thread of the parent may have held it). A grep case
// (forkguard.sh) checks that each entry has it.
#define DH_CHILD_GUARD(ret) do { if (DHForked()) return ret; } while (0)
DH_HIDDEN bool DHMarkDead();                                  // no device any more (this process asks again later); first caller only
DH_HIDDEN void DHStale();                                     // the format may have changed: the next DHEnsure asks the device again
DH_HIDDEN bool DHTakeReturn();                                // the device came back after it was dead: true once
DH_HIDDEN int32_t DHOpen(uint32_t conn, dh_audio_desc *d, uint32_t *ch); // DH_E_LIMIT is retried for a short time
DH_HIDDEN void DHCloseBounded(uint32_t conn, uint32_t ch);      // close with no wait for the provider (a moment only)
DH_HIDDEN bool DHLastKnown(DHHandle *h);                      // the last answer of the device, for a read that the provider does not answer
DH_HIDDEN size_t DHDeferredPending();                         // how many wait (tests)
DH_HIDDEN void DHRunDeferred();                               // jobs that found no thread and could not run on an IOProc thread: run them now (not from an IOProc)
DH_HIDDEN void DHDetach(std::function<void()> job);           // a thread for a job that must not run on the caller's
DH_HIDDEN void DHResetForTest();                              // tests: forget the connection (the provider of the test is another)
DH_HIDDEN void DHDrain();                                     // tests: wait for every detached job
DH_HIDDEN void DHAnnounceChange();                            // the device went or came back: DeviceIsAlive, Devices and the defaults changed
DH_HIDDEN OSStatus DHStatus(int32_t rc);                      // an error of an open, as an OSStatus

// KNOWN ISSUES (final review of T3; none stops the others, each has a cure that is not yet made)
//  1. No thread to be had: a stop that already waits for an IOProc's stop is not woken; it waits until start, stop, destroy or running() runs the list.
//  2. getCurrentTime and getPropertyData do not run the deferred list (they are called under a caller's lock and from audio threads); a read of
//     DeviceIsRunning still does, through running().
//  3. After a start gave up, a new start of the same ID gives paramErr until the old open has answered.
//  4. Property reads have no budget before the device was ever seen (a connect of 2 s blocks the read; with the real client up to 10 s, once).
//  5. A stop inside an IOProc may block the audio thread up to 50 ms if the close is slow (DHCloseBounded).
//  6. hasProperty says no for a provider that does not answer, while getPropertyData gives the last value.
//  7. atomPid stays set when the connect fails, so a child forked later has no sound even if it could connect itself.
//  8. If a stream's thread cannot be made, its channel is closed with m_mu held, and inline if that thread fails too: a hung provider blocks every call.
//  9. Offscreen, a later stream has no offset to the older virtual clock: after the first stops, the time stands until the second has caught up.
// 10. DHDetach does not catch exceptions on the detached thread (unlike DHRunDeferred): if an allocation throws inside the job of streamEnded or an announcement on that thread, it calls std::terminate.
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
	void syncFormat(const DHHandle &h); // adopts the rate of the device; a new rate is announced, and so is a return, before anybody uses them
	bool hasProperty(const AudioObjectPropertyAddress*) override;
	Float64 nominalSampleRate() override { if (DHForked()) return 48000; std::lock_guard<std::recursive_mutex> g(m_bsMu); return m_asbd.mSampleRate; } // DH_CHILD_GUARD
	bool validateFormat(const AudioStreamBasicDescription *f) const override;
	OSStatus start(AudioDeviceIOProcID, AudioTimeStamp*, UInt32) override; // gives up after DHTuning::startBudgetMs; no exception leaves these three
	OSStatus stop(AudioDeviceIOProcID) override;
	OSStatus destroyIOProcID(AudioDeviceIOProcID) override;
	bool running();
	OSStatus getCurrentTime(AudioTimeStamp*) override;
	OSStatus translateTime(const AudioTimeStamp*, AudioTimeStamp*) override;
	OSStatus getNearestStartTime(AudioTimeStamp*, UInt32) override;
	// The time of the device now (host ticks `now`, 0 = take it here), in samples: ONE line for all streams. It follows the clock of the oldest
	// stream that has one; while that clock is late (or its stream has ended) the line goes on at the nominal rate, and a clock that comes
	// back moves it by at most a tenth of the time since the last call, so the line never stands still and never goes back.
	bool deviceTimeAt(uint64_t now, double *sample, uint64_t *nowUsed, bool needClock);
	// The time of the device is ONE line that belongs to the device (five rules in deviceTimeAt), followed by the clock of the oldest published
	// stream by at most a tenth of the time; each stream has its offset to it, fixed at its own first clock. Real time only: offscreen the
	// virtual clock of the oldest stream is the time (a later stream has no offset there: known issue).
	bool isReference(const AudioHardwareStreamDH *who); // no older stream runs
	bool lineIsReal();                                  // a clock has been seen since the device began to run
	int64_t offsetAtFirstClock(uint64_t now, const dhclk_t &c, int64_t ownNowSample, bool offscreen); // the offset of a stream, at its own first clock
	void seedLine(uint32_t rate); // the first stream of a run starts the line, so that a later stream has a time before any clock is there
	void streamEnded(uint64_t seq, int end); // from the thread of a stream that gave up: its seq, and a DHEnd
protected:
	AudioHardwareStream* createStream(AudioDeviceIOProc, void*) override { return nullptr; }
private:
	// The life of one IOProc ID, under m_mu (never held across a dh_ call, an IOProc, a join or a notification):
	//   (none) --start--> Starting --published--> Running --stop or end--> Stopping --joined--> (none)
	//   Starting + stop or destroy: cancel is set; the open finishes, closes its channel and the slot goes away. The caller of stop or
	//   destroy waits for that (m_cv), so after it returns no IOProc call is made, begins or will begin.
	//   Stopping: the caller that took the stream joins it; a second stop from a thread that is no IOProc waits for the join and is told
	//   "not running"; from an IOProc it is told at once. Its thread checks the stop flag under the call gate before each IOProc call.
	//   destroyIOProcID marks the ID in m_dying first, so that a start cannot begin between its stop and the end of the ID.
	// From inside an IOProc, stop and destroy do not wait for a call that runs on another thread: what is promised is that no call BEGINS
	// after they return, and that a call of the same stream on its own thread is the last one.
	enum SlotState { kStarting, kRunning, kStopping };
	struct Slot { SlotState st = kStarting; bool cancel = false, left = false; /* left: the start gave up (its caller is gone): nobody waits for it */ uint64_t gen = 0; std::shared_ptr<AudioHardwareStreamDH> s; }; // gen: one number for each life of an ID, so that a waiter waits for its slot and not for the ID
	std::mutex m_mu;
	std::condition_variable m_cv; // a slot changed
	std::map<AudioDeviceIOProcID, Slot> m_slots;
	std::set<AudioDeviceIOProcID> m_dying;
	uint64_t m_seq = 0; // the order of starts, under m_mu
	uint64_t m_slotGen = 0; // the next Slot::gen, under m_mu
	struct StartJob; // one start: its caller waits for it for the budget and may give up; the job then ends on its own
	OSStatus startBody(AudioDeviceIOProcID, StartJob*);
	OSStatus stopBody(AudioDeviceIOProcID);
	OSStatus destroyBody(AudioDeviceIOProcID);
	void finishSlot(AudioDeviceIOProcID id); // the slot is over: remove it, wake the waiters, end the time line if nothing runs
	mutable std::recursive_mutex m_bsMu; // m_bufferSize and m_asbd.mSampleRate: the base class has no lock for them; taken around its reads too
	std::mutex m_timeMu; // the time line and its epoch; a leaf, nothing is called with it held
	int64_t m_lastSample = INT64_MIN;
	bool m_lineSet = false, m_lineReal = false, m_lineUsed = false; // used: a stream took a time from the seeded line before any clock
	 double m_line = 0, m_lineRate = 0; uint64_t m_lineHost = 0; // the device time line (deviceTimeAt), under m_timeMu
	uint64_t m_epoch = 0; // counts the restarts of the line: an answer that was read before one is not committed after it
	void resetLine();
	bool deviceClock(dhclk_t *c, int64_t *off, bool *offscreen, uint32_t *period, bool *anyRunning = nullptr); // the oldest running stream that has a clock
};

DH_HIDDEN AudioHardwareImplDH *DHDevice();
DH_HIDDEN AudioHardwareImplDHSystem *DHSystem();
