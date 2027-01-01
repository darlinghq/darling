// SPDX-License-Identifier: GPL-3.0-only
// Client of the job calls: the in-tree libbootstrap.c and the stubs mig made from the in-tree job.defs, linked into this binary.
// It runs only under the test server (test/job_service.c). SAFETY: the real launchd must never get an id 401, 402 or 403. Before
// anything else the client asks its bootstrap port for a sentinel name that carries a nonce only the test server knows, with a
// look-up (id 404, the one call a real launchd may get), and exits 77 unless the port answers it.
#include <bootstrap_priv.h>
#include "job.h"
#include <mach/mach.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <mach-o/dyld.h>
#include <servers/bootstrap.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { REFUSED = 77 };

static int guard_passed;

// The second barrier, for a client built without the check above (a test of the test): it may run only when job_service --decoy
// started it. The decoy leaves its nonce in a pipe that the child inherits; a copy left on disk, started by hand, has none.
static int under_decoy(void)
{
	const char *fd = getenv("MACHSRV_JOB_DECOY_FD"), *nonce = getenv("MACHSRV_JOB_NONCE");
	char buf[64] = "";
	struct stat st;
	int n = fd ? atoi(fd) : -1;
	if (n < 3 || !nonce || fstat(n, &st) || !S_ISFIFO(st.st_mode)) return 0;
	fcntl(n, F_SETFL, O_NONBLOCK);
	ssize_t got = read(n, buf, sizeof buf - 1);
	return got > 0 && !strcmp(buf, nonce);
}

static int is_machsrv(void)
{
	const char *nonce = getenv("MACHSRV_JOB_NONCE");
	mach_port_t bp = bootstrap_port, sp = MACH_PORT_NULL;
	audit_token_t tok;
	uuid_t inst;
	char name[128];
	if (!nonce || !*nonce) return puts("refused: no nonce"), 0;
	snprintf(name, sizeof name, "machsrv.test.%s", nonce);
	if (!bp) return puts("refused: no bootstrap port"), 0;
	// the generated stub, not bootstrap_look_up3: that one may go on to ask for a per-user context, which is another id
	kern_return_t kr = vproc_mig_look_up2(bp, name, &sp, &tok, 0, inst, 0);
	if (kr) return printf("refused: the bootstrap port does not know the sentinel (kr %d)\n", kr), 0;
	mach_port_deallocate(mach_task_self(), sp);
	guard_passed = 1;
	return 1;
}

static int bad;
#define CK(c) do { int ok_ = !!(c); printf("%s: %s\n", ok_ ? "ok" : "FAIL", #c); if (!ok_) bad = 1; } while (0)
enum { SEND_ONCE = 1, PLAIN_SEND = 2, NOWAIT = 16 /* do not wait for a reply that is not coming */ };
static mach_port_t ctl;

static mach_port_t newport(int send) // a receive right, with a send right under the same name when asked
{
	mach_port_t p, t = mach_task_self();
	if (mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &p) || (send && mach_port_insert_right(t, p, p, MACH_MSG_TYPE_MAKE_SEND))) exit(2);
	return p;
}
static int has(mach_port_t p, mach_port_type_t bit) { mach_port_type_t ty; return !mach_port_type(mach_task_self(), p, &ty) && (ty & bit); }

// The number of names in the server's port space: the reply's id.
static int server_names(void)
{
	if (!ctl && bootstrap_look_up(bootstrap_port, "job.test.ctl", &ctl)) return -1;
	union { mach_msg_header_t h; char b[256]; } m;
	mach_port_t rp = newport(0);
	memset(&m, 0, sizeof m);
	m.h = (mach_msg_header_t){ .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE), .msgh_size = sizeof m.h, .msgh_remote_port = ctl, .msgh_local_port = rp, .msgh_id = 1 };
	kern_return_t kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_TIMEOUT, sizeof m.h, sizeof m, rp, 3000, 0);
	mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	return kr ? -1 : (int)m.h.msgh_id;
}

