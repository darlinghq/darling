/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Private MOV-subset regressions. These expectations specify this candidate;
 * they are not black-box observations of Apple's Movie Toolbox.
 * QTFF: https://developer.apple.com/documentation/quicktime-file-format */
#include "qt_edits.h"
#include "qt_mov_writer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; \
    printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
#define ONE QT_EDITS_RATE_ONE
#define OK QT_EDITS_OK
#define SOWT 0x736f7774u

#ifdef QT_ALLOC_FAILURES
void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);
void __real_free(void *);
static long fail_at = -1, allocations;
static void *live[128];
static unsigned live_count;
static void remember(void *p) {
    if (p) { if (live_count == 128) abort(); live[live_count++] = p; }
}
static void forget(void *p) {
    if (!p) return;
    for (unsigned i=0;i<live_count;++i) if (live[i]==p) {
        live[i]=live[--live_count]; return;
    }
    abort();
}
void *__wrap_malloc(size_t n) {
    if (fail_at >= 0 && allocations++ == fail_at) return NULL;
    void *p=__real_malloc(n); remember(p); return p;
}
void *__wrap_calloc(size_t n, size_t s) {
    if (fail_at >= 0 && allocations++ == fail_at) return NULL;
    void *p=__real_calloc(n,s); remember(p); return p;
}
void *__wrap_realloc(void *p, size_t n) {
    if (fail_at >= 0 && allocations++ == fail_at) return NULL;
    void *r=__real_realloc(p,n);
    if (r || !n) { forget(p); remember(r); }
    return r;
}
void __wrap_free(void *p) { forget(p); __real_free(p); }
#endif

static void unchanged(const struct qt_edit_list *l, struct qt_edit *ptr,
                      const struct qt_edit *copy, size_t count)
{
    CHECK(l->edits == ptr && l->count == count);
    CHECK(!count || memcmp(l->edits, copy, count * sizeof(*copy)) == 0);
}

/* The segment of media shorter than one track unit lasts one unit, and a
 * position after the end leaves empty time. Both as on a Mojave Movie Toolbox
 * (InsertMediaIntoTrack): the results are floor with a minimum of 1, and a
 * track that gets media at 1000 after 600 has 400 empty units in between. */
static void minimum_and_padding(void)
{
    struct qt_edit_list l = {0};
    CHECK(qt_edits_insert_media(&l, 0, 0, 1, ONE, 600, 48000, 48000) == OK);
    CHECK(qt_edits_duration(&l) == 1);
    CHECK(qt_edits_insert_media(&l, 1, 79, 79, ONE, 600, 48000, 48000) == OK);
    CHECK(qt_edits_duration(&l) == 2);
    CHECK(qt_edits_insert_media(&l, 2, 200, 160, ONE, 600, 48000, 48000) == OK);
    CHECK(qt_edits_duration(&l) == 4);
    qt_edits_free(&l);
    CHECK(qt_edits_insert_media(&l, 0, 0, 48000, ONE, 600, 48000, 48000) == OK);
    CHECK(qt_edits_insert_media(&l, 1000, 0, 800, ONE, 600, 48000, 48000) == OK);
    CHECK(qt_edits_duration(&l) == 1010 && l.count == 3);
    CHECK(l.edits[1].media_time == -1 && l.edits[1].duration == 400);
    int32_t m = -9;
    CHECK(qt_edits_media_time(&l, 999, 600, 48000, &m) == OK && m == -1);
    CHECK(qt_edits_media_time(&l, 1000, 600, 48000, &m) == OK && m == 0);
    CHECK(qt_edits_insert_media(&l, INT32_MAX, 0, 80, ONE, 600, 48000, 48000) == QT_EDITS_TOO_LONG);
    CHECK(qt_edits_duration(&l) == 1010 && l.count == 3);
    qt_edits_free(&l);
}

