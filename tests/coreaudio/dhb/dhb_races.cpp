// SPDX-License-Identifier: GPL-3.0-only
// Start and stop against each other and against the IOProc and the listeners, and a fork while playing.
#include "dhb_io.h"
#include <sys/wait.h>
#include <unistd.h>

static AudioDeviceIOProcID mk(World &w, Io &io)
{
	AudioDeviceIOProcID id = nullptr;
	w.dev()->createIOProcID(Io::proc, &io, &id);
	return id;
}

static uint32_t liveNow()
{
	std::lock_guard<std::mutex> g(fake->mu);
	uint32_t n = 0;
	for (auto &c : fake->ch) n += c.second.open;
	return n;
}

static void stopFromIOProc()
{
	World w;
	int bad = 0;
	for (int i = 0; i < 100; i++)
	{
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		std::atomic<int> r{-1};
		io.onCall = [&](int call) { if (call == 1) r = w.dev()->stop(id); };
		w.dev()->start(id, nullptr, 0);
		if (!waitFor([&] { return r != -1; }) || r != 0) bad++;
		DHDrain();
		if (io.calls != 1 || w.dev()->running() || liveNow()) bad++;
		w.dev()->destroyIOProcID(id);
	}
	CHECK("stop from the first IOProc call, 100 times: stopped, called once, closed", bad, 0);
}

static void twoStoppers()
{
	World w;
	int bad = 0;
	for (int i = 0; i < 200; i++)
	{
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		w.dev()->start(id, nullptr, 0);
		std::atomic<int> go{0};
		OSStatus r[2] = { 1, 1 };
		std::thread t[2];
		for (int k = 0; k < 2; k++)
			t[k] = std::thread([&, k] { go++; while (go < 2) {} r[k] = w.dev()->stop(id); });
		t[0].join(); t[1].join();
		const bool ok = (r[0] == 0 && r[1] == kAudioHardwareNotRunningError) || (r[1] == 0 && r[0] == kAudioHardwareNotRunningError);
		if (!ok || w.dev()->running() || liveNow()) bad++;
		w.dev()->destroyIOProcID(id);
	}
	CHECK("two threads stop one ID, 200 times: one stops it, one is told it is not running", bad, 0);
}

static void fromListener()
{
	World w;
	Listener l;
	l.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally);
	Io a, b;
	const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
	std::atomic<int> ra{-1}, rb{-1};
	l.onStopped = [&] { ra = w.dev()->stop(ia); rb = w.dev()->stop(ib); }; // on the thread that reports the end, joins the other
	w.dev()->start(ia, nullptr, 0); w.dev()->start(ib, nullptr, 0);
	waitFor([&] { return a.calls > 2 && b.calls > 2; });
	fake->script(fake->writeScript, DH_E_INVAL); // one of the two ends
	CHECK("a listener stops both: no deadlock", waitFor([&] { return ra != -1 && rb != -1; }), 1);
	CHECK("a listener stops both: nothing runs", waitFor([&] { return !w.dev()->running() && liveNow() == 0; }), 1);
	CHECK("a listener stops both: the ended one is not running, the other was", (ra == 0 && rb == kAudioHardwareNotRunningError) || (rb == 0 && ra == kAudioHardwareNotRunningError), 1);
}

static void crossStops()
{
	World w;
	int bad = 0;
	for (int i = 0; i < 50; i++)
	{
		Io a, b;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		std::atomic<int> here{0}, done{0};
		// both are inside their IOProc at the same moment, and each stops the other
		auto cross = [&](AudioDeviceIOProcID other) { return [&, other](int c) {
			if (c != 3) return;
			here++;
			for (int i = 0; i < 3000 && here < 2; i++) sleepMs(1);
			w.dev()->stop(other); done++; }; };
		a.onCall = cross(ib); b.onCall = cross(ia);
		w.dev()->start(ia, nullptr, 0); w.dev()->start(ib, nullptr, 0);
		if (!waitFor([&] { return done == 2 && !w.dev()->running(); })) bad++;
		DHDrain();
		if (liveNow()) bad++;
		w.dev()->destroyIOProcID(ia); w.dev()->destroyIOProcID(ib);
	}
	CHECK("two IOProcs stop each other, 50 times: no deadlock", bad, 0);
}

static void destroyRunning()
{
	World w;
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	w.dev()->start(id, nullptr, 0);
	waitFor([&] { return io.calls > 2; });
	CHECK("destroy a running ID", w.dev()->destroyIOProcID(id), 0);
	const int n = io.calls;
	sleepMs(50);
	CHECK("destroy: the IOProc is not called again", io.calls, n);
	CHECK("destroy: stopped and closed", w.dev()->running() + liveNow(), 0);
	CHECK("destroy: the ID is gone", w.dev()->start(id, nullptr, 0), paramErr);
	CHECK("destroy twice", w.dev()->destroyIOProcID(id), paramErr);
}

