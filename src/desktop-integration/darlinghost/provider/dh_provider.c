// SPDX-License-Identifier: GPL-3.0-only
// dh-provider: check-in, service and connection ports, notifications and teardown, version, caps and the DH_TEST gate. Channels: dh_channel.c.
// Host code: no arch assumptions, one serial queue, so no locks.
#include "dh_bootstrap_raw.h"
#include "dh_regport.h"
#include "dh_pbell.h"
#include <servers/bootstrap.h>
#include "dh_channel_core.h"
#include "dh_log.h"
#ifdef DH_ONSCREEN // the provider with the window kind (tools/build_host.sh); the tests add the kind themselves
#include "window/dh_window_draw.h"
#include "window/dh_window_menu.h"
#include "window/dh_window_screen.h"
#endif
#include "dh_proto.h"
#include <dispatch/dispatch.h>
#include <ctype.h>
#include <errno.h>
#include <libproc.h>
#include <mach/notify.h>
#include <pthread.h>
#include <time.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <unistd.h>

// SLOTS: a dying connection holds a slot until teardown ends but does not count against the 64. With a slow close that can take long, so there
// is one slot for each channel that can be closing: a create and disconnect loop runs into the channel cap, not into other guests' connects.
enum { MAX_CONNS = 64, SLOTS = 2 * MAX_CONNS + DH_CHAN_MAX_TOTAL, MAX_PER_PID = 8 };

struct conn {
	int used, dying, pending, armed; // pending: cancel handlers still to run; armed: the dead-name request was made
	mach_port_t port, notify, client; // our receive rights, and our send right to the client's port
	audit_token_t who; // the process that sent the CONNECT
	dh_chan_owner o; // id, flags and the channels
	int32_t pid;
	const char *reason;
	dispatch_source_t src, nsrc, psrc; // the two ports, and the exit or exec of the client process
};
static struct conn conns[SLOTS];
#ifndef DH_FIRST_CONN_ID
#define DH_FIRST_CONN_ID 1 // like DH_FIRST_HANDLE
#endif
static uint32_t next_id = DH_FIRST_CONN_ID, provider_mode; // an id is never used twice; 0: used up, every CONNECT is refused
static int test_mode, any_connect; // any_connect: a CONNECT has been seen, so the driver can no longer be named
static int32_t driver_pid = -1, driver_pidversion = -1; // -1: not named / not yet bound. Naming happens once.
static mach_port_t service;
static pid_t parent; // the process that started us (dh-run, or the test that hosts machsrv)
static int launcher_gone; // it is gone: no new connection, and we end when the last one is gone
static dispatch_source_t service_src, signal_src, launcher_src; // kept reachable for the life of the process

static int nconns(void) { int n = 0; for (int i = 0; i < SLOTS; i++) n += conns[i].used; return n; }

static int nports(void)
{
	mach_port_name_array_t names; mach_port_type_array_t types; mach_msg_type_number_t nn = 0, nt = 0;
	if (mach_port_names(mach_task_self(), &names, &nn, &types, &nt)) return -1;
	vm_deallocate(mach_task_self(), (vm_address_t)names, nn * sizeof *names);
	vm_deallocate(mach_task_self(), (vm_address_t)types, nt * sizeof *types);
	return (int)nn;
}

typedef union { mach_msg_header_t h; char b[DH_REQUEST_MAX + sizeof(mach_msg_audit_trailer_t)]; } rcv_t;

// One message or NULL. The audit trailer is requested so the sender's pid and pidversion can be read from it.
static mach_msg_header_t *receive(rcv_t *m, mach_port_t port, int *too_large) // too_large: may be NULL
{
	kern_return_t kr = mach_msg(&m->h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
	                            0, sizeof *m, port, 0, MACH_PORT_NULL);
	if (too_large) *too_large = kr == MACH_RCV_TOO_LARGE; // the kernel already destroyed it
	return kr ? NULL : &m->h;
}

static const mach_msg_audit_trailer_t *trailer(const mach_msg_header_t *h) { return (const void *)((const char *)h + ((h->msgh_size + 3) & ~3u)); }
// The sender's pid and pidversion from the audit trailer (val[5], val[7]); false if the trailer is not there.
static int sender(const mach_msg_header_t *h, int32_t *pid, int32_t *pv)
{
	const mach_msg_audit_trailer_t *t = trailer(h);
	if (t->msgh_trailer_type != MACH_MSG_TRAILER_FORMAT_0 || t->msgh_trailer_size < sizeof *t) return 0;
	*pid = (int32_t)t->msgh_audit.val[5]; *pv = (int32_t)t->msgh_audit.val[7];
	return 1;
}

