// Copyright (C) 2026 Darling Developers
//
// VTDecompressionSession decodes with several host threads (a session has one; setting kVTDecompressionPropertyKey_ThreadCount
// opens the decoder again with that count, and 0 is one per core, at most 8). A decoder with several threads holds
// frames back (one per thread but the first), so this test holds its output to a decoder with one thread. The
// frames are decoded with kVTDecodeFrame_EnableTemporalProcessing, without which none may be held back. The
// streams are made here with the host encoder, H.264 and HEVC with B-frames and a key frame every 12, and the
// frames of each are hashed, plane by plane, as they come out:
//   - after FinishDelayedFrames the session has delivered every frame, in presentation order, with the
//     presentation time of the sample it was made from, and the hashes equal those of the decoder with one thread
//     (decoding is exact, so threads change when a frame is ready and not what it is);
//   - starting again at a later key frame, as a seek does, gives the frames the decoder with one thread gives from there,
//     whether the session is a new one or the one that was decoding (after FinishDelayedFrames, the engine's flush);
//   - changing the thread count at a key frame, with frames still held back, delivers them and then decodes as a decoder
//     that starts there does;
//   - the flags of a decode call (kVTDecodeFrame_DoNotOutputFrame, kVTDecodeFrame_EnableAsynchronousDecompression) are
//     reported for the frame that was submitted with them, with one thread and with several;
//   - on a 1080p stream, on a machine that is not loaded and has at least 4 cores, the decoder with threads makes at
//     least 1.3 times the frames per second of the one with one thread. The rates are printed in any case.
//   - a count above the limit (twice the cores, at most 16) is brought down to it, and one set from the session's own output
//     callback (which runs on its decode queue) neither waits for that queue nor replaces the decoder in the middle of a
//     frame: it takes effect before the next frame is decoded, and the call returns (a watchdog ends the test if it does not).
// Prints SKIP, and exits 77, when the host has no encoder or decoder for a stream.
#include <VideoToolbox/VideoToolbox.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

#define MAX_FRAMES 128
#define TIMESCALE 30
#define KEY_INTERVAL 12

typedef struct { CMSampleBufferRef sample[MAX_FRAMES]; int count; } Stream;

static void encoded(void *ref, void *src, OSStatus st, VTEncodeInfoFlags fl, CMSampleBufferRef sb)
{
	Stream *s = ref;
	if (st == noErr && sb && s->count < MAX_FRAMES)
		s->sample[s->count++] = (CMSampleBufferRef)CFRetain(sb);
}

// A stream of moving patterns, in decode order; 0 when the host has no encoder for the codec.
static int encodeStream(CMVideoCodecType codec, int w, int h, int frames, Stream *out)
{
	memset(out, 0, sizeof *out);
	VTCompressionSessionRef s = NULL;
	if (VTCompressionSessionCreate(NULL, w, h, codec, NULL, NULL, NULL, encoded, out, &s) != noErr || !s)
		return 0;
	VTSessionSetProperty(s, kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanTrue);
	int interval = KEY_INTERVAL;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &interval);
	VTSessionSetProperty(s, kVTCompressionPropertyKey_MaxKeyFrameInterval, number);
	CFRelease(number);
	VTCompressionSessionPrepareToEncodeFrames(s);
	for (int n = 0; n < frames; n++) {
		CVPixelBufferRef pb = NULL;
		CVPixelBufferCreate(NULL, w, h, kCVPixelFormatType_32BGRA, NULL, &pb);
		CVPixelBufferLockBaseAddress(pb, 0);
		uint8_t *base = CVPixelBufferGetBaseAddress(pb);
		size_t stride = CVPixelBufferGetBytesPerRow(pb);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				uint8_t *p = base + y * stride + x * 4;
				p[0] = (uint8_t)(x * 2 + n * 5 + ((x * y) >> 7));
				p[1] = (uint8_t)(y * 2 + n * 3);
				p[2] = (uint8_t)(((x + 2 * n) / 24 + y / 24) * 40);
				p[3] = 255;
			}
		CVPixelBufferUnlockBaseAddress(pb, 0);
		VTCompressionSessionEncodeFrame(s, pb, CMTimeMake(n, TIMESCALE), CMTimeMake(1, TIMESCALE), NULL, NULL, NULL);
		CVPixelBufferRelease(pb);
	}
	VTCompressionSessionCompleteFrames(s, kCMTimeInvalid);
	VTCompressionSessionInvalidate(s);
	CFRelease(s);
	return out->count == frames;
}

