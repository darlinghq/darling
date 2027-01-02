// SPDX-License-Identifier: GPL-3.0-only
// region_test: regions, doorbells and the client's channel table (H1). Usage: region_test MODE
//   region (provider helpers, one process)   cregion (the client's helper against the provider's)
//   bell (doorbells in one process)
// One line per case: "ok   NAME" or "FAIL NAME: got G, want W". Exit status 1 if a case failed.
#include "dh_region.h"
#include "dh_bell.h"
#include "dh_pbell.h"
#include "darlinghost_host.h"
#include "dh_bootstrap_raw.h"
#include "dh_ring.h"
#include "machsrv.h"
#include "dh_test_spawn.h"
#include "region_kind.h"
#include "../client/dh_client_chan.h"
#include "dh_hostile.h"
#include "../client/dh_client_region.h"
#include <dispatch/dispatch.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <setjmp.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <servers/bootstrap.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations" // bootstrap_register: the test gives the child a way to the test's machsrv


#define T mach_task_self()
static int fails, ncases;
static void expect(const char *name, long got, long want)
{
	ncases++;
	if (got == want) printf("ok   %s\n", name); else { printf("FAIL %s: got %ld, want %ld\n", name, got, want); fails++; }
	fflush(stdout);
}

static long now_ms(void) { return (long)(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000); }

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
#ifdef __x86_64__
#define DISPATCH_WOBBLE 4 // Rosetta: libdispatch's own ports for the source's queue thread
#define REFS_SLACK 4
#define LAST_RIGHT MACH_PORT_RIGHT_SEND_ONCE // Rosetta frees the ports of dead threads late: their dead names would come and go (known-issues.md); the growth over rounds counts them (refs_n(1))
#else
#define DISPATCH_WOBBLE 0
#define REFS_SLACK 0
#define LAST_RIGHT MACH_PORT_RIGHT_DEAD_NAME
#endif
static int refs_n(int dead)
{
	mach_port_name_array_t nm; mach_port_type_array_t ty; mach_msg_type_number_t nn = 0, nt = 0; int n = 0;
	if (mach_port_names(T, &nm, &nn, &ty, &nt)) return -1;
	for (unsigned i = 0; i < nn; i++) {
		natural_t k = 0; mach_vm_address_t a; mach_port_urefs_t u = 0;
		if (!(ty[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(T, nm[i], &k, &a) && k && k != IPC_OTYPE_UNKNOWN) continue; // threads and the like
		for (mach_port_right_t r = MACH_PORT_RIGHT_SEND; r <= (dead ? MACH_PORT_RIGHT_DEAD_NAME : LAST_RIGHT); r++) if (!mach_port_get_refs(T, nm[i], r, &u)) n += (int)u;
	}
	vm_deallocate(T, (vm_address_t)nm, nn * sizeof *nm); vm_deallocate(T, (vm_address_t)ty, nt * sizeof *ty);
	return n;
}
// How many references above base are left after up to 3 s: Rosetta frees the ports of dead threads late, so a count that falls back is no leak, one that stays is
static int refs(void) { return refs_n(0); }
static int refs_settle(int base, int dead) { int v = refs_n(dead); for (long end = now_ms() + 3000; v > base && now_ms() < end; v = refs_n(dead)) usleep(20000); return v > base ? v - base : 0; }
// 1 if some byte of [a, a + n) is mapped.
static int mapped(uint64_t a, uint64_t n)
{
	mach_vm_address_t at = a; mach_vm_size_t sz = 0; vm_region_basic_info_data_64_t i; mach_msg_type_number_t c = VM_REGION_BASIC_INFO_COUNT_64; mach_port_t o;
	if (mach_vm_region(T, &at, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&i, &c, &o)) return 0;
	return at < a + n;
}
// 1 if a write to *p faults (SIGSEGV or SIGBUS, caught here). A forked child would not do: the mappings are not inherited.
static sigjmp_buf jb;
static volatile sig_atomic_t probing;
static void on_fault(int sig) { if (probing) siglongjmp(jb, 1); signal(sig, SIG_DFL); raise(sig); }
static int write_faults(void *p)
{
	struct sigaction sa = { .sa_handler = on_fault, .sa_flags = SA_NODEFER }, o1, o2;
	int f = 0;
	sigaction(SIGSEGV, &sa, &o1); sigaction(SIGBUS, &sa, &o2);
	probing = 1;
	if (!sigsetjmp(jb, 1)) *(volatile char *)p = 1; else f = 1;
	probing = 0;
	sigaction(SIGSEGV, &o1, 0); sigaction(SIGBUS, &o2, 0);
	return f;
}
// A child that runs f and reports how it ended: its signal, or 1000 + exit status. Only ever signals itself.
static int child(void (*f)(void *), void *arg)
{
	pid_t p = fork(); int st = 0;
	if (!p) { f(arg); _exit(0); }
	if (p < 0 || waitpid(p, &st, 0) != p) return -1;
	if (WIFEXITED(st) && WEXITSTATUS(st) >= 200) return WEXITSTATUS(st) - 200; // the child's own handler below
	return WIFSIGNALED(st) ? WTERMSIG(st) : 1000 + WEXITSTATUS(st);
}
static sigjmp_buf pjf;
static void psig_fault(int sig) { (void)sig; siglongjmp(pjf, 1); }
// What a forked child finds where the parent's region is. The region has a pattern nobody else has; the child reads every word of its range and ends with
// 1000 + 0 (nothing readable: every page faults), 1 (mapped, but other bytes: a sanitizer or malloc may put something of its own in a hole) or 2 (OUR bytes).
// Only 2 is a defect. The map row asks the same of the memory object (object_id), not only whether something is there.
#if defined(__SANITIZE_THREAD__) || defined(__SANITIZE_ADDRESS__) || (defined(__has_feature) && (__has_feature(thread_sanitizer) || __has_feature(address_sanitizer)))
#define HOLE_MAY_BE_FILLED 1 // the sanitizer's runtime may map something of its own in a hole
#else
#define HOLE_MAY_BE_FILLED 0
#endif
struct fprobe { volatile uint64_t *a; size_t n; mach_vm_address_t addr; uint32_t obj; };
static uint64_t pat(size_t i) { return 0xd17a0c4e9b2f6a31ULL + i * 0x9e3779b97f4a7c15ULL; }
static void pat_fill(void *a, size_t n) { for (size_t i = 0; i < n / 8; i++) ((volatile uint64_t *)a)[i] = pat(i); }
static uint32_t obj_of(mach_vm_address_t a) // the identity of the memory object at a, 0 if nothing is mapped there
{
	mach_vm_address_t at = a; mach_vm_size_t sz = 0; natural_t depth = 0; vm_region_submap_info_data_64_t i; mach_msg_type_number_t c = VM_REGION_SUBMAP_INFO_COUNT_64;
	if (mach_vm_region_recurse(T, &at, &sz, &depth, (vm_region_recurse_info_t)&i, &c) || at > a) return 0;
	return i.object_id;
}
static void probe_words(void *arg)
{
	struct fprobe *f = arg; int ours = 0, other = 0; size_t pg = (size_t)getpagesize();
	struct sigaction sa = { .sa_handler = psig_fault, .sa_flags = SA_NODEFER };
	sigaction(SIGSEGV, &sa, 0); sigaction(SIGBUS, &sa, 0);
	for (size_t pos = 0; pos < f->n; pos += pg) {
		if (sigsetjmp(pjf, 1)) continue;
		for (size_t i = pos / 8; i < (pos + pg) / 8 && i < f->n / 8; i++) { if (f->a[i] == pat(i)) ours = 1; else other = 1; }
	}
	_exit(ours ? 2 : other ? 1 : 0);
}
static void probe_map(void *arg) { struct fprobe *f = arg; uint32_t o = obj_of(f->addr); _exit(!o ? 0 : o == f->obj ? 2 : 1); }
static struct fprobe fp;
static int probe_of(void (*fn)(void *), void *a, size_t n) { fp.a = a; fp.n = n; fp.addr = (mach_vm_address_t)(uintptr_t)a; fp.obj = obj_of(fp.addr); return child(fn, &fp); }

static sigjmp_buf pj;
static void psig(int s) { siglongjmp(pj, s); }
static volatile uint64_t psink;
static int probe_unaligned(const char *p) // 0, or the number of the signal that an unaligned 8-byte load gives
{
	struct sigaction sa = { .sa_handler = psig }, ob, os; int s;
	sigaction(SIGBUS, &sa, &ob); sigaction(SIGSEGV, &sa, &os);
	if (!(s = sigsetjmp(pj, 1))) psink = *(const volatile uint64_t *)(const void *)(p + 1); // deliberately unaligned
	sigaction(SIGBUS, &ob, 0); sigaction(SIGSEGV, &os, 0);
	return s;
}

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
	expect("readonly: a write to a read-write mapping does not fault (positive control)", write_faults(r.addr), 0);
	expect("readonly: a write faults", write_faults((void *)(uintptr_t)a), 1);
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
		if (i == 4) r0 = refs_n(1); // the growth over the other 45 rounds counts: a leak of one reference a round is 45 (Rosetta keeps a few ports of its own after the first calls)
	}
	expect("50 rounds of 150 MiB: every create worked", bad, 0);
	expect("50 rounds: entries back", entries(), e0);
	expect("50 rounds: references back", refs_settle(r0, 1), 0);
	{ dh_region f; dh_region_create(&f, DH_REGION_UNIT); pat_fill(f.addr, f.size); // the mapping is VM_INHERIT_NONE: a forked child does not get OUR memory
		int rd = probe_of(probe_words, f.addr, f.size), mp = probe_of(probe_map, f.addr, f.size);
		expect("fork: the region's object is known (its identity is not 0)", obj_of((mach_vm_address_t)(uintptr_t)f.addr) != 0, 1);
		if (HOLE_MAY_BE_FILLED) {
			expect("fork: a child never reads our bytes from the region's address", rd != 1002, 1);
			expect("fork: a child never finds our memory object in the region's address", mp != 1002, 1);
		} else {
			expect("fork: a child that reads the region's address faults on every page", rd, 1000);
			expect("fork: the child sees no region in its map", mp, 1000);
		}
		expect("fork: the parent's mapping is intact", ((volatile uint64_t *)f.addr)[1] == pat(1), 1);
		// positive control: memory that is inherited as shared is found as ours, by the bytes and by the object, plain and under a sanitizer
		mach_vm_address_t sh = 0; mach_vm_allocate(T, &sh, DH_REGION_UNIT, VM_FLAGS_ANYWHERE);
		pat_fill((void *)(uintptr_t)sh, DH_REGION_UNIT); mach_vm_inherit(T, sh, DH_REGION_UNIT, VM_INHERIT_SHARE);
		expect("fork: shared memory is read as ours (positive control)", probe_of(probe_words, (void *)(uintptr_t)sh, DH_REGION_UNIT), 1002);
		expect("fork: shared memory is found as our object (positive control)", probe_of(probe_map, (void *)(uintptr_t)sh, DH_REGION_UNIT), 1002);
		mach_vm_deallocate(T, sh, DH_REGION_UNIT);
		dh_region_destroy(&f); }
	// One region is one memory object: a guest that changes the cache mode through a WRITABLE entry changes it under a read-only slice too. The
	// expected results are those of this Mac (macOS 26.1); separate regions are independent.
	{ dh_region a, b; mach_port_t ro = 0, rb = 0; char *ma = 0, *mb = 0;
		dh_region_create(&a, 2 * DH_REGION_UNIT); dh_region_create(&b, 2 * DH_REGION_UNIT);
		dh_region_sub_readonly(&a, 0, DH_REGION_UNIT, &ro); dh_region_sub_readonly(&b, 0, DH_REGION_UNIT, &rb);
		mach_vm_address_t x = 0, y = 0;
		mach_vm_map(T, &x, DH_REGION_UNIT, 0, VM_FLAGS_ANYWHERE, ro, 0, 0, VM_PROT_READ, VM_PROT_READ, VM_INHERIT_NONE); ma = (char *)x;
		mach_vm_map(T, &y, DH_REGION_UNIT, 0, VM_FLAGS_ANYWHERE, rb, 0, 0, VM_PROT_READ, VM_PROT_READ, VM_INHERIT_NONE); mb = (char *)y;
		expect("mixed entries: an unaligned load through the read-only slice works", probe_unaligned(ma), 0);
		expect("mixed entries: the guest changes the mode through the writable entry of region a", dh_hostile_cache(a.entry, a.size, DH_HOSTILE_SIGBUS, 0), 0);
		expect("mixed entries: the read-only slice of the SAME region is now SIGBUS on an unaligned load", probe_unaligned(ma), SIGBUS);
		expect("mixed entries: the read-only slice of ANOTHER region is not affected", probe_unaligned(mb), 0);
		expect("mixed entries: a read-only entry refuses the mode change itself (17)", dh_hostile_cache(rb, DH_REGION_UNIT, DH_HOSTILE_SIGBUS, 0), 17);
		mach_vm_deallocate(T, x, DH_REGION_UNIT); mach_vm_deallocate(T, y, DH_REGION_UNIT);
		mach_port_deallocate(T, ro); mach_port_deallocate(T, rb); dh_region_destroy(&a); dh_region_destroy(&b); }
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
	b = 0;
	expect("a larger entry than promised is refused", dh_cregion_map(r.entry, DH_REGION_UNIT, DH_MAP_READ, &b), DH_E_PROVIDER);
	expect("a larger entry: nothing was mapped", b, 0);
	dh_cregion_unmap(a, r.size);
	// Hostile MAP_MEM_VM_SHARE entries: the kernel maps them whole from offset 0 regardless of asked size, so dh_cregion_map must refuse them.
	{
		mach_vm_address_t v1 = 0, v2 = 0, v2b = 0, v3 = 0, raw = 0;
		mach_port_t sh64 = MACH_PORT_NULL, shm = MACH_PORT_NULL, sh32 = MACH_PORT_NULL, ro2 = MACH_PORT_NULL;
		memory_object_size_t z = 4 * DH_REGION_UNIT;
		int e1 = entries(), r1 = refs();
		mach_vm_allocate(T, &v1, 4 * DH_REGION_UNIT, VM_FLAGS_ANYWHERE);
		((volatile uint64_t *)(uintptr_t)(v1 + 2 * DH_REGION_UNIT))[0] = 0x564d534841524531ULL;
		kern_return_t k1 = mach_make_memory_entry_64(T, &z, v1, MAP_MEM_VM_SHARE | VM_PROT_READ | VM_PROT_WRITE, &sh64, MACH_PORT_NULL);
		mach_vm_allocate(T, &v2, 4 * DH_REGION_UNIT, VM_FLAGS_ANYWHERE);
		v2b = v2 + 2 * DH_REGION_UNIT;
		mach_vm_allocate(T, &v2b, 2 * DH_REGION_UNIT, VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE);
		mach_vm_protect(T, v2 + 2 * DH_REGION_UNIT, 2 * DH_REGION_UNIT, FALSE, VM_PROT_READ);
		z = 4 * DH_REGION_UNIT;
		kern_return_t k2 = mach_make_memory_entry_64(T, &z, v2, MAP_MEM_VM_SHARE | VM_PROT_READ, &shm, MACH_PORT_NULL);
		mach_vm_allocate(T, &v3, 2 * DH_REGION_UNIT, VM_FLAGS_ANYWHERE);
		z = 2 * DH_REGION_UNIT;
		kern_return_t k3 = mach_make_memory_entry_64(T, &z, v3, MAP_MEM_VM_SHARE | VM_PROT_READ | VM_PROT_WRITE, &sh32, MACH_PORT_NULL);
		expect("vm_share: test entries created", k1 == KERN_SUCCESS && k2 == KERN_SUCCESS && k3 == KERN_SUCCESS, 1);
		uint32_t v1_obj = obj_of(v1 + 2 * DH_REGION_UNIT);
		int raw_over = 0;
		if (mach_vm_map(T, &raw, 2 * DH_REGION_UNIT, 0, VM_FLAGS_ANYWHERE, sh64, 0, FALSE, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE) == KERN_SUCCESS) {
			uint32_t tail_obj = obj_of(raw + 2 * DH_REGION_UNIT);
			if (tail_obj && tail_obj == v1_obj && ((volatile uint64_t *)(uintptr_t)(raw + 2 * DH_REGION_UNIT))[0] == 0x564d534841524531ULL) {
				raw_over = 1;
				mach_vm_deallocate(T, raw + 2 * DH_REGION_UNIT, 2 * DH_REGION_UNIT);
			}
			mach_vm_deallocate(T, raw, 2 * DH_REGION_UNIT);
		}
		expect("vm_share: raw mach_vm_map maps past the asked size (positive control)", raw_over, 1);
		b = 0;
		expect("vm_share: oversized single-region entry is refused", dh_cregion_map(sh64, 2 * DH_REGION_UNIT, DH_MAP_READ | DH_MAP_WRITE, &b), DH_E_PROVIDER);
		expect("vm_share: oversized entry left nothing mapped", b, 0);
		b = 0;
		expect("vm_share: oversized multi-region entry is refused", dh_cregion_map(shm, 2 * DH_REGION_UNIT, DH_MAP_READ, &b), DH_E_PROVIDER);
		b = 0;
		expect("vm_share: exact-size copy entry is refused", dh_cregion_map(sh32, 2 * DH_REGION_UNIT, DH_MAP_READ | DH_MAP_WRITE, &b), DH_E_PROVIDER);
		b = 0;
		expect("non-zero-offset read-only slice maps at exact size", dh_region_sub_readonly(&r, DH_REGION_UNIT, 2 * DH_REGION_UNIT, &ro2) + dh_cregion_map(ro2, 2 * DH_REGION_UNIT, DH_MAP_READ, &b), DH_OK);
		dh_cregion_unmap(b, 2 * DH_REGION_UNIT); dh_cregion_release(ro2);
		b = 0;
		expect("huge size 0xFFFFC000 is refused without wrap", dh_cregion_map(r.entry, 0xFFFFC000u, DH_MAP_READ, &b), DH_E_PROVIDER);
		mach_port_deallocate(T, sh64); mach_port_deallocate(T, shm); mach_port_deallocate(T, sh32);
		mach_vm_deallocate(T, v1, 4 * DH_REGION_UNIT); mach_vm_deallocate(T, v2, 4 * DH_REGION_UNIT); mach_vm_deallocate(T, v3, 2 * DH_REGION_UNIT);
		expect("vm_share: no entries or references left", (entries() - e1) + refs_settle(r1, 0), 0);
	}
	expect("unmap: the mapping is gone", mapped(a, 1), 0);
	dh_region_create(&s, r.size - DH_REGION_UNIT);
	a = b = 0;
	expect("a shorter entry than promised is refused", dh_cregion_map(s.entry, r.size, DH_MAP_READ | DH_MAP_WRITE, &a), DH_E_PROVIDER);
	expect("a shorter entry: nothing was mapped", a, 0);
	expect("the same entry at its own size is fine", dh_cregion_map(s.entry, s.size, DH_MAP_READ, &a), DH_OK);
	dh_cregion_unmap(a, s.size);
	dh_region_destroy(&s);
	expect("a read-only slice maps read-only", dh_region_sub_readonly(&r, 0, 2 * DH_REGION_UNIT, &ro) + dh_cregion_map(ro, 2 * DH_REGION_UNIT, DH_MAP_READ, &a), DH_OK);
	expect("a read-write mapping can be written (positive control)", write_faults(r.addr), 0);
	expect("a read-only mapping cannot be written", write_faults((void *)(uintptr_t)a), 1);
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
		if (i == 4) r0 = refs_n(1); // growth over the other 45 rounds
	}
	expect("50 rounds: every result as expected", bad, 0);
	expect("50 rounds: entries back", entries(), e0);
	expect("50 rounds: references back", refs_settle(r0, 1), 0);
}

