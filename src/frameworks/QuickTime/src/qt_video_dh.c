/* SPDX-License-Identifier: GPL-3.0-or-later
 * QuickTime: H.264 ('avc1'/'h264') track decoder backed by libdarlinghost.
 * Pure C (gnu99+): works on ppc32, i386, x86_64 and arm64 without libdispatch.
 */
#include "qt_video_dh.h"

#include <darlinghost.h>
#include <limits.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#ifdef __APPLE__
#include <mach/mach_time.h>
#else
#include <time.h>
#endif

#define QT_DH_MAX_DIM 4096
#define QT_DH_DEADLINE_US (10ULL * 1000000ULL)
#define QT_DH_STEP_US 5000000u
#define QT_DH_RING_MIN (64u << 10)
#define QT_DH_RING_MAX (128u << 20)
#define QT_DH_RING_DEF (8u << 20)
#define QT_DH_LOOKAHEAD 16u
#define QT_DH_CACHE_BUDGET (32u << 20)
#define QT_DH_CACHE_MAX 8u
#define QT_DH_BARRIER_BASE 0xC000000000000000ULL
#define QT_FOURCC_AVCC 0x61766343u

typedef struct { uint32_t conn, refs; } dh_conn_ref;
struct dh_cache_slot { uint8_t *buf; size_t disp; uint64_t age; int valid; };
struct sort_entry { int64_t pts; size_t dec; };

struct qt_video_dh {
    dh_conn_ref *cref;
    uint32_t sess, frame_bytes, avcc_len, ring_bytes, timescale;
    int width, height;
    uint8_t *avcc, *data, *argb;
    struct qt_mov_sample *samples;
    int64_t *pts;
    size_t *disp_to_dec, *dec_to_disp, *prev_sync;
    size_t count, current_disp, cache_cap, next_submit, max_emitted_disp;
    uint64_t cache_clock, barrier_seq;
    struct dh_cache_slot *cache;
    int has_current, any_emitted, need_discont, flushed, terminal;
};

static pthread_mutex_t g_conn_mu = PTHREAD_MUTEX_INITIALIZER;
static dh_conn_ref *g_conn;
#ifdef __APPLE__
static pthread_once_t g_tb_once = PTHREAD_ONCE_INIT;
static mach_timebase_info_data_t g_tb;
static void init_tb(void) { mach_timebase_info(&g_tb); }
#endif

static uint64_t now_us(void)
{
#ifdef __APPLE__
    pthread_once(&g_tb_once, init_tb);
    uint64_t t = mach_absolute_time();
    return ((t / g_tb.denom) * g_tb.numer + ((t % g_tb.denom) * g_tb.numer) / g_tb.denom) / 1000ULL;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000);
