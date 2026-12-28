// SPDX-License-Identifier: GPL-3.0-only
// dlopen and friends: forwarders to the entry points dyld publishes through _dyld_func_lookup (names and signatures: PROVENANCE.md, stage 5).
typedef unsigned long size_t;
typedef struct { const char *dli_fname; void *dli_fbase; const char *dli_sname; void *dli_saddr; } Dl_info;

extern int _dyld_func_lookup(const char *, void **);
extern long write(int, const void *, size_t);
extern int libsystem_dl_depth_add(int);
extern void libsystem_dyld_lock(void); // the global dyld lock dlopen itself takes through the helper table
extern void libsystem_dyld_unlock(void);
extern void _exit(int);

// Resolved on first use and kept; the slots are zero-initialised data, so the image needs no rebase.
__attribute__((visibility("hidden"))) void *libsystem_dyld_entry(const char *name)
{
	void *f = 0;
	if (!_dyld_func_lookup(name, &f) || !f) {
		size_t n = 0;
		while (name[n]) n++;
		write(2, "libSystem: dyld has no ", 23);
		write(2, name, n);
		write(2, "\n", 1);
		_exit(72);
	}
	return f;
}

static void *dl_open_fn, *dl_sym_fn, *dl_close_fn, *dl_error_fn, *dl_addr_fn;

// dyld unlocks before it runs a dlopen's initialisers; dlopen, dlsym and dlclose wait while another thread is in one (race: known-issues.md).
// A wait in which no dlopen of another thread ended for libsystem_dl_test_wait_ms (30 s without progress: a cold load took 5.3 s on a machine at load 30; tests shorten it)
// fails the call with a dlerror text instead of deadlocking an initialiser.
unsigned libsystem_dl_test_wait_ms = 30000;
static volatile unsigned dlopens_in_flight;
static volatile unsigned dlopens_done; // outermost ones only: an initialiser that keeps loading while its own load is stuck is no progress
void (*libsystem_dl_test_pause)(void); // tests only: called before each nap of dlopen and dlsym, and in dlclose before each attempt to take the lock
struct ts { long sec, nsec; };
extern int nanosleep(const struct ts *, struct ts *);
extern void libsystem_dlerror_set(const char *);
extern unsigned long long mach_absolute_time(void);
extern int mach_timebase_info(void *);

struct wait { unsigned long long last, left; unsigned done; };

// True once libsystem_dl_test_wait_ms have passed without progress: the limit starts at the first call with *w zeroed and starts again whenever
// another dlopen has ended, so a thread that keeps losing the claim to back to back loads does not fail while they complete. Measured, not counted in
// naps: a nap can last much longer than asked. One nap counts for at most a second, so a process that was stopped (SIGSTOP, a debugger) does not
// time out when it resumes.
static int waited_out(struct wait *w)
{
	struct { unsigned numer, denom; } tb;
	unsigned long long now = mach_absolute_time(), d, second;
	unsigned done = __atomic_load_n(&dlopens_done, __ATOMIC_SEQ_CST);
	mach_timebase_info(&tb);
	second = 1000000000ull * tb.denom / tb.numer;
	if (!w->last || done != w->done) { w->done = done; w->last = now; w->left = libsystem_dl_test_wait_ms * 1000000ull * tb.denom / tb.numer; }
	d = now - w->last;
	if (d > second) d = second;
	w->last = now;
	if (d >= w->left) return 1;
	w->left -= d;
	return 0;
}

// Waits until no dlopen of another thread is in flight (the caller may be inside one itself: an initialiser calling back); claim = start one.
// Returns 0, or -1 with dlerror set after the wait ran out.
static int dl_gate(int claim, const char *timed_out)
{
	int mine = libsystem_dl_depth_add(0);
	struct ts nap = { 0, 100000 };
	struct wait w = { 0, 0, 0 };
	for (;;) {
		unsigned n = __atomic_load_n(&dlopens_in_flight, __ATOMIC_SEQ_CST);
		if (n <= (unsigned)mine && (!claim || __atomic_compare_exchange_n(&dlopens_in_flight, &n, n + 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))) return 0;
		if (libsystem_dl_test_pause) libsystem_dl_test_pause();
		if (waited_out(&w)) break;
		nanosleep(&nap, 0);
	}
	libsystem_dlerror_set(timed_out);
	return -1;
}

void *dlopen(const char *path, int mode)
{
	if (!dl_open_fn) dl_open_fn = libsystem_dyld_entry("__dyld_dlopen_internal");
	if (dl_gate(1, "dlopen: timed out waiting for a concurrent dlopen")) return 0;
	libsystem_dl_depth_add(1);
	void *r = ((void *(*)(const char *, int, void *))dl_open_fn)(path, mode, __builtin_return_address(0));
	if (libsystem_dl_depth_add(-1) == 0) __atomic_add_fetch(&dlopens_done, 1, __ATOMIC_SEQ_CST);
	__atomic_sub_fetch(&dlopens_in_flight, 1, __ATOMIC_SEQ_CST);
	return r;
}

