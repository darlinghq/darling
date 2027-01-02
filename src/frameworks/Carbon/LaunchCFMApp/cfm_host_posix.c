/* SPDX-License-Identifier: GPL-3.0-only */
#define _DEFAULT_SOURCE  /* MAP_ANON, under -std=c11 */
#include "cfm_host_posix.h"

#include "cfm_libmap.h"
#include "cfm_resource.h"
#include "cfm_trace.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

struct cfm_posix_term {
	uint32_t tvect;
	int m68k;  /* a CFM-68K routine: called with host->m68k_call0 */
	struct cfm_posix_term *next;
};

static struct cfm_posix *term_owner;  /* atexit handlers take no argument */

int cfm_posix_guest_address(const void *p, uint32_t *address)
{
	if ((uint64_t)(uintptr_t)p > UINT32_MAX)
		return 0;
	*address = (uint32_t)(uintptr_t)p;
	return 1;
}

int cfm_posix_host_to_guest(const struct cfm_posix *p, const void *ptr, uint32_t *address)
{
	uintptr_t h = (uintptr_t)ptr;

	if (p->window_size == 0)
		return cfm_posix_guest_address(ptr, address);
	if (h < p->guest_base || (uint64_t)(h - p->guest_base) >= p->window_size)
		return 0;
	*address = (uint32_t)(h - p->guest_base);
	return 1;
}

uint8_t *cfm_posix_guest_to_host(const struct cfm_posix *p, uint32_t address)
{
	if (p->window_size == 0)
		return (uint8_t *)(uintptr_t)address;
	if ((uint64_t)address >= p->window_size)
		return NULL;
	return (uint8_t *)(p->guest_base + address);
}

static int round_up_checked(uint64_t n, uint64_t to, uint64_t *out)
{
	if (to == 0 || n > UINT64_MAX - (to - 1))
		return 0;
	*out = (n + to - 1) / to * to;
	return 1;
}

static uintptr_t round_up(uintptr_t n, uintptr_t to)
{
	return (n + to - 1) / to * to;
}

/* With p->lock held */
static int map_locked(struct cfm_posix *p, uint32_t length, uint8_t **host, uint32_t *address)
{
	uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
	void *at, *m;
	int low;

	if (p->window_size != 0) {
		uint64_t span = 0, off;

		if (length == 0 || !round_up_checked(length, page, &span))
			return 0;
		off = p->next == 0 ? page : (uint64_t)p->next;
		if (off == p->low_end && p->high > off)  /* the low memory is full: go on after the maps made before place_low */
			off = p->high;
		if (off > p->window_size || span > p->window_size - off)
			return 0;
		/* as without a window, no map lies across an end of the low memory */
		if ((off < p->low_end && span > p->low_end - off) || (off < p->low_start && span > p->low_start - off))
			return 0;
		at = (void *)(p->guest_base + (uintptr_t)off);
		m = mmap(at, (size_t)span, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
		if (m == MAP_FAILED)
			return 0;
		if (m != at) {
			munmap(m, (size_t)span);
			return 0;
		}
		p->next = (uintptr_t)(off + span);
		p->mapped = 1;
		*host = m;
		*address = (uint32_t)off;
		return 1;
	}
	at = (void *)p->next;
	/* the maps placed in the reserved low memory go one after the other, so they replace only free pages of it */
	low = p->next >= p->low_start && p->next < p->low_end && length <= p->low_end - p->next;

	m = mmap(at, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | (low ? MAP_FIXED : 0), -1, 0);
	if (m == MAP_FAILED)
		return 0;
	/* the whole region must be guest memory, and where it was asked for */
	if ((at != NULL && m != at) || (uint64_t)(uintptr_t)m + length > (uint64_t)UINT32_MAX + 1) {
		munmap(m, length);
		return 0;
	}
	if (p->next != 0)
		p->next += round_up(length, page);
	*host = m;
	return cfm_posix_guest_address(m, address);
}

static int posix_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct cfm_posix *p = ctx;
	int ok;

	pthread_mutex_lock(&p->lock);
	ok = map_locked(p, length, host, address);
	pthread_mutex_unlock(&p->lock);
	return ok;
}

