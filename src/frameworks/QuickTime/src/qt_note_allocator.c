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

/* The Note Allocator component (QuickTime Music Architecture, "Note Allocator
 * Component"). Each note channel is one MIDI channel of a synthesizer of
 * qt_music_player.c; more channels take another synthesizer. */

#include "qt_note_allocator.h"

#if !__LP64__

#include "qt_music_player.h"

#include <CarbonCore/MacErrors.h>
#include <libkern/OSByteOrder.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { CHANNELS = 16, MAX_SYNTHS = 4, MAX_NOTES = 64, CONTROLLERS = 128 };

struct note {
    uint32_t serial;          /* 0: free */
    uint32_t id;              /* of the synthesizer */
    float pitch;
};

struct channel {
    uintptr_t serial;
    ComponentInstance owner;
    int synth;                /* -1: silent */
    struct qt_music_voice voice;
    int32_t instrument;
    int32_t controllers[CONTROLLERS];   /* 8.8 */
    double volume, tune_volume;
    struct note notes[MAX_NOTES];
    struct channel *next;
};

static struct {
    struct qt_music_engine *engine;
    uint16_t used;            /* a bit per MIDI channel */
} synths[MAX_SYNTHS];

pthread_mutex_t qt_na_lock = PTHREAD_MUTEX_INITIALIZER;
static struct channel *channels;
static uintptr_t last_channel;
static uint32_t last_note;

static struct channel *channel_of(NoteChannel handle)
{
    for (struct channel *c = channels; c; c = c->next)
        if (c->serial == (uintptr_t)handle)
            return c;
    return NULL;
}

static void assign_synth(struct channel *c)
{
    for (int s = 0; s < MAX_SYNTHS; ++s) {
        if (synths[s].used == 0xffff)
            continue;
        if (!synths[s].engine)
            synths[s].engine = qt_music_engine_acquire();
        if (!synths[s].engine)
            return;
        for (int i = 0; i < CHANNELS; ++i) {
            if (synths[s].used & (1u << i))
                continue;
            synths[s].used |= 1u << i;
            c->synth = s;
            c->voice.engine = synths[s].engine;
            c->voice.channel = i;
            return;
        }
    }
}

static void default_controllers(struct channel *c)
{
    memset(c->controllers, 0, sizeof(c->controllers));
    c->controllers[7] = c->controllers[11] = 127 << 8;
    c->controllers[10] = 0x180;              /* pan: the centre */
}

static void apply_volume(struct channel *c)
{
    qt_music_voice_volume(&c->voice, c->volume * c->tune_volume);
}

NoteChannel qt_na_channel_new(ComponentInstance owner, int32_t instrument)
{
    struct channel *c = calloc(1, sizeof(*c));

    if (!c)
        return NULL;
    c->serial = ++last_channel;
    c->owner = owner;
    c->synth = -1;
    c->instrument = instrument;
    c->volume = c->tune_volume = c->voice.volume = 1;
    default_controllers(c);
    assign_synth(c);
    qt_music_voice_setup(&c->voice, instrument);
    c->next = channels;
    channels = c;
    return (NoteChannel)c->serial;
}

int qt_na_channel_valid(NoteChannel handle)
{
    return channel_of(handle) != NULL;
}

void qt_na_channel_start(NoteChannel handle)
{
    struct channel *c = channel_of(handle);

    if (c && c->voice.engine)
        qt_music_engine_start(c->voice.engine);
}

static void stop(struct channel *c, struct note *n)
{
    qt_music_voice_note_off(&c->voice, n->id);
    n->serial = 0;
}

static void silence(struct channel *c)
{
    qt_music_voice_control(&c->voice, 64, 0);    /* also sustained notes */
    for (int i = 0; i < MAX_NOTES; ++i)
        if (c->notes[i].serial)
            stop(c, &c->notes[i]);
}