#endif
}
static uint32_t step_us(uint64_t deadline)
{
    uint64_t now = now_us();
    if (now >= deadline) return 0;
    uint64_t rem = deadline - now;
    return rem > QT_DH_STEP_US ? QT_DH_STEP_US : (uint32_t)rem;
}
static int cmp_sort(const void *a, const void *b)
{
    const struct sort_entry *x = a, *y = b;
    return x->pts != y->pts ? (x->pts < y->pts ? -1 : 1) : (x->dec < y->dec ? -1 : (x->dec > y->dec ? 1 : 0));
}
static int32_t conn_acquire(dh_conn_ref **out)
{
    pthread_mutex_lock(&g_conn_mu);
    if (!g_conn) {
        uint32_t c = 0, ver = 0, mode = 0;
        int32_t r = dh_connect(DH_API_VERSION, 0, &c, &ver, &mode);
        if (r == DH_E_PROVIDER) r = dh_connect(DH_API_VERSION, DH_OFFSCREEN, &c, &ver, &mode);
        if (r != DH_OK) { pthread_mutex_unlock(&g_conn_mu); return r; }
        dh_conn_ref *cr = malloc(sizeof(*cr));
        if (!cr) { pthread_mutex_unlock(&g_conn_mu); (void)dh_disconnect(c); return DH_E_LIMIT; }
        cr->conn = c; cr->refs = 0; g_conn = cr;
    }
    g_conn->refs++; *out = g_conn; pthread_mutex_unlock(&g_conn_mu);
    return DH_OK;
}
static void conn_rel(dh_conn_ref *cr, int detach)
{
    if (!cr) return;
    pthread_mutex_lock(&g_conn_mu);
    if (detach && g_conn == cr) g_conn = NULL;
    int drop = (cr->refs > 0 && --cr->refs == 0);
    if (drop && g_conn == cr) g_conn = NULL;
    pthread_mutex_unlock(&g_conn_mu);
    if (drop) { (void)dh_disconnect(cr->conn); free(cr); }
}
static int open_session(struct qt_video_dh *dh)
{
    dh_vdec_desc desc = { .codec = DH_VCODEC_AVC1, .w = (uint32_t)dh->width,
        .h = (uint32_t)dh->height, .out_format = DH_VPIX_BGRA, .ring_bytes = dh->ring_bytes };
    dh_conn_ref *cref = NULL;
    uint32_t sess = 0;
    if (conn_acquire(&cref) != DH_OK) return 0;
    int32_t r = dh_vdec_create(cref->conn, &desc, dh->avcc, dh->avcc_len, &sess);
    if (r == DH_E_HANDLE || r == DH_E_DISCONNECTED || r == DH_E_PROVIDER_GONE) {
        conn_rel(cref, 1);
        if (conn_acquire(&cref) != DH_OK) return 0;
        r = dh_vdec_create(cref->conn, &desc, dh->avcc, dh->avcc_len, &sess);
    }
    if (r != DH_OK) { conn_rel(cref, 0); return 0; }
    dh->cref = cref; dh->sess = sess; dh->terminal = 0;
    return 1;
}
static void cache_clear(struct qt_video_dh *dh) { for (size_t i = 0; i < dh->cache_cap; ++i) dh->cache[i].valid = 0; }
static int copy_swizzle(struct qt_video_dh *dh, uint32_t slot, uint8_t *dst)
{
    dh_plane_layout lay = { .n_planes = 1, .bytes_per_row = { (uint32_t)dh->width * 4u } };
    if (dh_vdec_copy_frame(dh->cref->conn, dh->sess, slot, dst, dh->frame_bytes, &lay) != DH_OK) return 0;
    uint32_t n = (uint32_t)dh->width * (uint32_t)dh->height;
    for (uint32_t i = 0; i < n; ++i) {
        uint8_t *p = dst + (size_t)i * 4u, b = p[0], g = p[1], r = p[2], a = p[3];
        p[0] = a; p[1] = r; p[2] = g; p[3] = b;
    }
    return 1;
}
static void cache_store(struct qt_video_dh *dh, size_t disp, uint32_t slot)
{
    if (!dh->cache_cap) return;
    size_t pick = dh->cache_cap;
    int full = 1;
    for (size_t i = 0; i < dh->cache_cap; ++i) {
        if (dh->cache[i].valid && dh->cache[i].disp == disp) { pick = i; full = 0; break; }
        if (!dh->cache[i].valid && pick == dh->cache_cap) { pick = i; full = 0; }
    }
    if (pick == dh->cache_cap) {
        pick = 0;
        for (size_t i = 1; i < dh->cache_cap; ++i)
            if (dh->cache[i].disp > dh->cache[pick].disp ||
                (dh->cache[i].disp == dh->cache[pick].disp && dh->cache[i].age < dh->cache[pick].age))
                pick = i;
        if (full && disp > dh->cache[pick].disp) return;
    }
    if (!dh->cache[pick].buf && !(dh->cache[pick].buf = malloc(dh->frame_bytes))) return;
    dh->cache[pick].valid = 0;
    if (copy_swizzle(dh, slot, dh->cache[pick].buf)) {
        dh->cache[pick].disp = disp; dh->cache[pick].age = ++dh->cache_clock; dh->cache[pick].valid = 1;
    }
}
static int cache_take(struct qt_video_dh *dh, size_t disp)
{
    for (size_t i = 0; i < dh->cache_cap; ++i) {
        if (dh->cache[i].valid && dh->cache[i].disp == disp) {
            uint8_t *tmp = dh->argb; dh->argb = dh->cache[i].buf; dh->cache[i].buf = tmp;
            dh->cache[i].valid = 0; dh->current_disp = disp; dh->has_current = 1;
            return 1;
        }
    }
    return 0;
}

