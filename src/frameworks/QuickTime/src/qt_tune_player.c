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

/* The Tune Player component (QuickTime Music Architecture, "Tune Player
 * Component"): plays sequences of music events on note channels of the Note
 * Allocator. One thread does the timing of every tune player and calls the
 * program's procedures, without holding the lock. */

#include <QuickTime/QuickTimeMusic.h>

#if !__LP64__

#include "qt_music_events.h"
#include "qt_note_allocator.h"

#include <CarbonCore/MacErrors.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MAX_NOTES = 256, MAX_CALLS = 32, DEFAULT_TIME_SCALE = 600 };
/* The longest sequence read while looking for the end marker. */
enum { MAX_SEQUENCE = 1 << 24 };

struct part {
    uint16_t number;
    NoteChannel channel;
};

struct segment {
    unsigned long *tune;
    size_t length;                /* bytes */
    struct qt_music_events events;
    double start, end;            /* in time units */
    double rate;
    unsigned long flags;
    TuneCallBackUPP done;
    long refCon;
};

/* A note that is on: on a note channel, or (channel NULL) one that the
 * program's play procedure was told of. */
struct note {
    NoteChannel channel;
    uint32_t serial;              /* of the channel's note */
    uint64_t off;                 /* when it ends */
    unsigned long event[2];       /* with no velocity */
    long seed;
};

/* A call to the program, made after the lock is released. */
struct call {
    TuneCallBackUPP done;
    TunePlayCallBackUPP play;
    TuneStatus status;
    unsigned long *event;         /* NULL: the copy below */
    unsigned long copy[2];
    long seed, refCon;
};

struct calls {
    struct call items[MAX_CALLS];
    size_t count;
};

struct tune_player {
    ComponentInstance allocator;
    struct part parts[QT_MUSIC_MAX_PARTS];
    size_t part_count;
    TunePlayCallBackUPP play;
    long play_refCon, seed;
    struct segment queue[kTuneQueueDepth];
    size_t queued;                /* queue[0] is playing */
    double position;              /* time units, when clock was current */
    uint64_t clock;
    size_t cursor;
    struct note notes[MAX_NOTES];
    size_t note_count;
    double volume;
    Fixed fixed_volume;
    SInt32 scale;
    struct tune_player *next;
};

static struct tune_player *players;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static Boolean thread_started;

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static NoteChannel channel_of_part(const struct tune_player *p, uint16_t part)
{
    for (size_t i = 0; i < p->part_count; ++i)
        if (p->parts[i].number == part)
            return p->parts[i].channel;
    return NULL;
}

/* The words of a note event without its velocity. */
static void silent_note(const unsigned long *event, unsigned long copy[2])
{
    const uint8_t *data = (const uint8_t *)event;
    uint8_t *out = (uint8_t *)copy;
    Boolean extended = data[0] >> 4 == 9;

    copy[0] = copy[1] = 0;
    memcpy(out, data, extended ? 8 : 4);
    if (extended) {               /* bits 22..28 of the second word */
        out[4] &= 0xe0;
        out[5] &= 0x3f;
    } else {                      /* bits 11..17 */
        out[1] &= 0xfc;
        out[2] &= 0x07;
    }
}

static void end_note(struct tune_player *p, size_t index, struct calls *calls)
{
    struct note *n = &p->notes[index];

    if (n->channel) {
        qt_na_note_off(n->channel, n->serial);
    } else if (p->play && calls) {
        struct call *call = &calls->items[calls->count++];

        *call = (struct call){ .play = p->play, .seed = n->seed,
                               .refCon = p->play_refCon };
        memcpy(call->copy, n->event, sizeof(call->copy));
    }
    p->notes[index] = p->notes[--p->note_count];
}

/* End the notes that are due at time due, as far as there is room for the
 * calls. Returns 0 when some are left. */
static int end_notes(struct tune_player *p, uint64_t due, struct calls *calls)
{
    for (size_t i = p->note_count; i-- > 0; ) {
        if (p->notes[i].off > due)
            continue;
        if (!p->notes[i].channel && calls && calls->count == MAX_CALLS)
            return 0;
        end_note(p, i, calls);
    }
    return 1;
}

