// SPDX-License-Identifier: GPL-3.0-only
// dh-provider part 1: check-in, service and connection ports, notifications and teardown. Part 2 adds the schema details,
// version, caps and the DH_TEST gate at the marked call site. Host code: no arch assumptions, one serial queue, so no locks.
#include "dh_bootstrap_raw.h"
#include "dh_proto.h"
#include <dispatch/dispatch.h>
#include <mach/notify.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_CONNS = 64, RCV_MAX = 4096 };

struct conn {
	int used, dying, pending; // pending: cancel handlers still to run
	mach_port_t port, notify, client; // our receive rights, and our send right to the client's port
	uint32_t id, flags;
	const char *reason;
	dispatch_source_t src, nsrc;
};
static struct conn conns[MAX_CONNS];
static uint32_t next_id = 1, provider_mode;
static mach_port_t service;
static dispatch_source_t service_src, signal_src; // kept reachable for the life of the process

static int nconns(void) { int n = 0; for (int i = 0; i < MAX_CONNS; i++) n += conns[i].used; return n; }

static int nports(void)
{
	mach_port_name_array_t names; mach_port_type_array_t types; mach_msg_type_number_t nn = 0, nt = 0;
	if (mach_port_names(mach_task_self(), &names, &nn, &types, &nt)) return -1;
	vm_deallocate(mach_task_self(), (vm_address_t)names, nn * sizeof *names);
	vm_deallocate(mach_task_self(), (vm_address_t)types, nt * sizeof *types);
	return (int)nn;
}

typedef union { mach_msg_header_t h; char b[RCV_MAX + sizeof(mach_msg_audit_trailer_t)]; } rcv_t;

// One message or NULL. The audit trailer is requested so 2b can read the sender's pid and pidversion from it.
static mach_msg_header_t *receive(rcv_t *m, mach_port_t port)
{
	kern_return_t kr = mach_msg(&m->h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
	                            0, sizeof *m, port, 0, MACH_PORT_NULL);
	return kr ? NULL : &m->h; // too large: the kernel already destroyed it
}

// Port class and exact size, complex bit and descriptor count from the one schema table. 2b adds descriptor type checks.
static int schema_ok(const mach_msg_header_t *h, uint32_t port_class)
{
	const dh_msg_schema *s = dh_schema_find(h->msgh_id);
	if (!s || s->port_class != port_class || h->msgh_size != s->size || !(h->msgh_bits & MACH_MSGH_BITS_COMPLEX) != !s->complex) return 0;
	return !s->n_desc || ((const mach_msg_body_t *)(h + 1))->msgh_descriptor_count == s->n_desc;
}

