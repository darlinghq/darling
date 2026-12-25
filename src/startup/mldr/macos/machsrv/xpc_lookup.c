// SPDX-License-Identifier: GPL-3.0-only
#include "xpc_lookup.h"
#include <string.h>

enum { MAGIC = 0x40585043, VERSION = 5, T_DICT = 0xf000, T_I64 = 0x3000, T_U64 = 0x4000, T_STR = 0x9000, T_UUID = 0xa000, T_SEND = 0xd000 };
enum { HDR = 24, DESC = 12, MAX_DESC = 4, COMPLEX = 0x80000000u };

static unsigned rd(const unsigned char *b, unsigned long long off) { unsigned v; memcpy(&v, b + off, 4); return v; }

enum xl_status xl_parse_lookup(const void *msg, unsigned size, const char **name, unsigned *len)
{
	const unsigned char *b = msg;
	if (size < 28) return XL_SHORT;
	if (!(rd(b, 0) & COMPLEX)) return XL_NOT_COMPLEX;
	unsigned nd = rd(b, HDR);
	if (nd > MAX_DESC) return XL_DESCRIPTORS;
	unsigned long long off = 28 + (unsigned long long)DESC * nd;
	if (off + 24 > size) return XL_DICT_TRUNCATED;
	if (rd(b, off) != MAGIC || rd(b, off + 8) != T_DICT) return XL_DICT_HEADER;
	unsigned count = rd(b, off + 16);
	unsigned long long end = off + 20 + (unsigned long long)rd(b, off + 12) - 4;
	if (end > size || end < off + 20) return XL_DICT_LENGTH;
	off += 20;
	for (unsigned i = 0; i < count && off + 8 <= end; i++) {
		const char *k = (const char *)b + off;
		unsigned long long kl = 0;
		while (off + kl < end && k[kl]) kl++;
		if (off + kl >= end) return XL_KEY;
		off = (off + kl + 1 + 3) & ~3ull;
		if (off + 4 > end) return XL_KEY;
		unsigned tag = rd(b, off), vlen;
		off += 4;
		vlen = tag == T_U64 || tag == T_I64 ? 8 : tag == T_UUID ? 16 : tag == T_SEND || tag == T_STR ? 0 : ~0u;
		if (vlen == ~0u) return XL_TAG;
		if (tag == T_STR) {
			if (off + 4 > end) return XL_STRING;
			unsigned sl = rd(b, off);
			off += 4;
			if (sl == 0 || sl > end - off || b[off + sl - 1]) return XL_STRING;
			if (!strcmp(k, "name")) {
				if (sl - 1 > XL_NAME_MAX) return XL_NAME_TOO_LONG;
				if (strlen((const char *)b + off) != sl - 1) return XL_NAME_NUL;
				*name = (const char *)b + off;
				*len = sl - 1;
				return XL_OK;
			}
			vlen = (sl + 3) & ~3u;
		}
		if (vlen > end - off) return XL_DICT_LENGTH;
		off += vlen;
	}
	return XL_NO_NAME;
}

static unsigned *put_u32(unsigned *p, unsigned v) { *p++ = v; return p; }
static unsigned *put_key(unsigned *p, const char *k)
{
	size_t n = strlen(k) + 1;
	memset(p, 0, (n + 3) & ~3u);
	memcpy(p, k, n);
	return p + ((n + 3) >> 2);
}
static unsigned *put_u64(unsigned *p, const char *k, unsigned tag, long v)
{
	p = put_key(p, k);
	p = put_u32(p, tag);
	memcpy(p, &v, 8);
	return p + 2;
}

// words: 6 header, optional count and descriptor (4 words), then the dictionary
static unsigned reply(void *buf, size_t cap, unsigned reply_port, int with_port, unsigned svc, const char *k3, unsigned tag3, long v3, long pid)
{
	unsigned w[96], *p = w + 6, *len;
	memset(w, 0, sizeof w);
	if (with_port) {
		*p++ = 1; // descriptor count, then {name, pad, disposition 19 (copy send) at byte 10, type 0 (port) at byte 11}
		*p++ = svc; *p++ = 0; *p++ = 19u << 16;
	}
	p = put_u32(p, MAGIC); p = put_u32(p, VERSION); p = put_u32(p, T_DICT);
	len = p++;
	p = put_u32(p, 3);
	p = put_u64(p, "rec_execcnt", T_U64, 0);
	p = put_u64(p, "req_pid", T_U64, pid);
	if (with_port) { p = put_key(p, "port"); p = put_u32(p, T_SEND); }
	else p = put_u64(p, k3, tag3, v3);
	*len = (unsigned)((char *)p - (char *)(len + 1));
	unsigned size = (unsigned)((char *)p - (char *)w);
	if (size > cap) return 0;
	w[0] = (with_port ? COMPLEX : 0) | 18u; // remote disposition: move send-once, no local port
	w[1] = size; w[2] = reply_port; w[5] = XL_REPLY_ID;
	memcpy(buf, w, size);
	return size;
}

unsigned xl_reply_ok(void *buf, size_t cap, unsigned reply_port, unsigned svc, long pid) { return reply(buf, cap, reply_port, 1, svc, 0, 0, 0, pid); }
unsigned xl_reply_error(void *buf, size_t cap, unsigned reply_port, long error, long pid) { return reply(buf, cap, reply_port, 0, 0, "error", T_I64, error, pid); }
