// SPDX-License-Identifier: GPL-3.0-only
// The dyld-facing half of the private libSystem (helper table, __dyld slot, malloc, atexit, exit); the locks and keys come from libsystem_lock.c and libsystem_thread.c.
// Interface facts only, see src/startup/mldr/macos/PROVENANCE.md; LS_UNIT_TEST builds it for the host unit test.
typedef unsigned long size_t;
typedef unsigned long uintptr_t;
typedef long long off_t;
typedef unsigned int u32;
#include "mach_trap.h"

extern void _exit(int);
extern void *mmap(void *, size_t, int, int, int, off_t);
extern int *__error(void);
extern long write(int, const void *, size_t);

// dyld fills slot[1] at load with its lookup function when this section exists and is larger than 8 bytes
#ifdef LS_UNIT_TEST
#define SLOT_SECTION
#define CTOR
#else
#define SLOT_SECTION , section("__DATA,__dyld")
#define CTOR __attribute__((constructor))
#endif
__attribute__((used SLOT_SECTION)) static volatile void *dyld_slot[2];

int _dyld_func_lookup(const char *name, void **address)
{
	int (*lookup)(const char *, void **) = (int (*)(const char *, void **))dyld_slot[1];
	return lookup(name, address);
}

#ifdef LS_UNIT_TEST // the libc build gets the real ones from musl
void *memset(void *d, int c, size_t n)
{
	volatile unsigned char *p = d;
	while (n--) *p++ = (unsigned char)c;
	return d;
}

void *memcpy(void *d, const void *s, size_t n)
{
	volatile unsigned char *p = d;
	const unsigned char *q = s;
	while (n--) *p++ = *q++;
	return d;
}
#endif

extern void *malloc(size_t);
extern void free(void *);
extern size_t malloc_size(const void *);
extern void libsystem_lock(volatile unsigned *);
extern void libsystem_unlock(volatile unsigned *);
extern void libsystem_rlock(void *);

// ---- exit handlers: a LIFO list, run by exit and by the dyld finalize helpers
struct handler { void (*fn)(void *); void *arg; void *dso; struct handler *next; };
static struct handler *handlers;
static volatile unsigned handlers_lock; // guards the list; a handler itself runs outside it

int __cxa_atexit(void (*fn)(void *), void *arg, void *dso)
{
	struct handler *h = malloc(sizeof *h);
	if (!h) return -1;
	libsystem_lock(&handlers_lock);
	h->fn = fn; h->arg = arg; h->dso = dso; h->next = handlers;
	handlers = h;
	libsystem_unlock(&handlers_lock);
	return 0;
}

int atexit(void (*fn)(void)) { return __cxa_atexit((void (*)(void *))fn, 0, 0); }

// Runs and removes, newest first, every handler `match` accepts; a handler may register more, so the list is re-read each step.
static void run_handlers(int (*match)(const struct handler *, const void *), const void *key)
{
	for (;;) {
		libsystem_lock(&handlers_lock);
		struct handler **pp = &handlers;
		while (*pp && !match(*pp, key)) pp = &(*pp)->next;
		struct handler *h = *pp;
		if (h) *pp = h->next;
		libsystem_unlock(&handlers_lock);
		if (!h) return;
		h->fn(h->arg);
		free(h);
	}
}

static int match_all(const struct handler *h, const void *k) { (void)h; (void)k; return 1; }
static int match_dso(const struct handler *h, const void *k) { return k == 0 || h->dso == k; }

struct range { const void *addr; size_t length; };
static int match_range(const struct handler *h, const void *k)
{
	const struct { const struct range *r; int n; } *rs = k;
	for (int i = 0; i < rs->n; i++)
		if ((uintptr_t)h->fn >= (uintptr_t)rs->r[i].addr && (uintptr_t)h->fn < (uintptr_t)rs->r[i].addr + rs->r[i].length) return 1;
	return 0;
}

void __cxa_finalize(const void *dso) { run_handlers(match_dso, dso); }

static void cxa_finalize_ranges(const struct range r[], int n)
{
	struct { const struct range *r; int n; } rs = { r, n };
	run_handlers(match_range, &rs);
}

