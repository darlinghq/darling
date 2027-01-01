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

/* The movie controller (Inside Macintosh: QuickTime Components, chapter 2),
 * built on the public Movie Toolbox, QuickDraw and Toolbox calls: a bar with
 * a play/pause button and a time slider. Editing, badges, step buttons and
 * the speaker button are not implemented. Like the Movie Toolbox it serves,
 * it is not thread-safe.
 *
 * As on Mac OS, a movie controller is a component of type 'play': a program
 * finds and opens it with the Component Manager (or calls
 * NewMovieController, which does), and the MC functions are its requests. */

#include <QuickTime/QuickTime.h>

#if !__LP64__

#include <CarbonCore/Components.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/OSUtils.h>
#include <HIToolbox/MacWindows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "qt_controller.h"

static struct qt_controller *controllers;

static struct qt_controller *lookup(MovieController mc)
{
    struct qt_controller *c = controllers;

    while (c && c->instance != mc)
        c = c->next;
    return c;
}

/* The movie if it is still a movie, so a disposed one is not used. */
static Movie live_movie(const struct qt_controller *c)
{
    if (!c->movie || GetMovieTimeScale(c->movie) <= 0)
        return NULL;
    return c->movie;
}

/* Geometry. */

/* The control portion takes the bottom of the rectangle, and the movie the
 * rest of it. A rectangle lower than the bar leaves no room for the movie. */
static void split_rect(const Rect *r, Rect *movie_area, Rect *bar)
{
    short top = r->bottom - qtControllerHeight;

    if (top < r->top)
        top = r->top;
    SetRect(movie_area, r->left, r->top, r->right, top);
    SetRect(bar, r->left, top, r->right, top + qtControllerHeight);
}

static void layout(struct qt_controller *c, const Rect *r, SInt32 flags)
{
    if ((flags & mcTopLeftMovie) && (flags & mcScaleMovieToFit)) {
        /* The movie fills the rectangle and the controller goes outside. */
        c->movie_area = *r;
        SetRect(&c->bar, r->left, r->bottom, r->right,
                r->bottom + qtControllerHeight);
    } else {
        split_rect(r, &c->movie_area, &c->bar);
    }
}

/* The movie's own size, before the controller moves or scales it. */
static void measure_movie(struct qt_controller *c)
{
    Rect box;

    SetRect(&box, 0, 0, 0, 0);
    if (live_movie(c))
        GetMovieBox(c->movie, &box);
    c->movie_width = box.right - box.left;
    c->movie_height = box.bottom - box.top;
}

/* Where the movie is drawn: it fills the movie area (mcScaleMovieToFit), is
 * at its top left (mcTopLeftMovie), or is centred in it, at its own size. */
static void place_movie(struct qt_controller *c)
{
    Rect box = c->movie_area;

    if (!live_movie(c) || c->movie_width <= 0 || c->movie_height <= 0 ||
        !c->attached)
        return;
    if (!(c->placement & mcScaleMovieToFit)) {
        short h = c->movie_area.left, v = c->movie_area.top;

        if (!(c->placement & mcTopLeftMovie)) {
            h += (c->movie_area.right - h - c->movie_width) / 2;
            v += (c->movie_area.bottom - v - c->movie_height) / 2;
        }
        SetRect(&box, h, v, h + c->movie_width, v + c->movie_height);
    }
    SetMovieBox(c->movie, &box);
    UpdateMovie(c->movie);
}

static void bounds_of(const struct qt_controller *c, Rect *r)
{
    if (c->attached && !EmptyRect(&c->movie_area))
        UnionRect(&c->movie_area, &c->bar, r);
    else
        *r = c->bar;
}

static void button_rect(const struct qt_controller *c, Rect *r)
{
    SetRect(r, c->bar.left, c->bar.top,
            c->bar.left + qtControllerButtonWidth, c->bar.bottom);
}

static void slider_rect(const struct qt_controller *c, Rect *r)
{
    SetRect(r, c->bar.left + qtControllerButtonWidth + qtControllerSliderInset,
            c->bar.top, c->bar.right - qtControllerSliderInset, c->bar.bottom);
    if (r->right < r->left)
        r->right = r->left;
}

/* Drawing. */

static void invalidate(const struct qt_controller *c, const Rect *r)
{
    WindowRef window = GetWindowFromPort(c->port);

    if (window)
        InvalWindowRect(window, r);
}

