/* SPDX-License-Identifier: GPL-3.0-only */
/* Mini darlingserver prototype: spawns GUEST on our bootstrap port; serves one test service and proxies the
 * rest. OPEN PROXY to the user's real launchd: never give it untrusted guests (an allowlist is future work). */
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
enum { LOOKUP_ID = 0x400000cf, REPLY_ID = 0x20000000, X_I64 = 0x3000, X_U64 = 0x4000, X_SEND = 0xd000 };

typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d; unsigned x[24]; } ok_reply_t;
typedef struct { mach_msg_header_t h; unsigned x[24]; } err_reply_t;

static unsigned *put_key(unsigned *p, const char *k)
{
	size_t n = strlen(k) + 1;
	memset(p, 0, (n + 3) & ~3u); memcpy(p, k, n);
	return p + ((n + 3) >> 2);
}

static void reply_port(const mach_msg_header_t *rq, mach_port_t svc)
{
	ok_reply_t r; memset(&r, 0, sizeof r);
	unsigned *p = r.x, *len;
	*p++ = 0x40585043; *p++ = 5; *p++ = 0xf000; len = p++; *p++ = 3;
	p = put_key(p, "rec_execcnt"); *p++ = X_U64; p += 2;
	p = put_key(p, "req_pid"); *p++ = X_U64; *(long *)p = getpid(); p += 2;
	p = put_key(p, "port"); *p++ = X_SEND;
	*len = (unsigned)((char *)p - (char *)(len + 1));
	r.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
	r.h.msgh_remote_port = rq->msgh_remote_port; r.h.msgh_id = REPLY_ID;
	r.h.msgh_size = (unsigned)((char *)p - (char *)&r);
	r.b.msgh_descriptor_count = 1;
	r.d.name = svc; r.d.disposition = MACH_MSG_TYPE_COPY_SEND; r.d.type = MACH_MSG_PORT_DESCRIPTOR;
	kern_return_t kr = mach_msg(&r.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, r.h.msgh_size, 0, 0, 0, 0);
	printf("reply_port kr=%d\n", kr);
	if (kr) mach_msg_destroy(&r.h); /* the send-once right was not consumed */
}

static void reply_error(const mach_msg_header_t *rq, long err)
{
	err_reply_t r; memset(&r, 0, sizeof r);
	unsigned *p = r.x, *len;
	*p++ = 0x40585043; *p++ = 5; *p++ = 0xf000; len = p++; *p++ = 3;
	p = put_key(p, "rec_execcnt"); *p++ = X_U64; p += 2;
	p = put_key(p, "req_pid"); *p++ = X_U64; *(long *)p = getpid(); p += 2;
	p = put_key(p, "error"); *p++ = X_I64; *(long *)p = err; p += 2;
	*len = (unsigned)((char *)p - (char *)(len + 1));
	r.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
	r.h.msgh_remote_port = rq->msgh_remote_port; r.h.msgh_id = REPLY_ID;
	r.h.msgh_size = (unsigned)((char *)p - (char *)&r);
	kern_return_t kr = mach_msg(&r.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, r.h.msgh_size, 0, 0, 0, 0);
	printf("reply_error kr=%d\n", kr);
	if (kr) mach_msg_destroy(&r.h); /* the send-once right was not consumed */
}

/* walks the dict that follows the descriptors; returns the "name" string only if it is a bounded, NUL-ended
 * string value (tag 0x9000), never text inside another value. NULL on any malformation. */