// A message that is not a doorbell: with a right in it (a send right to `extra`, copied), or 1 KiB long. Like a guest that holds the send right.
static int send_junk(mach_port_t to, int with_right, mach_port_t extra)
{
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d; char pad[1024]; } m = { 0 };
	m.h.msgh_remote_port = to; m.h.msgh_id = 4242;
	if (with_right) { m.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); m.h.msgh_size = offsetof(typeof(m), pad); m.b.msgh_descriptor_count = 1;
		m.d = (mach_msg_port_descriptor_t){ .name = extra, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR }; }
	else { m.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); m.h.msgh_size = sizeof m - sizeof m.b - sizeof m.d; }
	kern_return_t kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, m.h.msgh_size, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (kr) mach_msg_destroy(&m.h);
	return kr;
}
static mach_port_t plain_port(mach_port_t *tx) // a receive right with the default queue limit, like the client's
{
	mach_port_t p = 0; mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &p); mach_port_insert_right(T, p, p, MACH_MSG_TYPE_MAKE_SEND); *tx = p; return p;
}
static int qlimit(mach_port_t p) { mach_port_status_t st; mach_msg_type_number_t c = MACH_PORT_RECEIVE_STATUS_COUNT; return mach_port_get_attributes(T, p, MACH_PORT_RECEIVE_STATUS, (mach_port_info_t)&st, &c) ? -1 : (int)st.mps_qlimit; }
static int queued(mach_port_t p) { mach_port_status_t st; mach_msg_type_number_t c = MACH_PORT_RECEIVE_STATUS_COUNT; return mach_port_get_attributes(T, p, MACH_PORT_RECEIVE_STATUS, (mach_port_info_t)&st, &c) ? -1 : (int)st.mps_msgcount; }

struct rd { mach_port_t rx; _Atomic int stop, done; };
static void *reader(void *a)
{
	struct rd *r = a;
	do dh_bell_wait(r->rx, DH_WAIT_FOREVER); while (!atomic_load_explicit(&r->stop, memory_order_acquire));
	atomic_store(&r->done, 1);
	return 0;
}
// The stop wake of dh_pbell.h, against a port that a guest has filled with `junk` before the reader looks: the reader must end.
static int leftover; // names of stop_with's own ports that still exist afterwards, dead names too
static int name_left(mach_port_t n) { mach_port_type_t t; return mach_port_type(T, n, &t) == KERN_SUCCESS; }
static int stop_with(int with_right, int flood)
{
	dh_pbell b; struct rd r = { 0 }; pthread_t t; mach_port_t x, xs; int ok = 0;
	xs = plain_port(&x);
	dh_pbell_open(&b); r.rx = b.rx;
	send_junk(b.tx, with_right, xs);
	atomic_store_explicit(&r.stop, 1, memory_order_release);
	dh_pbell_wake(&b);
	pthread_create(&t, 0, reader, &r);
	for (int i = 0; i < 300 && !atomic_load(&r.done); i++) { usleep(10000); if (flood) send_junk(b.tx, with_right, xs); }
	ok = atomic_load(&r.done);
	if (!ok) { dh_bell_ring(b.tx); dh_bell_ring(b.tx); }
	pthread_join(t, 0);
	dh_pbell_close(&b);
	mach_port_deallocate(T, xs); mach_port_mod_refs(T, x, MACH_PORT_RIGHT_RECEIVE, -1);
	leftover += name_left(b.rx) + (b.tx != b.rx && name_left(b.tx)) + name_left(x) + (xs != x && name_left(xs)); // a leaked right would leave its name, as a dead name after the receive right is gone
	return ok;
}
static void on_usr1(int s) { (void)s; }
struct kick { pthread_t to; _Atomic int stop; };
static void *kicker(void *a) { struct kick *k = a; while (!atomic_load(&k->stop)) { pthread_kill(k->to, SIGUSR1); usleep(10000); } return 0; }

static void bell_cases(void)
{
	{ // libdispatch makes a port of its own the first time a source is cancelled: do that before the baseline
		dh_pbell w; dh_pbell_open(&w);
		dispatch_queue_t wq = dispatch_queue_create("warm", 0); dispatch_semaphore_t ws = dispatch_semaphore_create(0);
		dispatch_source_t wsrc = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, w.rx, 0, wq);
		dispatch_source_set_event_handler(wsrc, ^{});
		dispatch_source_set_cancel_handler(wsrc, ^{ dispatch_semaphore_signal(ws); });
		dispatch_resume(wsrc); dispatch_source_cancel(wsrc); dispatch_semaphore_wait(ws, DISPATCH_TIME_FOREVER);
		dispatch_release(wsrc); dispatch_release(wq); dh_pbell_close(&w);
	}
	int r0 = refs(), e0 = entries();
	dh_pbell b; mach_port_t cx, c;
	expect("pbell: open", dh_pbell_open(&b), DH_OK);
	expect("pbell: queue limit 1", qlimit(b.rx), 1);
	c = plain_port(&cx);
	expect("the default queue limit is not 1 (positive control)", qlimit(c) > 1, 1);
	expect("wait: an empty queue polls DH_E_TIMEOUT", dh_bell_wait(b.rx, 0), DH_E_TIMEOUT);
	long t0 = now_ms(); int w = dh_bell_wait(b.rx, 100000); long dt = now_ms() - t0;
	expect("wait: 100 ms on an empty queue times out", w, DH_E_TIMEOUT);
	expect("wait: and waited for the time (at least 95 ms)", dt >= 95 && dt < 2000, 1);
	expect("ring: DH_OK", dh_bell_ring(b.tx), DH_OK);
	expect("wait: takes it", dh_bell_wait(b.rx, 0), DH_OK);
	expect("wait: and the queue is empty", dh_bell_wait(b.rx, 0), DH_E_TIMEOUT);
	int bad = 0; long t1 = now_ms(); int rf = refs();
	for (int i = 0; i < 1000; i++) bad += dh_bell_ring(b.tx) != DH_OK;
	expect("full queue: 1000 rings into a port of limit 1 all give DH_OK", bad, 0);
	expect("full queue: and none blocked", now_ms() - t1 < 3000, 1);
	expect("full queue: one message is queued", queued(b.rx), 1);
	expect("full queue: no reference leaked by 1000 timed-out sends", refs(), rf);
	expect("full queue: one wait empties it", dh_bell_wait(b.rx, 0) + dh_bell_wait(b.rx, 0), DH_OK + DH_E_TIMEOUT);
	bad = 0; rf = refs();
	for (int i = 0; i < 1000; i++) bad += dh_bell_ring(cx) != DH_OK;
	expect("full queue: 1000 rings into a default port all give DH_OK", bad, 0);
	expect("full queue: the default queue holds its limit", queued(c), qlimit(c));
	expect("full queue: one wait empties a queue of several", dh_bell_wait(c, 0) + dh_bell_wait(c, 0), DH_OK + DH_E_TIMEOUT);
	expect("full queue: references back", refs(), rf);
	// junk: it ends a wait, is destroyed unread, and its rights go with it
	mach_port_t xs, x; xs = plain_port(&x); rf = refs_n(1);
	expect("junk with a right: sent", send_junk(b.tx, 1, xs), 0);
	expect("junk with a right: ends the wait", dh_bell_wait(b.rx, 0), DH_OK);
	expect("junk with a right: destroyed with its right", refs_settle(rf, 1), 0);
	expect("junk 1 KiB: sent", send_junk(b.tx, 0, 0), 0);
	expect("junk 1 KiB: ends the wait (too large for the buffer)", dh_bell_wait(b.rx, 0), DH_OK);
	expect("junk 1 KiB: not left in the queue", queued(b.rx), 0);
	expect("stop wake: after a junk message with a right, the reader ends", stop_with(1, 0), 1);
	rf = refs_n(1); // after the first one (Rosetta keeps a dead name of the reader's thread): the others count
	expect("stop wake: after an oversized junk message, the reader ends", stop_with(0, 0), 1);
	expect("stop wake: while a guest floods the port with rights, the reader ends", stop_with(1, 1), 1);
	expect("stop wake: none of the bell's or the junk's own names is left, dead ones included", leftover, 0);
	for (int i = 0; i < 10; i++) stop_with(i & 1, i % 3 == 0);
	// arm64: exact. x86_64: Rosetta now and then keeps the dead name of a finished reader thread for a while, so up to 4 more names over 10 rounds are no leak; the names above are exact
	expect("stop wake: references back, dead names included", refs_settle(rf + REFS_SLACK, 1), 0);
	// a signal does not shorten a wait
	struct sigaction sa = { .sa_handler = on_usr1 }; sigaction(SIGUSR1, &sa, 0);
	struct kick k = { pthread_self(), 0 }; pthread_t kt; pthread_create(&kt, 0, kicker, &k);
	t0 = now_ms(); w = dh_bell_wait(b.rx, 300000); dt = now_ms() - t0;
	atomic_store(&k.stop, 1); pthread_join(kt, 0);
	expect("signals: a wait of 300 ms under signals times out", w, DH_E_TIMEOUT);
	expect("signals: and took all the time", dt >= 290 && dt < 3000, 1);
	// a dead peer
	mach_port_t dead_rx, dead_tx; dead_rx = plain_port(&dead_tx);
	mach_port_mod_refs(T, dead_rx, MACH_PORT_RIGHT_RECEIVE, -1);
	rf = refs();
	expect("ring: a dead port is DH_E_PROVIDER_GONE", dh_bell_ring(dead_tx), DH_E_PROVIDER_GONE);
	expect("ring: without a reference taken", refs(), rf);
	mach_port_deallocate(T, dead_tx);
	expect("wait: a port that is gone is DH_E_HANDLE", dh_bell_wait(dead_rx, 0), DH_E_HANDLE);
	// a port that a guest supplies: a send to a kernel object kills the sender (EXC_GUARD), so each is refused, and nothing is changed by asking
	{ const char *kn[] = { "memory entry", "semaphore", "host", "task name", "clock" }; mach_port_t kx[DH_HOSTILE_KINDS], bs = 0, dx, dtx; char nm[96];
		for (int k = 0; k < DH_HOSTILE_KINDS; k++) kx[k] = dh_hostile_port(k);
		task_get_special_port(T, TASK_BOOTSTRAP_PORT, &bs);
		dx = plain_port(&dtx); mach_port_mod_refs(T, dx, MACH_PORT_RIGHT_RECEIVE, -1);
		int r0 = refs();
		for (int k = 0; k < DH_HOSTILE_KINDS; k++) { snprintf(nm, sizeof nm, "target: a %s is refused", kn[k]); expect(nm, dh_bell_target_ok(kx[k]), 0); }
		expect("target: a send right to somebody else's plain port is accepted", dh_bell_target_ok(bs), 1);
		expect("target: one of our own receive rights is refused", dh_bell_target_ok(b.rx), 0);
		expect("target: MACH_PORT_NULL is refused", dh_bell_target_ok(MACH_PORT_NULL), 0);
		expect("target: a dead name is refused", dh_bell_target_ok(dtx), 0);
		expect("target: asking changed no reference and released nothing", refs(), r0);
		for (int k = 0; k < DH_HOSTILE_KINDS; k++) mach_port_deallocate(T, kx[k]);
		mach_port_deallocate(T, bs); mach_port_deallocate(T, dtx); }
	// close is safe twice, and from the cancel handler of a dispatch source on a serial queue
	dh_pbell_close(&b);
	expect("close: the object is empty", b.rx + b.tx, 0);
	dh_pbell_close(&b);
	dh_pbell d; dh_pbell_open(&d);
	dispatch_queue_t q = dispatch_queue_create("bell", 0); dispatch_semaphore_t done = dispatch_semaphore_create(0);
	static _Atomic int got; __block dh_pbell *dp = &d;
	dispatch_source_t src = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, d.rx, 0, q);
	dispatch_source_set_event_handler(src, ^{ if (!dh_bell_wait(dp->rx, 0)) atomic_fetch_add(&got, 1); });
	dispatch_source_set_cancel_handler(src, ^{ dh_pbell_close(dp); dispatch_semaphore_signal(done); });
	dispatch_resume(src);
	dh_bell_ring(d.tx);
	for (int i = 0; i < 300 && !atomic_load(&got); i++) usleep(10000);
	expect("dispatch source: reads the doorbell on its queue", atomic_load(&got), 1);
	dispatch_source_cancel(src);
	expect("dispatch source: the cancel handler closed the bell", dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)), 0);
	dispatch_release(src); dispatch_release(q);
	mach_port_deallocate(T, cx); mach_port_mod_refs(T, c, MACH_PORT_RIGHT_RECEIVE, -1);
	mach_port_deallocate(T, xs); mach_port_mod_refs(T, x, MACH_PORT_RIGHT_RECEIVE, -1);
	expect("references back", refs() > r0 + DISPATCH_WOBBLE, 0);
	expect("no memory entry involved", entries(), e0);
}