static void stop_all(struct tune_player *p)
{
    while (p->note_count)
        end_note(p, p->note_count - 1, NULL);
    for (size_t i = 0; i < p->queued; ++i)
        qt_music_events_free(&p->queue[i].events);
    p->queued = 0;
}

static void begin(struct tune_player *p, uint64_t at)
{
    struct segment *s = &p->queue[0];

    p->position = s->start;
    p->clock = at;
    if (!(s->flags & kTuneQuickStart))
        for (size_t i = 0; i < p->part_count; ++i)
            qt_na_reset_controllers(p->parts[i].channel);
    for (p->cursor = 0; p->cursor < s->events.count; ++p->cursor) {
        const struct qt_music_event *e = &s->events.items[p->cursor];

        if (e->time >= s->start)
            break;
        if (e->kind == QT_MUSIC_CONTROL && !(s->flags & kTuneQuickStart))
            qt_na_controller(channel_of_part(p, e->part), e->controller,
                             e->value);
    }
}

static void start_note(struct tune_player *p, NoteChannel channel,
                       const struct qt_music_event *e, unsigned long *event,
                       uint64_t off, struct calls *calls)
{
    struct note note = { .channel = channel, .off = off };

    if (p->note_count == MAX_NOTES)
        return;
    if (channel) {
        note.serial = qt_na_note_on(channel, e->pitch, e->velocity);
        if (!note.serial)
            return;
    } else {
        note.seed = ++p->seed;
        silent_note(event, note.event);
        calls->items[calls->count++] = (struct call){
            .play = p->play, .event = event, .seed = note.seed,
            .refCon = p->play_refCon };
    }
    p->notes[p->note_count++] = note;
}

static void fill_status(const struct tune_player *p, TuneStatus *status)
{
    memset(status, 0, sizeof(*status));
    status->queueCount = p->queued;
    status->queueSpots = kTuneQueueDepth - p->queued;
    if (!p->queued)
        return;

    const struct segment *s = &p->queue[0];
    size_t offset = p->cursor < s->events.count
                        ? s->events.items[p->cursor].offset : s->length - 4;
    double total = 0;

    for (size_t i = 0; i < p->queued; ++i)
        total += p->queue[i].end - p->queue[i].start;
    status->tune = s->tune;
    status->tunePtr = s->tune + offset / 4;
    status->time = (SInt32)p->position;
    status->queueTime = (SInt32)total;
}

/* Play what the time has reached. */
static void advance(struct tune_player *p, uint64_t now, struct calls *calls)
{
    if (!end_notes(p, now, calls) || !p->queued)
        return;

    struct segment *s = &p->queue[0];
    double per_second = s->rate * p->scale;
    double position = p->position;

    if (now > p->clock)
        position += (double)(now - p->clock) * 1e-9 * per_second;

    while (p->cursor < s->events.count) {
        const struct qt_music_event *e = &s->events.items[p->cursor];

        if (e->time > position || e->time > s->end)
            break;
        if (e->time == s->end && (s->flags & kTuneExcludeEdgeNotes))
            break;

        NoteChannel channel = channel_of_part(p, e->part);
        /* TuneSetNoteChannels: parts above the channels are the program's. */
        Boolean program = !channel && p->play && e->part > p->part_count;
        unsigned long *event = s->tune + e->offset / 4;

        if (program && calls->count == MAX_CALLS)
            break;
        ++p->cursor;
        if (e->kind == QT_MUSIC_NOTE) {
            if (channel || program) {
                double left = e->time + e->duration - position;
                uint64_t off = now + (left > 0 ? left / per_second * 1e9 : 0);

                start_note(p, channel, e, event, off, calls);
            }
        } else if (channel) {
            qt_na_controller(channel, e->controller, e->value);
        } else if (program) {
            calls->items[calls->count++] = (struct call){
                .play = p->play, .event = event, .seed = ++p->seed,
                .refCon = p->play_refCon };
        }
    }
    p->position = position < s->end ? position : s->end;
    p->clock = now;
    if (position < s->end)
        return;

    /* The sequence is over, once everything up to its end has been sent. */
    if (p->cursor < s->events.count && s->events.items[p->cursor].time < s->end)
        return;
    if (!(s->flags & kTuneDontClipNotes) && !end_notes(p, UINT64_MAX, calls))
        return;

    uint64_t ended = now - (uint64_t)((position - s->end) / per_second * 1e9);

    if ((s->flags & kTuneLoopUntil) && p->queued == 1 && s->end > s->start) {
        begin(p, ended);
        return;
    }
    if (s->done) {
        if (calls->count == MAX_CALLS)
            return;
        struct call *call = &calls->items[calls->count++];

        *call = (struct call){ .done = s->done, .refCon = s->refCon };
        fill_status(p, &call->status);
    }
    qt_music_events_free(&s->events);
    memmove(p->queue, p->queue + 1, --p->queued * sizeof(p->queue[0]));
    if (p->queued)
        begin(p, ended);
}