// Port class and exact size, complex bit and descriptor count from the one schema table. Descriptor types are checked by the handlers.
static int schema_ok(const mach_msg_header_t *h, uint32_t port_class)
{
	const dh_msg_schema *s = dh_chan_schema(h->msgh_id);
	if (!s || s->port_class != port_class || (port_class == DH_PORT_CONNECTION ? h->msgh_size < s->size || h->msgh_size > dh_chan_max_size(s) || h->msgh_size % 4 : h->msgh_size != s->size) || !(h->msgh_bits & MACH_MSGH_BITS_COMPLEX) != !s->complex) return 0;
	return !s->n_desc || ((const mach_msg_body_t *)(h + 1))->msgh_descriptor_count == s->n_desc;
}

static void drop_unsent(const mach_msg_header_t *r) // the MOVE_SEND rights of a message the kernel did not take
{
	const mach_msg_body_t *b = (const mach_msg_body_t *)(r + 1); const mach_msg_port_descriptor_t *d = (const mach_msg_port_descriptor_t *)(b + 1);
	for (uint32_t i = 0; (r->msgh_bits & MACH_MSGH_BITS_COMPLEX) && i < b->msgh_descriptor_count; i++)
		if (d[i].disposition == MACH_MSG_TYPE_MOVE_SEND && MACH_PORT_VALID(d[i].name)) mach_port_deallocate(mach_task_self(), d[i].name);
}

int dh_right_alive(mach_port_t p)
{
	mach_port_type_t ty = 0;
	return MACH_PORT_VALID(p) && !mach_port_type(mach_task_self(), p, &ty) && !(ty & MACH_PORT_TYPE_DEAD_NAME);
}

int dh_foreign_right(mach_port_t p)
{
	mach_port_type_t ty = 0;
	return MACH_PORT_VALID(p) && !mach_port_type(mach_task_self(), p, &ty) && !(ty & MACH_PORT_TYPE_RECEIVE);
}

int dh_send_reply(mach_msg_header_t *r, mach_port_t to, int32_t id, uint32_t size)
{
	r->msgh_bits = (r->msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
	r->msgh_size = size; r->msgh_remote_port = to; r->msgh_local_port = MACH_PORT_NULL; r->msgh_voucher_port = MACH_PORT_NULL; r->msgh_id = id;
	// The kernel reports success for a right whose port is already dead, so ask first: an open must know that nobody got its handle.
	kern_return_t kr = !dh_right_alive(to) ? MACH_SEND_INVALID_DEST : mach_msg(r, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL) & ~MACH_MSG_MASK;
	if (!kr) return 0;
	if (kr == MACH_SEND_TIMED_OUT || kr == MACH_SEND_INTERRUPTED) mach_msg_destroy(r); // the kernel put every right back into r, the reply right included
	// A bad right in our own reply: the kernel took the reply right and the descriptors before the bad one but does not say which that was, so
	// the rest leaks rather than being released twice. ports_ok() in dh_channel.c stops a kind's mistake before it gets here.
	else if (kr == MACH_SEND_INVALID_RIGHT || kr == MACH_SEND_INVALID_TYPE) { dh_log_guest("dh-provider: reply %d refused, kr=%#x\n", id, kr); }
	else { drop_unsent(r); if (MACH_PORT_VALID(to)) mach_port_deallocate(mach_task_self(), to); } // nothing was taken
	return -1;
}

int dh_reply_to(mach_msg_header_t *r, mach_msg_header_t *req, int32_t id, uint32_t size)
{
	if (MACH_MSGH_BITS_REMOTE(req->msgh_bits) != MACH_MSG_TYPE_PORT_SEND_ONCE) { drop_unsent(r); return -1; }
	mach_port_t to = req->msgh_remote_port;
	req->msgh_remote_port = MACH_PORT_NULL; // used up below, so the caller's mach_msg_destroy never frees it twice
	return dh_send_reply(r, to, id, size);
}

static void drop_port(mach_port_t p) { if (p != MACH_PORT_NULL) mach_port_mod_refs(mach_task_self(), p, MACH_PORT_RIGHT_RECEIVE, -1); }

// The slot is free once the ports are gone and the last channel has closed, in either order.
static void maybe_free(struct conn *c)
{
	if (c->pending || c->o.n) return;
	c->used = 0;
	dh_log_guest("dh-provider: teardown conn=%u reason=%s conns=%d ports=%d\n", c->o.id, c->reason, nconns(), nports());
	if (launcher_gone && !nconns()) { dh_log("dh-provider: the launcher is gone and the last connection is closed: ending\n"); dh_log_flush(500); _exit(0); }
}
void dh_conn_idle(dh_chan_owner *o) { struct conn *c = (struct conn *)((char *)o - offsetof(struct conn, o)); if (c->dying) maybe_free(c); }

// Our send right holds one user reference. A dead-name request that has fired added one more to the dead name, wherever its message
// is now. Release exactly those: a guest may also have sent this port in a channel request, and then a channel owns references on this name.
static void drop_client(struct conn *c)
{
	mach_port_t prev = MACH_PORT_NULL; int refs = 1;
	if (c->armed) {
		mach_port_request_notification(mach_task_self(), c->client, MACH_NOTIFY_DEAD_NAME, 0, MACH_PORT_NULL, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev);
		if (prev != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), prev); // cancelled in time: it can no longer fire
		else refs = 2;
	}
	while (refs--) mach_port_deallocate(mach_task_self(), c->client);
}