// ---- cases that need the provider process: the test provider with region_kind.c, started like channel_test starts its own
extern int32_t dh_test_rk_open(uint32_t conn, uint32_t flags, uint32_t size, uint32_t ring_off, uint32_t cap, uint32_t *ch);
extern int32_t dh_test_rk_ctl(uint32_t conn, uint32_t ch, uint32_t op, uint32_t a, uint32_t b, uint32_t *w);
extern int32_t dh_test_rk_close(uint32_t conn, uint32_t ch);
static struct machsrv S;
static pid_t prov;
static atomic_int pstop;
static uint32_t conn, pidv, probe;
static void *pump(void *a) { while (!atomic_load(&pstop)) machsrv_step(&S, 20); return a; }
static void on_kill(int sig) { if (prov > 0) kill(prov, SIGKILL); _exit(128 + sig); }
static void nap_ms(int ms) { usleep((useconds_t)ms * 1000); }

static uint32_t provider_pidversion(mach_port_t svc)
{
	union { mach_msg_header_t h; char b[256]; } m = { 0 };
	mach_port_t rp = 0; uint32_t pvv = 0;
	mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &rp);
	m.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE); m.h.msgh_size = 24; m.h.msgh_remote_port = svc; m.h.msgh_local_port = rp; m.h.msgh_id = DH_MSG_PING;
	if (!mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, 24, 0, 0, 20000, 0) &&
	    !mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof m, rp, 20000, 0))
		pvv = ((const mach_msg_audit_trailer_t *)(m.b + m.h.msgh_size))->msgh_audit.val[7];
	mach_port_mod_refs(T, rp, MACH_PORT_RIGHT_RECEIVE, -1);
	return pvv;
}
// Starts the provider (stderr of this process goes to log first, so the provider's does too), and connects the client library to it.
static int start_provider(const char *bin, const char *log)
{
	int fd = open(log, O_WRONLY | O_CREAT | O_APPEND, 0644); char e[16]; // never O_TRUNC: killring starts 200 providers on one log, and region.sh searches it for reports
	 pthread_t th; uint32_t v, md;
	int sigs[] = { SIGALRM, SIGTERM, SIGINT, SIGHUP, SIGABRT };
	if (fd < 0) return -1;
	dup2(fd, 2); close(fd);
	for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++) signal(sigs[i], on_kill);
	if (machsrv_init(&S) || machsrv_declare(&S, "org.darlinghq.host.test") == MACH_PORT_NULL) return -1;
	char *av[] = { (char *)bin, "--test", NULL };
	if (dh_test_spawn_provider(&S, av, &prov) || prov <= 0) { if (prov > 0) { kill(prov, SIGKILL); waitpid(prov, 0, 0); } prov = 0; return -1; } // it checks in on the registered port (dh_regport.h)
	for (int i = 0; i < 1100 && S.table[0].kind != MS_CHECKED_IN; i++) machsrv_step(&S, 10);
	if (!(pidv = provider_pidversion(S.table[0].port))) return -1;
	bootstrap_port = S.service; snprintf(e, sizeof e, "%u", pidv);
	setenv("DH_PROVIDER_PIDVERSION", e, 1); setenv("DH_PROVIDER_MODE", "test", 1); setenv("DH_PROVIDER_SERVICE", "org.darlinghq.host.test", 1);
	pthread_create(&th, 0, pump, 0);
	int r = dh_host_resolve();
	atomic_store(&pstop, 1); pthread_join(th, 0);
	return r || dh_connect(DH_API_VERSION, 0, &conn, &v, &md) || dh_test_rk_open(conn, RK_PROBE, 0, 0, 0, &probe) ? -1 : 0;
}
static int pstat(int i) { uint32_t w[4]; return dh_test_rk_ctl(conn, probe, RK_STATS, 0, 0, w) ? -1 : (int)w[i]; } // 0 entries, 1 references, 2 live region channels, 3 virtual MiB
static __attribute__((unused)) int pstat_is(int i, int want) { int v = -1; for (long end = now_ms() + 8000; now_ms() < end && (v = pstat(i)) != want; ) nap_ms(10); return v; }
static __attribute__((unused)) int pstat_le(int i, int want) { int v = -1; for (long end = now_ms() + 8000; now_ms() < end && (v = pstat(i)) > want; ) nap_ms(10); return v; }

#define WT(c, w, u) ((struct wt){ .ch = (c), .which = (w), .us = (u) })
struct wt { uint32_t ch, which, us; _Atomic int32_t r; _Atomic int done; pthread_t th; };
static void *waiter(void *a) // a call of a kind: enter, wait, leave
{
	struct wt *w = a; dh_cchan *c = dh_cchan_enter(conn, w->ch, DH_CK_TEST);
	atomic_store(&w->r, c ? dh_cchan_wait(c, w->which, w->us) : DH_E_HANDLE);
	if (c) dh_cchan_leave(c);
	atomic_store(&w->done, 1);
	return 0;
}
static int wait_done(struct wt *w, int ms) { for (long end = now_ms() + ms; now_ms() < end && !atomic_load(&w->done); ) nap_ms(5); return atomic_load(&w->done); }

struct ring_t { dh_cchan *c; uint8_t *base; uint32_t off, cap; uint64_t n; long fail; };
static void ring_ptrs(const struct ring_t *t, int second, uint32_t **head, uint32_t **tail, void **data)
{
	uint32_t o = second ? rk_ring2_off(t->off, t->cap) : t->off;
	*head = (uint32_t *)(t->base + o); *tail = (uint32_t *)(t->base + o + 128); *data = t->base + o + 256;
}
static __attribute__((unused)) void *producer(void *a) // client to provider; waits on bell 1 (space), rings provider bell 0 after each publish
{
	struct ring_t *t = a; dh_ring r; uint32_t *h, *tl; void *d; uint64_t seq = 0, buf[16];
	ring_ptrs(t, 0, &h, &tl, &d);
	if (dh_ring_init(&r, DH_RING_PRODUCER, h, tl, d, t->cap, RK_REC)) { t->fail = 1; return 0; }
	while (seq < t->n) {
		uint32_t put = 0, k = t->n - seq < 16 ? (uint32_t)(t->n - seq) : 16;
		for (uint32_t i = 0; i < k; i++) buf[i] = seq + i;
		if (dh_ring_push(&r, buf, k, &put)) { t->fail = 2; return 0; }
		if (put) { seq += put; dh_cchan_ring(t->c, 0); }
		else if (dh_cchan_wait(t->c, 1, 3000000)) { t->fail = 3; return 0; } // a lost wake-up would time out here
	}
	return 0;
}
static __attribute__((unused)) void *consumer(void *a) // provider to client; waits on bell 0 (data), rings provider bell 0 after each release
{
	struct ring_t *t = a; dh_ring r; uint32_t *h, *tl; void *d; uint64_t seq = 0, buf[16];
	ring_ptrs(t, 1, &h, &tl, &d);
	if (dh_ring_init(&r, DH_RING_CONSUMER, h, tl, d, t->cap, RK_REC)) { t->fail = 1; return 0; }
	while (seq < t->n) {
		uint32_t got = 0;
		if (dh_ring_pop(&r, buf, 16, &got)) { t->fail = 2; return 0; }
		for (uint32_t i = 0; i < got; i++) if (buf[i] != seq + i) { t->fail = 4; return 0; }
		if (got) { seq += got; dh_cchan_ring(t->c, 0); }
		else if (dh_cchan_wait(t->c, 0, 3000000)) { t->fail = 3; return 0; }
	}
	return 0;
}

static int mapped_len(uint32_t ch, uint32_t id, uint32_t flags, uint8_t **p, uint32_t *len)
{
	uint32_t lo = 0, hi = 0, l = 0; int32_t r = dh_map(conn, ch, id, flags, &lo, &hi, &l);
	*p = (uint8_t *)(uintptr_t)dh_u64(lo, hi); *len = l; return r;
}

