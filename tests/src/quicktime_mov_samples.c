/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Composition offsets (ctts) and sync samples (stss) from qt_mov_track_samples,
 * on movies assembled here byte by byte. */
#include "qt_mov_probe.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SAMPLES 6

static uint8_t bytes[2048];
static unsigned pos, checks, failures;

#define CHECK(x) do { ++checks; if (!(x)) { \
    ++failures; printf("FAIL %d %s\n", __LINE__, #x); \
} } while (0)

static void p32(uint32_t v)
{
    bytes[pos++] = v >> 24;
    bytes[pos++] = v >> 16;
    bytes[pos++] = v >> 8;
    bytes[pos++] = v;
}

static unsigned open_atom(const char *type)
{
    unsigned start = pos;

    pos += 4;
    memcpy(bytes + pos, type, 4);
    pos += 4;
    return start;
}

static void close_atom(unsigned start)
{
    unsigned end = pos;

    pos = start;
    p32(end - start);
    pos = end;
}

enum optional { ABSENT, PRESENT };

struct fixture {
    enum optional ctts, stss;
    uint32_t ctts_version;
    uint32_t ctts_entries;      /* the count the box claims */
    uint32_t ctts_rows;         /* the rows it holds: count, offset */
    const uint32_t *ctts_data;
    int short_body;             /* ctts and stss end after version and flags */
    int twice;                  /* the ctts and the stss are written twice */
    uint32_t ctts_flags, stss_version;
    unsigned ctts_trim, stss_trim;  /* bytes cut from the end of the box */
    uint32_t stss_entries;
    uint32_t stss_rows;
    const uint32_t *stss_data;
};

/* Six samples of 4 bytes in one chunk, one decode time unit each. */
static unsigned build(const struct fixture *f)
{
    unsigned moov, trak, mdia, minf, stbl, a, i, copy;

    pos = 0;
    moov = open_atom("moov");
    a = open_atom("mvhd");
    p32(0);
    p32(0);
    p32(0);
    p32(600);
    p32(600);
    memset(bytes + pos, 0, 80);
    pos += 80;
    close_atom(a);
    trak = open_atom("trak");
    mdia = open_atom("mdia");
    minf = open_atom("minf");
    stbl = open_atom("stbl");
    a = open_atom("stsd");
    p32(0);
    p32(1);
    p32(16);
    p32(0x74657374);
    p32(0);
    p32(0);
    close_atom(a);
    a = open_atom("stts");
    p32(0);
    p32(1);
    p32(SAMPLES);
    p32(1);
    close_atom(a);
    a = open_atom("stsc");
    p32(0);
    p32(1);
    p32(1);
    p32(SAMPLES);
    p32(1);
    close_atom(a);
    a = open_atom("stsz");
    p32(0);
    p32(4);
    p32(SAMPLES);
    close_atom(a);
    a = open_atom("stco");
    p32(0);
    p32(1);
    p32(0);
    close_atom(a);
    for (copy = 0; copy < (f->twice ? 2 : 1); copy++) {
        if (f->ctts == PRESENT) {
            a = open_atom("ctts");
            p32(f->ctts_version << 24 | f->ctts_flags);
            if (!f->short_body)
                p32(f->ctts_entries);
            for (i = 0; i < f->ctts_rows * 2; i++)
                p32(f->ctts_data[i]);
            pos -= f->ctts_trim;
            close_atom(a);
        }
        if (f->stss == PRESENT) {
            a = open_atom("stss");
            p32(f->stss_version << 24);
            if (!f->short_body)
                p32(f->stss_entries);
            for (i = 0; i < f->stss_rows; i++)
                p32(f->stss_data[i]);
            pos -= f->stss_trim;
            close_atom(a);
        }
    }
    close_atom(stbl);
    close_atom(minf);
    close_atom(mdia);
    close_atom(trak);
    close_atom(moov);
    return pos;
}

static int load(const struct fixture *f, struct qt_mov_samples *out)
{
    unsigned length = build(f);

    return qt_mov_track_samples(bytes, length, 0, out);
}

static void sync_is(const struct qt_mov_samples *s, const char *want)
{
    unsigned i;

    CHECK(s->count == SAMPLES);
    for (i = 0; i < s->count && i < SAMPLES; i++)
        CHECK(s->items[i].sync == (want[i] == '1'));
}