static void freeStream(Stream *s)
{
	for (int i = 0; i < s->count; i++)
		CFRelease(s->sample[i]);
	s->count = 0;
}

typedef struct { int count; int64_t pts[MAX_FRAMES]; uint64_t hash[MAX_FRAMES]; } Output;

static int hashing = 1; // off while timing, so that the hashing does not dilute the rates

static uint64_t hashPlanes(CVPixelBufferRef pb)
{
	uint64_t h = 1469598103934665603ull;
	CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
	for (size_t p = 0; p < CVPixelBufferGetPlaneCount(pb); p++) {
		const uint8_t *base = CVPixelBufferGetBaseAddressOfPlane(pb, p);
		size_t stride = CVPixelBufferGetBytesPerRowOfPlane(pb, p), w = CVPixelBufferGetWidthOfPlane(pb, p), rows = CVPixelBufferGetHeightOfPlane(pb, p);
		for (size_t y = 0; y < rows; y++)
			for (size_t x = 0; x < w; x++)
				h = (h ^ base[y * stride + x]) * 1099511628211ull;
	}
	CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
	return h;
}

static void decoded(void *ref, void *src, OSStatus st, VTDecodeInfoFlags fl, CVImageBufferRef buffer, CMTime pts, CMTime dur)
{
	Output *o = ref;
	if (st == noErr && buffer && o->count < MAX_FRAMES) {
		o->pts[o->count] = pts.value * TIMESCALE / pts.timescale;
		o->hash[o->count] = hashing ? hashPlanes(buffer) : 0;
		o->count++;
	}
}

static VTDecompressionSessionRef openDecoderWith(CMSampleBufferRef sample, VTDecompressionOutputCallback callback, void *refCon)
{
	int32_t f = kCVPixelFormatType_420YpCbCr8Planar;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &f);
	const void *k[] = { kCVPixelBufferPixelFormatTypeKey }, *v[] = { number };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, k, v, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	VTDecompressionOutputCallbackRecord record = { callback, refCon };
	VTDecompressionSessionRef session = NULL;
	OSStatus st = VTDecompressionSessionCreate(NULL, CMSampleBufferGetFormatDescription(sample), NULL, attributes, &record, &session);
	CFRelease(attributes);
	CFRelease(number);
	return st == noErr ? session : NULL;
}

static VTDecompressionSessionRef openDecoder(CMSampleBufferRef sample, Output *out)
{
	return openDecoderWith(sample, decoded, out);
}

static int threadsOf(VTDecompressionSessionRef session)
{
	CFNumberRef number = NULL;
	int count = -1;
	if (VTSessionCopyProperty(session, kVTDecompressionPropertyKey_ThreadCount, NULL, &number) == noErr && number) {
		CFNumberGetValue(number, kCFNumberIntType, &count);
		CFRelease(number);
	}
	return count;
}

static void decodeRange(VTDecompressionSessionRef session, const Stream *s, int from, int to)
{
	for (int i = from; i < to; i++)
		CHECK(VTDecompressionSessionDecodeFrame(session, s->sample[i], kVTDecodeFrame_EnableTemporalProcessing, NULL, NULL) == noErr);
}

