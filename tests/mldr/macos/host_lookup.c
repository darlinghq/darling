/* SPDX-License-Identifier: GPL-3.0-only */
/* Host client of machsrv, public APIs only: looks up argv[1] through its bootstrap port, prints reply_id, descriptor and error;
 * "echo" as argv[2] then messages the port it got. REPS=n repeats the lookup. */
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned *key(unsigned *p, const char *k) { size_t n = strlen(k) + 1; memset(p, 0, (n + 3) & ~3u); memcpy(p, k, n); return p + ((n + 3) >> 2); }

int main(int argc, char **argv)
{
	mach_port_t bs, rp;
	if (argc < 2 || task_get_special_port(mach_task_self(), TASK_BOOTSTRAP_PORT, &bs)) return 2;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp);
	static union { mach_msg_header_t h; unsigned w[512]; } m;
	for (int rep = 0, reps = getenv("REPS") ? atoi(getenv("REPS")) : 1; rep < reps; rep++) {
	memset(&m, 0, sizeof m);
	unsigned *p = m.w + 6, *len;
	*p++ = 1; *p++ = 0; *p++ = 0; *p++ = 19u << 16; /* one null-port descriptor, as the observed client sends */
	*p++ = 0x40585043; *p++ = 5; *p++ = 0xf000; len = p++; *p++ = 2;
	p = key(p, "name"); *p++ = 0x9000;
	unsigned n = (unsigned)strlen(argv[1]) + 1;
	*p++ = n; memset(p, 0, (n + 3) & ~3u); memcpy(p, argv[1], n); for (unsigned i = 0; i < n; i++) if (((char *)p)[i] == '@') ((char *)p)[i] = 0; /* '@' stands for an embedded NUL */
	p += (n + 3) >> 2;
	p = key(p, "type"); *p++ = 0x4000; *p++ = 7; *p++ = 0;
	*len = (unsigned)((char *)p - (char *)(len + 1));
	m.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	m.h.msgh_remote_port = bs; m.h.msgh_local_port = rp; m.h.msgh_id = 0x400000cf;
	m.h.msgh_size = (unsigned)((char *)p - (char *)&m);
	kern_return_t kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_TIMEOUT, m.h.msgh_size, sizeof m, rp, 3000, 0);
	printf("kr=%x\n", kr);
	if (kr) return 3;
	int ok = (m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) != 0;
	printf("reply_id=%x\nreply_complex=%d\n", m.h.msgh_id, ok);
	const char *e = memmem(m.w, m.h.msgh_size, "error", 6);
	if (e) printf("error=%ld\n", *(const long *)(e + 12)); /* name, NUL padding to 8, tag, then the value (observed layout) */
	if (ok) {
		mach_msg_port_descriptor_t *d = (void *)(m.w + 7);
		printf("port_nonzero=%d\n", d->name != MACH_PORT_NULL);
		if (argc > 2 && d->name) {
			struct { mach_msg_header_t h; unsigned v; unsigned pad[16]; } e2 = { { MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE), 28, d->name, rp, 0, 7 }, 0xabcd };
			kr = mach_msg(&e2.h, MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_TIMEOUT, 28, sizeof e2, rp, 3000, 0);
			printf("echo_kr=%x\necho_id=%d\necho_payload=%x\n", kr, e2.h.msgh_id, e2.v);
		}
	}
	}
	return 0;
}
