// SPDX-License-Identifier: GPL-3.0-only
// bootstrap_look_up against machsrv. Request and reply layout were observed from a public-API client, see PROVENANCE.md; the
// parser on the server side is machsrv/xpc_lookup.c (the two mirror each other).
#include "mach_msg.h"
#include <stddef.h>

extern void *memset(void *, int, size_t), *memcpy(void *, const void *, size_t);
extern size_t strlen(const char *);

typedef int kern_return_t;
typedef mach_u32 mach_port_t;
extern mach_port_t mach_reply_port(void);
extern kern_return_t mach_port_mod_refs(mach_port_t, mach_port_t, mach_u32, int);
extern mach_port_t mach_task_self(void);
extern kern_return_t mach_msg(void *, int, mach_u32, mach_u32, mach_port_t, mach_u32, mach_port_t);

enum { LOOKUP_ID = 0x400000cf, REPLY_ID = 0x20000000, NAME_MAX = 4096, KR_INVALID_ARGUMENT = 4, KR_FAILURE = 5 };
enum { MAGIC = 0x40585043, VERSION = 5, T_DICT = 0xf000, T_U64 = 0x4000, T_STR = 0x9000, T_SEND = 0xd000 };

static mach_u32 *put_key(mach_u32 *p, const char *k)
{
	size_t n = strlen(k) + 1;
	memset(p, 0, (n + 3) & ~3u);
	memcpy(p, k, n);
	return p + ((n + 3) >> 2);
}

// Looks up `name` through the bootstrap port bp. Returns 0 and a send right in *sp, the server's error (1102: unknown service),
// or a mach_msg result. A name over 4096 bytes is refused here without sending (our choice, the server's cap).
kern_return_t bootstrap_look_up(mach_port_t bp, const char *name, mach_port_t *sp)
{
	static mach_u32 m[(NAME_MAX + 512) / 4]; // static: single-threaded libSystem, and too large for a small stack
	size_t n = strlen(name) + 1;
	if (n - 1 > NAME_MAX) return KR_INVALID_ARGUMENT;
	memset(m, 0, 128);
	mach_u32 *p = m + 6, *len;
	*p++ = 1; *p++ = bp; *p++ = 0; *p++ = (mach_u32)MACH_DISP_COPY_SEND << 16; // one descriptor: the domain port, as the observed client sends
	*p++ = MAGIC; *p++ = VERSION; *p++ = T_DICT; len = p++; *p++ = 4;
	p = put_key(p, "handle"); *p++ = T_U64; p += 2;
	p = put_key(p, "name"); *p++ = T_STR; *p++ = (mach_u32)n;
	memset(p, 0, (n + 3) & ~3u); memcpy(p, name, n); p += (n + 3) >> 2;
	p = put_key(p, "type"); *p++ = T_U64; *p++ = 7; *p++ = 0;
	p = put_key(p, "domain-port"); *p++ = T_SEND;
	*len = (mach_u32)((char *)p - (char *)(len + 1));
	mach_port_t rp = mach_reply_port();
	mach_hdr_t *h = (mach_hdr_t *)m;
	h->bits = MACH_BITS_COMPLEX | MACH_DISP_COPY_SEND | (MACH_DISP_MAKE_ONCE << 8);
	h->size = (mach_u32)((char *)p - (char *)m); h->remote = bp; h->local = rp; h->id = LOOKUP_ID;
	kern_return_t kr = mach_msg(m, MACH_OPT_SEND | MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT, h->size, sizeof m, rp, 3000, 0);
	mach_port_mod_refs(mach_task_self(), rp, MACH_RIGHT_RECEIVE, -1);
	if (kr) return kr;
	if (h->id != REPLY_ID || h->size > sizeof m) return KR_FAILURE;
	if (h->bits & MACH_BITS_COMPLEX) { // count, descriptor {name, ...}, then the dictionary
		if (m[6] != 1) return KR_FAILURE;
		*sp = m[7];
		return 0;
	}
	for (mach_u32 *w = m + 6; (char *)(w + 5) <= (char *)m + h->size; w++) // the "error" key, then its tag and a 64-bit value
		if (w[0] == 0x6f727265 && (w[1] & 0xffff) == 0x72 && w[2] == 0x3000) return (kern_return_t)w[3];
	return KR_FAILURE;
}
