// CFLAGS: -framework VideoToolbox -framework CoreMedia -framework CoreVideo -framework CoreFoundation
/*
 * VTCompressionSession decode times: with frame reordering allowed, the samples arrive in decode order, and each
 * has a decode time that is not after its presentation time and increases from one sample to the next (a MP4
 * or QuickTime writer needs both). The first decode time lies before the first presentation time by the reorder
 * delay. Exit status 77 means SKIP (no host encoder available).
 */
#include <VideoToolbox/VideoToolbox.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#define W 128
#define H 96
#define NFRAMES 24
#define TIMESCALE 24

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

typedef struct {
	pthread_mutex_t lock;
	int count;
	CMTime pts[64], dts[64];
	int reordered; // samples whose presentation time is earlier than the one before them
} Out;

static void out_callback(void *ref, void *src, OSStatus st, VTEncodeInfoFlags fl, CMSampleBufferRef sb)
{
	Out *o = ref;
	if (st != noErr || sb == NULL)
		return;
	pthread_mutex_lock(&o->lock);
	if (o->count < 64) {
		o->pts[o->count] = CMSampleBufferGetPresentationTimeStamp(sb);
		o->dts[o->count] = CMSampleBufferGetDecodeTimeStamp(sb);
		if (o->count > 0 && CMTimeCompare(o->pts[o->count], o->pts[o->count - 1]) < 0)
			o->reordered++;
		o->count++;
	}
	pthread_mutex_unlock(&o->lock);
}

static void run(CMVideoCodecType codec, const char *name)
{
	Out out;
	memset(&out, 0, sizeof(out));
	pthread_mutex_init(&out.lock, NULL);
	VTCompressionSessionRef session = NULL;
	OSStatus st = VTCompressionSessionCreate(NULL, W, H, codec, NULL, NULL, NULL, out_callback, &out, &session);
	if (st != noErr || session == NULL) {
		printf("SKIP: no %s encoder (%d)\n", name, (int)st);
		exit(77);
	}
	VTSessionSetProperty(session, kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanTrue);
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
				p[0] = (uint8_t)(x * 2 + n * 7); p[1] = (uint8_t)(y * 2); p[2] = (uint8_t)(n * 10); p[3] = 255;
			}
		CVPixelBufferUnlockBaseAddress(pb, 0);
		CHECK(VTCompressionSessionEncodeFrame(session, pb, CMTimeMake(n, TIMESCALE), CMTimeMake(1, TIMESCALE), NULL, NULL, NULL) == noErr);
		CVPixelBufferRelease(pb);
	}
	CHECK(VTCompressionSessionCompleteFrames(session, kCMTimeInvalid) == noErr);
	VTCompressionSessionInvalidate(session);
	CFRelease(session);

	printf("%s: %d samples, %d out of presentation order\n", name, out.count, out.reordered);
	CHECK(out.count == NFRAMES);
	CHECK(out.reordered > 0); // the encoder did reorder, so the decode times matter
	for (int i = 0; i < out.count; i++) {
		if (CMTimeCompare(out.dts[i], out.pts[i]) > 0) {
			printf("FAIL %s sample %d: dts %lld/%d is after pts %lld/%d\n", name, i, (long long)out.dts[i].value,
				(int)out.dts[i].timescale, (long long)out.pts[i].value, (int)out.pts[i].timescale);
			failures++;
		}
		if (i > 0 && CMTimeCompare(out.dts[i], out.dts[i - 1]) <= 0) {
			printf("FAIL %s sample %d: dts %lld/%d does not increase\n", name, i, (long long)out.dts[i].value,
				(int)out.dts[i].timescale);
			failures++;
		}
	}
	if (out.count > 0)
		CHECK(CMTimeCompare(out.dts[0], out.pts[0]) < 0);
}

int main(void)
{
	run(kCMVideoCodecType_H264, "H.264");
	run(kCMVideoCodecType_HEVC, "HEVC");
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
