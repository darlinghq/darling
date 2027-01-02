/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "avpe_demux_mp4.h"
#include "qt_mov_probe.h"

#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MP4_MOOV_MAX (64u << 20)
#define MP4_SAMPLE_MAX (64u << 20)
#define MP4_US_PER_SEC 1000000LL

struct mp4_track {
    AVPETrackInfo info;
    uint32_t scale;
    struct qt_mov_samples raw;
    int64_t *pts, start_ticks;
    size_t cursor, cookie_len;
    bool active, has_asbd;
    AudioStreamBasicDescription asbd;
    uint8_t *cookie;
};

struct avpe_mp4 {
    int fd, video_track, audio_track, track_count;
    uint64_t file_size;
    uint8_t *moov;
    size_t moov_len;
    int64_t duration_us;
    struct mp4_track *tracks;
};

static uint16_t be16(const uint8_t *p) { return (uint16_t)(((uint16_t)p[0] << 8) | p[1]); }
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static uint64_t be64(const uint8_t *p) { return ((uint64_t)be32(p) << 32) | be32(p + 4); }

static int64_t rescale_i64(int64_t v, int64_t num, int64_t den)
{
    if (den <= 0) return 0;
    __int128 q = ((__int128)v * (__int128)num) / den;
    return q > INT64_MAX ? INT64_MAX : (q < INT64_MIN ? INT64_MIN : (int64_t)q);
}

static bool pread_full(int fd, uint8_t *buf, size_t len, uint64_t off)
{
    size_t done = 0;
    while (done < len) {
        if (off + done > (uint64_t)INT64_MAX) return false;
        ssize_t n = pread(fd, buf + done, len - done, (off_t)(off + done));
        if (n < 0) { if (errno == EINTR) continue; return false; }
        if (n == 0) return false;
        done += (size_t)n;
    }
    return true;
}

static bool read_moov_atom(int fd, uint64_t file_size, uint8_t **out_buf, size_t *out_len)
{
    uint64_t off = 0;
    while (off < file_size) {
        uint8_t hdr[16];
        if (file_size - off < 8 || !pread_full(fd, hdr, 8, off)) return false;
        uint64_t sz = be32(hdr);
        size_t hlen = 8;
        if (sz == 0) sz = file_size - off;
        else if (sz == 1) {
            if (file_size - off < 16 || !pread_full(fd, hdr + 8, 8, off + 8)) return false;
            sz = be64(hdr + 8); hlen = 16;
        }
        if (sz < hlen || sz > file_size - off) return false;
        if (!memcmp(hdr + 4, "moov", 4)) {
            if (sz > MP4_MOOV_MAX) return false;
            uint8_t *buf = malloc((size_t)sz);
            if (!buf) return false;
            if (!pread_full(fd, buf, (size_t)sz, off)) { free(buf); return false; }
            *out_buf = buf; *out_len = (size_t)sz;
            return true;
        }
        off += sz;
    }
    return false;
}

