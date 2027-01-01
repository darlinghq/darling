/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/*
 * The parser of QuickTime music events (QuickTime Music Architecture, "Music
 * Events"): note requests of a tune header, the event forms and their field
 * layouts, rests, end markers and truncated data. Runs on the host.
 */
#include "qt_music_events.h"

#include <stdio.h>
#include <string.h>

static unsigned checks, failures;

#define CHECK(x) do { ++checks; if (!(x)) { \
    ++failures; printf("FAIL %d %s\n", __LINE__, #x); \
} } while (0)

static uint8_t data[4096];
static size_t used;

static void word(uint32_t w)
{
    data[used++] = w >> 24;
    data[used++] = w >> 16;
    data[used++] = w >> 8;
    data[used++] = w;
}

static void note_request(unsigned part, int32_t gm)
{
    unsigned words = 23;

    word(0xf0000000u | part << 16 | words);
    for (unsigned i = 0; i < words - 3; ++i)
        word(0);
    word((uint32_t)gm);
    word(0xc0000000u | 1u << 16 | words);
}

static void header(void)
{
    struct qt_music_part parts[QT_MUSIC_MAX_PARTS];

    used = 0;
    word(0xf0000003u);            /* a general event that is not a request */
    word(10);
    word(0xc0080003u);
    note_request(2, 34);
    note_request(900, 16385);
    word(0x60000000u);
    note_request(3, 1);           /* after the end marker */

    CHECK(qt_music_parse_header(data, used, parts) == 2);
    CHECK(parts[0].number == 2 && parts[0].gm_number == 34);
    CHECK(parts[1].number == 900 && parts[1].gm_number == 16385);
    CHECK(qt_music_parse_header(data, 11, parts) == 0);
    CHECK(qt_music_parse_header(data, 0, parts) == 0);
}

static void events(void)
{
    struct qt_music_events list = { 0 };
    const struct qt_music_event *e;

    used = 0;
    word(0x4a0a0180u);                       /* part 10, pan 1.5 */
    word(0x2073212cu);                       /* note: middle C, 100, 300 */
    word(300);                               /* rest */
    word(0x90000014u); word(0x9400004bu);    /* extended note: pitch 20 */
    word(0x90114580u); word(0x8000000au | 100u << 22); /* part 17, 69.5 */
    word(0xa0050000u | 0xfe00u); word(0x80000000u | 32); /* XControl */
    word(0x20700000u);                       /* a note with no velocity */
    word(0x60010000u);                       /* beat marker */
    word(0x60000000u);                       /* end */
    word(0x2073212cu);

    CHECK(qt_music_parse_sample(data, used, 1000, &list) == 0);
    CHECK(list.count == 5);
    if (list.count == 5) {
        e = &list.items[0];
        CHECK(e->kind == QT_MUSIC_CONTROL && e->part == 10 &&
              e->controller == 10 && e->value == 0x180 && e->time == 1000);
        e = &list.items[1];
        CHECK(e->kind == QT_MUSIC_NOTE && e->part == 0 && e->pitch == 60 &&
              e->velocity == 100 && e->duration == 300 && e->time == 1000);
        e = &list.items[2];
        CHECK(e->pitch == 20 && e->velocity == 80 && e->duration == 75 &&
              e->time == 1300);
        e = &list.items[3];
        CHECK(e->part == 17 && e->pitch == 69.5f && e->duration == 10);
        e = &list.items[4];
        CHECK(e->kind == QT_MUSIC_CONTROL && e->part == 5 &&
              e->controller == 32 && e->value == -512);
    }

    /* Truncated: the two-word event is dropped, what precedes it is kept. */
    size_t count = list.count;
    used = 0;
    word(0x2073212cu);
    word(0x90000014u);
    CHECK(qt_music_parse_sample(data, used, 0, &list) == 0);
    CHECK(list.count == count + 1);
    /* A general event shorter than itself, or longer than the data. */
    used = 0;
    word(0xf0000000u);
    word(0x2073212cu);
    CHECK(qt_music_parse_sample(data, used, 0, &list) == 0);
    used = 0;
    word(0xf000ffffu);
    CHECK(qt_music_parse_sample(data, used, 0, &list) == 0);
    CHECK(list.count == count + 1);
    qt_music_events_free(&list);
}

/* How QuickTime's synthesizer places pan values: the documented 1.0..2.0, and
 * the rest (a quirk, see qt_music_midi_pan). */
static void pan(void)
{
    CHECK(qt_music_midi_pan(256) == 0);
    CHECK(qt_music_midi_pan(384) == 64);
    CHECK(qt_music_midi_pan(512) == 127);
    CHECK(qt_music_midi_pan(0) == 0);
    CHECK(qt_music_midi_pan(2176) == 127);
    CHECK(qt_music_midi_pan(2304) == 9);
    CHECK(qt_music_midi_pan(16384) == 64);
    CHECK(qt_music_midi_pan(32512) == 127);
}

int main(void)
{
    pan();
    header();
    events();
    printf("quicktime_music_events: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
