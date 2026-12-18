/* SPDX-License-Identifier: GPL-3.0-only */
/* Host unit test of libsystem_dyld.c (renamed so the host libc stays out of the way): the heap, the exit handlers and every helper table entry. */
#define malloc ls_malloc
#define free ls_free
#define calloc ls_calloc
#define realloc ls_realloc
#define malloc_size ls_malloc_size
#define memset ls_memset
#define memcpy ls_memcpy
#define exit ls_exit
#define atexit ls_atexit
#define __cxa_atexit ls_cxa_atexit
#define __cxa_finalize ls_cxa_finalize
#define _dyld_func_lookup ls_dyld_func_lookup
#define LS_UNIT_TEST 1
#include "../libsystem/libsystem_dyld.c"
#include "../libsystem/libsystem_malloc.c"
#include "../libsystem/libsystem_lock.c"

static const void *key_vals[8]; static unsigned nkeys;
int pthread_key_create(unsigned long *k, void (*d)(void *)) { (void)d; *k = nkeys++; return 0; }
int pthread_setspecific(unsigned long k, const void *v) { key_vals[k] = v; return 0; }
void *pthread_getspecific(unsigned long k) { return k < 8 ? (void *)key_vals[k] : 0; }
extern unsigned mach_task_self_;
extern long write(int, const void *, unsigned long);
static int bad;
static unsigned long strlen_(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void check(int ok, const char *what)
{
	if (ok) return;
	bad = 1;
	write(2, "unit FAIL: ", 11);
	write(2, what, strlen_(what));
}
static char log_[16]; static int nlog;
static void rec(void *a) { log_[nlog++] = (char)(long)a; }
static void rec_fn(void) { log_[nlog++] = 'f'; }

int main(void)
{
	fill_helpers();
	check(helpers.version == 13, "version\n");
	check(ls_malloc((size_t)-1) == 0 && ls_malloc((size_t)-1 - 14) == 0 && ls_malloc((size_t)-1 - 32 + 1) == 0, "huge malloc must fail, not wrap to a small block\n");
	char *p = helpers.malloc(100);
	check(p && helpers.malloc_size(p) >= 100, "malloc and malloc_size\n");
	helpers.free(p);
	check(helpers.malloc(100) == p, "free list reuse\n");
	for (unsigned long n = 1; n < 400; n++) {
		char *q = ls_malloc(n);
		check(q && ((unsigned long)q & 15) == 0 && helpers.malloc_size(q) >= n, "malloc alignment and size\n");
		ls_memset(q, 0xee, n);
		ls_free(q);
		char *z = ls_calloc(1, n);
		int clean = 1;
		for (unsigned long i = 0; i < n; i++) if (z[i]) clean = 0;
		check(clean, "calloc is zeroed after the block was dirtied and freed\n");
		char *g = ls_realloc(z, n * 2 + 1);
		check(g && ((unsigned long)g & 15) == 0, "realloc alignment\n");
		ls_free(g);
	}
	char *big = helpers.malloc(0x30000);
	check(big && helpers.malloc_size(big) >= 0x30000, "big block\n");
	char *b = helpers.dlerror_buf(40);
	check(b && helpers.has_dlerror_buf() && helpers.dlerror_buf(10) == b && helpers.dlerror_buf(5000) != 0, "dlerror buffer\n");
	unsigned long k1, k2;
	check(helpers.key_create(&k1, 0) == 0 && helpers.key_create(&k2, 0) == 0 && k1 != k2, "key create\n");
	check(helpers.key_set(k1, "a") == 0 && helpers.key_set(k2, "b") == 0, "key set\n");
	check(*(char *)helpers.key_get(k1) == 'a' && *(char *)helpers.key_get(k2) == 'b' && helpers.key_get(999) == 0, "key get\n");
	check(!helpers.is_launchd_owned(), "launchd\n");
	helpers.lock(); helpers.lock(); helpers.init_lock();
	check(dyld_lock.d == 2 && dyld_lock.w == 1 && init_lock.d == 1, "lock slots take the dyld lock and the initialiser lock, recursively\n");
	helpers.unlock(); helpers.unlock(); helpers.init_unlock(); helpers.cache_missing(); helpers.cache_out_of_date();
	check(dyld_lock.d == 0 && dyld_lock.w == 0 && init_lock.w == 0, "lock slots release\n");
	unsigned long va = 0;
	check(helpers.vm_alloc(mach_task_self_, &va, 16384, 1) == 0 && va, "vm_alloc\n");
	void *m = helpers.mmap(0, 16384, 3, 0x1002, -1, 0);
	check(m != (void *)-1 && m, "mmap\n");
	/* handlers: registered 1,2,3,f; finalize by dso 7 runs only its own; ranges run only the function inside the range; the rest run newest first */
	helpers.cxa_atexit(rec, (void *)'1', 0);
	helpers.cxa_atexit(rec, (void *)'2', (void *)7);
	helpers.cxa_atexit(rec, (void *)'3', 0);
	helpers.cxa_atexit((void (*)(void *))rec_fn, 0, 0);
	helpers.cxa_finalize((void *)7);
	check(nlog == 1 && log_[0] == '2', "cxa_finalize by dso\n");
	struct range r = { (void *)rec_fn, 4 };
	helpers.cxa_finalize_ranges(&r, 1);
	check(nlog == 2 && log_[1] == 'f', "cxa_finalize_ranges\n");
	helpers.cxa_finalize(0);
	check(nlog == 4 && log_[2] == '3' && log_[3] == '1', "cxa_finalize(NULL) order\n");
	return bad;
}
