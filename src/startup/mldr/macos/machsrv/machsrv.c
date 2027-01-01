// SPDX-License-Identifier: GPL-3.0-only
#include "machsrv.h"
#include "xpc_lookup.h"
#include <errno.h>
#include <mach/mig_errors.h>
#include <mach/ndr.h>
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
	if (!MACH_PORT_VALID(rp)) return 0; // none, or dead: a client that died while its request was queued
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
	if (!MACH_PORT_VALID(rp)) return 0;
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

// The job calls of upstream liblaunch: ids 402 (check_in2), 403 (register2) and 404 (look_up2) of the MIG subsystem at 400, on the
// same table as the XPC form. The layouts are those mig makes from job.defs, compiled and measured (PROVENANCE, "Mach layer M1b").
// A reply goes out only to a send-once right; a request with none changes nothing, and its right is released by the caller.
// A descriptor that is not a port with a send right is MIG_BAD_ARGUMENTS (mig's own server says MIG_TYPE_ERROR; the contract wins), and an
// empty name is a name like another.
#pragma pack(push, 4)
struct jq_name { mach_msg_header_t h; NDR_record_t ndr; char name[MACHSRV_NAME_LEN]; uint64_t flags; };                  // 402
struct jq_reg { mach_msg_header_t h; mach_msg_body_t body; mach_msg_port_descriptor_t port; NDR_record_t ndr; char name[MACHSRV_NAME_LEN]; uint64_t flags; }; // 403
struct jq_look { mach_msg_header_t h; NDR_record_t ndr; char name[MACHSRV_NAME_LEN]; int pid; unsigned char instance[16]; uint64_t flags; }; // 404
struct jr_err { mach_msg_header_t h; NDR_record_t ndr; int code; };
struct jr_port { mach_msg_header_t h; mach_msg_body_t body; mach_msg_port_descriptor_t port; };
struct jr_in { struct jr_port p; NDR_record_t ndr; unsigned char instance[16]; };
#pragma pack(pop)
_Static_assert(sizeof(struct jq_name) == 168 && sizeof(struct jq_reg) == 184 && sizeof(struct jq_look) == 188, "request sizes of ids 402 to 404");
_Static_assert(sizeof(struct jr_err) == 36 && sizeof(struct jr_port) == 40 && sizeof(struct jr_in) == 64, "reply sizes of ids 402 to 404");
enum { JOB_FIRST = 400, JOB_LAST = 499, JOB_CHECK_IN2 = 402, JOB_REGISTER2 = 403, JOB_LOOK_UP2 = 404 };
enum { MACHSRV_NOT_PRIVILEGED = 1100 /* BOOTSTRAP_NOT_PRIVILEGED */, JOB_PER_PID = 1 << 0, JOB_STRICT_CHECKIN = 1 << 6 };

static void job_send(struct machsrv *s, mach_msg_header_t *req, void *buf, mach_msg_size_t size, int complex)
{
	mach_msg_header_t *h = buf;
	h->msgh_bits = (complex ? MACH_MSGH_BITS_COMPLEX : 0) | MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
	h->msgh_size = size;
	h->msgh_remote_port = req->msgh_remote_port;
	h->msgh_id = req->msgh_id + 100;
	send_reply(s, buf, size);
}

static void job_error(struct machsrv *s, mach_msg_header_t *req, int code)
{
	struct jr_err r = { .ndr = NDR_record, .code = code };
	job_send(s, req, &r, sizeof r, 0);
}

static void job_port(struct machsrv *s, mach_msg_header_t *req, mach_port_t port, mach_msg_type_name_t how, int instance)
{
	struct jr_in r = { .p.body.msgh_descriptor_count = 1, .p.port = { .name = port, .disposition = how, .type = MACH_MSG_PORT_DESCRIPTOR }, .ndr = NDR_record };
	job_send(s, req, &r, instance ? sizeof r : sizeof r.p, 1); // look_up2's reply ends after the descriptor: no NDR, no instance
}

