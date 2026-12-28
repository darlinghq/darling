/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest and host probe of libsystem_dyld_objc.sh. Built twice from this file: -DHOST against the live macOS libSystem, and as a
 * freestanding guest against the private libSystem. `pub.` lines must match byte for byte; `priv.` lines are the guest's own checks
 * and must all be ok; `events=` is the order in which the objc notifier and the constructors ran, which the script compares with
 * what dyld2 does. The executable carries an __objc_imageinfo section, links libobjA and dlopens libobjB (objc, with a C++
 * constructor) and libplain (no objc section, with a constructor). argv[1] is the directory the dlopen paths start with. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <stdint.h>
#include <pthread.h>
#include <unistd.h>
#include <sched.h>
typedef unsigned int u32;
typedef unsigned long long u64;

__asm__(".section __DATA,__objc_imageinfo,regular,no_dead_strip\n.long 0, 0\n.text\n");

struct mh64 { u32 magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; };
struct lc { u32 cmd, cmdsize; };
struct seg64 { u32 cmd, cmdsize; char segname[16]; u64 vmaddr, vmsize, fileoff, filesize; u32 maxprot, initprot, nsects, flags; };

#ifdef HOST
#include <crt_externs.h>
#include <mach-o/dyld.h>
typedef void (*_dyld_objc_notify_mapped)(unsigned, const char *const[], const struct mach_header *const[]);
typedef void (*_dyld_objc_notify_init)(const char *, const struct mach_header *);
typedef void (*_dyld_objc_notify_unmapped)(const char *, const struct mach_header *);
extern void _dyld_objc_notify_register(_dyld_objc_notify_mapped, _dyld_objc_notify_init, _dyld_objc_notify_unmapped);
extern intptr_t _dyld_get_image_slide(const struct mach_header *);
extern const struct mach_header *dyld_image_header_containing_address(const void *);
extern const char *dyld_image_path_containing_address(const void *);
extern const struct mach_header *_dyld_get_dlopen_image_header(void *);
typedef struct { u32 platform, version; } dyld_build_version_t;
extern _Bool dyld_program_sdk_at_least(dyld_build_version_t);
#else
#include <mach-o/dyld.h>
#include <mach-o/dyld_priv.h>
#include <crt_externs.h>
#endif

/* the events, in the order they happened; note is exported so the dylibs' constructors can reach it through dlsym */
static char ev[2048];
static pthread_mutex_t note_lock = PTHREAD_MUTEX_INITIALIZER; /* constructors of two dlopens may report at once */
__attribute__((visibility("default"), used)) void note(const char *s)
{
	pthread_mutex_lock(&note_lock);
	size_t n = strlen(ev);
	if (n + strlen(s) + 2 < sizeof ev) {
		if (n) ev[n++] = ',';
		strcpy(ev + n, s);
	}
	pthread_mutex_unlock(&note_lock);
}
static const char *base(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }

#ifndef HOST /* the host dyld takes only libobjc as a notifier client */
static void note2(const char *a, const char *b) { char t[96]; snprintf(t, sizeof t, "%s%s", a, b); note(t); }
static void mapped1(unsigned n, const char *const paths[], const struct mach_header *const mh[])
{
	char t[160]; int k = snprintf(t, sizeof t, "mapped(%u):", n);
	for (unsigned i = 0; i < n; i++) {
		if (!mh[i]) note("mapped:null header");
		k += snprintf(t + k, sizeof t - (size_t)k, "%s%s", i ? "+" : "", base(paths[i]));
	}
	note(t);
}
static void init1(const char *p, const struct mach_header *mh) { (void)mh; note2("init:", base(p)); }
static void unmapped1(const char *p, const struct mach_header *mh) { (void)mh; note2("unmapped:", base(p)); }
static void mapped2(unsigned n, const char *const paths[], const struct mach_header *const mh[])
{
	char t[160]; int k = snprintf(t, sizeof t, "mapped2(%u):", n);
	for (unsigned i = 0; i < n; i++) k += snprintf(t + k, sizeof t - (size_t)k, "%s%s", i ? "+" : "", base(paths[i])), (void)mh;
	note(t);
}
static void init2(const char *p, const struct mach_header *mh) { (void)mh; note2("init2:", base(p)); }
static void unmapped2(const char *p, const struct mach_header *mh) { (void)mh; note2("unmapped2:", base(p)); }
#endif