static void finish_cancel(struct conn *c)
{
	if (--c->pending) return;
	if (c->src) dispatch_release(c->src);
	if (c->nsrc) dispatch_release(c->nsrc);
	if (c->psrc) dispatch_release(c->psrc);
	if (c->client != MACH_PORT_NULL) drop_client(c); // before the notify port goes, so the cancelled request's right is still a live one
	rcv_t m;
	for (mach_msg_header_t *h; (h = receive(&m, c->notify, NULL)); ) mach_msg_destroy(h); // queued notices carry nothing more to release
	drop_port(c->port); drop_port(c->notify);
	c->client = c->port = c->notify = MACH_PORT_NULL; // the names may be used again while channels are still closing
	maybe_free(c);
}

// Cancel handlers destroy the ports, because a dispatch source must be cancelled before its port goes away.
static void teardown(struct conn *c, const char *reason)
{
	if (!c->used || c->dying) return;
	c->dying = 1; c->reason = reason; c->pending = (c->src != NULL) + (c->nsrc != NULL) + (c->psrc != NULL);
	dh_chan_close_all(&c->o);
	if (!c->pending) { c->pending = 1; finish_cancel(c); return; }
	if (c->src) dispatch_source_cancel(c->src);
	if (c->nsrc) dispatch_source_cancel(c->nsrc);
	if (c->psrc) dispatch_source_cancel(c->psrc);
}

// The client's notice that the provider ends its connection: one try that never waits, so a full queue loses it and the client then sees
// DH_E_PROVIDER_GONE. Before a teardown the client did not ask for; nothing for a connection that is already ending, so one notice at most.
static void notify_disconnected(struct conn *c)
{
	if (c->dying) return;
	dh_msg_disconnected n = { 0 };
	n.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); n.h.msgh_size = sizeof n; n.h.msgh_remote_port = c->client; n.h.msgh_id = DH_MSG_DISCONNECTED;
	kern_return_t kr = mach_msg(&n.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof n, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (kr == MACH_SEND_TIMED_OUT || kr == MACH_SEND_INTERRUPTED) mach_msg_destroy(&n.h); // the kernel hands the copied right back
}

void dh_conn_policy_disconnect(uint32_t id, int32_t reason)
{
	struct conn *c = NULL;
	for (int i = 0; i < SLOTS; i++) if (conns[i].used && conns[i].o.id == id) c = &conns[i];
	if (!c || c->dying) return;
	dh_log_policy("dh-provider: policy disconnect conn=%u reason=%d\n", id, reason);
	notify_disconnected(c);
	teardown(c, "policy");
}