static void *player(void *unused)
{
    static struct calls calls;    /* this thread's alone */

    (void)unused;
    pthread_setname_np("com.apple.QuickTime.tune");
    pthread_mutex_lock(&qt_na_lock);
    for (;;) {
        uint64_t now = now_ns();
        Boolean busy = 0;

        calls.count = 0;
        for (struct tune_player *p = players; p; p = p->next) {
            /* end_note adds to the calls: only with room for one. */
            if (calls.count == MAX_CALLS) {
                busy = 1;
                break;
            }
            advance(p, now, &calls);
            busy |= p->queued || p->note_count;
        }
        if (calls.count) {
            pthread_mutex_unlock(&qt_na_lock);
            for (size_t i = 0; i < calls.count; ++i) {
                struct call *c = &calls.items[i];

                if (c->done)
                    c->done(&c->status, c->refCon);
                else
                    c->play(c->event ? c->event : c->copy, c->seed, c->refCon);
            }
            pthread_mutex_lock(&qt_na_lock);
        } else if (busy) {
            const struct timespec tick = { 0, 2000000 };
            pthread_cond_timedwait_relative_np(&wake, &qt_na_lock, &tick);
        } else {
            pthread_cond_wait(&wake, &qt_na_lock);
        }
    }
    return NULL;
}

static void wake_player(void)
{
    if (!thread_started) {
        pthread_t thread;
        if (pthread_create(&thread, NULL, player, NULL) == 0) {
            pthread_detach(thread);
            thread_started = 1;
        }
    }
    pthread_cond_signal(&wake);
}

static void dispose_channels(struct tune_player *p)
{
    stop_all(p);
    for (size_t i = 0; i < p->part_count; ++i)
        qt_na_channel_dispose(p->parts[i].channel);
    p->part_count = 0;
    p->play = NULL;
}

/* ---- the component ---------------------------------------------------- */

enum { TUNE_MAGIC = 'qttu' };

struct storage {
    OSType magic;
    struct tune_player *player;
};

static ComponentResult entry(ComponentParameters *params, Handle storage)
{
    ComponentInstance self = (ComponentInstance)params->params[0];

    switch (params->what) {
    case kComponentOpenSelect: {
        struct tune_player *p = calloc(1, sizeof(*p));
        Handle h = NewHandleClear(sizeof(struct storage));

        if (!p || !h) {
            free(p);
            if (h)
                DisposeHandle(h);
            return memFullErr;
        }
        p->volume = 1;
        p->fixed_volume = 0x10000;
        p->scale = DEFAULT_TIME_SCALE;
        *(struct storage *)*h = (struct storage){ TUNE_MAGIC, p };
        SetComponentInstanceStorage(self, h);
        pthread_mutex_lock(&qt_na_lock);
        p->next = players;
        players = p;
        pthread_mutex_unlock(&qt_na_lock);
        return noErr;
    }
    case kComponentCloseSelect: {
        if (!storage)
            return noErr;

        struct tune_player *p = (*(struct storage *)*storage).player;

        pthread_mutex_lock(&qt_na_lock);
        dispose_channels(p);
        for (struct tune_player **slot = &players; *slot;
             slot = &(*slot)->next) {
            if (*slot == p) {
                *slot = p->next;
                break;
            }
        }
        pthread_mutex_unlock(&qt_na_lock);
        if (p->allocator)
            CloseComponent(p->allocator);
        free(p);
        DisposeHandle(storage);
        return noErr;
    }
    case kComponentVersionSelect:
        return 0x00010000;
    default:
        return badComponentSelector;
    }
}

