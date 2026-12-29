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

/* Time bases and their callback events (Inside Macintosh: QuickTime,
 * chapter 2, "Movie Toolbox": "Time Base Functions" and "Time Base Callback
 * Functions"). Only the time base of a movie exists: its time is the movie
 * time and its rate the movie rate.
 *
 * A callback event happens once: when it has been called, the callback
 * stays allocated and is not called again until CallMeWhen schedules it
 * anew. There is no interrupt time here, so every callback, also one of
 * type callBackAtInterrupt or callBackAtDeferredTask, is called while the
 * movie is serviced (MoviesTask), never from another thread. */

#include <stdlib.h>

#include <CarbonCore/MacErrors.h>

#include "qt_timebase.h"

#if !__LP64__
#include "qt_time_math.h"

struct TimeBaseRecord {
    struct qt_timeline *timeline;
    void (*sync)(void *owner);
    void *owner;
    struct TimeBaseRecord *next;
};

struct CallBackRecord {
    TimeBase base;
    short type;
    Boolean scheduled;
    Boolean pending;
    QTCallBackUPP proc;
    long ref_con;
    long param1, param2, param3;
    /* What the time base looked like when the callback was scheduled or
     * last looked at. */
    int32_t position;
    int32_t scale;
    Fixed rate;
    uint32_t jumps;
    struct CallBackRecord *next;
};

/* Every time base and callback that exists: what the caller hands in is
 * matched against these lists before it is used. */
static struct TimeBaseRecord *time_bases;
static struct CallBackRecord *callbacks;

static int timebase_live(TimeBase tb)
{
    struct TimeBaseRecord *b;
    if (!tb)
        return 0;
    for (b = time_bases; b; b = b->next)
        if (b == tb)
            return 1;
    return 0;
}

static int callback_live(QTCallBack cb)
{
    struct CallBackRecord *c;
    if (!cb)
        return 0;
    for (c = callbacks; c; c = c->next)
        if (c == cb)
            return 1;
    return 0;
}

static short event_type(const struct CallBackRecord *cb)
{
    return cb->type & ~(callBackAtInterrupt | callBackAtDeferredTask);
}

static void remember(struct CallBackRecord *cb, const struct qt_timeline *t)
{
    cb->position = t->position;
    cb->scale = t->scale;
    cb->rate = t->rate;
    cb->jumps = t->jumps;
}

/* A time in the timeline's units; 0 if it cannot be converted. */
static int to_timeline(const struct qt_timeline *t, int64_t value,
                       int32_t scale, int64_t *out)
{
    if (scale == t->scale) {
        *out = value;
        return 1;
    }
    return qt_time_convert(value, scale, t->scale, out);
}

static int rate_matches(long flags, Fixed trigger, Fixed rate)
{
    if (flags == triggerRateChange)
        return 1;
    /* The header defines triggerRateNotEqual as the three comparison flags
     * together; read as a set of flags that would match every rate, so it
     * is taken as the one condition its name gives. */
    if ((flags & triggerRateNotEqual) == triggerRateNotEqual)
        return rate != trigger;
    return ((flags & triggerRateLT) && rate < trigger) ||
           ((flags & triggerRateGT) && rate > trigger) ||
           ((flags & triggerRateEqual) && rate == trigger);
}

/* Whether the event of a scheduled callback happened since it was last
 * looked at. The time moves continuously between two looks, except that a
 * jump (the time being set) may have happened in between: then the time is
 * taken to have moved from where the last jump put it. */
static int event_happened(const struct CallBackRecord *cb,
                          const struct qt_timeline *t)
{
    int64_t from, target;
    int32_t now = t->position;
    int jumped = cb->jumps != t->jumps;

    if (jumped)
        from = t->jump_position;
    else if (!to_timeline(t, cb->position, cb->scale, &from))
        from = now;

    switch (event_type(cb)) {
    case callBackAtTime:
        if (!to_timeline(t, cb->param2, cb->param3 > 0 ? cb->param3 : t->scale,
                         &target))
            return 0;
        return ((cb->param1 & triggerTimeFwd) && from < target && now >= target) ||
               ((cb->param1 & triggerTimeBwd) && from > target && now <= target);
    case callBackAtRate:
        return t->rate != cb->rate &&
               rate_matches(cb->param1, (Fixed)cb->param2, t->rate);
    case callBackAtTimeJump:
        return jumped;
    case callBackAtExtremes:
        return ((cb->param1 & triggerAtStart) && from > t->begin && now <= t->begin) ||
               ((cb->param1 & triggerAtStop) && from < t->end && now >= t->end);
    default:
        return 0;
    }
}

/* Calls the callbacks that are due, one at a time: a callback may change
 * the lists, so they are searched again after each call. */
static void call_pending(void)
{
    for (;;) {
        struct CallBackRecord *cb;
        for (cb = callbacks; cb && !cb->pending; cb = cb->next)
            ;
        if (!cb)
            return;
        cb->pending = false;
        if (cb->proc)
            cb->proc(cb, cb->ref_con);
    }
}

TimeBase qt_timebase_new(struct qt_timeline *timeline,
                         void (*sync)(void *owner), void *owner)
{
    struct TimeBaseRecord *tb = calloc(1, sizeof(*tb));
    if (!tb)
        return NULL;
    tb->timeline = timeline;
    tb->sync = sync;
    tb->owner = owner;
    tb->next = time_bases;
    time_bases = tb;
    return tb;
}

