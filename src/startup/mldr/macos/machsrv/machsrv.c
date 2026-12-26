// SPDX-License-Identifier: GPL-3.0-only
#include "machsrv.h"
#include "xpc_lookup.h"
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

int machsrv_init(struct machsrv *s)
{
	memset(s, 0, sizeof *s);
	mach_port_t t = mach_task_self();
	if (mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &s->service)) return -1;
	if (mach_port_insert_right(t, s->service, s->service, MACH_MSG_TYPE_MAKE_SEND)) return -1;
	if (mach_port_allocate(t, MACH_PORT_RIGHT_PORT_SET, &s->set)) return -1;
	return mach_port_move_member(t, s->service, s->set) ? -1 : 0;
}

static int find(struct machsrv *s, const char *name)
{
	for (int i = 0; i < s->ntable; i++)
		if (!strcmp(s->table[i].name, name)) return i;
	return -1;
}

static int put(struct machsrv *s, const char *name, mach_port_t port, enum machsrv_kind kind, int owned)
{
	if (s->ntable == MACHSRV_NAMES || strlen(name) >= MACHSRV_NAME_LEN) return -1;
	strcpy(s->table[s->ntable].name, name);
	s->table[s->ntable].port = port;
	s->table[s->ntable].kind = kind;
	s->table[s->ntable++].owned = owned;
	return 0;
}

// Drops the entries whose right has become a dead name (its receive right is gone), releasing what the table holds. Checked on
// access instead of with notifications, so there is no extra port to leak and nothing to deadlock in the receive loop.
static void purge(struct machsrv *s)
{
	mach_port_type_t ty;
	for (int i = 0; i < s->ntable;) {
		if (!mach_port_type(mach_task_self(), s->table[i].port, &ty) && !(ty & MACH_PORT_TYPE_DEAD_NAME)) { i++; continue; }
		if (s->log) fprintf(s->log, "purge name=%s\n", s->table[i].name);
		if (s->table[i].owned) mach_port_deallocate(mach_task_self(), s->table[i].port);
		s->table[i] = s->table[--s->ntable];
	}
}

int machsrv_add(struct machsrv *s, const char *name, mach_port_t port) { return put(s, name, port, MS_SEND, 0); }

mach_port_t machsrv_declare(struct machsrv *s, const char *name)
{
	mach_port_t t = mach_task_self(), p;
	if (find(s, name) >= 0 || s->ntable == MACHSRV_NAMES || strlen(name) >= MACHSRV_NAME_LEN) return MACH_PORT_NULL;
	if (mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &p)) return MACH_PORT_NULL;
	if (mach_port_insert_right(t, p, p, MACH_MSG_TYPE_MAKE_SEND) || put(s, name, p, MS_CHECKIN, 1)) { mach_port_mod_refs(t, p, MACH_PORT_RIGHT_RECEIVE, -1); return MACH_PORT_NULL; }
	return p;
}

int machsrv_watch(struct machsrv *s, mach_port_t rcv) { return mach_port_move_member(mach_task_self(), rcv, s->set) ? -1 : 0; }

int machsrv_spawn(struct machsrv *s, char *const argv[], pid_t *pid)
{
	posix_spawnattr_t at;
	if (posix_spawnattr_init(&at)) return -1;
	int rc = posix_spawnattr_setspecialport_np(&at, s->service, TASK_BOOTSTRAP_PORT);
	if (!rc) rc = posix_spawn(pid, argv[0], NULL, &at, argv, environ);
	posix_spawnattr_destroy(&at);
	return rc ? -1 : 0;
}

static void send_reply(struct machsrv *s, void *buf, unsigned size)
{
	mach_msg_header_t *h = buf;
	if (!size) return;
	kern_return_t kr = mach_msg(h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, 0, 0, 0);
	if (s->log) fprintf(s->log, "reply kr=%x\n", kr);
	if (kr) mach_msg_destroy(h); // the send-once right was not consumed
}

static void show(FILE *f, const char *s, unsigned n)
{
	for (unsigned i = 0; i < n && i < 64; i++) fputc(s[i] >= 32 && s[i] < 127 ? s[i] : '?', f);
}

// Returns 1 when the request's reply right was used (sent or destroyed with the reply).
static int lookup(struct machsrv *s, mach_msg_header_t *m)
{
	const char *name = 0;
	unsigned len = 0, rp = m->msgh_remote_port;
	enum xl_status st = xl_parse_lookup(m, m->msgh_size, &name, &len);
	unsigned char reply[512];
	purge(s);
	if (s->log) {
		fprintf(s->log, "lookup status=%d name=", st);
		if (st == XL_OK) show(s->log, name, len); else fputs("(none)", s->log);
		fputc('\n', s->log);
	}
	if (!rp) return 0;
	mach_port_t found = MACH_PORT_NULL;
	if (st == XL_OK && find(s, name) >= 0) found = s->table[find(s, name)].port;
	mach_port_t proxied = MACH_PORT_NULL;
	if (!found && st == XL_OK) found = proxied = machsrv_proxy(s, name);
	send_reply(s, reply, found ? xl_reply_ok(reply, sizeof reply, rp, found, getpid()) : xl_reply_error(reply, sizeof reply, rp, MACHSRV_BAD_NAME, getpid()));
	if (proxied) {
		mach_port_urefs_t refs = 0;
		mach_port_deallocate(mach_task_self(), proxied);
		mach_port_get_refs(mach_task_self(), proxied, MACH_PORT_RIGHT_SEND, &refs); // 0 once released; a leak shows as growth
		if (s->log) fprintf(s->log, "proxy refs=%u\n", refs);
	}
	return 1;
}

