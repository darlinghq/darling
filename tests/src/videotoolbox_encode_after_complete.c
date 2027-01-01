// Copyright (C) 2026 Lubos Dolezel
//
// A compression session goes on after VTCompressionSessionCompleteFrames, and a new bit rate or frame rate, or a
// property set to the value it has, does not start the stream anew: only the first frame and the requested one are key
// frames. Checked on macOS 27.3.
//
// Known difference: libx264 takes no more frames once its lookahead was drained. A session that is neither low-latency
// nor real-time therefore goes on with a key frame after VTCompressionSessionCompleteFrames, where macOS has none.
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

enum { FRAMES = 24, REQUESTED = 12 };

typedef struct {
	pthread_mutex_t lock;
	int good, bad, keys;
	size_t bytes;
	OSStatus last;
} Result;

static int failures;

static void output(void *refcon, void *frame, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef sample)
{
	Result *r = refcon;
	pthread_mutex_lock(&r->lock);
	if (status != noErr || sample == NULL) {
		r->bad++;
		r->last = status;
	} else {
		r->good++;
		r->bytes += CMSampleBufferGetTotalSampleSize(sample);
		CFArrayRef all = CMSampleBufferGetSampleAttachmentsArray(sample, false);
		CFDictionaryRef first = all != NULL && CFArrayGetCount(all) > 0 ? CFArrayGetValueAtIndex(all, 0) : NULL;
		CFBooleanRef notSync = first != NULL ? CFDictionaryGetValue(first, kCMSampleAttachmentKey_NotSync) : NULL;
		if (notSync == NULL || !CFBooleanGetValue(notSync))
			r->keys++;
	}
	pthread_mutex_unlock(&r->lock);
}

static void setNumber(VTCompressionSessionRef session, CFStringRef key, int value)
{
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &value);
	OSStatus status = VTSessionSetProperty(session, key, number);
	if (status != noErr) {
		printf("FAIL: setting a number gave %d\n", (int)status);
		failures++;
	}
	CFRelease(number);
}

typedef enum { NOTHING, COMPLETE_ALL, COMPLETE_TIME } Finish;

static void run(const char *name, bool lowLatency, bool realTime, CFStringRef profile, Finish finish, int rateStep, int fpsStep)
{
	Result r = { .lock = PTHREAD_MUTEX_INITIALIZER };
	const void *key = kVTVideoEncoderSpecification_EnableLowLatencyRateControl, *yes = kCFBooleanTrue;
	CFDictionaryRef specification = CFDictionaryCreate(NULL, &key, &yes, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	VTCompressionSessionRef session = NULL;
	OSStatus status = VTCompressionSessionCreate(NULL, 320, 240, kCMVideoCodecType_H264, lowLatency ? specification : NULL,
		NULL, NULL, output, &r, &session);
	CFRelease(specification);
	if (status != noErr) {
		printf("FAIL %s: create %d\n", name, (int)status);
		failures++;
		return;
	}
	VTSessionSetProperty(session, kVTCompressionPropertyKey_RealTime, realTime ? kCFBooleanTrue : kCFBooleanFalse);
	VTSessionSetProperty(session, kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanFalse);
	status = VTSessionSetProperty(session, kVTCompressionPropertyKey_ProfileLevel, profile);
	if (status != noErr) {
		printf("FAIL %s: profile %d\n", name, (int)status);
		failures++;
	}
	setNumber(session, kVTCompressionPropertyKey_AverageBitRate, 400000);
	setNumber(session, kVTCompressionPropertyKey_ExpectedFrameRate, 25);
	VTCompressionSessionPrepareToEncodeFrames(session);

	for (int i = 0; i < FRAMES; i++) {
		CVPixelBufferRef buffer = NULL;
		if (CVPixelBufferCreate(NULL, 320, 240, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &buffer) != 0) {
			printf("FAIL %s: no buffer\n", name);
			failures++;
			break;
		}
		CVPixelBufferLockBaseAddress(buffer, 0);
		for (size_t plane = 0; plane < 2; plane++)
			memset(CVPixelBufferGetBaseAddressOfPlane(buffer, plane), plane == 0 ? 60 + i : 128,
				CVPixelBufferGetBytesPerRowOfPlane(buffer, plane) * CVPixelBufferGetHeightOfPlane(buffer, plane));
		CVPixelBufferUnlockBaseAddress(buffer, 0);
		setNumber(session, kVTCompressionPropertyKey_AverageBitRate, 400000 + i * rateStep);
		setNumber(session, kVTCompressionPropertyKey_ExpectedFrameRate, 25 + (i % 3) * fpsStep);
		const void *force = kVTEncodeFrameOptionKey_ForceKeyFrame;
		CFDictionaryRef options = CFDictionaryCreate(NULL, &force, &yes, 1, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		CMTime time = CMTimeMake(i * 40, 1000);
		status = VTCompressionSessionEncodeFrame(session, buffer, time, kCMTimeInvalid, i == REQUESTED ? options : NULL, NULL,
			NULL);
		if (status == noErr && finish != NOTHING)
			status = VTCompressionSessionCompleteFrames(session, finish == COMPLETE_TIME ? time : kCMTimeInvalid);
		if (status != noErr) {
			printf("FAIL %s: frame %d gave %d\n", name, i, (int)status);
			failures++;
		}
		CFRelease(options);
		CVPixelBufferRelease(buffer);
	}
	VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
	bool drained = finish != NOTHING && !lowLatency && !realTime;
	bool ok = r.good == FRAMES && r.bad == 0 && (drained ? r.keys >= 2 : r.keys == 2);
	printf("%s %s: %d good, %d failed (%d), %d key frames\n", ok ? "ok" : "FAIL", name, r.good, r.bad, (int)r.last, r.keys);
	failures += !ok;
	VTCompressionSessionInvalidate(session);
	CFRelease(session);
}

int main(void)
{
	CFStringRef baseline = kVTProfileLevel_H264_ConstrainedBaseline_AutoLevel;
	CFStringRef high = kVTProfileLevel_H264_ConstrainedHigh_AutoLevel;
	run("low latency", true, false, baseline, NOTHING, 0, 0);
	run("low latency, complete", true, false, baseline, COMPLETE_ALL, 0, 0);
	run("low latency, complete to a time", true, true, high, COMPLETE_TIME, 0, 0);
	run("low latency, rates, complete", true, true, high, COMPLETE_ALL, 5000, 5);
	run("real time, complete", false, true, kVTProfileLevel_H264_Main_AutoLevel, COMPLETE_ALL, 0, 0);
	run("real time, bit rate", false, true, baseline, NOTHING, 5000, 0);
	run("real time, frame rate", false, true, baseline, NOTHING, 0, 5);
	run("bit rate", false, false, kVTProfileLevel_H264_High_AutoLevel, NOTHING, 5000, 0);
	run("complete", false, false, kVTProfileLevel_H264_High_AutoLevel, COMPLETE_ALL, 0, 0);
	printf(failures ? "FAIL (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