static void draw(struct qt_controller *c)
{
    const RGBColor black = { 0, 0, 0 };
    const RGBColor face = { 0xCCCC, 0xCCCC, 0xCCCC };
    const RGBColor gray = { 0x8888, 0x8888, 0x8888 };
    Movie movie = live_movie(c);
    GrafPtr saved;
    PenState pen;
    RGBColor fore;
    Rect button, slider, groove, thumb;
    TimeValue time = 0, duration = 0;
    Boolean playing = false;
    short mid, x;

    if (movie) {
        time = GetMovieTime(movie, NULL);
        duration = GetMovieDuration(movie);
        playing = GetMovieRate(movie) != 0;
    }
    c->drawn_time = time;
    c->drawn_playing = playing;
    c->stale = false;
    if (!c->port || !c->visible)
        return;

    GetPort(&saved);
    SetPort(c->port);
    GetPenState(&pen);
    GetForeColor(&fore);
    PenNormal();

    RGBForeColor(&face);
    PaintRect(&c->bar);
    RGBForeColor(c->active ? &black : &gray);
    FrameRect(&c->bar);

    button_rect(c, &button);
    FrameRect(&button);
    mid = (button.top + button.bottom) / 2;
    if (playing) {
        Rect stripe;

        SetRect(&stripe, button.left + 4, button.top + 4,
                button.left + 7, button.bottom - 4);
        PaintRect(&stripe);
        OffsetRect(&stripe, 5, 0);
        PaintRect(&stripe);
    } else {
        /* A triangle pointing right, one column at a time. */
        for (x = 0; x < 8; ++x) {
            short half = (7 - x) / 2 + 1;

            MoveTo(button.left + 5 + x, mid - half);
            LineTo(button.left + 5 + x, mid + half - 1);
        }
    }

    slider_rect(c, &slider);
    if (slider.right - slider.left > qtControllerThumbWidth) {
        short span = slider.right - slider.left - qtControllerThumbWidth;

        SetRect(&groove, slider.left, mid - 2, slider.right, mid + 2);
        FrameRect(&groove);
        x = slider.left;
        if (duration > 0)
            x += (short)((int64_t)time * span / duration);
        SetRect(&thumb, x, slider.top + 3,
                x + qtControllerThumbWidth, slider.bottom - 3);
        PaintRect(&thumb);
    }

    RGBForeColor(&fore);
    SetPenState(&pen);
    QDFlushPortBuffer(c->port, NULL);
    SetPort(saved);
}

/* Draw only when the picture would differ. */
static void refresh(struct qt_controller *c)
{
    Movie movie = live_movie(c);

    if (c->stale ||
        (movie && (GetMovieTime(movie, NULL) != c->drawn_time ||
                   (GetMovieRate(movie) != 0) != c->drawn_playing)))
        draw(c);
}

static ComponentResult do_action(MovieController mc, short action,
                                 void *params);

/* Let the movie run, and handle the end of it. */
static void service(struct qt_controller *c)
{
    Movie movie = live_movie(c);
    Fixed rate;

    if (movie) {
        MoviesTask(movie, 0);
        rate = GetMovieRate(movie);
        if (rate != 0 && IsMovieDone(movie)) {
            if (c->looping && c->palindrome) {
                SetMovieRate(movie, -rate);
            } else if (c->looping) {
                SetMovieTimeValue(movie,
                                  rate > 0 ? 0 : GetMovieDuration(movie));
            } else {
                /* QUIRK: a movie that reaches its end is stopped by the
                 * controller sending itself mcActionPlay with rate 0, which
                 * the application's action filter sees first. The
                 * QuickTime documentation does not say so. Evidence:
                 * black-box observation of a filter around MCIdle on Mac OS
                 * X 10.14.4 (tier 2). A 68k program waits for this action to
                 * leave its movie. Tests: quicktime_movie_controller (the end
                 * of the movie), tests/m68k-classic/qtplay1. */
                MovieController mc = c->instance;

                do_action(mc, mcActionPlay, (void *)0);
                /* The filter may have disposed of the controller. */
                c = lookup(mc);
                if (!c)
                    return;
            }
        }
    }
    refresh(c);
}

/* Actions. */

static void set_active(struct qt_controller *c, Boolean active)
{
    c->active = active;
    draw(c);
}

/* One step, for a movie without video frames: a tenth of a second. */
static void step(Movie movie, long steps)
{
    TimeValue unit = GetMovieTimeScale(movie) / 10;
    TimeValue duration = GetMovieDuration(movie);
    int64_t time;

    if (unit < 1)
        unit = 1;
    if (steps == 0)
        steps = 1;
    SetMovieRate(movie, 0);
    time = GetMovieTime(movie, NULL) + (int64_t)steps * unit;
    if (time < 0)
        time = 0;
    if (time > duration)
        time = duration;
    SetMovieTimeValue(movie, (TimeValue)time);
}

static ComponentResult go_to_time(Movie movie, const TimeRecord *record)
{
    TimeScale scale = GetMovieTimeScale(movie);
    int64_t time;

    if (!record)
        return paramErr;
    time = (int64_t)(((uint64_t)(uint32_t)record->value.hi << 32) |
                     (uint32_t)record->value.lo);
    if (record->scale > 0 && record->scale != scale) {
        if (time > INT32_MAX || time < INT32_MIN)
            return paramErr;
        time = time * scale / record->scale;
    }
    if (time < 0)
        time = 0;
    if (time > INT32_MAX)
        time = INT32_MAX;
    SetMovieTimeValue(movie, (TimeValue)time);
    return noErr;
}

