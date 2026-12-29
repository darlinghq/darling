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

/* Host tests of the libate codec against the contract in the public header.
 * All images are synthetic. */

#include <ate_codec.h>
#include <astcenc.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <thread>
#include <vector>

static int checks, failures;

#define CHECK(x) do { checks++; if (!(x)) { failures++; \
	printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #x); } } while (0)

static void applyThreads(size_t count, void *context, void (*fn)(void *, size_t))
{
	std::vector<std::thread> threads;
	for (size_t i = 0; i < count; i++)
		threads.emplace_back(fn, context, i);
	for (auto &t : threads)
		t.join();
}

static const ate::Threads kThreads = {4, applyThreads};

struct alignas(16) Block {
	uint8_t b[16];
};

/* A smooth gradient with alpha */
static std::vector<uint8_t> gradient(uint32_t w, uint32_t h)
{
	std::vector<uint8_t> image((size_t) w * h * 4);
	for (uint32_t y = 0; y < h; y++)
		for (uint32_t x = 0; x < w; x++) {
			uint8_t *p = &image[((size_t) y * w + x) * 4];
			p[0] = (uint8_t) (x * 255 / (w > 1 ? w - 1 : 1));
			p[1] = (uint8_t) (y * 255 / (h > 1 ? h - 1 : 1));
			p[2] = (uint8_t) ((x + y) * 127 / (w + h));
			p[3] = (uint8_t) (255 - x * 100 / w);
		}
	return image;
}

static double mse(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b)
{
	double sum = 0;
	for (size_t i = 0; i < a.size(); i++) {
		double d = (a[i] - b[i]) / 255.0;
		sum += d * d;
	}
	return sum / a.size();
}

static at_texel_region_t region(void *texels, uint32_t w, uint32_t h, size_t bpp)
{
	return {texels, {w, h, 1}, w * bpp, 0};
}

static ate::Codec codec(at_texel_format_t t, at_block_format_t b,
	at_alpha_t ta = at_alpha_not_premultiplied, at_alpha_t ba = at_alpha_not_premultiplied)
{
	ate::Codec c;
	bool ok = ate::init(&c, t, ta, b, ba, nullptr);
	CHECK(ok);
	return c;
}

static void test_creation()
{
	ate::Codec c;
	CHECK(ate::init(&c, at_texel_format_rgba8_unorm, at_alpha_opaque, at_block_format_astc_4x4_ldr, at_alpha_opaque, nullptr));
	CHECK(!ate::init(&c, at_texel_format_invalid, at_alpha_opaque, at_block_format_astc_4x4_ldr, at_alpha_opaque, nullptr));
	CHECK(!ate::init(&c, at_texel_format_count, at_alpha_opaque, at_block_format_astc_4x4_ldr, at_alpha_opaque, nullptr));
	CHECK(!ate::init(&c, at_texel_format_rgba8_unorm, at_alpha_count, at_block_format_astc_4x4_ldr, at_alpha_opaque, nullptr));
	CHECK(!ate::init(&c, at_texel_format_rgba8_unorm, at_alpha_opaque, at_block_format_invalid, at_alpha_opaque, nullptr));
	CHECK(!ate::init(&c, at_texel_format_rgba8_unorm, at_alpha_opaque, (at_block_format_t) 16, at_alpha_opaque, nullptr));
	CHECK(!ate::init(&c, at_texel_format_rgba8_unorm, at_alpha_opaque, at_block_format_bc7, at_alpha_opaque, nullptr));
	/* QUIRK: accepted on macOS, see init() */
	CHECK(ate::init(&c, at_texel_format_l8_unorm, at_alpha_not_premultiplied, at_block_format_astc_4x4_ldr, at_alpha_opaque, nullptr));
	CHECK(ate::init(&c, at_texel_format_rgba8_unorm, at_alpha_opaque, at_block_format_astc_4x4_hdr, at_alpha_opaque, nullptr));
	CHECK(ate::init(&c, at_texel_format_rgba16_float, at_alpha_opaque, at_block_format_astc_12x12_hdr, at_alpha_opaque, nullptr));
}

