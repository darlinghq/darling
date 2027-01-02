/* SPDX-License-Identifier: GPL-3.0-only
 * End-to-end test: Darling AVFoundation AVPlaybackEngine.m + avpe_demux_mp4.c + qt_mov_probe.c
 * + Darling VideoToolbox (vt_backend_darlinghost.c) with ZERO FFmpeg and ZERO Apple AVF/VT.
 * Verifies hostile inputs, AVPEMedia packet decode/seek, and paced AVPEEngine playback/seek
 * presenting real decoded BGRA frames into a real dh-provider window (DH_EV_PRESENT_DONE).
 * Usage: avf_window_test [--onscreen] <clip.mov> <BGRA.ref> [--seek]
 */
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>
#include "AVPlaybackEngine.h"
#include "darlinghost.h"
#include "darlinghost_host.h"

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DIE(fmt, ...) do { fprintf(stderr, "avf_window_test: " fmt "\n", ##__VA_ARGS__); exit(1); } while (0)
#define CHECK(c, fmt, ...) do { if (!(c)) DIE(fmt, ##__VA_ARGS__); } while (0)

static uint64_t fnv1a(uint64_t h, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ULL;
    return h;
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
        if (!buf[0] || buf[0] == '\n') continue;
        if (n == cap) { cap *= 2; rows = realloc(rows, cap * sizeof(*rows)); CHECK(rows, "realloc"); }
        char fmt[16], cicp[32]; unsigned long long h = 0;
        CHECK(sscanf(buf, "%31s %d %d %15s %31s %llx", rows[n].key, &rows[n].w, &rows[n].h, fmt, cicp, &h) == 6,
              "bad ref line: %s", buf);
        rows[n].hash = (uint64_t)h;
        n++;
    }
    fclose(fp); *out_n = n;
    return rows;
}

static uint64_t hash_bgra_pb(CVPixelBufferRef pb, int *ow, int *oh)
{
    CHECK(CVPixelBufferGetPixelFormatType(pb) == kCVPixelFormatType_32BGRA, "expected BGRA");
    size_t w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb);
    CHECK(CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess, "lock");
    const uint8_t *base = CVPixelBufferGetBaseAddress(pb);
    size_t bpr = CVPixelBufferGetBytesPerRow(pb);
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (size_t y = 0; y < h; y++) hash = fnv1a(hash, base + y * bpr, w * 4);
    CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
    *ow = (int)w; *oh = (int)h;
    return hash;
}

static void present_pb(uint32_t conn, uint32_t win, CVPixelBufferRef pb, uint32_t *presents)
{
    size_t w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb);
    CHECK(CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess, "lock");
    const uint8_t *base = CVPixelBufferGetBaseAddress(pb);
    size_t bpr = CVPixelBufferGetBytesPerRow(pb);
    CHECK(bpr % 4 == 0, "bpr not 4-aligned");
    dh_present_desc pd = { (uint32_t)w, (uint32_t)h, (uint32_t)(bpr / 4), 100, DH_PRESENT_NOTIFY };
    CHECK(dh_present(conn, win, &pd, base, (uint32_t)(bpr * h), NULL, 0) == DH_OK, "dh_present");
    CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
    (*presents)++;
    dh_event ev;
    for (;;) {
        CHECK(dh_next_event(conn, win, &ev, 5000000u) == DH_OK, "wait PRESENT_DONE");
        if (ev.type == DH_EV_PRESENT_DONE) {
            CHECK(ev.code == *presents, "present count %u != %u", ev.code, *presents);
            break;
        }
    }
}

static void test_hostile_inputs(void)
{
    CHECK(AVPEMediaOpen(NULL) == NULL, "NULL path");
    CHECK(AVPEMediaOpen("/nonexistent/does_not_exist.mov") == NULL, "missing file");
    char p[] = "/tmp/avf_bad_XXXXXX";
    int fd = mkstemp(p); CHECK(fd >= 0, "mkstemp");
    close(fd);
    CHECK(AVPEMediaOpen(p) == NULL, "empty file");
    fd = open(p, O_WRONLY | O_TRUNC);
    CHECK(fd >= 0 && write(fd, "\x00\x00\x00\x20moov\x00\x00", 10) == 10, "write trunc");
    close(fd);
    CHECK(AVPEMediaOpen(p) == NULL, "truncated moov");
    fd = open(p, O_WRONLY | O_TRUNC);
    CHECK(fd >= 0 && write(fd, "\x00\x00\x00\x04ftyp", 8) == 8, "write bad sz");
    close(fd);
    CHECK(AVPEMediaOpen(p) == NULL, "atom size < 8");
    unlink(p);
    printf("avf_window_test: hostile input checks OK\n");
}

