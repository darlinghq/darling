// CFLAGS: -framework VideoToolbox -framework CoreMedia -framework CoreVideo -framework CoreFoundation
/*
 * VTCompressionSession back pressure: a caller that submits frames faster than the encoder takes them waits in
 * VTCompressionSessionEncodeFrame (the encoder holds only a few source buffers), and every frame still comes out,
 * once the session is completed. A frame submitted from the output callback (the session's own queue)
 * does not wait. Exit status 77 means SKIP (no host encoder available).
 */
#include <VideoToolbox/VideoToolbox.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#define W 640
#define H 360
#define NFRAMES 60
#define TIMESCALE 30

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int outputs;

static void out_callback(void *ref, void *src, OSStatus st, VTEncodeInfoFlags fl, CMSampleBufferRef sb)
{
	if (st != noErr || sb == NULL)
		return;
	pthread_mutex_lock(&lock);
	outputs++;
	pthread_mutex_unlock(&lock);
}

int main(void)
{
	VTCompressionSessionRef session = NULL;
	OSStatus st = VTCompressionSessionCreate(NULL, W, H, kCMVideoCodecType_H264, NULL, NULL, NULL, out_callback, NULL, &session);
	if (st != noErr || session == NULL) {
		printf("SKIP: no H.264 encoder (%d)\n", (int)st);
		return 77;
	}
	VTCompressionSessionPrepareToEncodeFrames(session);
	for (int n = 0; n < NFRAMES; n++) {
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
		CHECK(VTCompressionSessionEncodeFrame(session, pb, CMTimeMake(n, TIMESCALE), CMTimeMake(1, TIMESCALE), NULL, NULL, NULL) == noErr);
		CVPixelBufferRelease(pb);
	}
	CHECK(VTCompressionSessionCompleteFrames(session, kCMTimeInvalid) == noErr);
	VTCompressionSessionInvalidate(session);
	CFRelease(session);
	printf("%d outputs\n", outputs);
	CHECK(outputs == NFRAMES);
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