static const struct seg64 *seg_at(const struct mh64 *h, u32 want)
{
	const struct lc *c = (const struct lc *)(h + 1);
	for (u32 i = 0, n = 0; i < h->ncmds; i++, c = (const struct lc *)((const char *)c + c->cmdsize))
		if (c->cmd == 0x19 && n++ == want) return (const struct seg64 *)c;
	return 0;
}
static u64 slide_of(const struct mh64 *h)
{
	for (u32 i = 0; seg_at(h, i); i++) if (!strcmp(seg_at(h, i)->segname, "__TEXT")) return (u64)h - seg_at(h, i)->vmaddr;
	return 0;
}

static int bad;
#ifndef HOST
static int called;
static void block_called(void *self, ...) { (void)self; called = 1; }
#endif
#define V(p, v) ((dyld_build_version_t){ (p), (v) })
#define PUB(name, ok) printf("pub.%s=%d\n", name, (ok) ? 1 : 0)
#define PRIV(name, ok) do { int ok_ = (ok); printf("priv.%s=%s\n", name, ok_ ? "ok" : "bad"); if (!ok_) bad = 1; } while (0)

extern void *libobjA_marker(void);
static int index_of(const struct mach_header *mh)
{
	for (u32 i = 0; i < _dyld_image_count(); i++) if (_dyld_get_image_header(i) == mh) return (int)i;
	return -1;
}

#ifndef HOST
/* The notifier under threads: two threads dlopen and dlclose libobjB, one registers again and again, one queries under a mutex that the
 * callbacks take as well. Registering holds the dyld lock while dyld calls mapped and init, so a missing lock lets a load run through
 * the registration (a crash or a lost notification) and a lock never released stops the next dlopen (a hang, the script's timeout). */
static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER;
static volatile int mapped_b, unmapped_b, stop_threads, nregs, nqueries, nqueries_ok, dl_failed;
static const void *q_addr;
static const struct mach_header *q_hdr;
/* dyld calls mapped and unmapped, and the registering thread's init, under its lock, so two of them never run at once; a dlopen's own init
 * runs outside that lock (dyld unlocks before the initialisers), so it is not counted. A spin widens the window a missing lock would need. */