// Sends a request as it stands, with a reply right of the given kind (0: none), and reports what came back: the id of the reply
// (-1: nothing within the wait), its size and, for the 36-byte form, its RetCode.
static int rpc(void *req, unsigned size, int id, int kind, unsigned *rsize, int *code)
{
	int nowait = kind & NOWAIT;
	kind &= ~NOWAIT;
	mach_msg_header_t *h = req;
	mach_port_t rp = kind ? newport(kind == PLAIN_SEND) : MACH_PORT_NULL;
	union { mach_msg_header_t h; char b[512]; } r;
	h->msgh_bits = (h->msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, kind == SEND_ONCE ? MACH_MSG_TYPE_MAKE_SEND_ONCE : kind ? MACH_MSG_TYPE_COPY_SEND : 0);
	h->msgh_remote_port = bootstrap_port;
	h->msgh_local_port = rp;
	h->msgh_id = id;
	if (mach_msg(h, MACH_SEND_MSG, size, 0, 0, 0, 0)) return -2;
	int rid = -1;
	if (kind && !nowait && !mach_msg(&r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof r, rp, kind == SEND_ONCE ? 2000 : 300, 0)) {
		rid = r.h.msgh_id;
		if (rsize) *rsize = r.h.msgh_size;
		if (code) *code = r.h.msgh_size == 36 ? ((int *)&r)[8] : 99999;
		mach_msg_destroy(&r.h);
	}
	if (rp) mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	return rid;
}

// Can a message sent to `to` be received on `rcv`? Proves that two names are one port.
static int same_port(mach_port_t to, mach_port_t rcv)
{
	mach_msg_header_t m = { .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .msgh_size = sizeof m, .msgh_remote_port = to, .msgh_id = 77 };
	union { mach_msg_header_t h; char b[128]; } r;
	return !mach_msg(&m, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof m, 0, 0, 0, 0) && !mach_msg(&r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof r, rcv, 1000, 0) && r.h.msgh_id == 77;
}

static kern_return_t look(const char *n, mach_port_t *p) { return bootstrap_look_up(bootstrap_port, n, p); }
static kern_return_t look_flags(const char *n, mach_port_t *p, uint64_t f) { uuid_t u; return bootstrap_look_up3(bootstrap_port, n, p, 0, u, f); }
static kern_return_t check_in(const char *n, mach_port_t *p, uint64_t f) { return bootstrap_check_in2(bootstrap_port, n, p, f); }
// The XPC form of a look-up, as a public-API client sends it (machsrv's own tests use the same bytes; the host's bootstrap_look_up
// refuses machsrv's answer with 22): the table is the same for both forms. 0 and the right, or the error of the reply.
static kern_return_t xpc_look(const char *n, mach_port_t *p)
{
	static union { mach_msg_header_t h; unsigned w[512]; } m;
	mach_port_t rp = newport(0);
	unsigned *w = m.w + 6, *len, k = (unsigned)strlen(n) + 1;
	memset(&m, 0, sizeof m);
	*w++ = 1; *w++ = 0; *w++ = 0; *w++ = 19u << 16; // one null-port descriptor
	*w++ = 0x40585043; *w++ = 5; *w++ = 0xf000; len = w++; *w++ = 2; // magic, version, dictionary with two keys
	memcpy(w, "name", 5); w += 2; *w++ = 0x9000; *w++ = k; memcpy(w, n, k); w += (k + 3) >> 2;
	// the tag written below is that of an unsigned 64-bit value in the dictionary, a protocol constant
	memcpy(w, "type", 5); w += 2; *w++ = 0x4000; *w++ = 7; *w++ = 0; // arch-lint: not-page
	*len = (unsigned)((char *)w - (char *)(len + 1));
	m.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	m.h.msgh_remote_port = bootstrap_port; m.h.msgh_local_port = rp; m.h.msgh_id = 0x400000cf;
	m.h.msgh_size = (unsigned)((char *)w - (char *)&m);
	kern_return_t kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_TIMEOUT, m.h.msgh_size, sizeof m, rp, 3000, 0);
	mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	if (kr) return kr;
	if (m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) { *p = ((mach_msg_port_descriptor_t *)(m.w + 7))->name; return 0; }
	const char *e = memmem(m.w, m.h.msgh_size, "error", 6);
	return e ? (kern_return_t) * (const long *)(e + 12) : -1;
}
static void drop(mach_port_t p) { if (p) mach_port_mod_refs(mach_task_self(), p, MACH_PORT_RIGHT_RECEIVE, -1), mach_port_deallocate(mach_task_self(), p); }