static void terminal(void)
{
    struct qt_edit_list l = {0};
    CHECK(qt_edits_insert_empty(&l, 0, 1, 600, 48000) == QT_EDITS_UNSUPPORTED);
    CHECK(l.count == 0 && l.edits == NULL);
    CHECK(qt_edits_insert_empty(&l, 1, 1, 600, 48000) == QT_EDITS_OUT_OF_RANGE);
    CHECK(qt_edits_insert_media(&l, 0, 0, 48000, ONE, 600, 48000, 48000) == OK);
    struct qt_edit copy = l.edits[0], *ptr = l.edits;
    CHECK(qt_edits_insert_empty(&l, 600, 1, 600, 48000) == QT_EDITS_UNSUPPORTED);
    unchanged(&l, ptr, &copy, 1);
    CHECK(qt_edits_insert_empty(&l, 601, 1, 600, 48000) == QT_EDITS_OUT_OF_RANGE);
    unchanged(&l, ptr, &copy, 1);
    CHECK(qt_edits_insert_empty(&l, -1, 1, 600, 48000) != OK);
    CHECK(qt_edits_insert_empty(&l, 0, 0, 600, 48000) != OK);
    CHECK(qt_edits_insert_empty(&l, 0, INT32_MAX, 600, 48000) == QT_EDITS_TOO_LONG);
    CHECK(qt_edits_delete(&l, 599, INT32_MAX, 600, 48000) != OK);
    CHECK(qt_edits_insert_media(&l, 0, INT32_MAX, 1, ONE, 600, 48000, INT32_MAX) != OK);
    unchanged(&l, ptr, &copy, 1);
    CHECK(qt_edits_insert_empty(&l, 200, 30, 600, 48000) == OK);
    CHECK(qt_edits_delete(&l, 200, 30, 600, 48000) == OK);
    int32_t m = -9;
    CHECK(qt_edits_media_time(&l, 220, 600, 48000, &m) == OK && m == 17600);
    qt_edits_free(&l);
}

/* A deletion may leave a trailing empty edit in memory. This regression
 * specifies the supported subset, not an observed Apple runtime policy.
 * QTFF forbids serializing a final empty edit. A rejected write leaves the
 * state intact, and a later media insertion makes it serializable again. */
