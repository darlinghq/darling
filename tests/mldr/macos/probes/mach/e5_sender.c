/* SPDX-License-Identifier: GPL-3.0-only */
/* Does a host libSystem client accept launchd's own reply when we send it on? Runs GUEST on our bootstrap port and hands each of
 * its requests to the real launchd (lookups only), with the domain port in the body set to launchd's own: with ours launchd
 * answered error 112 to the names tried. "direct": with the client's own reply right, so launchd sends the reply.
 * "relay": with ours, and we send launchd's reply on with header port fields rewritten only, so the body is the same and the
 * sender is this process. "relay-pid": relay, with the body's req_pid (ours, as launchd saw it) replaced by the client's pid,
 * in case the client compares that. "named" and "given" are relays for the two modes of e5_client: the client's bootstrap port
 * stays launchd's and it names ours in the call, or it has ours and names launchd's. */
#include <mach/mach.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
enum { LOOKUP_ID = 0x400000cf, REPLY_ID = 0x20000000 };
static union { mach_msg_header_t h; char b[8192]; } m, r;

int main(int argc, char **argv)
{
	if (argc < 3) return 2;
	const char *mode = argv[1];
	int named = !strcmp(mode, "named"), given = !strcmp(mode, "given"), patch = !strcmp(mode, "relay-pid");
	int relay = named || given || patch || !strcmp(mode, "relay");
	if (!relay && strcmp(mode, "direct")) return 2;
	const char *base = strrchr(argv[2], '/');
	if (named && strcmp(base ? base + 1 : argv[2], "e5_client")) return 2; /* it keeps launchd's bootstrap port: another guest could register */
	mach_port_t t = mach_task_self(), P, R;
	if (mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &P) || mach_port_insert_right(t, P, P, MACH_MSG_TYPE_MAKE_SEND) ||
		mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &R)) return 2;
	posix_spawnattr_t at;
	posix_spawnattr_init(&at);
	mach_port_t hand = given ? bootstrap_port : P; /* what e5_client names in its call */
	if ((named || given) && mach_ports_register(t, &hand, 1)) return 2;
	if (!named && posix_spawnattr_setspecialport_np(&at, P, TASK_BOOTSTRAP_PORT)) return 2;
	pid_t pid;
	if (posix_spawn(&pid, argv[2], NULL, &at, argv + 2, environ)) return 3;
	for (;;) {
		kern_return_t kr = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, P, 100, 0);
		if (kr == MACH_RCV_TIMED_OUT) { int st; if (waitpid(pid, &st, WNOHANG) == pid) return WIFEXITED(st) ? WEXITSTATUS(st) : 4; continue; }
		if (kr) return 5;
		mach_port_t client = m.h.msgh_remote_port;
		if (m.h.msgh_id != LOOKUP_ID || !client) { fprintf(stderr, "dropped id=%x\n", m.h.msgh_id); mach_msg_destroy(&m.h); continue; } /* nothing but lookups reaches launchd */
		mach_msg_port_descriptor_t *d = (void *)(m.b + 28);
		if (!(m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || ((const mach_msg_body_t *)(m.b + 24))->msgh_descriptor_count != 1 ||
			m.h.msgh_size < 40 || d->type != MACH_MSG_PORT_DESCRIPTOR || d->disposition != MACH_MSG_TYPE_MOVE_SEND) return 9;
		fprintf(stderr, "request domain=%s\n", d->name == bootstrap_port ? "launchd" : d->name == P ? "ours" : "other");
		mach_port_deallocate(t, d->name);
		d->name = bootstrap_port;
		d->disposition = MACH_MSG_TYPE_COPY_SEND;
		m.h.msgh_bits = (m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, relay ? MACH_MSG_TYPE_MAKE_SEND_ONCE : MACH_MSG_TYPE_MOVE_SEND_ONCE);
		m.h.msgh_remote_port = bootstrap_port;
		m.h.msgh_local_port = relay ? R : client;
		m.h.msgh_voucher_port = MACH_PORT_NULL;
		kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, m.h.msgh_size, 0, 0, 2000, 0);
		fprintf(stderr, "forward kr=%x\n", kr);
		if (kr) return 6;
		if (!relay) continue;
		kr = mach_msg(&r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
			0, sizeof r, R, 5000, 0);
		if (kr) return 7;
		if (r.h.msgh_id != REPLY_ID) return 7;
		const mach_msg_audit_trailer_t *tr = (const void *)(r.b + ((r.h.msgh_size + 3) & ~3u));
		fprintf(stderr, "launchd_reply pid=%u euid=%u port=%d\n", tr->msgh_audit.val[5], tr->msgh_audit.val[1], !!(r.h.msgh_bits & MACH_MSGH_BITS_COMPLEX));
		for (unsigned i = 24; i + 20 <= r.h.msgh_size; i += 4) { /* key (8 bytes), u64 tag, value */
			if (memcmp(r.b + i, "req_pid", 8)) continue;
			unsigned long v;
			memcpy(&v, r.b + i + 12, 8);
			if (patch) { v = (unsigned long)pid; memcpy(r.b + i + 12, &v, 8); }
			fprintf(stderr, "req_pid=%s\n", v == (unsigned long)pid ? "client" : v == (unsigned long)getpid() ? "server" : "other");
			break;
		}
		r.h.msgh_bits = (r.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
		r.h.msgh_remote_port = client;
		r.h.msgh_local_port = r.h.msgh_voucher_port = MACH_PORT_NULL;
		kr = mach_msg(&r.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, r.h.msgh_size, 0, 0, 2000, 0);
		fprintf(stderr, "relay kr=%x\n", kr);
		if (kr) return 8;
	}
}
