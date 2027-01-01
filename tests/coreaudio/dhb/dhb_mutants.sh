# SPDX-License-Identifier: GPL-3.0-only
# Sourced by dhb.sh --mutants. mutant NAME FILE SED-EXPRESSION CHECK-THAT-MUST-FAIL SECTION-TO-RUN
mutant "rate of the provider unchecked" AudioHardwareImplDH.cpp 's/if (rate < 8000 || rate > 384000)/if (false)/' "rate 0: none" link
mutant "retry time ignored" AudioHardwareImplDH.cpp 's/if (Clock::now() < l.nextTry)/if (false)/' "asked once" link
mutant "provider gone is not final" AudioHardwareImplDH.cpp 's/if (rc == DH_E_PROVIDER_GONE)/if (false)/' "gone: not asked again" link
mutant "LIMIT is not retried" AudioHardwareImplDH.cpp 's/if (rc != DH_E_LIMIT || Clock::now() >= end)/if (true)/' "LIMIT then ok" link
mutant "the probe channel stays open" AudioHardwareImplDH.cpp 's/^\t\tapi.close(conn, ch);//' "and its close" link
mutant "dead is told twice" AudioHardwareImplDH.cpp 's/bool first = !l.dead \&\& !l.gone;/bool first = true;/' "dead: the second is not" link
mutant "a new format is dropped" AudioHardwareImplDH.cpp 's/l.fmt = fmt; l.haveFmt = true;/l.haveFmt = true;/' "nominal rate of the provider" props
mutant "offscreen mode not read" AudioHardwareImplDH.cpp 's/l.offscreen = (mode \& DH_MODE_OFFSCREEN) != 0;/l.offscreen = false;/' "offscreen" link
mutant "no retry after no device" AudioHardwareImplDH.cpp 's/l.nextTry = Clock::now() + std::chrono::milliseconds(DHGetTuning().retryMs);/l.nextTry = Clock::time_point::max();/' "after the retry time the device is there" link
mutant "buffer size unchecked" AudioHardwareImplDHProps.cpp 's/if (!bpf || bytes % bpf || bytes \/ bpf < 128 || bytes \/ bpf > 2048)/if (false)/' "buffer size 0" props
mutant "foreign rate accepted" AudioHardwareImplDHProps.cpp 's/\&\& f->mSampleRate == m_asbd.mSampleRate/\&\& true/' "a foreign rate is refused" props
mutant "an input device is offered" AudioHardwareImplDHProps.cpp 's/return reply(ioDataSize, outData, \&none, sizeof(none));/return reply(ioDataSize, outData, \&dev, sizeof(dev));/' "default input: none" props
mutant "no device answers properties" AudioHardwareImplDHProps.cpp 's/if (a->mSelector != kAudioDevicePropertyDeviceIsAlive)/if (false)/' "no device: a property is a bad object" props
mutant "latency ignored" AudioHardwareImplDHProps.cpp 's/const UInt32 frames = h.fmt.latencyFrames;/const UInt32 frames = 0;/' "latency in frames" props
mutant "a stream on the input scope" AudioHardwareImplDHProps.cpp 's/replyArray(ioDataSize, outData, \&stream, out ? 1 : 0, sizeof(stream))/replyArray(ioDataSize, outData, \&stream, 1, sizeof(stream))/' "none on the input scope" props
mutant "mono is refused" AudioHardwareImplDHProps.cpp 's/(f->mChannelsPerFrame == 1 || f->mChannelsPerFrame == 2)/f->mChannelsPerFrame == 2/' "mono accepted" props
mutant "a timeout forgets the frames taken" AudioHardwareStreamDH.cpp 's/written += n; p += n \* bpf; left -= n;/written += n; left -= n;/' "play: every frame in order" streams
mutant "the time stamps leave out the silence" AudioHardwareStreamDH.cpp 's/dhclk_next_sample(&c, written, &next)/(next = int64_t(written), 0)/' "offscreen: after silence" streams
mutant "a not started clock starts at boot" DHClock.h 's/c->ticks = now;/c->ticks = 0;/' "play: the clock is not started" streams
mutant "the ring ignores the period" AudioHardwareImplDHIO.cpp 's/std::max(2 \* block, 2 \* period + block)/2 * block/' "ring for block 128, period 4096: granted" streams
mutant "the rate of an open is not compared" AudioHardwareImplDHIO.cpp 's/if (d.rate_hz != rate)/if (false)/' "rate change: this start fails" streams
mutant "no second open for a bigger period" AudioHardwareImplDHIO.cpp 's/if (d.period_frames != h.fmt.period \&\& d.ring_frames < ringFor(block, d.period_frames))/if (false)/' "new period: opened twice" streams
mutant "a provider that over-counts is believed" AudioHardwareStreamDH.cpp 's/if (n > left) {/if (false) {/' "write reports more than it was given: the client is told" streams
mutant "a failed stream is not announced" AudioHardwareImplDHIO.cpp 's/notifyPropertyChanged(kAudioDevicePropertyIOStoppedAbnormally);//' "write INVAL: the client is told" streams
mutant "the channel of a bad open stays open" AudioHardwareImplDHIO.cpp 's/auto fail = \[\&\](OSStatus status) { DHGetApi().close(h.conn, ch); return done(status); };/auto fail = [\&](OSStatus status) { return done(status); };/' "rate 1e6 at start: its channel is closed" streams
mutant "the rate of a running channel is not watched" AudioHardwareStreamDH.cpp 's/if (raw.rate_hz != m_p.rate) {/if (false) {/' "rate of a running channel changes: it ends" streams
mutant "no check after a disconnect" AudioHardwareImplDHIO.cpp 's/if (DHEnsure(&h) == kDHReady)/if (false)/' "cut and no device: told" deaths
mutant "too many channels is a dead device" AudioHardwareImplDHIO.cpp 's/rc != DH_E_LIMIT \&\& rc != DH_E_TIMEOUT/true/' "cut and LIMIT: the device is not dead" deaths
mutant "a stall is not detected" AudioHardwareStreamDH.cpp 's/!m_p.offscreen \&\& armed \&\&/!m_p.offscreen \&\& !armed \&\& armed \&\&/' "stall: the stream ends" deaths
mutant "a slow start is a stall" AudioHardwareStreamDH.cpp 's/bool armed = false;/bool armed = true;/' "slow start: still running after five stall times" deaths
mutant "an offscreen stream stalls" AudioHardwareStreamDH.cpp 's/!m_p.offscreen \&\& armed/armed/' "offscreen: no stall" deaths
mutant "a forked child calls the provider" AudioHardwareImplDHIO.cpp 's/if (DHForked())/if (false)/' "fork while playing: the child's start, stop, property and destroy answer and call nothing" races
mutant "a stopped device has a time" AudioHardwareImplDHIO.cpp 's/return kAudioHardwareNotRunningError;/return noErr;/' "not running: no current time" times
mutant "the time is known before the first callback" AudioHardwareStreamDH.cpp 's/if (started == 0) publish/if (started >= 0) publish/' "before the first device callback: no current time" times
mutant "an offscreen time is extrapolated" AudioHardwareImplDHIO.cpp 's/const uint64_t n = now ? now : c.ticks;/const uint64_t n = now ? now : mach_absolute_time();/' "offscreen: real time passes, the time does not" times
mutant "a later stream has no offset to the line" AudioHardwareImplDHIO.cpp 's/return int64_t(std::llround(cur)) - ownNowSample;/return 0;/' "change of track: B's inNow is on the line (within a period)" times
mutant "a start time is not rounded" AudioHardwareImplDHIO.cpp 's/(s + p - 1) \/ p \* p/s/' "nearest: ahead: the next block at or after it" times
mutant "an input start is accepted" AudioHardwareImplDHIO.cpp 's/if (flags \& kDHStartTimeIsInput)/if (false)/' "nearest: an input start is refused" times
mutant "the device always runs" AudioHardwareImplDHProps.cpp 's/running() ? 1 : 0/1/' "not running: DeviceIsRunning 0" times
mutant "a lock is held across the IOProc" AudioHardwareStreamDH.cpp 's/^\(\t*\)memset(buf.data(), 0, blockBytes);/\1std::lock_guard<std::mutex> hold(m_tmu); memset(buf.data(), 0, blockBytes);/' "hang" races
mutant "a lock is held across a notification" AudioHardwareImplDHIO.cpp 's/^\(\t*\)notifyPropertyChanged(kAudioDevicePropertyIOStoppedAbnormally);/\1{ std::lock_guard<std::mutex> hold(m_mu); notifyPropertyChanged(kAudioDevicePropertyIOStoppedAbnormally); }/' "hang" races
mutant "a stop from an IOProc joins at once" AudioHardwareImplDHIO.cpp 's/if (s->onOwnThread() || io)/if (false)/' "@hang" races
mutant "a stop does not cancel an open" AudioHardwareImplDHIO.cpp 's/it->second.cancel = true;/;/' "destroy during the open of a start: no IOProc call, ever" life
mutant "a start ignores the cancel" AudioHardwareImplDHIO.cpp 's/if (slot.cancel ||/if (false ||/' "destroy during the open of a start: no IOProc call, ever" life
mutant "a destroy does not fence the starts" AudioHardwareImplDHIO.cpp 's/{ std::lock_guard<std::mutex> g(m_mu); m_dying.insert(id); }//' "a start between the stop and the end of a destroy of the same ID is refused" life
mutant "an end takes any running stream" AudioHardwareImplDHIO.cpp 's/r.second.s->params().seq == seq/(r.second.s->params().seq == seq || true)/' "an old end comes while a new stream of the same ID runs: it keeps running" life
mutant "no call gate" AudioHardwareStreamDH.cpp 's/if (m_stop) break; \/\/ the flag, under the gate/;/' "stop of another stream from an IOProc: no call begins after it returned" life
mutant "a failed thread closes the channel twice" AudioHardwareImplDHIO.cpp 's/stream->requestStop(); \/\/ closes the channel, once: the destructor finds it closed/DHGetApi().close(h.conn, ch);/' "no thread for the stream: its channel is closed once" life
mutant "the stamps of a later stream have no offset" AudioHardwareStreamDH.cpp 's/const int64_t off = offset();/const int64_t off = 0;/' "two streams: the second stream's inNow is on the device's line" times
mutant "a reading across a restart is kept" AudioHardwareImplDHIO.cpp 's/if (epoch != m_epoch)/if (epoch != m_epoch \&\& false)/' "a reading across a stop and a start is not kept" times
mutant "a start time is the request only" AudioHardwareImplDHIO.cpp 's/uint64_t(std::max(0.0, t.mSampleTime)), uint64_t(std::max(0.0, now.mSampleTime))/uint64_t(std::max(0.0, t.mSampleTime)), uint64_t(0)/' "nearest: a request in the past gives the next block from now, not the request" times
mutant "the generation is not counted" AudioHardwareImplDH.cpp 's/l.gen++;/;/' "a new rate is a new generation" link
mutant "a new rate is not announced" AudioHardwareImplDHProps.cpp 's/^\tif (changed)$/\tif (false)/' "property read after a return at another rate: the rate was announced by then" devices
mutant "a return is not announced" AudioHardwareImplDHProps.cpp 's/if (DHTakeReturn())/if (false)/' "property read after a return at another rate: the return was announced by then" devices
mutant "a start does not adopt the rate first" AudioHardwareImplDHIO.cpp 's/^\tsyncFormat(h); \/\/ a new rate/\t\/\/ a new rate/' "start after a return at another rate: the start works" devices
mutant "the latency after a rate change is not asked again" AudioHardwareImplDHIO.cpp 's/DHStale(); \/\/ ask the device again/; \/\/ ask the device again/' "rate change: the latency is the device's at the new rate, without the target" devices
mutant "a missing device has every property" AudioHardwareImplDHProps.cpp 's/return a->mSelector == kAudioDevicePropertyDeviceIsAlive;/return true;/' "no device: no latency property" devices
mutant "no device from get_device is a device" AudioHardwareImplDH.cpp 's/if (!(i.flags \& DHA_DEVICE_PRESENT))/if (false)/' "get_device: no device (DH_OK, flags 0) is no device" devices
mutant "get_device is not used" AudioHardwareImplDH.cpp 's/^\tif (api.get_device)$/\tif (false)/' "get_device: asked once, no channel opened" devices
mutant "the rate of the second open is not compared" AudioHardwareImplDHIO.cpp 's/^\t\tif (d.rate_hz != rate)$/\t\tif (false)/' "new period and a new rate at the second open: the start fails" streams
mutant "inNow may go back" AudioHardwareStreamDH.cpp 's/tNowS = dhclk_mono_s(\&nowSampleLast, tNowS);/;/' "jittering snapshots: inNow never goes back" times
mutant "the output host time may go back" AudioHardwareStreamDH.cpp 's/hostNext = dhclk_mono(\&hostLast, hostNext);/;/' "jittering snapshots: the output host time never goes back" times
mutant "a restart keeps the old line" AudioHardwareImplDHIO.cpp 's/m_lastSample = INT64_MIN;/;/' "the restarted device has its own time, not the old line" times
mutant "translate leaves out the offset (sample to host)" AudioHardwareImplDHIO.cpp 's/int64_t(in->mSampleTime) - off/int64_t(in->mSampleTime)/' "translate with an offset: the sample of now is about the host time of now" times
mutant "translate leaves out the offset (host to sample)" AudioHardwareImplDHIO.cpp 's/out->mSampleTime = Float64(s + off);/out->mSampleTime = Float64(s);/' "translate with an offset: the host time of now is about the sample of now" times
mutant "a stop waits for the ID, not for its slot" AudioHardwareImplDHIO.cpp 's/if (i == m_slots.end() || i->second.gen != gen)$/if (i == m_slots.end())/' "second stop: each stop returned with the join it waited for, not with the life of the next stream" life
mutant "a child's stop has no guard" AudioHardwareImplDHIO.cpp 's/if (DHForked()) return kAudioHardwareNotRunningError; \/\/ fork guard stop/if (false) return kAudioHardwareNotRunningError; \/\/ fork guard stop/' "fork during a start: the child's stop, start and destroy return at once" races
mutant "setBufferSize reads unlocked" AudioHardwareImplDHProps.cpp 's/std::lock_guard<std::recursive_mutex> g(m_bsMu); \/\/ the format is read under it too: syncFormat writes it//' "setBufferSize reads the format under the lock" devices
mutant "a probe that fails is not a loss" AudioHardwareImplDH.cpp 's/announce = DHMarkLost(rc, true);/announce = false;/' "lost in the question after a rate change: the loss was announced, once" devices
mutant "a device never seen is lost" AudioHardwareImplDH.cpp 's/announce = DHMarkLost(rc, true);/announce = DHMarkLost(rc, false);/' "never there: nothing was announced" devices
mutant "a start that throws leaves its slot" AudioHardwareImplDHIO.cpp 's/if (it != m_slots.end() \&\& it->second.gen == job->gen \&\& it->second.st == kStarting)$/if (false)/' "bad_alloc in a start: the ID starts afterwards" life
mutant "a job that found no thread runs on the IOProc's thread" AudioHardwareImplDH.cpp 's/if (AudioHardwareStreamDH::inIOThread()) \/\/ defer guard/if (false)/' "no thread for the end of a stream from its IOProc: no terminate, everything ends" life
mutant "a start has no budget" AudioHardwareImplDHIO.cpp 's/DHGetTuning().startBudgetMs), \[\&\] { return job->done; }/100000), [\&] { return job->done; }/' "silent provider: the start fails within the budget" life
mutant "an abandoned start is not cancelled" AudioHardwareImplDHIO.cpp 's/it->second.cancel = true; \/\/ the open that hangs finishes/; \/\/ the open that hangs finishes/' "silent provider: after its answer nothing plays and no channel stays open" life