static void blockedWrite()
{
	World w;
	fake->autoPlay = false; // the ring fills and the writer waits for space
	Listener l; l.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally);
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	w.dev()->start(id, nullptr, 0);
	auto settled = [&] { int c = io.calls; sleepMs(60); return c == io.calls; };
	waitFor(settled);
	const auto t0 = std::chrono::steady_clock::now();
	CHECK("stop with the writer blocked", w.dev()->stop(id), 0);
	CHECK("stop wakes a blocked write at once", std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(40), 1);
	sleepMs(30); DHDrain();
	CHECK("a stop is not an abnormal end", l.stopped, 0);
}

static void cycles(int n, int threads)
{
	World w;
	DHGetTuning().writeTimeoutUs = 1000;
	std::atomic<int> bad{0};
	std::vector<std::thread> ts;
	std::vector<Io> ios(threads);
	for (int t = 0; t < threads; t++)
		ts.emplace_back([&, t] {
			AudioDeviceIOProcID id = mk(w, ios[t]);
			for (int i = 0; i < n; i++)
			{
				if (w.dev()->start(id, nullptr, 0) != 0) bad++;
				if (i % 7 == 0) std::this_thread::yield();
				beat();
				if (w.dev()->stop(id) != 0) bad++;
			}
			w.dev()->destroyIOProcID(id);
		});
	for (auto &t : ts) t.join();
	DHDrain();
	char name[64]; snprintf(name, sizeof name, "%d start and stop cycles on %d thread(s)", n * threads, threads);
	CHECK(std::string(name) + ": every one worked", bad.load(), 0);
	CHECK(std::string(name) + ": nothing left running", w.dev()->running() + liveNow(), 0);
	CHECK(std::string(name) + ": every channel closed once", int(fake->nextCh) - 1 - fake->closes, 0);
}

static void forked()
{
	World w;
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	w.dev()->start(id, nullptr, 0);
	waitFor([&] { return io.calls > 2; });
	fflush(stdout);
	const pid_t pid = fork();
	if (pid == 0)
	{	// the child: the entries of the backend answer and call nothing of libdarlinghost (the fake leaves with 99 if it is called)
		alarm(5);
		int bad = 0;
		// (before the stop: the copy of the parent's stream is still there, and must not give a time)
		AudioTimeStamp t1 = {}, t2 = {}, t3;
		t2.mSampleTime = 100; t2.mFlags = kAudioTimeStampSampleTimeValid;
		if (w.dev()->getCurrentTime(&t1) != kAudioHardwareNotRunningError || w.dev()->translateTime(&t2, &t3) != kAudioHardwareNotRunningError
			|| w.dev()->getNearestStartTime(&t2, 0) != kAudioHardwareNotRunningError) bad |= 16;
		if (w.dev()->start(id, nullptr, 0) != kAudioHardwareBadDeviceError) bad |= 1;
		OSStatus s = w.dev()->stop(id);
		if (s != 0 && s != kAudioHardwareNotRunningError) bad |= 2;
		UInt32 v = 0, size = sizeof(v);
		AudioObjectPropertyAddress a = { kAudioDevicePropertyLatency, kAudioObjectPropertyScopeGlobal, 0 };
		if (w.dev()->getPropertyData(&a, 0, nullptr, &size, &v) != kAudioHardwareBadObjectError) bad |= 4;
		if (w.dev()->destroyIOProcID(id) != 0) bad |= 8;
		_exit(bad);
	}
	int st = 0;
	waitpid(pid, &st, 0);
	CHECK("fork while playing: the child's start, stop, property, time and destroy answer and call nothing", WIFEXITED(st) ? WEXITSTATUS(st) : 255, 0);
	CHECK("fork: the parent plays on", waitFor([&] { int n = io.calls; sleepMs(30); return io.calls > n; }), 1);
	w.dev()->stop(id);
}

// The parent is inside a start (its open takes 400 ms) when it forks: the slot of that ID stays Starting for good in the child, and the
// child's stop and destroy must not wait for it.
static void forkDuringStart()
{
	World w;
	w.ensure();
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	fake->openDelayMs = 400;
	const int opens = fake->opens;
	std::thread t([&] { w.dev()->start(id, nullptr, 0); });
	waitFor([&] { return fake->opens > opens; });
	sleepMs(20);
	fflush(stdout);
	const pid_t pid = fork();
	if (pid == 0)
	{
		alarm(3); // a hang is a 255 here
		int bad = 0;
		if (w.dev()->stop(id) != kAudioHardwareNotRunningError) bad |= 1;
		if (w.dev()->start(id, nullptr, 0) != kAudioHardwareBadDeviceError) bad |= 2;
		if (w.dev()->destroyIOProcID(id) != 0) bad |= 4;
		_exit(bad);
	}
	int st = 0;
	waitpid(pid, &st, 0);
	t.join();
	fake->openDelayMs = 0;
	CHECK("fork during a start: the child's stop, start and destroy return at once", WIFEXITED(st) ? WEXITSTATUS(st) : 255, 0);
	w.dev()->stop(id);
	w.dev()->destroyIOProcID(id);
}