void qt_na_channel_dispose(NoteChannel handle)
{
    for (struct channel **slot = &channels; *slot; slot = &(*slot)->next) {
        struct channel *c = *slot;

        if (c->serial != (uintptr_t)handle)
            continue;
        silence(c);
        if (c->synth >= 0) {
            synths[c->synth].used &= ~(1u << c->voice.channel);
            if (!synths[c->synth].used) {
                qt_music_engine_release(synths[c->synth].engine);
                synths[c->synth].engine = NULL;
            }
        }
        *slot = c->next;
        free(c);
        return;
    }
}

uint32_t qt_na_note_on(NoteChannel handle, float pitch, int velocity)
{
    struct channel *c = channel_of(handle);
    struct note *n = NULL;
    uint32_t id;

    if (!c || !c->voice.engine || c->instrument == kFirstDrumkit)
        return 0;
    for (int i = 0; i < MAX_NOTES; ++i) {
        if (!c->notes[i].serial) {
            n = &c->notes[i];
            break;
        }
        if (!n || c->notes[i].serial < n->serial)
            n = &c->notes[i];                    /* the oldest */
    }
    if (n->serial)
        stop(c, n);
    qt_music_engine_start(c->voice.engine);
    if (!qt_music_voice_note_on(&c->voice, pitch, velocity, &id))
        return 0;
    if (!++last_note)
        ++last_note;
    *n = (struct note){ last_note, id, pitch };
    return last_note;
}

void qt_na_note_off(NoteChannel handle, uint32_t serial)
{
    struct channel *c = channel_of(handle);

    for (int i = 0; c && serial && i < MAX_NOTES; ++i)
        if (c->notes[i].serial == serial)
            stop(c, &c->notes[i]);
}

void qt_na_controller(NoteChannel handle, int controller, int32_t value)
{
    struct channel *c = channel_of(handle);

    if (!c || controller < 0 || controller >= CONTROLLERS)
        return;
    c->controllers[controller] = value;
    qt_music_voice_control(&c->voice, controller, value);
}

void qt_na_reset_controllers(NoteChannel handle)
{
    struct channel *c = channel_of(handle);

    if (!c)
        return;
    default_controllers(c);
    qt_music_voice_setup(&c->voice, c->instrument);
}

void qt_na_tune_volume(NoteChannel handle, double volume)
{
    struct channel *c = channel_of(handle);

    if (c) {
        c->tune_volume = volume;
        apply_volume(c);
    }
}

/* ---- the component ---------------------------------------------------- */

enum { ALLOCATOR_MAGIC = 'qtna' };

struct allocator {
    OSType magic;
};

static ComponentResult entry(ComponentParameters *params, Handle storage)
{
    ComponentInstance self = (ComponentInstance)params->params[0];

    switch (params->what) {
    case kComponentOpenSelect: {
        Handle h = NewHandleClear(sizeof(struct allocator));

        if (!h)
            return memFullErr;
        (*(struct allocator *)*h).magic = ALLOCATOR_MAGIC;
        SetComponentInstanceStorage(self, h);
        return noErr;
    }
    case kComponentCloseSelect:
        pthread_mutex_lock(&qt_na_lock);
        for (struct channel *c = channels, *next; c; c = next) {
            next = c->next;
            if (c->owner == self)
                qt_na_channel_dispose((NoteChannel)c->serial);
        }
        pthread_mutex_unlock(&qt_na_lock);
        if (storage)
            DisposeHandle(storage);
        return noErr;
    case kComponentVersionSelect:
        return 0x00010000;
    default:
        return badComponentSelector;
    }
}

/* A program opens the component without any other call into QuickTime. */
__attribute__((constructor))
static void register_component(void)
{
    static const OSType types[] = { kNoteAllocatorType,
                                    kNoteAllocatorComponentType };

    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
        ComponentDescription description = { types[i], 0, 'appl', 0, 0 };
        RegisterComponent(&description, entry, registerComponentGlobal,
                          NULL, NULL, NULL);
    }
}

