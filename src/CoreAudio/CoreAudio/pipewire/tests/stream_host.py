#!/usr/bin/env python3
# Builds stream_host.cpp with AddressSanitizer against the real stream class and pipe_client.c, with stand-ins for the
# few CoreAudio types they use, and runs its scenarios on the PipeWire server of the environment
# (session.sh start <dir> native). usage: stream_host.py <empty build dir>
import os, shutil, subprocess, sys
from pathlib import Path

PW = Path(__file__).resolve().parent.parent
SRC = PW.parents[2]
STUBS = {
    'include/CoreAudio/CoreAudioTypes.h': '''#pragma once
#include <cstdint>
#include <cstring>
typedef uint32_t UInt32, AudioObjectID, AudioTimeStampFlags; typedef int32_t OSStatus; typedef uint64_t UInt64;
enum { noErr = 0, kAudioObjectUnknown = 0, kAudioObjectSystemObject = 1, kAudioTimeStampSampleTimeValid = 1,
	kAudioTimeStampHostTimeValid = 2, kAudioTimeStampRateScalarValid = 4 };
struct AudioTimeStamp { double mSampleTime; uint64_t mHostTime; double mRateScalar; uint32_t mFlags; };
struct AudioBuffer { UInt32 mNumberChannels, mDataByteSize; void* mData; };
struct AudioBufferList { UInt32 mNumberBuffers; AudioBuffer mBuffers[1]; };
struct AudioStreamBasicDescription { double mSampleRate; UInt32 mBytesPerFrame, mChannelsPerFrame; };
typedef OSStatus (*AudioDeviceIOProc)(AudioObjectID, const AudioTimeStamp*, const AudioBufferList*,
	const AudioTimeStamp*, AudioBufferList*, const AudioTimeStamp*, void*);
''',
    'include/CoreAudio/AudioHardware.h': '#include <CoreAudio/CoreAudioTypes.h>\n',
    'include/CoreAudio/HostTime.h': '''#include <time.h>
inline uint64_t AudioGetCurrentHostTime() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ull + t.tv_nsec; }
inline uint64_t AudioConvertNanosToHostTime(uint64_t n) { return n; }
inline uint64_t AudioConvertHostTimeToNanos(uint64_t n) { return n; }
''',
    'pipewire/AudioHardwareImplPW.h': '''#pragma once
#include <CoreAudio/CoreAudioTypes.h>
#include <atomic>
#include <functional>
class AudioHardwareImpl {
public:
	std::atomic<uint32_t> frames{1024};
	AudioObjectID id() const { return 2; }
	uint32_t bufferFrames() const { return frames; }
};
class AudioHardwareImplPW : public AudioHardwareImpl {
public:
	AudioStreamBasicDescription asbd() const { return { 48000, 8, 2 }; }
	uint32_t nodeId() const { return 0; }
	void setLatencyFrames(uint32_t) {}
	void advanceSampleClock(uint64_t) {}
};
''',
    'pipewire/PWConfig.h': '''#pragma once
#include <pipe_client.h>
#include <CoreAudio/CoreAudioTypes.h>
static const uint32_t kPWStockFrames = 1024;
inline uint32_t PWFramesForBytes(size_t bytes, uint32_t frame) { return frame ? bytes / frame : 0; }
inline bool PWStreamConfigForASBD(const AudioStreamBasicDescription& f, bool capture, uint32_t, const char*,
	darling_pw_stream_config* c) {
	*c = {}; c->media = DARLING_PW_MEDIA_AUDIO; c->name = "stream-host"; c->rate = f.mSampleRate;
	c->channels = f.mChannelsPerFrame; c->capture = capture; return true;
}
''',
}


