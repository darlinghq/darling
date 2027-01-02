/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef AVPlaybackEngine_h
#define AVPlaybackEngine_h

// Private to AVFoundation: container demuxing and the paced playback loop behind AVPlayer.
//
// Containers are read with the host libavformat (AVFoundation demuxes on its own on macOS too),
// through custom I/O over the guest file descriptor so that every path the guest can open works.
// Video is decoded by VideoToolbox (VTDecompressionSession) from CoreMedia sample buffers.
// Audio is decoded by AudioToolbox (AudioConverter) and played through an AudioQueue; it is the master
// clock while it plays, and the video follows it.

#include <CoreFoundation/CoreFoundation.h>
#include <CoreVideo/CoreVideo.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	AVPETrackOther = 0,
	AVPETrackVideo = 1,
	AVPETrackAudio = 2,
	AVPETrackMetadata = 3,
	AVPETrackTimecode = 4,
};

typedef struct {
	int streamIndex;
	int64_t trackID;
	int type;
	int width, height;
	float frameRate;
	int64_t durationUs;
	int sampleRate, channels; // audio
	uint32_t codecType; // FourCharCode (CMVideoCodecType / AudioFormatID)
	bool decodable; // video: VideoToolbox has a decoder for the codec; audio: AudioToolbox can convert it to PCM
} AVPETrackInfo;

typedef struct AVPEMedia AVPEMedia;
typedef struct AVPECancelToken AVPECancelToken;

AVPECancelToken *AVPECancelTokenCreate(void);
AVPECancelToken *AVPECancelTokenRetain(AVPECancelToken *token);
void AVPECancelTokenRelease(AVPECancelToken *token);
void AVPECancelTokenCancel(AVPECancelToken *token);
bool AVPECancelTokenIsCancelled(AVPECancelToken *token);

// NULL if the file cannot be opened or its container is not recognized, or if the host FFmpeg
// libraries are not available.
AVPEMedia *AVPEMediaOpen(const char *path);
AVPEMedia *AVPEMediaOpenForInspection(const char *path);
AVPEMedia *AVPEMediaOpenURL(const char *url, AVPECancelToken *cancelToken);
void AVPEMediaCancel(AVPEMedia *media);
void AVPEMediaClose(AVPEMedia *media);
int64_t AVPEMediaDurationUs(const AVPEMedia *media);
int AVPEMediaTrackCount(const AVPEMedia *media);
const AVPETrackInfo *AVPEMediaTrack(const AVPEMedia *media, int index);

enum {
    AVPEPlaybackStereo = 1u << 0,
    AVPEPlaybackStereoMultiview = 1u << 1,
    AVPEPlaybackSpatial = 1u << 2,
    AVPEPlaybackNonRectilinear = 1u << 3,
};
unsigned AVPEMediaPlaybackConfiguration(const AVPEMedia *media);

// Compressed samples in container order, for AVAssetReader (the engine is not involved). Times are in
// 1 / timeScale seconds (the stream's own time base) on the media's timeline, which starts at 0.
typedef struct {
	int streamIndex;
	int32_t timeScale;
	int64_t pts, dts, duration; // duration is 0 when the container gives none
	bool keyFrame;
	uint8_t *data; // malloc'd, owned by the caller
	size_t size;
} AVPEPacket;

// The next packet of any stream; false at the end of the file or when reading fails.
bool AVPEMediaReadPacket(AVPEMedia *media, AVPEPacket *packet);
// Whether the packets ended because a read failed or the file is shorter than its index says.
bool AVPEMediaEndedEarly(const AVPEMedia *media);
// Whether the file has something that its tracks do not show: a stream of another kind (subtitles), or a video track that is
// displayed transformed (rotated). An attached picture is metadata and does not count.
bool AVPEMediaHasHiddenContent(const AVPEMedia *media);
// Moves reading to a keyframe of the track at or before the time (microseconds on the media's timeline), possibly
// a little earlier; the next AVPEMediaReadPacket returns packets from there. False for a bad track index.
bool AVPEMediaSeek(AVPEMedia *media, int trackIndex, int64_t timeUs);
// The CMVideoFormatDescription or CMAudioFormatDescription of a track, with the decoder configuration;
// NULL when the codec has none. The caller releases it.
CFTypeRef AVPEMediaCopyFormatDescription(const AVPEMedia *media, int trackIndex);

typedef struct AVPEEngine AVPEEngine;

// The callbacks run on the engine's threads (seekDone for a seek that a newer AVPEEngineSeek replaced
// before it started runs on the thread of that call). They may run before AVPEEngineCreate returns,
// must not wait for the thread that calls AVPEEngineDestroy and must not call back into the engine.
// None runs after AVPEEngineDestroy returned.
typedef struct {
	void *context;
	// A frame to show now. The buffer is only valid during the call: retain it to keep it.
	void (*frame)(void *context, CVPixelBufferRef pixelBuffer);
	// Playback reached the end of the media; the rate is now 0 and the clock stays at the duration.
	void (*ended)(void *context);
	// The seek identified by token ended: the target frame is shown (finished), or a later seek
	// replaced it (not finished).
	void (*seekDone)(void *context, uint64_t token, bool finished);
	// Playback that had to wait for the audio to start is now running.
	void (*started)(void *context);
} AVPECallbacks;

// Takes ownership of the media, also when it returns NULL. The first frame is decoded and shown without playing.
AVPEEngine *AVPEEngineCreate(AVPEMedia *media, AVPECallbacks callbacks);
void AVPEEngineDestroy(AVPEEngine *engine);

void AVPEEngineSetRate(AVPEEngine *engine, float rate);
// How the audio is processed at rates other than 1: the pitch is kept (Spectral, TimeDomain) or follows the rate.
typedef enum { AVPEAudioAlgorithmSpectral, AVPEAudioAlgorithmTimeDomain, AVPEAudioAlgorithmVarispeed } AVPEAudioAlgorithm;
void AVPEEngineSetAudioAlgorithm(AVPEEngine *engine, AVPEAudioAlgorithm algorithm);
float AVPEEngineRate(AVPEEngine *engine);
int64_t AVPEEngineTimeUs(AVPEEngine *engine);
void AVPEEngineSeek(AVPEEngine *engine, int64_t timeUs, uint64_t token);
int64_t AVPEEngineDurationUs(const AVPEEngine *engine);
// The audio level, 0 (silent) and up (1 is the signal as it is). Without an audio track it has no effect.
void AVPEEngineSetVolume(AVPEEngine *engine, float volume);
bool AVPEEngineHasAudio(const AVPEEngine *engine);
// True while playing is requested but the clock stands still, until the audio of the position is heard.
bool AVPEEngineWaiting(AVPEEngine *engine);
// Whether the position can change: false for a remote file whose server only sends it from start to end.
bool AVPEEngineCanSeek(AVPEEngine *engine);

#ifdef __cplusplus
}
#endif

#endif
