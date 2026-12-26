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

/* The public API: an at_encoder_t is an Objective-C object, so os_retain,
 * os_release and ARC work on it. It never changes after its creation. */

#include <AppleTextureEncoder.h>

#import <objc/NSObject.h>
#include <dispatch/dispatch.h>
#include <string.h>
#include <unistd.h>

#include "ate_codec.h"

#if __has_feature(objc_arc)
#error libate manages its objects by hand
#endif

@interface DarlingATEncoder : NSObject <OS_at_encoder>
{
@public
	ate::Codec _codec;
}
@end

@implementation DarlingATEncoder

- (id)copy
{
	return [self retain];
}

- (id)copyWithZone:(struct _NSZone *)zone
{
	return [self retain];
}

- (BOOL)isEqual:(id)object
{
	if (object == self)
		return YES;
	if (![object isKindOfClass:[DarlingATEncoder class]])
		return NO;
	const ate::Codec &other = ((DarlingATEncoder *) object)->_codec;
	return other.texelFormat == _codec.texelFormat && other.texelAlpha == _codec.texelAlpha &&
		other.blockFormat == _codec.blockFormat && other.blockAlpha == _codec.blockAlpha &&
		!memcmp(other.background, _codec.background, sizeof(_codec.background));
}

- (NSUInteger)hash
{
	return _codec.texelFormat | _codec.blockFormat << 8 | (NSUInteger) _codec.texelAlpha << 16 |
		(NSUInteger) _codec.blockAlpha << 18;
}

@end

static const ate::Codec &codecOf(const at_encoder_t encoder)
{
	return ((DarlingATEncoder *) encoder)->_codec;
}

static void applyOnGlobalQueue(size_t count, void *context, void (*fn)(void *, size_t))
{
	dispatch_apply_f(count, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), context, fn);
}

uint32_t at_texel_format_to_MTLPixelFormat(at_texel_format_t texelFormat)
{
	return ate::texelMetalFormat(texelFormat);
}

uint32_t at_block_format_to_MTLPixelFormat(at_block_format_t blockFormat)
{
	return ate::blockMetalFormat(blockFormat, false);
}

uint32_t at_block_format_convert_to_MTLPixelFormat(at_block_format_t blockFormat, at_flags_t flags)
{
	return ate::blockMetalFormat(blockFormat, flags & at_flags_srgb_linear_texels);
}

at_block_features_t at_block_get_features(at_block_format_t blockType, at_block_buffer_t *src,
	at_size_t validSize, size_t size, size_t *outSize, at_flags_t flags)
{
	return ate::blockFeatures(blockType, src, validSize, size, outSize);
}

at_encoder_t at_encoder_create(at_texel_format_t texelType, at_alpha_t texelAlphaType,
	at_block_format_t blockType, at_alpha_t blockAlphaType, const float *backgroundColor)
{
	ate::Codec codec;

	if (!ate::init(&codec, texelType, texelAlphaType, blockType, blockAlphaType, backgroundColor))
		return nil;
	DarlingATEncoder *encoder = [[DarlingATEncoder alloc] init];
	if (encoder)
		encoder->_codec = codec;
	return encoder;
}

float at_encoder_compress_texels(const at_encoder_t encoder, const at_texel_region_t *src,
	const at_block_buffer_t *dest, float errorThreshold, at_flags_t flags)
{
	if (!encoder)
		return at_error_invalid_parameter;
	long processors = sysconf(_SC_NPROCESSORS_ONLN);
	ate::Threads threads = {processors > 0 ? (size_t) processors : 1, applyOnGlobalQueue};
	return ate::compress(codecOf(encoder), src, dest, errorThreshold, flags, threads);
}

at_error_t at_encoder_decompress_texels(const at_encoder_t encoder, const at_block_buffer_t *src,
	const at_texel_region_t *dest, at_flags_t flags)
{
	if (!encoder)
		return at_error_invalid_parameter;
	return ate::decompress(codecOf(encoder), src, dest, flags);
}

at_size_t at_encoder_get_block_counts(at_encoder_t encoder, at_size_t imageSize)
{
	if (!encoder)
		return (at_size_t) {0, 0, 0};
	return ate::blockCounts(codecOf(encoder), imageSize);
}

at_size_t at_encoder_get_block_dimensions(const at_encoder_t encoder)
{
	if (!encoder)
		return (at_size_t) {0, 0, 0};
	return (at_size_t) {codecOf(encoder).blockWidth, codecOf(encoder).blockHeight, 1};
}

size_t at_encoder_get_block_size(const at_encoder_t encoder)
{
	return encoder ? ate::kBlockBytes : 0;
}

at_texel_format_t at_encoder_get_texel_format(const at_encoder_t encoder)
{
	return encoder ? codecOf(encoder).texelFormat : at_texel_format_invalid;
}

at_block_format_t at_encoder_get_block_format(const at_encoder_t encoder)
{
	return encoder ? codecOf(encoder).blockFormat : at_block_format_invalid;
}

at_alpha_t at_encoder_get_texel_alpha(const at_encoder_t encoder)
{
	return encoder ? codecOf(encoder).texelAlpha : at_alpha_not_premultiplied;
}

at_alpha_t at_encoder_get_block_alpha(const at_encoder_t encoder)
{
	return encoder ? codecOf(encoder).blockAlpha : at_alpha_not_premultiplied;
}

// QUIRK: compression counts as monolithic for every footprint but 4x4, although ASTC blocks are independent
// of each other. Evidence: black-box observation of libate on macOS 26.7.3 (x86_64) and 27.3 (arm64), tier 2.
// Test: tests/src/ate_roundtrip.c.
bool at_encoder_is_compression_monolithic(const at_encoder_t encoder, at_flags_t flags)
{
	return encoder && (codecOf(encoder).blockWidth != 4 || codecOf(encoder).blockHeight != 4);
}

bool at_encoder_is_decompression_monolithic(const at_encoder_t encoder, at_flags_t flags)
{
	return false;
}

void *at_encoder_get_block_address(const at_encoder_t encoder, at_size_t texelPosition,
	at_size_t imageSize, const at_block_buffer_t *blockInfo)
{
	if (!encoder)
		return nullptr;
	return ate::blockAddress(codecOf(encoder), texelPosition, imageSize, blockInfo);
}

// Private, so not in the header. GUESS: a hint about which processor features to use. Nothing here depends on it, and
// the arguments, which are unknown (an encoder and a mask, or only a mask), are not touched.
extern "C" long at_encoder_set_capabilities_mask(void *)
{
	return 0;
}

uint32_t at_encoder_get_version(void)
{
	return ate::kVersion;
}
