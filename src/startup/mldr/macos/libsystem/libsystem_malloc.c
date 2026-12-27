// SPDX-License-Identifier: GPL-3.0-only
// Heap of the private libSystem: quarter-octave size classes to 128 KiB (never split or merged), 256 KiB bump arenas, bigger blocks
// mapped directly. One lock for the whole heap; a 16-byte header keeps blocks 16-aligned, its state word turns a double free into an abort.
typedef unsigned long size_t;
typedef long long off_t;

extern void *mmap(void *, size_t, int, int, int, off_t);
extern int munmap(void *, size_t);
extern int *__error(void);
extern unsigned long vm_page_size;
extern long write(int, const void *, size_t);
extern void abort(void);
extern void *memcpy(void *, const void *, size_t);
extern void *memset(void *, int, size_t);
extern void libsystem_lock(volatile unsigned *);
extern void libsystem_unlock(volatile unsigned *);
static volatile unsigned heap_lock;

#if __SIZEOF_SIZE_T__ == 8
enum { ST_USED = 0x5553454455534544ul, ST_FREE = 0x4652454546524545ul, ST_BIG = 0x4249474249474249ul, ST_ALIGNED = 0x414c49474e454431ul };
#define MALLOC_MAX_REQ ((size_t)1 << 62)
#define CLZ_BITS 63u
struct blk { size_t size, state; };
#elif __SIZEOF_SIZE_T__ == 4
enum { ST_USED = 0x55534544ul, ST_FREE = 0x46524545ul, ST_BIG = 0x42494742ul, ST_ALIGNED = 0x414c4947ul };
#define MALLOC_MAX_REQ ((size_t)1 << 30)
#define CLZ_BITS 31u
struct blk { size_t size, state, pad[2]; };
#else
#error "unsupported size_t width"
#endif
_Static_assert(sizeof(struct blk) == 16, "malloc header must be 16 bytes");
struct aligned_hdr { void *raw; size_t raw_len; struct blk blk; };
_Static_assert(sizeof(struct aligned_hdr) == 2 * sizeof(size_t) + sizeof(struct blk), "aligned_hdr layout");
enum { SMALL_MAX = 0x20000, ARENA = 0x40000, NBINS = 48 };
static struct blk *bins[NBINS];
static char *arena, *arena_end;
static size_t bumped; // bytes taken from the arenas and mapped blocks so far: the tests' measure of a leak

static void heap_die(const char *msg)
{
	size_t n = 0;
	while (msg[n]) n++;
	write(2, msg, n);
	abort();
}

// need is 1..SMALL_MAX: the class index, and its size through *rounded
static int class_of(size_t need, size_t *rounded)
{
	if (need <= 128) {
		*rounded = (need + 15) & ~(size_t)15;
		return (int)(*rounded >> 4) - 1;
	}
	unsigned k = CLZ_BITS - (unsigned)__builtin_clzl(need - 1);
	size_t step = (size_t)1 << (k - 2);
	*rounded = (need + step - 1) & ~(step - 1);
	return 8 + (int)(k - 7) * 4 + (int)((*rounded - ((size_t)1 << k)) / step) - 1;
}

static void *malloc_locked(size_t n);
void *malloc(size_t n)
{
	libsystem_lock(&heap_lock);
	void *p = malloc_locked(n);
	libsystem_unlock(&heap_lock);
	return p;
}

static void *malloc_locked(size_t n)
{
	if (n > MALLOC_MAX_REQ) { *__error() = 12; return 0; } // the roundings below must not wrap
	if (n == 0) n = 1;
	if (n > SMALL_MAX) {
		size_t total = (n + sizeof(struct blk) + 0x3fff) & ~(size_t)0x3fff;
		struct blk *b = mmap(0, total, 3, 0x1002, -1, 0);
		if (b == (struct blk *)-1) return 0; // mmap set errno
		b->size = total - sizeof *b;
		b->state = ST_BIG;
		bumped += total;
		return b + 1;
	}
	size_t sz;
	int c = class_of(n, &sz);
	struct blk *b = bins[c];
	if (b) {
		bins[c] = *(struct blk **)(b + 1);
		b->state = ST_USED;
		return b + 1;
	}
	size_t total = sz + sizeof *b;
	if ((size_t)(arena_end - arena) < total) {
		arena = mmap(0, ARENA, 3, 0x1002, -1, 0);
		if (arena == (char *)-1) { arena = arena_end = 0; return 0; }
		arena_end = arena + ARENA;
	}
	b = (struct blk *)arena;
	arena += total;
	bumped += total;
	b->size = sz;
	b->state = ST_USED;
	return b + 1;
}