static int handle_frame(struct qt_video_dh *dh, const dh_vdec_frame *f,
                        size_t target_disp, int *got_target)
{
    if (f->kind == DH_VFRAME_DROPPED) {
        if (f->flags & DH_VFF_TERMINAL) { dh->terminal = 1; return 0; }
        return 1;
    }
    if (f->kind != DH_VFRAME_FRAME) return 1;
    if (f->flags & DH_VFF_TERMINAL) dh->terminal = 1;
    uint64_t tok = dh_u64(f->token_lo, f->token_hi);
    int ok = 1;
    if (tok >= 1 && tok <= dh->count && f->pixel_format == DH_VPIX_BGRA &&
        f->n_planes == 1 && f->w == (uint32_t)dh->width && f->h == (uint32_t)dh->height) {
        size_t f_disp = dh->dec_to_disp[(size_t)(tok - 1)];
        if (!dh->any_emitted || f_disp > dh->max_emitted_disp) dh->max_emitted_disp = f_disp;
        dh->any_emitted = 1;
        if (f_disp == target_disp) {
            if (copy_swizzle(dh, f->slot, dh->argb)) {
                dh->current_disp = target_disp; dh->has_current = 1;
                if (got_target) *got_target = 1;
            } else { dh->terminal = 1; ok = 0; }
        } else if (f_disp > target_disp) {
            cache_store(dh, f_disp, f->slot);
        }
    }
    (void)dh_vdec_release(dh->cref->conn, dh->sess, f->slot);
    return ok;
}
static int drain_ready(struct qt_video_dh *dh, size_t target_disp, int *got_target)
{
    for (;;) {
        dh_vdec_frame f;
        int32_t r = dh_vdec_next(dh->cref->conn, dh->sess, &f, 0);
        if (r == DH_E_TIMEOUT) return 1;
        if (r != DH_OK) { dh->terminal = 1; return 0; }
        if (f.kind == DH_VFRAME_BARRIER) continue;
        if (!handle_frame(dh, &f, target_disp, got_target)) return 0;
        if (got_target && *got_target) return 1;
        if (dh->terminal) return 0;
    }
}
static int flush_and_drain(struct qt_video_dh *dh, size_t target_disp,
                           int capture, int *got_target, uint64_t deadline)
{
    uint32_t wait = step_us(deadline);
    if (!wait) { dh->terminal = 1; return 0; }
    uint64_t btok = QT_DH_BARRIER_BASE + (++dh->barrier_seq);
    uint32_t tlo, thi;
    dh_set_u64(&tlo, &thi, btok);
    dh->flushed = 1;
    if (dh_vdec_flush(dh->cref->conn, dh->sess, tlo, thi, wait) != DH_OK) {
        dh->terminal = 1; return 0;
    }
    for (;;) {
        if (!(wait = step_us(deadline))) { dh->terminal = 1; return 0; }
        dh_vdec_frame f;
        int32_t r = dh_vdec_next(dh->cref->conn, dh->sess, &f, wait);
        if (r == DH_E_TIMEOUT) continue;
        if (r != DH_OK) { dh->terminal = 1; return 0; }
        if (f.kind == DH_VFRAME_BARRIER) {
            if (dh_u64(f.token_lo, f.token_hi) == btok) return 1;
            continue;
        }
        if (capture) {
            if (!handle_frame(dh, &f, target_disp, got_target) || dh->terminal) return 0;
        } else {
            if (f.kind == DH_VFRAME_FRAME) (void)dh_vdec_release(dh->cref->conn, dh->sess, f.slot);
            if (f.flags & DH_VFF_TERMINAL) { dh->terminal = 1; return 0; }
        }
    }
}

static int seek_to(struct qt_video_dh *dh, size_t target_kf, uint64_t deadline)
{
    if (dh->terminal) {
        if (dh->cref) { (void)dh_vdec_destroy(dh->cref->conn, dh->sess); conn_rel(dh->cref, 0); dh->cref = NULL; }
        if (!open_session(dh)) return 0;
    } else if (!flush_and_drain(dh, dh->count, 0, NULL, deadline)) {
        return 0;
    }
    cache_clear(dh);
    dh->next_submit = target_kf; dh->need_discont = 1;
    dh->any_emitted = 0; dh->max_emitted_disp = 0;
    dh->has_current = 0; dh->flushed = 0;
    return 1;
}