static void offsets_are(const struct qt_mov_samples *s, const int64_t *want)
{
    unsigned i;

    CHECK(s->count == SAMPLES);
    for (i = 0; i < s->count && i < SAMPLES; i++)
        CHECK(s->items[i].composition_offset == want[i]);
}

static void plain(void)
{
    struct fixture f = {0};
    struct qt_mov_samples s;
    static const int64_t zero[SAMPLES] = {0};

    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    offsets_are(&s, zero);
    sync_is(&s, "111111");
    CHECK(s.items[5].time == 5);
    free(s.items);
}

static void ctts_versions(void)
{
    /* B-frame order: runs of 1, 2 and 3 samples. Both versions are signed. */
    static const uint32_t rows[] = { 1, 2, 2, 0xfffffffe, 3, 3 };
    static const int64_t want[SAMPLES] = { 2, -2, -2, 3, 3, 3 };
    struct fixture f = { .ctts = PRESENT, .ctts_entries = 3, .ctts_rows = 3,
                         .ctts_data = rows };
    struct qt_mov_samples s;

    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    offsets_are(&s, want);
    CHECK((int64_t)s.items[1].time + s.items[1].composition_offset == -1);
    free(s.items);
    f.ctts_version = 1;
    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    offsets_are(&s, want);
    CHECK(s.items[1].time == 1);
    free(s.items);
}

/* Runs that cover more samples than the track has are cut. */
static void ctts_run_sum(void)
{
    static const int64_t exact[SAMPLES] = { 7, 7, 7, 7, 7, 7 };
    static const uint32_t plus_one[] = { 4, 7, 3, 7 };
    static const uint32_t exactly[] = { 4, 7, 2, 7 };
    static const uint32_t more[] = { 4, 7, 4000000000u, 9, 1, 5 };
    static const int64_t cut[SAMPLES] = { 7, 7, 7, 7, 9, 9 };
    struct fixture f = { .ctts = PRESENT, .ctts_entries = 2, .ctts_rows = 2,
                         .ctts_data = exactly };
    struct qt_mov_samples s;

    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    offsets_are(&s, exact);
    free(s.items);
    f.ctts_data = plus_one;
    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    offsets_are(&s, exact);
    free(s.items);
    f.ctts_entries = f.ctts_rows = 3;
    f.ctts_data = more;
    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    offsets_are(&s, cut);
    free(s.items);
}

/* A ctts with flags and an stss of version 1 are read as usual. */
static void version_and_flags_ignored(void)
{
    static const uint32_t rows[] = { 6, 3 };
    static const uint32_t some[] = { 2 };
    static const int64_t want[SAMPLES] = { 3, 3, 3, 3, 3, 3 };
    struct fixture f = { .ctts = PRESENT, .ctts_entries = 1, .ctts_rows = 1,
                         .ctts_data = rows, .ctts_flags = 0x10101,
                         .stss = PRESENT, .stss_entries = 1, .stss_rows = 1,
                         .stss_data = some, .stss_version = 1 };
    struct qt_mov_samples s;

    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    offsets_are(&s, want);
    sync_is(&s, "010000");
    free(s.items);
}

/* Entries that do not increase are ignored. */
static void stss_unsorted(void)
{
    static const uint32_t order[] = { 1, 5, 3, 5, 6 };
    struct fixture f = { .stss = PRESENT, .stss_entries = 5, .stss_rows = 5,
                         .stss_data = order };
    struct qt_mov_samples s;

    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    sync_is(&s, "100011");
    free(s.items);
}

static void ctts_short_run_list(void)
{
    /* Samples past the last run have no offset. */
    static const uint32_t rows[] = { 2, 0xfffffffb };
    static const int64_t want[SAMPLES] = { -5, -5, 0, 0, 0, 0 };
    struct fixture f = { .ctts = PRESENT, .ctts_version = 1, .ctts_entries = 1,
                         .ctts_rows = 1, .ctts_data = rows };
    struct qt_mov_samples s;

    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    offsets_are(&s, want);
    free(s.items);
}