static void t_in_tree(void)
{
	Dl_info di;
	char me[1024], full[1024];
	uint32_t n = sizeof me;
	void *fns[] = { (void *)bootstrap_look_up3, (void *)bootstrap_check_in2, (void *)bootstrap_register2, (void *)vproc_mig_look_up2, (void *)vproc_mig_check_in2, (void *)vproc_mig_register2 };
	int all = 1;
	_NSGetExecutablePath(me, &n);
	realpath(me, full);
	for (unsigned i = 0; i < sizeof fns / sizeof *fns; i++) all &= dladdr(fns[i], &di) && !strcmp(realpath(di.dli_fname, NULL), full);
	CK(all); // the calls below reach libbootstrap.c and the stubs of this binary
	CK(dlsym(RTLD_NEXT, "bootstrap_look_up3") != (void *)bootstrap_look_up3);
}

static void t_look_up_and_check_in(void)
{
	mach_port_t p = 0, q = 0, r = 0;
	CK(look("job.test.nothing", &p) == BOOTSTRAP_UNKNOWN_SERVICE);
	CK(look("job.test.declared", &p) == 0 && has(p, MACH_PORT_TYPE_SEND)); // known, not checked in: a send right (on demand)
	CK(check_in("job.test.declared", &q, 0) == 0 && has(q, MACH_PORT_TYPE_RECEIVE) && same_port(p, q));
	CK(check_in("job.test.declared", &r, 0) == BOOTSTRAP_SERVICE_ACTIVE);
	CK(look_flags("job.test.declared", &r, BOOTSTRAP_PRIVILEGED_SERVER) == 0); // answered by a process of this user
	mach_port_deallocate(mach_task_self(), r);
	mach_port_t n = 0, m = 0;
	CK(check_in("job.test.strict", &n, BOOTSTRAP_STRICT_CHECKIN) == BOOTSTRAP_UNKNOWN_SERVICE && !n);
	CK(check_in("job.test.new", &n, 0) == 0 && has(n, MACH_PORT_TYPE_RECEIVE)); // an unknown name is created
	CK(look("job.test.new", &m) == 0 && same_port(m, n));
	CK(check_in("job.test.new", &r, 0) == BOOTSTRAP_SERVICE_ACTIVE);
	CK(check_in("job.test.active", &r, 0) == BOOTSTRAP_SERVICE_ACTIVE);
	CK(xpc_look("job.test.new", &r) == 0 && same_port(r, n)); // the XPC form finds what the MIG form made
	CK(xpc_look("job.test.declared", &r) == 0);
	CK(check_in("job.test.pp", &r, BOOTSTRAP_PER_PID_SERVICE) == BOOTSTRAP_NOT_PRIVILEGED);
	CK(look_flags("job.test.new", &r, BOOTSTRAP_PER_PID_SERVICE) == BOOTSTRAP_UNKNOWN_SERVICE); // the global name is not the per-pid one
	drop(n); // the name ends with its port
	CK(look("job.test.new", &r) == BOOTSTRAP_UNKNOWN_SERVICE);
	CK(xpc_look("job.test.new", &r) == BOOTSTRAP_UNKNOWN_SERVICE);
	drop(q);
	CK(look("job.test.declared", &r) == BOOTSTRAP_UNKNOWN_SERVICE);
}

static void t_register(void)
{
	mach_port_t p = newport(1), q = 0, d = newport(1);
	CK(bootstrap_register2(bootstrap_port, "job.test.reg", p, 0) == 0);
	CK(look("job.test.reg", &q) == 0 && same_port(q, p) && xpc_look("job.test.reg", &q) == 0);
	CK(bootstrap_register2(bootstrap_port, "job.test.reg", d, 0) == BOOTSTRAP_SERVICE_ACTIVE);
	CK(check_in("job.test.reg", &q, 0) == BOOTSTRAP_SERVICE_ACTIVE);
	CK(bootstrap_register2(bootstrap_port, "job.test.declared2", d, 0) == BOOTSTRAP_NOT_PRIVILEGED); // not checked in: another job's
	CK(bootstrap_register2(bootstrap_port, "job.test.pp", d, BOOTSTRAP_PER_PID_SERVICE) == BOOTSTRAP_NOT_PRIVILEGED && look("job.test.pp", &q) == BOOTSTRAP_UNKNOWN_SERVICE);
	// a null port: nothing to register on an unknown name, and a name in use stays
	CK(bootstrap_register2(bootstrap_port, "job.test.nul", MACH_PORT_NULL, 0) == 0 && look("job.test.nul", &q) == BOOTSTRAP_UNKNOWN_SERVICE);
	CK(bootstrap_register2(bootstrap_port, "job.test.reg", MACH_PORT_NULL, 0) == BOOTSTRAP_SERVICE_ACTIVE && look("job.test.reg", &q) == 0);
	CK(bootstrap_register2(bootstrap_port, "job.test.declared2", MACH_PORT_NULL, 0) == BOOTSTRAP_NOT_PRIVILEGED);
	mach_port_t dead = newport(1);
	mach_port_mod_refs(mach_task_self(), dead, MACH_PORT_RIGHT_RECEIVE, -1);
	CK(bootstrap_register2(bootstrap_port, "job.test.dead", dead, 0) == BOOTSTRAP_NO_MEMORY && look("job.test.dead", &q) == BOOTSTRAP_UNKNOWN_SERVICE);
	drop(p); // the name ends with its port
	CK(look("job.test.reg", &q) == BOOTSTRAP_UNKNOWN_SERVICE);
	for (int i = 0; i < 70; i++) { // the table holds 64 names: full is 1105, and the right we sent is still ours
		char n[32]; snprintf(n, sizeof n, "job.test.fill%d", i);
		mach_port_t f = newport(1);
		kern_return_t kr = bootstrap_register2(bootstrap_port, n, f, 0);
		if (kr) { CK(kr == BOOTSTRAP_NO_MEMORY && has(f, MACH_PORT_TYPE_RECEIVE)); break; }
		if (i == 69) CK(0 && "the table was never full");
	}
}