__attribute__((constructor))
static void register_component(void)
{
    ComponentDescription description = { kTunePlayerType, 0, 'appl', 0, 0 };

    RegisterComponent(&description, entry, registerComponentGlobal, NULL,
                      NULL, NULL);
}

static struct tune_player *player_of(TunePlayer tp)
{
    Handle h = GetComponentInstanceStorage(tp);

    if (!h || GetHandleSize(h) != sizeof(struct storage) ||
        (*(struct storage *)*h).magic != TUNE_MAGIC)
        return NULL;
    return (*(struct storage *)*h).player;
}

NoteAllocator TuneGetNoteAllocator(TunePlayer tp)
{
    struct tune_player *p = player_of(tp);

    if (!p)
        return NULL;
    if (!p->allocator)
        p->allocator = OpenDefaultComponent(kNoteAllocatorType, 0);
    return p->allocator;
}

/* ---- note channels ---------------------------------------------------- */

static ComponentResult set_header(TunePlayer tp, const unsigned long *header,
                                  size_t limit)
{
    struct qt_music_part parts[QT_MUSIC_MAX_PARTS];
    struct tune_player *p = player_of(tp);
    ComponentResult result = noErr;

    if (!p)
        return badComponentInstance;
    if (!header)
        return paramErr;

    size_t length = qt_music_sequence_length((const uint8_t *)header, limit,
                                             NULL);
    if (!length)
        return tuneParseOSErr;

    size_t count = qt_music_parse_header((const uint8_t *)header, length,
                                         parts);
    NoteAllocator allocator = TuneGetNoteAllocator(tp);

    if (!allocator)
        return memFullErr;
    pthread_mutex_lock(&qt_na_lock);
    dispose_channels(p);
    for (size_t i = 0; i < count; ++i) {
        NoteChannel channel = qt_na_channel_new(allocator,
                                                parts[i].gm_number);
        if (!channel) {
            result = memFullErr;
            break;
        }
        qt_na_tune_volume(channel, p->volume);
        p->parts[p->part_count++] = (struct part){ parts[i].number, channel };
    }
    pthread_mutex_unlock(&qt_na_lock);
    return result;
}

ComponentResult TuneSetHeader(TunePlayer tp, unsigned long *header)
{
    return set_header(tp, header, MAX_SEQUENCE);
}

ComponentResult TuneSetHeaderWithSize(TunePlayer tp, unsigned long *header,
                                      unsigned long size)
{
    return set_header(tp, header, size);
}

ComponentResult TuneSetNoteChannels(TunePlayer tp, unsigned long count,
                                    NoteChannel *noteChannelList,
                                    TunePlayCallBackUPP playCallBackProc,
                                    long refCon)
{
    struct tune_player *p = player_of(tp);

    if (!p)
        return badComponentInstance;
    if (count > QT_MUSIC_MAX_PARTS || (count && !noteChannelList))
        return paramErr;
    pthread_mutex_lock(&qt_na_lock);
    for (size_t i = 0; i < count; ++i) {
        if (!qt_na_channel_valid(noteChannelList[i])) {
            pthread_mutex_unlock(&qt_na_lock);
            return illegalNoteChannelOSErr;
        }
    }
    /* The channels held until now are disposed of, except those assigned
     * again. */
    stop_all(p);
    for (size_t i = 0; i < p->part_count; ++i) {
        size_t j = 0;

        while (j < count && noteChannelList[j] != p->parts[i].channel)
            ++j;
        if (j == count)
            qt_na_channel_dispose(p->parts[i].channel);
    }
    p->part_count = count;
    for (size_t i = 0; i < count; ++i) {
        p->parts[i] = (struct part){ i + 1, noteChannelList[i] };
        qt_na_tune_volume(noteChannelList[i], p->volume);
    }
    p->play = playCallBackProc;
    p->play_refCon = refCon;
    pthread_mutex_unlock(&qt_na_lock);
    return noErr;
}

