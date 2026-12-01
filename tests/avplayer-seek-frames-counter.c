// Copyright (C) 2026 Darling Developers
//
// Helper for avplayer-seek-frames: a dylib to insert with DYLD_INSERT_LIBRARIES. It interposes
// VTDecompressionSessionDecodeFrame, the call AVFoundation's playback engine makes for every video packet
// it decodes, and counts the calls. dyld applies __interpose tuples of inserted libraries only, not of the
// main program, which is why the counter is not part of the test itself.
//   guest-cc.sh -dynamiclib -o libavplayer-seek-frames-counter.dylib tests/avplayer-seek-frames-counter.c -framework VideoToolbox -framework CoreMedia
#include <CoreMedia/CoreMedia.h>
#include <VideoToolbox/VideoToolbox.h>
#include <stdatomic.h>

static atomic_int decodeCalls;

static OSStatus countingDecodeFrame(VTDecompressionSessionRef session, CMSampleBufferRef sampleBuffer,
                                    VTDecodeFrameFlags flags, void *refCon, VTDecodeInfoFlags *infoOut)
{
	atomic_fetch_add(&decodeCalls, 1);
	return VTDecompressionSessionDecodeFrame(session, sampleBuffer, flags, refCon, infoOut);
}

#define DYLD_INTERPOSE(_replacement, _replacee) \
	__attribute__((used)) static struct { const void *replacement; const void *replacee; } _interpose_##_replacee \
	__attribute__((section("__DATA,__interpose"))) = { (const void *)(unsigned long)&_replacement, (const void *)(unsigned long)&_replacee };
DYLD_INTERPOSE(countingDecodeFrame, VTDecompressionSessionDecodeFrame)

int avplayer_seek_frames_decode_count(void) { return atomic_load(&decodeCalls); }
void avplayer_seek_frames_reset_decode_count(void) { atomic_store(&decodeCalls, 0); }