/* GUESS L8 again: a 24-bit application's memory goes from 4 MiB up to 16 MiB */
static void posix_place_low(void *ctx)
{
	struct cfm_posix *p = ctx;

	pthread_mutex_lock(&p->lock);
	if (p->next == 0 && (p->window_size == 0 || 0x00400000u < p->window_size)) {
		p->next = 0x00400000u;
	} else if (p->high != 0 && !p->placed) {  /* a window that holds the low memory, and no hint: nothing is mapped there yet */
		p->high = p->next;
		p->next = 0x00400000u;
		p->placed = 1;
	}
	pthread_mutex_unlock(&p->lock);
}

void cfm_posix_reserve_low(struct cfm_posix *p)
{
	void *at = (void *)(uintptr_t)CFM_POSIX_LOW_START;
	size_t length = CFM_POSIX_LOW_END - CFM_POSIX_LOW_START;
	void *m;

	if (p->window_size != 0) {
		/* the pages are the window's own, so nothing else can hold them: only an earlier map of this host */
		if (p->mapped || p->window_size <= CFM_POSIX_LOW_END
			|| mprotect((void *)(p->guest_base + CFM_POSIX_LOW_START), length, PROT_READ | PROT_WRITE) != 0)
			return;
		p->low_start = CFM_POSIX_LOW_START;
		p->low_end = CFM_POSIX_LOW_END;
		if (p->next == 0)  /* no hint: keep out of the program's RAM, as the system does without a window */
			p->next = p->high = CFM_POSIX_LOW_END;
		return;
	}
	m = mmap(at, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (m == MAP_FAILED)
		return;
	if (m != at) {
		munmap(m, length);
		return;
	}
	p->low_start = CFM_POSIX_LOW_START;
	p->low_end = CFM_POSIX_LOW_END;
}

static void posix_unmap(void *ctx, uint8_t *host, uint32_t length)
{
	struct cfm_posix *p = ctx;
	uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);

	pthread_mutex_lock(&p->lock);
	if (p->window_size != 0) {
		uint64_t span = 0, off;
		uintptr_t h = (uintptr_t)host;

		if (length != 0 && round_up_checked(length, page, &span) && h >= p->guest_base) {
			off = (uint64_t)(h - p->guest_base);
			if (off >= (uint64_t)page && off <= p->window_size && span <= p->window_size - off) {
				/* restore PROT_NONE instead of munmap so nothing else claims the hole in the window; the low memory gets zero-filled pages */
				int prot = off >= p->low_start && off < p->low_end ? PROT_READ | PROT_WRITE : PROT_NONE;

				if (mmap(host, (size_t)span, prot, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) != MAP_FAILED
					&& off + span == (uint64_t)p->next)
					p->next = (uintptr_t)off;
			}
		}
		pthread_mutex_unlock(&p->lock);
		return;
	}
	{
		uintptr_t span = round_up(length, page);
		int released;

		if ((uintptr_t)host >= p->low_start && (uintptr_t)host < p->low_end)
			released = mmap(host, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) != MAP_FAILED;
		else
			released = munmap(host, length) == 0;
		if (released && p->next != 0 && (uintptr_t)host + span == p->next)
			p->next = (uintptr_t)host;
	}
	pthread_mutex_unlock(&p->lock);
}

/* The low-memory window (DARLING_EMU_PPC_LOWMEM_SYSCALL of mldr's emulation layer): a Linux system call, as libsystem_kernel
   makes them (sc with the level 1), with the number in r0, the backing store in r3 and the size in r4; r3 is 0 on success. */
#if defined(__ppc__)  /* only a PowerPC guest has the window */
static int posix_register_lowmem(void *ctx, uint32_t backing, uint32_t length)
{
	(void)ctx;
	register uint32_t r0 __asm__("r0") = 0x44430000u;
	register uint32_t r3 __asm__("r3") = backing;
	register uint32_t r4 __asm__("r4") = length;

	__asm__ volatile(".long 0x44000022" : "+r"(r3) : "r"(r0), "r"(r4) : "memory", "cr0", "r5", "r6", "r7", "r8", "r9", "r10",
		"r11", "r12", "ctr", "lr");
	return r3 == 0;
}
#endif

static int posix_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	const struct cfm_posix *w = ctx;
	int mprot = (prot & CFM_PROT_READ ? PROT_READ : 0) | (prot & CFM_PROT_WRITE ? PROT_WRITE : 0)
		| (prot & CFM_PROT_EXEC ? PROT_EXEC : 0);

