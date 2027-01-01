// SPDX-License-Identifier: GPL-3.0-only
// Start, stop and the end of a stream. The base class cannot do these: its stop takes no lock, and its start holds one across a
// dh_audio_open that can take seconds. Here an open runs with no lock and the stream is published under m_mu. Joining, freeing and
// every notification happen on the caller's thread or on one of their own (DHDetach): never with a lock held, never on an IOProc thread.
#include "AudioHardwareStreamDH.h"
#include <CarbonCore/MacErrors.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <chrono>
#include <mach/mach_time.h>
#include <thread>
#include <new>

static uint32_t ringFor(uint32_t block, uint32_t period)
{
	// The writer adds whole blocks and the device takes a period at a time: anything below 2 * period + block underruns all the time.
	uint32_t need = std::max(2 * block, 2 * period + block), ring = 256;
	while (ring < need && ring < (1u << 20))
		ring <<= 1;
	return ring;
}

void DHAnnounceChange()
{
	if (AudioHardwareImplDH *d = DHDevice())
		d->notifyPropertyChanged(kAudioDevicePropertyDeviceIsAlive);
	if (AudioHardwareImplDHSystem *s = DHSystem())
	{
		s->notifyPropertyChanged(kAudioHardwarePropertyDevices);
		s->notifyPropertyChanged(kAudioHardwarePropertyDefaultOutputDevice);
		s->notifyPropertyChanged(kAudioHardwarePropertyDefaultSystemOutputDevice);
	}
}

// The error of an open: the provider may have gone or lost its device.
static OSStatus openFailed(int32_t rc)
{
	if (rc == DH_E_PROVIDER_GONE)
	{
		if (DHMarkGone())
			DHDetach(DHAnnounceChange);
	}
	else if (rc == DH_E_PROVIDER)
	{
		if (DHMarkDead())
			DHDetach(DHAnnounceChange);
	}
	return DHStatus(rc);
}

// A slot is over: remove it, wake whoever waits for it, and start the time line afresh if nothing plays any more.
void AudioHardwareImplDH::finishSlot(AudioDeviceIOProcID id)
{
	std::lock_guard<std::mutex> g(m_mu);
	m_slots.erase(id);
	bool any = false;
	for (auto &r : m_slots)
		any = any || r.second.st == kRunning;
	if (!any)
		resetLine();
	m_cv.notify_all();
}

void AudioHardwareImplDH::resetLine()
{
	std::lock_guard<std::mutex> t(m_timeMu);
	m_lastSample = INT64_MIN;
	m_lineSet = m_lineReal = m_lineUsed = false;
	m_epoch++;
}

struct AudioHardwareImplDH::StartJob
{
	bool io = false; // the caller of start is an IOProc (it does not wait for a stop)
	std::mutex mu;
	std::condition_variable cv;
	bool done = false;
	OSStatus rc = kAudioHardwareUnspecifiedError;
	// who wins between "start returns an error" and "the stream plays", decided once by compare-and-swap: 0 undecided, 2 the caller gave up
	// (the job then publishes nothing), 3 the job committed to publish (the caller then waits for its answer and returns that).
	std::atomic<int> state{0};
	std::chrono::steady_clock::time_point deadline; // the one budget of the start, over all its requests
	std::atomic<bool> inserted{false};
	std::atomic<uint64_t> gen{0};         // the life of the slot, once it is made (both under m_mu)
	std::atomic<uint32_t> conn{0}, ch{0}; // an opened channel that no stream owns yet
};

