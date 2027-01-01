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

/* The interface of /usr/lib/libate.dylib, a CPU texture block encoder and
 * decoder. Names, types and values are those of the public API; the text of
 * this header is Darling's own. */

#ifndef _AppleTextureEncoder_h_
#define _AppleTextureEncoder_h_ 1

#include <os/object.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <Availability.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How colour and alpha values relate, for the texels and for the blocks */
typedef enum at_alpha : uint32_t {
	at_alpha_not_premultiplied = 0,
	at_alpha_opaque = 1, /* there is no alpha; it is taken to be 1 */
	at_alpha_premultiplied = 2,
	at_alpha_count
} at_alpha_t;

/* The layout of an uncompressed texel. l is luminance, one channel. */
typedef enum at_texel_format : unsigned long {
	at_texel_format_invalid = 0,
	at_texel_format_l8_unorm,
	at_texel_format_l16_unorm,
	at_texel_format_la8_unorm,
	at_texel_format_la16_unorm,
	at_texel_format_rgba8_unorm,
	at_texel_format_bgra8_unorm,
	at_texel_format_rgba16_unorm,
	at_texel_format_l16_float,
	at_texel_format_la16_float,
	at_texel_format_rgba16_float,
	at_texel_format_count
} at_texel_format_t;

/* The layout of a compressed block */
typedef enum at_block_format : unsigned long {
	at_block_format_invalid = 0,
	at_block_format_astc_4x4_ldr,
	at_block_format_astc_5x4_ldr,
	at_block_format_astc_5x5_ldr,
	at_block_format_astc_6x5_ldr,
	at_block_format_astc_6x6_ldr,
	at_block_format_astc_8x5_ldr,
	at_block_format_astc_8x6_ldr,
	at_block_format_astc_8x8_ldr,
	at_block_format_astc_10x5_ldr,
	at_block_format_astc_10x6_ldr,
	at_block_format_astc_10x8_ldr,
	at_block_format_astc_10x10_ldr,
	at_block_format_astc_12x10_ldr,
	at_block_format_astc_12x12_ldr,

	at_block_format_astc_4x4_hdr = 17,
	at_block_format_astc_5x4_hdr,
	at_block_format_astc_5x5_hdr,
	at_block_format_astc_6x5_hdr,
	at_block_format_astc_6x6_hdr,
	at_block_format_astc_8x5_hdr,
	at_block_format_astc_8x6_hdr,
	at_block_format_astc_8x8_hdr,
	at_block_format_astc_10x5_hdr,
	at_block_format_astc_10x6_hdr,
	at_block_format_astc_10x8_hdr,
	at_block_format_astc_10x10_hdr,
	at_block_format_astc_12x10_hdr,
	at_block_format_astc_12x12_hdr,

	at_block_format_bc1 = 33,
	at_block_format_bc2,
	at_block_format_bc3,
	at_block_format_bc4,
	at_block_format_bc4s,
	at_block_format_bc5,
	at_block_format_bc5s,
	at_block_format_bc6,
	at_block_format_bc6u,
	at_block_format_bc7,
	at_block_format_count
} at_block_format_t;

typedef enum at_flags : uint64_t {
	at_flags_default = 0,
	at_flags_skip_parameter_checking = 1u << 0,
	at_flags_print_debug_info = 1u << 1,       /* describe failures on stderr */
	at_flags_disable_multithreading = 1u << 2, /* work on the calling thread only */
	at_flags_skip_error_calculation = 1u << 3, /* compression returns 0 on success */
	at_flags_flip_texel_region_vertically = 1u << 4,
	at_flags_srgb_linear_texels = 1u << 5,     /* decode only: texels are written linear */
	at_flags_weight_channels_equally = 1u << 6 /* encode only: no luminance weighting */
} at_flags_t;

/* Failures are negative */
typedef enum at_error : long {
	at_error_success = 0,
	at_error_invalid_parameter = -1,
	at_error_operation_unsupported = -2,
	at_error_invalid_source_data = -3,
	at_error_invalid_flag = -4,
	at_error_hdr_block_format_required = -5
} at_error_t;

typedef struct at_size_t {
	uint32_t x;
	uint32_t y;
	uint32_t z;
} at_size_t;

typedef struct at_texel_region_t {
	void * _Nonnull texels; /* the top left texel of the region */
	at_size_t validSize;     /* in texels; need not be a multiple of the block size */
	size_t rowBytes;
	size_t sliceBytes;
} at_texel_region_t;

typedef struct at_block_buffer_t {
	void * _Nonnull blocks; /* 16-byte aligned for encoding */
	size_t rowBytes;         /* from one row of blocks to the next; multiple of the block size */
	size_t sliceBytes;       /* from one slice to the next; multiple of the block size */
} at_block_buffer_t;