#define TAIL_REQUIRE(expr) do { \
    int ok = !!(expr); \
    CHECK(ok); \
    if (!ok) goto done; \
} while (0)
static void terminal_tail(void)
{
    struct qt_edit_list list = {0}, reopened = {0};
    struct qt_mov_write_edit edits[3] = {{0}};
    struct qt_mov_edit_entry stored[3];
    struct qt_mov_track_info info;
    unsigned char pcm[200] = {0};
    struct qt_mov_write_track t = {pcm, 100, 8000, SOWT, 1, 256, edits, 0};
    uint8_t sentinel = 0x5a, *image = &sentinel, *written = NULL;
    size_t bytes = 77, count = 0;
    int32_t media = -9;
    TAIL_REQUIRE(qt_edits_insert_media(&list, 0, 0, 60, ONE, 8000, 8000, 100) == QT_EDITS_OK);
    TAIL_REQUIRE(qt_edits_insert_media(&list, 60, 60, 40, ONE, 8000, 8000, 100) == QT_EDITS_OK);
    TAIL_REQUIRE(qt_edits_insert_empty(&list, 60, 20, 8000, 8000) == QT_EDITS_OK);
    TAIL_REQUIRE(qt_edits_duration(&list) == 120 && list.count == 3);
    TAIL_REQUIRE(qt_edits_delete(&list, 80, 40, 8000, 8000) == QT_EDITS_OK);
    TAIL_REQUIRE(qt_edits_duration(&list) == 80 && list.count == 2);
    TAIL_REQUIRE(list.edits[1].media_time == -1 && list.edits[1].duration == 20);
    TAIL_REQUIRE(qt_edits_media_time(&list, 59, 8000, 8000, &media) == QT_EDITS_OK && media == 59);
    TAIL_REQUIRE(qt_edits_media_time(&list, 60, 8000, 8000, &media) == QT_EDITS_OK && media == -1);
    TAIL_REQUIRE(qt_edits_media_time(&list, 79, 8000, 8000, &media) == QT_EDITS_OK && media == -1);
    for (unsigned i=0; i<list.count; ++i) edits[i] = (struct qt_mov_write_edit){list.edits[i].duration,list.edits[i].media_time,list.edits[i].rate};
    t.edit_count = list.count;
    TAIL_REQUIRE(qt_mov_write(&t, 1, 8000, &image, &bytes) == QT_MOV_WRITE_UNSUPPORTED);
    TAIL_REQUIRE(image == &sentinel && bytes == 77 && sentinel == 0x5a);
    TAIL_REQUIRE(qt_edits_duration(&list) == 80 && list.count == 2);
    TAIL_REQUIRE(qt_edits_insert_media(&list, 80, 60, 40, ONE, 8000, 8000, 100) == QT_EDITS_OK);
    TAIL_REQUIRE(qt_edits_duration(&list) == 120 && list.count == 3);
    for (unsigned i=0; i<list.count; ++i) edits[i] = (struct qt_mov_write_edit){list.edits[i].duration,list.edits[i].media_time,list.edits[i].rate};
    t.edit_count = list.count;
    TAIL_REQUIRE(qt_mov_write(&t, 1, 8000, &written, &bytes) == QT_MOV_WRITE_OK);
    TAIL_REQUIRE(qt_mov_list_tracks(written, bytes, &info, 1, &count) == QT_MOV_LIST_OK && count == 1);
    TAIL_REQUIRE(info.has_track_duration && info.track_duration == 120 && info.media_duration == 100);
    TAIL_REQUIRE(qt_mov_track_edits(written, bytes, 0, stored, 3, &count) == QT_MOV_LIST_OK && count == 3);
    TAIL_REQUIRE(qt_edits_from_entries(stored, count, 100, 8000, 8000, &reopened) == QT_EDITS_OK);
    TAIL_REQUIRE(qt_edits_duration(&reopened) == 120);
    for (int i=0; i<120; ++i) {
        TAIL_REQUIRE(qt_edits_media_time(&reopened, i, 8000, 8000, &media) == QT_EDITS_OK);
        TAIL_REQUIRE(media == (i < 60 ? i : i < 80 ? -1 : i-20));
    }
done:
    if (image != &sentinel) free(image);
    free(written);
    qt_edits_free(&list);
    qt_edits_free(&reopened);
}
#undef TAIL_REQUIRE

