/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room PPC Mach trap and message translation (header, port descriptors, NDR u32 words).
 * Public Mach ABI structs and host -lSystem APIs only; zero APSL-2.0 source, zero private SDK headers. */
#include "ppc_mach.h"
#include "gmem.h"
#include <stddef.h>
#include <string.h>

extern mach_port_t mach_reply_port(void);

_Static_assert(sizeof(mach_msg_header_t) == 24, "mach_msg_header_t must be 24 bytes");
_Static_assert(sizeof(mach_msg_port_descriptor_t) == 12, "mach_msg_port_descriptor_t must be 12 bytes");
_Static_assert(sizeof(NDR_record_t) == 8, "NDR_record_t must be 8 bytes");
_Static_assert(offsetof(NDR_record_t, int_rep) == 4, "NDR_record_t.int_rep must be at offset 4");

enum {
	TRAP_VM_ALLOCATE = -10,
	TRAP_VM_DEALLOCATE = -12,
	TRAP_PORT_ALLOCATE = -16,
	TRAP_PORT_DEALLOCATE = -18,
	TRAP_PORT_MOD_REFS = -19,
	TRAP_PORT_INSERT_RIGHT = -21,
	TRAP_REPLY_PORT = -26,
	TRAP_TASK_SELF = -28,
	TRAP_MACH_MSG = -31,
	MIG_TASK_GET_SPECIAL_PORT = 3409,
	MIG_ERR_BAD_ID = -303,
	GUEST_MIN_FIXED_ADDR = 0x4000u,
	MACH_OPT_ALLOWED = MACH_SEND_MSG | MACH_RCV_MSG | MACH_SEND_TIMEOUT | MACH_RCV_TIMEOUT,
};

static uint32_t be32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | (uint32_t)p[3];
}

static void put32_be(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24);
	p[1] = (uint8_t)(v >> 16);
	p[2] = (uint8_t)(v >> 8);
	p[3] = (uint8_t)v;
}

static int guest_ok(const struct ppc_mach_ctx *ctx, uint32_t g, uint32_t len, unsigned access)
{
	if (g >= ctx->win_size || len > ctx->win_size - g) return 0;
	return len == 0 || gmem_check((uint64_t)(ctx->win + g), len, access) == 0;
}

void ppc_mach_ndr_swap_u32(uint8_t *ndr_and_words, size_t nwords, uint8_t target_int_rep)
{
	const size_t off = offsetof(NDR_record_t, int_rep);
	if (!ndr_and_words || (ndr_and_words[off] != 0 && ndr_and_words[off] != 1) ||
	    (target_int_rep != 0 && target_int_rep != 1) || ndr_and_words[off] == target_int_rep)
		return;
	ndr_and_words[off] = target_int_rep;
	uint8_t *w = ndr_and_words + 8;
	for (size_t i = 0; i < nwords; i++, w += 4) {
		uint32_t v = (uint32_t)w[0] << 24 | (uint32_t)w[1] << 16 | (uint32_t)w[2] << 8 | (uint32_t)w[3];
		w[0] = (uint8_t)(v & 0xffu);
		w[1] = (uint8_t)((v >> 8) & 0xffu);
		w[2] = (uint8_t)((v >> 16) & 0xffu);
		w[3] = (uint8_t)((v >> 24) & 0xffu);
	}
}

kern_return_t ppc_mach_msg_to_host(const uint8_t *gbuf, uint32_t send_size, uint8_t *hbuf, size_t hcap, uint32_t *out_ndesc)
{
	if (!gbuf || !hbuf || send_size < 24) return MACH_SEND_MSG_TOO_SMALL;
	if (send_size > hcap) return MACH_SEND_TOO_LARGE;
	mach_msg_header_t h;
	h.msgh_bits = be32(gbuf + 0);
	h.msgh_size = send_size;
	h.msgh_remote_port = be32(gbuf + 8);
	h.msgh_local_port = be32(gbuf + 12);
	h.msgh_voucher_port = be32(gbuf + 16);
	uint32_t id_u = be32(gbuf + 20);
	memcpy(&h.msgh_id, &id_u, 4);
	memcpy(hbuf, &h, sizeof h);

	uint32_t body_off = 24, ndesc = 0;
	if (h.msgh_bits & MACH_MSGH_BITS_COMPLEX) {
		if (send_size < 28) return MACH_SEND_MSG_TOO_SMALL;
		ndesc = be32(gbuf + 24);
		if (ndesc > PPC_MACH_MAX_DESC || ndesc > (send_size - 28u) / 12u) return MACH_SEND_INVALID_DATA;
		memcpy(hbuf + 24, &ndesc, 4);
		for (uint32_t i = 0; i < ndesc; i++) {
			uint32_t off = 28u + i * 12u;
			if (gbuf[off + 11] != MACH_MSG_PORT_DESCRIPTOR) return MACH_SEND_INVALID_TYPE;
			mach_msg_port_descriptor_t d = { 0 };
			d.name = be32(gbuf + off);
			d.disposition = gbuf[off + 10];
			d.type = MACH_MSG_PORT_DESCRIPTOR;
			memcpy(hbuf + off, &d, sizeof d);
		}
		body_off = 28u + ndesc * 12u;
	}
	if (send_size > body_off) memmove(hbuf + body_off, gbuf + body_off, send_size - body_off);
	if (out_ndesc) *out_ndesc = ndesc;
	return KERN_SUCCESS;
}

