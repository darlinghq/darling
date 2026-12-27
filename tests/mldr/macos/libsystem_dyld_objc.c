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
__attribute__((visibility("default"), used)) void note(const char *s)
{
	size_t n = strlen(ev);
	if (n + strlen(s) + 2 >= sizeof ev) return;
	if (n) ev[n++] = ',';
	strcpy(ev + n, s);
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
#define PUB(name, ok) printf("pub.%s=%d\n", name, (ok) ? 1 : 0)
#define PRIV(name, ok) do { int ok_ = (ok); printf("priv.%s=%s\n", name, ok_ ? "ok" : "bad"); if (!ok_) bad = 1; } while (0)

extern void *libobjA_marker(void);
static int index_of(const struct mach_header *mh)
{
	for (u32 i = 0; i < _dyld_image_count(); i++) if (_dyld_get_image_header(i) == mh) return (int)i;
	return -1;
}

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
	PUB("hdr_null", dyld_image_header_containing_address(0) == 0 && dyld_image_path_containing_address(0) == 0);
	PUB("hdr_libc_fn_not_exe", dyld_image_header_containing_address((const void *)strlen) != (const struct mach_header *)exe && dyld_image_header_containing_address((const void *)strlen));
	const char *pa = dyld_image_path_containing_address((const char *)A + 1);
	PUB("path_dylib", pa && !strcmp(base(pa), "libobjA.dylib"));
	PUB("path_dylib_last_byte", (pa = dyld_image_path_containing_address((const void *)(end - 1))) && !strcmp(base(pa), "libobjA.dylib"));
	pa = dyld_image_path_containing_address((const void *)main);
	PUB("path_exe", pa && !strcmp(base(pa), "dyldobjc"));
	PUB("path_after_last_segment_is_not_it", !(pa = dyld_image_path_containing_address((const void *)end)) || strcmp(base(pa), "libobjA.dylib"));

	/* the program's sdk: the executable is linked with sdk 12.0 for macOS */
#define V(p, v) ((dyld_build_version_t){ (p), (v) })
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
