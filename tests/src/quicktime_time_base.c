/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* The time base of a movie and its callback events, through the public
 * Movie Toolbox calls (Inside Macintosh: QuickTime, chapter 2, "Time Base
 * Functions", "Time Base Callback Functions"): the time base reads the
 * movie time and rate, a scheduled callback is called once when its event
 * happens while the movie is serviced, and not again until it is
 * scheduled anew. The movie is generated here (a movie header with one
 * empty sound track, time scale 600, duration 300 = half a second). */
#include <QuickTime/QuickTime.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Files.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define SCALE 600
#define DURATION 300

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

static unsigned payload(unsigned n)
{
    unsigned p = pos;
    pos += n;
    return p;
}

static void fixture(void)
{
    memset(bytes, 0, sizeof(bytes));
    pos = 0;
    unsigned m = atom("moov");
    unsigned h = atom("mvhd");
    unsigned p = payload(100);
    be32(p + 12, SCALE);
    be32(p + 16, DURATION);
    close_atom(h);

    unsigned t = atom("trak");
    unsigned k = atom("tkhd");
    payload(84);
    close_atom(k);
    unsigned md = atom("mdia");
    h = atom("mdhd");
    p = payload(24);
    be32(p + 12, 48000);
    be32(p + 16, 24000);
    close_atom(h);
    h = atom("hdlr");
    p = payload(24);
    memcpy(bytes + p + 8, "soun", 4);
    close_atom(h);
    unsigned f = atom("minf");
    unsigned s = atom("stbl");
    unsigned z = atom("stsz");
    p = payload(12);
    be32(p + 4, 2);
    be32(p + 8, 24000);
    close_atom(z);
    close_atom(s);
    close_atom(f);
    close_atom(md);
    close_atom(t);
    close_atom(m);
}

static void sleep_ms(long ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

/* What the callbacks saw. */
static struct {
    int calls;
    QTCallBack cb;
    long ref_con;
    TimeValue time;
} seen[8];

static Movie movie;

static void note(QTCallBack cb, long refCon)
{
    if (refCon < 0 || refCon >= 8)
        return;
    seen[refCon].calls++;
    seen[refCon].cb = cb;
    seen[refCon].ref_con = refCon;
    seen[refCon].time = movie ? GetMovieTime(movie, NULL) : -1;
}

/* A callback that disposes of the movie it belongs to. */
static void dispose_movie(QTCallBack cb, long refCon)
{
    note(cb, refCon);
    DisposeMovie(movie);
    movie = NULL;
}

static void reset(void)
{
    memset(seen, 0, sizeof(seen));
}

/* Service the movie until it is done, at most 5 seconds. */
static int play_out(Movie m)
{
    int i;
    for (i = 0; i < 500; i++) {
        MoviesTask(m, 0);
        if (IsMovieDone(m))
            return 1;
        sleep_ms(10);
    }
    return 0;
}

static Movie open_movie(const char *path)
{
    Movie m = NULL;
    short fork = -1, id = 0;
    Boolean changed = 1;
    FSRef ref;

    if (FSPathMakeRef((const UInt8 *)path, &ref, NULL) != noErr ||
        FSOpenFork(&ref, 0, NULL, fsRdPerm, &fork) != noErr)
        return NULL;
    if (NewMovieFromFile(&m, fork, &id, NULL, 0, &changed) != noErr)
        m = NULL;
    FSCloseFork(fork);
    return m;
}

int main(void)
{
    char path[] = "/tmp/qt-timebase-XXXXXX";
    TimeBase tb;
    TimeRecord tr;
    QTCallBack at, stop, rate, jump, back, cancelled, gone, self;

    setvbuf(stdout, NULL, _IONBF, 0);
    fixture();
    int fd = mkstemp(path);
    if (fd < 0)
        return 2;
    if (write(fd, bytes, pos) != (ssize_t)pos) {
        close(fd);
        unlink(path);
        return 2;
    }
    close(fd);

    CHECK(EnterMovies() == noErr);
    movie = open_movie(path);
    CHECK(movie != NULL);
    if (!movie) {
        unlink(path);
        return 1;
    }

    /* The movie has one time base, which reads its time and rate. */
    tb = GetMovieTimeBase(movie);
    CHECK(tb != NULL && GetMoviesError() == noErr);
    CHECK(GetMovieTimeBase(movie) == tb);
    memset(&tr, 0x55, sizeof(tr));
    CHECK(GetMovieTime(movie, &tr) == 0 && GetMoviesError() == noErr);
    CHECK(tr.value.hi == 0 && tr.value.lo == 0 && tr.scale == SCALE && tr.base == tb);
    CHECK(GetTimeBaseRate(tb) == 0);
    SetMovieTimeValue(movie, 120);
    CHECK(GetTimeBaseTime(tb, SCALE * 2, &tr) == 240);
    CHECK(tr.value.lo == 240 && tr.scale == SCALE * 2 && tr.base == tb);
    CHECK(GetTimeBaseTime(tb, SCALE, NULL) == 120);
    /* A time of the time base converts to another scale and keeps its
     * time base. */
    CHECK(GetMovieTime(movie, &tr) == 120);
    ConvertTimeScale(&tr, 60);
    CHECK(tr.value.hi == 0 && tr.value.lo == 12 && tr.scale == 60 && tr.base == tb);
    CHECK(GetTimeBaseTime(tb, 0, NULL) == 0 && GetMoviesError() == paramErr);
    GoToBeginningOfMovie(movie);

    /* Bad references are refused. */
    CHECK(NewCallBack(NULL, callBackAtTime) == NULL && GetMoviesError() == paramErr);
    CHECK(NewCallBack(tb, 0) == NULL && GetMoviesError() == paramErr);
    CHECK(NewCallBack(tb, 6) == NULL && GetMoviesError() == paramErr);
    CHECK(CallMeWhen(NULL, note, 0, 0, 0, 0) == paramErr);

    /* Events of playback: a time going forward (given in another scale),
     * the stop time, a rate change. */
    reset();
    at = NewCallBack(tb, callBackAtTime);
    stop = NewCallBack(tb, callBackAtExtremes | callBackAtInterrupt);
    rate = NewCallBack(tb, callBackAtRate);
    jump = NewCallBack(tb, callBackAtTimeJump);
    cancelled = NewCallBack(tb, callBackAtTime);
    CHECK(at && stop && rate && jump && cancelled);
    CHECK(GetCallBackType(stop) == (short)(callBackAtExtremes | callBackAtInterrupt));
    CHECK(GetCallBackTimeBase(at) == tb);
    CHECK(CallMeWhen(at, note, 0, triggerTimeFwd, 2 * 150, 2 * SCALE) == noErr);
    CHECK(CallMeWhen(stop, note, 1, triggerAtStop, 0, 0) == noErr);
    CHECK(CallMeWhen(rate, note, 2, triggerRateGT, 0, 0) == noErr);
    CHECK(CallMeWhen(cancelled, note, 3, triggerTimeFwd, 100, SCALE) == noErr);
    CancelCallBack(cancelled);
    /* Nothing happens before the movie moves. */
    MoviesTask(movie, 0);
    CHECK(seen[0].calls == 0 && seen[1].calls == 0 && seen[2].calls == 0);
    StartMovie(movie);
    CHECK(play_out(movie));
    MoviesTask(movie, 0);
    CHECK(seen[0].calls == 1 && seen[0].cb == at && seen[0].ref_con == 0);
    CHECK(seen[0].time >= 150);
    CHECK(seen[1].calls == 1 && seen[1].cb == stop && seen[1].time == DURATION);
    CHECK(seen[2].calls == 1 && seen[2].cb == rate);
    CHECK(seen[3].calls == 0);

    /* Each was called once: played again, they are not called. */
    GoToBeginningOfMovie(movie);
    MoviesTask(movie, 0);
    StartMovie(movie);
    CHECK(play_out(movie));
    MoviesTask(movie, 0);
    CHECK(seen[0].calls == 1 && seen[1].calls == 1 && seen[2].calls == 1);

    /* A jump, then a time passed going backward. */
    StopMovie(movie);
    CHECK(CallMeWhen(jump, note, 4, 0, 0, 0) == noErr);
    SetMovieTimeValue(movie, 250);
    MoviesTask(movie, 0);
    CHECK(seen[4].calls == 1 && seen[4].cb == jump && seen[4].time == 250);
    back = NewCallBack(tb, callBackAtTime);
    CHECK(back != NULL);
    CHECK(CallMeWhen(back, note, 5, triggerTimeBwd, 150, SCALE) == noErr);
    /* Played forward from the jump target, the backward time is not met. */
    CHECK(CallMeWhen(at, note, 0, triggerTimeFwd, 280, SCALE) == noErr);
    StartMovie(movie);
    CHECK(play_out(movie));
    MoviesTask(movie, 0);
    CHECK(seen[0].calls == 2 && seen[5].calls == 0);
    SetMovieRate(movie, -0x00010000);
    CHECK(play_out(movie));
    MoviesTask(movie, 0);
    CHECK(seen[5].calls == 1 && seen[5].time <= 150);
    StopMovie(movie);

    /* Rescheduled with a rate condition that the new rate does not meet. */
    CHECK(CallMeWhen(rate, note, 2, triggerRateEqual, 0x00020000, 0) == noErr);
    SetMovieRate(movie, 0x00010000);
    MoviesTask(movie, 0);
    CHECK(seen[2].calls == 1);
    SetMovieRate(movie, 0x00020000);
    MoviesTask(movie, 0);
    CHECK(seen[2].calls == 2);
    StopMovie(movie);

    /* Disposing of the movie disposes of its time base: its callbacks
     * remain, without a time base, until they are disposed of. */
    gone = NewCallBack(tb, callBackAtTimeBaseDisposed);
    CHECK(gone != NULL);
    CHECK(CallMeWhen(gone, note, 6, 0, 0, 0) == noErr);
    DisposeMovie(movie);
    movie = NULL;
    CHECK(seen[6].calls == 1 && seen[6].cb == gone);
    CHECK(GetCallBackTimeBase(at) == NULL && GetMoviesError() == noErr);
    CHECK(CallMeWhen(at, note, 0, triggerTimeFwd, 0, SCALE) == paramErr);
    DisposeCallBack(at);
    DisposeCallBack(stop);
    DisposeCallBack(rate);
    DisposeCallBack(jump);
    DisposeCallBack(back);
    DisposeCallBack(cancelled);
    DisposeCallBack(gone);
    CHECK(GetMoviesError() == noErr);
    DisposeCallBack(gone);
    CHECK(GetMoviesError() == paramErr);

    /* A callback may dispose of the movie while all movies are serviced. */
    reset();
    movie = open_movie(path);
    CHECK(movie != NULL);
    if (movie) {
        self = NewCallBack(GetMovieTimeBase(movie), callBackAtTime);
        CHECK(CallMeWhen(self, dispose_movie, 7, triggerTimeFwd, 60, SCALE) == noErr);
        StartMovie(movie);
        for (int i = 0; i < 500 && movie; i++) {
            MoviesTask(NULL, 0);
            sleep_ms(10);
        }
        CHECK(seen[7].calls == 1 && movie == NULL);
        CHECK(GetCallBackTimeBase(self) == NULL);
        DisposeCallBack(self);
    }

    ExitMovies();
    unlink(path);
    printf("%u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
