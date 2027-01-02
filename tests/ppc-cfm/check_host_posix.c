/* SPDX-License-Identifier: GPL-3.0-only */
/* The POSIX cfm_host (cfm_host_posix.c) on this machine: real mmap, mprotect, dlopen and dlsym, with the maps put below 4 GiB
   by a hint and the call replaced by a recording fake. Without a 32-bit build, what dlsym returns here is above 4 GiB, so a
   lookup that succeeds is checked only where a pointer is 32 bits. */
#define _GNU_SOURCE
#include "cfm_host_posix.h"
#include "cfm_bridge.h"
#include "cfm_low_probe.h"
#include "cfm_test.h"

#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __APPLE__
#define TEST_LIBC "/usr/lib/libSystem.B.dylib"
#else
#define TEST_LIBC "libc.so.6"
#endif

enum { HINT = 0x50000000u, HINT_2 = 0x60000000u, WIN_HINT = 0x01000000u, RECORD_MAX = 8, RACERS = 4, RACER_VECTORS = 16384 };
#define WIN_SIZE (512ULL * 1024 * 1024)

static struct cfm_posix posix_state;  /* static: the atexit handler outlives main's frame */
static int windowed;
static struct { uint32_t tvect, arg; } calls[RECORD_MAX];
static unsigned call_count;

static uint32_t fake_call(uint32_t tvect, uint32_t arg)
{
	if (call_count < RECORD_MAX) {
		calls[call_count].tvect = tvect;
		calls[call_count].arg = arg;
	}
	return 0x1000u + call_count++;
}

/* The permissions of the mapping covering address ("rw-p", "---p" on Linux), or "" if unmapped (or PROT_NONE on macOS). */
static const char *perms_at(uintptr_t address, char out[8])
{
#ifdef __APPLE__
	return cfm_test_region_perms(address, out);
#else
	FILE *f = fopen("/proc/self/maps", "r");
	char line[512];

	out[0] = 0;
	while (f != NULL && fgets(line, sizeof line, f) != NULL) {
		unsigned long lo, hi;
		char perms[8];

		if (sscanf(line, "%lx-%lx %7s", &lo, &hi, perms) == 3 && lo <= address && address < hi) {
			snprintf(out, 8, "%s", perms);
			break;
		}
	}
	if (f != NULL)
		fclose(f);
	return out;
#endif
}

static int is_prot_none(uintptr_t address)
{
#ifdef __APPLE__
	return cfm_test_region_prot_none(address);
#else
	char perms[8];

	return strcmp(perms_at(address, perms), "---p") == 0;
#endif
}

static const char *expected_rwx(int is_windowed)
{
#if defined(__APPLE__) && defined(__arm64__)
	return is_windowed ? "rw-p" : "rwxp";
#else
	(void)is_windowed;
	return "rwxp";
#endif
}

/* A map takes whole pages of the machine, which may be larger than the guest's 4 KiB (16 KiB on some arm64 hosts) */
static uint32_t host_pages(uint32_t length)
{
	uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE);

	return (length + page - 1) / page * page;
}

