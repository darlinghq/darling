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

/* ASTC is compressed with Arm's astc-encoder and LDR ASTC is decompressed with
 * src/libtexturecodec. That decoder has no HDR modes, so the HDR block formats
 * are decompressed with astc-encoder. BCn is not implemented: no encoder can
 * be created for it. */

#include "ate_codec.h"

#include <astcenc.h>
#include <texturecodec/texturecodec.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <new>
#include <vector>

namespace ate {
namespace {

/* at_flags_srgb_linear_texels is for decompression only, at_flags_weight_channels_equally for compression only */
constexpr uint64_t kCompressFlags = 0x5f;
constexpr uint64_t kDecompressFlags = 0x3f;

enum class Depth { U8, U16, F16 };

struct TexelLayout {
	uint32_t channels; /* 1 luminance, 2 luminance and alpha, 4 colour and alpha */
	Depth depth;
	bool bgr;
};

bool texelLayout(at_texel_format_t format, TexelLayout *layout)
{
	switch (format) {
	case at_texel_format_l8_unorm: *layout = {1, Depth::U8, false}; return true;
	case at_texel_format_l16_unorm: *layout = {1, Depth::U16, false}; return true;
	case at_texel_format_la8_unorm: *layout = {2, Depth::U8, false}; return true;
	case at_texel_format_la16_unorm: *layout = {2, Depth::U16, false}; return true;
	case at_texel_format_rgba8_unorm: *layout = {4, Depth::U8, false}; return true;
	case at_texel_format_bgra8_unorm: *layout = {4, Depth::U8, true}; return true;
	case at_texel_format_rgba16_unorm: *layout = {4, Depth::U16, false}; return true;
	case at_texel_format_l16_float: *layout = {1, Depth::F16, false}; return true;
	case at_texel_format_la16_float: *layout = {2, Depth::F16, false}; return true;
	case at_texel_format_rgba16_float: *layout = {4, Depth::F16, false}; return true;
	default: return false;
	}
}

size_t bytesPerTexel(const TexelLayout &layout)
{
	return layout.channels * (layout.depth == Depth::U8 ? 1u : 2u);
}

/* The 14 2D footprints in the order of the LDR and of the HDR block formats */
const uint8_t kFootprints[14][2] = {
	{4, 4}, {5, 4}, {5, 5}, {6, 5}, {6, 6}, {8, 5}, {8, 6}, {8, 8},
	{10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10}, {12, 12}
};

bool astcFormat(at_block_format_t format, uint32_t *width, uint32_t *height, bool *hdr)
{
	unsigned long index;
	if (format >= at_block_format_astc_4x4_ldr && format <= at_block_format_astc_12x12_ldr) {
		index = format - at_block_format_astc_4x4_ldr;
		*hdr = false;
	} else if (format >= at_block_format_astc_4x4_hdr && format <= at_block_format_astc_12x12_hdr) {
		index = format - at_block_format_astc_4x4_hdr;
		*hdr = true;
	} else {
		return false;
	}
	*width = kFootprints[index][0];
	*height = kFootprints[index][1];
	return true;
}

float fail(at_flags_t flags, at_error_t error, const char *what)
{
	if (flags & at_flags_print_debug_info)
		fprintf(stderr, "libate: %s (error %ld)\n", what, (long) error);
	return (float) error;
}

/* IEEE 754 binary16 */
float halfToFloat(uint16_t h)
{
	uint32_t sign = (uint32_t) (h & 0x8000) << 16, exponent = (h >> 10) & 31, mantissa = h & 0x3ff, bits;
	float value;

	if (exponent == 0) {
		value = ldexpf((float) mantissa, -24);
		return sign ? -value : value;
	}
	bits = sign | (exponent == 31 ? 0x7f800000u : (exponent + 112) << 23) | mantissa << 13;
	memcpy(&value, &bits, 4);
	return value;
}

uint16_t floatToHalf(float value)
{
	uint32_t bits, sign, magnitude;

	memcpy(&bits, &value, 4);
	sign = (bits >> 16) & 0x8000;
	magnitude = bits & 0x7fffffff;
	if (magnitude > 0x7f800000)
		return (uint16_t) (sign | 0x7e00); /* NaN */
	if (magnitude >= 0x477ff000)
		return (uint16_t) (sign | 0x7c00); /* rounds to infinity */
	if (magnitude < 0x38800000) /* subnormal: units of 2^-24 */
		return (uint16_t) (sign | (uint32_t) lrintf(fabsf(value) * 16777216.0f));
	magnitude -= 112u << 23;
	/* round to nearest, ties to even */
	return (uint16_t) (sign | ((magnitude + 0xfff + ((magnitude >> 13) & 1)) >> 13));
}

/* A UNORM16 result of the ASTC decoder as the FP16 value the specification gives: c / 65536 with the low
 * bits cut off, and 1 for 0xFFFF.
 *
 * QUIRK: the results below 4, which FP16 can only hold as subnormals, come out as 0. Evidence: black-box
 * observation of libate on macOS 26.7.3 (x86_64), tier 2. Test: test_output_rounding in
 * tests/test_ate_codec.cpp. */
float truncatedUnorm16(uint16_t c)
{
	float value = c == 0xFFFF ? 1.0f : c / 65536.0f;
	uint32_t bits;

	if (c < 4)
		return 0;
	memcpy(&bits, &value, 4);
	bits &= ~0x1fffu;
	memcpy(&value, &bits, 4);
	return value;
}

/* NaN gives 0 */
float unit(float v)
{
	return v > 0 ? (v < 1 ? v : 1) : 0;
}

void readTexel(const uint8_t *p, const TexelLayout &layout, float out[4])
{
	float c[4];

	for (uint32_t i = 0; i < layout.channels; i++) {
		uint16_t v;
		switch (layout.depth) {
		case Depth::U8:
			c[i] = p[i] / 255.0f;
			break;
		case Depth::U16:
			memcpy(&v, p + 2 * i, 2);
			c[i] = v / 65535.0f;
			break;
		case Depth::F16:
			memcpy(&v, p + 2 * i, 2);
			c[i] = halfToFloat(v);
			break;
		}
	}
	if (layout.channels < 4) {
		out[0] = out[1] = out[2] = c[0];
		out[3] = layout.channels == 2 ? c[1] : 1.0f;
	} else {
		out[0] = c[layout.bgr ? 2 : 0];
		out[1] = c[1];
		out[2] = c[layout.bgr ? 0 : 2];
		out[3] = c[3];
	}
}

// QUIRK: a luminance output holds the Rec. 709 luminance of the decoded colour, not one of its channels. The
// header does not give the conversion. Evidence: black-box observation of libate on macOS 26.7.3 (x86_64) and
// 27.3 (arm64), tier 2. Test: test_luminance_outputs in tests/test_ate_codec.cpp.
float luminance(const float px[4])
{
	return 0.2126f * px[0] + 0.7152f * px[1] + 0.0722f * px[2];
}

void writeTexel(uint8_t *p, const TexelLayout &layout, const float in[4])
{
	float c[4];

	if (layout.channels < 4) {
		c[0] = luminance(in);
		c[1] = in[3];
	} else {
		c[0] = in[layout.bgr ? 2 : 0];
		c[1] = in[1];
		c[2] = in[layout.bgr ? 0 : 2];
		c[3] = in[3];
	}
	for (uint32_t i = 0; i < layout.channels; i++) {
		uint16_t v;
		switch (layout.depth) {
		case Depth::U8:
			p[i] = (uint8_t) lrintf(unit(c[i]) * 255.0f);
			break;
		case Depth::U16:
			v = (uint16_t) lrintf(unit(c[i]) * 65535.0f);
			memcpy(p + 2 * i, &v, 2);
			break;
		case Depth::F16:
			v = floatToHalf(c[i]);
			memcpy(p + 2 * i, &v, 2);
			break;
		}
	}
}

/* Converts one value from the alpha type `from` to the alpha type `to`. HDR
 * colour is not clamped. */
void convertAlpha(float px[4], at_alpha_t from, at_alpha_t to, const float background[3], bool hdr)
{
	float a = px[3];

	if (from == at_alpha_opaque) {
		px[3] = 1;
		return;
	}
	if (from == at_alpha_premultiplied && !hdr)
		for (int i = 0; i < 3; i++)
			px[i] = std::min(px[i], a);
	if (to == at_alpha_opaque) {
		for (int i = 0; i < 3; i++)
			px[i] = (from == at_alpha_premultiplied ? px[i] : px[i] * a) + background[i] * (1 - a);
		px[3] = 1;
	} else if (from == at_alpha_not_premultiplied && to == at_alpha_premultiplied) {
		for (int i = 0; i < 3; i++)
			px[i] *= a;
	} else if (from == at_alpha_premultiplied && to == at_alpha_not_premultiplied) {
		for (int i = 0; i < 3; i++) {
			px[i] = a > 0 ? px[i] / a : 0;
			if (!hdr)
				px[i] = unit(px[i]);
		}
	}
}

float srgbToLinear(float v)
{
	return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}

/* The strides of an image of `rows` rows and `slices` slices are used as given. The header states no rule
 * for the ones that are refused.
 *
 * QUIRK: which strides are refused. A texel rowBytes or sliceBytes of 0 is used as it is (every row or slice
 * then starts at the same address), except the sliceBytes of a destination; block rows are not required to be
 * multiples of 16 bytes when blocks are only read, and the block sliceBytes is not examined then. Evidence:
 * black-box observation of libate on macOS 26.7.3 (x86_64) and 27.3 (arm64), tier 2.
 * Test: test_strides in tests/test_ate_codec.cpp. */
bool texelStridesValid(size_t tightRow, size_t rows, size_t slices, size_t rowBytes, size_t sliceBytes,
	bool destination)
{
	size_t offset;

	if (rows > 1 && rowBytes && rowBytes < tightRow)
		return false;
	if (slices > 1 && (sliceBytes ? sliceBytes < rowBytes : destination))
		return false;
	return !__builtin_mul_overflow(rows - 1, rowBytes, &offset) &&
		!__builtin_mul_overflow(slices - 1, sliceBytes, &offset);
}

bool blockStridesValid(at_size_t counts, size_t rowBytes, size_t sliceBytes, bool destination)
{
	size_t slice, offset;

	if (counts.y > 1 && rowBytes < counts.x * kBlockBytes)
		return false;
	if (__builtin_mul_overflow((size_t) counts.y - 1, rowBytes, &slice) ||
	    __builtin_add_overflow(slice, counts.x * kBlockBytes, &slice) ||
	    __builtin_mul_overflow((size_t) counts.z - 1, sliceBytes, &offset))
		return false;
	if (!destination)
		return true;
	return !(rowBytes % kBlockBytes) && !(sliceBytes % kBlockBytes) && (counts.z == 1 || sliceBytes >= slice);
}

/* The common checks of the two directions; false leaves *why set */
bool checkRegions(const Codec &codec, const TexelLayout &layout, const at_block_buffer_t *blocks,
	const at_texel_region_t *texels, bool compressing, at_size_t *counts, const char **why)
{
	size_t total;

	if (!blocks || !texels || !blocks->blocks || !texels->texels) {
		*why = "NULL pointer";
		return false;
	}
	at_size_t size = texels->validSize;
	if (!size.x || !size.y || !size.z) {
		*why = "empty region";
		return false;
	}
	*counts = blockCounts(codec, size);
	/* A bound that keeps every size below from overflowing */
	if (__builtin_mul_overflow((size_t) size.x, (size_t) size.y, &total) ||
	    __builtin_mul_overflow(total, (size_t) size.z, &total) || total > SIZE_MAX / 64) {
		*why = "region too large";
		return false;
	}
	if (!texelStridesValid((size_t) size.x * bytesPerTexel(layout), size.y, size.z, texels->rowBytes,
	        texels->sliceBytes, !compressing)) {
		*why = "texel rowBytes or sliceBytes invalid";
		return false;
	}
	if (!blockStridesValid(*counts, blocks->rowBytes, blocks->sliceBytes, compressing)) {
		*why = "block rowBytes or sliceBytes invalid";
		return false;
	}
	return true;
}

uint8_t *texelRow(const at_texel_region_t *region, uint32_t y, uint32_t z, at_flags_t flags)
{
	if (flags & at_flags_flip_texel_region_vertically)
		y = region->validSize.y - 1 - y;
	return (uint8_t *) region->texels + (size_t) z * region->sliceBytes + (size_t) y * region->rowBytes;
}

uint8_t *blockRow(const at_block_buffer_t *buffer, uint32_t y, uint32_t z)
{
	return (uint8_t *) buffer->blocks + (size_t) z * buffer->sliceBytes + (size_t) y * buffer->rowBytes;
}

// QUIRK: a void-extent block is a constant colour whatever its reserved bits 10 and 11 and its extent
// coordinates hold, which the ASTC specification calls illegal for some values (DTC_COMPAT does the same in
// libtexturecodec). Evidence: black-box observation of libate on macOS 26.7.3 (x86_64), LDR and HDR block
// formats, tier 2. Test: test_void_extent in tests/test_ate_codec.cpp.
void canonicalizeVoidExtent(uint8_t *block)
{
	if (block[0] != 0xfc || !(block[1] & 1))
		return;
	block[1] |= 0xfc; /* bit 9, which says HDR, is kept */
	memset(block + 2, 0xff, 6);
}

struct CompressJob {
	astcenc_context *context;
	astcenc_image *image;
	const astcenc_swizzle *swizzle;
	uint8_t *out;
	size_t outSize;
	astcenc_error *errors;
};

void compressThread(void *context, size_t index)
{
	CompressJob *job = (CompressJob *) context;

	job->errors[index] = astcenc_compress_image(job->context, job->image, job->swizzle, job->out,
		job->outSize, (unsigned int) index);
}

float compressSlices(const Codec &codec, const TexelLayout &layout, const at_texel_region_t *src,
	const at_block_buffer_t *dest, at_size_t counts, float errorThreshold, at_flags_t flags,
	const Threads &threads)
{
	at_size_t size = src->validSize;
	bool weigh = !(flags & at_flags_weight_channels_equally) && layout.channels == 4;
	astcenc_config config;
	float quality;

	/* The documented range of thresholds is 2^-10 (fast) to 2^-15 (best) */
	if (errorThreshold >= 1.0f / 1024)
		quality = ASTCENC_PRE_FAST;
	else if (errorThreshold >= 1.0f / 8192)
		quality = ASTCENC_PRE_MEDIUM;
	else
		quality = ASTCENC_PRE_THOROUGH;
	if (astcenc_config_init(ASTCENC_PRF_LDR, codec.blockWidth, codec.blockHeight, 1, quality, 0, &config)
	    != ASTCENC_SUCCESS)
		return fail(flags, at_error_operation_unsupported, "the encoder rejected the configuration");
	/* The threshold as the PSNR at which the search of a block ends */
	config.tune_db_limit = errorThreshold > 0 ? std::min(999.0f, std::max(0.0f, -10 * log10f(errorThreshold)))
	                                          : 999.0f;
	if (weigh) {
		/* Rec. 709 luminance weights, scaled to the mean of 1 */
		config.cw_r_weight = 3 * 0.2126f;
		config.cw_g_weight = 3 * 0.7152f;
		config.cw_b_weight = 3 * 0.0722f;
	}

	size_t blocks = (size_t) counts.x * counts.y;
	size_t threadCount = (flags & at_flags_disable_multithreading) ? 1
		: std::max<size_t>(1, std::min(threads.count, blocks));
	astcenc_context *context = nullptr;
	if (astcenc_context_alloc(&config, (unsigned int) threadCount, &context, nullptr) != ASTCENC_SUCCESS)
		return fail(flags, at_error_operation_unsupported, "the encoder context could not be allocated");

	const astcenc_swizzle swizzle = {ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B, ASTCENC_SWZ_A};
	std::vector<float> texels;
	std::vector<uint8_t> output;
	std::vector<astcenc_error> errors(threadCount);
	std::vector<uint16_t> decoded((size_t) codec.blockWidth * codec.blockHeight * 4);
	double squares = 0;
	float result = 0;

	try {
		texels.resize((size_t) size.x * size.y * 4);
		output.resize(blocks * kBlockBytes);
	} catch (const std::bad_alloc &) {
		astcenc_context_free(context);
		return fail(flags, at_error_operation_unsupported, "out of memory");
	}

	for (uint32_t z = 0; z < size.z; z++) {
		for (uint32_t y = 0; y < size.y; y++) {
			const uint8_t *row = texelRow(src, y, z, flags);
			for (uint32_t x = 0; x < size.x; x++) {
				float *px = &texels[((size_t) y * size.x + x) * 4];
				readTexel(row + x * bytesPerTexel(layout), layout, px);
				for (int i = 0; i < 4; i++)
					px[i] = unit(px[i]);
				convertAlpha(px, codec.texelAlpha, codec.blockAlpha, codec.background, false);
				for (int i = 0; i < 4; i++)
					px[i] = unit(px[i]);
			}
		}

		void *slice = texels.data();
		astcenc_image image = {size.x, size.y, 1, ASTCENC_TYPE_F32, &slice};
		CompressJob job = {context, &image, &swizzle, output.data(), output.size(), errors.data()};
		if (z)
			astcenc_compress_reset(context);
		if (threadCount == 1)
			compressThread(&job, 0);
		else
			threads.apply(threadCount, &job, compressThread);
		for (astcenc_error error : errors) {
			if (error != ASTCENC_SUCCESS) {
				result = fail(flags, at_error_operation_unsupported, astcenc_get_error_string(error));
				goto out;
			}
		}

		for (uint32_t by = 0; by < counts.y; by++)
			memcpy(blockRow(dest, by, z), &output[(size_t) by * counts.x * kBlockBytes],
				counts.x * kBlockBytes);

		if (flags & at_flags_skip_error_calculation)
			continue;
		for (size_t b = 0; b < blocks; b++) {
			uint32_t x0 = (uint32_t) (b % counts.x) * codec.blockWidth;
			uint32_t y0 = (uint32_t) (b / counts.x) * codec.blockHeight;
			dtc_astc_decode_block16(&output[b * kBlockBytes], codec.blockWidth, codec.blockHeight, 0,
				decoded.data(), nullptr);
			for (uint32_t y = y0; y < std::min(size.y, y0 + codec.blockHeight); y++)
				for (uint32_t x = x0; x < std::min(size.x, x0 + codec.blockWidth); x++)
					for (int i = 0; i < 4; i++) {
						float d = decoded[((size_t) (y - y0) * codec.blockWidth + x - x0) * 4 + i]
							/ 65535.0f - texels[((size_t) y * size.x + x) * 4 + i];
						squares += (double) d * d;
					}
		}
	}
	if (!(flags & at_flags_skip_error_calculation))
		result = (float) (squares / ((double) size.x * size.y * size.z * 4));
out:
	astcenc_context_free(context);
	return result;
}

/* Decodes single HDR blocks to FP16 with astc-encoder; its context is made on first use */
struct HdrBlockDecoder {
	uint32_t width, height;
	astcenc_context *context = nullptr;

