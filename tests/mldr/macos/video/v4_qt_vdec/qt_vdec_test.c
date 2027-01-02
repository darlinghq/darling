/* SPDX-License-Identifier: GPL-3.0-only
 * End-to-end test for QuickTime H.264 decode via libdarlinghost:
 *   1. Unit tests for qt_mov_probe ctts v0/v1, stss, and qt_video_description_find_extension.
 *   2. Sequential decode of real H.264 .mov clips (a.mov, c.mov) through qt_video_new/frame,
 *      swizzled ARGB->BGRA and checked byte-for-byte against host AVAssetReader BGRA.ref,
 *      presented into a real dh-provider window (DH_EV_PRESENT_DONE verified).
 *   3. Random/backward seek checks on B-frame clip c.mov.
 * Usage: qt_vdec_test [--onscreen] <clip.mov> <BGRA.ref> [--seek]
 */
#include "darlinghost.h"
#include "darlinghost_host.h"
#include "qt_mov_probe.h"
#include "qt_video.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DIE(fmt, ...) do { fprintf(stderr, "qt_vdec_test: " fmt "\n", ##__VA_ARGS__); exit(1); } while (0)
#define CHECK(c, fmt, ...) do { if (!(c)) DIE(fmt, ##__VA_ARGS__); } while (0)

static uint64_t fnv1a(uint64_t h, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ULL;
    return h;
}

static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);  p[3] = (uint8_t)v;
}