struct qt_video_dh *qt_video_dh_new(const struct qt_mov_samples *samples,
                                    const uint8_t *data, size_t data_length,
                                    int width, int height)
{
    if (!samples || !data || !samples->count || width <= 0 || height <= 0 ||
        width > QT_DH_MAX_DIM || height > QT_DH_MAX_DIM)
        return NULL;
    uint64_t fb = (uint64_t)width * (uint64_t)height * 4u;
    size_t avcc_off = 0, avcc_len = 0, total = 0;
    if (fb > UINT32_MAX || qt_video_description_find_extension(
            samples->description, samples->description_length,
            QT_FOURCC_AVCC, &avcc_off, &avcc_len) != QT_VIDEO_EXTENSION_OK ||
        !avcc_len || avcc_len > UINT32_MAX)
        return NULL;

    uint64_t max_dts = (uint64_t)INT64_MAX - (uint64_t)UINT32_MAX;
    uint32_t max_sample = 0;
    uint32_t max_allowed = QT_DH_RING_MAX / 2u - (uint32_t)sizeof(dh_vdec_record);
    for (size_t i = 0; i < samples->count; ++i) {
        const struct qt_mov_sample *s = &samples->items[i];
        if (s->offset > data_length || s->size > data_length - s->offset ||
            s->size > SIZE_MAX / 2 - total || s->time > max_dts || s->size > max_allowed)
            return NULL;
        if (s->size > max_sample) max_sample = s->size;
        total += s->size;
    }
    uint32_t ring = QT_DH_RING_DEF;
    uint64_t need = ((uint64_t)max_sample + sizeof(dh_vdec_record) + 64u) * 2u;
    while (ring < QT_DH_RING_MAX && (uint64_t)ring < need) ring <<= 1;
    if (ring < QT_DH_RING_MIN) ring = QT_DH_RING_MIN;

    struct qt_video_dh *dh = calloc(1, sizeof(*dh));
    if (!dh) return NULL;
    dh->width = width; dh->height = height; dh->frame_bytes = (uint32_t)fb;
    dh->count = samples->count; dh->avcc_len = (uint32_t)avcc_len;
    dh->ring_bytes = ring;
    dh->timescale = samples->media_time_scale > 0 ? samples->media_time_scale : 600u;
    dh->cache_cap = QT_DH_CACHE_BUDGET / dh->frame_bytes;
    if (dh->cache_cap > QT_DH_CACHE_MAX) dh->cache_cap = QT_DH_CACHE_MAX;

    dh->avcc = malloc(avcc_len);
    dh->samples = calloc(dh->count, sizeof(*dh->samples));
    dh->data = malloc(total ? total : 1);
    dh->pts = calloc(dh->count, sizeof(*dh->pts));
    dh->disp_to_dec = calloc(dh->count, sizeof(*dh->disp_to_dec));
    dh->dec_to_disp = calloc(dh->count, sizeof(*dh->dec_to_disp));
    dh->prev_sync = calloc(dh->count, sizeof(*dh->prev_sync));
    dh->argb = calloc(dh->frame_bytes, 1);
    dh->cache = dh->cache_cap ? calloc(dh->cache_cap, sizeof(*dh->cache)) : NULL;
    struct sort_entry *ord = calloc(dh->count, sizeof(*ord));
    if (!dh->avcc || !dh->samples || !dh->data || !dh->pts || !dh->disp_to_dec ||
        !dh->dec_to_disp || !dh->prev_sync || !dh->argb || (dh->cache_cap && !dh->cache) || !ord) {
        free(ord); qt_video_dh_free(dh); return NULL;
    }
    memcpy(dh->avcc, samples->description + avcc_off, avcc_len);
    size_t at = 0, last_sync = 0;
    for (size_t i = 0; i < dh->count; ++i) {
        dh->samples[i] = samples->items[i];
        dh->samples[i].offset = at;
        memcpy(dh->data + at, data + samples->items[i].offset, samples->items[i].size);
        at += samples->items[i].size;
        dh->pts[i] = (int64_t)dh->samples[i].time + dh->samples[i].cts_offset;
        ord[i].pts = dh->pts[i]; ord[i].dec = i;
        if (dh->samples[i].is_sync) last_sync = i;
        dh->prev_sync[i] = last_sync;
    }
    qsort(ord, dh->count, sizeof(*ord), cmp_sort);
    for (size_t k = 0; k < dh->count; ++k) {
        dh->disp_to_dec[k] = ord[k].dec;
        dh->dec_to_disp[ord[k].dec] = k;
    }
    free(ord);
    if (!open_session(dh)) { qt_video_dh_free(dh); return NULL; }
    dh->need_discont = 1;
    return dh;
}