#if defined(__APPLE__) && defined(__arm64__)
	/* Apple Silicon W^X forbids RWX on non-MAP_JIT anon pages; emulated guest code is data, not native arm64 code. */
	if (w->window_size != 0 && (prot & (CFM_PROT_WRITE | CFM_PROT_EXEC)) == (CFM_PROT_WRITE | CFM_PROT_EXEC))
		mprot &= ~PROT_EXEC;
#endif
	if (w->window_size != 0) {
		/* mprotect rounds the range out to whole pages, so the rounded end must stay inside the window: the guard page after it
		   keeps no access */
		uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE), h = (uintptr_t)host;
		uint64_t off, end;

		if (length == 0 || h < w->guest_base || (h - w->guest_base) % page != 0)
			return 0;
		off = (uint64_t)(h - w->guest_base);
		if (off >= w->window_size || !round_up_checked(off + length, page, &end) || end > w->window_size)
			return 0;
	}
	return mprotect(host, length, mprot) == 0;
}

/* dlopen of a library that is already loaded gives the same handle, so nothing is kept between the two calls but the
   reason of a refusal, which library_error gives */
static int posix_open_library(void *ctx, const char *path)
{
	struct cfm_posix *p = ctx;
	const char *why;

	if (dlopen(path, RTLD_NOW) != NULL)
		return 1;
	why = dlerror();
	snprintf(p->library_error, sizeof p->library_error, "%s", why != NULL ? why : "");
	return 0;
}

static const char *posix_library_error(void *ctx)
{
	const struct cfm_posix *p = ctx;

	return p->library_error[0] != '\0' ? p->library_error : NULL;
}

static int posix_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	const struct cfm_posix *p = ctx;
	void *h, *sym;

	h = dlopen(path, RTLD_NOW);
	sym = h != NULL ? dlsym(h, name) : NULL;
	return sym != NULL && cfm_posix_host_to_guest(p, sym, address);
}

static int posix_alloc_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	struct cfm_posix *p = ctx;
	int ok = 1;

	pthread_mutex_lock(&p->lock);
	if (p->tvect_page == NULL || p->tvect_used + 8 > CFM_PAGE_SIZE) {
		ok = map_locked(p, CFM_PAGE_SIZE, &p->tvect_page, &p->tvect_address);
		if (ok)
			p->tvect_used = 0;
	}
	if (ok) {
		*host = p->tvect_page + p->tvect_used;
		*address = p->tvect_address + p->tvect_used;
		p->tvect_used += 8;
	}
	pthread_mutex_unlock(&p->lock);
	return ok;
}

static uint32_t posix_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	struct cfm_posix *p = ctx;

	return p->call(tvect, arg);
}

void cfm_posix_run_term(void)
{
	struct cfm_posix_term *t = term_owner->terms;

	if (t == NULL)
		return;
	term_owner->terms = t->next;
	if (t->m68k)
		term_owner->host->m68k_call0(term_owner->host->m68k_ctx, t->tvect);
	else
		term_owner->call(t->tvect, 0);
	free(t);
}

/* A term that cannot be registered would be a quiet leak of whatever the fragment holds, so the process ends instead */
static void add_term(struct cfm_posix *p, uint32_t tvect, int m68k)
{
	struct cfm_posix_term *t = malloc(sizeof *t);

	if (t == NULL || atexit(cfm_posix_run_term) != 0) {
		fprintf(stderr, "LaunchCFMApp: cannot register the termination routine\n");
		exit(1);
	}
	t->tvect = tvect;
	t->m68k = m68k;
	t->next = p->terms;
	p->terms = t;
}

static void posix_at_exit(void *ctx, uint32_t tvect)
{
	add_term(ctx, tvect, 0);
}

static void posix_at_exit_m68k(void *ctx, uint32_t tvect)
{
	struct cfm_posix *p = ctx;

	if (p->host->m68k_call0 == NULL) {
		fprintf(stderr, "LaunchCFMApp: a CFM-68K termination routine was registered with no 68k engine attached\n");
		exit(1);
	}
	add_term(p, tvect, 1);
}

/* The routines of the host as functions of this process: the CarbonCore image first (the group of UnicodeConverter,
   cfm_libmap.h): the Resource Manager is there, and it is the one the application's own imports reach; then the images of the
   toolbox group (InterfaceLib), for the routines that live in QuickDraw and the other frameworks (GetPattern, GetCursor, ...), then the
   process's other images */