static int is_allocator(NoteAllocator na)
{
    Handle h = GetComponentInstanceStorage(na);

    return h && GetHandleSize(h) == sizeof(struct allocator) &&
           (*(struct allocator *)*h).magic == ALLOCATOR_MAGIC;
}

/* On success the lock is held and *c is the channel. */
static ComponentResult enter(NoteAllocator na, NoteChannel handle,
                             struct channel **c)
{
    if (!is_allocator(na))
        return badComponentInstance;
    pthread_mutex_lock(&qt_na_lock);
    *c = channel_of(handle);
    if (!*c) {
        pthread_mutex_unlock(&qt_na_lock);
        return illegalNoteChannelOSErr;
    }
    return noErr;
}

static ComponentResult leave(ComponentResult result)
{
    pthread_mutex_unlock(&qt_na_lock);
    return result;
}

/* ---- instruments ------------------------------------------------------ */

/* The General MIDI Level 1 instruments. */
static const char *const gm_names[128] = {
    "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano",
    "Honky-tonk Piano", "Electric Piano 1", "Electric Piano 2", "Harpsichord",
    "Clavi", "Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba",
    "Xylophone", "Tubular Bells", "Dulcimer", "Drawbar Organ",
    "Percussive Organ", "Rock Organ", "Church Organ", "Reed Organ",
    "Accordion", "Harmonica", "Tango Accordion", "Acoustic Guitar (nylon)",
    "Acoustic Guitar (steel)", "Electric Guitar (jazz)",
    "Electric Guitar (clean)", "Electric Guitar (muted)", "Overdriven Guitar",
    "Distortion Guitar", "Guitar Harmonics", "Acoustic Bass",
    "Electric Bass (finger)", "Electric Bass (pick)", "Fretless Bass",
    "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2", "Violin",
    "Viola", "Cello", "Contrabass", "Tremolo Strings", "Pizzicato Strings",
    "Orchestral Harp", "Timpani", "String Ensemble 1", "String Ensemble 2",
    "SynthStrings 1", "SynthStrings 2", "Choir Aahs", "Voice Oohs",
    "Synth Voice", "Orchestra Hit", "Trumpet", "Trombone", "Tuba",
    "Muted Trumpet", "French Horn", "Brass Section", "SynthBrass 1",
    "SynthBrass 2", "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax",
    "Oboe", "English Horn", "Bassoon", "Clarinet", "Piccolo", "Flute",
    "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle",
    "Ocarina", "Lead 1 (square)", "Lead 2 (sawtooth)", "Lead 3 (calliope)",
    "Lead 4 (chiff)", "Lead 5 (charang)", "Lead 6 (voice)", "Lead 7 (fifths)",
    "Lead 8 (bass + lead)", "Pad 1 (new age)", "Pad 2 (warm)",
    "Pad 3 (polysynth)", "Pad 4 (choir)", "Pad 5 (bowed)",
    "Pad 6 (metallic)", "Pad 7 (halo)", "Pad 8 (sweep)", "FX 1 (rain)",
    "FX 2 (soundtrack)", "FX 3 (crystal)", "FX 4 (atmosphere)",
    "FX 5 (brightness)", "FX 6 (goblins)", "FX 7 (echoes)", "FX 8 (sci-fi)",
    "Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bag pipe", "Fiddle",
    "Shanai", "Tinkle Bell", "Agogo", "Steel Drums", "Woodblock",
    "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
    "Guitar Fret Noise", "Breath Noise", "Seashore", "Bird Tweet",
    "Telephone Ring", "Helicopter", "Applause", "Gunshot"
};

/* General MIDI and GS instruments, and drum kits. */
static int instrument_number(long number)
{
    return number >= 1 && number <= kLastDrumkit;
}

static void stuff(ToneDescription *td, long number)
{
    const char *name = number >= kFirstDrumkit ? "Drum Kit"
                                               : gm_names[(number - 1) & 0x7f];
    size_t length = strlen(name);

    memset(td, 0, sizeof(*td));
    td->instrumentName[0] = length;
    memcpy(td->instrumentName + 1, name, length);
    td->instrumentNumber = OSSwapHostToBigInt32(number);
    td->gmNumber = OSSwapHostToBigInt32(number);
}

