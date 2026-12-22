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

#include "qt_music_player.h"

#include <AudioToolbox/AudioToolbox.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

enum { CHANNELS = 16, MAX_ENGINES = (QT_MUSIC_MAX_PARTS + CHANNELS - 1) / CHANNELS };
enum { MAX_NOTES = 512 };
/* Seconds. */
#define START_LEEWAY 0.05
/* About 0.2 s at the usual output rates: more than an output's first fill. */
enum { STARTED_FRAMES = 9000 };
/* Pitch bend sensitivity set on every channel, in semitones: the widest the
 * synthesizer takes, as music events give the bend in semitones. */
enum { BEND_RANGE = 72 };
/* General MIDI 2 bank select values, as DLSSynth's instrument IDs. */
enum { MELODIC_BANK = 0x79, PERCUSSION_BANK = 0x78 };
/* Instrument numbers of drum kits: kFirstDrumkit plus the General MIDI
 * program; kFirstDrumkit itself is "no drum". */
enum { FIRST_DRUM_KIT = 16384, LAST_DRUM_KIT = 16384 + 128 };

/* The music event controllers that are played (QuickTime Music Architecture,
 * "Controller Numbers"). */
enum {
    CONTROLLER_MODULATION = 1, CONTROLLER_VOLUME = 7, CONTROLLER_PAN = 10,
    CONTROLLER_EXPRESSION = 11, CONTROLLER_PITCH_BEND = 32,
    CONTROLLER_PART_TRANSPOSE = 40, CONTROLLER_SUSTAIN = 64,
    CONTROLLER_PORTAMENTO = 65, CONTROLLER_SOSTENUTO = 66,
    CONTROLLER_SOFT_PEDAL = 67, CONTROLLER_REVERB = 91,
    CONTROLLER_CHORUS = 93
};

/* A synthesizer and its output: 16 parts. */
struct engine {
    AUGraph graph;
    AudioUnit synth;
    Boolean running;
    volatile UInt32 rendered;  /* frames the output has asked for */
    struct engine *next;       /* in the free list */
};

struct channel {
    uint8_t expression;
    float bend, transpose;     /* semitones */
};

struct note {
    NoteInstanceID id;
    uint16_t channel;          /* engine * CHANNELS + channel */
    double end;
};

struct qt_music {
    struct qt_music_part parts[QT_MUSIC_MAX_PARTS];
    size_t part_count;
    struct qt_music_events events;
    struct engine *engines[MAX_ENGINES];
    size_t engine_count;
    struct channel channels[QT_MUSIC_MAX_PARTS];
    struct note notes[MAX_NOTES];
    size_t note_count;
    double rate, position, end;
    uint64_t clock;            /* when position was current */
    size_t cursor;             /* the next event to send */
    double volume;             /* linear */
    Boolean placed;            /* cursor and channels match position */
    struct qt_music *next;
};

/* Guards everything below and every qt_music. */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static struct qt_music *songs;
static struct engine *free_engines;
static Boolean thread_started;

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static OSStatus rendering(void *context, AudioUnitRenderActionFlags *flags,
                          const AudioTimeStamp *time, UInt32 bus, UInt32 frames,
                          AudioBufferList *data)
{
    struct engine *e = context;

    if (e->rendered < STARTED_FRAMES)
        e->rendered += frames;
    return noErr;
}

/* Start the output and wait until it is playing. An output first fills its
 * buffer and only then takes a while to start; a note sent before it asks for
 * more than that would be cut short or not heard at all. */
static void engine_start(struct engine *e)
{
    if (e->running)
        return;
    e->rendered = 0;
    e->running = AUGraphStart(e->graph) == noErr;
    for (int i = 0; e->running && e->rendered < STARTED_FRAMES && i < 400; ++i)
        usleep(5000);
}

/* Engines are kept for the next movie: a sound bank takes long to load. */
static struct engine *engine_new(void)
{
    const AudioComponentDescription synth = {
        kAudioUnitType_MusicDevice, kAudioUnitSubType_DLSSynth,
        kAudioUnitManufacturer_Apple, 0, 0
    };
    const AudioComponentDescription output = {
        kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput,
        kAudioUnitManufacturer_Apple, 0, 0
    };
    AUNode synth_node, output_node;
    struct engine *e = free_engines;