static void cross_cases(void)
{
	static const uint32_t MiB = 1 << 20;
	uint32_t ch = 0, len = 0; uint8_t *p = 0, *p2 = 0;
	expect("the provider is up and the client is connected", conn != 0 && probe != 0, 1);
	{ // one full cycle first, with a write fault and a second thread: Rosetta makes a few ports of its own at the first fault, and the growth over the rounds is what counts
		uint32_t wch = 0, wl = 0; uint8_t *wp = 0;
		dh_test_rk_open(conn, 0, 1 * MiB, 0, 0, &wch); mapped_len(wch, 1, DH_MAP_READ | DH_MAP_WRITE, &wp, &wl); dh_unmap(conn, wch, 1);
		mapped_len(wch, 2, DH_MAP_READ, &wp, &wl); write_faults(wp); dh_unmap(conn, wch, 2); dh_test_rk_close(conn, wch);
		struct wt t = WT(0, 0, 1000); pthread_create(&t.th, 0, waiter, &t); pthread_join(t.th, 0);
		pstat_is(0, 0);
	}
	int pe0 = pstat_is(0, 0), pr0 = pstat(1), ce0 = entries(), cr0 = refs();
	expect("provider baseline: no memory entry", pe0, 0);
	// a region above 128 MiB, the last byte written by each process and read by the other
	expect("open 160 MiB", dh_test_rk_open(conn, 0, 160 * MiB, 0, 0, &ch), DH_OK);
	expect("entries: the provider holds the entry while the channel is open (positive control)", pstat(0), 1);
	expect("map: read-write", mapped_len(ch, 1, DH_MAP_READ | DH_MAP_WRITE, &p, &len), DH_OK);
	expect("map: the length is the whole 160 MiB", len, 160 * MiB);
	p[len - 1] = 0xa1;
	uint32_t w[4] = { 0 };
	expect("last byte: written by the client, read by the provider", dh_test_rk_ctl(conn, ch, RK_READ, len - 1, 0, w) + (int)w[0], 0xa1);
	expect("last byte: written by the provider", dh_test_rk_ctl(conn, ch, RK_WRITE, len - 1, 0xb2, 0), DH_OK);
	expect("last byte: read by the client", p[len - 1], 0xb2);
	expect("first byte: the provider wrote nothing there", p[0], 0);
	expect("map: a second map gives the same address and length", mapped_len(ch, 1, DH_MAP_READ | DH_MAP_WRITE, &p2, &len) + (p2 != p), 0);
	uint32_t l2 = 0; uint8_t *p3 = 0;
	expect("map: a second map with other flags is DH_E_INVAL", mapped_len(ch, 1, DH_MAP_READ, &p3, &l2), DH_E_INVAL);
	expect("unmap: the first", dh_unmap(conn, ch, 1), DH_OK);
	expect("unmap: the mapping stays for the second map", mapped((uint64_t)(uintptr_t)p, 1), 1);
	expect("sync: to the provider", dh_sync(conn, ch, 1, DH_SYNC_TO_PROVIDER, 0, len), DH_OK);
	expect("sync: from the provider, the last byte", dh_sync(conn, ch, 1, DH_SYNC_FROM_PROVIDER, len - 1, 1), DH_OK);
	expect("sync: both directions at once, empty range at the end", dh_sync(conn, ch, 1, DH_SYNC_TO_PROVIDER | DH_SYNC_FROM_PROVIDER, len, 0), DH_OK);
	expect("sync: past the end is DH_E_INVAL", dh_sync(conn, ch, 1, DH_SYNC_TO_PROVIDER, len - 1, 2), DH_E_INVAL);
	expect("sync: an offset past the end does not wrap", dh_sync(conn, ch, 1, DH_SYNC_TO_PROVIDER, 0xffffffffu, 2), DH_E_INVAL);
	expect("sync: no direction is DH_E_INVAL", dh_sync(conn, ch, 1, 0, 0, 1), DH_E_INVAL);
	expect("sync: an unmapped region is DH_E_INVAL", dh_sync(conn, ch, 2, DH_SYNC_TO_PROVIDER, 0, 1), DH_E_INVAL);
	expect("unmap: the last one unmaps", dh_unmap(conn, ch, 1), DH_OK);
	expect("unmap: gone", mapped((uint64_t)(uintptr_t)p, 1), 0);
	expect("unmap: once more is DH_E_INVAL", dh_unmap(conn, ch, 1), DH_E_INVAL);
	expect("map: again after the unmap", mapped_len(ch, 1, DH_MAP_READ | DH_MAP_WRITE, &p, &len), DH_OK);
	expect("map: the provider's last byte is still there", p[len - 1], 0xb2);
	dh_unmap(conn, ch, 1);
	// the read-only region
	expect("read-only region: map", mapped_len(ch, 2, DH_MAP_READ, &p, &len), DH_OK);
	expect("read-only region: shows the provider's byte", p[len - 1], 0xb2);
	expect("read-only region: a write to a read-write mapping does not fault (positive control)", mapped_len(ch, 1, DH_MAP_READ | DH_MAP_WRITE, &p2, &l2) + write_faults(p2 + 16), DH_OK);
	expect("read-only region: a write faults", write_faults(p), 1);
	expect("read-only region: cannot be made writable", mach_vm_protect(T, (uint64_t)(uintptr_t)p, len, FALSE, VM_PROT_READ | VM_PROT_WRITE), KERN_PROTECTION_FAILURE);
	expect("read-only region: dh_map for write is DH_E_INVAL", mapped_len(ch, 2, DH_MAP_READ | DH_MAP_WRITE, &p3, &l2), DH_E_INVAL);
	dh_unmap(conn, ch, 2); dh_unmap(conn, ch, 1);
	expect("map: a region the kind does not offer is DH_E_UNSUPPORTED", mapped_len(ch, 3, DH_MAP_READ, &p3, &l2), DH_E_UNSUPPORTED);
	expect("map: region 0 is DH_E_INVAL", mapped_len(ch, 0, DH_MAP_READ, &p3, &l2), DH_E_INVAL);
	expect("map: flags 0 is DH_E_INVAL", mapped_len(ch, 1, 0, &p3, &l2), DH_E_INVAL);
	expect("map: write without read is DH_E_INVAL", mapped_len(ch, 1, DH_MAP_WRITE, &p3, &l2), DH_E_INVAL);
	expect("map: an unknown flag is DH_E_INVAL", mapped_len(ch, 1, 0x10 | DH_MAP_READ, &p3, &l2), DH_E_INVAL);
	expect("map: NULL outputs are DH_E_INVAL", dh_map(conn, ch, 1, DH_MAP_READ, 0, 0, 0), DH_E_INVAL);
	expect("map: a channel that does not exist is DH_E_HANDLE", mapped_len(ch + 1000, 1, DH_MAP_READ, &p3, &l2), DH_E_HANDLE);
	expect("map: the connection queue has no regions: DH_E_HANDLE", mapped_len(0, 1, DH_MAP_READ, &p3, &l2), DH_E_HANDLE);
	expect("map: a stale connection is DH_E_HANDLE", dh_map(conn + 1, ch, 1, DH_MAP_READ, &w[0], &w[1], &w[2]), DH_E_HANDLE);
	expect("unmap: a region that is not mapped is DH_E_INVAL", dh_unmap(conn, ch, 2), DH_E_INVAL);
	expect("doorbell port: a host-side emulator build gives DH_E_UNSUPPORTED", dh_doorbell_port(conn, ch, &w[0]), DH_E_UNSUPPORTED);
	expect("doorbell port: NULL is DH_E_INVAL", dh_doorbell_port(conn, ch, 0), DH_E_INVAL);
	expect("close", dh_test_rk_close(conn, ch), DH_OK);
	expect("close: the provider gives the entry back", pstat_is(0, 0), 0);
	expect("close: the provider's live channels are back to 0", pstat_is(2, 0), 0);
	expect("close: the handle is gone on the client", dh_map(conn, ch, 1, DH_MAP_READ, &w[0], &w[1], &w[2]), DH_E_HANDLE);
	expect("close: the client's mapping is gone", mapped((uint64_t)(uintptr_t)p, 1), 0);
	// an entry shorter than promised
	expect("a shorter entry than promised: the open is refused", dh_test_rk_open(conn, RK_SHORT, 16 * MiB, 0, 0, &ch), DH_E_PROVIDER);
	expect("a shorter entry: the provider's channel is closed again", pstat_is(2, 0) + pstat_is(0, 0), 0);
	expect("a shorter entry: nothing is left in the client", (entries() - ce0) + refs_settle(cr0, 0), 0);
	// two doorbells each way; each woken only by its own
	expect("open 1 MiB with rings", dh_test_rk_open(conn, 0, 1 * MiB, 3 * DH_REGION_UNIT + 68, 8, &ch), DH_OK);
	dh_cchan *c = dh_cchan_enter(conn, ch, DH_CK_TEST);
	struct wt a = WT(ch, 0, 3000000), b = WT(ch, 1, 3000000);
	pthread_create(&a.th, 0, waiter, &a); pthread_create(&b.th, 0, waiter, &b);
	nap_ms(100);
	expect("two waiters: neither woke by itself", atomic_load(&a.done) + atomic_load(&b.done), 0);
	dh_test_rk_ctl(conn, ch, RK_RING, 1, 0, 0);
	expect("two waiters: the provider's bell 1 wakes the second waiter", wait_done(&b, 2000) && atomic_load(&b.r) == DH_OK, 1);
	nap_ms(100);
	expect("two waiters: and not the first", atomic_load(&a.done), 0);
	dh_test_rk_ctl(conn, ch, RK_RING, 0, 0, 0);
	expect("two waiters: the provider's bell 0 wakes the first", wait_done(&a, 2000) && atomic_load(&a.r) == DH_OK, 1);
	pthread_join(a.th, 0); pthread_join(b.th, 0);
	b = WT(ch, 1, 3000000); pthread_create(&b.th, 0, waiter, &b);
	nap_ms(50);
	expect("the client's bell 1 to the provider's: the provider's pong wakes our second bell", dh_cchan_ring(c, 1) == DH_OK && wait_done(&b, 2000) && atomic_load(&b.r) == DH_OK, 1);
	pthread_join(b.th, 0);
	expect("wait: a bell that does not exist is DH_E_UNSUPPORTED", dh_cchan_wait(c, 2, 0), DH_E_UNSUPPORTED);
	expect("wait: nothing queued polls DH_E_TIMEOUT", dh_cchan_wait(c, 0, 0), DH_E_TIMEOUT);
	long t0 = now_ms(); int rw = dh_cchan_wait(c, 0, 250000); long dt = now_ms() - t0;
	expect("wait: 250 ms slices its timeout and still times out", rw, DH_E_TIMEOUT);
	expect("wait: and took all of it", dt >= 245 && dt < 3000, 1);
	// full queues never block the sender
	kill(prov, SIGSTOP); // the provider's queues fill up
	int bad = 0; t0 = now_ms();
	for (int i = 0; i < 1000; i++) bad += dh_cchan_ring(c, i & 1) != DH_OK;
	expect("a stopped provider: 1000 rings to its two full doorbells all give DH_OK", bad, 0);
	expect("a stopped provider: and none blocked", now_ms() - t0 < 3000, 1);
	kill(prov, SIGCONT);
	bad = 0; t0 = now_ms();
	for (int i = 0; i < 200; i++) bad += dh_test_rk_ctl(conn, ch, RK_RING, 0, 0, 0) != DH_OK; // the client never drains its bell 0 here
	expect("a client that never drains: 200 rings of the provider give DH_OK", bad, 0);
	expect("a client that never drains: and none blocked", now_ms() - t0 < 5000, 1);
	dh_cchan_wait(c, 0, 0); dh_cchan_wait(c, 1, 0);
	// rings at an offset inside a region, two processes, both directions, until many wraps
	expect("rings: map", mapped_len(ch, 1, DH_MAP_READ | DH_MAP_WRITE, &p, &len), DH_OK);
	expect("rings: the offset is not a multiple of 128", (3 * DH_REGION_UNIT + 68) % 128 != 0, 1);
	struct ring_t rt = { c, p, 3 * DH_REGION_UNIT + 68, 8, 100000, 0 };
	{ dh_ring x, y; uint32_t *h, *tl; void *d; uint64_t rec = 0; uint32_t k = 0; bad = 0; // lockstep: one record at a time, a wait for each echo
		ring_ptrs(&rt, 0, &h, &tl, &d); bad += dh_ring_init(&x, DH_RING_PRODUCER, h, tl, d, rt.cap, RK_REC);
		ring_ptrs(&rt, 1, &h, &tl, &d); bad += dh_ring_init(&y, DH_RING_CONSUMER, h, tl, d, rt.cap, RK_REC);
		for (uint64_t i = 0; i < 5000 && !bad; i++) {
			bad += dh_ring_push(&x, &i, 1, &k) || k != 1;
			dh_cchan_ring(c, 0);
			for (int tries = 0; tries < 4 && !bad; tries++) {
				if (dh_ring_pop(&y, &rec, 1, &k)) { bad++; break; }
				if (k) { dh_cchan_ring(c, 0); bad += rec != i; break; }
				if (dh_cchan_wait(c, 0, 3000000)) { bad++; break; }
			}
			if (!k) bad++;
		}
		expect("rings: 5000 lockstep rounds, every record echoed in order, no lost wake-up", bad, 0);
	}
	// the lockstep part left the indices at 5000; start the streaming part with fresh rings: reopen
	dh_unmap(conn, ch, 1);
	dh_cchan_leave(c);
	dh_test_rk_close(conn, ch);
	expect("rings: reopen for the streaming run", dh_test_rk_open(conn, 0, 1 * MiB, 3 * DH_REGION_UNIT + 68, 8, &ch), DH_OK);
	c = dh_cchan_enter(conn, ch, DH_CK_TEST); mapped_len(ch, 1, DH_MAP_READ | DH_MAP_WRITE, &p, &len);
	rt = (struct ring_t){ c, p, 3 * DH_REGION_UNIT + 68, 8, 100000, 0 }; struct ring_t rt2 = rt;
	pthread_t tp, tc; t0 = now_ms();
	pthread_create(&tp, 0, producer, &rt); pthread_create(&tc, 0, consumer, &rt2);
	pthread_join(tp, 0); pthread_join(tc, 0);
	expect("rings: 100000 records in 8-record rings (12500 wraps), two threads, producer", rt.fail, 0);
	expect("rings: consumer, in order, no wait timed out", rt2.fail, 0);
	dh_unmap(conn, ch, 1);
	// close during a wait, and during use
	nap_ms(100); dh_cchan_wait(c, 0, 0); dh_cchan_wait(c, 1, 0); // bells left over from the run
	a = WT(ch, 0, DH_WAIT_FOREVER); b = WT(ch, 1, DH_WAIT_FOREVER);
	pthread_create(&a.th, 0, waiter, &a); pthread_create(&b.th, 0, waiter, &b);
	nap_ms(100);
	expect("close: both waiters are waiting", atomic_load(&a.done) + atomic_load(&b.done), 0);
	mapped_len(ch, 1, DH_MAP_READ | DH_MAP_WRITE, &p, &len); // and this thread is inside a call (c) with the region mapped
	expect("close: the provider closes the channel", dh_test_rk_close(conn, ch), DH_OK);
	expect("close: the waiter on bell 0 gets DH_E_HANDLE", wait_done(&a, 3000) && atomic_load(&a.r) == DH_E_HANDLE, 1);
	expect("close: the waiter on bell 1 gets DH_E_HANDLE", wait_done(&b, 3000) && atomic_load(&b.r) == DH_E_HANDLE, 1);
	pthread_join(a.th, 0); pthread_join(b.th, 0);
	expect("close: a call that holds a use still sees its region", mapped((uint64_t)(uintptr_t)p, 1), 1);
	expect("close: and it is closing", dh_cchan_closing(c), 1);
	expect("close: a new call is DH_E_HANDLE", dh_map(conn, ch, 1, DH_MAP_READ, &w[0], &w[1], &w[2]), DH_E_HANDLE);
	p[len - 1] = 7; // memory-safe while the use is held (a sanitizer would report a use after free)
	dh_cchan_leave(c);
	expect("close: the last call out unmapped it", mapped((uint64_t)(uintptr_t)p, 1), 0);
	expect("close: the provider is back to its baseline entries", pstat_is(0, pe0), pe0);
	expect("close: references", pstat_le(1, pr0 + 2) <= pr0 + 2, 1);
	expect("close: client entries and references", (entries() - ce0) + refs_settle(cr0, 0), 0);
	// many rounds: open, map, use, unmap, close
	uint32_t ch2 = 0; bad = 0; int pv1 = pstat(3), cg = 0, pg = 0;
	for (int i = 0; i < 40; i++) {
		// a close is answered before the provider is done with it, and until then the bytes count (dh_channel.h): three of these fit, so DH_E_LIMIT
		// right after a close is allowed for a moment. Memory that never comes back is still red: after 5 s here, and in the rows below.
		int32_t or; long end = now_ms() + 5000;
		while ((or = dh_test_rk_open(conn, 0, 150 * MiB, 0, 0, &ch2)) == DH_E_LIMIT && now_ms() < end) usleep(1000);
		if (or) { bad++; break; }
		bad += mapped_len(ch2, 1, DH_MAP_READ | DH_MAP_WRITE, &p, &len) != DH_OK;
		p[len - 1] = 1;
		bad += dh_test_rk_ctl(conn, ch2, RK_READ, len - 1, 0, w) != DH_OK || w[0] != 1;
		if (i & 1) dh_unmap(conn, ch2, 1);
		bad += dh_test_rk_close(conn, ch2) != DH_OK;
		bad += mapped((uint64_t)(uintptr_t)p, 1);
		if (i == 4) { cg = refs_n(1); pg = pstat(1); } // dead names too: the growth over the other 35 rounds, in the client and in the provider
	}
	expect("40 rounds of 150 MiB: every step worked", bad, 0);
	expect("40 rounds: the provider's entries are back", pstat_is(0, pe0), pe0);
	expect("40 rounds: the provider's live channels are back", pstat_is(2, 0), 0);
	expect("40 rounds: the provider's mapped memory is back (within 64 MiB)", pstat_le(3, pv1 + 64) <= pv1 + 64, 1);
	// arm64: exact. x86_64: Rosetta frees the ports of finished threads late, on both sides; 35 rounds that leaked a right each would be 35 over, so up to 4 is none
	{ int pe = pstat_le(1, pg + REFS_SLACK); expect("40 rounds: the provider's references are back", pe > pg + REFS_SLACK ? pe - pg : 0, 0); } // the number over, when there is one
	expect("40 rounds: the client's entries are back", entries(), ce0);
	expect("40 rounds: the client's references are back, dead names included", refs_settle(cg + REFS_SLACK, 1), 0);
	expect("40 rounds: the provider lived", kill(prov, 0), 0);
}

struct poll_t { dh_cchan *c; _Atomic int saw; };
static void *poller(void *a) // polls for up to 5 s, taking no lock
{
	struct poll_t *p = a;
	for (long end = now_ms() + 5000; now_ms() < end && !atomic_load(&p->saw);) { if (dh_cchan_closing(p->c)) atomic_store(&p->saw, 1); usleep(1000); } // a pause a poll: TSan misses the race in a tight loop
	return 0;
}
static atomic_int freed;
static void count_free(void *k) { atomic_fetch_add(&freed, 1); (void)k; }
static mach_port_t extra_ref(mach_port_t e) { mach_port_mod_refs(T, e, MACH_PORT_RIGHT_SEND, 1); return e; } // the table takes a right of its own

