// SPDX-License-Identifier: GPL-3.0-only
// region_kind: a test channel kind with a region, two doorbells each way and an echo thread. Linked only into region.sh's test build of the provider.
// One worker thread echoes records from the client-to-provider ring to the provider-to-client ring and rings the client's bells; another answers a
// ring of provider bell 1 with a ring of client bell 1. close() starts a helper thread that stops and joins them, so the control queue never blocks.
#include "region_kind.h"
#include "dh_bell.h"
#include "dh_channel.h"
#include "dh_pbell.h"
#include "dh_region.h"
#include "dh_ring.h"
#include <mach/mach_vm.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <sys/sysctl.h>

static atomic_int live;
struct rk { dh_chan *ch; dh_region reg; dh_pbell pb[2]; mach_port_t cb[2]; pthread_t th[2]; int started; atomic_int stop; uint32_t ring_off, cap; };
static mach_port_t self(void) { return mach_task_self(); }

static void *echo(void *a)
{
	struct rk *s = a; uint8_t *base = s->reg.addr; uint32_t o2 = rk_ring2_off(s->ring_off, s->cap);
	dh_ring in, out; uint64_t buf[64]; uint32_t n = 0, sent = 0;
	if (dh_ring_init(&in, DH_RING_CONSUMER, (uint32_t *)(base + s->ring_off), (uint32_t *)(base + s->ring_off + 128), base + s->ring_off + 256, s->cap, RK_REC) ||
	    dh_ring_init(&out, DH_RING_PRODUCER, (uint32_t *)(base + o2), (uint32_t *)(base + o2 + 128), base + o2 + 256, s->cap, RK_REC)) return 0;
	while (!atomic_load_explicit(&s->stop, memory_order_acquire)) {
		uint32_t got = 0, put = 0; int moved = 0;
		if (n == sent && dh_ring_pop(&in, buf, 64, &got)) return 0;
		if (got) { n = got; sent = 0; moved = 1; dh_bell_ring(s->cb[1]); } // released space: the client's bell 1
		if (sent < n) { if (dh_ring_push(&out, buf + sent, n - sent, &put)) return 0; sent += put; if (put) { moved = 1; dh_bell_ring(s->cb[0]); } } // published: bell 0
		if (!moved) dh_bell_wait(s->pb[0].rx, 1000000);
	}
	return 0;
}
static void *pong(void *a)
{
	struct rk *s = a;
	while (!atomic_load_explicit(&s->stop, memory_order_acquire)) if (!dh_bell_wait(s->pb[1].rx, 1000000) && !atomic_load(&s->stop)) dh_bell_ring(s->cb[1]);
	return 0;
}

static int32_t rk_open_chan(dh_chan *ch, const dh_req *q, dh_rsp *r, void **state)
{
	const __typeof__(((rk_open *)0)->body) *b = q->body;
	uint64_t size = dh_u64(b->size_lo, b->size_hi); uint32_t flags = b->flags, off = b->ring_off, cap = b->ring_cap;
	struct rk *s = calloc(1, sizeof *s);
	int32_t st = DH_E_PROVIDER; mach_port_t ro = MACH_PORT_NULL;
	if (!s) return st;
	s->ch = ch; s->cb[0] = q->ports[0]; s->cb[1] = q->ports[1]; s->ring_off = off; s->cap = cap;
	if (flags & RK_PROBE) goto done;
	if (!(st = dh_chan_reserve(ch, dh_region_round(size))) && !(st = dh_region_create(&s->reg, flags & RK_SHORT ? (size > DH_REGION_UNIT ? size - DH_REGION_UNIT : 0) : size))) {
		if (off && (!cap || (cap & (cap - 1)) || cap > 4096 || rk_rings_end(off, cap) > s->reg.size)) st = DH_E_INVAL;
		else if (!(st = dh_region_sub_readonly(&s->reg, 0, s->reg.size, &ro)) && !(st = dh_pbell_open(&s->pb[0])) && !(st = dh_pbell_open(&s->pb[1]))) {
			r->ports[0].name = s->reg.entry; r->ports[0].disposition = MACH_MSG_TYPE_COPY_SEND;
			r->ports[1].name = ro; r->ports[1].disposition = MACH_MSG_TYPE_MOVE_SEND;
			r->ports[2].name = s->pb[0].tx; r->ports[2].disposition = MACH_MSG_TYPE_COPY_SEND;
			r->ports[3].name = s->pb[1].tx; r->ports[3].disposition = MACH_MSG_TYPE_COPY_SEND;
			r->body[2] = dh_region_round(size);
			if (off) { pthread_create(&s->th[0], 0, echo, s); pthread_create(&s->th[1], 0, pong, s); s->started = 1; }
			else { pthread_create(&s->th[1], 0, pong, s); s->started = 2; }
			goto done;
		}
	}
	if (ro != MACH_PORT_NULL) mach_port_deallocate(self(), ro);
	dh_pbell_close(&s->pb[0]); dh_pbell_close(&s->pb[1]); dh_region_destroy(&s->reg); free(s);
	return st;
done:
	atomic_fetch_add(&live, !(flags & RK_PROBE));
	*state = s;
	return DH_OK;
}

