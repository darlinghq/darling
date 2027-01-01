// SPDX-License-Identifier: GPL-3.0-only
// dh_channel: the core side of dh_channel.h. Kinds, handles, dispatch, caps and the life of a channel.
// Everything here belongs to the control queue (the main queue), so there are no locks. The two calls a kind may make from any
// thread keep to that: dh_chan_closed() only queues work to it, and dh_late_reply() reads nothing but the constant schema rows.
#include "dh_channel_core.h"
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <string.h>

#ifdef DH_TEST_KIND
extern const dh_channel_ops dh_test_kind, dh_test_kind2, dh_region_kind;
#endif
static const dh_channel_ops *const kinds[] = {
#ifdef DH_TEST_KIND
	&dh_test_kind, &dh_test_kind2, &dh_region_kind,
#endif
#ifdef DH_ONSCREEN
	&dh_window_ops,
#endif
	NULL
};

enum phase { CH_FREE, CH_OPENING, CH_LIVE, CH_CLOSING };
struct dh_chan {
	enum phase phase;
	uint32_t conn_id; // the connection's id, set before open() and constant: dh_chan_disconnect reads it from any thread
	uint32_t handle; // 0 only while free; set before open() runs, and kept until the channel is free
	dh_chan_owner *o; // valid until the channel is free: the connection's slot waits for it
	const dh_channel_ops *ops;
	void *state;
	uint64_t bytes;
	mach_msg_header_t *req; // the request control() is running for, else NULL
	int in_call, taken; // inside open() or control(); dh_take_reply() gave out the right
};
static struct dh_chan chans[DH_CHAN_MAX_TOTAL];
#ifndef DH_FIRST_HANDLE
#define DH_FIRST_HANDLE 1 // the exhaustion test builds the provider with a value near the end
#endif
static uint32_t next_handle = DH_FIRST_HANDLE; // one counter for all connections, so no handle ever names a second channel; 0: used up
static uint32_t mode;
static uint64_t mem_cap, conn_mem_cap, proc_mem_cap, mem_used;
static uint32_t proc_chan_cap;
enum { REGION_UNIT = 16 << 10 }; // the protocol's unit for shared regions (darlinghost.h), the same on every host

const dh_msg_schema *dh_chan_schema(int32_t id)
{
	const dh_msg_schema *s = dh_schema_find(id);
	for (int k = 0; !s && kinds[k]; k++)
		for (uint32_t i = 0; !s && i < kinds[k]->n_schema; i++) if (kinds[k]->schema[i].id == id) s = &kinds[k]->schema[i];
	return s;
}

// The largest size of a request: its row's, or what the kind says for the one request that has no fixed size.
uint32_t dh_chan_max_size(const dh_msg_schema *s)
{
	for (int k = 0; kinds[k]; k++) if (kinds[k]->big_id && kinds[k]->big_id == s->id) return kinds[k]->big_max;
	return s->size;
}
uint32_t dh_chan_big(void) // the largest of all requests
{
	uint32_t m = 0;
	for (int k = 0; kinds[k]; k++) if (kinds[k]->big_id && kinds[k]->big_max > m) m = kinds[k]->big_max;
	return m;
}

static uint32_t desc_bytes(const dh_msg_schema *s) { return s->complex ? (uint32_t)(sizeof(mach_msg_body_t) + s->n_desc * sizeof(mach_msg_port_descriptor_t)) : 0; }

// A row the dispatcher can rely on: in its half of the block, whole words, room for what the core reads or writes in the body.
static int row_ok(const dh_channel_ops *k, const dh_msg_schema *s)
{
	int reply = s->port_class == DH_PORT_REPLY;
	uint32_t fixed = (uint32_t)sizeof(mach_msg_header_t) + desc_bytes(s), body = s->size - fixed;
	if (dh_chan_schema(s->id) != s || s->n_desc > DH_CHAN_MAX_DESC || !s->complex != !s->n_desc || s->size < fixed || s->size % 4) return 0; // the first test finds duplicates
	if (reply) return s->id >= k->first_id + 100 && s->id <= k->last_id && body <= DH_CHAN_MAX_BODY && body >= (s->id == k->open_id + 100 ? 8 : 4);
	const dh_msg_schema *r = dh_chan_schema(s->id + 100);
	return s->port_class == DH_PORT_CONNECTION && s->id >= k->first_id && s->id < k->first_id + 100 && r && r->port_class == DH_PORT_REPLY &&
	       s->size <= DH_REQUEST_MAX && (s->id == k->open_id || body >= 4);
}