static volatile int inflight;
static pthread_t reg_thread;
static void enter(void)
{
	if (__atomic_add_fetch(&inflight, 1, __ATOMIC_SEQ_CST) > 1) {
		/* report and stop at once: carrying on would let the missing lock show up as a crash instead */
		static const char m[] = "OVERLAP: two notifier callbacks ran at the same time\n";
		write(1, m, sizeof m - 1);
		_exit(7);
	}
	for (volatile int i = 0; i < 20000; i++) ;
}
static void leave(void) { __atomic_sub_fetch(&inflight, 1, __ATOMIC_SEQ_CST); }
static void t_mapped(unsigned n, const char *const paths[], const struct mach_header *const mh[])
{
	(void)mh;
	enter();
	pthread_mutex_lock(&M);
	for (unsigned i = 0; i < n; i++) if (!strcmp(base(paths[i]), "libobjB.dylib")) mapped_b++;
	pthread_mutex_unlock(&M);
	leave();
}
static void t_init(const char *p, const struct mach_header *mh)
{
	(void)p; (void)mh;
	int mine = pthread_equal(pthread_self(), reg_thread);
	if (mine) enter();
	pthread_mutex_lock(&M); pthread_mutex_unlock(&M);
	if (mine) leave();
}
static void t_unmapped(const char *p, const struct mach_header *mh)
{
	(void)mh;
	enter();
	pthread_mutex_lock(&M);
	if (!strcmp(base(p), "libobjB.dylib")) unmapped_b++;
	pthread_mutex_unlock(&M);
	leave();
}
static void *t_loop(void *arg)
{
	for (int i = 0; i < 40; i++) {
		void *h = dlopen((const char *)arg, RTLD_NOW);
		if (!h) { dl_failed = 1; break; }
		dlclose(h);
	}
	return 0;
}
static void *t_register(void *arg)
{
	(void)arg;
	reg_thread = pthread_self();
	while (!stop_threads) { _dyld_objc_notify_register(t_mapped, t_init, t_unmapped); nregs++; }
	return 0;
}
static void *t_query(void *arg)
{
	(void)arg;
	while (!stop_threads) {
		pthread_mutex_lock(&M);
		int ok = dyld_image_header_containing_address(q_addr) == q_hdr && dyld_image_path_containing_address(q_addr) != 0 &&
			_dyld_get_image_slide(q_hdr) != 0;
		nqueries++; nqueries_ok += ok;
		pthread_mutex_unlock(&M);
		sched_yield();
	}
	return 0;
}
static int run_threads(const char *dir)
{
	char path[256];
	snprintf(path, sizeof path, "%s/libobjB.dylib", dir);
	q_addr = libobjA_marker();
	q_hdr = dyld_image_header_containing_address(q_addr);
	_dyld_objc_notify_register(t_mapped, t_init, t_unmapped);
	pthread_t l1, l2, r, q;
	if (pthread_create(&l1, 0, t_loop, path) || pthread_create(&l2, 0, t_loop, path) || pthread_create(&r, 0, t_register, 0) || pthread_create(&q, 0, t_query, 0)) return 5;
	pthread_join(l1, 0); pthread_join(l2, 0);
	stop_threads = 1;
	pthread_join(r, 0); pthread_join(q, 0);
	PRIV("threads_dlopen_all_ok", !dl_failed);
	PRIV("threads_registered_and_queried", nregs > 0 && nqueries > 0);
	PRIV("threads_queries_consistent", nqueries_ok == nqueries);
	PRIV("threads_every_map_has_unmap", mapped_b > 0 && mapped_b == unmapped_b);
	printf("threads=maps:%d regs:%d queries:%d\n", mapped_b, nregs, nqueries);
	return bad;
}
#endif