#ifndef LS_UNIT_TEST
extern void __stdio_exit(void); // flushes every open FILE, after the handlers as C requires
extern void libsystem_tlv_run_dtors(void);
#else
#define __stdio_exit() ((void)0)
#define libsystem_tlv_run_dtors() ((void)0)
#endif

static struct { unsigned w, d; unsigned long o; } exit_lock; // taken once and never released: a second thread calling exit waits for the first to end the process

void exit(int status)
{
	libsystem_rlock(&exit_lock);
	libsystem_tlv_run_dtors();
	run_handlers(match_all, 0);
	__stdio_exit();
	_exit(status);
}

// ---- the helper table dyld wants (versions 1 to 13), as the interface header lays it out
extern void libsystem_rlock(void *);
extern void libsystem_runlock(void *);
struct lockmem { unsigned w, d; unsigned long o; }; // the recursive lock of libsystem_lock.c, at rest
static struct lockmem dyld_lock, init_lock;
static void dyld_lock_acquire(void) { libsystem_rlock(&dyld_lock); }
static void dyld_lock_release(void) { libsystem_runlock(&dyld_lock); }
__attribute__((visibility("hidden"))) void libsystem_dyld_lock(void) { dyld_lock_acquire(); }
__attribute__((visibility("hidden"))) void libsystem_dyld_unlock(void) { dyld_lock_release(); }
static void init_lock_acquire(void) { libsystem_rlock(&init_lock); }
static void init_lock_release(void) { libsystem_runlock(&init_lock); }

extern int pthread_key_create(unsigned long *, void (*)(void *));
extern int pthread_setspecific(unsigned long, const void *);
extern void *pthread_getspecific(unsigned long);

// dlerror's message lives in a buffer of the calling thread: a size, then the text. The key frees it at thread exit.
struct dlerr { size_t size; char text[]; };
static unsigned long dlerr_key;
static char *dlerror_buffer(size_t need)
{
	struct dlerr *b = pthread_getspecific(dlerr_key);
	if (!b || b->size < need) {
		struct dlerr *n = malloc(sizeof *n + need);
		if (!n) return 0;
		n->size = need;
		free(b);
		pthread_setspecific(dlerr_key, n);
		b = n;
	}
	return b->text;
}
// A dlerror text of libSystem's own, in the layout dyld reads: a validity byte, then the text.
__attribute__((visibility("hidden"))) void libsystem_dlerror_set(const char *msg)
{
	size_t n = 0;
	while (msg[n]) n++;
	char *b = dlerror_buffer(n + 2);
	if (!b) return;
	b[0] = 1;
	for (size_t i = 0; i <= n; i++) b[1 + i] = msg[i];
}
static _Bool dlerror_has_buffer(void) { return pthread_getspecific(dlerr_key) != 0; }

static int vm_alloc(unsigned task, unsigned long *addr, unsigned long size, int flags) { return mach_vm_allocate_trap(task, addr, size, flags); }

static void cache_noop(void) {}
static _Bool not_launchd(void) { return 0; }

struct helpers {
	uintptr_t version;
	void (*lock)(void), (*unlock)(void);
	char *(*dlerror_buf)(size_t);
	void *(*malloc)(size_t);
	void (*free)(void *);
	int (*cxa_atexit)(void (*)(void *), void *, void *);
	void (*cache_missing)(void), (*cache_out_of_date)(void);
	void (*init_lock)(void), (*init_unlock)(void);
	int (*key_create)(unsigned long *, void (*)(void *));
	int (*key_set)(unsigned long, const void *);
	size_t (*malloc_size)(const void *);
	void *(*key_get)(unsigned long);
	void (*cxa_finalize)(const void *);
	void *start_glue;
	_Bool (*has_dlerror_buf)(void);
	_Bool (*is_launchd_owned)(void);
	int (*vm_alloc)(unsigned, unsigned long *, unsigned long, int);
	void *(*mmap)(void *, size_t, int, int, int, off_t);
	void (*cxa_finalize_ranges)(const struct range *, int);
};

