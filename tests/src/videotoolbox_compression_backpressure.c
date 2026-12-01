// CFLAGS: -framework VideoToolbox -framework CoreMedia -framework CoreVideo -framework CoreFoundation
/*
 * VTCompressionSession back pressure. The session holds the source buffers of at most three frames that are not
 * yet converted by the encoder (the frame being converted counts): the fourth VTCompressionSessionEncodeFrame call
 * waits until the encoder is done with one of them. A call made from the output callback, which runs on the
 * session's own queue, cannot wait for that queue, so it never waits.
 *
 * The test holds the encoder with an output callback that does not return (RealTime encoding outputs a frame as
 * soon as it is encoded, so the callback of the first frame runs inside the encoder's work on that frame):
 *   1. the first three frames are accepted at once, a fourth call does not return while the callback is held,
 *      and returns after the callback is released;
 *   2. with three frames held, a frame submitted from the callback returns at once (no wait, no deadlock);
 *   3. every submitted frame comes out.
 * Exit status 77 means SKIP (no host encoder available).
 */
#include <VideoToolbox/VideoToolbox.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define W 320
#define H 180
#define TIMESCALE 30
#define SECOND ((dispatch_time_t)NSEC_PER_SEC)

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

typedef struct {
	VTCompressionSessionRef session;
	dispatch_semaphore_t entered;   /* signalled when the first output callback starts */
	dispatch_semaphore_t gate;      /* the first output callback waits for it */
	dispatch_semaphore_t submitted; /* signalled when a callback-submitted frame returned */
	int outputs;                    /* written by the callback, read after CompleteFrames */
	int submitFromCallback;         /* submit one more frame from the first callback */
	OSStatus callbackSubmitStatus;
} Gate;

static CVPixelBufferRef make_frame(int n)
{
	CVPixelBufferRef pb = NULL;
	CVPixelBufferCreate(NULL, W, H, kCVPixelFormatType_32BGRA, NULL, &pb);
	CVPixelBufferLockBaseAddress(pb, 0);
	uint8_t *base = CVPixelBufferGetBaseAddress(pb);
	size_t stride = CVPixelBufferGetBytesPerRow(pb);
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			uint8_t *p = base + y * stride + x * 4;
			p[0] = (uint8_t)(x + n); p[1] = (uint8_t)(y * 2); p[2] = (uint8_t)(n * 4); p[3] = 255;
		}
	CVPixelBufferUnlockBaseAddress(pb, 0);
	return pb;
}

static OSStatus encode(VTCompressionSessionRef session, int n)
{
	CVPixelBufferRef pb = make_frame(n);
	OSStatus st = VTCompressionSessionEncodeFrame(session, pb, CMTimeMake(n, TIMESCALE), CMTimeMake(1, TIMESCALE), NULL, NULL, NULL);
	CVPixelBufferRelease(pb);
	return st;
}

static void out_callback(void *ref, void *src, OSStatus st, VTEncodeInfoFlags fl, CMSampleBufferRef sb)
{
	Gate *g = ref;
	if (st != noErr || sb == NULL)
		return;
	if (g->outputs++ == 0) {
		dispatch_semaphore_signal(g->entered);
		dispatch_semaphore_wait(g->gate, DISPATCH_TIME_FOREVER);
		if (g->submitFromCallback) {
			g->callbackSubmitStatus = encode(g->session, 100);
			dispatch_semaphore_signal(g->submitted);
		}
	}
}

static void open_session(Gate *g)
{
	memset(g, 0, sizeof *g);
	g->entered = dispatch_semaphore_create(0);
	g->gate = dispatch_semaphore_create(0);
	g->submitted = dispatch_semaphore_create(0);
	OSStatus st = VTCompressionSessionCreate(NULL, W, H, kCMVideoCodecType_H264, NULL, NULL, NULL, out_callback, g, &g->session);
	if (st != noErr || g->session == NULL) {
		printf("SKIP: no H.264 encoder (%d)\n", (int)st);
		_exit(77);
	}
	VTSessionSetProperty(g->session, kVTCompressionPropertyKey_RealTime, kCFBooleanTrue);
	VTSessionSetProperty(g->session, kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanFalse);
	VTCompressionSessionPrepareToEncodeFrames(g->session);
}

// Fills the three slots: the encoder holds the first frame in its callback, two more wait behind it.
static void fill_slots(Gate *g)
{
	CHECK(encode(g->session, 0) == noErr);
	if (dispatch_semaphore_wait(g->entered, dispatch_time(DISPATCH_TIME_NOW, 20 * SECOND)) != 0) {
		printf("FAIL: the encoder gave no output for its first frame\n");
		_exit(1); // the callback never started, nothing below is meaningful
	}
	CHECK(encode(g->session, 1) == noErr);
	CHECK(encode(g->session, 2) == noErr);
}

static void finish(Gate *g, int expectedOutputs)
{
	CHECK(VTCompressionSessionCompleteFrames(g->session, kCMTimeInvalid) == noErr);
	CHECK(g->outputs == expectedOutputs);
	if (g->outputs != expectedOutputs)
		printf("outputs: %d, expected %d\n", g->outputs, expectedOutputs);
	VTCompressionSessionInvalidate(g->session);
	CFRelease(g->session);
}

typedef struct {
	Gate *g;
	dispatch_semaphore_t returned;
	OSStatus status;
} Fourth;

static void *fourth_call(void *arg)
{
	Fourth *f = arg;
	f->status = encode(f->g->session, 3);
	dispatch_semaphore_signal(f->returned);
	return NULL;
}

static void test_waits_for_the_encoder(void)
{
	Gate g;
	open_session(&g);
	fill_slots(&g);

	Fourth f = { &g, dispatch_semaphore_create(0), -1 };
	pthread_t thread;
	pthread_create(&thread, NULL, fourth_call, &f);
	// The callback holds the encoder: the fourth frame has no slot, so its call must not return.
	int early = dispatch_semaphore_wait(f.returned, dispatch_time(DISPATCH_TIME_NOW, SECOND / 2)) == 0;
	CHECK(!early);
	dispatch_semaphore_signal(g.gate);
	// The encoder is free again: the call returns.
	int returned = early || dispatch_semaphore_wait(f.returned, dispatch_time(DISPATCH_TIME_NOW, 20 * SECOND)) == 0;
	CHECK(returned);
	if (!returned)
		_exit(1); // the thread is stuck in the call, so the session cannot be completed
	pthread_join(thread, NULL);
	CHECK(f.status == noErr);
	finish(&g, 4);
}

static void test_callback_does_not_wait(void)
{
	Gate g;
	open_session(&g);
	g.submitFromCallback = 1;
	fill_slots(&g); // all three slots are taken, and one of them is held by the callback itself
	dispatch_semaphore_signal(g.gate);
	// A wait for a slot here would wait for the callback's own queue: a deadlock.
	int returned = dispatch_semaphore_wait(g.submitted, dispatch_time(DISPATCH_TIME_NOW, 20 * SECOND)) == 0;
	CHECK(returned);
	if (!returned)
		_exit(1);
	CHECK(g.callbackSubmitStatus == noErr);
	finish(&g, 4);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	test_waits_for_the_encoder();
	test_callback_does_not_wait();
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