static cfm_rm_fn posix_find_routine(void *ctx, const char *name)
{
	static const char *const groups[] = { "UnicodeConverter", "InterfaceLib" };
	unsigned g, i;

	(void)ctx;
	for (g = 0; g < sizeof groups / sizeof groups[0]; g++) {
		const struct cfm_library_group *group = cfm_library_group(groups[g]);

		for (i = 0; group != NULL && i < group->image_count; i++) {
			void *h = dlopen(group->images[i], RTLD_NOW), *sym = h != NULL ? dlsym(h, name) : NULL;

			if (sym != NULL)
				return (cfm_rm_fn)(uintptr_t)sym;
		}
	}
	/* then what the process has loaded (CoreGraphics, which the classic layer asks for the display) */
	return (cfm_rm_fn)(uintptr_t)dlsym(RTLD_DEFAULT, name);
}

/* A private routine of the Carbon framework, which the host reaches by the image of the toolbox group that holds it, or NULL */
static void *toolbox_private(const char *name)
{
	const struct cfm_library_group *group = cfm_library_group("InterfaceLib");
	unsigned i;

	for (i = 0; group != NULL && i < group->image_count; i++) {
		void *h = dlopen(group->images[i], RTLD_NOW), *sym = h != NULL ? dlsym(h, name) : NULL;

		if (sym != NULL)
			return sym;
	}
	return NULL;
}

/* The Window Manager's observer of its list of windows (HIToolbox, MacWindows.c) */
static int posix_observe_windows(void *ctx, void (*observer)(uint32_t front))
{
	void *sym = toolbox_private("_HISetWindowListObserver");

	(void)ctx;
	if (sym != NULL)
		((void (*)(void (*)(uint32_t)))(uintptr_t)sym)(observer);
	return sym != NULL;
}

/* The Event Manager's observer of the mouse (HIToolbox, ClassicEvents.c) */
static int posix_observe_mouse(void *ctx, int (*observer)(int16_t mouse[2]))
{
	void *sym = toolbox_private("_HISetMouseObserver");

	(void)ctx;
	if (sym != NULL)
		((void (*)(int (*)(int16_t *)))(uintptr_t)sym)(observer);
	return sym != NULL;
}

static enum cfm_resfork_status posix_open_resource_file(void *ctx, const char *path, int data_fork, char *err, size_t cap)
{
	return cfm_rm_open(posix_find_routine, ctx, path, data_fork, err, cap);
}

static enum cfm_resfork_status posix_open_system_resources(void *ctx, const char *path, char *err, size_t cap)
{
	return cfm_rm_open_system(posix_find_routine, ctx, path, err, cap);
}

/* The caches of a PowerPC core (32 bytes a line on every one before the G5, whose 128-byte lines this also covers): store the
   data lines, then drop the instruction lines and the pipeline. Anything else has nothing to do. */
static void posix_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
#if defined(__ppc__) || defined(__ppc__)
	uint32_t at = address & ~31u, lines = (length + (address & 31u) + 31u) / 32u, i;

	for (i = 0; i < lines; i++)
		__asm__ volatile("dcbst 0,%0" : : "r"(at + 32u * i) : "memory");
	__asm__ volatile("sync" : : : "memory");
	for (i = 0; i < lines; i++)
		__asm__ volatile("icbi 0,%0" : : "r"(at + 32u * i) : "memory");
	__asm__ volatile("sync\n\tisync" : : : "memory");
#endif
}

/* 0 until cfm_posix_set_bridge: the resolver then records a miss for a routine, as it does for a host with no bridge */
static int posix_bridge(void *ctx, const struct cfm_bridge_routine *routine, uint32_t *address)
{
	struct cfm_posix *p = ctx;

	return cfm_gate_routine(&p->gate, routine, address);
}

static int posix_frame_wrap(void *ctx, uint32_t address, uint32_t *wrapped)
{
#if defined(__ppc__)
	struct cfm_posix *p = ctx;
	uint32_t words[CFM_GATE_FRAME_WORDS];
	int ok;

	cfm_gate_frame_words(address, words);
	pthread_mutex_lock(&p->frames_lock);  /* not p->lock, which map takes */
	if (p->frames.host == NULL)
		cfm_codepool_init(&p->frames, p->host);
	ok = cfm_codepool_put(&p->frames, words, CFM_GATE_FRAME_WORDS, wrapped);
	pthread_mutex_unlock(&p->frames_lock);
	return ok;
#else
	(void)ctx; (void)address; (void)wrapped;
	return 0;
#endif
}

