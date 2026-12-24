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

/* Video movies (Cinepak and 8-bit Animation) drawn into a movie port, and the
 * movie controller as a component of type 'play'. The movies are built here;
 * their frame formats are those of the public descriptions that
 * qt_video.c names. No window is opened. */
#include <QuickTime/QuickTime.h>
#include <CarbonCore/MacErrors.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define WIDTH 64
#define HEIGHT 48
#define SCALE 600
#define DURATION 600

static unsigned char bytes[8192];
static unsigned pos, checks, failures;

#define CHECK(x) do { ++checks; if (!(x)) { \
    ++failures; printf("FAIL %d %s\n", __LINE__, #x); \
} } while (0)

static void put(const void *p, unsigned n)
{
    memcpy(bytes + pos, p, n);
    pos += n;
}

static void zeros(unsigned n)
{
    memset(bytes + pos, 0, n);
    pos += n;
}

static void p8(unsigned v)
{
    bytes[pos++] = v;
}

static void p16(unsigned v)
{
    p8(v >> 8);
    p8(v);
}

static void p32(uint32_t v)
{
    p16(v >> 16);
    p16(v);
}

static unsigned atom(const char *type)
{
    unsigned p = pos;

    pos += 4;
    put(type, 4);
    return p;
}

static void close_atom(unsigned p)
{
    unsigned end = pos;

    pos = p;
    p32(end - p);
    pos = end;
}

/* Animation: every line one run of a color index. */
static void rle_full(unsigned index)
{
    unsigned start = pos, i;

    p32(0);
    p16(0);
    for (i = 0; i < HEIGHT; i++) {
        p8(1);
        p8(256 - WIDTH / 4);
        p8(index);
        p8(index);
        p8(index);
        p8(index);
        p8(0xFF);
    }
    p8(0);
    close_atom(start);
}

/* Animation: lines 8 to 11 change, from pixel 8 on, eight literal pixels. */
static void rle_partial(unsigned index)
{
    unsigned start = pos, i, k;

    p32(0);
    p16(8);
    p16(8);
    p16(0);
    p16(4);
    p16(0);
    for (i = 0; i < 4; i++) {
        p8(3);
        p8(2);
        for (k = 0; k < 8; k++)
            p8(index);
        p8(0xFF);
    }
    p8(0);
    close_atom(start);
}

/* Cinepak: one intra strip, one V1 codebook entry, every block V1. */
static void cvid_frame(unsigned y, int u, int v)
{
    unsigned start = pos, strip, chunk, i;

    p8(0);
    p8(0);
    p16(0);
    p16(WIDTH);
    p16(HEIGHT);
    p16(1);
    strip = pos;
    p16(0x1000);
    p16(0);
    p16(0);
    p16(0);
    p16(HEIGHT);
    p16(WIDTH);
    chunk = pos;
    p16(0x2200);
    p16(10);
    for (i = 0; i < 4; i++)
        p8(y);
    p8(u & 0xFF);
    p8(v & 0xFF);
    chunk = pos;
    p16(0x3200);
    p16(4 + WIDTH / 4 * HEIGHT / 4);
    zeros(WIDTH / 4 * HEIGHT / 4);
    bytes[strip + 2] = (pos - strip) >> 8;
    bytes[strip + 3] = pos - strip;
    bytes[start + 2] = (pos - start) >> 8;
    bytes[start + 3] = pos - start;
    (void)chunk;
}

