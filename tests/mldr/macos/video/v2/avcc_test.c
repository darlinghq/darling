/* SPDX-License-Identifier: GPL-3.0-only */
/* Host unit test for vdec_avcc.c: a valid record parses to the right offsets, and every malformed one is refused. */

#include "vdec_avcc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(c) \
	do { \
		if (!(c)) { \
			fprintf(stderr, "avcc_test: %s:%d: %s\n", __FILE__, __LINE__, #c); \
			failures++; \
		} \
	} while (0)

typedef struct {
	uint8_t b[2048];
	size_t n;
} rec;

static void put(rec *r, const void *p, size_t n)
{
	memcpy(r->b + r->n, p, n);
	r->n += n;
}

static void set(rec *r, uint8_t type, uint16_t len)
{
	uint8_t h[2] = { (uint8_t)(len >> 8), (uint8_t)len };
	put(r, h, 2);
	for (uint16_t i = 0; i < len; i++) {
		uint8_t v = i == 0 ? type : (uint8_t)(0x40 + i);
		put(r, &v, 1);
	}
}

static rec build(unsigned nal_minus1, unsigned n_sps, unsigned n_pps)
{
	rec r = { { 0 }, 0 };
	const uint8_t head[5] = { 1, 100, 0, 40, (uint8_t)(0xfc | nal_minus1) };
	put(&r, head, 5);
	uint8_t c = (uint8_t)(0xe0 | n_sps);
	put(&r, &c, 1);
	for (unsigned i = 0; i < n_sps; i++)
		set(&r, 0x67, (uint16_t)(10 + i));
	c = (uint8_t)n_pps;
	put(&r, &c, 1);
	for (unsigned i = 0; i < n_pps; i++)
		set(&r, 0x68, (uint16_t)(4 + i));
	return r;
}

static int parse(const rec *r, vdec_avcc *o)
{
	return vdec_avcc_parse(r->b, r->n, o);
}

int main(void)
{
	vdec_avcc o;
	rec r = build(3, 1, 1);
	CHECK(parse(&r, &o) == VDEC_AVCC_OK);
	CHECK(o.n_sps == 1 && o.n_pps == 1 && o.nal_len == 4);
	/* header 6, length 2, so the SPS starts at 8; PPS after SPS (10 bytes), count byte and length: 8 + 10 + 1 + 2 */
	CHECK(o.set[0] == r.b + 8 && o.len[0] == 10 && o.set[0][0] == 0x67);
	CHECK(o.set[1] == r.b + 21 && o.len[1] == 4 && o.set[1][0] == 0x68);

	r = build(0, 2, 3);
	CHECK(parse(&r, &o) == VDEC_AVCC_OK && o.n_sps == 2 && o.n_pps == 3 && o.nal_len == 1);
	CHECK(o.len[1] == 11 && o.len[2] == 4 && o.len[4] == 6);
	r = build(1, 1, 1);
	CHECK(parse(&r, &o) == VDEC_AVCC_OK && o.nal_len == 2);
	r = build(3, 31, 1);
	CHECK(parse(&r, &o) == VDEC_AVCC_OK && o.n_sps == 31);

	/* High profile trailing fields are accepted and ignored. */
	r = build(3, 1, 1);
	const uint8_t ext[4] = { 0xfd, 0xf8, 0xf8, 0x00 };
	put(&r, ext, 4);
	CHECK(parse(&r, &o) == VDEC_AVCC_OK);

	/* Every proper prefix of a valid record is truncated. */
	rec v = build(3, 2, 2);
	for (size_t n = 0; n < v.n; n++)
		CHECK(vdec_avcc_parse(v.b, n, &o) != VDEC_AVCC_OK);
	CHECK(vdec_avcc_parse(v.b, v.n, &o) == VDEC_AVCC_OK);
	CHECK(vdec_avcc_parse(NULL, 20, &o) == VDEC_AVCC_E_SIZE);
	CHECK(vdec_avcc_parse(v.b, VDEC_AVCC_MAX + 1, &o) == VDEC_AVCC_E_SIZE);

	r = build(3, 1, 1);
	r.b[0] = 0;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_VERSION);
	r.b[0] = 2;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_VERSION);
	r = build(2, 1, 1);
	CHECK(parse(&r, &o) == VDEC_AVCC_E_NAL_LEN);
	r = build(3, 1, 1);
	r.b[5] = 0xe0;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_COUNT);
	r = build(3, 1, 0);
	CHECK(parse(&r, &o) == VDEC_AVCC_E_COUNT);
	r = build(3, 1, 1);
	r.b[6] = 0, r.b[7] = 0;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_TRUNC);
	r = build(3, 1, 1);
	r.b[7] = 200;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_TRUNC);
	r = build(3, 1, 1);
	r.b[6] = 0xff, r.b[7] = 0xff;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_TRUNC);
	r = build(3, 1, 1);
	r.b[20] = 0x7f;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_TRUNC);
	r = build(3, 1, 1);
	r.b[8] = 0x68;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_NAL_TYPE);
	r = build(3, 1, 1);
	r.b[21] = 0x67;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_NAL_TYPE);
	r = build(3, 1, 1);
	r.b[8] = 0xe7;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_NAL_TYPE);
	r = build(3, 1, 1);
	r.b[21] = 0xe8;
	CHECK(parse(&r, &o) == VDEC_AVCC_E_NAL_TYPE);
	r = build(3, 31, 2);
	CHECK(parse(&r, &o) == VDEC_AVCC_E_SETS);
	/* A failed parse leaves nothing for the caller to use. */
	CHECK(o.n_sps == 0 && o.n_pps == 0 && o.set[0] == NULL);

	if (failures) {
		fprintf(stderr, "avcc_test: %d failures\n", failures);
		return 1;
	}
	puts("avcc_test OK");
	return 0;
}
