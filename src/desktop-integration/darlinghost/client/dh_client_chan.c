// SPDX-License-Identifier: GPL-3.0-only
// dh_client_chan: see dh_client_chan.h. The per-channel records, and dh_map, dh_sync, dh_unmap and dh_doorbell_port on them.
#include "darlinghost.h"
#include "dh_bell.h"
#include "dh_client_chan.h"
#include "dh_client_region.h"
#include <pthread.h>
#include <stdlib.h>

#define UNIT (16u << 10)
#define SLICE_US 100000u
struct region { uint32_t id, size, prot, internal, maps, mflags; mach_port_t entry; uint64_t addr; };
struct dh_cchan {
	struct dh_cchan *next;
	uint32_t conn, ch, ckind, uses, closing, n, selfsend; // selfsend: bit i, we hold a send right of our own to rx[i]
	struct region *reg;
	mach_port_t rx[DH_CCHAN_BELLS], tx[DH_CCHAN_BELLS];
	void *kind;
	void (*free_kind)(void *);
};
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static struct dh_cchan *head; // open records; a closed one is unlinked and lives on until its last call has left

#ifdef DH_TEST_COUNTERS
void (*dh_test_add_hook)(uint32_t conn); // test only: called by dh_cchan_add after the mappings, before the record is linked
#define ADD_HOOK(conn) do { if (dh_test_add_hook) dh_test_add_hook(conn); } while (0)
#else
#define ADD_HOOK(conn) ((void)0)
#endif

static mach_port_t self(void) { return mach_task_self(); }
static void drop_send(mach_port_t p) { if (p != MACH_PORT_NULL) mach_port_deallocate(self(), p); }

// A receive right, and the one send right under its name that goes into the open request.
int32_t dh_cchan_bell_new(mach_port_t *rx, mach_port_t *tx)
{
	*rx = *tx = MACH_PORT_NULL;
	if (mach_port_allocate(self(), MACH_PORT_RIGHT_RECEIVE, rx)) { *rx = MACH_PORT_NULL; return DH_E_PROVIDER; }
	if (mach_port_insert_right(self(), *rx, *rx, MACH_MSG_TYPE_MAKE_SEND)) { mach_port_mod_refs(self(), *rx, MACH_PORT_RIGHT_RECEIVE, -1); *rx = MACH_PORT_NULL; return DH_E_PROVIDER; }
	*tx = *rx;
	return DH_OK;
}
void dh_cchan_bell_free(mach_port_t *rx, mach_port_t *tx)
{
	drop_send(*tx); // before the receive right: after it, the name is dead, and a deallocate takes a dead name too
	if (*rx != MACH_PORT_NULL) mach_port_mod_refs(self(), *rx, MACH_PORT_RIGHT_RECEIVE, -1);
	*rx = *tx = MACH_PORT_NULL;
}

// Releases everything a record holds and runs free_kind. The record is unlinked and nobody is inside it.
static void destroy(struct dh_cchan *c)
{
	for (uint32_t i = 0; i < c->n; i++) {
		if (c->reg[i].addr) dh_cregion_unmap(c->reg[i].addr, c->reg[i].size);
		dh_cregion_release(c->reg[i].entry);
	}
	for (int i = 0; i < DH_CCHAN_BELLS; i++) {
		drop_send(c->tx[i]);
		if (c->rx[i] != MACH_PORT_NULL) { if (c->selfsend >> i & 1) mach_port_mod_refs(self(), c->rx[i], MACH_PORT_RIGHT_SEND, -1); mach_port_mod_refs(self(), c->rx[i], MACH_PORT_RIGHT_RECEIVE, -1); } // our own send right first
	}
	if (c->free_kind) c->free_kind(c->kind);
	free(c->reg);
	free(c);
}

static int32_t check_desc(const dh_cregion_desc *reg, uint32_t n, const mach_port_t *rx, const mach_port_t *tx)
{
	mach_port_t all[2 * DH_CCHAN_BELLS];
	for (uint32_t i = 0; i < n; i++) {
		if (!reg[i].id || !reg[i].size || reg[i].size % UNIT || !(reg[i].prot & DH_MAP_READ) || (reg[i].prot & ~(DH_MAP_READ | DH_MAP_WRITE)) || !MACH_PORT_VALID(reg[i].entry)) return DH_E_INVAL;
		for (uint32_t j = 0; j < i; j++) if (reg[j].id == reg[i].id) return DH_E_INVAL;
	}
	for (int i = 0; i < DH_CCHAN_BELLS; i++) { all[i] = rx ? rx[i] : MACH_PORT_NULL; all[DH_CCHAN_BELLS + i] = tx ? tx[i] : MACH_PORT_NULL; }
	for (int i = 0; i < 2 * DH_CCHAN_BELLS; i++)
		for (int j = 0; j < i; j++) if (all[i] != MACH_PORT_NULL && all[i] == all[j]) return DH_E_INVAL;
	return DH_OK;
}