kern_return_t ppc_mach_msg_from_host(const uint8_t *hbuf, uint32_t rcv_cap, uint8_t *gbuf, uint32_t *out_size)
{
	if (!hbuf || !gbuf || rcv_cap < 24) return MACH_RCV_TOO_LARGE;
	mach_msg_header_t h;
	memcpy(&h, hbuf, sizeof h);
	if (h.msgh_size < 24 || h.msgh_size > rcv_cap) return MACH_RCV_TOO_LARGE;

	put32_be(gbuf + 0, h.msgh_bits);
	put32_be(gbuf + 4, h.msgh_size);
	put32_be(gbuf + 8, h.msgh_remote_port);
	put32_be(gbuf + 12, h.msgh_local_port);
	put32_be(gbuf + 16, h.msgh_voucher_port);
	put32_be(gbuf + 20, (uint32_t)h.msgh_id);

	uint32_t body_off = 24;
	if (h.msgh_bits & MACH_MSGH_BITS_COMPLEX) {
		if (h.msgh_size < 28) return MACH_RCV_INVALID_DATA;
		uint32_t ndesc = 0;
		memcpy(&ndesc, hbuf + 24, 4);
		if (ndesc > PPC_MACH_MAX_DESC || ndesc > (h.msgh_size - 28u) / 12u) return MACH_RCV_INVALID_DATA;
		put32_be(gbuf + 24, ndesc);
		for (uint32_t i = 0; i < ndesc; i++) {
			uint32_t off = 28u + i * 12u;
			if (hbuf[off + 11] != MACH_MSG_PORT_DESCRIPTOR) return MACH_RCV_INVALID_TYPE;
			mach_msg_port_descriptor_t d;
			memcpy(&d, hbuf + off, sizeof d);
			memset(gbuf + off, 0, 12);
			put32_be(gbuf + off, d.name);
			gbuf[off + 10] = d.disposition;
			gbuf[off + 11] = MACH_MSG_PORT_DESCRIPTOR;
		}
		body_off = 28u + ndesc * 12u;
	}
	if (h.msgh_size > body_off) memmove(gbuf + body_off, hbuf + body_off, h.msgh_size - body_off);
	if (out_size) *out_size = h.msgh_size;
	return KERN_SUCCESS;
}

