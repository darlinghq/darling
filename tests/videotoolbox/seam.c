/* SPDX-License-Identifier: GPL-3.0-only */
/* The sequence recorder. Decodes clips made at run time by the FFmpeg of this machine (see seam.sh) through whatever
 * VTDecompressionSession the executable holds, and prints one line per submit and per callback. Two trees are judged by
 * diffing their output. Nothing is asserted here, and nothing in the output depends on time or addresses. Callbacks
 * are printed in the order they arrive, and that order is stable only because the session delivers them one at a time
 * from its decode queue: a session that delivered from several threads would make every recording differ. Submit lines
 * are held until the session is finished for the same reason (when a callback falls between two submits is not fixed).
 * Every image a callback receives carries a tracker object that counts itself while alive: after the session is
 * released "live=" must be 0, so that a release the session forgot shows as a difference. An extra release is not
 * visible in the record: it needs the sanitizers (seam.sh check runs them).
 * What it does not cover: encoding, pixel transfer and rotation sessions, properties other than ThreadCount, sizes that
 * the destination attributes ask for, IOSurface failures, several sessions at once, decode calls with an output handler,
 * more than 256 samples, 10 bit and HDR streams, and the time a decode takes.
 * Exit status: 1 when a clip of the table is missing, so that a clip that could not be made is not taken for a pass.
 *   seam <clip directory> [clip ...]        default: every clip of the table */
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <CoreFoundation/CFRuntime.h>
#include <VideoToolbox/VideoToolbox.h>
#include <libavformat/avformat.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

struct clip {
	const char *name, *file, *annexb;
	CMVideoCodecType codec;
	int all; /* 1: every scenario, 0: only the first three */
};
static const struct clip clips[] = {
	{ "avcc", "avcc.mp4", "avcc.h264", kCMVideoCodecType_H264, 1 },
	{ "vui", "vui.mp4", NULL, kCMVideoCodecType_H264, 0 },
	{ "odd34", "odd34.mp4", NULL, kCMVideoCodecType_H264, 0 },
	{ "odd66", "odd66.mp4", NULL, kCMVideoCodecType_H264, 0 },
	{ "tall", "tall.mp4", NULL, kCMVideoCodecType_H264, 1 },
	{ "hevc", "hevc.mp4", NULL, kCMVideoCodecType_HEVC, 0 },
	{ "mpeg4", "mpeg4.m4v", NULL, kCMVideoCodecType_MPEG4Video, 0 },
	{ "mjpeg", "mjpeg.mjpeg", NULL, kCMVideoCodecType_JPEG, 0 },
};

enum { ASYNC = 1, TEMPORAL = 2, SKIP3 = 4, BGRA = 8, F420 = 16, LIST = 32, UNSUP = 64, INVAL = 128, TRUNC = 256,
	SMPTEC = 512, T1 = 1024, T4 = 2048, ANNEXB = 4096 };
static const struct { const char *name; int flags; } scenarios[] = {
	{ "sync", 0 }, { "async", ASYNC }, { "bgra", ASYNC | BGRA },
	{ "temporal", ASYNC | TEMPORAL }, { "skip3", ASYNC | SKIP3 }, { "threads1", ASYNC | T1 }, { "threads4", ASYNC | T4 },
	{ "f420", ASYNC | F420 }, { "list", ASYNC | LIST }, { "unsupported", ASYNC | UNSUP },
	{ "invalidate", ASYNC | INVAL }, { "truncated", ASYNC | TRUNC }, { "smptec", ASYNC | SMPTEC },
	{ "annexb", ASYNC | ANNEXB },
};

struct sample { uint8_t *data; int size; int64_t pts, dts, dur; };
struct stream { struct sample *s; int n; int width, height, den; uint8_t *extra; int extraSize; };