int32_t dh_cchan_add(uint32_t conn, uint32_t ch, uint32_t ckind, const dh_cregion_desc *reg, uint32_t n, const mach_port_t *bell_rx, const mach_port_t *bell_tx, void *kind, void (*free_kind)(void *))
{
	dh_fork_check();
	if (n > DH_CCHAN_MAX_REGIONS || (n && !reg) || ckind < DH_CK_WINDOW || ckind > DH_CK_TEST) return DH_E_INVAL; // nothing is taken over: the list cannot be read, or the kind is none
	struct dh_cchan *c = calloc(1, sizeof *c);
	int32_t r = c ? check_desc(reg, n, bell_rx, bell_tx) : DH_E_PROVIDER;
	if (!c) { // nothing to hang the rights on: release them here
		for (uint32_t i = 0; i < n; i++) dh_cregion_release(reg[i].entry);
		for (int i = 0; i < DH_CCHAN_BELLS; i++) { mach_port_t a = bell_rx ? bell_rx[i] : MACH_PORT_NULL, b = bell_tx ? bell_tx[i] : MACH_PORT_NULL; dh_cchan_bell_free(&a, &b); }
		if (free_kind) free_kind(kind);
		return r;
	}
	// The record owns what the description lists, also when it is bad: destroy() releases it all, once per listing.
	c->conn = conn; c->ch = ch; c->ckind = ckind; c->n = n; c->kind = kind; c->free_kind = free_kind;
	c->reg = calloc(c->n ? c->n : 1, sizeof *c->reg);
	if (!c->reg) { c->n = 0; r = DH_E_PROVIDER; }
	for (uint32_t i = 0; i < c->n; i++) c->reg[i] = (struct region){ .id = reg[i].id, .size = reg[i].size, .prot = reg[i].prot, .internal = reg[i].internal != 0, .entry = reg[i].entry };
	for (int i = 0; i < DH_CCHAN_BELLS; i++) { c->rx[i] = bell_rx ? bell_rx[i] : MACH_PORT_NULL; c->tx[i] = bell_tx ? bell_tx[i] : MACH_PORT_NULL; }
	for (int i = 1; i < DH_CCHAN_BELLS; i++) for (int j = 0; j < i; j++) if (c->rx[i] != MACH_PORT_NULL && c->rx[i] == c->rx[j]) c->rx[i] = MACH_PORT_NULL; // one receive right, released once (the add is refused)
	if (!r) r = dh_conn_check(conn, 0);
	for (int i = 0; !r && i < DH_CCHAN_BELLS; i++) {
		if (c->rx[i] == MACH_PORT_NULL) continue;
		if (mach_port_insert_right(self(), c->rx[i], c->rx[i], MACH_MSG_TYPE_MAKE_SEND)) r = DH_E_PROVIDER; // our own send right: the close wakes the waiters with it
		else c->selfsend |= 1u << i;
	}
	for (uint32_t i = 0; !r && i < c->n; i++) { // the entry must really map, with this size and protection, or the open fails now
		uint64_t a = 0;
		if ((r = dh_cregion_map(c->reg[i].entry, c->reg[i].size, c->reg[i].prot, &a))) break;
		if (c->reg[i].internal) c->reg[i].addr = a; else dh_cregion_unmap(a, c->reg[i].size);
	}
	if (!r) {
		ADD_HOOK(conn);
		pthread_mutex_lock(&mu);
		for (struct dh_cchan *o = head; o; o = o->next) if (o->conn == conn && o->ch == ch) r = DH_E_INVAL;
		if (!r) { c->next = head; head = c; }
		pthread_mutex_unlock(&mu);
		// A dh_disconnect between the first check and the link found no record to drop: the connection is checked again now that the record is in the
		// table, and if it has ended, the record goes the way every record of a closed connection goes.
		if (!r && (r = dh_conn_check(conn, 0))) { dh_cchan_remove(conn, ch); return r; }
	}
	if (r) destroy(c);
	return r;
}