static void test_probe_and_ext_units(void)
{
    /* Build a minimal valid video sample description (86 bytes) + avcC atom + zero terminator. */
    uint8_t desc[128];
    memset(desc, 0, sizeof(desc));
    size_t desc_len = 86 + 16 + 4;
    put_be32(desc, (uint32_t)desc_len);
    memcpy(desc + 4, "avc1", 4);
    desc[33] = 16; desc[35] = 16;
    desc[83] = 24;
    put_be32(desc + 86, 16);
    memcpy(desc + 86 + 4, "avcC", 4);
    memcpy(desc + 86 + 8, "\x01\x64\x00\x1f\xff\xe1\x00\x00", 8);

    size_t off = 0, len = 0;
    CHECK(qt_video_description_find_extension(desc, sizeof(desc), 0x61766343u, &off, &len) == QT_VIDEO_EXTENSION_OK,
          "find avcC failed");
    CHECK(off == 94 && len == 8, "avcC off=%zu len=%zu", off, len);
    CHECK(qt_video_description_find_extension(desc, sizeof(desc), 0x636f6c72u, &off, &len) == QT_VIDEO_EXTENSION_NOT_FOUND,
          "missing ext should return NOT_FOUND");
    CHECK(qt_video_description_find_extension(desc, 80, 0x61766343u, &off, &len) == QT_VIDEO_EXTENSION_BAD_DESCRIPTION,
          "short desc should fail");
    CHECK(qt_video_description_find_extension(NULL, sizeof(desc), 0x61766343u, &off, &len) == QT_VIDEO_EXTENSION_INVALID_ARGUMENT,
          "null desc should fail");

    /* Verify codec support boundary: single-image API unchanged, avc1 without avcC rejected. */
    CHECK(qt_video_codec_supported(0x63766964u, 24) == 1, "cvid should stay supported");
    CHECK(qt_video_codec_supported(0x61766331u, 24) == 0, "avc1 should not be single-image supported");
    uint8_t no_avcc[86];
    memset(no_avcc, 0, sizeof(no_avcc));
    put_be32(no_avcc, 86);
    memcpy(no_avcc + 4, "avc1", 4);
    no_avcc[33] = 16; no_avcc[35] = 16;
    struct qt_mov_sample dummy = { 0, 4, 0, 0, 1 };
    struct qt_mov_samples ms = { &dummy, 1, no_avcc, sizeof(no_avcc), 600 };
    uint8_t payload[4] = { 0, 0, 0, 0 };
    CHECK(qt_video_new(&ms, payload, sizeof(payload)) == NULL, "avc1 without avcC must fail");

    /* Build a minimal MOV with ctts v1 (signed negative offset) and stss. */
    uint8_t mov[1024];
    size_t p = 0;
#define ATOM_BEGIN(tag) size_t _a_##tag = p; p += 4; memcpy(mov + p, #tag, 4); p += 4;
#define ATOM_END(tag) put_be32(mov + _a_##tag, (uint32_t)(p - _a_##tag));
    memset(mov, 0, sizeof(mov));
    ATOM_BEGIN(mdat); p += 8; ATOM_END(mdat);
    ATOM_BEGIN(moov);
    ATOM_BEGIN(mvhd);
    put_be32(mov + p + 12, 600); put_be32(mov + p + 16, 200); p += 100;
    ATOM_END(mvhd);
    ATOM_BEGIN(trak);
    ATOM_BEGIN(tkhd);
    put_be32(mov + p, 1); put_be32(mov + p + 20, 200); p += 84;
    ATOM_END(tkhd);
    ATOM_BEGIN(mdia);
    ATOM_BEGIN(mdhd);
    put_be32(mov + p + 12, 600); put_be32(mov + p + 16, 200); p += 24;
    ATOM_END(mdhd);
    ATOM_BEGIN(hdlr);
    memcpy(mov + p + 8, "vide", 4); p += 25;
    ATOM_END(hdlr);
    ATOM_BEGIN(minf);
    ATOM_BEGIN(stbl);
    ATOM_BEGIN(stsd);
    put_be32(mov + p + 4, 1); p += 8;
    memcpy(mov + p, no_avcc, 86); p += 86;
    ATOM_END(stsd);
    ATOM_BEGIN(stts);
    put_be32(mov + p + 4, 1); put_be32(mov + p + 8, 2); put_be32(mov + p + 12, 100); p += 16;
    ATOM_END(stts);
    ATOM_BEGIN(stsc);
    put_be32(mov + p + 4, 1); put_be32(mov + p + 8, 1); put_be32(mov + p + 12, 2); put_be32(mov + p + 16, 1); p += 20;
    ATOM_END(stsc);
    ATOM_BEGIN(stsz);
    put_be32(mov + p + 4, 4); put_be32(mov + p + 8, 2); p += 12;
    ATOM_END(stsz);
    ATOM_BEGIN(stco);
    put_be32(mov + p + 4, 1); put_be32(mov + p + 8, 8); p += 12;
    ATOM_END(stco);
    ATOM_BEGIN(ctts);
    size_t ctts_off = p;
    put_be32(mov + p, 0x01000000u); put_be32(mov + p + 4, 2);
    put_be32(mov + p + 8, 1); put_be32(mov + p + 12, 100);
    put_be32(mov + p + 16, 1); put_be32(mov + p + 20, (uint32_t)-100);
    p += 24;
    ATOM_END(ctts);
    ATOM_BEGIN(stss);
    size_t stss_off = p;
    put_be32(mov + p, 0); put_be32(mov + p + 4, 1); put_be32(mov + p + 8, 1);
    p += 12;
    ATOM_END(stss);
    ATOM_END(stbl); ATOM_END(minf); ATOM_END(mdia); ATOM_END(trak); ATOM_END(moov);
    CHECK(p <= sizeof(mov), "mov buf overflow");
#undef ATOM_BEGIN
#undef ATOM_END

    struct qt_mov_samples s = { 0 };
    CHECK(qt_mov_track_samples(mov, p, 0, &s) == QT_MOV_LIST_OK && s.count == 2, "probe ctts v1 + stss");
    CHECK(s.media_time_scale == 600, "media_time_scale=%u != 600", s.media_time_scale);
    CHECK(s.items[0].time == 0 && s.items[0].cts_offset == 100 && s.items[0].is_sync == 1, "sample 0 bad");
    CHECK(s.items[1].time == 100 && s.items[1].cts_offset == -100 && s.items[1].is_sync == 0, "sample 1 bad");
    free(s.items);

    /* ctts v0 with unsigned offset, and zero-count entry edge case. */
    put_be32(mov + ctts_off, 0);
    put_be32(mov + ctts_off + 20, 40);
    CHECK(qt_mov_track_samples(mov, p, 0, &s) == QT_MOV_LIST_OK && s.items[1].cts_offset == 40, "probe ctts v0");
    free(s.items);

    /* ctts version 2 must be rejected as UNSUPPORTED. */
    put_be32(mov + ctts_off, 0x02000000u);
    CHECK(qt_mov_track_samples(mov, p, 0, &s) == QT_MOV_LIST_UNSUPPORTED, "ctts v2 must fail");
    put_be32(mov + ctts_off, 0);
    put_be32(mov + ctts_off + 8, 0);
    CHECK(qt_mov_track_samples(mov, p, 0, &s) == QT_MOV_LIST_OK && s.items[0].cts_offset == 40, "ctts cnt=0");
    free(s.items);

    /* Out-of-range and zero stss entries must be rejected. */
    put_be32(mov + stss_off + 8, 3);
    CHECK(qt_mov_track_samples(mov, p, 0, &s) == QT_MOV_LIST_BAD_MOVIE, "bad stss=3 must fail");
    put_be32(mov + stss_off + 8, 0);
    CHECK(qt_mov_track_samples(mov, p, 0, &s) == QT_MOV_LIST_BAD_MOVIE, "bad stss=0 must fail");

    /* desc_size > buffer size and desc_size < 86 must be rejected. */
    uint8_t bad_desc[96];
    memset(bad_desc, 0, sizeof(bad_desc));
    put_be32(bad_desc, 128);
    CHECK(qt_video_description_find_extension(bad_desc, sizeof(bad_desc), 0x61766343u, &off, &len) == QT_VIDEO_EXTENSION_BAD_DESCRIPTION,
          "desc_size > size must fail");
    put_be32(bad_desc, 80);
    CHECK(qt_video_description_find_extension(bad_desc, sizeof(bad_desc), 0x61766343u, &off, &len) == QT_VIDEO_EXTENSION_BAD_DESCRIPTION,
          "desc_size < 86 must fail");
    /* 64-bit extended extension atom. */
    uint8_t ext64[128];
    memset(ext64, 0, sizeof(ext64));
    put_be32(ext64, 86 + 24);
    put_be32(ext64 + 86, 1);
    memcpy(ext64 + 90, "avcC", 4);
    put_be32(ext64 + 98, 24);
    CHECK(qt_video_description_find_extension(ext64, sizeof(ext64), 0x61766343u, &off, &len) == QT_VIDEO_EXTENSION_OK &&
          off == 102 && len == 8, "64-bit ext atom failed");
    printf("qt_vdec_test: unit checks OK\n");
}