static void finish(VTDecompressionSessionRef session)
{
	VTDecompressionSessionFinishDelayedFrames(session);
	VTDecompressionSessionWaitForAsynchronousFrames(session);
}

static void closeSession(VTDecompressionSessionRef session)
{
	VTDecompressionSessionInvalidate(session);
	CFRelease(session);
}

static int sameOutput(const Output *a, const Output *b)
{
	if (a->count != b->count)
		return 0;
	for (int i = 0; i < a->count; i++)
		if (a->pts[i] != b->pts[i] || a->hash[i] != b->hash[i])
			return 0;
	return 1;
}

static int inPresentationOrder(const Output *o, int first, int count)
{
	for (int i = 0; i < o->count; i++)
		if (o->pts[i] != first + i)
			return 0;
	return o->count == count;
}

static int isSync(CMSampleBufferRef sample)
{
	CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(sample, false);
	if (!attachments || CFArrayGetCount(attachments) == 0)
		return 1;
	CFTypeRef notSync = CFDictionaryGetValue(CFArrayGetValueAtIndex(attachments, 0), kCMSampleAttachmentKey_NotSync);
	return !(notSync && CFBooleanGetValue(notSync));
}

static void setThreads(VTDecompressionSessionRef session, int threads, OSStatus expected)
{
	CFNumberRef count = CFNumberCreate(NULL, kCFNumberIntType, &threads);
	CHECK(VTSessionSetProperty(session, kVTDecompressionPropertyKey_ThreadCount, count) == expected);
	CFRelease(count);
}

// A decoder made with the given count, in a new session.
static VTDecompressionSessionRef openWith(const Stream *s, int index, int threads, Output *out)
{
	VTDecompressionSessionRef session = openDecoder(s->sample[index], out);
	if (session && threads)
		setThreads(session, threads, noErr);
	return session;
}

// An output callback that sets the thread count of the session it is called for, once.
typedef struct { Output out; VTDecompressionSessionRef session; int fired; OSStatus status; } CallbackSet;

static void decodedThenSetThreads(void *ref, void *src, OSStatus st, VTDecodeInfoFlags fl, CVImageBufferRef buffer, CMTime pts, CMTime dur)
{
	CallbackSet *c = ref;
	decoded(&c->out, src, st, fl, buffer, pts, dur);
	if (c->fired == 0 && buffer != NULL) {
		int threads = 3;
		CFNumberRef count = CFNumberCreate(NULL, kCFNumberIntType, &threads);
		c->fired = 1;
		c->status = VTSessionSetProperty(c->session, kVTDecompressionPropertyKey_ThreadCount, count);
		CFRelease(count);
	}
}

static void deadlocked(int sig)
{
	static const char message[] = "FAIL: a session did not return, setting the thread count from its output callback waits for itself\n";
	write(STDOUT_FILENO, message, sizeof message - 1);
	_exit(1);
}