static void test_map(struct cfm_host *h)
{
	uint8_t *a, *b, *c;
	uint32_t aa, ba, ca, start = windowed ? WIN_HINT : HINT;
	const char *want_rwx = expected_rwx(windowed);
	char perms[8];

	CHECK("a map succeeds", h->map(h->ctx, CFM_PAGE_SIZE, &a, &aa));
	CHECK("it is at the hint, and guest translates to host",
		aa == start && cfm_posix_guest_to_host(&posix_state, aa) == a);
	CHECK("the next map follows it", h->map(h->ctx, 2 * CFM_PAGE_SIZE, &b, &ba) && ba == start + host_pages(CFM_PAGE_SIZE));
	CHECK("a region is zeroed", a[0] == 0 && a[CFM_PAGE_SIZE - 1] == 0 && b[2 * CFM_PAGE_SIZE - 1] == 0);
	a[0] = 7;
	CHECK("and writable", a[0] == 7);
	CHECK("the one after that follows the two pages", h->map(h->ctx, CFM_PAGE_SIZE, &c, &ca) && ca == ba + host_pages(2 * CFM_PAGE_SIZE));

	CHECK("protect read only", h->protect(h->ctx, a, CFM_PAGE_SIZE, CFM_PROT_READ));
	CHECK("the system says r--p", strcmp(perms_at((uintptr_t)a, perms), "r--p") == 0);
	CHECK("protect read and execute", h->protect(h->ctx, a, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_EXEC));
	CHECK("the system says r-xp", strcmp(perms_at((uintptr_t)a, perms), "r-xp") == 0);
	CHECK("protect all three", h->protect(h->ctx, a, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC));
	CHECK("the system reports expected RWX protection", strcmp(perms_at((uintptr_t)a, perms), want_rwx) == 0);
	CHECK("protect read and write", h->protect(h->ctx, a, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_WRITE));
	CHECK("the system says rw-p", strcmp(perms_at((uintptr_t)a, perms), "rw-p") == 0);
	CHECK("protect refuses what the system refuses", !h->protect(h->ctx, (uint8_t *)1, CFM_PAGE_SIZE, CFM_PROT_READ));
	h->unmap(h->ctx, c, CFM_PAGE_SIZE);
	CHECK("unmap releases the last region and reclaims its hint", strcmp(perms_at((uintptr_t)c, perms), "") == 0
		&& h->map(h->ctx, CFM_PAGE_SIZE, &c, &aa) && aa == ca);
}

/* A map that cannot be guest memory is undone and fails, whatever the system did with it. Last in the run: it moves the
   process's atexit owner to its own state. */
static void test_map_refusals(void)
{
	static struct cfm_posix p;
	struct cfm_host h;
	uint8_t *host;
	uint32_t address;
	char perms[8];

	if (sizeof(void *) < 8) {
		printf("skip: map refusals need a 64-bit pointer\n");
		return;
	}
	cfm_posix_init(&p, 0xFFFFE000u, fake_call, &h);
	CHECK("a region that crosses 4 GiB fails", !h.map(h.ctx, 4 * CFM_PAGE_SIZE, &host, &address));
	CHECK("and is unmapped again", strcmp(perms_at(0xFFFFE000u, perms), "") == 0);
	cfm_posix_init(&p, (uintptr_t)1 << 32, fake_call, &h);
	CHECK("a region above 4 GiB fails", !h.map(h.ctx, CFM_PAGE_SIZE, &host, &address));
	CHECK("and is unmapped again too", strcmp(perms_at((uintptr_t)1 << 32, perms), "") == 0);
	cfm_posix_init(&p, HINT_2, fake_call, &h);
	CHECK("a map at a free hint works", h.map(h.ctx, CFM_PAGE_SIZE, &host, &address) && address == HINT_2);
	p.next = HINT_2;
	CHECK("a hint that is in use fails: the system puts the map elsewhere", !h.map(h.ctx, CFM_PAGE_SIZE, &host, &address));
}

static void test_libraries(struct cfm_host *h)
{
	uint32_t address, want;
	void *self = dlopen(TEST_LIBC, RTLD_NOW), *sym = self != NULL ? dlsym(self, "getpid") : NULL;

	CHECK("a library that exists opens", h->open_library(h->ctx, TEST_LIBC));
	CHECK("a path that does not exist does not", !h->open_library(h->ctx, "/nonexistent/libnothing.dylib"));
	CHECK("and the host says why, in the loader's words, naming the path", h->library_error != NULL
		&& h->library_error(h->ctx) != NULL && strstr(h->library_error(h->ctx), "/nonexistent/libnothing.dylib") != NULL);
	CHECK("a symbol of a library that did not open is not found", !h->lookup(h->ctx, "/nonexistent/libnothing.dylib", "getpid", &address));
	CHECK("a symbol the library lacks is not found", !h->lookup(h->ctx, TEST_LIBC, "no_such_symbol_in_libc", &address));
	if (sym != NULL && cfm_posix_host_to_guest(&posix_state, sym, &want))
		CHECK("a symbol is found at its address", h->lookup(h->ctx, TEST_LIBC, "getpid", &address) && address == want);
	else
		CHECK("a symbol outside guest memory is not a guest address", !h->lookup(h->ctx, TEST_LIBC, "getpid", &address));
	CHECK("an address that fits is taken", cfm_posix_guest_address((void *)(uintptr_t)0xFFFFFFFFu, &address) && address == 0xFFFFFFFFu);
	if (sizeof(void *) >= 8)
		CHECK("one that does not is refused", !cfm_posix_guest_address((void *)((uintptr_t)1 << 32), &address));
}