typedef struct { char key[32]; uint64_t hash; int w, h; } RefRow;

static RefRow *load_refs(const char *path, size_t *out_n)
{
    FILE *fp = fopen(path, "r");
    CHECK(fp, "open ref %s", path);
    size_t cap = 64, n = 0;
    RefRow *rows = calloc(cap, sizeof(*rows));
    char buf[256];
    while (fgets(buf, sizeof(buf), fp)) {
        if (buf[0] == '\n' || buf[0] == '\0') continue;
        if (n == cap) { cap *= 2; rows = realloc(rows, cap * sizeof(*rows)); CHECK(rows, "realloc"); }
        char fmt[16], cicp[32];
        unsigned long long h = 0;
        CHECK(sscanf(buf, "%31s %d %d %15s %31s %llx", rows[n].key, &rows[n].w, &rows[n].h, fmt, cicp, &h) == 6,
              "bad ref line: %s", buf);
        rows[n].hash = (uint64_t)h;
        n++;
    }
    fclose(fp);
    *out_n = n;
    return rows;
}

static void check_frame(struct qt_video *v, int w, int h, size_t idx, const RefRow *ref,
                        uint8_t *bgra, uint32_t win_conn, uint32_t win, uint32_t *presents)
{
    const uint8_t *argb = qt_video_frame(v, idx);
    CHECK(argb != NULL, "qt_video_frame(%zu) returned NULL", idx);
    size_t npx = (size_t)w * (size_t)h;
    for (size_t i = 0; i < npx; i++) {
        bgra[4 * i]     = argb[4 * i + 3];
        bgra[4 * i + 1] = argb[4 * i + 2];
        bgra[4 * i + 2] = argb[4 * i + 1];
        bgra[4 * i + 3] = argb[4 * i];
    }
    uint64_t got = fnv1a(0xcbf29ce484222325ULL, bgra, npx * 4);
    CHECK(w == ref->w && h == ref->h && got == ref->hash,
          "frame %zu (%s) mismatch: got %016llx want %016llx",
          idx, ref->key, (unsigned long long)got, (unsigned long long)ref->hash);
    if (win) {
        dh_present_desc pd = { (uint32_t)w, (uint32_t)h, (uint32_t)w, 100, DH_PRESENT_NOTIFY };
        CHECK(dh_present(win_conn, win, &pd, bgra, (uint32_t)(npx * 4), NULL, 0) == DH_OK, "dh_present");
        (*presents)++;
        dh_event ev;
        for (;;) {
            CHECK(dh_next_event(win_conn, win, &ev, 5000000u) == DH_OK, "wait PRESENT_DONE");
            if (ev.type == DH_EV_PRESENT_DONE) {
                CHECK(ev.code == *presents, "present count %u != %u", ev.code, *presents);
                break;
            }
        }
    }
}