static void on_conn_msg(struct conn *c)
{
	rcv_t m; mach_msg_header_t *h; void *large = NULL;
	kern_return_t kr = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_LARGE | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
	                            0, sizeof m, c->port, 0, MACH_PORT_NULL);
	h = kr ? NULL : &m.h;
	if (kr == MACH_RCV_TOO_LARGE) { // it is still queued and m says how large it is: only the large request of a kind gets room, and only while it is handled
		uint32_t room = dh_chan_big(), want = m.h.msgh_size; const dh_msg_schema *s;
		if (want <= room && (large = malloc(room + sizeof(mach_msg_audit_trailer_t)))) {
			h = large;
			if (mach_msg(h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, room + sizeof(mach_msg_audit_trailer_t), c->port, 0, MACH_PORT_NULL)) h = NULL;
			else if (!(s = dh_chan_schema(h->msgh_id)) || dh_chan_max_size(s) == s->size) { mach_msg_destroy(h); h = NULL; }
		} else receive(&m, c->port, NULL); // the kernel destroys what does not fit
		if (!h) { free(large); notify_disconnected(c); teardown(c, "malformed message"); return; }
	}
	if (!h || c->dying) { if (h) mach_msg_destroy(h); free(large); return; }
	if (!schema_ok(h, DH_PORT_CONNECTION)) { mach_msg_destroy(h); free(large); notify_disconnected(c); teardown(c, "malformed message"); return; } // a flood of them would cost every client
	int disconnect = h->msgh_id == DH_MSG_DISCONNECT; // CONN_PING is dropped, unless it carries a send-once reply right: the core answers that itself, here, never through a kind
	if (h->msgh_id == DH_MSG_CONN_PING && MACH_MSGH_BITS_REMOTE(h->msgh_bits) == MACH_MSG_TYPE_PORT_SEND_ONCE) { dh_msg_conn_ping_reply r = { 0 }; dh_reply_to(&r.h, h, DH_MSG_CONN_PING_REPLY, sizeof r); }
	int bad = h->msgh_id > DH_ID_CONN_LAST && dh_chan_request(&c->o, h);
	mach_msg_destroy(h); // what is left; a reply right attached to a DISCONNECT or CONN_PING is destroyed, not answered
	free(large);
	if (bad) { notify_disconnected(c); teardown(c, "malformed message"); }
	if (disconnect) teardown(c, "disconnect");
}

// Only the kernel can reach this port: no send right to it exists, only the send-once rights of our two requests.
static void on_notify_msg(struct conn *c)
{
	rcv_t m; mach_msg_header_t *h = receive(&m, c->notify, NULL);
	if (!h) return;
	const char *why = NULL;
	switch (h->msgh_id) {
	case MACH_NOTIFY_DEAD_NAME: why = "dead-name"; break; // the dead name's extra user reference is released in finish_cancel
	case MACH_NOTIFY_NO_SENDERS: why = "no-senders"; break;
	case MACH_NOTIFY_PORT_DELETED: why = "port-deleted"; break;
	case MACH_NOTIFY_SEND_ONCE: why = "send-once"; break;
	}
	mach_msg_destroy(h);
	if (why) teardown(c, why);
}

// The client process is gone. The ports alone do not always tell: a third process may hold both its client port and a right to the connection
// port, and then neither notice comes. When they did fire, their notice is already queued and gives the more exact reason.
static void on_client_exit(struct conn *c) { on_notify_msg(c); teardown(c, "process exit"); }
// The process may have ended, and its pid may belong to another one, before the source watched it: so the sender's audit token is checked
// once the source is in place, and again when the process turns into another program (exec). From then on neither can be missed.
static void on_watch(struct conn *c)
{
	char path[PROC_PIDPATHINFO_MAXSIZE]; errno = 0;
	if (proc_pidpath_audittoken(&c->who, path, sizeof path) <= 0 && errno == ESRCH) on_client_exit(c);
}