static void rounding(void)
{
    struct qt_edit_list l = {0}, out = {0};
    int32_t before, after;
    CHECK(qt_edits_insert_media(&l, 0, 0, 44100, ONE, 600, 44100, 44100) == OK);
    CHECK(qt_edits_media_time(&l, 2, 600, 44100, &before) == OK && before == 147);
    struct qt_edit copy = l.edits[0], *ptr = l.edits;
    CHECK(qt_edits_insert_empty(&l, 1, 1, 600, 44100) == QT_EDITS_UNSUPPORTED);
    unchanged(&l, ptr, &copy, 1);
    CHECK(qt_edits_delete(&l, 0, 1, 600, 44100) == QT_EDITS_UNSUPPORTED);
    unchanged(&l, ptr, &copy, 1);
    CHECK(qt_edits_insert_media(&l, 1, 0, 441, ONE, 600, 44100, 44100) == QT_EDITS_UNSUPPORTED);
    unchanged(&l, ptr, &copy, 1);
    CHECK(qt_edits_media_time(&l, 2, 600, 44100, &after) == OK && after == before);
    /* At t=2 the media origin is integral: inverse edits preserve all ticks. */
    CHECK(qt_edits_insert_empty(&l, 2, 1, 600, 44100) == OK);
    CHECK(qt_edits_delete(&l, 2, 1, 600, 44100) == OK);
    for (int t = 0; t < 600; ++t) {
        CHECK(qt_edits_media_time(&l, t, 600, 44100, &after) == OK);
        CHECK(after == (int64_t)t * 44100 / 600);
    }
    qt_edits_free(&l);
    CHECK(qt_edits_insert_media(&l, 0, 0, 100, ONE, 600, 48000, 100) == OK);
    CHECK(qt_edits_duration(&l) == 1);
    /* 100 media units cannot be encoded as 1.25 movie units by elst v0.
     * Once committed as 1, the serializable interval rescales to 4, not 5. */
    CHECK(qt_edits_rescale(&l, 600, 2400, 48000, &out) == OK);
    CHECK(qt_edits_duration(&out) == 4);
    struct qt_mov_edit_entry e = {1, 0, ONE};
    struct qt_edit_list back = {0}, scaled = {0};
    CHECK(qt_edits_from_entries(&e, 1, 100, 600, 48000, &back) == OK);
    CHECK(qt_edits_rescale(&back, 600, 2400, 48000, &scaled) == OK);
    CHECK(qt_edits_duration(&scaled) == qt_edits_duration(&out));
    for (int t = 0; t < 4; ++t) {
        CHECK(qt_edits_media_time(&out, t, 2400, 48000, &before) == OK);
        CHECK(qt_edits_media_time(&scaled, t, 2400, 48000, &after) == OK && after == before);
    }
    struct qt_edit_list sentinel = {(struct qt_edit *)&e, 99};
    CHECK(qt_edits_rescale(&l, 600, 900, 48000, &sentinel) == QT_EDITS_UNSUPPORTED);
    CHECK(sentinel.edits == (struct qt_edit *)&e && sentinel.count == 99);
    qt_edits_free(&back);
    CHECK(qt_edits_rescale(&out, 2400, 600, 48000, &back) == OK);
    CHECK(qt_edits_duration(&back) == 1);
    qt_edits_free(&l); qt_edits_free(&out); qt_edits_free(&back); qt_edits_free(&scaled);
}

static void entries(void)
{
    struct qt_mov_edit_entry e[2] = {{100, 100, ONE}, {1, -1, ONE}};
    struct qt_edit_list out = {0};
    CHECK(qt_edits_from_entries(e, 1, 200, 600, 600, &out) == OK);
    qt_edits_free(&out);
    e[0].duration = 101;
    CHECK(qt_edits_from_entries(e, 1, 200, 600, 600, &out) == QT_EDITS_BAD_LIST);
    e[0] = (struct qt_mov_edit_entry){2, 0, ONE};
    CHECK(qt_edits_from_entries(e, 1, 147, 600, 44100, &out) == OK);
    qt_edits_free(&out);
    e[0].duration = 3;
    CHECK(qt_edits_from_entries(e, 1, 147, 600, 44100, &out) == QT_EDITS_BAD_LIST);
    e[0] = (struct qt_mov_edit_entry){1, INT32_MAX - 1, ONE};
    CHECK(qt_edits_from_entries(e, 1, INT32_MAX, INT32_MAX, INT32_MAX, &out) == OK);
    qt_edits_free(&out);
    e[0].duration = 2;
    CHECK(qt_edits_from_entries(e, 1, INT32_MAX, INT32_MAX, INT32_MAX, &out) == QT_EDITS_BAD_LIST);
    e[0] = (struct qt_mov_edit_entry){UINT32_MAX, 0, ONE};
    CHECK(qt_edits_from_entries(e, 1, INT32_MAX, INT32_MAX, INT32_MAX, &out) == QT_EDITS_UNSUPPORTED);
    e[0] = (struct qt_mov_edit_entry){INT32_MAX, -1, ONE};
    e[1] = (struct qt_mov_edit_entry){1, 0, ONE};
    CHECK(qt_edits_from_entries(e, 2, INT32_MAX, 600, 1, &out) == QT_EDITS_UNSUPPORTED);
    e[0] = (struct qt_mov_edit_entry){10, -2, ONE};
    CHECK(qt_edits_from_entries(e, 1, 200, 600, 600, &out) == QT_EDITS_BAD_LIST);
    e[0].media_time = 0; e[0].rate = ONE * 2;
    CHECK(qt_edits_from_entries(e, 1, 200, 600, 600, &out) == QT_EDITS_UNSUPPORTED);
    e[0].rate = ONE; e[0].duration = 0;
    CHECK(qt_edits_from_entries(e, 1, 200, 600, 600, &out) == QT_EDITS_UNSUPPORTED);
    CHECK(qt_edits_from_entries(e, 1, (int64_t)INT32_MAX + 1, 600, 600, &out) == QT_EDITS_UNSUPPORTED);
    CHECK(out.count == 0 && out.edits == NULL);
}