int dh_chan_init(uint32_t provider_mode, uint64_t mem, uint64_t conn_mem, uint64_t proc_mem, uint32_t proc_chans)
{
	mode = provider_mode; mem_cap = mem; conn_mem_cap = conn_mem; proc_mem_cap = proc_mem; proc_chan_cap = proc_chans;
	for (int k = 0; kinds[k]; k++) {
		const dh_channel_ops *o = kinds[k];
		int bad = o->first_id <= DH_ID_CONN_LAST || o->last_id - o->first_id != 199 || o->open_id == o->destroy_id || (o->big_id && (o->big_max % 4 || o->big_max > DH_BIG_MAX || !dh_chan_schema(o->big_id) || dh_chan_schema(o->big_id)->complex)) || !o->open || !o->control || !o->close;
		for (int j = 0; j < k; j++) bad |= o->first_id <= kinds[j]->last_id && kinds[j]->first_id <= o->last_id;
		int found = 0;
		for (uint32_t i = 0; i < o->n_schema; i++) { bad |= !row_ok(o, &o->schema[i]); found += o->schema[i].id == o->open_id || o->schema[i].id == o->destroy_id; }
		if (bad || found != 2) { fprintf(stderr, "dh-provider: channel kind %s has a bad id block or schema\n", o->name); return -1; } // direct: before the service starts
	}
	return 0;
}

// Every right in the reply must be one the kernel will accept: an error halfway through the descriptors would leave no way to know which were taken.
static int ports_ok(const dh_rsp *r, uint32_t n)
{
	for (uint32_t i = 0; i < DH_CHAN_MAX_DESC; i++) {
		mach_port_t p = r->ports[i].name; mach_msg_type_name_t d = r->ports[i].disposition; mach_port_type_t ty = 0;
		if (p == MACH_PORT_NULL) continue;
		mach_port_type_t want = d == MACH_MSG_TYPE_MAKE_SEND ? MACH_PORT_TYPE_RECEIVE : d == MACH_MSG_TYPE_MOVE_SEND || d == MACH_MSG_TYPE_COPY_SEND ? MACH_PORT_TYPE_SEND | MACH_PORT_TYPE_DEAD_NAME : 0;
		if (i >= n || !want || (MACH_PORT_VALID(p) && (mach_port_type(mach_task_self(), p, &ty) || !(ty & want)))) return 0;
	}
	return 1;
}

