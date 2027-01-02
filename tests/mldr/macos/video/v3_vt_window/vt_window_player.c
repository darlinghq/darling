/* SPDX-License-Identifier: GPL-3.0-only
 * End-to-end test: demux real H.264 .mov with Darling's qt_mov_probe.c, decode through Darling's
 * VideoToolbox (VTSessions.c + vt_backend_darlinghost.c) over libdarlinghost, verify every frame
 * byte-for-byte against host AVAssetReader hashes, and present every BGRA frame into a real
 * dh-provider window verified with DH_EV_PRESENT_DONE (and dh_readback when supported).
 * Usage: vt_window_player [--onscreen] <clip.mov> <420v.ref> <420f.ref> <BGRA.ref>
 */
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>
#include "darlinghost.h"
#include "darlinghost_host.h"
#include "qt_mov_probe.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DIE(fmt, ...) do { fprintf(stderr, "vt_window_player: " fmt "\n", ##__VA_ARGS__); exit(1); } while (0)
#define CHECK(c, fmt, ...) do { if (!(c)) DIE(fmt, ##__VA_ARGS__); } while (0)

static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static uint16_t be16(const uint8_t *p) { return (uint16_t)(((uint16_t)p[0] << 8) | p[1]); }
static uint64_t gcd64(uint64_t a, uint64_t b) { while (b) { uint64_t t = a % b; a = b; b = t; } return a ? a : 1; }
static uint64_t fnv1a(uint64_t h, const uint8_t *p, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ULL; return h; }

static bool find_atom(const uint8_t *buf, size_t len, const char *type, const uint8_t **out, size_t *out_len)
{
	for (size_t off = 0; off + 8 <= len;) {
		uint64_t sz = be32(buf + off);
		size_t hdr = 8;
		if (sz == 0) sz = len - off;
		else if (sz == 1) {
			if (off + 16 > len) return false;
			sz = ((uint64_t)be32(buf + off + 8) << 32) | be32(buf + off + 12);
			hdr = 16;
		}
		if (sz < hdr || sz > len - off) return false;
		if (!memcmp(buf + off + 4, type, 4)) { *out = buf + off + hdr; *out_len = (size_t)sz - hdr; return true; }
		off += (size_t)sz;
	}
	return false;
}

typedef struct {
	uint8_t *file;
	size_t file_len;
	struct qt_mov_samples samples;
	uint32_t timescale, w, h;
	int64_t *pts;
	bool *sync;
	CMVideoFormatDescriptionRef fd;
} Clip;