// A reply with no connection port: an error status. The port descriptor stays so the reply keeps one fixed layout.
static void refuse(mach_msg_header_t *h, int32_t status)
{
	dh_msg_connect_reply r = { 0 };
	r.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; r.b.msgh_descriptor_count = 1;
	r.conn = (mach_msg_port_descriptor_t){ .name = MACH_PORT_NULL, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	r.body = (dh_connect_reply_body){ status, DH_API_VERSION, provider_mode };
	dh_reply_to(&r.h, h, DH_MSG_CONNECT_REPLY, sizeof r);
}

static void drop_source(dispatch_source_t d) { if (d) { dispatch_source_cancel(d); dispatch_activate(d); dispatch_release(d); } } // never activated: cancel first

static void on_connect(mach_msg_header_t *h)
{
	dh_msg_connect *q = (dh_msg_connect *)h;
	mach_port_t client = q->client.name;
	if (!MACH_PORT_VALID(client)) return; // no name, or MACH_PORT_DEAD (dead on arrival): no answer, the caller destroys the message
	// A send-once right (from a notification request, say) in the port descriptor: DH_E_INVAL, so the client is not left with the notice of a dropped reply
	// right. Any other shape (not a port descriptor, a receive right) stays unanswered, as the hostile cases of h0_provider_test.c expect.
	if (q->client.type == MACH_MSG_PORT_DESCRIPTOR && q->client.disposition == MACH_MSG_TYPE_PORT_SEND_ONCE) { refuse(h, DH_E_INVAL); return; }
	if (q->client.type != MACH_MSG_PORT_DESCRIPTOR || q->client.disposition != MACH_MSG_TYPE_PORT_SEND) return; // the caller destroys the message
	// A non-zero status replies with no connection port; the client right is then released and no slot is used.
	int32_t pid, pv;
	any_connect = 1;
	if (launcher_gone) { refuse(h, DH_E_PROVIDER_GONE); return; } // dh-run is gone: there is no new provider without a new dh-run; the client gets an answer, never a wait
	if (!sender(h, &pid, &pv)) { refuse(h, DH_E_INVAL); return; }
	if (!dh_foreign_right(client)) { refuse(h, DH_E_INVAL); return; } // a port of ours: it would never die before us, and the connection with it
	// We send DH_MSG_DISCONNECTED to this port. A send to a kernel object (memory entry, semaphore, host, task name, clock) kills the sender with
	// EXC_GUARD, so the provider would die for everybody; a port that is dead on arrival has the name MACH_PORT_DEAD and got no answer above (the client sees DH_E_PROVIDER_GONE); one that dies just after the receive is refused here with DH_E_INVAL. Same check as for doorbells.
	if (!dh_bell_target_ok(client)) { refuse(h, DH_E_INVAL); return; }
	if ((q->body.api_version >> 16) != (DH_API_VERSION >> 16)) { refuse(h, DH_E_VERSION); return; } // exact major match
	if (q->body.flags & ~(DH_OFFSCREEN | DH_TEST)) { refuse(h, DH_E_INVAL); return; } // unknown flag bits
	if (driver_pid >= 0 && pid == driver_pid && driver_pidversion < 0) driver_pidversion = pv; // the first CONNECT from the named pid binds its pidversion
	if ((q->body.flags & DH_TEST) && (!test_mode || driver_pid < 0 || pid != driver_pid || pv != driver_pidversion)) { refuse(h, DH_E_INVAL); return; } // only the launcher-named driver, only on a --test provider
	struct conn *c = NULL;
	int mine = 0; // dying slots do not count: an immediate reconnect after DISCONNECT must not see a spurious limit
	for (int i = 0; i < SLOTS; i++) mine += conns[i].used && !conns[i].dying && conns[i].pid == pid;
	if (mine >= MAX_PER_PID) { refuse(h, DH_E_LIMIT); return; }
	// A second dead-name request on the same name would replace the first and tear the first connection down.
	for (int i = 0; i < SLOTS; i++) if (conns[i].used && conns[i].client == client) { refuse(h, DH_E_INVAL); return; }
	int live = 0;
	for (int i = 0; i < SLOTS; i++) live += conns[i].used && !conns[i].dying;
	if (live >= MAX_CONNS || !next_id) { refuse(h, DH_E_LIMIT); return; }
	for (int i = 0; i < SLOTS && !c; i++) if (!conns[i].used) c = &conns[i];
	if (!c) { refuse(h, DH_E_LIMIT); return; }
	struct conn n = { 0 };
	mach_port_t t = mach_task_self(), prev = MACH_PORT_NULL;
	int ok = !mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &n.port);
	ok = ok && !mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &n.notify);
	if (ok) { n.src = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, n.port, 0, dispatch_get_main_queue()); n.nsrc = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, n.notify, 0, dispatch_get_main_queue());
		n.psrc = dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, (uintptr_t)pid, DISPATCH_PROC_EXIT | DISPATCH_PROC_EXEC, dispatch_get_main_queue()); }
	if (!ok || !n.src || !n.nsrc || !n.psrc) { drop_source(n.src); drop_source(n.nsrc); drop_source(n.psrc); drop_port(n.port); drop_port(n.notify); refuse(h, DH_E_LIMIT); return; }
	*c = n;
	c->used = 1; c->o.id = next_id++; c->o.flags = q->body.flags; c->o.pidversion = (uint32_t)pv; c->o.pid = pid; c->pid = pid; c->who = trailer(h)->msgh_audit; c->client = client; h->msgh_bits &= ~MACH_MSGH_BITS_COMPLEX; // the right is ours now
	dispatch_source_set_event_handler(c->src, ^{ on_conn_msg(c); });
	dispatch_source_set_event_handler(c->nsrc, ^{ on_notify_msg(c); });
	dispatch_source_set_event_handler(c->psrc, ^{ if (dispatch_source_get_data(c->psrc) & DISPATCH_PROC_EXIT) on_client_exit(c); else on_watch(c); });
	dispatch_source_set_registration_handler(c->psrc, ^{ on_watch(c); });
	dispatch_source_set_cancel_handler(c->src, ^{ finish_cancel(c); });
	dispatch_source_set_cancel_handler(c->nsrc, ^{ finish_cancel(c); });
	dispatch_source_set_cancel_handler(c->psrc, ^{ finish_cancel(c); });
	dispatch_resume(c->src); dispatch_resume(c->nsrc); dispatch_resume(c->psrc);
	// No-senders is armed with sync = 1 before the reply's MAKE_SEND, and we keep no send right to the connection port.
	kern_return_t k1 = mach_port_request_notification(t, c->port, MACH_NOTIFY_NO_SENDERS, 1, c->notify, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev);
	if (prev != MACH_PORT_NULL) mach_port_deallocate(t, prev);
	prev = MACH_PORT_NULL;
	kern_return_t k2 = mach_port_request_notification(t, client, MACH_NOTIFY_DEAD_NAME, 0, c->notify, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev);
	if (prev != MACH_PORT_NULL) mach_port_deallocate(t, prev);
	c->armed = !k2;
	mach_port_type_t ty = 0;
	if (mach_port_type(t, client, &ty) || (ty & MACH_PORT_TYPE_DEAD_NAME)) { teardown(c, "client already dead"); return; }
	if (k1 || k2) { teardown(c, "notification request failed"); refuse(h, DH_E_LIMIT); return; }
	dh_msg_connect_reply r = { 0 };
	r.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; r.b.msgh_descriptor_count = 1;
	r.conn = (mach_msg_port_descriptor_t){ .name = c->port, .disposition = MACH_MSG_TYPE_MAKE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	r.body = (dh_connect_reply_body){ 0, DH_API_VERSION, provider_mode };
	if (dh_reply_to(&r.h, h, DH_MSG_CONNECT_REPLY, sizeof r)) teardown(c, "reply failed");
}