// Builds and sends the reply to h with the exact shape of its row. 0 if r was delivered. r's MOVE_SEND rights are gone either way.
static int answer(mach_msg_header_t *h, dh_rsp *r)
{
	const dh_msg_schema *s = dh_chan_schema(h->msgh_id + 100);
	union { mach_msg_header_t h; char b[DH_REPLY_MAX]; } m = { 0 };
	int bad = !ports_ok(r, s->n_desc);
	if (bad) {
		dh_log_guest("dh-provider: bad right in reply %d\n", s->id);
		for (int i = 0; i < DH_CHAN_MAX_DESC; i++)
			if (r->ports[i].disposition == MACH_MSG_TYPE_MOVE_SEND && MACH_PORT_VALID(r->ports[i].name)) mach_port_deallocate(mach_task_self(), r->ports[i].name);
		*r = (dh_rsp){ .body = { (uint32_t)DH_E_PROVIDER } };
	}
	if (s->complex) {
		mach_msg_body_t *b = (mach_msg_body_t *)(&m.h + 1);
		mach_msg_port_descriptor_t *d = (mach_msg_port_descriptor_t *)(b + 1);
		m.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; b->msgh_descriptor_count = s->n_desc;
		for (uint32_t i = 0; i < s->n_desc; i++) {
			int set = r->ports[i].name != MACH_PORT_NULL;
			d[i] = (mach_msg_port_descriptor_t){ .name = r->ports[i].name, .disposition = set ? r->ports[i].disposition : MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
		}
	}
	uint32_t at = (uint32_t)sizeof m.h + desc_bytes(s);
	memcpy(m.b + at, r->body, s->size - at);
	return dh_reply_to(&m.h, h, s->id, s->size) || bad ? -1 : 0;
}

// What the client process of o holds: every channel that is not free, closing ones and those of ended connections too (a connection's slot
// waits for its channels, so ch->o stays valid). Nothing is allocated: the count is this scan of the fixed table, and it falls as channels are freed.
static void proc_use(const dh_chan_owner *o, const dh_channel_ops *k, uint32_t *n, uint32_t *nk, uint64_t *bytes)
{
	*n = *nk = 0; *bytes = 0;
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) {
		const struct dh_chan *c = &chans[i];
		if (c->phase == CH_FREE || c->o->pid != o->pid || c->o->pidversion != o->pidversion) continue;
		(*n)++; *nk += c->ops == k; *bytes += c->bytes;
	}
}

static void release(struct dh_chan *ch)
{
	ch->o->n--; ch->o->bytes -= ch->bytes; mem_used -= ch->bytes;
	*ch = (struct dh_chan){ .phase = CH_FREE };
}

static void start_close(struct dh_chan *ch)
{
	ch->phase = CH_CLOSING;
	ch->ops->close(ch, ch->state);
}

static void closed_on_queue(void *p)
{
	struct dh_chan *ch = p; dh_chan_owner *o = ch->o;
	if (ch->phase != CH_CLOSING) { dh_log("dh-provider: dh_chan_closed on a channel that is not closing\n"); return; }
	release(ch);
	if (!o->n) dh_conn_idle(o);
}
// Always queued, also from the control queue itself, so nothing is freed under close() or its caller.
void dh_chan_closed(dh_chan *ch) { dispatch_async_f(dispatch_get_main_queue(), ch, closed_on_queue); }
uint32_t dh_chan_handle(const dh_chan *ch) { return ch->handle; }

// The connection id and the reason travel in the context word itself: nothing to allocate, and ch may be gone when it runs.
_Static_assert(sizeof(void *) == 8, "the hop packs two words into a pointer");
static void disconnect_on_queue(void *p) { dh_conn_policy_disconnect((uint32_t)((uintptr_t)p >> 32), (int32_t)(uint32_t)(uintptr_t)p); }
void dh_chan_disconnect(dh_chan *ch, int32_t reason)
{
	dispatch_async_f(dispatch_get_main_queue(), (void *)((uintptr_t)ch->conn_id << 32 | (uint32_t)reason), disconnect_on_queue);
}

static struct dh_chan *find(const dh_chan_owner *o, const dh_channel_ops *k, uint32_t handle)
{
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++)
		if (chans[i].phase == CH_LIVE && chans[i].handle == handle && chans[i].o == o && chans[i].ops == k) return &chans[i];
	return NULL;
}

dh_chan *dh_chan_find_test(const dh_req *q, uint32_t pidversion, uint32_t handle)
{
	const dh_channel_ops *k = NULL;
	for (int i = 0; kinds[i] && !k; i++) if (q->id >= kinds[i]->first_id && q->id <= kinds[i]->last_id) k = kinds[i];
	if (!k || !handle || !(mode & DH_MODE_TEST) || !(q->conn_flags & DH_TEST)) return NULL;
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++)
		if (chans[i].phase == CH_LIVE && chans[i].handle == handle && chans[i].ops == k && chans[i].o->pidversion == pidversion) return &chans[i];
	return NULL;
}
void *dh_chan_state(const dh_chan *ch) { return ch->state; }
#ifdef DH_TEST_KIND
void dh_chan_test_relabel(dh_chan *ch, int32_t pid, uint32_t pidversion) { if (mode & DH_MODE_TEST) { if (pid) ch->o->pid = pid; ch->o->pidversion = pidversion; } }
#endif

