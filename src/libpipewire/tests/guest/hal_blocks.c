// Copyright (C) 2026 Darling developers
// HAL output with a 441-frame block on the default output device: the IOProc is called with exactly
// that many frames every time, at the real-time rate, and the output sample time advances by one
// block per call, and the output host time never goes back. See README.md for the server quantum.
#include <CoreAudio/CoreAudio.h>
#include <CoreAudio/HostTime.h>
#include <stdio.h>
#include <unistd.h>
#define BLOCK 441
static volatile unsigned long long frames, first_host, last_host;
static volatile unsigned calls, wrong_size, wrong_time, backwards;
static double next_sample;
static UInt64 last_output_host;
static OSStatus proc(AudioObjectID dev, const AudioTimeStamp *now, const AudioBufferList *in, const AudioTimeStamp *inT, AudioBufferList *out, const AudioTimeStamp *outT, void *ctx)
{
    const AudioBuffer *b = &out->mBuffers[0];
    UInt32 n = b->mDataByteSize / (sizeof(float) * b->mNumberChannels);
    if (n != BLOCK) wrong_size++;
    if (calls && outT->mSampleTime != next_sample) wrong_time++;
    next_sample = outT->mSampleTime + n;
    if (outT->mHostTime < last_output_host) backwards++;
    last_output_host = outT->mHostTime;
    // The first second is left out: the server fills its queue then.
    UInt64 host = AudioGetCurrentHostTime();
    static UInt64 start;
    if (!start) start = host;
    if (AudioConvertHostTimeToNanos(host - start) >= 1000000000ull) {
        if (!first_host) first_host = host; else { frames += n; last_host = host; }
    }
    calls++;
    return noErr;   /* the buffer is already silent */
}
int main(void)
{
    AudioObjectPropertyAddress a = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    AudioObjectID dev = 0; UInt32 sz = sizeof(dev);
    OSStatus st = AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &sz, &dev);
    Float64 rate = 0; sz = sizeof(rate);
    AudioObjectPropertyAddress ra = { kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    if (!st) st = AudioObjectGetPropertyData(dev, &ra, 0, NULL, &sz, &rate);
    UInt32 block = BLOCK;
    AudioObjectPropertyAddress ba = { kAudioDevicePropertyBufferFrameSize, kAudioDevicePropertyScopeOutput, kAudioObjectPropertyElementMaster };
    if (!st) st = AudioObjectSetPropertyData(dev, &ba, 0, NULL, sizeof(block), &block);
    block = 0; sz = sizeof(block);
    if (!st) st = AudioObjectGetPropertyData(dev, &ba, 0, NULL, &sz, &block);
    printf("device %u rate %g block %u status %d\n", (unsigned) dev, rate, (unsigned) block, (int) st);
    AudioDeviceIOProcID id;
    if (st || block != BLOCK || AudioDeviceCreateIOProcID(dev, proc, NULL, &id) || AudioDeviceStart(dev, id)) { printf("FAILED\n"); return 1; }
    sleep(6);
    AudioDeviceStop(dev, id);
    AudioDeviceDestroyIOProcID(dev, id);
    double seconds = AudioConvertHostTimeToNanos(last_host - first_host) / 1e9;
    double measured = seconds > 0 ? frames / seconds : 0;
    printf("calls %u, %.0f frames/s, %u of another size, %u sample time jumps, %u host time steps back\n", calls, measured, wrong_size, wrong_time, backwards);
    int ok = seconds > 4 && measured > 0.97 * rate && measured < 1.03 * rate && !wrong_size && !wrong_time && !backwards;
    printf("%s\n", ok ? "PASS" : "FAILED");
    return !ok;
}