mutant "a stop waits for the close" AudioHardwareStreamDH.cpp 's/DHCloseBounded(m_p.conn, m_p.ch);/DHGetApi().close(m_p.conn, m_p.ch);/' "hang 1: stop returns while the provider holds the close" life
mutant "a start that gave up may still play" AudioHardwareImplDHIO.cpp 's/ || !job->state.compare_exchange_strong(undecided, 3))/)/' "hang 2: a start that failed never plays" life
mutant "a read has no last value" AudioHardwareImplDHProps.cpp 's/if (DHEnsure(\&h) != kDHReady \&\& !DHLastKnown(\&h))/if (DHEnsure(\&h) != kDHReady)/' "hang 3: a read of a device that does not answer gives the last value" life
mutant "a stream after a gap is put on the walking line" AudioHardwareImplDHIO.cpp 's/if (haveOlder \&\& m_lineReal)/if (false \&\& haveOlder \&\& m_lineReal)/' "after a gap of 300 ms a later stream is on the time of the older one (within 3 ms)" times
mutant "a negative time is no start time" AudioHardwareImplDHIO.cpp 's/if (!(t.mFlags \& kAudioTimeStampSampleTimeValid))$/if (!(t.mFlags \& kAudioTimeStampSampleTimeValid) || t.mSampleTime < 0)/' "stamps 30 ms ahead: the nearest start time is there right after the first clock" times