static ComponentResult perform(struct qt_controller *c, short action,
                               void *params)
{
    Movie movie = live_movie(c);

    switch (action) {
    case mcActionIdle:
        service(c);
        return noErr;
    case mcActionDraw:
        if (movie)
            UpdateMovie(movie);
        draw(c);
        return noErr;
    case mcActionActivate:
    case mcActionResume:
        set_active(c, true);
        return noErr;
    case mcActionDeactivate:
    case mcActionSuspend:
        set_active(c, false);
        return noErr;
    case mcActionMouseDown:
    case mcActionKey:
    case mcActionMovieClick:
    case mcActionControllerSizeChanged:
        /* Notifications for the filter; the caller does the work. */
        return noErr;
    case mcActionSetLooping:
        c->looping = (uintptr_t)params != 0;
        return noErr;
    case mcActionSetLoopIsPalindrome:
        c->palindrome = (uintptr_t)params != 0;
        return noErr;
    case mcActionSetKeysEnabled:
        c->keys_enabled = (uintptr_t)params != 0;
        return noErr;
    case mcActionSetPlaySelection:
        /* Movies have no selection here, so the flag is only kept. */
        c->play_selection = (uintptr_t)params != 0;
        return noErr;
    case mcActionSetFlags:
        c->flags = (SInt32)(intptr_t)params;
        return noErr;
    case mcActionSetUseBadge:
        /* No badge is drawn; the setting is kept for the caller. */
        c->use_badge = (uintptr_t)params != 0;
        return noErr;
    case mcActionSetPlayEveryFrame:
        c->play_every_frame = (uintptr_t)params != 0;
        return noErr;
    case mcActionSetSelectionBegin:
        if (!params)
            return paramErr;
        c->selection_begin = *(const TimeRecord *)params;
        c->selection_duration = c->selection_begin;
        c->selection_duration.value.hi = 0;
        c->selection_duration.value.lo = 0;
        return noErr;
    case mcActionSetSelectionDuration:
        if (!params)
            return paramErr;
        c->selection_duration = *(const TimeRecord *)params;
        return noErr;
    case mcActionGetSelectionBegin:
    case mcActionGetSelectionDuration:
        if (!params)
            return paramErr;
        *(TimeRecord *)params = action == mcActionGetSelectionBegin ?
            c->selection_begin : c->selection_duration;
        return noErr;
    case mcActionGetLooping:
    case mcActionGetLoopIsPalindrome:
    case mcActionGetKeysEnabled:
    case mcActionGetPlaySelection:
    case mcActionGetUseBadge:
    case mcActionGetPlayEveryFrame:
        if (!params)
            return paramErr;
        *(Boolean *)params =
            action == mcActionGetLooping ? c->looping :
            action == mcActionGetLoopIsPalindrome ? c->palindrome :
            action == mcActionGetKeysEnabled ? c->keys_enabled :
            action == mcActionGetUseBadge ? c->use_badge :
            action == mcActionGetPlayEveryFrame ? c->play_every_frame :
            c->play_selection;
        return noErr;
    case mcActionGetFlags:
        if (!params)
            return paramErr;
        *(long *)params = c->flags;
        return noErr;
    case mcActionPlay:
    case mcActionGoToTime:
    case mcActionStep:
    case mcActionSetVolume:
    case mcActionGetVolume:
    case mcActionGetPlayRate:
        break;
    default:
        return badComponentSelector;
    }

    /* The remaining actions need a movie. */
    if (!movie)
        return invalidMovie;
    switch (action) {
    case mcActionPlay:
        SetMovieRate(movie, (Fixed)(intptr_t)params);
        break;
    case mcActionGoToTime: {
        ComponentResult err = go_to_time(movie, params);

        if (err != noErr)
            return err;
        break;
    }
    case mcActionStep:
        step(movie, (long)(intptr_t)params);
        break;
    case mcActionSetVolume:
        /* The parameter is the volume itself, not its address. */
        SetMovieVolume(movie, (short)(intptr_t)params);
        break;
    case mcActionGetVolume:
        if (!params)
            return paramErr;
        *(short *)params = GetMovieVolume(movie);
        return noErr;
    case mcActionGetPlayRate:
        if (!params)
            return paramErr;
        *(Fixed *)params = GetMovieRate(movie);
        return noErr;
    }
    refresh(c);
    return noErr;
}

/* Every action passes the application's filter first. A filter that returns
 * true has dealt with the action. */
static ComponentResult do_action(MovieController mc, short action,
                                 void *params)
{
    struct qt_controller *c = lookup(mc);
    Boolean handled = false;

    if (!c)
        return badComponentInstance;
    if (c->filter_with_refcon)
        handled = c->filter_with_refcon(mc, action, params, c->refcon);
    else if (c->filter)
        handled = c->filter(mc, &action, params);
    if (handled)
        return noErr;
    /* The filter may have disposed of the controller. */
    c = lookup(mc);
    if (!c)
        return noErr;
    return perform(c, action, params);
}

#if !__LP64__
ComponentResult MCSetClip(MovieController mc, RgnHandle theClip,
                          RgnHandle movieClip)
{
    if (!lookup(mc))
        return badComponentInstance;
    /* Only removing the clipping is supported: nothing is clipped here. */
    return theClip || movieClip ? badComponentSelector : noErr;
}
#endif

ComponentResult MCDoAction(MovieController mc, short action, void *params)
{
    return do_action(mc, action, params);
}

/* Lifecycle and movie. */

static void movie_natural_rect(Movie movie, Point where, short width,
                               Rect *r)
{
    Rect box;

    SetRect(&box, 0, 0, 0, 0);
    GetMovieBox(movie, &box);
    if (box.right > box.left)
        width = box.right - box.left;
    SetRect(r, where.h, where.v, where.h + width,
            where.v + (box.bottom - box.top) + qtControllerHeight);
}

/* The controller draws where its movie does: in the port it is given, and
 * the movie is moved there too. */
static void use_port(struct qt_controller *c, CGrafPtr port)
{
    if (!port)
        GetPort(&port);
    c->port = port;
    if (live_movie(c))
        SetMovieGWorld(c->movie, port, NULL);
    c->stale = true;
}