void *dlsym(void *handle, const char *name)
{
	if (!dl_sym_fn) dl_sym_fn = libsystem_dyld_entry("__dyld_dlsym_internal");
	if (dl_gate(0, "dlsym: timed out waiting for a concurrent dlopen")) return 0;
	libsystem_dyld_lock();
	void *r = ((void *(*)(void *, const char *, void *))dl_sym_fn)(handle, name, __builtin_return_address(0));
	libsystem_dyld_unlock();
	return r;
}

int dlclose(void *handle)
{
	if (!dl_close_fn) dl_close_fn = libsystem_dyld_entry("__dyld_dlclose");
	// Collecting images rewrites a mark bit that a dlopen's unlocked initialiser phase shares a word with, so check for dlopens while holding the lock
	// (a dlopen claims before it locks). A caller that holds dyld's lock already cannot let go of it here, so it waits out the limit too.
	int mine = libsystem_dl_depth_add(0);
	struct ts nap = { 0, 100000 };
	struct wait w = { 0, 0, 0 };
	for (;;) {
		if (libsystem_dl_test_pause) libsystem_dl_test_pause();
		libsystem_dyld_lock();
		if (__atomic_load_n(&dlopens_in_flight, __ATOMIC_SEQ_CST) <= (unsigned)mine) break;
		libsystem_dyld_unlock();
		if (waited_out(&w)) { libsystem_dlerror_set("dlclose: timed out waiting for a concurrent dlopen"); return -1; }
		nanosleep(&nap, 0);
	}
	int r = ((int (*)(void *))dl_close_fn)(handle);
	libsystem_dyld_unlock();
	return r;
}

char *dlerror(void)
{
	if (!dl_error_fn) dl_error_fn = libsystem_dyld_entry("__dyld_dlerror");
	return ((char *(*)(void))dl_error_fn)();
}

int dladdr(const void *addr, Dl_info *info)
{
	if (!dl_addr_fn) dl_addr_fn = libsystem_dyld_entry("__dyld_dladdr");
	libsystem_dyld_lock();
	int r = ((int (*)(const void *, Dl_info *))dl_addr_fn)(addr, info);
	libsystem_dyld_unlock();
	return r;
}

// ---- the image list: forwarders to the dyld entry points of the same names (PROVENANCE.md, stage 5)
typedef unsigned int u32;
struct mach_header;
static void *im_count_fn, *im_header_fn, *im_slide_fn, *im_name_fn, *im_add_fn, *im_remove_fn, *im_unwind_fn;

u32 _dyld_image_count(void)
{
	if (!im_count_fn) im_count_fn = libsystem_dyld_entry("__dyld_image_count");
	return ((u32(*)(void))im_count_fn)();
}

const struct mach_header *_dyld_get_image_header(u32 index)
{
	if (!im_header_fn) im_header_fn = libsystem_dyld_entry("__dyld_get_image_header");
	return ((const struct mach_header *(*)(u32))im_header_fn)(index);
}

long _dyld_get_image_vmaddr_slide(u32 index)
{
	if (!im_slide_fn) im_slide_fn = libsystem_dyld_entry("__dyld_get_image_vmaddr_slide");
	return ((long (*)(u32))im_slide_fn)(index);
}

const char *_dyld_get_image_name(u32 index)
{
	if (!im_name_fn) im_name_fn = libsystem_dyld_entry("__dyld_get_image_name");
	return ((const char *(*)(u32))im_name_fn)(index);
}

void _dyld_register_func_for_add_image(void (*fn)(const struct mach_header *, long))
{
	if (!im_add_fn) im_add_fn = libsystem_dyld_entry("__dyld_register_func_for_add_image");
	libsystem_dyld_lock(); // the callback runs for every loaded image: no image may load or unload meanwhile
	((void (*)(void (*)(const struct mach_header *, long)))im_add_fn)(fn);
	libsystem_dyld_unlock();
}

void _dyld_register_func_for_remove_image(void (*fn)(const struct mach_header *, long))
{
	if (!im_remove_fn) im_remove_fn = libsystem_dyld_entry("__dyld_register_func_for_remove_image");
	libsystem_dyld_lock(); // the callback runs for every loaded image: no image may load or unload meanwhile
	((void (*)(void (*)(const struct mach_header *, long)))im_remove_fn)(fn);
	libsystem_dyld_unlock();
}

_Bool _dyld_find_unwind_sections(void *addr, void *info)
{
	libsystem_dyld_lock();
	if (!im_unwind_fn) im_unwind_fn = libsystem_dyld_entry("__dyld_find_unwind_sections");
	_Bool r = ((_Bool (*)(void *, void *))im_unwind_fn)(addr, info);
	libsystem_dyld_unlock();
	return r;
}