ComponentResult NAStuffToneDescription(NoteAllocator na, long gmNumber,
                                       ToneDescription *td)
{
    if (!is_allocator(na))
        return badComponentInstance;
    if (!td)
        return paramErr;
    if (!instrument_number(gmNumber))
        return illegalInstrumentOSErr;
    stuff(td, gmNumber);
    return noErr;
}

/* The instrument of a tone description that the synthesizer has: its
 * instrument number, else its General MIDI number; 0 for neither. */
static long tone_instrument(const ToneDescription *td)
{
    long number = (SInt32)OSSwapBigToHostInt32(td->instrumentNumber);

    if (!instrument_number(number))
        number = (SInt32)OSSwapBigToHostInt32(td->gmNumber);
    return instrument_number(number) ? number : 0;
}

ComponentResult NAPickInstrument(NoteAllocator na, void *filterProc,
                                 StringPtr prompt, ToneDescription *sd,
                                 unsigned long flags, long refCon,
                                 long reserved1, long reserved2)
{
    (void)filterProc; (void)prompt; (void)flags; (void)refCon;
    if (!is_allocator(na))
        return badComponentInstance;
    if (!sd || reserved1 || reserved2)
        return paramErr;

    long number = tone_instrument(sd);

    stuff(sd, number ? number : 1);
    return noErr;
}

/* ---- note channels ---------------------------------------------------- */

ComponentResult NANewNoteChannel(NoteAllocator na, NoteRequest *noteRequest,
                                 NoteChannel *outChannel)
{
    if (!outChannel)
        return paramErr;
    *outChannel = NULL;
    if (!is_allocator(na))
        return badComponentInstance;
    if (!noteRequest)
        return paramErr;

    long number = tone_instrument(&noteRequest->tone);

    pthread_mutex_lock(&qt_na_lock);
    *outChannel = qt_na_channel_new(na, number ? number : 1);
    return leave(*outChannel ? noErr : memFullErr);
}

ComponentResult NADisposeNoteChannel(NoteAllocator na, NoteChannel noteChannel)
{
    struct channel *c;
    ComponentResult err = enter(na, noteChannel, &c);

    if (err != noErr)
        return err;
    qt_na_channel_dispose(noteChannel);
    return leave(noErr);
}

/* The built-in synthesizer is music component 0; its parts count from 1. */
ComponentResult NAGetNoteChannelInfo(NoteAllocator na, NoteChannel noteChannel,
                                     long *index, long *part)
{
    struct channel *c;
    ComponentResult err = enter(na, noteChannel, &c);

    if (err != noErr)
        return err;
    if (c->synth < 0)
        return leave(noteChannelNotAllocatedOSErr);
    if (index)
        *index = 0;
    if (part)
        *part = c->synth * CHANNELS + c->voice.channel + 1;
    return leave(noErr);
}

ComponentResult NAPrerollNoteChannel(NoteAllocator na, NoteChannel noteChannel)
{
    struct channel *c;
    ComponentResult err = enter(na, noteChannel, &c);

    if (err != noErr)
        return err;
    if (c->synth < 0) {
        assign_synth(c);
        qt_music_voice_setup(&c->voice, c->instrument);
    }
    qt_na_channel_start(noteChannel);
    return leave(noErr);
}

/* No channel is ever taken away from its owner. */
ComponentResult NAUnrollNoteChannel(NoteAllocator na, NoteChannel noteChannel)
{
    struct channel *c;
    ComponentResult err = enter(na, noteChannel, &c);

    return err != noErr ? err : leave(noErr);
}

ComponentResult NAResetNoteChannel(NoteAllocator na, NoteChannel noteChannel)
{
    struct channel *c;
    ComponentResult err = enter(na, noteChannel, &c);

    if (err != noErr)
        return err;
    silence(c);
    qt_na_reset_controllers(noteChannel);
    return leave(noErr);
}