static void controller_free(struct qt_controller *c)
{
    struct qt_controller **slot = &controllers;

    while (*slot && *slot != c)
        slot = &(*slot)->next;
    if (*slot)
        *slot = c->next;
    free(c);
}

MovieController NewMovieController(Movie theMovie, const Rect *movieRect,
                                   SInt32 someFlags)
{
    struct qt_controller *c;
    MovieController mc;
    CGrafPtr port = NULL;

    if (!movieRect || !theMovie || GetMovieTimeScale(theMovie) <= 0)
        return NULL;
    mc = OpenDefaultComponent(MovieControllerComponentType, 0);
    c = lookup(mc);
    if (!c)
        return NULL;
    c->movie = theMovie;
    c->visible = (someFlags & mcNotVisible) == 0;
    c->placement = someFlags;
    layout(c, movieRect, someFlags);
    measure_movie(c);
    GetMovieGWorld(theMovie, &port, NULL);
    use_port(c, port);
    place_movie(c);
    draw(c);
    return mc;
}

void DisposeMovieController(MovieController mc)
{
    if (lookup(mc))
        CloseComponent(mc);
}

ComponentResult MCNewAttachedController(MovieController mc, Movie theMovie,
                                        WindowRef movieWindow, Point where)
{
    struct qt_controller *c = lookup(mc);

    if (!c)
        return badComponentInstance;
    c->attached = true;
    return MCSetMovie(mc, theMovie, movieWindow, where);
}

TimeValue MCGetCurrentTime(MovieController mc, TimeScale *scale)
{
    struct qt_controller *c = lookup(mc);
    Movie movie = c ? live_movie(c) : NULL;

    if (scale)
        *scale = movie ? GetMovieTimeScale(movie) : 0;
    return movie ? GetMovieTime(movie, NULL) : 0;
}

ComponentResult MCSetMovie(MovieController mc, Movie theMovie,
                           WindowRef movieWindow, Point where)
{
    struct qt_controller *c = lookup(mc);
    Rect r;
    short width;

    if (!c)
        return badComponentInstance;
    if (theMovie && GetMovieTimeScale(theMovie) <= 0)
        return invalidMovie;
    c->movie = theMovie;
    c->stale = true;
    measure_movie(c);
    if (theMovie) {
        width = c->bar.right - c->bar.left;
        if (width <= 0)
            width = qtControllerDefaultWidth;
        movie_natural_rect(theMovie, where, width, &r);
        split_rect(&r, &c->movie_area, &c->bar);
        use_port(c, movieWindow ? GetWindowPort(movieWindow) : NULL);
        place_movie(c);
    }
    draw(c);
    return noErr;
}

ComponentResult MCRemoveMovie(MovieController mc)
{
    Point origin = { 0, 0 };

    return MCSetMovie(mc, NULL, NULL, origin);
}

Movie MCGetIndMovie(MovieController mc, short index)
{
    struct qt_controller *c = lookup(mc);

    return c && index == 0 ? c->movie : NULL;
}

ComponentResult MCMovieChanged(MovieController mc, Movie theMovie)
{
    struct qt_controller *c = lookup(mc);

    if (!c)
        return badComponentInstance;
    if (!theMovie || theMovie != c->movie)
        return invalidMovie;
    c->stale = true;
    service(c);
    return noErr;
}

/* Events. */

ComponentResult MCIdle(MovieController mc)
{
    if (!lookup(mc))
        return badComponentInstance;
    return do_action(mc, mcActionIdle, NULL);
}

/* Whether the window is the one the controller draws in. A port that is not
 * a window's cannot be told apart, so every window is accepted. */
static Boolean own_window(const struct qt_controller *c, WindowRef window)
{
    WindowRef mine = GetWindowFromPort(c->port);

    return !mine || !window || window == mine;
}

ComponentResult MCDraw(MovieController mc, WindowRef window)
{
    struct qt_controller *c = lookup(mc);

    if (!c)
        return badComponentInstance;
    if (!own_window(c, window))
        return 0;
    do_action(mc, mcActionDraw, window);
    return 1;
}

ComponentResult MCActivate(MovieController mc, WindowRef window,
                           Boolean activate)
{
    struct qt_controller *c = lookup(mc);

    if (!c)
        return badComponentInstance;
    if (!own_window(c, window))
        return 0;
    do_action(mc, activate ? mcActionActivate : mcActionDeactivate, NULL);
    return 1;
}

/* Follow the mouse while the button is held, then report where it is. */
static Point track_mouse(Point where)
{
    while (StillDown())
        GetMouse(&where);
    return where;
}

static void slide_to(MovieController mc, Point where)
{
    struct qt_controller *c = lookup(mc);
    Movie movie = c ? live_movie(c) : NULL;
    TimeRecord record = {0};
    Rect slider;
    int32_t span, offset;

    if (!movie)
        return;
    slider_rect(c, &slider);
    span = slider.right - slider.left - qtControllerThumbWidth;
    if (span <= 0)
        return;
    offset = where.h - slider.left - qtControllerThumbWidth / 2;
    if (offset < 0)
        offset = 0;
    if (offset > span)
        offset = span;
    record.value.lo =
        (UInt32)((int64_t)GetMovieDuration(movie) * offset / span);
    record.scale = GetMovieTimeScale(movie);
    do_action(mc, mcActionGoToTime, &record);
}