/* Returns the number of parts; parts count from 1. */
ComponentResult TuneGetIndexedNoteChannel(TunePlayer tp, long i,
                                          NoteChannel *nc)
{
    struct tune_player *p = player_of(tp);

    if (!p)
        return badComponentInstance;
    pthread_mutex_lock(&qt_na_lock);
    ComponentResult result = p->part_count;
    if (i < 0 || (size_t)i > p->part_count || (i && !nc))
        result = paramErr;
    else if (i)
        *nc = p->parts[i - 1].channel;
    pthread_mutex_unlock(&qt_na_lock);
    return result;
}

ComponentResult TunePreroll(TunePlayer tp)
{
    struct tune_player *p = player_of(tp);

    if (!p)
        return badComponentInstance;
    pthread_mutex_lock(&qt_na_lock);
    for (size_t i = 0; i < p->part_count; ++i)
        qt_na_channel_start(p->parts[i].channel);
    pthread_mutex_unlock(&qt_na_lock);
    return noErr;
}

/* Preroll reserves nothing that could be given up. */
ComponentResult TuneUnroll(TunePlayer tp)
{
    return player_of(tp) ? noErr : badComponentInstance;
}

/* ---- playing ---------------------------------------------------------- */

/* Read a sequence, which ends in an end marker. */
static ComponentResult read_tune(unsigned long *tune, struct segment *s,
                                 double *duration)
{
    memset(s, 0, sizeof(*s));
    s->tune = tune;
    if (!tune)
        return paramErr;
    s->length = qt_music_sequence_length((const uint8_t *)tune, MAX_SEQUENCE,
                                         duration);
    if (!s->length)
        return tuneParseOSErr;
    if (qt_music_parse_sample((const uint8_t *)tune, s->length, 0,
                              &s->events) != 0) {
        qt_music_events_free(&s->events);
        return memFullErr;
    }
    return noErr;
}

ComponentResult TuneQueue(TunePlayer tp, unsigned long *tune, Fixed tuneRate,
                          unsigned long tuneStartPosition,
                          unsigned long tuneStopPosition,
                          unsigned long queueFlags,
                          TuneCallBackUPP callBackProc, long refCon)
{
    struct tune_player *p = player_of(tp);
    struct segment s;
    double duration;

    if (!p)
        return badComponentInstance;
    if (tuneRate <= 0)
        return paramErr;

    ComponentResult err = read_tune(tune, &s, &duration);

    if (err != noErr)
        return err;
    s.rate = tuneRate / 65536.0;
    s.flags = queueFlags;
    s.done = callBackProc;
    s.refCon = refCon;
    /* 0 and 0xFFFFFFFF play all of it. */
    s.end = tuneStopPosition && tuneStopPosition < duration
                ? tuneStopPosition : duration;
    s.start = (queueFlags & kTuneQuickStart) ? 0 : tuneStartPosition;
    if (s.start > s.end)
        s.start = s.end;

    pthread_mutex_lock(&qt_na_lock);
    if (queueFlags & kTuneStartNow)
        stop_all(p);
    if (p->queued == kTuneQueueDepth) {
        pthread_mutex_unlock(&qt_na_lock);
        qt_music_events_free(&s.events);
        return tunePlayerFullOSErr;
    }
    for (size_t i = 0; i < p->part_count; ++i)
        qt_na_channel_start(p->parts[i].channel);
    p->queue[p->queued++] = s;
    if (p->queued == 1)
        begin(p, now_ns());
    wake_player();
    pthread_mutex_unlock(&qt_na_lock);
    return noErr;
}

ComponentResult TuneStop(TunePlayer tp, long stopFlags)
{
    struct tune_player *p = player_of(tp);

    if (!p)
        return badComponentInstance;
    if (stopFlags)
        return paramErr;
    pthread_mutex_lock(&qt_na_lock);
    stop_all(p);
    pthread_mutex_unlock(&qt_na_lock);
    return noErr;
}

/* The notes that are on at a position are started and left on, until
 * TuneStop. */