// AudioDeviceStart has one budget for the whole of it: the provider's calls may each take seconds. The work runs on a thread of its own;
// a caller that has waited for the budget goes away with an error, and the job, when it ends, finds that nobody waits: it closes its
// channel and lets go of the slot (the slot was told to cancel, so no stream is left running).
OSStatus AudioHardwareImplDH::start(AudioDeviceIOProcID id, AudioTimeStamp*, UInt32)
{
	if (DHForked()) return kAudioHardwareBadDeviceError; // fork guard start: the pid first, before any lock; a child starts nothing
	try { DHRunDeferred(); } catch (...) {}
	auto job = std::make_shared<StartJob>();
	job->io = AudioHardwareStreamDH::inIOThread(); // the job runs on a thread that is no IOProc: it must know what its caller is
	job->deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(DHGetTuning().startBudgetMs);
	bool made = false;
	try
	{
		DHDetach([this, id, job] {
			OSStatus rc;
			try { rc = startBody(id, job.get()); }
			catch (...)
			{
				rc = kAudioHardwareUnspecifiedError; // no exception reaches the program: what the start made is let go of
				if (job->ch) DHGetApi().close(job->conn, job->ch);
				if (job->inserted)
				{
					std::lock_guard<std::mutex> g(m_mu);
					auto it = m_slots.find(id);
					if (it != m_slots.end() && it->second.gen == job->gen && it->second.st == kStarting)
						{ m_slots.erase(it); m_cv.notify_all(); }
				}
			}
			std::lock_guard<std::mutex> g(job->mu);
			job->rc = rc; job->done = true;
			job->cv.notify_all();
		});
		made = true;
	}
	catch (...) {}
	if (!made)
		return kAudioHardwareUnspecifiedError;
	std::unique_lock<std::mutex> g(job->mu);
	if (job->cv.wait_for(g, std::chrono::milliseconds(DHGetTuning().startBudgetMs), [&] { return job->done; }))
		return job->rc;
	g.unlock();
	{
		std::lock_guard<std::mutex> m(m_mu);
		int undecided = 0;
		if (job->state.compare_exchange_strong(undecided, 2))
		{	// the error wins: the job will publish nothing
			auto it = m_slots.find(id);
			if (job->inserted && it != m_slots.end() && it->second.gen == job->gen && it->second.st == kStarting)
				{ it->second.cancel = true; it->second.left = true; m_cv.notify_all(); } // the open that hangs finishes, sees this, closes its channel and goes; stop and destroy do not wait for it
			return kAudioHardwareNotRunningError;
		}
	}
	g.lock(); // the job had committed: it plays, and that is the answer
	job->cv.wait(g, [&] { return job->done; });
	return job->rc;
}

