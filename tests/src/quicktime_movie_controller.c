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

/* The movie controller over an in-memory sound movie: actions, the action
 * filter, keys, a click on the play button and the controller's rectangles.
 * No window is opened. */
#include <QuickTime/QuickTime.h>
#include <CarbonCore/MacErrors.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define SCALE 600
#define DURATION 1200

static unsigned char bytes[512];
static unsigned pos, checks, failures;

#define CHECK(x) do { ++checks; if (!(x)) { \
    ++failures; printf("FAIL %d %s\n", __LINE__, #x); \
} } while (0)

static void be32(unsigned off, uint32_t v)
{
    bytes[off] = v >> 24;
    bytes[off + 1] = v >> 16;
    bytes[off + 2] = v >> 8;
    bytes[off + 3] = v;
}

static unsigned atom(const char *type)
{
    unsigned p = pos;
    memcpy(bytes + pos + 4, type, 4);
    pos += 8;
    return p;
}

static void close_atom(unsigned p)
{
    be32(p, pos - p);
}

/* A movie atom: a movie header and one sound track without samples. */
static void fixture(void)
{
    unsigned m = atom("moov");
    unsigned h = atom("mvhd");
    be32(pos + 12, SCALE);
    be32(pos + 16, DURATION);
    pos += 100;
    close_atom(h);

    unsigned t = atom("trak");
    unsigned k = atom("tkhd");
    pos += 84;
    close_atom(k);
    unsigned md = atom("mdia");
    h = atom("mdhd");
    be32(pos + 12, 48000);
    be32(pos + 16, 96000);
    pos += 24;
    close_atom(h);
    h = atom("hdlr");
    memcpy(bytes + pos + 8, "soun", 4);
    pos += 24;
    close_atom(h);
    /* The importer wants a sample table: one with no samples in it. */
    unsigned minf = atom("minf");
    unsigned stbl = atom("stbl");
    h = atom("stsz");
    pos += 12;
    close_atom(h);
    close_atom(stbl);
    close_atom(minf);
    close_atom(md);
    close_atom(t);
    close_atom(m);
}

static int filter_calls, last_action, stops;
static Boolean swallow_play;

static Boolean filter(MovieController mc, short action, void *params,
                      long refCon)
{
    (void)mc;
    if (refCon != 42)
        return false;
    ++filter_calls;
    last_action = action;
    if (action == mcActionPlay && !params)
        ++stops;
    return swallow_play && action == mcActionPlay;
}

static Fixed rate_of(MovieController mc)
{
    Fixed rate = -1;

    if (MCDoAction(mc, mcActionGetPlayRate, &rate) != noErr)
        return -1;
    return rate;
}

