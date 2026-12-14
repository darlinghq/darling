// SPDX-License-Identifier: GPL-3.0-only
#include "xpc_lookup.h"
#include "xpc_dict.h"
#include <string.h>

enum { T_I64 = XD_I64, T_U64 = XD_U64, T_SEND = XD_SEND };
enum { COMPLEX = 0x80000000u };

// xd statuses XD_SHORT..XD_STRING are numbered like the xl ones; XD_COUNT is a dictionary length problem here.
_Static_assert((int)XD_SHORT == (int)XL_SHORT && (int)XD_DICT_LENGTH == (int)XL_DICT_LENGTH && (int)XD_STRING == (int)XL_STRING, "status order");

enum xl_status xl_parse_lookup(const void *msg, unsigned size, const char **name, unsigned *len)
{
	struct xd d;
	struct xd_item it;
	enum xd_status st = xd_open(&d, msg, size);
	while (st == XD_OK && (st = xd_next(&d, &it)) == XD_OK) {
		if (it.tag != XD_STR || strcmp(it.key, "name")) continue;
		if (it.slen > XL_NAME_MAX) return XL_NAME_TOO_LONG;
		if (strlen(it.str) != it.slen) return XL_NAME_NUL;
		*name = it.str;
		*len = it.slen;
		return XL_OK;
	}
	return st == XD_END ? XL_NO_NAME : st == XD_COUNT ? XL_DICT_LENGTH : (enum xl_status)st;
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
	p = put_u32(p, XD_MAGIC); p = put_u32(p, XD_VERSION); p = put_u32(p, XD_T_DICT);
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