static int load(const char *path, struct stream *out, const struct stream *timing)
{
	AVFormatContext *fc = NULL;
	if (avformat_open_input(&fc, path, NULL, NULL) < 0 || avformat_find_stream_info(fc, NULL) < 0)
		return -1;
	int vi = av_find_best_stream(fc, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
	if (vi < 0)
		return -1;
	AVStream *st = fc->streams[vi];
	memset(out, 0, sizeof(*out));
	out->width = st->codecpar->width, out->height = st->codecpar->height;
	out->den = st->time_base.den / (st->time_base.num ?: 1);
	if (out->den <= 0 || !strstr(path, ".mp4"))
		out->den = 25;
	out->extraSize = st->codecpar->extradata_size;
	out->extra = memcpy(malloc(out->extraSize + 1), st->codecpar->extradata, out->extraSize);
	AVPacket *p = av_packet_alloc();
	while (av_read_frame(fc, p) >= 0) {
		if (p->stream_index == vi) {
			out->s = realloc(out->s, (out->n + 1) * sizeof(*out->s));
			struct sample *s = &out->s[out->n];
			s->data = memcpy(malloc(p->size), p->data, p->size);
			s->size = p->size;
			int raw = out->den == 25 && !strstr(path, ".mp4"); /* raw files carry no timestamps: one tick a frame */
			s->pts = raw || p->pts == AV_NOPTS_VALUE ? out->n : p->pts;
			s->dts = raw || p->dts == AV_NOPTS_VALUE ? s->pts : p->dts;
			s->dur = raw ? 1 : p->duration ?: 1;
			if (timing && out->n < timing->n)
				s->pts = timing->s[out->n].pts, s->dts = timing->s[out->n].dts, s->dur = timing->s[out->n].dur;
			out->n++;
		}
		av_packet_unref(p);
	}
	av_packet_free(&p);
	avformat_close_input(&fc);
	return 0;
}

/* The recorder. */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static const char *tag;
static int arrivals;

static int live;
static CFTypeID trackerType;

static void trackerFinalize(CFTypeRef cf)
{
	__atomic_sub_fetch(&live, 1, __ATOMIC_SEQ_CST);
}

static void track(CVPixelBufferRef image)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		static const CFRuntimeClass cls = { .className = "SeamTracker", .finalize = trackerFinalize };
		trackerType = _CFRuntimeRegisterClass(&cls);
	});
	CFTypeRef tracker = _CFRuntimeCreateInstance(NULL, trackerType, 0, NULL);
	__atomic_add_fetch(&live, 1, __ATOMIC_SEQ_CST);
	CVBufferSetAttachment(image, CFSTR("SeamTracker"), tracker, kCVAttachmentMode_ShouldNotPropagate);
	CFRelease(tracker);
}

static void text(CFTypeRef v, char *buf, size_t n)
{
	if (!v || CFGetTypeID(v) != CFStringGetTypeID() || !CFStringGetCString(v, buf, n, kCFStringEncodingUTF8))
		strcpy(buf, "-");
}

static uint64_t hashImage(CVPixelBufferRef image)
{
	uint64_t h = 1469598103934665603ull;
	CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
	size_t planes = CVPixelBufferGetPlaneCount(image);
	for (size_t p = 0; p < (planes ?: 1); p++) {
		size_t w = planes ? CVPixelBufferGetWidthOfPlane(image, p) : CVPixelBufferGetWidth(image);
		size_t rows = planes ? CVPixelBufferGetHeightOfPlane(image, p) : CVPixelBufferGetHeight(image);
		size_t stride = planes ? CVPixelBufferGetBytesPerRowOfPlane(image, p) : CVPixelBufferGetBytesPerRow(image);
		const uint8_t *base = planes ? CVPixelBufferGetBaseAddressOfPlane(image, p) : CVPixelBufferGetBaseAddress(image);
		size_t bytes = w * (planes ? (p == 0 || planes == 3 ? 1 : 2) : 4);
		for (size_t y = 0; y < rows; y++)
			for (size_t x = 0; x < bytes; x++)
				h = (h ^ base[y * stride + x]) * 1099511628211ull;
	}
	CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
	return h;
}

static void describe(const char *kind, CVPixelBufferRef image, char *line, size_t n)
{
	if (!image) {
		snprintf(line, n, "%simg=none", kind);
		return;
	}
	char pr[64], tf[64], mx[64], cl[64];
	text(CVBufferCopyAttachment(image, kCVImageBufferColorPrimariesKey, NULL), pr, sizeof(pr));
	text(CVBufferCopyAttachment(image, kCVImageBufferTransferFunctionKey, NULL), tf, sizeof(tf));
	text(CVBufferCopyAttachment(image, kCVImageBufferYCbCrMatrixKey, NULL), mx, sizeof(mx));
	text(CVBufferCopyAttachment(image, kCVImageBufferChromaLocationTopFieldKey, NULL), cl, sizeof(cl));
	snprintf(line, n, "%simg=%zux%zu fmt=%08x hash=%016llx keys=%s,%s,%s,%s", kind, CVPixelBufferGetWidth(image),
		CVPixelBufferGetHeight(image), (unsigned)CVPixelBufferGetPixelFormatType(image),
		(unsigned long long)hashImage(image), pr, tf, mx, cl);
}

