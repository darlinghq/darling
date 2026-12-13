/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Movie playback through the public Movie Toolbox calls: the movie time
 * follows the wall clock times the rate and stops at the end, IsMovieDone
 * reports the end, and the port is stored. No video is decoded or drawn.
 * The movie is generated here (a movie header with one empty sound track,
 * time scale 600, duration 300 = half a second). */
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

/* Poll with MoviesTask and IsMovieDone until done, at most 5 seconds. */
static int wait_done(Movie m)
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

int main(void)
{
    Movie m = NULL;
    short fork = -1, id = 0;
    Boolean changed = 1;
    FSRef ref;
    CGrafPtr port = (CGrafPtr)0x1000, gotPort = NULL;
    GDHandle dev = (GDHandle)0x2000, gotDev = NULL;
    char path[] = "/tmp/qt-play-XXXXXX";
    TimeValue before;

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
    CHECK(FSPathMakeRef((const UInt8 *)path, &ref, NULL) == noErr);
#ifdef QT_COMBINED
    {
        FSSpec spec;
        CHECK(FSGetCatalogInfo(&ref, 0, NULL, NULL, &spec, NULL) == noErr);
        CHECK(OpenMovieFile(&spec, &fork, fsRdPerm) == noErr);
    }
#else
    CHECK(FSOpenFork(&ref, 0, NULL, fsRdPerm, &fork) == noErr);
#endif
    CHECK(NewMovieFromFile(&m, fork, &id, NULL, 0, &changed) == noErr);
    CHECK(m != NULL);
    if (!m) {
        unlink(path);
        return 1;
    }

    /* A new movie is stopped at its beginning and prefers normal speed. */
    CHECK(GetMovieTime(m, NULL) == 0);
    CHECK(GetMovieRate(m) == 0);
    CHECK(GetMoviePreferredRate(m) == 0x00010000);
    CHECK(!IsMovieDone(m));

    /* A stopped movie does not move. */
    sleep_ms(50);
    MoviesTask(m, 0);
    CHECK(GetMovieTime(m, NULL) == 0);

    /* Started: time moves with the clock, stays below the end, then stops. */
    StartMovie(m);
    CHECK(GetMovieRate(m) == 0x00010000);
    sleep_ms(120);
    MoviesTask(m, 0);
    before = GetMovieTime(m, NULL);
    CHECK(before >= 40 && before < DURATION);
    CHECK(!IsMovieDone(m));
    CHECK(wait_done(m));
    CHECK(GetMovieTime(m, NULL) == DURATION);
    CHECK(IsMovieDone(m));
    MoviesTask(NULL, 0);
    CHECK(GetMovieTime(m, NULL) == DURATION);

    /* Stopping freezes the time. */
    GoToBeginningOfMovie(m);
    CHECK(GetMovieTime(m, NULL) == 0);
    CHECK(!IsMovieDone(m));
    StartMovie(m);
    sleep_ms(60);
    StopMovie(m);
    CHECK(GetMovieRate(m) == 0);
    before = GetMovieTime(m, NULL);
    CHECK(before > 0);
    sleep_ms(80);
    MoviesTask(m, 0);
    CHECK(GetMovieTime(m, NULL) == before);

    /* The preferred rate is what StartMovie uses: twice the speed. */
    SetMoviePreferredRate(m, 0x00020000);
    GoToBeginningOfMovie(m);
    StartMovie(m);
    CHECK(GetMovieRate(m) == 0x00020000);
    sleep_ms(100);
    MoviesTask(m, 0);
    before = GetMovieTime(m, NULL);
    CHECK(before >= 100 && before < DURATION);
    CHECK(wait_done(m));
    SetMoviePreferredRate(m, 0x00010000);

    /* A negative rate runs back to the beginning, which is its end. */
    GoToEndOfMovie(m);
    CHECK(GetMovieTime(m, NULL) == DURATION);
    SetMovieRate(m, -0x00010000);
    CHECK(!IsMovieDone(m));
    CHECK(wait_done(m));
    CHECK(GetMovieTime(m, NULL) == 0);
    SetMovieRate(m, 0);

    /* Setting the time clamps to the movie. */
    SetMovieTimeValue(m, 120);
    CHECK(GetMovieTime(m, NULL) == 120);
    SetMovieTimeValue(m, DURATION + 1000);
    CHECK(GetMovieTime(m, NULL) == DURATION);
    SetMovieTimeValue(m, -5);
    CHECK(GetMovieTime(m, NULL) == 0);

    /* The movie port and device are stored; nothing is drawn. */
    SetMovieGWorld(m, port, dev);
    GetMovieGWorld(m, &gotPort, &gotDev);
    CHECK(gotPort == port && gotDev == dev);
    GetMovieGWorld(m, NULL, &gotDev);
    CHECK(UpdateMovie(m) == noErr);

    /* An unknown movie is rejected without a crash. */
    CHECK(!IsMovieDone((Movie)0x10));
    CHECK(GetMovieRate((Movie)0x10) == 0);
    CHECK(UpdateMovie((Movie)0x10) == invalidMovie);

    DisposeMovie(m);
#ifdef QT_COMBINED
    CloseMovieFile(fork);
#else
    FSCloseFork(fork);
#endif
    unlink(path);
    printf("%u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