static void init_audio_track(struct mp4_track *tr)
{
    const uint8_t *d = tr->raw.description;
    size_t dlen = tr->raw.description_length;
    if (!d || dlen < 36) return;
    uint32_t fmt = be32(d + 4), sr = be32(d + 32) >> 16;
    uint16_t ver = be16(d + 16), ch = be16(d + 24), bits = be16(d + 26);
    if (!sr || !ch || ch > 8) return;

    AudioStreamBasicDescription *a = &tr->asbd;
    memset(a, 0, sizeof(*a));
    a->mSampleRate = sr; a->mChannelsPerFrame = ch;
    tr->info.sampleRate = (int)sr; tr->info.channels = (int)ch;
    if (fmt == 0x6d703461u) { /* 'mp4a' */
        size_t eoff = 0, elen = 0;
        if (qt_sound_description_find_extension(d, dlen, be32(d), ver <= 2 ? ver : 0,
                                                0x65736473u, &eoff, &elen) == QT_SOUND_EXTENSION_OK && elen > 4) {
            tr->cookie = malloc(elen - 4);
            if (tr->cookie) { memcpy(tr->cookie, d + eoff + 4, elen - 4); tr->cookie_len = elen - 4; }
        }
        a->mFormatID = kAudioFormatMPEG4AAC; a->mFramesPerPacket = 1024;
    } else if (fmt == 0x74776f73u || fmt == 0x736f7774u || fmt == 0x72617720u) {
        if (bits != 8 && bits != 16 && bits != 24 && bits != 32) return;
        a->mFormatID = kAudioFormatLinearPCM;
        a->mFormatFlags = kAudioFormatFlagIsPacked |
            (fmt == 0x72617720u ? 0u : kAudioFormatFlagIsSignedInteger) |
            (fmt == 0x74776f73u ? kAudioFormatFlagIsBigEndian : 0u);
        a->mBitsPerChannel = bits; a->mFramesPerPacket = 1;
        a->mBytesPerFrame = a->mBytesPerPacket = (UInt32)(bits / 8) * ch;
    } else { tr->info.codecType = fmt; return; }
    tr->info.codecType = a->mFormatID; tr->has_asbd = true;
    AudioStreamBasicDescription out = { .mSampleRate = a->mSampleRate, .mFormatID = kAudioFormatLinearPCM,
        .mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked,
        .mChannelsPerFrame = a->mChannelsPerFrame > 1 ? 2 : 1, .mBitsPerChannel = 32, .mFramesPerPacket = 1 };
    out.mBytesPerFrame = out.mBytesPerPacket = 4 * out.mChannelsPerFrame;
    AudioConverterRef conv = NULL;
    if (AudioConverterNew(a, &out, &conv) == noErr && conv) { tr->info.decodable = true; AudioConverterDispose(conv); }
}

static void init_video_track(struct mp4_track *tr)
{
    const uint8_t *d = tr->raw.description;
    size_t dlen = tr->raw.description_length, off = 0, len = 0;
    if (!d || dlen < 86) return;
    uint32_t fmt = be32(d + 4);
    int w = be16(d + 32), h = be16(d + 34);
    tr->info.width = w; tr->info.height = h; tr->info.codecType = fmt;
    if (fmt == 0x61766331u || fmt == 0x68323634u) {
        tr->info.codecType = kCMVideoCodecType_H264;
        tr->info.decodable = w > 0 && h > 0 &&
            qt_video_description_find_extension(d, dlen, 0x61766343u, &off, &len) == QT_VIDEO_EXTENSION_OK && len > 0;
    } else if (fmt == 0x68766331u || fmt == 0x68657631u) {
        tr->info.codecType = kCMVideoCodecType_HEVC;
        tr->info.decodable = w > 0 && h > 0 &&
            qt_video_description_find_extension(d, dlen, 0x68766343u, &off, &len) == QT_VIDEO_EXTENSION_OK && len > 0;
    }
}