void qt_timebase_service(TimeBase tb)
{
    struct CallBackRecord *cb;
    const struct qt_timeline *t;

    if (!timebase_live(tb))
        return;
    tb->sync(tb->owner);
    t = tb->timeline;
    for (cb = callbacks; cb; cb = cb->next) {
        if (cb->base != tb || !cb->scheduled)
            continue;
        if (event_happened(cb, t)) {
            cb->scheduled = false;
            cb->pending = true;
        }
        remember(cb, t);
    }
    call_pending();
}

void qt_timebase_dispose(TimeBase tb)
{
    struct TimeBaseRecord **slot;
    struct CallBackRecord *cb;

    for (slot = &time_bases; *slot && *slot != tb; slot = &(*slot)->next)
        ;
    if (!*slot)
        return;
    *slot = tb->next;
    for (cb = callbacks; cb; cb = cb->next) {
        if (cb->base != tb)
            continue;
        cb->base = NULL;
        if (cb->scheduled && event_type(cb) == callBackAtTimeBaseDisposed)
            cb->pending = true;
        cb->scheduled = false;
    }
    free(tb);
    call_pending();
}

TimeValue GetTimeBaseTime(TimeBase tb, TimeScale s, TimeRecord *tr)
{
    int64_t value;
    const struct qt_timeline *t;

    if (!timebase_live(tb) || s <= 0) {
        qt_movies_set_error(paramErr);
        return 0;
    }
    tb->sync(tb->owner);
    t = tb->timeline;
    if (!qt_time_convert(t->position, t->scale, s, &value)) {
        qt_movies_set_error(paramErr);
        return 0;
    }
    if (tr) {
        tr->value.hi = (SInt32)(value >> 32);
        tr->value.lo = (UInt32)value;
        tr->scale = s;
        tr->base = tb;
    }
    qt_movies_set_error(noErr);
    return (TimeValue)value;
}

Fixed GetTimeBaseRate(TimeBase tb)
{
    if (!timebase_live(tb)) {
        qt_movies_set_error(paramErr);
        return 0;
    }
    tb->sync(tb->owner);
    qt_movies_set_error(noErr);
    return tb->timeline->rate;
}

QTCallBack NewCallBack(TimeBase tb, short cbType)
{
    struct CallBackRecord *cb;
    short type = cbType & ~(callBackAtInterrupt | callBackAtDeferredTask);

    if (!timebase_live(tb) || type < callBackAtTime ||
        type > callBackAtTimeBaseDisposed) {
        qt_movies_set_error(paramErr);
        return NULL;
    }
    cb = calloc(1, sizeof(*cb));
    if (!cb) {
        qt_movies_set_error(memFullErr);
        return NULL;
    }
    cb->base = tb;
    cb->type = cbType;
    cb->next = callbacks;
    callbacks = cb;
    qt_movies_set_error(noErr);
    return cb;
}

void DisposeCallBack(QTCallBack cb)
{
    struct CallBackRecord **slot;

    for (slot = &callbacks; *slot && *slot != cb; slot = &(*slot)->next)
        ;
    if (!cb || !*slot) {
        qt_movies_set_error(paramErr);
        return;
    }
    *slot = cb->next;
    free(cb);
    qt_movies_set_error(noErr);
}

short GetCallBackType(QTCallBack cb)
{
    if (!callback_live(cb)) {
        qt_movies_set_error(paramErr);
        return 0;
    }
    qt_movies_set_error(noErr);
    return cb->type;
}

TimeBase GetCallBackTimeBase(QTCallBack cb)
{
    if (!callback_live(cb)) {
        qt_movies_set_error(paramErr);
        return NULL;
    }
    qt_movies_set_error(noErr);
    return cb->base;
}

OSErr CallMeWhen(QTCallBack cb, QTCallBackUPP callBackProc, long refCon,
                 long param1, long param2, long param3)
{
    if (!callback_live(cb) || !cb->base) {
        qt_movies_set_error(paramErr);
        return paramErr;
    }
    cb->base->sync(cb->base->owner);
    remember(cb, cb->base->timeline);
    cb->proc = callBackProc;
    cb->ref_con = refCon;
    cb->param1 = param1;
    cb->param2 = param2;
    cb->param3 = param3;
    cb->pending = false;
    cb->scheduled = true;
    qt_movies_set_error(noErr);
    return noErr;
}

void CancelCallBack(QTCallBack cb)
{
    if (!callback_live(cb)) {
        qt_movies_set_error(paramErr);
        return;
    }
    cb->scheduled = false;
    cb->pending = false;
    qt_movies_set_error(noErr);
}

/* On Mac OS X a universal procedure pointer is the routine itself. */
QTCallBackUPP NewQTCallBackUPP(QTCallBackProcPtr userRoutine)
{
    return userRoutine;
}

void DisposeQTCallBackUPP(QTCallBackUPP userUPP)
{
    (void)userUPP;
}

void InvokeQTCallBackUPP(QTCallBack cb, long refCon, QTCallBackUPP userUPP)
{
    userUPP(cb, refCon);
}
#endif