static void toggle_play(MovieController mc)
{
    struct qt_controller *c = lookup(mc);
    Movie movie = c ? live_movie(c) : NULL;
    Fixed rate = 0;

    if (!movie)
        return;
    if (GetMovieRate(movie) == 0)
        rate = GetMoviePreferredRate(movie);
    do_action(mc, mcActionPlay, (void *)(intptr_t)rate);
}

/* A click at a point in the local coordinates of the controller's port.
 * The button and the movie image act when the button is released over
 * them; the slider follows the mouse. */
static Boolean click(MovieController mc, Point where)
{
    struct qt_controller *c = lookup(mc);
    Rect button, slider, area;
    GrafPtr saved;
    Boolean in_movie;

    if (!c || !live_movie(c))
        return false;
    button_rect(c, &button);
    slider_rect(c, &slider);
    area = c->movie_area;
    in_movie = PtInRect(where, &area);
    if (!in_movie && !(c->visible && PtInRect(where, &c->bar)))
        return false;

    GetPort(&saved);
    SetPort(c->port);
    if (in_movie || PtInRect(where, &button)) {
        const Rect target = in_movie ? area : button;

        if (PtInRect(track_mouse(where), &target))
            toggle_play(mc);
    } else if (PtInRect(where, &slider)) {
        slide_to(mc, where);
        while (StillDown()) {
            GetMouse(&where);
            slide_to(mc, where);
            c = lookup(mc);
            if (!c)
                break;
            service(c);
        }
    }
    SetPort(saved);
    return true;
}

ComponentResult MCClick(MovieController mc, WindowRef window, Point where,
                        SInt32 when, SInt32 modifiers)
{
    struct qt_controller *c = lookup(mc);

    (void)when;
    (void)modifiers;
    if (!c)
        return badComponentInstance;
    if (!own_window(c, window))
        return 0;
    return click(mc, where);
}

static void change_volume(MovieController mc, int delta)
{
    struct qt_controller *c = lookup(mc);
    Movie movie = c ? live_movie(c) : NULL;
    int volume;

    if (!movie)
        return;
    volume = GetMovieVolume(movie) + delta;
    if (volume < 0)
        volume = 0;
    if (volume > 0x100) /* full volume */
        volume = 0x100;
    do_action(mc, mcActionSetVolume, (void *)(intptr_t)volume);
}

/* Space and Return start and stop the movie, the left and right arrows step
 * it, and the up and down arrows change the volume. */
ComponentResult MCKey(MovieController mc, SInt8 key, SInt32 modifiers)
{
    struct qt_controller *c = lookup(mc);

    (void)modifiers;
    if (!c)
        return badComponentInstance;
    if (!c->keys_enabled || !live_movie(c))
        return 0;
    switch (key) {
    case ' ':
    case 0x0D: /* Return */
        toggle_play(mc);
        return 1;
    case 0x1C: /* left arrow */
    case 0x1D: /* right arrow */
        do_action(mc, mcActionStep, (void *)(intptr_t)(key == 0x1C ? -1 : 1));
        return 1;
    case 0x1E: /* up arrow */
    case 0x1F: /* down arrow */
        change_volume(mc, key == 0x1E ? 0x20 : -0x20);
        return 1;
    }
    return 0;
}

ComponentResult MCIsPlayerEvent(MovieController mc, const EventRecord *e)
{
    struct qt_controller *c = lookup(mc);
    EventRecord event;
    WindowRef window = NULL;
    GrafPtr saved;
    Point where;
    Boolean mine;

    if (!c)
        return badComponentInstance;
    if (!e)
        return paramErr;
    event = *e;
    mine = GetWindowFromPort(c->port) != NULL;

    switch (event.what) {
    case nullEvent:
        do_action(mc, mcActionIdle, NULL);
        return 0;
    case updateEvt:
        /* The application still updates its window, and may paint over
         * the controller: draw now and again at the next idle time. */
        if (own_window(c, (WindowRef)event.message)) {
            do_action(mc, mcActionDraw, (void *)event.message);
            c = lookup(mc);
            if (c)
                c->stale = true;
        }
        return 0;
    case activateEvt:
        if (own_window(c, (WindowRef)event.message))
            do_action(mc, (event.modifiers & activeFlag) ?
                      mcActionActivate : mcActionDeactivate, NULL);
        return 0;
    case osEvt:
        if (((event.message >> 24) & 0xFF) == suspendResumeMessage)
            do_action(mc, (event.message & resumeFlag) ?
                      mcActionResume : mcActionSuspend, NULL);
        return 0;
    case mouseDown:
        if (!c->port)
            return 0;
        if (mine && (FindWindow(event.where, &window) != inContent ||
                     window != GetWindowFromPort(c->port)))
            return 0;
        where = event.where;
        GetPort(&saved);
        SetPort(c->port);
        GlobalToLocal(&where);
        SetPort(saved);
        if (!(c->visible && PtInRect(where, &c->bar)) &&
            !PtInRect(where, &c->movie_area))
            return 0;
        do_action(mc, mcActionMouseDown, &event);
        return click(mc, where);
    case keyDown:
    case autoKey:
        if (!c->keys_enabled || (event.modifiers & cmdKey))
            return 0;
        do_action(mc, mcActionKey, &event);
        return MCKey(mc, (SInt8)(event.message & charCodeMask),
                     event.modifiers) == 1;
    }
    return 0;
}