static bool build_track(avpe_mp4 *m, size_t idx, const struct qt_mov_track_info *ti, struct mp4_track *tr)
{
    tr->info.streamIndex = (int)idx; tr->info.trackID = (int64_t)idx + 1;
    if (ti->handler == 0x76696465u) tr->info.type = AVPETrackVideo;
    else if (ti->handler == 0x736f756eu) tr->info.type = AVPETrackAudio;
    else { tr->info.type = AVPETrackOther; return true; }
    if (!ti->has_media || !ti->media_time_scale) return true;
    if (qt_mov_track_samples(m->moov, m->moov_len, idx, &tr->raw) != QT_MOV_LIST_OK || !tr->raw.count) return true;
    tr->scale = tr->raw.media_time_scale ? tr->raw.media_time_scale : ti->media_time_scale;
    if (!tr->scale || tr->scale > INT32_MAX) return true;
    for (size_t i = 0; i < tr->raw.count; i++) {
        const struct qt_mov_sample *s = &tr->raw.items[i];
        if (s->offset > m->file_size || s->size > m->file_size - s->offset ||
            s->size > MP4_SAMPLE_MAX || s->time > (uint64_t)(INT64_MAX / 2)) {
            free(tr->raw.items); tr->raw.items = NULL; tr->raw.count = 0; return true;
        }
    }
    tr->pts = calloc(tr->raw.count, sizeof(*tr->pts));
    if (!tr->pts) return false;
    int64_t min_pts = (int64_t)tr->raw.items[0].time + tr->raw.items[0].cts_offset;
    for (size_t i = 0; i < tr->raw.count; i++) {
        tr->pts[i] = (int64_t)tr->raw.items[i].time + tr->raw.items[i].cts_offset;
        if (tr->pts[i] < min_pts) min_pts = tr->pts[i];
    }
    tr->start_ticks = min_pts;
    tr->info.durationUs = rescale_i64((int64_t)ti->media_duration, MP4_US_PER_SEC, (int64_t)tr->scale);
    if (tr->info.type == AVPETrackVideo) {
        init_video_track(tr);
        if (tr->info.durationUs > 0) tr->info.frameRate = (float)((double)tr->raw.count * 1e6 / (double)tr->info.durationUs);
        tr->active = tr->info.decodable;
        if (m->video_track < 0 && tr->active) m->video_track = (int)idx;
    } else {
        init_audio_track(tr);
        tr->active = tr->info.decodable;
        if (m->audio_track < 0 && tr->active) m->audio_track = (int)idx;
    }
    return true;
}