static void put32(unsigned char *p, uint32_t x)
{ p[0]=x>>24; p[1]=x>>16; p[2]=x>>8; p[3]=x; }
static size_t atom_type(const unsigned char *p, size_t n, const char *type)
{
    for (size_t i=4; i+4<n; ++i) if (!memcmp(p+i,type,4)) return i;
    return 0;
}

static void mov(void)
{
    unsigned char pcm[200] = {0};
    struct qt_mov_write_edit e = {1, 0, ONE};
    struct qt_mov_write_track t[2] = {
        {pcm,100,48000,SOWT,1,256,&e,1},
        {pcm,100,48000,SOWT,1,256,NULL,0}
    };
    uint8_t *bytes = NULL; size_t n = 0, count = 0;
    CHECK(qt_mov_write(t, 2, 600, &bytes, &n) == QT_MOV_WRITE_OK);
    struct qt_mov_track_info info[2];
    CHECK(qt_mov_list_tracks(bytes,n,info,2,&count) == QT_MOV_LIST_OK && count == 2);
    CHECK(info[0].edit_count == 1 && info[1].edit_list == QT_MOV_EDITS_NONE);
    CHECK(info[0].has_track_duration && info[0].track_duration == 1);
    struct qt_mov_edit_entry stored;
    CHECK(qt_mov_track_edits(bytes,n,0,&stored,1,&count) == QT_MOV_LIST_OK && count == 1);
    struct qt_edit_list l = {0}, scaled = {0};
    CHECK(qt_edits_from_entries(&stored,count,info[0].media_duration,600,48000,&l) == OK);
    CHECK(qt_edits_rescale(&l,600,2400,48000,&scaled) == OK && qt_edits_duration(&scaled) == 4);
    qt_edits_free(&l); qt_edits_free(&scaled);
    size_t pos = atom_type(bytes,n,"elst");
    CHECK(pos != 0);
    if (pos) {
        /* Full range exceeds the media although the start is within it. */
        put32(bytes+pos+12,2);
        CHECK(qt_mov_track_edits(bytes,n,0,&stored,1,&count) == QT_MOV_LIST_OK);
        CHECK(qt_edits_from_entries(&stored,1,100,600,48000,&l) == QT_EDITS_BAD_LIST);
        put32(bytes+pos+12,1);
        put32(bytes+pos+8,2); /* entry count contradicts atom length */
        CHECK(qt_mov_list_tracks(bytes,n,info,2,&count) == QT_MOV_LIST_OK);
        CHECK(info[0].edit_list == QT_MOV_EDITS_BAD);
        put32(bytes+pos+8,1);
        put32(bytes+pos+4,1); /* nonzero reserved flags */
        CHECK(qt_mov_list_tracks(bytes,n,info,2,&count) == QT_MOV_LIST_OK && info[0].edit_list == QT_MOV_EDITS_BAD);
        put32(bytes+pos+4,0x01000000); /* v1 outside this parser subset */
        CHECK(qt_mov_list_tracks(bytes,n,info,2,&count) == QT_MOV_LIST_OK && info[0].edit_list == QT_MOV_EDITS_UNSUPPORTED);
    }
    free(bytes);
    /* Writer validates before allocation/copy, keeps outputs untouched. */
    bytes = pcm; n = 77;
    e.duration = 2;
    CHECK(qt_mov_write(t,1,600,&bytes,&n) == QT_MOV_WRITE_UNSUPPORTED);
    e.duration = UINT32_MAX;
    CHECK(qt_mov_write(t,1,INT32_MAX,&bytes,&n) == QT_MOV_WRITE_UNSUPPORTED);
    CHECK(bytes == pcm && n == 77);
    e.duration = 1; e.media_time = -1;
    CHECK(qt_mov_write(t,1,600,&bytes,&n) == QT_MOV_WRITE_UNSUPPORTED);
}

