// Copyright (C) 2027 Lubos Dolezel
#include "ColorSyncFixtures.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>

enum { WIDTH = 1024, ROWS = 256, LOOPS = 60 };

struct Job
{
	ColorSyncTransformRef transform;
	unsigned iterations, rows, dstChannels, dstAlpha;
	const uint8_t* src;
	uint8_t* dst;
};

static void* run(void* context)
{
	const struct Job* job = context;
	for (unsigned i = 0; i < job->iterations; i++)
		assert(ColorSyncTransformConvert(job->transform, WIDTH, job->rows,
			job->dst, kColorSync8BitInteger, job->dstAlpha, job->dstChannels*WIDTH,
			job->src, kColorSync8BitInteger, job->dstAlpha, 4*WIDTH, NULL));
	return NULL;
}

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec/1e9;
}

static void compareFast(ColorSyncTransformRef transform, const uint8_t* src, const uint8_t* fast,
	uint8_t* precise, unsigned destChannels, unsigned alpha)
{
	const void* key = kColorSyncConvertUseExtendedRange, *value = kCFBooleanTrue;
	CFDictionaryRef options = CFDictionaryCreate(NULL, &key, &value, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	assert(ColorSyncTransformConvert(transform, WIDTH, ROWS, precise, kColorSync8BitInteger,
		alpha, destChannels*WIDTH, src, kColorSync8BitInteger, alpha, 4*WIDTH, options));
	CFRelease(options);
	unsigned largest = 0;
	for (size_t i = 0; i < WIDTH*ROWS*destChannels; i++)
	{
		unsigned error = (unsigned)abs((int)fast[i] - precise[i]);
		if (error > largest)
			largest = error;
	}
	assert(largest <= 1);
	printf("Optimized %u-byte output versus general conversion: %u code maximum\n", destChannels, largest);
}

int main(void)
{
	ColorSyncProfileRef profilesToBench[PROFILE_COUNT];
	profiles(profilesToBench);
	uint8_t* src = malloc(WIDTH*ROWS*4), *dst = malloc(WIDTH*ROWS*4), *single = malloc(WIDTH*ROWS*4);
	assert(src && dst && single);
	uint32_t rng = 93;
	for (size_t i = 0; i < WIDTH*ROWS*4; i++)
	{
		rng = rng*1664525u + 1013904223u;
		src[i] = rng >> 24;
	}
	ColorSyncTransformRef t = makeTransform(profilesToBench[SRGB], profilesToBench[P3], 1);
	assert(t);
	struct Job job = { t, LOOPS, ROWS, 4, kColorSyncAlphaLast, src, single };
	double start = now();
	run(&job);
	double singleRate = ROWS*WIDTH*LOOPS/(now()-start)/1e6;
	printf("sRGB → Display P3 RGBA8, 1 thread: %.2f MP/s\n", singleRate);
	for (unsigned threads = 4; threads <= 8; threads *= 2)
	{
		pthread_t thread[8];
		struct Job jobs[8];
		start = now();
		for (unsigned i = 0; i < threads; i++)
		{
			size_t offset = 4*WIDTH*(ROWS/threads)*i;
			jobs[i] = (struct Job){ t, LOOPS, ROWS/threads, 4, kColorSyncAlphaLast, src+offset, dst+offset };
			assert(pthread_create(&thread[i], NULL, run, &jobs[i]) == 0);
		}
		for (unsigned i = 0; i < threads; i++)
			assert(pthread_join(thread[i], NULL) == 0);
		double elapsed = now()-start;
		assert(!memcmp(single, dst, 4*WIDTH*ROWS));
		printf("sRGB → Display P3 RGBA8, %u threads: %.2f MP/s; matches 1 thread\n",
			threads, ROWS*WIDTH*LOOPS/elapsed/1e6);
	}
	compareFast(t, src, single, dst, 4, kColorSyncAlphaLast);
	CFRelease(t);
	t = makeTransform(profilesToBench[CMYK], profilesToBench[SRGB], 1);
	assert(t);
	job = (struct Job){ t, LOOPS/3, ROWS, 3, 0, src, dst };
	start = now();
	run(&job);
	printf("CMYK lut16 → sRGB, 1 thread: %.2f MP/s\n", ROWS*WIDTH*(LOOPS/3)/(now()-start)/1e6);
	compareFast(t, src, dst, single, 3, 0);
	CFRelease(t);
	free(single);
	free(dst);
	free(src);
	for (unsigned i = 0; i < PROFILE_COUNT; i++)
		CFRelease(profilesToBench[i]);
	return 0;
}