avpe_mp4 *avpe_mp4_open(const char *path)
{
    if (!path) return NULL;
    avpe_mp4 *m = calloc(1, sizeof(*m));
    if (!m) return NULL;
    m->fd = open(path, O_RDONLY | O_CLOEXEC); m->video_track = m->audio_track = -1;
    struct stat st;
    if (m->fd < 0 || fstat(m->fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0) {
        avpe_mp4_close(m); return NULL;
    }
    m->file_size = (uint64_t)st.st_size;
    struct qt_mov_header hdr;
    size_t nt = 0;
    if (!read_moov_atom(m->fd, m->file_size, &m->moov, &m->moov_len) ||
        qt_mov_probe(m->moov, m->moov_len, &hdr) != QT_MOV_OK || hdr.has_unsupported ||
        qt_mov_list_tracks(m->moov, m->moov_len, NULL, 0, &nt) != QT_MOV_LIST_OK || !nt || nt > INT_MAX) {
        avpe_mp4_close(m); return NULL;
    }
    struct qt_mov_track_info *infos = calloc(nt, sizeof(*infos));
    m->tracks = calloc(nt, sizeof(*m->tracks));
    if (!infos || !m->tracks || qt_mov_list_tracks(m->moov, m->moov_len, infos, nt, &nt) != QT_MOV_LIST_OK) {
        free(infos); avpe_mp4_close(m); return NULL;
    }
    m->track_count = (int)nt;
    for (size_t i = 0; i < nt; i++)
        if (!build_track(m, i, &infos[i], &m->tracks[i])) { free(infos); avpe_mp4_close(m); return NULL; }
    free(infos);
    if (hdr.duration != UINT32_MAX && hdr.duration != UINT64_MAX && hdr.duration <= INT64_MAX)
        m->duration_us = rescale_i64((int64_t)hdr.duration, MP4_US_PER_SEC, (int64_t)hdr.timescale);
    for (int i = 0; i < m->track_count; i++)
        if (m->tracks[i].info.durationUs > m->duration_us) m->duration_us = m->tracks[i].info.durationUs;
    for (int i = 0; i < m->track_count; i++)
        if (m->tracks[i].info.durationUs <= 0) m->tracks[i].info.durationUs = m->duration_us;
    if (m->video_track < 0 && m->audio_track < 0) { avpe_mp4_close(m); return NULL; }
    return m;
}

void avpe_mp4_close(avpe_mp4 *m)
{
    if (!m) return;
    for (int i = 0; m->tracks && i < m->track_count; i++) {
        free(m->tracks[i].raw.items); free(m->tracks[i].pts); free(m->tracks[i].cookie);
    }
    free(m->tracks); free(m->moov);
    if (m->fd >= 0) close(m->fd);
    free(m);
}

int64_t avpe_mp4_duration_us(const avpe_mp4 *m) { return m ? m->duration_us : 0; }
int avpe_mp4_track_count(const avpe_mp4 *m) { return m ? m->track_count : 0; }
const AVPETrackInfo *avpe_mp4_track(const avpe_mp4 *m, int i) { return (m && i >= 0 && i < m->track_count) ? &m->tracks[i].info : NULL; }
int avpe_mp4_video_track(const avpe_mp4 *m) { return m ? m->video_track : -1; }
int avpe_mp4_audio_track(const avpe_mp4 *m) { return m ? m->audio_track : -1; }

bool avpe_mp4_read_packet(avpe_mp4 *m, AVPEPacket *out)
{
    if (!m || !out) return false;
    int pick = -1; uint64_t best_off = UINT64_MAX;
    for (int i = 0; i < m->track_count; i++) {
        struct mp4_track *tr = &m->tracks[i];
        if (tr->active && tr->cursor < tr->raw.count && (pick < 0 || tr->raw.items[tr->cursor].offset < best_off)) {
            pick = i; best_off = tr->raw.items[tr->cursor].offset;
        }
    }
    if (pick < 0) return false;
    struct mp4_track *tr = &m->tracks[pick];
    size_t idx = tr->cursor++;
    const struct qt_mov_sample *s = &tr->raw.items[idx];
    uint8_t *buf = malloc(s->size ? s->size : 1);
    if (!buf) return false;
    if (s->size && !pread_full(m->fd, buf, s->size, s->offset)) { free(buf); return false; }
    out->streamIndex = tr->info.streamIndex; out->timeScale = (int32_t)tr->scale;
    out->pts = tr->pts[idx] - tr->start_ticks; out->dts = (int64_t)s->time - tr->start_ticks;
    out->duration = (idx + 1 < tr->raw.count && tr->raw.items[idx + 1].time > s->time)
        ? (int64_t)(tr->raw.items[idx + 1].time - s->time) : 0;
    out->keyFrame = s->is_sync != 0; out->data = buf; out->size = s->size;
    return true;
}

bool avpe_mp4_seek(avpe_mp4 *m, int trackIndex, int64_t timeUs)
{
    if (!m || trackIndex < 0 || trackIndex >= m->track_count) return false;
    if (timeUs < 0) timeUs = 0;
    struct mp4_track *tr = &m->tracks[trackIndex];
    if (!tr->raw.count || !tr->scale) return false;
    for (int i = 0; i < m->track_count; i++) {
        struct mp4_track *o = &m->tracks[i];
        if (i != trackIndex && !o->active) continue;
        if (!o->raw.count || !o->scale) continue;
        int64_t ot = o->start_ticks + rescale_i64(timeUs, (int64_t)o->scale, MP4_US_PER_SEC);
        size_t pos = 0;
        for (size_t k = 0; k < o->raw.count; k++)
            if (o->raw.items[k].is_sync && o->pts[k] <= ot) pos = k;
        o->cursor = pos;
    }
    return true;
}

bool avpe_mp4_audio_asbd(const avpe_mp4 *m, int i, AudioStreamBasicDescription *asbd, CFDataRef *cookie)
{
    if (!m || i < 0 || i >= m->track_count || !m->tracks[i].has_asbd || !asbd) return false;
    *asbd = m->tracks[i].asbd;
    if (cookie) *cookie = (m->tracks[i].cookie && m->tracks[i].cookie_len)
        ? CFDataCreate(kCFAllocatorDefault, m->tracks[i].cookie, (CFIndex)m->tracks[i].cookie_len) : NULL;
    return true;
}

CFTypeRef avpe_mp4_copy_format_desc(const avpe_mp4 *m, int i)
{
    if (!m || i < 0 || i >= m->track_count) return NULL;
    const struct mp4_track *tr = &m->tracks[i];
    if (tr->info.type == AVPETrackAudio) {
        AudioStreamBasicDescription asbd; CFDataRef cookie = NULL;
        if (!avpe_mp4_audio_asbd(m, i, &asbd, &cookie)) return NULL;
        CMAudioFormatDescriptionRef fd = NULL;
        OSStatus st = CMAudioFormatDescriptionCreate(kCFAllocatorDefault, &asbd, 0, NULL,
            cookie ? (size_t)CFDataGetLength(cookie) : 0, cookie ? CFDataGetBytePtr(cookie) : NULL, NULL, &fd);
        if (cookie) CFRelease(cookie);
        return st == noErr ? fd : NULL;
    }
    if (tr->info.type != AVPETrackVideo || !tr->raw.description || tr->raw.description_length < 86) return NULL;
    const uint8_t *d = tr->raw.description;
    size_t dlen = tr->raw.description_length, off = 0, len = 0;
    uint32_t atom_tag = tr->info.codecType == kCMVideoCodecType_HEVC ? 0x68766343u : 0x61766343u;
    const char *key_c = tr->info.codecType == kCMVideoCodecType_HEVC ? "hvcC" : "avcC";
    if (qt_video_description_find_extension(d, dlen, atom_tag, &off, &len) != QT_VIDEO_EXTENSION_OK || !len) return NULL;
    CFMutableDictionaryRef ext = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFMutableDictionaryRef atoms = CFDictionaryCreateMutable(kCFAllocatorDefault, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDataRef cfg = CFDataCreate(kCFAllocatorDefault, d + off, (CFIndex)len);
    CFStringRef k = CFStringCreateWithCString(kCFAllocatorDefault, key_c, kCFStringEncodingASCII);
    CFDictionarySetValue(atoms, k, cfg);
    CFDictionarySetValue(ext, kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms, atoms);
    CFRelease(k); CFRelease(cfg); CFRelease(atoms);
    size_t coff = 0, clen = 0;
    if (qt_video_description_find_extension(d, dlen, 0x636f6c72u, &coff, &clen) == QT_VIDEO_EXTENSION_OK && clen >= 10 &&
        (!memcmp(d + coff, "nclc", 4) || !memcmp(d + coff, "nclx", 4))) {
        CFStringRef nm;
        if ((nm = CVColorPrimariesGetStringForIntegerCodePoint(be16(d + coff + 4))))
            CFDictionarySetValue(ext, kCMFormatDescriptionExtension_ColorPrimaries, nm);
        if ((nm = CVTransferFunctionGetStringForIntegerCodePoint(be16(d + coff + 6))))
            CFDictionarySetValue(ext, kCMFormatDescriptionExtension_TransferFunction, nm);
        if ((nm = CVYCbCrMatrixGetStringForIntegerCodePoint(be16(d + coff + 8))))
            CFDictionarySetValue(ext, kCMFormatDescriptionExtension_YCbCrMatrix, nm);
        if (!memcmp(d + coff, "nclx", 4) && clen >= 11)
            CFDictionarySetValue(ext, kCMFormatDescriptionExtension_FullRangeVideo,
                                 (d[coff + 10] & 0x80) ? kCFBooleanTrue : kCFBooleanFalse);
    }
    CMVideoFormatDescriptionRef fd = NULL;
    OSStatus st = CMVideoFormatDescriptionCreate(kCFAllocatorDefault, tr->info.codecType, tr->info.width, tr->info.height, ext, &fd);
    CFRelease(ext);
    return st == noErr ? fd : NULL;
}