ComponentResult NASetNoteChannelVolume(NoteAllocator na,
                                       NoteChannel noteChannel, Fixed volume)
{
    struct channel *c;
    ComponentResult err = enter(na, noteChannel, &c);

    if (err != noErr)
        return err;
    c->volume = volume <= 0 ? 0 : volume >= 0x10000 ? 1 : volume / 65536.0;
    apply_volume(c);
    return leave(noErr);
}

/* A MIDI note number (0..127), 8.8 fixed point (256..32767) or 16.16 fixed
 * point (above 65535); negative when it is none of them. */
static float pitch_of(long pitch)
{
    if (pitch >= 0 && pitch < 128)
        return pitch;
    if (pitch >= 256 && pitch < 32768)
        return pitch / 256.0f;
    if (pitch > 65535 && pitch < (128 << 16))
        return pitch / 65536.0f;
    return -1;
}

ComponentResult NAPlayNote(NoteAllocator na, NoteChannel noteChannel,
                           long pitch, long velocity)
{
    struct channel *c;
    float note = pitch_of(pitch);
    ComponentResult err = enter(na, noteChannel, &c);

    if (err != noErr)
        return err;
    if (note < 0 || velocity < 0 || velocity > 127)
        return leave(paramErr);
    /* A key is down once: striking it again ends the earlier note. */
    for (int i = 0; i < MAX_NOTES; ++i)
        if (c->notes[i].serial && c->notes[i].pitch == note)
            stop(c, &c->notes[i]);
    if (velocity)
        qt_na_note_on(noteChannel, note, velocity);
    return leave(noErr);
}

ComponentResult NAGetController(NoteAllocator na, NoteChannel noteChannel,
                                long controllerNumber, long *controllerValue)
{
    struct channel *c;
    ComponentResult err = enter(na, noteChannel, &c);

    if (err != noErr)
        return err;
    if (controllerNumber < 0 || controllerNumber >= CONTROLLERS)
        return leave(illegalControllerOSErr);
    if (!controllerValue)
        return leave(paramErr);
    *controllerValue = c->controllers[controllerNumber];
    return leave(noErr);
}

ComponentResult NASetController(NoteAllocator na, NoteChannel noteChannel,
                                long controllerNumber, long controllerValue)
{
    struct channel *c;
    ComponentResult err = enter(na, noteChannel, &c);

    if (err != noErr)
        return err;
    if (controllerNumber < 0 || controllerNumber >= CONTROLLERS)
        return leave(illegalControllerOSErr);
    qt_na_controller(noteChannel, controllerNumber, controllerValue);
    return leave(noErr);
}

ComponentResult NASetInstrumentNumber(NoteAllocator na,
                                      NoteChannel noteChannel,
                                      long instrumentNumber)
{
    struct channel *c;
    ComponentResult err = enter(na, noteChannel, &c);

    if (err != noErr)
        return err;
    if (!instrument_number(instrumentNumber))
        return leave(illegalInstrumentOSErr);
    c->instrument = instrumentNumber;
    qt_music_voice_instrument(&c->voice, c->instrument);
    return leave(noErr);
}

/* The built-in synthesizer stays the only music device. */
ComponentResult NARegisterMusicDevice(NoteAllocator na, OSType synthType,
                                      Str31 name,
                                      SynthesizerConnections *connections)
{
    (void)synthType; (void)name; (void)connections;
    return is_allocator(na) ? noErr : badComponentInstance;
}

/* There is no MIDI input device. */
ComponentResult NAGetDefaultMIDIInput(NoteAllocator na,
                                      SynthesizerConnections *sc)
{
    if (!is_allocator(na))
        return badComponentInstance;
    if (!sc)
        return paramErr;
    memset(sc, 0, sizeof(*sc));
    return midiManagerAbsentOSErr;
}

#endif