// The reply right must be a send-once right the sender made for us; otherwise nothing is sent and -1 is returned. Once a send is
// tried the right is cleared in req, so the caller's mach_msg_destroy never frees it twice.
static int reply_to(mach_msg_header_t *r, mach_msg_header_t *req, int32_t id, uint32_t size)
{
	if (MACH_MSGH_BITS_REMOTE(req->msgh_bits) != MACH_MSG_TYPE_PORT_SEND_ONCE) return -1;
	r->msgh_bits = (r->msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
	r->msgh_size = size; r->msgh_remote_port = req->msgh_remote_port; r->msgh_local_port = MACH_PORT_NULL; r->msgh_voucher_port = MACH_PORT_NULL; r->msgh_id = id;
	kern_return_t kr = mach_msg(r, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (kr == MACH_SEND_TIMED_OUT || kr == MACH_SEND_INTERRUPTED) mach_msg_destroy(r); // not consumed
	mach_port_type_t ty;
	if (kr && !mach_port_type(mach_task_self(), req->msgh_remote_port, &ty)) mach_port_deallocate(mach_task_self(), req->msgh_remote_port); // still ours after any error, INVALID_DEST included
	req->msgh_remote_port = MACH_PORT_NULL;
	return kr ? -1 : 0;
}

static void drop_port(mach_port_t p) { if (p != MACH_PORT_NULL) mach_port_mod_refs(mach_task_self(), p, MACH_PORT_RIGHT_RECEIVE, -1); }

static void finish_cancel(struct conn *c)
{
	if (--c->pending) return;
	if (c->src) dispatch_release(c->src);
	if (c->nsrc) dispatch_release(c->nsrc);
	// Our send right holds one user reference. If the client died, each dead-name notification generated for it adds one more
	// to the dead name, whether the message is queued, already read, or still in flight, so release until the name is gone.
	// Doing it before the notify port is destroyed also cancels the request, so nothing new is generated afterwards.
	if (c->client != MACH_PORT_NULL) for (int i = 0; i < 8 && !mach_port_deallocate(mach_task_self(), c->client); i++) ;
	rcv_t m;
	for (mach_msg_header_t *h; (h = receive(&m, c->notify)); ) mach_msg_destroy(h); // queued notices carry nothing more to release
	drop_port(c->port); drop_port(c->notify);
	c->used = 0;
	fprintf(stderr, "dh-provider: teardown conn=%u reason=%s conns=%d ports=%d\n", c->id, c->reason, nconns(), nports());
}

// Cancel handlers destroy the ports, because a dispatch source must be cancelled before its port goes away.
static void teardown(struct conn *c, const char *reason)
{
	if (!c->used || c->dying) return;
	c->dying = 1; c->reason = reason; c->pending = (c->src != NULL) + (c->nsrc != NULL);
	if (!c->pending) { c->pending = 1; finish_cancel(c); return; }
	if (c->src) dispatch_source_cancel(c->src);
	if (c->nsrc) dispatch_source_cancel(c->nsrc);
}

static void on_conn_msg(struct conn *c)
{
	rcv_t m; mach_msg_header_t *h = receive(&m, c->port);
	if (!h || c->dying) { if (h) mach_msg_destroy(h); return; }
	if (!schema_ok(h, DH_PORT_CONNECTION)) { mach_msg_destroy(h); return; }
	if (h->msgh_id == DH_MSG_DISCONNECT) { mach_msg_destroy(h); teardown(c, "disconnect"); }
}

// Only the kernel can reach this port: no send right to it exists, only the send-once rights of our two requests.
static void on_notify_msg(struct conn *c)
{
	rcv_t m; mach_msg_header_t *h = receive(&m, c->notify);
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

// A reply with no connection port: an error status. The port descriptor stays so the reply keeps one fixed layout.
static void refuse(mach_msg_header_t *h, int32_t status)
{
	dh_msg_connect_reply r = { 0 };
	r.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; r.b.msgh_descriptor_count = 1;
	r.conn = (mach_msg_port_descriptor_t){ .name = MACH_PORT_NULL, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	r.body = (dh_connect_reply_body){ status, DH_API_VERSION, provider_mode };
	reply_to(&r.h, h, DH_MSG_CONNECT_REPLY, sizeof r);
}

static void drop_source(dispatch_source_t d) { if (d) { dispatch_source_cancel(d); dispatch_activate(d); dispatch_release(d); } } // never activated: cancel first

static void on_connect(mach_msg_header_t *h)
{
	dh_msg_connect *q = (dh_msg_connect *)h;
	mach_port_t client = q->client.name;
	if (q->client.type != MACH_MSG_PORT_DESCRIPTOR || q->client.disposition != MACH_MSG_TYPE_PORT_SEND || !MACH_PORT_VALID(client)) return; // the caller destroys the message
	// 2b: version, caps (global and per pid, from the audit trailer) and the DH_TEST gate go here. A non-zero status replies
	// with no connection port; the client right is then released and no slot is used.
	struct conn *c = NULL;
	// A second dead-name request on the same name would replace the first and tear the first connection down.
	for (int i = 0; i < MAX_CONNS; i++) if (conns[i].used && conns[i].client == client) { refuse(h, DH_E_INVAL); return; }
	for (int i = 0; i < MAX_CONNS && !c; i++) if (!conns[i].used) c = &conns[i];
	if (!c) { refuse(h, DH_E_LIMIT); return; }
	struct conn n = { 0 };
	mach_port_t t = mach_task_self(), prev = MACH_PORT_NULL;
	int ok = !mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &n.port);
	ok = ok && !mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &n.notify);
	if (ok) { n.src = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, n.port, 0, dispatch_get_main_queue()); n.nsrc = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, n.notify, 0, dispatch_get_main_queue()); }
	if (!ok || !n.src || !n.nsrc) { drop_source(n.src); drop_source(n.nsrc); drop_port(n.port); drop_port(n.notify); refuse(h, DH_E_LIMIT); return; }
	*c = n;
	c->used = 1; c->id = next_id++; c->flags = q->body.flags; c->client = client; h->msgh_bits &= ~MACH_MSGH_BITS_COMPLEX; // the right is ours now
	dispatch_source_set_event_handler(c->src, ^{ on_conn_msg(c); });
	dispatch_source_set_event_handler(c->nsrc, ^{ on_notify_msg(c); });
	dispatch_source_set_cancel_handler(c->src, ^{ finish_cancel(c); });
	dispatch_source_set_cancel_handler(c->nsrc, ^{ finish_cancel(c); });
	dispatch_resume(c->src); dispatch_resume(c->nsrc);
	// No-senders is armed with sync = 1 before the reply's MAKE_SEND, and we keep no send right to the connection port.
	kern_return_t k1 = mach_port_request_notification(t, c->port, MACH_NOTIFY_NO_SENDERS, 1, c->notify, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev);
	if (prev != MACH_PORT_NULL) mach_port_deallocate(t, prev);
	prev = MACH_PORT_NULL;
	kern_return_t k2 = mach_port_request_notification(t, client, MACH_NOTIFY_DEAD_NAME, 0, c->notify, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev);
	if (prev != MACH_PORT_NULL) mach_port_deallocate(t, prev);
	mach_port_type_t ty = 0;
	if (mach_port_type(t, client, &ty) || (ty & MACH_PORT_TYPE_DEAD_NAME)) { teardown(c, "client already dead"); return; }
	if (k1 || k2) { teardown(c, "notification request failed"); refuse(h, DH_E_LIMIT); return; }
	dh_msg_connect_reply r = { 0 };
	r.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; r.b.msgh_descriptor_count = 1;
	r.conn = (mach_msg_port_descriptor_t){ .name = c->port, .disposition = MACH_MSG_TYPE_MAKE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	r.body = (dh_connect_reply_body){ 0, DH_API_VERSION, provider_mode }; // status 0 until 2b's admission fills it
	if (reply_to(&r.h, h, DH_MSG_CONNECT_REPLY, sizeof r)) teardown(c, "reply failed");
}

static void on_service_msg(void)
{
	rcv_t m; mach_msg_header_t *h = receive(&m, service);
	if (!h) return;
	if (!schema_ok(h, DH_PORT_SERVICE)) { mach_msg_destroy(h); return; }
	if (h->msgh_id == DH_MSG_PING) {
		dh_msg_ping_reply r = { 0 };
		reply_to(&r.h, h, DH_MSG_PING_REPLY, sizeof r);
		mach_msg_destroy(h);
	} else if (h->msgh_id == DH_MSG_CONNECT) {
		on_connect(h);
		mach_msg_destroy(h); // what is left: a reply right nobody used, and the client right if the connection was refused
	} else mach_msg_destroy(h); // TEST_DRIVER is 2b's
}

int main(int argc, char **argv)
{
	int test = 0, offscreen = 0;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--test")) test = 1; else if (!strcmp(argv[i], "--offscreen")) offscreen = 1;
		else { fprintf(stderr, "usage: dh-provider [--test] [--offscreen]\n"); return 2; }
	}
	// The client library must refuse any mode bit it did not ask for (task 3), so a production client never attaches to a test provider.
	provider_mode = (test ? DH_MODE_TEST | DH_MODE_OFFSCREEN : 0) | (offscreen ? DH_MODE_OFFSCREEN : 0);
	mach_port_t bs;
	if (task_get_special_port(mach_task_self(), TASK_BOOTSTRAP_PORT, &bs)) return 3;
	int32_t rc = dh_bs_check_in(bs, test ? "org.darlinghq.host.test" : "org.darlinghq.host", &service);
	if (rc) { fprintf(stderr, "dh-provider: check-in failed rc=%d\n", rc); return 3; }
	signal(SIGUSR1, SIG_IGN);
	signal_src = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGUSR1, 0, dispatch_get_main_queue());
	dispatch_source_set_event_handler(signal_src, ^{ fprintf(stderr, "dh-provider: stats conns=%d ports=%d\n", nconns(), nports()); });
	dispatch_resume(signal_src);
	service_src = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, service, 0, dispatch_get_main_queue());
	dispatch_source_set_event_handler(service_src, ^{ on_service_msg(); });
	dispatch_resume(service_src);
	fprintf(stderr, "dh-provider: up mode=%u ports=%d\n", provider_mode, nports());
	dispatch_main();
}
