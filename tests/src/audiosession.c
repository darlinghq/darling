// Copyright (C) 2026 Lubos Dolezel

// The C AudioSession interface, from its documentation: property sizes and errors, property
// listeners and the category round trip.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL: line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static struct { int calls; AudioSessionPropertyID id; UInt32 size, value; void *clientData; } seen;

static void listener(void *clientData, AudioSessionPropertyID id, UInt32 size, const void *data)
{
    seen.calls++;
    seen.clientData = clientData;
    seen.id = id;
    seen.size = size;
    if (size == sizeof(UInt32))
        seen.value = *(const UInt32 *)data;
}

int main(void)
{
    UInt32 size = 0, category = 0;
    Float64 rate = 0;
    int tag;

    CHECK(AudioSessionInitialize(NULL, NULL, NULL, NULL) == kAudioSessionNoError);
    CHECK(AudioSessionInitialize(NULL, NULL, NULL, NULL) == kAudioSessionAlreadyInitialized);

    CHECK(AudioSessionGetPropertySize(kAudioSessionProperty_AudioCategory, &size) == 0 && size == sizeof(UInt32));
    CHECK(AudioSessionGetPropertySize(kAudioSessionProperty_CurrentHardwareSampleRate, &size) == 0 && size == sizeof(Float64));
    CHECK(AudioSessionGetPropertySize('zzzz', &size) == kAudioSessionUnsupportedPropertyError);

    size = sizeof(rate);
    CHECK(AudioSessionGetProperty(kAudioSessionProperty_CurrentHardwareSampleRate, &size, &rate) == 0);
    CHECK(size == sizeof(rate) && rate > 0);
    size = sizeof(UInt32);
    CHECK(AudioSessionGetProperty(kAudioSessionProperty_CurrentHardwareSampleRate, &size, &rate)
        == kAudioSessionBadPropertySizeError);
    size = sizeof(category);
    CHECK(AudioSessionGetProperty('zzzz', &size, &category) == kAudioSessionUnsupportedPropertyError);
    CHECK(AudioSessionSetProperty('zzzz', sizeof(category), &category) == kAudioSessionUnsupportedPropertyError);
    CHECK(AudioSessionSetProperty(kAudioSessionProperty_AudioCategory, 2, &category)
        == kAudioSessionBadPropertySizeError);

    CHECK(AudioSessionAddPropertyListener(kAudioSessionProperty_AudioCategory, listener, &tag) == 0);
    category = kAudioSessionCategory_MediaPlayback;
    CHECK(AudioSessionSetProperty(kAudioSessionProperty_AudioCategory, sizeof(category), &category) == 0);
    CHECK(seen.calls == 1 && seen.clientData == &tag && seen.id == kAudioSessionProperty_AudioCategory);
    CHECK(seen.size == sizeof(UInt32) && seen.value == kAudioSessionCategory_MediaPlayback);
    category = 0;
    size = sizeof(category);
    CHECK(AudioSessionGetProperty(kAudioSessionProperty_AudioCategory, &size, &category) == 0);
    CHECK(category == kAudioSessionCategory_MediaPlayback);

    CHECK(AudioSessionRemovePropertyListenerWithUserData(kAudioSessionProperty_AudioCategory, listener, &tag) == 0);
    category = kAudioSessionCategory_PlayAndRecord;
    CHECK(AudioSessionSetProperty(kAudioSessionProperty_AudioCategory, sizeof(category), &category) == 0);
    CHECK(seen.calls == 1);

    CHECK(AudioSessionSetActive(true) == kAudioSessionNoError);
    CHECK(AudioSessionSetActive(false) == kAudioSessionNoError);

    if (!failures)
        puts("PASS");
    return failures != 0;
}