/* Action filters. A UPP is the function pointer itself. */

ComponentResult MCSetActionFilter(MovieController mc, MCActionFilterUPP filter)
{
    struct qt_controller *c = lookup(mc);

    if (!c)
        return badComponentInstance;
    c->filter = filter;
    c->filter_with_refcon = NULL;
    return noErr;
}

ComponentResult MCSetActionFilterWithRefCon(MovieController mc,
    MCActionFilterWithRefConUPP filter, long refCon)
{
    struct qt_controller *c = lookup(mc);

    if (!c)
        return badComponentInstance;
    c->filter_with_refcon = filter;
    c->filter = NULL;
    c->refcon = refCon;
    return noErr;
}

MCActionFilterUPP NewMCActionFilterUPP(MCActionFilterProcPtr proc)
{
    return proc;
}

MCActionFilterWithRefConUPP NewMCActionFilterWithRefConUPP(
    MCActionFilterWithRefConProcPtr proc)
{
    return proc;
}

void DisposeMCActionFilterUPP(MCActionFilterUPP upp)
{
    (void)upp;
}

void DisposeMCActionFilterWithRefConUPP(MCActionFilterWithRefConUPP upp)
{
    (void)upp;
}

/* Geometry and state. */

/* Draw again after a change, having had the window repaint what the
 * controller covered before. */
static void moved(struct qt_controller *c, const Rect *old)
{
    Rect now;

    bounds_of(c, &now);
    if (!EqualRect(old, &now)) {
        invalidate(c, old);
        invalidate(c, &now);
    }
    draw(c);
}

ComponentResult MCSetControllerBoundsRect(MovieController mc,
                                          const Rect *bounds)
{
    struct qt_controller *c = lookup(mc);
    Rect old;

    if (!c)
        return badComponentInstance;
    if (!bounds)
        return paramErr;
    bounds_of(c, &old);
    if (c->attached)
        split_rect(bounds, &c->movie_area, &c->bar);
    else
        SetRect(&c->bar, bounds->left, bounds->top, bounds->right,
                bounds->top + qtControllerHeight);
    place_movie(c);
    moved(c, &old);
    /* The bar has one height. */
    if (bounds->bottom - bounds->top < qtControllerHeight ||
        (!c->attached && bounds->bottom - bounds->top != qtControllerHeight))
        return controllerBoundsNotExact;
    return noErr;
}

ComponentResult MCGetControllerBoundsRect(MovieController mc, Rect *bounds)
{
    struct qt_controller *c = lookup(mc);

    if (!c)
        return badComponentInstance;
    if (!bounds)
        return paramErr;
    bounds_of(c, bounds);
    return noErr;
}

/* The caller disposes of the region. */
RgnHandle MCGetControllerBoundsRgn(MovieController mc)
{
    struct qt_controller *c = lookup(mc);
    RgnHandle region;
    Rect r;

    if (!c)
        return NULL;
    region = NewRgn();
    if (region) {
        bounds_of(c, &r);
        RectRgn(region, &r);
    }
    return region;
}

/* The part of the window the movie and its controller occupy. The caller
 * disposes of the region. */
RgnHandle MCGetWindowRgn(MovieController mc, WindowRef window)
{
    struct qt_controller *c = lookup(mc);
    RgnHandle region, bar;

    if (!c || !own_window(c, window))
        return NULL;
    region = NewRgn();
    if (!region)
        return NULL;
    RectRgn(region, &c->movie_area);
    if (c->visible) {
        bar = NewRgn();
        if (bar) {
            RectRgn(bar, &c->bar);
            UnionRgn(region, bar, region);
            DisposeRgn(bar);
        }
    }
    return region;
}

ComponentResult MCPositionController(MovieController mc, const Rect *movieRect,
                                     const Rect *controllerRect,
                                     SInt32 someFlags)
{
    struct qt_controller *c = lookup(mc);
    Rect old;

    if (!c)
        return badComponentInstance;
    if (!movieRect)
        return paramErr;
    bounds_of(c, &old);
    if (c->attached) {
        layout(c, movieRect, someFlags);
    } else {
        c->movie_area = *movieRect;
        if (controllerRect) {
            short top = (controllerRect->top + controllerRect->bottom -
                         qtControllerHeight) / 2;

            SetRect(&c->bar, controllerRect->left, top,
                    controllerRect->right, top + qtControllerHeight);
        }
    }
    c->placement = someFlags;
    place_movie(c);
    if (someFlags & mcPositionDontInvalidate)
        draw(c);
    else
        moved(c, &old);
    return noErr;
}

ComponentResult MCSetControllerPort(MovieController mc, CGrafPtr port)
{
    struct qt_controller *c = lookup(mc);

    if (!c)
        return badComponentInstance;
    use_port(c, port);
    draw(c);
    return noErr;
}

CGrafPtr MCGetControllerPort(MovieController mc)
{
    struct qt_controller *c = lookup(mc);

    return c ? c->port : NULL;
}

ComponentResult MCSetVisible(MovieController mc, Boolean visible)
{
    struct qt_controller *c = lookup(mc);

    if (!c)
        return badComponentInstance;
    if (c->visible != (visible != 0)) {
        c->visible = visible != 0;
        invalidate(c, &c->bar);
        draw(c);
    }
    return noErr;
}

