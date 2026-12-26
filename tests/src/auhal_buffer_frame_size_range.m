// Copyright (C) 2026 Lubos Dolezel
// The default output device's stream format is packed float, and an output unit has its device's kAudioDevicePropertyBufferFrameSizeRange: read-only, the same in every scope, the
// range the device itself reports (observed on macOS 27.3). Skipped without an audio output device.
#include <AudioUnit/AudioUnit.h>
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>

static int failures;
#define CHECK(cond)                                      \
    do {                                                 \
        if (!(cond)) {                                   \
            printf("FAIL line %d: %s\n", __LINE__, #cond); \
            failures++;                                  \
        }                                                \
    } while (0)

int main(void)
{
    AudioDeviceID device = kAudioObjectUnknown;
    UInt32 size = sizeof device;
    AudioObjectPropertyAddress address = {kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal,
                                          kAudioObjectPropertyElementMaster};
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) != noErr ||
        device == kAudioObjectUnknown) {
        printf("no audio output device\n");
        return 77;
    }
    // the device plays packed float samples, and says so (macOS 27.3: format flags 9)
    AudioStreamBasicDescription format = {0};
    size = sizeof format;
    address = (AudioObjectPropertyAddress){kAudioDevicePropertyStreamFormat, kAudioObjectPropertyScopeOutput,
                                           kAudioObjectPropertyElementMaster};
    CHECK(AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &format) == noErr);
    CHECK(format.mFormatID == kAudioFormatLinearPCM && format.mFormatFlags == kAudioFormatFlagsNativeFloatPacked);
    CHECK(format.mBitsPerChannel == 32);

    AudioValueRange expected = {0, 0};
    size = sizeof expected;
    address = (AudioObjectPropertyAddress){kAudioDevicePropertyBufferFrameSizeRange, kAudioObjectPropertyScopeOutput,
                                           kAudioObjectPropertyElementMaster};
    CHECK(AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &expected) == noErr);
    CHECK(expected.mMaximum >= expected.mMinimum && expected.mMaximum > 0);

    AudioComponentDescription description = {kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput,
                                             kAudioUnitManufacturer_Apple, 0, 0};
    AudioUnit unit = NULL;
    AudioComponent component = AudioComponentFindNext(NULL, &description);
    CHECK(component != NULL && AudioComponentInstanceNew(component, &unit) == noErr);
    if (unit == NULL)
        return 1;

    for (int initialized = 0; initialized < 2; initialized++) {
        UInt32 infoSize = 0;
        Boolean writable = 1;
        CHECK(AudioUnitGetPropertyInfo(unit, kAudioDevicePropertyBufferFrameSizeRange, kAudioUnitScope_Global, 0,
                                       &infoSize, &writable) == noErr);
        CHECK(infoSize == sizeof(AudioValueRange) && !writable);
        for (AudioUnitScope scope = kAudioUnitScope_Global; scope <= kAudioUnitScope_Output; scope++) {
            AudioValueRange range = {-1, -1};
            size = sizeof range;
            CHECK(AudioUnitGetProperty(unit, kAudioDevicePropertyBufferFrameSizeRange, scope, 0, &range, &size) == noErr);
            CHECK(range.mMinimum == expected.mMinimum && range.mMaximum == expected.mMaximum);
        }
        CHECK(AudioUnitSetProperty(unit, kAudioDevicePropertyBufferFrameSizeRange, kAudioUnitScope_Global, 0, &expected,
                                   sizeof expected) == kAudioHardwareIllegalOperationError);
        if (!initialized)
            CHECK(AudioUnitInitialize(unit) == noErr);
    }
    AudioComponentInstanceDispose(unit);

    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
