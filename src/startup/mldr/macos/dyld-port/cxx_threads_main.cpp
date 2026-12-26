// SPDX-License-Identifier: GPL-3.0-only
// Threaded C++ exception, TLV destructor, fresh-dlopen throw, dynamic DwarfFDECache contention, and slow static guard test guest (T6).
#include <dlfcn.h>
#include <mach-o/dyld_priv.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

extern "C" void __unw_add_dynamic_fde(uintptr_t fde);
extern "C" void __unw_remove_dynamic_fde(uintptr_t fde);
extern "C" void unw_iterate_dwarf_unwind_cache(void (*func)(uintptr_t, uintptr_t, uintptr_t, uintptr_t));

enum { NTHR = 8, ITERS = 2000, FDES_PER_THR = 40, TOTAL_FDES = NTHR * FDES_PER_THR };

static int go_barrier, dl_barrier, guard_barrier;
static int exc_ok = 1, dl_ok = 1, dwarf_ok = 1, slow_inits, slow_ok = 1, tls_dtors;
static uintptr_t g_fdes[512];
static int g_nfdes, g_fde_count;
static void (*g_lib_throw)(int);
static int (*g_dwarf_throw)(int, int);

static void noop_fde_cb(uintptr_t, uintptr_t, uintptr_t, uintptr_t) {}

static void count_fde_cb(uintptr_t, uintptr_t, uintptr_t, uintptr_t) {
	g_fde_count++;
}

static int collect_eh_frame_fdes(const uint8_t *base, uintptr_t len) {
	const uint8_t *p = base;
	const uint8_t *end = base + len;
	int n = 0;
	while (static_cast<uintptr_t>(end - p) >= 4 && n < 512) {
		const uint8_t *cur = p;
		uint32_t len32;
		memcpy(&len32, p, 4);
		p += 4;
		uint64_t rec_len = len32;
		if (len32 == 0xffffffffU) {
			if (static_cast<uintptr_t>(end - p) < 8) break;
			memcpy(&rec_len, p, 8);
			p += 8;
		}
		if (rec_len == 0) break;
		if (rec_len < 4 || rec_len > static_cast<uint64_t>(end - p)) break;
		uint32_t id;
		memcpy(&id, p, 4);
		if (id != 0) g_fdes[n++] = reinterpret_cast<uintptr_t>(cur);
		p += rec_len;
	}
	return n;
}

struct Payload {
	int tid;
	int iter;
};

static void __attribute__((noinline)) throw_payload(int tid, int iter) {
	throw Payload{tid, iter};
}

static void *exc_worker(void *arg) {
	int tid = static_cast<int>(reinterpret_cast<long>(arg));
	__atomic_add_fetch(&go_barrier, 1, __ATOMIC_RELEASE);
	while (__atomic_load_n(&go_barrier, __ATOMIC_ACQUIRE) < NTHR) sched_yield();
	for (int i = 0; i < ITERS; i++) {
		try {
			throw_payload(tid, i);
		} catch (const Payload &p) {
			if (p.tid != tid || p.iter != i) {
				__atomic_store_n(&exc_ok, 0, __ATOMIC_RELAXED);
				return nullptr;
			}
			if (i % 16 == 0) {
				sched_yield();
				// Rethrow under contention: shared __cxa_eh_globals corrupts or swaps the active exception.
				try {
					throw;
				} catch (const Payload &p2) {
					if (p2.tid != tid || p2.iter != i) {
						__atomic_store_n(&exc_ok, 0, __ATOMIC_RELAXED);
						return nullptr;
					}
				}
			}
		}
	}
	return nullptr;
}

static void *dl_throw_worker(void *arg) {
	int tid = static_cast<int>(reinterpret_cast<long>(arg));
	__atomic_add_fetch(&dl_barrier, 1, __ATOMIC_RELEASE);
	while (__atomic_load_n(&dl_barrier, __ATOMIC_ACQUIRE) < NTHR) sched_yield();
	for (int i = 0; i < 50; i++) {
		int caught = -1;
		try {
			g_lib_throw(tid * 100 + i);
		} catch (...) {
			caught = tid * 100 + i;
		}
		if (caught != tid * 100 + i) {
			__atomic_store_n(&dl_ok, 0, __ATOMIC_RELAXED);
			return nullptr;
		}
	}
	for (int i = 0; i < FDES_PER_THR; i++) {
		uintptr_t fde = g_fdes[tid * FDES_PER_THR + i];
		__unw_add_dynamic_fde(fde);
		int idx = (tid * FDES_PER_THR + i) % TOTAL_FDES;
		if (g_dwarf_throw(idx, tid * 1000 + i) != tid * 1000 + i) {
			__atomic_store_n(&dwarf_ok, 0, __ATOMIC_RELAXED);
			return nullptr;
		}
		if ((i & 3) == 0) {
			__unw_remove_dynamic_fde(fde);
			__unw_add_dynamic_fde(fde);
		}
		if ((i & 7) == 0) unw_iterate_dwarf_unwind_cache(noop_fde_cb);
	}
	return nullptr;
}