	HdrBlockDecoder(uint32_t w, uint32_t h) : width(w), height(h) {}
	~HdrBlockDecoder()
	{
		if (context)
			astcenc_context_free(context);
	}

	bool decode(const uint8_t *block, uint16_t *out)
	{
		const astcenc_swizzle swizzle = {ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B, ASTCENC_SWZ_A};
		void *slice = out;
		astcenc_image image = {width, height, 1, ASTCENC_TYPE_F16, &slice};

		if (!context) {
			astcenc_config config;
			if (astcenc_config_init(ASTCENC_PRF_HDR, width, height, 1, ASTCENC_PRE_FASTEST,
			        ASTCENC_FLG_DECOMPRESS_ONLY, &config) != ASTCENC_SUCCESS ||
			    astcenc_context_alloc(&config, 1, &context, nullptr) != ASTCENC_SUCCESS)
				return false;
		}
		uint8_t copy[kBlockBytes];
		memcpy(copy, block, kBlockBytes);
		canonicalizeVoidExtent(copy);
		astcenc_error status = astcenc_decompress_image(context, copy, kBlockBytes, &image, &swizzle, 0);
		astcenc_decompress_reset(context);
		return status == ASTCENC_SUCCESS;
	}
};

} // namespace

bool init(Codec *codec, at_texel_format_t texelType, at_alpha_t texelAlpha,
	at_block_format_t blockType, at_alpha_t blockAlpha, const float *background)
{
	TexelLayout layout;

	// QUIRK: any alpha type is taken for a texel format without alpha (the header asks for at_alpha_opaque), and
	// an HDR block format gives an encoder with any texel format; using it with integer texels fails later.
	// Evidence: black-box observation of libate on macOS 26.7.3 (x86_64) and 27.3 (arm64), tier 2.
	// Test: test_creation in tests/test_ate_codec.cpp.
	if (!texelLayout(texelType, &layout) || texelAlpha >= at_alpha_count || blockAlpha >= at_alpha_count)
		return false;
	if (!astcFormat(blockType, &codec->blockWidth, &codec->blockHeight, &codec->hdr))
		return false;
	codec->texelFormat = texelType;
	codec->texelAlpha = texelAlpha;
	codec->blockFormat = blockType;
	codec->blockAlpha = blockAlpha;
	uint32_t colors = layout.channels == 4 ? 3 : 1;
	for (uint32_t i = 0; i < 3; i++)
		codec->background[i] = background ? background[i < colors ? i : 0] : 0;
	return true;
}

at_size_t blockCounts(const Codec &codec, at_size_t imageSize)
{
	auto count = [](uint32_t texels, uint32_t block) { return texels / block + (texels % block != 0); };

	return {count(imageSize.x, codec.blockWidth), count(imageSize.y, codec.blockHeight), imageSize.z};
}

void *blockAddress(const Codec &codec, at_size_t position, at_size_t imageSize, const at_block_buffer_t *info)
{
	if (!info || !info->blocks || position.x >= imageSize.x || position.y >= imageSize.y ||
	    position.z >= imageSize.z)
		return nullptr;
	return blockRow(info, position.y / codec.blockHeight, position.z) +
		(size_t) (position.x / codec.blockWidth) * kBlockBytes;
}

float compress(const Codec &codec, const at_texel_region_t *src, const at_block_buffer_t *dest,
	float errorThreshold, at_flags_t flags, const Threads &threads)
{
	TexelLayout layout;
	at_size_t counts;
	const char *why;
	bool check = !(flags & at_flags_skip_parameter_checking);

	/* The order of these checks, which decides the error of a call with several faults, is that observed on macOS */
	if (check && (flags & ~kCompressFlags))
		return fail(flags, at_error_invalid_flag, "unknown or decode-only flag");
	if (flags & at_flags_srgb_linear_texels)
		return fail(flags, at_error_invalid_flag, "at_flags_srgb_linear_texels is for decompression");
	if (check && !(errorThreshold >= 0))
		return fail(flags, at_error_invalid_parameter, "negative error threshold");
	texelLayout(codec.texelFormat, &layout);
	if (!checkRegions(codec, layout, dest, src, true, &counts, &why))
		return fail(flags, at_error_invalid_parameter, why);
	if ((uintptr_t) dest->blocks % kBlockBytes)
		return fail(flags, at_error_invalid_parameter, "blocks are not 16-byte aligned");
	/* The documented encoders are ASTC 4x4 and 8x8 LDR; the other footprints are decode only */
	if (codec.blockFormat != at_block_format_astc_4x4_ldr && codec.blockFormat != at_block_format_astc_8x8_ldr)
		return fail(flags, at_error_operation_unsupported, "no compressor for this block format");
	/* Unknown flags are refused here even without parameter checking */
	if (flags & ~kCompressFlags)
		return fail(flags, at_error_invalid_flag, "unknown or decode-only flag");

	try {
		return compressSlices(codec, layout, src, dest, counts, errorThreshold, flags, threads);
	} catch (const std::bad_alloc &) {
		return fail(flags, at_error_operation_unsupported, "out of memory");
	}
}

at_error_t decompress(const Codec &codec, const at_block_buffer_t *src, const at_texel_region_t *dest,
	at_flags_t flags)
{
	TexelLayout layout;
	at_size_t counts;
	const char *why;
	bool linearize = flags & at_flags_srgb_linear_texels;

	auto error = [flags](at_error_t code, const char *what) {
		fail(flags, code, what);
		return code;
	};
	bool check = !(flags & at_flags_skip_parameter_checking);

	if (check && (flags & ~kDecompressFlags))
		return error(at_error_invalid_flag, "unknown or encode-only flag");
	texelLayout(codec.texelFormat, &layout);
	if (check && codec.hdr && layout.depth != Depth::F16)
		return error(at_error_invalid_parameter, "an HDR block format without a floating-point texel format");
	if (linearize && codec.hdr)
		return error(at_error_invalid_parameter, "at_flags_srgb_linear_texels with an HDR block format");
	if (!checkRegions(codec, layout, src, dest, false, &counts, &why))
		return error(at_error_invalid_parameter, why);

	at_size_t size = dest->validSize;
	size_t texelsPerBlock = (size_t) codec.blockWidth * codec.blockHeight;
	bool badData = false, hdrData = false;
	std::vector<uint16_t> ldr;
	std::vector<uint8_t> tight;
	std::vector<uint16_t> hdr;
	astcenc_context *context = nullptr;

	try {
		ldr.resize(texelsPerBlock * 4);
		if (codec.hdr) {
			tight.resize((size_t) counts.x * counts.y * kBlockBytes);
			hdr.resize((size_t) size.x * size.y * 4);
		}
	} catch (const std::bad_alloc &) {
		return error(at_error_operation_unsupported, "out of memory");
	}
	if (codec.hdr) {
		astcenc_config config;
		if (astcenc_config_init(ASTCENC_PRF_HDR, codec.blockWidth, codec.blockHeight, 1,
		        ASTCENC_PRE_FASTEST, ASTCENC_FLG_DECOMPRESS_ONLY, &config) != ASTCENC_SUCCESS ||
		    astcenc_context_alloc(&config, 1, &context, nullptr) != ASTCENC_SUCCESS)
			return error(at_error_operation_unsupported, "the decoder context could not be allocated");
	}

	for (uint32_t z = 0; z < size.z; z++) {
		if (codec.hdr) {
			const astcenc_swizzle swizzle = {ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B, ASTCENC_SWZ_A};
			void *slice = hdr.data();
			astcenc_image image = {size.x, size.y, 1, ASTCENC_TYPE_F16, &slice};

			for (uint32_t by = 0; by < counts.y; by++)
				memcpy(&tight[(size_t) by * counts.x * kBlockBytes], blockRow(src, by, z),
					counts.x * kBlockBytes);
			for (size_t b = 0; b < (size_t) counts.x * counts.y; b++)
				canonicalizeVoidExtent(&tight[b * kBlockBytes]);
			for (size_t b = 0; b < (size_t) counts.x * counts.y; b++) {
				astcenc_block_info info;
				if (astcenc_get_block_info(context, &tight[b * kBlockBytes], &info) != ASTCENC_SUCCESS ||
				    info.is_error_block)
					badData = true;
			}
			astcenc_error status = astcenc_decompress_image(context, tight.data(), tight.size(), &image,
				&swizzle, 0);
			astcenc_decompress_reset(context);
			if (status != ASTCENC_SUCCESS) {
				astcenc_context_free(context);
				return error(at_error_invalid_source_data, astcenc_get_error_string(status));
			}
			for (uint32_t y = 0; y < size.y; y++) {
				uint8_t *row = texelRow(dest, y, z, flags);
				for (uint32_t x = 0; x < size.x; x++) {
					float px[4];
					for (int i = 0; i < 4; i++)
						px[i] = halfToFloat(hdr[((size_t) y * size.x + x) * 4 + i]);
					convertAlpha(px, codec.blockAlpha, codec.texelAlpha, codec.background, true);
					writeTexel(row + x * bytesPerTexel(layout), layout, px);
				}
			}
			continue;
		}

		for (uint32_t by = 0; by < counts.y; by++) {
			for (uint32_t bx = 0; bx < counts.x; bx++) {
				uint32_t x0 = bx * codec.blockWidth, y0 = by * codec.blockHeight;
				int blockFlags = 0;

				dtc_astc_decode_block16(blockRow(src, by, z) + (size_t) bx * kBlockBytes,
					codec.blockWidth, codec.blockHeight, (linearize ? DTC_SRGB : 0) | DTC_COMPAT, ldr.data(), &blockFlags);
				badData |= blockFlags == DTC_BLOCK_ERROR;
				hdrData |= blockFlags == DTC_BLOCK_HDR;
				for (uint32_t y = y0; y < std::min(size.y, y0 + codec.blockHeight); y++) {
					uint8_t *row = texelRow(dest, y, z, flags);
					for (uint32_t x = x0; x < std::min(size.x, x0 + codec.blockWidth); x++) {
						const uint16_t *c = &ldr[((size_t) (y - y0) * codec.blockWidth + x - x0) * 4];
						float px[4];

						uint16_t v[4] = {c[0], c[1], c[2], c[3]};

						// QUIRK: a luminance output is made from the 16-bit results of the decoder, in integers.
						// Evidence: black-box observation of libate on macOS 26.7.3 (x86_64), 2000 random
						// colours, tier 2. Test: test_luminance_outputs in tests/test_ate_codec.cpp.
						if (layout.channels < 4 && !linearize && codec.blockAlpha != at_alpha_premultiplied)
							v[0] = v[1] = v[2] = (uint16_t) ((13933u * c[0] + 46871u * c[1] + 4732u * c[2]
								+ 32768u) >> 16);
						// QUIRK: an 8-bit output is the 16-bit result of the decoder rounded to 8 bits, not its top 8
						// bits (with the sRGB conversion the top 8 bits are used, as the ASTC specification says).
						// Evidence: black-box observation of libate on macOS 26.7.3 (x86_64) and 27.3 (arm64),
						// tier 2. Test: test_output_rounding in tests/test_ate_codec.cpp.
						for (int i = 0; i < 4; i++) {
							if (linearize)
								px[i] = (v[i] >> 8) / 255.0f;
							else if (layout.depth == Depth::F16)
								px[i] = truncatedUnorm16(v[i]);
							else
								px[i] = v[i] / 65535.0f;
						}
						if (linearize)
							for (int i = 0; i < 3; i++)
								px[i] = srgbToLinear(px[i]);
						convertAlpha(px, codec.blockAlpha, codec.texelAlpha, codec.background, false);
						writeTexel(row + x * bytesPerTexel(layout), layout, px);
					}
				}
			}
		}
	}
	if (context)
		astcenc_context_free(context);
	if (hdrData)
		return error(at_error_hdr_block_format_required, "HDR data in an LDR block format");
	if (badData)
		return error(at_error_invalid_source_data, "illegal block");
	return at_error_success;
}

uint32_t texelMetalFormat(at_texel_format_t format)
{
	switch (format) {
	case at_texel_format_l8_unorm: return 10;     /* R8Unorm */
	case at_texel_format_l16_unorm: return 20;    /* R16Unorm */
	case at_texel_format_l16_float: return 25;    /* R16Float */
	case at_texel_format_rgba8_unorm: return 70;  /* RGBA8Unorm */
	case at_texel_format_bgra8_unorm: return 80;  /* BGRA8Unorm */
	case at_texel_format_rgba16_unorm: return 110;/* RGBA16Unorm */
	case at_texel_format_rgba16_float: return 115;/* RGBA16Float */
	default: return 0;
	}
}

uint32_t blockMetalFormat(at_block_format_t format, bool srgb)
{
	/* ASTC: MTLPixelFormat skips one value after the fifth footprint */
	if (format >= at_block_format_astc_4x4_ldr && format <= at_block_format_astc_12x12_hdr &&
	    format != at_block_format_astc_12x12_ldr + 1 && format != at_block_format_astc_12x12_ldr + 2) {
		uint32_t width, height;
		bool hdr;
		astcFormat(format, &width, &height, &hdr);
		uint32_t index = (uint32_t) (format - (hdr ? at_block_format_astc_4x4_hdr : at_block_format_astc_4x4_ldr));
		if (srgb && hdr)
			return 0;
		uint32_t first = hdr ? 222 : (srgb ? 186 : 204);
		return first + index + (index >= 5);
	}
	// QUIRK: with at_flags_srgb_linear_texels only the LDR ASTC formats have a Metal counterpart; the BC1, BC2,
	// BC3 and BC7 formats give 0 as well. Evidence: black-box observation of libate on macOS 26.7.3 (x86_64) and
	// 27.3 (arm64), tier 2. Test: test_metal_formats in tests/test_ate_codec.cpp.
	if (srgb)
		return 0;
	switch (format) {
	case at_block_format_bc1: return 130;
	case at_block_format_bc2: return 132;
	case at_block_format_bc3: return 134;
	case at_block_format_bc4: return 140;
	case at_block_format_bc4s: return 141;
	case at_block_format_bc5: return 142;
	case at_block_format_bc5s: return 143;
	case at_block_format_bc6: return 150;
	case at_block_format_bc6u: return 151;
	case at_block_format_bc7: return 152;
	default: return 0;
	}
}

at_block_features_t blockFeatures(at_block_format_t type, at_block_buffer_t *src, at_size_t validSize,
	size_t size, size_t *outSize)
{
	at_block_features_t features;
	uint32_t width = 4, height = 4, log2Bytes = 4;
	bool hdr = false, astc;

	features.bits = 0;
	if (outSize)
		*outSize = 0;
	astc = astcFormat(type, &width, &height, &hdr);
	if (!astc && !(type >= at_block_format_bc1 && type <= at_block_format_bc7))
		return features;
	if (type == at_block_format_bc1 || type == at_block_format_bc4 || type == at_block_format_bc4s)
		log2Bytes = 3;

	features.log2BlockBytes = log2Bytes;
	features.blockWidth = width;
	features.blockHeight = height;
	features.isHDR = hdr || type == at_block_format_bc6 || type == at_block_format_bc6u;
	if (type == at_block_format_bc4 || type == at_block_format_bc4s)
		features.numColorChannels = 1;
	else if (type == at_block_format_bc5 || type == at_block_format_bc5s)
		features.numColorChannels = 2;
	else
		features.numColorChannels = 3;
	features.hasAlpha = astc || type == at_block_format_bc1 || type == at_block_format_bc2 ||
		type == at_block_format_bc3 || type == at_block_format_bc7;
	if (!src || !validSize.x || !validSize.y || !validSize.z)
		return features;

	/* What the image needs */
	size_t blockBytes = (size_t) 1 << log2Bytes;
	size_t columns = validSize.x / width + (validSize.x % width != 0);
	size_t rows = validSize.y / height + (validSize.y % height != 0);
	size_t needed, part;
	if (!src->rowBytes && __builtin_mul_overflow(columns, blockBytes, &src->rowBytes))
		return features;
	if (!src->sliceBytes && __builtin_mul_overflow(rows, src->rowBytes, &src->sliceBytes))
		return features;
	if (__builtin_mul_overflow((size_t) validSize.z - 1, src->sliceBytes, &needed) ||
	    __builtin_mul_overflow(rows - 1, src->rowBytes, &part) || __builtin_add_overflow(needed, part, &needed) ||
	    __builtin_mul_overflow(columns, blockBytes, &part) || __builtin_add_overflow(needed, part, &needed))
		return features;
	if (outSize)
		*outSize = needed;
	/* The blocks of the BCn formats are not examined: the guess above stands */
	if (!astc || !src->blocks)
		return features;

	bool color = false, alpha = false, hdrBlocks = false;
	HdrBlockDecoder hdrDecoder(width, height);
	std::vector<uint16_t> texels;
	try {
		texels.resize((size_t) width * height * 4);
	} catch (const std::bad_alloc &) {
		return features;
	}
	size_t available = std::min(size, needed);
	for (uint32_t z = 0; z < validSize.z; z++) {
		for (size_t y = 0; y < rows; y++) {
			for (size_t x = 0; x < columns; x++) {
				size_t at = z * src->sliceBytes + y * src->rowBytes + x * blockBytes;
				int blockFlags = 0;
				if (at > available || available - at < blockBytes)
					continue;
				dtc_astc_decode_block16((const uint8_t *) src->blocks + at, width, height, DTC_COMPAT,
					texels.data(), &blockFlags);
				hdrBlocks |= blockFlags == DTC_BLOCK_HDR;
				uint16_t one = 0xFFFF;
				if (blockFlags == DTC_BLOCK_HDR) {
					/* The values are FP16 then. A block that cannot be examined counts as using everything. */
					one = 0x3c00;
					if (!hdrDecoder.decode((const uint8_t *) src->blocks + at, texels.data())) {
						color = alpha = true;
						continue;
					}
				}
				for (size_t i = 0; i < texels.size(); i += 4) {
					color |= texels[i] != texels[i + 1] || texels[i] != texels[i + 2];
					alpha |= texels[i + 3] != one;
				}
			}
		}
	}
	features.isHDR = hdrBlocks;
	features.numColorChannels = color ? 3 : 1;
	features.hasAlpha = alpha;
	return features;
}

} // namespace ate