static void hook_disconnect(uint32_t c) { dh_disconnect(c); } // the other thread's dh_disconnect, at the one point where it matters
static void table_cases(void)
{
	int e0 = entries(), r0 = refs(), marker = 0; mach_port_t rx[2] = { 0, 0 }, tx[2] = { 0, 0 }, none[2] = { 0, 0 };
	dh_region r, s;
	uint32_t w3[3];
	dh_cchan_bell_new(&rx[0], &tx[0]);
	expect("add: n = 0 with one bell and a kind pointer", dh_cchan_add(conn, 900, DH_CK_TEST, 0, 0, rx, 0, &marker, count_free), DH_OK);
	dh_cchan *c = dh_cchan_enter(conn, 900, DH_CK_TEST);
	expect("enter: finds it and gives the kind's pointer", c != 0 && dh_cchan_kind(c) == &marker, 1);
	expect("wait: nothing queued polls DH_E_TIMEOUT", dh_cchan_wait(c, 0, 0), DH_E_TIMEOUT);
	dh_bell_ring(tx[0]);
	expect("wait: a bell ends it", dh_cchan_wait(c, 0, 2000000), DH_OK);
	expect("wait: no second bell is DH_E_UNSUPPORTED", dh_cchan_wait(c, 1, 0), DH_E_UNSUPPORTED);
	expect("ring: no provider bell is DH_E_UNSUPPORTED", dh_cchan_ring(c, 0), DH_E_UNSUPPORTED);
	expect("ring: a bell that does not exist is DH_E_UNSUPPORTED", dh_cchan_ring(c, 5), DH_E_UNSUPPORTED);
	mach_port_t rx2[2] = { 0, 0 }, tx2[2] = { 0, 0 };
	dh_cchan_bell_new(&rx2[0], &tx2[0]);
	expect("add: the same channel twice is DH_E_INVAL", dh_cchan_add(conn, 900, DH_CK_TEST, 0, 0, rx2, 0, &marker, count_free), DH_E_INVAL);
	expect("add: a failed add runs free_kind at once, once", atomic_load(&freed), 1);
	expect("add: and it released the bell", mach_port_mod_refs(T, rx2[0], MACH_PORT_RIGHT_RECEIVE, 0) != KERN_SUCCESS, 1);
	mach_port_deallocate(T, tx2[0]);
	dh_cchan_remove(conn, 900);
	expect("remove: free_kind waits for the call that is inside", atomic_load(&freed), 1);
	expect("remove: the record is closing", dh_cchan_closing(c), 1);
	expect("remove: the kind's pointer is still there", dh_cchan_kind(c) == &marker, 1);
	expect("remove: a new enter finds nothing", dh_cchan_enter(conn, 900, DH_CK_TEST) == 0, 1);
	expect("remove: a wait in a closing record is DH_E_HANDLE", dh_cchan_wait(c, 0, 0), DH_E_HANDLE);
	dh_cchan_leave(c);
	expect("leave: the last call out runs free_kind exactly once", atomic_load(&freed), 2);
	dh_cchan_remove(conn, 900);
	mach_port_deallocate(T, tx[0]);
	expect("remove: twice is nothing", atomic_load(&freed), 2);
	expect("remove: the bell is released (no names left)", refs() - r0, 0);
	// closing is read without the lock by dh_cchan_closing (waiters poll it) and stored by the close: TSan reports it if the store is not atomic
	dh_cchan_add(conn, 903, DH_CK_TEST, 0, 0, none, none, 0, 0);
	c = dh_cchan_enter(conn, 903, DH_CK_TEST);
	{ struct poll_t p = { c, 0 }; pthread_t th;
		pthread_create(&th, 0, poller, &p);
		nap_ms(50);
		dh_cchan_remove(conn, 903);
		pthread_join(th, 0);
		expect("closing: a thread that polls dh_cchan_closing sees the close", atomic_load(&p.saw), 1); }
	dh_cchan_leave(c);
	// an internal region: mapped once at add, hidden from dh_map and dh_sync
	dh_region_create(&r, 4 * DH_REGION_UNIT);
	dh_cregion_desc d[2] = { { 5, extra_ref(r.entry), r.size, DH_MAP_READ | DH_MAP_WRITE, 1 }, { 6, 0, 0, 0, 0 } };
	expect("internal: add", dh_cchan_add(conn, 901, DH_CK_TEST, d, 1, none, none, 0, 0), DH_OK);
	c = dh_cchan_enter(conn, 901, DH_CK_TEST);
	uint64_t addr = 0;
	expect("internal: the address between enter and leave", dh_cchan_region(c, 5, &addr), DH_OK);
	((volatile char *)addr)[7] = 0x44;
	expect("internal: it is the region's memory", ((volatile char *)r.addr)[7], 0x44);
	expect("internal: another id is DH_E_INVAL", dh_cchan_region(c, 6, &addr), DH_E_INVAL);
	expect("internal: dh_map says DH_E_UNSUPPORTED", dh_map(conn, 901, 5, DH_MAP_READ, &w3[0], &w3[1], &w3[2]), DH_E_UNSUPPORTED);
	expect("internal: dh_sync says DH_E_UNSUPPORTED", dh_sync(conn, 901, 5, DH_SYNC_TO_PROVIDER, 0, 1), DH_E_UNSUPPORTED);
	expect("internal: dh_unmap says DH_E_UNSUPPORTED", dh_unmap(conn, 901, 5), DH_E_UNSUPPORTED);
	dh_cchan_remove(conn, 901);
	expect("internal: the mapping stays until the last call has left", mapped(addr, 1), 1);
	dh_cchan_leave(c);
	expect("internal: and then it is gone", mapped(addr, 1), 0);
	dh_region_destroy(&r);
	// descriptions that are refused: everything in them is released
	dh_region_create(&r, 2 * DH_REGION_UNIT); dh_region_create(&s, DH_REGION_UNIT);
	int e1 = entries(), r1 = refs();
	dh_cregion_desc dup[2] = { { 1, extra_ref(r.entry), r.size, DH_MAP_READ, 0 }, { 1, extra_ref(r.entry), r.size, DH_MAP_READ, 0 } };
	expect("add: the same region id twice is DH_E_INVAL", dh_cchan_add(conn, 902, DH_CK_TEST, dup, 2, none, none, 0, 0), DH_E_INVAL);
	dh_cregion_desc odd[1] = { { 1, extra_ref(r.entry), r.size - 1, DH_MAP_READ, 0 } };
	expect("add: a size off the unit is DH_E_INVAL", dh_cchan_add(conn, 902, DH_CK_TEST, odd, 1, none, none, 0, 0), DH_E_INVAL);
	dh_cregion_desc pz[1] = { { 1, extra_ref(r.entry), r.size, 0, 0 } };
	expect("add: prot 0 is DH_E_INVAL", dh_cchan_add(conn, 902, DH_CK_TEST, pz, 1, none, none, 0, 0), DH_E_INVAL);
	dh_cregion_desc pw[1] = { { 1, extra_ref(r.entry), r.size, DH_MAP_WRITE, 0 } };
	expect("add: write without read is DH_E_INVAL", dh_cchan_add(conn, 902, DH_CK_TEST, pw, 1, none, none, 0, 0), DH_E_INVAL);
	dh_cregion_desc id0[1] = { { 0, extra_ref(r.entry), r.size, DH_MAP_READ, 0 } };
	expect("add: id 0 is DH_E_INVAL", dh_cchan_add(conn, 902, DH_CK_TEST, id0, 1, none, none, 0, 0), DH_E_INVAL);
	{ // a list that cannot be read: DH_E_INVAL, and nothing is taken over (the caller keeps entries, bells and the kind's state)
		mach_port_t brx = 0, btx = 0, ba[2], bt[2]; dh_cregion_desc big[33]; int f0 = atomic_load(&freed); mach_port_urefs_t s0 = 0, s1 = 0, v = 0;
		dh_cchan_bell_new(&brx, &btx); ba[0] = brx; ba[1] = MACH_PORT_NULL; bt[0] = btx; bt[1] = MACH_PORT_NULL;
		for (uint32_t i = 0; i < 33; i++) big[i] = (dh_cregion_desc){ i + 1, r.entry, r.size, DH_MAP_READ, 0 };
		mach_port_get_refs(T, r.entry, MACH_PORT_RIGHT_SEND, &s0);
		expect("add: 33 regions is DH_E_INVAL", dh_cchan_add(conn, 902, DH_CK_TEST, big, 33, ba, bt, &marker, count_free), DH_E_INVAL);
		mach_port_get_refs(T, r.entry, MACH_PORT_RIGHT_SEND, &s1); mach_port_get_refs(T, brx, MACH_PORT_RIGHT_RECEIVE, &v);
		expect("add: 33 regions: the entry and the bell are still the caller's, free_kind did not run", (s1 != s0) + (v != 1) + (atomic_load(&freed) != f0), 0);
		expect("add: reg NULL with n = 1 is DH_E_INVAL", dh_cchan_add(conn, 902, DH_CK_TEST, 0, 1, ba, bt, &marker, count_free), DH_E_INVAL);
		mach_port_get_refs(T, brx, MACH_PORT_RIGHT_RECEIVE, &v);
		expect("add: reg NULL with n = 1: the bell is still the caller's, free_kind did not run", (v != 1) + (atomic_load(&freed) != f0), 0);
		dh_cchan_bell_free(&brx, &btx);
	}
	dh_cregion_desc ok1[1] = { { 1, extra_ref(r.entry), r.size, DH_MAP_READ | DH_MAP_WRITE, 0 } };
	expect("add: a stale connection is DH_E_HANDLE", dh_cchan_add(conn + 1, 902, DH_CK_TEST, ok1, 1, none, none, 0, 0), DH_E_HANDLE);
	dh_cregion_desc sh[1] = { { 1, extra_ref(s.entry), 2 * DH_REGION_UNIT, DH_MAP_READ, 0 } };
	expect("add: an entry shorter than promised is DH_E_PROVIDER", dh_cchan_add(conn, 902, DH_CK_TEST, sh, 1, none, none, 0, 0), DH_E_PROVIDER);
	dh_cregion_desc nw[1] = { { 1, 0, r.size, DH_MAP_READ | DH_MAP_WRITE, 0 } }; mach_port_t ro = 0;
	dh_region_sub_readonly(&r, 0, r.size, &ro); nw[0].entry = ro;
	expect("add: a read-only entry offered for write is DH_E_PROVIDER", dh_cchan_add(conn, 902, DH_CK_TEST, nw, 1, none, none, 0, 0), DH_E_PROVIDER);
	mach_port_t same; dh_cchan_bell_new(&same, &tx2[0]); mach_port_t rr[2] = { same, same }; mach_port_deallocate(T, tx2[0]);
	expect("add: one bell name twice is DH_E_INVAL", dh_cchan_add(conn, 902, DH_CK_TEST, 0, 0, rr, none, 0, 0), DH_E_INVAL);
	expect("add: every refused description released all it held (entries)", entries(), e1);
	expect("add: and (references)", refs(), r1);
	dh_region_destroy(&r); dh_region_destroy(&s);
	// the connection queue, ch 0
	dh_cchan_bell_new(&rx[0], &tx[0]);
	expect("ch 0: add", dh_cchan_add(conn, 0, DH_CK_TEST, 0, 0, rx, 0, 0, 0), DH_OK);
	c = dh_cchan_enter(conn, 0, DH_CK_TEST);
	dh_bell_ring(tx[0]);
	expect("ch 0: its bell 0 works", dh_cchan_wait(c, 0, 2000000), DH_OK);
	dh_cchan_leave(c);
	expect("ch 0: a host-side build gives DH_E_UNSUPPORTED for dh_doorbell_port", dh_doorbell_port(conn, 0, &w3[0]), DH_E_UNSUPPORTED);
	dh_cchan_remove(conn, 0);
	expect("doorbell port: a host-side build is DH_E_UNSUPPORTED for any channel", dh_doorbell_port(conn, 7, &w3[0]), DH_E_UNSUPPORTED);
	mach_port_deallocate(T, tx[0]);
	expect("entries are back", entries(), e0);
	expect("references are back", refs(), r0);
	// a request that was not delivered: bells made for it are released by the kind, with or without the right that went into the request
	mach_port_t rq[2], tq[2], rf = 0;
	dh_cchan_bell_new(&rq[0], &tq[0]);
	dh_cchan_bell_free(&rq[0], &tq[0]);
	expect("bell_free: both rights of a request never sent", (rq[0] | tq[0]) + (refs() - r0), 0);
	dh_cchan_bell_new(&rq[1], &tq[1]);
	{ // a request to a dead port: dh_call_port uses the MOVE_SEND right up
		mach_port_t dead = 0; mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &dead); mach_port_insert_right(T, dead, dead, MACH_MSG_TYPE_MAKE_SEND); mach_port_mod_refs(T, dead, MACH_PORT_RIGHT_RECEIVE, -1);
		rk_open q; dh_reply_buf m; memset(&q, 0, sizeof q);
		q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.h.msgh_size = sizeof q; q.h.msgh_id = RK_BASE + RK_OPEN; q.b.msgh_descriptor_count = 2;
		q.d[0] = (mach_msg_port_descriptor_t){ .name = tq[1], .disposition = MACH_MSG_TYPE_MOVE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
		q.d[1] = (mach_msg_port_descriptor_t){ .name = MACH_PORT_NULL, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
		rf = dh_call_port(dead, pidv, &q.h, sizeof(rk_open_rep), 4, &m) == DH_CALL_DEAD_PORT;
		mach_port_deallocate(T, dead);
	}
	tq[1] = MACH_PORT_NULL; dh_cchan_bell_free(&rq[1], &tq[1]);
	expect("bell_free: a request to a dead port used the right up: the rest is the receive right", rf + (refs() - r0) * 10, 1);
	{ // bell_free with a tx that has gone dead, and a description that lists one receive right twice: nothing is left over
		mach_port_t x = 0, nx = 0, a0 = 0, t0 = 0, dup[2]; int d0 = refs_n(1);
		mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &x); mach_port_insert_right(T, x, x, MACH_MSG_TYPE_MAKE_SEND); mach_port_mod_refs(T, x, MACH_PORT_RIGHT_RECEIVE, -1); // x: a dead name
		dh_cchan_bell_free(&nx, &x); expect("bell_free: a tx that is a dead name is released", refs_n(1) - d0, 0);
		dh_cchan_bell_new(&a0, &t0); mach_port_deallocate(T, t0); dup[0] = dup[1] = a0;
		expect("add: one receive right listed twice is refused and released once", dh_cchan_add(conn, 960, DH_CK_TEST, 0, 0, dup, 0, 0, 0) + 100 * (refs_n(1) - d0), DH_E_INVAL);
	}
	{ // two connections, and two channels on one connection, in the table at once
		uint32_t c2, v, md; int m1 = 0, m2 = 0, m3 = 0, f0 = atomic_load(&freed); dh_connect(DH_API_VERSION, 0, &c2, &v, &md);
		int32_t st = dh_cchan_add(conn, 950, DH_CK_TEST, 0, 0, 0, 0, &m1, count_free) | dh_cchan_add(c2, 950, DH_CK_TEST, 0, 0, 0, 0, &m2, count_free) | dh_cchan_add(c2, 951, DH_CK_TEST, 0, 0, 0, 0, &m3, count_free);
		dh_cchan *x = dh_cchan_enter(conn, 950, DH_CK_TEST), *y = dh_cchan_enter(c2, 950, DH_CK_TEST), *z = dh_cchan_enter(c2, 951, DH_CK_TEST);
		expect("table: the same channel number on two connections is two records", st + (x && y && x != y) * 10, 10);
		expect("table: each is found by its own connection", (x && dh_cchan_kind(x) == &m1) + 2 * (y && dh_cchan_kind(y) == &m2) + 4 * (z && dh_cchan_kind(z) == &m3), 7);
		dh_cchan_leave(x); dh_cchan_leave(y); dh_cchan_leave(z);
		dh_disconnect(c2); dh_cchan *w = dh_cchan_enter(conn, 950, DH_CK_TEST), *u = dh_cchan_enter(c2, 950, DH_CK_TEST), *t = dh_cchan_enter(c2, 951, DH_CK_TEST);
		expect("table: dh_disconnect closes every record of its connection and none of another", (w != 0) + 2 * (u != 0) + 4 * (t != 0) + 10 * (atomic_load(&freed) - f0), 21);
		if (w) dh_cchan_leave(w); dh_cchan_remove(conn, 950);
	}
	{ // dh_cchan_add against a dh_disconnect of its connection between the check and the link: the record must not stay on a dead connection
		uint32_t c2, v, md; mach_port_t ar[2] = { 0, 0 }, at[2] = { 0, 0 }; int f0 = atomic_load(&freed), e2 = entries(), rr = refs();
		dh_cchan_bell_new(&ar[0], &at[0]); mach_port_deallocate(T, at[0]); dh_region_create(&s, DH_REGION_UNIT);
		dh_cregion_desc dd = { 1, extra_ref(s.entry), s.size, DH_MAP_READ, 0 };
		int32_t st = dh_connect(DH_API_VERSION, 0, &c2, &v, &md); dh_test_add_hook = hook_disconnect;
		st |= dh_cchan_add(c2, 910, DH_CK_TEST, &dd, 1, ar, 0, &marker, count_free); dh_test_add_hook = 0;
		expect("add: the connection ended between the check and the link: add fails", st == DH_E_HANDLE, 1);
		dh_cchan *g = dh_cchan_enter(c2, 910, DH_CK_TEST); if (g) dh_cchan_leave(g);
		expect("add: and no record is left, the kind's state is freed", (g != 0) + 10 * (atomic_load(&freed) - f0), 10);
		dh_region_destroy(&s); expect("add: and nothing is left of its rights or entries", (entries() - e2) + (refs() - rr), 0);
	}
}