OSStatus AudioHardwareImplDH::startBody(AudioDeviceIOProcID id, StartJob *job)
{
	if (DHForked()) return kAudioHardwareBadDeviceError; // fork guard start: the pid first, before any lock; a child starts nothing
	DHHandle h;
	if (DHEnsure(&h) != kDHReady)
		return kAudioHardwareBadDeviceError;
	syncFormat(h); // a new rate and the return of the device are announced before a start can go on with them
	AudioDeviceIOProc proc;
	void *clientData;
	{
		std::unique_lock<std::mutex> g(m_mu);
		if (m_dying.count(id))
			return paramErr;
		auto it = m_slots.find(id);
		if (it != m_slots.end() && it->second.st == kStopping && !job->io)
		{
			const uint64_t gen = it->second.gen; // wait for that stop, not for whoever starts the ID after it
			m_cv.wait(g, [&] { auto i = m_slots.find(id); return i == m_slots.end() || i->second.gen != gen || m_dying.count(id); });
		}
		if (m_dying.count(id) || m_slots.count(id))
			return paramErr;
		{
			// Under m_mu, so that a destroy that has finished cannot be followed by a start with its ID.
			std::lock_guard<std::mutex> p(m_procMutex);
			auto pr = m_proc.find(id);
			if (pr == m_proc.end())
				return paramErr;
			proc = pr->second.first;
			clientData = pr->second.second;
		}
		Slot &ns = m_slots[id];
		ns.gen = ++m_slotGen;
		job->gen = ns.gen; job->inserted = true;
		if (job->state == 2) ns.cancel = ns.left = true; // nobody waits for this start any more
#ifdef DH_TEST_HOOKS
		if (DHGetHooks().throwInStart) throw std::bad_alloc();
#endif
	}
	auto done = [&](OSStatus status) { finishSlot(id); return status; };

	// Block and channels are fixed for the run; a new buffer size takes effect at the next start.
	uint32_t bpf, channels, bytes, rate;
	{ std::lock_guard<std::recursive_mutex> g(m_bsMu); bpf = m_asbd.mBytesPerFrame; channels = m_asbd.mChannelsPerFrame; bytes = m_bufferSize; rate = uint32_t(m_asbd.mSampleRate); }
	if (!bpf || (channels != 1 && channels != 2))
		return done(kAudioDeviceUnsupportedFormatError);
	const uint32_t block = std::min<uint32_t>(2048, std::max<uint32_t>(128, bytes / bpf));

	if (job->state == 2 || std::chrono::steady_clock::now() >= job->deadline)
		return done(kAudioHardwareNotRunningError); // the budget is spent (or the caller left) before the open: no channel is opened for nobody
	dh_audio_desc d = {};
	d.channels = channels;
	d.format = kDHFormat;
	d.latency_us = uint32_t(uint64_t(2 * block) * 1000000u / rate);
	d.ring_frames = ringFor(block, h.fmt.period);
	uint32_t ch = 0;
	int32_t rc = DHOpen(h.conn, &d, &ch);
	if (rc != DH_OK)
		return done(openFailed(rc));
	job->conn = h.conn; job->ch = ch; // until a stream owns it
	auto fail = [&](OSStatus status) { DHGetApi().close(h.conn, ch); job->ch = 0; return done(status); }; // job->ch is 0 once the channel is closed: the catch in start() must not close the number again, it may be another stream's by then

	if (d.rate_hz < 8000 || d.rate_hz > 384000)
		return fail(kAudioHardwareBadDeviceError);
	if (d.rate_hz != rate)
	{
		// The default device changed since the probe: audio made for the old rate would play at the wrong speed. Fail this start.
		DHGetApi().close(h.conn, ch);
		job->ch = 0;
		done(noErr);
		DHStale(); // ask the device again (its latency is the device's, not this open's with its target) and announce what it says
		DHHandle again;
		if (DHEnsure(&again) == kDHReady)
			syncFormat(again);
		return kAudioDeviceUnsupportedFormatError;
	}
	if (d.period_frames != h.fmt.period && d.ring_frames < ringFor(block, d.period_frames))
	{
		// This open's period is bigger than the probe's: the ring is too small now. Open again, once.
		DHGetApi().close(h.conn, ch);
		job->ch = 0;
		if (job->state == 2 || std::chrono::steady_clock::now() >= job->deadline)
			return done(kAudioHardwareNotRunningError);
		dh_audio_desc again = d;
		again.ring_frames = ringFor(block, d.period_frames);
		rc = DHOpen(h.conn, &again, &ch);
		if (rc != DH_OK)
			return done(openFailed(rc));
		job->ch = ch; // the second channel is the job's until a stream owns it
		d = again;
		if (d.rate_hz != rate)
			return fail(kAudioDeviceUnsupportedFormatError);
	}

	DHStreamParams p = { id, proc, clientData, h.conn, ch, rate, channels, block, d.ring_frames, d.latency_us, h.offscreen, 0 };
	std::unique_lock<std::mutex> g(m_mu);
	Slot &slot = m_slots[id];
	int undecided = 0;
	if (slot.cancel || !job->state.compare_exchange_strong(undecided, 3))
	{
		// A stop or destroy came while the open ran, or the caller gave up: no stream. They wait for this slot to go.
		g.unlock();
		return fail(kAudioHardwareNotRunningError);
	}
	p.seq = ++m_seq;
	bool any = false;
	for (auto &r : m_slots)
		any = any || r.second.st == kRunning;
	if (!any)
		resetLine();
	std::shared_ptr<AudioHardwareStreamDH> stream;
	if (!h.offscreen)
		seedLine(rate);
	{ std::lock_guard<std::recursive_mutex> b(m_bsMu); stream = std::make_shared<AudioHardwareStreamDH>(this, p); } // its base class reads m_bufferSize
	job->ch = 0; // the stream owns the channel now (its destructor and requestStop close it)
	try { stream->begin(); }
	catch (...)
	{
		stream->requestStop(); // closes the channel, once: the destructor finds it closed
		m_slots.erase(id);
		m_cv.notify_all();
		return kAudioHardwareUnspecifiedError;
	}
	slot.s = stream; slot.st = kRunning;
	m_cv.notify_all();
	return noErr;
}