static void on_launcher_gone(void)
{
	if (launcher_gone) return;
	launcher_gone = 1;
	dh_log("dh-provider: the launcher (our parent process) is gone: no new connections, %d open\n", nconns());
	if (!nconns()) { dh_log("dh-provider: no connection left: ending\n"); dh_log_flush(500); _exit(0); }
}

static void on_service_msg(void)
{
	rcv_t m; mach_msg_header_t *h = receive(&m, service, NULL);
	if (!h) return;
	if (!schema_ok(h, DH_PORT_SERVICE)) { mach_msg_destroy(h); return; }
	if (h->msgh_id == DH_MSG_PING) {
		dh_msg_ping_reply r = { 0 };
		dh_reply_to(&r.h, h, DH_MSG_PING_REPLY, sizeof r);
		mach_msg_destroy(h);
	} else if (h->msgh_id == DH_MSG_CONNECT) {
		on_connect(h);
		mach_msg_destroy(h); // what is left: a reply right nobody used, and the client right if the connection was refused
	} else {
		// The launcher names its test driver once, before any CONNECT, only on a --test provider, and only as our parent
		// (dh-run spawned us and never execs). Anything else is ignored without a reply.
		int32_t pid, pv;
		if (h->msgh_id == DH_MSG_TEST_DRIVER && test_mode && driver_pid < 0 && !any_connect && sender(h, &pid, &pv) && pid == getppid()) {
			int32_t d = (int32_t)((dh_msg_test_driver *)h)->body.driver_pid;
			if (d > 0) { driver_pid = d; dh_log("dh-provider: test driver named pid=%d\n", d); }
		} else if (h->msgh_id == DH_MSG_TEST_DRIVER) dh_log_guest("dh-provider: test driver message ignored\n");
		mach_msg_destroy(h);
	}
}

