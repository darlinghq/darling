// SPDX-License-Identifier: GPL-3.0-only
// The life of one IOProc ID: destroy and stop during the open of a start, a start against a destroy, the end of an old stream against a
// new one of the same ID, and a stop from another stream's IOProc. Each of these was a defect that returned a call after "stopped".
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

// The open takes 150 ms; the destroy or the stop comes in the middle of it.
static void duringOpen(bool destroy)
{
	World w;
	w.ensure(); // the first open is the probe: it has no slot to cancel
	int bad = 0, late = 0;
	for (int i = 0; i < 6; i++)
	{
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		fake->openDelayMs = 150;
		const int opens = fake->opens;
		std::thread t([&] { w.dev()->start(id, nullptr, 0); });
		if (!waitFor([&] { return fake->opens > opens; })) bad++;
		sleepMs(20);
		if (destroy) w.dev()->destroyIOProcID(id); else w.dev()->stop(id);
		t.join();
		fake->openDelayMs = 0;
		sleepMs(80);
		if (io.calls != io.entered.load() || io.entered != 0) late++;
		if (w.dev()->running() || liveNow()) bad++;
		if (!destroy) w.dev()->destroyIOProcID(id);
	}
	CHECK(destroy ? "destroy during the open of a start: no IOProc call, ever" : "stop during the open of a start: no IOProc call, ever", late, 0);
	CHECK(destroy ? "destroy during the open of a start: nothing runs, the channel is closed" : "stop during the open of a start: nothing runs, the channel is closed", bad, 0);
}

// A start comes between the stop and the end of a destroy of the same ID (the destroy pauses there, for the test): it is refused.
static void startAgainstDestroy()
{
	World w;
	DHGetHooks().destroyGapMs = 60;
	int bad = 0;
	for (int i = 0; i < 4; i++)
	{
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		w.dev()->start(id, nullptr, 0);
		std::thread a([&] { w.dev()->destroyIOProcID(id); });
		sleepMs(25);
		if (w.dev()->start(id, nullptr, 0) != paramErr) bad++;
		a.join();
		sleepMs(20);
		if (w.dev()->running() || liveNow()) bad++;
	}
	DHGetHooks().destroyGapMs = 0;
	CHECK("a start between the stop and the end of a destroy of the same ID is refused", bad, 0);
}

// The job that ends an old stream comes late; a new stream of the same ID must not be the one it finds.
static void oldEndLate()
{
	World w;
	int bad = 0;
	for (int i = 0; i < 12; i++)
	{
		Io a;
		const AudioDeviceIOProcID id = mk(w, a);
		DHGetHooks().endDelayMs = 150;
		w.dev()->start(id, nullptr, 0);
		if (!waitFor([&] { return a.calls > 1; })) bad++;
		uint32_t ch0 = 0;
		{ std::lock_guard<std::mutex> g(fake->mu); for (auto &c : fake->ch) if (c.second.open) ch0 = c.first; }
		fake->cut(ch0);                        // the old stream ends: its thread hands the end to a job that waits 150 ms
		sleepMs(30);                           // the thread has given up by now
		w.dev()->stop(id);                     // a client stops it first (or the job finds nothing)
		w.dev()->start(id, nullptr, 0);        // the new stream of the same ID, running while the old end is still on its way
		const int n = a.calls;
		sleepMs(250);                          // the old job has run
		if (!w.dev()->running() || a.calls < n + 2) bad++;
		DHGetHooks().endDelayMs = 0;
		w.dev()->stop(id);
		w.dev()->destroyIOProcID(id);
		DHDrain();
	}
	CHECK("an old end comes while a new stream of the same ID runs: it keeps running", bad, 0);
}

// A stream is stopped from the IOProc of another while its own thread is between two calls.
static void stopOther()
{
	World w;
	DHGetHooks().preCallMs = 30; // the threads spend their time just before the gate, which is where the stop finds B
	int bad = 0;
	for (int i = 0; i < 15; i++)
	{
		Io a, b;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		std::atomic<int> at{-1};
		a.onCall = [&](int call) { if (call == 3 && at < 0) { w.dev()->stop(ib); at = b.entered.load(); } };
		w.dev()->start(ib, nullptr, 0);
		w.dev()->start(ia, nullptr, 0);
		if (!waitFor([&] { return at >= 0; })) bad++;
		sleepMs(90);
		if (b.entered != at) bad++; // a call that had begun is counted in `at`; none may begin after the stop returned
		w.dev()->destroyIOProcID(ia); w.dev()->destroyIOProcID(ib);
	}
	DHGetHooks().preCallMs = 0;
	CHECK("stop of another stream from an IOProc: no call begins after it returned", bad, 0);
}