mutant "the time may go back" AudioHardwareImplDHIO.cpp 's/s = dhclk_mono_s(\&m_lastSample, s);/s += 0;/' "offscreen: the time does not go back when the stream that was read further stops" times
mutant "the line jumps to the clock" AudioHardwareImplDHIO.cpp 's/const double step = std::max(-0.1 \* elapsed, std::min(0.1 \* elapsed, raw - cur));/const double step = raw - cur;/' "a clock that jitters by 5 ms: the line never moves faster than 1.1 of the host time" times
mutant "a late clock stops the line" AudioHardwareImplDHIO.cpp 's/\*sample = m_line + (n > m_lineHost ? double(n - m_lineHost) \* m_lineRate : 0);/*sample = m_line;/' "change of track, the new clock held: the time goes on at the host's rate" times

mutant "a child's start has no pid before the connect" AudioHardwareImplDH.cpp '/l.atomPid = getpid(); \/\/ before the connect/d' "fork during the first connect: the child's start, stop and state return at once" races
mutant "a deferred job waits for start and stop only" AudioHardwareImplDHIO.cpp '/DHRunDeferred(); \/\/ a job that found no thread/d' "a later call that is no IOProc runs it" life
mutant "an entry has no child guard" AudioHardwareImplDHIO.cpp '/^	DH_CHILD_GUARD(false);$/d' "@forkguard" races
mutant "stop waits for a start that gave up" AudioHardwareImplDHIO.cpp 's/if (!io \&\& !it->second.left)/if (!io)/' "stop and destroy do not wait for a start that gave up" life
mutant "the deferred list is destroyed at exit" AudioHardwareImplDH.cpp 's/&g_deferMu = \*new std::mutex/ g_deferMu/' "@forkguard" races
mutant "a waiting stop is not released by a start that gave up" AudioHardwareImplDHIO.cpp 's/ || i->second.left; });/; });/' "a stop that already waits is released when the start gives up" life
mutant "a test hook is in the product" AudioHardwareImplDHIO.cpp 's/^#ifdef DH_TEST_HOOKS$/#if 1/' "@product" races
mutant "the channel of the second open stays the job's after its close" AudioHardwareImplDHIO.cpp '/Open again, once/,/job->ch = 0;/{/job->ch = 0;/d;}' "a throw at the second open: the first channel was closed once" streams
mutant "the channel of a rate change stays the job's after its close" AudioHardwareImplDHIO.cpp '/The default device changed since the probe/,/job->ch = 0;/{/job->ch = 0;/d;}' "a throw after a rate change: the first channel was closed once" streams
mutant "a huge sample time of the guest is converted" AudioHardwareImplDHIO.cpp 's/if (sv \&\& !(in->mSampleTime > -9e18 \&\& in->mSampleTime < 9e18))/if (false)/' "offscreen: NaN, infinity and huge sample times are refused" times
mutant "a rate change of a running channel is not told" AudioHardwareImplDHIO.cpp 's/else if (end == kDHEndAbnormal)/else if (false)/' "rate of a running channel changes: the new rate is told at once" streams
