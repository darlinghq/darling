/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

/* The work behind the libate API, free of Objective-C and libdispatch so that
 * it can be tested on the build machine. */

#ifndef ATE_CODEC_H
#define ATE_CODEC_H

#include <AppleTextureEncoder.h>

namespace ate {

constexpr uint32_t kVersion = 3u << 16 | 0u << 8 | 9u;
constexpr size_t kBlockBytes = 16; /* every ASTC block */

struct Codec {
	at_texel_format_t texelFormat;
	at_alpha_t texelAlpha;
	at_block_format_t blockFormat;
	at_alpha_t blockAlpha;
	float background[3];
	uint32_t blockWidth, blockHeight;
	bool hdr;
};

/* How work is spread over threads: run fn(context, i) for i in [0, count), in
 * any order and possibly concurrently (the shape of dispatch_apply_f) */
struct Threads {
	size_t count;
	void (*apply)(size_t count, void *context, void (*fn)(void *context, size_t index));
};

/* False when the combination is not supported */
bool init(Codec *codec, at_texel_format_t texelType, at_alpha_t texelAlpha,
	at_block_format_t blockType, at_alpha_t blockAlpha, const float *background);

float compress(const Codec &codec, const at_texel_region_t *src, const at_block_buffer_t *dest,
	float errorThreshold, at_flags_t flags, const Threads &threads);
at_error_t decompress(const Codec &codec, const at_block_buffer_t *src, const at_texel_region_t *dest,
	at_flags_t flags);

at_size_t blockCounts(const Codec &codec, at_size_t imageSize);
void *blockAddress(const Codec &codec, at_size_t position, at_size_t imageSize,
	const at_block_buffer_t *info);

uint32_t texelMetalFormat(at_texel_format_t format);
uint32_t blockMetalFormat(at_block_format_t format, bool srgb);
at_block_features_t blockFeatures(at_block_format_t type, at_block_buffer_t *src, at_size_t validSize,
	size_t size, size_t *outSize);

} // namespace ate

#endif