static void test_tvects(struct cfm_host *h)
{
	uint8_t *host;
	uint32_t address, previous = 0, i;
	int ok = 1;

	for (i = 0; i < 600; i++) {
		ok &= h->alloc_tvect(h->ctx, &host, &address) && address % 8 == 0
			&& cfm_posix_guest_to_host(&posix_state, address) == host;
		if (i % (CFM_PAGE_SIZE / 8) != 0)
			ok &= address == previous + 8;  /* a page holds 512 vectors, one after the other */
		else
			ok &= address % CFM_PAGE_SIZE == 0;  /* the next vector is the start of a new page */
		memset(host, 0xAB, 8);  /* every vector is writable memory of its own */
		previous = address;
	}
	CHECK("600 transition vectors are 8 bytes each, in guest memory, over two pages", ok);
}

struct racer {
	struct cfm_host *h;
	uint32_t vectors[RACER_VECTORS];
	int ok;
};

/* What two threads of a program do at once: FindSymbol (the resolver) and CFBundleGetFunctionPointerForName (cfm_vectors)
   each take a vector under their own lock, and other maps move the hint in between */
static void *race(void *arg)
{
	struct racer *r = arg;
	uint8_t *host;
	uint32_t i, address;

	r->ok = 1;
	for (i = 0; i < RACER_VECTORS; i++) {
		r->ok &= r->h->alloc_tvect(r->h->ctx, &host, &r->vectors[i]);
		if (i % 256 == 0)
			r->ok &= r->h->map(r->h->ctx, CFM_PAGE_SIZE, &host, &address);
	}
	return NULL;
}

static int compare_u32(const void *a, const void *b)
{
	uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;

	return (x > y) - (x < y);
}

static void test_tvects_threads(struct cfm_host *h)
{
	static struct racer racers[RACERS];
	static uint32_t all[RACERS * RACER_VECTORS];
	pthread_t threads[RACERS];
	unsigned i, j, n = 0, duplicates = 0;
	int ok = 1;

	for (i = 0; i < RACERS; i++) {
		racers[i].h = h;
		ok &= pthread_create(&threads[i], NULL, race, &racers[i]) == 0;
	}
	for (i = 0; i < RACERS; i++) {
		ok &= pthread_join(threads[i], NULL) == 0 && racers[i].ok;
		for (j = 0; j < RACER_VECTORS; j++)
			all[n++] = racers[i].vectors[j];
	}
	CHECK("vectors and maps taken by 4 threads at once all succeed", ok);
	qsort(all, n, sizeof *all, compare_u32);
	for (i = 1; i < n; i++)
		duplicates += all[i] == all[i - 1];
	CHECK("no two threads are given the same vector", duplicates == 0);
}

static void test_exit(struct cfm_host *h)
{
	call_count = 0;
	h->at_exit(h->ctx, 0x11110000u);
	h->at_exit(h->ctx, 0x22220000u);
	cfm_posix_run_term();
	CHECK("the last term routine registered runs first, with no argument",
		call_count == 1 && calls[0].tvect == 0x22220000u && calls[0].arg == 0);
	cfm_posix_run_term();
	CHECK("then the first", call_count == 2 && calls[1].tvect == 0x11110000u && calls[1].arg == 0);
	cfm_posix_run_term();  /* the exit handlers that atexit still holds run at the end of this process, on nothing */
	CHECK("a handler with nothing left does nothing", call_count == 2);
}

static void test_call_and_flush(struct cfm_host *h)
{
	uint8_t *host;
	uint32_t address;

	call_count = 0;
	CHECK("call goes to the thunk with the vector and the argument and returns r3",
		h->call(h->ctx, 0x30003000u, 5) == 0x1000u && calls[0].tvect == 0x30003000u && calls[0].arg == 5);
	CHECK("a host has a flush", h->flush != NULL);
	h->map(h->ctx, CFM_PAGE_SIZE, &host, &address);
	h->flush(h->ctx, address + 3, CFM_PAGE_SIZE - 3);  /* nothing to do here; it must not touch the region */
	CHECK("a flush leaves the region as it was", host[0] == 0);
}