static void open_chan(dh_chan_owner *o, const dh_channel_ops *k, const dh_req *q, mach_msg_header_t *h)
{
	// Nobody could learn the handle: not worth one, nor a call to open(). The caller destroys the request.
	if (MACH_MSGH_BITS_REMOTE(h->msgh_bits) != MACH_MSG_TYPE_PORT_SEND_ONCE || !dh_right_alive(h->msgh_remote_port)) return;
	struct dh_chan *ch = NULL; dh_rsp r = { 0 }; int32_t st = DH_E_LIMIT;
	uint32_t pn, pk; uint64_t pb; proc_use(o, k, &pn, &pk, &pb);
	int proc_full = pn >= proc_chan_cap || (k->max_per_process && pk >= k->max_per_process); // before any handle or open()
	for (int i = 0; i < DH_CHAN_MAX_TOTAL && !ch && next_handle && o->n < DH_CHAN_MAX_PER_CONN && !proc_full; i++) if (chans[i].phase == CH_FREE) ch = &chans[i];
	if (ch) {
		*ch = (struct dh_chan){ .phase = CH_OPENING, .handle = next_handle++, .conn_id = o->id, .o = o, .ops = k, .in_call = 1 }; o->n++; // a failed open() keeps its handle used
		st = k->open(ch, q, &r, &ch->state);
		ch->in_call = 0;
		if (st) { release(ch); r = (dh_rsp){ 0 }; }
		else { ch->phase = CH_LIVE; r.body[1] = ch->handle; h->msgh_bits &= ~MACH_MSGH_BITS_COMPLEX; } // the request's rights are the channel's now
	}
	r.body[0] = (uint32_t)st;
	if (answer(h, &r) && !st) start_close(ch); // nobody knows the handle
}

int dh_chan_request(dh_chan_owner *o, mach_msg_header_t *h)
{
	const dh_msg_schema *s = dh_chan_schema(h->msgh_id);
	const dh_channel_ops *k = NULL;
	for (int i = 0; kinds[i] && !k; i++) if (h->msgh_id >= kinds[i]->first_id && h->msgh_id <= kinds[i]->last_id) k = kinds[i];
	if (!s || !k) return -1;
	mach_port_t ports[DH_CHAN_MAX_DESC]; int bad = 0;
	const mach_msg_port_descriptor_t *d = (const void *)((const char *)(h + 1) + sizeof(mach_msg_body_t));
	for (uint32_t i = 0; i < s->n_desc; i++) {
		if (d[i].type != MACH_MSG_PORT_DESCRIPTOR || d[i].disposition != MACH_MSG_TYPE_PORT_SEND) return -1; // hostile, like a wrong size: no reply
		bad |= !dh_foreign_right(d[i].name); ports[i] = d[i].name; // a port of ours, such as the sender's own connection port, would keep itself alive
	}
	uint32_t at = (uint32_t)sizeof *h + desc_bytes(s), handle = 0;
	dh_req q = { h->msgh_id, o->id, o->flags | (mode & DH_MODE_OFFSCREEN ? DH_OFFSCREEN : 0), mode, (const char *)h + at, h->msgh_size - at, s->n_desc, ports }; // the size was checked against the row
	dh_rsp r = { .body = { (uint32_t)DH_E_INVAL } };
	if (bad) { answer(h, &r); return 0; }
	if (q.id == k->open_id) { open_chan(o, k, &q, h); return 0; }
	memcpy(&handle, q.body, sizeof handle);
	struct dh_chan *ch = find(o, k, handle);
	if (!ch) { r.body[0] = (uint32_t)DH_E_HANDLE; answer(h, &r); return 0; }
	r.body[0] = DH_OK;
	if (q.id == k->destroy_id) { start_close(ch); answer(h, &r); return 0; } // answered at once, the shutdown goes on
	ch->req = h; ch->in_call = 1; ch->taken = 0;
	int32_t st = k->control(ch, ch->state, &q, &r);
	ch->req = NULL; ch->in_call = 0;
	if (!st || ch->taken) h->msgh_bits &= ~MACH_MSGH_BITS_COMPLEX;
	if (ch->taken) return 0;
	r.body[0] = (uint32_t)st;
	answer(h, &r);
	return 0;
}