// Takes the stream of a running ID and joins it (or hands the join to another thread when this is an IOProc). The slot stays until the
// join is over. Not running: the error. Waits for a start that is in its open, and for a stop that is being joined, unless this is an IOProc.
OSStatus AudioHardwareImplDH::stop(AudioDeviceIOProcID id)
{
	DH_CHILD_GUARD(kAudioHardwareNotRunningError);
	try { DHRunDeferred(); return stopBody(id); }
	catch (...) { return kAudioHardwareUnspecifiedError; } // bad_alloc, system_error: no exception reaches the program
}

OSStatus AudioHardwareImplDH::stopBody(AudioDeviceIOProcID id)
{
	if (DHForked()) return kAudioHardwareNotRunningError; // fork guard stop: a slot of the parent may be Starting for good here, and m_mu may be held
	std::shared_ptr<AudioHardwareStreamDH> s;
	const bool io = AudioHardwareStreamDH::inIOThread();
	{
		std::unique_lock<std::mutex> g(m_mu);
		auto it = m_slots.find(id);
		if (it == m_slots.end())
			return kAudioHardwareNotRunningError;
		if (it->second.st == kStarting)
		{
			it->second.cancel = true;
			if (!io && !it->second.left) // an IOProc does not wait for an open; a start that gave up is not waited for either; the start sees the flag
			{
				const uint64_t gen = it->second.gen;
				m_cv.wait(g, [&] { auto i = m_slots.find(id); return i == m_slots.end() || i->second.gen != gen || i->second.st != kStarting || i->second.left; });
			}
			return kAudioHardwareNotRunningError;
		}
		if (it->second.st == kStopping)
		{
			if (!io)
			{
				const uint64_t gen = it->second.gen; // this life of the ID, not the next one
				for (;;)
				{
					auto i = m_slots.find(id);
					if (i == m_slots.end() || i->second.gen != gen)
						break;
					m_cv.wait(g);
#ifdef DH_TEST_HOOKS
					if (DHGetHooks().wakeGapMs) // a waiter that is slow to run after its wake, as on a loaded machine
					{ g.unlock(); std::this_thread::sleep_for(std::chrono::milliseconds(DHGetHooks().wakeGapMs)); g.lock(); }
#endif
				}
			}
			return kAudioHardwareNotRunningError;
		}
		s = it->second.s;
		it->second.st = kStopping;
	}
	s->requestStop();
	if (s->onOwnThread() || io)
	{
		// From an IOProc: joining could wait for the thread that is waiting for us. Another thread does it.
		DHDetach([this, s, id] { s->join(); finishSlot(id); });
		return noErr;
	}
	s->join();
	finishSlot(id);
	return noErr;
}

OSStatus AudioHardwareImplDH::destroyIOProcID(AudioDeviceIOProcID id)
{
	DH_CHILD_GUARD(AudioHardwareImpl::destroyIOProcID(id));
	try { return destroyBody(id); }
	catch (...) { return kAudioHardwareUnspecifiedError; }
}

OSStatus AudioHardwareImplDH::destroyBody(AudioDeviceIOProcID id)
{
	if (DHForked()) return AudioHardwareImpl::destroyIOProcID(id); // fork guard destroy: none of our locks, no waiting for the parent's threads
	{ std::lock_guard<std::mutex> g(m_mu); m_dying.insert(id); }
	stop(id); // a running ID is stopped first, a starting one cancelled; "not running" is the normal answer
#ifdef DH_TEST_HOOKS
	if (DHGetHooks().destroyGapMs)
		std::this_thread::sleep_for(std::chrono::milliseconds(DHGetHooks().destroyGapMs));
#endif
	OSStatus rc = AudioHardwareImpl::destroyIOProcID(id);
	{ std::lock_guard<std::mutex> g(m_mu); m_dying.erase(id); m_cv.notify_all(); }
	return rc;
}