static uint32_t guest_word(uint32_t address, unsigned i)
{
	const uint8_t *p = cfm_posix_guest_to_host(&posix_state, address) + 4 * i;

	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void test_bridge(struct cfm_host *h)
{
	static const struct cfm_bridge_env env = { 0 };
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", "InitGraf");
	uint32_t thunk = 0, entry, w[CFM_GATE_THUNK_WORDS];
	char perms[8];
	unsigned i;

	CHECK("the host has a bridge, which gives nothing until it is set up", h->bridge != NULL
		&& !h->bridge(h->ctx, r, &thunk) && thunk == 0);
	cfm_posix_set_bridge(&posix_state, &env, 0x00ABCDEFu);
	CHECK("then it gives a thunk, in guest memory", h->bridge(h->ctx, r, &thunk) && thunk != 0);
	if (thunk == 0)
		return;
	entry = ((guest_word(thunk, 1) & 0xFFFFu) << 16) | (guest_word(thunk, 2) & 0xFFFFu);
	cfm_gate_thunk_words(entry, cfm_bridge_index(r), w);
	for (i = 0; i < CFM_GATE_THUNK_WORDS; i++)
		CHECK("whose words name the routine and the entry", guest_word(thunk, i) == w[i]);
	CHECK("the entry is the gate's, and calls the dispatch address it was given", entry == posix_state.gate.entry
		&& guest_word(entry, 13) == 0x3D8000ABu && guest_word(entry, 14) == 0x618CCDEFu);
	{
		const uint32_t args[CFM_BRIDGE_ARGS] = { 7 };
		uint32_t result = 0;

		CHECK("the gate runs routines in the environment it was given", cfm_gate_run(cfm_bridge_index(
			cfm_bridge_find("InterfaceLib", "InitFonts")), args, &result) == NULL && result == 7);
	}
	const char *want_gate = expected_rwx(windowed);
	CHECK("and the gate page has expected protection",
		strcmp(perms_at((uintptr_t)cfm_posix_guest_to_host(&posix_state, entry), perms), want_gate) == 0);
}

/* The host's Resource Manager is the one in the CarbonCore image: a build machine has none of Darling's images, so it
   says which routine it cannot find and does not report a file with no fork */
static void test_resources(const struct cfm_host *h)
{
	char err[200] = "";

	CHECK("the host opens resource files", h->open_resource_file != NULL);
	CHECK("the host looks up CarbonCore routines", h->find_routine != NULL);
	if (access("/System/Library/Frameworks/CoreServices.framework", F_OK) == 0) {
		printf("SKIP: this machine has Darling's frameworks, so the lookup would succeed\n");
		return;
	}
	CHECK("on a machine without Darling's images find_routine gives NULL",
		h->find_routine(h->ctx, "MemError") == NULL);
	CHECK("on a machine without Darling's images the failure names the first routine it needs",
		h->open_resource_file(h->ctx, "/the/app", 0, err, sizeof err) == CFM_RESFORK_FAILED
		&& strcmp(err, "FSPathMakeRef is not in CarbonCore") == 0);
}

static void test_window_mode(void)
{
	static struct cfm_posix wp;
	struct cfm_host wh;
	uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE), ga = 0, gb = 0, tv = 0;
	uint8_t *ha = NULL, *hb = NULL, *htv = NULL;
	uint64_t wsize = 16ULL * 1024 * 1024;
	const char *want_rwx = expected_rwx(1);
	char perms[8];

	CHECK("window init rejects NULL state or host",
		!cfm_posix_init_window(NULL, wsize, 0, fake_call, &wh)
		&& !cfm_posix_init_window(&wp, wsize, 0, fake_call, NULL));
	CHECK("window init rejects size 0", !cfm_posix_init_window(&wp, 0, 0, fake_call, &wh));
	CHECK("window init rejects size > 4 GiB", !cfm_posix_init_window(&wp, (uint64_t)UINT32_MAX + 2, 0, fake_call, &wh));
	CHECK("window init rejects unaligned hint", !cfm_posix_init_window(&wp, wsize, 1, fake_call, &wh));
	CHECK("window init rejects hint == window_size", !cfm_posix_init_window(&wp, wsize, (uint32_t)wsize, fake_call, &wh));
	CHECK("window init rejects hint 0 on single-page window", !cfm_posix_init_window(&wp, page, 0, fake_call, &wh));
	if (!cfm_posix_init_window(&wp, wsize, 0, fake_call, &wh)) {
		CHECK("window init succeeds", 0);
		return;
	}
	CHECK("window init succeeds", 1);
	CHECK("window map with hint 0 starts at page, not 0",
		wh.map(wh.ctx, page, &ha, &ga) && ga == page && ha == (uint8_t *)(wp.guest_base + page));
	CHECK("host_to_guest round-trips inside window and boundaries",
		cfm_posix_host_to_guest(&wp, ha, &gb) && gb == ga
		&& cfm_posix_host_to_guest(&wp, (void *)wp.guest_base, &gb) && gb == 0
		&& cfm_posix_host_to_guest(&wp, (void *)(wp.guest_base + (uintptr_t)wsize - 1), &gb) && gb == (uint32_t)wsize - 1);
	CHECK("host_to_guest rejects pointers outside window",
		!cfm_posix_host_to_guest(&wp, NULL, &gb)
		&& !cfm_posix_host_to_guest(&wp, (void *)(wp.guest_base - 1), &gb)
		&& !cfm_posix_host_to_guest(&wp, (void *)(wp.guest_base + (uintptr_t)wsize), &gb));
	CHECK("guest_to_host translates boundaries and rejects >= window_size",
		cfm_posix_guest_to_host(&wp, 0) == (uint8_t *)wp.guest_base
		&& cfm_posix_guest_to_host(&wp, (uint32_t)wsize - 1) == (uint8_t *)(wp.guest_base + (uintptr_t)wsize - 1)
		&& cfm_posix_guest_to_host(&wp, (uint32_t)wsize) == NULL);
	CHECK("window protect sets r--p, r-xp, expected RWX, and rw-p",
		wh.protect(wh.ctx, ha, page, CFM_PROT_READ) && strcmp(perms_at((uintptr_t)ha, perms), "r--p") == 0
		&& wh.protect(wh.ctx, ha, page, CFM_PROT_READ | CFM_PROT_EXEC) && strcmp(perms_at((uintptr_t)ha, perms), "r-xp") == 0
		&& wh.protect(wh.ctx, ha, page, CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC) && strcmp(perms_at((uintptr_t)ha, perms), want_rwx) == 0
		&& wh.protect(wh.ctx, ha, page, CFM_PROT_READ | CFM_PROT_WRITE) && strcmp(perms_at((uintptr_t)ha, perms), "rw-p") == 0);
	CHECK("window lookup rejects host dlsym outside window",
		wh.open_library(wh.ctx, TEST_LIBC) && !wh.lookup(wh.ctx, TEST_LIBC, "getpid", &gb));
	CHECK("length 0 map fails", !wh.map(wh.ctx, 0, &hb, &gb));
	CHECK("map past window_size fails", !wh.map(wh.ctx, (uint32_t)wsize, &hb, &gb));
	wh.unmap(wh.ctx, (uint8_t *)wp.guest_base, 2 * page);
	CHECK("unmap of guest page 0 is ignored even when spanning mapped page",
		wp.next == 2 * page && strcmp(perms_at((uintptr_t)ha, perms), "rw-p") == 0);
	wh.unmap(wh.ctx, ha, page);
	CHECK("window unmap restores PROT_NONE (not munmap) and reclaims hint",
		is_prot_none((uintptr_t)ha) && wp.next == page);
	CHECK("window alloc_tvect returns aligned vector reusing reclaimed page",
		wh.alloc_tvect(wh.ctx, &htv, &tv) && tv == page && tv % 8 == 0 && cfm_posix_guest_to_host(&wp, tv) == htv);
	cfm_posix_destroy_window(&wp);
	CHECK("destroy clears window and next", wp.window_size == 0 && wp.guest_base == 0 && wp.next == 0);
	cfm_posix_destroy_window(&wp);  /* double-destroy must be a safe no-op */
}