static void testCounts()
{
	ate::Codec c = codec(at_texel_format_rgba8_unorm, at_block_format_astc_10x5_ldr);
	at_size_t n = ate::blockCounts(c, {101, 11, 3});
	CHECK(n.x == 11 && n.y == 3 && n.z == 3);
	n = ate::blockCounts(c, {1, 1, 1});
	CHECK(n.x == 1 && n.y == 1 && n.z == 1);
	n = ate::blockCounts(c, {0xffffffffu, 5, 1});
	CHECK(n.x == 429496730u && n.y == 1);

	std::vector<Block> blocks(11 * 3 * 2);
	at_block_buffer_t info = {blocks.data(), 11 * 16, 11 * 3 * 16};
	CHECK(ate::blockAddress(c, {0, 0, 0}, {101, 11, 2}, &info) == blocks.data());
	CHECK(ate::blockAddress(c, {19, 9, 1}, {101, 11, 2}, &info) == &blocks[33 + 11 + 1]);
	CHECK(ate::blockAddress(c, {101, 0, 0}, {101, 11, 2}, &info) == nullptr);
	CHECK(ate::blockAddress(c, {0, 0, 2}, {101, 11, 2}, &info) == nullptr);
}

static void test_metal_formats()
{
	CHECK(ate::texelMetalFormat(at_texel_format_rgba8_unorm) == 70);
	CHECK(ate::texelMetalFormat(at_texel_format_la8_unorm) == 0);
	CHECK(ate::blockMetalFormat(at_block_format_astc_4x4_ldr, false) == 204);
	CHECK(ate::blockMetalFormat(at_block_format_astc_6x6_ldr, false) == 208);
	CHECK(ate::blockMetalFormat(at_block_format_astc_8x5_ldr, false) == 210);
	CHECK(ate::blockMetalFormat(at_block_format_astc_12x12_ldr, false) == 218);
	CHECK(ate::blockMetalFormat(at_block_format_astc_4x4_ldr, true) == 186);
	CHECK(ate::blockMetalFormat(at_block_format_astc_12x12_ldr, true) == 200);
	CHECK(ate::blockMetalFormat(at_block_format_astc_4x4_hdr, false) == 222);
	CHECK(ate::blockMetalFormat(at_block_format_astc_12x12_hdr, false) == 236);
	/* QUIRK: nothing but the LDR ASTC formats converts with sRGB */
	CHECK(ate::blockMetalFormat(at_block_format_astc_12x12_hdr, true) == 0);
	CHECK(ate::blockMetalFormat(at_block_format_bc1, true) == 0);
	CHECK(ate::blockMetalFormat(at_block_format_bc1, false) == 130);
	CHECK(ate::blockMetalFormat((at_block_format_t) 15, false) == 0);
	CHECK(ate::blockMetalFormat((at_block_format_t) 16, false) == 0);
	CHECK(ate::blockMetalFormat(at_block_format_bc7, true) == 0);
	CHECK(ate::blockMetalFormat(at_block_format_invalid, false) == 0);
}

static void testRoundTrip(at_block_format_t format, uint32_t bw, uint32_t bh, uint32_t w, uint32_t h,
	at_flags_t flags, double bound)
{
	ate::Codec c = codec(at_texel_format_rgba8_unorm, format);
	std::vector<uint8_t> in = gradient(w, h), out(in.size());
	at_size_t n = ate::blockCounts(c, {w, h, 1});
	CHECK(n.x == (w + bw - 1) / bw && n.y == (h + bh - 1) / bh);
	std::vector<Block> blocks((size_t) n.x * n.y);
	at_block_buffer_t buffer = {blocks.data(), n.x * 16, 0};
	at_texel_region_t src = region(in.data(), w, h, 4), dst = region(out.data(), w, h, 4);

	float error = ate::compress(c, &src, &buffer, 1.0f / 4096, flags, kThreads);
	CHECK(error >= 0 && error < bound);
	CHECK(ate::decompress(c, &buffer, &dst, at_flags_default) == at_error_success);
	double measured = mse(in, out);
	CHECK(measured < bound);
	/* the returned error describes these blocks */
	CHECK(fabs(measured - error) < 0.0002);
}

