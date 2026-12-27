/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "qt_sound_player.h"

#include <AudioToolbox/AudioToolbox.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* The rate the samples are resampled to for the output. */
#define OUTPUT_RATE 44100.0
/* Seconds the sound may be apart from the movie's time before it is put
 * back in place. */
#define DRIFT 0.04

struct qt_sound {
    struct qt_sound_segment *segments;
    size_t count;
    AudioUnit output;
    int started;
    int failed;               /* no output: stay silent */
    pthread_mutex_t lock;
    /* Guarded by lock: the movie's state and when it was current. */
    double rate, position, end, volume;
    uint64_t anchor;          /* nanoseconds of the monotonic clock */
    /* The render thread's: the movie time of the next output frame. */
    double cursor;
    int placed;
};

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

float qt_sound_sample(const struct qt_sound_segment *s, uint32_t index,
                      unsigned channel)
{
    const uint8_t *p;

    if (index >= s->frames)
        return 0;
    if (channel >= s->channels)
        channel = 0;
    if (s->bits == 8) {
        p = (const uint8_t *)s->samples + (size_t)index * s->channels + channel;
        /* 'raw ' is offset binary; 'twos' and 'sowt' are two's complement */
        return s->format == 0x72617720 ? (*p - 128) / 128.0f
                                       : (int8_t)*p / 128.0f;
    }
    p = (const uint8_t *)s->samples + ((size_t)index * s->channels + channel) * 2;
    if (s->format == 0x736f7774)
        return (int16_t)(p[0] | p[1] << 8) / 32768.0f;
    return (int16_t)(p[0] << 8 | p[1]) / 32768.0f;
}

/* The two channels of a segment at a movie time, linearly interpolated. */
static void segment_at(const struct qt_sound_segment *s, double position,
                       float *left, float *right)
{
    double media = (s->media_start + (position - s->start) * s->speed) * s->rate;

    if (media < 0 || media >= s->frames)
        return;

    uint32_t i = (uint32_t)media;
    float f = (float)(media - i);

    for (unsigned c = 0; c < 2; ++c) {
        float a = qt_sound_sample(s, i, c), b = qt_sound_sample(s, i + 1, c);
        float v = (a + (b - a) * f) * (float)s->volume;

        if (c)
            *right += v;
        else
            *left += v;
    }
}

static OSStatus render(void *context, AudioUnitRenderActionFlags *flags,
                       const AudioTimeStamp *time, UInt32 bus, UInt32 frames,
                       AudioBufferList *data)
{
    struct qt_sound *sound = context;
    float *out = data->mBuffers[0].mData;
    double rate, position, end, volume;

    (void)flags;
    (void)time;
    (void)bus;
    pthread_mutex_lock(&sound->lock);
    rate = sound->rate;
    end = sound->end;
    volume = sound->volume;
    /* The movie's time now. The output's frames follow each other while
     * they keep up with it, so that the sound has no breaks. */
    position = sound->position + (now_ns() - sound->anchor) / 1e9 * rate;
    if (!sound->placed || fabs(sound->cursor - position) > DRIFT)
        sound->cursor = position;
    sound->placed = 1;
    position = sound->cursor;
    sound->cursor += frames / OUTPUT_RATE * rate;
    pthread_mutex_unlock(&sound->lock);

    memset(out, 0, (size_t)frames * 2 * sizeof(float));
    if (rate == 0 || volume <= 0)
        return noErr;
    for (UInt32 n = 0; n < frames; ++n) {
        double at = position + n / OUTPUT_RATE * rate;
        float left = 0, right = 0;

        /* The movie stops at its end, or at its start going backwards. */
        if ((rate > 0 && at >= end) || (rate < 0 && at <= 0))
            break;
        for (size_t k = 0; k < sound->count; ++k) {
            const struct qt_sound_segment *s = &sound->segments[k];

            if (at >= s->start && at < s->end)
                segment_at(s, at, &left, &right);
        }
        left *= (float)volume;
        right *= (float)volume;
        out[2 * n] = left > 1 ? 1 : left < -1 ? -1 : left;
        out[2 * n + 1] = right > 1 ? 1 : right < -1 ? -1 : right;
    }
    return noErr;
}

static int open_output(struct qt_sound *sound)
{
    const AudioComponentDescription description = {
        kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput,
        kAudioUnitManufacturer_Apple, 0, 0
    };
    AudioComponent component = AudioComponentFindNext(NULL, &description);
    AURenderCallbackStruct callback = { render, sound };
    AudioStreamBasicDescription format = { 0 };

    if (!component || AudioComponentInstanceNew(component, &sound->output) != noErr)
        return 0;
    format.mSampleRate = OUTPUT_RATE;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
    format.mBytesPerPacket = format.mBytesPerFrame = 2 * sizeof(float);
    format.mFramesPerPacket = 1;
    format.mChannelsPerFrame = 2;
    format.mBitsPerChannel = 8 * sizeof(float);
    if (AudioUnitSetProperty(sound->output, kAudioUnitProperty_SetRenderCallback,
                             kAudioUnitScope_Input, 0, &callback, sizeof(callback)) != noErr ||
        AudioUnitSetProperty(sound->output, kAudioUnitProperty_StreamFormat,
                             kAudioUnitScope_Input, 0, &format, sizeof(format)) != noErr ||
        AudioUnitInitialize(sound->output) != noErr) {
        AudioComponentInstanceDispose(sound->output);
        sound->output = NULL;
        return 0;
    }
    if (AudioOutputUnitStart(sound->output) != noErr) {
        AudioUnitUninitialize(sound->output);
        AudioComponentInstanceDispose(sound->output);
        sound->output = NULL;
        return 0;
    }
    return 1;
}

struct qt_sound *qt_sound_new(const struct qt_sound_segment *segments,
                              size_t count)
{
    struct qt_sound *sound;

    if (!count)
        return NULL;
    sound = calloc(1, sizeof(*sound));
    if (!sound)
        return NULL;
    sound->segments = malloc(count * sizeof(*segments));
    if (!sound->segments) {
        free(sound);
        return NULL;
    }
    memcpy(sound->segments, segments, count * sizeof(*segments));
    sound->count = count;
    pthread_mutex_init(&sound->lock, NULL);
    return sound;
}

void qt_sound_prepare(struct qt_sound *sound)
{
    if (!sound || sound->started || sound->failed)
        return;
    sound->started = open_output(sound);
    sound->failed = !sound->started;
}

void qt_sound_update(struct qt_sound *sound, double rate, double position,
                     double end, short volume)
{
    if (!sound)
        return;
    pthread_mutex_lock(&sound->lock);
    sound->rate = rate;
    sound->position = position;
    sound->end = end;
    sound->volume = volume > 0 ? volume / 256.0 : 0;
    sound->anchor = now_ns();
    sound->placed = 0;
    pthread_mutex_unlock(&sound->lock);
    if (rate != 0)
        qt_sound_prepare(sound);
}

void qt_sound_free(struct qt_sound *sound)
{
    if (!sound)
        return;
    if (sound->output) {
        AudioOutputUnitStop(sound->output);
        AudioUnitUninitialize(sound->output);
        AudioComponentInstanceDispose(sound->output);
    }
    pthread_mutex_destroy(&sound->lock);
    free(sound->segments);
    free(sound);
}