static void parse_ctts_stss(const uint8_t *file, size_t len, size_t want_idx, Clip *c)
{
	const uint8_t *moov = NULL; size_t moov_len = 0, tidx = 0;
	CHECK(find_atom(file, len, "moov", &moov, &moov_len), "no moov");
	const uint8_t *trak = NULL; size_t trak_len = 0;
	for (size_t off = 0; off + 8 <= moov_len;) {
		uint64_t sz = be32(moov + off); size_t hdr = 8;
		if (sz == 0) sz = moov_len - off;
		else if (sz == 1) { CHECK(off + 16 <= moov_len, "trunc ext atom"); sz = ((uint64_t)be32(moov + off + 8) << 32) | be32(moov + off + 12); hdr = 16; }
		CHECK(sz >= hdr && sz <= moov_len - off, "bad atom in moov");
		if (!memcmp(moov + off + 4, "trak", 4) && tidx++ == want_idx) { trak = moov + off + hdr; trak_len = (size_t)sz - hdr; break; }
		off += (size_t)sz;
	}
	const uint8_t *mdia = NULL, *minf = NULL, *stbl = NULL, *tbl = NULL;
	size_t mdia_len = 0, minf_len = 0, stbl_len = 0, tbl_len = 0;
	CHECK(trak && find_atom(trak, trak_len, "mdia", &mdia, &mdia_len) &&
	      find_atom(mdia, mdia_len, "minf", &minf, &minf_len) &&
	      find_atom(minf, minf_len, "stbl", &stbl, &stbl_len), "no stbl");
	if (find_atom(stbl, stbl_len, "ctts", &tbl, &tbl_len) && tbl_len >= 8) {
		uint8_t ver = tbl[0]; uint32_t n = be32(tbl + 4); size_t idx = 0;
		for (uint32_t i = 0; i < n && 8 + (size_t)(i + 1) * 8 <= tbl_len; i++) {
			uint32_t cnt = be32(tbl + 8 + i * 8), raw = be32(tbl + 12 + i * 8);
			int64_t delta = ver == 1 ? (int64_t)(int32_t)raw : (int64_t)raw;
			for (uint32_t k = 0; k < cnt && idx < c->samples.count; k++, idx++) c->pts[idx] += delta;
		}
	}
	if (find_atom(stbl, stbl_len, "stss", &tbl, &tbl_len) && tbl_len >= 8) {
		memset(c->sync, 0, c->samples.count * sizeof(bool));
		uint32_t n = be32(tbl + 4);
		for (uint32_t i = 0; i < n && 8 + (size_t)(i + 1) * 4 <= tbl_len; i++) {
			uint32_t s1 = be32(tbl + 8 + i * 4);
			if (s1 >= 1 && s1 <= c->samples.count) c->sync[s1 - 1] = true;
		}
	}
	int64_t min_pts = c->pts[0];
	for (size_t i = 1; i < c->samples.count; i++) if (c->pts[i] < min_pts) min_pts = c->pts[i];
	if (min_pts != 0) for (size_t i = 0; i < c->samples.count; i++) c->pts[i] -= min_pts;
}