// Register and check_in. Returns 1 when the request's reply right was used. Replies are ours (PROVENANCE): an error code or, for
// check_in, the receive right moved out; the stored send right stays so later lookups work.
static int service(struct machsrv *s, mach_msg_header_t *m)
{
	int reg = m->msgh_id == XL_REGISTER_ID;
	const char *name = 0;
	unsigned len = 0, port = 0, rp = m->msgh_remote_port;
	enum xl_status st = xl_parse_service(m, m->msgh_size, reg, &name, &len, &port);
	unsigned char reply[512];
	purge(s);
	long err = st == XL_OK ? 0 : MACHSRV_BAD_NAME;
	int i = st == XL_OK ? find(s, name) : -1;
	if (s->log) {
		fprintf(s->log, "%s status=%d name=", reg ? "register" : "check_in", st);
		if (st == XL_OK) show(s->log, name, len); else fputs("(none)", s->log);
		fputc('\n', s->log);
	}
	if (!rp) return 0;
	unsigned size = 0;
	if (st != XL_OK) err = MACHSRV_BAD_NAME;
	else if (reg && i >= 0) err = MACHSRV_NAME_IN_USE;
	else if (reg && put(s, name, port, MS_SEND, 1)) err = len >= MACHSRV_NAME_LEN ? MACHSRV_BAD_NAME : MACHSRV_NO_ROOM;
	else if (reg) ((mach_msg_port_descriptor_t *)((char *)m + 28))->name = MACH_PORT_NULL; // the table owns the right now
	else if (i < 0 || s->table[i].kind == MS_SEND) err = MACHSRV_BAD_NAME;
	else if (s->table[i].kind == MS_CHECKED_IN) err = MACHSRV_ACTIVE;
	else {
		s->table[i].kind = MS_CHECKED_IN; // moved out, or destroyed with the reply if it cannot be sent
		size = xl_reply_right(reply, sizeof reply, rp, s->table[i].port, MACH_MSG_TYPE_MOVE_RECEIVE, getpid());
	}
	if (!size) size = xl_reply_error(reply, sizeof reply, rp, err, getpid());
	send_reply(s, reply, size);
	return 1;
}

kern_return_t machsrv_step(struct machsrv *s, unsigned ms)
{
	static union { mach_msg_header_t h; char b[MACHSRV_RCV_MAX]; } m;
	kern_return_t kr = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, s->set, ms, 0);
	if (kr == MACH_RCV_TIMED_OUT) return kr;
	if (kr) { if (s->log) fprintf(s->log, "rcv kr=%x\n", kr); return kr; } // e.g. too large: already dropped, keep serving
	int used = 0;
	int svc = m.h.msgh_local_port == s->service;
	if (svc && m.h.msgh_id == XL_LOOKUP_ID) used = lookup(s, &m.h);
	else if (svc && (m.h.msgh_id == XL_REGISTER_ID || m.h.msgh_id == XL_CHECK_IN_ID)) used = service(s, &m.h);
	else if (!svc && s->on_queue) { s->on_queue(s, &m.h); used = 1; }
	else if (s->log) fprintf(s->log, "ignored id=%x\n", m.h.msgh_id);
	if (!used && m.h.msgh_remote_port) mach_port_deallocate(mach_task_self(), m.h.msgh_remote_port);
	m.h.msgh_bits &= MACH_MSGH_BITS_COMPLEX;
	m.h.msgh_remote_port = m.h.msgh_local_port = MACH_PORT_NULL;
	mach_msg_destroy(&m.h); // only the descriptors are left to release
	return KERN_SUCCESS;
}

int machsrv_serve_many(struct machsrv *s, const pid_t *pids, int count, int *statuses, void (*on_reap)(int))
{
	if (!s || count < 0 || count > MACHSRV_MAX_CHILDREN || (count > 0 && (!pids || !statuses))) return -1;
	for (int i = 0; i < count; i++) if (pids[i] <= 0) return -1;
	sigset_t blk, old;
	if (on_reap) {
		sigemptyset(&blk);
		sigaddset(&blk, SIGTERM);
		sigaddset(&blk, SIGINT);
	}
	int done[MACHSRV_MAX_CHILDREN] = {0};
	int remaining = count;
	while (remaining > 0) {
		machsrv_step(s, 50);
		for (int i = 0; i < count; i++) {
			if (done[i]) continue;
			pid_t pid = pids[i];
			int *status = &statuses[i];
			if (on_reap) {
				siginfo_t si = {0};
				if (waitid(P_PID, (id_t)pid, &si, WEXITED | WNOHANG | WNOWAIT) != 0) {
					if (errno == EINTR) continue;
					return -1;
				}
				if (si.si_pid != pid) continue;
				sigprocmask(SIG_BLOCK, &blk, &old);
				on_reap(i);
			}
			pid_t w = waitpid(pid, status, WNOHANG);
			if (on_reap) sigprocmask(SIG_SETMASK, &old, 0);
			if (w == pid) { done[i] = 1; remaining--; }
			else if (w < 0 && errno != EINTR) return -1;
		}
	}
	return 0;
}

int machsrv_serve(struct machsrv *s, pid_t pid, int *status)
{
	return machsrv_serve_many(s, &pid, 1, status, 0);
}