static void testFormatsRoundTrip()
{
	const uint32_t w = 17, h = 9;
	struct {
		at_texel_format_t format;
		size_t bpp;
		at_alpha_t alpha;
	} cases[] = {
		{at_texel_format_l8_unorm, 1, at_alpha_opaque}, {at_texel_format_l16_unorm, 2, at_alpha_opaque},
		{at_texel_format_la8_unorm, 2, at_alpha_not_premultiplied},
		{at_texel_format_la16_unorm, 4, at_alpha_not_premultiplied},
		{at_texel_format_bgra8_unorm, 4, at_alpha_not_premultiplied},
		{at_texel_format_rgba16_unorm, 8, at_alpha_not_premultiplied},
		{at_texel_format_l16_float, 2, at_alpha_opaque},
		{at_texel_format_la16_float, 4, at_alpha_not_premultiplied},
		{at_texel_format_rgba16_float, 8, at_alpha_not_premultiplied},
	};
	for (auto &k : cases) {
		ate::Codec c = codec(k.format, at_block_format_astc_4x4_ldr, k.alpha, k.alpha);
		/* one flat colour: every format must reproduce it closely */
		std::vector<uint8_t> in(w * h * k.bpp);
		bool isFloat = k.format >= at_texel_format_l16_float;
		bool wide = k.bpp > (k.format == at_texel_format_la8_unorm ? 2u : k.format == at_texel_format_bgra8_unorm ? 4u : 1u);
		for (size_t i = 0; i < in.size(); i++)
			in[i] = 0x40;
		if (isFloat || wide)
			for (size_t i = 0; i + 1 < in.size(); i += 2) {
				uint16_t v = isFloat ? 0x3800 /* 0.5 */ : 0x8000;
				memcpy(&in[i], &v, 2);
			}
		std::vector<uint8_t> out(in.size(), 0);
		at_size_t n = ate::blockCounts(c, {w, h, 1});
		std::vector<Block> blocks((size_t) n.x * n.y);
		at_block_buffer_t buffer = {blocks.data(), n.x * 16, 0};
		at_texel_region_t src = region(in.data(), w, h, k.bpp), dst = region(out.data(), w, h, k.bpp);
		CHECK(ate::compress(c, &src, &buffer, 0, at_flags_default, kThreads) >= 0);
		CHECK(ate::decompress(c, &buffer, &dst, at_flags_default) == at_error_success);
		if (isFloat) {
			uint16_t v;
			memcpy(&v, out.data(), 2);
			CHECK(v >= 0x37fc && v <= 0x3804);
		} else if (wide) {
			uint16_t v;
			memcpy(&v, out.data(), 2);
			CHECK(abs((int) v - 0x8000) < 260);
		} else {
			CHECK(abs(out[0] - 0x40) <= 1);
		}
	}
}