/* Independent enumeration of discrete sample starts, with no search formula.
 * Covers sparse and dense media scales, ties, gaps, ends and combined kinds.
 *
 * The rules are those a macOS 10.14.4 Movie Toolbox followed in black-box
 * probes (32-bit, PCM media):
 * - forward, the next start after t, with edge_ok t itself when a start is
 *   there;
 * - backward, the search starts from the segment (or sample) that holds t:
 *   it finds the start before that one, or with edge_ok that start itself;
 *   at or after the end of the track the search starts from t;
 * - in a media segment, a forward search with edge_ok that finds no sample
 *   starting at t goes on after t + 1;
 * - backward, the length is the distance from the time found to the
 *   interesting time before it, 0 when there is none. */
#define MAXT 128
static int is_start(const int *times, int nt, int x)
{
    for (int k=0;k<nt;++k) if (times[k]==x) return 1;
    return 0;
}

static int oracle(const struct qt_edit *edits, int count, int total, int p,
                  int q, unsigned kinds, int at, int back, int edge, int *len)
{
    int best = -1, best_len = 0;

    for (unsigned kind=1; kind<=2; kind<<=1) if (kinds & kind) {
        int start = 0, hold = at;
        for (int i=0;i<count;++i) {
            if (at < start+edits[i].duration) { hold = start; break; }
            start += edits[i].duration;
        }
        start = 0;
        for (int i=0;i<=count;++i) {
            int t = -1, l = 0;
            if (kind == QT_EDITS_NEXT_TRACK_EDIT) {
                int s = i<count ? start : total;
                int ok = back ? (s < hold || (edge && s == hold))
                              : (s > at || (edge && s == at));
                if (i==count && !count) ok = 0;
                if (ok) { t = s; l = i<count ? edits[i].duration : 0; }
            } else if (i<count && edits[i].media_time >= 0) {
                int d = edits[i].duration, times[MAXT], nt = 0, x = at-start, k = -1;
                for (int j=0;j<MAXT;++j) {
                    int tick = (j*p+q-1)/q;
                    if (tick >= d) break;
                    if (!nt || tick != times[nt-1]) times[nt++] = tick;
                }
                if (!back) {
                    for (int j=0;j<nt && k<0;++j) {
                        int ok;
                        if (x < 0) ok = j==0;
                        else if (edge) ok = times[j]==x || (times[j] > x+1 && !is_start(times,nt,x));
                        else ok = times[j] > x;
                        if (ok) k = j;
                    }
                } else if (x >= d) {
                    k = nt-1;
                } else if (x >= 0) {
                    int holder = -1;
                    for (int j=0;j<nt;++j) if (times[j] <= x) holder = j;
                    k = edge ? holder : holder-1;
                }
                if (k >= 0) { t = start+times[k]; l = (k+1<nt ? times[k+1] : d)-times[k]; }
            }
            if (t >= 0 && (best<0 || (back ? t>best : t<best) || (t==best && l<best_len))) {
                best = t; best_len = l;
            }
            if (i<count) start += edits[i].duration;
        }
    }
    if (back && best >= 0) {
        int unused, before = oracle(edits,count,total,p,q,kinds,best,1,0,&unused);
        best_len = before >= 0 ? best-before : 0;
    }
    *len = best < 0 ? 0 : best_len;
    return best;
}