typedef struct {
    const RefRow *refs;
    size_t n_refs, got;
    bool *seen;
} ReaderCtx;

static void reader_cb(void *rc, void *src, OSStatus st, VTDecodeInfoFlags f, CVImageBufferRef ib, CMTime pts, CMTime dur)
{
    (void)src; (void)dur;
    ReaderCtx *ctx = rc;
    CHECK(st == noErr && ib != NULL && !(f & kVTDecodeInfo_FrameDropped), "reader cb st=%d f=%x", (int)st, (unsigned)f);
    int w = 0, h = 0;
    uint64_t hash = hash_bgra_pb((CVPixelBufferRef)ib, &w, &h);
    (void)pts;
    bool matched = false;
    for (size_t i = 0; i < ctx->n_refs; i++) {
        if (!ctx->seen[i] && ctx->refs[i].w == w && ctx->refs[i].h == h && ctx->refs[i].hash == hash) {
            ctx->seen[i] = true; matched = true; break;
        }
    }
    CHECK(matched, "reader unexpected hash %016llx (%dx%d)", (unsigned long long)hash, w, h);
    ctx->got++;
}

static void run_reader_check(const char *clip, const RefRow *refs, size_t n_refs, bool do_seek)
{
    AVPEMedia *m = AVPEMediaOpen(clip);
    CHECK(m != NULL, "AVPEMediaOpen %s", clip);
    int vt = -1;
    for (int i = 0; i < AVPEMediaTrackCount(m); i++)
        if (AVPEMediaTrack(m, i)->type == AVPETrackVideo && AVPEMediaTrack(m, i)->decodable) { vt = i; break; }
    CHECK(vt >= 0, "no decodable video track");
    CMVideoFormatDescriptionRef fd = (CMVideoFormatDescriptionRef)AVPEMediaCopyFormatDescription(m, vt);
    CHECK(fd != NULL, "copy format desc");
    int32_t fmt = kCVPixelFormatType_32BGRA;
    CFNumberRef fn = CFNumberCreate(NULL, kCFNumberSInt32Type, &fmt);
    CFStringRef ak = kCVPixelBufferPixelFormatTypeKey;
    CFDictionaryRef attrs = CFDictionaryCreate(NULL, (const void **)&ak, (const void **)&fn, 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFRelease(fn);
    bool *seen = calloc(n_refs, sizeof(bool));
    ReaderCtx ctx = { refs, n_refs, 0, seen };
    VTDecompressionOutputCallbackRecord rec = { reader_cb, &ctx };
    VTDecompressionSessionRef sess = NULL;
    CHECK(VTDecompressionSessionCreate(NULL, fd, NULL, attrs, &rec, &sess) == noErr, "VT create");
    CFRelease(attrs);
    int stream = AVPEMediaTrack(m, vt)->streamIndex;
    AVPEPacket pkt;
    while (AVPEMediaReadPacket(m, &pkt)) {
        if (pkt.streamIndex != stream || pkt.size == 0) { free(pkt.data); continue; }
        CMBlockBufferRef bb = NULL;
        CHECK(CMBlockBufferCreateWithMemoryBlock(NULL, pkt.data, pkt.size, kCFAllocatorMalloc, NULL, 0, pkt.size, 0, &bb) == noErr, "bb");
        CMSampleTimingInfo ti = { kCMTimeInvalid, CMTimeMake(pkt.pts, pkt.timeScale), CMTimeMake(pkt.dts, pkt.timeScale) };
        size_t sz = pkt.size; CMSampleBufferRef sb = NULL;
        CHECK(CMSampleBufferCreateReady(NULL, bb, fd, 1, 1, &ti, 1, &sz, &sb) == noErr, "sb");
        CFRelease(bb);
        if (!pkt.keyFrame) {
            CFArrayRef att = CMSampleBufferGetSampleAttachmentsArray(sb, true);
            CFDictionarySetValue((CFMutableDictionaryRef)CFArrayGetValueAtIndex(att, 0), kCMSampleAttachmentKey_NotSync, kCFBooleanTrue);
        }
        CHECK(VTDecompressionSessionDecodeFrame(sess, sb, 0, NULL, NULL) == noErr, "decode");
        CFRelease(sb);
    }
    CHECK(VTDecompressionSessionFinishDelayedFrames(sess) == noErr, "finish");
    CHECK(ctx.got == n_refs, "reader got %zu != %zu", ctx.got, n_refs);
    if (do_seek) {
        int64_t mid = AVPEMediaDurationUs(m) / 2;
        CHECK(AVPEMediaSeek(m, vt, mid), "AVPEMediaSeek mid");
        AVPEPacket sp;
        while (AVPEMediaReadPacket(m, &sp) && sp.streamIndex != stream) free(sp.data);
        CHECK(sp.streamIndex == stream && sp.keyFrame && (sp.pts * 1000000LL / sp.timeScale) <= mid, "seek mid bad");
        free(sp.data);
        CHECK(AVPEMediaSeek(m, vt, INT64_MAX), "AVPEMediaSeek INT64_MAX");
        while (AVPEMediaReadPacket(m, &sp) && sp.streamIndex != stream) free(sp.data);
        CHECK(sp.streamIndex == stream && sp.keyFrame, "seek INT64_MAX bad");
        free(sp.data);
        CHECK(AVPEMediaSeek(m, vt, -100), "AVPEMediaSeek neg");
        while (AVPEMediaReadPacket(m, &sp) && sp.streamIndex != stream) free(sp.data);
        CHECK(sp.streamIndex == stream && sp.keyFrame, "seek neg bad");
        free(sp.data);
    }
    VTDecompressionSessionInvalidate(sess); CFRelease(sess); CFRelease(fd);
    free(seen); AVPEMediaClose(m);
    printf("avf_window_test: %s reader %zu/%zu frames OK%s\n", clip, n_refs, n_refs, do_seek ? " + seek OK" : "");
}

typedef struct {
    pthread_mutex_t mu; pthread_cond_t cv;
    const RefRow *refs; size_t n_refs, frames_seen;
    bool ended, seek_done, seek_ok;
    uint32_t win_conn, win, presents;
} PlayerCtx;
static void p_frame(void *c, CVPixelBufferRef pb)
{
    PlayerCtx *pc = c; int w = 0, h = 0; uint64_t hash = hash_bgra_pb(pb, &w, &h);
    bool match = false;
    for (size_t i = 0; i < pc->n_refs; i++)
        if (pc->refs[i].w == w && pc->refs[i].h == h && pc->refs[i].hash == hash) { match = true; break; }
    CHECK(match, "player unexpected frame hash %016llx (%dx%d)", (unsigned long long)hash, w, h);
    pthread_mutex_lock(&pc->mu); present_pb(pc->win_conn, pc->win, pb, &pc->presents);
    pc->frames_seen++; pthread_cond_broadcast(&pc->cv); pthread_mutex_unlock(&pc->mu);
}
static void p_ended(void *c) { PlayerCtx *pc = c; pthread_mutex_lock(&pc->mu); pc->ended = true; pthread_cond_broadcast(&pc->cv); pthread_mutex_unlock(&pc->mu); }
static void p_seek_done(void *c, uint64_t tok, bool ok)
{
    PlayerCtx *pc = c; pthread_mutex_lock(&pc->mu);
    if (tok == 42) { pc->seek_done = true; pc->seek_ok = ok; pthread_cond_broadcast(&pc->cv); }
    pthread_mutex_unlock(&pc->mu);
}

static void run_player_check(const char *clip, const RefRow *refs, size_t n_refs, bool show_win)
{
    AVPEMedia *m = AVPEMediaOpen(clip);
    CHECK(m != NULL && n_refs > 0, "AVPEMediaOpen player %s", clip);
    int64_t durUs = AVPEMediaDurationUs(m);
    int w = refs[0].w, h = refs[0].h;
    uint32_t conn = 0, win = 0, ver = 0, mode = 0;
    CHECK(dh_connect(DH_API_VERSION, show_win ? 0 : DH_OFFSCREEN, &conn, &ver, &mode) == DH_OK, "win connect");
    dh_window_desc wd = { 0, 0, (uint32_t)w, (uint32_t)h, (uint32_t)w, (uint32_t)h,
                          DH_STYLE_TITLED | DH_STYLE_CLOSABLE, 100, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL };
    CHECK(dh_window_create(conn, &wd, &win) == DH_OK, "dh_window_create");
    if (show_win) {
        static const char title[] = "Darling AVFoundation Playback";
        CHECK(dh_window_set(conn, win, DH_WSET_TITLE, NULL, title, sizeof(title) - 1) == DH_OK, "title");
        CHECK(dh_window_set(conn, win, DH_WSET_SHOW, NULL, NULL, 0) == DH_OK, "show");
    }
    PlayerCtx pc = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER,
                     .refs = refs, .n_refs = n_refs, .win_conn = conn, .win = win };
    AVPECallbacks cbs = { .context = &pc, .frame = p_frame, .ended = p_ended, .seekDone = p_seek_done };
    AVPEEngine *eng = AVPEEngineCreate(m, cbs);
    CHECK(eng != NULL, "AVPEEngineCreate");

    struct timespec dl;
    clock_gettime(CLOCK_REALTIME, &dl); dl.tv_sec += 15;
    pthread_mutex_lock(&pc.mu);
    while (pc.frames_seen < 1 && pthread_cond_timedwait(&pc.cv, &pc.mu, &dl) == 0) {}
    CHECK(pc.frames_seen >= 1, "initial preroll frame timed out");
    pthread_mutex_unlock(&pc.mu);

    AVPEEngineSetRate(eng, 4.0f);
    clock_gettime(CLOCK_REALTIME, &dl); dl.tv_sec += 15;
    pthread_mutex_lock(&pc.mu);
    while (!pc.ended && pthread_cond_timedwait(&pc.cv, &pc.mu, &dl) == 0) {}
    CHECK(pc.ended && pc.presents >= 2, "playback ended=%d presents=%u", pc.ended, pc.presents);
    pthread_mutex_unlock(&pc.mu);

    pthread_mutex_lock(&pc.mu);
    size_t before_seek = pc.frames_seen;
    pthread_mutex_unlock(&pc.mu);
    AVPEEngineSeek(eng, durUs / 2, 42);
    clock_gettime(CLOCK_REALTIME, &dl); dl.tv_sec += 15;
    pthread_mutex_lock(&pc.mu);
    while (!pc.seek_done && pthread_cond_timedwait(&pc.cv, &pc.mu, &dl) == 0) {}
    CHECK(pc.seek_done && pc.seek_ok && pc.frames_seen > before_seek, "player seek timed out or showed no frame");
    uint32_t total_presents = pc.presents;
    size_t total_frames = pc.frames_seen;
    pthread_mutex_unlock(&pc.mu);

    AVPEEngineDestroy(eng);
    pthread_cond_destroy(&pc.cv);
    pthread_mutex_destroy(&pc.mu);
    dh_window_destroy(conn, win);
    dh_disconnect(conn);
    printf("avf_window_test: %s player OK (%zu frames, %u window presents, seek OK)\n",
           clip, total_frames, total_presents);
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        bool show_win = false, do_seek = false;
        int argi = 1;
        if (argi < argc && !strcmp(argv[argi], "--onscreen")) { show_win = true; argi++; }
        if (argi + 1 >= argc) DIE("usage: %s [--onscreen] <clip.mov> <BGRA.ref> [--seek]", argv[0]);
        const char *clip = argv[argi++], *ref = argv[argi++];
        if (argi < argc && !strcmp(argv[argi], "--seek")) do_seek = true;
        CHECK(dh_host_resolve() == DH_OK, "dh_host_resolve");
        test_hostile_inputs();
        size_t n_refs = 0;
        RefRow *refs = load_refs(ref, &n_refs);
        run_reader_check(clip, refs, n_refs, do_seek);
        run_player_check(clip, refs, n_refs, show_win);
        free(refs);
    }
    return 0;
}