bool AudioHardwareImplDH::running()
{
	DH_CHILD_GUARD(false);
	DHRunDeferred(); // a job that found no thread waits for any later call of a thread that is no IOProc
	std::lock_guard<std::mutex> g(m_mu);
	for (auto &r : m_slots)
		if (r.second.st == kRunning)
			return true;
	return false;
}

// The thread of a stream gave up. Everything after that happens here, on a thread of its own. The stream is named by its seq: its
// address may be another stream's by now.
void AudioHardwareImplDH::streamEnded(uint64_t seq, int end)
{
	DHDetach([this, seq, end] {
#ifdef DH_TEST_HOOKS
		if (DHGetHooks().endDelayMs)
			std::this_thread::sleep_for(std::chrono::milliseconds(DHGetHooks().endDelayMs));
#endif
		std::shared_ptr<AudioHardwareStreamDH> s;
		{
			std::lock_guard<std::mutex> g(m_mu);
			for (auto &r : m_slots)
				if (r.second.st == kRunning && r.second.s->params().seq == seq) { s = r.second.s; r.second.st = kStopping; break; }
		}
		if (!s)
			return; // a stop got there first and joins
		s->requestStop();
		s->join();
		finishSlot(s->params().id);
		bool dead = false;
		if (end == kDHEndGone)
			dead = DHMarkGone();
		else if (end == kDHEndDisconnected || end == kDHEndStalled)
		{
			// One more open before the device is called dead; too many channels or a slow provider say nothing about it.
			DHHandle h;
			if (DHEnsure(&h) == kDHReady)
			{
				dh_audio_desc d = {};
				d.channels = 2; d.format = kDHFormat; d.ring_frames = 256;
				uint32_t ch = 0;
				int32_t rc = DHOpen(h.conn, &d, &ch);
				if (rc == DH_OK)
					DHGetApi().close(h.conn, ch);
				else if (rc == DH_E_PROVIDER_GONE)
					dead = DHMarkGone();
				else if (rc != DH_E_LIMIT && rc != DH_E_TIMEOUT)
					dead = DHMarkDead();
			}
		}
		else if (end == kDHEndAbnormal)
		{
			// The channel's rate is not the one this stream was made for: ask the device again now and announce the rate it says, as a start does.
			DHStale();
			DHHandle again;
			if (DHEnsure(&again) == kDHReady)
				syncFormat(again);
		}
		notifyPropertyChanged(kAudioDevicePropertyIOStoppedAbnormally);
		if (dead)
			DHAnnounceChange();
	});
}

bool AudioHardwareImplDH::deviceClock(dhclk_t *c, int64_t *off, bool *offscreen, uint32_t *period, bool *anyRunning)
{
	std::shared_ptr<AudioHardwareStreamDH> best;
	{
		std::lock_guard<std::mutex> g(m_mu);
		if (anyRunning) *anyRunning = false;
		for (auto &r : m_slots)
		{
			dhclk_t t; int64_t o;
			if (anyRunning && r.second.st == kRunning) *anyRunning = true;
			if (r.second.st == kRunning && r.second.s->clock(&t, &o) && (!best || r.second.s->params().seq < best->params().seq))
				best = r.second.s;
		}
	}
	if (!best || !best->clock(c, off))
		return false;
	*offscreen = best->params().offscreen;
	*period = best->params().block;
	return true;
}