int main(int argc, char **argv)
{
	setvbuf(stdout, 0, _IOFBF, 0); // one write: the events and the lines stay together
	if (argc < 2) return 2;
	char path[256];
	if (argc > 2 && !strcmp(argv[2], "badset")) { /* a set dyld_program_sdk_at_least has no row for must fail loud, not answer */
		dyld_build_version_t v = { 0xffffffffu, 0x007e30901u };
		printf("badset answered %d\n", dyld_program_sdk_at_least(v));
		return 0;
	}

	if (argc > 2 && !strcmp(argv[2], "sdk")) { /* the program's SDK against the macOS versions and sets the suite's variants separate */
		printf("sdk=%d,%d,%d,%d,%d,%d,%d\n", dyld_program_sdk_at_least(V(1, 0x000a0b00)), dyld_program_sdk_at_least(V(1, 0x000a0e00)),
			dyld_program_sdk_at_least(V(1, 0x000a0f00)), dyld_program_sdk_at_least(V(1, 0x000a1000)),
			dyld_program_sdk_at_least(V(0xffffffffu, 0x007e20901u)), dyld_program_sdk_at_least(V(0xffffffffu, 0x007e40901u)),
			dyld_program_sdk_at_least(V(2, 0x00010000)));
		return 0;
	}
#ifndef HOST
	if (argc > 2 && !strcmp(argv[2], "threads")) return run_threads(argv[1]);
#endif

	/* the executable and the linked dylib */
	const struct mh64 *exe = (const struct mh64 *)_NSGetMachExecuteHeader();
	PUB("exec_hdr_is_image0", (const void *)exe == (const void *)_dyld_get_image_header(0));
	PUB("exec_magic_64", exe->magic == 0xfeedfacf);
	PUB("slide_main", _dyld_get_image_slide((const struct mach_header *)exe) == _dyld_get_image_vmaddr_slide(0));
	const struct mh64 *A = (const struct mh64 *)dyld_image_header_containing_address(libobjA_marker());
	PUB("hdr_of_dylib_text", A && A != exe && A->magic == 0xfeedfacf && A->filetype == 6);
	if (!A) return 3;
	int ia = index_of((const struct mach_header *)A);
	PUB("slide_dylib_is_header_minus_text", (u64)_dyld_get_image_slide((const struct mach_header *)A) == slide_of(A));
	PUB("slide_dylib_is_listed_slide", ia > 0 && _dyld_get_image_slide((const struct mach_header *)A) == _dyld_get_image_vmaddr_slide((u32)ia));
	PUB("slide_dylib_nonzero", _dyld_get_image_slide((const struct mach_header *)A) != 0);
	/* every segment's first and last byte belongs to the dylib; the byte before the image and the byte after its last segment do not */
	u32 nseg = 0, segok = 0;
	u64 end = 0;
	for (u32 i = 0; seg_at(A, i); i++) {
		const struct seg64 *s = seg_at(A, i);
		if (!s->vmsize) continue;
		char *lo = (char *)(s->vmaddr + slide_of(A)), *hi = lo + s->vmsize - 1;
		nseg++;
		segok += dyld_image_header_containing_address(lo) == (const struct mach_header *)A && dyld_image_header_containing_address(hi) == (const struct mach_header *)A;
		if ((u64)hi + 1 > end) end = (u64)hi + 1;
	}
	PUB("segments_edges", nseg >= 3 && segok == nseg);
	PUB("before_image_is_not_it", dyld_image_header_containing_address((const char *)A - 1) != (const struct mach_header *)A);
	PUB("after_last_segment_is_not_it", dyld_image_header_containing_address((const void *)end) != (const struct mach_header *)A);
	PUB("hdr_exe_fn", dyld_image_header_containing_address((const void *)main) == (const struct mach_header *)exe);
	{ /* a header with a wrong magic and one __TEXT segment at 0: a slide computed from it would be the header's own address, not 0 */
		static struct { struct mh64 h; struct seg64 s; } fake = { { 0xfeedfacd, 0, 0, 6, 1, sizeof(struct seg64), 0, 0 }, { 0x19, sizeof(struct seg64), "__TEXT", 0, 0x1000, 0, 0x1000, 7, 5, 0, 0 } };
		PUB("slide_of_a_non_header_is_0", _dyld_get_image_slide((const struct mach_header *)&fake) == 0);
	}
	PUB("hdr_null", dyld_image_header_containing_address(0) == 0 && dyld_image_path_containing_address(0) == 0);
	PUB("hdr_libc_fn_not_exe", dyld_image_header_containing_address((const void *)strlen) != (const struct mach_header *)exe && dyld_image_header_containing_address((const void *)strlen));
	const char *pa = dyld_image_path_containing_address((const char *)A + 1);
	PUB("path_dylib", pa && !strcmp(base(pa), "libobjA.dylib"));
	PUB("path_dylib_last_byte", (pa = dyld_image_path_containing_address((const void *)(end - 1))) && !strcmp(base(pa), "libobjA.dylib"));
	pa = dyld_image_path_containing_address((const void *)main);
	PUB("path_exe", pa && !strcmp(base(pa), "dyldobjc"));
	PUB("path_after_last_segment_is_not_it", !(pa = dyld_image_path_containing_address((const void *)end)) || strcmp(base(pa), "libobjA.dylib"));

	/* the program's sdk: the executable is linked with sdk 12.0 for macOS */
	PUB("sdk_macos_12_0", dyld_program_sdk_at_least(V(1, 0x000c0000)));
	PUB("sdk_macos_12_0_1_not", !dyld_program_sdk_at_least(V(1, 0x000c0001)));
	PUB("sdk_macos_11_0", dyld_program_sdk_at_least(V(1, 0x000b0000)));
	PUB("sdk_macos_10_13", dyld_program_sdk_at_least(V(1, 0x000a0d00)));
	PUB("sdk_macos_10_11", dyld_program_sdk_at_least(V(1, 0x000a0b00)));
	PUB("sdk_macos_13_0_not", !dyld_program_sdk_at_least(V(1, 0x000d0000)));
	PUB("sdk_ios_1_0_not", !dyld_program_sdk_at_least(V(2, 0x00010000)));
	PUB("sdk_set_fall_2018", dyld_program_sdk_at_least(V(0xffffffffu, 0x007e20901u)));
	PUB("sdk_set_fall_2020", dyld_program_sdk_at_least(V(0xffffffffu, 0x007e40901u)));

#ifndef HOST
	/* the guest has no shared cache and no preoptimised selectors, classes or protocols */
	extern const void *_dyld_get_shared_cache_range(size_t *);
	extern _Bool dyld_shared_cache_some_image_overridden(void);
	extern const void *_dyld_get_objc_selector(const char *);
	extern void _dyld_for_each_objc_class(const char *, void *);
	extern void _dyld_for_each_objc_protocol(const char *, void *);
	size_t len = 0xdead;
	PRIV("cache_range_none", _dyld_get_shared_cache_range(&len) == 0 && len == 0);
	PRIV("cache_overridden_false", !dyld_shared_cache_some_image_overridden());
	PRIV("selector_none", _dyld_get_objc_selector("init") == 0 && _dyld_get_objc_selector("\xF0\x9F\xA4\xAF") == 0);
	struct { void *isa; int flags, reserved; void (*invoke)(void *, ...); } fake = { 0, 0, 0, block_called };
	_dyld_for_each_objc_class("NSObject", &fake);
	_dyld_for_each_objc_protocol("NSObject", &fake);
	PRIV("for_each_calls_nothing", !called);
	static const char literal[] = "a string literal in the executable's __TEXT, read only for the life of the process";
	PRIV("immutable_text_literal_true", _dyld_is_memory_immutable(literal, sizeof literal));
	PRIV("immutable_stack_false", !_dyld_is_memory_immutable(&len, sizeof len));
	PRIV("immutable_heap_false", ({ void *p = malloc(64); int r = !_dyld_is_memory_immutable(p, 64); free(p); r; }));
#endif

	/* the notifier. libobjA was loaded and initialised before main; registering delivers mapped for it and the executable, then init */
#ifndef HOST
	_dyld_objc_notify_register(mapped1, init1, unmapped1);
#endif
	snprintf(path, sizeof path, "%s/libplain.dylib", argv[1]);
	void *hp = dlopen(path, RTLD_NOW);
	PRIV("dlopen_plain", hp != 0);
	if (hp) dlclose(hp);
	snprintf(path, sizeof path, "%s/libobjB.dylib", argv[1]);
	void *hb = dlopen(path, RTLD_NOW);
	PRIV("dlopen_objB", hb != 0);
	if (!hb) { printf("dlerror=%s\n", dlerror()); return 4; }
	const struct mach_header *hdrB = _dyld_get_dlopen_image_header(hb);
	void *(*idB)(void) = (void *(*)(void))dlsym(hb, "libobjB_marker");
	PUB("dlopen_hdr_is_image", hdrB && idB && hdrB == dyld_image_header_containing_address(idB()) && ((const struct mh64 *)hdrB)->filetype == 6);
	PUB("dlopen_hdr_differs_from_exe_and_A", hdrB != (const struct mach_header *)exe && hdrB != (const struct mach_header *)A);
#ifndef HOST /* the host's dyld answers for these handles with the image they stand for */
	PRIV("dlopen_hdr_special_null", !_dyld_get_dlopen_image_header((void *)-1) && !_dyld_get_dlopen_image_header((void *)-2) &&
		!_dyld_get_dlopen_image_header((void *)-3) && !_dyld_get_dlopen_image_header((void *)-5));
#endif
	dlclose(hb);

	/* a second registration replaces the first; mapped is not repeated for images already announced, init is */
#ifndef HOST
	_dyld_objc_notify_register(mapped2, init2, unmapped2);
#endif
	hb = dlopen(path, RTLD_NOW);
	PRIV("dlopen_objB_again", hb != 0);
	if (hb) dlclose(hb);

	printf("events=%s\n", ev);
	(void)argv;
	return bad;
}