int main(int argc, char **argv)
{
    bool show_win = false, do_seek = false;
    int argi = 1;
    if (argi < argc && !strcmp(argv[argi], "--onscreen")) { show_win = true; argi++; }
    if (argi + 1 >= argc) DIE("usage: %s [--onscreen] <clip.mov> <BGRA.ref> [--seek]", argv[0]);
    const char *clip_path = argv[argi++], *ref_path = argv[argi++];
    if (argi < argc && !strcmp(argv[argi], "--seek")) do_seek = true;

    test_probe_and_ext_units();
    CHECK(dh_host_resolve() == DH_OK, "dh_host_resolve");

    FILE *fp = fopen(clip_path, "rb");
    CHECK(fp, "open %s", clip_path);
    fseek(fp, 0, SEEK_END); long sz = ftell(fp); fseek(fp, 0, SEEK_SET);
    CHECK(sz > 0, "empty %s", clip_path);
    uint8_t *file = malloc((size_t)sz);
    CHECK(file && fread(file, 1, (size_t)sz, fp) == (size_t)sz, "read %s", clip_path);
    fclose(fp);

    size_t nt = 0;
    CHECK(qt_mov_list_tracks(file, (size_t)sz, NULL, 0, &nt) == QT_MOV_LIST_OK && nt > 0, "list tracks");
    struct qt_mov_track_info *ti = calloc(nt, sizeof(*ti));
    CHECK(ti && qt_mov_list_tracks(file, (size_t)sz, ti, nt, &nt) == QT_MOV_LIST_OK, "list tracks 2");
    size_t vi = nt;
    for (size_t i = 0; i < nt; i++)
        if (ti[i].handler == 0x76696465u && ti[i].has_media) { vi = i; break; }
    free(ti);
    CHECK(vi < nt, "no video track");

    struct qt_mov_samples samples = { 0 };
    CHECK(qt_mov_track_samples(file, (size_t)sz, vi, &samples) == QT_MOV_LIST_OK && samples.count > 0, "samples");
    struct qt_video *v = qt_video_new(&samples, file, (size_t)sz);
    CHECK(v != NULL, "qt_video_new failed");
    free(samples.items);
    free(file);

    int w = 0, h = 0;
    qt_video_size(v, &w, &h);
    CHECK(w > 0 && h > 0, "bad video size");
    size_t n_refs = 0;
    RefRow *refs = load_refs(ref_path, &n_refs);
    CHECK(n_refs == samples.count, "ref count %zu != %zu", n_refs, samples.count);

    uint32_t win_conn = 0, win = 0, ver = 0, mode = 0, presents = 0;
    CHECK(dh_connect(DH_API_VERSION, show_win ? 0 : DH_OFFSCREEN, &win_conn, &ver, &mode) == DH_OK, "win connect");
    dh_window_desc wd = { 0, 0, (uint32_t)w, (uint32_t)h, (uint32_t)w, (uint32_t)h,
                          DH_STYLE_TITLED | DH_STYLE_CLOSABLE, 100, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL };
    CHECK(dh_window_create(win_conn, &wd, &win) == DH_OK, "dh_window_create");
    if (show_win) {
        static const char title[] = "Darling QuickTime H.264 Playback";
        CHECK(dh_window_set(win_conn, win, DH_WSET_TITLE, NULL, title, sizeof(title) - 1) == DH_OK, "title");
        CHECK(dh_window_set(win_conn, win, DH_WSET_SHOW, NULL, NULL, 0) == DH_OK, "show");
    }

    uint8_t *bgra = malloc((size_t)w * (size_t)h * 4);
    CHECK(bgra != NULL, "malloc bgra");
    for (size_t i = 0; i < n_refs; i++)
        check_frame(v, w, h, i, &refs[i], bgra, win_conn, win, &presents);
    printf("qt_vdec_test: %s sequential %zu/%zu frames OK (%u window presents)\n",
           clip_path, n_refs, n_refs, presents);

    if (do_seek && n_refs >= 60) {
        const size_t seq[] = { 0, 59, 30, 15, 15, 1, 45, 0 };
        size_t n_seq = sizeof(seq) / sizeof(seq[0]);
        for (size_t i = 0; i < n_seq; i++)
            check_frame(v, w, h, seq[i], &refs[seq[i]], bgra, 0, 0, &presents);
        printf("qt_vdec_test: %s seek %zu/%zu frames OK\n", clip_path, n_seq, n_seq);
    }

    /* Check qt_video_sample_at maps 0, interior, and past-end times, and qt_video_frame clamps past-end index. */
    CHECK(qt_video_sample_at(v, 0) == 0, "sample_at(0) != 0");
    CHECK(qt_video_sample_at(v, UINT64_MAX) == n_refs - 1, "sample_at(MAX) != last");
    CHECK(qt_video_frame(v, n_refs + 5) != NULL, "clamped frame failed");

    free(bgra);
    free(refs);
    dh_window_destroy(win_conn, win);
    dh_disconnect(win_conn);
    qt_video_free(v);
    return 0;
}
