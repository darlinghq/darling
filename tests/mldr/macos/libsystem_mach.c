/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest on the private libSystem: self ports and port lifecycle. Prints name=0xVALUE lines (libsystem_mach.sh checks them). */
#include "mach_guest.h"

int main(void)
{
	u32 task = mach_task_self(), thr = mach_thread_self(), host = mach_host_self(), rp = mach_reply_port(), name = 0;
	outn("task_self_stable", task && mach_task_self() == task);
	outn("names_distinct", task != thr && task != host && task != rp && thr != host && thr != rp && host != rp);
	outn("allocate_kr", mach_port_allocate(task, 1, &name));
	outn("insert_right_kr", mach_port_insert_right(task, name, name, 20));
	outn("dealloc_kr", mach_port_deallocate(task, name));
	outn("dealloc_again_kr", mach_port_deallocate(task, name));
	u32 n2 = 0, cn = 0;
	mach_port_allocate(task, 1, &n2);
	outn("mod_refs_drop_kr", mach_port_mod_refs(task, n2, 1, -1));
	outn("mod_refs_again_fails", mach_port_mod_refs(task, n2, 1, -1) != 0);
	struct { u32 flags, pad; u64 qlimit; u32 stflags, pad2; u64 ctx; } co = { 1, 0, 5, 0, 0, 0 };
	outn("construct_kr", mach_port_construct(task, &co, 0, &cn));
	outn("destruct_kr", mach_port_destruct(task, cn, 0, 0));
	u64 addr = 0;
	outn("vm_allocate_kr", vm_allocate(task, &addr, 0x4000, 1));
	outn("vm_allocate_aligned", addr && (addr & 0x3fff) == 0);
	if (addr) { *(volatile int *)addr = 7; outn("vm_dealloc_kr", vm_deallocate(task, addr, 0x4000)); }
	_exit(0);
	return 0;
}