void qt_video_dh_free(struct qt_video_dh *dh)
{
    if (!dh) return;
    if (dh->cref) { (void)dh_vdec_destroy(dh->cref->conn, dh->sess); conn_rel(dh->cref, 0); }
    for (size_t i = 0; dh->cache && i < dh->cache_cap; ++i) free(dh->cache[i].buf);
    free(dh->cache); free(dh->avcc); free(dh->samples); free(dh->data);
    free(dh->pts); free(dh->disp_to_dec); free(dh->dec_to_disp);
    free(dh->prev_sync); free(dh->argb); free(dh);
}

size_t qt_video_dh_sample_at(const struct qt_video_dh *dh, uint64_t time)
{
    size_t low = 0, high = dh->count;
    while (high - low > 1) {
        size_t mid = low + (high - low) / 2;
        int64_t p = dh->pts[dh->disp_to_dec[mid]];
        if (p < 0 || (uint64_t)p <= time) low = mid;
        else high = mid;
    }
    return low;
}

const uint8_t *qt_video_dh_frame(struct qt_video_dh *dh, size_t disp_index)
{
    if (disp_index >= dh->count) disp_index = dh->count - 1;
    if (dh->has_current && dh->current_disp == disp_index) return dh->argb;
    if (cache_take(dh, disp_index)) return dh->argb;

    size_t target_dec = dh->disp_to_dec[disp_index], target_kf = dh->prev_sync[target_dec];
    uint64_t deadline = now_us() + QT_DH_DEADLINE_US;
    if ((dh->terminal || (dh->any_emitted && disp_index <= dh->max_emitted_disp) ||
         dh->flushed || target_kf > dh->next_submit) && !seek_to(dh, target_kf, deadline))
        return NULL;

    size_t limit = target_dec + QT_DH_LOOKAHEAD;
    if (limit > dh->count || limit < target_dec) limit = dh->count;
    int got = 0;
    while (now_us() < deadline) {
        if (!drain_ready(dh, disp_index, &got)) return got ? dh->argb : NULL;
        if (got) return dh->argb;
        if (dh->next_submit >= limit) break;
        uint32_t wait = step_us(deadline);
        if (!wait) return NULL;
        const struct qt_mov_sample *s = &dh->samples[dh->next_submit];
        dh_vdec_record rec = { .len = s->size, .timescale = dh->timescale,
            .flags = (s->is_sync ? DH_VREC_KEYFRAME : 0) | (dh->need_discont ? DH_VREC_DISCONTINUITY : 0) };
        dh_set_u64(&rec.pts_lo, &rec.pts_hi, (uint64_t)dh->pts[dh->next_submit]);
        dh_set_u64(&rec.dts_lo, &rec.dts_hi, s->time);
        dh_set_u64(&rec.token_lo, &rec.token_hi, (uint64_t)(dh->next_submit + 1));
        int32_t r = dh_vdec_submit(dh->cref->conn, dh->sess, &rec, dh->data + s->offset, s->size, wait);
        if (r == DH_E_TIMEOUT) continue;
        if (r != DH_OK) { dh->terminal = 1; return NULL; }
        dh->next_submit++; dh->need_discont = 0;
    }
    if (now_us() >= deadline) return NULL;
    (void)flush_and_drain(dh, disp_index, 1, &got, deadline);
    return got ? dh->argb : NULL;
}
