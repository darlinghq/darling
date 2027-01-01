// The HAL's PipeWire stream class on a host, with a real server: what an IOProc may meet now that it runs without
// the stream lock. Built and run by stream_host.py; one scenario per process.
#include "AudioHardwareImplPW.h"
#include "AudioHardwareStreamPWOutput.h"
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <pipe_client.h>
#undef NDEBUG
#include <cassert>
#include <chrono>
#include <cstdio>
#include <future>
#include <string>
#include <thread>
#include <unistd.h>

extern "C" void t_disconnect(darling_pw_stream* stream);
extern "C" int t_unlocked, t_queued, t_watch;

namespace {
struct Client
{
	AudioHardwareImplPW hw;
	std::atomic<int> calls{0}, sizes{0};
	std::atomic<bool> inside{false};
	std::function<void()> act;
	bool half = false;
};

struct Stream : AudioHardwareStreamPWOutput
{
	using AudioHardwareStreamPWOutput::AudioHardwareStreamPWOutput;
	darling_pw_stream* pw() const { return m_stream; }
};

OSStatus proc(AudioObjectID, const AudioTimeStamp*, const AudioBufferList*, const AudioTimeStamp*, AudioBufferList* out,
	const AudioTimeStamp*, void* data)
{
	Client& c = *static_cast<Client*>(data);
	const uint32_t bytes = out->mBuffers[0].mDataByteSize;
	assert(bytes == c.hw.bufferFrames() * 8);
	c.sizes |= bytes / 8;
	c.inside = true;
	c.calls++;
	memset(out->mBuffers[0].mData, 0, bytes);
	if (c.half)
		out->mBuffers[0].mDataByteSize = bytes / 2;
	if (c.act)
		c.act();
	c.inside = false;
	return noErr;
}

void slow() { usleep(30000); }

Stream* play(Client& c)
{
	Stream* s = new Stream(&c.hw, proc, &c, false, "music");
	assert(s->valid());
	s->start();
	return s;
}

void running(Client& c, int calls)
{
	const int until = c.calls + calls;
	while (c.calls < until)
		usleep(1000);
}

// Returns in the middle of a callback.
void inCallback(Client& c)
{
	running(c, 3);
	while (!c.inside)
		usleep(200);
}

void silent(Client& c)
{
	const int calls = c.calls;
	usleep(200000);
	assert(!c.inside && c.calls == calls);
}
}

int main(int, char** argv)
{
	const std::string scenario = argv[1];
	Client* c = new Client;
	Stream* s = nullptr;
	if (scenario == "quick")
	{
		// A stream that stops at once leaves the next pump the priority that a stream before it got.
		int nice = 0;
		c->act = [&] { nice = getpriority(PRIO_PROCESS, syscall(SYS_gettid)); };
		s = play(*c);
		running(*c, 50);
		delete s;
		const int control = nice;
		delete play(*c);
		s = play(*c);
		running(*c, 50);
		delete s;
		assert(nice == control);
	}
	else if (scenario == "unlocked")
	{
		std::atomic<int> free{0};
		c->act = [&] {
			std::packaged_task<void()> take([&] { darling_pw_stream_lock(s->pw()); darling_pw_stream_unlock(s->pw()); });
			std::future<void> taken = take.get_future();
			std::thread t(std::move(take));
			assert(taken.wait_for(std::chrono::seconds(2)) == std::future_status::ready);
			t.join();
			free++;
		};
		s = play(*c);
		running(*c, 5);
		assert(free >= 4);
		delete s;
	}
	else if (scenario == "stop" || scenario == "destroy")
	{
		c->act = slow;
		s = play(*c);
		inCallback(*c);
		if (scenario == "stop")
		{
			std::thread([&] { s->stop(); }).join();
			silent(*c);
		}
		delete s;
		silent(*c);
	}
	else if (scenario == "self-stop")
	{
		c->act = [&] { if (c->calls == 5) { s->stop(); slow(); } };
		s = play(*c);
		while (c->calls < 5)
			usleep(1000);
		delete s; // as the reaper thread of the device does
		assert(c->calls == 5);
	}
	else if (scenario == "two-stops")
	{
		c->act = slow;
		s = play(*c);
		inCallback(*c);
		std::thread other([&] { s->stop(); assert(!c->inside); });
		s->stop();
		assert(!c->inside);
		other.join();
		delete s;
	}
	else if (scenario == "cross-stop")
	{
		// Each IOProc stops the other stream while both are inside: neither may wait.
		Client other;
		Stream* second = nullptr;
		std::atomic<int> ready{0}, done{0};
		auto cross = [&](Stream*& target) {
			static thread_local bool crossed;
			if (crossed || !second)
				return;
			crossed = true;
			for (++ready; ready < 2;)
				usleep(100);
			target->stop();
			++done;
		};
		c->act = [&] { cross(second); };
		other.act = [&] { cross(s); };
		s = play(*c);
		second = play(other);
		while (done < 2)
			usleep(1000);
		delete s;
		delete second;
	}
	else if (scenario == "resize")
	{
		c->act = [&] { if (c->calls % 7 == 0) c->hw.frames = c->hw.frames == 128 ? 1024 : 128; };
		s = play(*c);
		running(*c, 200);
		assert(c->sizes == (1024 | 128));
		delete s;
	}
	else if (scenario == "two")
	{
		Client other;
		c->act = slow;
		s = play(*c);
		Stream* kept = play(other);
		inCallback(*c);
		delete s;
		running(other, 20);
		delete kept;
	}
	else if (scenario == "gone")
	{
		std::thread t;
		c->act = [&] {
			if (c->calls == 5)
			{
				t = std::thread([&] { t_disconnect(s->pw()); });
				usleep(300000);
			}
		};
		s = play(*c);
		while (c->calls < 5 || c->inside)
			usleep(1000);
		t.join();
		silent(*c);
		delete s;
	}
	else if (scenario == "short")
	{
		// What the IOProc did not write must not be queued: it would play what the buffer held before.
		c->half = true;
		s = play(*c);
		running(*c, 10);
		assert(t_queued == 1024 * 8 / 2);
		delete s;
	}
	else if (scenario == "locked")
	{
		t_watch = 1;
		s = play(*c);
		running(*c, 10);
		delete s;
		assert(t_unlocked == 0);
	}
	else
		return 2;
	delete c;
	puts("PASS");
	return 0;
}
