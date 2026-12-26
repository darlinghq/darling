// SPDX-License-Identifier: GPL-3.0-only
// Thread-local variables: one block per image and thread, made on first use and freed at thread exit. Descriptors are {thunk, key, offset} words;
// the template is __thread_data then zero-filled __thread_bss (facts and sources: PROVENANCE.md, stage 5).
typedef unsigned long size_t;
typedef unsigned long u64;
typedef unsigned int u32;
struct mach_header;
#include "libsystem_thread.h"

extern void *malloc(size_t);
extern void *calloc(size_t, size_t);
extern void free(void *);
extern void *memcpy(void *, const void *, size_t);
extern void *memset(void *, int, size_t);
extern long write(int, const void *, size_t);
extern void _exit(int);
extern void _dyld_register_func_for_add_image(void (*)(const struct mach_header *, long));
extern void tlv_get_addr(void *); // libsystem_tlv.s: the thunk, which keeps every register but x0

struct desc { void (*thunk)(void *); u64 key, offset; };
struct image { const unsigned char *tmpl; size_t init, total, align; };
struct mh64 { u32 magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; };
struct seg64 { u32 cmd, cmdsize; char segname[16]; u64 vmaddr, vmsize, fileoff, filesize; u32 maxprot, initprot, nsects, flags; };
struct sect64 { char sectname[16], segname[16]; u64 addr, size; u32 offset, align, reloff, nreloc, flags, r1, r2, r3; };

enum { CHUNK = 32, CHUNKS = 128, MAX_ALIGN = 1 << 14, LC_SEGMENT_64 = 0x19, S_TLV_REGULAR = 0x11, S_TLV_ZEROFILL = 0x12, S_TLV_VARIABLES = 0x13, MH_HAS_TLV_DESCRIPTORS = 0x800000 };
static struct image *chunks[CHUNKS]; // images in chunks, so a table never moves under a reader
static u32 nimages;
static struct image *image_at(u64 k) { return &chunks[k / CHUNK][k % CHUNK]; }

static void die(const char *msg)
{
	size_t n = 0;
	while (msg[n]) n++;
	write(2, msg, n);
	_exit(73);
}

// Calls fn for each section of the image; the section addresses are already slid.
static void each_section(const struct mh64 *h, long slide, void (*fn)(const struct sect64 *, u64 addr, void *), void *arg)
{
	const unsigned char *p = (const unsigned char *)(h + 1);
	for (u32 i = 0; i < h->ncmds; i++, p += ((const u32 *)p)[1]) {
		if (((const u32 *)p)[0] != LC_SEGMENT_64) continue;
		const struct seg64 *sg = (const struct seg64 *)p;
		const struct sect64 *s = (const struct sect64 *)(sg + 1);
		for (u32 k = 0; k < sg->nsects; k++) fn(&s[k], s[k].addr + (u64)slide, arg);
	}
}

struct extent { u64 lo, init_end, end, align; };
static void measure(const struct sect64 *s, u64 a, void *arg)
{
	struct extent *e = arg;
	u32 type = s->flags & 0xff;
	if (type != S_TLV_REGULAR && type != S_TLV_ZEROFILL) return;
	if (s->align > 14) die("libSystem: thread-local section aligned beyond 16 KiB\n");
	if ((u64)1 << s->align > e->align) e->align = (u64)1 << s->align;
	if (a < e->lo) e->lo = a;
	if (a + s->size > e->end) e->end = a + s->size;
	if (type == S_TLV_REGULAR && a + s->size > e->init_end) e->init_end = a + s->size;
}

static void rewrite(const struct sect64 *s, u64 a, void *arg)
{
	if ((s->flags & 0xff) != S_TLV_VARIABLES) return;
	u64 key = *(u64 *)arg;
	struct desc *d = (struct desc *)a;
	for (u64 n = 0; n < s->size / sizeof *d; n++) { d[n].thunk = (void (*)(void *))tlv_get_addr; d[n].key = key; }
}