// Stops that wait for the join of the first must not wait for the stream that a start begins after it: several wait, and a start of
// the same ID waits with them and gets the slot as soon as the join is over.
static void secondStop()
{
	World w;
	Io io;
	io.onCall = [](int) { sleepMs(120); }; // the join of a stop takes a while
	const AudioDeviceIOProcID id = mk(w, io);
	CHECK("second stop: start", w.dev()->start(id, nullptr, 0), 0);
	waitFor([&] { return io.entered >= 1; });
	using Clock = std::chrono::steady_clock;
	auto ms = [] { return long(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count()); };
	std::atomic<long> aReturned{0}, startReturned{0};
	std::atomic<int> late{0}, bDone{0};
	std::atomic<OSStatus> src{-1};
	DHGetHooks().wakeGapMs = 150;
	std::thread a([&] { w.dev()->stop(id); aReturned = ms(); });
	sleepMs(30); // a is in the join
	std::thread c([&] { src = w.dev()->start(id, nullptr, 0); startReturned = ms(); });
	sleepMs(20); // c waits first, the stops after it
	std::vector<std::thread> bs;
	for (int i = 0; i < 6; i++)
		bs.emplace_back([&] { w.dev()->stop(id); if (ms() - aReturned > 250 || !aReturned) late++; bDone++; });
	a.join();
	sleepMs(700); // the stream that c started lives on for this long
	w.dev()->stop(id); // (a stop that waited for its life returns only now)
	for (auto &t : bs) t.join();
	c.join();
	CHECK("second stop: the start that waited got the ID", src.load(), 0);
	CHECK("second stop: each stop returned with the join it waited for, not with the life of the next stream", late.load(), 0);
	w.dev()->destroyIOProcID(id);
}

// No exception reaches the program. A start that runs out of memory after its slot is made returns an error and leaves nothing behind; a
// stop from the IOProc when no thread can be had is not run on the IOProc's own thread (that would free the stream on it: terminate).
static void noException()
{
	{
		World w;
		w.ensure();
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		DHGetHooks().throwInStart = true;
		int threw = 0; OSStatus rc = 0;
		try { rc = w.dev()->start(id, nullptr, 0); } catch (...) { threw = 1; }
		DHGetHooks().throwInStart = false;
		CHECK("bad_alloc in a start: no exception reaches the caller", threw, 0);
		CHECK("bad_alloc in a start: an error", rc != 0, 1);
		CHECK("bad_alloc in a start: the ID starts afterwards", w.dev()->start(id, nullptr, 0), 0);
		w.dev()->stop(id);
		w.dev()->destroyIOProcID(id);
	}
	fflush(stdout);
	const pid_t pid = fork(); // the scenario in a child: a terminate ends it with a signal
	if (pid == 0)
	{
		alarm(10);
		World w;
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		int bad = 0;
		io.onCall = [&](int call) { if (call == 3) { DHGetHooks().failDetach = true; w.dev()->stop(id); DHGetHooks().failDetach = false; } };
		if (w.dev()->start(id, nullptr, 0) != 0) bad |= 1;
		sleepMs(150);
		w.dev()->stop(id); // from a thread that is no IOProc: the deferred join runs here
		if (w.dev()->running() || liveNow()) bad |= 2;
		if (w.dev()->start(id, nullptr, 0) != 0) bad |= 4;
		w.dev()->stop(id);
		_exit(bad);
	}
	int st = 0;
	waitpid(pid, &st, 0);
	CHECK("no thread for the end of a stream from its IOProc: no terminate, everything ends", WIFEXITED(st) ? WEXITSTATUS(st) : 255, 0);
}

// A provider that is there and silent: AudioDeviceStart as a whole has a budget (here 300 ms for the named 3 s). After it the start is an
// error, the job that still hangs ends on its own and closes what it opened, nothing plays, and the program can try again.
static void startBudget()
{
	using Clock = std::chrono::steady_clock;
	auto since = [](Clock::time_point t) { return long(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t).count()); };
	World w;
	w.ensure();
	DHGetTuning().startBudgetMs = 300;
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	fake->openDelayMs = 900; // the open does not answer for 900 ms
	auto t0 = Clock::now();
	OSStatus rc = w.dev()->start(id, nullptr, 0);
	long took = since(t0);
	CHECK("silent provider: the start fails within the budget", rc != 0 && took >= 250 && took < 700, 1);
	const int opens = fake->opens;
	int slow = 0, ok = 0;
	for (int i = 0; i < 10; i++) // ten more tries while it is silent: each fails at once (the ID is still being started), nothing piles up
	{
		t0 = Clock::now();
		ok += w.dev()->start(id, nullptr, 0) == 0;
		slow += since(t0) > 700;
		beat();
	}
	CHECK("silent provider: ten more tries fail", ok, 0);
	CHECK("silent provider: none of them takes longer than the budget", slow, 0);
	CHECK("silent provider: no channel is opened for them", fake->opens - opens, 0);
	sleepMs(1300); // the open answers, the job finds that nobody waits
	CHECK("silent provider: after its answer nothing plays and no channel stays open", io.entered.load() + int(w.dev()->running()) + int(liveNow()), 0);
	fake->openDelayMs = 0;
	CHECK("silent provider: the program tries again and it plays", w.dev()->start(id, nullptr, 0) == 0 && waitFor([&] { return io.calls > 2; }), 1);
	w.dev()->stop(id);
	w.dev()->destroyIOProcID(id);
}

// No thread to be had: the start fails, and the channel is closed once (a second close would close another stream's handle).
static void noThread()
{
	World w;
	w.ensure();
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	DHGetHooks().failThread = true;
	const int closes = fake->closes;
	CHECK("no thread for the stream: the start fails", w.dev()->start(id, nullptr, 0) != 0, 1);
	DHDrain();
	CHECK("no thread for the stream: its channel is closed once", fake->closes - closes, 1);
	DHGetHooks().failThread = false;
	CHECK("no thread for the stream: nothing runs, and the ID starts later", w.dev()->start(id, nullptr, 0), 0);
	w.dev()->destroyIOProcID(id);
}

void life()
{
	noThread();
	duringOpen(true);
	duringOpen(false);
	startAgainstDestroy();
	oldEndLate();
	stopOther();
	secondStop();
	noException();
	startBudget();
}
