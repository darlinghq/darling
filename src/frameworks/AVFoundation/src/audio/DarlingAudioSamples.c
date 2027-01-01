// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DarlingAudioSamples.h"
#include <math.h>
#include <string.h>

_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "Audio ring indices must be lock-free");

bool DarlingAudioPreparePCM(DarlingAudioPCM *pcm)
{
	if (!isfinite(pcm->rate) || pcm->rate < 1 || pcm->rate > 768000 ||
		!pcm->channels || pcm->channels > DarlingAudioMaxChannels)
		return false;
	if (pcm->floating ? (pcm->bits != 32 && pcm->bits != 64) :
		(pcm->bits != 8 && pcm->bits != 16 && pcm->bits != 24 && pcm->bits != 32))
		return false;
	pcm->bytesPerFrame = (pcm->bits / 8) * (pcm->planar ? 1 : pcm->channels);
	return true;
}

void DarlingAudioRingInit(DarlingAudioRing *ring, void *memory, size_t sliceBytes)
{
	atomic_init(&ring->readIndex, 0);
	atomic_init(&ring->writeIndex, 0);
	atomic_init(&ring->droppedFrames, 0);
	ring->memory = memory;
	ring->sliceBytes = sliceBytes;
}

void *DarlingAudioRingWrite(DarlingAudioRing *ring)
{
	unsigned write = atomic_load_explicit(&ring->writeIndex, memory_order_relaxed);
	unsigned read = atomic_load_explicit(&ring->readIndex, memory_order_acquire);
	if (write - read == DarlingAudioRingSlots)
		return NULL;
	return ring->memory + (write % DarlingAudioRingSlots) * ring->sliceBytes;
}

void DarlingAudioRingPublish(DarlingAudioRing *ring, DarlingAudioSlice slice)
{
	unsigned write = atomic_load_explicit(&ring->writeIndex, memory_order_relaxed);
	ring->slices[write % DarlingAudioRingSlots] = slice;
	atomic_store_explicit(&ring->writeIndex, write + 1, memory_order_release);
}

void DarlingAudioRingDrop(DarlingAudioRing *ring, uint32_t frames)
{
	atomic_fetch_add_explicit(&ring->droppedFrames, frames, memory_order_relaxed);
}

const void *DarlingAudioRingRead(DarlingAudioRing *ring, DarlingAudioSlice *slice)
{
	unsigned read = atomic_load_explicit(&ring->readIndex, memory_order_relaxed);
	if (read == atomic_load_explicit(&ring->writeIndex, memory_order_acquire))
		return NULL;
	*slice = ring->slices[read % DarlingAudioRingSlots];
	return ring->memory + (read % DarlingAudioRingSlots) * ring->sliceBytes;
}

void DarlingAudioRingConsume(DarlingAudioRing *ring)
{
	unsigned read = atomic_load_explicit(&ring->readIndex, memory_order_relaxed);
	atomic_store_explicit(&ring->readIndex, read + 1, memory_order_release);
}

DarlingAudioSlice DarlingAudioNextSlice(DarlingAudioCursor *cursor, uint32_t frames,
	uint64_t hostTime, double sampleTime)
{
	double gap = sampleTime - cursor->previousSampleTime - cursor->previousFrames;
	if (cursor->previousFrames && gap >= 1 && gap < (double)UINT32_MAX)
		cursor->next += (uint32_t)(gap + 0.5);
	DarlingAudioSlice slice = { cursor->next, hostTime, frames };
	cursor->next += frames;
	cursor->previousFrames = frames;
	cursor->previousSampleTime = sampleTime;
	return slice;
}

bool DarlingAudioTimelineInit(DarlingAudioTimeline *timeline, double rate)
{
	if (!isfinite(rate) || rate < 1 || rate > 768000)
		return false;
	*timeline = (DarlingAudioTimeline){ 0 };
	timeline->frameDuration = rate == floor(rate) ? 1 : 1000;
	timeline->timescale = (int32_t)round(rate * timeline->frameDuration);
	return true;
}