struct TlsObj {
	int tag;
	explicit TlsObj(int t) : tag(t) {}
	~TlsObj() {
		if (tag == 55) __atomic_add_fetch(&tls_dtors, 1, __ATOMIC_RELEASE);
	}
};

static void *tls_exit_worker(void *arg) {
	(void)arg;
	static thread_local TlsObj obj(55);
	(void)obj.tag;
	try {
		throw 99;
	} catch (int) {
		pthread_exit(nullptr);
	}
	return nullptr;
}

struct SlowStatic {
	int val;
	SlowStatic() : val(0) {
		__atomic_add_fetch(&slow_inits, 1, __ATOMIC_SEQ_CST);
		struct timespec ts = { 0, 50000000L };
		nanosleep(&ts, nullptr);
		val = 42;
	}
};

static __attribute__((noinline)) int get_slow_val() {
	static SlowStatic s;
	return s.val;
}

static void *guard_worker(void *arg) {
	(void)arg;
	__atomic_add_fetch(&guard_barrier, 1, __ATOMIC_RELEASE);
	while (__atomic_load_n(&guard_barrier, __ATOMIC_ACQUIRE) < NTHR) sched_yield();
	if (get_slow_val() != 42) __atomic_store_n(&slow_ok, 0, __ATOMIC_RELAXED);
	return nullptr;
}

int main(int argc, char **argv) {
	if (argc < 3) return 2;
	pthread_t th[NTHR];

	for (long i = 0; i < NTHR; i++)
		if (pthread_create(&th[i], nullptr, exc_worker, reinterpret_cast<void *>(i)) != 0) return 3;
	for (int i = 0; i < NTHR; i++) pthread_join(th[i], nullptr);

	void *h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
	if (!h) { printf("dlopen failed: %s\n", dlerror()); return 4; }
	void *dh = dlopen(argv[2], RTLD_NOW | RTLD_LOCAL);
	if (!dh) { printf("dlopen dwarf failed: %s\n", dlerror()); return 4; }
	g_lib_throw = reinterpret_cast<void (*)(int)>(dlsym(h, "cxx_lib_throw"));
	g_dwarf_throw = reinterpret_cast<int (*)(int, int)>(dlsym(dh, "cxx_dwarf_throw"));
	if (!g_lib_throw || !g_dwarf_throw) { printf("dlsym failed: %s\n", dlerror()); return 5; }
	struct dyld_unwind_sections uinfo;
	memset(&uinfo, 0, sizeof(uinfo));
	if (!_dyld_find_unwind_sections(reinterpret_cast<void *>(g_dwarf_throw), &uinfo) ||
	    !uinfo.dwarf_section || uinfo.dwarf_section_length == 0) {
		printf("find_unwind_sections failed\n");
		return 5;
	}
	g_nfdes = collect_eh_frame_fdes(static_cast<const uint8_t *>(uinfo.dwarf_section), uinfo.dwarf_section_length);
	if (g_nfdes < TOTAL_FDES) { printf("too few fdes: %d\n", g_nfdes); return 5; }
	for (long i = 0; i < NTHR; i++)
		if (pthread_create(&th[i], nullptr, dl_throw_worker, reinterpret_cast<void *>(i)) != 0) return 6;
	for (int i = 0; i < NTHR; i++) pthread_join(th[i], nullptr);
	g_fde_count = 0;
	unw_iterate_dwarf_unwind_cache(count_fde_cb);
	if (g_fde_count != TOTAL_FDES) dwarf_ok = 0;
	for (int i = 0; i < TOTAL_FDES; i++) __unw_remove_dynamic_fde(g_fdes[i]);
	g_fde_count = 0;
	unw_iterate_dwarf_unwind_cache(count_fde_cb);
	if (g_fde_count != 0) dwarf_ok = 0;

	for (long i = 0; i < NTHR; i++)
		if (pthread_create(&th[i], nullptr, tls_exit_worker, nullptr) != 0) return 7;
	for (int i = 0; i < NTHR; i++) pthread_join(th[i], nullptr);

	for (long i = 0; i < NTHR; i++)
		if (pthread_create(&th[i], nullptr, guard_worker, nullptr) != 0) return 8;
	for (int i = 0; i < NTHR; i++) pthread_join(th[i], nullptr);

	printf("threads: exc %d dl %d dwarf %d tls %d slow %d/%d\n", exc_ok, dl_ok, dwarf_ok, tls_dtors, slow_inits, slow_ok);
	return (exc_ok && dl_ok && dwarf_ok && tls_dtors == NTHR && slow_inits == 1 && slow_ok) ? 0 : 1;
}