// Filled at run time: a static table of pointers would need rebase opcodes, which the in-launcher mapper (no dyld) refuses.
static struct helpers helpers;
static void die(int code, const char *msg);
static void fill_helpers(void)
{
	if (pthread_key_create(&dlerr_key, free)) die(70, "libSystem: no key for dlerror\n");
	helpers.version = 13;
	helpers.lock = dyld_lock_acquire;
	helpers.unlock = dyld_lock_release;
	helpers.init_lock = init_lock_acquire;
	helpers.init_unlock = init_lock_release;
	helpers.dlerror_buf = dlerror_buffer;
	helpers.malloc = malloc;
	helpers.free = free;
	helpers.cxa_atexit = __cxa_atexit;
	helpers.cache_missing = helpers.cache_out_of_date = cache_noop;
	helpers.key_create = pthread_key_create;
	helpers.key_set = pthread_setspecific;
	helpers.malloc_size = malloc_size;
	helpers.key_get = pthread_getspecific;
	helpers.cxa_finalize = __cxa_finalize;
	helpers.start_glue = (void *)exit;
	helpers.has_dlerror_buf = dlerror_has_buffer;
	helpers.is_launchd_owned = not_launchd;
	helpers.vm_alloc = vm_alloc;
	helpers.mmap = mmap;
	helpers.cxa_finalize_ranges = cxa_finalize_ranges;
}

// The address dyld's lazy-bind entry point is reached through; dyld_stub_binder (libsystem.s) calls it.
__attribute__((visibility("hidden"))) void *libsystem_fast_stub_entry;

static void die(int code, const char *msg)
{
	size_t n = 0;
	while (msg[n]) n++;
	write(2, msg, n);
	_exit(code);
}

#ifndef LS_UNIT_TEST
extern void libc_init(int, char **, char **, char **);
extern void libsystem_vchroot_init(char **);
extern void libsystem_tlv_init(void);
extern void libsystem_mach_init(char **, char **);
extern u32 mach_task_self(void);
extern int task_get_special_port(u32, int, u32 *);
extern u32 mach_task_self_, bootstrap_port;
extern void libsystem_thread_init(char **);
extern void *dlsym(void *, const char *);
extern char *dlerror(void);
#endif

// dyld runs this first of all initialisers, with the program's arguments; registering the table is what tells it libSystem is ready.
CTOR static void libsystem_init(int argc, char **argv, char **envp, char **apple)
{
	void (*reg)(struct helpers *);
#ifndef LS_UNIT_TEST
	libsystem_thread_init(apple); // the helper keys need a registered main thread
#endif
	if (!_dyld_func_lookup("__dyld_fast_stub_entry", &libsystem_fast_stub_entry) || !libsystem_fast_stub_entry) die(70, "libSystem: no __dyld_fast_stub_entry\n");
	if (!_dyld_func_lookup("__dyld_register_thread_helpers", (void **)&reg) || !reg) die(71, "libSystem: no __dyld_register_thread_helpers\n");
	fill_helpers();
	reg(&helpers);
#ifndef LS_UNIT_TEST
	libc_init(argc, argv, envp, apple);
	libsystem_vchroot_init(apple);
	libsystem_tlv_init(); // after libc_init: the add-image callbacks run now for the images already loaded
	libsystem_mach_init(envp, apple); // a kernel whose mach_msg2 layout differs switches to host fallback or exits 70
	mach_task_self_ = mach_task_self();
	task_get_special_port(mach_task_self_, 4, &bootstrap_port);
	// Last, as on macOS: objc's initialisation reads the environment (libc_init), the program name and the task port. libobjc is
	// bound by now, so a program that links it has the symbol; one that does not has nothing to start, and a libobjc loaded later
	// starts itself. _objc_init ignores a second call.
	void (*objc_init)(void) = (void (*)(void))dlsym((void *)-2, "_objc_init"); // RTLD_DEFAULT
	if (!objc_init) (void)dlerror(); // a failed lookup leaves an error that the program's own first dlerror() would return
	if (objc_init) objc_init();
#else
	(void)argc; (void)argv; (void)envp; (void)apple;
#endif
}