// dyld calls this for every image already loaded when it is registered and for each one loaded later, after the image's fixups.
static void tlv_added(const struct mach_header *mh, long slide)
{
	const struct mh64 *h = (const struct mh64 *)mh;
	struct extent e = { ~0UL, 0, 0, 16 };
	if (!(h->flags & MH_HAS_TLV_DESCRIPTORS)) return;
	each_section(h, slide, measure, &e);
	if (nimages == CHUNK * CHUNKS) die("libSystem: too many images with thread-local variables\n");
	if (nimages % CHUNK == 0 && !chunks[nimages / CHUNK] && !(chunks[nimages / CHUNK] = calloc(CHUNK, sizeof(struct image)))) die("libSystem: out of memory for the image table\n");
	u64 key = nimages++;
	struct image *im = image_at(key);
	im->align = e.align;
	im->tmpl = (const unsigned char *)e.lo;
	im->init = e.init_end > e.lo ? e.init_end - e.lo : 0;
	im->total = e.end > e.lo ? e.end - e.lo : 0;
	each_section(h, slide, rewrite, &key);
}

void *tlv_resolve(struct desc *d)
{
	struct tlv_state *st = libsystem_tlv_state();
	if (d->key >= nimages) die("libSystem: thread-local descriptor of an unregistered image\n");
	if (d->key >= st->n) {
		unsigned n = nimages > 2 * st->n ? nimages : 2 * st->n;
		unsigned char **grown = calloc(n, sizeof *grown);
		if (!grown) die("libSystem: out of memory for thread-local storage\n");
		if (st->n) memcpy(grown, st->blocks, st->n * sizeof *grown);
		free(st->blocks);
		st->blocks = grown;
		st->n = n;
	}
	unsigned char *block = st->blocks[d->key];
	if (!block) {
		struct image *im = image_at(d->key);
		unsigned char *raw = malloc(im->total + im->align + 16);
		if (!raw) die("libSystem: out of memory for thread-local storage\n");
		block = (unsigned char *)(((u64)raw + 16 + im->align - 1) & ~(im->align - 1)); // aligned as the most aligned variable needs
		((unsigned char **)block)[-1] = raw;
		memcpy(block, im->tmpl, im->init);
		memset(block + im->init, 0, im->total - im->init);
		st->blocks[d->key] = block;
	}
	return block + d->offset;
}

// What an unrewritten descriptor binds to: reached only if code touches a thread-local variable before its image was registered.
void _tlv_bootstrap(void) { die("libSystem: thread-local variable used before its image was registered\n"); }

__attribute__((visibility("hidden"))) void libsystem_tlv_init(void) { _dyld_register_func_for_add_image(tlv_added); }

// Destructors registered by _tlv_atexit run newest first when the registering thread exits, before the atexit handlers on the main thread.
void _tlv_atexit(void (*fn)(void *), void *arg)
{
	struct tlv_state *st = libsystem_tlv_state();
	struct tlv_dtor *d = malloc(sizeof *d);
	if (!d) die("libSystem: out of memory for a thread-local destructor\n");
	d->fn = fn; d->arg = arg; d->next = st->dtors;
	st->dtors = d;
}

__attribute__((visibility("hidden"))) void libsystem_tlv_run_dtors(void)
{
	struct tlv_state *st = libsystem_tlv_state();
	while (st->dtors) {
		struct tlv_dtor *d = st->dtors;
		st->dtors = d->next;
		d->fn(d->arg);
		free(d);
	}
}

__attribute__((visibility("hidden"))) void libsystem_tlv_thread_exit(void)
{
	struct tlv_state *st = libsystem_tlv_state();
	libsystem_tlv_run_dtors();
	for (unsigned i = 0; i < st->n; i++)
		if (st->blocks[i]) free(((unsigned char **)st->blocks[i])[-1]);
	free(st->blocks);
	st->blocks = 0;
	st->n = 0;
}
