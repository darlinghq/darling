/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "pipe_audio_info.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

uint32_t darling_pw_channels_from_position(const char* position)
{
	uint32_t count = 0;
	int inToken = 0;

	if (!position)
		return 0;
	for (const unsigned char* p = (const unsigned char*) position; *p; ++p)
	{
		if (isalnum(*p) || *p == '_')
		{
			if (!inToken)
				++count;
			inToken = 1;
		}
		else
			inToken = 0;
	}
	return count;
}

uint32_t darling_pw_audio_channels(const char* channels, const char* position)
{
	uint32_t count = 0;

	if (channels && *channels)
	{
		char* end = NULL;
		unsigned long value = strtoul(channels, &end, 10);
		if (end != channels && value > 0 && value <= 32)
			count = (uint32_t) value;
	}
	if (!count)
		count = darling_pw_channels_from_position(position);
	return count ? count : 2;
}

uint32_t darling_pw_audio_rate(const char* rate)
{
	if (rate && *rate)
	{
		char* end = NULL;
		unsigned long value = strtoul(rate, &end, 10);
		if (end != rate && value >= 8000 && value <= 384000)
			return (uint32_t) value;
	}
	return 48000;
}

void darling_pw_default_name(const char* value, char* out, size_t size)
{
	const char* p;
	const char* end;
	size_t length;

	if (!out || !size)
		return;
	out[0] = 0;
	if (!value)
		return;

	p = strstr(value, "\"name\"");
	if (!p)
		return;
	p = strchr(p + 6, ':');
	if (!p)
		return;
	p = strchr(p, '"');
	if (!p)
		return;
	++p;
	end = strchr(p, '"');
	if (!end)
		return;
	length = (size_t) (end - p);
	if (length >= size)
		length = size - 1;
	memcpy(out, p, length);
	out[length] = 0;
}