static int parse_cap(const char *s, uint64_t *out)
{
	char *end; errno = 0;
	if (!isdigit((unsigned char)*s)) return 0;
	unsigned long long v = strtoull(s, &end, 10);
	if (errno || *end) return 0;
	*out = v; return 1;
}

// SIGPIPE must not end the provider: a log line to a pipe whose reader died would. An EMPTY HANDLER, not SIG_IGN: an ignored signal is inherited by
// every program started later, a handler goes back to the default on exec (and write fails with EPIPE, which the log ignores).
static void on_sigpipe(int s) { (void)s; }

int main(int argc, char **argv)
{
	{ struct sigaction pa = { .sa_handler = on_sigpipe, .sa_flags = SA_RESTART }; sigemptyset(&pa.sa_mask); sigaction(SIGPIPE, &pa, 0); } // before the first output
	int test = 0, offscreen = 0, bad = 0, hostcheck = 0, activate = 1; const char *app_name = NULL;
	uint64_t memsize = 0, want_mem = 0, want_conn = 0, want_proc = 0, mem_cap, conn_mem_cap, proc_mem_cap; uint32_t proc_chans = DH_CHAN_MAX_PER_PROC, want_chans = 0; int have_proc = 0, have_chans = 0; size_t sz = sizeof memsize;
	if (sysctlbyname("hw.memsize", &memsize, &sz, NULL, 0) || sz != sizeof memsize) return 3;
	mem_cap = memsize / 4 < (4ull << 30) ? memsize / 4 : (4ull << 30); // provider-wide: min(physical memory / 4, 4 GiB)
	conn_mem_cap = 512ull << 20;
	int have_mem = 0, have_conn = 0, have_log = 0; uint64_t want_log = 0;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--test")) test = 1; else if (!strcmp(argv[i], "--offscreen")) offscreen = 1; else if (!strcmp(argv[i], "--host-check")) hostcheck = 1; else if (!strcmp(argv[i], "--no-activate")) activate = 0; else if (!strcmp(argv[i], "--app-name") && i + 1 < argc) app_name = argv[++i];
		else if (!strcmp(argv[i], "--test-mem-cap") && i + 1 < argc) { have_mem = 1; bad |= !parse_cap(argv[++i], &want_mem); }
		else if (!strcmp(argv[i], "--test-conn-mem-cap") && i + 1 < argc) { have_conn = 1; bad |= !parse_cap(argv[++i], &want_conn); }
		else if (!strcmp(argv[i], "--test-proc-mem-cap") && i + 1 < argc) { have_proc = 1; bad |= !parse_cap(argv[++i], &want_proc); }
		else if (!strcmp(argv[i], "--test-proc-chans") && i + 1 < argc) { uint64_t v = 0; have_chans = 1; bad |= !parse_cap(argv[++i], &v) || v > DH_CHAN_MAX_TOTAL; want_chans = (uint32_t)v; }
		else if (!strcmp(argv[i], "--test-log-burst") && i + 1 < argc) { have_log = 1; bad |= !parse_cap(argv[++i], &want_log); }
		else bad = 1;
	}
	// Test cap overrides exist only with --test, and only lower a cap; the two per process may also be raised, the channels up to the total (256) and the memory up to the provider's total.
	// A --test-mem-cap below 64 KiB leaves a process less than one 16 KiB unit (a quarter of it), so a test with a small total passes --test-proc-mem-cap too.
	if (!bad && (have_mem || have_conn || have_proc || have_chans || have_log) && !test) bad = 1;
	if (!bad && have_log) dh_log_set_burst((double)want_log);
	if (!bad && have_mem && want_mem >= mem_cap) bad = 1;
	if (!bad && have_conn && want_conn >= conn_mem_cap) bad = 1;
	// per client process: a quarter of the total as it is after an override
	uint64_t total = have_mem && !bad ? want_mem : mem_cap;
	proc_mem_cap = total / 4;
	if (!bad && have_proc && want_proc > total) bad = 1; // a test may raise it up to the provider's total, never above
	if (!bad && have_chans && (!want_chans || want_chans > DH_CHAN_MAX_TOTAL)) bad = 1;
	if (bad) { fprintf(stderr, "usage: dh-provider [--test [--test-mem-cap BYTES] [--test-conn-mem-cap BYTES] [--test-log-burst LINES] [--test-proc-mem-cap BYTES] [--test-proc-chans N]] [--offscreen] [--no-activate] [--app-name NAME] [--host-check]\n"); return 2; } // direct: before the service starts
	if (have_mem) mem_cap = want_mem;
	if (have_conn) conn_mem_cap = want_conn;
	if (have_proc) proc_mem_cap = want_proc;
	if (have_chans) proc_chans = want_chans;
	test_mode = test;
	// The client library must refuse any mode bit it did not ask for (task 3), so a production client never attaches to a test provider.
	provider_mode = (test ? DH_MODE_TEST | DH_MODE_OFFSCREEN : 0) | (offscreen ? DH_MODE_OFFSCREEN : 0);
	parent = getppid(); // taken before anything else can take long
	if (dh_chan_init(provider_mode, mem_cap, conn_mem_cap, proc_mem_cap, proc_chans)) return 3;
	// The bootstrap port of this process is the Mac's own. The port to check in on (machsrv's) comes as the launcher's registered port; without
	// it we end here and never check in at launchd in its place.
	mach_port_t bs;
	if (dh_regport_take(&bs)) { fprintf(stderr, "dh-provider: no registered service port, start it with dh-run\n"); return 3; } // direct: before the service starts
	int32_t rc = dh_bs_check_in(bs, test ? "org.darlinghq.host.test" : "org.darlinghq.host", &service);
	mach_port_deallocate(mach_task_self(), bs);
	if (rc) { fprintf(stderr, "dh-provider: check-in failed rc=%d\n", rc); return 3; } // direct: before the service starts
	// --host-check (dh-run passes it): one look-up of a Mac service that machsrv does not offer shows that this process has the Mac's own bootstrap port.
	// Nothing is registered there and the right we get is released at once.
	int host = -1;
	if (hostcheck) { mach_port_t hp = MACH_PORT_NULL; host = bootstrap_look_up(bootstrap_port, "com.apple.system.notification_center", &hp) == KERN_SUCCESS; if (host) mach_port_deallocate(mach_task_self(), hp); }
	// Whoever started us (dh-run, or the test that hosts machsrv) may die without cleaning up (KILL, a crash). Its port is not the thing to watch:
	// a guest can hold a send right to the same port, and one dead-name request on a name replaces the other (measured: a client that sent its own
	// bootstrap port as its client port cancelled ours). The process is: we watch our parent. Gone already (reparented) counts as gone.
	// The rule that makes this work: the process that hosts machsrv starts the provider ITSELF, so it is the direct parent, and neither execs nor forks
	// away afterwards. A parent that is gone before main shows as pid 1 (launchd), which never exits and is not a launcher: that is gone as well.
	if (parent > 1) launcher_src = dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, (uintptr_t)parent, DISPATCH_PROC_EXIT, dispatch_get_main_queue());
	if (launcher_src) { dispatch_source_set_event_handler(launcher_src, ^{ on_launcher_gone(); }); dispatch_resume(launcher_src); }
	if (!launcher_src || getppid() != parent || (kill(parent, 0) && errno == ESRCH)) on_launcher_gone();
	signal(SIGUSR1, SIG_IGN);
	signal_src = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGUSR1, 0, dispatch_get_main_queue());
	dispatch_source_set_event_handler(signal_src, ^{
		char b[1024]; dh_chan_stats(b, sizeof b, test_mode);
		dh_log("dh-provider: stats conns=%d ports=%d %s\n", nconns(), nports(), b);
	});
	dispatch_resume(signal_src);
	service_src = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, service, 0, dispatch_get_main_queue());
	dispatch_source_set_event_handler(service_src, ^{ on_service_msg(); });
	dispatch_resume(service_src);
	dh_log("dh-provider: up mode=%u ports=%d registered=%d host=%d mem_cap=%llu conn_mem_cap=%llu\n", provider_mode, nports(), dh_regport_count(), host, mem_cap, conn_mem_cap);
#ifdef DH_ONSCREEN
	int screen = !(provider_mode & DH_MODE_OFFSCREEN) && dhs_available();
	dhw_set_seam(screen ? &dh_window_screen_seam : &dh_window_draw_seam); // the first message is handled only after this, by the loop below
	if (screen) { dhs_menu_name(app_name); dhs_main(activate); }
#endif
	(void)activate; (void)app_name; // only a provider with windows on the screen has a use for it
	dispatch_main();
}

#include "dh_log.c"
#include "dh_channel.c" // one translation unit, so a build that compiles this file alone (the version test in h0.sh) stays complete