static void testAlphaAndOrientation()
{
	/* half transparent red, made opaque over a blue background */
	uint8_t in[16 * 4], out[16 * 4];
	for (int i = 0; i < 16; i++) {
		in[4 * i + 0] = 255;
		in[4 * i + 1] = 0;
		in[4 * i + 2] = 0;
		in[4 * i + 3] = 128;
	}
	const float blue[3] = {0, 0, 1};
	ate::Codec c;
	CHECK(ate::init(&c, at_texel_format_rgba8_unorm, at_alpha_not_premultiplied, at_block_format_astc_4x4_ldr,
		at_alpha_opaque, blue));
	Block block;
	at_block_buffer_t buffer = {&block, 16, 0};
	at_texel_region_t src = region(in, 4, 4, 4), dst = region(out, 4, 4, 4);
	CHECK(ate::compress(c, &src, &buffer, 0, at_flags_default, kThreads) >= 0);
	CHECK(ate::decompress(c, &buffer, &dst, at_flags_default) == at_error_success);
	CHECK(abs(out[0] - 128) <= 2 && out[1] <= 1 && abs(out[2] - 127) <= 2 && out[3] == 255);

	/* premultiplied blocks from straight texels, and back */
	c = codec(at_texel_format_rgba8_unorm, at_block_format_astc_4x4_ldr, at_alpha_not_premultiplied,
		at_alpha_premultiplied);
	CHECK(ate::compress(c, &src, &buffer, 0, at_flags_default, kThreads) >= 0);
	ate::Codec raw = codec(at_texel_format_rgba8_unorm, at_block_format_astc_4x4_ldr);
	CHECK(ate::decompress(raw, &buffer, &dst, at_flags_default) == at_error_success);
	CHECK(abs(out[0] - 128) <= 2 && abs(out[3] - 128) <= 2);
	CHECK(ate::decompress(c, &buffer, &dst, at_flags_default) == at_error_success);
	CHECK(out[0] >= 252 && abs(out[3] - 128) <= 2);

	/* flip: the last texel row is the first block row */
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 4; x++) {
			uint8_t *p = &in[(y * 4 + x) * 4];
			p[0] = p[1] = p[2] = y < 2 ? 0 : 255;
			p[3] = 255;
		}
	c = codec(at_texel_format_rgba8_unorm, at_block_format_astc_4x4_ldr);
	CHECK(ate::compress(c, &src, &buffer, 0, at_flags_flip_texel_region_vertically, kThreads) >= 0);
	CHECK(ate::decompress(c, &buffer, &dst, at_flags_default) == at_error_success);
	CHECK(out[0] > 250 && out[15 * 4] < 5);
	CHECK(ate::decompress(c, &buffer, &dst, at_flags_flip_texel_region_vertically) == at_error_success);
	CHECK(out[0] < 5 && out[15 * 4] > 250);

	/* sRGB to linear on decode: 128 is about 0.2158 */
	memset(in, 128, sizeof(in));
	for (int i = 0; i < 16; i++)
		in[4 * i + 3] = 255;
	CHECK(ate::compress(c, &src, &buffer, 0, at_flags_default, kThreads) >= 0);
	CHECK(ate::decompress(c, &buffer, &dst, at_flags_srgb_linear_texels) == at_error_success);
	CHECK(abs(out[0] - 55) <= 1 && out[3] == 255);
}

