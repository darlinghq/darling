// SPDX-License-Identifier: GPL-3.0-only
// One running IOProc: a dh_audio channel and the thread that feeds it. The thread reads the clock, calls the IOProc for one block and
// writes the block; the blocking write is the pacing. No lock is held while the IOProc runs or while a notification is sent.
#pragma once
#include <atomic>
#include <mutex>
#include <thread>
#include "AudioHardwareImplDH.h"
#include "../AudioHardwareStream.h"

enum DHEnd { kDHEndStopped, kDHEndAbnormal, kDHEndDisconnected, kDHEndGone, kDHEndStalled };

struct DHStreamParams
{
	AudioDeviceIOProcID id;
	AudioDeviceIOProc proc;
	void *clientData;
	uint32_t conn, ch, rate, channels, block, ringFrames, latencyUs;
	bool offscreen;
	uint64_t seq; // start order among the streams of the device
};

class AudioHardwareStreamDH : public AudioHardwareStream
{
public:
	AudioHardwareStreamDH(AudioHardwareImplDH *dev, const DHStreamParams &p);
	~AudioHardwareStreamDH() override;
	void begin();               // starts the thread; may throw std::system_error
	void stop() override;       // ends the stream and waits for the thread: never from the thread itself
	void requestStop();         // the flag, and the channel closed: a blocked write returns
	void join();                // never from the thread itself
	bool onOwnThread() const { return std::this_thread::get_id() == m_tid; }
	static bool inIOThread();   // the caller is the thread of some stream
	const DHStreamParams &params() const { return m_p; }
	bool clock(dhclk_t *c, int64_t *off) const; // the last snapshot of the provider and the sample offset of this stream; false before the first
private:
	void run();
	void publish(const dhclk_t &c);
	void fixOffset(uint64_t now, int64_t ownSample);
	int64_t offset();
	bool closeChannel();
	AudioHardwareImplDH *m_dev;
	DHStreamParams m_p;
	std::atomic<bool> m_stop{false}, m_closed{false};
	std::mutex m_callMu; // held for the length of one IOProc call, and while the stop flag is read before it
	std::thread m_thread;
	std::thread::id m_tid;
	mutable std::mutex m_tmu; // the three below; no call is made with it held
	dhclk_t m_clk = {};
	int64_t m_off = 0;
	bool m_clkOk = false, m_offSet = false;
};