// Requests built by hand: what the generated stubs cannot send
static void t_malformed(void)
{
	union { __Request__check_in2_t c; __Request__register2_t r; __Request__look_up2_t l; char b[512]; } q;
	unsigned rs = 0;
	int code = 0, id;
	// wrong size, the complex bit, a name without its NUL: each an error with MIG_BAD_ARGUMENTS in the 36-byte form, id + 100
	memset(&q, 0, sizeof q);
	id = rpc(&q, sizeof q.c - 8, 402, SEND_ONCE, &rs, &code);
	CK(id == 502 && rs == 36 && code == MIG_BAD_ARGUMENTS);
	memset(&q, 0, sizeof q);
	q.c.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX;
	CK(rpc(&q, sizeof q.c, 402, SEND_ONCE, &rs, &code) == 502 && code == MIG_BAD_ARGUMENTS);
	memset(&q, 0, sizeof q);
	memset(q.c.servicename, 'a', sizeof q.c.servicename);
	CK(rpc(&q, sizeof q.c, 402, SEND_ONCE, &rs, &code) == 502 && code == MIG_BAD_ARGUMENTS);
	memset(&q, 0, sizeof q);
	memset(q.l.servicename, 'a', sizeof q.l.servicename);
	CK(rpc(&q, sizeof q.l, 404, SEND_ONCE, &rs, &code) == 504 && code == MIG_BAD_ARGUMENTS);
	memset(&q, 0, sizeof q);
	CK(rpc(&q, sizeof q.l + 4, 404, SEND_ONCE, &rs, &code) == 504 && code == MIG_BAD_ARGUMENTS);
	// 403: not complex, no descriptor or two, a descriptor that is not a port or not a send right
	memset(&q, 0, sizeof q);
	CK(rpc(&q, sizeof q.r, 403, SEND_ONCE, &rs, &code) == 503 && code == MIG_BAD_ARGUMENTS);
	// variant 2 is an out-of-line descriptor: it can sit in a message of the right total size of 184 bytes, and is refused
	for (int variant = 0; variant < 4; variant++) {
		memset(&q, 0, sizeof q);
		q.r.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX;
		q.r.msgh_body.msgh_descriptor_count = variant == 0 ? 0 : variant == 1 ? 2 : 1;
		q.r.serviceport.name = MACH_PORT_NULL;
		q.r.serviceport.disposition = variant == 3 ? MACH_MSG_TYPE_MAKE_SEND_ONCE : MACH_MSG_TYPE_COPY_SEND;
		q.r.serviceport.type = variant == 2 ? MACH_MSG_OOL_DESCRIPTOR : MACH_MSG_PORT_DESCRIPTOR;
		if (variant == 3) q.r.serviceport.name = newport(1); // a send-once right arrives as one, and is released with the request
		CK(rpc(&q, sizeof q.r, 403, SEND_ONCE, &rs, &code) == 503 && code == MIG_BAD_ARGUMENTS);
	}
	// other ids of 400 to 499: MIG_BAD_ID, also for 401 (reboot2), which machsrv does not serve; the others are dropped
	memset(&q, 0, sizeof q);
	int ids[] = { 400, 401, 405, 499 };
	for (unsigned i = 0; i < 4; i++) CK(rpc(&q, 32, ids[i], SEND_ONCE, &rs, &code) == ids[i] + 100 && rs == 36 && code == MIG_BAD_ID);
	CK(rpc(&q, 32, 399, SEND_ONCE, &rs, &code) == 71 && rpc(&q, 32, 500, SEND_ONCE, &rs, &code) == 71); // a send-once notification: the right was destroyed
	// no reply right, and a plain send right in its place: nothing is answered and nothing changes
	memset(&q, 0, sizeof q);
	strcpy(q.c.servicename, "job.test.silent");
	CK(rpc(&q, sizeof q.c, 402, 0, 0, 0) == -1);
	CK(rpc(&q, sizeof q.c, 402, PLAIN_SEND, 0, 0) == -1);
	CK(rpc(&q, 32, 401, PLAIN_SEND, 0, 0) == -1);
	mach_port_t x;
	CK(look("job.test.silent", &x) == BOOTSTRAP_UNKNOWN_SERVICE);
	// the server serves on
	CK(look("job.test.active", &x) == 0);
}

