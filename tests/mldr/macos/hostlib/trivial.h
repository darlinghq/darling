/* SPDX-License-Identifier: GPL-3.0-only */
/* The prototypes of libtrivial.dylib, the bridge's test provider. trivial.hostlib includes this header and
 * trivial.c implements it, so the description, the table and the provider cannot drift apart unnoticed. Every
 * function is flat: an int32 status, values in out parameters. hostlib_gen_check.py reads this file with a small
 * parser and rejects any line it does not know. */
#ifndef TRIVIAL_H
#define TRIVIAL_H
#include <stdint.h>
struct th_rec { int32_t a; uint32_t b; int16_t c; int16_t d; uint8_t e[4]; };
struct th_pl { uint32_t n; uint32_t off[3]; int32_t row[3]; };
struct th_pt { int32_t x, y, w, h; };
int32_t th_add(int32_t a, int32_t b, int32_t *out);
int32_t th_allocs(uint32_t *out);
int32_t th_close(uint32_t h);
int32_t th_fill(struct th_rec *r);
int32_t th_mix(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f, int32_t g, int32_t *out);
int32_t th_open(int32_t kind, uint32_t *h);
int32_t th_planes(struct th_pl *p);
int32_t th_rects(const struct th_pt *r, uint32_t n, uint32_t *sum);
int32_t th_ring_read(uint32_t h, uint8_t *buf, uint32_t n, uint32_t *done);
int32_t th_ring_write(uint32_t h, const uint8_t *buf, uint32_t n, uint32_t *done);
int32_t th_scale(struct th_rec *r, int32_t k);
int32_t th_strlen(const char *s, uint32_t *out);
int32_t th_sum(const uint8_t *buf, uint32_t len, uint32_t *out);
int32_t th_wait(uint32_t h, uint32_t timeout_us);
#endif