static void load_clip(const char *path, Clip *c)
{
	memset(c, 0, sizeof(*c));
	FILE *fp = fopen(path, "rb");
	CHECK(fp, "open %s", path);
	fseek(fp, 0, SEEK_END); long sz = ftell(fp); fseek(fp, 0, SEEK_SET);
	CHECK(sz > 0, "empty %s", path);
	c->file = malloc((size_t)sz); c->file_len = (size_t)sz;
	CHECK(c->file && fread(c->file, 1, c->file_len, fp) == c->file_len, "read %s", path);
	fclose(fp);

	size_t nt = 0;
	CHECK(qt_mov_list_tracks(c->file, c->file_len, NULL, 0, &nt) == QT_MOV_LIST_OK && nt > 0, "list tracks");
	struct qt_mov_track_info *ti = calloc(nt, sizeof(*ti));
	CHECK(ti && qt_mov_list_tracks(c->file, c->file_len, ti, nt, &nt) == QT_MOV_LIST_OK, "list tracks 2");
	size_t vi = nt;
	for (size_t i = 0; i < nt; i++) if (ti[i].handler == 0x76696465u && ti[i].has_media) { vi = i; c->timescale = ti[i].media_time_scale; break; }
	free(ti);
	CHECK(vi < nt, "no video track");
	CHECK(qt_mov_track_samples(c->file, c->file_len, vi, &c->samples) == QT_MOV_LIST_OK && c->samples.count > 0, "samples");
	CHECK(c->samples.description_length >= 86 && !memcmp(c->samples.description + 4, "avc1", 4), "not avc1");
	c->w = be16(c->samples.description + 32); c->h = be16(c->samples.description + 34);
	const uint8_t *avcc = NULL; size_t avcc_len = 0;
	CHECK(find_atom(c->samples.description + 86, c->samples.description_length - 86, "avcC", &avcc, &avcc_len), "no avcC");

	CFDataRef avccData = CFDataCreate(kCFAllocatorDefault, avcc, (CFIndex)avcc_len);
	CFStringRef ak = CFSTR("avcC");
	CFDictionaryRef atoms = CFDictionaryCreate(kCFAllocatorDefault, (const void **)&ak, (const void **)&avccData, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(avccData);
	CFStringRef ek = kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms;
	CFDictionaryRef ext = CFDictionaryCreate(kCFAllocatorDefault, (const void **)&ek, (const void **)&atoms, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(atoms);
	CHECK(CMVideoFormatDescriptionCreate(kCFAllocatorDefault, kCMVideoCodecType_H264, (int32_t)c->w, (int32_t)c->h, ext, &c->fd) == noErr, "fmt desc");
	CFRelease(ext);

	c->pts = calloc(c->samples.count, sizeof(int64_t));
	c->sync = calloc(c->samples.count, sizeof(bool));
	CHECK(c->pts && c->sync, "alloc");
	for (size_t i = 0; i < c->samples.count; i++) { c->pts[i] = (int64_t)c->samples.items[i].time; c->sync[i] = true; }
	parse_ctts_stss(c->file, c->file_len, vi, c);
}

static void free_clip(Clip *c) { if (c->fd) CFRelease(c->fd); free(c->pts); free(c->sync); free(c->samples.items); free(c->file); }

typedef struct { char key[32]; char line[160]; bool seen; } RefRow;
static RefRow *load_refs(const char *path, size_t *out_n)
{
	FILE *fp = fopen(path, "r");
	CHECK(fp, "open ref %s", path);
	size_t cap = 64, n = 0; RefRow *rows = calloc(cap, sizeof(*rows));
	char buf[256];
	while (fgets(buf, sizeof(buf), fp)) {
		size_t l = strlen(buf); while (l && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) buf[--l] = 0;
		if (!l) continue;
		if (n == cap) { cap *= 2; rows = realloc(rows, cap * sizeof(*rows)); CHECK(rows, "realloc"); }
		CHECK(sscanf(buf, "%31s", rows[n].key) == 1 && l < sizeof(rows[n].line), "bad ref line");
		memcpy(rows[n].line, buf, l + 1); n++;
	}
	fclose(fp); *out_n = n;
	return rows;
}

static int cicp_code(CFTypeRef v, CFStringRef *keys, const int *codes, int n)
{
	int num; char buf[64];
	if (v && CFGetTypeID(v) == CFStringGetTypeID() && CFStringGetCString((CFStringRef)v, buf, sizeof(buf), kCFStringEncodingUTF8) &&
	    strchr(buf, '#') && sscanf(strchr(buf, '#'), "#%d", &num) == 1)
		return num;
	for (int i = 0; v && i < n; i++) if (CFEqual(v, keys[i])) return codes[i];
	return 2;
}

static void cicp_str(CVPixelBufferRef pb, char out[24])
{
	CFStringRef pk[] = { kCVImageBufferColorPrimaries_ITU_R_709_2, kCVImageBufferColorPrimaries_EBU_3213,
		kCVImageBufferColorPrimaries_SMPTE_C, kCVImageBufferColorPrimaries_ITU_R_2020,
		kCVImageBufferColorPrimaries_DCI_P3, kCVImageBufferColorPrimaries_P3_D65 };
	const int pc[] = { 1, 5, 6, 9, 11, 12 };
	CFStringRef tk[] = { kCVImageBufferTransferFunction_ITU_R_709_2, kCVImageBufferTransferFunction_ITU_R_2020,
		kCVImageBufferTransferFunction_SMPTE_240M_1995, kCVImageBufferTransferFunction_Linear,
		kCVImageBufferTransferFunction_sRGB, kCVImageBufferTransferFunction_SMPTE_ST_2084_PQ,
		kCVImageBufferTransferFunction_ITU_R_2100_HLG };
	const int tc[] = { 1, 14, 7, 8, 13, 16, 18 };
	CFStringRef mk[] = { kCVImageBufferYCbCrMatrix_ITU_R_709_2, kCVImageBufferYCbCrMatrix_ITU_R_601_4,
		kCVImageBufferYCbCrMatrix_SMPTE_240M_1995, kCVImageBufferYCbCrMatrix_ITU_R_2020 };
	const int mc[] = { 1, 6, 7, 9 };
	CFTypeRef p = CVBufferCopyAttachment(pb, kCVImageBufferColorPrimariesKey, NULL);
	CFTypeRef t = CVBufferCopyAttachment(pb, kCVImageBufferTransferFunctionKey, NULL);
	CFTypeRef m = CVBufferCopyAttachment(pb, kCVImageBufferYCbCrMatrixKey, NULL);
	snprintf(out, 24, "%d-%d-%d", cicp_code(p, pk, pc, 6), cicp_code(t, tk, tc, 7), cicp_code(m, mk, mc, 4));
	if (p) CFRelease(p); if (t) CFRelease(t); if (m) CFRelease(m);
}

typedef struct {
	OSType fmt, ref_fmt;
	RefRow *refs;
	size_t n_refs, got;
	bool check_window;
	uint32_t win_conn, win, presents;
} PassCtx;

static void verify_and_present(PassCtx *pc, OSStatus st, VTDecodeInfoFlags flags, CVImageBufferRef ib, CMTime pts)
{
	CHECK(st == noErr && ib != NULL && !(flags & kVTDecodeInfo_FrameDropped), "decode cb st=%d flags=%x", (int)st, (unsigned)flags);
	CVPixelBufferRef pb = (CVPixelBufferRef)ib;
	CHECK(CVPixelBufferGetPixelFormatType(pb) == pc->fmt, "unexpected fmt");
	size_t w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb);
	CHECK(CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess, "lock");

	uint64_t hash = 0xcbf29ce484222325ULL;
	if (pc->fmt == kCVPixelFormatType_32BGRA) {
		const uint8_t *base = CVPixelBufferGetBaseAddress(pb);
		size_t bpr = CVPixelBufferGetBytesPerRow(pb);
		for (size_t y = 0; y < h; y++) hash = fnv1a(hash, base + y * bpr, w * 4);
		if (pc->check_window) {
			uint32_t stride_px = (uint32_t)(bpr / 4), buf_bytes = (uint32_t)(bpr * h);
			CHECK(bpr % 4 == 0, "BGRA bpr not multiple of 4");
			dh_present_desc pd = { (uint32_t)w, (uint32_t)h, stride_px, 100, DH_PRESENT_NOTIFY };
			CHECK(dh_present(pc->win_conn, pc->win, &pd, base, buf_bytes, NULL, 0) == DH_OK, "dh_present");
			pc->presents++;
			dh_event ev;
			for (;;) {
				CHECK(dh_next_event(pc->win_conn, pc->win, &ev, 5000000u) == DH_OK, "wait PRESENT_DONE");
				if (ev.type == DH_EV_PRESENT_DONE) { CHECK(ev.code == pc->presents, "present count %u != %u", ev.code, pc->presents); break; }
			}
			uint8_t *rb = malloc(w * h * 4); uint32_t rw = 0, rh = 0, rpc = 0;
			CHECK(rb != NULL, "malloc rb");
			int32_t rbr = dh_readback(pc->win_conn, pc->win, rb, (uint32_t)(w * h * 4), (uint32_t)w, &rw, &rh, &rpc);
			if (rbr == DH_OK) {
				CHECK(rw == w && rh == h && rpc == pc->presents, "readback meta %ux%u pc=%u", rw, rh, rpc);
				for (size_t y = 0; y < h; y++) CHECK(!memcmp(rb + y * w * 4, base + y * bpr, w * 4), "readback mismatch frame %u row %zu", pc->presents, y);
			} else {
				CHECK(rbr == DH_E_UNSUPPORTED, "dh_readback err=%d", (int)rbr);
				if (pc->presents == 1) printf("vt_window_player: dh_readback unsupported on this client; verified DH_EV_PRESENT_DONE\n");
			}
			free(rb);
		}
	} else if (pc->fmt == kCVPixelFormatType_32ARGB) {
		const uint8_t *base = CVPixelBufferGetBaseAddress(pb);
		size_t bpr = CVPixelBufferGetBytesPerRow(pb);
		uint8_t *row = malloc(w * 4); CHECK(row, "malloc");
		for (size_t y = 0; y < h; y++) {
			const uint8_t *sr = base + y * bpr;
			for (size_t x = 0; x < w; x++) { row[4 * x] = sr[4 * x + 3]; row[4 * x + 1] = sr[4 * x + 2]; row[4 * x + 2] = sr[4 * x + 1]; row[4 * x + 3] = sr[4 * x]; }
			hash = fnv1a(hash, row, w * 4);
		}
		free(row);
	} else if (pc->fmt == kCVPixelFormatType_420YpCbCr8Planar) {
		const uint8_t *pY = CVPixelBufferGetBaseAddressOfPlane(pb, 0); size_t sY = CVPixelBufferGetBytesPerRowOfPlane(pb, 0);
		const uint8_t *pU = CVPixelBufferGetBaseAddressOfPlane(pb, 1); size_t sU = CVPixelBufferGetBytesPerRowOfPlane(pb, 1);
		const uint8_t *pV = CVPixelBufferGetBaseAddressOfPlane(pb, 2); size_t sV = CVPixelBufferGetBytesPerRowOfPlane(pb, 2);
		for (size_t y = 0; y < h; y++) hash = fnv1a(hash, pY + y * sY, w);
		size_t uvW = (w + 1) / 2, uvH = (h + 1) / 2; uint8_t *uv = malloc(uvW * 2); CHECK(uv, "malloc");
		for (size_t y = 0; y < uvH; y++) {
			for (size_t x = 0; x < uvW; x++) { uv[2 * x] = pU[y * sU + x]; uv[2 * x + 1] = pV[y * sV + x]; }
			hash = fnv1a(hash, uv, uvW * 2);
		}
		free(uv);
	} else {
		for (size_t p = 0; p < 2; p++) {
			const uint8_t *bp = CVPixelBufferGetBaseAddressOfPlane(pb, p); size_t bpr = CVPixelBufferGetBytesPerRowOfPlane(pb, p);
			size_t rb = p ? ((w + 1) / 2) * 2 : w, rows = p ? (h + 1) / 2 : h;
			for (size_t y = 0; y < rows; y++) hash = fnv1a(hash, bp + y * bpr, rb);
		}
	}
	char cicp[24]; cicp_str(pb, cicp);
	CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);

	CHECK(pts.value >= 0 && pts.timescale > 0, "negative or zero pts");
	uint64_t g = gcd64((uint64_t)pts.value, (uint64_t)pts.timescale);
	uint32_t be = CFSwapInt32HostToBig(pc->ref_fmt);
	char key[32], line[160];
	snprintf(key, sizeof(key), "%llu/%llu", (unsigned long long)((uint64_t)pts.value / g), (unsigned long long)((uint64_t)pts.timescale / g));
	snprintf(line, sizeof(line), "%s %zu %zu %.4s %s %016llx", key, w, h, (const char *)&be, cicp, (unsigned long long)hash);
	bool matched = false;
	for (size_t i = 0; i < pc->n_refs; i++) {
		if (!pc->refs[i].seen && !strcmp(pc->refs[i].key, key)) {
			CHECK(!strcmp(pc->refs[i].line, line), "mismatch %s: got [%s] want [%s]", key, line, pc->refs[i].line);
			pc->refs[i].seen = true; matched = true; break;
		}
	}
	CHECK(matched, "unexpected frame %s", line);
	pc->got++;
}

