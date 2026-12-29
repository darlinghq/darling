// CFLAGS: -late
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// /usr/lib/libate.dylib through its public API: os_object lifetime, ASTC compression and
// decompression of a synthetic image for several block sizes and texel formats, and the
// documented error codes. Threaded compression runs through libdispatch.

#include <AppleTextureEncoder.h>
#include <os/object.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/* private; its arguments are a guess */
extern long at_encoder_set_capabilities_mask(void *);

#define CHECK(x) do { if (!(x)) { failures++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

#define W 70
#define H 33

static void roundtrip(at_block_format_t format, uint32_t block, at_texel_format_t texel, at_flags_t flags)
{
	static uint8_t in[W * H * 4], out[W * H * 4];
	at_encoder_t encoder = at_encoder_create(texel, at_alpha_not_premultiplied, format,
		at_alpha_not_premultiplied, NULL);
	CHECK(encoder != NULL);
	if (!encoder)
		return;
	CHECK(at_encoder_get_block_format(encoder) == format);
	CHECK(at_encoder_get_texel_format(encoder) == texel);
	CHECK(at_encoder_get_block_size(encoder) == 16);
	CHECK(at_encoder_get_block_dimensions(encoder).x == block);
	/* QUIRK, as observed on macOS: every footprint but 4x4 counts as monolithic */
	CHECK(at_encoder_is_compression_monolithic(encoder, flags) == (block != 4));
	CHECK(!at_encoder_is_decompression_monolithic(encoder, flags));

	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			uint8_t *p = &in[(y * W + x) * 4];
			p[0] = x * 3;
			p[1] = y * 7;
			p[2] = 128;
			p[3] = 255 - x;
		}
	at_size_t size = {W, H, 1};
	at_size_t counts = at_encoder_get_block_counts(encoder, size);
	CHECK(counts.x == (W + block - 1) / block && counts.y == (H + block - 1) / block && counts.z == 1);

	void *blocks = NULL;
	CHECK(posix_memalign(&blocks, 16, (size_t) counts.x * counts.y * 16) == 0);
	at_block_buffer_t buffer = {blocks, counts.x * 16, 0};
	at_texel_region_t src = {in, size, W * 4, 0}, dst = {out, size, W * 4, 0};
	float mse = at_encoder_compress_texels(encoder, &src, &buffer, 1.0f / 4096, flags);
	CHECK(mse >= 0 && mse < 0.002f);
	CHECK(at_encoder_decompress_texels(encoder, &buffer, &dst, at_flags_default) == at_error_success);
	double sum = 0;
	for (int i = 0; i < W * H * 4; i++) {
		double d = (in[i] - out[i]) / 255.0;
		sum += d * d;
	}
	CHECK(sum / (W * H * 4) < 0.002);

	at_size_t position = {W - 1, H - 1, 0};
	CHECK(at_encoder_get_block_address(encoder, position, size, &buffer) ==
		(char *) blocks + ((counts.y - 1) * counts.x + counts.x - 1) * 16);

	free(blocks);
	os_release(encoder);
}

int main(void)
{
	CHECK(at_encoder_get_version() >> 16 == 3);
	CHECK(at_block_format_to_MTLPixelFormat(at_block_format_astc_4x4_ldr) == 204);
	CHECK(at_block_format_convert_to_MTLPixelFormat(at_block_format_astc_4x4_ldr,
		at_flags_srgb_linear_texels) == 186);
	CHECK(at_texel_format_to_MTLPixelFormat(at_texel_format_bgra8_unorm) == 80);
	CHECK(at_encoder_create(at_texel_format_invalid, at_alpha_opaque, at_block_format_astc_4x4_ldr,
		at_alpha_opaque, NULL) == NULL);
	CHECK(at_encoder_create(at_texel_format_rgba8_unorm, at_alpha_opaque, at_block_format_invalid,
		at_alpha_opaque, NULL) == NULL);

	/* QUIRKS, as observed on macOS */
	CHECK(at_block_format_convert_to_MTLPixelFormat(at_block_format_bc1, at_flags_srgb_linear_texels) == 0);
	at_encoder_t hdrEncoder = at_encoder_create(at_texel_format_rgba8_unorm, at_alpha_opaque,
		at_block_format_astc_4x4_hdr, at_alpha_opaque, NULL);
	CHECK(hdrEncoder != NULL);
	if (hdrEncoder)
		os_release(hdrEncoder);

	roundtrip(at_block_format_astc_4x4_ldr, 4, at_texel_format_rgba8_unorm, at_flags_default);
	roundtrip(at_block_format_astc_4x4_ldr, 4, at_texel_format_bgra8_unorm, at_flags_disable_multithreading);
	roundtrip(at_block_format_astc_8x8_ldr, 8, at_texel_format_rgba8_unorm, at_flags_default);

	at_encoder_t encoder = at_encoder_create(at_texel_format_rgba8_unorm, at_alpha_opaque,
		at_block_format_astc_4x4_ldr, at_alpha_opaque, NULL);
	CHECK(encoder != NULL);
	at_encoder_t again = os_retain(encoder);
	CHECK(again == encoder);
	os_release(again);
	uint8_t texels[64] = {0};
	uint8_t raw[32] __attribute__((aligned(16))) = {0};
	at_block_buffer_t buffer = {raw, 16, 0};
	at_texel_region_t region = {texels, {4, 4, 1}, 16, 0};
	CHECK(at_encoder_compress_texels(encoder, &region, &buffer, -1, at_flags_default) == at_error_invalid_parameter);
	CHECK(at_encoder_decompress_texels(encoder, &buffer, &region, at_flags_default) == at_error_invalid_source_data);
	region.validSize.x = 0;
	CHECK(at_encoder_decompress_texels(encoder, &buffer, &region, at_flags_default) == at_error_invalid_parameter);
	/* an encoder and a mask are both accepted, and neither is dereferenced */
	CHECK(at_encoder_set_capabilities_mask(encoder) == 0);
	CHECK(at_encoder_set_capabilities_mask((void *) ~0ul) == 0);
	os_release(encoder);

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
