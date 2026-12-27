// SPDX-License-Identifier: GPL-3.0-only
// Origin: the request layout is the one tests/mldr/macos/machsrv_e5_register.c builds (itself from bytes a public-API client sends,
// see src/startup/mldr/macos/PROVENANCE.md); this file is a plain-C restatement over the host's mach_msg.
#include "dh_bootstrap_raw.h"
#include <string.h>

enum { ID_CHECK_IN = 0x400000ce, ID_LOOKUP = 0x400000cf, T_DICT = 0xf000, T_STR = 0x9000, T_SEND = 0xd000, T_I64 = 0x3000 };
// The XPC wire tag of a uint64 value. It only looks like 16 KiB.
enum { T_U64 = 0x4000 }; // arch-lint: not-page

static uint32_t *key(uint32_t *p, const char *k) { size_t n = strlen(k) + 1; memset(p, 0, (n + 3) & ~(size_t)3); memcpy(p, k, n); return p + ((n + 3) >> 2); }
static uint32_t *u64kv(uint32_t *p, const char *k, uint64_t v) { p = key(p, k); *p++ = T_U64; memcpy(p, &v, 8); return p + 2; }

enum { ASK_MS = 10000 }; // as long as dh-run waits for a check-in: a loaded machine can take more than 3 s

static int32_t ask(mach_port_t bs, uint32_t id, const char *name, mach_port_t *port)
{
	_Alignas(8) uint32_t m[160] = { 0 }; // the reply overwrites the request in this buffer
	size_t n = strlen(name);
	mach_port_t rp;
	if (n > 200) return -KERN_INVALID_ARGUMENT;
	uint32_t *p = m + 6, *lenp;
	*p++ = 1; // one descriptor: the domain port, a copy of the bootstrap port itself
	memcpy(p, &(mach_msg_port_descriptor_t){ .name = bs, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR }, 12);
	p += 3;
	*p++ = 0x40585043; *p++ = 5; *p++ = T_DICT; lenp = p++; *p++ = 5; // magic, version, dict, length, five entries
	p = u64kv(p, "handle", 0); p = u64kv(p, "flags", 0);
	p = key(p, "name"); *p++ = T_STR; *p++ = (uint32_t)n + 1; memset(p, 0, (n + 4) & ~(size_t)3); memcpy(p, name, n); p += (n + 4) / 4;
	p = u64kv(p, "type", 7); // the value every observed request carries
	p = key(p, "domain-port"); *p++ = T_SEND;
	*lenp = (uint32_t)((char *)p - (char *)(lenp + 1));
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp)) return -KERN_RESOURCE_SHORTAGE;
	mach_msg_header_t *h = (mach_msg_header_t *)m;
	h->msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	h->msgh_size = (uint32_t)((char *)p - (char *)m); h->msgh_remote_port = bs; h->msgh_local_port = rp; h->msgh_id = (mach_msg_id_t)id;
	kern_return_t kr = mach_msg(h, MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_TIMEOUT, h->msgh_size, sizeof m, rp, ASK_MS, MACH_PORT_NULL);
	mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	if (kr) return -(int32_t)kr;
	if (h->msgh_bits & MACH_MSGH_BITS_COMPLEX) { // exactly one port descriptor with the right the request asks for
		const mach_msg_port_descriptor_t *d = (const mach_msg_port_descriptor_t *)(m + 7);
		int want_recv = id == ID_CHECK_IN, got = d->disposition;
		if (h->msgh_size < 40 || m[6] != 1 || d->type != MACH_MSG_PORT_DESCRIPTOR || d->name == MACH_PORT_NULL ||
		    !(want_recv ? got == MACH_MSG_TYPE_PORT_RECEIVE : got == MACH_MSG_TYPE_PORT_SEND)) { mach_msg_destroy(h); return -KERN_FAILURE; }
		*port = d->name;
		return 0;
	}
	uint32_t words = h->msgh_size < sizeof m ? h->msgh_size / 4 : 160; // the size field is the peer's
	for (uint32_t *w = m + 6; w + 5 <= m + words; w++)
		if (w[0] == 0x6f727265 && w[1] == 0x72 && w[2] == T_I64) { int64_t e; memcpy(&e, w + 3, 8); return e > 0 && e < 0x7fffffff ? (int32_t)e : -KERN_FAILURE; }
	return -KERN_FAILURE;
}

int32_t dh_bs_check_in(mach_port_t bs, const char *name, mach_port_t *port) { return ask(bs, ID_CHECK_IN, name, port); }
int32_t dh_bs_look_up(mach_port_t bs, const char *name, mach_port_t *port) { return ask(bs, ID_LOOKUP, name, port); }