static void vt_cb(void *refcon, void *srcRefCon, OSStatus st, VTDecodeInfoFlags f, CVImageBufferRef ib, CMTime pts, CMTime dur) { (void)srcRefCon; (void)dur; verify_and_present((PassCtx *)refcon, st, f, ib, pts); }

static CMSampleBufferRef make_sb(const Clip *c, size_t i)
{
	const struct qt_mov_sample *s = &c->samples.items[i];
	CHECK(s->offset <= c->file_len && s->size <= c->file_len - s->offset, "sample bounds");
	CMBlockBufferRef bb = NULL;
	CHECK(CMBlockBufferCreateWithMemoryBlock(NULL, NULL, s->size, NULL, NULL, 0, s->size, kCMBlockBufferAssureMemoryNowFlag, &bb) == noErr &&
	      CMBlockBufferReplaceDataBytes(c->file + s->offset, bb, 0, s->size) == noErr, "bb");
	CMSampleTimingInfo ti = { kCMTimeInvalid, CMTimeMake(c->pts[i], (int32_t)c->timescale), CMTimeMake((int64_t)s->time, (int32_t)c->timescale) };
	size_t sz = s->size; CMSampleBufferRef sb = NULL;
	CHECK(CMSampleBufferCreateReady(NULL, bb, c->fd, 1, 1, &ti, 1, &sz, &sb) == noErr, "sb");
	CFRelease(bb);
	if (!c->sync[i]) {
		CFArrayRef att = CMSampleBufferGetSampleAttachmentsArray(sb, true);
		CFDictionarySetValue((CFMutableDictionaryRef)CFArrayGetValueAtIndex(att, 0), kCMSampleAttachmentKey_NotSync, kCFBooleanTrue);
	}
	return sb;
}