// Returns 1 when the request's reply right was used.
static int job(struct machsrv *s, mach_msg_header_t *m)
{
	int id = m->msgh_id, complex = !!(m->msgh_bits & MACH_MSGH_BITS_COMPLEX), i, ok;
	const char *name = 0;
	uint64_t flags = 0;
	struct jq_reg *reg = (void *)m;
	if (s->log) fprintf(s->log, "job id=%x\n", id);
	purge(s);
	// a reply right that is null or dead (its client died with the request queued: MACH_PORT_DEAD is not 0) leaves all as it was
	if (!MACH_PORT_VALID(m->msgh_remote_port) || MACH_MSGH_BITS_REMOTE(m->msgh_bits) != MACH_MSG_TYPE_PORT_SEND_ONCE) return 0;
	if (id == JOB_CHECK_IN2 && (ok = m->msgh_size == sizeof(struct jq_name) && !complex)) { name = ((struct jq_name *)m)->name; flags = ((struct jq_name *)m)->flags; }
	else if (id == JOB_LOOK_UP2 && (ok = m->msgh_size == sizeof(struct jq_look) && !complex)) { name = ((struct jq_look *)m)->name; flags = ((struct jq_look *)m)->flags; }
	else if (id == JOB_REGISTER2 && (ok = m->msgh_size == sizeof *reg && complex)) {
		ok = reg->body.msgh_descriptor_count == 1 && reg->port.type == MACH_MSG_PORT_DESCRIPTOR && reg->port.disposition == MACH_MSG_TYPE_PORT_SEND;
		name = reg->name; flags = reg->flags;
	} else { job_error(s, m, id == JOB_CHECK_IN2 || id == JOB_LOOK_UP2 || id == JOB_REGISTER2 ? MIG_BAD_ARGUMENTS : MIG_BAD_ID); return 1; }
	if (!ok || !memchr(name, 0, MACHSRV_NAME_LEN)) { job_error(s, m, MIG_BAD_ARGUMENTS); return 1; }
	i = find(s, name);
	if (id == JOB_LOOK_UP2) {
		if (i < 0 || (flags & JOB_PER_PID)) job_error(s, m, MACHSRV_BAD_NAME);
		else job_port(s, m, s->table[i].port, MACH_MSG_TYPE_COPY_SEND, 0);
	} else if (flags & JOB_PER_PID) { // a per-pid name would become a global one: refused (CFMessagePort's per-pid form is the only user)
		job_error(s, m, MACHSRV_NOT_PRIVILEGED);
	} else if (id == JOB_CHECK_IN2) {
		mach_port_t p = MACH_PORT_NULL, t = mach_task_self();
		if (i >= 0 && s->table[i].kind != MS_CHECKIN) job_error(s, m, MACHSRV_ACTIVE);
		else if (i < 0 && (flags & JOB_STRICT_CHECKIN)) job_error(s, m, MACHSRV_BAD_NAME);
		else if (i >= 0) { s->table[i].kind = MS_CHECKED_IN; job_port(s, m, s->table[i].port, MACH_MSG_TYPE_PORT_RECEIVE, 1); }
		else if (s->ntable == MACHSRV_NAMES || mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &p)) job_error(s, m, MACHSRV_NO_ROOM);
		else if (mach_port_insert_right(t, p, p, MACH_MSG_TYPE_MAKE_SEND) || put(s, name, p, MS_CHECKED_IN, 1)) {
			mach_port_mod_refs(t, p, MACH_PORT_RIGHT_RECEIVE, -1);
			job_error(s, m, MACHSRV_NO_ROOM);
		} else job_port(s, m, p, MACH_MSG_TYPE_PORT_RECEIVE, 1); // a name unknown here is created, as launchd does for a job that checks in
	} else { // register2. A null port is a descriptor with name 0: nothing to register, and a name in use stays (launchd asks "active" first)
		mach_port_t port = reg->port.name;
		mach_port_type_t ty;
		if (i >= 0) job_error(s, m, s->table[i].kind == MS_CHECKIN ? MACHSRV_NOT_PRIVILEGED : MACHSRV_ACTIVE);
		else if (!port) job_error(s, m, 0);
		else if (mach_port_type(mach_task_self(), port, &ty) || (ty & MACH_PORT_TYPE_DEAD_NAME) || put(s, name, port, MS_SEND, 1)) job_error(s, m, MACHSRV_NO_ROOM);
		else { reg->port.name = MACH_PORT_NULL; job_error(s, m, 0); } // the table owns the right now
	}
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
	else if (svc && m.h.msgh_id >= JOB_FIRST && m.h.msgh_id <= JOB_LAST) used = job(s, &m.h);
	else if (svc && (m.h.msgh_id == XL_REGISTER_ID || m.h.msgh_id == XL_CHECK_IN_ID)) used = service(s, &m.h);
	else if (!svc && s->on_queue) { s->on_queue(s, &m.h); used = 1; }
	else if (s->log) fprintf(s->log, "ignored id=%x\n", m.h.msgh_id);
	if (!used && MACH_PORT_VALID(m.h.msgh_remote_port)) mach_port_deallocate(mach_task_self(), m.h.msgh_remote_port);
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