static void stss_cases(void)
{
    static const uint32_t some[] = { 1, 4 };
    struct fixture f = { .stss = PRESENT };
    struct qt_mov_samples s;

    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    sync_is(&s, "000000");
    free(s.items);
    f.stss_entries = f.stss_rows = 2;
    f.stss_data = some;
    CHECK(load(&f, &s) == QT_MOV_LIST_OK);
    sync_is(&s, "100100");
    free(s.items);
}

static void refused(void)
{
    static const uint32_t rows[] = { 2, 1, 2, 1 };
    static const uint32_t number[] = { 3 };
    static const uint32_t bad_number[] = { 7 };
    static const uint32_t zero_number[] = { 0 };
    struct qt_mov_samples s;
    struct fixture f;

    /* An entry count the box cannot hold. */
    f = (struct fixture){ .ctts = PRESENT, .ctts_entries = 0x20000000,
                          .ctts_rows = 2, .ctts_data = rows };
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);
    f.ctts_entries = 3;
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);
    /* AVFoundation on macOS 26.1 drops a track with ctts version 2 or 255. */
    f = (struct fixture){ .ctts = PRESENT, .ctts_version = 2 };
    CHECK(load(&f, &s) == QT_MOV_LIST_UNSUPPORTED);
    f = (struct fixture){ .ctts = PRESENT, .ctts_version = 255,
                          .ctts_flags = 1 };
    CHECK(load(&f, &s) == QT_MOV_LIST_UNSUPPORTED);
    /* Two boxes of a kind are not read. */
    f = (struct fixture){ .ctts = PRESENT, .twice = 1 };
    CHECK(load(&f, &s) == QT_MOV_LIST_UNSUPPORTED);
    f = (struct fixture){ .stss = PRESENT, .twice = 1 };
    CHECK(load(&f, &s) == QT_MOV_LIST_UNSUPPORTED);
    f = (struct fixture){ .stss = PRESENT, .stss_entries = 0xffffffff,
                          .stss_rows = 1, .stss_data = number };
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);
    f.stss_entries = 2;
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);
    f.stss_entries = 1;
    f.stss_data = bad_number;
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);   /* sample 7 of 6 */
    f.stss_data = zero_number;
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);   /* numbers start at 1 */
}

static void truncated(void)
{
    static const uint32_t rows[] = { 6, 1 };
    static const uint32_t some[] = { 1 };
    struct fixture f = { .ctts = PRESENT, .ctts_entries = 1, .ctts_rows = 1,
                         .ctts_data = rows, .stss = PRESENT,
                         .stss_entries = 1, .stss_rows = 1,
                         .stss_data = some };
    struct qt_mov_samples s;
    unsigned length = build(&f), cut;

    /* Every proper prefix is refused, none read past its end. */
    for (cut = 0; cut < length; cut++) {
        uint8_t *copy = malloc(cut ? cut : 1);

        memcpy(copy, bytes, cut);
        CHECK(qt_mov_track_samples(copy, cut, 0, &s) != QT_MOV_LIST_OK);
        free(copy);
    }
    CHECK(qt_mov_track_samples(bytes, length, 0, &s) == QT_MOV_LIST_OK);
    free(s.items);
    /* Only the ctts or the stss is cut, inside its first row. */
    f = (struct fixture){ .ctts = PRESENT, .ctts_entries = 1, .ctts_rows = 1,
                          .ctts_data = rows, .ctts_trim = 4 };
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);
    f = (struct fixture){ .stss = PRESENT, .stss_entries = 1, .stss_rows = 1,
                          .stss_data = some, .stss_trim = 2 };
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);
    /* A ctts or stss that ends before its entry count. */
    f = (struct fixture){ .ctts = PRESENT, .short_body = 1 };
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);
    f = (struct fixture){ .stss = PRESENT, .short_body = 1 };
    CHECK(load(&f, &s) == QT_MOV_LIST_BAD_MOVIE);
}

int main(void)
{
    plain();
    ctts_versions();
    ctts_run_sum();
    version_and_flags_ignored();
    stss_unsorted();
    ctts_short_run_list();
    stss_cases();
    refused();
    truncated();
    printf("%u checks, %u failures\n", checks, failures);
    return failures != 0;
}
