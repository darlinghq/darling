// Copyright (C) 2026 Darling developers
// HAL output while playing with an IO size of 1024 frames, then after the device is set to mono, then with 256 and
// 1024 frames again, and a click a second on a faint constant level. hal_latency.sh runs it and checks the server's
// quantum, when the clicks arrive and that the sound goes on when the size grows again.
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <sys/time.h>
#include <unistd.h>
static double rate;
static double clicks[48];
static volatile unsigned nclicks;
static unsigned long long frames, next_click;
static double wall(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec + t.tv_usec / 1e6; }
static OSStatus proc(AudioObjectID dev, const AudioTimeStamp *now, const AudioBufferList *in, const AudioTimeStamp *inT, AudioBufferList *out, const AudioTimeStamp *outT, void *ctx)
{
    AudioBuffer *b = &out->mBuffers[0];
    UInt32 n = b->mDataByteSize / (sizeof(float) * b->mNumberChannels);
    // Not silence, so that a hole in the recording shows; far below the level that counts as a click.
    float *level = b->mData;
    for (UInt32 i = 0; i < n * b->mNumberChannels; i++) level[i] = 0.02f;
    if (frames >= next_click && nclicks < 48) {
        float *d = b->mData;
        for (UInt32 i = 0; i < (n < 48 ? n : 48) * b->mNumberChannels; i++) d[i] = 0.5f;
        clicks[nclicks] = wall();
        nclicks++;
        next_click += (unsigned long long) rate;
    }
    frames += n;
    return noErr;
}
int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    AudioObjectPropertyAddress a = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    AudioObjectID dev = 0; UInt32 sz = sizeof(dev);
    OSStatus st = AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &sz, &dev);
    AudioObjectPropertyAddress ra = { kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    sz = sizeof(rate);
    if (!st) st = AudioObjectGetPropertyData(dev, &ra, 0, NULL, &sz, &rate);
    AudioDeviceIOProcID id;
    next_click = (unsigned long long) rate / 2;
    if (st || AudioDeviceCreateIOProcID(dev, proc, NULL, &id) || AudioDeviceStart(dev, id)) { printf("FAILED\n"); return 1; }
    AudioObjectPropertyAddress ba = { kAudioDevicePropertyBufferFrameSize, kAudioDevicePropertyScopeOutput, kAudioObjectPropertyElementMaster };
    AudioObjectPropertyAddress fa = { kAudioDevicePropertyStreamFormat, kAudioDevicePropertyScopeOutput, kAudioObjectPropertyElementMaster };
    const UInt32 sizes[] = { 1024, 1024, 256, 1024 };
    int bad = 0;
    for (int phase = 0; phase < 4; phase++) {
        UInt32 size = sizes[phase];
        if (phase == 1) {
            // Another channel count leaves the size in frames alone, and the stream that plays keeps its quantum.
            AudioStreamBasicDescription f;
            sz = sizeof(f);
            st = AudioObjectGetPropertyData(dev, &fa, 0, NULL, &sz, &f);
            f.mChannelsPerFrame = 1;
            f.mBytesPerFrame = f.mBytesPerPacket = sizeof(float);
            if (!st) st = AudioObjectSetPropertyData(dev, &fa, 0, NULL, sizeof(f), &f);
            UInt32 kept = 0; sz = sizeof(kept);
            if (!st) st = AudioObjectGetPropertyData(dev, &ba, 0, NULL, &sz, &kept);
            printf("mono: %u frames\n", (unsigned) kept);
            if (kept != 1024) bad = 1;
        }
        // The first phase is the device as it is: no size set.
        if (phase) st = AudioObjectSetPropertyData(dev, &ba, 0, NULL, sizeof(size), &size);
        size = 0; sz = sizeof(size);
        if (!st) st = AudioObjectGetPropertyData(dev, &ba, 0, NULL, &sz, &size);
        if (st || size != sizes[phase]) bad = 1;
        printf("PHASE %d %u %.6f\n", phase, (unsigned) size, wall());
        sleep(7);
    }
    printf("END %.6f\n", wall());
    AudioDeviceStop(dev, id);
    AudioDeviceDestroyIOProcID(dev, id);
    for (unsigned i = 0; i < nclicks; i++) printf("CLICK %.6f\n", clicks[i]);
    printf("%s\n", bad ? "FAILED" : "PASS");
    return bad;
}