typedef union at_block_features_t {
	uint64_t bits;
	struct {
		uint64_t numColorChannels : 5; /* most colour channels needed, alpha not counted */
		uint64_t log2BlockBytes : 5;
		uint64_t blockWidth : 12;
		uint64_t blockHeight : 12;
		uint64_t isHDR : 1;
		uint64_t hasAlpha : 1;
		uint64_t _reserved : 28;
	};
} at_block_features_t;

#if OS_OBJECT_USE_OBJC
OS_OBJECT_DECL(at_encoder);
#else
typedef struct at_encoder *at_encoder_t;
#endif

/* MTLPixelFormat values as numbers; 0 (invalid) where Metal has no counterpart */
uint32_t at_texel_format_to_MTLPixelFormat(at_texel_format_t texelFormat)
	__API_AVAILABLE(macos(10.12));
uint32_t at_block_format_to_MTLPixelFormat(at_block_format_t blockFormat)
	__API_AVAILABLE(macos(10.12));
uint32_t at_block_format_convert_to_MTLPixelFormat(at_block_format_t blockFormat, at_flags_t flags)
	__API_AVAILABLE(macos(10.15.4));

/* Reports which texel features are needed to hold the content of the blocks.
 * With src NULL the answer is a safe guess from the block format alone. A zero
 * rowBytes or sliceBytes in src is filled in. size bounds how much is read and
 * *outSize receives how much the image needs. */
at_block_features_t at_block_get_features(at_block_format_t blockType,
	at_block_buffer_t * _Nullable src, at_size_t validSize, size_t size,
	size_t * _Nullable outSize, at_flags_t flags) __API_AVAILABLE(macos(10.15.4));

/* Returns a retained encoder (release it with os_release), or NULL when the
 * combination is not supported. backgroundColor, used when texels are made
 * opaque, has one value per colour channel of the texel format, red first. */
at_encoder_t _Nullable OS_OBJECT_RETURNS_RETAINED at_encoder_create(at_texel_format_t texelType,
	at_alpha_t texelAlphaType, at_block_format_t blockType, at_alpha_t blockAlphaType,
	const float * _Nullable backgroundColor) __API_AVAILABLE(macos(10.12));

/* Returns the mean square error per normalized texel, or a negative at_error_t.
 * errorThreshold is the error below which no better encoding is searched for. */
float at_encoder_compress_texels(const at_encoder_t _Nonnull encoder,
	const at_texel_region_t * _Nonnull src, const at_block_buffer_t * _Nonnull dest,
	float errorThreshold, at_flags_t flags) __API_AVAILABLE(macos(10.12));

at_error_t at_encoder_decompress_texels(const at_encoder_t _Nonnull encoder,
	const at_block_buffer_t * _Nonnull src, const at_texel_region_t * _Nonnull dest,
	at_flags_t flags) __API_AVAILABLE(macos(10.12));

at_size_t at_encoder_get_block_counts(at_encoder_t _Nonnull encoder, at_size_t imageSize)
	__API_AVAILABLE(macos(10.12));
at_size_t at_encoder_get_block_dimensions(const at_encoder_t _Nonnull encoder)
	__API_AVAILABLE(macos(10.12));
size_t at_encoder_get_block_size(const at_encoder_t _Nonnull encoder)
	__API_AVAILABLE(macos(10.12));
at_texel_format_t at_encoder_get_texel_format(const at_encoder_t _Nonnull encoder)
	__API_AVAILABLE(macos(10.12));
at_block_format_t at_encoder_get_block_format(const at_encoder_t _Nonnull encoder)
	__API_AVAILABLE(macos(10.12));
at_alpha_t at_encoder_get_texel_alpha(const at_encoder_t _Nonnull encoder)
	__API_AVAILABLE(macos(10.12));
at_alpha_t at_encoder_get_block_alpha(const at_encoder_t _Nonnull encoder)
	__API_AVAILABLE(macos(10.12));
bool at_encoder_is_compression_monolithic(const at_encoder_t _Nonnull encoder, at_flags_t flags)
	__API_AVAILABLE(macos(10.12));
bool at_encoder_is_decompression_monolithic(const at_encoder_t _Nonnull encoder, at_flags_t flags)
	__API_AVAILABLE(macos(10.12));

/* The block that holds a texel of an image of the given size, or NULL */
void * _Nullable at_encoder_get_block_address(const at_encoder_t _Nonnull encoder,
	at_size_t texelPosition, at_size_t imageSize, const at_block_buffer_t * _Nonnull blockInfo)
	__API_AVAILABLE(macos(10.12));

/* The library version as major << 16 | minor << 8 | bugfix */
uint32_t at_encoder_get_version(void) __API_AVAILABLE(macos(10.12));

#ifdef __cplusplus
}
#endif

#endif /* _AppleTextureEncoder_h_ */