void AudioHardwareImplDH::seedLine(uint32_t rate)
{
	mach_timebase_info_data_t tb = {1, 1};
	mach_timebase_info(&tb);
	std::lock_guard<std::mutex> t(m_timeMu);
	if (m_lineSet)
		return;
	m_line = 0; m_lineHost = mach_absolute_time(); m_lineRate = double(rate) * tb.numer / (double(tb.denom) * 1e9); m_lineSet = true; m_lineReal = false;
}

bool AudioHardwareImplDH::isReference(const AudioHardwareStreamDH *who)
{
	std::lock_guard<std::mutex> g(m_mu);
	for (auto &r : m_slots)
		if (r.second.st == kRunning && r.second.s.get() != who && r.second.s->params().seq < who->params().seq)
			return false; // an older stream runs: its time is the line
	return true;
}

bool AudioHardwareImplDH::lineIsReal()
{
	std::lock_guard<std::mutex> t(m_timeMu);
	return m_lineReal;
}

// The offset that puts a stream's sample time on the device's line, fixed once, at the stream's OWN first clock, whatever its place in the
// order of starts. The first clock of all (a line that was never real) is the line: offset 0. A stream that is not first gets the time now of the
// oldest published clock minus its own (the line may still be walking towards that clock after a gap of the device), or, with no clock
// published, the line's time now: also when it is the only one left after another ended (a change of track), and whichever clock came first.
// The price of rule 3: a stream that starts before the first clock of the older one is put on the seeded line, and when that clock arrives
// the outTime of both leaps once, by the wait for it plus the lead of the stamps (10 ms to 115 ms in the usual case, 520 ms with a clock held
// for 500 ms); no frame is lost or repeated, a player that counts its own frames sees nothing.
int64_t AudioHardwareImplDH::offsetAtFirstClock(uint64_t now, const dhclk_t &c, int64_t ownNowSample, bool offscreen)
{
	if (offscreen)
	{	// a virtual clock: the line is that of the oldest stream that has a clock, if any
		dhclk_t oc; int64_t oo, s; bool offs; uint32_t p;
		if (!deviceClock(&oc, &oo, &offs, &p) || dhclk_sample_at(&oc, now, &s))
			return 0;
		return s + oo - ownNowSample;
	}
	const double rate = double(c.numer) * c.rate / (double(c.denom) * 1e9);
	// An older stream's published clock is the time of the device as it is: the line may still be walking towards it (after a gap of the
	// device, at a tenth of the time), and a stream put on the line would keep that distance for as long as the older one plays.
	int64_t olderNow = 0; bool haveOlder = false;
	{
		dhclk_t oc; int64_t oo, s; bool offs; uint32_t p;
		if (deviceClock(&oc, &oo, &offs, &p) && !offs && !dhclk_sample_at(&oc, now, &s))
		{ olderNow = s + oo; haveOlder = true; }
	}
	std::lock_guard<std::mutex> t(m_timeMu);
	if (haveOlder && m_lineReal)
		return olderNow - ownNowSample;
	if (!m_lineReal && !m_lineUsed)
	{ m_line = double(ownNowSample); m_lineHost = now; m_lineRate = rate; m_lineSet = m_lineReal = true; return 0; }
	if (!m_lineReal)
	{ m_lineRate = rate; m_lineReal = true; } // the seeded line is what the others have been given: it goes on, and this clock is aligned to it
	const double cur = m_line + (now > m_lineHost ? double(now - m_lineHost) * m_lineRate : 0);
	return int64_t(std::llround(cur)) - ownNowSample;
}