static void testErrors()
{
	ate::Codec c = codec(at_texel_format_rgba8_unorm, at_block_format_astc_4x4_ldr);
	std::vector<uint8_t> in = gradient(8, 8);
	std::vector<Block> blocks(5);
	at_block_buffer_t buffer = {blocks.data(), 32, 0};
	at_texel_region_t src = region(in.data(), 8, 8, 4);
	auto compress = [&](const at_texel_region_t *s, const at_block_buffer_t *b, float threshold, at_flags_t f) {
		return ate::compress(c, s, b, threshold, f, kThreads);
	};

	CHECK(compress(&src, &buffer, 0, at_flags_default) >= 0);
	CHECK(compress(nullptr, &buffer, 0, at_flags_default) == at_error_invalid_parameter);
	CHECK(compress(&src, nullptr, 0, at_flags_default) == at_error_invalid_parameter);
	CHECK(compress(&src, &buffer, -1, at_flags_default) == at_error_invalid_parameter);
	CHECK(compress(&src, &buffer, NAN, at_flags_default) == at_error_invalid_parameter);
	CHECK(compress(&src, &buffer, 0, (at_flags_t) (1u << 20)) == at_error_invalid_flag);
	CHECK(compress(&src, &buffer, 0, at_flags_srgb_linear_texels) == at_error_invalid_flag);
	CHECK(compress(&src, &buffer, 0, at_flags_skip_error_calculation) == 0);
	at_texel_region_t bad = src;
	bad.texels = nullptr;
	CHECK(compress(&bad, &buffer, 0, at_flags_default) == at_error_invalid_parameter);
	bad = src;
	bad.validSize.x = 0;
	CHECK(compress(&bad, &buffer, 0, at_flags_default) == at_error_invalid_parameter);
	bad = src;
	bad.rowBytes = 31;
	CHECK(compress(&bad, &buffer, 0, at_flags_default) == at_error_invalid_parameter);
	bad = src;
	bad.validSize = {0xffffffffu, 0xffffffffu, 2};
	CHECK(compress(&bad, &buffer, 0, at_flags_default) == at_error_invalid_parameter);
	at_block_buffer_t badBuffer = {(uint8_t *) blocks.data() + 8, 32, 0};
	CHECK(compress(&src, &badBuffer, 0, at_flags_default) == at_error_invalid_parameter);
	badBuffer = {blocks.data(), 16, 0};
	CHECK(compress(&src, &badBuffer, 0, at_flags_default) == at_error_invalid_parameter);
	badBuffer = {blocks.data(), 40, 0};
	CHECK(compress(&src, &badBuffer, 0, at_flags_default) == at_error_invalid_parameter);

	/* decode only footprints */
	ate::Codec c55 = codec(at_texel_format_rgba8_unorm, at_block_format_astc_5x5_ldr);
	CHECK(ate::compress(c55, &src, &buffer, 0, at_flags_default, kThreads) == at_error_operation_unsupported);

	std::vector<uint8_t> out(in.size());
	at_texel_region_t dst = region(out.data(), 8, 8, 4);
	CHECK(ate::decompress(c, nullptr, &dst, at_flags_default) == at_error_invalid_parameter);
	CHECK(ate::decompress(c, &buffer, nullptr, at_flags_default) == at_error_invalid_parameter);
	CHECK(ate::decompress(c, &buffer, &dst, (at_flags_t) (1u << 30)) == at_error_invalid_flag);
	/* illegal blocks give magenta and an error */
	memset(blocks.data(), 0, blocks.size() * 16);
	CHECK(ate::decompress(c, &buffer, &dst, at_flags_default) == at_error_invalid_source_data);
	CHECK(out[0] == 255 && out[1] == 0 && out[2] == 255 && out[3] == 255);
}

/* Slices, padded strides and a region that is not a multiple of the block */
static void testSlicesAndStrides()
{
	ate::Codec c = codec(at_texel_format_rgba8_unorm, at_block_format_astc_8x8_ldr);
	const uint32_t w = 11, h = 9;
	const size_t row = w * 4 + 12, slice = row * h + 20;
	std::vector<uint8_t> in(slice * 2, 0x33), out(slice * 2, 0x77);
	std::vector<Block> blocks(4 * 3 * 2);
	at_block_buffer_t buffer = {blocks.data(), 4 * 16, 3 * 4 * 16};
	at_texel_region_t src = {in.data(), {w, h, 2}, row, slice}, dst = {out.data(), {w, h, 2}, row, slice};

	memset(blocks.data(), 0xAA, blocks.size() * 16);
	CHECK(ate::compress(c, &src, &buffer, 0, at_flags_default, kThreads) >= 0);
	CHECK(blocks[2].b[0] == 0xAA && blocks[3].b[0] == 0xAA); /* padding of the block rows is kept */
	CHECK(ate::decompress(c, &buffer, &dst, at_flags_default) == at_error_success);
	CHECK(abs(out[slice + (h - 1) * row + (w - 1) * 4] - 0x33) <= 1);
	CHECK(out[w * 4] == 0x77 && out[slice - 1] == 0x77); /* outside the region nothing is written */
}