// The provider is killed while threads wait: on a bell for ever, and with a time limit of 5 s.
static void kill_cases(void)
{
	uint32_t ch = 0, len = 0; uint8_t *p = 0;
	expect("open with rings", dh_test_rk_open(conn, 0, 1 << 20, 3 * DH_REGION_UNIT + 68, 8, &ch), DH_OK);
	expect("map", mapped_len(ch, 1, DH_MAP_READ | DH_MAP_WRITE, &p, &len), DH_OK);
	dh_cchan *c = dh_cchan_enter(conn, ch, DH_CK_TEST);
	struct wt a = WT(ch, 0, DH_WAIT_FOREVER), b = WT(ch, 1, 5000000);
	pthread_create(&a.th, 0, waiter, &a); pthread_create(&b.th, 0, waiter, &b);
	nap_ms(200);
	expect("both are waiting", atomic_load(&a.done) + atomic_load(&b.done), 0);
	long t0 = now_ms(); kill(prov, SIGKILL);
	expect("the wait without a limit ends with DH_E_PROVIDER_GONE", wait_done(&a, 5000) && atomic_load(&a.r) == DH_E_PROVIDER_GONE, 1);
	expect("the wait with a limit of 5 s ends with DH_E_PROVIDER_GONE too", wait_done(&b, 5000) && atomic_load(&b.r) == DH_E_PROVIDER_GONE, 1);
	expect("and within a few slices, not at the limit", now_ms() - t0 < 2500, 1);
	pthread_join(a.th, 0); pthread_join(b.th, 0);
	expect("ring: a dead provider is DH_E_PROVIDER_GONE", dh_cchan_ring(c, 0), DH_E_PROVIDER_GONE);
	expect("map: DH_E_PROVIDER_GONE", mapped_len(ch, 2, DH_MAP_READ, &p, &len), DH_E_PROVIDER_GONE);
	expect("unmap still works: a dead provider keeps no one from unmapping", dh_unmap(conn, ch, 1), DH_OK);
	dh_cchan_leave(c);
	dh_disconnect(conn);
	expect("disconnect: the record is gone, the mapping with it", dh_cchan_enter(conn, ch, DH_CK_TEST) == 0 && !mapped((uint64_t)(uintptr_t)p, 1), 1);
}

// The connection ends under waiting threads: by the provider's policy, by this process's dh_disconnect, and by the death of the provider.
static void policy_cases(void)
{
	uint32_t v, md, ch = 0; int bad;
	for (int way = 0; way < 2; way++) {
		bad = 0;
		for (int i = 0; i < 10; i++) {
			bad += dh_test_rk_open(conn, RK_PROBE, 0, 0, 0, &ch) != DH_OK;
			struct wt a = WT(ch, 0, DH_WAIT_FOREVER), b = WT(ch, 1, 5000000);
			pthread_create(&a.th, 0, waiter, &a); pthread_create(&b.th, 0, waiter, &b); nap_ms(50);
			bad += atomic_load(&a.done) + atomic_load(&b.done);
			if (way == 0) bad += dh_test_rk_ctl(conn, ch, RK_DISC, 88, 0, 0) != DH_OK; else dh_disconnect(conn);
			int want = way == 0 ? DH_E_DISCONNECTED : DH_E_HANDLE;
			bad += !(wait_done(&a, 5000) && atomic_load(&a.r) == want) + !(wait_done(&b, 5000) && atomic_load(&b.r) == want);
			pthread_join(a.th, 0); pthread_join(b.th, 0);
			if (way == 0) bad += dh_disconnect(conn) != DH_E_DISCONNECTED;
			bad += dh_connect(DH_API_VERSION, 0, &conn, &v, &md) != 0;
		}
		expect(way ? "two waiters, dh_disconnect: both end with DH_E_HANDLE" : "two waiters, the provider closes the connection by policy: both end with DH_E_DISCONNECTED", bad, 0);
	}
	{ // a ring gives the reasons a wait gives
		dh_reply_buf m; rk_destroy dd = { .h = { .msgh_size = sizeof dd, .msgh_id = RK_BASE + RK_DESTROY } }; uint32_t c2; dh_cchan *c;
		bad = dh_test_rk_open(conn, 0, 1 << 20, 0, 0, &ch) != DH_OK; c = dh_cchan_enter(conn, ch, DH_CK_TEST); dd.handle = ch;
		dh_call(conn, &dd.h, sizeof(rk_destroy_rep), 0, &m); nap_ms(200); // the provider closes this channel alone
		int32_t g = dh_cchan_ring(c, 0), k = dh_conn_check(conn, 1);
		expect("ring: the provider closed this channel alone: DH_E_HANDLE, the connection is fine", (g == DH_E_HANDLE) + 2 * (k == 0), 3);
		dh_cchan_leave(c); dh_cchan_remove(conn, ch);
		bad = dh_test_rk_open(conn, 0, 1 << 20, 0, 0, &ch) != DH_OK; c = dh_cchan_enter(conn, ch, DH_CK_TEST); dh_cchan_remove(conn, ch);
		expect("ring: after this process closed the channel: DH_E_HANDLE", bad + 2 * (dh_cchan_ring(c, 0) == DH_E_HANDLE), 2); dh_cchan_leave(c);
		int gone = 0, disc = 0, rg = 0, rd = 0; dh_disconnect(conn);
		for (int i = 0; i < 50; i++) { // a policy disconnect, then a ring or a dh_disconnect as the first call
			dh_connect(DH_API_VERSION, 0, &c2, &v, &md); conn = c2; dh_test_rk_open(conn, 0, 1 << 20, 0, 0, &ch); c = dh_cchan_enter(conn, ch, DH_CK_TEST); dh_test_rk_ctl(conn, ch, RK_DISC, 7, 0, 0);
			if (i & 1) { int32_t r; for (long e = now_ms() + 2000; !(r = dh_cchan_ring(c, 0)) && now_ms() < e;) {} rg += r == DH_E_PROVIDER_GONE; rd += r == DH_E_DISCONNECTED; }
			else nap_ms(60);
			dh_cchan_leave(c); int32_t r = dh_disconnect(conn); if (!(i & 1)) { gone += r == DH_E_PROVIDER_GONE; disc += r == DH_E_DISCONNECTED; }
		}
		expect("ring as the first call after a policy disconnect: DH_E_DISCONNECTED every time", rg * 1000 + (rd != 25), 0);
		expect("dh_disconnect as the first call after a policy disconnect: DH_E_DISCONNECTED every time", gone * 1000 + (disc != 25), 0);
		dh_connect(DH_API_VERSION, 0, &conn, &v, &md);
		bad = dh_test_rk_open(conn, RK_PROBE, 0, 0, 0, &ch) != DH_OK; // two waiters on one bell: the close wakes both at once, the second by the first's pass-on
		struct wt p = WT(ch, 0, DH_WAIT_FOREVER), q = WT(ch, 0, DH_WAIT_FOREVER);
		pthread_create(&p.th, 0, waiter, &p); pthread_create(&q.th, 0, waiter, &q); nap_ms(50); dh_cchan_remove(conn, ch);
		bad += !(wait_done(&p, 20) && wait_done(&q, 15)); pthread_join(p.th, 0); pthread_join(q.th, 0);
		expect("close: two waiters on one bell both end at once with DH_E_HANDLE", bad + (atomic_load(&p.r) != DH_E_HANDLE) + (atomic_load(&q.r) != DH_E_HANDLE), 0);
	}
	bad = dh_test_rk_open(conn, RK_PROBE, 0, 0, 0, &ch) != DH_OK; dh_cchan *dc = dh_cchan_enter(conn, ch, DH_CK_TEST); uint32_t ch2; bad += dh_test_rk_open(conn, 0, 1 << 20, 0, 0, &ch2) != DH_OK; dh_cchan *dc2 = dh_cchan_enter(conn, ch2, DH_CK_TEST);
	struct wt a = WT(ch, 0, DH_WAIT_FOREVER), b = WT(ch, 1, 5000000);
	pthread_create(&a.th, 0, waiter, &a); pthread_create(&b.th, 0, waiter, &b); nap_ms(50); kill(prov, SIGKILL);
	bad += !(wait_done(&a, 5000) && atomic_load(&a.r) == DH_E_PROVIDER_GONE) + !(wait_done(&b, 5000) && atomic_load(&b.r) == DH_E_PROVIDER_GONE);
	pthread_join(a.th, 0); pthread_join(b.th, 0);
	expect("two waiters, the provider dies: both end with DH_E_PROVIDER_GONE, not DH_E_DISCONNECTED", bad, 0);
	expect("the provider is dead: a wait with timeout 0 and a ring say DH_E_PROVIDER_GONE", (dh_cchan_wait(dc, 0, 0) == DH_E_PROVIDER_GONE) + 2 * (dh_cchan_ring(dc2, 0) == DH_E_PROVIDER_GONE), 3);
	dh_cchan_leave(dc); dh_cchan_leave(dc2);
}

// dh_cchan_ring on a provider that is killed while it rings. The kernel takes the provider's ports down one after another, so a ring may say DH_E_HANDLE
// (the bell is dead, the connection port still answers) before it says DH_E_PROVIDER_GONE. HANDLE is accepted only when the next request with a reply (dh_call) says
// DH_E_PROVIDER_GONE; a closed channel of a living provider is tested in policy mode ("ring: the provider closed this channel alone").
// One kill per process, because the provider and the connection are per process: exit 0 = the ring ended with PROVIDER_GONE, 10 = with HANDLE and the next request said
// PROVIDER_GONE, anything else is wrong.
static void *ringer(void *a) { struct wt *w = a; dh_cchan *c = dh_cchan_enter(conn, w->ch, DH_CK_TEST); int32_t r = DH_OK; for (long end = now_ms() + 5000; r == DH_OK && now_ms() < end; ) r = dh_cchan_ring(c, (int)(w->us++ & 1)); atomic_store(&w->r, r); atomic_store(&w->done, 1); dh_cchan_leave(c); return 0; }
static int killring_one(const char *bin, const char *log, int i)
{
	uint32_t ch = 0; int ps = 0;
	if (start_provider(bin, log) || dh_test_rk_open(conn, 0, 1 << 20, 3 * DH_REGION_UNIT + 68, 8, &ch)) return 1;
	struct wt t = WT(ch, 0, 0); pthread_create(&t.th, 0, ringer, &t);
	usleep((useconds_t)((i * 37) % 23) * 1000 + (i % 7) * 100); kill(prov, SIGKILL);
	if (!wait_done(&t, 6000)) return 2;
	pthread_join(t.th, 0);
	int32_t r = atomic_load(&t.r), next = dh_test_rk_ctl(conn, probe, RK_STATS, 0, 0, 0); // a request with a reply, not another ring
	if (waitpid(prov, &ps, 0) != prov || !WIFSIGNALED(ps) || WTERMSIG(ps) != SIGKILL) return 4; // asked only now, so that the request above meets the dying provider; it ended by itself before our kill: a crash, or a sanitizer
	if (r == DH_E_PROVIDER_GONE) return 0;
	if (r == DH_E_HANDLE && next == DH_E_PROVIDER_GONE) return 10;
	return 3;
}
static void killring_cases(const char *bin, const char *log, int n)
{
	int bad = 0, handles = 0;
	for (int i = 0; i < n; i++) {
		pid_t k = fork();
		if (k == 0) _exit(killring_one(bin, log, i));
		int st = 0; waitpid(k, &st, 0);
		int rc = WIFEXITED(st) ? WEXITSTATUS(st) : 99;
		if (rc == 10) handles++; else if (rc) { bad++; printf("killring %d: exit %d\n", i, rc); }
	}
	printf("killring: %d kills, %d ended with HANDLE after a dead bell\n", n, handles);
	expect("ring: 200 kills during rings: every end is PROVIDER_GONE, or HANDLE followed by PROVIDER_GONE", bad, 0);
}


