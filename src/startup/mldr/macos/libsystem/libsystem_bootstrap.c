// SPDX-License-Identifier: GPL-3.0-only
// bootstrap_look_up, bootstrap_register, and bootstrap_check_in against machsrv. Layout observed from public-API clients,
// see PROVENANCE.md; server-side parser is machsrv/xpc_lookup.c.
#include "mach_msg.h"
#include <stddef.h>

extern void *memset(void *, int, size_t), *memcpy(void *, const void *, size_t);
extern size_t strlen(const char *);

typedef int kern_return_t;
typedef mach_u32 mach_port_t;
extern mach_port_t mach_reply_port(void);
extern kern_return_t mach_port_mod_refs(mach_port_t, mach_port_t, mach_u32, int);
extern mach_port_t libsystem_self_port(void);
extern kern_return_t mach_msg(void *, int, mach_u32, mach_u32, mach_port_t, mach_u32, mach_port_t);
extern void mach_msg_destroy(mach_hdr_t *);

enum {
	REGISTER_ID = 0x400000cc, CHECKIN_ID = 0x400000ce, LOOKUP_ID = 0x400000cf,
	REPLY_ID = 0x20000000, MSG_STATUS_BITS = 0x3e00, RCV_BODY_ERROR = 0x1000400c,
	PORT_DESCRIPTOR = 0, PORT_RECEIVE = 16, PORT_SEND = 17, NAME_MAX = 4096, KR_INVALID_ARGUMENT = 4, KR_FAILURE = 5
};
// Long, because giving up destroys the reply port: a late check_in answer is lost with the receive right it carries, and machsrv on a
// loaded Mac has taken more than 3 s. An unknown name is answered at once.
enum { TIMEOUT_MS = 10000 };
enum { MAGIC = 0x40585043, VERSION = 5, T_DICT = 0xf000, T_U64 = 0x4000, T_STR = 0x9000, T_SEND = 0xd000 };

static mach_u32 *put_key(mach_u32 *p, const char *k)
{
	size_t n = strlen(k) + 1;
	memset(p, 0, (n + 3) & ~3u);
	memcpy(p, k, n);
	return p + ((n + 3) >> 2);
}

// What the reply says. A name that is handed out is removed from the message, so the caller can release the rest.
static kern_return_t bs_answer(mach_u32 *m, int id, mach_port_t *out)
{
	mach_hdr_t *h = (mach_hdr_t *)m;
	if (h->id != REPLY_ID) return KR_FAILURE;
	if (h->bits & MACH_BITS_COMPLEX) {
		// one port descriptor: name, padding, then disposition and type in the top two bytes. check_in moves the service's receive
		// right to us, look_up gives a send right to it
		mach_u32 right = id == CHECKIN_ID ? PORT_RECEIVE : PORT_SEND;
		if (!out || h->size < 40 || m[6] != 1 || m[9] >> 24 != PORT_DESCRIPTOR || ((m[9] >> 16) & 0xff) != right) return KR_FAILURE;
		if (!m[7] || m[7] == ~0u) return KR_FAILURE; // no right, or MACH_PORT_DEAD
		*out = m[7];
		m[7] = 0;
		return 0;
	}
	for (mach_u32 *w = m + 6; (char *)(w + 5) <= (char *)m + h->size; w++)
		if (w[0] == 0x6f727265 && (w[1] & 0xffff) == 0x72 && w[2] == 0x3000) {
			kern_return_t err = (kern_return_t)w[3];
			return (out && err == 0) ? KR_FAILURE : err;
		}
	return KR_FAILURE;
}

static kern_return_t bs_ask(mach_port_t bp, int id, const char *name, mach_port_t reg_port, int has_port, mach_port_t *out)
{
	mach_u32 m[(NAME_MAX + 512) / 4]; // one per call: threads ask at the same time (a few KiB of stack)
	if (!name || !*name || !bp || (has_port ? !reg_port : !out)) return KR_INVALID_ARGUMENT;
	size_t n = strlen(name) + 1;
	if (n - 1 > NAME_MAX) return KR_INVALID_ARGUMENT;
	memset(m, 0, sizeof(mach_hdr_t));
	mach_u32 *p = m + 6, *len;
	*p++ = has_port ? 2u : 1u;
	if (has_port) { *p++ = reg_port; *p++ = 0; *p++ = (mach_u32)MACH_DISP_COPY_SEND << 16; }
	*p++ = bp; *p++ = 0; *p++ = (mach_u32)MACH_DISP_COPY_SEND << 16;
	*p++ = MAGIC; *p++ = VERSION; *p++ = T_DICT; len = p++; *p++ = has_port ? 6u : 5u;
	p = put_key(p, "handle"); *p++ = T_U64; *p++ = 0; *p++ = 0;
	p = put_key(p, "flags"); *p++ = T_U64; *p++ = 0; *p++ = 0;
	p = put_key(p, "name"); *p++ = T_STR; *p++ = (mach_u32)n;
	memset(p, 0, (n + 3) & ~3u); memcpy(p, name, n); p += (n + 3) >> 2;
	p = put_key(p, "type"); *p++ = T_U64; *p++ = 7; *p++ = 0;
	if (has_port) { p = put_key(p, "port"); *p++ = T_SEND; }
	p = put_key(p, "domain-port"); *p++ = T_SEND;
	*len = (mach_u32)((char *)p - (char *)(len + 1));
	mach_port_t rp = mach_reply_port();
	mach_hdr_t *h = (mach_hdr_t *)m;
	h->bits = MACH_BITS_COMPLEX | MACH_DISP_COPY_SEND | (MACH_DISP_MAKE_ONCE << 8);
	h->size = (mach_u32)((char *)p - (char *)m); h->remote = bp; h->local = rp; h->id = id;
	kern_return_t kr = mach_msg(m, MACH_OPT_SEND | MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT, h->size, sizeof m, rp, TIMEOUT_MS, 0);
	mach_port_mod_refs(libsystem_self_port(), rp, MACH_RIGHT_RECEIVE, -1);
	// After a body error the reply is in the buffer with the rights that could be copied out: release them. After any other failure the
	// buffer may still be our request, or holds no right of the reply (the kernel destroys them itself on a header error).
	if ((kr & ~MSG_STATUS_BITS) == RCV_BODY_ERROR) mach_msg_destroy(h);
	if (kr) return kr;
	kr = bs_answer(m, id, out);
	mach_msg_destroy(h);
	return kr;
}

kern_return_t bootstrap_look_up(mach_port_t bp, const char *name, mach_port_t *sp)
{
	return bs_ask(bp, LOOKUP_ID, name, 0, 0, sp);
}

kern_return_t bootstrap_register(mach_port_t bp, const char *name, mach_port_t sp)
{
	return bs_ask(bp, REGISTER_ID, name, sp, 1, 0);
}

kern_return_t bootstrap_check_in(mach_port_t bp, const char *name, mach_port_t *sp)
{
	return bs_ask(bp, CHECKIN_ID, name, 0, 0, sp);
}