// THE TIME OF THE DEVICE, five rules. The line belongs to the device and to no stream.
//  1. It never goes back.              2. It never stands still while a stream plays (a late clock: it goes on at the nominal rate).
//  3. Two IOProcs are within one period of it once their clocks are in (each stream's offset is fixed at its own first clock, on the oldest
//     published clock). The older stream itself is off the line while the line still walks towards its clock after a gap (rule 5).
//  4. A stream that stops changes nothing for the others (no reference, no hand-over; it is reset when nothing runs).
//  5. Drift is followed: every call corrects the line by the clock of the oldest stream that has one, by at most a tenth of the time since
//     the last call.
bool AudioHardwareImplDH::deviceTimeAt(uint64_t now, double *sample, uint64_t *nowUsed, bool needClock)
{
	dhclk_t c; int64_t off = 0; bool offs = false, running = false; uint32_t period = 0;
	const bool have = deviceClock(&c, &off, &offs, &period, &running);
	if (have && offs)
	{	// an offscreen clock is virtual and moves only with reads: the time is its own, never extrapolated
		const uint64_t n = now ? now : c.ticks;
		int64_t s;
		if (dhclk_sample_at(&c, n, &s))
			return false;
		*sample = double(s + off); if (nowUsed) *nowUsed = n;
		return true;
	}
	const uint64_t n = now ? now : mach_absolute_time();
	if (nowUsed) *nowUsed = n;
	double raw = 0, rate = 0;
	if (have)
	{
		int64_t s;
		if (dhclk_sample_at(&c, n, &s))
			return false;
		raw = double(s + off);
		rate = double(c.numer) * c.rate / (double(c.denom) * 1e9);
	}
	std::lock_guard<std::mutex> t(m_timeMu);
	if (!have)
	{
		if (!m_lineSet || !running || (needClock && !m_lineReal))
			return false;   // nothing has a clock yet (for a caller that needs one), or nothing runs: no time
		*sample = m_line + (n > m_lineHost ? double(n - m_lineHost) * m_lineRate : 0);
		if (!m_lineReal) m_lineUsed = true;
		return true;        // the clock is late: the line goes on at the nominal rate
	}
	if (!m_lineSet || !m_lineReal)
	{ m_line = raw; m_lineHost = n; m_lineRate = rate; m_lineSet = m_lineReal = true; *sample = raw; return true; } // the first clock is the line (seldom: a stream's offset does it)
	if (n > m_lineHost)
	{
		const double elapsed = double(n - m_lineHost) * m_lineRate, cur = m_line + elapsed;
		const double step = std::max(-0.1 * elapsed, std::min(0.1 * elapsed, raw - cur)); // gently, and never backwards
		m_line = cur + step; m_lineHost = n; m_lineRate = rate;
	}
	*sample = m_line;
	return true;
}

// The time of the device is that of its oldest running stream, the provider's output time stamp with no latency in it. Offscreen
// the provider's clock is virtual, so "now" is its own ticks and is never extrapolated.
OSStatus AudioHardwareImplDH::getCurrentTime(AudioTimeStamp *out)
{
	memset(out, 0, sizeof(*out));
	if (DHForked()) return kAudioHardwareNotRunningError; // the streams of the parent are not ours
	uint64_t epoch;
	{ std::lock_guard<std::mutex> t(m_timeMu); epoch = m_epoch; }
	double ts; uint64_t now;
	if (!deviceTimeAt(0, &ts, &now, true))
		return kAudioHardwareNotRunningError;
	if (!(ts > -9e18 && ts < 9e18))
		return kAudioHardwareUnspecifiedError;
	int64_t s = int64_t(ts);
#ifdef DH_TEST_HOOKS
	if (DHGetHooks().timeGapMs)
		std::this_thread::sleep_for(std::chrono::milliseconds(DHGetHooks().timeGapMs));
#endif
	{
		std::lock_guard<std::mutex> t(m_timeMu);
		if (epoch != m_epoch)
			return kAudioHardwareNotRunningError; // the device stopped (and maybe restarted) while we read: the old line is not ours to extend
		s = dhclk_mono_s(&m_lastSample, s); // a new snapshot must not move the time back
	}
	out->mSampleTime = Float64(s);
	out->mHostTime = now;
	out->mRateScalar = 1.0;
	out->mFlags = kAudioTimeStampSampleTimeValid | kAudioTimeStampHostTimeValid | kAudioTimeStampRateScalarValid;
	return noErr;
}