def build(out):
    for name, text in STUBS.items():
        (out / name).parent.mkdir(parents=True, exist_ok=True)
        (out / name).write_text(text)
    # The stubs stand where the real headers of these names would be found.
    for f in ('AudioHardwareStream.h', 'AudioInputBlocks.h'):
        shutil.copy(PW.parent / f, out / f)
    for f in PW.glob('*'):
        if f.name.startswith(('AudioHardwareStreamPW', 'PWOutputBlocks')):
            shutil.copy(f, out / 'pipewire' / f.name)
    (out / 'base.cpp').write_text('#include "AudioHardwareStream.h"\n#include "AudioHardwareImplPW.h"\n'
        'AudioHardwareStream::AudioHardwareStream(AudioHardwareImpl* hw, bool) : m_hw(hw) {}\n'
        'AudioHardwareStream::~AudioHardwareStream() {}\n')
    lib = SRC / 'libpipewire'
    # The calls that need the loop lock are watched: another thread must not get it while one of them runs.
    (out / 'client.c').write_text('#include <pipe_client.h>\n'
        '#define darling_pw_stream_lend real_lend\n#define darling_pw_stream_lent_queue real_lent_queue\n'
        f'#include "{lib}/pipe_client.c"\n'
        '''#undef darling_pw_stream_lend
#undef darling_pw_stream_lent_queue
int t_unlocked, t_queued, t_watch;
static void* take(void* s) { darling_pw_stream_lock(s); darling_pw_stream_unlock(s); return NULL; }
static void locked(struct darling_pw_stream* s) {
	static int watched; pthread_t t; struct timespec end;
	/* Only where asked: a call under the lock leaves its thread waiting, which must not outlive the stream. */
	if (!t_watch || __atomic_add_fetch(&watched, 1, __ATOMIC_RELAXED) > 8) return;
	pthread_create(&t, NULL, take, s); clock_gettime(CLOCK_REALTIME, &end); end.tv_nsec += 50000000;
	end.tv_sec += end.tv_nsec / 1000000000; end.tv_nsec %= 1000000000;
	if (pthread_timedjoin_np(t, NULL, &end)) pthread_detach(t); else t_unlocked++;
}
int darling_pw_stream_lend(struct darling_pw_stream* s, struct darling_pw_lent_buffer* b) { locked(s); return real_lend(s, b); }
int darling_pw_stream_lent_queue(struct darling_pw_stream* s, const void* d, uint32_t n) { locked(s); t_queued = n; return real_lent_queue(s, d, n); }
'''
        'void t_disconnect(struct darling_pw_stream* s) { pw_thread_loop_lock(s->loop); pw_stream_disconnect(s->stream);'
        ' pw_thread_loop_unlock(s->loop); }\n')
    pw = subprocess.check_output(['pkg-config', '--cflags', '--libs', 'libpipewire-0.3'], text=True).split()
    flags = ['-g', '-O1', '-w', '-D_GNU_SOURCE', '-fsanitize=address', f'-I{lib}/include', f'-I{lib}']
    objects = []
    for c in (out / 'client.c', lib / 'pipe_volume.c', lib / 'pipe_audio_info.c'):
        objects.append(str(out / (c.stem + '.o')))
        subprocess.run(['clang', *flags, *pw[:-1], '-c', c, '-o', objects[-1]], check=True)
    sources = [*(out / 'pipewire').glob('*.cpp'), out / 'base.cpp', Path(__file__).with_name('stream_host.cpp')]
    subprocess.run(['clang++', '-std=c++17', *flags, f'-I{out}/include', f'-I{out}', f'-I{out}/pipewire',
        *sources, *objects, *pw, '-ldl', '-lpthread', '-o', out / 'stream_host'], check=True)


out = Path(sys.argv[1]).resolve()
build(out)
failed = 0
# 'quick' goes first: rtkit counts a user's requests over 20 s, which the later scenarios use up.
for scenario in ('quick', 'unlocked', 'stop', 'destroy', 'self-stop', 'resize', 'two', 'gone', 'short', 'locked', 'two-stops', 'cross-stop'):
    if scenario == 'quick' and subprocess.run(['busctl', '--system', 'get-property', 'org.freedesktop.RealtimeKit1',
            '/org/freedesktop/RealtimeKit1', 'org.freedesktop.RealtimeKit1', 'MinNiceLevel'], capture_output=True).returncode:
        print(f'{scenario:10} skipped (no rtkit)')
        continue
    try:
        p = subprocess.run([out / 'stream_host', scenario], capture_output=True, text=True, timeout=20,
            env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
        ok = p.returncode == 0 and 'PASS' in p.stdout and not (scenario == 'quick' and 'priority for audio' in p.stderr)
        result = 'PASS' if ok else f'FAIL rc {p.returncode} ' + \
            next((l for l in p.stderr.splitlines() if 'ERROR' in l or 'ssert' in l), '')[:150]
    except subprocess.TimeoutExpired:
        result = 'FAIL hung'
    failed += result != 'PASS'
    print(f'{scenario:10} {result}')
sys.exit(1 if failed else 0)