/* A movie file image: the sample data, then the movie atom. */
static unsigned build(Boolean cinepak)
{
    unsigned offsets[3], sizes[3], n = cinepak ? 2 : 3, i, moov, p;
    unsigned mvhd, trak, tkhd, mdia, mdhd, hdlr, minf, dinf, dref, stbl, stsd;

    pos = 0;
    p = atom("mdat");
    offsets[0] = pos;
    if (cinepak) {
        cvid_frame(73, -36, 91); /* red */
        offsets[1] = pos;
        cvid_frame(146, -73, -73); /* green */
    } else {
        rle_full(0);
        offsets[1] = pos;
        rle_full(1);
        offsets[2] = pos;
        rle_partial(0);
    }
    for (i = 0; i < n; i++)
        sizes[i] = (i + 1 < n ? offsets[i + 1] : pos) - offsets[i];
    close_atom(p);

    moov = atom("moov");
    mvhd = atom("mvhd");
    zeros(12);
    p32(SCALE);
    p32(DURATION);
    p32(0x00010000);
    p16(0x0100);
    zeros(74);
    close_atom(mvhd);
    trak = atom("trak");
    tkhd = atom("tkhd");
    p32(1);
    zeros(16);
    p32(DURATION);
    zeros(52);
    p32(WIDTH << 16);
    p32(HEIGHT << 16);
    close_atom(tkhd);
    mdia = atom("mdia");
    mdhd = atom("mdhd");
    zeros(12);
    p32(SCALE);
    p32(DURATION);
    p32(0);
    close_atom(mdhd);
    hdlr = atom("hdlr");
    zeros(4);
    put("mhlrvide", 8);
    zeros(13);
    close_atom(hdlr);
    minf = atom("minf");
    dinf = atom("dinf");
    dref = atom("dref");
    p32(0);
    p32(1);
    p32(12);
    put("alis", 4);
    p32(1);
    close_atom(dref);
    close_atom(dinf);
    stbl = atom("stbl");
    stsd = atom("stsd");
    p32(0);
    p32(1);
    {
        unsigned d = pos;

        p32(0);
        put(cinepak ? "cvid" : "rle ", 4);
        zeros(6);
        p16(1);
        zeros(4);
        put("test", 4);
        zeros(8);
        p16(WIDTH);
        p16(HEIGHT);
        p32(72 << 16);
        p32(72 << 16);
        p32(0);
        p16(1);
        zeros(32);
        p16(cinepak ? 24 : 8);
        p16(cinepak ? 0xFFFF : 0);
        if (!cinepak) { /* a color table: red, green */
            p32(0);
            p16(0);
            p16(1);
            p16(0);
            p16(0xFFFF);
            p16(0);
            p16(0);
            p16(1);
            p16(0);
            p16(0xFFFF);
            p16(0);
        }
        close_atom(d);
    }
    close_atom(stsd);
    p = atom("stts");
    p32(0);
    p32(1);
    p32(n);
    p32(DURATION / n);
    close_atom(p);
    p = atom("stsc");
    p32(0);
    p32(1);
    p32(1);
    p32(1);
    p32(1);
    close_atom(p);
    p = atom("stsz");
    p32(0);
    p32(0);
    p32(n);
    for (i = 0; i < n; i++)
        p32(sizes[i]);
    close_atom(p);
    p = atom("stco");
    p32(0);
    p32(n);
    for (i = 0; i < n; i++)
        p32(offsets[i]);
    close_atom(p);
    close_atom(stbl);
    close_atom(minf);
    close_atom(mdia);
    close_atom(trak);
    close_atom(moov);
    return pos;
}

static GWorldPtr world;

static const char *color_at(short h, short v)
{
    static char other[24];
    RGBColor c;
    CGrafPtr port;
    GDHandle device;

    GetGWorld(&port, &device);
    SetGWorld(world, NULL);
    GetCPixel(h, v, &c);
    SetGWorld(port, device);
    if (c.red > 0xC000 && c.green < 0x4000 && c.blue < 0x4000)
        return "red";
    if (c.green > 0xC000 && c.red < 0x4000 && c.blue < 0x4000)
        return "green";
    if (c.red > 0xC000 && c.green > 0xC000 && c.blue > 0xC000)
        return "white";
    snprintf(other, sizeof(other), "%04x %04x %04x", c.red, c.green, c.blue);
    return other;
}

#define CHECK_COLOR(h, v, want) do { const char *got = color_at(h, v); \
    ++checks; if (strcmp(got, want)) { ++failures; \
    printf("FAIL %d pixel %d,%d is %s, not %s\n", __LINE__, h, v, got, want); \
} } while (0)

static void erase(void)
{
    CGrafPtr port;
    GDHandle device;
    Rect all;

    GetGWorld(&port, &device);
    SetGWorld(world, NULL);
    SetRect(&all, 0, 0, 200, 200);
    EraseRect(&all);
    SetGWorld(port, device);
}

