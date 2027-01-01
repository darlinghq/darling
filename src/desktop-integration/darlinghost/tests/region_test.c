// SPDX-License-Identifier: GPL-3.0-only
// region_test: regions, doorbells and the client's channel table (H1). Usage: region_test MODE
//   region (provider helpers, one process)   cregion (the client's helper against the provider's)
//   bell (doorbells in one process)
// One line per case: "ok   NAME" or "FAIL NAME: got G, want W". Exit status 1 if a case failed.
#include "dh_region.h"
#include "dh_bell.h"
#include "dh_pbell.h"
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
#define LAST_RIGHT MACH_PORT_RIGHT_SEND_ONCE // Rosetta frees the ports of dead threads late: their dead names would come and go (known-issues.md)
#else
#define DISPATCH_WOBBLE 0
#define LAST_RIGHT MACH_PORT_RIGHT_DEAD_NAME
#endif
static int refs(void)
{
	mach_port_name_array_t nm; mach_port_type_array_t ty; mach_msg_type_number_t nn = 0, nt = 0; int n = 0;
	if (mach_port_names(T, &nm, &nn, &ty, &nt)) return -1;
	for (unsigned i = 0; i < nn; i++) {
		natural_t k = 0; mach_vm_address_t a; mach_port_urefs_t u = 0;
		if (!(ty[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(T, nm[i], &k, &a) && k && k != IPC_OTYPE_UNKNOWN) continue; // threads and the like
		for (mach_port_right_t r = MACH_PORT_RIGHT_SEND; r <= LAST_RIGHT; r++) if (!mach_port_get_refs(T, nm[i], r, &u)) n += (int)u;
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
	// One region is one memory object: a guest that changes the cache mode through a WRITABLE entry changes it under a read-only slice too. The
	// expected results are those of this Mac (macOS 26.1); separate regions are independent. tests/hostile-guest/slices.c (handovers) has the survey.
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
	mach_port_t xs, x; xs = plain_port(&x); rf = refs();
	expect("junk with a right: sent", send_junk(b.tx, 1, xs), 0);
	expect("junk with a right: ends the wait", dh_bell_wait(b.rx, 0), DH_OK);
	expect("junk with a right: destroyed with its right", refs(), rf);
	expect("junk 1 KiB: sent", send_junk(b.tx, 0, 0), 0);
	expect("junk 1 KiB: ends the wait (too large for the buffer)", dh_bell_wait(b.rx, 0), DH_OK);
	expect("junk 1 KiB: not left in the queue", queued(b.rx), 0);
	expect("stop wake: after a junk message with a right, the reader ends", stop_with(1, 0), 1);
	expect("stop wake: after an oversized junk message, the reader ends", stop_with(0, 0), 1);
	expect("stop wake: while a guest floods the port with rights, the reader ends", stop_with(1, 1), 1);
	expect("stop wake: references back", refs(), rf);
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

int main(int argc, char **argv)
{
	const char *m = argc > 1 ? argv[1] : "";
	setvbuf(stdout, 0, _IOLBF, 0);
	if (!strcmp(m, "region")) region_cases();
	else if (!strcmp(m, "cregion")) cregion_cases();
	else if (!strcmp(m, "bell")) bell_cases();
	else { fprintf(stderr, "usage: region_test region|cregion|bell\n"); return 2; }
	printf("CASES %d\n", ncases);
	return fails != 0;
}