// 1000 rounds of each call leave the server's port space as it was
static void t_leaks(void)
{
	union { __Request__check_in2_t c; __Request__register2_t r; __Request__look_up2_t l; char b[512]; } q;
	mach_port_t x, y;
	int before, after;
	enum { ROUNDS = 1000 };
	struct { const char *what; int kind; } calls[] = { {"look_up hit", 0}, {"look_up miss", 1}, {"check_in new", 2}, {"register", 3}, {"register null", 4}, {"register active", 5}, {"malformed 402", 6}, {"malformed 403", 7},
		{"bad id", 8}, {"plain send reply", 9}, {"no reply", 10}, {"check_in active", 11} };
	look("job.test.active", &x); // the first call may allocate a name of its own
	mach_port_deallocate(mach_task_self(), x);
	for (unsigned c = 0; c < sizeof calls / sizeof *calls; c++) {
		before = server_names();
		for (int i = 0; i < ROUNDS; i++) {
			memset(&q, 0, sizeof q);
			switch (calls[c].kind) {
			case 0: if (!look("job.test.active", &x)) mach_port_deallocate(mach_task_self(), x); break;
			case 1: look("job.test.miss", &x); break;
			case 2: if (!check_in("job.test.leak", &x, 0)) drop(x); break;
			case 3: x = newport(1); bootstrap_register2(bootstrap_port, "job.test.leak", x, 0); drop(x); look("job.test.miss", &y); break;
			case 4: bootstrap_register2(bootstrap_port, "job.test.leak", MACH_PORT_NULL, 0); break;
			case 5: x = newport(1); bootstrap_register2(bootstrap_port, "job.test.active", x, 0); drop(x); break;
			case 6: rpc(&q, 100, 402, SEND_ONCE, 0, 0); break;
			case 7: q.r.Head.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.r.msgh_body.msgh_descriptor_count = 1; q.r.serviceport.name = newport(1); q.r.serviceport.disposition = MACH_MSG_TYPE_MAKE_SEND_ONCE; q.r.serviceport.type = MACH_MSG_PORT_DESCRIPTOR; rpc(&q, sizeof q.r, 403, SEND_ONCE, 0, 0); break;
			case 8: rpc(&q, 32, 405, SEND_ONCE, 0, 0); break;
			case 9: rpc(&q, sizeof q.l, 404, PLAIN_SEND | NOWAIT, 0, 0); break;
			case 10: rpc(&q, sizeof q.l, 404, 0, 0, 0); break;
			case 11: check_in("job.test.active", &x, 0); break;
			}
		}
		look("job.test.miss", &x); // a last call purges the names that died
		after = server_names();
		printf("%s: %s: %d names before, %d after %d rounds\n", before == after ? "ok" : "FAIL", calls[c].what, before, after, ROUNDS);
		if (before != after) bad = 1;
	}
}

int main(void)
{
	setvbuf(stdout, 0, _IOLBF, 0);
	if (!is_machsrv()) return REFUSED;
	if (!guard_passed && !under_decoy()) return puts("refused: the check was removed and this is not the decoy"), REFUSED;
	t_in_tree();
	t_look_up_and_check_in();
	t_register();
	t_malformed();
	t_leaks();
	return bad;
}