ComponentResult TuneInstant(TunePlayer tp, unsigned long *tune,
                            unsigned long tunePosition)
{
    struct tune_player *p = player_of(tp);
    struct segment s;

    if (!p)
        return badComponentInstance;

    ComponentResult err = read_tune(tune, &s, NULL);

    if (err != noErr)
        return err;
    pthread_mutex_lock(&qt_na_lock);
    stop_all(p);
    for (size_t i = 0; i < s.events.count; ++i) {
        const struct qt_music_event *e = &s.events.items[i];
        NoteChannel channel = channel_of_part(p, e->part);

        if (e->time > tunePosition)
            break;
        if (!channel)
            continue;
        if (e->kind == QT_MUSIC_CONTROL)
            qt_na_controller(channel, e->controller, e->value);
        else if (e->time + e->duration > tunePosition)
            start_note(p, channel, e, NULL, UINT64_MAX, NULL);
    }
    pthread_mutex_unlock(&qt_na_lock);
    qt_music_events_free(&s.events);
    return noErr;
}

ComponentResult TuneGetStatus(TunePlayer tp, TuneStatus *status)
{
    struct tune_player *p = player_of(tp);

    if (!p)
        return badComponentInstance;
    if (!status)
        return paramErr;
    pthread_mutex_lock(&qt_na_lock);
    fill_status(p, status);
    pthread_mutex_unlock(&qt_na_lock);
    return noErr;
}

ComponentResult TuneSetVolume(TunePlayer tp, Fixed volume)
{
    struct tune_player *p = player_of(tp);

    if (!p)
        return badComponentInstance;
    pthread_mutex_lock(&qt_na_lock);
    p->fixed_volume = volume < 0 ? 0 : volume > 0x10000 ? 0x10000 : volume;
    p->volume = p->fixed_volume / 65536.0;
    for (size_t i = 0; i < p->part_count; ++i)
        qt_na_tune_volume(p->parts[i].channel, p->volume);
    pthread_mutex_unlock(&qt_na_lock);
    return noErr;
}

ComponentResult TuneGetVolume(TunePlayer tp)
{
    struct tune_player *p = player_of(tp);

    return p ? p->fixed_volume : badComponentInstance;
}

ComponentResult TuneSetTimeScale(TunePlayer tp, SInt32 scale)
{
    struct tune_player *p = player_of(tp);

    if (!p)
        return badComponentInstance;
    if (scale <= 0)
        return paramErr;
    pthread_mutex_lock(&qt_na_lock);
    if (p->queued) {
        uint64_t now = now_ns();

        if (now > p->clock)
            p->position += (double)(now - p->clock) * 1e-9 *
                           p->queue[0].rate * p->scale;
        p->clock = now;
    }
    p->scale = scale;
    pthread_mutex_unlock(&qt_na_lock);
    return noErr;
}

ComponentResult TuneGetTimeScale(TunePlayer tp, SInt32 *scale)
{
    struct tune_player *p = player_of(tp);

    if (!p)
        return badComponentInstance;
    if (!scale)
        return paramErr;
    *scale = p->scale;
    return noErr;
}

/* Time bases are not implemented. */
ComponentResult TuneGetTimeBase(TunePlayer tp, TimeBase *tb)
{
    if (!player_of(tp))
        return badComponentInstance;
    if (tb)
        *tb = NULL;
    return unimpErr;
}

ComponentResult TuneSetSoundLocalization(TunePlayer tp, Handle data)
{
    (void)data;
    return player_of(tp) ? noErr : badComponentInstance;
}

/* ---- procedure pointers ----------------------------------------------- */

TuneCallBackUPP NewTuneCallBackUPP(TuneCallBackProcPtr userRoutine)
{
    return userRoutine;
}

void DisposeTuneCallBackUPP(TuneCallBackUPP userUPP)
{
    (void)userUPP;
}

void InvokeTuneCallBackUPP(const TuneStatus *status, long refCon,
                           TuneCallBackUPP userUPP)
{
    userUPP(status, refCon);
}

TunePlayCallBackUPP NewTunePlayCallBackUPP(TunePlayCallBackProcPtr userRoutine)
{
    return userRoutine;
}

void DisposeTunePlayCallBackUPP(TunePlayCallBackUPP userUPP)
{
    (void)userUPP;
}

void InvokeTunePlayCallBackUPP(unsigned long *event, long seed, long refCon,
                               TunePlayCallBackUPP userUPP)
{
    userUPP(event, seed, refCon);
}

#endif