OSStatus AudioHardwareImplDH::translateTime(const AudioTimeStamp *in, AudioTimeStamp *out)
{
	dhclk_t c; int64_t off; bool offs = false; uint32_t period;
	if (DHForked())
		return kAudioHardwareNotRunningError;
	const bool sv = in->mFlags & kAudioTimeStampSampleTimeValid, hv = in->mFlags & kAudioTimeStampHostTimeValid;
	const bool have = deviceClock(&c, &off, &offs, &period);
	double t = 0; uint64_t nowH = 0;
	if (!sv && !hv)
		return have || deviceTimeAt(0, &t, &nowH, true) ? kAudioHardwareIllegalOperationError : kAudioHardwareNotRunningError;
	// A double of the guest becomes an integer only inside the range of the integer: NaN, infinity and huge values are undefined behaviour in that conversion.
	if (sv && !(in->mSampleTime > -9e18 && in->mSampleTime < 9e18))
		return kAudioHardwareIllegalOperationError;
	*out = *in;
	if (have && offs)
	{	// offscreen: the clock is virtual
		if (sv && !hv)
		{
			uint64_t h;
			if (dhclk_host_of(&c, int64_t(in->mSampleTime) - off, &h))
				return kAudioHardwareUnspecifiedError;
			out->mHostTime = h; out->mFlags |= kAudioTimeStampHostTimeValid;
		}
		else if (hv && !sv)
		{
			int64_t s;
			if (dhclk_sample_at(&c, in->mHostTime, &s))
				return kAudioHardwareUnspecifiedError;
			out->mSampleTime = Float64(s + off); out->mFlags |= kAudioTimeStampSampleTimeValid;
		}
		return noErr;
	}
	// On the device's line: the time now, and the nominal rate from it.
	if (!deviceTimeAt(0, &t, &nowH, true))
		return kAudioHardwareNotRunningError;
	double rate;
	{ std::lock_guard<std::mutex> g(m_timeMu); rate = m_lineRate; }
	if (!(rate > 0))
		return kAudioHardwareUnspecifiedError;
	if (sv && !hv)
	{
		const double h = double(nowH) + (in->mSampleTime - t) / rate;
		if (!(h >= 0 && h < 1.8e19))
			return kAudioHardwareUnspecifiedError;
		out->mHostTime = uint64_t(h); out->mFlags |= kAudioTimeStampHostTimeValid;
	}
	else if (hv && !sv)
	{
		out->mSampleTime = std::floor(t + (double(in->mHostTime) - double(nowH)) * rate); out->mFlags |= kAudioTimeStampSampleTimeValid;
	}
	return noErr;
}

static const UInt32 kDHStartTimeIsInput = 1; // kAudioDeviceStartTimeIsInputFlag

// The first start the device can make: the later of the request and the time now, rounded up to a whole block. Output only.
OSStatus AudioHardwareImplDH::getNearestStartTime(AudioTimeStamp *io, UInt32 flags)
{
	DH_CHILD_GUARD(kAudioHardwareNotRunningError);
	if (flags & kDHStartTimeIsInput)
		return kAudioHardwareUnsupportedOperationError;
	AudioTimeStamp t, now;
	OSStatus rc = translateTime(io, &t);
	if (rc)
		return rc;
	rc = getCurrentTime(&now);
	if (rc)
		return rc;
	dhclk_t c; int64_t off; bool offs; uint32_t period = 1;
	deviceClock(&c, &off, &offs, &period);
	if (!(t.mFlags & kAudioTimeStampSampleTimeValid))
		return kAudioHardwareIllegalOperationError;
	// a time below 0 (the stamps of a provider lie ahead, so the first times are below the device's zero) is 0: the first period is the nearest start
	const uint64_t p = period ? period : 1, s = std::max(uint64_t(std::max(0.0, t.mSampleTime)), uint64_t(std::max(0.0, now.mSampleTime)));
	AudioTimeStamp o = {};
	o.mSampleTime = Float64((s + p - 1) / p * p);
	o.mFlags = kAudioTimeStampSampleTimeValid;
	return translateTime(&o, io);
}