/* HDR blocks, made with astc-encoder's HDR profile */
static void testHdr()
{
	astcenc_config config;
	astcenc_context *context;
	CHECK(astcenc_config_init(ASTCENC_PRF_HDR, 4, 4, 1, ASTCENC_PRE_MEDIUM, 0, &config) == ASTCENC_SUCCESS);
	CHECK(astcenc_context_alloc(&config, 1, &context, nullptr) == ASTCENC_SUCCESS);
	float texels[16 * 4];
	for (int i = 0; i < 16; i++) {
		texels[4 * i] = 4;
		texels[4 * i + 1] = 2;
		texels[4 * i + 2] = 8;
		texels[4 * i + 3] = 1;
	}
	void *slice = texels;
	astcenc_image image = {4, 4, 1, ASTCENC_TYPE_F32, &slice};
	astcenc_swizzle swizzle = {ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B, ASTCENC_SWZ_A};
	Block block;
	CHECK(astcenc_compress_image(context, &image, &swizzle, block.b, 16, 0) == ASTCENC_SUCCESS);
	astcenc_context_free(context);

	at_block_buffer_t buffer = {&block, 16, 0};
	uint16_t out[16 * 4];
	at_texel_region_t dst = region(out, 4, 4, 8);
	ate::Codec hdr = codec(at_texel_format_rgba16_float, at_block_format_astc_4x4_hdr);
	CHECK(ate::decompress(hdr, &buffer, &dst, at_flags_default) == at_error_success);
	CHECK(out[0] == 0x4400 && out[1] == 0x4000 && out[2] == 0x4800 && out[3] == 0x3c00);
	CHECK(ate::decompress(hdr, &buffer, &dst, at_flags_srgb_linear_texels) == at_error_invalid_parameter);
	/* integer texels: refused, unless the parameter checking is skipped */
	uint8_t narrow[16 * 4] = {0};
	at_texel_region_t small = region(narrow, 4, 4, 4);
	ate::Codec unorm = codec(at_texel_format_rgba8_unorm, at_block_format_astc_4x4_hdr);
	CHECK(ate::decompress(unorm, &buffer, &small, at_flags_default) == at_error_invalid_parameter);
	CHECK(ate::decompress(unorm, &buffer, &small, at_flags_skip_parameter_checking) == at_error_success);
	CHECK(narrow[0] == 255 && narrow[3] == 255);

	ate::Codec ldr = codec(at_texel_format_rgba16_float, at_block_format_astc_4x4_ldr);
	CHECK(ate::decompress(ldr, &buffer, &dst, at_flags_default) == at_error_hdr_block_format_required);

	size_t needed = 0;
	at_block_features_t f = ate::blockFeatures(at_block_format_astc_4x4_ldr, &buffer, {4, 4, 1}, 16, &needed);
	CHECK(f.isHDR && needed == 16 && f.numColorChannels == 3 && !f.hasAlpha);
}

static void testFeatures()
{
	at_block_features_t f = ate::blockFeatures(at_block_format_astc_6x5_ldr, nullptr, {12, 10, 1}, 0, nullptr);
	CHECK(f.log2BlockBytes == 4 && f.blockWidth == 6 && f.blockHeight == 5);
	CHECK(f.numColorChannels == 3 && f.hasAlpha && !f.isHDR && !f._reserved);
	f = ate::blockFeatures(at_block_format_bc4, nullptr, {4, 4, 1}, 0, nullptr);
	CHECK(f.log2BlockBytes == 3 && f.numColorChannels == 1 && !f.hasAlpha);
	CHECK(ate::blockFeatures(at_block_format_invalid, nullptr, {4, 4, 1}, 0, nullptr).bits == 0);

	/* grey opaque content needs one channel and no alpha */
	ate::Codec c = codec(at_texel_format_l8_unorm, at_block_format_astc_4x4_ldr, at_alpha_opaque, at_alpha_opaque);
	uint8_t grey[64];
	for (int i = 0; i < 64; i++)
		grey[i] = (uint8_t) (i * 3);
	std::vector<Block> blocks(4);
	at_block_buffer_t buffer = {blocks.data(), 32, 0};
	at_texel_region_t src = region(grey, 8, 8, 1);
	CHECK(ate::compress(c, &src, &buffer, 0, at_flags_default, kThreads) >= 0);
	at_block_buffer_t inferred = {blocks.data(), 0, 0};
	size_t needed = 0;
	f = ate::blockFeatures(at_block_format_astc_4x4_ldr, &inferred, {8, 8, 1}, 64, &needed);
	CHECK(needed == 64 && inferred.rowBytes == 32 && inferred.sliceBytes == 64);
	CHECK(f.numColorChannels == 1 && !f.hasAlpha && !f.isHDR);
	/* a truncated buffer is not read past its end */
	needed = 0;
	ate::blockFeatures(at_block_format_astc_4x4_ldr, &inferred, {8, 8, 1}, 17, &needed);
	CHECK(needed == 64);
}

