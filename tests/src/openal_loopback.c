// Copyright (C) 2027 Lubos Dolezel

// A sound played through OpenAL arrives in the mixed output with its frequency and its loudness, on every architecture: the
// samples of a buffer are in the byte order of the machine. The output is rendered into memory (ALC_SOFT_loopback), so that
// no sound device is involved.
#include <OpenAL/al.h>
#include <OpenAL/alc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { RATE = 44100, FREQUENCY = 441, FRAMES = 22050, ALC_FORMAT_CHANNELS = 0x1990, ALC_FORMAT_TYPE = 0x1991,
       ALC_16_BIT = 0x1402, ALC_TWO_CHANNELS = 0x1501 };

typedef ALCdevice *(*OpenLoopback)(const ALCchar *);
typedef void (*Render)(ALCdevice *, ALCvoid *, ALCsizei);

#define CHECK(condition) do { if (!(condition)) { printf("FAIL: line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

int main(void)
{
    OpenLoopback openLoopback = (OpenLoopback)alcGetProcAddress(NULL, "alcLoopbackOpenDeviceSOFT");
    Render render = (Render)alcGetProcAddress(NULL, "alcRenderSamplesSOFT");
    CHECK(openLoopback && render);

    ALCdevice *device = openLoopback(NULL);
    CHECK(device);
    ALCint attributes[] = { ALC_FORMAT_CHANNELS, ALC_TWO_CHANNELS, ALC_FORMAT_TYPE, ALC_16_BIT, ALC_FREQUENCY, RATE, 0 };
    ALCcontext *context = alcCreateContext(device, attributes);
    CHECK(context && alcMakeContextCurrent(context));

    static short tone[RATE], output[2 * FRAMES];
    for (int i = 0; i < RATE; i++)
        tone[i] = (short)lrint(16000 * sin(2 * M_PI * FREQUENCY * i / RATE));
    ALuint buffer, source;
    alGenBuffers(1, &buffer);
    alBufferData(buffer, AL_FORMAT_MONO16, tone, sizeof(tone), RATE);
    alGenSources(1, &source);
    alSourcei(source, AL_BUFFER, buffer);
    alSourcePlay(source);
    CHECK(alGetError() == AL_NO_ERROR);
    render(device, output, FRAMES);

    // The second half, when a fade-in is over
    int peak = 0, crossings = 0;
    for (int i = FRAMES / 2; i < FRAMES; i++) {
        peak = abs(output[2 * i]) > peak ? abs(output[2 * i]) : peak;
        crossings += output[2 * i - 2] < 0 && output[2 * i] >= 0;
    }
    printf("peak %d, %d periods in a quarter of a second\n", peak, crossings);
    CHECK(peak > 4000 && peak < 17000);
    CHECK(abs(crossings - FREQUENCY / 4) <= 2);

    ALint state;
    alGetSourcei(source, AL_SOURCE_STATE, &state);
    CHECK(state == AL_PLAYING);
    render(device, output, FRAMES);
    render(device, output, FRAMES);
    alGetSourcei(source, AL_SOURCE_STATE, &state);
    CHECK(state == AL_STOPPED);

    alDeleteSources(1, &source);
    alDeleteBuffers(1, &buffer);
    alcMakeContextCurrent(NULL);
    alcDestroyContext(context);
    CHECK(alcCloseDevice(device));
    puts("PASS");
    return 0;
}