static void free_locked(void *p);
void free(void *p)
{
	if (!p) return;
	libsystem_lock(&heap_lock);
	free_locked(p);
	libsystem_unlock(&heap_lock);
}

static void free_locked(void *p)
{
	struct blk *b = (struct blk *)p - 1;
	if (b->state == ST_BIG) {
		munmap(b, b->size + sizeof *b);
		return;
	}
	if (b->state == ST_ALIGNED) {
		struct aligned_hdr *h = (struct aligned_hdr *)p - 1;
		munmap(h->raw, h->raw_len);
		return;
	}
	if (b->state == ST_FREE) heap_die("libSystem: free of a block that is already free\n");
	if (b->state != ST_USED) heap_die("libSystem: free of a pointer malloc did not return\n");
	size_t sz;
	int c = class_of(b->size, &sz);
	b->state = ST_FREE;
	*(struct blk **)p = bins[c];
	bins[c] = b;
}

size_t libsystem_heap_bumped(void) { return bumped; }

// access() on arm64 is the vchroot remapper, which reads the path in user space (a fault on a wild pointer) and is slow; the raw syscall
// stub reads it in the kernel. The x86_64 and i386 libSystem has no remapper and links the plain symbol.
#if defined(__aarch64__)
extern int vraw_access(const char *, int);
#define probe_access vraw_access
#else
extern int access(const char *, int);
#define probe_access access
#endif

// 0 unless p is the start of a block we returned (the caller tells live from freed by the state). The 16 header bytes before p may be
// unmapped or PROT_NONE (page zero), where mincore says "mapped": the kernel's access() reads the header as a path, stops at the size
// word's zero high byte, and says EFAULT instead of faulting.
// Caller holds heap_lock: a concurrent free of a BIG or aligned block unmaps the header between the check and the read.
static int owned_locked(const void *p)
{
	unsigned long a = (unsigned long)p;
	if (a < sizeof(struct blk) || (a & 15)) return 0;
	int saved_errno = *__error();
	int bad = probe_access((const char *)p - sizeof(struct blk), 0) != 0 && *__error() == 14;
	*__error() = saved_errno;
	if (bad) return 0;
	size_t st = ((const struct blk *)p - 1)->state;
	return st == ST_USED || st == ST_BIG || st == ST_ALIGNED;
}

static size_t blk_size(const void *p) { return ((const struct blk *)p - 1)->size; }
// 0 for anything that is not the start of a live block we returned: NULL, literals, stack, globals, interior pointers, freed blocks,
// host blocks. objc4's try_free relies on this; the header of an arbitrary pointer must not be read unchecked.
size_t malloc_size(const void *p)
{
	if (!p) return 0;
	libsystem_lock(&heap_lock);
	size_t n = owned_locked(p) ? blk_size(p) : 0;
	libsystem_unlock(&heap_lock);
	return n;
}

void *calloc(size_t n, size_t m)
{
	size_t total;
	if (__builtin_mul_overflow(n, m, &total)) { *__error() = 12; return 0; }
	void *p = malloc(total);
	if (!p) return 0;
	if (((struct blk *)p - 1)->state != ST_BIG) memset(p, 0, total); // fresh mappings are already zero
	return p;
}

void *realloc(void *p, size_t n)
{
	if (!p) return malloc(n);
	size_t have = blk_size(p);
	if (n <= have && n != 0) return p;
	void *q = malloc(n);
	if (!q) return 0; // the old block stays valid
	memcpy(q, p, have < n ? have : n);
	free(p);
	return q;
}