ComponentResult MCGetVisible(MovieController mc)
{
    struct qt_controller *c = lookup(mc);

    return c ? c->visible : badComponentInstance;
}

ComponentResult MCSetControllerAttached(MovieController mc, Boolean attach)
{
    struct qt_controller *c = lookup(mc);
    Rect old;

    if (!c)
        return badComponentInstance;
    bounds_of(c, &old);
    if (attach && !c->attached) {
        /* Put the bar back under the movie. */
        SetRect(&c->bar, c->movie_area.left, c->movie_area.bottom,
                c->movie_area.right,
                c->movie_area.bottom + qtControllerHeight);
    }
    c->attached = attach != 0;
    moved(c, &old);
    return noErr;
}

ComponentResult MCIsControllerAttached(MovieController mc)
{
    struct qt_controller *c = lookup(mc);

    return c ? c->attached : badComponentInstance;
}

ComponentResult MCGetControllerInfo(MovieController mc, SInt32 *someFlags)
{
    struct qt_controller *c = lookup(mc);
    Movie movie;
    SInt32 flags = 0;

    if (!c)
        return badComponentInstance;
    if (!someFlags)
        return paramErr;
    movie = live_movie(c);
    if (movie) {
        if (GetMovieIndTrackType(movie, 1, SoundMediaType,
                                 movieTrackMediaType))
            flags |= mcInfoHasSound;
        if (GetMovieRate(movie) != 0)
            flags |= mcInfoIsPlaying;
    }
    if (c->looping)
        flags |= mcInfoIsLooping;
    if (c->looping && c->palindrome)
        flags |= mcInfoIsInPalindrome;
    *someFlags = flags;
    return noErr;
}

ComponentResult MCEnableEditing(MovieController mc, Boolean enabled)
{
    if (!lookup(mc))
        return badComponentInstance;
    /* Editing through the controller is not implemented. */
    return enabled ? editingNotAllowed : noErr;
}

ComponentResult MCIsEditingEnabled(MovieController mc)
{
    return lookup(mc) ? 0 : badComponentInstance;
}

/* The component. */

/* The request codes the component serves, for CallComponentCanDo. */
static Boolean serves(SInt16 what)
{
    switch (what) {
    case kComponentOpenSelect:
    case kComponentCloseSelect:
    case kComponentCanDoSelect:
    case kComponentVersionSelect:
    case kMCSetMovieSelect:
    case kMCRemoveMovieSelect:
    case kMCGetIndMovieSelect:
    case kMCIsPlayerEventSelect:
    case kMCSetActionFilterSelect:
    case kMCDoActionSelect:
    case kMCSetControllerAttachedSelect:
    case kMCIsControllerAttachedSelect:
    case kMCSetControllerPortSelect:
    case kMCGetControllerPortSelect:
    case kMCGetVisibleSelect:
    case kMCSetVisibleSelect:
    case kMCGetControllerBoundsRectSelect:
    case kMCSetControllerBoundsRectSelect:
    case kMCGetControllerBoundsRgnSelect:
    case kMCGetWindowRgnSelect:
    case kMCMovieChangedSelect:
    case kMCGetCurrentTimeSelect:
    case kMCNewAttachedControllerSelect:
    case kMCDrawSelect:
    case kMCActivateSelect:
    case kMCIdleSelect:
    case kMCKeySelect:
    case kMCClickSelect:
    case kMCEnableEditingSelect:
    case kMCIsEditingEnabledSelect:
#if !__LP64__
    case kMCSetClipSelect:
#endif
    case kMCPositionControllerSelect:
    case kMCGetControllerInfoSelect:
    case kMCSetActionFilterWithRefConSelect:
        return true;
    default:
        return false;
    }
}

static Point point_argument(long value)
{
    Point p;

    memcpy(&p, &value, sizeof(p));
    return p;
}