/* cfm_posix_reserve_low in a window: the RAM below 16 MiB of a classic program, zero-filled, whatever the program does with it */
static void test_window_low_memory(void)
{
	static struct cfm_posix wp;
	struct cfm_host wh;
	uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE), ga = 0, gb = 0, last = CFM_POSIX_LOW_END - page;
	uint8_t *ha = NULL, *hb = NULL, *low, *end;
	char perms[8];

	if (!cfm_posix_init_window(&wp, 32u << 20, 0, fake_call, &wh)) {
		CHECK("window for the low memory", 0);
		return;
	}
	cfm_posix_reserve_low(&wp);
	low = (uint8_t *)wp.guest_base + CFM_POSIX_LOW_START;
	end = (uint8_t *)wp.guest_base + CFM_POSIX_LOW_END;
	CHECK("the low memory of a window is readable and writable from end to end", !strncmp(perms_at((uintptr_t)low, perms), "rw-", 3)
		&& !strncmp(perms_at((uintptr_t)end - 1, perms), "rw-", 3));
	CHECK("the pages before and after it are not", strncmp(perms_at((uintptr_t)low - 1, perms), "rw-", 3)
		&& strncmp(perms_at((uintptr_t)end, perms), "rw-", 3));
	if (failures == 0)
		CHECK("it is zero-filled", low[0] == 0 && end[-1] == 0);
	if (failures == 0) {
		low[0] = end[-1] = 0x5A;  /* the program's stray writes */
		*((uint8_t *)wp.guest_base + 0x00400000u) = 0x5A;
	}
	wh.place_low(wh.ctx);
	CHECK("a map placed in it is at 4 MiB and zero-filled", wh.map(wh.ctx, page, &ha, &ga) && ga == 0x00400000u && ha[0] == 0);
	if (failures == 0) {
		ha[0] = 0x5A;
		wh.unmap(wh.ctx, ha, page);
		CHECK("unmapping it gives zero-filled memory back", !strncmp(perms_at((uintptr_t)ha, perms), "rw-", 3) && ha[0] == 0);
		CHECK("and its place is used again", wh.map(wh.ctx, page, &ha, &ga) && ga == 0x00400000u);
	}
	CHECK("a map across 16 MiB is refused", !wh.map(wh.ctx, CFM_POSIX_LOW_END - 0x00400000u, &ha, &ga));
	CHECK("a map up to 16 MiB is not", wh.map(wh.ctx, last - 0x00400000u, &ha, &ga) && ga == 0x00400000u + page);
	CHECK("the next one is above the low memory", wh.map(wh.ctx, page, &ha, &ga) && ga == CFM_POSIX_LOW_END);
	wh.unmap(wh.ctx, ha, page);
	CHECK("and unmapping that one closes it", strncmp(perms_at((uintptr_t)ha, perms), "rw-", 3));
	cfm_posix_destroy_window(&wp);
	CHECK("destroy forgets the low memory", wp.low_start == 0 && wp.low_end == 0);

	/* the launcher's order: no hint, the reservation, the launcher's own maps, and place_low only for a 24-bit application */
	CHECK("a window without a hint", cfm_posix_init_window(&wp, 64u << 20, 0, fake_call, &wh));
	cfm_posix_reserve_low(&wp);
	CHECK("maps above the low memory first", wh.map(wh.ctx, page, &ha, &ga) && ga == CFM_POSIX_LOW_END);
	CHECK("a map larger than the low memory works", wh.map(wh.ctx, 20u << 20, &hb, &gb) && gb == CFM_POSIX_LOW_END + page);
	if (failures == 0)
		ha[0] = hb[0] = 0x5A;
	wh.place_low(wh.ctx);
	CHECK("place_low then moves to 4 MiB", wh.map(wh.ctx, CFM_POSIX_LOW_END - 0x00400000u, &low, &ga) && ga == 0x00400000u);
	CHECK("and a full low memory goes on after the earlier maps", wh.map(wh.ctx, page, &end, &ga) && ga == gb + (20u << 20)
		&& ha[0] == 0x5A && hb[0] == 0x5A);
	if (failures == 0)
		low[0] = 0x5A;
	wh.place_low(wh.ctx);
	CHECK("a second place_low does not map over the first one's", wh.map(wh.ctx, page, &end, &ga) && ga == gb + (20u << 20) + page && low[0] == 0x5A);
	cfm_posix_destroy_window(&wp);
	if (page < CFM_POSIX_LOW_START) {
		CHECK("a window with a hint below the low memory", cfm_posix_init_window(&wp, 32u << 20, page, fake_call, &wh));
		cfm_posix_reserve_low(&wp);
		CHECK("a map across 64 KiB is refused", !wh.map(wh.ctx, CFM_POSIX_LOW_START, &ha, &ga));
		CHECK("a map up to 64 KiB is not", wh.map(wh.ctx, CFM_POSIX_LOW_START - page, &ha, &ga) && ga == page);
		wh.unmap(wh.ctx, ha, CFM_POSIX_LOW_START - page);
		CHECK("and unmapping it closes it and leaves the low memory open", strncmp(perms_at((uintptr_t)ha, perms), "rw-", 3)
			&& !strncmp(perms_at(wp.guest_base + CFM_POSIX_LOW_START, perms), "rw-", 3));
		cfm_posix_destroy_window(&wp);
	}
	CHECK("a window of just 16 MiB", cfm_posix_init_window(&wp, CFM_POSIX_LOW_END, 0, fake_call, &wh));
	cfm_posix_reserve_low(&wp);
	CHECK("is left alone, as nothing is left above", wp.low_end == 0 && wh.map(wh.ctx, page, &ha, &ga) && ga == page);
	cfm_posix_destroy_window(&wp);

	CHECK("a window with a map in it", cfm_posix_init_window(&wp, 32u << 20, 0x00800000u, fake_call, &wh) && wh.map(wh.ctx, page, &ha, &ga));
	ha[0] = 0x5A;
	cfm_posix_reserve_low(&wp);
	CHECK("is left alone", wp.low_end == 0 && ha[0] == 0x5A && strncmp(perms_at(wp.guest_base + CFM_POSIX_LOW_START, perms), "rw-", 3));
	cfm_posix_destroy_window(&wp);
	CHECK("a window of less than 16 MiB", cfm_posix_init_window(&wp, CFM_POSIX_LOW_END - page, 0, fake_call, &wh));
	end = (uint8_t *)wp.guest_base + CFM_POSIX_LOW_END - page;  /* the window's guard page */
	cfm_posix_reserve_low(&wp);
	CHECK("does not open what follows it", strncmp(perms_at((uintptr_t)end, perms), "rw-", 3));
	CHECK("is left alone too", wp.low_end == 0 && strncmp(perms_at(wp.guest_base + CFM_POSIX_LOW_START, perms), "rw-", 3));
	cfm_posix_destroy_window(&wp);
}

