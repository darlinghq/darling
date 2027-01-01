// Copyright (C) 2026 Darling developers
//
// HAL and AudioUnit calls from inside a running IOProc or render callback, and AudioDeviceStop from another thread
// while the IOProc runs. Each step has five seconds: a step that hangs is reported and ends the program.
#include <AudioUnit/AudioUnit.h>
#include <CoreAudio/CoreAudio.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static AudioObjectID dev;
static AudioDeviceIOProcID proc_id;
static AudioUnit unit;
static volatile int calls, mode, bad;
static const char *step;

static AudioObjectPropertyAddress address(AudioObjectPropertySelector s)
{
    AudioObjectPropertyAddress a = { s, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    return a;
}
static OSStatus property(AudioObjectPropertySelector s, UInt32 *value, int set)
{
    AudioObjectPropertyAddress a = address(s);
    UInt32 size = sizeof(*value);
    return set ? AudioObjectSetPropertyData(dev, &a, 0, NULL, size, value) : AudioObjectGetPropertyData(dev, &a, 0, NULL, &size, value);
}
static OSStatus listener(AudioObjectID o, UInt32 n, const AudioObjectPropertyAddress *a, void *ctx) { return noErr; }

static void act(void)
{
    UInt32 v = 0;
    AudioObjectPropertyAddress a = address(kAudioDevicePropertyBufferFrameSize);
    calls++;
    if (mode == 0) {
        if (property(kAudioDevicePropertyBufferFrameSize, &v, 0)) bad = 1;
        v = v == 256 ? 1024 : 256;
        if (calls % 5 == 0 && property(kAudioDevicePropertyBufferFrameSize, &v, 1)) bad = 1;
        if (property(kAudioDevicePropertyDeviceIsRunningSomewhere, &v, 0)) bad = 1;
        if (AudioObjectAddPropertyListener(dev, &a, listener, NULL) || AudioObjectRemovePropertyListener(dev, &a, listener, NULL)) bad = 1;
    } else if (mode == 1 && calls == 5) {
        if (AudioDeviceStop(dev, proc_id)) bad = 1;
    } else if (mode == 2) {
        usleep(20000);
        property(kAudioDevicePropertyDeviceIsRunningSomewhere, &v, 0);
    } else if (mode == 3 && calls == 5) {
        if (AudioOutputUnitStop(unit)) bad = 1;
    }
}
static OSStatus io(AudioObjectID d, const AudioTimeStamp *now, const AudioBufferList *in, const AudioTimeStamp *it,
    AudioBufferList *out, const AudioTimeStamp *ot, void *ctx)
{
    memset(out->mBuffers[0].mData, 0, out->mBuffers[0].mDataByteSize);
    act();
    return noErr;
}
static OSStatus render(void *ctx, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *ts, UInt32 bus, UInt32 frames, AudioBufferList *data)
{
    memset(data->mBuffers[0].mData, 0, data->mBuffers[0].mDataByteSize);
    act();
    return noErr;
}
static void hung(int sig)
{
    printf("HUNG %s\n", step);
    _exit(1);
}
static void begin(const char *name, int m)
{
    step = name; mode = m; calls = 0; bad = 0;
    alarm(5);
}
static void end(int ok)
{
    alarm(0);
    printf("%s %s (%d calls)\n", ok && !bad ? "PASS" : "FAIL", step, calls);
}
static int quiet(void)
{
    int n = calls;
    usleep(300000);
    return n == calls;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    signal(SIGALRM, hung);
    AudioObjectPropertyAddress a = address(kAudioHardwarePropertyDefaultOutputDevice);
    UInt32 size = sizeof(dev);
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, &dev)
        || AudioDeviceCreateIOProcID(dev, io, NULL, &proc_id)) { printf("FAILED\n"); return 1; }

    begin("properties and listeners in the IOProc", 0);
    AudioDeviceStart(dev, proc_id); sleep(2); AudioDeviceStop(dev, proc_id);
    end(quiet() && calls > 10);

    begin("AudioDeviceStop in the IOProc", 1);
    AudioDeviceStart(dev, proc_id); sleep(1);
    end(quiet() && calls == 5);

    begin("AudioDeviceStop while the IOProc asks for a property", 2);
    AudioDeviceStart(dev, proc_id); usleep(500000); AudioDeviceStop(dev, proc_id);
    end(quiet() && calls > 2);

    AudioComponentDescription d = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0 };
    AURenderCallbackStruct cb = { render, NULL };
    begin("AudioOutputUnitStop in the render callback", 3);
    int ok = !AudioComponentInstanceNew(AudioComponentFindNext(NULL, &d), &unit)
        && !AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof(cb))
        && !AudioUnitInitialize(unit) && !AudioOutputUnitStart(unit);
    sleep(1);
    end(ok && quiet() && calls == 5);
    return 0;
}