static void run_pass(const Clip *c, OSType fmt, OSType ref_fmt, const char *ref_path, bool use_handler, bool show_win, bool check_win)
{
	size_t n_refs = 0; RefRow *refs = load_refs(ref_path, &n_refs);
	CHECK(n_refs == c->samples.count, "ref count %zu != %zu", n_refs, c->samples.count);
	PassCtx pc = { .fmt = fmt, .ref_fmt = ref_fmt, .refs = refs, .n_refs = n_refs, .check_window = check_win };
	if (check_win) {
		uint32_t ver = 0, mode = 0;
		CHECK(dh_connect(DH_API_VERSION, show_win ? 0 : DH_OFFSCREEN, &pc.win_conn, &ver, &mode) == DH_OK, "win dh_connect");
		dh_window_desc wd = { 0, 0, c->w, c->h, c->w, c->h, DH_STYLE_TITLED | DH_STYLE_CLOSABLE, 100, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL };
		CHECK(dh_window_create(pc.win_conn, &wd, &pc.win) == DH_OK, "dh_window_create");
		if (show_win) {
			static const char title[] = "Darling VideoToolbox Playback";
			CHECK(dh_window_set(pc.win_conn, pc.win, DH_WSET_TITLE, 0, title, sizeof(title) - 1) == DH_OK, "title");
			CHECK(dh_window_set(pc.win_conn, pc.win, DH_WSET_SHOW, 0, 0, 0) == DH_OK, "show");
		}
	}

	CFStringRef sk = kVTVideoDecoderSpecification_RequireHardwareAcceleratedVideoDecoder;
	CFBooleanRef sv = kCFBooleanTrue;
	CFDictionaryRef spec = CFDictionaryCreate(kCFAllocatorDefault, (const void **)&sk, (const void **)&sv, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	int32_t fv = (int32_t)fmt; CFNumberRef fn = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &fv);
	CFStringRef ak = kCVPixelBufferPixelFormatTypeKey;
	CFDictionaryRef attrs = CFDictionaryCreate(kCFAllocatorDefault, (const void **)&ak, (const void **)&fn, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(fn);
	VTDecompressionOutputCallbackRecord rec = { use_handler ? NULL : vt_cb, use_handler ? NULL : &pc };
	VTDecompressionSessionRef sess = NULL;
	OSStatus vtErr = VTDecompressionSessionCreate(NULL, c->fd, spec, attrs, &rec, &sess);
	CHECK(vtErr == noErr, "VT create fmt=%x err=%d", (unsigned)fmt, (int)vtErr);
	CFRelease(spec); CFRelease(attrs);
	CFBooleanRef usingHW = NULL;
	CHECK(VTSessionCopyProperty(sess, kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder, NULL, &usingHW) == noErr &&
	      usingHW && CFBooleanGetValue(usingHW), "UsingHardwareAcceleratedVideoDecoder != true");
	if (usingHW) CFRelease(usingHW);

	PassCtx *pcp = &pc;
	for (size_t i = 0; i < c->samples.count; i++) {
		CMSampleBufferRef sb = make_sb(c, i); VTDecodeInfoFlags inf = 0;
		if (use_handler)
			CHECK(VTDecompressionSessionDecodeFrameWithOutputHandler(sess, sb, kVTDecodeFrame_EnableAsynchronousDecompression, &inf,
				^(OSStatus st, VTDecodeInfoFlags f, CVImageBufferRef ib, CMTime pts, CMTime dur) {
					(void)dur; verify_and_present(pcp, st, f, ib, pts);
				}) == noErr, "decode handler");
		else
			CHECK(VTDecompressionSessionDecodeFrame(sess, sb, 0, NULL, &inf) == noErr, "decode sync");
		CFRelease(sb);
	}
	CHECK(VTDecompressionSessionFinishDelayedFrames(sess) == noErr, "finish");
	CHECK(VTDecompressionSessionWaitForAsynchronousFrames(sess) == noErr, "wait");
	CHECK(pc.got == n_refs, "got %zu != %zu", pc.got, n_refs);
	VTDecompressionSessionInvalidate(sess); CFRelease(sess);
	if (check_win) { CHECK(pc.presents == n_refs, "presents"); dh_window_destroy(pc.win_conn, pc.win); dh_disconnect(pc.win_conn); }
	free(refs);
}

static void drop_cb(void *refcon, void *src, OSStatus st, VTDecodeInfoFlags f, CVImageBufferRef ib, CMTime pts, CMTime dur) { (void)src; (void)pts; (void)dur; CHECK(st == noErr && ib == NULL && (f & kVTDecodeInfo_FrameDropped), "drop cb"); (*(int *)refcon)++; }

int main(int argc, char **argv)
{
	bool show_win = false; int argi = 1;
	if (argc > 1 && !strcmp(argv[1], "--onscreen")) { show_win = true; argi++; }
	CHECK(argc - argi == 4, "usage: vt_window_player [--onscreen] <clip.mov> <420v.ref> <420f.ref> <BGRA.ref>");
	CHECK(dh_host_resolve() == DH_OK, "dh_host_resolve");
	CHECK(VTIsHardwareDecodeSupported(kCMVideoCodecType_H264), "H264 hw decode");
	CHECK(!VTIsHardwareDecodeSupported(0x78787878u), "unknown codec");

	Clip c; load_clip(argv[argi], &c);
	run_pass(&c, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, argv[argi + 1], false, false, false);
	run_pass(&c, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, argv[argi + 2], true, false, false);
	run_pass(&c, kCVPixelFormatType_32BGRA, kCVPixelFormatType_32BGRA, argv[argi + 3], false, show_win, true);
	run_pass(&c, kCVPixelFormatType_32ARGB, kCVPixelFormatType_32BGRA, argv[argi + 3], true, false, false);
	run_pass(&c, kCVPixelFormatType_420YpCbCr8Planar, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, argv[argi + 1], false, false, false);

	int dropped = 0; VTDecompressionOutputCallbackRecord drec = { drop_cb, &dropped };
	VTDecompressionSessionRef ds = NULL;
	CHECK(VTDecompressionSessionCreate(NULL, c.fd, NULL, NULL, &drec, &ds) == noErr, "drop create");
	CMSampleBufferRef sb0 = make_sb(&c, 0); VTDecodeInfoFlags inf = 0;
	CHECK(VTDecompressionSessionDecodeFrame(ds, sb0, kVTDecodeFrame_DoNotOutputFrame, NULL, &inf) == noErr, "drop decode");
	CFRelease(sb0);
	CHECK(VTDecompressionSessionFinishDelayedFrames(ds) == noErr && dropped == 1, "dropped=%d", dropped);
	VTDecompressionSessionInvalidate(ds); CFRelease(ds);
	free_clip(&c);
	printf("vt_window_player OK (%s: 5 formats + window present/event + drop)\n", argv[argi]);
	return 0;
}