int main(void)
{
    Movie movie = NULL;
    MovieController mc;
    MCActionFilterWithRefConUPP upp;
    Handle handle = NULL;
    Rect box, bounds;
    TimeRecord record = {0};
    SInt32 info = 0;
    Point where;
    short volume;
    Boolean flag;

    setvbuf(stdout, NULL, _IONBF, 0);
    fixture();
    if (EnterMovies() != noErr || PtrToHand(bytes, &handle, pos) != noErr)
        return 90;
    CHECK(NewMovieFromHandle(&movie, handle, newMovieActive, NULL) == noErr);
    DisposeHandle(handle);
    if (!movie)
        return 91;
    CHECK(PrerollMovie(movie, 0, 0x10000) == noErr);

    SetRect(&box, 10, 20, 210, 36);
    mc = NewMovieController(movie, &box, mcTopLeftMovie);
    if (!mc)
        return 92;
    CHECK(MCGetMovie(mc) == movie);
    CHECK(MCIsControllerAttached(mc) == 1);
    CHECK(MCGetVisible(mc) == 1);
    CHECK(MCGetControllerBoundsRect(mc, &bounds) == noErr);
    CHECK(EqualRect(&bounds, &box));
    CHECK(MCGetControllerInfo(mc, &info) == noErr);
    CHECK((info & mcInfoHasSound) && !(info & mcInfoIsPlaying));

    CHECK(MCDoAction(mc, mcActionPlay, (void *)0x10000) == noErr);
    CHECK(rate_of(mc) == 0x10000);
    usleep(200000);
    CHECK(MCIdle(mc) == noErr);
    CHECK(GetMovieTime(movie, NULL) > 0);
    CHECK(MCDoAction(mc, mcActionPlay, (void *)0) == noErr);
    CHECK(rate_of(mc) == 0);

    record.value.lo = SCALE;
    record.scale = SCALE;
    CHECK(MCDoAction(mc, mcActionGoToTime, &record) == noErr);
    CHECK(GetMovieTime(movie, NULL) == SCALE);
    CHECK(MCDoAction(mc, mcActionStep, (void *)-1) == noErr);
    CHECK(GetMovieTime(movie, NULL) < SCALE);

    /* mcActionSetVolume takes the volume in the parameter itself. */
    CHECK(MCDoAction(mc, mcActionSetVolume, (void *)0x80) == noErr);
    volume = 0;
    CHECK(MCDoAction(mc, mcActionGetVolume, &volume) == noErr);
    CHECK(volume == 0x80);
    CHECK(MCDoAction(mc, mcActionSetLooping, (void *)1) == noErr);
    flag = false;
    CHECK(MCDoAction(mc, mcActionGetLooping, &flag) == noErr && flag);
    CHECK(MCDoAction(mc, mcActionSetUseBadge, (void *)1) == noErr);
    flag = false;
    CHECK(MCDoAction(mc, mcActionGetUseBadge, &flag) == noErr && flag);
    CHECK(MCDoAction(mc, mcActionSetPlayEveryFrame, (void *)1) == noErr);
    flag = false;
    CHECK(MCDoAction(mc, mcActionGetPlayEveryFrame, &flag) == noErr && flag);

    /* Setting the selection's start empties it; the duration extends it. */
    record.value.lo = SCALE;
    CHECK(MCDoAction(mc, mcActionSetSelectionBegin, &record) == noErr);
    CHECK(MCDoAction(mc, mcActionSetSelectionDuration, &record) == noErr);
    record.value.lo = 0;
    CHECK(MCDoAction(mc, mcActionGetSelectionDuration, &record) == noErr);
    CHECK(record.value.lo == SCALE);
    CHECK(MCDoAction(mc, mcActionGetSelectionBegin, &record) == noErr);
    CHECK(record.value.lo == SCALE);

#if !__LP64__
    SetMoviePreferredVolume(movie, 0x40);
    CHECK(GetMoviePreferredVolume(movie) == 0x40);
    CHECK(MCSetClip(mc, NULL, NULL) == noErr);
#endif
    CHECK(MCDoAction(mc, 999, NULL) == badComponentSelector);
    CHECK(MCIsEditingEnabled(mc) == 0);

    /* Keys are off until enabled. */
    CHECK(MCKey(mc, ' ', 0) == 0);
    CHECK(rate_of(mc) == 0);
    CHECK(MCDoAction(mc, mcActionSetKeysEnabled, (void *)1) == noErr);
    CHECK(MCKey(mc, ' ', 0) == 1);
    CHECK(rate_of(mc) != 0);
    CHECK(MCKey(mc, ' ', 0) == 1);
    CHECK(rate_of(mc) == 0);

    /* A click on the play button, the mouse button already released. */
    where.h = box.left + 8;
    where.v = box.top + 8;
    CHECK(MCClick(mc, NULL, where, 0, 0) == 1);
    CHECK(rate_of(mc) != 0);
    CHECK(MCDoAction(mc, mcActionPlay, (void *)0) == noErr);

    upp = NewMCActionFilterWithRefConUPP(filter);
    CHECK(upp != NULL);
    CHECK(MCSetActionFilterWithRefCon(mc, upp, 42) == noErr);
    swallow_play = true;
    CHECK(MCDoAction(mc, mcActionPlay, (void *)0x10000) == noErr);
    CHECK(filter_calls == 1 && last_action == mcActionPlay);
    swallow_play = false;
    CHECK(rate_of(mc) == 0);

    /* The end of a movie that does not loop: the controller stops it with
     * mcActionPlay of rate 0, which the filter sees, and may take over. */
    CHECK(MCDoAction(mc, mcActionSetLooping, (void *)0) == noErr);
    record.value.lo = DURATION - 30;
    CHECK(MCDoAction(mc, mcActionGoToTime, &record) == noErr);
    CHECK(MCDoAction(mc, mcActionPlay, (void *)0x10000) == noErr);
    stops = 0;
    swallow_play = true;
    usleep(200000);
    CHECK(MCIdle(mc) == noErr);
    CHECK(stops == 1 && rate_of(mc) != 0);
    swallow_play = false;
    CHECK(MCIdle(mc) == noErr);
    CHECK(stops == 2 && rate_of(mc) == 0);
    CHECK(MCIdle(mc) == noErr);
    CHECK(stops == 2);

    CHECK(MCSetActionFilterWithRefCon(mc, NULL, 0) == noErr);
    DisposeMCActionFilterWithRefConUPP(upp);

    CHECK(MCSetControllerAttached(mc, false) == noErr);
    CHECK(MCIsControllerAttached(mc) == 0);
    SetRect(&bounds, 0, 100, 150, 116);
    CHECK(MCSetControllerBoundsRect(mc, &bounds) == noErr);
    SetRect(&box, 0, 0, 0, 0);
    CHECK(MCGetControllerBoundsRect(mc, &box) == noErr);
    CHECK(EqualRect(&bounds, &box));
    CHECK(MCSetVisible(mc, false) == noErr);
    CHECK(MCGetVisible(mc) == 0);

    DisposeMovieController(mc);
    DisposeMovie(movie);
    ExitMovies();
    printf("QT_MOVIE_CONTROLLER checks=%u failures=%u\n", checks, failures);
    return failures ? 1 : 0;
}