    if (e) {
        free_engines = e->next;
        AudioUnitReset(e->synth, kAudioUnitScope_Global, 0);
        return e;
    }
    e = calloc(1, sizeof(*e));
    if (!e)
        return NULL;
    if (NewAUGraph(&e->graph) != noErr) {
        free(e);
        return NULL;
    }
    if (AUGraphAddNode(e->graph, &synth, &synth_node) != noErr ||
        AUGraphAddNode(e->graph, &output, &output_node) != noErr ||
        AUGraphConnectNodeInput(e->graph, synth_node, 0, output_node, 0) != noErr ||
        AUGraphOpen(e->graph) != noErr ||
        AUGraphNodeInfo(e->graph, synth_node, NULL, &e->synth) != noErr ||
        AUGraphInitialize(e->graph) != noErr ||
        AudioUnitAddRenderNotify(e->synth, rendering, e) != noErr) {
        DisposeAUGraph(e->graph);
        free(e);
        return NULL;
    }
    return e;
}

static struct engine *engine_of(struct qt_music *m, size_t channel)
{
    size_t index = channel / CHANNELS;
    return index < m->engine_count ? m->engines[index] : NULL;
}

static void midi(struct qt_music *m, size_t channel, UInt32 status,
                 UInt32 data1, UInt32 data2)
{
    struct engine *e = engine_of(m, channel);
    if (e)
        MusicDeviceMIDIEvent(e->synth, status | (channel % CHANNELS), data1,
                             data2, 0);
}

static void control(struct qt_music *m, size_t channel, UInt32 number,
                    UInt32 value)
{
    midi(m, channel, 0xb0, number, value);
}

/* The movie's volume scales each channel's expression. The synthesizer's
 * loudness grows with the square of a controller value. */
static void send_expression(struct qt_music *m, size_t channel)
{
    double value = m->channels[channel].expression * sqrt(m->volume);
    control(m, channel, 11, value >= 127 ? 127 : (UInt32)(value + 0.5));
}

static void send_bend(struct qt_music *m, size_t channel)
{
    double semitones = m->channels[channel].bend +
                       m->channels[channel].transpose;
    long wheel = lround(8192 + semitones * 8192 / BEND_RANGE);

    wheel = wheel < 0 ? 0 : wheel > 16383 ? 16383 : wheel;
    midi(m, channel, 0xe0, wheel & 0x7f, wheel >> 7);
}

/* The part's instrument and the controllers' starting values. */
static void set_up_channel(struct qt_music *m, size_t channel)
{
    int32_t number = m->parts[channel].gm_number;
    Boolean drums = number >= FIRST_DRUM_KIT && number <= LAST_DRUM_KIT;
    /* General MIDI instruments are 1..128; the GS variations above them use
     * the instrument they are a variation of. */
    UInt32 program = drums ? (number - FIRST_DRUM_KIT - 1) & 0x7f
                           : number > 0 ? (number - 1) & 0x7f : 0;

    control(m, channel, 121, 0);             /* reset all controllers */
    control(m, channel, 0, drums ? PERCUSSION_BANK : MELODIC_BANK);
    control(m, channel, 32, 0);
    midi(m, channel, 0xc0, program, 0);
    control(m, channel, 101, 0);             /* registered parameter 0: */
    control(m, channel, 100, 0);             /* pitch bend sensitivity */
    control(m, channel, 6, BEND_RANGE);
    control(m, channel, 38, 0);
    control(m, channel, 7, 127);
    control(m, channel, 10, 64);
    m->channels[channel].expression = 127;
    m->channels[channel].bend = 0;
    m->channels[channel].transpose = 0;
    send_expression(m, channel);
    send_bend(m, channel);
}

static int channel_of(const struct qt_music *m, uint16_t part)
{
    for (size_t i = 0; i < m->part_count; ++i)
        if (m->parts[i].number == part)
            return (int)i;
    return -1;
}

