// SPDX-License-Identifier: GPL-3.0-only
#include "xpc_dict.h"
#include <string.h>

enum { HDR = 24, DESC = 12, COMPLEX = 0x80000000u };

static unsigned rd(const unsigned char *b, unsigned long long off) { unsigned v; memcpy(&v, b + off, 4); return v; }

enum xd_status xd_open(struct xd *d, const void *msg, unsigned size)
{
	const unsigned char *b = msg;
	if (size < 28) return XD_SHORT;
	if (!(rd(b, 0) & COMPLEX)) return XD_NOT_COMPLEX;
	unsigned nd = rd(b, HDR);
	if (nd > XD_MAX_DESC) return XD_DESCRIPTORS;
	unsigned long long off = 28 + (unsigned long long)DESC * nd;
	if (off + 24 > size) return XD_DICT_TRUNCATED;
	if (rd(b, off) != XD_MAGIC || rd(b, off + 8) != XD_T_DICT) return XD_DICT_HEADER;
	unsigned count = rd(b, off + 16);
	unsigned long long end = off + 20 + (unsigned long long)rd(b, off + 12) - 4;
	if (end > size || end < off + 20) return XD_DICT_LENGTH;
	if (count > XD_MAX_KEYS) return XD_COUNT;
	d->b = b; d->off = off + 20; d->end = end; d->left = count; d->ndesc = nd;
	return XD_OK;
}

enum xd_status xd_next(struct xd *d, struct xd_item *it)
{
	const unsigned char *b = d->b;
	unsigned long long off = d->off, end = d->end;
	if (!d->left || off + 8 > end) return XD_END;
	d->left--;
	const char *k = (const char *)b + off;
	unsigned long long kl = 0;
	while (off + kl < end && k[kl]) kl++;
	if (off + kl >= end) return XD_KEY;
	off = (off + kl + 1 + 3) & ~3ull;
	if (off + 4 > end) return XD_KEY;
	unsigned tag = rd(b, off), vlen;
	off += 4;
	vlen = tag == XD_U64 || tag == XD_I64 ? 8 : tag == XD_UUID ? 16 : tag == XD_SEND || tag == XD_STR ? 0 : ~0u;
	if (vlen == ~0u) return XD_TAG;
	it->key = k; it->tag = tag; it->num = 0; it->str = 0; it->slen = 0;
	if (tag == XD_STR) {
		if (off + 4 > end) return XD_STRING;
		unsigned sl = rd(b, off);
		off += 4;
		if (sl == 0 || sl > end - off || b[off + sl - 1]) return XD_STRING;
		it->str = (const char *)b + off; it->slen = sl - 1;
		vlen = (sl + 3) & ~3u;
	}
	if (vlen > end - off) return XD_DICT_LENGTH;
	if (tag == XD_U64 || tag == XD_I64) memcpy(&it->num, b + off, 8);
	d->off = off + vlen;
	return XD_OK;
}
