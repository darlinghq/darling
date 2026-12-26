/* SPDX-License-Identifier: GPL-3.0-only */
/* avcC (ISO 14496-15 AVCDecoderConfigurationRecord) parsing for the vdec provider. Host code. */
#ifndef VDEC_AVCC_H
#define VDEC_AVCC_H

#include <stddef.h>
#include <stdint.h>

#define VDEC_AVCC_MIN 7
#define VDEC_AVCC_MAX 65536
#define VDEC_AVCC_MAX_SETS 32

enum {
	VDEC_AVCC_OK = 0,
	VDEC_AVCC_E_SIZE = -1,
	VDEC_AVCC_E_VERSION = -2,
	VDEC_AVCC_E_NAL_LEN = -3,
	VDEC_AVCC_E_COUNT = -4,
	VDEC_AVCC_E_TRUNC = -5,
	VDEC_AVCC_E_NAL_TYPE = -6,
	VDEC_AVCC_E_SETS = -7,
};

/* set[] points into the caller's buffer: SPS first, then PPS. */
typedef struct {
	const uint8_t *set[VDEC_AVCC_MAX_SETS];
	size_t len[VDEC_AVCC_MAX_SETS];
	unsigned n_sps, n_pps;
	unsigned nal_len;
} vdec_avcc;

int vdec_avcc_parse(const uint8_t *p, size_t n, vdec_avcc *out);

#endif
