// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DARLING_AUDIO_SAMPLES_H
#define DARLING_AUDIO_SAMPLES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>

enum { DarlingAudioRingSlots = 8, DarlingAudioMaxChannels = 256 };

typedef struct {
	double rate;
	uint32_t channels;
	uint32_t bits;
	bool floating;
	bool bigEndian;
	bool planar;
	uint32_t bytesPerFrame;
} DarlingAudioPCM;

typedef struct {
	uint64_t position;
	uint64_t hostTime;
	uint32_t frames;
} DarlingAudioSlice;

typedef struct {
	DarlingAudioSlice slices[DarlingAudioRingSlots];
	atomic_uint readIndex;
	atomic_uint writeIndex;
	atomic_uint droppedFrames;
	unsigned char *memory;
	size_t sliceBytes;
} DarlingAudioRing;

typedef struct {
	uint64_t next;
	double previousSampleTime;
	uint32_t previousFrames;
} DarlingAudioCursor;

typedef struct {
	uint64_t inputEnd;
	uint64_t firstInput;
	int64_t firstTime;
	int64_t nextTime;
	int64_t frameDuration;
	int32_t timescale;
	bool started;
} DarlingAudioTimeline;

bool DarlingAudioPreparePCM(DarlingAudioPCM *pcm);
void DarlingAudioRingInit(DarlingAudioRing *ring, void *memory, size_t sliceBytes);
void *DarlingAudioRingWrite(DarlingAudioRing *ring);
void DarlingAudioRingPublish(DarlingAudioRing *ring, DarlingAudioSlice slice);
void DarlingAudioRingDrop(DarlingAudioRing *ring, uint32_t frames);
const void *DarlingAudioRingRead(DarlingAudioRing *ring, DarlingAudioSlice *slice);
void DarlingAudioRingConsume(DarlingAudioRing *ring);
DarlingAudioSlice DarlingAudioNextSlice(DarlingAudioCursor *cursor, uint32_t frames,
	uint64_t hostTime, double sampleTime);
bool DarlingAudioTimelineInit(DarlingAudioTimeline *timeline, double rate);
bool DarlingAudioTimelineAnchor(DarlingAudioTimeline *timeline, DarlingAudioSlice slice,
	double inputRate, double secondsPerHostTick);
int64_t DarlingAudioTimelineAdvance(DarlingAudioTimeline *timeline, uint32_t outputFrames);
void DarlingAudioGainAndLevels(const DarlingAudioPCM *pcm, void *buffer, uint32_t channel,
	uint32_t frames, float volume, bool enabled, float *average, float *peak);

#endif
