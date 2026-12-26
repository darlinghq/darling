/* SPDX-License-Identifier: GPL-3.0-only */
/* The extradata comes from a guest, so every length is checked before it is used and nothing is read past n. */

#include "vdec_avcc.h"

#include <string.h>

static int read_sets(const uint8_t *p, size_t n, size_t *off, unsigned count, unsigned nal_type, vdec_avcc *out)
{
	for (unsigned i = 0; i < count; i++) {
		if (n - *off < 2)
			return VDEC_AVCC_E_TRUNC;
		size_t len = ((size_t)p[*off] << 8) | p[*off + 1];
		*off += 2;
		if (len == 0 || len > n - *off)
			return VDEC_AVCC_E_TRUNC;
		/* forbidden_zero_bit must be clear */
		if ((p[*off] & 0x80) || (p[*off] & 0x1f) != nal_type)
			return VDEC_AVCC_E_NAL_TYPE;
		unsigned k = out->n_sps + out->n_pps;
		out->set[k] = p + *off;
		out->len[k] = len;
		if (nal_type == 7)
			out->n_sps++;
		else
			out->n_pps++;
		*off += len;
	}
	return VDEC_AVCC_OK;
}

static int parse(const uint8_t *p, size_t n, vdec_avcc *out)
{
	if (!p || n < VDEC_AVCC_MIN || n > VDEC_AVCC_MAX)
		return VDEC_AVCC_E_SIZE;
	if (p[0] != 1)
		return VDEC_AVCC_E_VERSION;
	unsigned nal_len = (p[4] & 3) + 1;
	if (nal_len == 3)
		return VDEC_AVCC_E_NAL_LEN;
	unsigned n_sps = p[5] & 0x1f;
	if (n_sps == 0)
		return VDEC_AVCC_E_COUNT;
	size_t off = 6;
	int e = read_sets(p, n, &off, n_sps, 7, out);
	if (e)
		return e;
	if (off >= n)
		return VDEC_AVCC_E_TRUNC;
	unsigned n_pps = p[off++];
	if (n_pps == 0)
		return VDEC_AVCC_E_COUNT;
	if (out->n_sps + n_pps > VDEC_AVCC_MAX_SETS)
		return VDEC_AVCC_E_SETS;
	e = read_sets(p, n, &off, n_pps, 8, out);
	if (e)
		return e;
	/* Bytes after the PPS list (High profile chroma/bit-depth fields) are ignored: VT does not need them. */
	out->nal_len = nal_len;
	return VDEC_AVCC_OK;
}

int vdec_avcc_parse(const uint8_t *p, size_t n, vdec_avcc *out)
{
	memset(out, 0, sizeof(*out));
	int e = parse(p, n, out);
	if (e)
		memset(out, 0, sizeof(*out));
	return e;
}