void dh_chan_close_all(dh_chan_owner *o)
{
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) if (chans[i].phase == CH_LIVE && chans[i].o == o) start_close(&chans[i]);
}

int32_t dh_chan_reserve(dh_chan *ch, uint64_t bytes)
{
	if (!ch->in_call) return DH_E_INVAL;
	if (bytes > UINT64_MAX - (REGION_UNIT - 1)) return DH_E_LIMIT;
	bytes = (bytes + REGION_UNIT - 1) / REGION_UNIT * REGION_UNIT;
	uint32_t pn, pk; uint64_t pb; proc_use(ch->o, ch->ops, &pn, &pk, &pb);
	if (bytes > conn_mem_cap - ch->o->bytes || bytes > proc_mem_cap - pb || bytes > mem_cap - mem_used) return DH_E_LIMIT; // no sum wraps: what is charged never exceeds a cap (a test relabel that joins two processes can break that, in test builds only)
	ch->bytes += bytes; ch->o->bytes += bytes; mem_used += bytes;
	return DH_OK;
}

mach_port_t dh_take_reply(dh_chan *ch)
{
	mach_msg_header_t *h = ch->req;
	if (!h || ch->taken) return MACH_PORT_NULL;
	if (MACH_MSGH_BITS_REMOTE(h->msgh_bits) != MACH_MSG_TYPE_PORT_SEND_ONCE || !MACH_PORT_VALID(h->msgh_remote_port)) return MACH_PORT_NULL;
	mach_port_t p = h->msgh_remote_port;
	h->msgh_remote_port = MACH_PORT_NULL;
	ch->taken = 1;
	return p;
}

void dh_late_reply(mach_port_t reply, int32_t reply_id, int32_t status, const uint32_t *extra, uint32_t n_extra)
{
	if (!MACH_PORT_VALID(reply)) return;
	struct { mach_msg_header_t h; uint32_t body[DH_CHAN_MAX_BODY / 4]; } m = { 0 };
	const dh_msg_schema *s = dh_chan_schema(reply_id);
	if (!s || s->port_class != DH_PORT_REPLY || s->complex || n_extra >= DH_CHAN_MAX_BODY / 4 || s->size != sizeof m.h + 4 + 4 * n_extra) {
		dh_log_guest("dh-provider: late reply %d with %u extra words does not match its schema row\n", reply_id, n_extra);
		mach_port_deallocate(mach_task_self(), reply); // the client gets the kernel's send-once notice
		return;
	}
	m.body[0] = (uint32_t)status;
	if (n_extra) memcpy(m.body + 1, extra, 4 * n_extra);
	dh_send_reply(&m.h, reply, reply_id, s->size);
}

int dh_chan_stats(char *buf, size_t n, int hooks)
{
	int total = 0;
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) total += chans[i].phase != CH_FREE;
	size_t at = (size_t)snprintf(buf, n, "chans=%d bytes=%llu", total, mem_used);
	for (int k = 0; hooks && kinds[k]; k++) {
		if (!kinds[k]->stats || at + 2 > n) continue;
		buf[at] = ' '; buf[at + 1] = 0;
		int w = kinds[k]->stats(buf + at + 1, n - at - 1);
		if (w > 0) at += 1 + ((size_t)w < n - at - 1 ? (size_t)w : n - at - 2);
	}
	return (int)at;
}
