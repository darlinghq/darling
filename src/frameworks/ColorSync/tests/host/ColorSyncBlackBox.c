// Copyright (C) 2027 Lubos Dolezel
#include "ColorSyncFixtures.h"
#include <stdio.h>

enum { WIDTH = 64, HEIGHT = 64, COUNT = WIDTH*HEIGHT };

static void save(const char* root, const char* stem, unsigned i, unsigned j, unsigned k,
	const uint8_t* bytes, size_t length)
{
	char path[4096];
	int n = snprintf(path, sizeof path, "%s/%s-%u-%u-%u", root, stem, i, j, k);
	assert(n > 0 && (size_t)n < sizeof path);
	FILE* f = fopen(path, "wb");
	assert(f);
	assert(fwrite(bytes, 1, length, f) == length);
	assert(!fclose(f));
}

int main(int argc, char** argv)
{
	assert(argc == 2);
	ColorSyncProfileRef p[PROFILE_COUNT];
	profiles(p);
	for (unsigned s = 0; s < PROFILE_COUNT; s++)
	{
		CFDataRef data = ColorSyncProfileCopyData(p[s], NULL);
		save(argv[1], "profile", s, 0, 0, CFDataGetBytePtr(data), CFDataGetLength(data));
		CFRelease(data);
		uint8_t input[COUNT*4], output[COUNT*4];
		uint32_t rng = 8161;
		for (unsigned i = 0; i < COUNT*channels[s]; i++)
		{
			rng = rng*1664525u+1013904223u;
			input[i] = rng >> 24;
		}
		save(argv[1], "input", s, 0, 0, input, COUNT*channels[s]);
		for (unsigned d = 0; d < PROFILE_COUNT; d++)
			for (unsigned intent = 0; intent < 4; intent++)
			{
				ColorSyncTransformRef transform = makeTransform(p[s], p[d], intent);
				assert(transform);
				assert(ColorSyncTransformConvert(transform, WIDTH, HEIGHT, output, kColorSync8BitInteger,
					0, WIDTH*channels[d], input, kColorSync8BitInteger, 0, WIDTH*channels[s], NULL));
				CFRelease(transform);
				save(argv[1], "output", s, d, intent, output, COUNT*channels[d]);
			}
	}
	for (unsigned i = 0; i < PROFILE_COUNT; i++)
		CFRelease(p[i]);
}
