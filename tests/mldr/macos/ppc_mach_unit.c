/* SPDX-License-Identifier: GPL-3.0-only */
/* Unit tests for ppc_mach.{h,c}: header/descriptor/NDR swap, trap dispatch, gmem vm_allocate, MIG 3409, loopback mach_msg. */
#include "gmem.h"
#include "ppc_mach.h"
#include <stdio.h>
#include <string.h>

static uint32_t be32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | (uint32_t)p[3];
}

static void put32_be(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static int check(int ok, const char *what)
{
	if (!ok) { fprintf(stderr, "FAIL: %s\n", what); return 1; }
	return 0;
}

int main(void)
{
	enum { WIN_SZ = 0x100000, DATA_AT = 0x10000, MMAP_LO = 0x20000, MMAP_HI = 0x80000 };
	uint8_t *win = (uint8_t *)0x10000000000ULL;
	long gr = gmem_init((uint64_t)win, WIN_SZ);
	if (gr < 0) { fprintf(stderr, "FAIL: gmem_init %ld\n", gr); return 2; }
	gr = gmem_map((uint64_t)(win + DATA_AT), 0x4000, GMEM_PROT_READ | GMEM_PROT_WRITE, GMEM_MAP_PRIVATE | GMEM_MAP_ANON, -1, 0);
	if (gr < 0) { fprintf(stderr, "FAIL: gmem_map %ld\n", gr); return 2; }
	struct guest_sys gs = { .win = win, .win_size = WIN_SZ, .use_gmem = true };
	if (guest_sys_win_init(&gs, MMAP_LO, MMAP_HI)) { fprintf(stderr, "FAIL: guest_sys_win_init\n"); return 2; }
	struct ppc_mach_ctx ctx = { win, WIN_SZ, &gs };
	int fail = 0;

	/* 1. NDR swap BE -> LE -> BE + no-op (int_rep is byte 4, mig_encoding is byte 3) */
	uint8_t ndr[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0x12, 0x34, 0x56, 0x78 };
	ppc_mach_ndr_swap_u32(ndr, 1, 1);
	uint32_t lew = 0;
	memcpy(&lew, ndr + 8, 4);
	fail |= check(ndr[3] == 0 && ndr[4] == 1 && lew == 0x12345678u, "ndr BE->LE");
	ppc_mach_ndr_swap_u32(ndr, 1, 1);
	memcpy(&lew, ndr + 8, 4);
	fail |= check(ndr[3] == 0 && ndr[4] == 1 && lew == 0x12345678u, "ndr no-op");
	ppc_mach_ndr_swap_u32(ndr, 1, 0);
	fail |= check(ndr[3] == 0 && ndr[4] == 0 && be32(ndr + 8) == 0x12345678u, "ndr LE->BE");
	ppc_mach_ndr_swap_u32(NULL, 1, 1);

	/* 2. Message header + port descriptor translation & negative bounds */
	uint8_t gmsg[64] = { 0 }, hmsg[64] = { 0 }, back[64] = { 0 };
	put32_be(gmsg + 0, MACH_MSGH_BITS_COMPLEX | 0x13u);
	put32_be(gmsg + 4, 44);
	put32_be(gmsg + 8, 0x11223344u);
	put32_be(gmsg + 12, 0x55667788u);
	put32_be(gmsg + 20, 0x400000cfu);
	put32_be(gmsg + 24, 1);
	put32_be(gmsg + 28, 0xaabbccddu);
	gmsg[38] = MACH_MSG_TYPE_COPY_SEND;
	gmsg[39] = MACH_MSG_PORT_DESCRIPTOR;
	gmsg[40] = 'X'; gmsg[41] = 'P'; gmsg[42] = 'C'; gmsg[43] = '!';
	uint32_t nd = 0, outsz = 0;
	fail |= check(ppc_mach_msg_to_host(gmsg, 44, hmsg, sizeof hmsg, &nd) == KERN_SUCCESS && nd == 1, "to_host complex");
	mach_msg_header_t hh;
	mach_msg_port_descriptor_t hd;
	memcpy(&hh, hmsg, sizeof hh);
	memcpy(&hd, hmsg + 28, sizeof hd);
	fail |= check(hh.msgh_remote_port == 0x11223344u && hh.msgh_id == 0x400000cf && hd.name == 0xaabbccddu && hd.disposition == MACH_MSG_TYPE_COPY_SEND, "to_host fields");
	fail |= check(ppc_mach_msg_from_host(hmsg, sizeof back, back, &outsz) == KERN_SUCCESS && outsz == 44 && !memcmp(gmsg, back, 44), "round-trip bytes");
	gmsg[39] = MACH_MSG_OOL_DESCRIPTOR;
	fail |= check(ppc_mach_msg_to_host(gmsg, 44, hmsg, sizeof hmsg, 0) == MACH_SEND_INVALID_TYPE, "reject OOL to_host");
	hmsg[39] = MACH_MSG_OOL_DESCRIPTOR;
	fail |= check(ppc_mach_msg_from_host(hmsg, sizeof back, back, 0) == MACH_RCV_INVALID_TYPE, "reject OOL from_host");
	fail |= check(ppc_mach_msg_to_host(gmsg, 20, hmsg, sizeof hmsg, 0) == MACH_SEND_MSG_TOO_SMALL, "reject short to_host");
	fail |= check(ppc_mach_msg_to_host(gmsg, 44, hmsg, 32, 0) == MACH_SEND_TOO_LARGE, "reject large to_host");
	fail |= check(ppc_mach_msg_to_host(gmsg, 28, hmsg, sizeof hmsg, 0) == MACH_SEND_INVALID_DATA, "reject trunc desc");
	fail |= check(ppc_mach_msg_from_host(hmsg, 20, back, 0) == MACH_RCV_TOO_LARGE, "reject small rcv_cap");

	/* 3. Self ports, port_allocate, unhandled trap */
	uint32_t args[7] = { 0 }, task = 0, rp = 0, r = 0;
	fail |= check(ppc_mach_trap(&ctx, -28, args, &task) == 1 && task == mach_task_self(), "task_self");
	fail |= check(ppc_mach_trap(&ctx, -26, args, &rp) == 1 && rp != 0 && rp != task, "reply_port");
	fail |= check(ppc_mach_trap(&ctx, -99, args, &r) == 0, "unhandled -99");
	args[0] = task; args[1] = MACH_PORT_RIGHT_RECEIVE; args[2] = DATA_AT;
	fail |= check(ppc_mach_trap(&ctx, -16, args, &r) == 1 && r == KERN_SUCCESS, "port_allocate");
	uint32_t q = be32(win + DATA_AT);
	fail |= check(q != 0, "port_allocate BE nonzero");
	args[2] = 0x100;
	fail |= check(ppc_mach_trap(&ctx, -16, args, &r) == 1 && r == KERN_INVALID_ADDRESS, "port_allocate bad ptr");

	/* 4. vm_allocate anywhere/fixed/overlap/bad-ptr/zero/deallocate */
	args[0] = task; args[1] = DATA_AT + 4; args[2] = 8192; args[3] = 1;
	fail |= check(ppc_mach_trap(&ctx, -10, args, &r) == 1 && r == KERN_SUCCESS, "vm_allocate anywhere");
	uint32_t va = be32(win + DATA_AT + 4);
	fail |= check(va == MMAP_LO, "vm_allocate addr");
	win[va] = 0x5a;
	fail |= check(win[va] == 0x5a, "vm_allocate rw");
	args[3] = 0;
	fail |= check(ppc_mach_trap(&ctx, -10, args, &r) == 1 && r == KERN_NO_SPACE, "vm_allocate overlap");
	args[1] = 0x100; args[3] = 1;
	fail |= check(ppc_mach_trap(&ctx, -10, args, &r) == 1 && r == KERN_INVALID_ADDRESS, "vm_allocate bad ptr");
	args[1] = DATA_AT + 4; args[2] = 0;
	fail |= check(ppc_mach_trap(&ctx, -10, args, &r) == 1 && r == KERN_SUCCESS, "vm_allocate zero");
	args[1] = va; args[2] = 8192;
	fail |= check(ppc_mach_trap(&ctx, -12, args, &r) == 1 && r == KERN_SUCCESS, "vm_deallocate");
	args[1] = DATA_AT + 4; args[2] = 4096; args[3] = 0; put32_be(win + DATA_AT + 4, MMAP_LO);
	fail |= check(ppc_mach_trap(&ctx, -10, args, &r) == 1 && r == KERN_SUCCESS, "vm_allocate fixed");
	args[1] = MMAP_LO; args[2] = 4096;
	fail |= check(ppc_mach_trap(&ctx, -12, args, &r) == 1 && r == KERN_SUCCESS, "vm_deallocate fixed");

	/* a fixed vm_allocate and a vm_deallocate of the slot (guest_sys.h) are bad addresses */
	gs.slot = MMAP_HI; gs.slot_len = 4 * GMEM_PAGE;
	args[0] = task; args[1] = DATA_AT + 4; args[2] = 4096; args[3] = 0; put32_be(win + DATA_AT + 4, MMAP_HI);
	fail |= check(ppc_mach_trap(&ctx, -10, args, &r) == 1 && r == KERN_INVALID_ADDRESS, "vm_allocate at the slot");
	args[1] = MMAP_HI;
	fail |= check(ppc_mach_trap(&ctx, -12, args, &r) == 1 && r == KERN_INVALID_ADDRESS, "vm_deallocate at the slot");
	gs.slot_len = 0;

	/* 5. MIG 3409 (BE + LE request, bad which, bad reply port) + unknown MIG -303 */
	uint32_t mbuf = DATA_AT + 0x100;
	memset(win + mbuf, 0, 64);
	put32_be(win + mbuf + 0, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE));
	put32_be(win + mbuf + 4, 36);
	put32_be(win + mbuf + 8, task);
	put32_be(win + mbuf + 12, rp);
	put32_be(win + mbuf + 20, 3409);
	put32_be(win + mbuf + 32, 4); /* TASK_BOOTSTRAP_PORT */
	uint32_t margs[7] = { mbuf, MACH_SEND_MSG | MACH_RCV_MSG, 36, 40, rp, 0, 0 };
	fail |= check(ppc_mach_trap(&ctx, -31, margs, &r) == 1 && r == KERN_SUCCESS, "MIG 3409 ok");
	fail |= check(be32(win + mbuf + 0) == (MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0)), "MIG 3409 bits");
	fail |= check(be32(win + mbuf + 4) == 40 && be32(win + mbuf + 8) == rp && be32(win + mbuf + 20) == 3509 && be32(win + mbuf + 24) == 1 && be32(win + mbuf + 28) != 0, "MIG 3409 port");
	mach_port_deallocate(mach_task_self(), be32(win + mbuf + 28));
	/* Also verify LE NDR request (int_rep=1 at byte 4) is NOT swapped. */
	memset(win + mbuf, 0, 64);
	put32_be(win + mbuf + 0, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE));
	put32_be(win + mbuf + 4, 36); put32_be(win + mbuf + 8, task); put32_be(win + mbuf + 12, rp);
	put32_be(win + mbuf + 20, 3409); win[mbuf + 28] = 1; win[mbuf + 32] = 4;
	fail |= check(ppc_mach_trap(&ctx, -31, margs, &r) == 1 && r == KERN_SUCCESS && be32(win + mbuf + 24) == 1 && be32(win + mbuf + 28) != 0, "MIG 3409 LE NDR");
	mach_port_deallocate(mach_task_self(), be32(win + mbuf + 28));
	/* Reject reply port 0. */
	put32_be(win + mbuf + 0, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE));
	put32_be(win + mbuf + 4, 36); put32_be(win + mbuf + 8, task); put32_be(win + mbuf + 12, 0);
	put32_be(win + mbuf + 20, 3409); win[mbuf + 28] = 0; put32_be(win + mbuf + 32, 4);
	uint32_t margs0[7] = { mbuf, MACH_SEND_MSG | MACH_RCV_MSG, 36, 40, 0, 0, 0 };
	fail |= check(ppc_mach_trap(&ctx, -31, margs0, &r) == 1 && r == KERN_INVALID_ARGUMENT, "MIG 3409 null reply port");
	put32_be(win + mbuf + 0, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE));
	put32_be(win + mbuf + 4, 36); put32_be(win + mbuf + 8, task); put32_be(win + mbuf + 12, rp);
	put32_be(win + mbuf + 20, 3409); put32_be(win + mbuf + 24, 0); put32_be(win + mbuf + 28, 0); put32_be(win + mbuf + 32, 99);
	fail |= check(ppc_mach_trap(&ctx, -31, margs, &r) == 1 && r == KERN_SUCCESS && be32(win + mbuf + 4) == 36 && be32(win + mbuf + 20) == 3509 && win[mbuf + 28] == 0 && be32(win + mbuf + 32) != 0, "MIG 3409 bad which");
	put32_be(win + mbuf + 0, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE));
	put32_be(win + mbuf + 4, 36); put32_be(win + mbuf + 8, task); put32_be(win + mbuf + 12, rp);
	put32_be(win + mbuf + 20, 9999); put32_be(win + mbuf + 24, 0); put32_be(win + mbuf + 28, 0); put32_be(win + mbuf + 32, 0);
	fail |= check(ppc_mach_trap(&ctx, -31, margs, &r) == 1 && r == KERN_SUCCESS && be32(win + mbuf + 4) == 36 && be32(win + mbuf + 20) == 10099 && win[mbuf + 28] == 0 && (int32_t)be32(win + mbuf + 32) == -303, "MIG unknown -303");

	/* 6. Queue loopback mach_msg + RCV_TIMEOUT */
	args[0] = task; args[1] = q; args[2] = q; args[3] = MACH_MSG_TYPE_MAKE_SEND;
	fail |= check(ppc_mach_trap(&ctx, -21, args, &r) == 1 && r == KERN_SUCCESS, "insert_right");
	memset(win + mbuf, 0, 64);
	put32_be(win + mbuf + 0, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0));
	put32_be(win + mbuf + 4, 28); put32_be(win + mbuf + 8, q); put32_be(win + mbuf + 20, 0x5100); put32_be(win + mbuf + 24, 0xfeedfaceu);
	uint32_t sargs[7] = { mbuf, MACH_SEND_MSG | MACH_SEND_TIMEOUT, 28, 0, 0, 1000, 0 };
	fail |= check(ppc_mach_trap(&ctx, -31, sargs, &r) == 1 && r == KERN_SUCCESS, "loopback send");
	memset(win + mbuf, 0, 64);
	uint32_t rargs[7] = { mbuf, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, 64, q, 1000, 0 };
	fail |= check(ppc_mach_trap(&ctx, -31, rargs, &r) == 1 && r == KERN_SUCCESS && be32(win + mbuf + 20) == 0x5100 && be32(win + mbuf + 24) == 0xfeedfaceu, "loopback recv");
	fail |= check(ppc_mach_trap(&ctx, -31, rargs, &r) == 1 && r == MACH_RCV_TIMED_OUT, "rcv timeout");

	/* Cleanup ports */
	args[0] = task; args[1] = q;
	fail |= check(ppc_mach_trap(&ctx, -18, args, &r) == 1 && r == KERN_SUCCESS, "port_deallocate");
	args[2] = MACH_PORT_RIGHT_RECEIVE; args[3] = (uint32_t)-1;
	fail |= check(ppc_mach_trap(&ctx, -19, args, &r) == 1 && r == KERN_SUCCESS, "port_mod_refs q");
	args[1] = rp;
	fail |= check(ppc_mach_trap(&ctx, -19, args, &r) == 1 && r == KERN_SUCCESS, "port_mod_refs rp");
	if (fail) return 3;
	printf("ppc_mach_unit OK\n");
	return 0;
}