int posix_memalign(void **memptr, size_t alignment, size_t size)
{
	if (!memptr || alignment < sizeof(void *) || (alignment & (alignment - 1)) != 0) return 22;
	int saved_errno = *__error();
	if (alignment <= 16) {
		libsystem_lock(&heap_lock);
		void *p = malloc_locked(size);
		libsystem_unlock(&heap_lock);
		*__error() = saved_errno;
		if (!p) return 12;
		*memptr = p;
		return 0;
	}
	if (size > MALLOC_MAX_REQ || alignment > MALLOC_MAX_REQ) return 12;
	size_t req = size ? size : 1;
	size_t total = (alignment + req + 0x3fff) & ~(size_t)0x3fff;
	libsystem_lock(&heap_lock);
	void *raw = mmap(0, total, 3, 0x1002, -1, 0);
	if (raw == (void *)-1) {
		libsystem_unlock(&heap_lock);
		*__error() = saved_errno;
		return 12;
	}
	unsigned long base = (unsigned long)raw + sizeof(struct aligned_hdr);
	unsigned long aligned = (base + alignment - 1) & ~(alignment - 1);
	void *p = (void *)aligned;
	struct aligned_hdr *h = (struct aligned_hdr *)p - 1;
	h->raw = raw;
	h->raw_len = total;
	h->blk.size = (size_t)((char *)raw + total - (char *)p);
	h->blk.state = ST_ALIGNED;
	bumped += total;
	libsystem_unlock(&heap_lock);
	*__error() = saved_errno;
	*memptr = p;
	return 0;
}

int malloc_engaged_nano(void) { return 0; }

void *aligned_alloc(size_t alignment, size_t size)
{
	if (alignment < sizeof(void *) || (alignment & (alignment - 1)) != 0 || (size & (alignment - 1)) != 0) {
		*__error() = 22;
		return 0;
	}
	void *p = 0;
	int err = posix_memalign(&p, alignment, size);
	if (err) {
		*__error() = err;
		return 0;
	}
	return p;
}

void *valloc(size_t size)
{
	void *p = 0;
	int err = posix_memalign(&p, vm_page_size, size);
	if (err) {
		*__error() = err;
		return 0;
	}
	return p;
}

void *reallocf(void *p, size_t n)
{
	void *q = realloc(p, n);
	if (!q && p) {
		int saved_errno = *__error();
		free(p);
		*__error() = saved_errno;
	}
	return q;
}

#if __LP64__ // the zone ABI below is the 64-bit Darwin malloc_zone_t; the 32-bit guests export no zone calls
// Zones: one heap, so every zone is a table of slots that forward to the functions above. Callers (CFAllocator) fill or read the struct,
// so the layout is the platform's; slots after pressure_relief stay NULL.
typedef struct zone zone_t;
struct zone {
	void *reserved1, *reserved2;
	size_t (*size)(zone_t *, const void *);
	void *(*malloc)(zone_t *, size_t);
	void *(*calloc)(zone_t *, size_t, size_t);
	void *(*valloc)(zone_t *, size_t);
	void (*free)(zone_t *, void *);
	void *(*realloc)(zone_t *, void *, size_t);
	void (*destroy)(zone_t *);
	const char *zone_name;
	unsigned (*batch_malloc)(zone_t *, size_t, void **, unsigned);
	void (*batch_free)(zone_t *, void **, unsigned);
	void *introspect;
	unsigned version;
	void *(*memalign)(zone_t *, size_t, size_t);
	void (*free_definite_size)(zone_t *, void *, size_t);
	void *(*tail[9])(void); // pressure_relief .. malloc_type_malloc_with_options
};
_Static_assert(__builtin_offsetof(zone_t, version) == 0x68 && __builtin_offsetof(zone_t, memalign) == 0x70 && sizeof(zone_t) == 0xc8, "zone layout");

static int owned(const void *p)
{
	libsystem_lock(&heap_lock);
	int r = owned_locked(p);
	libsystem_unlock(&heap_lock);
	return r;
}