static void interesting(void)
{
    for (int p=1; p<=11; ++p) for (int q=1; q<=11; ++q) {
        struct qt_edit edits[] = {{3,-1,ONE,0},{p*3,0,ONE,0},{2,-1,ONE,0},{p*2,0,ONE,0}};
        struct qt_edit_list l = {edits,4};
        int total = 5+p*5;
        for (unsigned kinds=1; kinds<=3; ++kinds)
            for (int at=0;at<=total;++at) for (int back=0;back<=1;++back) for (int edge=0;edge<=1;++edge) {
                int len, expected = oracle(edits,4,total,p,q,kinds,at,back,edge,&len);
                int32_t actual=-9, length=-9;
                CHECK(qt_edits_next_time(&l,kinds,at,back,edge,p,q,&actual,&length) == OK);
                CHECK(actual==expected && length==len);
            }
    }
}

#ifdef QT_ALLOC_FAILURES
static void allocation(void)
{
    for (int op=0;op<7;++op) for (int fail=0;fail<3;++fail) {
        struct qt_edit_list l={0}, out={0};
        CHECK(qt_edits_insert_media(&l,0,0,100,ONE,600,600,100) == OK);
        struct qt_edit copy=l.edits[0], *ptr=l.edits;
        unsigned char pcm[200]={0};
        struct qt_mov_write_track track={pcm,100,600,SOWT,1,256,NULL,0};
        struct qt_mov_edit_entry entry={100,0,ONE};
        uint8_t *image=NULL; size_t length=123;
        allocations=0; fail_at=fail;
        int status;
        switch(op) {
        case 0: status=qt_edits_insert_empty(&l,20,1,600,600); break;
        case 1: status=qt_edits_delete(&l,20,1,600,600); break;
        case 2: status=qt_edits_insert_media(&l,20,30,10,ONE,600,600,100); break;
        case 3: status=qt_edits_set_offset(&l,1); break;
        case 4: status=qt_edits_rescale(&l,600,1200,600,&out); break;
        case 5: status=qt_edits_from_entries(&entry,1,100,600,600,&out); break;
        default: status=qt_mov_write(&track,1,600,&image,&length); break;
        }
        fail_at=-1;
        if (fail==0) {
            CHECK(status == (op==6 ? QT_MOV_WRITE_NO_MEMORY : QT_EDITS_NO_MEMORY));
            unchanged(&l,ptr,&copy,1);
            CHECK(out.edits==NULL && out.count==0 && image==NULL && length==123);
        } else CHECK(status==OK);
        free(image); qt_edits_free(&out); qt_edits_free(&l);
    }
}
#endif

int main(int argc, char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    if (argc!=2) return 2;
    if (!strcmp(argv[1],"terminal")) { terminal(); terminal_tail(); minimum_and_padding(); }
    else if (!strcmp(argv[1],"rounding")) rounding();
    else if (!strcmp(argv[1],"imports")) { entries(); mov(); }
    else if (!strcmp(argv[1],"interesting")) interesting();
#ifdef QT_ALLOC_FAILURES
    else if (!strcmp(argv[1],"allocation")) allocation();
#endif
    else return 2;
#ifdef QT_ALLOC_FAILURES
    CHECK(live_count == 0);
#endif
    printf("QT_UP14_%s checks=%u failures=%u\n",argv[1],checks,failures);
    return failures != 0;
}