static void testCodec(CMVideoCodecType codec, const char *name, int *skipped)
{
	enum { w = 320, h = 180, frames = 60, threads = 4 };
	Stream stream;
	if (!encodeStream(codec, w, h, frames, &stream)) {
		*skipped = 1;
		freeStream(&stream);
		return;
	}
	// The key frames after the first, in decode order: where a seek can start, or the decoder be opened again.
	int keys[MAX_FRAMES], keyCount = 0;
	for (int i = 1; i < frames; i++)
		if (isSync(stream.sample[i]) && i >= 4)
			keys[keyCount++] = i;
	CHECK(keyCount >= 3);
	static Output single, threaded, seekedSingle, seekedThreaded, flushedSingle, flushedThreaded, changed, reference;
	memset(&single, 0, sizeof single);
	memset(&threaded, 0, sizeof threaded);

	// A whole stream: the decoder with one thread (what a new session has) and the one with several.
	VTDecompressionSessionRef a = openWith(&stream, 0, 0, &single), b = openWith(&stream, 0, threads, &threaded);
	if (!a || !b) {
		*skipped = 1;
		freeStream(&stream);
		return;
	}
	CHECK(threadsOf(a) == 1);
	CHECK(threadsOf(b) == threads);
	decodeRange(a, &stream, 0, frames);
	decodeRange(b, &stream, 0, frames);
	int heldSingle = frames - single.count, heldThreaded = frames - threaded.count;
	finish(a);
	finish(b);
	printf("%s: frames held back before the flush: %d with 1 thread, %d with %d; all %d out after it\n",
	       name, heldSingle, heldThreaded, threads, threaded.count);
	CHECK(heldThreaded > heldSingle); // the threads are working: they hold back frames
	CHECK(inPresentationOrder(&single, 0, frames));
	CHECK(inPresentationOrder(&threaded, 0, frames));
	CHECK(sameOutput(&single, &threaded));
	closeSession(a);
	closeSession(b);

	// A seek to each later key frame: a session made there, and the session that was decoding, flushed first.
	for (int k = 0; k < keyCount; k++) {
		int key = keys[k];
		memset(&seekedSingle, 0, sizeof seekedSingle);
		memset(&seekedThreaded, 0, sizeof seekedThreaded);
		memset(&flushedSingle, 0, sizeof flushedSingle);
		memset(&flushedThreaded, 0, sizeof flushedThreaded);
		VTDecompressionSessionRef c = openWith(&stream, key, 0, &seekedSingle), d = openWith(&stream, key, threads, &seekedThreaded);
		decodeRange(c, &stream, key, frames);
		decodeRange(d, &stream, key, frames);
		finish(c);
		finish(d);
		closeSession(c);
		closeSession(d);
		CHECK(seekedThreaded.count > 0);
		CHECK(sameOutput(&seekedSingle, &seekedThreaded));

		// The frames of the part before the key frame are delivered by the flush, those from it after.
		VTDecompressionSessionRef e = openWith(&stream, 0, 0, &flushedSingle), f = openWith(&stream, 0, threads, &flushedThreaded);
		decodeRange(e, &stream, 0, key - 3);
		decodeRange(f, &stream, 0, key - 3);
		finish(e);
		finish(f);
		CHECK(flushedSingle.count == key - 3 && flushedThreaded.count == key - 3);
		decodeRange(e, &stream, key, frames);
		decodeRange(f, &stream, key, frames);
		finish(e);
		finish(f);
		CHECK(flushedThreaded.count > key - 3);
		CHECK(sameOutput(&flushedSingle, &flushedThreaded));
		closeSession(e);
		closeSession(f);
	}

	// The count changed at a key frame while the decoder holds frames back: the frames it holds are delivered
	// first, and the rest come out as they do from a decoder that starts there.
	int at = keys[keyCount / 2];
	memset(&changed, 0, sizeof changed);
	memset(&reference, 0, sizeof reference);
	VTDecompressionSessionRef g = openWith(&stream, 0, threads, &changed), r = openWith(&stream, 0, 0, &reference);
	decodeRange(g, &stream, 0, at);
	decodeRange(r, &stream, 0, at);
	finish(r);
	closeSession(r);
	r = openWith(&stream, at, 0, &reference); // a decoder that starts at the key frame, as the reopened one does
	setThreads(g, 3, noErr);
	CHECK(threadsOf(g) == 3);
	CHECK(changed.count == at); // changing the count delivered the frames held back
	decodeRange(g, &stream, at, frames);
	decodeRange(r, &stream, at, frames);
	finish(g);
	finish(r);
	CHECK(changed.count >= at && changed.count == reference.count); // an HEVC stream may open with frames that cannot be decoded without the ones before it
	CHECK(sameOutput(&reference, &changed));
	closeSession(g);
	closeSession(r);

	// 0 is the default for the host, a negative count is refused and leaves the count alone.
	VTDecompressionSessionRef i = openWith(&stream, 0, 0, &changed);
	setThreads(i, 0, noErr);
	long cores = sysconf(_SC_NPROCESSORS_ONLN);
	CHECK(threadsOf(i) >= 1 && threadsOf(i) <= 8 && (cores < 2 || threadsOf(i) >= 2 || cores > 8));
	setThreads(i, -1, kVTParameterErr);
	CHECK(threadsOf(i) >= 1);
	closeSession(i);

	// A count above the limit (twice the cores, at most 16) is brought down to it, and the session still decodes as
	// the decoder with one thread does.
	static Output clamped;
	memset(&clamped, 0, sizeof clamped);
	VTDecompressionSessionRef m = openWith(&stream, 0, 1000000, &clamped);
	CHECK(threadsOf(m) >= 2 && threadsOf(m) <= 16);
	CHECK(cores < 1 || threadsOf(m) <= 2 * cores || cores > 8);
	decodeRange(m, &stream, 0, frames);
	finish(m);
	CHECK(sameOutput(&single, &clamped));
	closeSession(m);

	// The count set from an output callback, which runs on the session's decode queue: the call returns (it did not
	// wait for the queue it was on), and the decoder has the count before the frames after it are decoded.
	static CallbackSet fromCallback;
	memset(&fromCallback, 0, sizeof fromCallback);
	VTDecompressionSessionRef n = openDecoderWith(stream.sample[0], decodedThenSetThreads, &fromCallback);
	fromCallback.session = n;
	signal(SIGALRM, deadlocked);
	alarm(60);
	decodeRange(n, &stream, 0, frames);
	finish(n);
	alarm(0);
	CHECK(fromCallback.fired == 1 && fromCallback.status == noErr);
	CHECK(threadsOf(n) == 3);
	CHECK(fromCallback.out.count > 0);
	closeSession(n);
	freeStream(&stream);
}