static int entries_now(void)
{
	mach_port_name_array_t nm; mach_port_type_array_t ty; mach_msg_type_number_t nn = 0, nt = 0; int n = 0, refs = 0;
	if (mach_port_names(self(), &nm, &nn, &ty, &nt)) return -1;
	for (unsigned i = 0; i < nn; i++) {
		natural_t k = 0; mach_vm_address_t a; mach_port_urefs_t u = 0;
		int ko = !(ty[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(self(), nm[i], &k, &a);
		if (ko && k == IPC_OTYPE_NAMED_ENTRY) n++;
		if (ko && k && k != IPC_OTYPE_UNKNOWN) continue;
		for (mach_port_right_t rt = MACH_PORT_RIGHT_SEND; rt <= MACH_PORT_RIGHT_DEAD_NAME; rt++) if (!mach_port_get_refs(self(), nm[i], rt, &u)) refs += (int)u;
	}
	vm_deallocate(self(), (vm_address_t)nm, nn * sizeof *nm); vm_deallocate(self(), (vm_address_t)ty, nt * sizeof *ty);
	return n << 16 | (refs & 0xffff);
}

static int32_t rk_control(dh_chan *ch, void *state, const dh_req *q, dh_rsp *r)
{
	struct rk *s = state; const __typeof__(((rk_ctl *)0)->body) *b = q->body;
	uint32_t op = b->op, a = b->a, v = b->b;
	switch (op) {
	case RK_DISC: dh_chan_disconnect(ch, (int32_t)a); return DH_OK;
	case RK_WRITE: if (!s->reg.addr || a >= s->reg.size) return DH_E_INVAL; ((volatile uint8_t *)s->reg.addr)[a] = (uint8_t)v; return DH_OK;
	case RK_READ: if (!s->reg.addr || a >= s->reg.size) return DH_E_INVAL; r->body[1] = ((volatile uint8_t *)s->reg.addr)[a]; return DH_OK;
	case RK_RING: return a < 2 ? dh_bell_ring(s->cb[a]) : DH_E_INVAL;
	case RK_STATS: {
		int e = entries_now(); task_vm_info_data_t vi; mach_msg_type_number_t c = TASK_VM_INFO_COUNT;
		r->body[1] = (uint32_t)e >> 16; r->body[2] = (uint32_t)e & 0xffff; r->body[3] = (uint32_t)atomic_load(&live);
		r->body[4] = task_info(self(), TASK_VM_INFO, (task_info_t)&vi, &c) ? 0 : (uint32_t)(vi.virtual_size >> 20);
		return DH_OK; }
	}
	return DH_E_INVAL;
}

static void *closer(void *a)
{
	struct rk *s = a; dh_chan *ch = s->ch;
	atomic_store_explicit(&s->stop, 1, memory_order_release);
	dh_pbell_wake(&s->pb[0]); dh_pbell_wake(&s->pb[1]);
	if (s->started == 1) pthread_join(s->th[0], 0);
	if (s->started) pthread_join(s->th[1], 0);
	dh_pbell_close(&s->pb[0]); dh_pbell_close(&s->pb[1]);
	dh_region_destroy(&s->reg);
	mach_port_deallocate(self(), s->cb[0]); mach_port_deallocate(self(), s->cb[1]);
	free(s);
	dh_chan_closed(ch);
	return 0;
}
static void rk_close(dh_chan *ch, void *state)
{
	struct rk *s = state; pthread_t t;
	(void)ch;
	if (s->reg.addr) atomic_fetch_sub(&live, 1);
	pthread_create(&t, 0, closer, s); pthread_detach(t);
}

static const dh_msg_schema rows[] = RK_ROWS;
const dh_channel_ops dh_region_kind = { .name = "region", .first_id = RK_BASE, .last_id = RK_BASE + 199, .open_id = RK_BASE + RK_OPEN, .destroy_id = RK_BASE + RK_DESTROY,
	.schema = rows, .n_schema = sizeof rows / sizeof *rows, .open = rk_open_chan, .control = rk_control, .close = rk_close };