static int posix_trace_wrap(void *ctx, const char *library, const char *name, uint32_t address, uint32_t *wrapped)
{
	struct cfm_posix *p = ctx;

	return cfm_trace_wrap(p->host, library, name, address, wrapped);
}

void cfm_posix_set_bridge(struct cfm_posix *p, const struct cfm_bridge_env *env, uint32_t dispatch)
{
	cfm_gate_init(&p->gate, p->host, env, dispatch);
}

static void fill_host(struct cfm_posix *p, struct cfm_host *out)
{
	pthread_mutex_init(&p->lock, NULL);
	pthread_mutex_init(&p->frames_lock, NULL);
	term_owner = p;
	*out = (struct cfm_host){ .ctx = p, .map = posix_map, .protect = posix_protect, .open_library = posix_open_library, .library_error = posix_library_error,
		.lookup = posix_lookup, .alloc_tvect = posix_alloc_tvect, .call = posix_call, .at_exit = posix_at_exit,
		.at_exit_m68k = posix_at_exit_m68k,
		.bridge = posix_bridge, .flush = posix_flush, .open_resource_file = posix_open_resource_file,
		.open_system_resources = posix_open_system_resources,
		.place_low = posix_place_low, .unmap = posix_unmap, .find_routine = posix_find_routine, .trace_wrap = posix_trace_wrap,
		.frame_wrap = posix_frame_wrap,
		.observe_windows = posix_observe_windows,
		.observe_mouse = posix_observe_mouse,
#if defined(__ppc__)
		.register_lowmem = posix_register_lowmem,
#endif
	};
}

void cfm_posix_init(struct cfm_posix *p, uintptr_t hint, uint32_t (*call)(uint32_t tvect, uint32_t arg), struct cfm_host *out)
{
	*p = (struct cfm_posix){ .next = hint, .call = call, .host = out };
	fill_host(p, out);
}

int cfm_posix_init_window(struct cfm_posix *p, uint64_t window_size, uint32_t hint,
	uint32_t (*call)(uint32_t tvect, uint32_t arg), struct cfm_host *out)
{
	long ps = sysconf(_SC_PAGESIZE);
	uintptr_t page;
	uint64_t span = 0, first;
	void *win;

	if (p == NULL || out == NULL || ps <= 0)
		return 0;
	page = (uintptr_t)ps;
	first = hint == 0 ? (uint64_t)page : (uint64_t)hint;
	if (window_size == 0 || window_size > (uint64_t)UINT32_MAX + 1 || !round_up_checked(window_size, page, &span)
		|| span > (uint64_t)UINT32_MAX + 1 || span > (uint64_t)SIZE_MAX - page || hint % page != 0 || first >= span)
		return 0;
	/* one more page after the window stays PROT_NONE for good: map_locked stops at window_size, so nothing is placed there and a
	   guest access just past the end faults */
	win = mmap(NULL, (size_t)(span + page), PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (win == MAP_FAILED)
		return 0;
	*p = (struct cfm_posix){ .next = hint, .guest_base = (uintptr_t)win, .window_size = span, .call = call, .host = out };
	fill_host(p, out);
	out->guest_base = (uintptr_t)win;
	out->guest_reserved = span + page;
	return 1;
}

void cfm_posix_destroy_window(struct cfm_posix *p)
{
	uintptr_t base;
	uint64_t size;
	size_t page = (size_t)sysconf(_SC_PAGESIZE);

	if (p == NULL || p->window_size == 0)
		return;
	pthread_mutex_lock(&p->lock);
	base = p->guest_base;
	size = p->window_size;
	p->guest_base = 0;
	p->window_size = 0;
	p->low_start = p->low_end = p->high = 0;
	p->mapped = p->placed = 0;
	p->next = 0;
	p->tvect_page = NULL;
	p->tvect_address = 0;
	p->tvect_used = 0;
	pthread_mutex_unlock(&p->lock);
	if (base != 0)
		pthread_mutex_destroy(&p->lock);
	/* init_window and this both take the guard's size from sysconf(_SC_PAGESIZE) */
	if (base != 0 && size != 0)
		munmap((void *)base, (size_t)size + page);  /* the window and its guard page */
}