static void callback(void *refCon, void *frameRefCon, OSStatus status, VTDecodeInfoFlags info, CVImageBufferRef image,
	CMTime pts, CMTime duration)
{
	char line[512];
	describe("", image, line, sizeof(line));
	if (image)
		track(image);
	pthread_mutex_lock(&lock);
	printf("%s %s #%d ref=%lu st=%d info=%x pts=%lld/%d dur=%lld/%d %s\n", tag, (const char *)refCon, arrivals++,
		(unsigned long)frameRefCon, (int)status, (unsigned)info, (long long)pts.value, (int)pts.timescale,
		(long long)duration.value, (int)duration.timescale, line);
	pthread_mutex_unlock(&lock);
}

static CMVideoFormatDescriptionRef describeStream(const struct clip *c, const struct stream *st, int flags)
{
	CFMutableDictionaryRef ext = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (st->extraSize && (c->codec == kCMVideoCodecType_H264 || c->codec == kCMVideoCodecType_HEVC)) {
		CFDataRef data = CFDataCreate(NULL, st->extra, st->extraSize);
		CFStringRef atom = c->codec == kCMVideoCodecType_HEVC ? CFSTR("hvcC") : CFSTR("avcC");
		CFDictionaryRef atoms = CFDictionaryCreate(NULL, (const void **)&atom, (const void **)&data, 1,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFDictionarySetValue(ext, kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms, atoms);
		CFRelease(atoms);
		CFRelease(data);
	}
	if (flags & SMPTEC)
		CFDictionarySetValue(ext, kCMFormatDescriptionExtension_ColorPrimaries, kCMFormatDescriptionColorPrimaries_SMPTE_C);
	CMVideoFormatDescriptionRef d = NULL;
	CMVideoFormatDescriptionCreate(NULL, c->codec, st->width, st->height, ext, &d);
	CFRelease(ext);
	return d;
}

static CFDictionaryRef destination(int flags)
{
	int32_t a = kCVPixelFormatType_32BGRA, b = kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, u = kCVPixelFormatType_64ARGB;
	if (!(flags & (BGRA | F420 | LIST | UNSUP)))
		return NULL;
	CFNumberRef na = CFNumberCreate(NULL, kCFNumberSInt32Type, &a), nb = CFNumberCreate(NULL, kCFNumberSInt32Type, &b),
		nu = CFNumberCreate(NULL, kCFNumberSInt32Type, &u);
	CFTypeRef value = (flags & BGRA) ? (CFTypeRef)na : (flags & F420) ? (CFTypeRef)nb : (CFTypeRef)nu;
	const void *both[] = { nu, na };
	CFArrayRef list = CFArrayCreate(NULL, both, 2, &kCFTypeArrayCallBacks);
	const void *key = kCVPixelBufferPixelFormatTypeKey, *v = (flags & LIST) ? (CFTypeRef)list : value;
	CFDictionaryRef d = CFDictionaryCreate(NULL, &key, &v, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(na), CFRelease(nb), CFRelease(nu), CFRelease(list);
	return d;
}

static CMSampleBufferRef makeSample(CMVideoFormatDescriptionRef d, const struct sample *s, int size, int den)
{
	CMBlockBufferRef block = NULL;
	CMBlockBufferCreateWithMemoryBlock(NULL, NULL, size, NULL, NULL, 0, size, kCMBlockBufferAssureMemoryNowFlag, &block);
	CMBlockBufferReplaceDataBytes(s->data, block, 0, size);
	CMSampleTimingInfo t = { CMTimeMake(s->dur, den), CMTimeMake(s->pts, den), CMTimeMake(s->dts, den) };
	size_t sz = size;
	CMSampleBufferRef sb = NULL;
	CMSampleBufferCreate(NULL, block, true, NULL, NULL, d, 1, 1, &t, 1, &sz, &sb);
	CFRelease(block);
	return sb;
}

static void runScenario(const struct clip *c, const char *name, int flags, const struct stream *st, const struct stream *annexb)
{
	char label[96], line[512];
	const struct stream *src = (flags & ANNEXB) ? annexb : st;
	snprintf(label, sizeof(label), "%s/%s", c->name, name);
	tag = label;
	arrivals = 0;
	CMVideoFormatDescriptionRef d = describeStream(c, st, flags);
	VTDecompressionOutputCallbackRecord rec = { callback, (void *)"cb" };
	CFDictionaryRef dest = destination(flags);
	VTDecompressionSessionRef session = NULL;
	OSStatus cs = VTDecompressionSessionCreate(NULL, d, NULL, dest, &rec, &session);
	printf("%s create st=%d\n", label, (int)cs);
	if (dest)
		CFRelease(dest);
	if (cs == noErr && (flags & (T1 | T4))) {
		int n = flags & T1 ? 1 : 4;
		CFNumberRef v = CFNumberCreate(NULL, kCFNumberIntType, &n);
		OSStatus ps = VTSessionSetProperty(session, kVTDecompressionPropertyKey_ThreadCount, v);
		CFTypeRef back = NULL;
		VTSessionCopyProperty(session, kVTDecompressionPropertyKey_ThreadCount, NULL, &back);
		int got = -1;
		if (back)
			CFNumberGetValue(back, kCFNumberIntType, &got);
		printf("%s threads set=%d get=%d\n", label, (int)ps, got);
		CFRelease(v);
	}
	static char submits[256][128];
	for (int i = 0; cs == noErr && i < src->n && i < 256; i++) {
		int size = src->s[i].size;
		if ((flags & TRUNC) && i % 5 == 3)
			size /= 2;
		CMSampleBufferRef sb = makeSample(d, &src->s[i], size, src->den);
		VTDecodeFrameFlags f = ((flags & ASYNC) ? kVTDecodeFrame_EnableAsynchronousDecompression : 0) |
			((flags & TEMPORAL) ? kVTDecodeFrame_EnableTemporalProcessing : 0) |
			(((flags & SKIP3) && i % 3 == 1) ? kVTDecodeFrame_DoNotOutputFrame : 0);
		VTDecodeInfoFlags info = 0;
		OSStatus s = VTDecompressionSessionDecodeFrame(session, sb, f, (void *)(uintptr_t)(1000 + i), &info);
		/* kept until the session is finished: where a callback falls between two submits depends on the threads */
		snprintf(submits[i], sizeof(submits[i]), "%s submit %d size=%d st=%d info=%x\n", label, i, size, (int)s, (unsigned)info);
		CFRelease(sb);
		if ((flags & INVAL) && i == 9)
			VTDecompressionSessionInvalidate(session);
	}
	if (cs == noErr) {
		OSStatus fs = VTDecompressionSessionFinishDelayedFrames(session), ws = VTDecompressionSessionWaitForAsynchronousFrames(session);
		for (int i = 0; i < src->n && i < 256; i++)
			fputs(submits[i], stdout);
		printf("%s finish=%d wait=%d\n", label, (int)fs, (int)ws);
		if (flags == 0) {
			CMVideoFormatDescriptionRef other = NULL;
			CMVideoFormatDescriptionCreate(NULL, c->codec, st->width + 16, st->height, NULL, &other);
			printf("%s canaccept same=%d wider=%d\n", label, VTDecompressionSessionCanAcceptFormatDescription(session, d),
				VTDecompressionSessionCanAcceptFormatDescription(session, other));
			CFRelease(other);
			CVPixelBufferRef black = NULL;
			OSStatus bs = VTDecompressionSessionCopyBlackPixelBuffer(session, &black);
			describe("black ", black, line, sizeof(line));
			printf("%s black st=%d %s\n", label, (int)bs, line);
			if (black)
				CFRelease(black);
		}
		VTDecompressionSessionInvalidate(session);
		CFRelease(session);
	}
	CFRelease(d);
	printf("%s live=%d\n", label, __atomic_load_n(&live, __ATOMIC_SEQ_CST));
}

int main(int argc, char **argv)
{
	setbuf(stdout, NULL);
	av_log_set_level(AV_LOG_QUIET);
	int missing = 0;
	if (argc < 2)
		return 2;
	for (size_t i = 0; i < sizeof(clips) / sizeof(*clips); i++) {
		const struct clip *c = &clips[i];
		int wanted = argc == 2;
		for (int a = 2; a < argc; a++)
			wanted |= !strcmp(argv[a], c->name);
		char path[1024], path2[1024];
		struct stream st, annexb = { 0 };
		snprintf(path, sizeof(path), "%s/%s", argv[1], c->file);
		if (!wanted)
			continue;
		if (load(path, &st, NULL) < 0) {
			printf("%s missing\n", c->name);
			missing++;
			continue;
		}
		if (c->annexb) {
			snprintf(path2, sizeof(path2), "%s/%s", argv[1], c->annexb);
			if (load(path2, &annexb, &st) < 0 || annexb.n != st.n)
				printf("%s annexb unreadable\n", c->name), annexb.n = 0, missing++;
			annexb.den = st.den;
		}
		printf("%s frames=%d %dx%d\n", c->name, st.n, st.width, st.height);
		for (size_t s = 0; s < sizeof(scenarios) / sizeof(*scenarios); s++) {
			if (!c->all && s >= 3)
				break;
			if ((scenarios[s].flags & ANNEXB) && !annexb.n)
				continue;
			runScenario(c, scenarios[s].name, scenarios[s].flags, &st, &annexb);
		}
	}
	return missing ? 1 : 0;
}
