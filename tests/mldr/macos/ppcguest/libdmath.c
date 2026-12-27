/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room PPC/arm64 test dylib (/usr/lib/libdmath.dylib) importing libSystem.B.dylib.
 * Exports rebased data pointers, mutable global state, stateful heap context (malloc/free),
 * CRC32, RLE codec, callback fold, function-pointer self-check, and snprintf formatter. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(__ppc__) || defined(__powerpc__)
/* ppc ld64 cannot emit stubs with compressed dyld info, so bind libSystem calls via data pointers. */
#define IMP(name) static __typeof__(name) *volatile name##_imp = name
IMP(malloc);
IMP(free);
IMP(snprintf);
#define malloc malloc_imp
#define free free_imp
#define snprintf snprintf_imp
#endif

typedef uint32_t (*dmath_map_fn)(uint32_t idx, uint32_t val, void *user);

const char *dmath_banner = "libdmath-v1";
uint32_t dmath_ops_count = 0;
uint32_t dmath_magic_table[4] = { 0x10203040u, 0x55aa33ccu, 0x9e3779b9u, 0x04c11db7u };

struct dmath_ctx {
	uint32_t state;
	uint32_t sum;
	uint32_t steps;
};

uint32_t dmath_get_ops(void)
{
	return dmath_ops_count;
}

void dmath_reset_ops(uint32_t v)
{
	dmath_ops_count = v;
}

void *dmath_ctx_create(uint32_t seed)
{
	struct dmath_ctx *ctx = (struct dmath_ctx *)malloc(sizeof *ctx);
	if (!ctx) return NULL;
	ctx->state = seed ^ dmath_magic_table[2];
	ctx->sum = 0;
	ctx->steps = 0;
	dmath_ops_count++;
	return ctx;
}

uint32_t dmath_ctx_step(void *raw, uint32_t x)
{
	struct dmath_ctx *ctx = (struct dmath_ctx *)raw;
	if (!ctx) return 0;
	uint32_t s = ctx->state;
	s = (s * 1664525u + 1013904223u) ^ x;
	ctx->state = s;
	ctx->sum += s;
	ctx->steps++;
	dmath_ops_count++;
	return s;
}

uint32_t dmath_ctx_sum(void *raw)
{
	struct dmath_ctx *ctx = (struct dmath_ctx *)raw;
	if (!ctx) return 0;
	return ctx->sum ^ (ctx->steps * dmath_magic_table[1]);
}

void dmath_ctx_destroy(void *raw)
{
	if (!raw) return;
	free(raw);
	dmath_ops_count++;
}

uint32_t dmath_crc32(const uint8_t *buf, size_t len)
{
	uint32_t crc = 0xffffffffu;
	for (size_t i = 0; i < len; i++) {
		crc ^= (uint32_t)buf[i];
		for (int b = 0; b < 8; b++) {
			uint32_t mask = -(crc & 1u);
			crc = (crc >> 1) ^ (0xedb88320u & mask);
		}
	}
	dmath_ops_count++;
	return ~crc;
}

size_t dmath_rle_encode(const uint8_t *in, size_t len, uint8_t *out, size_t cap)
{
	size_t i = 0, o = 0;
	while (i < len) {
		uint8_t val = in[i];
		size_t run = 1;
		while (i + run < len && in[i + run] == val && run < 255) run++;
		if (o + 2 > cap) return 0;
		out[o++] = (uint8_t)run;
		out[o++] = val;
		i += run;
	}
	dmath_ops_count++;
	return o;
}

size_t dmath_rle_decode(const uint8_t *in, size_t len, uint8_t *out, size_t cap)
{
	if (len & 1u) return 0;
	size_t o = 0;
	for (size_t i = 0; i < len; i += 2) {
		size_t run = in[i];
		uint8_t val = in[i + 1];
		if (run == 0 || o + run > cap) return 0;
		for (size_t k = 0; k < run; k++) out[o++] = val;
	}
	dmath_ops_count++;
	return o;
}

uint32_t dmath_fold(const uint32_t *vals, size_t count, dmath_map_fn fn, void *user)
{
	if (!fn) return 0;
	uint32_t acc = 0;
	for (size_t i = 0; i < count; i++) {
		uint32_t mapped = fn((uint32_t)i, vals[i], user);
		acc = ((acc << 5) | (acc >> 27)) ^ mapped;
	}
	dmath_ops_count++;
	return acc;
}

uint32_t (*dmath_get_crc_fn(void))(const uint8_t *, size_t)
{
	return dmath_crc32;
}

int dmath_format_summary(char *buf, size_t cap, uint32_t crc, uint32_t fold, uint32_t sum)
{
	dmath_ops_count++;
	return snprintf(buf, cap, "%s:ops=%u:crc=%08x:fold=%08x:sum=%08x",
		dmath_banner, dmath_ops_count, crc, fold, sum);
}