static void apply_control(struct qt_music *m, size_t channel,
                          const struct qt_music_event *event)
{
    /* Values are 8.8 fixed point; most controllers have MIDI's range. */
    int32_t value = event->value;
    UInt32 whole = value <= 0 ? 0 : value >= 127 * 256 ? 127 : value >> 8;

    switch (event->controller) {
    case CONTROLLER_MODULATION:
    case CONTROLLER_VOLUME:
    case CONTROLLER_REVERB:
    case CONTROLLER_CHORUS:
        control(m, channel, event->controller, whole);
        break;
    case CONTROLLER_EXPRESSION:
        m->channels[channel].expression = whole;
        send_expression(m, channel);
        break;
    case CONTROLLER_PAN:
        control(m, channel, 10, qt_music_midi_pan(value));
        break;
    case CONTROLLER_PITCH_BEND:
        m->channels[channel].bend = value / 256.0f;
        send_bend(m, channel);
        break;
    case CONTROLLER_PART_TRANSPOSE:
        m->channels[channel].transpose = value / 256.0f;
        send_bend(m, channel);
        break;
    case CONTROLLER_SUSTAIN:
    case CONTROLLER_PORTAMENTO:
    case CONTROLLER_SOSTENUTO:
    case CONTROLLER_SOFT_PEDAL:
        /* Switches: on when positive. */
        control(m, channel, event->controller, value > 0 ? 127 : 0);
        break;
    default:
        break;
    }
}

static void stop_note(struct qt_music *m, size_t index)
{
    const struct note *n = &m->notes[index];
    struct engine *e = engine_of(m, n->channel);

    if (e)
        MusicDeviceStopNote(e->synth, n->channel % CHANNELS, n->id, 0);
    m->notes[index] = m->notes[--m->note_count];
}

/* Release every note, also those the sustain pedal holds. */
static void silence(struct qt_music *m)
{
    for (size_t i = 0; i < m->part_count; ++i)
        control(m, i, 64, 0);
    while (m->note_count)
        stop_note(m, m->note_count - 1);
}

static void play_note(struct qt_music *m, size_t channel,
                      const struct qt_music_event *event)
{
    struct engine *e = engine_of(m, channel);
    MusicDeviceNoteParams params = { 2, event->pitch,
                                     (Float32)event->velocity };
    NoteInstanceID id;

    if (!e || m->parts[channel].gm_number == FIRST_DRUM_KIT)
        return;
    if (m->note_count == MAX_NOTES)
        stop_note(m, 0);
    if (MusicDeviceStartNote(e->synth, kMusicNoteEvent_UseGroupInstrument,
                             channel % CHANNELS, &id, 0, &params) == noErr)
        m->notes[m->note_count++] =
            (struct note){ id, (uint16_t)channel, event->time + event->duration };
}

static double position_at(const struct qt_music *m, uint64_t now)
{
    double position = m->position;

    if (now > m->clock)
        position += (double)(now - m->clock) * 1e-9 * m->rate;
    return position > m->end ? m->end : position < 0 ? 0 : position;
}

/* Send what the movie's time has reached. Nothing is played backwards. */
static void advance(struct qt_music *m, uint64_t now)
{
    if (m->rate <= 0)
        return;

    double position = position_at(m, now);

    for (size_t i = m->note_count; i-- > 0; )
        if (m->notes[i].end <= position)
            stop_note(m, i);
    while (m->cursor < m->events.count) {
        const struct qt_music_event *event = &m->events.items[m->cursor];

        if (event->time > position || event->time >= m->end)
            break;
        ++m->cursor;
        int channel = channel_of(m, event->part);
        if (channel < 0)
            continue;
        if (event->kind == QT_MUSIC_CONTROL)
            apply_control(m, channel, event);
        else
            play_note(m, channel, event);
    }
    m->position = position;
    m->clock = now;
    if (position >= m->end)
        silence(m);
}

/* Continue at another position: the instruments and controllers as they are
 * there; notes that began earlier are not played. */
static void place(struct qt_music *m, double position)
{
    silence(m);
    for (size_t i = 0; i < m->part_count; ++i)
        set_up_channel(m, i);
    for (m->cursor = 0; m->cursor < m->events.count; ++m->cursor) {
        const struct qt_music_event *event = &m->events.items[m->cursor];

        /* The movie's time has moved on a little by the time it is told:
         * what is due just then is still played. */
        if (event->time >= position - START_LEEWAY)
            break;
        int channel = channel_of(m, event->part);
        if (channel >= 0 && event->kind == QT_MUSIC_CONTROL)
            apply_control(m, channel, event);
    }
    m->placed = 1;
}