enum { FAULT_EXIT = 42 };

static void fault_exit(int sig)
{
	(void)sig;
	_exit(FAULT_EXIT);
}

/* Whether a child that writes one byte at address takes SIGSEGV or SIGBUS (its handler exits with FAULT_EXIT) */
static int write_faults(volatile uint8_t *address)
{
	int status = 0;
	pid_t pid = fork();

	if (pid < 0)
		return 0;
	if (pid == 0) {
		/* a handler that exits, so the fault leaves no crash report */
		signal(SIGSEGV, fault_exit);
		signal(SIGBUS, fault_exit);
		*address = 1;
		_exit(0);
	}
	return waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == FAULT_EXIT;
}

/* The window's trailing guard page, at guest_base + window_size: reserved with no access, never handed out by map, and
   released with the window */
static void test_window_guard(uint64_t wsize, const char *name, int skippable)
{
	static struct cfm_posix gp;
	struct cfm_host gh;
	uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE), ga = 0;
	uint8_t *ha = NULL;
	uintptr_t base, guard, last;
	char msg[96];

	snprintf(msg, sizeof msg, "%s window init succeeds", name);
	if (skippable) {
		/* skip only when this process cannot reserve the span at all; otherwise init must accept it */
		void *probe = mmap(NULL, (size_t)wsize + page, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);

		if (probe == MAP_FAILED) {
			printf("SKIP: no room to reserve a %s window\n", name);
			return;
		}
		munmap(probe, (size_t)wsize + page);
	}
	if (!cfm_posix_init_window(&gp, wsize, 0, fake_call, &gh)) {
		CHECK(msg, 0);
		return;
	}
	CHECK(msg, 1);
	base = gp.guest_base;
	guard = base + (uintptr_t)gp.window_size;
	last = guard - 1;
	snprintf(msg, sizeof msg, "%s window keeps window_size at the requested size", name);
	CHECK(msg, gp.window_size == wsize);
	snprintf(msg, sizeof msg, "%s guard page is reserved with no access", name);
	CHECK(msg, is_prot_none(guard) && is_prot_none(guard + page - 1));
	snprintf(msg, sizeof msg, "%s write to the guard page faults", name);
	CHECK(msg, write_faults((volatile uint8_t *)guard));
	snprintf(msg, sizeof msg, "%s map reaching past window_size fails", name);
	gp.next = (uintptr_t)(gp.window_size - page);
	CHECK(msg, !gh.map(gh.ctx, 2 * page, &ha, &ga) && is_prot_none(guard));
	gp.next = (uintptr_t)gp.window_size;
	CHECK(msg, !gh.map(gh.ctx, page, &ha, &ga) && is_prot_none(guard));
	gp.next = (uintptr_t)(gp.window_size - page);
	snprintf(msg, sizeof msg, "%s map of the last window page works and leaves the guard alone", name);
	CHECK(msg, gh.map(gh.ctx, page, &ha, &ga) && ha == (uint8_t *)(base + (uintptr_t)gp.window_size - page)
		&& strcmp(perms_at(last, (char[8]){0}), "rw-p") == 0 && is_prot_none(guard));
	snprintf(msg, sizeof msg, "%s protect reaching the guard fails and leaves it PROT_NONE", name);
	CHECK(msg, !gh.protect(gh.ctx, (uint8_t *)guard, page, CFM_PROT_READ | CFM_PROT_WRITE)
		&& !gh.protect(gh.ctx, ha, page + 1, CFM_PROT_READ) && is_prot_none(guard));
	snprintf(msg, sizeof msg, "%s protect at an unaligned address fails", name);
	CHECK(msg, !gh.protect(gh.ctx, ha + 1, page - 1, CFM_PROT_READ) && strcmp(perms_at(last, (char[8]){0}), "rw-p") == 0);
	snprintf(msg, sizeof msg, "%s unmap spanning into the guard is refused and leaves the guard alone", name);
	gh.unmap(gh.ctx, ha, 2 * page);
	CHECK(msg, strcmp(perms_at(last, (char[8]){0}), "rw-p") == 0 && is_prot_none(guard));
	gh.unmap(gh.ctx, ha, page);
	CHECK("unmap of the last window page restores PROT_NONE", is_prot_none(last) && is_prot_none(guard));
	cfm_posix_destroy_window(&gp);
	snprintf(msg, sizeof msg, "%s destroy releases the last window page and the guard page", name);
	CHECK(msg, !is_prot_none(last) && !is_prot_none(guard) && !is_prot_none(guard + page - 1));
}

int main(void)
{
	struct cfm_host h;

	if (cfm_test_probe_low_space(HINT)) {
		cfm_posix_init(&posix_state, HINT, fake_call, &h);
	} else {
		windowed = 1;
		if (!cfm_posix_init_window(&posix_state, WIN_SIZE, WIN_HINT, fake_call, &h)) {
			CHECK("windowed host init succeeds", 0);
			printf("FAIL: %d checks, %d failures\n", checks, failures);
			return 1;
		}
		CHECK("windowed host init succeeds", 1);
	}
	test_map(&h);
	test_libraries(&h);
	test_tvects(&h);
	test_tvects_threads(&h);
	test_exit(&h);
	test_call_and_flush(&h);
	test_bridge(&h);
	test_resources(&h);
	if (!windowed)
		test_map_refusals();
	else
		cfm_posix_destroy_window(&posix_state);
	test_window_mode();
	test_window_low_memory();
	test_window_guard(512ULL * 1024 * 1024, "512 MiB", 0);
	test_window_guard(4ULL * 1024 * 1024 * 1024, "4 GiB", 1);
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