static size_t zone_size(zone_t *z, const void *p)
{
	(void)z;
	libsystem_lock(&heap_lock);
	size_t n = owned_locked(p) ? blk_size(p) : 0;
	libsystem_unlock(&heap_lock);
	return n;
}
static void *zone_malloc(zone_t *z, size_t n) { (void)z; return malloc(n); }
static void *zone_calloc(zone_t *z, size_t n, size_t m) { (void)z; return calloc(n, m); }
static void *zone_valloc(zone_t *z, size_t n) { (void)z; return valloc(n); }
static void zone_free(zone_t *z, void *p) { (void)z; free(p); }
static void *zone_realloc(zone_t *z, void *p, size_t n) { (void)z; return realloc(p, n); }
static void zone_destroy(zone_t *z) { (void)z; } // zones live for the process
static void zone_free_sized(zone_t *z, void *p, size_t n) { (void)z; (void)n; free(p); }

// an invalid alignment returns NULL and leaves errno alone, as the platform's
static void *zone_memalign(zone_t *z, size_t a, size_t n)
{
	(void)z;
	void *p = 0;
	return posix_memalign(&p, a, n) ? 0 : p;
}

static unsigned zone_batch_malloc(zone_t *z, size_t n, void **out, unsigned want)
{
	(void)z;
	unsigned got = 0;
	while (got < want && (out[got] = malloc(n))) got++;
	return got;
}

// filled on first use: static function pointers would need rebase opcodes
static zone_t default_zone;
static zone_t *dzone(void)
{
	if (__atomic_load_n(&default_zone.version, __ATOMIC_ACQUIRE)) return &default_zone;
	libsystem_lock(&heap_lock);
	if (!default_zone.version) {
		default_zone.size = zone_size;
		default_zone.malloc = zone_malloc;
		default_zone.calloc = zone_calloc;
		default_zone.valloc = zone_valloc;
		default_zone.free = zone_free;
		default_zone.realloc = zone_realloc;
		default_zone.destroy = zone_destroy;
		default_zone.zone_name = "DefaultMallocZone";
		default_zone.batch_malloc = zone_batch_malloc;
		default_zone.memalign = zone_memalign;
		default_zone.free_definite_size = zone_free_sized;
		__atomic_store_n(&default_zone.version, 10, __ATOMIC_RELEASE);
	}
	libsystem_unlock(&heap_lock);
	return &default_zone;
}

void *malloc_default_zone(void) { return dzone(); }

// The platform's entry points refuse sizes of 2^64 - 2^15 and up (measured on macOS 26) and an alignment below a pointer or not a power of two
// before the zone's slot runs, leaving errno alone; a custom zone's slots never see them.
#define ZONE_MAX_REQ ((size_t)-1 - 0x8000)
void *malloc_zone_malloc(zone_t *z, size_t n) { return n > ZONE_MAX_REQ ? 0 : z->malloc(z, n); }
void *malloc_zone_calloc(zone_t *z, size_t n, size_t m) { return z->calloc(z, n, m); }
void *malloc_zone_realloc(zone_t *z, void *p, size_t n) { return n > ZONE_MAX_REQ ? 0 : z->realloc(z, p, n); }
void malloc_zone_free(zone_t *z, void *p) { z->free(z, p); }
// the slot exists from version 5 on and may be NULL
void *malloc_zone_memalign(zone_t *z, size_t a, size_t n)
{
	if (a < sizeof(void *) || (a & (a - 1))) return 0;
	return z->version >= 5 && z->memalign ? z->memalign(z, a, n) : 0;
}

unsigned malloc_zone_batch_malloc(zone_t *z, size_t n, void **out, unsigned want)
{
	return z->batch_malloc ? z->batch_malloc(z, n, out, want) : 0;
}

void *malloc_zone_from_ptr(const void *p) { return owned(p) ? dzone() : 0; }

// the size class to 128 KiB (what malloc gives); above, n rounded to 16 KiB pages, as the platform does (our block holds 16 bytes less: its header)
size_t malloc_good_size(size_t n)
{
	if (n <= SMALL_MAX) {
		size_t sz;
		if (n == 0) n = 1;
		class_of(n, &sz);
		return sz;
	}
	return n > (size_t)-1 - 0x3fff ? n : (n + 0x3fff) & ~(size_t)0x3fff;
}
#endif