// The parent forks during the FIRST connect (400 ms): the child must not wait for the probe of its parent, which stays locked in the child.
static void forkDuringConnect()
{
	World w;
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	fake->connectDelayMs = 400;
	std::thread t([&] { w.dev()->start(id, nullptr, 0); });
	waitFor([&] { return fake->connectEntered > 0; }); // inside the connect, which takes 400 ms
	sleepMs(20);
	fflush(stdout);
	const pid_t pid = fork();
	if (pid == 0)
	{
		alarm(3); // a hang is a 255 here
		int bad = 0;
		if (w.dev()->start(id, nullptr, 0) != kAudioHardwareBadDeviceError) bad |= 1;
		if (w.dev()->stop(id) != kAudioHardwareNotRunningError) bad |= 2;
		if (w.dev()->running()) bad |= 4;
		_exit(bad);
	}
	int st = 0;
	waitpid(pid, &st, 0);
	t.join();
	fake->connectDelayMs = 0;
	CHECK("fork during the first connect: the child's start, stop and state return at once", WIFEXITED(st) ? WEXITSTATUS(st) : 255, 0);
	w.dev()->stop(id);
	w.dev()->destroyIOProcID(id);
}

// Every public path, from several threads, from the IOProc and from the listener that is told about an end. If the backend holds a
// lock of its own across an IOProc or a notification, something here takes it again and the watchdog calls the hang.
static void everyPath()
{
	World w;
	w.dev()->setBufferSize(8 * 128);
	DHGetTuning().writeTimeoutUs = 2000;
	const int kIds = 3;
	Io io[kIds];
	AudioDeviceIOProcID id[kIds];
	for (int i = 0; i < kIds; i++) id[i] = mk(w, io[i]);
	std::atomic<bool> quiet{false};
	auto touch = [&](int self) {
		if (quiet) return;
		AudioTimeStamp t, o, q = {};
		q.mSampleTime = 500; q.mFlags = kAudioTimeStampSampleTimeValid;
		w.dev()->getCurrentTime(&t);
		w.dev()->translateTime(&q, &o);
		w.dev()->getNearestStartTime(&q, 0);
		getU32(w.dev(), kAudioDevicePropertyDeviceIsRunning);
		getSize(w.sys(), kAudioHardwarePropertyDevices);
		w.dev()->stop(id[(self + 1) % kIds]);
		w.dev()->start(id[(self + 2) % kIds], nullptr, 0);
	};
	std::atomic<int> told{0};
	Listener l;
	l.onStopped = [&] {
		told++;
		touch(0);
		AudioObjectPropertyAddress a = { kAudioDevicePropertyLatency, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
		w.dev()->addPropertyListener(&a, Listener::proc, &l);
		w.dev()->removePropertyListener(&a, Listener::proc, &l);
	};
	l.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally);
	for (int i = 0; i < kIds; i++)
		io[i].onCall = [&, i](int call) { if (call % 3 == 0) touch(i); };
	std::vector<std::thread> ts;
	for (int t = 0; t < 3; t++)
		ts.emplace_back([&, t] {
			for (int i = 0; i < 150; i++)
			{
				touch(t);
				w.dev()->start(id[t], nullptr, 0);
				if (i % 10 == 0) fake->script(fake->writeScript, DH_E_INVAL); // an abnormal end: the listener runs
				w.dev()->setBufferSize(8 * (128 << (i % 3)));
				w.dev()->stop(id[t]);
				beat();
			}
		});
	for (auto &t : ts) t.join();
	quiet = true; // an IOProc or the listener may still be inside touch() and start another ID: let them leave, then stop for good
	for (int k = 0; k < 3; k++) { sleepMs(30); DHDrain(); for (int i = 0; i < kIds; i++) w.dev()->stop(id[i]); }
	CHECK("every path from three threads, the IOProcs and a listener: no hang", 1, 1);
	CHECK("every path: the listener was called", told > 0, 1);
	CHECK("every path: nothing left running", w.dev()->running() + liveNow(), 0);
	DHDrain();
}

void races()
{
	forkDuringConnect(); // first: the fork cases after the long ones would not be reached by the 120 s alarm of a mutant run
	everyPath();
	stopFromIOProc();
	twoStoppers();
	fromListener();
	crossStops();
	destroyRunning();
	blockedWrite();
	cycles(1000, 1);
	cycles(150, 4);
	forked();
	forkDuringStart();
}
