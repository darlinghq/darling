/* SPDX-License-Identifier: GPL-3.0-only */
/* What a table's open step may rely on in the window ppcg_host hands it (struct hl_host_env), checked at the start of
 * every bridged run, as the classic lane's provider (m68k_bridge.h, m68kb_host) demands it: base a non-zero multiple of the
 * host page; guest_size exactly 4 GiB and every page of [base, base + guest_size) a mapping (PROT_NONE where the guest has nothing, never
 * a hole); guard_after at least a host page and a multiple of it, mapped without access right behind the window; pin (ppcg_pin_rules, after the seal) that
 * refuses a range with an unmapped page (or one that ends past the window) and pins nothing then, and accepts the stack. The
 * map is read with mach_vm_region on this process itself. Returns NULL, or what is wrong. */
#ifndef PPCG_WINDOW_CHECK_H
#define PPCG_WINDOW_CHECK_H
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "hostlib/hl_bind.h"
#include "host/ha_page.h"

static const char *ppcg_window_rules(const struct hl_host_env *e)
{
	const uint64_t pg = HA_PAGE_SIZE, base = (uint64_t)(uintptr_t)e->base;
	if (!base || base % pg) return "the window's base is 0 or not a multiple of the host page";
	if (e->guest_size != 1ull << 32) return "the window is not exactly 4 GiB";
	if (e->guard_after < pg || e->guard_after % pg) return "guard_after is not a whole number of host pages, at least one";
	if (!e->pin || !e->unpin) return "pin or unpin is missing";
	const uint64_t end = base + e->guest_size + e->guard_after; /* the window and its guard, with no gap between */
	for (uint64_t at = base; at < end;) {
		mach_vm_address_t a = at;
		mach_vm_size_t sz = 0;
		vm_region_basic_info_data_64_t info;
		mach_msg_type_number_t n = VM_REGION_BASIC_INFO_COUNT_64;
		mach_port_t obj;
		if (mach_vm_region(mach_task_self(), &a, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &n, &obj) != KERN_SUCCESS || a > at)
			return at < base + e->guest_size ? "a page of the guest's 4 GiB is not a mapping (a hole)" : "the guard behind the window is not a mapping";
		at = a + sz;
	}
	/* the guard begins where the window ends, and nothing of the window is beyond it */
	mach_vm_address_t g = base + e->guest_size;
	mach_vm_size_t gs = 0;
	vm_region_basic_info_data_64_t gi;
	mach_msg_type_number_t gn = VM_REGION_BASIC_INFO_COUNT_64;
	mach_port_t o2;
	if (mach_vm_region(mach_task_self(), &g, &gs, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&gi, &gn, &o2) != KERN_SUCCESS || g != base + e->guest_size ||
	    gi.protection != VM_PROT_NONE || gs < e->guard_after)
		return "the guard behind the window is not one inaccessible mapping of guard_after bytes";
	return NULL;
}

/* What pin does, asked after the seal (before it the window is empty: a pin fails closed, and no open step may use it). */
__attribute__((unused)) static const char *ppcg_pin_rules(const struct hl_host_env *e)
{
	const uint64_t pg = HA_PAGE_SIZE;
	/* the last page of the guest stack (ppcg_host.c: STACK_HI = 0xF0000000) is mapped, the zero page and the window's end are not */
	if (e->pin(0xF0000000u - pg, pg, HL_ACC_R | HL_ACC_W)) return "pin refused the last host page of the guest stack";
	e->unpin(0xF0000000u - pg, pg);
	if (!e->pin(0, 16, HL_ACC_R)) { e->unpin(0, 16); return "pin accepted the unmapped zero page"; }
	if (!e->pin(0xFFFFFFF0u, 0x20, HL_ACC_R)) { e->unpin(0xFFFFFFF0u, 0x20); return "pin accepted a range that ends past the window"; }
	if (!e->pin(0xEFFFFFF0u, 0x20, HL_ACC_R)) { e->unpin(0xEFFFFFF0u, 0x20); return "pin accepted a range that is half mapped"; }
	return NULL;
}
#endif