/* A void-extent block: one colour, given as the four UNORM16 values the decoder returns */
static Block flatBlock(uint16_t r, uint16_t g, uint16_t b, uint16_t a)
{
	const uint16_t words[8] = {0xfdfc, 0xffff, 0xffff, 0xffff, r, g, b, a};
	Block block;
	memcpy(block.b, words, 16);
	return block;
}

static uint16_t decodeOne(at_texel_format_t format, Block block)
{
	ate::Codec c = codec(format, at_block_format_astc_4x4_ldr);
	at_block_buffer_t buffer = {&block, 16, 0};
	uint16_t out[4] = {0};
	at_texel_region_t dst = region(out, 1, 1, 8);
	CHECK(ate::decompress(c, &buffer, &dst, at_flags_default) == at_error_success);
	return out[0];
}

/* QUIRK: values observed on macOS, see writeTexel's caller */
static void test_output_rounding()
{
	const struct {
		uint16_t in, unorm8, float16;
	} cases[] = {
		{0x0003, 0x00, 0x0000}, {0x0004, 0x00, 0x0400}, {0x0080, 0x00, 0x1800}, {0x0081, 0x01, 0x1808}, {0x15c2, 0x16, 0x2d70}, {0x24cd, 0x25, 0x3099},
		{0x7fff, 0x7f, 0x37ff}, {0xff7f, 0xff, 0x3bfb}, {0xfffe, 0xff, 0x3bff}, {0xffff, 0xff, 0x3c00},
	};
	for (auto &k : cases) {
		Block block = flatBlock(k.in, k.in, k.in, 0xffff);
		CHECK((decodeOne(at_texel_format_rgba8_unorm, block) & 0xff) == k.unorm8);
		CHECK(decodeOne(at_texel_format_rgba16_float, block) == k.float16);
		CHECK(decodeOne(at_texel_format_rgba16_unorm, block) == k.in);
	}
}

/* QUIRK: a luminance output holds the Rec. 709 luminance */
static void test_luminance_outputs()
{
	CHECK((decodeOne(at_texel_format_l8_unorm, flatBlock(0xffff, 0, 0, 0xffff)) & 0xff) == 54);
	CHECK((decodeOne(at_texel_format_l8_unorm, flatBlock(0, 0xffff, 0, 0xffff)) & 0xff) == 182);
	CHECK((decodeOne(at_texel_format_l8_unorm, flatBlock(0, 0, 0xffff, 0xffff)) & 0xff) == 18);
	CHECK((decodeOne(at_texel_format_l8_unorm, flatBlock(0x8080, 0x8080, 0x8080, 0xffff)) & 0xff) == 0x80);
	/* integer weights 13933, 46871 and 4732 of 65536 */
	CHECK(decodeOne(at_texel_format_l16_unorm, flatBlock(0xffff, 0, 0, 0xffff)) == 13933);
	CHECK(decodeOne(at_texel_format_l16_unorm, flatBlock(0, 0xffff, 0, 0xffff)) == 46870);
	CHECK(decodeOne(at_texel_format_l16_unorm, flatBlock(0, 0, 0xffff, 0xffff)) == 4732);
	CHECK(decodeOne(at_texel_format_l16_unorm, flatBlock(6966, 8361, 40984, 0xffff)) == 10420);
	CHECK(decodeOne(at_texel_format_l16_float, flatBlock(0xffff, 0, 0, 0xffff)) == 0x32cd);
}