static void *player(void *unused)
{
    (void)unused;
    pthread_setname_np("com.apple.QuickTime.music");
    pthread_mutex_lock(&lock);
    for (;;) {
        uint64_t now = now_ns();
        Boolean playing = 0;

        for (struct qt_music *m = songs; m; m = m->next) {
            advance(m, now);
            if (m->rate > 0 && m->position < m->end)
                playing = 1;
        }
        if (playing) {
            const struct timespec tick = { 0, 5000000 };
            pthread_cond_timedwait_relative_np(&wake, &lock, &tick);
        } else {
            pthread_cond_wait(&wake, &lock);
        }
    }
    return NULL;
}

static int compare_time(const void *a, const void *b)
{
    const struct qt_music_event *x = a, *y = b;
    return x->time < y->time ? -1 : x->time > y->time;
}

struct qt_music *qt_music_new(const struct qt_music_part *parts,
                              size_t part_count,
                              struct qt_music_events *events)
{
    struct qt_music *m = calloc(1, sizeof(*m));

    if (!m || (events->count &&
               mergesort(events->items, events->count, sizeof(*events->items),
                         compare_time) != 0)) {
        free(m);
        qt_music_events_free(events);
        return NULL;
    }
    m->part_count = part_count < QT_MUSIC_MAX_PARTS ? part_count
                                                    : QT_MUSIC_MAX_PARTS;
    for (size_t i = 0; i < m->part_count; ++i)
        m->parts[i] = parts[i];
    m->events = *events;
    m->volume = 1;

    pthread_mutex_lock(&lock);
    m->next = songs;
    songs = m;
    pthread_mutex_unlock(&lock);
    return m;
}

static void prepare_locked(struct qt_music *m)
{
    size_t wanted = (m->part_count + CHANNELS - 1) / CHANNELS;

    while (m->engine_count < wanted) {
        struct engine *e = engine_new();

        if (!e)
            break;
        m->engines[m->engine_count++] = e;
        m->placed = 0;
    }
    for (size_t i = 0; i < m->engine_count; ++i)
        engine_start(m->engines[i]);
}

void qt_music_prepare(struct qt_music *m)
{
    pthread_mutex_lock(&lock);
    prepare_locked(m);
    pthread_mutex_unlock(&lock);
}

void qt_music_update(struct qt_music *m, double rate, double position,
                     double end, short volume)
{
    double level = volume <= 0 ? 0 : volume >= 0x100 ? 1 : volume / 256.0;

    pthread_mutex_lock(&lock);
    if (rate > 0)
        prepare_locked(m);

    uint64_t now = now_ns();
    /* Where the music is by itself, unless the program moved the movie. */
    Boolean moved = fabs(position_at(m, now) - position) > START_LEEWAY;

    m->end = end;
    if (level != m->volume) {
        m->volume = level;
        for (size_t i = 0; i < m->part_count; ++i)
            send_expression(m, i);
    }
    if (rate <= 0)
        silence(m);
    m->rate = rate;
    m->position = position;
    m->clock = now;
    if (moved || !m->placed) {
        if (m->engine_count)
            place(m, position);
    }
    advance(m, now);

    if (rate > 0 && !thread_started) {
        pthread_t thread;
        if (pthread_create(&thread, NULL, player, NULL) == 0) {
            pthread_detach(thread);
            thread_started = 1;
        }
    }
    pthread_cond_signal(&wake);
    pthread_mutex_unlock(&lock);
}

void qt_music_free(struct qt_music *m)
{
    if (!m)
        return;
    pthread_mutex_lock(&lock);
    silence(m);
    for (size_t i = 0; i < m->engine_count; ++i) {
        struct engine *e = m->engines[i];
        if (e->running)
            AUGraphStop(e->graph);
        e->running = 0;
        e->next = free_engines;
        free_engines = e;
    }
    for (struct qt_music **slot = &songs; *slot; slot = &(*slot)->next) {
        if (*slot == m) {
            *slot = m->next;
            break;
        }
    }
    pthread_mutex_unlock(&lock);
    qt_music_events_free(&m->events);
    free(m);
}