bool DarlingAudioTimelineAnchor(DarlingAudioTimeline *timeline, DarlingAudioSlice slice,
	double inputRate, double secondsPerHostTick)
{
	bool gap = timeline->started && slice.position != timeline->inputEnd;
	if (!timeline->started)
	{
		timeline->firstTime = llround((double)slice.hostTime * secondsPerHostTick * timeline->timescale);
		timeline->nextTime = timeline->firstTime;
		timeline->firstInput = slice.position;
		timeline->started = true;
	}
	else if (slice.position > timeline->inputEnd)
	{
		double elapsed = (double)(slice.position - timeline->firstInput) / inputRate;
		int64_t time = timeline->firstTime +
			llround(elapsed * timeline->timescale / timeline->frameDuration) * timeline->frameDuration;
		int64_t observed = llround((double)slice.hostTime * secondsPerHostTick *
			timeline->timescale / timeline->frameDuration) * timeline->frameDuration;
		if (observed > time)
			time = observed;
		if (time > timeline->nextTime)
			timeline->nextTime = time;
	}
	timeline->inputEnd = slice.position + slice.frames;
	return gap;
}

int64_t DarlingAudioTimelineAdvance(DarlingAudioTimeline *timeline, uint32_t outputFrames)
{
	int64_t time = timeline->nextTime;
	timeline->nextTime += outputFrames * timeline->frameDuration;
	return time;
}

static uint64_t readSample(const unsigned char *sample, uint32_t bytes, bool bigEndian)
{
	uint64_t value = 0;
	for (uint32_t i = 0; i < bytes; ++i)
		value = (value << 8) | sample[bigEndian ? i : bytes - 1 - i];
	return value;
}

static void writeSample(unsigned char *sample, uint32_t bytes, bool bigEndian, uint64_t value)
{
	for (uint32_t i = 0; i < bytes; ++i)
	{
		sample[bigEndian ? bytes - 1 - i : i] = (unsigned char)value;
		value >>= 8;
	}
}

static double normalizedSample(const DarlingAudioPCM *pcm, uint64_t bits)
{
	if (!pcm->floating)
	{
		int64_t scale = INT64_C(1) << (pcm->bits - 1);
		return ((int64_t)(bits ^ scale) - scale) / (double)scale;
	}
	if (pcm->bits == 32)
	{
		uint32_t word = (uint32_t)bits;
		float value;
		memcpy(&value, &word, sizeof(value));
		return value;
	}
	double value;
	memcpy(&value, &bits, sizeof(value));
	return value;
}

static uint64_t sampleBits(const DarlingAudioPCM *pcm, double value)
{
	if (!pcm->floating)
	{
		int64_t scale = INT64_C(1) << (pcm->bits - 1);
		return (uint64_t)(int64_t)fmin(round(value * scale), scale - 1);
	}
	if (pcm->bits == 32)
	{
		float small = (float)value;
		uint32_t word;
		memcpy(&word, &small, sizeof(word));
		return word;
	}
	uint64_t bits;
	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

void DarlingAudioGainAndLevels(const DarlingAudioPCM *pcm, void *buffer, uint32_t channel,
	uint32_t frames, float volume, bool enabled, float *average, float *peak)
{
	uint32_t bytes = pcm->bits / 8;
	unsigned char *sample = buffer;
	if (!pcm->planar)
		sample += channel * bytes;
	double sum = 0, maximum = 0;
	for (uint32_t frame = 0; frame < frames; ++frame, sample += pcm->bytesPerFrame)
	{
		uint64_t bits = readSample(sample, bytes, pcm->bigEndian);
		double value = normalizedSample(pcm, bits);
		if (!enabled || volume != 1 || !isfinite(value))
		{
			value = enabled && isfinite(value) ? fmin(1, fmax(-1, value * volume)) : 0;
			bits = sampleBits(pcm, value);
			writeSample(sample, bytes, pcm->bigEndian, bits);
			value = normalizedSample(pcm, bits & (UINT64_MAX >> (64 - pcm->bits)));
		}
		sum += value * value;
		maximum = fmax(maximum, fabs(value));
	}
	*average = frames ? (float)fmin(0, 10 * log10(fmax(1e-16, sum / frames))) : -160;
	*peak = (float)fmin(0, 20 * log10(fmax(1e-8, maximum)));
}