static const char *request_name(const char *b, unsigned size)
{
	if (size < 28 || !(((mach_msg_header_t *)b)->msgh_bits & MACH_MSGH_BITS_COMPLEX)) return NULL;
	unsigned nd = *(const unsigned *)(b + 24), off = 28 + 12 * nd;
	if (nd > 4 || off + 24 > size || *(const unsigned *)(b + off) != 0x40585043 || *(const unsigned *)(b + off + 8) != 0xf000) return NULL;
	unsigned count = *(const unsigned *)(b + off + 16), end = off + 20 + *(const unsigned *)(b + off + 12) - 4;
	off += 20;
	if (end > size) return NULL;
	for (unsigned i = 0; i < count && off + 8 <= end; i++) {
		const char *k = b + off; unsigned kl = 0;
		while (off + kl < end && k[kl]) kl++;
		if (off + kl >= end) return NULL;
		off = (off + kl + 1 + 3) & ~3u;
		if (off + 4 > end) return NULL;
		unsigned tag = *(const unsigned *)(b + off); off += 4;
		unsigned len = tag == 0x4000 || tag == 0x3000 ? 8 : tag == 0xa000 ? 16 : tag == 0xd000 ? 0 : tag == 0x9000 ? 0 : ~0u;
		if (len == ~0u) return NULL;
		if (tag == 0x9000) {
			if (off + 4 > end) return NULL;
			unsigned sl = *(const unsigned *)(b + off); off += 4;
			if (sl == 0 || sl > end - off || b[off + sl - 1]) return NULL;
			if (!strcmp(k, "name")) return b + off;
			len = (sl + 3) & ~3u;
		}
		if (len > end - off) return NULL;
		off += len;
	}
	return NULL;
}

static void show(const char *s) { for (; *s; s++) putchar(*s >= 32 && *s < 127 ? *s : '?'); }

int main(int argc, char **argv)
{
	mach_port_t P, Q, set, real = bootstrap_port;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &P); mach_port_insert_right(mach_task_self(), P, P, MACH_MSG_TYPE_MAKE_SEND);
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &Q); mach_port_insert_right(mach_task_self(), Q, Q, MACH_MSG_TYPE_MAKE_SEND);
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_PORT_SET, &set);
	mach_port_move_member(mach_task_self(), P, set); mach_port_move_member(mach_task_self(), Q, set);
	posix_spawnattr_t at; posix_spawnattr_init(&at);
	if (posix_spawnattr_setspecialport_np(&at, P, TASK_BOOTSTRAP_PORT)) return 2;
	pid_t pid;
	if (posix_spawn(&pid, argv[1], NULL, &at, argv + 1, environ)) return 3;
	int done = 0;
	static union { mach_msg_header_t h; char b[65536]; } m;
	while (!done) {
		kern_return_t kr = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, set, 300, 0);
		if (kr == MACH_RCV_TIMED_OUT) { int st; done = waitpid(pid, &st, WNOHANG) == pid; if (done) printf("guest_exit=%d\n", WEXITSTATUS(st)); continue; }
		if (kr) { printf("rcv kr=%x\n", kr); continue; } /* e.g. too large: the message is already dropped, keep serving */
		int replied = 0;
		if (m.h.msgh_id == LOOKUP_ID) {
			const char *name = request_name(m.b, m.h.msgh_size);
			printf("lookup name="); show(name ? name : "(none)"); printf("\n");
			if (name && !strcmp(name, "darling.test.echo")) reply_port(&m.h, Q);
			else {
				mach_port_t found = MACH_PORT_NULL;
				kern_return_t bk = name ? bootstrap_look_up(real, name, &found) : BOOTSTRAP_UNKNOWN_SERVICE;
				if (bk == 0) { reply_port(&m.h, found); mach_port_deallocate(mach_task_self(), found); } else reply_error(&m.h, bk);
			}
			replied = 1;
		} else printf("queue_msg id=%x on_echo=%d\n", m.h.msgh_id, m.h.msgh_local_port == Q);
		if (!replied && m.h.msgh_remote_port) mach_port_deallocate(mach_task_self(), m.h.msgh_remote_port);
		m.h.msgh_bits &= MACH_MSGH_BITS_COMPLEX; m.h.msgh_remote_port = m.h.msgh_local_port = MACH_PORT_NULL;
		mach_msg_destroy(&m.h); /* only the descriptors are left to release */
	}
	return 0;
}