/* QUIRK: void-extent blocks with reserved bits clear and an empty extent are constant colours */
static void test_void_extent()
{
	Block block = flatBlock(0xffff, 0, 0, 0xffff);
	block.b[1] = 0x01; /* reserved bits 10 and 11 clear */
	memset(block.b + 2, 0, 6);
	CHECK((decodeOne(at_texel_format_rgba8_unorm, block) & 0xff) == 0xff);

	block = flatBlock(0x3c00, 0x3c00, 0x3c00, 0x3c00);
	block.b[1] = 0x03; /* the same for HDR */
	memset(block.b + 2, 0, 6);
	ate::Codec hdr = codec(at_texel_format_rgba16_float, at_block_format_astc_4x4_hdr);
	at_block_buffer_t buffer = {&block, 16, 0};
	uint16_t out[4] = {0};
	at_texel_region_t dst = region(out, 1, 1, 8);
	CHECK(ate::decompress(hdr, &buffer, &dst, at_flags_default) == at_error_success);
	CHECK(out[0] == 0x3c00 && out[3] == 0x3c00);
}

/* QUIRK: which strides are refused */
static void test_strides()
{
	ate::Codec c = codec(at_texel_format_rgba8_unorm, at_block_format_astc_4x4_ldr);
	std::vector<uint8_t> in = gradient(8, 16), out(8 * 8 * 4, 0x77);
	std::vector<Block> blocks(16);
	at_block_buffer_t buffer = {blocks.data(), 32, 64};
	auto compress = [&](size_t row, size_t slice, size_t blockRow, size_t blockSlice, uint32_t z) {
		at_texel_region_t src = {in.data(), {8, 8, z}, row, slice};
		at_block_buffer_t dst = {blocks.data(), blockRow, blockSlice};
		return ate::compress(c, &src, &dst, 0.001f, at_flags_default, kThreads) >= 0;
	};
	auto decompress = [&](size_t row, size_t slice, size_t blockRow, size_t blockSlice, uint32_t z) {
		at_texel_region_t dst = {out.data(), {8, 8, z}, row, slice};
		at_block_buffer_t src = {blocks.data(), blockRow, blockSlice};
		return ate::decompress(c, &src, &dst, at_flags_default);
	};
	std::vector<uint8_t> both(8 * 16 * 4);
	out.swap(both);
	/* source texels: 0 is used as given, any other stride has to hold what it steps over */
	CHECK(compress(0, 0, 32, 64, 1) && !compress(31, 0, 32, 64, 1));
	CHECK(compress(32, 0, 32, 64, 2) && !compress(32, 16, 32, 64, 2) && compress(32, 255, 32, 64, 2));
	/* destination blocks: multiples of 16, and whole */
	CHECK(!compress(32, 256, 0, 64, 1) && !compress(32, 256, 40, 64, 1) && !compress(32, 256, 32, 72, 1));
	CHECK(compress(32, 256, 32, 0, 1) && !compress(32, 256, 32, 0, 2) && !compress(32, 256, 32, 48, 2));
	/* source blocks: no multiple of 16, the slice stride is not examined */
	CHECK(decompress(32, 256, 72, 7, 1) != at_error_invalid_parameter);
	CHECK(decompress(32, 256, 0, 64, 1) == at_error_invalid_parameter);
	CHECK(decompress(32, 256, 32, 0, 2) == at_error_success);
	/* destination texels */
	CHECK(decompress(0, 0, 32, 64, 1) == at_error_success);
	CHECK(decompress(31, 0, 32, 64, 1) == at_error_invalid_parameter);
	CHECK(decompress(32, 0, 32, 64, 2) == at_error_invalid_parameter);
}

int main()
{
	test_creation();
	testCounts();
	test_metal_formats();
	testRoundTrip(at_block_format_astc_4x4_ldr, 4, 4, 64, 48, at_flags_default, 0.0005);
	testRoundTrip(at_block_format_astc_4x4_ldr, 4, 4, 13, 7, at_flags_disable_multithreading, 0.001);
	testRoundTrip(at_block_format_astc_8x8_ldr, 8, 8, 64, 64, at_flags_weight_channels_equally, 0.001);
	testRoundTrip(at_block_format_astc_8x8_ldr, 8, 8, 1, 1, at_flags_default, 0.001);
	testFormatsRoundTrip();
	testAlphaAndOrientation();
	testErrors();
	testSlicesAndStrides();
	testHdr();
	test_output_rounding();
	test_luminance_outputs();
	test_strides();
	test_void_extent();
	testFeatures();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