// ---- fork and kinds (macos/dh-client-fork) ----
// The child of a fork has the parent's tables but none of its rights or mappings: every call on a handle of the parent is DH_E_HANDLE and touches nothing, and the child
// can connect anew. The child reports with one byte per check through a pipe (the client library is the only thing it runs). A lock that another thread of the parent holds at the
// fork must not hang it (dh_test_lock_hook holds the table lock of the channels or of the connections on the thread that asks).
extern uint32_t dh_test_fork_resets;
enum { FK_N = 24 };
static _Atomic int hold_which = -1, hold_held, hold_release; static pthread_t holder;
static void lock_hook(int w)
{
	if (w == atomic_load(&hold_which) && pthread_equal(pthread_self(), holder)) { atomic_store(&hold_which, -1); atomic_store(&hold_held, 1); while (!atomic_load(&hold_release)) usleep(500); }
}
static void *holder_thr(void *a) { uint32_t lo, hi, len, ch = (uint32_t)(uintptr_t)a; holder = pthread_self(); dh_map(conn, ch, 1, DH_MAP_READ, &lo, &hi, &len); dh_unmap(conn, ch, 1); return 0; }
extern mach_port_t dh_test_client_port(uint32_t conn);
static char fk_name[96];
static int fk_child(uint32_t ch, uint64_t addr, uint32_t size, mach_port_t ring_port, int full, char *res)
{
	uint32_t lo, hi, len, u, v, md, c2 = 0, ch2 = 0; int k = 0, coll = 0; mach_port_t own[201]; int nown = 0;
	memset(res, '0', FK_N);
	hold_which = -1;
	if (full) { // take names and addresses that the parent's handles may mean: the child's own receive right under EXACTLY the name of the parent's client port (dh_test_client_port), and 200 more
		if (mach_port_allocate_name(T, MACH_PORT_RIGHT_RECEIVE, ring_port) == KERN_SUCCESS) { own[nown++] = ring_port; coll = 1; }
		for (int i = 0; i < 200; i++) if (!mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &own[nown])) nown++;
	}
	mach_vm_address_t own_mem = (mach_vm_address_t)addr; int have_mem = 0;
	if (full && !mach_vm_allocate(T, &own_mem, size, VM_FLAGS_FIXED)) { memset((void *)(uintptr_t)own_mem, 0x5a, size); have_mem = 1; }
	dh_cchan *ce = dh_cchan_enter(conn, ch, DH_CK_TEST); int en = ce == NULL; if (ce) dh_cchan_leave(ce); // first: a record of the parent's that the child still found would be released by the close below
	res[k++] = '0' + (dh_map(conn, ch, 1, DH_MAP_READ, &lo, &hi, &len) == DH_E_HANDLE);
	res[k++] = '0' + (dh_sync(conn, ch, 1, DH_SYNC_TO_PROVIDER, 0, 16) == DH_E_HANDLE);
	res[k++] = '0' + (dh_unmap(conn, ch, 1) == DH_E_HANDLE);
	res[k++] = '0' + (dh_doorbell_port(conn, ch, &u) == DH_E_HANDLE);
	res[k++] = '0' + (dh_test_rk_ctl(conn, ch, RK_READ, 0, 0, 0) == DH_E_HANDLE);
	res[k++] = '0' + (dh_test_rk_close(conn, ch) == DH_E_HANDLE);
	res[k++] = '0' + (dh_disconnect(conn) == DH_E_HANDLE);
	res[k++] = '0' + en;
	int ok = 1; for (int i = 0; i < nown; i++) { mach_port_type_t ty = 0; if (mach_port_type(T, own[i], &ty) || !(ty & MACH_PORT_TYPE_RECEIVE)) ok = 0; }
	res[k++] = '0' + ok; // the child's own ports are whole
	ok = 1; if (have_mem) for (uint32_t i = 0; i < size; i += 4096) if (((volatile uint8_t *)(uintptr_t)own_mem)[i] != 0x5a) ok = 0;
	res[k++] = '0' + (ok && (have_mem || !full));
	{ // the child reaches the test's machsrv through the registered name (a guest's own bootstrap port does it itself); the host-side library resolves again in the child
		mach_port_t real = MACH_PORT_NULL, sp = MACH_PORT_NULL; int rr = task_get_special_port(T, TASK_BOOTSTRAP_PORT, &real) || bootstrap_look_up(real, fk_name, &sp);
		if (!rr) { bootstrap_port = sp; rr = dh_host_resolve(); }
		res[k++] = '0' + (!rr && dh_connect(DH_API_VERSION, 0, &c2, &v, &md) == DH_OK);
	}
	res[k++] = '0' + (c2 != conn);
	ok = !dh_test_rk_open(c2, 0, 1 << 20, 0, 0, &ch2) && !dh_map(c2, ch2, 1, DH_MAP_READ | DH_MAP_WRITE, &lo, &hi, &len);
	if (ok) { *(volatile uint8_t *)(uintptr_t)dh_u64(lo, hi) = 7; ok = !dh_unmap(c2, ch2, 1) && !dh_test_rk_close(c2, ch2); }
	res[k++] = '0' + ok;
	res[k++] = '0' + (dh_disconnect(c2) == DH_OK);
	res[FK_N - 1] = '0' + coll; // not a result: did a port name collide
	return k;
}
// Forks; the child runs fk_child and writes its bytes to the pipe. 0: the child reported and ended; -1: it hung (killed after 20 s) or died.
static int fk_run(uint32_t ch, uint64_t addr, uint32_t size, mach_port_t ring_port, int full, char *res)
{
	int fd[2]; if (pipe(fd)) return -1;
	pid_t p = fork();
	if (p < 0) { close(fd[0]); close(fd[1]); return -1; }
	if (!p) { close(fd[0]); signal(SIGALRM, SIG_DFL); alarm(15); char r[FK_N]; fk_child(ch, addr, size, ring_port, full, r); (void)!write(fd[1], r, FK_N); _exit(0); }
	close(fd[1]);
	int st = 0, done = 0; for (long end = now_ms() + 20000; now_ms() < end && !(done = waitpid(p, &st, WNOHANG) == p); ) machsrv_step(&S, 5); // the child looks the provider up through machsrv, which this process serves
	if (!done) { kill(p, SIGKILL); waitpid(p, &st, 0); }
	memset(res, '0', FK_N); ssize_t n = done ? read(fd[0], res, FK_N) : 0; close(fd[0]);
	return done && WIFEXITED(st) && WEXITSTATUS(st) == 0 && n == FK_N ? 0 : -1;
}
static int fk_all(const char *r, int from, int to) { for (int i = from; i < to; i++) if (r[i] != '1') return 0; return 1; }
static _Atomic int hammer_stop; static _Atomic long hammer_n;
static void *hammer(void *a)
{
	uint32_t ch = (uint32_t)(uintptr_t)a, lo, hi, len;
	while (!atomic_load(&hammer_stop)) { dh_conn_check(conn, 1); if (!dh_map(conn, ch, 1, DH_MAP_READ, &lo, &hi, &len)) dh_unmap(conn, ch, 1); atomic_fetch_add(&hammer_n, 1); }
	return 0;
}
static _Atomic int thr_go; static _Atomic int thr_in;
static void *thr_call(void *a) { (void)a; atomic_fetch_add(&thr_in, 1); while (!atomic_load(&thr_go)) { } dh_conn_check(conn, 1); return 0; }
// The child's threads all enter the client at the same moment: the tables are reset once.
static int fk_threads(void)
{
	uint32_t before = dh_test_fork_resets; int fd[2]; if (pipe(fd)) return -1;
	pid_t p = fork();
	if (p < 0) return -1;
	if (!p) {
		close(fd[0]); signal(SIGALRM, SIG_DFL); alarm(15); pthread_t th[4]; atomic_store(&thr_go, 0); atomic_store(&thr_in, 0);
		for (int i = 0; i < 4; i++) pthread_create(&th[i], 0, thr_call, 0);
		while (atomic_load(&thr_in) < 4) { } atomic_store(&thr_go, 1);
		for (int i = 0; i < 4; i++) pthread_join(th[i], 0);
		char c = '0' + (dh_test_fork_resets == before + 1 ? 1 : 0); (void)!write(fd[1], &c, 1); _exit(0);
	}
	close(fd[1]);
	int st = 0, done = 0; for (long end = now_ms() + 20000; now_ms() < end && !(done = waitpid(p, &st, WNOHANG) == p); ) nap_ms(5);
	if (!done) { kill(p, SIGKILL); waitpid(p, &st, 0); }
	char c = '0'; if (done) (void)!read(fd[0], &c, 1); close(fd[0]);
	return done && c == '1' ? 1 : 0;
}
static void slow_hook(void) { usleep(20000); } // the reset takes long enough for the other threads of a child to arrive while it runs
static void fork_cases(void)
{
	dh_fork_hook(slow_hook);
	int marker = 0; mach_port_t rx[2] = { 0, 0 }; uint32_t ch = 0, lo = 0, hi = 0, len = 0; char r[FK_N];
	// a record is found only by its own kind; the common calls take every kind
	dh_cchan_bell_new(&rx[0], &(mach_port_t){ 0 });
	expect("kind: a record of the audio kind is added", dh_cchan_add(conn, 950, DH_CK_AUDIO, 0, 0, rx, 0, &marker, 0), DH_OK);
	expect("kind: the window and vdec kinds and the test kind do not find it", (dh_cchan_enter(conn, 950, DH_CK_WINDOW) != 0) + (dh_cchan_enter(conn, 950, DH_CK_VDEC) != 0) + (dh_cchan_enter(conn, 950, DH_CK_TEST) != 0), 0);
	dh_cchan *c = dh_cchan_enter(conn, 950, DH_CK_AUDIO);
	expect("kind: its own kind finds it, with its state", c != 0 && dh_cchan_kind(c) == &marker, 1);
	if (c) dh_cchan_leave(c);
	expect("kind: dh_map takes every kind (the record has no region: UNSUPPORTED, not HANDLE)", dh_map(conn, 950, 1, DH_MAP_READ, &lo, &hi, &len), DH_E_UNSUPPORTED);
	dh_cchan_remove(conn, 950);
	mach_port_t rx3[2] = { 0, 0 }, tx3[2] = { 0, 0 }; dh_cchan_bell_new(&rx3[0], &tx3[0]); int fr0 = 0; (void)fr0;
	expect("kind: a record without a kind, or with an unknown one, is refused and takes nothing over", dh_cchan_add(conn, 951, 0, 0, 0, 0, 0, &marker, 0) + dh_cchan_add(conn, 951, 99, 0, 0, 0, 0, &marker, 0), 2 * DH_E_INVAL);
	expect("  (and its bell is still ours)", mach_port_mod_refs(T, rx3[0], MACH_PORT_RIGHT_RECEIVE, 0), KERN_SUCCESS);
	{ mach_port_t n = MACH_PORT_NULL; dh_cchan_bell_free(&rx3[0], &tx3[0]); (void)n; }

	{ mach_port_t real = MACH_PORT_NULL; snprintf(fk_name, sizeof fk_name, "org.darlinghq.host.test.fork.%d", (int)getpid());
	  expect("fork: the test's machsrv is registered for the child", task_get_special_port(T, TASK_BOOTSTRAP_PORT, &real) | bootstrap_register(real, fk_name, S.service), KERN_SUCCESS); }
	// the parent's channel: a mapping, a pattern, a doorbell
	expect("fork: a channel of the test kind opens and maps", dh_test_rk_open(conn, 0, 1 << 20, 0, 0, &ch) | dh_map(conn, ch, 1, DH_MAP_READ | DH_MAP_WRITE, &lo, &hi, &len), DH_OK);
	uint64_t addr = dh_u64(lo, hi); *(volatile uint8_t *)(uintptr_t)(addr + 100) = 0xc3;
	dh_cchan *pc = dh_cchan_enter(conn, ch, DH_CK_TEST); mach_port_t rport = dh_test_client_port(conn); // a send right under the name of the client receive right
	int ok = fk_run(ch, addr, len, rport, 1, r);
	expect("fork: the child ended and reported, and its own receive right under the parent's client port name was made", ok == 0 && r[FK_N - 1] == '1', 1);
	expect("fork: in the child every call on a handle of the parent is DH_E_HANDLE, closing too (map, sync, unmap, doorbell, ctl, close, disconnect, enter)", fk_all(r, 0, 8), 1);
	expect("fork: the child's own ports, the one under the parent's client port name too, are whole after it closed the parent's handles (dh_disconnect of the parent's handle did not destroy it)", r[8] == '1', 1);
	expect("fork: the child's own memory at the parent's address is whole", r[9] == '1', 1);
	expect("fork: the child connects anew, with another handle", r[10] == '1' && r[11] == '1', 1);
	expect("fork: the new connection of the child works (open, map, write, unmap, close, disconnect)", r[12] == '1' && r[13] == '1', 1);
	uint32_t lo2, hi2, len2, w[4] = { 0 };
	expect("fork: the parent goes on: the same mapping and its bytes, a ring from the provider and the wait for it", dh_map(conn, ch, 1, DH_MAP_READ | DH_MAP_WRITE, &lo2, &hi2, &len2) == DH_OK && dh_u64(lo2, hi2) == addr && *(volatile uint8_t *)(uintptr_t)(addr + 100) == 0xc3
	       && dh_unmap(conn, ch, 1) == DH_OK && dh_test_rk_ctl(conn, ch, RK_RING, 0, 0, w) == DH_OK && (pc = dh_cchan_enter(conn, ch, DH_CK_TEST)) != 0 && dh_cchan_wait(pc, 0, 2000000) == DH_OK, 1);
	if (pc) dh_cchan_leave(pc);
	// another thread holds a lock at the fork
	for (int which = 0; which < 2; which++) {
		pthread_t th; atomic_store(&hold_held, 0); atomic_store(&hold_release, 0); dh_test_lock_hook = lock_hook; atomic_store(&hold_which, which);
		pthread_create(&th, 0, holder_thr, (void *)(uintptr_t)ch);
		for (long end = now_ms() + 5000; now_ms() < end && !atomic_load(&hold_held); ) nap_ms(1);
		int held = atomic_load(&hold_held);
		ok = held ? fk_run(ch, addr, len, rport, 0, r) : -2;
		atomic_store(&hold_release, 1); pthread_join(th, 0); dh_test_lock_hook = 0;
		expect(which ? "fork: while another thread holds the connection lock: the child does not hang, is refused on the parent's handles and connects anew" : "fork: while another thread holds the channel table lock: the child does not hang, is refused on the parent's handles and connects anew", held && ok == 0 && fk_all(r, 0, 8) && r[10] == '1' && r[12] == '1', 1);
	}
	expect("fork: the thread that held the lock finished, and the parent still works", dh_map(conn, ch, 1, DH_MAP_READ, &lo2, &hi2, &len2) == DH_OK && dh_unmap(conn, ch, 1) == DH_OK, 1);
	// fork under load: 4 threads call the client all the time (the reviewer saw 4 hangs in 150 forks)
	{ pthread_t th[4]; atomic_store(&hammer_stop, 0); for (int i = 0; i < 4; i++) pthread_create(&th[i], 0, hammer, (void *)(uintptr_t)ch);
	  int hung = 0, bad = 0; for (int i = 0; i < 150; i++) { int e = fk_run(ch, addr, len, rport, 0, r); hung += e != 0; bad += e == 0 && !(fk_all(r, 0, 8) && r[10] == '1' && r[12] == '1' && r[13] == '1'); }
	  atomic_store(&hammer_stop, 1); for (int i = 0; i < 4; i++) pthread_join(th[i], 0);
	  expect("fork: 150 forks while 4 threads call the client: no child hangs", hung, 0);
	  expect("  and every child is refused on the parent's handles and connects anew", bad, 0); }
	{ int good = 0; for (int i = 0; i < 20; i++) good += fk_threads(); expect("fork: four threads of a child enter together: the tables are reset exactly once (20 forks)", good, 20); }
	mach_port_deallocate(T, rport);
	expect("fork: after all of it the parent's channel is whole", dh_test_rk_ctl(conn, ch, RK_READ, 100, 0, w) == DH_OK && w[0] == 0xc3, 1);
	dh_test_rk_close(conn, ch);
}


