// SPDX-License-Identifier: GPL-3.0-only
// region_test: regions, doorbells and the client's channel table (H1). Usage: region_test MODE
//   region (provider helpers, one process)   cregion (the client's helper against the provider's)
// One line per case: "ok   NAME" or "FAIL NAME: got G, want W". Exit status 1 if a case failed.
#include "dh_region.h"
#include "../client/dh_client_region.h"
#include <mach/mach_vm.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define T mach_task_self()
static int fails, ncases;
static void expect(const char *name, long got, long want)
{
	ncases++;
	if (got == want) printf("ok   %s\n", name); else { printf("FAIL %s: got %ld, want %ld\n", name, got, want); fails++; }
	fflush(stdout);
}

// Memory entries of this task, counted by kernel object type (the region cases hold a positive control), and the sum of all user references
// to every name that is not a kernel object: a leaked right shows in one of them.
static int entries(void)
{
	mach_port_name_array_t nm; mach_port_type_array_t ty; mach_msg_type_number_t nn = 0, nt = 0; int n = 0;
	if (mach_port_names(T, &nm, &nn, &ty, &nt)) return -1;
	for (unsigned i = 0; i < nn; i++) {
		natural_t k = 0; mach_vm_address_t a;
		if (!(ty[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(T, nm[i], &k, &a) && k == IPC_OTYPE_NAMED_ENTRY) n++;
	}
	vm_deallocate(T, (vm_address_t)nm, nn * sizeof *nm); vm_deallocate(T, (vm_address_t)ty, nt * sizeof *ty);
	return n;
}
static int refs(void)
{
	mach_port_name_array_t nm; mach_port_type_array_t ty; mach_msg_type_number_t nn = 0, nt = 0; int n = 0;
	if (mach_port_names(T, &nm, &nn, &ty, &nt)) return -1;
	for (unsigned i = 0; i < nn; i++) {
		natural_t k = 0; mach_vm_address_t a; mach_port_urefs_t u = 0;
		if (!(ty[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(T, nm[i], &k, &a) && k && k != IPC_OTYPE_UNKNOWN) continue; // threads and the like
		for (mach_port_right_t r = MACH_PORT_RIGHT_SEND; r <= MACH_PORT_RIGHT_DEAD_NAME; r++) if (!mach_port_get_refs(T, nm[i], r, &u)) n += (int)u;
	}
	vm_deallocate(T, (vm_address_t)nm, nn * sizeof *nm); vm_deallocate(T, (vm_address_t)ty, nt * sizeof *ty);
	return n;
}
// 1 if some byte of [a, a + n) is mapped.
static int mapped(uint64_t a, uint64_t n)
{
	mach_vm_address_t at = a; mach_vm_size_t sz = 0; vm_region_basic_info_data_64_t i; mach_msg_type_number_t c = VM_REGION_BASIC_INFO_COUNT_64; mach_port_t o;
	if (mach_vm_region(T, &at, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&i, &c, &o)) return 0;
	return at < a + n;
}
// A child that runs f and reports how it ended: its signal, or 1000 + exit status. Only ever signals itself.
static int child(void (*f)(void *), void *arg)
{
	pid_t p = fork(); int st = 0;
	if (!p) { f(arg); _exit(0); }
	if (p < 0 || waitpid(p, &st, 0) != p) return -1;
	return WIFSIGNALED(st) ? WTERMSIG(st) : 1000 + WEXITSTATUS(st);
}
static void write_byte(void *p) { signal(SIGSEGV, SIG_DFL); signal(SIGBUS, SIG_DFL); *(volatile char *)p = 1; } // default actions: a sanitizer would handle the signal and print a report

static void region_cases(void)
{
	static const uint64_t MiB = 1 << 20;
	expect("round: 0 is refused", dh_region_round(0), 0);
	expect("round: 1 is one unit", dh_region_round(1), DH_REGION_UNIT);
	expect("round: a unit stays", dh_region_round(DH_REGION_UNIT), DH_REGION_UNIT);
	expect("round: a unit and a byte is two", dh_region_round(DH_REGION_UNIT + 1), 2 * DH_REGION_UNIT);
	expect("round: the largest region stays", dh_region_round(DH_REGION_MAX), DH_REGION_MAX);
	expect("round: one byte over the largest is refused", dh_region_round(DH_REGION_MAX + 1ull), 0);
	expect("round: 2^32 is refused", dh_region_round(1ull << 32), 0);
	expect("round: 2^32 + 1 does not truncate", dh_region_round((1ull << 32) + 1), 0);
	expect("round: UINT64_MAX does not wrap", dh_region_round(UINT64_MAX), 0);
	int e0 = entries(), r0 = refs();
	dh_region r, z = { 0 };
	expect("create: 0 bytes is DH_E_INVAL", dh_region_create(&r, 0), DH_E_INVAL);
	expect("create: too big is DH_E_INVAL", dh_region_create(&r, 1ull << 32), DH_E_INVAL);
	expect("create: an error leaves an empty object", memcmp(&r, &z, sizeof r), 0);
	expect("create: 16 KiB + 1 byte", dh_region_create(&r, DH_REGION_UNIT + 1), DH_OK);
	expect("create: the size is rounded", r.size, 2 * DH_REGION_UNIT);
	uint64_t at = (uint64_t)(uintptr_t)r.addr;
	expect("entries: one entry after a create (positive control)", entries(), e0 + 1);
	expect("create: the memory is zero", ((char *)r.addr)[0] + ((char *)r.addr)[r.size - 1], 0);
	dh_region_destroy(&r);
	expect("destroy: no entry left", entries(), e0);
	expect("destroy: the mapping is gone", mapped(at, 1), 0);
	expect("destroy: the object is empty", memcmp(&r, &z, sizeof r), 0);
	dh_region_destroy(&r); dh_region_destroy(&z);
	expect("destroy: twice, and on a zero object, is fine", entries(), e0);
	// Above 128 MiB an entry over mach_vm_allocate memory comes back short; a named entry must not.
	expect("create: 200 MiB", dh_region_create(&r, 200 * MiB), DH_OK);
	expect("create: 200 MiB granted in full", r.size, 200 * MiB);
	((volatile char *)r.addr)[r.size - 1] = 0x5a;
	expect("create: the last byte of 200 MiB is writable and reads back", ((volatile char *)r.addr)[r.size - 1], 0x5a);
	mach_port_t ro = 0;
	expect("readonly: a slice off the unit is DH_E_INVAL", dh_region_sub_readonly(&r, 1, DH_REGION_UNIT, &ro), DH_E_INVAL);
	expect("readonly: size 0 is DH_E_INVAL", dh_region_sub_readonly(&r, 0, 0, &ro), DH_E_INVAL);
	expect("readonly: past the end is DH_E_INVAL", dh_region_sub_readonly(&r, r.size - DH_REGION_UNIT, 2 * DH_REGION_UNIT, &ro), DH_E_INVAL);
	expect("readonly: off past the end does not wrap", dh_region_sub_readonly(&r, 0xFFFFC000u, DH_REGION_UNIT, &ro), DH_E_INVAL);
	expect("readonly: no right after an error", ro, MACH_PORT_NULL);
	uint32_t off = r.size - 2 * DH_REGION_UNIT;
	expect("readonly: the last two units", dh_region_sub_readonly(&r, off, 2 * DH_REGION_UNIT, &ro), DH_OK);
	expect("entries: two entries now", entries(), e0 + 2);
	mach_vm_address_t a = 0, b = 0, c = 0;
	expect("readonly: maps read-only", mach_vm_map(T, &a, 2 * DH_REGION_UNIT, 0, VM_FLAGS_ANYWHERE, ro, 0, FALSE, VM_PROT_READ, VM_PROT_READ, VM_INHERIT_NONE), KERN_SUCCESS);
	expect("readonly: shows the provider's last byte", ((volatile char *)a)[2 * DH_REGION_UNIT - 1], 0x5a);
	int sig = child(write_byte, (void *)(uintptr_t)a);
	expect("readonly: a write kills the writer (SIGBUS or SIGSEGV)", sig == SIGBUS || sig == SIGSEGV, 1);
	expect("readonly: cannot be made writable", mach_vm_protect(T, a, 2 * DH_REGION_UNIT, FALSE, VM_PROT_READ | VM_PROT_WRITE), KERN_PROTECTION_FAILURE);
	expect("readonly: cannot be mapped writable", mach_vm_map(T, &b, 2 * DH_REGION_UNIT, 0, VM_FLAGS_ANYWHERE, ro, 0, FALSE, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE) != KERN_SUCCESS, 1);
	expect("readonly: cannot map beyond the slice", mach_vm_map(T, &c, 3 * DH_REGION_UNIT, 0, VM_FLAGS_ANYWHERE, ro, 0, FALSE, VM_PROT_READ, VM_PROT_READ, VM_INHERIT_NONE) != KERN_SUCCESS, 1);
	((volatile char *)r.addr)[off] = 0x33;
	expect("readonly: the slice is the same memory", ((volatile char *)a)[0], 0x33);
	mach_vm_deallocate(T, a, 2 * DH_REGION_UNIT); mach_port_deallocate(T, ro);
	dh_region_destroy(&r);
	expect("readonly: no entry left", entries(), e0);
	int bad = 0;
	for (int i = 0; i < 50 && !bad; i++) {
		if (dh_region_create(&r, 150 * MiB) || dh_region_sub_readonly(&r, 0, DH_REGION_UNIT, &ro)) { bad = 1; break; }
		mach_port_deallocate(T, ro); dh_region_destroy(&r);
	}
	expect("50 rounds of 150 MiB: every create worked", bad, 0);
	expect("50 rounds: entries back", entries(), e0);
	expect("50 rounds: references back", refs(), r0);
}

static void cregion_cases(void)
{
	static const uint64_t MiB = 1 << 20;
	int e0 = entries(), r0 = refs();
	dh_region r, s;
	uint64_t a = 0, b = 0;
	mach_port_t ro = 0, junk = 0;
	dh_region_create(&r, 200 * MiB);
	expect("map: 200 MiB read-write", dh_cregion_map(r.entry, r.size, DH_MAP_READ | DH_MAP_WRITE, &a), DH_OK);
	((volatile char *)a)[r.size - 1] = 0x61;
	expect("map: the client's last byte is the provider's", ((volatile char *)r.addr)[r.size - 1], 0x61);
	((volatile char *)r.addr)[r.size - 1] = 0x62;
	expect("map: the provider's last byte is the client's", ((volatile char *)a)[r.size - 1], 0x62);
	expect("map: a smaller size maps a part", dh_cregion_map(r.entry, DH_REGION_UNIT, DH_MAP_READ, &b), DH_OK);
	dh_cregion_unmap(b, DH_REGION_UNIT);
	dh_cregion_unmap(a, r.size);
	expect("unmap: the mapping is gone", mapped(a, 1), 0);
	dh_region_create(&s, r.size - DH_REGION_UNIT);
	a = b = 0;
	expect("a shorter entry than promised is refused", dh_cregion_map(s.entry, r.size, DH_MAP_READ | DH_MAP_WRITE, &a), DH_E_PROVIDER);
	expect("a shorter entry: nothing was mapped", a, 0);
	expect("the same entry at its own size is fine", dh_cregion_map(s.entry, s.size, DH_MAP_READ, &a), DH_OK);
	dh_cregion_unmap(a, s.size);
	dh_region_destroy(&s);
	expect("a read-only slice maps read-only", dh_region_sub_readonly(&r, 0, 2 * DH_REGION_UNIT, &ro) + dh_cregion_map(ro, 2 * DH_REGION_UNIT, DH_MAP_READ, &a), DH_OK);
	int sig = child(write_byte, (void *)(uintptr_t)a);
	expect("a read-only mapping cannot be written", sig == SIGBUS || sig == SIGSEGV, 1);
	expect("a read-only mapping cannot be made writable", mach_vm_protect(T, a, 2 * DH_REGION_UNIT, FALSE, VM_PROT_READ | VM_PROT_WRITE), KERN_PROTECTION_FAILURE);
	expect("a read-only entry is refused for write", dh_cregion_map(ro, 2 * DH_REGION_UNIT, DH_MAP_READ | DH_MAP_WRITE, &b), DH_E_PROVIDER);
	expect("a slice is refused at a larger size", dh_cregion_map(ro, 3 * DH_REGION_UNIT, DH_MAP_READ, &b), DH_E_PROVIDER);
	dh_cregion_unmap(a, 2 * DH_REGION_UNIT);
	expect("read-write mapping of the whole region, then made read-only: max protection stays write",
	       dh_cregion_map(r.entry, r.size, DH_MAP_READ | DH_MAP_WRITE, &a) + (mach_vm_protect(T, a, r.size, FALSE, VM_PROT_READ) != KERN_SUCCESS), DH_OK);
	dh_cregion_unmap(a, r.size);
	expect("a read-only mapping of a read-write entry cannot be made writable", dh_cregion_map(r.entry, r.size, DH_MAP_READ, &a) + (mach_vm_protect(T, a, r.size, FALSE, VM_PROT_READ | VM_PROT_WRITE) != KERN_PROTECTION_FAILURE), DH_OK);
	dh_cregion_unmap(a, r.size);
	mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &junk); mach_port_insert_right(T, junk, junk, MACH_MSG_TYPE_MAKE_SEND);
	expect("a port that is no memory entry is refused", dh_cregion_map(junk, DH_REGION_UNIT, DH_MAP_READ, &a), DH_E_PROVIDER);
	mach_port_deallocate(T, junk); mach_port_mod_refs(T, junk, MACH_PORT_RIGHT_RECEIVE, -1);
	expect("a NULL entry is DH_E_INVAL", dh_cregion_map(MACH_PORT_NULL, DH_REGION_UNIT, DH_MAP_READ, &a), DH_E_INVAL);
	expect("a dead entry is DH_E_INVAL", dh_cregion_map(MACH_PORT_DEAD, DH_REGION_UNIT, DH_MAP_READ, &a), DH_E_INVAL);
	expect("size 0 is DH_E_INVAL", dh_cregion_map(r.entry, 0, DH_MAP_READ, &a), DH_E_INVAL);
	expect("a size off the unit is DH_E_INVAL", dh_cregion_map(r.entry, DH_REGION_UNIT + 1, DH_MAP_READ, &a), DH_E_INVAL);
	expect("prot 0 is DH_E_INVAL", dh_cregion_map(r.entry, DH_REGION_UNIT, 0, &a), DH_E_INVAL);
	expect("write without read is DH_E_INVAL", dh_cregion_map(r.entry, DH_REGION_UNIT, DH_MAP_WRITE, &a), DH_E_INVAL);
	expect("an unknown prot bit is DH_E_INVAL", dh_cregion_map(r.entry, DH_REGION_UNIT, DH_MAP_READ | 0x8, &a), DH_E_INVAL);
	expect("a NULL address is DH_E_INVAL", dh_cregion_map(r.entry, DH_REGION_UNIT, DH_MAP_READ, 0), DH_E_INVAL);
	expect("entries: the region's and the slice's are still there (positive control)", entries(), e0 + 2);
	dh_cregion_release(ro); dh_cregion_release(MACH_PORT_NULL); dh_cregion_release(MACH_PORT_DEAD);
	expect("release: the slice's entry is gone", entries(), e0 + 1);
	dh_region_destroy(&r);
	expect("no entry left", entries(), e0);
	int bad = 0;
	for (int i = 0; i < 50; i++) {
		dh_region_create(&r, 150 * MiB); dh_region_sub_readonly(&r, 0, DH_REGION_UNIT, &ro);
		bad += dh_cregion_map(r.entry, r.size, DH_MAP_READ | DH_MAP_WRITE, &a) + dh_cregion_map(ro, DH_REGION_UNIT, DH_MAP_READ, &b);
		bad += dh_cregion_map(ro, DH_REGION_UNIT, DH_MAP_READ | DH_MAP_WRITE, &b) != DH_E_PROVIDER;
		dh_cregion_unmap(a, r.size); dh_cregion_unmap(b, DH_REGION_UNIT); dh_cregion_release(ro); dh_region_destroy(&r);
		bad += mapped(a, 1);
	}
	expect("50 rounds: every result as expected", bad, 0);
	expect("50 rounds: entries back", entries(), e0);
	expect("50 rounds: references back", refs(), r0);
}

int main(int argc, char **argv)
{
	const char *m = argc > 1 ? argv[1] : "";
	setvbuf(stdout, 0, _IOLBF, 0);
	if (!strcmp(m, "region")) region_cases();
	else if (!strcmp(m, "cregion")) cregion_cases();
	else { fprintf(stderr, "usage: region_test region|cregion\n"); return 2; }
	printf("CASES %d\n", ncases);
	return fails != 0;
}
