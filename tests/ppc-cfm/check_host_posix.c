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
#include <stdlib.h>
#include <unistd.h>

enum { HINT = 0x50000000u, HINT_2 = 0x60000000u, RECORD_MAX = 8, RACERS = 4, RACER_VECTORS = 16384 };

static struct cfm_posix posix_state;  /* static: the atexit handler outlives main's frame */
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

/* The permissions of the mapping that starts at address, from /proc/self/maps ("rw-p"), or "" if there is none */
static const char *perms_at(uintptr_t address, char out[8])
{
	FILE *f = fopen("/proc/self/maps", "r");
	char line[512];

	out[0] = 0;
	while (f != NULL && fgets(line, sizeof line, f) != NULL) {
		unsigned long lo, hi;
		char perms[8];

		if (sscanf(line, "%lx-%lx %7s", &lo, &hi, perms) == 3 && lo == address) {
			snprintf(out, 8, "%s", perms);
			break;
		}
	}
	if (f != NULL)
		fclose(f);
	return out;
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
	uint32_t aa, ba, ca;
	char perms[8];

	CHECK("a map succeeds", h->map(h->ctx, CFM_PAGE_SIZE, &a, &aa));
	CHECK("it is at the hint, and the guest address is the host address", aa == HINT && (uintptr_t)a == aa);
	CHECK("the next map follows it", h->map(h->ctx, 2 * CFM_PAGE_SIZE, &b, &ba) && ba == HINT + host_pages(CFM_PAGE_SIZE));
	CHECK("a region is zeroed", a[0] == 0 && a[CFM_PAGE_SIZE - 1] == 0 && b[2 * CFM_PAGE_SIZE - 1] == 0);
	a[0] = 7;
	CHECK("and writable", a[0] == 7);
	CHECK("the one after that follows the two pages", h->map(h->ctx, CFM_PAGE_SIZE, &c, &ca) && ca == ba + host_pages(2 * CFM_PAGE_SIZE));

	CHECK("protect read only", h->protect(h->ctx, a, CFM_PAGE_SIZE, CFM_PROT_READ));
	CHECK("the system says r--p", strcmp(perms_at(aa, perms), "r--p") == 0);
	CHECK("protect read and execute", h->protect(h->ctx, a, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_EXEC));
	CHECK("the system says r-xp", strcmp(perms_at(aa, perms), "r-xp") == 0);
	CHECK("protect all three", h->protect(h->ctx, a, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC));
	CHECK("the system says rwxp", strcmp(perms_at(aa, perms), "rwxp") == 0);
	CHECK("protect read and write", h->protect(h->ctx, a, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_WRITE));
	CHECK("the system says rw-p", strcmp(perms_at(aa, perms), "rw-p") == 0);
	CHECK("protect refuses what the system refuses", !h->protect(h->ctx, (uint8_t *)1, CFM_PAGE_SIZE, CFM_PROT_READ));
	h->unmap(h->ctx, c, CFM_PAGE_SIZE);
	CHECK("unmap releases the last region and reclaims its hint", strcmp(perms_at(ca, perms), "") == 0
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
	void *self = dlopen("libc.so.6", RTLD_NOW), *sym = dlsym(self, "getpid");

	CHECK("a library that exists opens", h->open_library(h->ctx, "libc.so.6"));
	CHECK("a path that does not exist does not", !h->open_library(h->ctx, "/nonexistent/libnothing.dylib"));
	CHECK("and the host says why, in the loader's words, naming the path", h->library_error != NULL
		&& h->library_error(h->ctx) != NULL && strstr(h->library_error(h->ctx), "/nonexistent/libnothing.dylib") != NULL);
	CHECK("a symbol of a library that did not open is not found", !h->lookup(h->ctx, "/nonexistent/libnothing.dylib", "getpid", &address));
	CHECK("a symbol the library lacks is not found", !h->lookup(h->ctx, "libc.so.6", "no_such_symbol_in_libc", &address));
	if (cfm_posix_guest_address(sym, &want))
		CHECK("a symbol is found at its address", h->lookup(h->ctx, "libc.so.6", "getpid", &address) && address == want);
	else
		CHECK("a symbol above 4 GiB is not a guest address", !h->lookup(h->ctx, "libc.so.6", "getpid", &address));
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
		ok &= h->alloc_tvect(h->ctx, &host, &address) && address % 8 == 0 && (uintptr_t)host == address;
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
	const uint8_t *p = (const uint8_t *)(uintptr_t)address + 4 * i;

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
	CHECK("and the page is readable, writable and executable", strcmp(perms_at(entry, perms), "rwxp") == 0);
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

int main(void)
{
	struct cfm_host h;

	if (!cfm_test_has_low_space(HINT))
		return 77;
	cfm_posix_init(&posix_state, HINT, fake_call, &h);
	test_map(&h);
	test_libraries(&h);
	test_tvects(&h);
	test_tvects_threads(&h);
	test_exit(&h);
	test_call_and_flush(&h);
	test_bridge(&h);
	test_resources(&h);
	test_map_refusals();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