// ---- dh_fork_hook (mode forkhook: no provider, a process that has not used the client yet) ----
// Order matters: the hooks are registered before the first client call of this process, and that call must not run them (no fork happened). The child reports with one byte per check.
static pthread_mutex_t kind_mu = PTHREAD_MUTEX_INITIALIZER; static _Atomic int kind_reset_runs, hook_a_runs, hook_b_ok;
static void hook_a(void) { atomic_fetch_add(&hook_a_runs, 1); pthread_mutex_t f = PTHREAD_MUTEX_INITIALIZER; kind_mu = f; } // a kind's reset: a fresh lock
static void hook_b(void) { atomic_store(&hook_b_ok, dh_conn_check(0x7fff00, 1) == DH_E_HANDLE); } // a hook that calls the client must not hang
static void hook_n(void) { }
static void d2(void) { }
static void d3(void) { }
static void d4(void) { }
static void d5(void) { }
static void d6(void) { }
static void d7(void) { }
static void *kind_holder(void *a) { (void)a; pthread_mutex_lock(&kind_mu); atomic_store(&kind_reset_runs, 1); for (;;) usleep(100000); return 0; } // holds the kind's lock for ever
static void forkhook_cases(void)
{
	expect("hooks: a hook is registered before the first client call", dh_fork_hook(hook_a), DH_OK);
	expect("  the same function twice counts once (it is still OK)", dh_fork_hook(hook_a), DH_OK);
	expect("  a hook that calls the client", dh_fork_hook(hook_b), DH_OK);
	expect("  the first client call of a process that never forked runs no hook", dh_conn_check(0x7fff00, 1) == DH_E_HANDLE && atomic_load(&hook_a_runs) == 0 && dh_test_fork_resets == 0, 1);
	// the table holds 8 different functions: two are in, six more fit, a ninth is refused, and the same function again is still accepted
	int acc = dh_fork_hook(hook_n) + dh_fork_hook(d2) + dh_fork_hook(d3) + dh_fork_hook(d4) + dh_fork_hook(d5) + dh_fork_hook(d6);
	expect("  hooks 3 to 8 are accepted", acc, DH_OK);
	expect("  a ninth different one is DH_E_LIMIT, the same one again is still OK", dh_fork_hook(d7) == DH_E_LIMIT && dh_fork_hook(hook_a) == DH_OK && dh_fork_hook(d6) == DH_OK, 1);
	// a kind's lock held by another thread at the fork is free in the child once its hook ran
	pthread_t th; pthread_create(&th, 0, kind_holder, 0); while (!atomic_load(&kind_reset_runs)) usleep(200);
	int fd[2]; if (pipe(fd)) return;
	pid_t p = fork();
	if (!p) {
		close(fd[0]); signal(SIGALRM, SIG_DFL); alarm(15); char r[4] = "000";
		dh_conn_check(0x7fff00, 1); // the first call of the child: the tables are reset and the hooks run, on this thread
		r[0] = '0' + (atomic_load(&hook_a_runs) == 1);
		r[1] = '0' + atomic_load(&hook_b_ok);
		pthread_mutex_lock(&kind_mu); pthread_mutex_unlock(&kind_mu); r[2] = '1'; // does not hang: the lock is the fresh one
		(void)!write(fd[1], r, 3); _exit(0);
	}
	close(fd[1]);
	int st = 0, done = 0; for (long end = now_ms() + 20000; now_ms() < end && !(done = waitpid(p, &st, WNOHANG) == p); ) nap_ms(5);
	if (!done) { kill(p, SIGKILL); waitpid(p, &st, 0); }
	char r[4] = "000"; if (done) (void)!read(fd[0], r, 3); close(fd[0]);
	expect("hooks: in the child each hook ran exactly once (the twice registered one too)", done && r[0] == '1', 1);
	expect("  a hook that calls the client is not stuck", done && r[1] == '1', 1);
	expect("  a kind lock that another thread held at the fork is free in the child after its hook", done && r[2] == '1', 1);
	expect("  the parent ran none of them", atomic_load(&hook_a_runs), 0);
}


// ---- dh_fork_hook under threads and forks (mode forkreg: no provider, a fresh process) ----
// Threads register the same and different functions in turns while the main thread forks. A kind calls dh_fork_hook every time before its own lock, so it has to be safe from many threads and
// while a fork happens: atomic slots, no lock of its own. In every child a hook ran at most once (no double entry) and the child did not hang; at the end all 8 are in, each runs once.
static _Atomic int reg_runs[8]; static _Atomic int reg_stop;
#define REGH(i) static void reg_h##i(void) { atomic_fetch_add(&reg_runs[i], 1); }
REGH(0) REGH(1) REGH(2) REGH(3) REGH(4) REGH(5) REGH(6) REGH(7)
static void (*const reg_fn[8])(void) = { reg_h0, reg_h1, reg_h2, reg_h3, reg_h4, reg_h5, reg_h6, reg_h7 };
static void reg_h8(void) { }
static void *reg_thread(void *a)
{
	int t = (int)(uintptr_t)a, bad = 0;
	for (int k = 0; !atomic_load(&reg_stop); k++) bad += dh_fork_hook(reg_fn[(t + k) % 8]) != DH_OK;
	return (void *)(uintptr_t)bad;
}
// One fork: the child makes its first call of its own (resets, runs the hooks) and reports how often each hook ran: '0', '1', or 'x' for more.
static int reg_fork(char *res)
{
	int fd[2]; if (pipe(fd)) return -1;
	pid_t p = fork();
	if (p < 0) return -1;
	if (!p) { close(fd[0]); signal(SIGALRM, SIG_DFL); alarm(15); dh_conn_check(0x7fff00, 1); char r[8]; for (int i = 0; i < 8; i++) { int n = atomic_load(&reg_runs[i]); r[i] = n == 0 ? '0' : n == 1 ? '1' : 'x'; } (void)!write(fd[1], r, 8); _exit(0); }
	close(fd[1]);
	int st = 0, done = 0; for (long end = now_ms() + 20000; now_ms() < end && !(done = waitpid(p, &st, WNOHANG) == p); ) nap_ms(5);
	if (!done) { kill(p, SIGKILL); waitpid(p, &st, 0); }
	memset(res, '0', 8); ssize_t n = done ? read(fd[0], res, 8) : 0; close(fd[0]);
	return done && WIFEXITED(st) && WEXITSTATUS(st) == 0 && n == 8 ? 0 : -1;
}
// The slots under a race: in a child, 6 threads start together on a spin barrier and each registers all 8 functions, in its own order. Afterwards every function is in exactly one slot.
extern void (*dh_test_hook_slot(int))(void);
static _Atomic int reg_go;
static void *reg_race(void *a)
{
	int t = (int)(uintptr_t)a; while (!atomic_load(&reg_go)) ;
	for (int k = 0; k < 8; k++) dh_fork_hook(reg_fn[(t * 3 + k) % 8]);
	return 0;
}
static int reg_race_child(void) // 0: the table is right
{
	pid_t p = fork(); if (p < 0) return -1;
	if (!p) {
		signal(SIGALRM, SIG_DFL); alarm(15); dh_conn_check(0x7fff00, 1); // the child's reset first, the hooks are empty
		pthread_t th[6]; for (int i = 0; i < 6; i++) pthread_create(&th[i], 0, reg_race, (void *)(uintptr_t)i);
		atomic_store(&reg_go, 1); for (int i = 0; i < 6; i++) pthread_join(th[i], 0);
		int ok = 1; for (int j = 0; j < 8; j++) { int n = 0; for (int i = 0; i < 8; i++) n += dh_test_hook_slot(i) == reg_fn[j]; ok &= n == 1; }
		_exit(ok ? 0 : 1);
	}
	int st = 0, done = 0; for (long end = now_ms() + 20000; now_ms() < end && !(done = waitpid(p, &st, WNOHANG) == p); ) nap_ms(2);
	if (!done) { kill(p, SIGKILL); waitpid(p, &st, 0); return -1; }
	return WIFEXITED(st) && WEXITSTATUS(st) == 0 ? 0 : 1;
}
static void forkreg_cases(void)
{
	int racebad = 0; dh_conn_check(0x7fff00, 1);
	for (int i = 0; i < 60; i++) racebad += reg_race_child() != 0;
	expect("hooks race: in 60 children 6 threads register all 8 functions at once: each is in exactly one slot (no double entry, none lost)", racebad, 0);
	pthread_t th[6]; char r[8]; int hung = 0, doubled = 0, regbad = 0;
	for (int i = 0; i < 6; i++) pthread_create(&th[i], 0, reg_thread, (void *)(uintptr_t)i);
	for (int i = 0; i < 40; i++) { if (reg_fork(r)) hung++; else for (int j = 0; j < 8; j++) doubled += r[j] == 'x'; nap_ms(1); }
	atomic_store(&reg_stop, 1); for (int i = 0; i < 6; i++) { void *b; pthread_join(th[i], &b); regbad += (int)(uintptr_t)b; }
	expect("hooks under threads: 40 forks while 6 threads register the same and different functions: no child hangs", hung, 0);
	expect("  in no child did a hook run twice (no double entry), and every registration said DH_OK", doubled + regbad, 0);
	int fin = reg_fork(r), ones = 0; for (int j = 0; j < 8; j++) ones += r[j] == '1';
	expect("  at the end all 8 functions are in the table and each ran once in the child", fin == 0 && ones == 8, 1);
	expect("  a ninth different function is refused, a registered one is still accepted", dh_fork_hook(reg_h8) == DH_E_LIMIT && dh_fork_hook(reg_h3) == DH_OK, 1);
	int pr = 0; for (int j = 0; j < 8; j++) pr += atomic_load(&reg_runs[j]); expect("  the parent ran none of them", pr, 0);
}

// ---- a hook that forks (mode forkfork: no provider, a fresh process) ----
// The hook forks and the hook's child calls the client. That child has a reset of its own (counted), calls no hook of the parent's and does not hang.
static _Atomic int ff_did; static int ff_fd = -1;
static _Atomic int ff2_runs; static void ff2_hook(void) { atomic_fetch_add(&ff2_runs, 1); }
static void ff_hook(void)
{
	if (atomic_load(&ff_did)) return; // the hook's own child runs no hook: a second entry would fork for ever
	int fd[2]; if (pipe(fd)) return;
	atomic_store(&ff_did, 1);
	pid_t p = fork();
	if (!p) {
		// the child returns from the hook, as a child of a fork does: it runs on through the rest of the reset
		close(fd[0]); signal(SIGALRM, SIG_DFL); alarm(10); atomic_store(&ff_did, 3); ff_fd = fd[1]; return;
	}
	close(fd[1]); char r = '0'; if (p > 0) { (void)!read(fd[0], &r, 1); int st; waitpid(p, &st, 0); } close(fd[0]);
	atomic_store(&ff_did, r == '1' ? 2 : 1);
}
static void forkfork_cases(void)
{
	expect("hook forks: the hooks are accepted", dh_fork_hook(ff_hook) + dh_fork_hook(ff2_hook), DH_OK);
	dh_conn_check(0x7fff00, 1); // claim
	int fd[2]; if (pipe(fd)) return;
	pid_t p = fork();
	if (!p) { close(fd[0]); signal(SIGALRM, SIG_DFL); alarm(20); dh_conn_check(0x7fff00, 1);
		if (atomic_load(&ff_did) == 3) { char q = dh_conn_check(0x7fff00, 1) == DH_E_HANDLE && atomic_load(&ff2_runs) == 1 ? '1' : '0'; (void)!write(ff_fd, &q, 1); _exit(0); } // the hook's child, after its reset; the next hook must have run once there (in its own reset, not also in the parent's loop)
		char r = atomic_load(&ff_did) == 2 ? '1' : '0'; (void)!write(fd[1], &r, 1); _exit(0); }
	close(fd[1]);
	int st = 0, done = 0; for (long end = now_ms() + 25000; now_ms() < end && !(done = waitpid(p, &st, WNOHANG) == p); ) nap_ms(5);
	if (!done) { kill(p, SIGKILL); waitpid(p, &st, 0); }
	char r = '0'; if (done) (void)!read(fd[0], &r, 1); close(fd[0]);
	expect("  the child of the hook's fork calls the client, has a reset of its own and does not hang; the outer child finishes", done && r == '1', 1);
}

int main(int argc, char **argv)
{
	const char *m = argc > 1 ? argv[1] : "";
	setvbuf(stdout, 0, _IOLBF, 0);
	if (!strcmp(m, "cross") || !strcmp(m, "table") || !strcmp(m, "kill") || !strcmp(m, "policy") || !strcmp(m, "fork")) {
		if (argc < 4 || start_provider(argv[2], argv[3])) { printf("FAIL the provider did not start\n"); printf("CASES %d\n", ncases + 1); return 1; }
		if (!strcmp(m, "cross")) cross_cases(); else if (!strcmp(m, "table")) table_cases(); else if (!strcmp(m, "fork")) fork_cases(); else if (!strcmp(m, "policy")) policy_cases(); else kill_cases();
		if (prov > 0) kill(prov, SIGKILL);
		printf("CASES %d\n", ncases);
		return fails != 0;
	}
	if (!strcmp(m, "killring")) { if (argc < 4) return 2; killring_cases(argv[2], argv[3], 200); printf("CASES %d\n", ncases); return fails != 0; }
	if (!strcmp(m, "forkreg")) forkreg_cases();
	else if (!strcmp(m, "forkfork")) forkfork_cases();
	else if (!strcmp(m, "forkhook")) forkhook_cases();
	else if (!strcmp(m, "region")) region_cases();
	else if (!strcmp(m, "cregion")) cregion_cases();
	else if (!strcmp(m, "bell")) bell_cases();
	else { fprintf(stderr, "usage: region_test region|cregion|bell|cross|table|kill|policy [PROVIDER LOG]\n"); return 2; }
	printf("CASES %d\n", ncases);
	return fails != 0;
}