static ComponentResult controller_entry(ComponentParameters *params,
                                               Handle storage)
{
    /* 32-bit ComponentParameters: the arguments last first, then the
     * instance. */
    const int count = params->paramSize / (int)sizeof(long);
    const MovieController mc = (MovieController)params->params[count];
    long a[4] = { 0 };

    for (int i = 0; i < count && i < 4; i++)
        a[i] = params->params[count - 1 - i];

    switch (params->what) {
    case kComponentOpenSelect: {
        struct qt_controller *c = calloc(1, sizeof(*c));

        if (!c)
            return memFullErr;
        c->instance = mc;
        c->attached = true;
        c->active = true;
        c->visible = true;
        c->next = controllers;
        controllers = c;
        SetComponentInstanceStorage(mc, (Handle)c);
        return noErr;
    }
    case kComponentCloseSelect:
        if (storage && lookup(mc) == (struct qt_controller *)storage)
            controller_free((struct qt_controller *)storage);
        return noErr;
    case kComponentCanDoSelect:
        /* The request number is in the high half on PowerPC. */
#ifdef __ppc__
        return serves((SInt16)(a[0] >> 16));
#else
        return serves((SInt16)a[0]);
#endif
    case kComponentVersionSelect:
        return 0x00020001;
    case kMCSetMovieSelect:
        return MCSetMovie(mc, (Movie)a[0], (WindowRef)a[1],
                          point_argument(a[2]));
    case kMCRemoveMovieSelect:
        return MCRemoveMovie(mc);
    case kMCGetIndMovieSelect:
        return (ComponentResult)MCGetIndMovie(mc, (short)a[0]);
    case kMCIsPlayerEventSelect:
        return MCIsPlayerEvent(mc, (const EventRecord *)a[0]);
    case kMCSetActionFilterSelect:
        return MCSetActionFilter(mc, (MCActionFilterUPP)a[0]);
    case kMCDoActionSelect:
        return MCDoAction(mc, (short)a[0], (void *)a[1]);
    case kMCSetControllerAttachedSelect:
        return MCSetControllerAttached(mc, (Boolean)a[0]);
    case kMCIsControllerAttachedSelect:
        return MCIsControllerAttached(mc);
    case kMCSetControllerPortSelect:
        return MCSetControllerPort(mc, (CGrafPtr)a[0]);
    case kMCGetControllerPortSelect:
        return (ComponentResult)MCGetControllerPort(mc);
    case kMCGetVisibleSelect:
        return MCGetVisible(mc);
    case kMCSetVisibleSelect:
        return MCSetVisible(mc, (Boolean)a[0]);
    case kMCGetControllerBoundsRectSelect:
        return MCGetControllerBoundsRect(mc, (Rect *)a[0]);
    case kMCSetControllerBoundsRectSelect:
        return MCSetControllerBoundsRect(mc, (const Rect *)a[0]);
    case kMCGetControllerBoundsRgnSelect:
        return (ComponentResult)MCGetControllerBoundsRgn(mc);
    case kMCGetWindowRgnSelect:
        return (ComponentResult)MCGetWindowRgn(mc, (WindowRef)a[0]);
    case kMCMovieChangedSelect:
        return MCMovieChanged(mc, (Movie)a[0]);
    case kMCGetCurrentTimeSelect:
        return MCGetCurrentTime(mc, (TimeScale *)a[0]);
    case kMCNewAttachedControllerSelect:
        return MCNewAttachedController(mc, (Movie)a[0], (WindowRef)a[1],
                                       point_argument(a[2]));
    case kMCDrawSelect:
        return MCDraw(mc, (WindowRef)a[0]);
    case kMCActivateSelect:
        return MCActivate(mc, (WindowRef)a[0], (Boolean)a[1]);
    case kMCIdleSelect:
        return MCIdle(mc);
    case kMCKeySelect:
        return MCKey(mc, (SInt8)a[0], (SInt32)a[1]);
    case kMCClickSelect:
        return MCClick(mc, (WindowRef)a[0], point_argument(a[1]),
                       (SInt32)a[2], (SInt32)a[3]);
    case kMCEnableEditingSelect:
        return MCEnableEditing(mc, (Boolean)a[0]);
    case kMCIsEditingEnabledSelect:
        return MCIsEditingEnabled(mc);
#if !__LP64__
    case kMCSetClipSelect:
        return MCSetClip(mc, (RgnHandle)a[0], (RgnHandle)a[1]);
#endif
    case kMCPositionControllerSelect:
        return MCPositionController(mc, (const Rect *)a[0],
                                    (const Rect *)a[1], (SInt32)a[2]);
    case kMCGetControllerInfoSelect:
        return MCGetControllerInfo(mc, (SInt32 *)a[0]);
    case kMCSetActionFilterWithRefConSelect:
        return MCSetActionFilterWithRefCon(mc,
            (MCActionFilterWithRefConUPP)a[0], a[1]);
    default:
        return badComponentSelector;
    }
}

/* A program may look for the controller before any other call into
 * QuickTime. */
__attribute__((constructor))
static void register_controller(void)
{
    ComponentDescription description = { MovieControllerComponentType, 0,
                                         'appl', 0, 0 };

    RegisterComponent(&description, controller_entry, registerComponentGlobal,
                      NULL, NULL, NULL);
}

/* Movie Toolbox playback calls over the in-memory movies. */

/* The whole movie is already in memory. */
OSErr PrerollMovie(Movie theMovie, TimeValue time, Fixed rate)
{
    (void)rate;
    if (GetMovieTimeScale(theMovie) <= 0)
        return GetMoviesError();
    return time < 0 ? paramErr : noErr;
}

/* The handle holds a movie atom, with its sample data if it has any. */
OSErr NewMovieFromHandle(Movie *theMovie, Handle h, short newMovieFlags,
                         Boolean *dataRefWasChanged)
{
    PointerDataRefRecord record;
    Handle data_ref = NULL;
    OSErr err;
    char state;

    if (theMovie)
        *theMovie = NULL;
    if (!theMovie || !h || !*h)
        return paramErr;
    if (newMovieFlags & ~(newMovieActive | newMovieDontResolveDataRefs |
                          newMovieDontAskUnresolvedDataRefs |
                          newMovieDontAutoAlternates))
        return paramErr;
    state = HGetState(h);
    HLock(h);
    record.data = *h;
    record.dataLength = GetHandleSize(h);
    err = PtrToHand(&record, &data_ref, sizeof(record));
    if (err == noErr) {
        err = NewMovieFromDataRef(theMovie, 0, NULL, data_ref,
                                  PointerDataHandlerSubType);
        DisposeHandle(data_ref);
    }
    HSetState(h, state);
    if (err == noErr) {
        SetMovieActive(*theMovie, (newMovieFlags & newMovieActive) != 0);
        if (dataRefWasChanged)
            *dataRefWasChanged = false;
    }
    return err;
}

#endif
