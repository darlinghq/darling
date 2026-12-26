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

enum { ST_USED = 0x5553454455534544ul, ST_FREE = 0x4652454546524545ul, ST_BIG = 0x4249474249474249ul, ST_ALIGNED = 0x414c49474e454431ul };
enum { SMALL_MAX = 0x20000, ARENA = 0x40000, NBINS = 48 };
struct blk { size_t size, state; };
struct aligned_hdr { void *raw; size_t raw_len; struct blk blk; };
_Static_assert(sizeof(struct blk) == 16 && sizeof(struct aligned_hdr) == 32, "aligned_hdr layout");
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
	unsigned k = 63 - (unsigned)__builtin_clzl(need - 1);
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
	if (n > (size_t)1 << 62) { *__error() = 12; return 0; } // the roundings below must not wrap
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

size_t malloc_size(const void *p) { return p ? ((const struct blk *)p - 1)->size : 0; }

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
	size_t have = malloc_size(p);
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
	if (size > ((size_t)1 << 62) || alignment > ((size_t)1 << 62)) return 12;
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