// Unlinks the record of (conn, ch), marks it closing and wakes both bells. The last call out frees it.
static void close_one(struct dh_cchan *c, int *last)
{
	__atomic_store_n(&c->closing, 1, __ATOMIC_RELEASE); // dh_cchan_closing reads it without the lock
	for (int i = 0; i < DH_CCHAN_BELLS; i++) if (c->rx[i] != MACH_PORT_NULL) dh_bell_ring(c->rx[i]); // our own send right on the same name
	*last = c->uses == 0;
}
void dh_cchan_remove(uint32_t conn, uint32_t ch)
{
	dh_fork_check();
	struct dh_cchan **pp, *c = NULL;
	int last = 0;
	pthread_mutex_lock(&mu);
	for (pp = &head; *pp; pp = &(*pp)->next) if ((*pp)->conn == conn && (*pp)->ch == ch) { c = *pp; *pp = c->next; break; }
	if (c) close_one(c, &last);
	pthread_mutex_unlock(&mu);
	if (last) destroy(c);
}
void dh_cchan_drop_conn(uint32_t conn)
{
	dh_fork_check();
	for (;;) {
		struct dh_cchan **pp, *c = NULL;
		int last = 0;
		pthread_mutex_lock(&mu);
		for (pp = &head; *pp; pp = &(*pp)->next) if ((*pp)->conn == conn) { c = *pp; *pp = c->next; break; }
		if (c) close_one(c, &last);
		pthread_mutex_unlock(&mu);
		if (!c) return;
		if (last) destroy(c);
	}
}

static dh_cchan *enter_kind(uint32_t conn, uint32_t ch, uint32_t ckind) // ckind 0: every kind (the common calls)
{
	struct dh_cchan *c;
	dh_fork_check();
	pthread_mutex_lock(&mu);
#ifdef DH_TEST_COUNTERS
	if (dh_test_lock_hook) dh_test_lock_hook(0);
#endif
	for (c = head; c; c = c->next) if (c->conn == conn && c->ch == ch) { if (ckind && c->ckind != ckind) c = NULL; else c->uses++; break; }
	pthread_mutex_unlock(&mu);
	return c;
}
dh_cchan *dh_cchan_enter(uint32_t conn, uint32_t ch, uint32_t ckind) { return ckind ? enter_kind(conn, ch, ckind) : NULL; }
void dh_cchan_leave(dh_cchan *c)
{
	int last;
	pthread_mutex_lock(&mu);
	last = --c->uses == 0 && c->closing;
	pthread_mutex_unlock(&mu);
	if (last) destroy(c);
}
void *dh_cchan_kind(const dh_cchan *c) { return c->kind; }
int dh_cchan_closing(const dh_cchan *c) { return __atomic_load_n(&c->closing, __ATOMIC_ACQUIRE); }
int32_t dh_cchan_region(const dh_cchan *c, uint32_t id, uint64_t *addr)
{
	for (uint32_t i = 0; i < c->n; i++) if (c->reg[i].id == id && c->reg[i].internal && addr) { *addr = c->reg[i].addr; return DH_OK; }
	return DH_E_INVAL;
}

int32_t dh_cchan_wait(dh_cchan *c, uint32_t which, uint32_t timeout_us)
{
	uint64_t end = timeout_us == DH_WAIT_FOREVER ? 0 : dh_bell_now_ns() + (uint64_t)timeout_us * 1000;
	if (which >= DH_CCHAN_BELLS || c->rx[which] == MACH_PORT_NULL) return DH_E_UNSUPPORTED;
	for (;;) {
		uint64_t t = dh_bell_now_ns();
		uint32_t slice = SLICE_US;
		if (timeout_us != DH_WAIT_FOREVER) slice = t >= end ? 0 : (end - t) / 1000 < SLICE_US ? (uint32_t)((end - t) / 1000) : SLICE_US;
		int32_t r = dh_cchan_closing(c) ? DH_OK : dh_bell_wait(c->rx[which], slice);
		if (dh_cchan_closing(c)) { dh_bell_ring(c->rx[which]); return DH_E_HANDLE; } // the close's own bell: pass it on to another waiter
		if (r != DH_E_TIMEOUT) return r;
		if ((r = dh_conn_check(c->conn, 1))) return r;
		if (timeout_us != DH_WAIT_FOREVER && dh_bell_now_ns() >= end) return DH_E_TIMEOUT;
	}
}
int32_t dh_cchan_ring(dh_cchan *c, uint32_t which)
{
	if (which >= DH_CCHAN_BELLS || c->tx[which] == MACH_PORT_NULL) return DH_E_UNSUPPORTED;
	if (dh_cchan_closing(c)) return DH_E_HANDLE; // closed by this process, as for a wait
	int32_t r = dh_bell_ring(c->tx[which]);
	if (r == DH_E_PROVIDER_GONE) { int32_t g = dh_conn_check(c->conn, 1); return g ? g : DH_E_HANDLE; } // the connection answers: the provider closed this channel, or is just being taken down (the header says which)
	return r;
}