static double nowMs(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static double decodeFps(Stream *stream, int frames, int threads)
{
	static Output out;
	memset(&out, 0, sizeof out);
	// openWith does not set the property for 0, so it is set here: the check is about the count the host
	// gives for 0.
	VTDecompressionSessionRef s = openWith(stream, 0, 0, &out);
	setThreads(s, threads, noErr);
	hashing = 0;
	double t0 = nowMs();
	decodeRange(s, stream, 0, frames);
	finish(s);
	double fps = frames * 1000.0 / (nowMs() - t0);
	hashing = 1;
	CHECK(out.count == frames);
	closeSession(s);
	return fps;
}

typedef struct { int seen[MAX_FRAMES], async[MAX_FRAMES], hasBuffer[MAX_FRAMES], stray; } FlagOutput;

static void decodedWithFlags(void *ref, void *src, OSStatus st, VTDecodeInfoFlags fl, CVImageBufferRef buffer, CMTime pts, CMTime dur)
{
	FlagOutput *o = ref;
	long index = (long)src - 1; // the refCon of a frame is its index in decode order plus one
	if (index < 0 || index >= MAX_FRAMES) {
		o->stray++;
		return;
	}
	o->seen[index]++;
	o->async[index] = (fl & kVTDecodeInfo_Asynchronous) != 0;
	o->hasBuffer[index] = buffer != NULL;
}

// The flags of a decode call belong to the frame it submits, which with B-frames and with threads comes out of the
// decoder in a later call: every frame is reported once, with its own refCon, no buffer when it was submitted with
// kVTDecodeFrame_DoNotOutputFrame, and kVTDecodeInfo_Asynchronous when it was submitted with
// kVTDecodeFrame_EnableAsynchronousDecompression. (Whether a frame without output also carries
// kVTDecodeInfo_FrameDropped is not checked: macOS reports none of them with that flag, Darling does.)
static void testFlags(CMVideoCodecType codec, const char *name, int *skipped)
{
	enum { w = 320, h = 180, frames = 60 };
	Stream stream;
	if (!encodeStream(codec, w, h, frames, &stream)) {
		*skipped = 1;
		freeStream(&stream);
		return;
	}
	static FlagOutput out;
	for (int threads = 1; threads <= 4; threads += 3) {
		memset(&out, 0, sizeof out);
		int32_t f = kCVPixelFormatType_420YpCbCr8Planar;
		CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &f);
		const void *k[] = { kCVPixelBufferPixelFormatTypeKey }, *v[] = { number };
		CFDictionaryRef attributes = CFDictionaryCreate(NULL, k, v, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		VTDecompressionOutputCallbackRecord record = { decodedWithFlags, &out };
		VTDecompressionSessionRef session = NULL;
		OSStatus st = VTDecompressionSessionCreate(NULL, CMSampleBufferGetFormatDescription(stream.sample[0]), NULL, attributes, &record, &session);
		CFRelease(attributes);
		CFRelease(number);
		if (st != noErr || !session) {
			*skipped = 1;
			break;
		}
		setThreads(session, threads, noErr);
		for (int i = 0; i < frames; i++) {
			VTDecodeFrameFlags flags = kVTDecodeFrame_EnableTemporalProcessing | (i % 5 == 0 ? kVTDecodeFrame_DoNotOutputFrame : 0) | (i % 2 == 0 ? kVTDecodeFrame_EnableAsynchronousDecompression : 0);
			CHECK(VTDecompressionSessionDecodeFrame(session, stream.sample[i], flags, (void *)(long)(i + 1), NULL) == noErr);
		}
		finish(session);
		int wrong = 0;
		for (int i = 0; i < frames; i++)
			if (out.seen[i] != 1 || out.hasBuffer[i] == (i % 5 == 0) || out.async[i] != (i % 2 == 0)) {
				wrong++;
				printf("  frame %d: seen %d, buffer %d, asynchronous %d\n", i, out.seen[i], out.hasBuffer[i], out.async[i]);
			}
		printf("%s, %d thread%s: %d of %d frames reported with other flags than they were submitted with\n", name, threads, threads > 1 ? "s" : "", wrong, frames);
		CHECK(wrong == 0);
		CHECK(out.stray == 0);
		closeSession(session);
	}
	freeStream(&stream);
}

static void testThroughput(CMVideoCodecType codec, const char *name, int *skipped)
{
	enum { w = 1920, h = 1080, frames = 48 };
	Stream stream;
	if (!encodeStream(codec, w, h, frames, &stream)) {
		*skipped = 1;
		freeStream(&stream);
		return;
	}
	double load[1];
	long cpus = sysconf(_SC_NPROCESSORS_ONLN);
	double one = decodeFps(&stream, frames, 1), many = decodeFps(&stream, frames, 0);
	printf("%s 1080p: %.1f frames/s with 1 thread, %.1f with the default for %ld cores (%.2fx)\n", name, one, many, cpus, many / one);
	if (cpus < 4)
		printf("SKIP the speed check: %ld cores\n", cpus);
	else if (getloadavg(load, 1) == 1 && load[0] > 0.5 * cpus)
		printf("SKIP the speed check: the machine is loaded (load average %.1f on %ld cores)\n", load[0], cpus);
	else
		CHECK(many >= 1.3 * one);
	freeStream(&stream);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	int skipped = 0;
	testCodec(kCMVideoCodecType_H264, "H.264", &skipped);
	testCodec(kCMVideoCodecType_HEVC, "HEVC", &skipped);
	testFlags(kCMVideoCodecType_H264, "H.264", &skipped);
	testFlags(kCMVideoCodecType_HEVC, "HEVC", &skipped);
	testThroughput(kCMVideoCodecType_HEVC, "HEVC", &skipped);
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	if (skipped) {
		printf("SKIP: the host has no encoder or decoder for some of the test streams\n");
		return 77;
	}
	printf("PASS\n");
	return 0;
}