static void play(Boolean cinepak)
{
    PointerDataRefRecord record;
    Handle ref = NULL;
    Movie movie = NULL;
    Rect box;
    MovieController mc;

    record.data = bytes;
    record.dataLength = build(cinepak);
    CHECK(PtrToHand(&record, &ref, sizeof(record)) == noErr);
    CHECK(NewMovieFromDataRef(&movie, 0, NULL, ref,
                              PointerDataHandlerSubType) == noErr);
    DisposeHandle(ref);
    if (!movie)
        return;
    SetMovieActive(movie, true);
    GetMovieBox(movie, &box);
    CHECK(box.left == 0 && box.top == 0 && box.right == WIDTH &&
          box.bottom == HEIGHT);
    SetMovieGWorld(movie, world, NULL);
    erase();
    MoviesTask(movie, 0);
    CHECK_COLOR(4, 4, "red");
    CHECK_COLOR(WIDTH - 1, HEIGHT - 1, "red");
    CHECK_COLOR(WIDTH + 2, 4, "white");

    SetMovieTimeValue(movie, DURATION / 2);
    MoviesTask(movie, 0);
    CHECK_COLOR(4, 4, "green");
    if (!cinepak) {
        /* The last picture changes a part of the one before. */
        SetMovieTimeValue(movie, DURATION - 1);
        MoviesTask(movie, 0);
        CHECK_COLOR(4, 9, "green");
        CHECK_COLOR(12, 9, "red");
        CHECK_COLOR(12, 13, "green");
    }
    SetMovieTimeValue(movie, 0);
    MoviesTask(movie, 0);
    CHECK_COLOR(12, 9, "red");
    CHECK_COLOR(4, 4, "red");

    SetRect(&box, 100, 100, 100 + WIDTH, 100 + HEIGHT);
    SetMovieBox(movie, &box);
    erase();
    UpdateMovie(movie);
    CHECK_COLOR(104, 104, "red");
    CHECK_COLOR(4, 4, "white");

    /* The controller places the movie in its rectangle. */
    SetRect(&box, 10, 10, 110, 110 + 16);
    mc = NewMovieController(movie, &box, mcTopLeftMovie);
    CHECK(mc != NULL);
    GetMovieBox(movie, &box);
    CHECK(box.left == 10 && box.top == 10 && box.right == 10 + WIDTH);
    SetRect(&box, 0, 0, 100, 100 + 16);
    CHECK(MCPositionController(mc, &box, NULL, 0) == noErr);
    GetMovieBox(movie, &box);
    CHECK(box.left == 18 && box.top == 26);
    CHECK(MCPositionController(mc, &box, NULL, mcScaleMovieToFit) == noErr);
    DisposeMovieController(mc);
    DisposeMovie(movie);
}

/* The controller as the Component Manager's component. */
static void component(void)
{
    ComponentDescription description = { MovieControllerComponentType, 0, 0,
                                         0, 0 };
    ComponentDescription found = { 0 };
    Component c = FindNextComponent(NULL, &description);
    MovieController mc;
    union {
        ComponentParameters p;
        long words[8];
    } u;

    CHECK(c != NULL);
    CHECK(GetComponentInfo(c, &found, NULL, NULL, NULL) == noErr &&
          found.componentType == MovieControllerComponentType);
    mc = OpenDefaultComponent(MovieControllerComponentType, 0);
    CHECK(mc != NULL);
    if (!mc)
        return;
    CHECK(CallComponentCanDo(mc, kMCDoActionSelect) == true);
    CHECK(CallComponentCanDo(mc, 1234) == false);
    CHECK(MCGetIndMovie(mc, 0) == NULL);
    CHECK(MCGetVisible(mc) == 1);
    memset(&u, 0, sizeof(u));
    u.p.what = kMCSetVisibleSelect;
    u.p.paramSize = sizeof(long);
    u.words[1] = 0;
    u.words[2] = (long)mc;
    CHECK(CallComponentDispatch(&u.p) == noErr);
    u.p.what = kMCGetVisibleSelect;
    u.p.paramSize = 0;
    u.words[1] = (long)mc;
    CHECK(CallComponentDispatch(&u.p) == 0);
    CHECK(CloseComponent(mc) == noErr);
    CHECK(MCGetVisible(mc) == badComponentInstance);
}

int main(void)
{
    Rect bounds = { 0, 0, 200, 200 };

    setvbuf(stdout, NULL, _IONBF, 0);
    component();
    if (EnterMovies() != noErr ||
        NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr)
        return 90;
    play(false);
    play(true);
    DisposeGWorld(world);
    ExitMovies();
    printf("quicktime_movie_video: %u checks, %u failures\n", checks,
           failures);
    return failures != 0;
}