// The public calls.
static struct region *find_region(dh_cchan *c, uint32_t id) { for (uint32_t i = 0; i < c->n; i++) if (c->reg[i].id == id) return &c->reg[i]; return NULL; }

int32_t dh_map(uint32_t conn, uint32_t ch, uint32_t region, uint32_t flags, uint32_t *addr_lo, uint32_t *addr_hi, uint32_t *len)
{
	if (!addr_lo || !addr_hi || !len || !region || !(flags & DH_MAP_READ) || (flags & ~(DH_MAP_READ | DH_MAP_WRITE))) return DH_E_INVAL;
	int32_t r = dh_conn_check(conn, 1);
	dh_cchan *c = r ? NULL : enter_kind(conn, ch, 0);
	if (r) return r;
	if (!c) return DH_E_HANDLE;
	pthread_mutex_lock(&mu);
	struct region *g = find_region(c, region);
	if (!g || g->internal) r = DH_E_UNSUPPORTED;
	else if (flags & ~g->prot) r = DH_E_INVAL;
	else if (g->maps && g->mflags != flags) r = DH_E_INVAL; // a second map returns the same mapping, so it must ask for the same protection
	else if (g->maps == 0x7fffffffu) r = DH_E_LIMIT;
	else if (g->maps) g->maps++;
	else if (!(r = dh_cregion_map(g->entry, g->size, flags, &g->addr))) { g->maps = 1; g->mflags = flags; }
	if (!r) { dh_set_u64(addr_lo, addr_hi, g->addr); *len = g->size; }
	pthread_mutex_unlock(&mu);
	dh_cchan_leave(c);
	return r;
}

int32_t dh_sync(uint32_t conn, uint32_t ch, uint32_t region, uint32_t dir, uint32_t offset, uint32_t bytes)
{
	if (!region || !dir || (dir & ~(DH_SYNC_TO_PROVIDER | DH_SYNC_FROM_PROVIDER))) return DH_E_INVAL;
	int32_t r = dh_conn_check(conn, 1);
	dh_cchan *c = r ? NULL : enter_kind(conn, ch, 0);
	if (r) return r;
	if (!c) return DH_E_HANDLE;
	pthread_mutex_lock(&mu);
	struct region *g = find_region(c, region);
	if (!g || g->internal) r = DH_E_UNSUPPORTED;
	else if (!g->maps || offset > g->size || bytes > g->size - offset) r = DH_E_INVAL;
	pthread_mutex_unlock(&mu);
	if (!r) __atomic_thread_fence(__ATOMIC_SEQ_CST); // native: the memory is shared, so all a sync point does is order the accesses
	dh_cchan_leave(c);
	return r;
}

int32_t dh_unmap(uint32_t conn, uint32_t ch, uint32_t region)
{
	if (!region) return DH_E_INVAL;
	int32_t r = dh_conn_check(conn, 0);
	dh_cchan *c = r ? NULL : enter_kind(conn, ch, 0); // no liveness probe: a dead provider must not keep anyone from unmapping
	if (r) return r;
	if (!c) return DH_E_HANDLE;
	pthread_mutex_lock(&mu);
	struct region *g = find_region(c, region);
	if (!g || g->internal) r = DH_E_UNSUPPORTED;
	else if (!g->maps) r = DH_E_INVAL;
	else if (!--g->maps) { dh_cregion_unmap(g->addr, g->size); g->addr = 0; }
	pthread_mutex_unlock(&mu);
	dh_cchan_leave(c);
	return r;
}

int32_t dh_doorbell_port(uint32_t conn, uint32_t ch, uint32_t *port_name)
{
	if (!port_name) return DH_E_INVAL;
	int32_t r = dh_conn_check(conn, 1);
	if (r) return r;
#ifdef DH_HOST_SIDE
	return DH_E_UNSUPPORTED; // a port name means nothing to an emulator's guest
#else
	dh_cchan *c = enter_kind(conn, ch, 0);
	if (!c) return ch ? DH_E_HANDLE : DH_E_UNSUPPORTED; // ch 0 is the connection queue, which not every kind offers
	r = c->rx[0] == MACH_PORT_NULL ? DH_E_UNSUPPORTED : DH_OK;
	if (!r) *port_name = c->rx[0];
	dh_cchan_leave(c);
	return r;
#endif
}

// The child of a fork: the parent's records are not released (their rights and mappings are not ours) and not looked at again.
void dh_cchan_reset_child(void)
{
	pthread_mutex_t fresh = PTHREAD_MUTEX_INITIALIZER;
	mu = fresh; head = NULL;
}
