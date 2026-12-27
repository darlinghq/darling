/* SPDX-License-Identifier: GPL-3.0-only */
/* Release -O2 guest importing both /usr/lib/libSystem.B.dylib and /usr/lib/libdmath.dylib.
 * Exercises cross-dylib function calls, bound data pointers, rebased internal pointers,
 * mutable global state, function-pointer equality, stateful malloc/free in libdmath,
 * guest callbacks invoked from libdmath, CRC32/RLE round-trip, and snprintf via libSystem. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t (*dmath_map_fn)(uint32_t idx, uint32_t val, void *user);

extern const char *dmath_banner;
extern uint32_t dmath_ops_count;
extern uint32_t dmath_magic_table[4];
extern uint32_t dmath_get_ops(void);
extern void dmath_reset_ops(uint32_t v);
extern void *dmath_ctx_create(uint32_t seed);
extern uint32_t dmath_ctx_step(void *ctx, uint32_t x);
extern uint32_t dmath_ctx_sum(void *ctx);
extern void dmath_ctx_destroy(void *ctx);
extern uint32_t dmath_crc32(const uint8_t *buf, size_t len);
extern size_t dmath_rle_encode(const uint8_t *in, size_t len, uint8_t *out, size_t cap);
extern size_t dmath_rle_decode(const uint8_t *in, size_t len, uint8_t *out, size_t cap);
extern uint32_t dmath_fold(const uint32_t *vals, size_t count, dmath_map_fn fn, void *user);
extern uint32_t (*dmath_get_crc_fn(void))(const uint8_t *, size_t);
extern int dmath_format_summary(char *buf, size_t cap, uint32_t crc, uint32_t fold, uint32_t sum);

struct cb_state {
	uint32_t bias;
	uint32_t calls;
	uint32_t last_crc;
};

static uint32_t fold_callback(uint32_t idx, uint32_t val, void *user)
{
	struct cb_state *st = (struct cb_state *)user;
	st->calls++;
	uint8_t b[4];
	b[0] = (uint8_t)(val >> 24);
	b[1] = (uint8_t)(val >> 16);
	b[2] = (uint8_t)(val >> 8);
	b[3] = (uint8_t)val;
	uint32_t c = dmath_crc32(b, 4);
	st->last_crc = c;
	return (val ^ (c + st->bias)) + (idx * 17u);
}

int main(void)
{
	printf("banner=%s\n", dmath_banner);
	printf("magic=%08x,%08x,%08x,%08x\n",
		dmath_magic_table[0], dmath_magic_table[1], dmath_magic_table[2], dmath_magic_table[3]);
	printf("ops_init=%u,%u\n", dmath_ops_count, dmath_get_ops());

	dmath_ops_count = 10u;
	uint32_t after_write = dmath_get_ops();
	dmath_reset_ops(0u);
	printf("ops_rw=%u,%u\n", after_write, dmath_ops_count);

	uint32_t (*crc_self)(const uint8_t *, size_t) = dmath_get_crc_fn();
	printf("fn_eq=%d\n", crc_self == dmath_crc32 ? 1 : 0);

	void *ctx = dmath_ctx_create(0x13572468u);
	if (!ctx) {
		printf("ctx_alloc_fail\n");
		return 1;
	}
	uint32_t s1 = dmath_ctx_step(ctx, 11u);
	uint32_t s2 = dmath_ctx_step(ctx, 29u);
	uint32_t s3 = dmath_ctx_step(ctx, 97u);
	uint32_t sum = dmath_ctx_sum(ctx);
	dmath_ctx_destroy(ctx);
	printf("ctx=%08x,%08x,%08x,%08x\n", s1, s2, s3, sum);

	const char *msg = "darling-i386-multi-dylib-crc32-vector";
	uint32_t crc = dmath_crc32((const uint8_t *)msg, strlen(msg));
	printf("crc=%08x\n", crc);

	static const uint8_t raw[] = "AAAAABBBBBBBBBBBCCCCCCDEEEEEEEEFF";
	size_t rlen = sizeof raw - 1u;
	uint8_t *enc = (uint8_t *)malloc(rlen * 2u);
	uint8_t *dec = (uint8_t *)malloc(rlen);
	if (!enc || !dec) {
		free(enc);
		free(dec);
		printf("rle_alloc_fail\n");
		return 1;
	}
	size_t elen = dmath_rle_encode(raw, rlen, enc, rlen * 2u);
	size_t dlen = dmath_rle_decode(enc, elen, dec, rlen);
	int rle_eq = (dlen == rlen && memcmp(raw, dec, rlen) == 0) ? 1 : 0;
	printf("rle=in:%zu,enc:%zu,dec:%zu,eq:%d\n", rlen, elen, dlen, rle_eq);
	free(enc);
	free(dec);

	static const uint32_t vals[5] = { 3u, 14u, 15u, 92u, 65u };
	struct cb_state cb = { 0x42u, 0u, 0u };
	uint32_t folded = dmath_fold(vals, 5u, fold_callback, &cb);
	printf("fold=%08x,calls=%u,last_crc=%08x\n", folded, cb.calls, cb.last_crc);

	char summary[128];
	int n = dmath_format_summary(summary, sizeof summary, crc, folded, sum);
	printf("summary_len=%d\n", n);
	printf("summary=%s\n", summary);
	printf("ops_final=%u,%u\n", dmath_ops_count, dmath_get_ops());
	fflush(stdout);
	return 0;
}