static kern_return_t handle_vm_allocate(struct ppc_mach_ctx *ctx, const uint32_t args[7])
{
	if (args[0] != mach_task_self()) return KERN_INVALID_TASK;
	unsigned need = (args[3] & 1u) ? GMEM_PROT_WRITE : (GMEM_PROT_READ | GMEM_PROT_WRITE);
	if (!guest_ok(ctx, args[1], 4, need)) return KERN_INVALID_ADDRESS;
	if ((args[3] & ~1u) != 0) return KERN_INVALID_ARGUMENT;
	if (args[2] == 0) return KERN_SUCCESS;
	uint64_t rlen = ((uint64_t)args[2] + GMEM_PAGE - 1) & ~(uint64_t)(GMEM_PAGE - 1);
	uint64_t at;
	if (args[3] & 1u) {
		if (!ctx->mmap_next) return KERN_INVALID_ARGUMENT;
		at = ((uint64_t)*ctx->mmap_next + GMEM_PAGE - 1) & ~(uint64_t)(GMEM_PAGE - 1);
		if (at < ctx->mmap_lo) at = ctx->mmap_lo;
		if (at > ctx->mmap_hi || rlen > ctx->mmap_hi - at) return KERN_NO_SPACE;
	} else {
		uint32_t req = be32(ctx->win + args[1]);
		if (req < GUEST_MIN_FIXED_ADDR || (req & (GMEM_PAGE - 1))) return KERN_INVALID_ADDRESS;
		if (req >= ctx->win_size || rlen > ctx->win_size - req) return KERN_NO_SPACE;
		at = req;
	}
	long r = gmem_map((uint64_t)(ctx->win + at), rlen, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
	if (r < 0) return (r == GMEM_EEXIST) ? KERN_NO_SPACE : KERN_FAILURE;
	if (args[3] & 1u) *ctx->mmap_next = (uint32_t)(at + rlen);
	put32_be(ctx->win + args[1], (uint32_t)at);
	return KERN_SUCCESS;
}

static kern_return_t handle_vm_deallocate(struct ppc_mach_ctx *ctx, const uint32_t args[7])
{
	if (args[0] != mach_task_self()) return KERN_INVALID_TASK;
	if (args[2] == 0) return KERN_SUCCESS;
	uint64_t rlen = ((uint64_t)args[2] + GMEM_PAGE - 1) & ~(uint64_t)(GMEM_PAGE - 1);
	if ((args[1] & (GMEM_PAGE - 1)) || args[1] >= ctx->win_size || rlen > ctx->win_size - args[1]) return KERN_INVALID_ADDRESS;
	return gmem_unmap((uint64_t)(ctx->win + args[1]), rlen) < 0 ? KERN_INVALID_ADDRESS : KERN_SUCCESS;
}

/* Intercepts kobject MIG calls to mach_task_self() so host 7-arg mach_msg() never triggers EXC_GUARD on macOS 26.1. */
static kern_return_t handle_task_mig(struct ppc_mach_ctx *ctx, uint32_t msg_addr, uint32_t option,
                                     uint32_t send_size, uint32_t rcv_size, uint32_t rcv_name, uint8_t *hbuf)
{
	mach_msg_header_t h;
	memcpy(&h, hbuf, sizeof h);
	uint8_t rep[40] = { 0 };
	mach_msg_header_t rh = { 0 };
	uint32_t reply_id_u = (uint32_t)h.msgh_id + 100u;
	mach_msg_id_t reply_id;
	memcpy(&reply_id, &reply_id_u, 4);
	if (h.msgh_id == MIG_TASK_GET_SPECIAL_PORT) {
		if ((h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || send_size != 36 || !(option & MACH_RCV_MSG) ||
		    rcv_size < 40 || h.msgh_local_port == MACH_PORT_NULL || rcv_name != h.msgh_local_port)
			return KERN_INVALID_ARGUMENT;
		ppc_mach_ndr_swap_u32(hbuf + 24, 1, 1);
		int32_t which = 0;
		memcpy(&which, hbuf + 32, 4);
		mach_port_t port = MACH_PORT_NULL;
		kern_return_t kr = task_get_special_port(mach_task_self(), which, &port);
		rh.msgh_remote_port = h.msgh_local_port;
		rh.msgh_id = reply_id;
		if (kr == KERN_SUCCESS) {
			rh.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
			rh.msgh_size = 40;
			uint32_t ndesc = 1;
			memcpy(rep + 24, &ndesc, 4);
			mach_msg_port_descriptor_t d = { 0 };
			d.name = port;
			d.disposition = MACH_MSG_TYPE_PORT_SEND;
			d.type = MACH_MSG_PORT_DESCRIPTOR;
			memcpy(rep + 28, &d, sizeof d);
		} else {
			rh.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
			rh.msgh_size = 36;
			rep[24 + offsetof(NDR_record_t, int_rep)] = 1; /* LE int_rep */
			memcpy(rep + 32, &kr, 4);
			ppc_mach_ndr_swap_u32(rep + 24, 1, 0);
		}
		memcpy(rep, &rh, sizeof rh);
		return ppc_mach_msg_from_host(rep, rcv_size, ctx->win + msg_addr, 0);
	}
	if ((option & MACH_RCV_MSG) && rcv_size >= 36 && h.msgh_local_port != MACH_PORT_NULL && rcv_name == h.msgh_local_port) {
		int32_t err = MIG_ERR_BAD_ID;
		rh.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
		rh.msgh_size = 36;
		rh.msgh_remote_port = h.msgh_local_port;
		rh.msgh_id = reply_id;
		rep[24 + offsetof(NDR_record_t, int_rep)] = 1; /* LE int_rep */
		memcpy(rep + 32, &err, 4);
		ppc_mach_ndr_swap_u32(rep + 24, 1, 0);
		memcpy(rep, &rh, sizeof rh);
		return ppc_mach_msg_from_host(rep, rcv_size, ctx->win + msg_addr, 0);
	}
	return KERN_NOT_SUPPORTED;
}

static kern_return_t handle_mach_msg(struct ppc_mach_ctx *ctx, const uint32_t args[7])
{
	uint32_t msg_addr = args[0], option = args[1], send_size = args[2];
	uint32_t rcv_size = args[3], rcv_name = args[4], timeout = args[5], notify = args[6];
	if ((option & ~MACH_OPT_ALLOWED) != 0) return KERN_INVALID_ARGUMENT;
	if (notify != MACH_PORT_NULL) return MACH_SEND_INVALID_NOTIFY;
	if (option & MACH_SEND_MSG) {
		if (send_size < 24 || send_size > PPC_MACH_MSG_MAX) return MACH_SEND_MSG_TOO_SMALL;
		if (!guest_ok(ctx, msg_addr, send_size, GMEM_PROT_READ)) return MACH_SEND_INVALID_DATA;
	}
	if (option & MACH_RCV_MSG) {
		if (rcv_size < 24 || rcv_size > PPC_MACH_MSG_MAX) return MACH_RCV_INVALID_DATA;
		if (!guest_ok(ctx, msg_addr, rcv_size, GMEM_PROT_WRITE)) return MACH_RCV_INVALID_DATA;
	}
	_Alignas(8) uint8_t hbuf[PPC_MACH_MSG_MAX];
	memset(hbuf, 0, sizeof hbuf);
	if (option & MACH_SEND_MSG) {
		kern_return_t tkr = ppc_mach_msg_to_host(ctx->win + msg_addr, send_size, hbuf, sizeof hbuf, 0);
		if (tkr != KERN_SUCCESS) return tkr;
		mach_msg_header_t h;
		memcpy(&h, hbuf, sizeof h);
		if (h.msgh_remote_port == mach_task_self())
			return handle_task_mig(ctx, msg_addr, option, send_size, rcv_size, rcv_name, hbuf);
	}
	kern_return_t kr = mach_msg((mach_msg_header_t *)hbuf, (mach_msg_option_t)option, send_size, rcv_size, rcv_name, timeout, MACH_PORT_NULL);
	if ((option & MACH_RCV_MSG) && kr == KERN_SUCCESS) {
		kern_return_t fkr = ppc_mach_msg_from_host(hbuf, rcv_size, ctx->win + msg_addr, 0);
		if (fkr != KERN_SUCCESS) {
			mach_msg_destroy((mach_msg_header_t *)hbuf);
			return fkr;
		}
	}
	return kr;
}

int ppc_mach_trap(struct ppc_mach_ctx *ctx, int32_t trap_no, const uint32_t args[7], uint32_t *ret)
{
	if (!ctx || !ctx->win || !args || !ret) return 0;
	switch (trap_no) {
	case TRAP_TASK_SELF:
		*ret = mach_task_self();
		return 1;
	case TRAP_REPLY_PORT:
		*ret = mach_reply_port();
		return 1;
	case TRAP_PORT_ALLOCATE: {
		if (!guest_ok(ctx, args[2], 4, GMEM_PROT_WRITE)) { *ret = KERN_INVALID_ADDRESS; return 1; }
		mach_port_t name = MACH_PORT_NULL;
		kern_return_t kr = mach_port_allocate(args[0], args[1], &name);
		if (kr == KERN_SUCCESS) put32_be(ctx->win + args[2], name);
		*ret = (uint32_t)kr;
		return 1;
	}
	case TRAP_PORT_DEALLOCATE:
		*ret = (uint32_t)mach_port_deallocate(args[0], args[1]);
		return 1;
	case TRAP_PORT_MOD_REFS:
		*ret = (uint32_t)mach_port_mod_refs(args[0], args[1], args[2], (mach_port_delta_t)args[3]);
		return 1;
	case TRAP_PORT_INSERT_RIGHT:
		*ret = (uint32_t)mach_port_insert_right(args[0], args[1], args[2], args[3]);
		return 1;
	case TRAP_VM_ALLOCATE:
		*ret = (uint32_t)handle_vm_allocate(ctx, args);
		return 1;
	case TRAP_VM_DEALLOCATE:
		*ret = (uint32_t)handle_vm_deallocate(ctx, args);
		return 1;
	case TRAP_MACH_MSG:
		*ret = (uint32_t)handle_mach_msg(ctx, args);
		return 1;
	default:
		return 0;
	}
}
