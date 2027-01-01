// Copyright (C) 2026 Darling developers
//
// HAL and AudioUnit calls from inside a running IOProc or render callback, and AudioDeviceStop from another thread
// while the IOProc runs, which meanwhile calls the HAL. Each step runs in a process of its own with a time limit.
#include <AudioUnit/AudioUnit.h>
#include <CoreAudio/CoreAudio.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static AudioObjectID dev;
static AudioDeviceIOProcID proc_id;
static AudioUnit unit;
static volatile int calls, mode, bad, inside, stopping;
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
    } else if (mode == 9 && calls == 5) {
        if (AudioDeviceStop(dev, proc_id)) bad = 1;
        inside = 1;
        usleep(200000);
        inside = 0;
    } else if (mode >= 4 && mode < 9) {
        // The other thread's stop comes while this sleeps; the call after it must go through.
        inside = 1;
        usleep(20000);
        if (mode == 4 && property(kAudioDevicePropertyDeviceIsRunningSomewhere, &v, 0)) bad = 1;
        if (mode == 5 && stopping && AudioDeviceStop(dev, proc_id)) bad = 1;
        if (mode == 6 && stopping && AudioDeviceStart(dev, proc_id)) bad = 1;
        if (mode == 7 && stopping && AudioDeviceDestroyIOProcID(dev, proc_id)) bad = 1;
        inside = 0;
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
    _exit(2);
}
static void begin(const char *name, int m)
{
    step = name; mode = m; calls = 0; bad = 0;
    alarm(5);
}
static int end(int ok)
{
    alarm(0);
    printf("%s %s (%d calls)\n", ok && !bad ? "PASS" : "FAIL", step, calls);
    return ok && !bad ? 0 : 1;
}
static int quiet(void)
{
    int n = calls;
    usleep(300000);
    return n == calls;
}

// Stops while the IOProc sleeps. After the return no call is running and none follows.
static void *stop_busy(void *status)
{
    while (!inside)
        usleep(1000);
    stopping = 1;
    *(OSStatus *) status = AudioDeviceStop(dev, proc_id);
    if (inside)
        bad = 1;
    return NULL;
}

static int run(int n)
{
    AudioObjectPropertyAddress a = address(kAudioHardwarePropertyDefaultOutputDevice);
    UInt32 size = sizeof(dev);
    signal(SIGALRM, hung);
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, &dev)
        || AudioDeviceCreateIOProcID(dev, io, NULL, &proc_id)) { printf("FAIL no device\n"); return 1; }
    if (n == 1) {
        begin("properties and listeners in the IOProc", 0);
        AudioDeviceStart(dev, proc_id); sleep(2); AudioDeviceStop(dev, proc_id);
        return end(quiet() && calls > 10);
    }
    if (n == 2) {
        begin("AudioDeviceStop in the IOProc", 1);
        AudioDeviceStart(dev, proc_id); sleep(1);
        return end(quiet() && calls == 5);
    }
    if (n == 9) {
        OSStatus status = 0;
        begin("AudioDeviceStop after the IOProc stopped itself and goes on", 9);
        AudioDeviceStart(dev, proc_id);
        stop_busy(&status);
        return end(!status && quiet() && calls == 5);
    }
    if (n >= 4) {
        static const char *const names[] = { "a property", "AudioDeviceStop", "AudioDeviceStart",
            "AudioDeviceDestroyIOProcID" };
        static char name[100];
        int threads = n == 8 ? 2 : 1;
        OSStatus status[2] = { 0, 0 };
        pthread_t t[2];
        snprintf(name, sizeof(name), "AudioDeviceStop %s %s", n == 8 ? "by two threads at once, the IOProc asking for" :
            "while the IOProc calls", names[n == 8 ? 0 : n - 4]);
        begin(name, n == 8 ? 4 : n);
        AudioDeviceStart(dev, proc_id); usleep(500000);
        for (int i = 0; i < threads; i++) pthread_create(&t[i], NULL, stop_busy, &status[i]);
        for (int i = 0; i < threads; i++) pthread_join(t[i], NULL);
        return end(!status[0] && !status[1] && quiet() && calls > 2);
    }
    AudioComponentDescription d = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0 };
    AURenderCallbackStruct cb = { render, NULL };
    begin("AudioOutputUnitStop in the render callback", 3);
    int ok = !AudioComponentInstanceNew(AudioComponentFindNext(NULL, &d), &unit)
        && !AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof(cb))
        && !AudioUnitInitialize(unit) && !AudioOutputUnitStart(unit);
    sleep(1);
    return end(ok && quiet() && calls == 5);
}

int main(int argc, char **argv)
{
    extern char **environ;
    int failed = 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc > 1)
        return run(atoi(argv[1]));
    for (int n = 1; n <= 9; n++) {
        char number[] = { (char) ('0' + n), 0 }, *args[] = { argv[0], number, NULL };
        pid_t child;
        int status = 0;
        if (posix_spawn(&child, argv[0], NULL, NULL, args, environ) || waitpid(child, &status, 0) != child
            || !WIFEXITED(status) || WEXITSTATUS(status)) {
            printf("FAIL step %d (status 0x%x)\n", n, status);
            failed = 1;
        }
    }
    return failed;
}
